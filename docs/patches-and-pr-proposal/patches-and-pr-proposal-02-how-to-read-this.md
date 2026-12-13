Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 02

## How to read this

- **Confirmed working** = the docs record a named test with a result and/or the user's verdict. Each entry quotes it.
- **Toggle bits**: written as a decimal mask into the file named by `GOW3_TOGGLE_FILE` (re-read every 250 ms,
  `src/runtime_memory.c`); a set bit switches the fix **off** (restores the old path). Bits 32+ are the GPU-side
  `Gow3Toggle` enum in `gpu/shim/gow3_toggles.h`; bits below 32 are runtime-side.
- Logs are in `research/docs/data/` and cited by name; traces and samples are in `C:\Users\Ty\MediEvil\research-data\`.

### Known corrections (from plan-frame-pacing.md)

1. **Live toggles did not take effect in T-U1, T-D1b and T-D2b**: `run-game.ps1` did not set `GOW3_TOGGLE_FILE`, so
   the bit 62 A/B (T-U1), the bit 56 A/B (T-D1b) and the attempted bit 63 A/B (T-D2b) changed nothing. D2's evidence
   is therefore **across runs** (T-D1b vs T-D2b, same spot), not a live A/B. Earlier live A/Bs (T-V3 fog, T-V4,
   T-C3b, T-P2, T-L1) passed the file by `-Env` and did work (their logs show the old path returning).
2. **The 4K boot patch was missing from T-B1 to T-D2b** (logs show only `Native 4K framebuffer pool (512 MB)` in the
   `Patches:` line; I1 came back for the user). Comparisons inside T-B1 ... T-D2b are like for like; comparisons of
   those runs against T-L1 and earlier mix two boot modes.
