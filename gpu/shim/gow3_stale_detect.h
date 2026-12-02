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
#include <chrono>
#include <condition_variable>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <deque>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

#include "gow3_flip_trace.h"

#ifndef GOW3_DEV_TOOLS
#define GOW3_DEV_TOOLS 1
#endif

extern "C" unsigned char* runtime_image_base(void);
extern "C" std::uint64_t runtime_image_size(void);

namespace Gow3StaleDetect {

/// 0 off; 1 everything; 2 without the thumbnails (no per-frame GPU readback: timing runs, the View buffers and
/// lag rows only).
inline int Level() {
#if GOW3_DEV_TOOLS
    static const int level = [] {
        const char* env = std::getenv("GOW3_STALE_DETECT");
        const int value = env && (env[0] == '1' || env[0] == '2') ? env[0] - '0' : 0;
        if (value) {
            std::printf("Stale detect: on (frame lag of stage B behind the game, issue #5)%s\n",
                        value == 2 ? "; no thumbnails" : "");
        }
        return value;
    }();
    return level;
#else
    return 0;
#endif
}

inline bool Enabled() {
    return Level() != 0;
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
    // UE4's View uniform buffer (3,296 bytes, its frame number at 2140) seen by the frame's draws on stage B:
    // `bound` = the copy the GPU reads (the constant ring's snapshot, taken at decode) or, off the ring,
    // guest memory at stage B; `guest` = guest memory at stage B. First per frame, and the bound range.
    bool view_seen = false, view_ring = false;
    std::uint32_t view_bound = 0, view_guest = 0, view_min = 0, view_max = 0, view_draws = 0;
    std::vector<std::uint8_t> view_bound_bytes, view_guest_bytes, pending_bound_bytes, pending_guest_bytes;
    // Images the GPU renders into, uploaded again from guest memory (TextureCache::RefreshImage) during the frame:
    // the GPU's picture replaced by an older copy (vk_ue4_upscaler.cpp's run u3-dlaa-2 note).
    std::uint32_t gpu_refreshes = 0, pending_gpu_refreshes = 0;
    std::uint64_t gpu_refresh_total = 0;
    bool pending_view = false, pending_view_ring = false;
    std::uint32_t pending_view_bound = 0, pending_view_guest = 0, pending_view_min = 0, pending_view_max = 0;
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
    s.pending_view = s.view_seen;
    s.pending_view_ring = s.view_ring;
    s.pending_view_bound = s.view_bound;
    s.pending_view_guest = s.view_guest;
    s.pending_view_min = s.view_min;
    s.pending_view_max = s.view_max;
    s.pending_bound_bytes.swap(s.view_bound_bytes);
    s.pending_guest_bytes.swap(s.view_guest_bytes);
    s.view_bound_bytes.clear();
    s.view_guest_bytes.clear();
    s.view_seen = false;
    s.view_draws = 0;
    s.pending_gpu_refreshes = s.gpu_refreshes;
    s.gpu_refreshes = 0;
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

/// Stage B, a draw binding UE4's View buffer: the frame number in the copy it reads and in guest memory now.
inline void AddView(std::int64_t flip_arg, std::int64_t frame, bool ring, const std::vector<std::uint8_t>& bound,
                    const std::vector<std::uint8_t>& guest);

inline void OnViewBuffer(std::uint32_t bound, std::uint32_t guest, bool ring, const std::uint8_t* bound_bytes,
                         const std::uint8_t* guest_bytes, std::uint32_t size) {
    State& s = Get();
    std::scoped_lock lock{s.mutex};
    if (!s.view_seen) {
        s.view_seen = true;
        // The whole buffer, both copies (side file <trace>-views.bin): the camera, not only the frame number.
        s.view_bound_bytes.assign(bound_bytes, bound_bytes + size);
        s.view_guest_bytes.assign(guest_bytes, guest_bytes + size);
        s.view_ring = ring;
        s.view_bound = bound;
        s.view_guest = guest;
        s.view_min = s.view_max = bound;
    } else {
        s.view_min = bound < s.view_min ? bound : s.view_min;
        s.view_max = bound > s.view_max ? bound : s.view_max;
    }
    ++s.view_draws;
}

/// TextureCache::RefreshImage of an image the GPU renders into (render / depth target or GPU-modified): its
/// contents are replaced by guest memory. Counted for the frame being recorded; logged (first 20, then powers
/// of two) with what was uploaded and why.
inline void OnGpuImageRefresh(std::uint64_t address, std::uint64_t bytes, std::uint32_t width, std::uint32_t height,
                              const char* format, const char* why, const char* file, std::uint32_t line) {
    State& s = Get();
    std::uint64_t k;
    std::int64_t frame;
    {
        std::scoped_lock lock{s.mutex};
        ++s.gpu_refreshes;
        k = ++s.gpu_refresh_total;
        frame = static_cast<std::int64_t>(s.last_frame) + 1;
    }
    if (k <= 20 || (k & (k - 1)) == 0) {
        std::printf("Stale detect: GPU-drawn image %#llx (%ux%u %s, %llu bytes) uploaded again from guest memory "
                    "(%s, from %s:%u) in frame %lld [%llu such uploads]\n",
                    static_cast<unsigned long long>(address), width, height, format,
                    static_cast<unsigned long long>(bytes), why, file, line, static_cast<long long>(frame),
                    static_cast<unsigned long long>(k));
        std::fflush(stdout);
    }
}

/// Stage B, at a flip (SubmitFlipInternal): the frame just recorded, tagged with this flip's flip_arg.
inline void OnFlip(std::int64_t flip_arg) {
    State& s = Get();
    std::int64_t frame, start, end;
    bool view, view_ring;
    std::uint32_t vb, vg, vmin, vmax;
    std::vector<std::uint8_t> bound_bytes, guest_bytes;
    std::uint32_t gpu_refreshes;
    {
        std::scoped_lock lock{s.mutex};
        if (!s.pending) {
            return;
        }
        s.pending = false;
        frame = s.pending_frame;
        start = s.pending_start;
        end = s.pending_end;
        view = s.pending_view;
        view_ring = s.pending_view_ring;
        vb = s.pending_view_bound;
        vg = s.pending_view_guest;
        vmin = s.pending_view_min;
        vmax = s.pending_view_max;
        gpu_refreshes = s.pending_gpu_refreshes;
        bound_bytes.swap(s.pending_bound_bytes);
        guest_bytes.swap(s.pending_guest_bytes);
    }
    Gow3FlipTrace::NoteValue("rhi_frame", flip_arg, frame);
    Gow3FlipTrace::NoteValue("lag_start", flip_arg, start);
    Gow3FlipTrace::NoteValue("lag_end", flip_arg, end);
    if (gpu_refreshes) {
        Gow3FlipTrace::NoteValue("gpu_image_refresh", flip_arg, gpu_refreshes);
    }
    if (view) {
        // view_bound: the View frame the GPU read (ring snapshot from decode, or guest at stage B off the
        // ring: view_ring 0); view_guest: guest memory at stage B; min / max over the frame's draws.
        Gow3FlipTrace::NoteValue("view_bound", flip_arg, vb);
        Gow3FlipTrace::NoteValue("view_guest", flip_arg, vg);
        Gow3FlipTrace::NoteValue("view_min", flip_arg, vmin);
        Gow3FlipTrace::NoteValue("view_max", flip_arg, vmax);
        Gow3FlipTrace::NoteValue("view_ring", flip_arg, view_ring ? 1 : 0);
        AddView(flip_arg, frame, view_ring, bound_bytes, guest_bytes);
    }
}

// Part B (design section B): a 192x108 greyscale thumbnail of every prepared frame (the image the present
// blits, without the overlay), tagged with its flip_arg, written by a background thread next to the flip
// trace: <trace>-thumbs.bin. Header "GOW3THUMB1", u32 width, u32 height; then per frame: i64 flip_arg,
// i64 ns since the trace start (when the frame was prepared), width*height bytes. Needs the flip trace on.
constexpr std::uint32_t kThumbW = 192, kThumbH = 108;

struct ThumbWriter {
    std::mutex mutex;
    std::condition_variable cv;
    std::deque<std::vector<std::uint8_t>> queue; // whole records
    std::FILE* file = nullptr;
    std::uint64_t written = 0, dropped = 0;
    bool stop = false;
    std::thread thread;
};

/// A side file next to the flip trace (<trace><suffix>), written by its own thread. Null when off.
inline ThumbWriter* OpenWriter(const char* suffix, const char* magic, const std::uint32_t* header,
                               std::size_t header_words) {
        if (!Enabled() || !Gow3FlipTrace::Enabled()) {
            return nullptr;
        }
        std::string path = Gow3FlipTrace::Get()->path;
        if (path.size() > 4 && path.compare(path.size() - 4, 4, ".csv") == 0) {
            path.resize(path.size() - 4);
        }
        path += suffix;
        std::FILE* f = std::fopen(path.c_str(), "wb");
        if (!f) {
            std::printf("Stale detect: cannot write %s\n", path.c_str());
            return nullptr;
        }
        std::setvbuf(f, nullptr, _IOFBF, 1 << 22);
        std::fwrite(magic, 1, std::strlen(magic), f);
        std::fwrite(header, sizeof(std::uint32_t), header_words, f);
        auto* w = new ThumbWriter; // never freed: the thread runs until exit
        w->file = f;
        w->thread = std::thread([w] {
            for (;;) {
                std::vector<std::uint8_t> record;
                {
                    std::unique_lock lock{w->mutex};
                    w->cv.wait(lock, [w] { return w->stop || !w->queue.empty(); });
                    if (w->queue.empty()) {
                        break;
                    }
                    record = std::move(w->queue.front());
                    w->queue.pop_front();
                }
                std::fwrite(record.data(), 1, record.size(), w->file);
                std::scoped_lock lock{w->mutex};
                ++w->written;
            }
            std::fflush(w->file);
        });
        w->thread.detach();
        std::printf("Stale detect: %s to %s\n", magic, path.c_str());
        return w;
}

inline ThumbWriter* Thumbs() {
    static ThumbWriter* writer = []() -> ThumbWriter* {
        if (Level() != 1) {
            return nullptr; // GOW3_STALE_DETECT=2: no thumbnails
        }
        const std::uint32_t size[2] = {kThumbW, kThumbH};
        return OpenWriter("-thumbs.bin", "GOW3THUMB1", size, 2);
    }();
    return writer;
}

// UE4's View buffer per recorded frame: <trace>-views.bin. Header "GOW3VIEW1", u32 size (3296); per frame:
// i64 flip_arg, i64 rhi frame, u32 ring (1: the bound copy is the constant ring's snapshot), u32 0, size bytes
// bound (what the GPU reads), size bytes guest memory at stage B.
constexpr std::uint32_t kViewBytes = 3296;
inline ThumbWriter* Views() {
    static ThumbWriter* writer = [] {
        const std::uint32_t size[1] = {kViewBytes};
        return OpenWriter("-views.bin", "GOW3VIEW1", size, 1);
    }();
    return writer;
}

inline void Queue(ThumbWriter* w, std::vector<std::uint8_t>&& record) {
    std::scoped_lock lock{w->mutex};
    if (w->queue.size() > 4096) { // the disk cannot keep up: count it, never block the GPU thread
        ++w->dropped;
        return;
    }
    w->queue.push_back(std::move(record));
    w->cv.notify_one();
}

inline bool ThumbsEnabled() {
    return Thumbs() != nullptr;
}

/// A readback of the frame's thumbnail, RGBA8 (kThumbW x kThumbH): converted to grey and queued.
inline void AddThumb(std::int64_t flip_arg, std::int64_t ns, const std::uint8_t* rgba) {
    ThumbWriter* w = Thumbs();
    if (!w) {
        return;
    }
    std::vector<std::uint8_t> record(16 + kThumbW * kThumbH);
    std::memcpy(record.data(), &flip_arg, 8);
    std::memcpy(record.data() + 8, &ns, 8);
    for (std::uint32_t i = 0; i < kThumbW * kThumbH; ++i) {
        const std::uint8_t* p = rgba + i * 4;
        record[16 + i] = static_cast<std::uint8_t>((p[0] + 2 * p[1] + p[2] + 2) >> 2);
    }
    Queue(w, std::move(record));
}

inline void AddView(std::int64_t flip_arg, std::int64_t frame, bool ring, const std::vector<std::uint8_t>& bound,
                    const std::vector<std::uint8_t>& guest) {
    ThumbWriter* w = Views();
    if (!w || bound.size() != kViewBytes || guest.size() != kViewBytes) {
        return;
    }
    std::vector<std::uint8_t> record(24 + 2 * kViewBytes);
    const std::uint32_t flags[2] = {ring ? 1u : 0u, 0u};
    std::memcpy(record.data(), &flip_arg, 8);
    std::memcpy(record.data() + 8, &frame, 8);
    std::memcpy(record.data() + 16, flags, 8);
    std::memcpy(record.data() + 24, bound.data(), kViewBytes);
    std::memcpy(record.data() + 24 + kViewBytes, guest.data(), kViewBytes);
    Queue(w, std::move(record));
}

/// At exit: flush what is queued (bounded wait), then close.
inline void FlushWriter(ThumbWriter* w, const char* what) {
    if (!w) {
        return;
    }
    for (int i = 0; i < 2000; ++i) {
        {
            std::scoped_lock lock{w->mutex};
            if (w->queue.empty()) {
                break;
            }
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    std::scoped_lock lock{w->mutex};
    std::fflush(w->file);
    std::printf("Stale detect: %llu %s written, %llu dropped\n", static_cast<unsigned long long>(w->written), what,
                static_cast<unsigned long long>(w->dropped));
}

inline void FlushThumbs() {
    FlushWriter(Thumbs(), "thumbnails");
    FlushWriter(Views(), "View buffers");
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
    FlushThumbs();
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
