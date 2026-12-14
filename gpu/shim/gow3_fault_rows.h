// SPDX-License-Identifier: GPL-2.0-or-later
// gow3 fault rows (dev build, with GOW3_FRAME_ROWS; 2026-12-13, issue graveyard-static-jitter): which guest memory the
// game writes into while it is write-tracked. Two companion tables of the frame rows (kept in memory, written at
// exit, gow3_frame_rows.h):
//   -faults.csv  every 8th write-protected page marked CPU-modified by a write fault (RegionManager::
//                CountWriteFaults, the tracker_faults counter: pages, not fault signals; one fault can mark a range):
//                time_ns, page_addr, faults (8: the page marks this row stands for)
//   -images.csv  every image the texture cache registers or unregisters: time_ns, registered (1 / 0), addr, size,
//                width, height, depth, mips, layers, format (vk::Format), tiled
// Lining the fault addresses up with the image list tells texture data (streaming mips written in place) from
// buffers (constants, vertex / skinning data).
//   -uploads.csv one row per game frame, binding site and 16 MB address bin for the buffer cache's uploads of
//                CPU-modified data (BufferCache::SynchronizeMemory): time_ns, site (file id * 100000 + line of the
//                ObtainBuffer caller; the ids are printed once: "Upload rows: file id ..."; 0 = not through
//                ObtainBuffer), bin_addr, written (the binding writes), calls, bound_max (largest bound range),
//                upload_bytes, sampled_pages, unchanged_pages. One 4 KiB page in 8 (by address) is hashed at each
//                upload and compared with its hash at the previous upload: unchanged = the same bytes uploaded
//                again. Release builds: compiled out. Off (no GOW3_FRAME_ROWS): one static
// pointer test per tracked write fault.
#pragma once

#include <array>
#include <atomic>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <mutex>
#include <unordered_map>

#include "gow3_dev_tools.h"
#include "gow3_frame_rows.h"
#include "gow3_toggles.h"

namespace Gow3FaultRows {

inline Gow3FrameRows::Table* FaultTable() {
    static Gow3FrameRows::Table* table = [] {
        if (!Gow3Stats::FrameRowsWanted()) return static_cast<Gow3FrameRows::Table*>(nullptr);
        return Gow3FrameRows::CreateCompanion("faults", {"time_ns", "page_addr", "faults"});
    }();
    return table;
}

inline Gow3FrameRows::Table* ImageTable() {
    static Gow3FrameRows::Table* table = [] {
        if (!Gow3Stats::FrameRowsWanted()) return static_cast<Gow3FrameRows::Table*>(nullptr);
        return Gow3FrameRows::CreateCompanion(
            "images", {"time_ns", "registered", "addr", "size", "width", "height", "depth", "mips", "layers",
                       "format", "tiled"});
    }();
    return table;
}

/// A write fault on a tracked page (the faulting thread, under the region's lock).
inline void NoteFault(std::uint64_t page_addr) {
    if constexpr (!GOW3_DEV_TOOLS) {
        return;
    } else {
        Gow3FrameRows::Table* table = FaultTable();
        if (!table) return;
        static std::atomic<std::uint64_t> faults{0};
        constexpr std::uint64_t Every = 8;
        if ((faults.fetch_add(1, std::memory_order_relaxed) + 1) % Every != 0) return;
        const std::int64_t row[3] = {Gow3FrameRows::NowNs(), static_cast<std::int64_t>(page_addr),
                                     static_cast<std::int64_t>(Every)};
        table->Add(row);
    }
}

/// An image registered (true) or unregistered (false) by the texture cache.
inline void NoteImage(bool registered, std::uint64_t addr, std::uint64_t size, std::uint32_t width,
                      std::uint32_t height, std::uint32_t depth, std::uint32_t mips, std::uint32_t layers,
                      std::uint32_t format, bool tiled) {
    if constexpr (!GOW3_DEV_TOOLS) {
        return;
    } else {
        Gow3FrameRows::Table* table = ImageTable();
        if (!table) return;
        const std::int64_t row[11] = {Gow3FrameRows::NowNs(), registered ? 1 : 0, static_cast<std::int64_t>(addr),
                                      static_cast<std::int64_t>(size), width, height, depth, mips, layers, format,
                                      tiled ? 1 : 0};
        table->Add(row);
    }
}

// ---- Uploads by binding site (stage B and whoever else obtains buffers; one mutex, dev diagnostic) ----
struct UploadSite {
    std::uint64_t site = 0, bound_addr = 0, bound_size = 0;
    bool written = false;
};
inline thread_local UploadSite upload_site{};

inline Gow3FrameRows::Table* UploadTable() {
    static Gow3FrameRows::Table* table = [] {
        // GOW3_UPLOAD_ROWS=1: the page hashing costs stage B time, so it is not on with every frame-rows run.
        const char* env = std::getenv("GOW3_UPLOAD_ROWS");
        if (!Gow3Stats::FrameRowsWanted() || !env || env[0] != '1') {
            return static_cast<Gow3FrameRows::Table*>(nullptr);
        }
        return Gow3FrameRows::CreateCompanion(
            "uploads", {"time_ns", "site", "bin_addr", "written", "calls", "bound_max", "upload_bytes",
                        "sampled_pages", "unchanged_pages"});
    }();
    return table;
}

struct UploadState {
    struct Agg {
        std::uint64_t calls = 0, bound_max = 0, bytes = 0, sampled = 0, unchanged = 0;
    };
    std::mutex mutex;
    std::unordered_map<std::uint64_t, Agg> frame;           // (site, bin, written) -> this frame's sums
    std::unordered_map<std::uint64_t, std::uint64_t> pages; // sampled page -> hash at its last upload
    std::unordered_map<const char*, std::uint64_t> files;   // file name -> id
    std::unordered_map<std::uint64_t, std::array<std::uint64_t, 3>> frame_keys; // key -> site, bin, written
};
inline UploadState& Uploads() {
    static UploadState* state = new UploadState; // never freed
    return *state;
}

/// ObtainBuffer: the binding the following uploads belong to (file / line of its caller).
inline void SetUploadSite(const char* file, std::uint32_t line, std::uint64_t addr, std::uint64_t size,
                          bool written) {
    if constexpr (!GOW3_DEV_TOOLS) {
        return;
    } else {
        if (!UploadTable()) return;
        UploadState& state = Uploads();
        std::uint64_t id;
        {
            std::scoped_lock lock{state.mutex};
            auto [it, fresh] = state.files.try_emplace(file, state.files.size() + 1);
            id = it->second;
            if (fresh) {
                std::printf("Upload rows: file id %llu = %s\n", static_cast<unsigned long long>(id), file);
            }
        }
        upload_site = {id * 100000 + line, addr, size, written};
    }
}
inline void ClearUploadSite() {
    if constexpr (GOW3_DEV_TOOLS) {
        upload_site = {};
    }
}

/// One upload range of CPU-modified guest memory. `read(addr, dst, n)` copies guest bytes (sparse-safe).
template <typename Read>
inline void NoteUpload(std::uint64_t addr, std::uint64_t size, Read&& read) {
    if constexpr (!GOW3_DEV_TOOLS) {
        return;
    } else {
        if (!UploadTable() || size == 0) return;
        UploadState& state = Uploads();
        std::uint64_t sampled = 0, unchanged = 0;
        unsigned char page_bytes[4096];
        const std::uint64_t first = (addr + 4095) & ~std::uint64_t{4095}, end = (addr + size) & ~std::uint64_t{4095};
        std::scoped_lock lock{state.mutex};
        for (std::uint64_t page = first; page < end; page += 4096) {
            if (((page >> 12) & 7) != 0) continue; // one page in 8
            read(page, page_bytes, sizeof(page_bytes));
            std::uint64_t hash = 0xcbf29ce484222325ull; // FNV-1a over 8-byte words
            for (std::size_t i = 0; i < sizeof(page_bytes); i += 8) {
                std::uint64_t word;
                std::memcpy(&word, page_bytes + i, 8);
                hash = (hash ^ word) * 0x100000001b3ull;
            }
            ++sampled;
            auto [it, fresh] = state.pages.try_emplace(page, hash);
            if (!fresh) {
                if (it->second == hash) ++unchanged;
                it->second = hash;
            }
        }
        const UploadSite site = upload_site;
        const std::uint64_t key = (site.site << 24) ^ ((addr >> 24) << 1) ^ (site.written ? 1 : 0);
        auto& agg = state.frame[key];
        ++agg.calls;
        agg.bytes += size;
        agg.sampled += sampled;
        agg.unchanged += unchanged;
        if (site.bound_size > agg.bound_max) agg.bound_max = site.bound_size;
        state.frame_keys[key] = {site.site, (addr >> 24) << 24, site.written ? 1ull : 0ull};
    }
}

/// Once per game frame (stage B at the flip): this frame's sums as rows.
inline void FlushUploads() {
    if constexpr (!GOW3_DEV_TOOLS) {
        return;
    } else {
        Gow3FrameRows::Table* table = UploadTable();
        if (!table) return;
        UploadState& state = Uploads();
        const std::int64_t now = Gow3FrameRows::NowNs();
        std::scoped_lock lock{state.mutex};
        for (const auto& [key, agg] : state.frame) {
            const auto& parts = state.frame_keys[key];
            const std::int64_t row[9] = {now,
                                         static_cast<std::int64_t>(parts[0]),
                                         static_cast<std::int64_t>(parts[1]),
                                         static_cast<std::int64_t>(parts[2]),
                                         static_cast<std::int64_t>(agg.calls),
                                         static_cast<std::int64_t>(agg.bound_max),
                                         static_cast<std::int64_t>(agg.bytes),
                                         static_cast<std::int64_t>(agg.sampled),
                                         static_cast<std::int64_t>(agg.unchanged)};
            table->Add(row);
        }
        state.frame.clear();
        state.frame_keys.clear();
    }
}

} // namespace Gow3FaultRows
