Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 01

## Executive summary

**When we started** (run 1, 2026-10-18, upstream 1.3.2 `783b25a`, CUSA11227 01.00, RTX 4090 + 7800X3D): at
`4K_native` the menus stopped responding part-way (I1); the frame rate swung between ~120 and ~50 FPS with the GPU
at 70-80% (I2: busy gameplay 51-54 FPS at 4K ultra, 64-70 FPS even at 1080p console); the game crashed now and then in
the NVIDIA driver (C1) or froze on a frame (H1); some shadows were drawn as large black boxes (V1).

**Now** (`lab`, 2026-10-19): the 4K menus work when the game boots at 4K (I1, the user verified). The crash and the
freeze have one cause, fixed (L5: no fault in the 19-minute test session or in any later session the docs record).
The heavy Graveyard view went from ~81 FPS (p99 16.7 ms, `wpr-graveyard`, already with stale readbacks) to
119-127 FPS with p99 8.8-9.8 ms and frame-time stddev 0.34-0.68 ms (T-D2b), through seven measured fixes (R2, R3, V3,
P1, M1, C3, D2). The box shadows are gone (V4). The user, after T-D2b: "Performance and micro-stutter in general are
VASTLY improved. The heavy area is where it's the worst, and even that's fairly acceptable right now."

Caveats on that comparison: the runs used different settings and routes over two days (run 1 was 4K ultra; most later
runs are 4K boot + `console` quality), and T-B1 to T-D2b ran without the 4K boot patch (see "Known corrections").
Each fix below is judged by its own like-for-like test, not by this end-to-end number.

**Upstream moved meanwhile** (`upstream/main` = `d4c9cf4`, 1.3.3-1.3.5). It fixed three of our areas in its own way:
the 4K menu bug (1.3.3, issue #11), the stage A / stage B recording race (1.3.4 / 1.3.5, issues #2 / #12 / #18) and
the 3D-volume rebuilds (1.3.4, the same idea as our V3). That changes the PR plan: V3 is dropped, I1 and L5 must be
re-tested on top of 1.3.5 before they are offered.
