// SPDX-License-Identifier: GPL-2.0-or-later
// gow3 GOW3_SUBMIT_SPLIT=<percent> (experiment, off by default; issue graveyard-static-jitter):
// stage B submits what it has recorded once during the frame, so the GPU has the head of the
// next frame queued behind the current one instead of getting the whole frame at the flip.
// Measured 2026-12-13 (Nsight): with the whole frame submitted at the flip, a late stage B frame
// leaves the GPU idle one for one (77% of the idle gaps start before stage B reaches the flip).
// All state here belongs to the draw recording thread (stage B).

#pragma once

#include <cstdint>
#include <cstdlib>

namespace Gow3SubmitSplit {
/// Share of the previous frame's draws after which the frame is split; 0: off.
inline std::uint32_t Percent() {
    static const std::uint32_t percent = [] {
        const char* env = std::getenv("GOW3_SUBMIT_SPLIT");
        const long value = env && *env ? std::strtol(env, nullptr, 10) : 0;
        return value >= 1 && value <= 95 ? static_cast<std::uint32_t>(value) : 0u;
    }();
    return percent;
}

struct State {
    std::uint32_t draws = 0;      ///< draw packets since the last flip
    std::uint32_t threshold = 0;  ///< split once this many are recorded; 0: no previous frame yet
    bool done = false;            ///< this frame was split
};
inline State state{};

/// Stage B, at the top of a draw packet: counts it; true when this frame's split is due.
inline bool Due() {
    State& s = state;
    ++s.draws;
    return !s.done && s.threshold != 0 && s.draws >= s.threshold;
}

inline void NoteSplit() {
    state.done = true;
}

/// Stage B, at the flip: the next frame splits at `Percent()` of this frame's draws.
inline void NoteFlip() {
    State& s = state;
    s.threshold = static_cast<std::uint32_t>(std::uint64_t(s.draws) * Percent() / 100);
    s.draws = 0;
    s.done = false;
}
} // namespace Gow3SubmitSplit
