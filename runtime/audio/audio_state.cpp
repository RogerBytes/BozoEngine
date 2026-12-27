// SPDX-License-Identifier: MIT
// Save states of the native mixer and libsd (bozo/state.h). Built into bozo_audio, which links the archive.
#include "bozo/audio/libsd.h"
#include "bozo/audio/mixer.h"
#include "bozo/state.h"

#include <algorithm>
#include <iterator>

namespace bozo::audio
{
    using state::fields;
    using state::flags;
    using state::pod;
    using state::require;

    // A section read in the current layout, else (a state written before the field was added: the section's size check
    // fails) again from the same place in the older one. Read in neither: the current layout's reason.
    template <class Walk> void withOlderLayout(state::Archive &a, Walk walk, auto resetNewer)
    {
        if (!a.loading())
            return walk(true);
        const state::Archive::Mark mark = a.mark();
        try
        {
            walk(true);
        }
        catch (const state::Error &current)
        {
            a.rewind(mark);
            resetNewer();
            try
            {
                walk(false);
            }
            catch (const state::Error &)
            {
                throw current;
            }
        }
    }

    void Mixer::serialize(state::Archive &a, const uint8_t *inputBase, size_t inputBytes)
    {
        std::scoped_lock lock(m_mutex, m_queueMutex, m_digestMutex);
        try
        {
            // A state written before the SPU2 interrupt (3b79730) has no IRQ address or enable: the cores' stay off.
            withOlderLayout(a, [&](bool irq) { walk(a, inputBase, inputBytes, irq); },
                            [&]
                            {
                                for (Group &g : m_groups)
                                {
                                    g.irqAddress = 0;
                                    g.irqEnabled = false;
                                }
                            });
        }
        catch (const state::Error &)
        {
            // A state refused part way: the sound device's thread may mix before the old state is back, from silence.
            if (a.loading())
            {
                m_memory.assign(kSoundMemory, 0u);
                for (Group &g : m_groups)
                    g = Group{};
            }
            throw;
        }
        if (a.loading())
        {
            // What was mixed for the host belongs to the old state.
            m_queueRead = m_queueFill = 0;
            if (m_clocked) // a state from a clocked mixer: this one needs the queue as well (setClocked)
                m_queue.resize(kQueueFrames * 2u);
            if (m_inputFetchAhead)
                for (Group &g : m_groups)
                    holdInput(g.input);
        }
    }

    void Mixer::walk(state::Archive &a, const uint8_t *inputBase, size_t inputBytes, bool irq)
    {
        a.begin("mixer");
        pod(a, m_stats);
        fields(a, m_clocked, m_clockStarted, m_samplesMade, m_memory, m_digestHash, m_digestCount);
        require(a, m_memory.size() == kSoundMemory, "the mixer's sound memory has another size"); // indexed by its mask
        for (Group &g : m_groups)
        {
            for (Voice &v : g.voices)
            {
                pod(a, v);
                flags(a, v.loopSet);
                require(a, v.phase <= Voice::Phase::Release, "a mixer voice in an unknown phase");
                require(a, v.counter < 28u << 12u, "a mixer voice past its decoded block");
            }
            fields(a, g.ended, g.dry, g.wet, g.mix);
            if (irq)
                fields(a, g.irqAddress, g.irqEnabled);
            for (Volume &v : g.master)
                pod(a, v);
            for (Volume &v : g.effect)
                pod(a, v);
            pod(a, g.reverb);
            flags(a, g.reverb.enabled, g.reverb.phase);
            Input &in = g.input;
            uint64_t offset = ~0ull;
            if (!a.loading() && in.memory)
            {
                if (!inputBase || in.memory < inputBase || in.memory >= inputBase + inputBytes)
                    throw state::Error("save state: a mixer input plays from memory outside the IOP's");
                offset = static_cast<uint64_t>(in.memory - inputBase);
            }
            fields(a, offset, in.samples, in.position, in.playing, in.loop, in.volume);
            if (a.loading())
            {
                // The input reads whole blocks (256 samples a side, 1 KB) from its start to its end, the position in it.
                const bool none = offset == ~0ull;
                require(a, none || (inputBase && offset < inputBytes && in.samples * 4ull <= inputBytes - offset),
                        "a mixer input outside the IOP's memory");
                require(a, in.samples % 256u == 0u && in.position < std::max(in.samples, 1u),
                        "a mixer input's position outside its buffer");
                require(a, !in.playing || (!none && in.samples != 0u), "a mixer input plays without a buffer");
                in.memory = none ? nullptr : inputBase + offset;
            }
        }
        a.end();
    }

    void Libsd::serialize(state::Archive &a)
    {
        // A state written before the SPU2 interrupt (3b79730) has no interrupt handler.
        withOlderLayout(a, [&](bool handler) { walk(a, handler); }, [&] { m_state.spu2Handler = Callback{}; });
    }

    void Libsd::walk(state::Archive &a, bool handler)
    {
        a.begin("libsd");
        State &s = m_state;
        fields(a, s.params, s.switches, s.addresses, s.coreAttributes, s.transferAddress, s.irqCallback, s.blockBuffer,
               s.blockSize, s.halves, s.halvesPending, s.effectEnd);
        for (Callback &c : s.transCallback)
            pod(a, c);
        for (Callback &c : s.transHandler)
            pod(a, c);
        if (handler)
            pod(a, s.spu2Handler);
        for (auto &e : s.effect)
            pod(a, e);
        for (const uint32_t pending : s.halvesPending)
            require(a, pending <= std::size(s.halves[0]), "more halves of a sound input waiting than there are");
        a.end();
    }
}
