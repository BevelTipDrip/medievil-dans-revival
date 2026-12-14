// membench: page-protection and write-fault cost in three memory layouts, and what a protection / fault load at the
// game's rate does to other threads of the process. No game needed. (2026-12-14, issue graveyard-static-jitter.)
//
// Layouts
//   private   VirtualAlloc, read-write
//   section   a pagefile-backed section created read-write, one view
//   runtime   as the MediEvil runtime maps guest memory: a 6 GB section created PAGE_EXECUTE_READWRITE | SEC_COMMIT,
//             one whole "backing" view, and the tracked memory as many separate views that replace parts of a large
//             placeholder reservation (VirtualAlloc2 + MapViewOfFile3)
// Tests per layout
//   1  VirtualProtect read-only / read-write, by range size
//   2  write-fault round trip: the vectored handler makes 1 page, or a 64-page window, writable again
//   3  one "frame" of the runtime's pattern: 11 calls protect 128 pages each (1,408 pages), then every page is
//      written once (handler opens 64-page windows)
//   4  six other threads, idle against the same pattern at 237 frames a second and against it unthrottled:
//      "compute" (arithmetic only), "walk" (random reads over 256 MB of its own), "reader" (reads the tracked pages)
#define WIN32_LEAN_AND_MEAN
#include <windows.h>
#include <memoryapi.h>
#include <stdint.h>
#include <stdio.h>
#include <string.h>

static LARGE_INTEGER freq;
static double now_us(void) { LARGE_INTEGER t; QueryPerformanceCounter(&t); return t.QuadPart * 1e6 / freq.QuadPart; }

enum { PAGE = 4096, VIEWS = 64, VIEW_PAGES = 4096 };      // 64 views of 16 MB = 1 GB tracked
static uint8_t *views[VIEWS]; static int nviews; static SIZE_T view_bytes;
static uint8_t *lo, *hi;                                    // address span of the tracked views
static volatile LONG64 faults;
static int window_pages = 1;

static LONG CALLBACK on_fault(EXCEPTION_POINTERS *e) {
    EXCEPTION_RECORD *r = e->ExceptionRecord;
    if (r->ExceptionCode != EXCEPTION_ACCESS_VIOLATION || r->NumberParameters < 2) return EXCEPTION_CONTINUE_SEARCH;
    uint8_t *addr = (uint8_t *)r->ExceptionInformation[1];
    if (addr < lo || addr >= hi) return EXCEPTION_CONTINUE_SEARCH;
    // The window is aligned inside the view that holds the address (a view's base is only 64 KiB aligned).
    uint8_t *base = NULL;
    for (int v = 0; v < nviews; ++v) if (addr >= views[v] && addr < views[v] + view_bytes) base = views[v];
    if (!base) return EXCEPTION_CONTINUE_SEARCH;
    const SIZE_T span = (SIZE_T)window_pages * PAGE;
    uint8_t *start = base + ((SIZE_T)(addr - base) & ~(span - 1));
    DWORD old;
    if (!VirtualProtect(start, span, PAGE_READWRITE, &old)) return EXCEPTION_CONTINUE_SEARCH;
    InterlockedIncrement64(&faults);
    return EXCEPTION_CONTINUE_EXECUTION;
}

static int map_private(void) {
    nviews = 1; view_bytes = (SIZE_T)VIEWS * VIEW_PAGES * PAGE;
    views[0] = VirtualAlloc(NULL, view_bytes, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE);
    return views[0] != NULL;
}
static int map_section(void) {
    nviews = 1; view_bytes = (SIZE_T)VIEWS * VIEW_PAGES * PAGE;
    HANDLE s = CreateFileMappingW(INVALID_HANDLE_VALUE, NULL, PAGE_READWRITE, (DWORD)(view_bytes >> 32), (DWORD)view_bytes, NULL);
    views[0] = s ? MapViewOfFile(s, FILE_MAP_ALL_ACCESS, 0, 0, view_bytes) : NULL;
    return views[0] != NULL;
}
static int map_runtime(void) {
    const ULONG64 bytes = 6ull << 30;
    HANDLE s = CreateFileMapping2(INVALID_HANDLE_VALUE, NULL, FILE_MAP_ALL_ACCESS, PAGE_EXECUTE_READWRITE, SEC_COMMIT,
                                  bytes, NULL, NULL, 0);
    if (!s) { printf("  CreateFileMapping2 failed %lu\n", GetLastError()); return 0; }
    void *backing = MapViewOfFile3(s, GetCurrentProcess(), NULL, 0, bytes, 0, PAGE_READWRITE, NULL, 0);
    if (!backing) { printf("  backing view failed %lu\n", GetLastError()); return 0; }
    const SIZE_T reserve = 64ull << 30, one = (SIZE_T)VIEW_PAGES * PAGE, gap = 16ull << 20;
    uint8_t *base = VirtualAlloc2(NULL, NULL, reserve, MEM_RESERVE | MEM_RESERVE_PLACEHOLDER, PAGE_NOACCESS, NULL, 0);
    if (!base) { printf("  placeholder failed %lu\n", GetLastError()); return 0; }
    nviews = VIEWS; view_bytes = one;
    for (int i = 0; i < VIEWS; ++i) {
        uint8_t *at = base + (SIZE_T)i * (one + gap) + gap;
        // Split the placeholder so that [at, at + one) is its own placeholder, then replace it with a view.
        if (!VirtualFree(at, one, MEM_RELEASE | MEM_PRESERVE_PLACEHOLDER)) { printf("  split failed %lu\n", GetLastError()); return 0; }
        views[i] = MapViewOfFile3(s, GetCurrentProcess(), at, (ULONG64)i * one, one, MEM_REPLACE_PLACEHOLDER, PAGE_READWRITE, NULL, 0);
        if (!views[i]) { printf("  view %d failed %lu\n", i, GetLastError()); return 0; }
    }
    return 1;
}
static void touch_all(void) {
    lo = views[0]; hi = views[0] + view_bytes;
    for (int v = 0; v < nviews; ++v) {
        if (views[v] < lo) lo = views[v];
        if (views[v] + view_bytes > hi) hi = views[v] + view_bytes;
        for (SIZE_T i = 0; i < view_bytes; i += PAGE) views[v][i] = 1;
    }
}
// Page `p` of the tracked memory (the layouts differ in how many views it is spread over).
static uint8_t *page_at(SIZE_T p) {
    const SIZE_T per = view_bytes / PAGE;
    return views[(p / per) % nviews] + (p % per) * PAGE;
}

// One frame of the runtime's pattern; `frame` moves the ranges so they are not always the same pages.
static void one_frame(unsigned frame) {
    DWORD old;
    for (int c = 0; c < 11; ++c) {
        SIZE_T p = ((SIZE_T)frame * 37 + (SIZE_T)c * 5000) % (16384 - 128);
        p &= ~(SIZE_T)127;
        VirtualProtect(page_at(p), 128 * PAGE, PAGE_READONLY, &old);
    }
    for (int c = 0; c < 11; ++c) {
        SIZE_T p = ((SIZE_T)frame * 37 + (SIZE_T)c * 5000) % (16384 - 128);
        p &= ~(SIZE_T)127;
        uint8_t *a = page_at(p);
        for (int i = 0; i < 128; ++i) a[(SIZE_T)i * PAGE] = (uint8_t)frame;
    }
}

enum { W_COMPUTE, W_WALK, W_READER, W_KINDS };
static const char *kind_name[W_KINDS] = {"compute", "walk", "reader"};
static volatile LONG stop_workers, workers_go;
typedef struct { int kind; volatile LONG64 work; } Worker;
static DWORD WINAPI worker(void *arg) {
    Worker *w = arg;
    const SIZE_T n = 256u << 20;
    uint8_t *own = w->kind == W_WALK ? VirtualAlloc(NULL, n, MEM_COMMIT | MEM_RESERVE, PAGE_READWRITE) : NULL;
    if (own) for (SIZE_T i = 0; i < n; i += PAGE) own[i] = 1;
    uint64_t x = 88172645463325252ull + (uint64_t)(uintptr_t)w; volatile uint64_t sink = 0;
    while (!stop_workers) {
        if (!workers_go) { Sleep(0); continue; }
        uint64_t s = 0;
        for (int i = 0; i < 20000; ++i) {
            x ^= x << 13; x ^= x >> 7; x ^= x << 17;
            if (w->kind == W_COMPUTE) s += x * 2654435761u;
            else if (w->kind == W_WALK) s += own[(x % (n / PAGE)) * PAGE + (x & 4095 & ~63u)];
            else s += *(volatile uint8_t *)(page_at(x % 16384) + 2048);   // read-only access to tracked pages
        }
        sink += s; InterlockedIncrement64(&w->work);
    }
    return 0;
}

static void measure(Worker *ws, int n, double seconds, int mode, double out[W_KINDS], double *frames_per_s, double *faults_per_s) {
    for (int i = 0; i < n; ++i) ws[i].work = 0;
    faults = 0; workers_go = 1;
    const double t0 = now_us(), t1 = t0 + seconds * 1e6; unsigned frame = 0; double next = t0;
    while (now_us() < t1) {
        if (mode == 0) { Sleep(1); continue; }
        one_frame(frame++);
        if (mode == 1) { next += 1e6 / 237.0; while (now_us() < next) YieldProcessor(); }
    }
    workers_go = 0;
    const double el = (now_us() - t0) / 1e6;
    double sum[W_KINDS] = {0}; int cnt[W_KINDS] = {0};
    for (int i = 0; i < n; ++i) { sum[ws[i].kind] += ws[i].work / el; cnt[ws[i].kind]++; }
    for (int k = 0; k < W_KINDS; ++k) out[k] = cnt[k] ? sum[k] / cnt[k] : 0;
    *frames_per_s = frame / el; *faults_per_s = faults / el;
    DWORD old; for (int v = 0; v < nviews; ++v) VirtualProtect(views[v], view_bytes, PAGE_READWRITE, &old);
    Sleep(100);
}

static void run_layout(const char *name) {
    printf("\n== layout: %s (%d view%s)\n", name, nviews, nviews == 1 ? "" : "s");
    touch_all();
    DWORD old;
    // 1
    for (int pages = 1; pages <= 1024; pages *= 32) {
        const int calls = 20000; double t0 = now_us();
        for (int i = 0; i < calls; ++i)
            VirtualProtect(page_at(((SIZE_T)(i % 8) * 2048) & ~(SIZE_T)(pages - 1)), (SIZE_T)pages * PAGE,
                           (i & 1) ? PAGE_READWRITE : PAGE_READONLY, &old);
        const double us = (now_us() - t0) / calls;
        for (int v = 0; v < nviews; ++v) VirtualProtect(views[v], view_bytes, PAGE_READWRITE, &old);
        printf("  1 VirtualProtect %4d page(s): %7.2f us a call, %6.3f us a page\n", pages, us, us / pages);
    }
    // 2
    for (int w = 1; w <= 64; w *= 64) {
        window_pages = w; double best = 1e9, sum = 0; const int rounds = 20; const SIZE_T pages = 4096;
        for (int r = 0; r < rounds; ++r) {
            VirtualProtect(page_at(0), pages * PAGE, PAGE_READONLY, &old);
            faults = 0; double t0 = now_us();
            for (SIZE_T p = 0; p < pages; ++p) page_at(0)[p * PAGE] = (uint8_t)r;
            const double el = now_us() - t0, us = el / (double)faults;
            sum += us; if (us < best) best = us;
        }
        printf("  2 write fault, handler opens %2d page(s): %6.2f us a fault mean, %6.2f best\n", w, sum / rounds, best);
    }
    // 3
    window_pages = 64;
    { const int frames = 3000; faults = 0; double t0 = now_us();
      for (int f = 0; f < frames; ++f) one_frame((unsigned)f);
      const double us = (now_us() - t0) / frames;
      printf("  3 one frame of the pattern (11 protect calls, 1,408 pages, %.1f faults): %7.1f us\n", (double)faults / frames, us); }
    for (int v = 0; v < nviews; ++v) VirtualProtect(views[v], view_bytes, PAGE_READWRITE, &old);
    // 4
    enum { N = 6 }; Worker ws[N]; HANDLE th[N];
    stop_workers = 0; workers_go = 0;
    for (int i = 0; i < N; ++i) { ws[i].kind = i % W_KINDS; ws[i].work = 0; th[i] = CreateThread(NULL, 0, worker, &ws[i], 0, NULL); }
    Sleep(1500);
    double idle[W_KINDS], paced[W_KINDS], full[W_KINDS], idle2[W_KINDS], fr, fa, fr2, fa2, d0, d1;
    measure(ws, N, 3.0, 0, idle, &d0, &d1);
    measure(ws, N, 3.0, 1, paced, &fr, &fa);
    measure(ws, N, 3.0, 2, full, &fr2, &fa2);
    measure(ws, N, 3.0, 0, idle2, &d0, &d1);
    stop_workers = 1; WaitForMultipleObjects(N, th, TRUE, INFINITE);
    printf("  4 other threads' throughput against idle: pattern at %.0f frames/s (%.0f faults/s) | unthrottled, %.0f frames/s (%.0f faults/s)\n", fr, fa, fr2, fa2);
    for (int k = 0; k < W_KINDS; ++k) {
        const double b = (idle[k] + idle2[k]) / 2;
        printf("      %-8s %+6.1f%% | %+6.1f%%   (idle drift %+.1f%%)\n", kind_name[k], 100 * (paced[k] / b - 1), 100 * (full[k] / b - 1), 100 * (idle2[k] / idle[k] - 1));
    }
}

int main(int argc, char **argv) {
    QueryPerformanceFrequency(&freq);
    setvbuf(stdout, NULL, _IONBF, 0);
    AddVectoredExceptionHandler(1, on_fault);
    SetThreadPriority(GetCurrentThread(), THREAD_PRIORITY_ABOVE_NORMAL);
    const char *only = argc > 1 ? argv[1] : "";
    if ((!*only || !strcmp(only, "private")) && map_private()) run_layout("private");
    if ((!*only || !strcmp(only, "section")) && map_section()) run_layout("section, read-write");
    if ((!*only || !strcmp(only, "runtime")) && map_runtime()) run_layout("runtime-like (executable 6 GB section, placeholder views, backing view)");
    return 0;
}
