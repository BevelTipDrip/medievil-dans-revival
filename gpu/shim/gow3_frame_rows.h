// SPDX-License-Identifier: GPL-2.0-or-later
// gow3 per-frame diagnostic tables (dev build), kept in memory and written once at exit, the way
// the flip trace is (gow3_flip_trace.h). Printing reports while the game ran (every 5 s, or a
// line per slow frame) put its own stalls into the frames being measured: the flip trace cost ~3%
// FPS and spikes every few seconds while it wrote as it went, ~0 once it kept its rows in memory;
// the 5 s reports gave a 7-9 ms frame each (2026-12-12). A table is a fixed list of integer
// columns, one row per Add(); Write() puts them in a CSV:
//   # start_ns,<the flip trace's start, steady_clock ns>
//   # wall_ns,<Unix time ns>,<ns since start>
//   <column>,<column>,...
//   <row>
// Times in rows are ns since that start (Gow3FlipTrace::Start()), so rows line up with the flip
// trace and, through the wall row, with an ETW / WPR capture. Every table is written from the
// window-close exit (gow3gpu.cpp, std::_Exit), atexit (the game's exit()) and the Windows crash
// handler (gow3gpu_flip_trace_write); a process killed from outside writes nothing.
// Memory: 8 bytes per column per row, allocated 16,384 rows at a time.
#pragma once

#include "gow3_flip_trace.h"

#include <chrono>
#include <cstdint>
#include <cstdio>
#include <cstdlib>
#include <memory>
#include <mutex>
#include <string>
#include <thread>
#include <utility>
#include <vector>

namespace Gow3FrameRows {
inline void WriteAll();

class Table {
public:
    Table(std::string path_, std::vector<std::string> columns_)
        : path{std::move(path_)}, columns{std::move(columns_)} {
        const auto ns = [](auto d) {
            return static_cast<long long>(std::chrono::duration_cast<std::chrono::nanoseconds>(d).count());
        };
        start_ns = ns(Gow3FlipTrace::Start().time_since_epoch());
        // As the flip trace: the wall clock at a known trace time, between two steady clock reads.
        const auto before = std::chrono::steady_clock::now();
        const auto wall = std::chrono::system_clock::now();
        const auto after = std::chrono::steady_clock::now();
        wall_ns = ns(wall.time_since_epoch());
        wall_at_ns = ns(before - Gow3FlipTrace::Start() + (after - before) / 2);
        chunks.reserve(1024);
    }
    std::size_t Width() const {
        return columns.size();
    }
    /// One row: Width() values.
    void Add(const std::int64_t* values) {
        const std::size_t width = columns.size();
        std::scoped_lock lock{mutex};
        if (used == kRows) {
            chunks.emplace_back(new std::int64_t[kRows * width]);
            used = 0;
        }
        std::int64_t* row = chunks.back().get() + used * width;
        for (std::size_t i = 0; i < width; ++i) {
            row[i] = values[i];
        }
        ++used;
    }
    /// Writes the file once (later calls do nothing).
    void Write() {
        // From a crash handler the faulting thread may hold the lock: give up after ~200 ms.
        std::unique_lock lock{mutex, std::defer_lock};
        for (int tries = 0; !lock.try_lock(); ++tries) {
            if (tries == 200) {
                std::fprintf(stderr, "Frame rows: %s not written (busy)\n", path.c_str());
                return;
            }
            std::this_thread::sleep_for(std::chrono::milliseconds(1));
        }
        if (written) return;
        written = true;
        std::FILE* f = std::fopen(path.c_str(), "w");
        if (!f) {
            std::fprintf(stderr, "Frame rows: cannot write %s\n", path.c_str());
            return;
        }
        std::setvbuf(f, nullptr, _IOFBF, 1 << 20);
        std::fprintf(f, "# start_ns,%lld\n# wall_ns,%lld,%lld\n", start_ns, wall_ns, wall_at_ns);
        for (std::size_t i = 0; i < columns.size(); ++i) {
            std::fputs(columns[i].c_str(), f);
            std::fputc(i + 1 == columns.size() ? '\n' : ',', f);
        }
        const std::size_t width = columns.size();
        std::size_t rows = 0;
        for (std::size_t c = 0; c < chunks.size(); ++c) {
            const std::size_t n = c + 1 == chunks.size() ? used : kRows;
            for (std::size_t r = 0; r < n; ++r) {
                const std::int64_t* row = chunks[c].get() + r * width;
                for (std::size_t i = 0; i < width; ++i) {
                    std::fprintf(f, i + 1 == width ? "%lld\n" : "%lld,", static_cast<long long>(row[i]));
                }
            }
            rows += n;
        }
        std::fclose(f);
        std::printf("Frame rows: %zu rows written to %s\n", rows, path.c_str());
        std::fflush(stdout);
    }

private:
    static constexpr std::size_t kRows = 16384; // rows per chunk
    std::string path;
    std::vector<std::string> columns;
    long long start_ns = 0, wall_ns = 0, wall_at_ns = 0;
    std::mutex mutex;
    std::vector<std::unique_ptr<std::int64_t[]>> chunks;
    std::size_t used = kRows; // rows used in the last chunk
    bool written = false;
};

struct Registry {
    std::mutex mutex;
    std::vector<Table*> tables;
};
inline Registry& Tables() {
    static Registry* registry = new Registry; // never freed: written at exit
    return *registry;
}

/// A new table, written by WriteAll() (never freed: rows may arrive until the process ends).
inline Table* Create(std::string path, std::vector<std::string> columns) {
    auto* table = new Table(std::move(path), std::move(columns));
    Registry& registry = Tables();
    std::scoped_lock lock{registry.mutex};
    if (registry.tables.empty()) {
        std::atexit([] { WriteAll(); });
    }
    registry.tables.push_back(table);
    return table;
}

/// A table written beside the GOW3_FRAME_ROWS file: <file without .csv>-<suffix>.csv. Callers check
/// Gow3Stats::FrameRowsWanted() first.
inline Table* CreateCompanion(const char* suffix, std::vector<std::string> columns) {
    std::string path = std::getenv("GOW3_FRAME_ROWS");
    if (path.size() > 4 && path.compare(path.size() - 4, 4, ".csv") == 0) {
        path.resize(path.size() - 4);
    }
    path += '-';
    path += suffix;
    path += ".csv";
    return Create(std::move(path), std::move(columns));
}

inline void WriteAll() {
    Registry& registry = Tables();
    std::unique_lock lock{registry.mutex, std::defer_lock};
    for (int tries = 0; !lock.try_lock(); ++tries) {
        if (tries == 200) return;
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    for (Table* table : registry.tables) {
        table->Write();
    }
}

/// ns since the flip trace's start (the time column of every table).
inline std::int64_t NowNs() {
    return std::chrono::duration_cast<std::chrono::nanoseconds>(std::chrono::steady_clock::now() -
                                                                Gow3FlipTrace::Start())
        .count();
}
} // namespace Gow3FrameRows
