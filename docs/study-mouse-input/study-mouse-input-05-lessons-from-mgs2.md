Part of [study-mouse-input](../study-mouse-input.md) · section 05

## 5. Lessons from MGS2 (read: `C:\Users\Ty\MGS2-Lab\MGSHDFix\research\docs\mouse-input.md`)

| MGS2 finding | Where | Here |
|---|---|---|
| The game reads the mouse once a frame; the per-frame count follows the sample time, not the display | 3.6 | Same shape (2.3). Measure counts per frame first; cut at a fixed frame point only if uneven. |
| Present-timed cut: a ring of timestamped totals, interpolation over gaps <= 2 ms | 3.6, `src/features/mgs2_lab/lab_mouse_probe.cpp:35` | Optional, step 4. |
| One wake-up per report at Highest priority made frame starts wobble at 8000 Hz; batched drain at most every 1 ms, normal priority, `GetRawInputBuffer` | 3.11, `lab_mouse_probe.cpp:225-262`, `264-333` | If SDL's own path costs too much (step 2), the fallback thread copies this, without SDL relative mode. |
| Every win32k call on the render thread (hotkeys, window queries, input) got 20-30x slower with an 8000 Hz mouse; one 5 ms key-poll thread fixed it | 3.11 (commit b888036) | Rule: no win32k calls per frame from the game thread (`sceMouseRead` must only read an atomic), the GPU threads or the present thread. `runtime_pad.c` reads SDL's cached keyboard state (no win32k); keep it that way. |
| `RIDEV_NOLEGACY` stops ordinary mouse messages waking the window thread 8000 times a second | `lab_mouse_probe.cpp:274-279` | Check what SDL registers in relative mode; measure the window thread's CPU (step 2). |
| The gain chain must be exact and linear; a whole-unit truncation read as a speed clamp; carry the fraction | 2.1-2.3, 3.2 | UE4 rotations are floats: no truncation expected, but verify with a sweep (step 5). |
| Camera eases discarded or delayed the input (pitch 78% thrown away; entry transition lag) | 2.3, 2.6 | MediEvil's camera has springs and interpolators (3.2); judge them only after the input path is shown exact. |
| A verify sweep (inject N counts, measure the picture) and a timing capture before tuning by feel | 3.4 keys numpad 0 / 1, `mouse-test-plan.md` | Steps 4-5. |
| Mouse hardware: PAW3950 smoothing depends on the DPI band; Motion Sync shifts timing | 4 | Record the mouse's DPI / rate with each test. |

`cpu-research.md` has no mouse content; the CPU fix is the 3.11 section above.
