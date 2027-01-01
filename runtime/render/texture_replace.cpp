// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// Texture replacements (bozo/render/texture_replace.h).
#include "bozo/render/texture_replace.h"

#include "bozo/hash.h"
#include "bozo/render/block_decode.h"
#include "bozo/render/pcsx2_names.h"
#include "bozo/render/png_read.h"
#include "bozo/render/texture_dump.h"
#include "bozo/render/texture_upscale.h"
#include "bozo/render/worker_priority.h"

#include <algorithm>
#include <chrono>
#include <condition_variable>
#include <cstdio>
#include <cstring>
#include <deque>
#include <exception>
#include <filesystem>
#include <fstream>
#include <iomanip>
#include <list>
#include <mutex>
#include <thread>
#include <unordered_map>
#include <unordered_set>

namespace bozo::render
{
    uint64_t textureIdentity(const Texture &texture)
    {
        const uint32_t size[2] = {texture.width, texture.height};
        return hash::xxh64(texture.rgba.data(), texture.rgba.size() * sizeof(uint32_t), hash::xxh64(size, sizeof(size), 0));
    }

    namespace
    {
        // Each way halved, each texel the mean of its four (the last row or column alone on an odd side).
        std::vector<uint32_t> halve(const std::vector<uint32_t> &rgba, uint32_t width, uint32_t height, uint32_t &outWidth,
                                    uint32_t &outHeight)
        {
            outWidth = std::max(1u, width / 2u);
            outHeight = std::max(1u, height / 2u);
            std::vector<uint32_t> out(static_cast<size_t>(outWidth) * outHeight);
            for (uint32_t y = 0; y < outHeight; ++y)
                for (uint32_t x = 0; x < outWidth; ++x)
                {
                    const uint32_t x0 = std::min(width - 1u, x * 2u), x1 = std::min(width - 1u, x * 2u + 1u);
                    const uint32_t y0 = std::min(height - 1u, y * 2u), y1 = std::min(height - 1u, y * 2u + 1u);
                    const uint32_t c[4] = {rgba[y0 * width + x0], rgba[y0 * width + x1], rgba[y1 * width + x0], rgba[y1 * width + x1]};
                    uint32_t texel = 0;
                    for (int shift = 0; shift < 32; shift += 8)
                    {
                        uint32_t sum = 2u;
                        for (uint32_t v : c)
                            sum += (v >> shift) & 0xffu;
                        texel |= (sum / 4u) << shift;
                    }
                    out[static_cast<size_t>(y) * outWidth + x] = texel;
                }
            return out;
        }

        // The number a replacement file is looked up by: the identity its name is, or a PCSX2 name's key (`pcsx2` set).
        bool fileName(const std::filesystem::path &file, uint64_t &identity, bool &pcsx2)
        {
            const std::u8string wide = file.stem().u8string(), wideExt = file.extension().u8string(); // string() may throw
            const std::string stem(wide.begin(), wide.end()), ext(wideExt.begin(), wideExt.end());
            pcsx2 = false;
            if (ext != ".png" && ext != ".PNG" && ext != ".dds" && ext != ".DDS")
                return false;
            if (Pcsx2Name name; stem.size() != 16u && Pcsx2Name::parse(stem, name))
            {
                identity = name.key();
                pcsx2 = true;
                return true;
            }
            if (stem.size() != 16u)
                return false;
            identity = 0;
            for (char c : stem)
            {
                const int v = c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
                if (v < 0)
                    return false;
                identity = identity << 4 | static_cast<uint64_t>(v);
            }
            return true;
        }

        // The one alpha every texel has, or -1.
        int flatAlpha(const std::vector<uint32_t> &rgba)
        {
            if (rgba.empty())
                return -1;
            const uint32_t alpha = rgba.front() >> 24;
            for (uint32_t c : rgba)
                if (c >> 24 != alpha)
                    return -1;
            return static_cast<int>(alpha);
        }

        // A replacement saved without the texture's alpha (opaque all over, where the texture has one lower alpha all
        // over): packs made with image tools that drop it. A game reads that alpha as more than transparency (Valkyrie
        // Profile 2: how much of a sword's shine shows), so the texture's own is put back.
        void restoreFlatAlpha(std::vector<uint32_t> &rgba, const std::vector<uint32_t> &source)
        {
            const int own = flatAlpha(source);
            if (own < 0 || own >= 0x80 || flatAlpha(rgba) < 0x80)
                return;
            for (uint32_t &c : rgba)
                c = (c & 0xffffffu) | static_cast<uint32_t>(own) << 24;
        }

        // A replacement's texels at alpha 0 where the texture is faint but nowhere 0 (its texel and the eight around it):
        // image tools and DXT5 round an alpha of 1 to 5 of 128 down to 0. An alpha test (over 0) then drops texels the
        // game draws (Valkyrie Profile 2: a sword gone up close). They get the lowest alpha of those nine back. Where the
        // texture's alpha is higher a hole is the file's own, and so is a picture that is 0 all over.
        void restoreFaintAlpha(std::vector<uint32_t> &rgba, uint32_t width, uint32_t height, const Texture &source)
        {
            constexpr uint32_t kFaint = 0x20u;
            const uint32_t sw = source.width, sh = source.height;
            if (source.rgba.size() != static_cast<size_t>(sw) * sh || flatAlpha(rgba) == 0)
                return;
            std::vector<uint8_t> lowest(source.rgba.size());
            bool any = false;
            for (uint32_t y = 0; y < sh; ++y)
                for (uint32_t x = 0; x < sw; ++x)
                {
                    uint32_t low = 0xffu;
                    for (uint32_t dy : {sh - 1u, 0u, 1u})
                        for (uint32_t dx : {sw - 1u, 0u, 1u}) // around the edges: textures repeat
                            low = std::min(low, source.rgba[static_cast<size_t>((y + dy) % sh) * sw + (x + dx) % sw] >> 24);
                    low = low < kFaint ? low : 0u;
                    lowest[static_cast<size_t>(y) * sw + x] = static_cast<uint8_t>(low);
                    any = any || low != 0u;
                }
            if (!any)
                return;
            const uint32_t fx = width / sw, fy = height / sh;
            for (uint32_t y = 0; y < height; ++y)
                for (uint32_t x = 0; x < width; ++x)
                    if (uint32_t &c = rgba[static_cast<size_t>(y) * width + x]; c >> 24 == 0u)
                        c |= static_cast<uint32_t>(lowest[static_cast<size_t>(y / fy) * sw + x / fx]) << 24;
        }

        bool isDds(const std::string &path)
        {
            return path.size() >= 4u && (path.compare(path.size() - 4u, 4u, ".dds") == 0 || path.compare(path.size() - 4u, 4u, ".DDS") == 0);
        }

        // A DDS file. BC7 blocks (the DX10 header's DXGI_FORMAT_BC7_UNORM, 98, or _SRGB, 99, read as UNORM: the texels are
        // the game's, as its PNG would hold them) with the whole mip chain, level 0 down to 1 x 1, stay `blocks`: the GPU
        // takes them as they are (no decode) and cannot make levels for a compressed texture. BC7 without its chain, BC1 to
        // BC3 and 32-bit colours (PCSX2's packs have them) come out as level 0's texels, `rgba`. Anything else is refused.
        bool readDds(const std::string &path, uint32_t &width, uint32_t &height, std::vector<std::vector<uint8_t>> &blocks,
                     std::vector<uint32_t> &rgba, std::string &why)
        {
            std::ifstream in(path, std::ios::binary);
            uint8_t head[148] = {};
            if (!in.read(reinterpret_cast<char *>(head), 128))
            {
                why = "not a DDS file (too short)";
                return false;
            }
            const auto word = [&](size_t at) { uint32_t v; std::memcpy(&v, head + at, 4); return v; };
            if (std::memcmp(head, "DDS ", 4) != 0 || word(4) != 124u || word(76) != 32u)
            {
                why = "not a DDS file";
                return false;
            }
            constexpr uint32_t kFourCc = 0x4u, kRgb = 0x40u; // DDPF_FOURCC, DDPF_RGB
            const auto fourCc = [](const char *s) { uint32_t v; std::memcpy(&v, s, 4); return v; };
            BlockFormat format = BlockFormat::Bc7;
            bool blocked = true, bgra = false, opaque = false;
            const uint32_t kind = word(84);
            if (word(80) & kFourCc)
            {
                if (kind == fourCc("DXT1"))
                    format = BlockFormat::Bc1;
                else if (kind == fourCc("DXT2") || kind == fourCc("DXT3"))
                    format = BlockFormat::Bc2;
                else if (kind == fourCc("DXT4") || kind == fourCc("DXT5"))
                    format = BlockFormat::Bc3;
                else
                {
                    if (kind != fourCc("DX10") || !in.read(reinterpret_cast<char *>(head) + 128, 20) || word(132) != 3u || word(140) != 1u)
                    {
                        why = "not a format this reads (BC1, BC2, BC3, BC7 or 32-bit colours, one 2D image)";
                        return false;
                    }
                    switch (word(128)) // the DXGI_FORMATs, UNORM and _SRGB
                    {
                    case 71: case 72: format = BlockFormat::Bc1; break;
                    case 74: case 75: format = BlockFormat::Bc2; break;
                    case 77: case 78: format = BlockFormat::Bc3; break;
                    case 98: case 99: break;
                    case 28: case 29: blocked = false; break;
                    case 87: case 91: blocked = false, bgra = true; break;
                    default:
                        why = "DXGI format " + std::to_string(word(128)) + " (this reads BC1, BC2, BC3, BC7 and 32-bit colours)";
                        return false;
                    }
                }
            }
            else if ((word(80) & kRgb) && word(88) == 32u && word(96) == 0x0000ff00u &&
                     ((word(92) == 0x00ff0000u && word(100) == 0x000000ffu) || (word(92) == 0x000000ffu && word(100) == 0x00ff0000u)))
            {
                blocked = false;
                bgra = word(92) == 0x00ff0000u;
                opaque = !(word(80) & 1u); // DDPF_ALPHAPIXELS
            }
            else
            {
                why = "not a format this reads (BC1, BC2, BC3, BC7 or 32-bit colours, one 2D image)";
                return false;
            }
            height = word(12);
            width = word(16);
            if (width > kUpscaleMaxSide || height > kUpscaleMaxSide) // before anything is allocated for it
            {
                char text[80];
                std::snprintf(text, sizeof(text), "%ux%u (at most %u each way)", width, height, kUpscaleMaxSide);
                why = text;
                return false;
            }
            const uint32_t count = std::max(1u, word(28));
            uint32_t chain = 1;
            for (uint32_t side = std::max(width, height); side > 1u; side >>= 1)
                ++chain;
            if (width == 0u || height == 0u)
            {
                why = "an empty picture";
                return false;
            }
            constexpr const char *kShort = "cut short (fewer bytes than its picture needs)";
            if (!blocked)
            {
                rgba.resize(static_cast<size_t>(width) * height);
                if (!in.read(reinterpret_cast<char *>(rgba.data()), static_cast<std::streamsize>(rgba.size() * 4u)))
                {
                    why = kShort;
                    return false;
                }
                for (uint32_t &c : rgba)
                    c = (bgra ? (c & 0xff00ff00u) | (c >> 16 & 0xffu) | (c & 0xffu) << 16 : c) | (opaque ? 0xff000000u : 0u);
                return true;
            }
            if (format != BlockFormat::Bc7 || count != chain)
            {
                std::vector<uint8_t> level(blocksSize(format, width, height));
                if (!in.read(reinterpret_cast<char *>(level.data()), static_cast<std::streamsize>(level.size())))
                {
                    why = kShort;
                    return false;
                }
                return decodeBlocks(format, level.data(), level.size(), width, height, rgba);
            }
            blocks.assign(count, {});
            for (uint32_t n = 0; n < count; ++n)
            {
                const size_t w = std::max(1u, width >> n), h = std::max(1u, height >> n);
                blocks[n].resize(((w + 3u) / 4u) * ((h + 3u) / 4u) * 16u);
                if (!in.read(reinterpret_cast<char *>(blocks[n].data()), static_cast<std::streamsize>(blocks[n].size())))
                {
                    why = "cut short (fewer blocks than its mip levels need)";
                    return false;
                }
            }
            return true;
        }
    }

    struct TextureReplacements::State
    {
        struct File
        {
            std::string path;
            int depth = 0; // folders below the pack's
            bool byPcsx2 = false; // named as PCSX2 names it
            size_t layer = 0;     // 0: the pack's folder; 1 and up: the mod folders, in order
            std::filesystem::file_time_type time{};
            uintmax_t size = 0;
        };
        enum class Status : uint8_t
        {
            Queued,
            Ready,
            Refused,
        };
        struct Entry
        {
            Status status = Status::Queued;
            std::shared_ptr<const Texture> copy;
            size_t bytes = 0;
            std::list<uint64_t>::iterator recent;
        };
        struct Job
        {
            uint64_t identity = 0;
            uint64_t generation = 0;
            std::string path;
            std::shared_ptr<const Texture> source;
            bool ownLevels = false; // a PCSX2 pack's: every level its own picture's, none the texture's
        };
        struct Known
        {
            std::weak_ptr<const Texture> texture;
            uint64_t identity = 0;
        };

        mutable std::mutex mutex;
        std::condition_variable wake, idle;
        std::string folder;
        std::vector<std::string> modFolders; // over `folder`, the last winning
        std::unordered_map<uint64_t, File> files;
        size_t pcsx2 = 0; // of the files, named as PCSX2 names them
        std::unordered_map<uint64_t, Entry> entries;
        std::list<uint64_t> recent; // ready copies, most recent first
        std::unordered_map<const Texture *, Known> known;
        std::deque<Job> jobs;
        std::vector<std::thread> workers;
        unsigned busy = 0;
        uint64_t generation = 0;
        size_t budget = size_t(512) << 20;
        Stats stats;
        std::shared_ptr<const Derived> derived;
        uint64_t derivedGeneration = 0; // changing the port hook must not cancel pending file loads
        bool listMissing = false;
        std::string missingFile;
        std::unordered_set<uint64_t> missing; // setListMissing's, this run

        uint64_t identityOf(const std::shared_ptr<const Texture> &texture)
        {
            Known &k = known[texture.get()];
            if (k.texture.expired() || k.texture.lock() != texture)
            {
                k = Known{texture, textureIdentity(*texture)};
                if (known.size() > 65536u)
                {
                    const Known keep = k;
                    known.clear();
                    known[texture.get()] = keep;
                }
            }
            return known[texture.get()].identity;
        }

        void drop(uint64_t identity)
        {
            const auto it = entries.find(identity);
            if (it == entries.end())
                return;
            if (it->second.status == Status::Ready)
            {
                stats.bytes -= it->second.bytes;
                recent.erase(it->second.recent);
            }
            entries.erase(it);
        }

        void trim()
        {
            while (stats.bytes > budget && recent.size() > 1u)
                drop(recent.back());
        }

        // One folder's <identity>.png / .dds files and PCSX2's names, its subfolders' too (texture_replace.h; a DDS over a
        // PNG in the same folder).
        static std::unordered_map<uint64_t, File> listFolder(const std::string &path, size_t layer)
        {
            std::unordered_map<uint64_t, File> found;
            std::error_code ec;
            if (!path.empty())
                for (std::filesystem::recursive_directory_iterator it(std::filesystem::path(path), std::filesystem::directory_options::skip_permission_denied, ec), end;
                     !ec && it != end; it.increment(ec))
                {
                    std::error_code fe;
                    if (it->is_directory(fe))
                    {
                        const std::u8string name = it->path().filename().u8string();
                        if (name == u8"dumps" || it.depth() >= 8)
                            it.disable_recursion_pending();
                        continue;
                    }
                    uint64_t identity = 0;
                    bool byPcsx2 = false;
                    if (!fileName(it->path(), identity, byPcsx2))
                        continue;
                    File f{{}, it.depth(), byPcsx2, layer, it->last_write_time(fe), it->file_size(fe)};
                    try
                    {
                        f.path = it->path().string();
                    }
                    catch (const std::exception &) // a folder's name this system's encoding cannot hold
                    {
                        continue;
                    }
                    // A DDS file over a PNG of the same texture (made from it: the GPU takes its blocks as they are).
                    const auto [at, added] = found.emplace(identity, f);
                    if (!added && (f.depth < at->second.depth || (f.depth == at->second.depth && isDds(f.path) && !isDds(at->second.path))))
                        at->second = std::move(f);
                }
            return found;
        }

        // The files of the folder and the mod folders over it (the last folder holding a texture's file wins); true when the
        // list differs from the one before (entries of changed files dropped).
        bool list()
        {
            std::unordered_map<uint64_t, File> now = listFolder(folder, 0);
            for (size_t i = 0; i < modFolders.size(); ++i)
                for (auto &[identity, f] : listFolder(modFolders[i], i + 1))
                    now[identity] = std::move(f);
            pcsx2 = 0;
            for (const auto &[identity, f] : now)
                pcsx2 += f.byPcsx2 ? 1u : 0u;
            bool changed = now.size() != files.size();
            for (const auto &[identity, f] : files)
            {
                const auto it = now.find(identity);
                if (it == now.end() || it->second.time != f.time || it->second.size != f.size || it->second.path != f.path)
                {
                    changed = true;
                    drop(identity);
                }
            }
            files = std::move(now);
            stats.files = files.size();
            if (changed)
                ++generation;
            return changed;
        }

        // A replacement's copy from its file, or null (refused: the reason in `why`).
        static std::shared_ptr<const Texture> load(const Job &job, std::string &why)
        {
            uint32_t width = 0, height = 0;
            std::vector<uint32_t> rgba;
            std::vector<std::vector<uint8_t>> blocks;
            if (isDds(job.path) ? !readDds(job.path, width, height, blocks, rgba, why) : !readPng(job.path, width, height, rgba, &why))
                return nullptr;
            const bool dds = !blocks.empty();
            const Texture &source = *job.source;
            const uint32_t factor = source.width ? width / source.width : 0u;
            if (factor == 0u || (factor & (factor - 1u)) != 0u || factor > 8u || width != source.width * factor ||
                height != source.height * factor || width > kUpscaleMaxSide || height > kUpscaleMaxSide)
            {
                char text[160];
                std::snprintf(text, sizeof(text), "%ux%u for a %ux%u texture (the same size, or 2, 4 or 8 times it each way)",
                              width, height, source.width, source.height);
                why = text;
                return nullptr;
            }
            auto copy = std::make_shared<Texture>();
            copy->width = width;
            copy->height = height;
            copy->key = source.key;
            copy->version = source.version;
            copy->pages = source.pages;
            copy->asset = true;
            if (dds)
            {
                copy->compressedFormat = 0x8E8Cu; // GL_COMPRESSED_RGBA_BPTC_UNORM
                copy->blocks = std::move(blocks);
                return copy;
            }
            restoreFlatAlpha(rgba, source.rgba);
            restoreFaintAlpha(rgba, width, height, source);
            if (job.ownLevels)
            {
                size_t count = source.levels.size();
                for (uint32_t f = factor; f > 1u; f >>= 1)
                    ++count;
                copy->levels.reserve(count);
                uint32_t w = width, h = height;
                for (const std::vector<uint32_t> *last = &rgba; copy->levels.size() < count; last = &copy->levels.back())
                {
                    uint32_t nw = 0, nh = 0;
                    copy->levels.push_back(halve(*last, w, h, nw, nh));
                    w = nw;
                    h = nh;
                }
            }
            else if (factor == 1u)
                copy->levels = source.levels;
            else
            {
                uint32_t w = width, h = height;
                const std::vector<uint32_t> *last = &rgba;
                for (uint32_t f = factor; f > 2u; f >>= 1)
                {
                    uint32_t nw = 0, nh = 0;
                    copy->levels.push_back(halve(*last, w, h, nw, nh));
                    last = &copy->levels.back();
                    w = nw;
                    h = nh;
                }
                copy->levels.push_back(source.rgba);
                copy->levels.insert(copy->levels.end(), source.levels.begin(), source.levels.end());
            }
            copy->rgba = std::move(rgba);
            return copy;
        }

        void work()
        {
            std::unique_lock<std::mutex> lock(mutex);
            for (;;)
            {
                wake.wait(lock, [&] { return !jobs.empty(); });
                Job job = std::move(jobs.front());
                jobs.pop_front();
                ++busy;
                lock.unlock();
                const auto start = std::chrono::steady_clock::now();
                std::string why;
                std::shared_ptr<const Texture> copy;
                try
                {
                    copy = load(job, why);
                }
                catch (const std::exception &e) // one file (no memory for it) must not end the game
                {
                    why = e.what();
                }
                const double seconds = std::chrono::duration<double>(std::chrono::steady_clock::now() - start).count();
                lock.lock();
                --busy;
                stats.seconds += seconds;
                const auto it = entries.find(job.identity);
                if (job.generation == generation && it != entries.end() && it->second.status == Status::Queued)
                {
                    if (copy)
                    {
                        Entry &e = it->second;
                        e.status = Status::Ready;
                        e.copy = copy;
                        e.bytes = textureBytes(*copy);
                        recent.push_front(job.identity);
                        e.recent = recent.begin();
                        stats.bytes += e.bytes;
                        ++stats.loaded;
                        trim();
                    }
                    else
                    {
                        it->second.status = Status::Refused;
                        ++stats.refused;
                        std::fprintf(stderr, "[render] texture replacement %s refused: %s\n", job.path.c_str(), why.c_str());
                    }
                }
                if (jobs.empty() && busy == 0u)
                    idle.notify_all();
            }
        }
    };

    TextureReplacements &TextureReplacements::instance()
    {
        // Never destroyed: its workers may still be running when the program exits.
        static TextureReplacements *s_instance = new TextureReplacements();
        return *s_instance;
    }

    TextureReplacements::TextureReplacements() : m_state(std::make_shared<State>()) {}

    void TextureReplacements::setFolder(const std::string &folder)
    {
        State &s = *m_state;
        std::lock_guard<std::mutex> lock(s.mutex);
        s.folder = folder;
        s.files.clear();
        while (!s.recent.empty())
            s.drop(s.recent.back());
        s.entries.clear();
        s.list();
        ++s.generation;
        if (!folder.empty())
            std::fprintf(stderr, "[render] texture replacements: %zu in %s (%zu named as PCSX2 names them)\n", s.files.size(), folder.c_str(), s.pcsx2);
    }

    void TextureReplacements::setModFolders(const std::vector<std::string> &folders)
    {
        State &s = *m_state;
        std::lock_guard<std::mutex> lock(s.mutex);
        s.modFolders = folders;
        s.files.clear();
        while (!s.recent.empty())
            s.drop(s.recent.back());
        s.entries.clear();
        s.list();
        ++s.generation;
        if (!folders.empty())
            std::fprintf(stderr, "[render] texture replacements: %zu with %zu mod folder(s)\n", s.files.size(), folders.size());
    }

    std::vector<std::string> TextureReplacements::modFolders() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->modFolders;
    }

    std::string TextureReplacements::folder() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->folder;
    }

    bool TextureReplacements::active() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return !m_state->files.empty();
    }

    bool TextureReplacements::rescan()
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->list();
    }

    uint64_t TextureReplacements::generation() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->generation + m_state->derivedGeneration;
    }

    void TextureReplacements::setDerived(Derived derived)
    {
        auto next = derived ? std::make_shared<const Derived>(std::move(derived)) : nullptr;
        std::lock_guard<std::mutex> lock(m_state->mutex);
        ++m_state->derivedGeneration;
        m_state->derived.swap(next); // release the previous callback after unlocking
    }

    std::shared_ptr<const Texture> TextureReplacements::find(const std::shared_ptr<const Texture> &source, bool &loading)
    {
        loading = false;
        State &s = *m_state;
        std::unique_lock<std::mutex> lock(s.mutex);
        if (s.files.empty() || !source || !source->asset || source->width == 0u)
            return nullptr;
        uint64_t identity = s.identityOf(source);
        auto file = s.files.find(identity);
        // By its PCSX2 name when it has no file by identity, or only one in a folder under that one's.
        if (s.pcsx2 != 0u && source->pcsx2 != 0u)
            if (const auto named = s.files.find(source->pcsx2);
                named != s.files.end() && (file == s.files.end() || named->second.layer > file->second.layer))
            {
                file = named;
                identity = source->pcsx2;
            }
        if (file == s.files.end())
        {
            const auto derived = s.derived;
            const bool list = s.listMissing;
            lock.unlock();
            std::shared_ptr<const Texture> made = derived ? (*derived)(source, loading) : nullptr;
            if (list && !made && !loading)
            {
                bool fresh = false;
                {
                    std::lock_guard<std::mutex> again(s.mutex);
                    fresh = s.missing.insert(identity).second;
                    if (fresh && !s.missingFile.empty())
                        if (std::ofstream out(s.missingFile, std::ios::app); out)
                            out << std::hex << std::setw(16) << std::setfill('0') << identity << std::dec << ' ' << source->width << 'x' << source->height
                                << '\n';
                }
                if (fresh && TextureDump::instance().active())
                    TextureDump::instance().note(*source, "no replacement");
            }
            return made;
        }
        const auto found = s.entries.find(identity);
        if (found != s.entries.end())
        {
            State::Entry &e = found->second;
            if (e.status == State::Status::Ready)
            {
                s.recent.splice(s.recent.begin(), s.recent, e.recent);
                ++s.stats.found;
                return e.copy;
            }
            loading = e.status == State::Status::Queued;
            return nullptr;
        }
        s.entries[identity].status = State::Status::Queued;
        s.jobs.push_back(State::Job{identity, s.generation, file->second.path, source, identity == source->pcsx2});
        if (s.workers.empty())
        {
            const unsigned cores = std::max(1u, std::thread::hardware_concurrency());
            for (unsigned i = 0, n = std::clamp(cores / 4u, 1u, 2u); i < n; ++i)
            {
                s.workers.emplace_back([state = m_state] { lowerWorkerPriority(); state->work(); });
                s.workers.back().detach();
            }
        }
        s.wake.notify_one();
        loading = true;
        return nullptr;
    }

    void TextureReplacements::setListMissing(bool on, const std::string &file)
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->listMissing = on;
        m_state->missingFile = file;
    }

    bool TextureReplacements::listMissing() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->listMissing;
    }

    uint64_t TextureReplacements::missing() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->missing.size();
    }

    void TextureReplacements::waitIdle()
    {
        State &s = *m_state;
        std::unique_lock<std::mutex> lock(s.mutex);
        s.idle.wait(lock, [&] { return s.jobs.empty() && s.busy == 0u; });
    }

    void TextureReplacements::setBudget(size_t bytes)
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        m_state->budget = bytes;
        m_state->trim();
    }

    size_t TextureReplacements::budget() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->budget;
    }

    TextureReplacements::Stats TextureReplacements::stats() const
    {
        std::lock_guard<std::mutex> lock(m_state->mutex);
        return m_state->stats;
    }
}
