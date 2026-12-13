Part of [plan-linux-deck](../plan-linux-deck.md) · section 57

## Stage A per packet: A1 / A2 / A3 (2026-11-05, built, not run; [impl-stage-a-decode.md](../impl-stage-a-decode.md))

Read from the code against the v3 profile and `data/deck-perdraw-1.log`: stage A costs ~8 us of CPU a draw (76% of a
core, 1,168 draws) against stage B's 6.45 us, so after each drain (2.75 a frame, all compute-queue drains) stage B
waits packet by packet (0.83 ms a frame on the packet ring): the wait is stage A's cost per draw, not batching
(`Commit` publishes each packet at once). The hybrid drain's wake latency (51 us average) exceeds its 2-packet early
wake: `GOW3_DRAIN_WAKE_AHEAD=6` is worth one restart-only launch. R1 already answers the clamp / region lookups;
still per constant-ring copy on Linux: the region table's read lock and a second 13,000-region search
(`runtime_memory_read_backing`), also on the recorder. The libc hotspot is almost certainly memmove (the ring copies,
2.18 MB a frame: the work itself). Built, each opt-in with a live off bit (second word):
**A1** backing copies without the table lock (Linux; `GOW3_BACKING_COPY=1`, 1048576), **A2** pending-write page
filter (`GOW3_PENDING_FILTER=1`, 2097152), **A3** register checksum two words per step (`GOW3_REG_HASH_PAIRED=1`,
4194304; the scanner and workers too), plus `PublishGraphics` skipping an empty map (no switch). All remove work.
Expected: stage A -0.5 to -0.9 ms of CPU a frame, the process -0.7 to -1.3 ms; FPS +0 to +2%. New lines "Stage A cuts
per frame", "Backing copies per frame". Tests: `runtime-test --backing-copies`, `pending-pages-test`,
`stage-a-hash-test` pass (Windows and WSL).

- **Build:** WSL `/root/src/medievil` switched from `deck-lab` `d20f010` to the local branch `stage-a-decode` (the
  code of `5e4e4b6`); `CC=clang CXX=clang++ GOW3_CPU_LEVEL= bash build.sh` (LTO, static, baseline, no warnings) and
  `packaging/linux/appimage.sh` with only its output name changed: **`dist/MediEvil-x86_64-stagea.AppImage`**
  (131,344,888 bytes, sha256 `718990178e7174e6e76a6d4c055b0dcf62a4254b4d638a921bd6c896de83b45e`), `--help` runs; every
  other `dist/` file checked unchanged (sha256). Not deployed.
- **Deck test** (one launch, the user's go): impl doc section 5: `deck.sh deploy /root/src/medievil
  MediEvil-x86_64-stagea.AppImage`, the three variables in extra-env.txt beside the current keys, `deck.sh toggle "0
  0"`, `deck.sh ab "0 0" "0 7340032" 30 5`, then one pair per bit; `deck.sh threads` and power in their own windows;
  look at the picture while toggling 1048576 (A1 carries the constants).

### Round 2 method: a fixed GPU clock for CPU-efficiency A/Bs (the user, 2026-11-05)

With the GPU clock on auto the 15 W controller moves power between GPU and CPU frame to frame: a CPU cut can boost the
cores on one frame and starve the next, and part of the saving becomes GPU clock instead of FPS. The user: test this
round unlocked (raw numbers), then **re-take the candidates with the GPU fixed a little above what the frame needs
(1,200-1,300 MHz, not 1,000)**, so the GPU's share is fixed and CPU savings stay on the CPU as boost. Round 2: a new
baseline at the fixed clock, then thread nice, pool populate, the stage A cuts (A1-A3, live bits) and the particle
single pass. For live-bit tests one launch can cover both clocks: the user changes the clock in the Quick Access Menu
between two `ab` runs and the log is split at that time. Note the clock with every result.

### Round 1 results, GPU clock auto (2026-11-05, ini logging 67% uncapped; launched by the user)

**Caveat (2026-11-07, found by the patch map, logs re-read):** the first live flip of A3 (second word 4194304, in
7340032) left draw preparation dead for the rest of the launch: "Draw preparation" 0 prepared from line 2646 of
`data/deck-stagea-1.log` (= `deck-stagea-1200.log`) to the end, in both states; the scanner is seeded from stage A
only at the first submission or a rebase (`DrawPreparation::BeginSubmission`). Rounds 1 and 2 below compared A1-A3
on / off with no prepared draws on either side. See `research/patches/LANDMINES.md` item 1.

| launch | log | change | FPS median | worst (median of 5 s) | p99 ms | verdict |
|---|---|---|---|---|---|---|
| 1 | deck-particle-1 | particle single pass (live, vs `0 8192`) | 79.4 vs 77.1 | 17.4 / 18.1 | 16.30 / 16.74 | +2.3 FPS, but the torch / floor glitch (also at 60) |
| 2 | deck-nav-1 | `GOW3_NAV_PURGE_NOFENCE=1` | 79.4 | 17.3 | 16.14 | neutral in FPS (main thread; power not measured) |
| 3 | deck-aniso-1 | `GOW3_FORCE_ANISO=0` | 79.3 | 17.1 | 15.98 | neutral (CPU-gated view); 16x stays (the user's choice) |
| 4 | deck-coresched-1 | `GOW3_STAGE_B_CORE_SCHED=1` | **66.4** | **35.4** | 22.79 | **rejected**: the sibling idles, stage A drain waits 2.1 -> 6.9 ms/frame |
| 5 | deck-nice-1 | `GOW3_THREAD_NICE=1` (rtkit: both threads nice -10) | **80.15** | 17.0 | **15.82** | small win (+0.8, sd 1.21): preset candidate |
| 6 | deck-populate-1 | `GOW3_POOL_POPULATE=1` | 78.4 | 17.95 | 16.54 | rejected in the static view: faults 9k -> 437k per 5 s, 537 ms per 5 s populating; motion-test candidate (streaming) |
| 7 | deck-stagea-1 | A1-A3 on vs off (live, `0 7340032`), build `d4145b5-stagea` | 78.1 vs 77.5 | 17.6 / 17.5 | 16.34 / 16.19 | +0.6 FPS (+0.8%), lows equal; A1 4,350 copies/frame without the lock, A2 filter answers 1,400 checks (scans 1,225 -> 0.4) |

Pool prefill dropped: demand faults are only ~1.8k/s. The user (2026-11-05): judge by the 0.1% lows and by pacing in
motion too; still-camera rejects may help in panning / combat. Round 2 (fixed GPU clock) re-takes nice, the stage A
cuts and the particle pass.

### Round 2 results, GPU fixed at 1,200 MHz (2026-11-05 ~20:51-21:06, same launch as stage A 1, log `data/deck-stagea-1200.log`)

The user locked the GPU at 1,200 MHz in the Quick Access Menu after the auto-clock A/B (stage A 1); the log was split
at the lock (the dip windows) and switch windows left out. Medians of 5 s windows (worst = median of the windows'
worst frames; max = the worst window).

| A/B @1,200 MHz | on | off | gain | worst median / max ms | p99 ms |
|---|---|---|---|---|---|
| stage A cuts A1-A3 (`0 0` vs `0 7340032`) | 79.25 | 78.60 | +0.65 | 17.8 / 20.5 vs 18.2 / 22.3 | 16.89 vs 16.96 |
| particle single pass (`0 0` vs `0 8192`) | 80.60 | 77.90 | +2.7 | 17.3 / **18.8** vs 18.5 / **36.0** | 16.20 vs 17.11 |

- The stage A cuts give the same +0.6 as at auto, with slightly better lows. Keep (Deck preset candidates).
- The particle pass also improves the lows (the worst window 36 -> 19 ms), but keeps the torch glitch until the fixed-step
  patch (study-particle-fixed-step.md) is verified.
- The fixed clock did not raise FPS here (79-81 as at auto): this view is CPU-gated either way.
- **Drift within one launch:** the two `0 0` segments at 1,200 MHz differ by 1.35 FPS (79.25 vs 80.60, same state).
  Between-launch results of under ~1.5 FPS (thread nice +0.8, populate -1) are inside that drift: only live A/Bs in one
  launch settle them. Thread nice should become a live switch before it is judged.

### Particle fix 1 (2026-11-05 ~21:10-21:28, build `49291f3-particlefix`, log `data/deck-particlefix-1.log`)

Launched by the user. Settings: stage A 1's plus `GOW3_PARTICLE_SINGLE_FIXED=1` and `GOW3_PARTICLE_FLIP_GUARD=1`; ini
logging (single pass on); GPU clock auto. The log: the patch applied ("GPU particle fixed step in the single pass"),
sim runs 1.00 a frame, 0.00 on the previous run's target; the guard skipped nearly every flip as "without a
simulation" (1,067-1,200 of each 1,200).
- **Visual (the user):** lone torch with the fix (`0 0`): "it's animating now"; guard off (`0 16384`): frozen again;
  Dan's crypt floor with the fix: "That glitch is also gone"; guard off: "Yup, it's back". **The flip guard fixes both
  glitches**: the lost update is a buffer flip without a simulation (study-particle-fixed-step.md's candidate).
- **Performance** (heavy view, `ab "0 0" "0 8192" 30 5`, GPU auto):

| state | n | FPS | draws | stage B | p99 ms | worst median / max ms |
|---|---|---|---|---|---|---|
| `0 0` fix (single pass + guard + fixed-step patch) | 27 | **81.2** | 1,102 | 85.9% | 15.64 | 17.0 / 19.7 |
| `0 8192` stock 1/30 step | 25 | 79.5 | 1,295 | 91.8% | 15.94 | 17.2 / 22.2 |

  +1.7 FPS (+2.1%), -193 draws, stage B -5.9 points, better lows.
- Next: one launch with the guard only (`GOW3_PARTICLE_SINGLE_FIXED` unset). If the torch and the floor are right, the
  fixed-step patch is not needed (it saves nothing measurable and costs flag-8 emitters their look-ahead step). Then
  the Deck preset gets the guard; the PC default stays as it is until regression-tested on `lab`.

### Particle fix 2: the guard alone (2026-11-06, build `49291f3-particlefix`)

Launched by the user. Particle fix 1's settings without `GOW3_PARTICLE_SINGLE_FIXED`. The user: "the torches still
worked"; Dan's crypt floor (same launch, the log: flip guard ready, no fixed-step line): "the crypt floor looks
fine". **The guard alone fixes both glitches**: `GOW3_PARTICLE_SINGLE_FIXED` is not needed and stays off (flag-8
emitters keep their look-ahead step). The Deck preset gets the guard (Deck Optimized preset, Switches).

### Thread nice, live (2026-11-06, build `5ab1a24-nicelive`, logs `data/deck-nicelive-1.log`, `data/deck-nicelive-1400.log`)

Launched by the user. Particle fix 2's settings (guard only, stage A cuts on) plus `GOW3_THREAD_NICE=1`. Stage B and
the vblank thread got nice -10 through rtkit at start (setpriority: Permission denied, RLIMIT_NICE 0). The toggle
file's second word 32768 puts them back at nice 0 live, and clearing it gives -10 again through rtkit. The log shows
both switches. Heavy view, `ab "0 0" "0 32768" 30 5`; medians of each block's non-switch windows.

| GPU clock | state | windows | FPS (block medians) | FPS median | worst median / max ms | sd ms | p99 ms | stage B | stage A wait |
|---|---|---|---|---|---|---|---|---|---|
| auto | nice -10 | 25 | 81.2, 81.7, 81.9, 81.8, 81.9 | 81.7 | 17.0 / 18.4 | 1.24 | 15.63 | 88-90% | 20-26% |
| auto | nice 0 | 25 | 81.5, 81.7, 82.2, 82.1, 82.4 | 82.0 | 16.7 / 19.2 | 1.27 | 15.41 | 91-92% | 28-32% |
| 1,400 MHz | nice -10 | 31 | 77.7, 77.3, 77.7, 78.1, 78.1, 78.0 | **77.8** | **18.4 / 20.4** | **1.82** | **17.38** | 74.6% | 4.4% |
| 1,400 MHz | nice 0 | 25 | 77.2, 76.6, 77.6, 77.6, 77.6 | 77.4 | 19.1 / 21.5 | 1.98 | 17.64 | 74.2% | 5.0% |

- **GPU auto:** neutral; nice 0 is 0.3 FPS ahead, inside the noise. Nice -10 does run the threads sooner (stage B
  busy 2-3 points less, stage A waits about 7 points less), but the frame is set by the GPU and the power cap.
- **GPU fixed at 1,400 MHz** (the user: where the next view starts to lose FPS while static): nice -10 wins every
  block. Each nice 0 block is below both of its nice -10 neighbours. +0.5 FPS (mean 77.82 vs 77.28), worst median
  -0.7 ms, sd 1.82 vs 1.98 (lower in every block), p99 -0.26 ms. The gain is mostly in frame pacing.
- Kept for the Deck preset (with the 1,400 MHz result); a motion test is still worth doing. It is Linux-only: nothing
  changes on Windows.

### Drain wake-ahead 6 vs 2, live (2026-11-06, build `d2f145f-lows`, log `data/deck-wakeahead-1.log`)

Launched by the user. The Deck preset's switches (stage A cuts, flip guard, thread nice) plus
`GOW3_DRAIN_WAKE_AHEAD=6`; the logging ini; GPU fixed at 1,400 MHz. New in this build: second toggle word 8388608 puts
the count back at the default 2 live ("wake N ahead" in the drain line follows it), and each "Frame pacing" line
ends with the window's frame count and slowest 2%, which `deck_summary.py` pools into a state's 1% and 0.1% lows.
Heavy view, `ab "0 0" "0 8388608" 30 5`.

| state | windows | FPS (block medians) | FPS median | low 1% / 0.1% FPS | worst ms | p99 ms | drain wait ms/frame | sleeps/frame |
|---|---|---|---|---|---|---|---|---|
| 6 ahead | 27 | 76.1, 77.0, 76.8, 76.8, 76.8 | 76.8 | 56.5 / 51.8 | 18.7 | 17.74 | 0.63 | 1.66 |
| 2 ahead | 25 | 76.2, 76.2, 76.8, 76.6, 76.4 | 76.5 | 56.6 / 51.0 | 19.1 | 17.64 | 0.62 | 1.50 |

- **Neutral; the default 2 stays.** +0.3 FPS is inside the noise, the lows and p99 match, and stage A's drain wait is
  the same over all windows. The earlier wake does not shorten the wait: stage A wakes before the end more often and
  sleeps again (1.66 vs 1.50 sleeps a frame). The 51 us wake latency is not what stage A waits on.

### Static vs shared GPU library (2026-11-06, build `d2f145f-shared2`, log `data/deck-shared-1.log`)

Launched by the user. `GOW3_STATIC_GPU=OFF` (the runtime loads `libgow3gpu.so` from the AppImage, checked in
`/proc/<pid>/maps`), the Deck preset's switches, the logging ini, GPU fixed at 1,400 MHz, 5 minutes in the heavy view
without toggling. Against wake ahead 1's static build of the same commit (the previous launch):

| build | windows | FPS median | low 1% / 0.1% FPS | worst ms | p99 ms | stage B | HZB hidden |
|---|---|---|---|---|---|---|---|
| shared | 62 | 74.7 | 55.6 / 51.3 | 19.2 | 17.87 | 76.8% | 42,999 |
| static (2 ahead) | 25 | 76.5 | 56.6 / 51.0 | 19.1 | 17.64 | 75.1% | 35,134 |

- **Static stays (it is the default).** -1.8 FPS is past the ~1.5 FPS between-launch noise, stage B is 1.7 points
  busier (calls across the library boundary through the PLT, no LTO across it), and the user saw the shared build
  "more sensitive to camera movement induced drop". The static-view lows match. The camera spot was not identical
  (HZB hidden 43k vs 35k), so the gap is approximate; the direction and the user's motion report agree.

### Two draw-preparation helpers (2026-11-06, build `d2f145f-lows`, log `data/deck-helpers2-1.log`)

Launched by the user. Wake ahead 1's settings without the wake-ahead count, plus `GOW3_PREP_WORKERS=2` (the Deck's
default is 4, half its 8 threads; the log: "draw preparation workers: 2 (+1 scanner, 8 hardware threads)"). The user
moved between views and between GPU auto and 1,400 MHz during the run, and the log does not record the clock, so only
the last 17 windows (the heavy spot of wake ahead 1, 1,142 draws, the clock at 1,400 MHz then) are compared:

| at 1,400 MHz | windows | FPS | low 1% / 0.1% FPS | sd ms | p99 ms | stage B | stage B packet-ring sleeps |
|---|---|---|---|---|---|---|---|
| 2 helpers | 17 | 76.3 | **57.8 / 52.6** | **1.66** | **17.20** | 68.8% | 3.25 ms/frame |
| 4 helpers (wake ahead 1, 2 ahead) | 25 | 76.5 | 56.6 / 51.0 | 1.88 | 17.64 | 75.1% | |

- **The user:** "1400mhz was a little ambitious, the CPU gets starved. However, in 'auto' mode, 2 helpers is worth a
  couple frames." At 1,400 MHz: the same FPS, better pacing and lows (fewer busy threads at the 15 W cap). Not yet
  measured at auto: launch 14 below.
- **The user on the clock range:** the Deck's GPU ceiling is already 1,600 MHz, so a range test uses a ceiling of
  ~1,200-1,300 MHz. A fixed 1,400 MHz in a fixed heavy view still has a lot of frame-time instability: the CPU work
  itself is uneven (perhaps some stages boost high in some frames and cannot in others).
