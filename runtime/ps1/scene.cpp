// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The PS1 target's GL picture (bozo/ps1/scene.h): libgpu's primitives, as the soft backend parses them, recorded as
// the engine renderer's draws for the display buffer they land in.
//
// - Positions are picture memory pixels: the renderer's screen is the displayed area there, drawn at the window's
//   resolution. A pixel's centre (x + 0.5) samples a primitive as the soft backend's integer point x does, so at 1x
//   the two cover the same pixels (but for the hardware's own edge rules on slanted edges).
// - Textures are 256 x 256 RGBA images decoded from picture memory as it is when the primitive is drawn: the page at
//   its colour depth, through its CLUT and the texture window. Colour 0 is transparent (alpha 0); the rest is opaque
//   (alpha 0x80) and drawn with an alpha test. A semi-transparent primitive is drawn twice: its texels without the
//   semi-transparency bit opaque, then those with it blended. A decode is kept until picture memory under its page or
//   CLUT changes.
// - Semi-transparency (psx-spx "GPU Semi-Transparency"): B/2 + F/2, B + F, B - F, B + F/4, as the GS's blend
//   (A - B) * C + D with C fixed.
// - Not reproduced: the mask bit (set and check), dithering, the 24-bit display (shown by the soft picture).
#include "bozo/ps1/scene.h"
#include "internal.h"

#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <unordered_map>

bool g_sceneOn = false;

namespace
{
    using bozo::ps1::SceneDraw;
    using bozo::ps1::SceneFrame;
    using bozo::render::Material;
    using bozo::render::Texture;
    using bozo::render::Vertex;

    // Picture memory in cells of 64 x 16 pixels, each with the stamp of its last write: a decoded page is current while
    // no cell under its page or CLUT has a newer stamp.
    constexpr int kCellW = 64, kCellH = 16, kCellsX = 1024 / kCellW, kCellsY = 512 / kCellH;
    uint64_t g_cells[kCellsY][kCellsX] = {};
    uint64_t g_stamp = 1;

    void markCells(int x0, int y0, int x1, int y1) // inclusive, clamped to picture memory
    {
        x0 = std::clamp(x0, 0, 1023);
        x1 = std::clamp(x1, 0, 1023);
        y0 = std::clamp(y0, 0, 511);
        y1 = std::clamp(y1, 0, 511);
        if (x1 < x0 || y1 < y0) return;
        ++g_stamp;
        for (int cy = y0 / kCellH; cy <= y1 / kCellH; ++cy)
            for (int cx = x0 / kCellW; cx <= x1 / kCellW; ++cx) g_cells[cy][cx] = g_stamp;
    }

    uint64_t newest(int x0, int y0, int w, int h) // the newest stamp under a rectangle (wrapping as picture memory)
    {
        uint64_t s = 0;
        for (int cy = y0 / kCellH; cy <= (y0 + h - 1) / kCellH; ++cy)
            for (int cx = x0 / kCellW; cx <= (x0 + w - 1) / kCellW; ++cx)
                s = std::max(s, g_cells[cy % kCellsY][cx % kCellsX]);
        return s;
    }

    uint32_t rgba15(uint16_t c) // 5-bit channels widened to 8, alpha 0x80
    {
        const uint32_t r = c & 31, g = (c >> 5) & 31, b = (c >> 10) & 31;
        return ((r << 3) | (r >> 2)) | (((g << 3) | (g >> 2)) << 8) | (((b << 3) | (b >> 2)) << 16) | 0x80000000u;
    }

    uint64_t g_textureVersion = 0;
    bozo::ps1::SceneStats g_stats;

    std::shared_ptr<Texture> newTexture(uint32_t w, uint32_t h)
    {
        auto t = std::make_shared<Texture>();
        t->width = w;
        t->height = h;
        t->rgba.resize(static_cast<size_t>(w) * h);
        t->version = ++g_textureVersion;
        t->key = t->version;
        return t;
    }

    // Decoded pages: (page, CLUT, window, variant) -> the decode and the newest stamp it saw.
    // Variant 0: every non-zero texel; 1: those without the semi-transparency bit; 2: those with it.
    struct Decoded
    {
        std::shared_ptr<const Texture> texture;
        uint64_t stamp = 0;
    };
    std::unordered_map<uint64_t, Decoded> g_decoded;

    std::shared_ptr<const Texture> page(uint32_t page, uint32_t clut, uint32_t window, int variant)
    {
        const uint32_t depth = std::min<uint32_t>((page >> 7) & 3, 2);
        const int bx = static_cast<int>(page & 15) * 64, by = static_cast<int>((page >> 4) & 1) * 256;
        const int cx = static_cast<int>(clut & 0x3F) * 16, cy = static_cast<int>((clut >> 6) & 0x1FF);
        const int pageW = depth == 0 ? 64 : depth == 1 ? 128 : 256;
        uint64_t stamp = newest(bx, by, pageW, 256);
        if (depth < 2) stamp = std::max(stamp, newest(cx, cy, depth == 0 ? 16 : 256, 1));
        const uint64_t key = (static_cast<uint64_t>(page & 0x19F)) | (static_cast<uint64_t>(depth < 2 ? clut & 0x7FFF : 0) << 9) |
                             (static_cast<uint64_t>(window & 0xFFFFF) << 24) | (static_cast<uint64_t>(variant) << 44);
        auto found = g_decoded.find(key);
        if (found != g_decoded.end() && found->second.stamp == stamp) return found->second.texture;
        if (g_decoded.size() > 1024) g_decoded.clear();

        const uint16_t *vram = gpu_vram();
        const uint32_t maskX = window & 31, maskY = (window >> 5) & 31, offX = (window >> 10) & 31, offY = (window >> 15) & 31;
        auto t = newTexture(256, 256);
        t->key = key | (1ull << 62); // its GPU copy's slot (Material::tex0): one per page, CLUT, window and variant
        for (int v = 0; v < 256; ++v)
            for (int u = 0; u < 256; ++u)
            {
                const int tu = (u & ~static_cast<int>(maskX * 8)) | static_cast<int>((offX & maskX) * 8);
                const int tv = (v & ~static_cast<int>(maskY * 8)) | static_cast<int>((offY & maskY) * 8);
                const uint16_t *row = vram + static_cast<size_t>((by + tv) & 511) * 1024;
                uint16_t c;
                if (depth == 0)
                    c = vram[static_cast<size_t>(cy & 511) * 1024 + ((cx + ((row[(bx + tu / 4) & 1023] >> ((tu & 3) * 4)) & 15)) & 1023)];
                else if (depth == 1)
                    c = vram[static_cast<size_t>(cy & 511) * 1024 + ((cx + ((row[(bx + tu / 2) & 1023] >> ((tu & 1) * 8)) & 0xFF)) & 1023)];
                else
                    c = row[(bx + tu) & 1023];
                const bool shown = c != 0 && (variant == 0 || (variant == 1) == !(c & 0x8000));
                t->rgba[static_cast<size_t>(v) * 256 + u] = shown ? rgba15(c) : 0u;
            }
        ++g_stats.decodes;
        g_decoded[key] = Decoded{t, stamp};
        return t;
    }

    // A display buffer: an area shown at some time, with what was drawn into it since.
    struct Buffer
    {
        int x = 0, y = 0, w = 0, h = 0;
        bool active = false;  // a backdrop taken, draws following it
        bool written = false; // a non-primitive write since: fold before going on
        bool drawnShown = false;
        int shownFrames = 0;  // VBlanks in a row it was drawn into while shown
        size_t vertices = 0;
        uint64_t used = 0;
        std::vector<SceneDraw> draws; // draws[0]: the backdrop
    };
    std::vector<Buffer> g_buffers;
    int g_shown = -1;
    uint64_t g_use = 0;
    constexpr size_t kMostVertices = 300000; // a buffer drawn into for long without being shown again: folded

    bool overlaps(const Buffer &b, int x0, int y0, int x1, int y1) // inclusive
    {
        return x0 < b.x + b.w && x1 >= b.x && y0 < b.y + b.h && y1 >= b.y;
    }

    // The buffer's backdrop: its pixels now, drawn first and opaque.
    void begin(Buffer &b)
    {
        auto t = newTexture(static_cast<uint32_t>(b.w), static_cast<uint32_t>(b.h));
        t->key = (1ull << 63) | static_cast<uint64_t>(&b - g_buffers.data()); // a slot per buffer
        const uint16_t *vram = gpu_vram();
        for (int y = 0; y < b.h; ++y)
            for (int x = 0; x < b.w; ++x)
                t->rgba[static_cast<size_t>(y) * b.w + x] = rgba15(vram[static_cast<size_t>((b.y + y) & 511) * 1024 + ((b.x + x) & 1023)]);
        SceneDraw d;
        d.material.textured = true;
        d.material.blend = Material::Blend::Opaque;
        d.material.nearest = true;
        d.material.depthTest = false;
        d.material.depthWrite = false;
        d.material.clampU = d.material.clampV = true;
        d.material.tex0 = t->key;
        d.texture = std::move(t);
        const float x0 = static_cast<float>(b.x), y0 = static_cast<float>(b.y), x1 = x0 + b.w, y1 = y0 + b.h;
        const Vertex corner[4] = {{x0, y0, 0, 0, 0, 0x80808080u}, {x1, y0, 0, 1, 0, 0x80808080u},
                                  {x0, y1, 0, 0, 1, 0x80808080u}, {x1, y1, 0, 1, 1, 0x80808080u}};
        d.vertices = {corner[0], corner[1], corner[2], corner[1], corner[3], corner[2]};
        if (b.active && b.draws.size() > 1) ++g_stats.folds;
        b.draws.clear();
        b.draws.push_back(std::move(d));
        b.vertices = 6;
        b.active = true;
        b.written = false;
    }

    void reset(Buffer &b)
    {
        b.active = b.written = b.drawnShown = false;
        b.shownFrames = 0;
        b.draws.clear();
        b.vertices = 0;
    }

    // The shown buffer, found or made for the display area now (at most 8 kept: the least used goes).
    int shownBuffer()
    {
        int x, y, w, h;
        bool rgb24;
        gpu_display_rect(x, y, w, h, rgb24);
        for (size_t i = 0; i < g_buffers.size(); ++i)
            if (g_buffers[i].x == x && g_buffers[i].y == y && g_buffers[i].w == w && g_buffers[i].h == h) return static_cast<int>(i);
        Buffer b;
        b.x = x;
        b.y = y;
        b.w = w;
        b.h = h;
        if (g_buffers.size() < 8)
        {
            g_buffers.push_back(std::move(b));
            return static_cast<int>(g_buffers.size() - 1);
        }
        size_t oldest = g_shown == 0 ? 1 : 0;
        for (size_t i = 0; i < g_buffers.size(); ++i)
            if (static_cast<int>(i) != g_shown && g_buffers[i].used < g_buffers[oldest].used) oldest = i;
        g_buffers[oldest] = std::move(b);
        return static_cast<int>(oldest);
    }

    // The draw's blend from E1's semi-transparency mode (psx-spx): B/2 + F/2, B + F, B - F, B + F/4.
    void semiBlend(Material &m, uint32_t mode)
    {
        m.gsBlend = true;
        switch (mode & 3)
        {
        case 0: m.blendA = 0; m.blendB = 1; m.blendC = 2; m.blendD = 1; m.blendFix = 0x40; break; // (F - B) / 2 + B
        case 1: m.blendA = 0; m.blendB = 2; m.blendC = 2; m.blendD = 1; m.blendFix = 0x80; break; // F + B
        case 2: m.blendA = 1; m.blendB = 0; m.blendC = 2; m.blendD = 2; m.blendFix = 0x80; break; // B - F
        default: m.blendA = 0; m.blendB = 2; m.blendC = 2; m.blendD = 1; m.blendFix = 0x20; break; // F / 4 + B
        }
    }

    bool sameState(const SceneDraw &a, const Material &m, const std::shared_ptr<const Texture> &t, const float clip[4])
    {
        return a.texture == t && std::memcmp(a.clip, clip, sizeof a.clip) == 0 && a.material.textured == m.textured &&
               a.material.lines == m.lines && a.material.blend == m.blend && a.material.gsBlend == m.gsBlend &&
               a.material.blendA == m.blendA && a.material.blendB == m.blendB && a.material.blendC == m.blendC &&
               a.material.blendD == m.blendD && a.material.blendFix == m.blendFix && a.material.alphaTest == m.alphaTest &&
               a.material.directColour == m.directColour;
    }

    void add(Buffer &b, const Material &m, const std::shared_ptr<const Texture> &t, const float clip[4], const Vertex *v, size_t n)
    {
        // A semi-transparent draw is not merged with the one before (each blends over what is drawn before it).
        if (!m.gsBlend && b.draws.size() > 1 && sameState(b.draws.back(), m, t, clip))
            b.draws.back().vertices.insert(b.draws.back().vertices.end(), v, v + n);
        else
        {
            SceneDraw d;
            d.material = m;
            d.material.tex0 = t ? t->key : 0;
            d.texture = t;
            std::memcpy(d.clip, clip, sizeof d.clip);
            d.vertices.assign(v, v + n);
            b.draws.push_back(std::move(d));
        }
        b.vertices += n;
    }

    uint32_t colour(const GpuVertex &v, bool textured, bool raw)
    {
        if (raw) return 0x80808080u;
        (void)textured;
        return static_cast<uint32_t>(v.r) | (static_cast<uint32_t>(v.g) << 8) | (static_cast<uint32_t>(v.b) << 16) | 0x80000000u;
    }
}

void scene_primitive(const GpuPrimitive &p)
{
    // its pixels: the bounding box in the drawing area
    int x0 = 1 << 20, y0 = 1 << 20, x1 = -(1 << 20), y1 = -(1 << 20);
    for (int k = 0; k < p.count; ++k)
    {
        x0 = std::min(x0, p.v[k].x);
        y0 = std::min(y0, p.v[k].y);
        x1 = std::max(x1, p.v[k].x + (p.kind == GpuPrimitive::Rect ? p.w - 1 : 0));
        y1 = std::max(y1, p.v[k].y + (p.kind == GpuPrimitive::Rect ? p.h - 1 : 0));
    }
    x0 = std::max(x0, p.clip[0]);
    y0 = std::max(y0, p.clip[1]);
    x1 = std::min(x1, p.clip[2]);
    y1 = std::min(y1, p.clip[3]);
    if (x1 < x0 || y1 < y0) return;
    ++g_stats.primitives;

    // Every buffer it lands in records it, after the backdrop of what was there before it.
    std::vector<Buffer *> into;
    for (Buffer &b : g_buffers)
        if (overlaps(b, x0, y0, x1, y1)) into.push_back(&b);
    markCells(x0, y0, x1, y1);
    if (into.empty()) return;
    for (Buffer *b : into)
        if (!b->active || b->written) begin(*b);

    const float clip[4] = {static_cast<float>(p.clip[0]), static_cast<float>(p.clip[1]), static_cast<float>(p.clip[2] + 1),
                           static_cast<float>(p.clip[3] + 1)};
    Material m;
    m.depthTest = false;
    m.depthWrite = false;
    m.nearest = true;
    m.textured = p.textured;
    m.directColour = !p.textured;
    m.blend = Material::Blend::Opaque;
    m.lines = p.kind == GpuPrimitive::Line;
    if (p.textured)
    {
        m.alphaTest = true;
        m.alphaFunc = Material::AlphaFunc::Greater;
        m.alphaRef = 0;
    }

    Vertex v[6];
    size_t n = 0;
    auto at = [&](const GpuVertex &g, float x, float y, float u, float w, bool flat)
    {
        // The hardware samples each pixel at its integer point and GL at its centre: half a pixel to the right and
        // down puts GL's centres on the hardware's points, so the draws line up with the backdrop and pick the same
        // texels.
        Vertex o;
        o.x = x + 0.5f;
        o.y = y + 0.5f;
        o.u = u / 256.0f;
        o.v = w / 256.0f;
        o.rgba = colour(flat ? p.v[0] : g, p.textured, p.raw);
        return o;
    };
    const bool flat = !p.gouraud;
    // The hardware draws no triangle 1024 pixels wide or 512 high or more, nor such a line (psx-spx "GPU Render
    // Polygon Commands"): the soft backend skips them too.
    auto tooLarge = [](const GpuVertex &a, const GpuVertex &b, const GpuVertex &c)
    {
        return std::max({a.x, b.x, c.x}) - std::min({a.x, b.x, c.x}) >= 1024 ||
               std::max({a.y, b.y, c.y}) - std::min({a.y, b.y, c.y}) >= 512;
    };
    if (p.kind == GpuPrimitive::Polygon)
    {
        Vertex q[4];
        for (int k = 0; k < p.count; ++k)
            q[k] = at(p.v[k], static_cast<float>(p.v[k].x), static_cast<float>(p.v[k].y), p.v[k].u, p.v[k].v, flat);
        if (!tooLarge(p.v[0], p.v[1], p.v[2]))
        {
            v[n++] = q[0];
            v[n++] = q[1];
            v[n++] = q[2];
        }
        if (p.count == 4 && !tooLarge(p.v[1], p.v[2], p.v[3]))
        {
            v[n++] = q[1];
            v[n++] = q[2];
            v[n++] = q[3];
        }
        if (n == 0) return;
    }
    else if (p.kind == GpuPrimitive::Line)
    {
        if (tooLarge(p.v[0], p.v[1], p.v[1])) return;
        for (int k = 0; k < 2; ++k)
            v[n++] = at(p.v[k], p.v[k].x + 0.5f, p.v[k].y + 0.5f, 0, 0, flat);
    }
    else
    {
        const GpuVertex &c = p.v[0];
        const float rx0 = static_cast<float>(c.x), ry0 = static_cast<float>(c.y), rx1 = rx0 + p.w, ry1 = ry0 + p.h;
        const float u0 = c.u, v0 = c.v, u1 = u0 + p.w, v1 = v0 + p.h;
        const Vertex q[4] = {at(c, rx0, ry0, u0, v0, true), at(c, rx1, ry0, u1, v0, true), at(c, rx0, ry1, u0, v1, true),
                             at(c, rx1, ry1, u1, v1, true)};
        v[n++] = q[0];
        v[n++] = q[1];
        v[n++] = q[2];
        v[n++] = q[1];
        v[n++] = q[3];
        v[n++] = q[2];
    }

    const uint32_t mode = (p.page >> 5) & 3;
    for (Buffer *b : into)
    {
        if (p.textured && p.semi)
        {
            // its plain texels opaque, then its semi-transparent ones blended
            add(*b, m, page(p.page, p.clut, p.window, 1), clip, v, n);
            Material s = m;
            semiBlend(s, mode);
            add(*b, s, page(p.page, p.clut, p.window, 2), clip, v, n);
        }
        else if (p.textured)
            add(*b, m, page(p.page, p.clut, p.window, 0), clip, v, n);
        else if (p.semi)
        {
            Material s = m;
            semiBlend(s, mode);
            add(*b, s, nullptr, clip, v, n);
        }
        else
            add(*b, m, nullptr, clip, v, n);
        if (g_shown >= 0 && b == &g_buffers[static_cast<size_t>(g_shown)]) b->drawnShown = true;
        if (b->vertices > kMostVertices) b->written = true; // folded at its next use
    }
}

void scene_written(int x, int y, int w, int h)
{
    if (w <= 0 || h <= 0) return;
    markCells(x, y, x + w - 1, y + h - 1);
    for (Buffer &b : g_buffers)
        if (b.active && overlaps(b, x, y, x + w - 1, y + h - 1)) b.written = true;
}

void scene_display()
{
    const int shown = shownBuffer();
    if (shown != g_shown)
    {
        // The buffer no longer shown is drawn anew: its draws start over from its next backdrop.
        if (g_shown >= 0 && static_cast<size_t>(g_shown) < g_buffers.size()) reset(g_buffers[static_cast<size_t>(g_shown)]);
        g_shown = shown;
        g_buffers[static_cast<size_t>(shown)].shownFrames = 0;
        g_buffers[static_cast<size_t>(shown)].drawnShown = false;
    }
}

// PS1_SCENEDUMP (runtime.cpp): the shown buffer's draws as text and their textures as raw RGBA, into a scratch folder,
// for checking what the renderer is given against the soft picture.
void scene_dump(const char *dir)
{
    if (g_shown < 0) return;
    const Buffer &b = g_buffers[static_cast<size_t>(g_shown)];
    FILE *f = std::fopen((std::string(dir) + "/scene_draws.txt").c_str(), "w");
    if (!f) return;
    std::fprintf(f, "buffer %d %d %d %d active %d written %d draws %zu\n", b.x, b.y, b.w, b.h, b.active ? 1 : 0, b.written ? 1 : 0,
                 b.draws.size());
    std::set<const Texture *> saved;
    for (const SceneDraw &d : b.draws)
    {
        const Material &m = d.material;
        std::fprintf(f, "draw tex %llx textured %d direct %d lines %d blend %d gs %d %u%u%u%u fix %u atest %d clip %g %g %g %g n %zu\n",
                     d.texture ? (unsigned long long)d.texture->key : 0ull, m.textured ? 1 : 0, m.directColour ? 1 : 0, m.lines ? 1 : 0,
                     static_cast<int>(m.blend), m.gsBlend ? 1 : 0, m.blendA, m.blendB, m.blendC, m.blendD, m.blendFix,
                     m.alphaTest ? 1 : 0, d.clip[0], d.clip[1], d.clip[2], d.clip[3], d.vertices.size());
        for (const Vertex &v : d.vertices) std::fprintf(f, "  %g %g %g %g %08x\n", v.x, v.y, v.u, v.v, v.rgba);
        if (d.texture && saved.insert(d.texture.get()).second)
        {
            char name[64];
            std::snprintf(name, sizeof name, "/tex_%llx.rgba", (unsigned long long)d.texture->key);
            if (FILE *t = std::fopen((std::string(dir) + name).c_str(), "wb"))
            {
                const uint32_t wh[2] = {d.texture->width, d.texture->height};
                std::fwrite(wh, sizeof wh, 1, t);
                std::fwrite(d.texture->rgba.data(), 4, d.texture->rgba.size(), t);
                std::fclose(t);
            }
        }
    }
    std::fclose(f);
}

namespace bozo::ps1
{
    void setSceneRecording(bool on)
    {
        g_sceneOn = on;
        g_buffers.clear();
        g_decoded.clear();
        g_shown = -1;
        if (on) scene_display();
    }

    bool sceneRecording() { return g_sceneOn; }

    bool takeScene(SceneFrame &out)
    {
        out.draws.clear();
        int x, y, w, h;
        bool rgb24;
        const bool on = gpu_display_rect(x, y, w, h, rgb24);
        if (!g_sceneOn || !on || rgb24 || g_shown < 0)
        {
            ++g_stats.soft;
            return false;
        }
        Buffer &b = g_buffers[static_cast<size_t>(g_shown)];
        b.used = ++g_use;
        if (!b.active)
        {
            ++g_stats.soft;
            return false;
        }
        if (b.written) begin(b); // a write since its last draw: what it shows now, at 1x
        out.screen.originX = static_cast<float>(b.x);
        out.screen.originY = static_cast<float>(b.y);
        out.screen.width = static_cast<float>(b.w);
        out.screen.height = static_cast<float>(b.h);
        out.draws = b.draws;
        ++g_stats.presented;
        // A buffer drawn into while it is shown (one buffer, no flip): from the second VBlank in a row, its draws
        // so far are folded into its backdrop so they do not pile up.
        if (b.drawnShown)
        {
            b.drawnShown = false;
            if (++b.shownFrames >= 2)
            {
                begin(b);
                b.shownFrames = 0;
            }
        }
        else
            b.shownFrames = 0;
        return true;
    }

    SceneStats sceneStats() { return g_stats; }
}
