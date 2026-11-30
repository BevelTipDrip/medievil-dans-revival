// SPDX-License-Identifier: GPL-2.0-or-later
// gow3 GOW3_REFLEX_MARKERS (Reflex R1, research/patches/present/reflex-markers-r1.md): NVIDIA Reflex
// (VK_NV_low_latency2) is told where each game frame's work is. A frame gets an ID when stage A starts
// decoding it (its first top-level submission after the previous flip). The ID travels with the frame
// (stage B's in-order task, the flip packet, the VideoOut flip request) and becomes its present ID.
// Every queue submission carries the ID of the frame stage B records (VkLatencySubmissionPresentIdNV).
// RENDERSUBMIT_START is set at stage A's frame start, RENDERSUBMIT_END when the frame is queued for
// present, PRESENT_START / END at the present.
// 1: SIMULATION_START / END stay where they were (after the Reflex sleep, at the present), with the
//    frame's ID. 2: both at stage A's frame start, right before RENDERSUBMIT_START.
// 3 (P20 R2a, study-p20-60fps-pacing.md sections 26-27): SIMULATION_START when UE4's game thread starts
//    its frame. That is the main thread's first successful timed condition wait return after a flip
//    submission: its 1 ms wait loop for the render thread ends (runtime_mutex.c,
//    runtime_reflex_game_wake). The ID is reserved there and queued; stage A's frame start takes it and
//    sets SIMULATION_END + RENDERSUBMIT_START, so Reflex sees the whole CPU span of the frame, from the
//    game thread's start to the frame queued for present. The Reflex sleep is unchanged (before the present).
// 4 (P20 R2b): as 3, and the Reflex sleep moves to the game thread's frame start, as Reflex is meant to be
//    used: there the runtime releases the guest mutex, calls vkLatencySleepNV and waits, sets
//    SIMULATION_START, and takes the mutex again; the sleeps at the present are skipped.
// Off (default): On() is false after one static load, nothing here runs, present IDs count up at the
// present as before.
#pragma once

#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <deque>
#include <mutex>

namespace Gow3Reflex {

/// GOW3_REFLEX_MARKERS at start: 0 off (default), 1 on, 2 on with the simulation markers at stage A,
/// 3 the simulation start from the game thread (R2a), 4 that and the Reflex sleep there (R2b).
inline int Mode() {
    static const int mode = [] {
        const char* env = std::getenv("GOW3_REFLEX_MARKERS");
        return env && env[0] >= '1' && env[0] <= '4' && env[1] == '\0' ? env[0] - '0' : 0;
    }();
    return mode;
}

namespace Detail {
inline std::atomic<bool> active{false};
inline std::atomic<std::uint64_t> submit_frame{0};
inline std::atomic<std::uint64_t> flip_frame{0};
inline std::atomic<std::uint64_t> flip_submits{0}; ///< R2a: the guest's flip registrations
} // namespace Detail

/// Vulkan::Instance, once: VK_NV_low_latency2 is enabled (GOW3_REFLEX=1 on a driver that has it).
inline void SetActive(bool low_latency2) {
    Detail::active.store(Mode() != 0 && low_latency2, std::memory_order_relaxed);
}

/// The switch is on and Reflex is active. Off: the switch is tested first, no atomic is read.
inline bool On() {
    return Mode() != 0 && Detail::active.load(std::memory_order_relaxed);
}

/// GOW3_REFLEX_MARKERS=2 / 3: the simulation markers are not set at the Reflex sleep or the present
/// for frames stage A opened (2: both at stage A; 3: the start from the game thread, the end at stage A).
inline bool SimulationAtStageA() {
    return Mode() >= 2;
}

/// GOW3_REFLEX_MARKERS=3 / 4 (R2a / R2b): the simulation start comes from the game thread.
inline bool GameThreadMarkers() {
    return Mode() >= 3;
}

/// GOW3_REFLEX_MARKERS=4 (R2b): the Reflex sleep runs on the game thread, none at the present.
inline bool SleepOnGameThread() {
    return Mode() == 4;
}

/// video_out.cpp, the guest's flip registration (sceVideoOutSubmitEopFlip): R2a / R2b take the game
/// thread's first wake after it as the next frame's start.
inline void NoteFlipSubmit() {
    if (Mode() >= 3) {
        Detail::flip_submits.fetch_add(1, std::memory_order_relaxed);
    }
}

/// VkLatencyMarkerNV values (vk_swapchain.cpp checks them against the header).
enum Marker : int {
    SimulationStart = 0,
    SimulationEnd = 1,
    RendersubmitStart = 2,
    RendersubmitEnd = 3,
    PresentStart = 4,
    PresentEnd = 5,
};

/// Frame IDs, which are also the present IDs (VK_KHR_present_id) while On(). Present IDs must rise
/// strictly per swapchain, also across presents that are no game frame (menu redraws, loading and
/// blank frames) and around frames that are never shown (dropped). Frames are presented in the
/// order stage A reserved them (one request queue).
/// - Reserve (stage A): the next ID, never 0.
/// - Present (presents are serialised: Scheduler::submit_mutex): the frame's own ID when it is above
///   the last present ID. Else (a present that is no game frame: frame 0; or a frame such a present
///   overtook) the last + 1, and later reservations jump to above last + 1 + Window, so the frames
///   still in flight (fewer than Window) take last + 2, + 3 ... below every later frame's ID.
/// Each result is above the previous one in both branches, whatever was reserved: strictly
/// increasing by construction. A frame keeps its ID unless a non-game present came between its
/// reservation and its present.
class FrameIds {
public:
    static constexpr std::uint64_t Window = 64;

    std::uint64_t Reserve() noexcept {
        return next.fetch_add(1, std::memory_order_relaxed) + 1;
    }
    /// The ID Present(frame) would give now (the presenting thread).
    std::uint64_t Peek(std::uint64_t frame) const noexcept {
        const std::uint64_t prev = last.load(std::memory_order_relaxed);
        return frame > prev ? frame : prev + 1;
    }
    std::uint64_t Present(std::uint64_t frame) noexcept {
        const std::uint64_t id = Peek(frame);
        last.store(id, std::memory_order_relaxed);
        if (id != frame) {
            const std::uint64_t floor = id + Window;
            std::uint64_t cur = next.load(std::memory_order_relaxed);
            while (cur < floor &&
                   !next.compare_exchange_weak(cur, floor, std::memory_order_relaxed)) {
            }
        }
        return id;
    }
    std::uint64_t Last() const noexcept {
        return last.load(std::memory_order_relaxed);
    }

private:
    std::atomic<std::uint64_t> next{0}; ///< the last ID reserved (or the floor a present raised)
    std::atomic<std::uint64_t> last{0}; ///< the last present ID
};

inline FrameIds& Ids() {
    static FrameIds ids;
    return ids;
}

/// Stage B in stream order (stage A without the draw pipeline): the frame recorded from here on.
inline void SetSubmitFrame(std::uint64_t id) {
    Detail::submit_frame.store(id, std::memory_order_relaxed);
}
/// Any submitting thread: the presentID its submission carries (0: no frame yet, none).
inline std::uint64_t SubmitFrame() {
    return Detail::submit_frame.load(std::memory_order_relaxed);
}

/// SignalFlip hands the frame to the guest's flip handler, which runs VideoOutDriver::SubmitFlipInternal
/// in the same call (later on the recording thread with GOW3_FLIP_DEFERRED).
inline void SetFlipFrame(std::uint64_t id) {
    Detail::flip_frame.store(id, std::memory_order_relaxed);
}
inline std::uint64_t TakeFlipFrame() {
    return Detail::flip_frame.exchange(0, std::memory_order_relaxed);
}

/// Markers come from stage A, stage B and the presenting thread; all go through one sink (the
/// swapchain) under one lock, which Swapchain::Create / Destroy also take around the handle.
using MarkerSink = void (*)(void* context, int marker, std::uint64_t id);
/// R2b: the Reflex sleep on the game thread (vk_swapchain.cpp); it takes the sink lock itself, only
/// around vkLatencySleepNV, never while it waits.
using SleepSink = void (*)(void* context);
struct Sink {
    std::mutex mutex;
    MarkerSink fn{};
    SleepSink sleep{};
    void* context{};
};
inline Sink& GetSink() {
    static Sink sink;
    return sink;
}
inline std::mutex& SinkMutex() {
    return GetSink().mutex;
}
inline void SetSink(MarkerSink fn, void* context, SleepSink sleep = nullptr) {
    auto& sink = GetSink();
    std::scoped_lock lock{sink.mutex};
    sink.fn = fn;
    sink.sleep = sleep;
    sink.context = context;
}
/// R2b: the Reflex sleep, on the calling (game) thread. The swapchain object outlives every frame (the
/// sink is cleared only in its destructor), so the callback runs outside the lock.
inline void Sleep() {
    auto& sink = GetSink();
    SleepSink sleep;
    void* context;
    {
        std::scoped_lock lock{sink.mutex};
        sleep = sink.sleep;
        context = sink.context;
    }
    if (sleep) {
        sleep(context);
    }
}
inline void SetMarker(int marker, std::uint64_t id) {
    if (id == 0) {
        return;
    }
    auto& sink = GetSink();
    std::scoped_lock lock{sink.mutex};
    if (sink.fn) {
        sink.fn(sink.context, marker, id);
    }
}

/// R2a (GOW3_REFLEX_MARKERS=3): frames the game thread started, waiting for stage A (in order).
/// GameWake runs on the game thread at each successful timed wait return; only the first after a new
/// flip submission starts a frame. TakeStageA (stage A's frame start) takes the oldest; with none
/// queued (start-up, loading, a missed wake) it reserves one itself and reports `from_game` false.
/// At most Depth frames wait: an older one is dropped (its ID is never presented, which FrameIds allows).
class GameFrames {
public:
    static constexpr std::size_t Depth = 4;

    /// True when this wake starts a frame. R2a sets SIMULATION_START here; R2b (sleep on the game thread)
    /// leaves it to SleepAndStart, which the runtime calls with the guest mutex released.
    bool GameWake() {
        const std::uint64_t submits = Detail::flip_submits.load(std::memory_order_relaxed);
        std::uint64_t id;
        {
            std::scoped_lock lock{mutex};
            if (submits == seen_submits) {
                return false; // not the first wake since the last flip submission: a wait inside the frame
            }
            seen_submits = submits;
            id = Ids().Reserve();
            if (pending.size() >= Depth) {
                pending.pop_front();
                ++dropped;
            }
            pending.push_back(id);
        }
        started = id; // the game thread only
        if (!SleepOnGameThread()) {
            SetMarker(SimulationStart, id);
        }
        return true;
    }
    /// R2b, on the game thread after GameWake returned true: the Reflex sleep, then the frame's start.
    void SleepAndStart() {
        Sleep();
        SetMarker(SimulationStart, started);
    }
    std::uint64_t TakeStageA(bool& from_game) {
        std::uint64_t id = 0;
        {
            std::scoped_lock lock{mutex};
            from_game = !pending.empty();
            if (from_game) {
                id = pending.front();
                pending.pop_front();
            }
            ++(from_game ? taken : fallback);
            // One line, once (not periodic): whether the game thread's frame starts pair with stage A's.
            if (taken + fallback == 5000) {
                std::printf("Reflex R2a: of 5000 frames at stage A, %llu had the game thread's start, %llu not "
                            "(reserved at stage A); %llu game-thread starts dropped (none taken)\n",
                            static_cast<unsigned long long>(taken), static_cast<unsigned long long>(fallback),
                            static_cast<unsigned long long>(dropped));
                std::fflush(stdout);
            }
        }
        return from_game ? id : Ids().Reserve();
    }

private:
    std::mutex mutex;
    std::deque<std::uint64_t> pending;
    std::uint64_t seen_submits = 0;
    std::uint64_t taken = 0, fallback = 0, dropped = 0;
    std::uint64_t started = 0; ///< the frame the game thread started last (its thread only)
};

inline GameFrames& Game() {
    static GameFrames frames;
    return frames;
}

} // namespace Gow3Reflex
