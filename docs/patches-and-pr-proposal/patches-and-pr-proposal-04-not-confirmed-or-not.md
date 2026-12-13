Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 04

## 2. Not confirmed, or not a fix

### Kept, but no measured gain

| ID | What | Commit | Switch | Why no gain is recorded |
|---|---|---|---|---|
| B1 | Targeted host-copy waits: `WRITE_DATA` waits only for copies reading its range (Bloodborne #1, from its `daa7165`) | `a2a81fe` | bit 62 | T-B1 (`t-b1-targeted-waits.log`): 1 of ~115-123 waits per frame skipped; WRITE_DATA is not where MediEvil's waits are. The T-U1 bit 62 A/B never took effect (correction 1). The user saw longer spikes in T-B1 (as with P2); the log has no spike-length measure. Unresolved. |
| D1 | Guest unmaps drop GPU-written buffer data instead of downloading it | in `057afc6` (mixed with diagnostics) | bit 56 | T-D1b: "unmaps discarded 0.0"; the path never ran. Correct and free, nothing measured. |

### Opt-in or partial

| ID | What | Commit | Switch | State |
|---|---|---|---|---|
| P2 | Skip the end-of-pipe host-copy wait when there is no readback work | `060743e`, made opt-in in `e385484` | `GOW3_IDLE_EOP_SKIP=1`, bit 60 | T-P2 (`t-p2-eopskip.log`): ~+2% in the heavy view, but the user: "stutter amplitude much higher" (worst frames 29-42 ms vs ≤ 19 ms). Off by default. Re-test after C3 (the spikes it deepened were C3's torch uploads) never done. |
| L1-dump | Minidump on a fatal fault, with fallback dump types | `b01661e`, `5247265` | `GOW3_CRASH_DUMP=0` / `=full` | On by default. Injected-fault test passed (193 MB dump opens in cdb). The one real crash since (`i2-profile-4k-2.log`) made the first version fail (`0x80070057`); the fallback was added after and has not seen a real crash. Draft record: [pr-crash-dump.md](../pr-crash-dump.md). |
| UE4 cvars | `GOW3_UE4_CVARS="name=value;…"` through the override pak | `b2f9d26` | opt-in | A tool. Used for R4a (rejected) and S1 / S2. |
| S2 | Larger UE4 memory / streaming pool for 4K (`GOW3_DMEM_MB=7104`, `r.GarlicHeapSizeMB=4600`, `r.Streaming.PoolSize=1600`) | test script only (`168ba15`) | `run-game.ps1 -Ps4Memory` | T-S2 (`t-s2-pool.log`), the user: small pans no longer re-trigger the stutter, larger pans still do. Lives only in `run-game.ps1`; sizing the pool with the render resolution in `run.py` / `ue4_override.py` is not done. |

### Reverted or rejected

| ID | What | Commits | Why |
|---|---|---|---|
| L4 | Re-kick chunks while waiting for host copies | `684cd8f`, reverted `a07f709` | Symptom fix for H1; under the race it could turn the freeze into the crash; L5 removed the cause. |
| R1 | Skip the EOP host-copy wait in stale-readback mode | `e384aa1`, reverted `6b86c75` | Stage B -20% but no FPS gain (R1 A/B), and it caused V2 (torches as black flickering boxes; bisect V2a / V2b). Do not retry. |
| L1 | Region caches valid per 16 MiB bucket | `0705e49`, reverted `bc60b8b` | T-L1 (`t-l1-buckets.log`): live A/B 123-125 vs 120-126 FPS, the user: "roughly the same". |
| R4a | `r.NumBufferedOcclusionQueries=2` | config only | `r4a-occlusion2.log`: spin fell, heavy view 94 → 75 FPS. Rejected. |
| F1 | Frames queued 2 | not built | Declined by the user ("buffering extra frames isn't going to get us what we need"). |

### Diagnostics only (no behaviour change unless their switch is set)

| Switch / output | Commits | Upstream value |
|---|---|---|
| `GOW3_SAMPLE_FILE` also samples `gow3:VkRecorder` | `151dadb` | small, harmless; could go with a diagnostics PR |
| `GOW3_WAIT_SITES=1`: every guest wait / sleep / yield per call site, incl. event queues | `9f088f1`, `9380965`, `a2cb3a3`, `ff78bdf` | useful, but touches the pthread layer hot paths; lab only unless asked |
| `GOW3_TEXCACHE_STATS=1`: per 5 s cache activity, expands, re-creations, re-uploads | `c4c74f6`, `4035556`, `9a3127a`, part of `e385484` | overlaps upstream's new `GOW3_IMAGE_STATS` (1.3.4): lab only |
| `GOW3_HOST_MAP_STATS=1`: host map / unmap / protect calls and slow ones | `2618b9c` | lab only |
| `GOW3_PERF_DIAG=1`: host-copy waits by caller, render passes ended by caller, write-fault downloads by site | `338e0a0`, `fde3624`, `537d86e` | lab only |
| `GOW3_SLOW_FRAMES=<x>`: what slow frames did vs samples | `7d3d288` | lab only |
| Frame stats: longest run of slow frames; image / buffer upload MB/s; downloads by cause | `90d7604`, `55146e6`, part of `057afc6` | small additions to the existing pacing line; could be offered later, gated |
| AvPlayer call trace | `6fd8e15` | lab only; found the intro-movie bug below |
| `GOW3_RENDERDOC` in `run.py` (run under `renderdoccmd capture`) | `d560f43` | small dev convenience; optional |

### Findings worth reporting upstream as issues (no fix on `lab`)

- **The intro movie keeps decoding into gameplay** (fixed on `lab`, T-M1: suspended at the level change, `src/level_hook.h`): `gameintro.mp4` is started at ~19 s and never stopped or closed
  (T-U1 `t-u1-uploads.log`); its NV12 frames are decoded and uploaded at 30/s for ~200 s (~85% of all texture
  re-upload bytes, ~90 MiB/s), well into gameplay. `AvPlayerSource::Stop` logs "already stopped" at start.
- **Occlusion queries are always "visible"** (`liverpool.cpp:1129`, synthetic ZPASS counts): UE4 draws everything in
  the frustum, and its render thread spin-waits (`Sleep(0)`, ~1.3 M calls/s) until stage A has decoded the queries.
  Real query results are a larger item.
- **S1**: two silent exits with code 5 at boot in ~40 launches (`t-r23.log`, `t-d1-unmap-discard.log`); cause unknown.
- Multi-second "hitches" with no GPU work are the Load Game dialog (the game presents nothing while the port's
  SaveDataDialog is open), not gameplay stalls.
