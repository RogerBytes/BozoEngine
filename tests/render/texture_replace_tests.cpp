// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PNG reader and texture replacements (bozo/render/png_read.h, texture_replace.h), with no GPU: zlib streams made by
// Python's zlib (dynamic and fixed Huffman, stored; all five row filters; RGBA, RGB, grey + alpha, palette + tRNS:
// png_fixtures.h, synthetic images), then replacements read from a temporary folder by the worker threads.
#include "bozo/render/pcsx2_names.h"
#include "bozo/render/png_read.h"
#include "bozo/render/texture_replace.h"

#include "png_fixtures.h"

#include <array>
#include <chrono>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <string>
#include <thread>
#include <vector>

using namespace bozo::render;

namespace
{
    void check(bool ok, const char *what)
    {
        if (!ok)
            throw std::runtime_error(what);
    }

    uint32_t rgba(uint32_t r, uint32_t g, uint32_t b, uint32_t a) { return (r & 255u) | (g & 255u) << 8 | (b & 255u) << 16 | (a & 255u) << 24; }

    void decoded(const uint8_t *data, size_t size, uint32_t (*expected)(uint32_t, uint32_t), const char *what)
    {
        uint32_t w = 0, h = 0;
        std::vector<uint32_t> pixels;
        std::string error;
        if (!decodePng(data, size, w, h, pixels, &error))
            throw std::runtime_error(std::string(what) + ": " + error);
        check(w == 37u && h == 23u && pixels.size() == 37u * 23u, what);
        for (uint32_t y = 0; y < h; ++y)
            for (uint32_t x = 0; x < w; ++x)
                if (pixels[y * w + x] != expected(x, y))
                    throw std::runtime_error(std::string(what) + ": texel " + std::to_string(x) + "," + std::to_string(y));
    }

    // ---- a PNG writer for the replacement folder (stored deflate) ----
    uint32_t crc(const uint8_t *p, size_t n, uint32_t c = 0)
    {
        c = ~c;
        for (size_t i = 0; i < n; ++i)
        {
            c ^= p[i];
            for (int k = 0; k < 8; ++k)
                c = (c & 1u) ? 0xedb88320u ^ (c >> 1) : c >> 1;
        }
        return ~c;
    }
    void be(std::vector<uint8_t> &o, uint32_t v)
    {
        for (int s = 24; s >= 0; s -= 8)
            o.push_back(static_cast<uint8_t>(v >> s));
    }
    void chunk(std::vector<uint8_t> &o, const char *t, const std::vector<uint8_t> &d)
    {
        be(o, static_cast<uint32_t>(d.size()));
        const size_t at = o.size();
        o.insert(o.end(), t, t + 4);
        o.insert(o.end(), d.begin(), d.end());
        be(o, crc(o.data() + at, o.size() - at));
    }
    void writePng(const std::filesystem::path &path, uint32_t w, uint32_t h, const std::vector<uint32_t> &px)
    {
        std::vector<uint8_t> raw;
        for (uint32_t y = 0; y < h; ++y)
        {
            raw.push_back(0);
            for (uint32_t x = 0; x < w; ++x)
                for (int s = 0; s < 32; s += 8)
                    raw.push_back(static_cast<uint8_t>(px[y * w + x] >> s));
        }
        std::vector<uint8_t> z = {0x78, 0x01, 1, static_cast<uint8_t>(raw.size()), static_cast<uint8_t>(raw.size() >> 8),
                                  static_cast<uint8_t>(~raw.size()), static_cast<uint8_t>(~raw.size() >> 8)};
        z.insert(z.end(), raw.begin(), raw.end());
        uint32_t a = 1, b = 0;
        for (uint8_t c : raw)
            a = (a + c) % 65521u, b = (b + a) % 65521u;
        be(z, b << 16 | a);
        std::vector<uint8_t> png = {0x89, 'P', 'N', 'G', '\r', '\n', 0x1a, '\n'}, header;
        be(header, w);
        be(header, h);
        header.insert(header.end(), {8, 6, 0, 0, 0});
        chunk(png, "IHDR", header);
        chunk(png, "IDAT", z);
        chunk(png, "IEND", {});
        std::ofstream(path, std::ios::binary).write(reinterpret_cast<const char *>(png.data()), static_cast<std::streamsize>(png.size()));
    }

    std::shared_ptr<const Texture> asset(uint32_t w, uint32_t h, uint32_t seed, bool isAsset = true)
    {
        auto t = std::make_shared<Texture>();
        t->width = w;
        t->height = h;
        t->asset = isAsset;
        for (uint32_t i = 0; i < w * h; ++i)
            t->rgba.push_back(rgba(i * 13u + seed, i * 7u, seed, 0x80u));
        return t;
    }

    std::string name(uint64_t identity)
    {
        char text[32];
        std::snprintf(text, sizeof(text), "%016llx.png", static_cast<unsigned long long>(identity));
        return text;
    }

    // A DDS file of BC7 blocks (DX10 header), `levels` mip levels of w x h, each block filled with `fill`.
    void writeDds(const std::filesystem::path &path, uint32_t w, uint32_t h, uint32_t levels, uint8_t fill, uint32_t dxgi = 98)
    {
        uint8_t head[148] = {};
        const auto put = [&](size_t at, uint32_t v) { std::memcpy(head + at, &v, 4); };
        std::memcpy(head, "DDS ", 4);
        put(4, 124);
        put(8, 0x1u | 0x2u | 0x4u | 0x1000u | 0x20000u);
        put(12, h);
        put(16, w);
        put(28, levels);
        put(76, 32);
        put(80, 0x4u);
        std::memcpy(head + 84, "DX10", 4);
        put(108, 0x1000u | 0x400000u | 0x8u);
        put(128, dxgi);
        put(132, 3);
        put(140, 1);
        std::ofstream out(path, std::ios::binary);
        out.write(reinterpret_cast<const char *>(head), sizeof(head));
        for (uint32_t n = 0; n < levels; ++n)
        {
            const uint32_t lw = std::max(1u, w >> n), lh = std::max(1u, h >> n);
            const std::vector<char> blocks(((lw + 3u) / 4u) * ((lh + 3u) / 4u) * 16u, static_cast<char>(fill));
            out.write(blocks.data(), static_cast<std::streamsize>(blocks.size()));
        }
    }

    std::shared_ptr<const Texture> waitFor(const std::shared_ptr<const Texture> &source, bool &loading)
    {
        TextureReplacements &r = TextureReplacements::instance();
        std::shared_ptr<const Texture> copy = r.find(source, loading);
        r.waitIdle();
        return copy ? copy : r.find(source, loading);
    }
}

int main()
{
    try
    {
        const auto rgbaExpected = [](uint32_t x, uint32_t y) { return rgba(x * 7 + y * 3, x * y, 255 - x * 5, y * 11 + x); };
        decoded(kRgbaDynamic, sizeof(kRgbaDynamic), rgbaExpected, "RGBA, dynamic Huffman");
        decoded(kRgbaFixed, sizeof(kRgbaFixed), rgbaExpected, "RGBA, fixed Huffman");
        decoded(kRgbaStored, sizeof(kRgbaStored), rgbaExpected, "RGBA, stored");
        decoded(kRgb, sizeof(kRgb), [](uint32_t x, uint32_t y) { return rgba(x * 7 + y * 3, x * y, 255 - x * 5, 255); }, "RGB");
        decoded(kGreyAlpha, sizeof(kGreyAlpha), [](uint32_t x, uint32_t y) { const uint32_t g = (x + y) & 255u; return rgba(g, g, g, x * 9); },
                "grey + alpha");
        decoded(kPalette, sizeof(kPalette),
                [](uint32_t x, uint32_t y)
                {
                    static const uint32_t p[4] = {rgba(10, 20, 30, 0), rgba(40, 50, 60, 128), rgba(70, 80, 90, 255), rgba(100, 110, 120, 255)};
                    return p[(x + y) % 4u];
                },
                "palette + tRNS");
        {
            uint32_t w, h;
            std::vector<uint32_t> px;
            std::vector<uint8_t> broken(kRgbaDynamic, kRgbaDynamic + sizeof(kRgbaDynamic));
            broken.resize(broken.size() / 2);
            check(!decodePng(broken.data(), broken.size(), w, h, px), "a cut file is refused");
            check(!decodePng(kRgb, 7, w, h, px), "no signature is refused");
        }

        // ---- replacements ----
        const std::filesystem::path folder = std::filesystem::temp_directory_path() / "bozo-texture-replace-tests";
        std::filesystem::remove_all(folder);
        std::filesystem::create_directories(folder);
        const auto a = asset(4, 4, 1), b = asset(8, 4, 2), c = asset(4, 4, 3), notAsset = asset(4, 4, 1, false), none = asset(4, 4, 9);
        check(textureIdentity(*a) == textureIdentity(*notAsset) && textureIdentity(*a) != textureIdentity(*c), "identity by content");
        std::vector<uint32_t> big(16 * 16);
        for (uint32_t i = 0; i < big.size(); ++i)
            big[i] = rgba(i, i >> 4, 7, 0x80);
        writePng(folder / name(textureIdentity(*a)), 16, 16, big);                                 // 4x
        writePng(folder / name(textureIdentity(*b)), 8, 4, std::vector<uint32_t>(32, rgba(1, 2, 3, 4))); // the same size
        writePng(folder / name(textureIdentity(*c)), 12, 12, std::vector<uint32_t>(144, 0));          // 3x: refused
        std::ofstream(folder / "readme.txt") << "not a replacement";

        TextureReplacements &r = TextureReplacements::instance();
        check(!r.active(), "inactive before a folder");
        r.setFolder(folder.string());
        check(r.active() && r.stats().files == 3u, "three replacements listed");
        bool loading = false;
        check(!r.find(none, loading) && !loading, "no file: none, not loading");
        check(!r.find(notAsset, loading) && !loading, "not an asset: never replaced");
        unsigned derivedCalls = 0;
        r.setDerived([&](const std::shared_ptr<const Texture> &source, bool &pending) {
            ++derivedCalls;
            check(source == none, "only assets missing a file reach the port");
            return r.find(a, pending);
        });
        check(!r.find(none, loading) && loading, "derived lookup queues its base and reports loading");
        r.waitIdle();
        std::shared_ptr<const Texture> copy = r.find(none, loading);
        check(copy && !loading && r.find(a, loading) == copy, "the port can reuse a loaded replacement");
        check(!r.find(notAsset, loading) && !loading && derivedCalls == 2, "files and non-assets bypass the port");
        check(copy && !loading && copy->width == 16u && copy->height == 16u && copy->rgba == big && copy->asset, "4x replacement read");
        check(copy->levels.size() == 2u && copy->levels[0].size() == 64u && copy->levels[1] == a->rgba, "levels: halved, then the texture's own");
        check(copy->levels[0][0] == rgba((0 + 1 + 16 + 17 + 2) / 4, (0 + 0 + 1 + 1 + 2) / 4, 7, 0x80), "a halved texel is the mean of four");
        const auto same = waitFor(b, loading);
        check(same && same->width == 8u && same->levels.empty() && same->rgba[0] == rgba(1, 2, 3, 4), "same-size replacement");
        check(!waitFor(c, loading) && !loading && r.stats().refused == 1u, "3x refused, not retried");
        check(derivedCalls == 2, "a refused file still takes precedence");
        const auto withHook = r.generation();
        r.setDerived({});
        check(r.generation() != withHook, "removing the hook invalidates GPU copies");
        check(!r.find(none, loading) && !loading, "unregister restores the missing-file behavior");
        const uint64_t generation = r.generation();
        check(!r.rescan() && r.generation() == generation, "an unchanged folder");
        std::this_thread::sleep_for(std::chrono::milliseconds(20));
        big[0] = rgba(200, 0, 0, 0x80);
        writePng(folder / name(textureIdentity(*a)), 16, 16, big);
        std::filesystem::last_write_time(folder / name(textureIdentity(*a)),
                                         std::filesystem::last_write_time(folder / name(textureIdentity(*a))) + std::chrono::seconds(2));
        check(r.rescan() && r.generation() != generation, "a changed file is seen");
        copy = waitFor(a, loading);
        check(copy && copy->rgba[0] == rgba(200, 0, 0, 0x80), "the changed file is read again");
        std::filesystem::remove(folder / name(textureIdentity(*b)));
        check(r.rescan() && !r.find(b, loading) && !loading, "a removed file is no replacement");
        // ---- DDS (BC7) ----
        {
            const auto d = asset(4, 4, 21), e = asset(8, 8, 22), f = asset(4, 4, 23), g = asset(4, 4, 24);
            const auto stem = [&](const std::shared_ptr<const Texture> &t) { return name(textureIdentity(*t)).substr(0, 16); };
            writeDds(folder / (stem(d) + ".dds"), 16, 16, 5, 0x40);                                   // 4x, whole chain
            writePng(folder / (stem(d) + ".png"), 16, 16, big);                                        // the DDS wins
            writeDds(folder / (stem(e) + ".dds"), 16, 16, 1, 0x40);                                   // no chain: decoded
            writeDds(folder / (stem(f) + ".dds"), 16, 16, 5, 0x40, 95);                               // BC6H: refused
            writeDds(folder / (stem(g) + ".dds"), 12, 12, 4, 0x40);                                   // 3x: refused
            check(r.rescan(), "DDS files seen");
            const auto copyD = waitFor(d, loading);
            check(copyD && copyD->compressedFormat == 0x8E8Cu && copyD->width == 16u && copyD->height == 16u && copyD->rgba.empty() &&
                      copyD->levels.empty() && copyD->blocks.size() == 5u && copyD->blocks[0].size() == 256u && copyD->blocks[2].size() == 16u &&
                      copyD->blocks[4].size() == 16u && copyD->blocks[0][0] == 0x40,
                  "a BC7 DDS read over the PNG, its whole chain");
            check(textureBytes(*copyD) == 256u + 64u + 16u + 16u + 16u, "its bytes");
            const auto copyE = waitFor(e, loading);
            check(copyE && copyE->compressedFormat == 0u && copyE->blocks.empty() && copyE->rgba.size() == 256u && copyE->levels.size() == 1u &&
                      copyE->levels[0] == e->rgba,
                  "a BC7 DDS without its chain: decoded, its levels made as a PNG's");
            const uint64_t before = r.stats().refused;
            check(!waitFor(f, loading) && !waitFor(g, loading) && r.stats().refused == before + 2u, "a DDS of another format, or 3x: refused");
            const uint64_t refused = before - 1u; // the count below is from e, f and g
            // A header that claims a huge image (its whole chain, no data): refused, the game goes on.
            const auto huge = asset(4, 4, 25), wide = asset(4, 4, 26);
            const auto claim = [&](const std::shared_ptr<const Texture> &t, uint32_t w, uint32_t h, uint32_t levels) {
                const auto path = folder / (stem(t) + ".dds");
                writeDds(path, 4, 4, 0, 0);
                std::fstream file(path, std::ios::binary | std::ios::in | std::ios::out);
                for (const auto &[at, v] : {std::pair<int, uint32_t>{12, h}, {16, w}, {28, levels}})
                    file.seekp(at), file.write(reinterpret_cast<const char *>(&v), 4);
            };
            claim(huge, 0xFFFFFFF0u, 0xFFFFFFF0u, 32);
            claim(wide, 0x80000000u, 4, 32);
            check(r.rescan(), "the huge ones seen");
            check(!waitFor(huge, loading) && !waitFor(wide, loading) && r.stats().refused == refused + 5u,
                  "a DDS that claims a huge image: refused");
        }
        // ---- a replacement saved without the texture's alpha takes it back; any other alpha stays the file's ----
        {
            const auto flat = [&](uint32_t seed, uint32_t alpha) {
                auto t = std::make_shared<Texture>(*asset(4, 4, seed));
                for (uint32_t &c : t->rgba)
                    c = (c & 0xffffffu) | alpha << 24;
                return std::shared_ptr<const Texture>(t);
            };
            const auto lost = flat(41, 0x3f), own = flat(42, 0x3f), solid = flat(43, 0x80);
            auto varied = std::make_shared<Texture>(*flat(44, 0x3f));
            varied->rgba[5] |= 0xff000000u;
            const std::shared_ptr<const Texture> mixed = varied;
            const auto file = [&](const std::shared_ptr<const Texture> &t, uint32_t alpha) {
                writePng(folder / name(textureIdentity(*t)), 8, 8, std::vector<uint32_t>(64, rgba(9, 8, 7, alpha)));
            };
            file(lost, 0x80);
            file(own, 0x20);
            file(solid, 0x80);
            file(mixed, 0x80);
            check(r.rescan(), "their files found");
            const auto all = [&](const std::shared_ptr<const Texture> &t, uint32_t alpha) {
                const auto copy = waitFor(t, loading);
                return copy && copy->rgba == std::vector<uint32_t>(64, rgba(9, 8, 7, alpha));
            };
            check(all(lost, 0x3f), "opaque over one lower alpha: the texture's");
            check(all(own, 0x20), "another alpha: the file's");
            check(all(solid, 0x80) && all(mixed, 0x80), "an opaque texture, or one of several alphas: the file's");

            // ---- alpha rounded down to 0 where the texture is faint but not 0 ----
            // 8 x 8: alpha 5 on the left half, 0x60 on the right, one texel (2, 3) at 0.
            auto faint = std::make_shared<Texture>(*asset(8, 8, 45));
            for (uint32_t i = 0; i < 64u; ++i)
                faint->rgba[i] = (faint->rgba[i] & 0xffffffu) | (i == 26u ? 0u : i % 8u < 4u ? 5u : 0x60u) << 24;
            auto blanked = std::make_shared<Texture>(*faint);
            blanked->rgba[0] ^= 1u;
            const std::shared_ptr<const Texture> holes = faint, blank = blanked;
            std::vector<uint32_t> picture(256, rgba(9, 8, 7, 0));
            picture[0] = rgba(9, 8, 7, 0x40);
            writePng(folder / name(textureIdentity(*holes)), 16, 16, picture);
            writePng(folder / name(textureIdentity(*blank)), 16, 16, std::vector<uint32_t>(256, rgba(9, 8, 7, 0)));
            check(r.rescan(), "their files found");
            const auto copy = waitFor(holes, loading);
            check(copy != nullptr, "read");
            const auto alphaAt = [&](uint32_t x, uint32_t y) { return copy->rgba[y * 16u + x] >> 24; };
            check(alphaAt(0, 0) == 0x40u, "an alpha over 0: the file's");
            check(alphaAt(3, 14) == 5u && alphaAt(7, 15) == 5u, "0 where the texture is faint: its lowest alpha there");
            check(alphaAt(5, 6) == 0u && alphaAt(3, 5) == 0u, "0 at and beside the texture's own 0: kept");
            check(alphaAt(11, 14) == 0u, "0 where the texture is not faint: the file's own hole");
            const auto empty = waitFor(blank, loading);
            check(empty && empty->rgba[255] >> 24 == 0u, "a picture blanked on purpose stays blank");
        }
        // ---- a pack made for PCSX2: its names, its folders, its DDS formats ----
        {
            const auto known = [&](uint32_t seed, uint64_t texture) {
                auto t = std::make_shared<Texture>(*asset(4, 4, seed));
                Pcsx2Name n;
                n.texture = texture, n.palette = 0xcdu, n.format = 0x1dd4u;
                t->pcsx2 = n.key();
                return std::pair<std::shared_ptr<const Texture>, std::string>(t, n.text());
            };
            const auto [p, pName] = known(51, 0x111);
            const auto [q, qName] = known(52, 0x222);
            const auto [s, sName] = known(53, 0x333);
            const auto [u, uName] = known(54, 0x444);
            const auto [v, vName] = known(55, 0x555);
            const std::filesystem::path deep = folder / "SCES-53931" / "replacements" / "walls", dumps = folder / "SCES-53931" / "dumps";
            std::filesystem::create_directories(deep);
            std::filesystem::create_directories(dumps);
            const auto plain = [&](uint32_t red) { return std::vector<uint32_t>(64, rgba(red, 0, 0, 0x80)); };
            writePng(deep / (pName + ".png"), 8, 8, plain(1));
            writePng(deep / (qName + ".png"), 8, 8, plain(2));
            writePng(folder / (qName + ".png"), 8, 8, plain(3));                       // nearer the top
            writePng(deep / (sName + ".png"), 8, 8, plain(4));
            writePng(folder / name(textureIdentity(*s)), 8, 8, plain(5));              // the identity first
            writePng(dumps / (uName + ".png"), 4, 4, std::vector<uint32_t>(16, 0));    // PCSX2's own dump
            writePng(deep / (pName + "-mip1.png"), 4, 4, std::vector<uint32_t>(16, 0)); // a mip level of its own: not used
            // 32-bit BGRA, as image tools save it
            {
                uint8_t head[128] = {};
                const auto put = [&](size_t at, uint32_t value) { std::memcpy(head + at, &value, 4); };
                std::memcpy(head, "DDS ", 4);
                put(4, 124), put(12, 8), put(16, 8), put(76, 32), put(80, 0x41), put(88, 32);
                put(92, 0xff0000u), put(96, 0xff00u), put(100, 0xffu), put(104, 0xff000000u);
                std::ofstream out(deep / (vName + ".dds"), std::ios::binary);
                out.write(reinterpret_cast<const char *>(head), 128);
                const std::vector<uint32_t> texels(64, 0x80112233u);
                out.write(reinterpret_cast<const char *>(texels.data()), 256);
            }
            check(r.rescan(), "the pack's files seen");
            const auto red = [&](const std::shared_ptr<const Texture> &t) {
                const auto copy = waitFor(t, loading);
                return copy ? static_cast<int>(copy->rgba[0] & 0xffu) : -1;
            };
            check(red(p) == 1, "found by its PCSX2 name, in a subfolder");
            const auto own = r.find(p, loading);
            check(own && own->levels.size() == 1u && own->levels[0] == std::vector<uint32_t>(16, rgba(1, 0, 0, 0x80)),
                  "its picture at the texture's own size too, not the texture's");
            check(red(q) == 3, "of two, the one nearer the top");
            check(red(s) == 5, "a name by identity before a PCSX2 name");
            check(red(u) == -1 && !loading, "PCSX2's own dumps are not replacements");
            const auto direct = waitFor(v, loading);
            check(direct && direct->rgba[0] == rgba(0x11, 0x22, 0x33, 0x80), "a DDS of 32-bit colours");
            auto unnamed = std::make_shared<Texture>(*p);
            unnamed->pcsx2 = 0;
            unnamed->rgba[0] ^= 1u;
            check(!r.find(unnamed, loading) && !loading, "a texture whose PCSX2 name is not known: none");
        }
        // ---- the textures drawn without a replacement, listed (the settings window's Debug tab) ----
        {
            const std::filesystem::path list = folder / "missing.txt";
            const auto m = asset(4, 4, 31);
            check(!r.find(m, loading) && !loading && r.missing() == 0u, "not listed while off");
            r.setListMissing(true, list.string());
            check(r.listMissing() && !r.find(m, loading) && !loading && !r.find(m, loading) && r.missing() == 1u,
                  "a texture without a file counted once");
            check(!r.find(notAsset, loading) && r.missing() == 1u, "not an asset: not counted");
            const auto replaced = waitFor(a, loading);
            check(replaced && r.missing() == 1u, "a replaced texture is not counted");
            std::ifstream in(list);
            std::string line;
            check(std::getline(in, line) && line == name(textureIdentity(*m)).substr(0, 16) + " 4x4" && !std::getline(in, line),
                  "its line: identity and size");
            r.setListMissing(false);
            check(!r.find(asset(4, 4, 32), loading) && r.missing() == 1u && !r.listMissing(), "off again: not counted");
        }
        // ---- mod folders over the pack: the last folder holding a texture's file wins ----
        {
            const std::filesystem::path modA = folder / "mod-a", modB = folder / "mod-b";
            std::filesystem::create_directories(modA);
            std::filesystem::create_directories(modB);
            const auto m = asset(4, 4, 41), only = asset(4, 4, 42), packOnly = asset(4, 4, 43);
            writePng(folder / name(textureIdentity(*packOnly)), 4, 4, std::vector<uint32_t>(16, rgba(50, 0, 0, 0x80)));
            writePng(modA / name(textureIdentity(*a)), 4, 4, std::vector<uint32_t>(16, rgba(10, 0, 0, 0x80)));   // over the pack's
            writePng(modA / name(textureIdentity(*m)), 4, 4, std::vector<uint32_t>(16, rgba(20, 0, 0, 0x80)));
            writePng(modB / name(textureIdentity(*m)), 8, 8, std::vector<uint32_t>(64, rgba(30, 0, 0, 0x80)));   // over mod-a's
            writePng(modB / name(textureIdentity(*only)), 4, 4, std::vector<uint32_t>(16, rgba(40, 0, 0, 0x80)));
            const uint64_t before = r.generation();
            r.setModFolders({modA.string(), modB.string()});
            check(r.generation() != before && r.modFolders().size() == 2u, "mod folders set");
            auto got = waitFor(a, loading);
            check(got && got->width == 4u && got->rgba[0] == rgba(10, 0, 0, 0x80), "a mod's file over the pack's");
            got = waitFor(m, loading);
            check(got && got->width == 8u && got->rgba[0] == rgba(30, 0, 0, 0x80), "the later mod's file over the earlier's");
            got = waitFor(packOnly, loading);
            check(got && got->rgba[0] == rgba(50, 0, 0, 0x80), "the pack's own where no mod has a file");
            {
                // Named as PCSX2 names it in a mod, by its identity in the pack: still the mod's.
                Pcsx2Name n;
                n.texture = 0x1234u;
                auto t = std::make_shared<Texture>(*asset(4, 4, 44));
                t->pcsx2 = n.key();
                writePng(folder / name(textureIdentity(*t)), 4, 4, std::vector<uint32_t>(16, rgba(60, 0, 0, 0x80)));
                writePng(modA / (n.text() + ".png"), 4, 4, std::vector<uint32_t>(16, rgba(70, 0, 0, 0x80)));
                r.rescan();
                got = waitFor(t, loading);
                check(got && got->rgba[0] == rgba(70, 0, 0, 0x80), "a mod's PCSX2 name over the pack's identity");
            }
            r.setModFolders({modB.string(), modA.string()});
            got = waitFor(m, loading);
            check(got && got->width == 4u && got->rgba[0] == rgba(20, 0, 0, 0x80), "the order given decides");
            r.setFolder("");
            got = waitFor(only, loading);
            check(r.active() && got && got->rgba[0] == rgba(40, 0, 0, 0x80) && r.modFolders().size() == 2u,
                  "the pack turned off: the mods kept");
            check(!r.find(packOnly, loading) && !loading, "the pack's files gone with it");
            r.setFolder(folder.string());
            r.setModFolders({});
            got = waitFor(a, loading);
            check(got && got->width == 16u && r.modFolders().empty(), "no mod folders: the pack's own again");
        }
        r.setFolder("");
        check(!r.active() && !r.find(a, loading), "off with no folder");
        std::filesystem::remove_all(folder);
        std::puts("png reader (dynamic/fixed/stored, 5 filters, 5 colour types) and texture replacements (4x levels, same size, refusal, non-assets, rescan, DDS, PCSX2 packs, the missing ones listed, mod folders in order) passed");
        return 0;
    }
    catch (const std::exception &e)
    {
        std::fprintf(stderr, "texture replacement tests failed: %s\n", e.what());
        return 1;
    }
}
