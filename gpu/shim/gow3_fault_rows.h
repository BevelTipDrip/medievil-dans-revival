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
// buffers (constants, vertex / skinning data). Release builds: compiled out. Off (no GOW3_FRAME_ROWS): one static
// pointer test per tracked write fault.
#pragma once

#include <atomic>
#include <cstdint>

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

} // namespace Gow3FaultRows
