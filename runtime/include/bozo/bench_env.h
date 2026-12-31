#pragma once
// The comparison bench's settings (its PS2X_* variables: PCSX2's timings, logs, watches, save states at a moment…),
// read only through here. In a player's build (BOZO_BENCH off) none of them is read: env() is a constant nullptr and
// what each guards compiles away. The engine's own settings (video, textures, audio…) don't go through here.
#include <cstdlib>

namespace bozo::bench
{
#if BOZO_BENCH
    inline const char *env(const char *name) { return std::getenv(name); }
#else
    constexpr const char *env(const char *) { return nullptr; }
#endif
}
