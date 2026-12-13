Part of [study-fork-spacepepperoni](../study-fork-spacepepperoni.md) · section 03

## 2. Steam Deck performance

Upstream reports: 7-13 FPS under Proton and 13-18 FPS with the native AppImage in the graveyard (plan-linux-deck.md
1.5). The user saw a video of this fork near a stable 30 FPS. Their messages give these causes, in order of likely
size [msg, with my ranking inferred]:

| # | Change | Their numbers | `lab` |
|---|---|---|---|
| 1 | **Settings**: 30 FPS cap, 720p scene in 1080p output, Low preset with `r.TiledDeferredShading=0`, preshadows off, view distance 1 | Mausoleum 21-23 to 30 with tiled deferred off; Dan's Crypt held 30 at the 720p scene | Not there yet. Our presets are upstream's plus our PC cvars. Our console preset adds `r.DBuffer=0` + `r.EarlyZPass=1` (no forced prepass) and HZB occlusion through the remap, which cut ~600 and ~300-650 draws a frame on the PC. They have neither, so `lab` should need fewer draws than their build at the same settings [inferred] |
| 2 | **Native, not Proton** | upstream: 13-18 vs 7-13 | Our Deck run 1 was Proton. Native `lab` is untested (plan S3-S5) |
| 3 | **Ring and stream sizes, ring `Retire`** | Pumpkin Gorge: GPU thread ~72% in the semaphore ioctl, draw recording ~36% in `Reserve`, GPU idle ~40% | Ring 96 MiB (configurable) with ring reuse (BAR writes -81% on the PC), stream 128 MiB with S2. Probably fills less often [inferred]. Test with the pressure line before resizing |
| 4 | **Host-copy waits at fences** (`a08d0b0`, `094b727`, `81442ce`, `d82d86c`) | GPU thread blocked 17-24% to 1.8% (Uncharted on the Deck) | E1 and W2 cover the graphics-queue fences. **Compute queues still drain and wait inline**: port `d82d86c` |
| 5 | **Buffer download waits** (mapped arenas, deferred merges) | One small CPU-written block every third frame cost a whole GPU frame (~35 ms, 18-19 FPS) | D3 waits only for the write's own submission and copies on the readback queue (a compute-only family, present on RADV); twins avoid the wait for small pages; D2 removes most downloads. Measure downloads/s on the Deck before taking theirs |
| 6 | **Volume views with `image2DViewOf3D` alone** | ~37 MB of copies a frame in the Mausoleum | V3 serves render targets without the extension. Storage use not covered; check expands on the Deck |
| 7 | **Region-table lock and pool mapping on Linux** (`bb9841f`, `45390a5`, `ad7123c`, `def86f9`, `954df48`, `029ee2a`) | graveyard heavy 58 to ~87 FPS in steps, at 1440p ultra (likely their desktop, cherry-picked) | R3 and lock-free reads cover the reader side. **Linux-only parts missing**: mmap outside the lock (or our L2 keep-views), thread-id cache, TLS model |
| 8 | **`DrawPipe::Drain` sleeping**, VO label wait without drain | upstream #30: 15% in `sched_yield` | Missing; port |
| 9 | Lean barriers (a) | ~36,000 of ~47,000 pass breaks per 5 s | **Have**. Their (b) was reverted for a hang; **ours keeps (b) on**: test it first on the Deck |

What `lab` does that they do not, and that should matter on a 4-core Deck [inferred]:
- the HZB occlusion remap (fewer draws);
- no forced depth prepass;
- the stream-class table;
- texture-set memo by region stamps;
- bulk descriptor copy and sampler memo (stage B per draw);
- parked render targets;
- new images undefined (fewer uploads);
- M1 keep-views. Under Proton this Windows code path is active; natively it is not.

And one thing that costs us CPU there: the precise vblank tick spins up to 700 µs of each period (plan L1).
`deck-proton-1.log` shows a 120 Hz tick with spin 700 µs, about 8% of one core. At the 960 Hz default it would be
about two thirds of one core.
