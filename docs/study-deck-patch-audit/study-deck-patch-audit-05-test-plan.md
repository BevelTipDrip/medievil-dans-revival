Part of [study-deck-patch-audit](../study-deck-patch-audit.md) · section 05

## 3. Test plan

Rules: one change per launch, each launch with the user's go, re-read `medievil.ini` before it. Toggle words are
decimal; the file is "W1 W2". `deck.sh env` replaces extra-env.txt, so every `env` line below carries the baseline keys.
**Baseline keys (E1 + stats):** `GOW3_FRAME_STATS=1 GOW3_TOGGLE_FILE=/home/deck/.local/share/medievil-pc/toggles.txt
GOW3_EARLY_FRAME_EOP=1 GOW3_DECODE_PACING=1 GOW3_DECODE_PACING_LEAD=2 GOW3_ARENA_HOST_VISIBLE=0`.

Taken bits: **word 1: all 64 are assigned** (`gow3_toggles.h:25-87`; bits 20-29 are raw motion / upscaler debug
toggles: never set them; bit 31 on Linux switches narrow stages only, `src/runtime_memory.c:1175-1180`). **Word 2:
bits 1-1024 are assigned** (64 reserved); 2048 and up are free. Every bit of both words is an **off-switch** for a
default-on item, except w2:1024 (switches off an opt-in spin, only with `GOW3_STAGE_B_SPIN=1`), w1:524288 (turns on
an alternative path, rescore A2) and w1:32768 / w1:262144 / w1:2^34 (only act when their opt-in env is set).

### 3.1 Live A/Bs (no rebuild; `deck.sh ab "A" "B" 20 4`, ~3 min a pair; summary by state with `deck.sh summary NAME --min-draws 1000`)

| Order | Items (#) | A | B | Read |
|---|---|---|---|---|
| L1 (planned launch, plan-linux-deck.md:1103-1106) | C1 (#35) | `0 0` | `0 16` | "Stage B syscalls" (queries a frame, us each), FPS, stage B busy, HZB age |
| L1 | lean (#36) | `0 0` | `0 32` | "Recorder per frame", wakes, ident-64 wait, fence lag |
| L1 | C5 (#37) | `0 0` | `0 128` | "Readback pre-check" |
| L1 | D4 (#70) | `0 0` | `0 256` | "Region table per frame", game-thread waits |
| L1 | D5 (#71) | `0 0` | `0 512` | the same line, blocked ms |
| L2 (same launch if time allows, else the next) | **screen: barrier / GPU items** #43 + #21 | `0 0` | `2147485696 0` (2^31 + 2048) | FPS (the GPU is near its limit at 67%), "all pass ends", barrier batches. If it moves, split: `2147483648 0`, `2048 0` |
| L2 | **screen: targeted waits** #45 + #46 | `0 0` | `5764607523034234880 0` (2^60 + 2^62) | stage B busy, "blocked: host copies", "WriteData targets ... waited". If B wins, split `1152921504606846976 0` / `4611686018427387904 0` |
| L2 | **screen: copy / record helpers** #22 + #6 (parallel copies) | `0 0` | `4295098368 0` (2^32 + 131072) | stage B busy, "copy threads" blocked % |
| L2 | ring reuse #32 (confirm (a/b) on UMA) | `0 0` | `0 4` | stage A waited %, "Mapped writes" |
| L2, last and short (`20 2`) | fault window #56 | `0 0` | `65536 0` | "Fault handlers ... ms/s", "write faults/s", uploads MB/s; stop if the fault time climbs past ~50 ms/s |

If the user runs with the #4 spin (`GOW3_STAGE_B_SPIN=1`), add 1024 to every second word (A `0 1024`, ...).
Not worth a live test: word-1 bits that only gate stage B memos and caches (#12-20, 23, 24, 26: removing any of them
can only add stage B work); 8192 / 4096 (they disable consumption but leave the workers running, so they do not
measure #3's cost); 2^63 (precise writes ~0/s on the Deck; off would bring back downloads with full waits).

### 3.2 Restart-only (one launch each, against L1's A windows in the same spot)

| Rank | Item (#) | `deck.sh env` (baseline keys + ...) | Expected | Read |
|---|---|---|---|---|
| 1 | **Prep workers** (#3; rescore A4, with the slow-bind caveat) | `GOW3_PREP_WORKERS=3`, then `=2` | -1.5 to +0.7 ms of stage B [inferred] | "Draw preparation" prepared share; **"slow texture binds per 1000 draws": unprepared draw** (the cost side); FPS, stage B busy; `deck.sh threads` (DrawPrep CPU, involuntary switches). If 3 loses, the next idea is the opposite: workers off SCHED_IDLE (nice 10-19, other-threads cut D), which needs a build |
| 2 | **U2 default** (#64) | the baseline keys **without** `GOW3_ARENA_HOST_VISIBLE=0` (= the shipped default), and inside the launch `ab "0 0" "0 8"` (direct writes on / off; bookkeeping stays on in both) | stage B 0 to -0.3 us/draw better with the key = 0 [inferred] | stage B busy vs L1, "Arena writes per frame"; the in-launch pair separates direct writes from bookkeeping. If not better than L1: make the default 0 |
| 3 | **16x AF off** (#85) | `GOW3_FORCE_ANISO=0` | GPU 2-8% [inferred]; FPS gain only where the GPU or the power budget limits | FPS; the user's overlay GPU % and clock, CPU clock (`deck.sh clocks 20`); a screenshot of the graveyard ground. Repeat at 100% render scale (GPU-bound) for the clean number |
| 4 | **E0: OnSubmit back on stage A** (#80) | `GOW3_ONSUBMIT_STAGE_B=0` | stage B busy -1 to -5 points; FPS -2 to +2% [inferred] | stage B busy, "stage A waits ... OnSubmit", ident-64 wait, frame lead |
| 5 | **Lean barriers (b) on RADV** (#42) | `GOW3_DEPTH_SAMPLE_IN_PLACE=0`, then `GOW3_SKIP_READ_BARRIERS=0` | GPU-side, unknown sign | FPS at 100% render scale (GPU-bound), "all pass ends"; `GOW3_GPU_PROFILE=1` per-pass GPU ms if it moves |
| 6 | Copy threads (#6) | `GOW3_COPY_THREADS=1` | +-0.2 ms [inferred] | "blocked: copy threads", stage B busy |
| 7 | Drain sleep re-test after E1 (#81, rescore A8) | `GOW3_DRAIN_SLEEP=1` | -0.5 to +0.5 ms | as rescore A8 |
| 8 | Precise tick / tick rate (#75), only to size the default's cost | ini `present_precise_tick=1` (back it up first) | -2 to -10% FPS [inferred] | FPS, `deck.sh threads` (the vblank thread's CPU). Better: settle "tick = cap = panel refresh" (apu deep dive #3) and make the precise tick default off at <= 8 threads |

Needs a build first: the **texture-set memo layout** (#25): a restart switch for the slot count and, better, a dense key
index (`GOW3_TEXSET_SLOTS`, say). Read "texset" us per draw with `GOW3_SECTIONS=1 GOW3_SLOW_FRAMES=1.4` and the miss
split; pair it with the platform study's M0 dTLB counters on `gow3:DrawRec`.

Expected payoff order (Deck): L1 (planned, Deck-designed defaults) > rank 1 (largest two-sided swing) > the memo
layout build > rank 2 (free if it confirms) > rank 3 > L2 screens > rank 4 > ranks 5-8.

### 3.3 Also worth a PC A/B on the slower machine (5800X3D + 6900XT, Windows, AMD driver)

- **#75 + #77 (spinning, time-critical present threads):** no Reflex on AMD, so the preset falls back to the precise
  limiter with `GOW3_PRESENT_PRIORITY=1`. A/B `present_precise_tick` 1 vs 0 at a cap. Then repeat with the process
  restricted to 8 logical CPUs (`start /affinity FF`). That gives the Deck's thread policy (draw pipe on, 4 prep workers,
  2 copy threads, recorder lean on), but not its L3 or clocks. A run below 8 CPUs switches the draw pipe off: set
  `GOW3_DRAW_PIPE=1` for any affinity test below 8.
- **#42 (b), #43, #21 on an AMD Windows driver:** the same live / env pairs as 3.1 L2 and 3.2 rank 5; a GPU-bound spot
  at 4K.
- **#35 C1 on AMD Windows:** `vkGetSemaphoreCounterValue` may be a kernel call there too [inferred]; the "Stage B
  syscalls" line answers it in one live pair.
- **#36 recorder lean** at 8-CPU affinity (on there automatically); never run on Windows.
- **#85 16x AF** at 4K native on the 6900XT: the clean GPU-cost number for the AF question.
- **Not testable there:** #25 (the memo layout) and #30. The 5800X3D's 96 MB L3 hides them as the 7800X3D does. A
  non-X3D CPU (16-32 MB L3) would show them.
- **Low-core flag #1:** a 6c/6t or 4c/4t CPU runs without the draw pipe (threshold 8). Affinity to 6 CPUs with
  `GOW3_DRAW_PIPE=0` vs `=1` would tell whether the threshold should be 6.
