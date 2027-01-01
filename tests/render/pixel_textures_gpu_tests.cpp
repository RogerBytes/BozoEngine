// SPDX-License-Identifier: MIT
// Renderer::setPixelTextures: a 2 x 1 texture, dark and light, magnified over the window. Bilinear (off), the pixels
// between the texels' centres are in between; on, every pixel is one of the two texels. Only for the scene's draws: a
// 2D one (no depth) and an additive one stay filtered. Hidden video-only window.
#include "bozo/render/gl.h"
#include "bozo/render/renderer.h"
#include <SDL3/SDL.h>
#include <atomic>
#include <cstdio>
#include <memory>
#include <thread>
#include <vector>
using namespace bozo::render;
int main()
{
    if (!SDL_Init(SDL_INIT_VIDEO))
        return 1;
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MAJOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_MINOR_VERSION, 3);
    SDL_GL_SetAttribute(SDL_GL_CONTEXT_PROFILE_MASK, SDL_GL_CONTEXT_PROFILE_CORE);
    auto *window = SDL_CreateWindow("Bozo pixel textures tests", 64, 48, SDL_WINDOW_OPENGL | SDL_WINDOW_HIDDEN);
    if (!window)
        return 1;
    const auto context = SDL_GL_CreateContext(window);
    if (!context || !gl::load([](const char *s) { return reinterpret_cast<void *>(SDL_GL_GetProcAddress(s)); }))
        return 1;
    auto &r = Renderer::instance();
    r.setEnabled(true);
    r.setPresentsAlone(true);
    r.setClearColour(0);
    const Screen screen{0, 0, 64, 48};
    const float id[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    auto texture = std::make_shared<Texture>();
    texture->width = 2;
    texture->height = 1;
    texture->rgba = {0x80202020u, 0x80e0e0e0u};
    Material scene;
    scene.tex0 = 1;
    scene.blend = Material::Blend::Opaque;
    scene.clampU = scene.clampV = true;
    Material flat = scene;
    flat.tex0 = 2;
    flat.depthTest = flat.depthWrite = false;
    Material glow = scene;
    glow.tex0 = 3;
    glow.blend = Material::Blend::Additive;
    Material gsGlow = glow;
    gsGlow.tex0 = 4;
    gsGlow.gsBlend = true;
    gsGlow.blendA = 0, gsGlow.blendB = 2, gsGlow.blendC = 0, gsGlow.blendD = 1;
    Material mipmapped = scene;
    mipmapped.tex0 = 5;
    mipmapped.mipmap.levels = 1;
    // How many of the middle row's pixels are neither texel.
    const auto between = [&](const Material &m) {
        r.beginFrame(screen);
        const float xy[6][2] = {{0, 0}, {1, 0}, {0, 1}, {1, 0}, {1, 1}, {0, 1}};
        Vertex v[6];
        for (unsigned i = 0; i < 6; ++i)
        {
            v[i].x = xy[i][0] * 64;
            v[i].y = xy[i][1] * 48;
            v[i].z = 1;
            v[i].u = xy[i][0];
            v[i].v = xy[i][1];
            v[i].rgba = 0x80808080u;
        }
        r.draw(m, id, v, 6, texture);
        r.endFrame();
        std::vector<uint32_t> rgba;
        std::atomic<bool> done{false}, read{false};
        std::thread reader([&] {
            read = r.readPicture(0, 0, 64, 48, 64, 48, rgba, 2000);
            done = true;
        });
        for (int presents = 0; !done && presents < 400; ++presents)
        {
            gl::api().Viewport(0, 0, 64, 48);
            r.present(0, 0, 64, 48);
            SDL_GL_SwapWindow(window);
            SDL_Delay(5);
        }
        reader.join();
        if (!read || rgba.size() != 64u * 48u)
            return -1;
        int count = 0;
        for (unsigned x = 0; x < 64; ++x)
        {
            const int c = static_cast<int>(rgba[24 * 64 + x] & 0xffu);
            count += c > 0x20 + 4 && c < 0xe0 - 4;
        }
        return count;
    };
    unsigned failures = 0;
    const auto check = [&](const char *name, const Material &m, bool on, bool filtered) {
        r.setPixelTextures(on);
        const int n = between(m);
        const bool ok = filtered ? n >= 16 : n == 0;
        std::printf("%s %s, option %s: %d of 64 pixels between the texels\n", ok ? "ok  " : "FAIL", name, on ? "on" : "off", n);
        failures += !ok;
    };
    between(scene); // the first read waits for a present that shows a frame: one before it
    check("scene", scene, false, true);
    check("scene", scene, true, false);
    check("scene with levels", mipmapped, true, false);
    check("2D", flat, true, true);
    check("additive", glow, true, true);
    check("additive (GS blend)", gsGlow, true, true);
    check("scene", scene, false, true);
    r.setTextureSmoothing(16);
    check("scene, smoothing 16x", scene, true, false);
    SDL_GL_DestroyContext(context);
    SDL_DestroyWindow(window);
    SDL_Quit();
    return failures ? 1 : 0;
}
