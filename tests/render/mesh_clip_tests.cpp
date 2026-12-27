// SPDX-License-Identifier: MIT
#include "bozo/render/mesh_draw.h"

#include <cmath>
#include <cstdio>
#include <limits>
#include <random>
#include <vector>

using namespace bozo::render;

int main()
{
    int failures = 0;
    const auto check = [&](bool ok, const char *what)
    {
        if (!ok)
        {
            std::fprintf(stderr, "FAIL: %s\n", what);
            ++failures;
        }
    };
    constexpr float identity[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    Vertex tri[3] = {{0, 0, 0}, {0, 0.5f, 0}, {0, 0, 0.5f}};
    std::vector<Vertex> out(1);
    out[0].rgba = 123;
    check(!clipMeshTriangles(tri, 3, identity, identity, true, out) && out.size() == 1 && out[0].rgba == 123,
          "inside leaves output untouched");
    for (auto axis : {&Vertex::x, &Vertex::y, &Vertex::z})
        for (float side : {-1.0f, 1.0f})
        {
            Vertex points[3]{};
            for (Vertex &v : points)
                v.*axis = std::nextafter(side, 0.0f);
            check(!clipMeshTriangles(points, 3, identity, identity, true, out), "just inside a plane");
            for (Vertex &v : points)
                v.*axis = side;
            check(clipMeshTriangles(points, 3, identity, identity, true, out) && out.empty(), "on a plane");
        }

    constexpr float screenX[16] = {1, 0, 0, 1, 0, 1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1};
    std::mt19937 rng(34);
    const auto number = [&]() { return std::uniform_real_distribution<float>(-0.8f, 0.8f)(rng); };
    for (int i = 0; i < 1000; ++i)
    {
        const Vertex v{number(), number(), number()};
        const Vertex behind{-2, 0, 0};
        const Vertex points[] = {behind, behind, behind, v, v, v};
        float plane[16]{};
        const int axis = i % 3;
        plane[axis] = number();
        plane[4 + axis] = number();
        plane[8 + axis] = number();
        plane[12 + axis] = 1.25f;
        plane[15] = plane[axis] * v.x + plane[4 + axis] * v.y + plane[8 + axis] * v.z + plane[12 + axis];
        clipMeshTriangles(points, 6, screenX, plane, true, out);
        const bool clipped = out.empty();
        if (clipMeshTriangles(points + 3, 3, screenX, plane, true, out) != clipped)
        {
            check(false, "visibility check agrees with polygon clipping at transformed plane");
            break;
        }
    }

    float screen[16]{};
    screen[15] = 1.0e-3f;
    check(clipMeshTriangles(tri, 3, screen, identity, true, out) && out.empty(), "screen w threshold");
    screen[15] = std::nextafter(screen[15], 1.0f);
    check(!clipMeshTriangles(tri, 3, screen, identity, true, out), "above screen w threshold");

    float clip[16] = {1, 0, 0, 0, 0, 1, 0, -2, 0, 0, 1, 0, 0, 0, 0, 2};
    tri[1].y = 0.75f;
    check(clipMeshTriangles(tri, 3, identity, clip, true, out) && out.size() == 6, "clip w depends on y");
    clip[15] = std::numeric_limits<float>::quiet_NaN();
    check(clipMeshTriangles(tri, 3, identity, clip, true, out) && out.empty(), "unordered distances are outside");

    tri[1] = {2, 0.5f, 0, 1, 1, 0x80808080u, 0};
    check(!clipMeshTriangles(tri, 3, identity, nullptr, false, out), "screen plane alone");
    check(clipMeshTriangles(tri, 3, identity, identity, true, out) && out.size() == 6 &&
              out[1].x == 1 && out[1].y == 0.25f && out[1].u == 0.5f && out[1].v == 0.5f &&
              out[1].fog == 0.5f && out[1].rgba == 0x40404040u,
          "crossing edge interpolates attributes");
    return failures ? 1 : 0;
}
