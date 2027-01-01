// SPDX-License-Identifier: MIT
// Frames drawn between the game's (Renderer::matchFrames): which older object each object is, while the camera moves
// past alike ones, turns fast or cuts.
#include "bozo/render/renderer.h"
#include <cmath>
#include <cstdio>
#include <vector>
using namespace bozo::render;

namespace bozo::render
{
    struct FrameMatchTests
    {
        struct Object
        {
            uint64_t kind; // the model
            float x, z;    // in the world, on the ground
        };
        // What a camera at (0, 0) turned by degrees to the right sees: each object at its place in the camera's space.
        static Renderer::Frame frame(uint64_t serial, float degrees, const std::vector<Object> &objects)
        {
            Renderer::Frame f;
            f.screen = Screen{};
            f.serial = serial;
            const float a = degrees * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
            std::vector<uint32_t> count(1000);
            for (const Object &o : objects)
            {
                Renderer::Batch b;
                b.base = o.kind;
                b.key = o.kind * 1000u + 1u + count[o.kind]++;
                b.hasParts = true;
                const float object[16] = {c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, c * o.x - s * o.z, 0, s * o.x + c * o.z, 1};
                const float camera[16] = {500, 0, 0, 0, 0, 500, 0, 0, 2048, 2048, 1, 1, 0, 0, 0, 0};
                for (int i = 0; i < 4; ++i)
                    for (int k = 0; k < 4; ++k)
                    {
                        b.object[i * 4 + k] = object[i * 4 + k];
                        b.camera[i * 4 + k] = camera[i * 4 + k];
                        for (int j = 0; j < 4; ++j)
                            b.matrix[i * 4 + k] += camera[j * 4 + k] * object[i * 4 + j];
                    }
                f.batches.push_back(b);
            }
            return f;
        }
        // The same with the objects' parts in the world and the view in the camera's part, the camera at (eyeX, 0).
        static Renderer::Frame worldFrame(uint64_t serial, float degrees, const std::vector<Object> &objects, float eyeX = 0.0f)
        {
            Renderer::Frame f = frame(serial, degrees, objects);
            const float a = degrees * 3.14159265f / 180.0f, c = std::cos(a), s = std::sin(a);
            const float view[16] = {c, 0, s, 0, 0, 1, 0, 0, -s, 0, c, 0, -c * eyeX, 0, -s * eyeX, 1};
            for (size_t o = 0; o < objects.size(); ++o)
            {
                Renderer::Batch &b = f.batches[o];
                const float object[16] = {1, 0, 0, 0, 0, 1, 0, 0, 0, 0, 1, 0, objects[o].x, 0, objects[o].z, 1};
                float camera[16] = {}, matrix[16] = {};
                for (int i = 0; i < 4; ++i)
                    for (int k = 0; k < 4; ++k)
                        for (int j = 0; j < 4; ++j)
                            camera[i * 4 + k] += b.camera[j * 4 + k] * view[i * 4 + j];
                for (int i = 0; i < 4; ++i)
                    for (int k = 0; k < 4; ++k)
                        for (int j = 0; j < 4; ++j)
                            matrix[i * 4 + k] += camera[j * 4 + k] * object[i * 4 + j];
                for (int i = 0; i < 16; ++i)
                {
                    b.object[i] = object[i];
                    b.camera[i] = camera[i];
                    b.matrix[i] = matrix[i];
                }
            }
            return f;
        }
        static int32_t matched(size_t i)
        {
            const auto &m = Renderer::instance().m_match;
            return m.cut[i] || m.kind[i] == Renderer::kTeleport ? -1 : m.previous[i];
        }
        static void match(const Renderer::Frame &from, const Renderer::Frame &to) { Renderer::instance().matchFrames(from, to); }

        static int run()
        {
            int failures = 0;
            const auto expect = [&](const char *what, int32_t got, int32_t wanted)
            {
                if (got != wanted)
                    std::printf("%s: matched to %d, not %d\n", what, got, wanted), ++failures;
            };
            // Six models placed once (the camera's move is told from them), then posts of model 100.
            const std::vector<Object> scenery = {{1, -300, 900}, {2, 200, 700}, {3, 50, 1200}, {4, -100, 500}, {5, 400, 1500}, {6, -500, 1400}};
            const auto with = [&](std::vector<Object> posts)
            {
                std::vector<Object> all = scenery;
                all.insert(all.end(), posts.begin(), posts.end());
                return all;
            };
            const Object a{100, -200, 800}, b{100, 100, 1000}, c{100, 900, 1100};

            // A third post comes into view, listed first: the two others keep their own places, it has none.
            match(frame(1, 0, with({a, b})), frame(2, 2, with({c, a, b})));
            expect("a post come into view", matched(6), -1);
            expect("the first post beside it", matched(7), 6);
            expect("the second post beside it", matched(8), 7);

            // Known for scenery once it has stood a while.
            for (uint64_t f = 1; f <= 10; ++f)
                match(frame(f, 0, with({a, b})), frame(f + 1, 0, with({a, b})));

            // A post leaves as another comes: not the same one. The posts stood still from frame 1 to 2.
            match(frame(1, 0, with({a, b})), frame(2, 2, with({a, b})));
            match(frame(2, 2, with({a, b})), frame(3, 4, with({c, a})));
            expect("a post come as another left", matched(6), -1);
            expect("the post that stayed", matched(7), 6);
            match(frame(1, 0, with({a})), frame(2, 2, with({a})));
            match(frame(2, 2, with({a})), frame(3, 4, with({b})));
            expect("the only post, another one", matched(6), -1);

            // The same with one that had just come: in frame 2 the post a, in frame 3 the post b.
            match(frame(1, 0, scenery), frame(2, 2, with({a})));
            match(frame(2, 2, with({a})), frame(3, 4, with({b})));
            expect("another post, a frame after one came", matched(6), -1);
            match(frame(3, 4, with({b})), frame(4, 6, with({b})));
            expect("that post a frame later", matched(6), 6);

            // One that moves (a car) keeps its match, also from a standstill.
            const Object car{102, 0, 600}, further{102, 6, 600}, on{102, 30, 600};
            for (uint64_t f = 1; f <= 20; ++f)
                match(frame(f, 0, with({car})), frame(f + 1, 0, with({car})));
            match(frame(1, 0, with({car})), frame(2, 2, with({car})));
            match(frame(2, 2, with({car})), frame(3, 4, with({further})));
            expect("a car that starts", matched(6), 6);
            match(frame(3, 4, with({further})), frame(4, 6, with({on})));
            expect("a car that goes on", matched(6), 6);

            // A car hit while it stood: all its parts leap by the same move, and keep their matches.
            std::vector<Object> stood, hit;
            for (uint64_t part = 0; part < 6; ++part)
            {
                stood.push_back({110 + part, float(part), 100});
                hit.push_back({110 + part, float(part) + 5, 100});
            }
            for (uint64_t f = 1; f <= 20; ++f)
                match(frame(f, 0, with(stood)), frame(f + 1, 0, with(stood)));
            match(frame(21, 0, with(stood)), frame(22, 0, with(hit)));
            for (size_t part = 0; part < 6; ++part)
                expect("a car hit", matched(6 + part), static_cast<int32_t>(6 + part));

            // A car of a model that has stood a long time, come into view already moving: smoothed from its second step on.
            const auto parked = [](float x) { return Object{102, x, 600}; };
            match(frame(1, 0, scenery), frame(2, 0, with({parked(0)})));
            match(frame(2, 0, with({parked(0)})), frame(3, 0, with({parked(30)})));
            match(frame(3, 0, with({parked(30)})), frame(4, 0, with({parked(60)})));
            expect("a car of a model often parked", matched(6), 6);

            // One come into view already moving, of a model that has stood little so far.
            const Object v1{103, 0, 300}, v2{103, 0, 330};
            match(frame(1, 0, with({v1})), frame(2, 0, with({v1})));
            match(frame(2, 0, scenery), frame(3, 0, with({v1})));
            match(frame(3, 0, with({v1})), frame(4, 0, with({v2})));
            expect("a car come into view", matched(6), 6);

            // A missile, fast from its first frame: matched from its second step on.
            const Object m1{101, 0, 300}, m2{101, 0, 330}, m3{101, 0, 360};
            match(frame(1, 0, scenery), frame(2, 0, with({m1})));
            match(frame(2, 0, with({m1})), frame(3, 0, with({m2})));
            match(frame(3, 0, with({m2})), frame(4, 0, with({m3})));
            expect("a missile", matched(6), 6);

            // A fast turn is drawn between; the camera elsewhere is not.
            match(frame(1, 0, with({a, b})), frame(2, 8, with({a, b})));
            for (size_t i = 0; i < 8; ++i)
                expect("a fast turn", matched(i), static_cast<int32_t>(i));
            match(frame(1, 0, scenery), frame(2, 8, scenery));
            expect("a fast turn, nothing alike", matched(0), 0);
            match(frame(1, 0, with({a, b})), frame(2, 60, with({a, b})));
            for (size_t i = 0; i < 8; ++i)
                expect("a cut", matched(i), -1);

            // The view in the camera's part, the objects in the world (they stand still whatever the camera does).
            for (const float degrees : {8.0f, 16.0f})
            {
                match(worldFrame(1, 0, scenery), worldFrame(2, degrees, scenery));
                for (size_t i = 0; i < 6; ++i)
                    expect("a fast turn, objects in the world", matched(i), static_cast<int32_t>(i));
            }
            match(worldFrame(1, 0, scenery), worldFrame(2, 125, scenery));
            for (size_t i = 0; i < 6; ++i)
                expect("a cut to the other way, objects in the world", matched(i), -1);
            match(worldFrame(1, 0, scenery), worldFrame(2, 0, scenery, 600));
            for (size_t i = 0; i < 6; ++i)
                expect("a cut to the side, objects in the world", matched(i), -1);
            return failures;
        }
    };
}

int main()
{
    const int failures = FrameMatchTests::run();
    std::printf(failures ? "%d failures\n" : "frame match: OK\n", failures);
    return failures ? 1 : 0;
}
