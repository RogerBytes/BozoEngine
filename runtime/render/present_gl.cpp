// SPDX-License-Identifier: MIT
// Copyright (c) 2026 The Bozos (boubou666 and Arzaroth). MIT licence (see LICENSE at the repository root).
//
// The native renderer's present side (bozo/render/renderer.h): the GPU half of the fork's native_renderer.cpp (its
// struct Gpu, present(), the overlay's drawing, the depth tiles), moved from the team's code (phase4-inventory.md
// section 2.1) with raylib's rlgl and render-texture calls replaced by plain OpenGL 3.3 core (bozo/render/gl.h). The
// version 330 shaders are the fork's; what raylib drew with its own shader and immediate-mode quads (the 2D, the movie
// pictures, the frame's target onto the window) is drawn here with a small shader of the same arithmetic (texel times
// the vertex colour) and the same quad split (a, b, e / a, e, c), under raylib's blend modes (alpha: SRC_ALPHA,
// ONE_MINUS_SRC_ALPHA; additive: SRC_ALPHA, ONE; premultiplied: ONE, ONE_MINUS_SRC_ALPHA).
//
// Frames drawn between the game's (the Video settings' frame rate above 60: matchFrames, pickInterpolated, the keyed
// batches' matrices and the tracked triangles between two frames) moved from the same file in phase 4 M4b, without its
// statistics and trace logs. Not moved (the GS front end's): the GS-stream groups and their clips, the texture
// cache's lookups.
// Written fresh for BozoEngine: the depth readback (a pixel-pack buffer per present, mapped one present later: the
// fork read it in its GS-side file) and Material::sampleTarget (the frame drawn so far copied, then sampled).
#include "bozo/render/gl.h"
#include "bozo/render/movie.h"
#include "bozo/render/renderer.h"
#include "bozo/render/texture_replace.h"

#include <algorithm>
#include <array>
#include <list>
#include <cstdlib>
#include <chrono>
#include <cmath>
#include <cstdio>
#include <stdexcept>
#include <cstring>
#include <map>
#include <string>

namespace
{
    // Material::sampleTarget (TMB's heat haze: the frame drawn so far, sampled).
    // Enabled for the original game's distortion; BOZO_HEAT_HAZE=0 restores the older port's picture.
    bool sampleTargetEnabled()
    {
        static const bool on = [] {
            const char *v = std::getenv("BOZO_HEAT_HAZE");
            return !v || *v != '0';
        }();
        return on;
    }
}

namespace bozo::render
{
    // The stencil's empty count (see Material::stencilPositive): counts wrap around it, above and below.
    constexpr gl::GLint kStencilEmpty = 0x80;
    namespace
    {
        // The object's matrix takes a vertex to PS2 screen space (x, y in GS window coordinates, z GS depth, w); the
        // PS2 divides by w. Here the same point goes to the window: NDC from the screen rectangle, depth from the Z
        // range (larger is nearer on the GS), and w kept so texture coordinates interpolate in perspective and the
        // GPU clips what lies behind the camera (w <= 0: where the PS2 relies on the microprogram's clipping).
        // uUseQ: the GS's Q (STQ) divides the texture coordinates per pixel as the GS does it, (S, T, Q) interpolated
        // and S / Q, T / Q taken in the fragment shader, not by a clip w of w / Q. A clip w of w / Q took the depth
        // through (z x w / Q) / (w / Q), rounded by the GPU, so two passes over the same triangles, one textured with
        // Q and one flat (Q 1), wrote and tested depths a step apart: the second pass's GEQUAL failed in a dotted
        // pattern (Breath of Fire: Dragon Quarter's barcode tattoos, an alpha-only pass then the texture, flickered).
        // uUvMap: texture coordinates as given (1, 0, 1, 0), or a sampleTarget batch's GS pixels to the target copy.
        // vUvQ is centroid: with anti-aliasing a pixel along an edge is drawn when some of its samples are covered, and
        // its centre can lie outside the primitive, where the coordinate runs past the primitive's texels (a line of
        // its neighbour in the texture along a sprite's edge); centroid takes it inside the covered samples. Without
        // anti-aliasing it is the centre, as before.
        const char *kVertexShader = R"(#version 330
layout(location = 0) in vec3 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aCol;
layout(location = 3) in float aFog;
layout(location = 4) in float aQ;
uniform int uUseQ;
uniform vec4 uM[4];
uniform vec4 uScreen;
uniform float uDepthMax;
uniform int uDepthClamp; // Material::depthClamp
uniform vec4 uUvMap;
centroid out vec3 vUvQ; // (u, v, 1) x Q: the fragment shader's vUv is xy / z (uUseQ)
// Vertex colours are screen-space Gouraud values; only ST needs perspective.
#ifdef SCREEN_BLEND_IN_SHADER // Mesa's software drivers, Intel's (screenBlendInShader below): each value times w, and w
invariant gl_Position; // the same corner lands the same in every program made with this shader (equal depths pass)
out vec4 wCol;
out float vFog;
out float wFogScreen;
out float wQ;
out float vW;
#else
noperspective out vec4 vCol;
out float vFog;
noperspective out vec4 vColScreen;
noperspective out float vFogScreen;
noperspective out float vQ;
#endif
void main()
{
    vec4 c = uM[0] * aPos.x + uM[1] * aPos.y + uM[2] * aPos.z + uM[3];
    float w = c.w;
    vec2 s = c.xy / c.w;
    vec2 ndc = vec2((s.x - uScreen.x) / uScreen.z * 2.0 - 1.0, 1.0 - (s.y - uScreen.y) / uScreen.w * 2.0);
    // GS Z as XYZF2 holds it: past the Z buffer's range it wraps (24 bits kept), as on the GS, rather than clamps
    // (uDepthClamp: clamped by the GPU, pixel by pixel, GL_DEPTH_CLAMP).
    float gz = c.z / c.w;
    if (uDepthClamp == 0)
        gz -= (uDepthMax + 1.0) * floor(gz / (uDepthMax + 1.0));
    float z = clamp(gz / uDepthMax, 0.0, 1.0);
    // Unclamped with uDepthClamp: straight along the triangle even where a corner is behind the camera (c.w < 0), whose
    // clamped depth cut the triangle's near end off or put it behind what is further.
    gl_Position = vec4(ndc * w, uDepthClamp != 0 ? w - 2.0 * c.z / uDepthMax : (1.0 - 2.0 * z) * w, w);
    float q = uUseQ != 0 && aQ > 0.0 ? aQ : 1.0;
    vUvQ = vec3(vec2(aUv.x * uUvMap.x + uUvMap.y, aUv.y * uUvMap.z + uUvMap.w) * q, q);
    vFog = aFog;
#ifdef SCREEN_BLEND_IN_SHADER
    vW = w;
    wCol = aCol * w;
    wFogScreen = aFog * w;
    wQ = uUseQ != 0 && aQ > 0.0 ? aQ * w : 1.0;
#else
    vCol = aCol;
    vColScreen = aCol;
    vFogScreen = aFog;
    vQ = uUseQ != 0 && aQ > 0.0 ? aQ : 1.0 / c.w;
#endif
}
)";

        // (A - B) * C + D on the GPU's blender (a factor per colour). A colour times 1 + C (A = D, B = 0) has no form here:
        // those draws blend in the shader instead (shaderBlend below).
        void applyGsBlend(const gl::Api &g, const Material &m)
        {
            const uint32_t a = m.blendA, b = m.blendB, c = m.blendC, d = m.blendD;
            const gl::GLenum factor = c == 0u ? gl::kSrcAlpha : c == 1u ? gl::kDstAlpha : gl::kConstantAlpha;
            const gl::GLenum inverse = c == 0u ? gl::kOneMinusSrcAlpha : c == 1u ? gl::kOneMinusDstAlpha : gl::kOneMinusConstantAlpha;
            g.Enable(gl::kBlend);
            g.BlendColor(0.0f, 0.0f, 0.0f, std::min(static_cast<float>(m.blendFix) / 128.0f, 1.0f));
            gl::GLenum src = gl::kZero, dst = gl::kZero, equation = gl::kFuncAdd;
            const uint32_t form = a == b ? 9u : a * 3u + b;
            switch (form)
            {
            case 9u: // D
                src = d == 0u ? gl::kOne : gl::kZero;
                dst = d == 1u ? gl::kOne : gl::kZero;
                break;
            case 1u: // (Cs - Cd) * C + D
                src = factor;
                dst = d == 1u ? inverse : factor;
                equation = d == 1u ? gl::kFuncAdd : gl::kFuncSubtract;
                break;
            case 2u: // Cs * C + D
                src = factor;
                dst = d == 1u ? gl::kOne : gl::kZero;
                break;
            case 3u: // (Cd - Cs) * C + D
                src = d == 0u ? inverse : factor;
                dst = d == 1u ? gl::kOne : factor;
                equation = d == 2u ? gl::kFuncReverseSubtract : gl::kFuncAdd;
                break;
            case 5u: // Cd * C + D
                src = d == 0u ? gl::kOne : gl::kZero;
                dst = d == 1u ? gl::kOne : factor;
                break;
            case 6u: // D - Cs * C
                src = d == 0u ? inverse : d == 1u ? factor : gl::kZero;
                dst = d == 1u ? gl::kOne : gl::kZero;
                equation = d == 1u ? gl::kFuncReverseSubtract : gl::kFuncAdd;
                break;
            default: // D - Cd * C
                src = d == 0u ? gl::kOne : gl::kZero;
                dst = d == 0u ? factor : d == 1u ? inverse : gl::kZero;
                equation = d == 0u ? gl::kFuncSubtract : gl::kFuncAdd;
                break;
            }
            g.BlendFuncSeparate(src, dst, gl::kOne, gl::kZero);
            g.BlendEquation(equation);
        }

        // GS modulate: texel * vertex colour, where a vertex colour of 0x80 is 1.0, then fog toward the fog colour (RGB
        // only, before blending). The render target holds premultiplied colour and coverage (opaque draws cover
        // fully), so present() composites it over the window. uTarget: the texture is the target's copy, its alpha
        // taken as the GS's 0x80 (1.0).
        const char *kFragmentShader = R"(
centroid in vec3 vUvQ;
vec2 vUv; // the texture coordinates at this pixel (main: vUvQ divided by its Q)
#ifdef SCREEN_BLEND_IN_SHADER
in vec4 wCol;
in float vFog;
in float wFogScreen;
in float wQ;
in float vW;
#define vCol (wCol / vW)
#define vColScreen (wCol / vW)
#define vFogScreen (wFogScreen / vW)
#define vQ (wQ / vW)
#else
noperspective in vec4 vCol;
in float vFog;
noperspective in vec4 vColScreen;
noperspective in float vFogScreen;
noperspective in float vQ;
#endif
uniform int uUseQ;
uniform sampler2D uTex;
#ifdef SIMPLE_DRAW
const int uImageRadius = 0, uImageDepth = 0, uImageAlpha = 0, uImagePalette = 0, uImageChain = 0;
const int uSharpPixels = 0, uAlphaWeighted = 0, uBoundsFootprint = 0, uShaderBlend = 0, uDate = 0;
const int uGsArithmetic = 0, uTruncatedAlpha = 0, uTruncatedAdd = 0, uLevels = 0, uAlphaTest = 0;
#else
uniform int uLevels;
uniform int uAlphaTest;
uniform int uGsArithmetic;
uniform int uTruncatedAlpha; // Renderer::setGsAlphaArithmetic: an alpha blend's source term, premultiplied, biased down
uniform int uTruncatedAdd;  // Renderer::setGsAdditiveArithmetic: an Additive draw's Cs x As / 128, truncated
uniform int uBoundsFootprint;
uniform int uImageRadius;
uniform int uImageDepth;
uniform int uImageAlpha;
uniform int uImagePalette;
uniform int uImageChain;
uniform int uShaderBlend;
uniform int uAlphaWeighted; // Material::alphaWeightedFilter: bilinear on colour x alpha (uLodMode 0)
uniform int uSharpPixels;   // Renderer::setSharpPixels: 1 a point-sampled draw magnified evenly, 2 the same by alpha
uniform int uDate;            // Material::destinationAlpha: 0 off, 1 pass where the target's alpha is below 0x80, 2 where set
#endif
uniform int uLodMode;
uniform float uLodScale;
uniform float uLodBias;
uniform int uTextured;
uniform int uDirectColour;
uniform vec4 uUvBounds;
uniform int uTarget;
uniform int uAlphaFunc;
uniform float uAlphaRef;
uniform int uOpaque;
uniform int uFog;
uniform vec3 uFogColour;
uniform vec3 uLevelGain;
uniform vec3 uLevelHigh;
uniform vec3 uLevelLow;
uniform int uTextureFunction;
uniform int uTextureAlpha;
uniform vec4 uImageStep;
uniform vec4 uImageKernel[5];
uniform int uImageDepthColours;
uniform sampler2D uImageDepthTex;
uniform vec4 uImageWeights[64];
uniform vec4 uImageSize;
uniform sampler2D uImageAlphaTex;
uniform sampler2D uImagePaletteTex;
uniform vec3 uImagePaletteWeights;
uniform vec4 uImageChainTaps[16]; // (offset, alpha) pairs
uniform float uImageChainColour;
uniform vec4 uBlendForm; // A, B, C, D
uniform float uBlendFix;
uniform sampler2D uBlendDestination;
uniform sampler2D uDateTex;   // the target so far
out vec4 fragColor;
// A value the GS holds as a byte, from its normalized float: the small bias keeps exact bytes that interpolation or
// filtering left a hair below (127.99998) from truncating one lower.
vec4 gsBytes(vec4 v)
{
    return floor(v * 255.0 + 0.01);
}
vec2 atlasUv(vec2 uv)
{
    if (uUvBounds.z > uUvBounds.x && uUvBounds.w > uUvBounds.y)
        return clamp(uv, uUvBounds.xy, uUvBounds.zw);
    return uv;
}
vec3 chainModulate(vec3 bytes)
{
    return min(floor(bytes * uImageChainColour / 128.0), vec3(255.0));
}
// A smoothed draw from a rectangle of a larger texture (uBoundsFootprint: Material::smoothFar with uvBounds, a PS1
// primitive's texels in its page): the footprint no larger than the rectangle (so the level is no coarser), and kept
// inside it (its centre inset by the footprint each way, and by half a texel of the coarsest level trilinear reads,
// whose texels follow the major axis and so can be far wider than the footprint along the minor one; the middle where
// the rectangle is narrower), so a distant
// primitive never averages in its neighbours in the page (a line of a lighter tile along a floor's tiles).
vec4 boundedSample()
{
    vec2 size = vec2(textureSize(uTex, 0));
    vec2 dx = dFdx(vUv), dy = dFdy(vUv);
    vec2 lo = uUvBounds.xy * size, hi = uUvBounds.zw * size;
    float major = max(length(dx * size), length(dy * size));
    float limit = exp2(floor(log2(max(min(hi.x - lo.x, hi.y - lo.y), 1.0))));
    if (major > limit) {
        dx *= limit / major;
        dy *= limit / major;
    }
    float coarsest = exp2(ceil(log2(max(min(major, limit), 1.0))));
    vec2 reach = max(vec2(0.5 * coarsest), (abs(dx) + abs(dy)) * size);
    vec2 a = lo + reach, b = hi - reach;
    vec2 t = mix(clamp(vUv * size, min(a, b), max(a, b)), 0.5 * (lo + hi), lessThan(b, a));
    return textureGrad(uTex, t / size, dx, dy);
}
// The alpha test (uAlphaFunc, uAlphaRef) on a fragment's alpha, 1.0 the GS's 0x80.
bool alphaPasses(float alpha)
{
    float a = floor(clamp(alpha, 0.0, 1.0) * 128.0 + 0.5), r = floor(uAlphaRef * 128.0 + 0.5);
    return uAlphaFunc == 1 || (uAlphaFunc == 2 && a < r) || (uAlphaFunc == 3 && a <= r) || (uAlphaFunc == 4 && a == r) ||
           (uAlphaFunc == 5 && a >= r) || (uAlphaFunc == 6 && a > r) || (uAlphaFunc == 7 && a != r);
}
// Sharp pixels under an alpha test: the test is the texels' (each as the fragment it would make, gVertexAlpha the
// vertex's alpha), so a texel that fails it is left out and gCover is how much of the pixel the passing ones cover. A
// texel's edge blended with its transparent neighbour fails a test such as >= 0x80 (a font's): tested blended, every
// edge pixel was dropped, strokes thinned to the pixels inside them, a stroke 1.6 pixels thick could vanish.
bool gTexelTest = false;
float gVertexAlpha = 1.0, gCover = -1.0; // (gCover -1: no texel tested; the fragment is)
bool texelPasses(float texelAlpha)
{
    float a = texelAlpha * (255.0 / 128.0);
    return alphaPasses(uTextureFunction == 0 ? a * gVertexAlpha : uTextureFunction == 2 ? a + gVertexAlpha : a);
}
// Bilinear from the four texels around uv, read at their centres (the sampler's wrap or clamp, the atlas bounds, and
// so the same under either filter); byAlpha: weighted by their alpha too (a transparent texel's colour left out).
vec4 fourTexels(vec2 uv, bool byAlpha)
{
    vec2 size = vec2(textureSize(uTex, 0));
    vec2 p = uv * size - 0.5, i = floor(p), f = p - i;
    vec4 t00 = textureLod(uTex, atlasUv((i + vec2(0.5, 0.5)) / size), 0.0);
    vec4 t10 = textureLod(uTex, atlasUv((i + vec2(1.5, 0.5)) / size), 0.0);
    vec4 t01 = textureLod(uTex, atlasUv((i + vec2(0.5, 1.5)) / size), 0.0);
    vec4 t11 = textureLod(uTex, atlasUv((i + vec2(1.5, 1.5)) / size), 0.0);
    vec4 w = vec4((1.0 - f.x) * (1.0 - f.y), f.x * (1.0 - f.y), (1.0 - f.x) * f.y, f.x * f.y);
    if (gTexelTest) {
        w *= vec4(texelPasses(t00.a), texelPasses(t10.a), texelPasses(t01.a), texelPasses(t11.a));
        gCover = w.x + w.y + w.z + w.w;
        if (!byAlpha) // the colour of the passing texels (the draw does not blend: its pixel is in or out)
            w /= max(gCover, 1e-6);
    }
    if (!byAlpha)
        return w.x * t00 + w.y * t10 + w.z * t01 + w.w * t11;
    float a = dot(w, vec4(t00.a, t10.a, t01.a, t11.a));
    vec3 weighted = w.x * t00.a * t00.rgb + w.y * t10.a * t10.rgb + w.z * t01.a * t01.rgb + w.w * t11.a * t11.rgb;
    return vec4(a > 0.0 ? weighted / a : vec3(0.0), a);
}
// Renderer::setSharpPixels: each screen pixel the area-weighted mean of the texels its footprint covers, so a texel
// magnified by a scale that is not whole is drawn as wide as the next, a single texel within, the two at its edge blended
// by how much of the pixel each covers. Along an axis where a pixel spans a texel or more (minified), the nearest
// texel, as point sampling gives.
vec4 sharpSample(vec2 uv, bool byAlpha)
{
    vec2 size = vec2(textureSize(uTex, 0));
    vec2 p = uv * size;
    vec2 span = fwidth(p);
    vec2 box = clamp(span, vec2(1e-4), vec2(1.0));
    vec2 t = p - 0.5 * box, cell = floor(t);
    vec2 cover = clamp((t - cell - (1.0 - box)) / box, 0.0, 1.0);
    vec2 at = mix(cell + 0.5 + cover, floor(p) + 0.5, step(vec2(1.0), span));
    return fourTexels(at / size, byAlpha);
}
vec4 sampled()
{
    if (uBoundsFootprint != 0)
        return boundedSample();
    vec2 uv = atlasUv(vUv);
    if (uImageChain != 0) {
        // GS lerp chain in byte units: base copy, then C = floor((S - C) * a / 128) + C per tap.
        ivec2 size = textureSize(uTex, 0);
        ivec2 base = clamp(ivec2(floor(uv * vec2(size))), ivec2(0), size - 1);
        ivec2 axis = ivec2(sign(uImageStep.xy));
        vec4 centre = texelFetch(uTex, base, 0);
        vec3 c = chainModulate(floor(centre.rgb * 255.0 + 0.5));
        for (int i = 0; i < 32; ++i) {
            if (i >= uImageChain) break;
            vec2 tap = (i % 2) == 0 ? uImageChainTaps[i / 2].xy : uImageChainTaps[i / 2].zw;
            float position = tap.x * 16.0;
            float whole = floor(position / 16.0), fraction = position - whole * 16.0;
            ivec2 a = clamp(base + axis * int(whole), ivec2(0), size - 1);
            ivec2 b = clamp(base + axis * (int(whole) + 1), ivec2(0), size - 1);
            vec3 t0 = floor(texelFetch(uTex, a, 0).rgb * 255.0 + 0.5), t1 = floor(texelFetch(uTex, b, 0).rgb * 255.0 + 0.5);
            vec3 s = chainModulate((t0 * (16.0 - fraction) + t1 * fraction) / 16.0);
            c = floor((s - c) * tap.y / 128.0) + c;
        }
        return vec4(c / 255.0, centre.a);
    }
    if (uImageRadius != 0) {
        vec4 sum=textureLod(uTex,uv,0.0)*uImageKernel[0][0];
        for(int i=1;i<=16;++i) {
            if(i>uImageRadius)break;
            vec2 offset=uImageStep.xy*float(i);
            sum+=(textureLod(uTex,atlasUv(uv+offset),0.0)+textureLod(uTex,atlasUv(uv-offset),0.0))*uImageKernel[i/4][i%4];
        }
        return sum;
    }
    if (uLodMode == 0 && uSharpPixels != 0)
        return sharpSample(uv, uSharpPixels == 2);
    if (uLodMode == 0 && uAlphaWeighted != 0)
        return fourTexels(uv, true);
    if (uLodMode == 0)
        return texture(uTex, uv);
    float lod = uLodMode == 1 ? -log2(max(abs(vQ), 1e-30)) * uLodScale + uLodBias : uLodBias;
    return textureLod(uTex, uv, lod);
}
void main()
{
    vUv = uUseQ != 0 ? vUvQ.xy / vUvQ.z : vUvQ.xy;
    if (uDate != 0)
    {
        // The target keeps GS alpha 0x80 as 1.0 (255): bit 7 set is 255 in its 8 bits, 0x7F and below 254 or less.
        bool set = texelFetch(uDateTex, ivec2(gl_FragCoord.xy), 0).a >= 254.5 / 255.0;
        if (set != (uDate == 2))
            discard;
    }
    vec4 vertex = uUseQ != 0 ? vColScreen : vCol;
    vec4 colour = vertex * (255.0 / 128.0);
    if (uTextured == 0 && uDirectColour != 0)
        colour.rgb = vertex.rgb;
    gTexelTest = uAlphaTest != 0 && uSharpPixels != 0 && uTextureAlpha != 0 && uTarget == 0;
    gVertexAlpha = colour.a;
    vec4 texel = uTextured != 0 ? sampled() * vec4(1.0, 1.0, 1.0, 255.0 / 128.0) : vec4(1.0); // GS alpha
    if(uImageDepth != 0) {
        float depth=texture(uImageDepthTex,gl_FragCoord.xy/uImageSize.xy).r;
        if(uImageDepthColours != 0) {
            int entry=int(clamp(floor((1.0-depth)*uImageSize.z),0.0,63.0));
            texel=uImageWeights[entry];
        } else {
            int index=int(clamp(floor((1.0-depth)*uImageSize.z),0.0,255.0));
            texel=vec4(vec3(uImageWeights[index/4][index%4]),1.0);
        }
    }
    if (uImagePalette != 0) {
        // The palette entry at the source's luminance, each weighted byte truncated as a GS FIX blend pass stores it.
        vec3 bytes = floor(texelFetch(uImagePaletteTex, ivec2(gl_FragCoord.xy), 0).rgb * 255.0 + 0.5);
        vec3 terms = floor(bytes * uImagePaletteWeights / 128.0);
        int index = int(min(terms.r + terms.g + terms.b, 255.0));
        texel = texelFetch(uTex, ivec2(index, 0), 0) * vec4(1.0, 1.0, 1.0, 255.0 / 128.0);
    }
    if (uTarget == 1)
        texel.a = 1.0;
    else if (uTarget == 2)
        texel.a = texture(uTex, atlasUv(vUv)).a;
    if (uTextureFunction == 1)
        fragColor = texel;
    else if (uTextureFunction >= 2)
        fragColor = vec4(texel.rgb * colour.rgb + vertex.a, uTextureFunction == 2 ? texel.a + colour.a : texel.a);
    else
        fragColor = texel * colour;
    // GS colour arithmetic (Renderer::setGsArithmetic), scene draws only: the texel (filtered) and the vertex colour
    // (interpolated) as truncated bytes, modulate as floor(T x C / 128), as the GS does it. Alpha stays as above.
    bool gsArithmetic = uGsArithmetic != 0 && uTextured != 0 && uTarget == 0 && uImageRadius == 0 && uImageChain == 0 &&
                        uImageDepth == 0;
    if (gsArithmetic) {
        vec3 t = gsBytes(texel).rgb, c = gsBytes(vertex).rgb;
        vec3 rgb = uTextureFunction == 1 ? t : floor(t * c / 128.0) + (uTextureFunction >= 2 ? gsBytes(vertex).a : 0.0);
        fragColor.rgb = min(rgb, vec3(255.0)) / 255.0;
    }
    if (uTextured != 0 && uTextureAlpha == 0)
        fragColor.a = colour.a;
    // An image's alpha (Material::ImageProcessing::alphaSource) scales the source's: the blends below that weigh the
    // source in the shader (the GS blend, the truncated alpha and additive terms) take it in their As, or the source
    // went in at full weight (a depth of field pass at a mask of 0.27 added the shifted frame to 0.73 of the target).
    float imageAlpha = uImageAlpha != 0 ? clamp(texture(uImageAlphaTex,gl_FragCoord.xy/uImageSize.xy).g*uImageSize.w,0.0,1.0) : 1.0;
    float sourceAlpha = fragColor.a * imageAlpha; // the GS's As may exceed 0x80 (1.0): the shader blend reads it unclamped
    fragColor = clamp(fragColor, 0.0, 1.0);
    if (uAlphaTest != 0)
    {
        // Sharp pixels (gTexelTest): tested texel by texel above; a draw blending by alpha keeps any pixel a passing
        // texel covers (its alpha that coverage: a smooth edge), one that does not keeps those half covered or more.
        bool pass = gTexelTest && gCover >= 0.0 ? (uSharpPixels == 2 ? gCover > 0.0 : gCover >= 0.5) : alphaPasses(fragColor.a);
        if (!pass)
            discard;
    }
    if (uFog != 0) {
        float f = clamp(uUseQ != 0 ? vFogScreen : vFog, 0.0, 1.0);
        if (gsArithmetic) { // GS fog: (F x C + (255 - F) x FOG) >> 8, F the interpolated byte.
            float F = floor(f * 255.0 + 0.01);
            fragColor.rgb = floor((F * floor(fragColor.rgb * 255.0 + 0.5) + (255.0 - F) * floor(uFogColour * 255.0 + 0.5)) / 256.0) / 255.0;
        } else
            fragColor.rgb = mix(uFogColour, fragColor.rgb, f);
    }
    if (uLevels != 0)
        fragColor.rgb = clamp(uLevelGain * max(vec3(0.0), min(fragColor.rgb, uLevelHigh) - uLevelLow), 0.0, 1.0);
    // GS colour arithmetic in image passes (copies, filters, levels, chains): the GS stores each pass's result as
    // truncated bytes, where the 8-bit target would round to nearest. Additive and alpha blends then sum bytes.
    if (uGsArithmetic != 0 && !gsArithmetic && (uTarget != 0 || uImageRadius != 0 || uImageChain != 0 || uLevels != 0))
        fragColor.rgb = gsBytes(fragColor).rgb / 255.0;
    if (uShaderBlend != 0) {
        // The GS blend in bytes: floor((A - B) x C / 128) + D, clamped; C the source's or the target's alpha
        // (0x80 = 1.0, truncated) or FIX.
        vec4 target = texelFetch(uBlendDestination, ivec2(gl_FragCoord.xy), 0);
        vec3 cs = gsBytes(fragColor).rgb, cd = floor(target.rgb * 255.0 + 0.5), zero = vec3(0.0);
        float as = min(floor(sourceAlpha * 128.0 + 0.01), 255.0), ad = floor(target.a * 128.0 + 0.01);
        vec3 a = uBlendForm.x < 0.5 ? cs : uBlendForm.x < 1.5 ? cd : zero;
        vec3 b = uBlendForm.y < 0.5 ? cs : uBlendForm.y < 1.5 ? cd : zero;
        vec3 d = uBlendForm.w < 0.5 ? cs : uBlendForm.w < 1.5 ? cd : zero;
        float c = uBlendForm.z < 0.5 ? as : uBlendForm.z < 1.5 ? ad : uBlendFix;
        fragColor.rgb = clamp(floor((a - b) * c / 128.0) + d, 0.0, 255.0) / 255.0;
    }
    if (uTruncatedAlpha != 0) {
        // (Cs - Cd) x As / 128 + Cd as the GS truncates it: Cs x As / 128 less 0.499 here, + Cd x (1 - As / 128) by the
        // blender (ONE, ONE_MINUS_SRC_ALPHA), rounded once: the floor of the sum.
        float as = min(floor(sourceAlpha * 128.0 + 0.01), 128.0);
        fragColor.rgb = max(gsBytes(fragColor).rgb * as / 128.0 - 0.499, 0.0) / 255.0;
        fragColor.a = as / 128.0;
    }
    if (uTruncatedAdd != 0) {
        // The GS's additive term in bytes, floor(Cs x As / 128) (As 0x80 = 1.0); the blender adds it as it is (ONE, ONE).
        // 2: a subtracted term (D - Cs x As, the blender's reverse subtract), floor((0 - Cs) x As / 128) on the GS: rounded up.
        float as = min(floor(sourceAlpha * 128.0 + 0.01), 255.0);
        vec3 term = gsBytes(fragColor).rgb * as / 128.0;
        fragColor.rgb = (uTruncatedAdd == 2 ? ceil(term) : floor(term)) / 255.0;
    }
    if (uOpaque != 0)
        fragColor.a = 1.0;
    if(uImageAlpha != 0 && uTruncatedAlpha == 0) // the truncated alpha's As above has it already
        fragColor.a*=imageAlpha;
}
)";

        // Material::depthFromTexture: the texel's R, G, B as a 24-bit GS Z (low byte first), written as the fragment's
        // depth on the vertex shader's mapping (window depth 1 - Z / uDepthMax); the colour is masked by the draw.
        const char *kDepthImageFragmentShader = R"(#version 330
centroid in vec3 vUvQ; // (uUseQ 0: Q 1)
uniform sampler2D uTex;
uniform float uDepthMax;
out vec4 fragColor;
void main()
{
    vec3 b = floor(texture(uTex, vUvQ.xy).rgb * 255.0 + 0.5);
    float z = b.r + b.g * 256.0 + b.b * 65536.0;
    gl_FragDepth = 1.0 - clamp(z / uDepthMax, 0.0, 1.0);
    fragColor = vec4(0.0);
}
)";

        // The 2D onto the window (what raylib's default shader did): window pixels from the top left, texel times the
        // vertex colour (bytes, 255 = 1.0).
        const char *kFlatVertexShader = R"(#version 330
layout(location = 0) in vec2 aPos;
layout(location = 1) in vec2 aUv;
layout(location = 2) in vec4 aCol;
uniform vec2 uViewport;
out vec2 vUv;
out vec4 vCol;
void main()
{
    gl_Position = vec4(aPos.x / uViewport.x * 2.0 - 1.0, 1.0 - aPos.y / uViewport.y * 2.0, 0.0, 1.0);
    vUv = aUv;
    vCol = aCol;
}
)";
        const char *kFlatFragmentShader = R"(#version 330
in vec2 vUv;
in vec4 vCol;
uniform sampler2D uTex;
uniform int uBox;    // 0: the texel; n: the average of n x n taps across the window pixel's footprint
uniform vec2 uFoot;  // that footprint, in the texture's coordinates
uniform float uTexAlpha; // 255 / 128 for a texture whose alpha is still the GS's (a compressed replacement), else 1
out vec4 fragColor;
vec4 alphaScaled(vec4 t)
{
    return vec4(t.rgb, min(t.a * uTexAlpha, 1.0));
}
void main()
{
    if (uBox <= 0)
    {
        fragColor = alphaScaled(texture(uTex, vUv)) * vCol;
        return;
    }
    vec4 sum = vec4(0.0);
    for (int j = 0; j < uBox; ++j)
        for (int i = 0; i < uBox; ++i)
            sum += alphaScaled(texture(uTex, vUv + ((vec2(i, j) + 0.5) / float(uBox) - 0.5) * uFoot));
    fragColor = sum / float(uBox * uBox) * vCol;
}
)";

        double secondsNow() { return std::chrono::duration<double>(std::chrono::steady_clock::now().time_since_epoch()).count(); }

        struct FlatVertex
        {
            float x, y, u, v;
            uint8_t rgba[4];
        };
        static_assert(sizeof(FlatVertex) == 20u, "FlatVertex: five 4-byte fields");

        enum class FlatBlend
        {
            Alpha,         // SRC_ALPHA, ONE_MINUS_SRC_ALPHA
            Additive,      // SRC_ALPHA, ONE
            AdditiveByDestination,
            DestinationBySource,
            AlphaOnly,
            Premultiplied, // ONE, ONE_MINUS_SRC_ALPHA
            Replace,       // ONE, ZERO: the frame as it is, its alpha ignored
        };

        gl::GLuint compileShader(gl::GLenum type, const char *source)
        {
            const gl::Api &g = gl::api();
            const gl::GLuint shader = g.CreateShader(type);
            g.ShaderSource(shader, 1, &source, nullptr);
            g.CompileShader(shader);
            gl::GLint ok = 0;
            g.GetShaderiv(shader, gl::kCompileStatus, &ok);
            if (!ok)
            {
                char log[2048] = {};
                g.GetShaderInfoLog(shader, sizeof(log) - 1, nullptr, log);
                std::fprintf(stderr, "[renderer] shader compile failed: %s\n", log);
                g.DeleteShader(shader);
                return 0;
            }
            return shader;
        }

        // Mesa's software drivers (llvmpipe, softpipe: no graphics card) get the noperspective values of a triangle that
        // reaches the camera wrong where they clip it: Twisted Metal: Black's ground, next to the camera, came out black.
        // There the shaders blend in screen space themselves: a value times w and w itself, both in perspective, whose
        // quotient is the value linear on the screen. Intel's take the same way: water and light shafts reaching the
        // camera flickered on a UHD 630 (Steambot Chronicles' Cuckoo Forest), which no other card showed; the picture is
        // the same either way where noperspective is right. Every other driver keeps noperspective.
        // PS2X_SHADER_BLEND=1 / 0: in the shaders, or not, whatever the driver.
        bool screenBlendInShader()
        {
            if (const char *e = std::getenv("PS2X_SHADER_BLEND"); e && (*e == '0' || *e == '1'))
                return *e == '1';
            const char *renderer = reinterpret_cast<const char *>(gl::api().GetString(gl::kRenderer));
            return renderer && (std::strstr(renderer, "llvmpipe") || std::strstr(renderer, "softpipe") ||
                                std::strstr(renderer, "Intel"));
        }

        gl::GLuint linkProgram(const char *vertex, const char *fragment)
        {
            const gl::Api &g = gl::api();
            const gl::GLuint vs = compileShader(gl::kVertexShader, vertex), fs = compileShader(gl::kFragmentShader, fragment);
            if (!vs || !fs)
                return 0;
            const gl::GLuint program = g.CreateProgram();
            g.AttachShader(program, vs);
            g.AttachShader(program, fs);
            g.LinkProgram(program);
            g.DeleteShader(vs);
            g.DeleteShader(fs);
            gl::GLint ok = 0;
            g.GetProgramiv(program, gl::kLinkStatus, &ok);
            if (!ok)
            {
                char log[2048] = {};
                g.GetProgramInfoLog(program, sizeof(log) - 1, nullptr, log);
                std::fprintf(stderr, "[renderer] shader link failed: %s\n", log);
                g.DeleteProgram(program);
                return 0;
            }
            return program;
        }

        void setFlatBlend(FlatBlend blend)
        {
            const gl::Api &g = gl::api();
            const bool alphaOnly=blend==FlatBlend::AlphaOnly;
            g.ColorMask(alphaOnly?gl::kFalse:gl::kTrue,alphaOnly?gl::kFalse:gl::kTrue,alphaOnly?gl::kFalse:gl::kTrue,gl::kTrue);
            g.Enable(gl::kBlend);
            g.BlendEquation(gl::kFuncAdd);
            switch (blend)
            {
            case FlatBlend::Alpha: g.BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha); break;
            case FlatBlend::Additive: g.BlendFunc(gl::kSrcAlpha, gl::kOne); break;
            case FlatBlend::AdditiveByDestination: g.BlendFunc(gl::kDstAlpha,gl::kOne); break;
            case FlatBlend::DestinationBySource: g.BlendFunc(gl::kOne,gl::kSrcAlpha); break;
            case FlatBlend::AlphaOnly: g.BlendFunc(gl::kOne,gl::kZero); break;
            case FlatBlend::Premultiplied: g.BlendFunc(gl::kOne, gl::kOneMinusSrcAlpha); break;
            case FlatBlend::Replace: g.BlendFunc(gl::kOne, gl::kZero); break;
            }
        }
    }

    struct Renderer::Gpu
    {
        struct DrawProgram
        {
            gl::GLuint shader = 0;
            gl::GLint locM = -1, locScreen = -1, locDepthMax = -1, locDepthClamp = -1, locUvMap = -1, locUvBounds = -1, locBoundsFootprint = -1, locDirectColour = -1, locTex = -1, locTextured = -1, locTarget = -1,
                      locAlphaTest = -1, locAlphaFunc = -1, locUseQ = -1, locAlphaRef = -1, locOpaque = -1, locFog = -1, locTextureFunction = -1, locTextureAlpha = -1, locFogColour = -1,
                      locLevels = -1, locLevelGain = -1, locLevelHigh = -1, locLevelLow = -1,
                      locImageRadius=-1,locImageStep=-1,locImageKernel=-1,locImageDepth=-1,locImageDepthColours=-1,locImageDepthTex=-1,
                      locImageWeights=-1,locImageSize=-1,locImageAlpha=-1,locImageAlphaTex=-1,
                      locImagePalette=-1,locImagePaletteTex=-1,locImagePaletteWeights=-1,
                      locImageChain=-1,locImageChainTaps=-1,locImageChainColour=-1,locGsArithmetic=-1,
                      locShaderBlend=-1,locAlphaWeighted=-1,locSharpPixels=-1,locTruncatedAdd=-1,locTruncatedAlpha=-1,locBlendForm=-1,locBlendFix=-1,locBlendDestination=-1,locDate=-1,locDateTex=-1,
                      locLodMode = -1, locLodScale = -1, locLodBias = -1;

            void loadUniforms()
            {
                const gl::Api &g = gl::api();
                locM = g.GetUniformLocation(shader, "uM");
                locScreen = g.GetUniformLocation(shader, "uScreen");
                locDepthMax = g.GetUniformLocation(shader, "uDepthMax");
                locDepthClamp = g.GetUniformLocation(shader, "uDepthClamp");
                locUvMap = g.GetUniformLocation(shader, "uUvMap");
                locUvBounds = g.GetUniformLocation(shader, "uUvBounds");
                locBoundsFootprint = g.GetUniformLocation(shader, "uBoundsFootprint");
                locTex = g.GetUniformLocation(shader, "uTex");
                locTextured = g.GetUniformLocation(shader, "uTextured");
                locDirectColour = g.GetUniformLocation(shader, "uDirectColour");
                locTarget = g.GetUniformLocation(shader, "uTarget");
                locAlphaTest = g.GetUniformLocation(shader, "uAlphaTest");
                locAlphaRef = g.GetUniformLocation(shader, "uAlphaRef");
                locAlphaFunc = g.GetUniformLocation(shader, "uAlphaFunc");
                locUseQ = g.GetUniformLocation(shader, "uUseQ");
                locOpaque = g.GetUniformLocation(shader, "uOpaque");
                locFog = g.GetUniformLocation(shader, "uFog");
                locFogColour = g.GetUniformLocation(shader, "uFogColour");
                locLevels = g.GetUniformLocation(shader, "uLevels");
                locLevelGain = g.GetUniformLocation(shader, "uLevelGain");
                locLevelHigh = g.GetUniformLocation(shader, "uLevelHigh");
                locLevelLow = g.GetUniformLocation(shader, "uLevelLow");
                locImageRadius=g.GetUniformLocation(shader,"uImageRadius");
                locImageStep=g.GetUniformLocation(shader,"uImageStep");
                locImageKernel=g.GetUniformLocation(shader,"uImageKernel[0]");
                locImageDepth=g.GetUniformLocation(shader,"uImageDepth");
                locImageDepthColours=g.GetUniformLocation(shader,"uImageDepthColours");
                locImageDepthTex=g.GetUniformLocation(shader,"uImageDepthTex");
                locImageWeights=g.GetUniformLocation(shader,"uImageWeights[0]");
                locImageSize=g.GetUniformLocation(shader,"uImageSize");
                locImageAlpha=g.GetUniformLocation(shader,"uImageAlpha");
                locImageAlphaTex=g.GetUniformLocation(shader,"uImageAlphaTex");
                locImagePalette=g.GetUniformLocation(shader,"uImagePalette");
                locImagePaletteTex=g.GetUniformLocation(shader,"uImagePaletteTex");
                locImagePaletteWeights=g.GetUniformLocation(shader,"uImagePaletteWeights");
                locDate=g.GetUniformLocation(shader,"uDate");
                locDateTex=g.GetUniformLocation(shader,"uDateTex");
                locImageChain=g.GetUniformLocation(shader,"uImageChain");
                locImageChainTaps=g.GetUniformLocation(shader,"uImageChainTaps[0]");
                locImageChainColour=g.GetUniformLocation(shader,"uImageChainColour");
                locGsArithmetic=g.GetUniformLocation(shader,"uGsArithmetic");
                locShaderBlend=g.GetUniformLocation(shader,"uShaderBlend");locAlphaWeighted=g.GetUniformLocation(shader,"uAlphaWeighted");locSharpPixels=g.GetUniformLocation(shader,"uSharpPixels");locTruncatedAdd=g.GetUniformLocation(shader,"uTruncatedAdd");locTruncatedAlpha=g.GetUniformLocation(shader,"uTruncatedAlpha");locBlendForm=g.GetUniformLocation(shader,"uBlendForm");
                locBlendFix=g.GetUniformLocation(shader,"uBlendFix");locBlendDestination=g.GetUniformLocation(shader,"uBlendDestination");
                locTextureFunction = g.GetUniformLocation(shader, "uTextureFunction");
                locTextureAlpha = g.GetUniformLocation(shader, "uTextureAlpha");
                locLodMode = g.GetUniformLocation(shader, "uLodMode");
                locLodScale = g.GetUniformLocation(shader, "uLodScale");
                locLodBias = g.GetUniformLocation(shader, "uLodBias");
            }
        } draw, simple;
        gl::GLuint vao = 0, vbo = 0;
        size_t vboBytes = 0;
        gl::GLuint flatShader = 0;
        gl::GLint locViewport = -1, locFlatTex = -1, locFlatBox = -1, locFlatFoot = -1, locFlatTexAlpha = -1;
        // The flat shader's box filter for the next flushFlat (0: none): n x n taps over a footprint of foot (u, v).
        int flatBox = 0;
        float flatFoot[2] = {0.0f, 0.0f};
        // Material::depthFromTexture's program and its uniforms.
        gl::GLuint depthImageShader = 0;
        struct
        {
            gl::GLint m = -1, screen = -1, depthMax = -1, uvMap = -1, useQ = -1, tex = -1;
        } depthImage;
        gl::GLuint flatVao = 0, flatVbo = 0;
        size_t flatVboBytes = 0;
        std::vector<FlatVertex> flat; // the 2D being gathered for one draw
        gl::GLuint white = 0;         // 1 x 1 white: an untextured 2D draw
        // The frame's target (raylib's render texture: RGBA8 colour, a depth renderbuffer).
        gl::GLuint fbo = 0, colour = 0, depth = 0;
        gl::GLuint presentTo = 0; // the framebuffer present() was called with (the window's, or a capture's own)
        gl::GLuint imageDepth=0;
        int imageDepthWidth=0,imageDepthHeight=0;
        gl::GLuint blendDestination=0;   // the target before a GS-arithmetic image blend (blended in the shader)
        int blendDestinationWidth=0,blendDestinationHeight=0;
        int targetWidth = 0, targetHeight = 0;
        bool targetFiltered = false; // bilinear (render scale other than 1) rather than point
        gl::GLuint targetCopy = 0;   // Material::sampleTarget: the target's colour, copied per batch
        gl::GLuint dateCopy = 0;     // Material::destinationAlpha: the target so far, copied per batch
        int dateWidth = 0, dateHeight = 0;
        int copyWidth = 0, copyHeight = 0;
        // A fromFrame draw's copy of the render target it draws on (Material::source == the target drawn): its own
        // texture. Sharing targetCopy, a frame-sized copy, remade it at each change of size: twice a frame in the towns
        // (a 65 x 65 target between two frame copies), each time a new 5760 x 3240 texture and its mipmaps at render
        // scale 3, 26 ms of GPU time a frame on an RTX 5070 Ti (the stutter players saw at high render scales).
        gl::GLuint sourceCopy = 0;
        int sourceCopyWidth = 0, sourceCopyHeight = 0;
        struct Target {
            gl::GLuint fbo = 0, colour = 0, depth = 0;
            int width = 0, height = 0;
            // Its images at the other sizes it was drawn at, kept for a change back: a target a frame draws at two sizes
            // (a blur's quarter and sixteenth) was made again at each change, ten a present in VP2's forest, each one
            // waiting for the GPU (half a millisecond). At most kSpares.
            struct Spare { gl::GLuint colour = 0, depth = 0; int width = 0, height = 0; };
            std::vector<Spare> spares;
            // What fbo has attached, complete (checked when it was attached): attached and checked again only when it
            // changes (a check at each switch of target cost the driver's validation, dozens a present).
            gl::GLuint attachedColour = 0, attachedDepth = 0;
            int attachedDepthWidth = 0, attachedDepthHeight = 0;
        };
        static constexpr size_t kSpares = 4;
        Target auxiliary[Material::kAuxiliaryImages];
        gl::GLuint previousColour = 0;
        int previousWidth = 0, previousHeight = 0;
        uint64_t previousSerial = 0;
        bool auxiliaryTarget(unsigned n, int width, int height, bool shared) {
            const auto &g = gl::api();
            auto &t = auxiliary[n];
            if (!t.fbo) g.GenFramebuffers(1,&t.fbo);
            if (!t.colour || t.width != width || t.height != height) {
                // The images at this size: kept from an earlier use, else made (the ones at the size left are kept).
                if (t.colour) t.spares.push_back(Target::Spare{t.colour,t.depth,t.width,t.height});
                t.colour = t.depth = 0;
                for (auto it = t.spares.begin(); it != t.spares.end(); ++it)
                    if (it->width == width && it->height == height) {
                        t.colour = it->colour; t.depth = it->depth;
                        t.spares.erase(it);
                        break;
                    }
                if (!t.colour) {
                    t.colour = makeTexture(nullptr,width,height,gl::kClampToEdge);
                    g.GenRenderbuffers(1,&t.depth);
                    g.BindRenderbuffer(gl::kRenderbuffer,t.depth);
                    g.RenderbufferStorage(gl::kRenderbuffer,gl::kDepthComponent24,width,height);
                }
                while (t.spares.size() > kSpares) {
                    g.DeleteTextures(1,&t.spares.front().colour);
                    g.DeleteRenderbuffers(1,&t.spares.front().depth);
                    t.spares.erase(t.spares.begin());
                }
                t.width=width; t.height=height;
            }
            g.BindFramebuffer(gl::kFramebuffer,t.fbo);
            const gl::GLuint d = shared ? depth : t.depth;
            const int dw = shared ? targetWidth : t.width, dh = shared ? targetHeight : t.height;
            if (t.attachedColour != t.colour || t.attachedDepth != d || t.attachedDepthWidth != dw || t.attachedDepthHeight != dh) {
                g.FramebufferTexture2D(gl::kFramebuffer,gl::kColorAttachment0,gl::kTexture2D,t.colour,0);
                g.FramebufferRenderbuffer(gl::kFramebuffer,gl::kDepthAttachment,gl::kRenderbuffer,d);
                if (g.CheckFramebufferStatus(gl::kFramebuffer)!=gl::kFramebufferComplete) {
                    t.attachedColour = t.attachedDepth = 0;
                    return false;
                }
                t.attachedColour = t.colour; t.attachedDepth = d; t.attachedDepthWidth = dw; t.attachedDepthHeight = dh;
            }
            return true;
        }
        // The target changes size (the render scale, the window): what was made for the old one is freed. Kept, a 1080p
        // window's images at render scale 4 (7680 x 4320 each) stayed for the rest of the run, over 1 GB in VP2. The
        // auxiliary images of a size of their own (a shadow's 512 x 512) keep their contents.
        void dropSizedImages(int width, int height)
        {
            const gl::Api &g = gl::api();
            for (auto &t : auxiliary)
            {
                for (const auto &spare : t.spares) { g.DeleteTextures(1, &spare.colour); g.DeleteRenderbuffers(1, &spare.depth); }
                t.spares.clear();
                if (!t.colour || t.width != width || t.height != height)
                    continue;
                g.DeleteTextures(1, &t.colour);
                g.DeleteRenderbuffers(1, &t.depth);
                // The names may come back for other images: what the framebuffer has attached is gone with them.
                t.colour = t.depth = t.attachedColour = t.attachedDepth = 0;
                t.width = t.height = 0;
            }
            for (gl::GLuint *id : {&targetCopy, &sourceCopy, &blendDestination, &imageDepth})
            {
                if (*id != 0)
                    g.DeleteTextures(1, id);
                *id = 0;
            }
            copyWidth = copyHeight = sourceCopyWidth = sourceCopyHeight = 0;
            blendDestinationWidth = blendDestinationHeight = imageDepthWidth = imageDepthHeight = 0;
        }
        int maxAnisotropy = 1; // the GPU's (init)
        // Anti-aliasing (Renderer::antiAliasing): the frame's 3D drawn into msFbo, a multisampled colour and depth-stencil
        // of the target's size, and resolved (blitted) into fbo wherever the frame is read: the copies a material samples,
        // the depth an image pass reads, the depth tiles and the present. The auxiliary targets stay single-sampled; one
        // sharing the frame's depth gets the resolved depth. msSamples 0: none, fbo drawn directly.
        gl::GLuint msFbo = 0, msColour = 0, msDepth = 0;
        int msSamples = 0, msWidth = 0, msHeight = 0;
        int maxSamples = 1; // the GPU's (init)
        int msRefused = 0;  // samples the GPU refused at this size: not tried again until either changes
        gl::GLuint drawFbo() const { return msSamples ? msFbo : fbo; }
        // Anti-aliasing turned off: the frame's depth has only taken blits from the multisampled one until now, and would be
        // drawn into from the next frame on. A driver keeps a coarse depth beside it to refuse whole tiles early; on one
        // player's GPU that stayed wrong after the switch, and walls let what is behind them through in 8-pixel tiles
        // (Shinobido's issue #80), although the depth is cleared every frame. So a depth of its own, never blitted into,
        // made before the old one is freed: neither its name nor its memory comes back.
        void renewDepth()
        {
            if (fbo == 0 || depth == 0)
                return;
            const gl::Api &g = gl::api();
            gl::GLuint fresh = 0;
            g.GenRenderbuffers(1, &fresh);
            g.BindRenderbuffer(gl::kRenderbuffer, fresh);
            g.RenderbufferStorage(gl::kRenderbuffer, gl::kDepth24Stencil8, targetWidth, targetHeight);
            g.BindFramebuffer(gl::kFramebuffer, fbo);
            g.FramebufferRenderbuffer(gl::kFramebuffer, gl::kDepthStencilAttachment, gl::kRenderbuffer, fresh);
            const bool complete = g.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete;
            if (!complete)
                g.FramebufferRenderbuffer(gl::kFramebuffer, gl::kDepthStencilAttachment, gl::kRenderbuffer, depth);
            g.BindFramebuffer(gl::kFramebuffer, presentTo);
            if (!complete)
            {
                g.DeleteRenderbuffers(1, &fresh); // no memory for it: the old one, as it is
                return;
            }
            // The auxiliary targets that share the frame's depth take the new one at their next use.
            for (auto &t : auxiliary)
                if (t.attachedDepth == depth)
                    t.attachedDepth = 0;
            g.DeleteRenderbuffers(1, &depth);
            depth = fresh;
        }
        // The multisampled target for `samples` (clamped to the GPU's; under 2: none) at the target's size; false when the
        // GPU refuses it (then none).
        bool multisample(int samples)
        {
            const gl::Api &g = gl::api();
            samples = std::min(samples, maxSamples);
            if (samples < 2)
                samples = 0;
            if (samples == msSamples && (samples == 0 || (msWidth == targetWidth && msHeight == targetHeight)))
                return true;
            if (samples != 0 && samples == msRefused && msWidth == targetWidth && msHeight == targetHeight)
                return false;
            msSamples = 0;
            if (samples == 0)
            {
                // Turned off: its images are the largest of all (eight samples of a 4K target: 530 MB), not kept.
                if (msFbo != 0)
                {
                    g.DeleteFramebuffers(1, &msFbo);
                    g.DeleteRenderbuffers(1, &msColour);
                    g.DeleteRenderbuffers(1, &msDepth);
                }
                msFbo = msColour = msDepth = 0;
                msWidth = msHeight = 0;
                renewDepth();
                return true;
            }
            if (msFbo == 0)
            {
                g.GenFramebuffers(1, &msFbo);
                g.GenRenderbuffers(1, &msColour);
                g.GenRenderbuffers(1, &msDepth);
            }
            g.BindRenderbuffer(gl::kRenderbuffer, msColour);
            g.RenderbufferStorageMultisample(gl::kRenderbuffer, samples, gl::kRgba8, targetWidth, targetHeight);
            g.BindRenderbuffer(gl::kRenderbuffer, msDepth);
            g.RenderbufferStorageMultisample(gl::kRenderbuffer, samples, gl::kDepth24Stencil8, targetWidth, targetHeight);
            g.BindFramebuffer(gl::kFramebuffer, msFbo);
            g.FramebufferRenderbuffer(gl::kFramebuffer, gl::kColorAttachment0, gl::kRenderbuffer, msColour);
            g.FramebufferRenderbuffer(gl::kFramebuffer, gl::kDepthStencilAttachment, gl::kRenderbuffer, msDepth);
            const bool complete = g.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete;
            g.BindFramebuffer(gl::kFramebuffer, presentTo);
            msWidth = targetWidth;
            msHeight = targetHeight;
            msRefused = complete ? 0 : samples;
            if (!complete)
            {
                std::fprintf(stderr, "[renderer] the %d x %d target with %d samples is incomplete: no anti-aliasing\n", targetWidth,
                             targetHeight, samples);
                return false;
            }
            msSamples = samples;
            std::fprintf(stderr, "[renderer] anti-aliasing: %d samples a pixel\n", samples);
            return true;
        }
        // The multisampled frame resolved into fbo (colour, depth and stencil), which is left bound; without
        // anti-aliasing fbo is only bound. The blit takes the scissor and, on some drivers, the write masks: both opened
        // for it and given back.
        // Only the colour in one rectangle (bottom-up pixels): what a shader blend reads again between overlapping parts.
        void resolveColour(int x, int y, int width, int height)
        {
            const gl::Api &g = gl::api();
            if (msSamples == 0)
            {
                g.BindFramebuffer(gl::kFramebuffer, fbo);
                return;
            }
            gl::GLint scissor = 0, colourMask[4] = {1, 1, 1, 1};
            g.GetIntegerv(gl::kScissorTest, &scissor);
            g.GetIntegerv(gl::kColorWritemask, colourMask);
            g.Disable(gl::kScissorTest);
            g.ColorMask(gl::kTrue, gl::kTrue, gl::kTrue, gl::kTrue);
            g.BindFramebuffer(gl::kReadFramebuffer, msFbo);
            g.BindFramebuffer(gl::kDrawFramebuffer, fbo);
            const int was = times.kind;
            times.stamp(GpuTimes::Resolve);
            g.BlitFramebuffer(x, y, x + width, y + height, x, y, x + width, y + height, gl::kColorBufferBit, gl::kNearest);
            times.stamp(was);
            g.BindFramebuffer(gl::kFramebuffer, fbo);
            if (scissor)
                g.Enable(gl::kScissorTest);
            g.ColorMask(colourMask[0] ? gl::kTrue : gl::kFalse, colourMask[1] ? gl::kTrue : gl::kFalse,
                        colourMask[2] ? gl::kTrue : gl::kFalse, colourMask[3] ? gl::kTrue : gl::kFalse);
        }
        // PS2X_GPU_TIME=1: the GPU's time for each frame (timer queries, read a few frames later), split into the draws,
        // the shader blends, the frame copies and the multisampled frame's resolves, printed every 120 frames. =2: also
        // the costliest batches, by what they draw (each batch timed).
        struct GpuTimes
        {
            enum Kind { Draw, Resolve, Blend, Copy, End, Kinds };
            int kind = Draw; // what the GPU does from the last stamp on
            struct Frame { std::vector<gl::GLuint> queries; std::vector<int> kinds; std::vector<std::string> labels; size_t used = 0; bool pending = false; };
            int level = [] { const char *v = std::getenv("PS2X_GPU_TIME"); return v ? std::atoi(v) : 0; }();
            bool on = level > 0;
            std::map<std::string, std::pair<double, int>> batches; // label -> ms, batches
            Frame frames[4];
            int current = 0;
            double sums[Kinds] = {}, worst = 0;
            int counted = 0, resolves = 0;
            std::string batchLabel; // the batch being drawn (level 2): its draws after a copy or a resolve count for it
            void stamp(int kind, std::string label = {})
            {
                if (!on)
                    return;
                if (level >= 2)
                {
                    if (kind == Draw && label.empty())
                        label = batchLabel;
                    else if (kind == Draw)
                        batchLabel = label;
                }
                const gl::Api &g = gl::api();
                Frame &f = frames[current];
                if (!f.pending)
                    return; // before the first begin()
                if (f.used == f.queries.size())
                {
                    f.queries.push_back(0);
                    g.GenQueries(1, &f.queries.back());
                    f.kinds.push_back(0);
                    f.labels.emplace_back();
                }
                g.QueryCounter(f.queries[f.used], gl::kTimestamp);
                f.labels[f.used] = std::move(label);
                f.kinds[f.used++] = kind;
                this->kind = kind;
                if (kind == Resolve)
                    ++resolves;
            }
            // Before a frame's first draw: reads the oldest frame's results (waiting if the GPU has not finished it).
            void begin()
            {
                if (!on)
                    return;
                current = (current + 1) % 4;
                Frame &f = frames[current];
                if (f.pending && f.used > 1)
                {
                    const gl::Api &g = gl::api();
                    std::vector<gl::GLuint64> t(f.used);
                    for (size_t i = 0; i < f.used; ++i)
                        g.GetQueryObjectui64v(f.queries[i], gl::kQueryResult, &t[i]);
                    double total = 0;
                    for (size_t i = 0; i + 1 < f.used; ++i)
                    {
                        const double ms = static_cast<double>(t[i + 1] - t[i]) / 1e6;
                        sums[f.kinds[i]] += ms;
                        total += ms;
                        if (!f.labels[i].empty())
                        {
                            auto &b = batches[f.labels[i]];
                            b.first += ms;
                            ++b.second;
                        }
                    }
                    worst = std::max(worst, total);
                    if (++counted == 120)
                    {
                        std::fprintf(stderr, "[renderer] GPU time a frame: %.2f ms (worst %.2f): draws %.2f ms, shader blends %.2f ms, frame copies %.2f ms, "
                                     "resolves %.2f ms (%.1f a frame)\n",
                                     (sums[Draw] + sums[Resolve] + sums[Blend] + sums[Copy]) / counted, worst, sums[Draw] / counted,
                                     sums[Blend] / counted, sums[Copy] / counted, sums[Resolve] / counted, resolves / double(counted));
                        if (level >= 2)
                        {
                            std::vector<std::pair<double, std::string>> top;
                            for (const auto &[label, b] : batches)
                                top.push_back({b.first, label + " x" + std::to_string(b.second / counted)});
                            std::sort(top.rbegin(), top.rend());
                            for (size_t i = 0; i < top.size() && i < 12; ++i)
                                std::fprintf(stderr, "[renderer]   %6.2f ms  %s\n", top[i].first / counted, top[i].second.c_str());
                            batches.clear();
                        }
                        counted = 0; resolves = 0; worst = 0;
                        for (double &s : sums) s = 0;
                    }
                }
                f.used = 0;
                f.pending = true;
                stamp(Draw, level >= 2 ? "(the frame's start: clear)" : "");
            }
        } times;
        // withDepth false: the colour alone (a copy of the picture). A full resolve of a large multisampled target is
        // costly (5760 x 3240 at 8 samples, render scale 3: over 1 GB moved with its depth and stencil): only the
        // draws that read the depth take it.
        void resolve(bool withDepth = true)
        {
            const gl::Api &g = gl::api();
            if (msSamples == 0)
            {
                g.BindFramebuffer(gl::kFramebuffer, fbo);
                return;
            }
            if (!withDepth)
            {
                resolveColour(0, 0, targetWidth, targetHeight);
                return;
            }
            gl::GLint scissor = 0, depthMask = 1, colourMask[4] = {1, 1, 1, 1};
            g.GetIntegerv(gl::kScissorTest, &scissor);
            g.GetIntegerv(gl::kDepthWritemask, &depthMask);
            g.GetIntegerv(gl::kColorWritemask, colourMask);
            g.Disable(gl::kScissorTest);
            g.DepthMask(gl::kTrue);
            g.ColorMask(gl::kTrue, gl::kTrue, gl::kTrue, gl::kTrue);
            g.BindFramebuffer(gl::kReadFramebuffer, msFbo);
            g.BindFramebuffer(gl::kDrawFramebuffer, fbo);
            const int was = times.kind;
            times.stamp(GpuTimes::Resolve);
            g.BlitFramebuffer(0, 0, targetWidth, targetHeight, 0, 0, targetWidth, targetHeight,
                              gl::kColorBufferBit | gl::kDepthBufferBit | gl::kStencilBufferBit, gl::kNearest);
            times.stamp(was);
            g.BindFramebuffer(gl::kFramebuffer, fbo);
            if (scissor)
                g.Enable(gl::kScissorTest);
            g.DepthMask(depthMask ? gl::kTrue : gl::kFalse);
            g.ColorMask(colourMask[0] ? gl::kTrue : gl::kFalse, colourMask[1] ? gl::kTrue : gl::kFalse,
                        colourMask[2] ? gl::kTrue : gl::kFalse, colourMask[3] ? gl::kTrue : gl::kFalse);
        }
        struct GpuTexture
        {
            gl::GLuint id = 0;
            std::shared_ptr<const Texture> source; // held, so its address is not reused while compared
            int levels = 0;          // mip levels past 0 on the GPU
            bool generated = false;  // made from level 0 (the texture had none)
            TextureUpscale upscale;  // asked for when it was sent
            bool pending = false;    // its scaled copy not made yet: the texture as it is meanwhile
            int shift = 0;           // the texture's level 0 is the GPU's level `shift` (log2 of the copy's factor)
            uint64_t replacements = 0; // TextureReplacements::generation() when it was sent
            uint8_t holds = 0;         // what it was sent: 0 the texture as it is, 1 its upscaled copy, 2 its replacement
            size_t bytes = 0;        // sent to the GPU (generated levels not counted)
            const Texture *shared = nullptr; // a larger copy's: the GPU texture is sharedCopies' (not this slot's own)
            int anisotropy = 1;      // the texture's anisotropic filtering as last set (texture smoothing)
            double lastUsed = 0.0;   // the present that last drew it (presentNow): unused slots are let go (sweepTextures)
            bool compressed = false; // holds a compressed replacement's blocks (no generated levels; the overlay scales its alpha)
        };
        // Copies on the GPU by what they were sent from: the larger ones (replacements, upscaled copies), the same object
        // for the same texels (the replacements' and the upscaler's caches give it back), and the plain textures as they
        // are (`plain`). A slot whose key changed for the same texture (a game's texture manager moving it in its VRAM
        // gives it a new TEX0), or that takes turns between several, takes the copy already there instead of sending it
        // again. Copies no slot uses are kept, least recently used dropped first, up to kIdleCopyBytes; a plain one only
        // while something else holds its texture (dropUnheld).
        struct SharedCopy
        {
            gl::GLuint id = 0;
            std::shared_ptr<const Texture> copy;
            int levels = 0;
            size_t bytes = 0;
            int users = 0;
            std::list<const Texture *>::iterator idle;
            bool generated = false; // its levels made from level 0 (texture smoothing), kept for the next slot to take it
            bool plain = false;     // the texture as it is, not a larger copy
        };
        std::unordered_map<const Texture *, SharedCopy> sharedCopies;
        std::list<const Texture *> idleCopies; // users 0, most recent first
        size_t idleBytes = 0;
        static constexpr size_t kIdleCopyBytes = size_t(512) << 20;
        uint64_t sharedGeneration = 0; // TextureReplacements::generation() of the copies kept
        size_t textureBytes = 0;
        double textureStatsAt = 0.0;
        // The present's time (presentNow), for the slots' lastUsed; and when the slots were last swept.
        double now = 0.0;
        double sweptAt = 0.0;
        static constexpr double kUnusedSeconds = 30.0;
        // Larger copies (replacements, upscaled copies) sent to the GPU this present, in bytes: past kLargeUploadBytes the
        // others wait for a later present, drawn as they were meanwhile, so copies finishing together (a level's, the
        // workers' batch) never take a frame's time. The first of a present always goes.
        static constexpr size_t kLargeUploadBytes = size_t(4) << 20;
        size_t largeUploads = 0;
        void sent(GpuTexture &slot, const Texture &image)
        {
            const size_t bytes = render::textureBytes(image);
            textureBytes += bytes - slot.bytes;
            slot.bytes = bytes;
            ++uploads;
            uploadedBytes += bytes;
        }
        uint64_t uploads = 0, uploadedBytes = 0; // every texture sent, for the stats (PS2X_TEXTURE_STATS)
        std::unordered_map<uint64_t, GpuTexture> textures;
        // The overlay's textures, their alpha from the GS's (0x80 is 1.0) to 255. By the texture's key when it has one
        // (a picture that changes: one slot, its image replaced), else its address.
        std::unordered_map<uint64_t, GpuTexture> overlayTextures;
        gl::GLuint displayPicture = 0; // the display's circuit 2 picture (bozo::render::displayPicture), its version
        uint64_t displayPictureVersion = 0;
        // The depth tiles read into a ring of pixel-pack buffers, each read fenced and taken at a later present once its
        // fence has passed, never waited for. (One buffer, mapped at the present after its read, waited there for the
        // GPU to finish that whole frame: in a 1P match the window thread blocked there ~70% of the time and the
        // presents fell to 15-45 a second while the game kept 60.)
        // A run of tiles along a tile row (tx0 to tx1), read as one rectangle: width x height depth words at offset.
        struct DepthRun
        {
            int ty, tx0, tx1, width, height;
            size_t offset;
        };
        struct DepthRead
        {
            gl::GLuint pbo = 0;
            size_t bytes = 0;
            gl::GLsync fence = nullptr;  // set while the read is in flight
            std::vector<DepthRun> runs;  // what the buffer holds, run by run
            size_t used = 0;             // its bytes
            int width = 0, height = 0;
            uint64_t serial = 0;         // which read it was (the newest completed one is taken)
            uint64_t frame = 0;          // the serial of the frame it was read from
        };
        static constexpr int kDepthReads = 3;
        DepthRead depthReads[kDepthReads];
        int depthNext = 0; // the slot the next read tries first
        uint64_t depthSerial = 0;

        gl::GLuint makeTexture(const uint32_t *rgba, int width, int height, gl::GLenum wrap)
        {
            const gl::Api &g = gl::api();
            gl::GLuint id = 0;
            g.GenTextures(1, &id);
            g.BindTexture(gl::kTexture2D, id);
            g.PixelStorei(gl::kUnpackAlignment, 4);
            g.TexImage2D(gl::kTexture2D, 0, static_cast<gl::GLint>(gl::kRgba8), width, height, 0, gl::kRgba, gl::kUnsignedByte, rgba);
            g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kLinear));
            g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, static_cast<gl::GLint>(gl::kLinear));
            g.TexParameteri(gl::kTexture2D, gl::kTextureWrapS, static_cast<gl::GLint>(wrap));
            g.TexParameteri(gl::kTexture2D, gl::kTextureWrapT, static_cast<gl::GLint>(wrap));
            return id;
        }

        // A compressed replacement's texture (Texture::blocks), every level of it: the GPU takes the blocks as they are.
        // compressedOk: the driver took BC7 when init() tried it (else such a replacement is never used).
        bool compressedOk = false;
        gl::GLuint makeCompressedTexture(const Texture &image, gl::GLenum wrap, int &levels)
        {
            const gl::Api &g = gl::api();
            gl::GLuint id = 0;
            g.GenTextures(1, &id);
            g.BindTexture(gl::kTexture2D, id);
            levels = -1;
            for (size_t n = 0; n < image.blocks.size(); ++n)
            {
                const int width = std::max(1, static_cast<int>(image.width >> n)), height = std::max(1, static_cast<int>(image.height >> n));
                g.CompressedTexImage2D(gl::kTexture2D, static_cast<gl::GLint>(n), image.compressedFormat, width, height, 0,
                                       static_cast<gl::GLsizei>(image.blocks[n].size()), image.blocks[n].data());
                levels = static_cast<int>(n);
            }
            levels = std::max(levels, 0);
            g.TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, levels);
            g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kLinear));
            g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, static_cast<gl::GLint>(gl::kLinear));
            g.TexParameteri(gl::kTexture2D, gl::kTextureWrapS, static_cast<gl::GLint>(wrap));
            g.TexParameteri(gl::kTexture2D, gl::kTextureWrapT, static_cast<gl::GLint>(wrap));
            return id;
        }

        // Whether the slot's GPU copy must be sent again: another texture, other upscaling, or its scaled copy made since.
        // `scaled`: that copy (null: the texture as it is).
        bool stale(GpuTexture &slot, const std::shared_ptr<const Texture> &source, TextureUpscale upscale, bool wrapU, bool wrapV,
                   std::shared_ptr<const Texture> &scaled)
        {
            TextureReplacements &replacements = TextureReplacements::instance();
            const uint64_t generation = replacements.generation();
            const bool same = slot.id != 0 && slot.source == source && slot.upscale == upscale && slot.replacements == generation;
            if (same && !slot.pending)
                return false;
            // A replacement first (the player's own texture), else the upscaled copy, else the texture as it is.
            bool loading = false;
            if (source->asset)
                scaled = replacements.find(source, loading);
            if (scaled && scaled->compressedFormat != 0u && !compressedOk)
                scaled.reset(); // a BC7 replacement the driver cannot take: the texture as it is
            uint8_t wanted = scaled ? 2u : 0u;
            // No upscaled copy for a texture whose replacement is being read: the workers would make one only to drop it.
            if (!scaled && !loading && upscale.on())
            {
                scaled = TextureUpscaler::instance().find(source, upscale, wrapU, wrapV);
                wanted = scaled ? 1u : 0u;
            }
            if (scaled && !(same && wanted <= slot.holds) && !sharedCopies.count(scaled.get()))
            {
                // A larger copy to send: within this present's upload budget, else at a later present (drawn as it was).
                const size_t bytes = render::textureBytes(*scaled);
                if (largeUploads + bytes > kLargeUploadBytes && largeUploads != 0u)
                {
                    scaled.reset();
                    wanted = 0u;
                    loading = true;
                }
                else
                    largeUploads += bytes;
            }
            const bool pending = loading || (upscale.on() && !scaled);
            if (same && wanted <= slot.holds)
            {
                // Nothing better than what the GPU has yet (a replacement still loading, an upscaled copy being made).
                if (wanted < slot.holds)
                    scaled.reset();
                slot.pending = pending;
                return false;
            }
            slot.holds = wanted;
            slot.upscale = upscale;
            slot.replacements = generation;
            slot.pending = pending;
            slot.shift = 0;
            for (uint32_t f = scaled ? scaled->width / std::max(1u, source->width) : 1u; f > 1u; f >>= 1)
                ++slot.shift;
            return true;
        }

        // compressed: set when the texture holds a compressed replacement (its alpha still the GS's: drawn scaled).
        gl::GLuint overlayTexture(const std::shared_ptr<const Texture> &source, TextureUpscale upscale, bool &compressed)
        {
            GpuTexture &slot = overlayTextures[source->key != 0u ? source->key : reinterpret_cast<uintptr_t>(source.get())];
            slot.lastUsed = now;
            std::shared_ptr<const Texture> scaled;
            if (stale(slot, source, upscale, false, false, scaled))
            {
                if (slot.id != 0)
                    gl::api().DeleteTextures(1, &slot.id);
                const Texture &image = scaled ? *scaled : *source;
                slot.compressed = image.compressedFormat != 0u;
                if (slot.compressed)
                {
                    // Its alpha scaled as it is drawn (flushFlat's texAlpha): the blocks cannot be changed here.
                    int levels = 0;
                    slot.id = makeCompressedTexture(image, gl::kClampToEdge, levels);
                    gl::api().TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, 0);
                }
                else
                {
                    std::vector<uint32_t> rgba(image.rgba);
                    for (uint32_t &c : rgba)
                        c = (c & 0xffffffu) | (std::min<uint32_t>(255u, ((c >> 24) * 255u + 64u) / 128u) << 24);
                    slot.id = makeTexture(rgba.data(), static_cast<int>(image.width), static_cast<int>(image.height), gl::kClampToEdge);
                }
                slot.source = source;
                sent(slot, image);
            }
            compressed = slot.compressed;
            return slot.id;
        }

        // The slots no present drew for kUnusedSeconds let go, every few seconds. Kept, a slot held its texture and, for a
        // replacement or an upscaled copy, that copy's pixels in memory (SharedCopy::copy) for as long as the game ran:
        // nearly every slot stays in use, so its copy never went idle and kIdleCopyBytes never applied. With an HD pack
        // every replacement ever drawn stayed in RAM (1876 of them, 3.1 GB, after 13 minutes of Soulcalibur III, the
        // replacements' own budget 2 GB), growing to the end. Let go, a shared copy goes idle (dropped past kIdleCopyBytes)
        // and the replacements' cache alone decides what stays; a texture drawn again is sent again.
        // A texture's highest alpha (the GS's, 0x80 = 1.0), by the texture, kept while it lives.
        struct AlphaEntry
        {
            std::weak_ptr<const Texture> texture;
            uint32_t most = 0;
        };
        std::unordered_map<const Texture *, AlphaEntry> alphaMost;
        uint32_t mostAlpha(const std::shared_ptr<const Texture> &texture)
        {
            AlphaEntry &entry = alphaMost[texture.get()];
            if (entry.texture.lock() != texture)
            {
                if (alphaMost.size() > 4096u) // the entries of textures let go
                {
                    for (auto it = alphaMost.begin(); it != alphaMost.end();)
                        it = it->second.texture.expired() && it->first != texture.get() ? alphaMost.erase(it) : std::next(it);
                }
                AlphaEntry &fresh = alphaMost[texture.get()];
                fresh.texture = texture;
                fresh.most = texture->compressedFormat != 0u ? 0x80u : 0u; // a replacement's: as drawn (texAlpha), to 1.0
                for (uint32_t c : texture->rgba)
                    fresh.most = std::max(fresh.most, c >> 24);
                return fresh.most;
            }
            return entry.most;
        }
        void sweepTextures()
        {
            dropUnheld();
            if (now - sweptAt < 5.0)
                return;
            sweptAt = now;
            for (auto it = textures.begin(); it != textures.end();)
                if (now - it->second.lastUsed > kUnusedSeconds)
                {
                    release(it->second);
                    it = textures.erase(it);
                }
                else
                    ++it;
            for (auto it = overlayTextures.begin(); it != overlayTextures.end();)
                if (now - it->second.lastUsed > kUnusedSeconds)
                {
                    if (it->second.id != 0)
                    {
                        gl::api().DeleteTextures(1, &it->second.id);
                        textureBytes -= it->second.bytes;
                    }
                    it = overlayTextures.erase(it);
                }
                else
                    ++it;
        }

        void dropIdle(size_t keep)
        {
            while (idleBytes > keep && !idleCopies.empty())
            {
                const auto it = sharedCopies.find(idleCopies.back());
                idleCopies.pop_back();
                gl::api().DeleteTextures(1, &it->second.id);
                idleBytes -= it->second.bytes;
                textureBytes -= it->second.bytes;
                sharedCopies.erase(it);
            }
        }

        // The idle plain copies whose texture nothing but this cache holds any more, let go a few times a second: no draw
        // can ask for that texture again (a movie's pictures, a texture decoded anew after its texels changed). Kept to
        // kIdleCopyBytes, a movie filled that much memory, on the GPU and in RAM, with pictures already shown.
        double unheldAt = 0.0;
        static constexpr double kUnheldSeconds = 0.25;
        void dropUnheld()
        {
            if (idleCopies.empty() || now - unheldAt < kUnheldSeconds)
                return;
            unheldAt = now;
            for (auto idle = idleCopies.begin(); idle != idleCopies.end();)
            {
                const auto it = sharedCopies.find(*idle);
                if (!it->second.plain || it->second.copy.use_count() > 1)
                {
                    ++idle;
                    continue;
                }
                gl::api().DeleteTextures(1, &it->second.id);
                idleBytes -= it->second.bytes;
                textureBytes -= it->second.bytes;
                idle = idleCopies.erase(idle);
                sharedCopies.erase(it);
            }
        }

        // The slot's GPU texture let go: its own deleted, a shared copy's use counted down (kept, idle).
        void release(GpuTexture &slot)
        {
            if (slot.shared)
            {
                SharedCopy &c = sharedCopies[slot.shared];
                if (--c.users == 0)
                {
                    idleCopies.push_front(slot.shared);
                    c.idle = idleCopies.begin();
                    idleBytes += c.bytes;
                    dropIdle(kIdleCopyBytes);
                }
            }
            else if (slot.id != 0)
            {
                gl::api().DeleteTextures(1, &slot.id);
                textureBytes -= slot.bytes;
            }
            slot.id = 0;
            slot.bytes = 0;
            slot.shared = nullptr;
            slot.anisotropy = 0; // unknown for the GPU texture it takes next (another slot's shared copy may have set it)
        }

        gl::GLuint texture(uint64_t key, const std::shared_ptr<const Texture> &source, TextureUpscale upscale, bool wrapU, bool wrapV)
        {
            GpuTexture &slot = textures[key];
            slot.lastUsed = now;
            std::shared_ptr<const Texture> scaled;
            if (const uint64_t generation = TextureReplacements::instance().generation(); generation != sharedGeneration)
            {
                sharedGeneration = generation; // replacements changed (another pack, off, a hot reload): idle copies dropped
                dropIdle(0);
            }
            if (stale(slot, source, upscale, wrapU, wrapV, scaled))
            {
                release(slot);
                // The texture as it is is a shared copy too (by the texture): a slot whose key takes turns between
                // textures (a game reusing its VRAM every frame) takes each one's GPU texture back, its generated levels
                // with it, instead of sending it and making its levels again (Shinobido_WOTN_Recomp issue #26: about 800
                // levels made a second with texture smoothing, the GPU's time a frame 4 ms to 14 ms, spikes past 100 ms;
                // issue #62: without it, about 2000 textures sent a second, 100 MB, and a fifth fewer pictures).
                const bool shareSource = !scaled && source->levels.empty() && source->compressedFormat == 0u;
                const Texture *const shareKey = scaled ? scaled.get() : shareSource ? source.get() : nullptr;
                if (shareKey)
                {
                    const auto found = sharedCopies.find(shareKey);
                    if (found != sharedCopies.end())
                    {
                        SharedCopy &c = found->second;
                        if (c.users++ == 0)
                        {
                            idleCopies.erase(c.idle);
                            idleBytes -= c.bytes;
                        }
                        slot.id = c.id;
                        slot.shared = shareKey;
                        slot.source = source;
                        slot.levels = c.levels;
                        slot.compressed = shareKey->compressedFormat != 0u;
                        slot.generated = slot.compressed || c.generated;
                        return slot.id;
                    }
                }
                const Texture &image = scaled ? *scaled : *source;
                slot.compressed = image.compressedFormat != 0u;
                if (slot.compressed)
                {
                    // Its whole chain from the file; nothing generated (the GPU cannot for a compressed texture).
                    slot.id = makeCompressedTexture(image, gl::kRepeat, slot.levels);
                    slot.source = source;
                    sent(slot, image);
                    slot.generated = true;
                    if (scaled)
                    {
                        SharedCopy &c = sharedCopies[scaled.get()];
                        c = SharedCopy{slot.id, scaled, slot.levels, slot.bytes, 1, {}};
                        slot.shared = scaled.get();
                    }
                    return slot.id;
                }
                slot.id = makeTexture(image.rgba.data(), static_cast<int>(image.width), static_cast<int>(image.height), gl::kRepeat);
                slot.source = source;
                sent(slot, image);
                slot.levels = 0;
                slot.generated = false;
                const gl::Api &g = gl::api();
                for (const std::vector<uint32_t> &level : image.levels)
                {
                    const int n = slot.levels + 1;
                    const int width = std::max(1, static_cast<int>(image.width >> n)), height = std::max(1, static_cast<int>(image.height >> n));
                    if (level.size() < static_cast<size_t>(width) * static_cast<size_t>(height))
                        break;
                    g.TexImage2D(gl::kTexture2D, n, static_cast<gl::GLint>(gl::kRgba8), width, height, 0, gl::kRgba, gl::kUnsignedByte, level.data());
                    slot.levels = n;
                    if (width == 1 && height == 1)
                        break;
                }
                g.TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, slot.levels);
                if (shareKey) // the slot's texture becomes a shared copy
                {
                    SharedCopy &c = sharedCopies[shareKey];
                    c = SharedCopy{slot.id, scaled ? scaled : source, slot.levels, slot.bytes, 1, {}, false, shareSource};
                    slot.shared = shareKey;
                }
            }
            return slot.id;
        }

        // The texture bound, its mip levels and filters as the material samples them: the uniforms that choose the level.
        // The texture's levels made from its level 0 (the GPU's level `shift`) once, when it has none of its own.
        void generateLevels(GpuTexture &slot)
        {
            const gl::Api &g = gl::api();
            if (slot.levels != slot.shift || slot.generated || slot.compressed || !slot.source || !slot.source->levels.empty())
                return;
            if (slot.shift != 0)
                g.TexParameteri(gl::kTexture2D, gl::kTextureBaseLevel, slot.shift);
            g.TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, 1000);
            g.GenerateMipmap(gl::kTexture2D);
            if (slot.shift != 0)
                g.TexParameteri(gl::kTexture2D, gl::kTextureBaseLevel, 0);
            uint32_t size = std::max(slot.source->width, slot.source->height);
            while (size > 1u)
                size >>= 1, ++slot.levels;
            slot.generated = true;
            if (slot.shared) // the shared copy keeps them, for the next slot to take it
                if (const auto it = sharedCopies.find(slot.shared); it != sharedCopies.end())
                    it->second.levels = slot.levels, it->second.generated = true;
        }
        void setAnisotropy(GpuTexture &slot, int anisotropy)
        {
            anisotropy = std::clamp(anisotropy, 1, maxAnisotropy);
            if (slot.anisotropy == anisotropy)
                return;
            gl::api().TexParameterf(gl::kTexture2D, gl::kTextureMaxAnisotropy, static_cast<float>(anisotropy));
            slot.anisotropy = anisotropy;
        }

        // nearest: the draw's texels point sampled (Material::nearest, or Renderer::setPixelTextures: pixels).
        void sampleLevels(uint64_t key, const Material &m, const DrawProgram &program, bool pixels)
        {
            const gl::Api &g = gl::api();
            const Material::Mipmap &mip = m.mipmap;
            const bool nearest = m.nearest || pixels;
            GpuTexture &slot = textures[key];
            // Texture smoothing (Renderer::setTextureSmoothing): a draw without levels of its own samples generated ones,
            // trilinear by the screen footprint, with anisotropic filtering past 1 (a nearest draw: smoothFar's, where
            // the texture is minified; the magnification filter stays point).
            const int smoothing = Renderer::instance().textureSmoothing();
            if (mip.levels == 0u && smoothing > 0 && (!m.nearest || m.smoothFar) && slot.source) // (pixels: its magnification stays point)
            {
                generateLevels(slot);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, slot.levels);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, gl::kLinearMipmapLinear);
                g.TexParameterf(gl::kTexture2D, gl::kTextureLodBias, 0.0f);
                g.Uniform1i(program.locLodMode, 0);
                setAnisotropy(slot, smoothing);
                return;
            }
            if (maxAnisotropy > 1)
                setAnisotropy(slot, 1);
            if (mip.levels == 0u && slot.shift != 0 && slot.levels >= slot.shift)
            {
                // A larger copy (upscaled or replaced) of a texture drawn without levels: its levels down to the texture's
                // own size, so a minified draw samples what it did and a magnified one gets the detail (the larger level
                // alone would alias and cost bandwidth where the texture is far).
                g.TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, slot.shift);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, nearest ? gl::kNearestMipmapNearest : gl::kLinearMipmapLinear);
                g.TexParameterf(gl::kTexture2D, gl::kTextureLodBias, 0.0f);
                g.Uniform1i(program.locLodMode, 0);
                return;
            }
            if (mip.levels == 0u)
            {
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, nearest ? gl::kNearest : gl::kLinear);
                g.Uniform1i(program.locLodMode, 0);
                return;
            }
            generateLevels(slot);
            g.TexParameteri(gl::kTexture2D, gl::kTextureMaxLevel, std::min<int>(mip.levels + slot.shift, slot.levels));
            static constexpr gl::GLenum kFilters[2][2] = {{gl::kNearestMipmapNearest, gl::kNearestMipmapLinear},
                                                         {gl::kLinearMipmapNearest, gl::kLinearMipmapLinear}};
            g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, kFilters[mip.linearTexel && !(pixels && smoothing == 0)][mip.linearLevels]);
            g.TexParameterf(gl::kTexture2D, gl::kTextureLodBias, mip.lod == Material::Mipmap::Lod::Screen ? mip.bias : 0.0f);
            g.Uniform1i(program.locLodMode, static_cast<int>(mip.lod));
            g.Uniform1f(program.locLodScale, static_cast<float>(1u << mip.shift));
            g.Uniform1f(program.locLodBias, mip.bias + static_cast<float>(slot.shift));
        }

        bool init()
        {
            const gl::Api &g = gl::api();
            std::string version = "#version 330\n", vertex = kVertexShader; // (its first line is the same)
            if (screenBlendInShader())
            {
                const char *define = "#define SCREEN_BLEND_IN_SHADER\n";
                vertex.insert(version.size(), define);
                version += define;
            }
            draw.shader = linkProgram(vertex.c_str(), (version + kFragmentShader).c_str());
            simple.shader = linkProgram(vertex.c_str(), (version + "#define SIMPLE_DRAW\n" + kFragmentShader).c_str());
            flatShader = linkProgram(kFlatVertexShader, kFlatFragmentShader);
            depthImageShader = linkProgram(kVertexShader, kDepthImageFragmentShader);
            if (draw.shader == 0 || flatShader == 0 || depthImageShader == 0)
                return false;
            draw.loadUniforms();
            if (simple.shader)
                simple.loadUniforms();
            depthImage.m = g.GetUniformLocation(depthImageShader, "uM");
            depthImage.screen = g.GetUniformLocation(depthImageShader, "uScreen");
            depthImage.depthMax = g.GetUniformLocation(depthImageShader, "uDepthMax");
            depthImage.uvMap = g.GetUniformLocation(depthImageShader, "uUvMap");
            depthImage.useQ = g.GetUniformLocation(depthImageShader, "uUseQ");
            depthImage.tex = g.GetUniformLocation(depthImageShader, "uTex");
            {
                // The GPU's anisotropic filtering limit (1: none; a driver without the extension sets an error, cleared).
                gl::GLint most = 1;
                g.GetIntegerv(gl::kMaxTextureMaxAnisotropy, &most);
                if (g.GetError() != 0)
                    most = 1;
                maxAnisotropy = std::max(1, static_cast<int>(most));
                gl::GLint samples = 1;
                g.GetIntegerv(gl::kMaxSamples, &samples);
                if (g.GetError() != 0)
                    samples = 1;
                maxSamples = std::max(1, static_cast<int>(samples));
            }
            locViewport = g.GetUniformLocation(flatShader, "uViewport");
            locFlatTex = g.GetUniformLocation(flatShader, "uTex");
            locFlatTexAlpha = g.GetUniformLocation(flatShader, "uTexAlpha");
            locFlatBox = g.GetUniformLocation(flatShader, "uBox");
            locFlatFoot = g.GetUniformLocation(flatShader, "uFoot");
            g.GenVertexArrays(1, &vao);
            g.GenVertexArrays(1, &flatVao);
            g.GenBuffers(1, &flatVbo);
            g.BindVertexArray(flatVao);
            g.BindBuffer(gl::kArrayBuffer, flatVbo);
            g.VertexAttribPointer(0, 2, gl::kFloat, gl::kFalse, sizeof(FlatVertex), reinterpret_cast<const void *>(0));
            g.VertexAttribPointer(1, 2, gl::kFloat, gl::kFalse, sizeof(FlatVertex), reinterpret_cast<const void *>(8));
            g.VertexAttribPointer(2, 4, gl::kUnsignedByte, gl::kTrue, sizeof(FlatVertex), reinterpret_cast<const void *>(16));
            g.EnableVertexAttribArray(0);
            g.EnableVertexAttribArray(1);
            g.EnableVertexAttribArray(2);
            g.BindVertexArray(0);
            const uint32_t opaqueWhite = 0xffffffffu;
            white = makeTexture(&opaqueWhite, 1, 1, gl::kClampToEdge);
            // BC7 (texture replacements from DDS files): one 4 x 4 block tried; a driver that refuses it never gets one.
            {
                while (g.GetError() != 0u)
                {
                }
                Texture probe;
                probe.width = probe.height = 4;
                probe.compressedFormat = gl::kCompressedRgbaBptcUnorm;
                probe.blocks.assign(3, std::vector<uint8_t>(16, 0));
                probe.blocks[0][0] = 0x40; // mode 6, everything else zero: a valid block
                int levels = 0;
                gl::GLuint id = makeCompressedTexture(probe, gl::kClampToEdge, levels);
                compressedOk = g.GetError() == 0u;
                g.DeleteTextures(1, &id);
                if (!compressedOk)
                    std::fprintf(stderr, "[render] BC7 textures not supported by this driver: DDS texture replacements are not used\n");
            }
            return true;
        }

        void release()
        {
            const gl::Api &g = gl::api();
            for (auto *map : {&textures, &overlayTextures})
                for (auto &[key, slot] : *map)
                    if (slot.id != 0 && !slot.shared)
                        g.DeleteTextures(1, &slot.id);
            for (auto &[copy, c] : sharedCopies)
                g.DeleteTextures(1, &c.id);
            sharedCopies.clear();
            idleCopies.clear();
            idleBytes = 0;
            for (auto &t : auxiliary) {
                for (const auto &spare : t.spares) { g.DeleteTextures(1,&spare.colour); g.DeleteRenderbuffers(1,&spare.depth); }
                if (t.colour) g.DeleteTextures(1,&t.colour);
                if (t.depth) g.DeleteRenderbuffers(1,&t.depth);
                if (t.fbo) g.DeleteFramebuffers(1,&t.fbo);
                t=Target{};
            }
            if (previousColour) g.DeleteTextures(1,&previousColour);
            previousColour=0;
            textures.clear();
            overlayTextures.clear();
            textureBytes = 0;
            for (gl::GLuint *t : {&white, &colour, &targetCopy, &displayPicture})
                if (*t != 0)
                    g.DeleteTextures(1, t);
            if(imageDepth)g.DeleteTextures(1,&imageDepth);
            imageDepth=0;imageDepthWidth=imageDepthHeight=0;
            if(blendDestination)g.DeleteTextures(1,&blendDestination);
            blendDestination=0;blendDestinationWidth=blendDestinationHeight=0;
            if (sourceCopy) g.DeleteTextures(1, &sourceCopy);
            sourceCopy = 0; sourceCopyWidth = sourceCopyHeight = 0;
            for (auto &f : times.frames)
            {
                if (!f.queries.empty())
                    g.DeleteQueries(static_cast<gl::GLsizei>(f.queries.size()), f.queries.data());
                f = GpuTimes::Frame{};
            }
            if (depth != 0)
                g.DeleteRenderbuffers(1, &depth);
            if (fbo != 0)
                g.DeleteFramebuffers(1, &fbo);
            for (gl::GLuint *r : {&msColour, &msDepth})
                if (*r != 0)
                    g.DeleteRenderbuffers(1, r);
            if (msFbo != 0)
                g.DeleteFramebuffers(1, &msFbo);
            msFbo = msColour = msDepth = 0;
            msSamples = 0;
            for (gl::GLuint *b : {&vbo, &flatVbo})
                if (*b != 0)
                    g.DeleteBuffers(1, b);
            for (DepthRead &r : depthReads)
            {
                if (r.fence)
                    g.DeleteSync(r.fence);
                if (r.pbo != 0)
                    g.DeleteBuffers(1, &r.pbo);
                r = DepthRead{};
            }
            for (gl::GLuint *a : {&vao, &flatVao})
                if (*a != 0)
                    g.DeleteVertexArrays(1, a);
            if (simple.shader != 0)
                g.DeleteProgram(simple.shader);
            if (draw.shader != 0)
                g.DeleteProgram(draw.shader);
            if (flatShader != 0)
                g.DeleteProgram(flatShader);
        }

        // The target at (width x height): a colour texture and a depth renderbuffer.
        bool target(int width, int height)
        {
            const gl::Api &g = gl::api();
            if (targetWidth == width && targetHeight == height)
                return true;
            if (targetWidth != 0)
                dropSizedImages(targetWidth, targetHeight);
            if (fbo == 0)
            {
                g.GenFramebuffers(1, &fbo);
                g.GenTextures(1, &colour);
                g.GenRenderbuffers(1, &depth);
            }
            g.BindTexture(gl::kTexture2D, colour);
            g.TexImage2D(gl::kTexture2D, 0, static_cast<gl::GLint>(gl::kRgba8), width, height, 0, gl::kRgba, gl::kUnsignedByte, nullptr);
            g.TexParameteri(gl::kTexture2D, gl::kTextureWrapS, static_cast<gl::GLint>(gl::kRepeat));
            g.TexParameteri(gl::kTexture2D, gl::kTextureWrapT, static_cast<gl::GLint>(gl::kRepeat));
            g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, static_cast<gl::GLint>(gl::kNearest));
            g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, static_cast<gl::GLint>(gl::kNearest));
            targetFiltered = false;
            g.BindRenderbuffer(gl::kRenderbuffer, depth);
            // Depth with stencil: the format the hardware keeps depth in, so readDepthTiles' reads of it
            // (DEPTH_STENCIL, UNSIGNED_INT_24_8) are plain copies. A 24-bit depth read as floats went through the
            // driver's conversion and waited for the GPU at every present.
            g.RenderbufferStorage(gl::kRenderbuffer, gl::kDepth24Stencil8, width, height);
            g.BindFramebuffer(gl::kFramebuffer, fbo);
            g.FramebufferTexture2D(gl::kFramebuffer, gl::kColorAttachment0, gl::kTexture2D, colour, 0);
            g.FramebufferRenderbuffer(gl::kFramebuffer, gl::kDepthStencilAttachment, gl::kRenderbuffer, depth);
            const bool complete = g.CheckFramebufferStatus(gl::kFramebuffer) == gl::kFramebufferComplete;
            g.BindFramebuffer(gl::kFramebuffer, presentTo);
            if (!complete)
            {
                std::fprintf(stderr, "[renderer] the %d x %d target is incomplete\n", width, height);
                return false;
            }
            targetWidth = width;
            targetHeight = height;
            return true;
        }

        // The gathered 2D, drawn with `textureId` under `blend` onto the current framebuffer (viewport w x h).
        // filter: -1 the texture's own filtering, 0 bilinear, 1 point sampling (an overlay batch's Material::nearest).
        void flushFlat(gl::GLuint textureId, FlatBlend blend, int viewportWidth, int viewportHeight, float texAlpha = 1.0f,
                       int filter = -1)
        {
            if (flat.empty())
                return;
            const gl::Api &g = gl::api();
            const size_t bytes = flat.size() * sizeof(FlatVertex);
            g.BindVertexArray(flatVao);
            g.BindBuffer(gl::kArrayBuffer, flatVbo);
            if (bytes > flatVboBytes)
            {
                flatVboBytes = std::max(bytes, flatVboBytes * 2u);
                g.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(flatVboBytes), nullptr, gl::kStreamDraw);
            }
            g.BufferSubData(gl::kArrayBuffer, 0, static_cast<gl::GLsizeiptr>(bytes), flat.data());
            g.UseProgram(flatShader);
            g.Uniform2f(locViewport, static_cast<float>(viewportWidth), static_cast<float>(viewportHeight));
            g.Uniform1i(locFlatTex, 0);
            g.Uniform1f(locFlatTexAlpha, texAlpha);
            g.Uniform1i(locFlatBox, flatBox);
            g.Uniform2f(locFlatFoot, flatFoot[0], flatFoot[1]);
            g.ActiveTexture(gl::kTexture0);
            g.BindTexture(gl::kTexture2D, textureId);
            if (filter >= 0)
            {
                const gl::GLint f = static_cast<gl::GLint>(filter ? gl::kNearest : gl::kLinear);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, f);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, f);
            }
            setFlatBlend(blend);
            g.DrawArrays(gl::kTriangles, 0, static_cast<gl::GLsizei>(flat.size()));
            g.BindVertexArray(0);
            flat.clear();
        }

        // A textured rectangle onto the current framebuffer: (x, y) to (x + w, y + h) in window pixels, the texture's
        // (u0, v0) at the top left and (u1, v1) at the bottom right, opaque white.
        void rectangle(gl::GLuint textureId, FlatBlend blend, float x, float y, float w, float h, float u0, float v0, float u1,
                       float v1, int viewportWidth, int viewportHeight)
        {
            const FlatVertex tl{x, y, u0, v0, {255, 255, 255, 255}}, tr{x + w, y, u1, v0, {255, 255, 255, 255}},
                bl{x, y + h, u0, v1, {255, 255, 255, 255}}, br{x + w, y + h, u1, v1, {255, 255, 255, 255}};
            flat.insert(flat.end(), {tl, bl, br, tl, br, tr});
            flushFlat(textureId, blend, viewportWidth, viewportHeight);
        }
    };

    namespace
    {
        // Interpolation's maths (moved from the fork's native_renderer.cpp). Matrices are columns (m[4c + r]), as
        // draw() takes them.
        void lerpMatrix(const float *a, const float *b, float t, float *out)
        {
            for (int i = 0; i < 16; ++i)
                out[i] = a[i] + (b[i] - a[i]) * t;
        }

        void multiply(const float *a, const float *b, float *out) // out = a x b
        {
            for (int c = 0; c < 4; ++c)
                for (int r = 0; r < 4; ++r)
                    out[c * 4 + r] = a[r] * b[c * 4] + a[4 + r] * b[c * 4 + 1] + a[8 + r] * b[c * 4 + 2] + a[12 + r] * b[c * 4 + 3];
        }

        // The upper 3 x 3 as a rotation (unit quaternion w, x, y, z) times a scale per column; false when it is not
        // one (a shear, a mirror, a degenerate scale): such a matrix is interpolated element by element.
        bool rotationOf(const float *m, float q[4], float scale[3])
        {
            float r[3][3]; // r[column][row]
            for (int c = 0; c < 3; ++c)
            {
                const float *col = m + c * 4;
                scale[c] = std::sqrt(col[0] * col[0] + col[1] * col[1] + col[2] * col[2]);
                if (!(scale[c] > 1e-6f))
                    return false;
                for (int k = 0; k < 3; ++k)
                    r[c][k] = col[k] / scale[c];
            }
            const auto dot = [&](int a, int b) { return r[a][0] * r[b][0] + r[a][1] * r[b][1] + r[a][2] * r[b][2]; };
            if (std::fabs(dot(0, 1)) > 0.02f || std::fabs(dot(0, 2)) > 0.02f || std::fabs(dot(1, 2)) > 0.02f)
                return false;
            const float det = r[2][0] * (r[0][1] * r[1][2] - r[0][2] * r[1][1]) + r[2][1] * (r[0][2] * r[1][0] - r[0][0] * r[1][2]) +
                              r[2][2] * (r[0][0] * r[1][1] - r[0][1] * r[1][0]);
            if (det < 0.9f)
                return false;
            const float m00 = r[0][0], m11 = r[1][1], m22 = r[2][2];
            const float trace = m00 + m11 + m22;
            if (trace > 0.0f)
            {
                const float s = std::sqrt(trace + 1.0f) * 2.0f;
                q[0] = 0.25f * s;
                q[1] = (r[1][2] - r[2][1]) / s;
                q[2] = (r[2][0] - r[0][2]) / s;
                q[3] = (r[0][1] - r[1][0]) / s;
            }
            else if (m00 > m11 && m00 > m22)
            {
                const float s = std::sqrt(1.0f + m00 - m11 - m22) * 2.0f;
                q[0] = (r[1][2] - r[2][1]) / s;
                q[1] = 0.25f * s;
                q[2] = (r[1][0] + r[0][1]) / s;
                q[3] = (r[2][0] + r[0][2]) / s;
            }
            else if (m11 > m22)
            {
                const float s = std::sqrt(1.0f + m11 - m00 - m22) * 2.0f;
                q[0] = (r[2][0] - r[0][2]) / s;
                q[1] = (r[1][0] + r[0][1]) / s;
                q[2] = 0.25f * s;
                q[3] = (r[2][1] + r[1][2]) / s;
            }
            else
            {
                const float s = std::sqrt(1.0f + m22 - m00 - m11) * 2.0f;
                q[0] = (r[0][1] - r[1][0]) / s;
                q[1] = (r[2][0] + r[0][2]) / s;
                q[2] = (r[2][1] + r[1][2]) / s;
                q[3] = 0.25f * s;
            }
            return true;
        }

        // An object's matrix between a and b: its rotation along the arc (slerp), its scale and translation
        // linearly; element by element when either is not a rotation and scale.
        void interpolateObject(const float *a, const float *b, float t, float *out)
        {
            float qa[4], qb[4], sa[3], sb[3];
            if (!rotationOf(a, qa, sa) || !rotationOf(b, qb, sb))
            {
                lerpMatrix(a, b, t, out);
                return;
            }
            float d = qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3];
            if (d < 0.0f)
            {
                d = -d;
                for (float &v : qb)
                    v = -v;
            }
            d = std::min(d, 1.0f);
            const float theta = std::acos(d);
            float q[4];
            if (theta < 1e-3f)
                for (int i = 0; i < 4; ++i)
                    q[i] = qa[i] + (qb[i] - qa[i]) * t;
            else
            {
                const float s = std::sin(theta), wa = std::sin((1.0f - t) * theta) / s, wb = std::sin(t * theta) / s;
                for (int i = 0; i < 4; ++i)
                    q[i] = qa[i] * wa + qb[i] * wb;
            }
            const float n = std::sqrt(q[0] * q[0] + q[1] * q[1] + q[2] * q[2] + q[3] * q[3]);
            for (float &v : q)
                v /= n;
            const float w = q[0], x = q[1], y = q[2], z = q[3];
            const float rot[3][3] = {// rot[column][row]
                                     {1 - 2 * (y * y + z * z), 2 * (x * y + w * z), 2 * (x * z - w * y)},
                                     {2 * (x * y - w * z), 1 - 2 * (x * x + z * z), 2 * (y * z + w * x)},
                                     {2 * (x * z + w * y), 2 * (y * z - w * x), 1 - 2 * (x * x + y * y)}};
            lerpMatrix(a, b, t, out); // the translation and the fourth row, linearly
            for (int c = 0; c < 3; ++c)
            {
                const float scale = sa[c] + (sb[c] - sa[c]) * t;
                for (int k = 0; k < 3; ++k)
                    out[c * 4 + k] = rot[c][k] * scale;
            }
        }

        // The turn between two matrices' rotations (degrees; 0 when either is not a rotation and scale).
        float turnBetween(const float *a, const float *b)
        {
            float qa[4], qb[4], sa[3], sb[3];
            if (!rotationOf(a, qa, sa) || !rotationOf(b, qb, sb))
                return 0.0f;
            const float d = std::min(std::fabs(qa[0] * qb[0] + qa[1] * qb[1] + qa[2] * qb[2] + qa[3] * qb[3]), 1.0f);
            return std::acos(d) * 2.0f * 57.29578f;
        }

        // An affine matrix's inverse (its fourth row 0, 0, 0, 1); false when singular.
        bool invertAffine(const float *m, float *out)
        {
            const float a = m[0], b = m[4], c = m[8], d = m[1], e = m[5], f = m[9], g = m[2], h = m[6], k = m[10];
            const float det = a * (e * k - f * h) - b * (d * k - f * g) + c * (d * h - e * g);
            if (std::fabs(det) < 1e-12f)
                return false;
            const float r = 1.0f / det;
            const float inv[9] = {(e * k - f * h) * r, (c * h - b * k) * r, (b * f - c * e) * r,
                                  (f * g - d * k) * r, (a * k - c * g) * r, (c * d - a * f) * r,
                                  (d * h - e * g) * r, (b * g - a * h) * r, (a * e - b * d) * r}; // rows
            for (int row = 0; row < 3; ++row)
                for (int col = 0; col < 3; ++col)
                    out[col * 4 + row] = inv[row * 3 + col];
            for (int row = 0; row < 3; ++row)
                out[12 + row] = -(inv[row * 3] * m[12] + inv[row * 3 + 1] * m[13] + inv[row * 3 + 2] * m[14]);
            out[3] = out[7] = out[11] = 0.0f;
            out[15] = 1.0f;
            return true;
        }

        void transformPoint(const float *m, const float *p, float *out)
        {
            for (int r = 0; r < 3; ++r)
                out[r] = m[r] * p[0] + m[4 + r] * p[1] + m[8 + r] * p[2] + m[12 + r];
        }

        // Where a matrix puts the object's origin on the screen (GS coordinates); false behind the camera.
        bool originOnScreen(const float *m, float &x, float &y)
        {
            if (!(m[15] > 1e-3f))
                return false;
            x = m[12] / m[15];
            y = m[13] / m[15];
            return true;
        }

        // A view: the batches sharing a clip (a split screen's).
        uint64_t viewOf(const float clip[4])
        {
            uint64_t h = 1469598103934665603ull;
            uint32_t words[4];
            std::memcpy(words, clip, sizeof(words));
            for (uint32_t w : words)
                h = (h ^ w) * 1099511628211ull;
            return h;
        }
    }

    void Renderer::releaseGpu()
    {
        if (m_gpu)
            m_gpu->release();
        m_gpu.reset();
        m_shown.reset();
    }

    // The overlay onto the window: GS coordinates to the window rectangle, colours from the GS's (0x80 is 1.0), in
    // submission order. A sprite's two triangles (a, b, c) (b, e, c) are drawn as the quad a, b, e, c split a, b, e /
    // a, e, c (as raylib's quads were); any other triangle as it is.
    void Renderer::drawOverlay(const Frame &overlay, float x, float y, float width, float height)
    {
        const gl::Api &g = gl::api();
        Gpu &gpu = *m_gpu;
        gl::GLint viewport[4] = {0, 0, 1, 1};
        g.GetIntegerv(gl::kViewport, viewport);
        const Screen &screen = overlay.screen;
        const float sx = width / screen.width, sy = height / screen.height;
        g.Disable(gl::kDepthTest);
        g.Disable(gl::kCullFace);
        g.Disable(gl::kScissorTest);
        const auto scale = [](uint32_t c) { return static_cast<uint8_t>(std::min<uint32_t>(255u, (c * 255u + 64u) / 128u)); };
        const TextureUpscale upscale = textureUpscale();
        gl::GLuint texture = 0;
        FlatBlend blend = FlatBlend::Alpha;
        float texAlpha = 1.0f;
        // Material::nearest: the GS's point sampling (TEX1 MMAG / MMIN 0). Sampled bilinear instead, a sprite magnified
        // from part of a texture page blends the texels beside its rectangle into its first and last half texel (a
        // pause menu's dim, 16 texels across the screen: a lighter band down the screen's left edge).
        bool nearest = false;
        for (const Batch &batch : overlay.batches)
        {
            const Material &m = batch.material;
            const FlatBlend want = m.blend == Material::Blend::Additive ? FlatBlend::Additive :
                m.blend==Material::Blend::AdditiveByDestination ? FlatBlend::AdditiveByDestination :
                m.blend==Material::Blend::DestinationBySource ? FlatBlend::DestinationBySource :
                m.blend==Material::Blend::AlphaOnly ? FlatBlend::AlphaOnly :
                m.blend==Material::Blend::Opaque ? FlatBlend::Replace : FlatBlend::Alpha;
            bool compressed = false;
            const gl::GLuint id = m.textured && batch.texture ?
                gpu.overlayTexture(batch.texture, batch.texture->asset ? upscale : TextureUpscale{}, compressed) : gpu.white;
            if (id != texture || want != blend || m.nearest != nearest)
            {
                gpu.flushFlat(texture, blend, viewport[2], viewport[3], texAlpha, nearest ? 1 : 0);
                texture = id;
                blend = want;
                nearest = m.nearest;
                texAlpha = compressed ? 255.0f / 128.0f : 1.0f;
            }
            const auto put = [&](const Vertex &v)
            {
                FlatVertex f;
                f.x = x + (v.x - screen.originX) * sx;
                f.y = y + (v.y - screen.originY) * sy;
                f.u = v.u;
                f.v = v.v;
                f.rgba[0] = scale(v.rgba & 0xffu);
                f.rgba[1] = scale((v.rgba >> 8) & 0xffu);
                f.rgba[2] = scale((v.rgba >> 16) & 0xffu);
                f.rgba[3] = m.blend == Material::Blend::Opaque ? 255 : scale(v.rgba >> 24);
                gpu.flat.push_back(f);
            };
            const auto same = [](const Vertex &a, const Vertex &b)
            { return a.x == b.x && a.y == b.y && a.u == b.u && a.v == b.v && a.rgba == b.rgba; };
            const uint32_t end = batch.first + batch.count;
            for (uint32_t i = batch.first; i + 3u <= end && i + 3u <= overlay.vertices.size();)
            {
                const Vertex *t = &overlay.vertices[i];
                if (i + 6u <= end && same(t[3], t[1]) && same(t[5], t[2]))
                {
                    put(t[0]); // the quad a, b, e, c
                    put(t[1]);
                    put(t[4]);
                    put(t[0]);
                    put(t[4]);
                    put(t[2]);
                    i += 6u;
                    continue;
                }
                put(t[0]);
                put(t[1]);
                put(t[2]);
                i += 3u;
            }
        }
        gpu.flushFlat(texture, blend, viewport[2], viewport[3], texAlpha, nearest ? 1 : 0);
        g.ColorMask(gl::kTrue,gl::kTrue,gl::kTrue,gl::kTrue);
    }

    void Renderer::wantDepth() { m_depthWantedAt.store(secondsNow(), std::memory_order_relaxed); }
    void Renderer::setDepthBlocking(bool on)
    {
        std::lock_guard<std::mutex> lock(m_depthMutex);
        m_depthBlocking = on;
    }
    uint64_t Renderer::depthFrame()
    {
        std::lock_guard<std::mutex> lock(m_depthMutex);
        return m_depthFrame;
    }

    bool Renderer::readPicture(float x, float y, float width, float height, int outWidth, int outHeight,
                               std::vector<uint32_t> &rgba, int timeoutMs)
    {
        if (outWidth <= 0 || outHeight <= 0 || width <= 0.0f || height <= 0.0f)
            return false;
        if (secondsNow() - m_presentedAt.load(std::memory_order_relaxed) > 1.0)
            return false; // nothing presents (headless, or the window is away)
        std::unique_lock<std::mutex> lock(m_pictureMutex);
        const uint64_t serial = ++m_picture.serial;
        m_picture.x = x;
        m_picture.y = y;
        m_picture.width = width;
        m_picture.height = height;
        m_picture.outWidth = outWidth;
        m_picture.outHeight = outHeight;
        m_pictureWanted.store(true, std::memory_order_release);
        if (!m_pictureServed.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return m_picture.served >= serial; }))
            return false;
        if (m_picture.served != serial)
            return false;
        rgba = m_picture.rgba;
        return true;
    }

    bool Renderer::readImage(uint8_t image, int &width, int &height, std::vector<uint32_t> &rgba, int timeoutMs)
    {
        if (image == 0 || image >= Material::kAuxiliaryImages || image == Material::kPreviousFrame)
            return false;
        if (secondsNow() - m_presentedAt.load(std::memory_order_relaxed) > 1.0)
            return false; // nothing presents (headless, or the window is away)
        uint64_t after = 0;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            after = m_published ? m_published->serial : 0;
        }
        std::unique_lock<std::mutex> lock(m_imageMutex);
        const uint64_t serial = ++m_image.serial;
        m_image.image = image;
        m_image.after = after;
        m_imageWanted.store(true, std::memory_order_release);
        if (!m_imageServed.wait_for(lock, std::chrono::milliseconds(timeoutMs), [&] { return m_image.served >= serial; }))
            return false;
        if (m_image.served != serial || !m_image.ok)
            return false;
        width = m_image.width;
        height = m_image.height;
        rgba = m_image.rgba;
        return true;
    }

    // At the end of a present showing the frame asked for (or a later one): the auxiliary image as the frames drawn so far
    // left it, read back whole (one ReadPixels: a game's rare snapshot, not every present), its rows turned top-down.
    void Renderer::readImageNow()
    {
        const gl::Api &g = gl::api();
        ImageRequest want;
        {
            std::lock_guard<std::mutex> lock(m_imageMutex);
            want.image = m_image.image;
            want.serial = m_image.serial;
        }
        const Gpu::Target &t = m_gpu->auxiliary[want.image];
        std::vector<uint32_t> out;
        const bool ok = t.fbo && t.colour && t.width > 0 && t.height > 0;
        if (ok)
        {
            std::vector<uint8_t> pixels(static_cast<size_t>(t.width) * static_cast<size_t>(t.height) * 4u);
            g.BindFramebuffer(gl::kFramebuffer, t.fbo);
            g.ReadBuffer(gl::GLenum(0x8CE0)); // GL_COLOR_ATTACHMENT0
            g.PixelStorei(gl::kPackAlignment, 4);
            g.ReadPixels(0, 0, t.width, t.height, gl::kRgba, gl::kUnsignedByte, pixels.data());
            g.BindFramebuffer(gl::kFramebuffer, m_gpu->presentTo);
            out.resize(static_cast<size_t>(t.width) * static_cast<size_t>(t.height));
            for (int y = 0; y < t.height; ++y)
                for (int x = 0; x < t.width; ++x)
                {
                    const uint8_t *px = &pixels[(static_cast<size_t>(t.height - 1 - y) * static_cast<size_t>(t.width) + static_cast<size_t>(x)) * 4u];
                    out[static_cast<size_t>(y) * static_cast<size_t>(t.width) + static_cast<size_t>(x)] =
                        static_cast<uint32_t>(px[0]) | static_cast<uint32_t>(px[1]) << 8 | static_cast<uint32_t>(px[2]) << 16 | 0x80000000u;
                }
        }
        {
            std::lock_guard<std::mutex> lock(m_imageMutex);
            if (m_image.serial == want.serial)
                m_imageWanted.store(false, std::memory_order_relaxed);
            m_image.ok = ok;
            m_image.width = ok ? t.width : 0;
            m_image.height = ok ? t.height : 0;
            m_image.rgba = std::move(out);
            m_image.served = want.serial;
        }
        m_imageServed.notify_all();
    }

    // At the end of a present: the picture just drawn into the caller's framebuffer, the asked-for rectangle of the frame's
    // screen read back at once (one ReadPixels: a menu's open, not every present) and box-averaged to the size asked for.
    void Renderer::readPictureNow(float x, float y, float width, float height, const Screen &screen, unsigned framebuffer)
    {
        const gl::Api &g = gl::api();
        PictureRequest want;
        {
            std::lock_guard<std::mutex> lock(m_pictureMutex);
            want = m_picture;
            want.rgba.clear();
        }
        std::vector<uint32_t> out(static_cast<size_t>(want.outWidth) * static_cast<size_t>(want.outHeight), 0x80000000u);
        if (screen.width > 0.0f && screen.height > 0.0f && width > 0.0f && height > 0.0f)
        {
            // The rectangle in window pixels (GL's rows bottom-up: the picture's top at y + height).
            const float sx = width / screen.width, sy = height / screen.height;
            const int x0 = static_cast<int>(std::floor(x + want.x * sx)), x1 = static_cast<int>(std::ceil(x + (want.x + want.width) * sx));
            const int top = static_cast<int>(std::floor(y + height - want.y * sy));
            const int bottom = static_cast<int>(std::ceil(y + height - (want.y + want.height) * sy));
            const int w = std::max(1, x1 - x0), h = std::max(1, top - bottom);
            std::vector<uint8_t> pixels(static_cast<size_t>(w) * static_cast<size_t>(h) * 4u);
            g.BindFramebuffer(gl::kFramebuffer, framebuffer);
            g.ReadBuffer(framebuffer ? gl::GLenum(0x8CE0) /* GL_COLOR_ATTACHMENT0 */ : gl::kBack);
            g.PixelStorei(gl::kPackAlignment, 4);
            g.ReadPixels(x0, bottom, w, h, gl::kRgba, gl::kUnsignedByte, pixels.data());
            // Each output pixel the average of the window pixels under it (rows flipped to top-down).
            for (int oy = 0; oy < want.outHeight; ++oy)
            {
                const int ry0 = oy * h / want.outHeight, ry1 = std::max(ry0 + 1, (oy + 1) * h / want.outHeight);
                for (int ox = 0; ox < want.outWidth; ++ox)
                {
                    const int rx0 = ox * w / want.outWidth, rx1 = std::max(rx0 + 1, (ox + 1) * w / want.outWidth);
                    uint32_t sum[3] = {0, 0, 0}, n = 0;
                    for (int ry = ry0; ry < ry1 && ry < h; ++ry)
                        for (int rx = rx0; rx < rx1 && rx < w; ++rx)
                        {
                            const uint8_t *px = &pixels[(static_cast<size_t>(h - 1 - ry) * static_cast<size_t>(w) + static_cast<size_t>(rx)) * 4u];
                            sum[0] += px[0];
                            sum[1] += px[1];
                            sum[2] += px[2];
                            ++n;
                        }
                    if (n)
                        out[static_cast<size_t>(oy) * static_cast<size_t>(want.outWidth) + static_cast<size_t>(ox)] =
                            (sum[0] / n) | (sum[1] / n) << 8 | (sum[2] / n) << 16 | 0x80000000u;
                }
            }
        }
        {
            std::lock_guard<std::mutex> lock(m_pictureMutex);
            if (m_picture.serial == want.serial)
                m_pictureWanted.store(false, std::memory_order_relaxed);
            m_picture.rgba = std::move(out);
            m_picture.served = want.serial;
        }
        m_pictureServed.notify_all();
    }

    bool Renderer::depthAt(float gsX, float gsY, uint32_t &gsZ)
    {
        std::lock_guard<std::mutex> lock(m_depthMutex);
        if (m_depthWidth <= 0 || m_depthScreen.width <= 0.0f || m_depthScreen.height <= 0.0f)
            return false;
        const int x = static_cast<int>((gsX - m_depthScreen.originX) / m_depthScreen.width * static_cast<float>(m_depthWidth));
        const int y = static_cast<int>((gsY - m_depthScreen.originY) / m_depthScreen.height * static_cast<float>(m_depthHeight));
        if (x < 0 || y < 0 || x >= m_depthWidth || y >= m_depthHeight)
            return false;
        // Its tile and the ones around it are read from now on (what moves a little by the next frame is still read).
        const int tx = x / kDepthTile, ty = y / kDepthTile;
        const double now = secondsNow();
        for (int dy = -1; dy <= 1; ++dy)
            for (int dx = -1; dx <= 1; ++dx)
                if (tx + dx >= 0 && ty + dy >= 0 && (tx + dx) * kDepthTile < m_depthWidth && (ty + dy) * kDepthTile < m_depthHeight)
                    m_depthTilesWanted[static_cast<uint64_t>(ty + dy) << 32 | static_cast<uint32_t>(tx + dx)] = now;
        const auto tile = m_depthTiles.find(static_cast<uint64_t>(ty) << 32 | static_cast<uint32_t>(tx));
        if (tile == m_depthTiles.end())
            return false; // not read yet
        // present()'s depth: window depth 1 - (z / w) / depthMax (cleared to 1, far), GS Z = z / w * gsZScale.
        const float d = tile->second[static_cast<size_t>(y - ty * kDepthTile) * kDepthTile + static_cast<size_t>(x - tx * kDepthTile)];
        const double z = (1.0 - static_cast<double>(d)) * m_depthScreen.depthMax * m_depthScreen.gsZScale;
        gsZ = static_cast<uint32_t>(std::clamp(z, 0.0, 4294967295.0));
        return true;
    }

    bool Renderer::pickInterpolated(std::shared_ptr<const Frame> &from, std::shared_ptr<const Frame> &to, float &alpha, double now)
    {
        std::lock_guard<std::mutex> lock(m_mutex);
        if (m_history.empty())
            return false;
        // The window is a game frame (and the frames' recent lateness) behind the newest: the clock's time now lies
        // between two published frames, drawn that far between them.
        const double delay = m_interval + std::clamp(m_late, 0.0, 0.025) + 0.002;
        const double t = now - delay;
        const size_t n = m_history.size();
        alpha = 1.0f;
        from = nullptr;
        if (t >= m_history[n - 1]->pts)
        {
            to = m_history[n - 1];
            if (n >= 2 && to->continuous)
                from = m_history[n - 2];
            return true;
        }
        size_t i = n - 1;
        while (i > 0 && m_history[i - 1]->pts > t)
            --i;
        to = m_history[i];
        if (i == 0 || !to->continuous)
            return true;
        from = m_history[i - 1];
        const double span = to->pts - from->pts;
        alpha = span > 0.0 ? static_cast<float>(std::clamp((t - from->pts) / span, 0.0, 1.0)) : 1.0f;
        return true;
    }

    void Renderer::matchFrames(const Frame &from, const Frame &to)
    {
        from.index();
        to.index();
        Match &m = m_match;
        // How the older frame's objects moved when that frame was the newer one (below).
        std::vector<uint8_t> before;
        if (m.to == from.serial && m.motion.size() == from.batches.size())
            before.swap(m.motion);
        m.from = from.serial;
        m.to = to.serial;
        const size_t n = to.batches.size();
        m.previous.assign(n, -1);
        m.kind.assign(n, kUnmatched);
        m.cut.assign(n, 0u);
        m.motion.assign(n, kNew);
        m.cutViews.clear();
        // A teleport: the object moved more than 30% of the screen's width, or, in the camera's space, by more than half
        // its distance (a respawn, the next of several alike objects). A cut: in a view (a split screen's: its clip),
        // 60% or more of the matched objects teleported or moved over 7.5% of the width (the camera cut away).
        const float jumpPixels = 0.3f * to.screen.width, cutPixels = 0.075f * to.screen.width;
        // Where the camera's part has the view in it (the objects are in the world), the camera's turn is known: a turn of
        // over 30 degrees in a frame is a cut, whatever the objects tell (of the other way's scenery most is behind one
        // camera or the other, and tells nothing), and what a smaller one moves is none.
        struct View
        {
            uint32_t matched = 0, moved = 0, teleported = 0, parts = 0, seen = 0, turned = 0;
        };
        // A projection alone looks down its z axis, from the origin.
        const auto hasView = [](const float *camera) { return camera[3] != 0.0f || camera[7] != 0.0f || camera[12] != 0.0f || camera[13] != 0.0f; };
        // How far the camera's turn moves the picture, in pixels (1.5 times its middle's: more at its sides); negative for
        // a turn of over 30 degrees.
        const auto cameraTurn = [](const float *older, const float *newer) -> float
        {
            const float dot = older[3] * newer[3] + older[7] * newer[7] + older[11] * newer[11];
            const float a = older[3] * older[3] + older[7] * older[7] + older[11] * older[11];
            const float b = newer[3] * newer[3] + newer[7] * newer[7] + newer[11] * newer[11];
            if (!(a > 0.0f) || !(b > 0.0f))
                return 0.0f; // no perspective
            const float cosine = std::min(dot / std::sqrt(a * b), 1.0f);
            if (cosine < 0.866f)
                return -1.0f;
            // The focal length in pixels: the x row's part across the view direction, over the w row.
            const float along = (newer[0] * newer[3] + newer[4] * newer[7] + newer[8] * newer[11]) / b;
            const float x = newer[0] - along * newer[3], y = newer[4] - along * newer[7], z = newer[8] - along * newer[11];
            return 1.5f * std::sqrt((x * x + y * y + z * z) / b) * std::sqrt(1.0f - cosine * cosine) / cosine;
        };
        std::unordered_map<uint64_t, View> views;
        std::unordered_map<uint32_t, bool> used; // the older frame's objects (first batches) taken
        // Without the parts: the least that the object's corners on the screen (some of them: up to 16, in either frame)
        // move from the older matrix to its own; negative when none is. Its origin tells nothing there: a piece of
        // scenery's lies anywhere (the map's centre), and beside or behind the camera it crosses the screen when the
        // camera turns, so the piece was taken for teleported and drawn up to a whole game frame's turn away from its
        // neighbours. A corner off the screen, near the camera's plane, does the same. A teleport moves every corner.
        const auto leastMove = [](const Frame &frame, const Batch &batch, const float *older)
        {
            constexpr uint32_t kCorners = 16u;
            const Screen &screen = frame.screen;
            const auto project = [](const float *m, const Vertex &v, float &x, float &y)
            {
                const float w = m[3] * v.x + m[7] * v.y + m[11] * v.z + m[15];
                if (!(w > 1e-3f))
                    return false;
                x = (m[0] * v.x + m[4] * v.y + m[8] * v.z + m[12]) / w;
                y = (m[1] * v.x + m[5] * v.y + m[9] * v.z + m[13]) / w;
                return true;
            };
            const auto shown = [&screen](float x, float y)
            {
                return x >= screen.originX && x <= screen.originX + screen.width && y >= screen.originY && y <= screen.originY + screen.height;
            };
            float least = -1.0f;
            const uint32_t corners = std::min(batch.count, kCorners);
            for (uint32_t k = 0; k < corners; ++k)
            {
                const size_t at = batch.first + static_cast<size_t>(k) * batch.count / corners;
                float ax, ay, bx, by;
                if (at >= frame.vertices.size() || !project(older, frame.vertices[at], ax, ay) || !project(batch.matrix, frame.vertices[at], bx, by) ||
                    !(shown(ax, ay) || shown(bx, by)))
                    continue;
                const float move = std::hypot(bx - ax, by - ay);
                least = least < 0.0f ? move : std::min(least, move);
            }
            return least;
        };
        const auto translation = [](const Batch &batch, float t[3])
        {
            if (batch.hasParts)
                for (int k = 0; k < 3; ++k)
                    t[k] = batch.object[12 + k];
            else // the origin on the screen and its depth
            {
                const float w = std::fabs(batch.matrix[15]) > 1e-3f ? batch.matrix[15] : 1e-3f;
                t[0] = batch.matrix[12] / w;
                t[1] = batch.matrix[13] / w;
                t[2] = batch.matrix[15];
            }
        };
        // How far an object is from where an older one was, or from where the camera's move d (null: not known) takes that
        // one: the less of the two.
        const auto apart = [&](const Batch &older, const Batch &newer, const float *d)
        {
            float a[3], b[3];
            translation(older, a);
            translation(newer, b);
            float least = std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]);
            if (d && older.hasParts && newer.hasParts)
            {
                transformPoint(d, older.object + 12, a);
                least = std::min(least, std::hypot(a[0] - b[0], a[1] - b[1], a[2] - b[2]));
            }
            return least;
        };
        // How a matched object is drawn between the two frames (teleport, spin or between), counted for its view.
        const auto classify = [&](size_t i, int32_t match)
        {
            const Batch &b = to.batches[i];
            used[static_cast<uint32_t>(match)] = true;
            const Batch &p = from.batches[static_cast<size_t>(match)];
            const bool parts = b.hasParts && p.hasParts;
            // The origin's move on the screen, where it says something: in front of the camera, not near its plane (a
            // large object's origin beside the camera projects anywhere).
            float moved = 0.0f, ax, ay, bx, by, step = 0.0f, distance = 0.0f;
            if (parts)
            {
                float ta[3], tb[3];
                translation(p, ta);
                translation(b, tb);
                step = std::hypot(ta[0] - tb[0], ta[1] - tb[1], ta[2] - tb[2]);
                distance = std::max(std::hypot(ta[0], ta[1], ta[2]), std::hypot(tb[0], tb[1], tb[2]));
            }
            const float nearPlane = 0.2f * distance;
            if (!parts)
                moved = leastMove(to, b, p.matrix);
            else if (p.matrix[15] > nearPlane && b.matrix[15] > nearPlane && originOnScreen(p.matrix, ax, ay) && originOnScreen(b.matrix, bx, by))
                moved = std::hypot(bx - ax, by - ay);
            // With the parts, a teleport is told in the camera's space (a step over half the distance); without, on the
            // screen, by the object's corners.
            const bool teleport = parts ? step > 0.5f * distance + 1.0f : moved > jumpPixels;
            uint8_t kind = kLerp;
            if (parts && turnBetween(p.object, b.object) > 90.0f)
                kind = kSpin;
            if (teleport)
                kind = kTeleport;
            m.previous[i] = match;
            m.kind[i] = kind;
            View &view = views[viewOf(b.clip)];
            view.matched += moved >= 0.0f ? 1u : 0u; // negative: nothing of it on the screen to tell by
            const bool seen = parts && (hasView(p.camera) || hasView(b.camera));
            const float turn = seen ? cameraTurn(p.camera, b.camera) : 0.0f;
            view.moved += teleport || moved > cutPixels + std::max(turn, 0.0f) ? 1u : 0u;
            view.teleported += teleport ? 1u : 0u;
            view.parts += parts ? 1u : 0u;
            view.seen += seen ? 1u : 0u;
            view.turned += turn < 0.0f ? 1u : 0u;
        };
        // First the objects alone of their kind in their view (a split screen's: its clip): matched as they are. The
        // alike ones (the same model placed several times, no instance of its own) wait for the camera's move.
        std::vector<size_t> alike;
        for (size_t i = 0; i < n; ++i)
        {
            const Batch &b = to.batches[i];
            if (b.key == 0u)
                continue;
            if (const uint32_t own = to.keys.find(b.key); own != Frame::KeyIndex::kNone && own != i)
                continue; // the object's next batch (below)
            const auto group = from.ofBase(b.base);
            if (group.empty())
                continue; // new: where it is now
            const uint64_t view = viewOf(b.clip);
            int32_t only = -1;
            uint32_t count = 0;
            for (const auto &[base, candidate] : group)
                if (viewOf(from.batches[candidate].clip) == view)
                {
                    only = static_cast<int32_t>(candidate);
                    ++count;
                }
            if (count == 1u)
                classify(i, only);
            else if (count > 1u)
                alike.push_back(i);
        }
        // The camera's move in each view, from the objects alone of their kind: an object fixed in the world goes from
        // A to A' = D A in the camera's space (D: the camera's move); D taken from the object most others agree with
        // (the scenery), none when too few do (a cut, a view of moving cars). Agreeing closely counts twice: a car that
        // moves a little is near enough to the scenery to be taken for it, and all of it then seemed to move. The objects
        // that stood still a frame before are tried first. The alike ones, often most of the scenery, vote as well: each
        // that finds an older one exactly where the move takes it. Without them a slow car's own parts won.
        struct Move
        {
            bool known = false;
            float d[16];
        };
        std::unordered_map<uint64_t, Move> moves;
        {
            std::unordered_map<uint64_t, std::vector<size_t>> unique; // view -> objects matched alone, between
            for (size_t i = 0; i < n; ++i)
                if (m.kind[i] == kLerp && to.batches[i].hasParts && from.batches[static_cast<size_t>(m.previous[i])].hasParts &&
                    to.keys.find(to.batches[i].key) == i)
                    unique[viewOf(to.batches[i].clip)].push_back(i);
            std::unordered_map<uint64_t, std::vector<size_t>> copies; // view -> the alike ones
            for (const size_t i : alike)
                if (to.batches[i].hasParts)
                    copies[viewOf(to.batches[i].clip)].push_back(i);
            for (auto &[view, list] : unique)
            {
                const std::vector<size_t> &many = copies[view];
                const size_t votes = std::min<size_t>(many.size(), 20u);
                if (list.size() < 4u)
                    continue;
                const size_t checks = std::min<size_t>(list.size(), 40u);
                std::vector<size_t> candidates;
                if (!before.empty())
                    for (const size_t i : list)
                        if (before[static_cast<size_t>(m.previous[i])] == kStanding)
                            candidates.push_back(i);
                if (candidates.size() < 4u)
                    candidates = list;
                const size_t tries = std::min<size_t>(candidates.size(), 24u);
                uint32_t bestScore = 0, bestNear = 0;
                Move &move = moves[view];
                for (size_t t = 0; t < tries; ++t)
                {
                    const size_t i = candidates[t * candidates.size() / tries];
                    const Batch &b = to.batches[i], &p = from.batches[static_cast<size_t>(m.previous[i])];
                    float inverse[16], d[16];
                    if (!invertAffine(p.object, inverse))
                        continue;
                    multiply(b.object, inverse, d);
                    uint32_t score = 0, near = 0;
                    for (size_t c = 0; c < checks; ++c)
                    {
                        const size_t j = list[c * list.size() / checks];
                        const Batch &bj = to.batches[j], &pj = from.batches[static_cast<size_t>(m.previous[j])];
                        float predicted[3];
                        transformPoint(d, pj.object + 12, predicted);
                        const float error = std::hypot(predicted[0] - bj.object[12], predicted[1] - bj.object[13], predicted[2] - bj.object[14]);
                        const float distance = std::hypot(bj.object[12], bj.object[13], bj.object[14]);
                        near += error < 0.02f * distance + 0.5f ? 1u : 0u;
                        score += (error < 0.02f * distance + 0.5f ? 1u : 0u) + (error < 0.001f * distance ? 1u : 0u);
                    }
                    for (size_t c = 0; c < votes; ++c)
                    {
                        const Batch &bj = to.batches[many[c * many.size() / votes]];
                        const float reach = 0.001f * std::hypot(bj.object[12], bj.object[13], bj.object[14]);
                        const auto group = from.ofBase(bj.base);
                        for (const auto &[base, candidate] : group.first(std::min<size_t>(group.size(), 32u)))
                        {
                            const Batch &pj = from.batches[candidate];
                            float predicted[3];
                            if (!pj.hasParts || viewOf(pj.clip) != view)
                                continue;
                            transformPoint(d, pj.object + 12, predicted);
                            if (std::hypot(predicted[0] - bj.object[12], predicted[1] - bj.object[13], predicted[2] - bj.object[14]) < reach)
                            {
                                score += 2u;
                                break;
                            }
                        }
                    }
                    if (score > bestScore)
                    {
                        bestScore = score;
                        bestNear = near;
                        std::memcpy(move.d, d, sizeof(d));
                    }
                }
                move.known = bestNear >= 3u && bestNear * 2u >= checks;
            }
        }
        // The alike ones: the nearest of the older frame's in the same view, where it was either moved by the camera's
        // move (the scenery) or not (riding with the camera: a car's parts under a chase camera), whichever tells them
        // apart better. Ambiguous when another one lies within twice that distance (a row of alike objects passing
        // about one spacing a frame: the nearest is the wrong one, the row would seem to run backwards): drawn where it
        // is now, as an unmatched one.
        // The object nearest to an older one chooses first: one just come into view, far from them all, would otherwise
        // take the place of an alike one that has not moved, which then jumped for a frame.
        std::vector<std::pair<float, size_t>> order;
        order.reserve(alike.size());
        for (const size_t i : alike)
        {
            const Batch &b = to.batches[i];
            const uint64_t view = viewOf(b.clip);
            const auto found = moves.find(view);
            const Move *move = found != moves.end() && found->second.known && b.hasParts ? &found->second : nullptr;
            float nearest = 1e30f;
            for (const auto &[base, candidate] : from.ofBase(b.base))
                if (viewOf(from.batches[candidate].clip) == view)
                    nearest = std::min(nearest, apart(from.batches[candidate], b, move ? move->d : nullptr));
            order.emplace_back(nearest, i);
        }
        std::stable_sort(order.begin(), order.end(), [](const auto &a, const auto &b) { return a.first < b.first; });
        for (const auto &[nearest, i] : order)
        {
            const Batch &b = to.batches[i];
            float tb[3];
            translation(b, tb);
            const uint64_t view = viewOf(b.clip);
            const auto group = from.ofBase(b.base);
            const auto found = moves.find(view);
            const Move *move = found != moves.end() && found->second.known && b.hasParts ? &found->second : nullptr;
            int32_t choice = -1;
            float choiceRatio = 0.0f;
            for (int way = 0; way < (move ? 2 : 1); ++way)
            {
                int32_t match = -1;
                float best = 0.0f, second = -1.0f;
                for (const auto &[base, candidate] : group)
                {
                    const Batch &c = from.batches[candidate];
                    if (viewOf(c.clip) != view)
                        continue;
                    float ta[3];
                    translation(c, ta);
                    if (way == 1 && c.hasParts)
                    {
                        float moved[3];
                        transformPoint(move->d, c.object + 12, moved);
                        std::memcpy(ta, moved, sizeof(ta));
                    }
                    const float d = std::hypot(ta[0] - tb[0], ta[1] - tb[1], ta[2] - tb[2]);
                    if (used.count(candidate))
                    {
                        if (second < 0.0f || d < second)
                            second = d;
                        continue;
                    }
                    if (match < 0 || d < best)
                    {
                        if (match >= 0 && (second < 0.0f || best < second))
                            second = best;
                        best = d;
                        match = static_cast<int32_t>(candidate);
                    }
                    else if (second < 0.0f || d < second)
                        second = d;
                }
                if (match < 0)
                    continue;
                const float ratio = second < 0.0f ? 1e30f : second / std::max(best, 1e-6f);
                if (ratio > choiceRatio)
                {
                    choiceRatio = ratio;
                    choice = match;
                }
            }
            if (choice < 0)
                continue; // new: where it is now
            if (choiceRatio < 2.0f)
            {
                used[static_cast<uint32_t>(choice)] = true;
                continue;
            }
            classify(i, choice);
        }
        // Scenery stands still. A match that has it leap away is another object of its kind, come into view as it left:
        // not matched, or it would slide across from the other's place. Only told where the camera's move is known (most
        // of what it sees stands), for a model seen standing far more often than moving and an object that was not moving
        // a frame before (or hardly ever does): a car keeps its match, or loses it for the one frame it is taken for scenery. Several models that
        // leap by the same move are one body's parts (a car hit while it stood): they keep theirs.
        struct Step { size_t object, older; uint64_t base; float move[3], length, distance; };
        std::unordered_map<uint64_t, std::vector<Step>> steps; // by view
        for (size_t i = 0; i < n; ++i)
        {
            const Batch &b = to.batches[i];
            if (m.previous[i] < 0 || !b.hasParts || to.keys.find(b.key) != i)
                continue;
            m.motion[i] = kMoving;
            const uint64_t view = viewOf(b.clip);
            const auto older = static_cast<size_t>(m.previous[i]);
            const auto found = moves.find(view);
            if (found == moves.end() || !found->second.known || !from.batches[older].hasParts)
                continue;
            float stood[3];
            transformPoint(found->second.d, from.batches[older].object + 12, stood);
            Step step{i, older, b.base, {b.object[12] - stood[0], b.object[13] - stood[1], b.object[14] - stood[2]}, 0.0f, std::hypot(b.object[12], b.object[13], b.object[14])};
            step.length = std::hypot(step.move[0], step.move[1], step.move[2]);
            if (step.length < 0.002f * step.distance)
                m.motion[i] = kStanding;
            steps[view].push_back(step);
        }
        if (m.models.size() > 8192u)
            m.models.clear();
        for (auto &[view, seen] : steps)
        {
            const auto standing = std::count_if(seen.begin(), seen.end(), [&](const Step &s) { return m.motion[s.object] == kStanding; });
            if (standing * 2 < static_cast<std::ptrdiff_t>(seen.size()))
            {
                for (const Step &s : seen)
                    m.motion[s.object] = before.empty() ? uint8_t(kNew) : before[s.older];
                continue;
            }
            const float *d = moves.find(view)->second.d;
            std::vector<const Step *> leaps;
            for (const Step &s : seen)
            {
                auto &model = m.models[s.base];
                if (model.standing + model.moving >= 512u) // what it did lately counts most
                {
                    model.standing /= 2u;
                    model.moving /= 2u;
                }
                // Hardly ever seen moving: scenery, whatever the frame before made of it.
                const bool fixed = model.standing >= 100u && model.standing >= 50u * model.moving;
                const bool leapt = m.motion[s.object] != kStanding && apart(from.batches[s.older], to.batches[s.object], d) > 0.02f * s.distance;
                const uint8_t was = before.empty() ? uint8_t(kMoving) : before[s.older];
                if (m.motion[s.object] == kStanding)
                    ++model.standing;
                else if (was == kMoving && !(fixed && leapt))
                    model.moving += before.empty() ? 0u : 1u; // twice in a row: a single leap may be a wrong match
                else if (model.standing >= 8u && model.standing >= 4u * model.moving && leapt)
                    leaps.push_back(&s);
            }
            for (const Step *leap : leaps)
            {
                const auto together = std::count_if(leaps.begin(), leaps.end(), [&](const Step *other)
                    { return other->base != leap->base && std::hypot(other->move[0] - leap->move[0], other->move[1] - leap->move[1], other->move[2] - leap->move[2]) < 0.25f * leap->length; });
                if (together >= 4)
                    continue;
                m.previous[leap->object] = -1;
                m.kind[leap->object] = kUnmatched;
            }
        }
        // Each object's other batches as its first.
        for (size_t i = 0; i < n; ++i)
            if (to.batches[i].key != 0u)
                if (const uint32_t own = to.keys.find(to.batches[i].key); own != Frame::KeyIndex::kNone && own != i)
                {
                    m.previous[i] = m.previous[own];
                    m.kind[i] = m.kind[own];
                }
        for (const auto &[id, view] : views)
            if (view.parts >= 6u && view.turned * 10u >= view.parts * 6u)
                m.cutViews[id] = true;
            else if (view.matched >= 6u && view.moved * 10u >= view.matched * 6u)
            {
                // A fast turn moves everything on the screen as a cut does. Told apart by the camera's move, where it is
                // known: a turn of less than 15 degrees that leaves the objects near their places is no cut. (Not told by
                // objects in the world, which a cut leaves where they are: there the turn is out of their moves already.)
                const auto found = moves.find(id);
                const float *d = found != moves.end() && found->second.known ? found->second.d : nullptr;
                const bool turn = d && view.seen * 2u < view.parts && (d[0] + d[5] + d[10] - 1.0f) * 0.5f > 0.966f && view.teleported * 10u < view.matched * 6u;
                if (!turn)
                    m.cutViews[id] = true;
            }
        if (!m.cutViews.empty())
            for (size_t i = 0; i < n; ++i)
                m.cut[i] = m.cutViews.count(viewOf(to.batches[i].clip)) != 0u ? 1u : 0u;
    }

    bool Renderer::present(float x, float y, float width, float height)
    {
        if (!gl::loaded())
            return false;
        const gl::Api &g = gl::api();
        std::shared_ptr<const Frame> published, overlay, backdrop;
        {
            std::lock_guard<std::mutex> lock(m_mutex);
            published = m_published;
            overlay = m_overlayPublished;
            backdrop = m_backdrop;
        }
        // Interpolating: the two frames the window's clock lies between (pickInterpolated), the newer drawn with its
        // keyed objects and tracked triangles that far back toward the older. Otherwise the newest, once.
        const double presentNow = secondsNow();
        const bool interpolate = interpolating();
        std::shared_ptr<const Frame> previous;
        float alpha = 1.0f;
        if (interpolate)
        {
            std::shared_ptr<const Frame> to;
            if (pickInterpolated(previous, to, alpha, presentNow))
                m_shown = std::move(to);
        }
        else if (published && published != m_shown && (!m_shown || published->time > m_shown->time))
            m_shown = published;
        // Interpolating, the 2D published with the frame shown (a game frame behind the newest), while the port
        // publishes its 2D with its frames (the newest frame has the newest 2D; otherwise the newest 2D).
        if (interpolate && m_shown && m_shown->overlay && published && published->overlay == overlay)
            overlay = m_shown->overlay;
        if (backdrop && secondsNow() - backdrop->time > 0.2)
            backdrop = nullptr;
        // Nothing of the port's own frame yet (a movie, a loading bar): only its 2D and the movie's picture.
        const bool overlayOnly = !m_shown && ((overlay && !overlay->batches.empty()) || backdrop);
        if (!m_enabled || (!overlayOnly && !m_shown))
            return false;
        if (!m_gpu)
        {
            m_gpu = std::make_shared<Gpu>();
            if (!m_gpu->init())
            {
                m_gpu->release();
                m_enabled = false;
                return false;
            }
        }
        Gpu &gpu = *m_gpu;
        {
            // The caller's framebuffer (GL_FRAMEBUFFER_BINDING): the window's, or a capture's offscreen one. The frame's
            // target is drawn, then the picture goes there.
            gl::GLint bound = 0;
            g.GetIntegerv(0x8CA6, &bound);
            gpu.presentTo = static_cast<gl::GLuint>(bound);
        }
        gpu.largeUploads = 0;
        gpu.now = presentNow;
        gpu.sweepTextures();
        static const bool s_textureStats = [] { const char *v = std::getenv("PS2X_TEXTURE_STATS"); return v && *v && *v != '0'; }();
        if (const TextureUpscale upscale = textureUpscale(); (upscale.on() || s_textureStats || TextureReplacements::instance().active()) && presentNow - gpu.textureStatsAt >= 10.0)
        {
            gpu.textureStatsAt = presentNow;
            const TextureUpscaler::Stats u = TextureUpscaler::instance().stats();
            std::fprintf(stderr, "[render] textures: %zu sent, %.1f MB, %llu uploads (%.1f MB) since the last line; upscale %s %s: %llu made "
                                 "(%.1f ms each, %.2f s), %.1f MB kept, %llu waiting\n",
                         gpu.textures.size() + gpu.overlayTextures.size(), static_cast<double>(gpu.textureBytes) / 1048576.0,
                         static_cast<unsigned long long>(gpu.uploads), static_cast<double>(gpu.uploadedBytes) / 1048576.0,
                         upscaleFactorName(upscale.factor), upscaleFilterName(upscale.filter), static_cast<unsigned long long>(u.made),
                         u.made ? u.seconds * 1000.0 / static_cast<double>(u.made) : 0.0, u.seconds, static_cast<double>(u.bytes) / 1048576.0,
                         static_cast<unsigned long long>(u.queued - u.made));
            gpu.uploads = gpu.uploadedBytes = 0;
            if (const TextureReplacements::Stats r = TextureReplacements::instance().stats(); r.files)
                std::fprintf(stderr, "[render] texture replacements: %llu files, %llu loaded (%.1f ms each), %llu refused, %.1f MB kept\n",
                             static_cast<unsigned long long>(r.files), static_cast<unsigned long long>(r.loaded),
                             r.loaded ? r.seconds * 1000.0 / static_cast<double>(r.loaded) : 0.0,
                             static_cast<unsigned long long>(r.refused), static_cast<double>(r.bytes) / 1048576.0);
        }
        gl::GLint viewport[4] = {0, 0, 1, 1};
        g.GetIntegerv(gl::kViewport, viewport);
        // The injector's turn (setBeforeOverlay): the window only, not a capture's framebuffer; it may leave any state.
        const auto beforeOverlay = [&]
        {
            if (!m_beforeOverlay || gpu.presentTo != 0u)
                return;
            m_beforeOverlay(m_beforeOverlayUser, viewport[2], viewport[3]);
            g.BindFramebuffer(gl::kFramebuffer, gpu.presentTo);
            g.Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);
            g.Disable(gl::kDepthTest);
            g.Disable(gl::kStencilTest);
            g.Disable(gl::kScissorTest);
            g.Disable(gl::kCullFace);
            g.ColorMask(gl::kTrue, gl::kTrue, gl::kTrue, gl::kTrue);
            g.ActiveTexture(gl::kTexture0);
            g.UseProgram(0);
            g.BindVertexArray(0);
        };
        if (overlayOnly)
        {
            if (backdrop)
                drawOverlay(*backdrop, x, y, width, height);
            beforeOverlay();
            if (overlay)
                drawOverlay(*overlay, x, y, width, height);
            return true;
        }
        const std::shared_ptr<const Frame> frame = m_shown;
        const float scale = renderScale();
        const int w = std::max(1, static_cast<int>(std::lround(width * scale))), h = std::max(1, static_cast<int>(std::lround(height * scale)));
        if (!gpu.target(w, h))
            return false;
        gpu.multisample(antiAliasing());
        // Filtered to the window when the render scale makes it another size (over 1 also averaged: the present's box
        // filter), as it is (point) otherwise.
        if (const bool filtered = scale != 1.0f; filtered != gpu.targetFiltered)
        {
            g.BindTexture(gl::kTexture2D, gpu.colour);
            g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, static_cast<gl::GLint>(filtered ? gl::kLinear : gl::kNearest));
            g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, static_cast<gl::GLint>(filtered ? gl::kLinear : gl::kNearest));
            gpu.targetFiltered = filtered;
        }

        // Keep history stable when the same game frame is presented more than once.
        if (gpu.previousWidth != w || gpu.previousHeight != h) {
            if (gpu.previousColour) g.DeleteTextures(1,&gpu.previousColour);
            // Black, cleared on the GPU: sent from memory it was 130 MB at 7680 x 4320, and as much kept by the driver.
            gpu.previousColour=gpu.makeTexture(nullptr,w,h,gl::kClampToEdge);
            gl::GLuint clearing=0;
            g.GenFramebuffers(1,&clearing);
            g.BindFramebuffer(gl::kFramebuffer,clearing);
            g.FramebufferTexture2D(gl::kFramebuffer,gl::kColorAttachment0,gl::kTexture2D,gpu.previousColour,0);
            g.Disable(gl::kScissorTest);
            g.ColorMask(gl::kTrue,gl::kTrue,gl::kTrue,gl::kTrue);
            g.ClearColor(0,0,0,0);
            g.Clear(gl::kColorBufferBit);
            g.BindFramebuffer(gl::kFramebuffer,gpu.presentTo);
            g.DeleteFramebuffers(1,&clearing);
            gpu.previousWidth=w; gpu.previousHeight=h; gpu.previousSerial=frame->serial;
        } else if (gpu.previousSerial != frame->serial) {
            const bool needsHistory = std::any_of(frame->batches.begin(), frame->batches.end(), [](const Batch &batch) {
                return batch.material.fromFrame && batch.material.source == Material::kPreviousFrame;
            });
            if (needsHistory)
            {
                g.BindFramebuffer(gl::kFramebuffer, gpu.fbo);
                g.BindTexture(gl::kTexture2D, gpu.previousColour);
                g.CopyTexSubImage2D(gl::kTexture2D, 0, 0, 0, 0, 0, w, h);
            }
            gpu.previousSerial=frame->serial;
        }
        const size_t bytes = frame->vertices.size() * sizeof(Vertex);
        g.BindVertexArray(gpu.vao);
        if (bytes > gpu.vboBytes)
        {
            if (gpu.vbo != 0)
                g.DeleteBuffers(1, &gpu.vbo);
            gpu.vboBytes = std::max(bytes, gpu.vboBytes * 2u);
            g.GenBuffers(1, &gpu.vbo);
            g.BindBuffer(gl::kArrayBuffer, gpu.vbo);
            g.BufferData(gl::kArrayBuffer, static_cast<gl::GLsizeiptr>(gpu.vboBytes), nullptr, gl::kDynamicDraw);
            g.VertexAttribPointer(0, 3, gl::kFloat, gl::kFalse, sizeof(Vertex), reinterpret_cast<const void *>(0));
            g.VertexAttribPointer(1, 2, gl::kFloat, gl::kFalse, sizeof(Vertex), reinterpret_cast<const void *>(12));
            g.VertexAttribPointer(2, 4, gl::kUnsignedByte, gl::kTrue, sizeof(Vertex), reinterpret_cast<const void *>(20));
            g.VertexAttribPointer(3, 1, gl::kFloat, gl::kFalse, sizeof(Vertex), reinterpret_cast<const void *>(24));
            g.VertexAttribPointer(4, 1, gl::kFloat, gl::kFalse, sizeof(Vertex), reinterpret_cast<const void *>(28));
            g.EnableVertexAttribArray(0);
            g.EnableVertexAttribArray(1);
            g.EnableVertexAttribArray(2);
            g.EnableVertexAttribArray(3);
            g.EnableVertexAttribArray(4);
        }
        if (bytes != 0u)
        {
            g.BindBuffer(gl::kArrayBuffer, gpu.vbo);
            g.BufferSubData(gl::kArrayBuffer, 0, static_cast<gl::GLsizeiptr>(bytes), frame->vertices.data());
        }

        // Interpolating: the keyed batches' matrices between the two frames, and the tracked triangles' corners.
        const bool lerping = interpolate && previous && alpha < 1.0f;
        struct Lerped
        {
            float matrix[16];
            bool use = false;
        };
        static thread_local std::vector<Lerped> s_lerped;
        s_lerped.assign(lerping ? frame->batches.size() : 0u, Lerped{});
        PresentInfo info;
        info.time = presentNow;
        info.from = previous ? previous->serial : 0u;
        info.to = frame->serial;
        info.alpha = lerping ? alpha : 1.0f;
        if (lerping)
        {
            if (m_match.from != previous->serial || m_match.to != frame->serial)
                matchFrames(*previous, *frame); // once per pair of frames
            const size_t n = frame->batches.size();
            // The cameras of the newer frame and where each was in the older, from the matched objects (a few a frame:
            // the scene's, a split screen's, a sky's). An object with no match of its own (new, teleported, one of several
            // alike that cannot be told apart) is still seen through its camera between the two: left at the newer camera
            // it ran up to a game frame ahead of the scenery around it, and fell back with each new game frame. Only
            // where the camera's part has the view in it; a projection alone does not move.
            struct Camera
            {
                const float *newer, *older;
            };
            std::vector<Camera> cameras;
            const auto olderCamera = [&cameras](const float *newer) -> const float *
            {
                for (const Camera &c : cameras)
                    if (std::memcmp(c.newer, newer, 16u * sizeof(float)) == 0)
                        return c.older;
                return nullptr;
            };
            constexpr size_t kCameras = 32u;
            for (size_t i = 0; i < n && cameras.size() < kCameras; ++i)
            {
                const Batch &b = frame->batches[i];
                if (b.key == 0u || !b.hasParts || m_match.previous[i] < 0 || m_match.kind[i] == kTeleport || m_match.cut[i])
                    continue;
                const Batch &p = previous->batches[static_cast<size_t>(m_match.previous[i])];
                if (p.hasParts && !olderCamera(b.camera))
                    cameras.push_back({b.camera, p.camera});
            }
            size_t last = SIZE_MAX;
            for (size_t i = 0; i < n; ++i)
            {
                const Batch &b = frame->batches[i];
                if (b.key == 0u)
                    continue;
                ++info.keyedBatches;
                const int32_t from = m_match.previous[i];
                const uint8_t kind = m_match.kind[i];
                if (m_match.cut[i])
                    continue;
                if (from < 0 || kind == kTeleport)
                {
                    if (const float *older = b.hasParts ? olderCamera(b.camera) : nullptr; older && std::memcmp(older, b.camera, 16u * sizeof(float)) != 0)
                    {
                        float camera[16];
                        lerpMatrix(older, b.camera, alpha, camera);
                        multiply(camera, b.object, s_lerped[i].matrix);
                        s_lerped[i].use = true;
                    }
                    continue;
                }
                if (last != SIZE_MAX && frame->batches[last].key == b.key && m_match.previous[last] == from) // the object's next batch
                {
                    s_lerped[i] = s_lerped[last];
                    info.interpolatedBatches += s_lerped[i].use ? 1u : 0u;
                    continue;
                }
                last = i;
                const Batch &p = previous->batches[static_cast<size_t>(from)];
                if (b.hasParts && p.hasParts)
                {
                    float camera[16], object[16];
                    lerpMatrix(p.camera, b.camera, alpha, camera);
                    if (kind == kSpin)
                    {
                        std::memcpy(object, b.object, sizeof(object));
                        for (int k = 12; k < 16; ++k)
                            object[k] = p.object[k] + (b.object[k] - p.object[k]) * alpha;
                    }
                    else
                        interpolateObject(p.object, b.object, alpha, object);
                    multiply(camera, object, s_lerped[i].matrix);
                }
                else if (kind == kLerp)
                    lerpMatrix(p.matrix, b.matrix, alpha, s_lerped[i].matrix);
                else
                    continue;
                s_lerped[i].use = true;
                ++info.interpolatedBatches;
            }
            // Tracked triangles: each corner between where the older frame had it and where the newer has it.
            const float jumpPixels = 0.3f * frame->screen.width;
            for (size_t i = 0; i < n; ++i)
            {
                const Batch &b = frame->batches[i];
                if (b.idFirst < 0)
                    continue;
                // A keyed one (its corners in its object's space): only while the object is matched, and no jump test
                // (the space is the object's, not the screen's).
                const bool keyed = b.key != 0u;
                const bool unmatched = keyed && (m_match.previous[i] < 0 || m_match.kind[i] == kTeleport || m_match.cut[i]);
                const bool viewCut = m_match.cutViews.count(viewOf(b.clip)) != 0u;
                m_trackedScratch.assign(frame->vertices.begin() + b.first, frame->vertices.begin() + b.first + b.count);
                bool moved = false;
                for (uint32_t t = 0; t < b.count / 3u; ++t)
                {
                    const uint64_t id = frame->triangleIds[static_cast<size_t>(b.idFirst) + t];
                    if (id == 0u)
                        continue;
                    ++info.trackedTriangles;
                    const uint32_t found = previous->tracked.find(id);
                    if (viewCut || unmatched || found == Frame::KeyIndex::kNone || found + 3u > previous->vertices.size())
                        continue;
                    const Vertex *pv = &previous->vertices[found];
                    Vertex *cv = &m_trackedScratch[3u * t];
                    const float dx = (cv[0].x + cv[1].x + cv[2].x - pv[0].x - pv[1].x - pv[2].x) / 3.0f;
                    const float dy = (cv[0].y + cv[1].y + cv[2].y - pv[0].y - pv[1].y - pv[2].y) / 3.0f;
                    if (!keyed && std::hypot(dx, dy) > jumpPixels)
                        continue;
                    for (int k = 0; k < 3; ++k)
                    {
                        cv[k].x = pv[k].x + (cv[k].x - pv[k].x) * alpha;
                        cv[k].y = pv[k].y + (cv[k].y - pv[k].y) * alpha;
                        cv[k].z = pv[k].z + (cv[k].z - pv[k].z) * alpha;
                    }
                    moved = true;
                    ++info.trackedInterpolated;
                }
                if (moved)
                    g.BufferSubData(gl::kArrayBuffer, static_cast<gl::GLintptr>(b.first * sizeof(Vertex)),
                                    static_cast<gl::GLsizeiptr>(b.count * sizeof(Vertex)), m_trackedScratch.data());
            }
        }
        m_lastPresent = info;

        const Screen &screen = frame->screen;
        gpu.times.begin();
        g.BindFramebuffer(gl::kFramebuffer, gpu.drawFbo());
        g.Viewport(0, 0, w, h);
        g.Disable(gl::kScissorTest);
        g.DepthMask(gl::kTrue);
        if (m_presentsAlone)
        {
            const uint32_t c = m_clearColour.load(std::memory_order_relaxed);
            // Alpha 0: under it, circuit 2 shows (menus).
            g.ClearColor(static_cast<float>(c & 0xffu) / 255.0f, static_cast<float>((c >> 8) & 0xffu) / 255.0f,
                         static_cast<float>((c >> 16) & 0xffu) / 255.0f, 0.0f);
        }
        else
            g.ClearColor(0.0f, 0.0f, 0.0f, 0.0f);
        g.ClearDepth(1.0);
        g.ClearStencil(kStencilEmpty);
        g.ColorMask(gl::kTrue,gl::kTrue,gl::kTrue,gl::kTrue);
        g.Clear(gl::kColorBufferBit | gl::kDepthBufferBit | gl::kStencilBufferBit);
        const float screenRect[4] = {screen.originX, screen.originY, screen.width, screen.height};
        g.Disable(gl::kCullFace);
        g.DepthFunc(gl::kLequal);
        gl::GLuint activeShader = 0;
        g.ActiveTexture(gl::kTexture0);
        const float uvAsGiven[4] = {1.0f, 0.0f, 1.0f, 0.0f};
        // Each batch's clip (the port's setClip) in the target's pixels, bottom-up; x1 <= x0: none.
        struct Rect
        {
            int x0 = 0, y0 = 0, x1 = 0, y1 = 0;
        };
        int drawWidth=w, drawHeight=h;
        const auto clipOf = [&](const Batch &batch)
        {
            Rect rect;
            const float *own = batch.clip;
            if (own[2] <= own[0])
                return rect;
            const float sx = static_cast<float>(drawWidth) / screen.width, sy = static_cast<float>(drawHeight) / screen.height;
            rect.x0 = std::clamp(static_cast<int>(std::lround((own[0] - screen.originX) * sx)), 0, drawWidth);
            rect.x1 = std::clamp(static_cast<int>(std::lround((own[2] - screen.originX) * sx)), 0, drawWidth);
            rect.y0 = std::clamp(static_cast<int>(std::lround(drawHeight - (own[3] - screen.originY) * sy)), 0, drawHeight);
            rect.y1 = std::clamp(static_cast<int>(std::lround(drawHeight - (own[1] - screen.originY) * sy)), 0, drawHeight);
            if (rect.x0 == 0 && rect.y0 == 0 && rect.x1 == drawWidth && rect.y1 == drawHeight)
                rect = Rect{}; // the whole target: no clip
            else if (rect.x1 <= rect.x0 || rect.y1 <= rect.y0)
                rect = Rect{0, 0, 0, -1}; // nothing shows
            return rect;
        };
        bool scissored = false;
        bool touched[Material::kAuxiliaryImages] = {};
        // The depth lookup's copy of the frame's depth (gpu.imageDepth) holds the depth as it is now while no batch since
        // the copy has written depth: a lookup then reads it as it is. Copied again into the texture the last draw sampled,
        // nothing changed, NVIDIA's GPU hung (595.97, RTX 5070 Ti; Steambot's M_14_03 in the evening, two depth-lookup
        // passes a frame: a TDR, nvlddmkm 153, in about 4 hidden test runs in 10, none in 20 with one copy).
        bool depthImageCurrent = false, depthWrittenBefore = false;
        uint8_t drawingTarget = 0;
        bool drawingFrameDepth = false;
        // A shader-blend batch (its draw state set, the target's copy taken) drawn in parts: each part's triangles
        // overlap none before them in it (their insides: neighbours sharing an edge do not), and the copy is taken
        // again over the next part's rectangle, so each triangle blends over the ones drawn before it, as on the GS.
        std::vector<std::array<float, 6>> partCorners; // each triangle's corners, the target's pixels bottom-up
        std::vector<uint8_t> partWhole;                 // a corner behind the eye: taken as covering the whole target
        // A batch's rectangle on a width x height target (bottom-up pixels, a pixel of margin, clamped), for the copies
        // its shader reads at the fragment's own pixel; the whole target when a vertex lies behind the eye.
        const auto batchRect = [&](const Batch &batch, const float *matrix, int width, int height, int &x0, int &y0, int &x1, int &y1)
        {
            x0 = 0; y0 = 0; x1 = width; y1 = height;
            const float sx = static_cast<float>(width) / screen.width, sy = static_cast<float>(height) / screen.height;
            float lx = 1e30f, ly = 1e30f, hx = -1e30f, hy = -1e30f;
            for (uint32_t k = 0; k < batch.count; ++k)
            {
                const size_t at = static_cast<size_t>(batch.first) + k;
                if (at >= frame->vertices.size())
                    return;
                const auto &v = frame->vertices[at];
                const float x = matrix[0] * v.x + matrix[4] * v.y + matrix[8] * v.z + matrix[12];
                const float y = matrix[1] * v.x + matrix[5] * v.y + matrix[9] * v.z + matrix[13];
                const float wv = matrix[3] * v.x + matrix[7] * v.y + matrix[11] * v.z + matrix[15];
                if (!(wv > 0.0f))
                    return;
                const float px = (x / wv - screen.originX) * sx, py = static_cast<float>(height) - (y / wv - screen.originY) * sy;
                lx = std::min(lx, px); hx = std::max(hx, px);
                ly = std::min(ly, py); hy = std::max(hy, py);
            }
            if (!(hx >= lx && hy >= ly))
                return;
            x0 = std::clamp(static_cast<int>(std::floor(lx)) - 1, 0, width);
            y0 = std::clamp(static_cast<int>(std::floor(ly)) - 1, 0, height);
            x1 = std::clamp(static_cast<int>(std::ceil(hx)) + 1, 0, width);
            y1 = std::clamp(static_cast<int>(std::ceil(hy)) + 1, 0, height);
        };
        const auto drawShaderBlendParts = [&](const Batch &batch, const float *matrix)
        {
            const uint32_t triangles = batch.count / 3u;
            partCorners.resize(triangles);
            partWhole.assign(triangles, 0);
            const float sx = static_cast<float>(drawWidth) / screen.width, sy = static_cast<float>(drawHeight) / screen.height;
            for (uint32_t t = 0; t < triangles; ++t)
                for (uint32_t k = 0; k < 3u; ++k)
                {
                    const size_t at = static_cast<size_t>(batch.first) + t * 3u + k;
                    if (at >= frame->vertices.size()) { partWhole[t] = 1; continue; }
                    const auto &v = frame->vertices[at];
                    const float x = matrix[0] * v.x + matrix[4] * v.y + matrix[8] * v.z + matrix[12];
                    const float y = matrix[1] * v.x + matrix[5] * v.y + matrix[9] * v.z + matrix[13];
                    const float w = matrix[3] * v.x + matrix[7] * v.y + matrix[11] * v.z + matrix[15];
                    if (!(w > 0.0f)) { partWhole[t] = 1; continue; }
                    partCorners[t][2 * k] = (x / w - screen.originX) * sx;
                    partCorners[t][2 * k + 1] = static_cast<float>(drawHeight) - (y / w - screen.originY) * sy;
                }
            // Whether q lies outside one of p's edges (a degenerate p covers nothing).
            const auto separated = [](const std::array<float, 6> &p, const std::array<float, 6> &q)
            {
                const float area = (p[2] - p[0]) * (p[5] - p[1]) - (p[4] - p[0]) * (p[3] - p[1]);
                if (!(std::fabs(area) > 1e-6f))
                    return true;
                const float side = area > 0.0f ? 1.0f : -1.0f; // inside is to the left of each edge when positive
                for (int e = 0; e < 3; ++e)
                {
                    const int i = e, j = (e + 1) % 3;
                    const float ex = p[2 * j] - p[2 * i], ey = p[2 * j + 1] - p[2 * i + 1];
                    const float margin = 0.01f * std::sqrt(ex * ex + ey * ey);
                    bool outside = true;
                    for (int c = 0; c < 3 && outside; ++c)
                        outside = side * (ex * (q[2 * c + 1] - p[2 * i + 1]) - ey * (q[2 * c] - p[2 * i])) <= margin;
                    if (outside)
                        return true;
                }
                return false;
            };
            const auto overlap = [&](uint32_t a, uint32_t b)
            { return partWhole[a] || partWhole[b] || (!separated(partCorners[a], partCorners[b]) && !separated(partCorners[b], partCorners[a])); };
            for (uint32_t start = 0; start < triangles;)
            {
                uint32_t end = start + 1;
                for (; end < triangles && end - start < 128u; ++end)
                {
                    bool hit = false;
                    for (uint32_t t = start; t < end && !hit; ++t)
                        hit = overlap(t, end);
                    if (hit)
                        break;
                }
                // The copy before each part, its rectangle (the first part's too: no copy is taken before the batch).
                {
                    int x0 = 0, y0 = 0, x1 = drawWidth, y1 = drawHeight;
                    bool whole = false;
                    float lx = 1e30f, ly = 1e30f, hx = -1e30f, hy = -1e30f;
                    for (uint32_t t = start; t < end; ++t)
                    {
                        whole = whole || partWhole[t];
                        for (int c = 0; c < 3; ++c)
                        {
                            lx = std::min(lx, partCorners[t][2 * c]); hx = std::max(hx, partCorners[t][2 * c]);
                            ly = std::min(ly, partCorners[t][2 * c + 1]); hy = std::max(hy, partCorners[t][2 * c + 1]);
                        }
                    }
                    if (!whole)
                    {
                        x0 = std::clamp(static_cast<int>(std::floor(lx)) - 1, 0, drawWidth);
                        y0 = std::clamp(static_cast<int>(std::floor(ly)) - 1, 0, drawHeight);
                        x1 = std::clamp(static_cast<int>(std::ceil(hx)) + 1, 0, drawWidth);
                        y1 = std::clamp(static_cast<int>(std::ceil(hy)) + 1, 0, drawHeight);
                    }
                    if (x1 > x0 && y1 > y0)
                    {
                        if (drawingTarget) g.BindFramebuffer(gl::kFramebuffer, gpu.auxiliary[drawingTarget].fbo);
                        else gpu.resolveColour(x0, y0, x1 - x0, y1 - y0);
                        g.ActiveTexture(gl::kTexture0 + 3);
                        g.BindTexture(gl::kTexture2D, gpu.blendDestination);
                        g.CopyTexSubImage2D(gl::kTexture2D, 0, x0, y0, x0, y0, x1 - x0, y1 - y0);
                        g.ActiveTexture(gl::kTexture0);
                        g.BindFramebuffer(gl::kFramebuffer, drawingTarget ? gpu.auxiliary[drawingTarget].fbo : gpu.drawFbo());
                    }
                }
                g.DrawArrays(gl::kTriangles, static_cast<gl::GLint>(batch.first + start * 3u), static_cast<gl::GLsizei>((end - start) * 3u));
                start = end;
            }
        };
        // The frame's commands go to the GPU in pieces: a flush before the first batch and every 256 after it (and one
        // before the swap, in the window). Sent whole, NVIDIA's driver (595.97, RTX 5070 Ti) sometimes hung the GPU: a
        // TDR (Display 4101, nvlddmkm 153) that reset the display driver for every GL process on the machine, the process
        // ended in nvoglv64.dll (0xC0000409) or at a call to 0. Seen in Steambot's hidden test runs (presents not waited
        // for), from a state's first frames on: about 1,600 batches a frame. Any wait for the GPU inside the first frames
        // (before every batch, or every 64th) stopped it, a wait after each swap did not; with these flushes none of 40
        // runs hung, against 5 to 10 of 15 to 20 without. Two to eight flushes a frame. BOZO_PRESENT_FLUSH=0: none.
        const bool flushing = presentFlushes();
        if (flushing)
            g.Flush();
        for (size_t index = 0; index < frame->batches.size(); ++index)
        {
            if (flushing && index != 0u && index % 256u == 0u)
                g.Flush();
            const Batch &batch = frame->batches[index];
            const float *matrix = !s_lerped.empty() && s_lerped[index].use ? s_lerped[index].matrix : batch.matrix;
            const Material &m = batch.material;
            if (gpu.times.level >= 2)
            {
                char label[200];
                std::snprintf(label, sizeof(label), "target %u source %u texture %dx%d blend %d gs %u%u%u%u from frame %d depth %d%d, %u vertices",
                              unsigned(m.target), unsigned(m.source), batch.texture ? int(batch.texture->width) : 0,
                              batch.texture ? int(batch.texture->height) : 0, int(m.blend), unsigned(m.blendA), unsigned(m.blendB),
                              unsigned(m.blendC), unsigned(m.blendD), int(m.fromFrame), int(m.depthTest), int(m.depthWrite), unsigned(batch.count));
                gpu.times.stamp(Gpu::GpuTimes::Draw, label);
            }
            if (depthWrittenBefore)
                depthImageCurrent = false;
            depthWrittenBefore = m.depthWrite || m.depthFromTexture || m.stencilClear;
            if (m.target >= Material::kAuxiliaryImages || m.target == Material::kPreviousFrame || m.source >= Material::kAuxiliaryImages)
                throw std::runtime_error("native render target index outside supported range");
            const bool explicitResize=m.target && m.targetWidth &&
                (gpu.auxiliary[m.target].width!=m.targetWidth || gpu.auxiliary[m.target].height!=m.targetHeight);
            if (m.frameDepth && !m.target)
                throw std::runtime_error("native frame-depth draw requires an auxiliary target");
            if (m.target != drawingTarget || explicitResize || (m.target && m.frameDepth != drawingFrameDepth)) {
                drawingTarget=m.target;
                drawingFrameDepth=m.target && m.frameDepth;
                drawWidth=w; drawHeight=h;
                if (drawingTarget) {
                    const uint32_t size=m_targetSize[drawingTarget].load();
                    const bool shared=m.frameDepth || (m_sharedDepth.load() & (1u << drawingTarget)) != 0;
                    if(shared && m.targetWidth && (m.targetWidth!=w || m.targetHeight!=h))
                        throw std::runtime_error("native shared depth requires matching image dimensions");
                    if (size && !shared) { drawWidth=size >> 16; drawHeight=size & 0xffff; }
                    if(m.targetWidth){drawWidth=m.targetWidth;drawHeight=m.targetHeight;}
                    if (shared)
                        gpu.resolve(); // the frame's depth so far, for a target sharing it
                    // At another size its images are others (kept from an earlier use, or new): blank, as new ones.
                    const auto &was = gpu.auxiliary[drawingTarget];
                    const bool resized = !was.colour || was.width != drawWidth || was.height != drawHeight;
                    if (!gpu.auxiliaryTarget(drawingTarget,drawWidth,drawHeight,shared))
                        throw std::runtime_error("native render target framebuffer incomplete");
                    if (!touched[drawingTarget] || explicitResize || resized) {
                        g.Disable(gl::kScissorTest); scissored=false;
                        g.ColorMask(gl::kTrue,gl::kTrue,gl::kTrue,gl::kTrue);
                        g.DepthMask(gl::kTrue); g.ClearColor(0,0,0,0);
                        g.Clear(gl::kColorBufferBit | (shared ? 0 : gl::kDepthBufferBit));
                        touched[drawingTarget]=true;
                    }
                } else g.BindFramebuffer(gl::kFramebuffer,gpu.drawFbo());
                g.Viewport(0,0,drawWidth,drawHeight);
            }
            const Rect clip = clipOf(batch);
            if (clip.y1 < 0)
                continue;
            const bool alphaOnly=m.blend==Material::Blend::AlphaOnly;
            const auto channel = [&](uint32_t bit) { return (m.colourMask >> bit) & 1u ? gl::kTrue : gl::kFalse; };
            g.ColorMask(alphaOnly ? gl::kFalse : channel(0),alphaOnly ? gl::kFalse : channel(1),
                        alphaOnly ? gl::kFalse : channel(2),channel(3));
            // The GS blend in the shader, against a copy of the target: for GS-arithmetic image passes (the factor and
            // (A - B) x C / 128 truncate as on the GS), and for any draw whose form the GPU blender has no factors for:
            // X x C + X (A = D, B = 0: ALPHA 0x49 Cd x (1 + As), 0x08 Cs x (1 + As)). Rare: a few draws a frame.
            const bool timesOnePlus = m.blendA == m.blendD && m.blendB == 2u && m.blendA != 2u;
            // A palette pass (ImageProcessing::paletteSource) is one of a game's GS image passes: its blend in bytes too.
            const bool palettePass = m.imageProcessing && m.imageProcessing->paletteSource;
            // A GS blend by the source alpha whose As can pass 0x80 (GS arithmetic): the GPU's blender would hold it to 1.0.
            const bool gsArithmetic = Renderer::instance().gsArithmetic();
            bool alphaOverOne = false;
            if (m.gsBlend && m.blendC == 0u && gsArithmetic)
            {
                uint32_t vertexAlpha = 0;
                for (uint32_t v = batch.first; v < batch.first + batch.count && v < frame->vertices.size(); ++v)
                    vertexAlpha = std::max(vertexAlpha, frame->vertices[v].rgba >> 24);
                uint32_t as = vertexAlpha;
                if (m.textured && batch.texture && m.textureAlpha)
                {
                    const uint32_t texel = gpu.mostAlpha(batch.texture);
                    using Function = Material::TextureFunction;
                    as = m.textureFunction == Function::Modulate ? texel * vertexAlpha / 128u
                         : m.textureFunction == Function::Highlight ? texel + vertexAlpha : texel;
                }
                alphaOverOne = as > 0x80u;
            }
            // An additive GS blend (Cs x As + Cd) whose As passes 0x80 needs no copy of the target: the shader writes the
            // term floor(Cs x As / 128) and the blender adds it (ONE, ONE). The copy is taken once per batch, so the
            // shader blend lost every overlap inside one: a torch's flame particles kept only the last one's light (7x dim).
            // The subtractive form (Cd - Cs x As, ALPHA 0x42) is as free of order: the term rounded up, reverse-subtracted.
            const bool overOneTerm = alphaOverOne && m.blendC == 0u && m.blendD == 1u && !(m.fromFrame && m.source) && !palettePass;
            const bool additiveOverOne = overOneTerm && m.blendA == 0u && m.blendB == 2u;
            const bool subtractiveOverOne = overOneTerm && m.blendA == 2u && m.blendB == 0u;
            const bool shaderBlend = m.gsBlend && ((m.fromFrame && m.source && gsArithmetic) || timesOnePlus ||
                                                   palettePass || (alphaOverOne && !additiveOverOne && !subtractiveOverOne));
            // Material::alphaWeightedFilter: a texture blended by its own alpha times its colour.
            const bool blendsByAlpha = m.gsBlend ? m.blendC == 0u && (m.blendA == 0u || m.blendB == 0u)
                                                 : m.blend == Material::Blend::Alpha || m.blend == Material::Blend::Additive;
            const bool bounded = m.smoothFar && m.uvBounds[2] > m.uvBounds[0] && m.uvBounds[3] > m.uvBounds[1] &&
                                 Renderer::instance().textureSmoothing() > 0;
            const bool pixels = Renderer::instance().pixelTextures() && Renderer::pixelated(m);
            const bool weighted = m.alphaWeightedFilter && m.textured && batch.texture &&
                                  m.textureAlpha && !m.nearest && !pixels && blendsByAlpha && !m.imageProcessing;
            const bool sharp = m.nearest && !m.fromFrame && m.textured && batch.texture && Renderer::instance().sharpPixels();
            // Renderer::setGsAdditiveArithmetic: the additive term truncated in the shader, added as it is (ONE, ONE).
            const bool truncatedAdd = additiveOverOne || (Renderer::instance().gsAdditiveArithmetic() && !shaderBlend && !m.gsBlend &&
                                                          m.blend == Material::Blend::Additive);
            // Renderer::setGsAlphaArithmetic: (Cs - Cd) x As + Cd, from Blend::Alpha or a GS blend of that form (ALPHA 0x44).
            const bool gsAlphaForm = m.gsBlend && m.blendA == 0u && m.blendB == 1u && m.blendC == 0u && m.blendD == 1u;
            const bool truncatedAlpha = Renderer::instance().gsAlphaArithmetic() && !shaderBlend &&
                                        (gsAlphaForm || (!m.gsBlend && m.blend == Material::Blend::Alpha));
            const bool simple = gpu.simple.shader && !m.alphaTest && !m.imageProcessing && !shaderBlend && !bounded && !weighted && !sharp &&
                                !gsArithmetic && !truncatedAdd && !truncatedAlpha && !subtractiveOverOne && !m.levels.enabled &&
                                m.destinationAlpha == Material::DestinationAlpha::Off;
            const auto &program = simple ? gpu.simple : gpu.draw;
            if (activeShader != program.shader)
            {
                activeShader = program.shader;
                g.UseProgram(activeShader);
                g.Uniform4fv(program.locScreen, 1, screenRect);
                g.Uniform1f(program.locDepthMax, screen.depthMax);
                g.Uniform1i(program.locTex, 0);
            }
            g.Uniform1i(program.locDepthClamp, m.depthClamp ? 1 : 0);
            if (m.depthClamp)
                g.Enable(gl::kDepthClamp);
            else
                g.Disable(gl::kDepthClamp);
            g.Uniform1i(program.locAlphaWeighted, weighted ? 1 : 0);
            // Renderer::setSharpPixels: set below, for a texture drawn as it is (not a frame, a level, a larger copy).
            g.Uniform1i(program.locSharpPixels, 0);
            g.Uniform1i(program.locShaderBlend, shaderBlend ? 1 : 0);
            g.Uniform1i(program.locTruncatedAdd, subtractiveOverOne ? 2 : truncatedAdd ? 1 : 0);
            g.Uniform1i(program.locTruncatedAlpha, truncatedAlpha ? 1 : 0);
            // A blend that takes neither Cd nor Ad (Cs x FIX, a glow's reductions) reads no target: no copy of it.
            const bool readsTarget = shaderBlend && (m.blendA == 1u || m.blendB == 1u || m.blendC == 1u || m.blendD == 1u);
            if (shaderBlend)
            {
                g.Disable(gl::kBlend);
                // The copy the shader reads (texelFetch at the fragment's own pixel): triangle batches take it part by
                // part, each part's rectangle only (drawShaderBlendParts); lines and single triangles the whole target.
                // A whole-target copy for each blended batch, the multisampled frame resolved first, was most of a
                // frame's GPU time at high render scales with anti-aliasing (12 a frame in a battle: 15 GB moved).
                const bool byParts = !m.lines && batch.count > 3u;
                if (readsTarget && !byParts)
                {
                    if (drawingTarget) g.BindFramebuffer(gl::kFramebuffer, gpu.auxiliary[drawingTarget].fbo);
                    else gpu.resolve(false);
                }
                g.ActiveTexture(gl::kTexture0 + 3);
                if (!gpu.blendDestination) g.GenTextures(1, &gpu.blendDestination);
                g.BindTexture(gl::kTexture2D, gpu.blendDestination);
                // As large as the largest target so far (read by pixel, from the same corner). Made again at each change of
                // size it was a whole frame's texture a frame: a glow's 256 x 256 reductions, then its layers on the frame.
                if (readsTarget && (gpu.blendDestinationWidth < drawWidth || gpu.blendDestinationHeight < drawHeight))
                {
                    gpu.blendDestinationWidth = std::max(gpu.blendDestinationWidth, drawWidth);
                    gpu.blendDestinationHeight = std::max(gpu.blendDestinationHeight, drawHeight);
                    g.TexImage2D(gl::kTexture2D, 0, gl::kRgba8, gpu.blendDestinationWidth, gpu.blendDestinationHeight, 0,
                                 gl::kRgba, gl::kUnsignedByte, nullptr);
                }
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, gl::kNearest);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, gl::kNearest);
                if (readsTarget && !byParts)
                {
                    g.CopyTexSubImage2D(gl::kTexture2D, 0, 0, 0, 0, 0, drawWidth, drawHeight);
                    g.BindFramebuffer(gl::kFramebuffer, drawingTarget ? gpu.auxiliary[drawingTarget].fbo : gpu.drawFbo());
                }
                g.Uniform1i(program.locBlendDestination, 3);
                g.ActiveTexture(gl::kTexture0);
                const float form[4] = {float(m.blendA), float(m.blendB), float(m.blendC), float(m.blendD)};
                g.Uniform4fv(program.locBlendForm, 1, form);
                g.Uniform1f(program.locBlendFix, float(m.blendFix));
            }
            else if (additiveOverOne)
            {
                g.Enable(gl::kBlend);
                g.BlendFuncSeparate(gl::kOne, gl::kOne, gl::kOne, gl::kZero);   // the alpha written as a GS blend writes it: As
                g.BlendEquation(gl::kFuncAdd);
            }
            else if (subtractiveOverOne)
            {
                g.Enable(gl::kBlend);
                g.BlendFuncSeparate(gl::kOne, gl::kOne, gl::kOne, gl::kZero);   // as applyGsBlend's form 6 (D - Cs x C)
                g.BlendEquation(gl::kFuncReverseSubtract);
            }
            else if (truncatedAlpha)
            {
                g.Enable(gl::kBlend);
                g.BlendFuncSeparate(gl::kOne, gl::kOneMinusSrcAlpha, gl::kOne, m.gsBlend ? gl::kZero : gl::kOneMinusSrcAlpha);
                g.BlendEquation(gl::kFuncAdd);
            }
            else if (m.gsBlend)
                applyGsBlend(g, m);
            else if (m.blend == Material::Blend::Opaque || alphaOnly)
                g.Disable(gl::kBlend);
            else
            {
                g.Enable(gl::kBlend);
                if (truncatedAdd)
                    g.BlendFuncSeparate(gl::kOne, gl::kOne, gl::kOne, gl::kOneMinusSrcAlpha);
                else
                    g.BlendFuncSeparate(m.blend==Material::Blend::DestinationBySource ? gl::kOne :
                                        m.blend==Material::Blend::AdditiveByDestination ? gl::kDstAlpha : gl::kSrcAlpha,
                                        m.blend==Material::Blend::DestinationBySource ? gl::kSrcAlpha :
                                        m.blend == Material::Blend::Alpha ? gl::kOneMinusSrcAlpha : gl::kOne, gl::kOne,
                                        gl::kOneMinusSrcAlpha);
                g.BlendEquation(gl::kFuncAdd);
            }
            g.DepthMask(m.depthWrite ? gl::kTrue : gl::kFalse);
            // The GS's depth test is GEQUAL (larger nearer): here LEQUAL on 1 - z, so what lies at the far end (a sky at
            // Z 0, a clear) passes against the cleared depth. OpenGL disables
            // writes as well when the test is disabled, so an independent
            // depthWrite request needs an enabled, unconditional test.
            if (m.depthTest || m.depthWrite)
            {
                g.Enable(gl::kDepthTest);
                g.DepthFunc(m.depthTest ? (m.depthGreater ? gl::kLess : gl::kLequal) : gl::kAlways);
            }
            else
                g.Disable(gl::kDepthTest);
            if (m.depthOffsetSlope != 0.0f || m.depthOffsetUnits != 0.0f)
            {
                // Toward the camera: the depth here is 1 - z (nearer is smaller), so the offset is negative.
                g.Enable(gl::kPolygonOffsetFill);
                g.PolygonOffset(-m.depthOffsetSlope, -m.depthOffsetUnits);
            }
            else
                g.Disable(gl::kPolygonOffsetFill);
            if (m.stencilClear)
            {
                g.ClearStencil(kStencilEmpty);
                g.Clear(gl::kStencilBufferBit);
            }
            if (m.stencilOp != Material::StencilOp::None)
            {
                g.Enable(gl::kStencilTest);
                if (m.stencilOp == Material::StencilOp::FirstOnly)
                {
                    g.StencilFunc(gl::kEqual, kStencilEmpty, 0xFFu);
                    g.StencilOp(gl::kKeep, gl::kKeep, gl::kIncrWrap);
                }
                else
                {
                g.StencilFunc(gl::kAlways, kStencilEmpty, 0xFFu);
                const gl::GLenum count = m.stencilOp == Material::StencilOp::IncrementWrap   ? gl::kIncrWrap
                                         : m.stencilOp == Material::StencilOp::DecrementWrap ? gl::kDecrWrap
                                                                                             : gl::kReplace;
                if (m.stencilDepthFail)
                    g.StencilOp(gl::kKeep, count, gl::kKeep);
                else
                    g.StencilOp(gl::kKeep, gl::kKeep, count);
                }
            }
            else if (m.stencilNotZero || m.stencilPositive)
            {
                // Above 0: the empty value is below the stored one (counts 1 to 127; -1 wraps to 0x7F).
                g.Enable(gl::kStencilTest);
                g.StencilFunc(m.stencilPositive ? gl::kLess : gl::kNotEqual, kStencilEmpty, 0xFFu);
                g.StencilOp(gl::kKeep, gl::kKeep, gl::kKeep);
            }
            else
                g.Disable(gl::kStencilTest);
            g.Uniform4fv(program.locM, 4, matrix);
            g.Uniform1i(program.locUseQ, m.useQ ? 1 : 0);
            g.Uniform1i(program.locAlphaFunc, static_cast<int>(m.alphaFunc));
            const std::shared_ptr<const Texture> &texture = batch.texture;
            const int textured = m.textured && texture ? 1 : 0, alphaTest = m.alphaTest ? 1 : 0;
            const int opaque = !m.gsBlend && m.blend == Material::Blend::Opaque && !m.frameAlpha ? 1 : 0, fog = m.fog ? 1 : 0;
            const float fogColour[3] = {static_cast<float>(m.fogColour & 0xffu) / 255.0f, static_cast<float>((m.fogColour >> 8) & 0xffu) / 255.0f,
                                        static_cast<float>((m.fogColour >> 16) & 0xffu) / 255.0f};
            g.Uniform1i(program.locOpaque, opaque);
            g.Uniform1i(program.locDirectColour, m.directColour ? 1 : 0);
            g.Uniform1i(program.locFog, fog);
            g.Uniform4fv(program.locUvBounds, 1, m.uvBounds);
            g.Uniform1i(program.locBoundsFootprint, bounded ? 1 : 0);
            g.Uniform1i(program.locTextureFunction, static_cast<int>(m.textureFunction));
            g.Uniform1i(program.locTextureAlpha, m.textureAlpha ? 1 : 0);
            g.Uniform1i(program.locLodMode, 0);
            g.Uniform3fv(program.locFogColour, 1, fogColour);
            g.Uniform1i(program.locGsArithmetic, gsArithmetic ? 1 : 0);
            g.Uniform1i(program.locLevels, m.levels.enabled);
            g.Uniform3fv(program.locLevelGain, 1, m.levels.gain);
            g.Uniform3fv(program.locLevelHigh, 1, m.levels.high);
            g.Uniform3fv(program.locLevelLow, 1, m.levels.low);
            g.Uniform1i(program.locAlphaTest, alphaTest);
            g.Uniform1f(program.locAlphaRef, m.alphaRef / 128.0f);
            const auto *processing=m.imageProcessing.get();
            g.Uniform1i(program.locImageRadius,processing?processing->radius:0);
            g.Uniform1i(program.locImageDepth,processing && processing->depthLookup);
            g.Uniform1i(program.locImageDepthColours,processing && processing->depthLookup && processing->depthColours);
            g.Uniform1i(program.locImageAlpha,processing && processing->alphaSource);
            g.Uniform1i(program.locImagePalette,processing && processing->paletteSource);
            g.Uniform1i(program.locImageChain,processing?processing->chainTaps:0);
            if(processing && processing->chainTaps){
                float taps[64]={};
                for(unsigned i=0;i<processing->chainTaps;++i){taps[2*i]=processing->chainOffset[i];taps[2*i+1]=processing->chainAlpha[i];}
                g.Uniform4fv(program.locImageChainTaps,16,taps);g.Uniform1f(program.locImageChainColour,processing->chainColour);
            }
            if(processing){
                float kernel[20]={};std::copy(processing->weights.begin(),processing->weights.end(),kernel);
                const float step[4]={processing->step[0],processing->step[1],0,0};
                const float dimensions[4]={float(drawWidth),float(drawHeight),processing->depthScale,processing->alphaScale};
                g.Uniform4fv(program.locImageKernel,5,kernel);g.Uniform4fv(program.locImageStep,1,step);
                g.Uniform4fv(program.locImageSize,1,dimensions);
                if(processing->depthLookup){
                    g.ActiveTexture(gl::kTexture0+1);
                    if(!gpu.imageDepth)g.GenTextures(1,&gpu.imageDepth);
                    g.BindTexture(gl::kTexture2D,gpu.imageDepth);
                    if(gpu.imageDepthWidth!=w || gpu.imageDepthHeight!=h){
                        g.TexImage2D(gl::kTexture2D,0,gl::kDepthComponent24,w,h,0,gl::kDepthComponent,gl::kUnsignedInt,nullptr);
                        gpu.imageDepthWidth=w;gpu.imageDepthHeight=h;
                        depthImageCurrent=false;
                    }
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMinFilter,gl::kNearest);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMagFilter,gl::kNearest);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureWrapS,gl::kClampToEdge);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureWrapT,gl::kClampToEdge);
                    if(!depthImageCurrent){
                        gpu.resolve();
                        gpu.times.stamp(Gpu::GpuTimes::Copy);
                        g.CopyTexSubImage2D(gl::kTexture2D,0,0,0,0,0,w,h);
                        gpu.times.stamp(Gpu::GpuTimes::Draw);
                        g.BindFramebuffer(gl::kFramebuffer,drawingTarget?gpu.auxiliary[drawingTarget].fbo:gpu.drawFbo());
                        depthImageCurrent=true;
                    }
                    g.Uniform1i(program.locImageDepthTex,1);
                    g.Uniform4fv(program.locImageWeights,64,processing->depthWeights.data());
                }
                if(processing->alphaSource){
                    const auto &alpha=gpu.auxiliary[processing->alphaSource];
                    if(!alpha.colour || !touched[processing->alphaSource])throw std::runtime_error("native alpha image has no producer this frame");
                    g.ActiveTexture(gl::kTexture0+2);g.BindTexture(gl::kTexture2D,alpha.colour);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMinFilter,gl::kLinear);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMagFilter,gl::kLinear);
                    g.Uniform1i(program.locImageAlphaTex,2);
                }
                if(processing->paletteSource){
                    // The luminance source on unit 5 (3 is the shader blend's destination, 4 TEST.DATE's), read per pixel.
                    const auto &source=gpu.auxiliary[processing->paletteSource];
                    if(!source.colour || !touched[processing->paletteSource])throw std::runtime_error("native palette image has no producer this frame");
                    g.ActiveTexture(gl::kTexture0+5);g.BindTexture(gl::kTexture2D,source.colour);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMinFilter,gl::kNearest);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMagFilter,gl::kNearest);
                    g.Uniform1i(program.locImagePaletteTex,5);
                    g.Uniform3fv(program.locImagePaletteWeights,1,processing->paletteWeights.data());
                }
                g.ActiveTexture(gl::kTexture0);
            }
            // TEST.DATE: the target so far on unit 4 (3 is the shader blend's destination), its alpha tested per fragment.
            g.Uniform1i(program.locDate, static_cast<int>(m.destinationAlpha));
            if (m.destinationAlpha != Material::DestinationAlpha::Off)
            {
                const int sw = drawingTarget ? drawWidth : w, sh = drawingTarget ? drawHeight : h;
                g.ActiveTexture(gl::kTexture0 + 4);
                if (!gpu.dateCopy || gpu.dateWidth != sw || gpu.dateHeight != sh)
                {
                    if (gpu.dateCopy)
                        g.DeleteTextures(1, &gpu.dateCopy);
                    gpu.dateCopy = gpu.makeTexture(nullptr, sw, sh, gl::kClampToEdge);
                    gpu.dateWidth = sw;
                    gpu.dateHeight = sh;
                }
                g.BindTexture(gl::kTexture2D, gpu.dateCopy);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, gl::kNearest);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, gl::kNearest);
                // The test reads the copy at the fragment's own pixel: the batch's rectangle is enough. A whole-target
                // copy for each batch (the multisampled frame resolved first) cost 11 ms a frame in the towns at render
                // scale 3 with 8x anti-aliasing (45 shadow batches).
                int dx0 = 0, dy0 = 0, dx1 = sw, dy1 = sh;
                batchRect(batch, matrix, sw, sh, dx0, dy0, dx1, dy1);
                if (!drawingTarget && gpu.msSamples)
                    gpu.resolveColour(dx0, dy0, std::max(0, dx1 - dx0), std::max(0, dy1 - dy0));
                gpu.times.stamp(Gpu::GpuTimes::Copy);
                if (dx1 > dx0 && dy1 > dy0)
                    g.CopyTexSubImage2D(gl::kTexture2D, 0, dx0, dy0, dx0, dy0, dx1 - dx0, dy1 - dy0);
                gpu.times.stamp(Gpu::GpuTimes::Draw);
                if (!drawingTarget && gpu.msSamples)
                    g.BindFramebuffer(gl::kFramebuffer, gpu.msFbo);
                g.Uniform1i(program.locDateTex, 4);
                g.ActiveTexture(gl::kTexture0);
            }
            if (m.fromFrame) {
                gl::GLuint source=0;
                if (m.source==Material::kPreviousFrame) source=gpu.previousColour;
                else if (m.source && m.source!=drawingTarget) {
                    auto &t=gpu.auxiliary[m.source];
                    const bool shared=(m_sharedDepth.load() & (1u << m.source)) != 0;
                    const uint32_t size=m_targetSize[m.source].load();
                    const int sw=touched[m.source] ? t.width : size && !shared ? int(size >> 16) : w;
                    const int sh=touched[m.source] ? t.height : size && !shared ? int(size & 0xffff) : h;
                    const bool fresh=!t.colour || t.width!=sw || t.height!=sh;
                    if (!gpu.auxiliaryTarget(m.source,sw,sh,shared))
                        throw std::runtime_error("native source framebuffer incomplete");
                    if (fresh) {
                        // A source may first be sampled by a clipped or alpha-only draw. Initialize its
                        // whole image independently of that draw's write masks, without clearing shared depth.
                        g.Disable(gl::kScissorTest);
                        g.ColorMask(gl::kTrue,gl::kTrue,gl::kTrue,gl::kTrue);
                        g.DepthMask(gl::kTrue);
                        g.ClearColor(0,0,0,0); g.Clear(gl::kColorBufferBit | (shared ? 0 : gl::kDepthBufferBit));
                        g.ColorMask(alphaOnly ? gl::kFalse : gl::kTrue,alphaOnly ? gl::kFalse : gl::kTrue,
                                    alphaOnly ? gl::kFalse : gl::kTrue,gl::kTrue);
                        g.DepthMask(m.depthWrite ? gl::kTrue : gl::kFalse);
                        if (scissored) g.Enable(gl::kScissorTest);
                    }
                    source=t.colour;
                } else {
                    const int sw=m.source ? drawWidth : w, sh=m.source ? drawHeight : h;
                    if (m.source)
                        g.BindFramebuffer(gl::kFramebuffer,gpu.auxiliary[m.source].fbo);
                    else
                        gpu.resolve(false);
                    gl::GLuint &copy=m.source ? gpu.sourceCopy : gpu.targetCopy;
                    int &copyWidth=m.source ? gpu.sourceCopyWidth : gpu.copyWidth, &copyHeight=m.source ? gpu.sourceCopyHeight : gpu.copyHeight;
                    if (!copy || copyWidth!=sw || copyHeight!=sh) {
                        if (copy) g.DeleteTextures(1,&copy);
                        copy=gpu.makeTexture(nullptr,sw,sh,gl::kClampToEdge);
                        copyWidth=sw; copyHeight=sh;
                    }
                    source=copy;
                    g.BindTexture(gl::kTexture2D,source);
                    gpu.times.stamp(Gpu::GpuTimes::Copy);
                    g.CopyTexSubImage2D(gl::kTexture2D,0,0,0,0,0,sw,sh);
                    gpu.times.stamp(Gpu::GpuTimes::Draw);
                }
                g.BindFramebuffer(gl::kFramebuffer,drawingTarget ? gpu.auxiliary[drawingTarget].fbo : gpu.drawFbo());
                g.BindTexture(gl::kTexture2D,source);
                g.TexParameteri(gl::kTexture2D,gl::kTextureMinFilter,m.nearest ? gl::kNearest : gl::kLinear);
                g.TexParameteri(gl::kTexture2D,gl::kTextureMagFilter,m.nearest ? gl::kNearest : gl::kLinear);
                if(m.source==0 && !m.nearest) {
                    gpu.times.stamp(Gpu::GpuTimes::Copy, gpu.times.level >= 2 ? "(mipmaps of the frame copy)" : "");
                    g.GenerateMipmap(gl::kTexture2D);
                    gpu.times.stamp(Gpu::GpuTimes::Draw);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMinFilter,gl::kLinearMipmapLinear);
                    g.TexParameterf(gl::kTexture2D,gl::kTextureLodBias,m.frameAverage ? 0.0f : float(m.fromFrame));
                } else g.TexParameterf(gl::kTexture2D,gl::kTextureLodBias,0);
                const float uv[4]={1,0,-1,1};
                g.Uniform4fv(program.locUvMap,1,uv);
                g.Uniform1i(program.locTextured,1);
                g.Uniform1i(program.locTarget,m.source && m.source!=Material::kPreviousFrame ? 2 : 1);
            }
            else if (m.sampleTarget && sampleTargetEnabled())
            {
                // The frame drawn so far, as the texture: u, v in its GS pixels from the screen's top left.
                if (gpu.targetCopy == 0 || gpu.copyWidth != w || gpu.copyHeight != h)
                {
                    if (gpu.targetCopy != 0)
                        g.DeleteTextures(1, &gpu.targetCopy);
                    gpu.targetCopy = gpu.makeTexture(nullptr, w, h, gl::kClampToEdge);
                    gpu.copyWidth = w;
                    gpu.copyHeight = h;
                }
                g.BindTexture(gl::kTexture2D, gpu.targetCopy);
                // Both filters by the material (point sampled with nearest: the GS's TEX1 MMAG / MMIN 0). The copy is
                // shared with fromFrame draws, which set their own: left as they were, a frame-sized draw (a copy
                // magnified, sampled by the magnification filter) took the filter of whichever draw came before it.
                const auto filter = static_cast<gl::GLint>(m.nearest ? gl::kNearest : gl::kLinear);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, filter);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, filter);
                g.TexParameterf(gl::kTexture2D,gl::kTextureLodBias,0);
                if (!drawingTarget && gpu.msSamples)
                    gpu.resolve(false);
                gpu.times.stamp(Gpu::GpuTimes::Copy);
                g.CopyTexSubImage2D(gl::kTexture2D, 0, 0, 0, 0, 0, w, h);
                gpu.times.stamp(Gpu::GpuTimes::Draw);
                if (!drawingTarget && gpu.msSamples)
                    g.BindFramebuffer(gl::kFramebuffer, gpu.msFbo);
                const float toTarget[4] = {1.0f / screen.width, 0.0f, -1.0f / screen.height, 1.0f};
                g.Uniform4fv(program.locUvMap, 1, toTarget);
                g.Uniform1i(program.locTextured, 1);
                g.Uniform1i(program.locTarget, 1);
            }
            else
            {
                g.Uniform4fv(program.locUvMap, 1, uvAsGiven);
                g.Uniform1i(program.locTextured, textured);
                g.Uniform1i(program.locTarget, 0);
                if (textured)
                {
                    const TextureUpscale upscale = texture->asset && !pixels ? textureUpscale() : TextureUpscale{};
                    uint64_t key = m.tex0 ^ (m.texa * 0x9e3779b97f4a7c15ull) ^ (m.region * 0xc2b2ae3d27d4eb4full);
                    if (upscale.on())
                        key ^= (m.clampU ? 0u : 0x5bd1e995ull << 32) ^ (m.clampV ? 0u : 0x27d4eb2full << 32);
                    const gl::GLuint id = gpu.texture(key, texture, upscale, !m.clampU, !m.clampV);
                    g.BindTexture(gl::kTexture2D, id);
                    gpu.sampleLevels(key, m, program, pixels);
                    g.TexParameteri(gl::kTexture2D,gl::kTextureMagFilter,m.nearest || pixels ? gl::kNearest : gl::kLinear);
                    // Sharp pixels: a point-sampled texture without levels or a larger copy (those sample levels), its
                    // texels read at their centres by the shader; weighted by alpha where the draw blends by it (a
                    // transparent texel's colour, often black, would darken the edges it blends into).
                    if (sharp && m.mipmap.levels == 0u && !m.imageProcessing &&
                        !m.depthFromTexture && gpu.textures[key].shift == 0 &&
                        !(m.smoothFar && Renderer::instance().textureSmoothing() > 0))
                        g.Uniform1i(program.locSharpPixels, m.textureAlpha && blendsByAlpha ? 2 : 1);
                    g.TexParameteri(gl::kTexture2D, gl::kTextureWrapS, static_cast<gl::GLint>(m.clampU ? gl::kClampToEdge : gl::kRepeat));
                    g.TexParameteri(gl::kTexture2D, gl::kTextureWrapT, static_cast<gl::GLint>(m.clampV ? gl::kClampToEdge : gl::kRepeat));
                }
            }
            if (clip.x1 > clip.x0)
            {
                g.Enable(gl::kScissorTest);
                g.Scissor(clip.x0, clip.y0, clip.x1 - clip.x0, clip.y1 - clip.y0);
                scissored = true;
            }
            else if (scissored)
            {
                g.Disable(gl::kScissorTest);
                scissored = false;
            }
            if (m.depthFromTexture && textured)
            {
                // The texture's Z as the depth (point sampled: a Z is never filtered), through its own program.
                g.TexParameteri(gl::kTexture2D, gl::kTextureMinFilter, gl::kNearest);
                g.TexParameteri(gl::kTexture2D, gl::kTextureMagFilter, gl::kNearest);
                g.UseProgram(gpu.depthImageShader);
                g.Uniform4fv(gpu.depthImage.m, 4, matrix);
                g.Uniform4fv(gpu.depthImage.screen, 1, screenRect);
                g.Uniform1f(gpu.depthImage.depthMax, screen.depthMax);
                g.Uniform4fv(gpu.depthImage.uvMap, 1, uvAsGiven);
                g.Uniform1i(gpu.depthImage.useQ, 0);
                g.Uniform1i(gpu.depthImage.tex, 0);
                g.DrawArrays(gl::kTriangles, static_cast<gl::GLint>(batch.first), static_cast<gl::GLsizei>(batch.count));
                g.UseProgram(program.shader);
                continue;
            }
            if (readsTarget && !m.lines && batch.count > 3u)
            {
                // The GS blends each primitive over the ones before it; the shader reads the copy taken before the
                // batch. Overlapping triangles go in separate parts, the copy taken again (their rectangle) between.
                gpu.times.stamp(Gpu::GpuTimes::Blend);
                drawShaderBlendParts(batch, matrix);
                gpu.times.stamp(Gpu::GpuTimes::Draw);
                continue;
            }
            g.DrawArrays(m.lines ? gl::kLines : gl::kTriangles, static_cast<gl::GLint>(batch.first), static_cast<gl::GLsizei>(batch.count));
        }
        if (gpu.times.level >= 2)
            gpu.times.stamp(Gpu::GpuTimes::Draw, "(after the batches)");
        g.Disable(gl::kStencilTest);
        g.ColorMask(gl::kTrue,gl::kTrue,gl::kTrue,gl::kTrue);
        gpu.resolve(); // the frame as it is shown: the depth tiles and the present read it
        gpu.times.stamp(Gpu::GpuTimes::End);
        g.Viewport(0,0,w,h);
        g.Disable(gl::kScissorTest);
        g.BindVertexArray(0);
        bool blockingDepth;
        {
            std::lock_guard<std::mutex> lock(m_depthMutex);
            blockingDepth = m_depthBlocking;
        }
        if (blockingDepth || secondsNow() - m_depthWantedAt.load(std::memory_order_relaxed) < 1.0)
            readDepthTiles(w, h, screen, m_shown ? m_shown->serial : 0);
        g.DepthMask(gl::kTrue);
        g.Disable(gl::kDepthTest);
        g.Disable(gl::kDepthClamp);
        g.BindFramebuffer(gl::kFramebuffer, gpu.presentTo);
        g.Viewport(viewport[0], viewport[1], viewport[2], viewport[3]);

        // Under the frame, as the display merges it: the picture the game shows through circuit 2 (a menu's movie frame,
        // where the frame's alpha is 0), then a movie's backdrop. Without either the frame is shown alone, its alpha
        // ignored (PMODE with circuit 1 only: what a draw leaves in the alpha, a sky's 0, never shows).
        bool under = backdrop != nullptr;
        {
            const DisplayPicture picture = displayPicture();
            if (picture.rgba && picture.width != 0u && picture.height != 0u)
            {
                under = true;
                if (gpu.displayPictureVersion != picture.version || gpu.displayPicture == 0u)
                {
                    if (gpu.displayPicture != 0u)
                        g.DeleteTextures(1, &gpu.displayPicture);
                    std::vector<uint32_t> rgba(*picture.rgba);
                    for (uint32_t &c : rgba)
                        c = (c & 0xffffffu) | 0xff000000u;
                    gpu.displayPicture = gpu.makeTexture(rgba.data(), static_cast<int>(picture.width), static_cast<int>(picture.height), gl::kRepeat);
                    gpu.displayPictureVersion = picture.version;
                }
                gpu.rectangle(gpu.displayPicture, FlatBlend::Alpha, x, y, width, height, 0.0f, 0.0f, 1.0f, 1.0f, viewport[2], viewport[3]);
            }
        }
        if (backdrop)
            drawOverlay(*backdrop, x, y, width, height);
        // The target's rows are bottom-up: its top (v = 1) at the rectangle's top. Over a render scale of 1, each window
        // pixel the average of the target's pixels under it (ceil(scale) x ceil(scale) bilinear taps across it: at a whole
        // scale, the scale x scale texels exactly); bilinear alone reads 2 x 2 (at 3, the middle texel of each 3 x 3: the
        // picture of scale 1).
        if (scale > 1.0f && width > 0.0f && height > 0.0f)
        {
            gpu.flatBox = std::min(8, static_cast<int>(std::ceil(scale - 1e-3f)));
            gpu.flatFoot[0] = 1.0f / width;
            gpu.flatFoot[1] = 1.0f / height;
        }
        gpu.rectangle(gpu.colour, under || !m_presentsAlone ? FlatBlend::Premultiplied : FlatBlend::Replace, x, y, width, height, 0.0f, 1.0f,
                      1.0f, 0.0f, viewport[2], viewport[3]);
        gpu.flatBox = 0;
        beforeOverlay();
        // Over it, the port's 2D.
        if (overlay)
            drawOverlay(*overlay, x, y, width, height);
        g.UseProgram(0);
        g.Enable(gl::kBlend);
        g.BlendFunc(gl::kSrcAlpha, gl::kOneMinusSrcAlpha);
        // A picture the game reads back (readPicture): this present's, before the window draws anything over it.
        if (m_pictureWanted.load(std::memory_order_acquire))
            readPictureNow(x, y, width, height, m_shown ? m_shown->screen : (overlay ? overlay->screen : Screen{}), gpu.presentTo);
        // An auxiliary image the game reads back (readImage): once the frame shown is the one asked for or later.
        if (m_imageWanted.load(std::memory_order_acquire) && m_shown)
        {
            uint64_t after;
            {
                std::lock_guard<std::mutex> lock(m_imageMutex);
                after = m_image.after;
            }
            if (m_shown->serial >= after)
                readImageNow();
        }
        m_presentedAt.store(secondsNow(), std::memory_order_relaxed);
        return true;
    }

    // The depth tiles depthAt asked for in the last half second: read from the target (bound) into one of a ring of
    // pixel-pack buffers and fenced; the newest read whose fence has passed is taken at a later present (the next one
    // or the one after, as the GPU goes). Nothing here waits for the GPU: with every buffer still in flight, this
    // present reads nothing and depthAt keeps the tiles it has. The tiles are read by runs along their rows (one
    // ReadPixels a run, neighbours a gap of up to two tiles apart joined): a night arena's headlights want hundreds of
    // tiles a present, and a ReadPixels each (up to 1,400 a present) held the window thread for most of the frame.
    void Renderer::readDepthTiles(int w, int h, const Screen &screen, uint64_t frame)
    {
        const gl::Api &g = gl::api();
        Gpu &gpu = *m_gpu;
        std::vector<uint64_t> tiles;
        bool blocking;
        {
            std::lock_guard<std::mutex> lock(m_depthMutex);
            blocking = m_depthBlocking;
            if (w != m_depthWidth || h != m_depthHeight)
            {
                m_depthTiles.clear();
                if (!blocking) // blocking: the tiles were asked for at this size's points (the port presents to read them)
                    m_depthTilesWanted.clear();
            }
            m_depthWidth = w;
            m_depthHeight = h;
            m_depthScreen = screen;
            const double now = secondsNow();
            for (auto it = m_depthTilesWanted.begin(); it != m_depthTilesWanted.end();)
                if (!blocking && now - it->second > 0.5)
                    it = m_depthTilesWanted.erase(it);
                else
                    tiles.push_back((it++)->first);
            if (blocking)
                m_depthTilesWanted.clear();
        }
        if (blocking)
        {
            // Read now, into memory: this frame's tiles replace whatever was read before (the frame, not the time,
            // decides what depthAt answers).
            std::unordered_map<uint64_t, std::vector<float>> depth;
            std::vector<uint32_t> pixels(static_cast<size_t>(kDepthTile) * kDepthTile);
            g.BindBuffer(gl::kPixelPackBuffer, 0);
            g.PixelStorei(gl::kPackAlignment, 4);
            for (const uint64_t key : tiles)
            {
                const int ty = static_cast<int>(key >> 32), tx = static_cast<int>(key & 0xffffffffu);
                const int x0 = tx * kDepthTile, top = ty * kDepthTile;
                const int cw = std::min(kDepthTile, w - x0), ch = std::min(kDepthTile, h - top);
                if (cw <= 0 || ch <= 0)
                    continue;
                g.ReadPixels(x0, h - (top + ch), cw, ch, gl::kDepthStencil, gl::kUnsignedInt248, pixels.data());
                std::vector<float> &tile = depth[key];
                tile.assign(static_cast<size_t>(kDepthTile) * kDepthTile, 1.0f); // past the edge: far
                for (int row = 0; row < ch; ++row) // read bottom-up, kept top-down
                    for (int x = 0; x < cw; ++x)
                        tile[static_cast<size_t>(ch - 1 - row) * kDepthTile + x] =
                            static_cast<float>(pixels[static_cast<size_t>(row) * cw + x] >> 8) / 16777215.0f;
            }
            std::lock_guard<std::mutex> lock(m_depthMutex);
            m_depthTiles.swap(depth);
            m_depthFrame = frame;
            return;
        }
        // The reads completed by now: the newest is taken, the older ones dropped.
        int done = -1;
        for (int i = 0; i < Gpu::kDepthReads; ++i)
        {
            Gpu::DepthRead &r = gpu.depthReads[i];
            if (!r.fence)
                continue;
            const gl::GLenum state = g.ClientWaitSync(r.fence, 0, 0);
            if (state != gl::kAlreadySignaled && state != gl::kConditionSatisfied)
                continue;
            g.DeleteSync(r.fence);
            r.fence = nullptr;
            if (r.width != w || r.height != h || r.runs.empty() || (done >= 0 && gpu.depthReads[done].serial > r.serial))
            {
                r.runs.clear();
                continue;
            }
            if (done >= 0)
                gpu.depthReads[done].runs.clear();
            done = i;
        }
        if (done >= 0)
        {
            Gpu::DepthRead &r = gpu.depthReads[done];
            std::unordered_map<uint64_t, std::vector<float>> depth;
            g.BindBuffer(gl::kPixelPackBuffer, r.pbo);
            const auto *mapped = static_cast<const uint32_t *>(
                g.MapBufferRange(gl::kPixelPackBuffer, 0, static_cast<gl::GLsizeiptr>(r.used), gl::kMapReadBit));
            if (mapped)
            {
                for (const Gpu::DepthRun &run : r.runs)
                {
                    const uint32_t *src = mapped + run.offset / sizeof(uint32_t);
                    for (int tx = run.tx0; tx <= run.tx1; ++tx)
                    {
                        const int x0 = (tx - run.tx0) * kDepthTile;
                        const int cw = std::min(kDepthTile, run.width - x0);
                        if (cw <= 0)
                            break;
                        std::vector<float> &tile = depth[static_cast<uint64_t>(run.ty) << 32 | static_cast<uint32_t>(tx)];
                        tile.assign(static_cast<size_t>(kDepthTile) * kDepthTile, 1.0f); // past the edge: far
                        for (int row = 0; row < run.height; ++row) // read bottom-up, kept top-down
                        {
                            // Depth in the top 24 bits (stencil below), as the window's [0, 1]: d / (2^24 - 1).
                            const uint32_t *in = src + static_cast<size_t>(row) * run.width + x0;
                            float *out = &tile[static_cast<size_t>(run.height - 1 - row) * kDepthTile];
                            for (int x = 0; x < cw; ++x)
                                out[x] = static_cast<float>(in[x] >> 8) / 16777215.0f;
                        }
                    }
                }
                g.UnmapBuffer(gl::kPixelPackBuffer);
            }
            g.BindBuffer(gl::kPixelPackBuffer, 0);
            r.runs.clear();
            std::lock_guard<std::mutex> lock(m_depthMutex);
            m_depthTiles.swap(depth);
            m_depthFrame = r.frame;
        }
        if (tiles.empty())
            return;
        // A free slot; none: every read still in flight, nothing read at this present.
        int slot = -1;
        for (int k = 0; k < Gpu::kDepthReads && slot < 0; ++k)
        {
            const int i = (gpu.depthNext + k) % Gpu::kDepthReads;
            if (!gpu.depthReads[i].fence)
                slot = i;
        }
        if (slot < 0)
            return;
        gpu.depthNext = (slot + 1) % Gpu::kDepthReads;
        Gpu::DepthRead &r = gpu.depthReads[slot];
        r.runs.clear();
        // Runs along each tile row (keys sort by row, then column).
        std::sort(tiles.begin(), tiles.end());
        size_t bytes = 0;
        for (size_t i = 0; i < tiles.size();)
        {
            const int ty = static_cast<int>(tiles[i] >> 32), tx0 = static_cast<int>(tiles[i] & 0xffffffffu);
            int tx1 = tx0;
            size_t j = i + 1;
            while (j < tiles.size() && static_cast<int>(tiles[j] >> 32) == ty && static_cast<int>(tiles[j] & 0xffffffffu) - tx1 <= 3)
                tx1 = static_cast<int>(tiles[j++] & 0xffffffffu);
            i = j;
            const int x0 = tx0 * kDepthTile, top = ty * kDepthTile;
            const int cw = std::min((tx1 + 1) * kDepthTile, w) - x0, ch = std::min(kDepthTile, h - top);
            if (cw <= 0 || ch <= 0)
                continue;
            r.runs.push_back(Gpu::DepthRun{ty, tx0, tx1, cw, ch, bytes});
            bytes += static_cast<size_t>(cw) * ch * sizeof(uint32_t);
        }
        if (r.runs.empty())
            return;
        if (r.pbo == 0)
            g.GenBuffers(1, &r.pbo);
        g.BindBuffer(gl::kPixelPackBuffer, r.pbo);
        if (bytes > r.bytes)
        {
            r.bytes = std::max(bytes, r.bytes * 2u);
            g.BufferData(gl::kPixelPackBuffer, static_cast<gl::GLsizeiptr>(r.bytes), nullptr, gl::kStreamRead);
        }
        g.PixelStorei(gl::kPackAlignment, 4);
        for (const Gpu::DepthRun &run : r.runs)
            g.ReadPixels(run.tx0 * kDepthTile, h - (run.ty * kDepthTile + run.height), run.width, run.height, gl::kDepthStencil,
                         gl::kUnsignedInt248, reinterpret_cast<void *>(static_cast<uintptr_t>(run.offset)));
        g.BindBuffer(gl::kPixelPackBuffer, 0);
        r.used = bytes;
        r.width = w;
        r.height = h;
        r.serial = ++gpu.depthSerial;
        r.frame = frame;
        r.fence = g.FenceSync(gl::kSyncGpuCommandsComplete, 0);
    }
}
