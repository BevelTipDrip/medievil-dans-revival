Part of [study-mouse-input](../study-mouse-input.md) · section 04

## 4. Design options

### 4.1 Where the mouse enters the game

| | (a) sceMouse + native UE4 path | (b) Guest hook on the camera input | (c) Right-stick emulation (Bloodborne) |
|---|---|---|---|
| How | Runtime reports a connected mouse with the counts since the last read; `PS4.EnableMouse=1` | Add `counts x sensitivity` to the game's own `AddControllerYawInput` call (exec thunk guest+0x2a290e0 in 01.02, which dispatches through the pawn's vtable +0x730) | Mouse speed -> stick deflection, decayed, clamped (`bloodborne_pc/src/runtime_pad.c:463-497`) |
| Camera | Only through `TurnRate` (rate x dt, see 3.3) | Direct: degrees per count, independent of frame rate and of the 8-bit stick | Rate: saturates at full deflection, dead-zone offset, 60 ms lag |
| Menus | **Yes**: Slate cursor, hover, `OnClicked` on UMG buttons | No | No |
| Gating | Slate decides | The game's own: no call when axis events are blocked or the game is paused (inferred) | Runtime decides |
| Version cost | none (cvar + ini) | one hook site per eboot, byte-checked (as the 01.02 mapping did) | none |
| Feel | approximate (dt compensation) | exact; the camera's own spring smoothing remains | "mouse to joystick" |

Recommendation: (a) for the device, the menus and the buttons, plus (b) for yaw. (c) is rejected for the camera
(the user's requirement); its capture handling is reused (4.4).

**Pitch** waits for a test (step 6): if the character's `AddControllerPitchInput` reaches the camera, the same hook
works for pitch. If pitch is the stick-position offset of `BP_CameraAreaFree`, a mouse can drive a held virtual
right-stick Y (integrate counts into a position, clamp to the stick's range, no decay): that is position control,
the same thing the stick does, not a rate, so it does not have the joystick feel; the game's own `FInterpTo` still
smooths it.

### 4.2 Capture: SDL, not a dedicated 8000 Hz thread

**Revised 2026-11-11 (the user: MGS2's first reader hurt frame times): our own batched Raw Input reader, not SDL.**
SDL3's raw input thread (`src/video/windows/SDL_windowsrawinput.c`, read in MGS2-Lab's SDL 3.5 copy) runs at
`THREAD_PRIORITY_TIME_CRITICAL` and wakes for each arriving report (`MsgWaitForMultipleObjects(..., QS_RAWINPUT)`),
then every report becomes a queued SDL event: the per-report wake-up pattern MGS2 dropped (MGS2 3.11). Step 2 uses
MGS2's reader instead (`src/runtime_mouse.c`): message-only window, `RIDEV_INPUTSINK`, normal priority, at most one
wake-up a millisecond, one `GetRawInputBuffer` batch; SDL relative mode stays off (one raw mouse registration per
process). The table below is the original comparison.

| | SDL3 relative mode + event watch (recommended) | Own Raw Input thread (MGS2 pattern) |
|---|---|---|
| Source | SDL 3.4.18 (`C:\msys64\clang64\include\SDL3\SDL_version.h`) relative mode: raw counts, no Windows acceleration (`SDL_HINT_MOUSE_RELATIVE_SYSTEM_SCALE` off by default) | `RegisterRawInputDevices(INPUTSINK)` on a message-only window, `GetRawInputBuffer` |
| Latency to the accumulator | at event push: an `SDL_AddEventWatch` callback runs on the thread that queues the event (inferred for SDL's Windows raw-input thread), so the window thread's 2 ms poll (`gpu/shim/gow3gpu.cpp:246-248`) is not on the path | wake-up at most once a millisecond |
| Conflict | none | **Windows keeps one raw-input target per device class per process**: a second registration replaces SDL's, so it cannot run alongside SDL relative mode (then: hidden cursor + clip instead) |
| CPU at 8000 Hz | to measure (step 2): SDL batches raw input on its own thread; the motion events still pass through the queue the window thread drains every 2 ms | known: batched drain, normal priority, ~0.01-0.03 ms per frame on the render thread after the fix |

Why not 8000 Hz on our side: the game reads once a frame (2.3). Any reader that keeps an exact running total is
enough; the report rate then only sets how finely counts split between frames (MGS2 3.6: +-1 report a frame at
1 kHz). A faster thread adds wake-ups, not precision. The user's mouse (Keychron M7 8K, from the MGS2 notes) may
still send 8000 reports a second, so the cost must stay off the game, GPU and present threads whatever we pick.

Latency, per frame (inferred): report -> accumulator (< 1 ms) -> the game thread's read at the start of its frame
(average half a frame: ~4 ms at 120 FPS, the same wait the pad has) -> game, render and GPU frames -> present.
Option (b) adds nothing to this; option (c) adds its 60 ms decay. A Reflex `eInputSample` marker at the read would
let the driver's latency stats include it (the port sets `eSimulationStart / End` at
`gpu/shadps4/video_core/renderer_vulkan/vk_swapchain.cpp:166, 236`).

Even motion: the counts a frame gets follow when the game thread reads, not when the frame is shown. With the
Reflex pacing the read sits right after the driver's sleep, so the intervals should be even (inferred). If the
timing log (step 4) shows uneven counts for a steady hand, take MGS2's fix: keep timestamped totals and cut each
frame's counts at a fixed point (the `eSimulationStart` time) rather than at the read.

### 4.3 Sensitivity, invert, acceleration, coexistence

- **Units:** degrees per count for yaw (and pitch if it is a rate), shown also as cm per 360 for a given DPI. If the
  hook passes `v` to `AddControllerYawInput`, the turn is `v x InputYawScale` (UE4 default 2.5; no ini sets it,
  inferred) degrees, so `v = counts x deg_per_count / 2.5`. Step 5 measures the factor instead of trusting it.
- **No acceleration** anywhere: raw counts from SDL, no curve, UE4 smoothing off (3.3). The game's camera spring
  (`FinalSmoothing` and the camera area interpolators) stays; whether it feels floaty is a test question, and its
  parameters are visible properties if it does.
- **Invert Y:** our own setting, applied to the counts. The game's `ControlsInverted` acts on the stick path; with
  the hook it does not apply to the mouse (inferred).
- **The game's Camera Turn Rate slider** scales the stick only; the mouse has its own sensitivity (as MGS2 decided:
  bypass the game's gain while the raw path is active).
- **Gamepad:** additive. The pad's sticks are untouched (unlike Bloodborne, where the mouse replaces the right stick
  while it moves, `bloodborne_pc/src/runtime_pad.c:479-497`).

### 4.4 Cursor and capture rules (with the cursor-hide work in the main session)

Two modes, switched on the window thread (`gpu/shim/window.cpp:146-212`):

| Mode | When | Mouse |
|---|---|---|
| Look | the window has focus, the overlay is closed, the game is in gameplay | SDL relative mode (cursor hidden and held), counts -> camera hook; buttons -> pad buttons per a mouse map |
| Cursor | the overlay is open (`gow3_overlay.cpp:98-110`, `1309-1336` already feed ImGui only while open), the save list or text dialog, focus lost, or the game is in a menu | relative mode off; outside the overlay, deltas and buttons go to `sceMouse` so the game's Slate cursor follows, and the overlay draws a cursor where it is |
| Off | `mouse_look=0` | nothing taken; today's behaviour |

**Step 2 as built (2026-11-11):** one mode so far: captured or not. A whole click (button up) in the game window
takes the mouse; the buttons held at that moment are blocked until let go, so the game never sees half a click.
Plain F1 releases it (with Alt / Shift / Ctrl / Win held it is ignored: Alt+F1 is NVIDIA's overlay, the user,
2026-11-11); focus loss and the Insert menu release it. While captured the cursor is hidden and held in a 2x2
rectangle at the window's centre (`SDL_SetWindowMouseRect`). Counts reach `sceMouse` only while captured.

**Revised after T-MS6 (the user, 2026-11-11):** no click needed in borderless and fullscreen: the game takes the
mouse whenever its window has focus and the Insert menu, the save list and text entry are closed (checked in
`UpdateCursor`, acting on a change only). A window still takes it on a click so its frame stays usable. F1 is
gone: alt-tab, the Windows key (focus loss) and the Insert menu release it.

Rules taken from Bloodborne (`bloodborne_pc/gpu/shim/window.cpp:126-147` `CaptureMouse`, `198-219`, `236-241`):
a click in the window takes the mouse and is not passed on; F1 releases it (free in this port: Insert opens the
overlay, F9 / F11 / F12 are taken, `gow3_overlay.cpp:1231-1253`, `runtime_pad.c:362`); focus loss releases it;
motion from before the capture is dropped so taking the mouse does not turn the camera.

"In a menu" for the switch: the game gives no direct flag. Candidate signal (inferred, step 6): the yaw hook is
called every gameplay frame and not while the game is paused or blocks axis events; no call for ~100 ms = cursor
mode. The game also calls `SetInputMode_UIOnlyEx` (main menu pawn) and `SetInputMode_GameAndUIEx` (menus,
character), which could be hooked later if that signal is not clean.

### 4.5 Menu navigation

**Read:** the main menu, pause menu, options, inventory, bestiary buttons, colour-blind widget, lost-soul dialogs
and confirmation pop-ups bind `OnClicked` on UMG buttons (15 widgets; scan of every UI / Blueprint `.uasset`); no
widget binds hover or mouse-move events, none sets `bShowMouseCursor`. **Inferred:** with the PS4 mouse enabled,
Slate hit-tests the cursor and a click fires the same `OnClicked` the controller's Cross fires on the focused button;
hover shows the button's hovered style (if it has one) but does not move the game's focus highlight; the game draws
no cursor, so the runtime has to. Unknowns for the test: the cursor's coordinate space (the boot display size, which
the port makes the output size, or 1920x1080), whether `SetPosition` clamps (the mouse path does not, the touchpad
path clamps to 1940 x 1100), and the cursor's start position. A resync trick if it clamps: a large negative delta
puts it in the corner, then a known move puts it under the host cursor.
