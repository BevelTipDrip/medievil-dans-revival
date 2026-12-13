Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 05

## Run 3 (2026-10-18 ~02:36-02:42, the user, from the launcher)

- Same settings as run 2 (`native`, `console`), launched from the launcher, so **no validation** (no VUID / validation
  lines in the log; `run-game.ps1` was not used). Same cutscene / level load as the run 2 crash: **no crash.** The user:
  the crash may have needed a shader compiling at that moment; non-deterministic. → C1 not reproduced (C1b done).
- **I1: the user confirmed the menus work at `native`** → H1a holds: the live `r.SetRes` change (4K_native) breaks
  menu navigation. The user's display is 4K, so the fix is needed (directions above).
- Performance (the user: "quite poor"). Log [data/run3-native-2026-10-18.log](../data/run3-native-2026-10-18.log),
  series [data/run3-native-2026-10-18-series.txt](../data/run3-native-2026-10-18-series.txt):

  | | Run 1 (4K_native, ultra) | Run 3 (native 1080p, console) |
  |---|---|---|
  | Busy gameplay, ~3100-3900 draws/frame | 51-54 FPS | 64-70 FPS |
  | Light scenes, ~250-700 draws/frame | 108-126 FPS | 180-240 FPS |
  | Stage B busy when busy | 94-97% | 84-97% |

  Dropping from 4K ultra to 1080p console barely moves busy gameplay: **confirms I2 is CPU-side and scales with draw
  count, not resolution or quality.** In run 3's busiest seconds (s 57-60, ~3100 draws/frame, 15 ms median) stage B
  is 83-85% busy and stage A waits only 22-24%: neither GPU-side thread is fully saturated there, so the game's own
  CPU threads (or the write-fault cost) may share the limit. The sampling profile has to cover the game's threads too.
  Also 390-604 ms single-frame hitches during play (s 30, 45, 48): streaming / loads, separate item.
