// SPDX-License-Identifier: GPL-2.0-or-later
// gow3 GOW3_STALE_DETECT=1 (dev build, diagnostics; research/docs/design-stale-read-detector.md, issue #5):
// how far the game is ahead of stage B (the draw recording) for every frame stage B records.
//
// UE4 reuses its transient pool (per-draw constants, resource tables, texture staging) 4 RHI frames
// after a slot was written (study-eop-wait-site.md 3.1). Stage B copies guest memory when it records a
// draw, so a frame recorded while the game is already 4 frames on (3 for render-thread data) is drawn
// with a later frame's data: the frames shown out of order in the user's recordings.
//
// - The game's RHI frame: the u32 at image + 0x58053c0 + 0x2d8 (GGnmManager's frame number,
//   study-hzb-double-buffer.md). Checked at the first frame EOPs stage A decodes: their 64-bit data is
//   the frame number and should trail it by 0..3. If not, stage A's newest decoded frame EOP is used
//   instead (a lower bound: the game is at least there) and the log says so.
// - Stage B's frame X: the data of the frame EOP it records (int_sel set, 64-bit data).
// - At that EOP: lag_end = game frame - X; lag_start = (game frame at the EOP before) - X. Written as
//   flip-trace rows rhi_frame / lag_start / lag_end (the value in the ns column) with the flip_arg of
//   the flip that follows on stage B, and counted for a histogram printed at exit.
// - Log lines only for lag_end >= 3: the first 20, then powers of two.
// Off: one static constant read per frame EOP and flip, nothing else.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <mutex>
#include <utility>

#include "gow3_flip_trace.h"

#ifndef GOW3_DEV_TOOLS
#define GOW3_DEV_TOOLS 1
#endif

extern "C" unsigned char* runtime_image_base(void);
extern "C" std::uint64_t runtime_image_size(void);

namespace Gow3StaleDetect {

inline bool Enabled() {
#if GOW3_DEV_TOOLS
    static const bool on = [] {
        const char* env = std::getenv("GOW3_STALE_DETECT");
        const bool value = env && env[0] == '1';
        if (value) {
            std::printf("Stale detect: on (frame lag of stage B behind the game, issue #5)\n");
        }
        return value;
    }();
    return on;
#else
    return false;
#endif
}

constexpr std::uint64_t kManager = 0x58053c0; // GGnmManager (eboot image offset)
constexpr std::uint64_t kFrameOffset = 0x2d8; // its RHI frame number (u32)
constexpr int kBins = 10;                     // lag 0..8, 9+ ("-" lags go to bin 0)

struct State {
    std::mutex mutex;
    const volatile std::uint32_t* game_frame = nullptr; // null: not usable
    std::atomic<bool> use_game{false};
    std::atomic<std::uint64_t> decoded{0};        // newest frame EOP data decoded at stage A
    std::atomic<std::uint32_t> checks{0}, check_fails{0};
    // stage B
    std::uint64_t last_frame = 0, last_game = 0;
    bool have_last = false;
    bool pending = false;
    std::int64_t pending_frame = 0, pending_start = 0, pending_end = 0;
    std::array<std::uint64_t, kBins> hist_end{}, hist_start{};
    std::uint64_t frames = 0, logged = 0, high = 0;
    std::int64_t max_end = 0;
};

inline void Report();

inline State& Get() {
    static State* state = [] {
        auto* s = new State; // never freed: read until exit
        const std::uint64_t base = reinterpret_cast<std::uint64_t>(runtime_image_base());
        if (base && runtime_image_size() >= kManager + kFrameOffset + 4) {
            s->game_frame = reinterpret_cast<const volatile std::uint32_t*>(base + kManager + kFrameOffset);
            s->use_game.store(true);
        } else {
            std::printf("Stale detect: GGnmManager outside the image (size %#llx): using stage A's frame\n",
                        static_cast<unsigned long long>(runtime_image_size()));
        }
        std::atexit([] { Report(); });
        return s;
    }();
    return *state;
}

/// The game's newest frame: its RHI frame number, or stage A's newest decoded frame EOP.
inline std::uint64_t GameFrame(State& s) {
    if (s.use_game.load(std::memory_order_relaxed)) {
        return *s.game_frame;
    }
    return s.decoded.load(std::memory_order_relaxed);
}

/// Stage A, at the decode of a frame EOP (an interrupt and 64-bit data: the frame number).
inline void OnDecodeFrameEop(std::uint64_t frame) {
    State& s = Get();
    s.decoded.store(frame, std::memory_order_relaxed);
    if (!s.game_frame) {
        return;
    }
    const std::uint32_t n = s.checks.load(std::memory_order_relaxed);
    if (n >= 8) {
        return;
    }
    s.checks.store(n + 1, std::memory_order_relaxed);
    const std::uint64_t game = *s.game_frame;
    const std::int64_t ahead = static_cast<std::int64_t>(game) - static_cast<std::int64_t>(frame);
    const bool ok = ahead >= 0 && ahead <= 3;
    std::printf("Stale detect: check %u: frame EOP %llu decoded, game RHI frame %llu (%+lld)%s\n", n + 1,
                static_cast<unsigned long long>(frame), static_cast<unsigned long long>(game),
                static_cast<long long>(ahead), ok ? "" : " - out of range");
    if (!ok) {
        s.check_fails.fetch_add(1, std::memory_order_relaxed);
    }
    if (n + 1 == 8 && s.check_fails.load(std::memory_order_relaxed) > 2) {
        s.use_game.store(false, std::memory_order_relaxed);
        std::printf("Stale detect: the RHI frame does not follow the frame EOPs: using stage A's decoded "
                    "frame (a lower bound of the game's frame)\n");
    }
    std::fflush(stdout);
}

inline int Bin(std::int64_t lag) {
    return lag < 0 ? 0 : lag >= kBins - 1 ? kBins - 1 : static_cast<int>(lag);
}

/// Stage B, when it records a frame EOP (the end of frame `frame`).
inline void OnRecordFrameEop(std::uint64_t frame) {
    State& s = Get();
    const std::uint64_t game = GameFrame(s);
    std::scoped_lock lock{s.mutex};
    const std::int64_t end = static_cast<std::int64_t>(game) - static_cast<std::int64_t>(frame);
    const bool have_start = s.have_last && s.last_frame + 1 == frame;
    const std::int64_t start =
        have_start ? static_cast<std::int64_t>(s.last_game) - static_cast<std::int64_t>(frame) : end;
    s.last_frame = frame;
    s.last_game = game;
    s.have_last = true;
    s.pending = true;
    s.pending_frame = static_cast<std::int64_t>(frame);
    s.pending_start = start;
    s.pending_end = end;
    ++s.frames;
    ++s.hist_end[Bin(end)];
    ++s.hist_start[Bin(start)];
    s.max_end = end > s.max_end ? end : s.max_end;
    if (end >= 3) {
        ++s.high;
        const std::uint64_t k = ++s.logged;
        if (k <= 20 || (k & (k - 1)) == 0) {
            std::printf("Stale detect: frame %llu recorded with the game at +%lld (+%lld when it started)%s "
                        "[%llu such frames]\n",
                        static_cast<unsigned long long>(frame), static_cast<long long>(end),
                        static_cast<long long>(start), end >= 4 ? ": past UE4's 4-frame reuse" : "",
                        static_cast<unsigned long long>(k));
            std::fflush(stdout);
        }
    }
}

/// Stage B, at a flip (SubmitFlipInternal): the frame just recorded, tagged with this flip's flip_arg.
inline void OnFlip(std::int64_t flip_arg) {
    State& s = Get();
    std::int64_t frame, start, end;
    {
        std::scoped_lock lock{s.mutex};
        if (!s.pending) {
            return;
        }
        s.pending = false;
        frame = s.pending_frame;
        start = s.pending_start;
        end = s.pending_end;
    }
    Gow3FlipTrace::NoteValue("rhi_frame", flip_arg, frame);
    Gow3FlipTrace::NoteValue("lag_start", flip_arg, start);
    Gow3FlipTrace::NoteValue("lag_end", flip_arg, end);
}

/// At exit (atexit, and the window-close exit that skips it): the lag histogram. Once.
inline void Report() {
    if (!Enabled()) {
        return;
    }
    static std::atomic<bool> done{false};
    if (done.exchange(true)) {
        return;
    }
    State& s = Get();
    std::scoped_lock lock{s.mutex};
    std::printf("Stale detect: %llu frames recorded; game frames ahead of stage B (source: %s); "
                "%llu frames at +3 or more, max +%lld\n",
                static_cast<unsigned long long>(s.frames),
                s.use_game.load() ? "GGnmManager frame" : "stage A's decoded frame",
                static_cast<unsigned long long>(s.high), static_cast<long long>(s.max_end));
    for (const auto& [name, hist] : {std::pair{"at the frame's EOP  ", &s.hist_end},
                                     std::pair{"at the frame's start", &s.hist_start}}) {
        std::printf("Stale detect: %s:", name);
        for (int i = 0; i < kBins; ++i) {
            std::printf(" %d%s:%llu", i, i == kBins - 1 ? "+" : "", static_cast<unsigned long long>((*hist)[i]));
        }
        std::printf("\n");
    }
    std::fflush(stdout);
}

} // namespace Gow3StaleDetect
