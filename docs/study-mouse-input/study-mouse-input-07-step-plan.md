Part of [study-mouse-input](../study-mouse-input.md) · section 07

## 7. Step plan (smallest first; each step one change, one launch with the user's go)

| Step | Change | Test (what proves it) |
|---|---|---|
| 1 | No code: launch with `GOW3_UE4_CVARS=PS4.EnableMouse=1` (the pak builder already writes extra cvars into `[SystemSettings]`, `scripts/ue4_override.py:513-519`) and a log line in the existing `mouse_open` / `mouse_read` stubs is the only code (counts, handle, caller). | The log shows `sceMouseOpen` (user 1, type 0, param 1) and `sceMouseRead(..., 8)` once per frame (count vs `pad reads`). If not, the ini is applied too late: try `[ConsoleVariables]`, or poke guest+0x5b1d2b0 = 1 (01.02) before the game runs. |
| 2 | `mouse_read` reports a connected mouse with counts from our batched Raw Input reader (4.2, revised 2026-11-11), buttons, wheel; capture rules of 4.4 (click / plain F1 / focus / overlay). Switch `GOW3_MOUSE=1` (also writes `PS4.EnableMouse=1`). | Nothing in gameplay should change (no binding uses the mouse). Log counts per read. With an 8000 Hz mouse: window-thread CPU, game-thread time and frame-time graph moving vs still (the MGS2 3.11 check). |
| 3 | Cursor mode in menus: deltas to `sceMouse`, the overlay draws a cursor at the guest position. | User: does hovering highlight, does a click press the button (main menu, pause, options, inventory, pop-ups)? Note the cursor's coordinate space and clamps (4.5). |
| 4 | Timing log (key-triggered): every read's time, counts, and the frame's `eSimulationStart`. | Counts per frame for a steady pan at 1000 and 8000 Hz; read time within the frame. Decide whether a fixed cut is needed. |
| 5 | Yaw hook (4.1 b), byte-checked site, off by default, sensitivity in degrees per count. Plus a verify key: inject N counts, log the control-rotation yaw before and after. | Turn = N x setting at 60 and 120 FPS; the user's feel vs the stick; whether the hook runs every gameplay frame and stops in menus, pauses and cutscenes. |
| 6 | Pitch: log whether `AddControllerPitchInput` is called with stick input and whether the view moves with it; else the virtual stick-position path. | The user's feel for vertical look; no snap-back when the mouse stops. |
| 7 | Settings: `mouse_look`, sensitivity, invert Y, mouse button map, in `medievil.ini` and the launcher; mode switch from the hook signal. | One launch per setting change, as usual. |
| Optional | The no-hook experiment of 3.3 (`MouseX -> TurnRate`, smoothing off, dt compensation). | Compare with step 5 if the hook is ever not available (another eboot). |
