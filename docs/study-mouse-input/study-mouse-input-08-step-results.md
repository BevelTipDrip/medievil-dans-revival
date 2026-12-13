Part of [study-mouse-input](../study-mouse-input.md) · section 08

## 7b. Step results

### T-MS1: PS4.EnableMouse from the pak's ini (2026-11-11, launched by Claude with the user's go, log data/mouse-step1-enable.log)

Change: log lines in the runtime's `sceMouseInit` / `sceMouseOpen` / `sceMouseRead` stubs (caller, handle, read
rate; `src/runtime_services.c`), the stubs still report no mouse. Run: `GOW3_UE4_CVARS=PS4.EnableMouse=1` in
`extra-env.txt` (written into the override pak's `[SystemSettings]`), game build 01.02, 4K output at 75%, Reflex cap
141, main menu -> Load -> a level, mouse moved.

| Check | Result |
|---|---|
| `sceMouseInit` | once, from guest+0xb71388 |
| `sceMouseOpen` | right after the runtime's pad open for user 1: `user 1 type 0 index 0 param 1` -> handle 15, from guest+0xb74afc (the call at +0xb74af7 read in 2.2) |
| `sceMouseRead` | handle 15, count 8, from guest+0xb7599c; 134-141 reads a second over ~19000 reads = the frame rate (cap 141): once per game-thread frame |
| Game | unchanged (the stub answers "no mouse"); the user saw nothing different |

**Confirmed:** `[SystemSettings]` is applied early enough; no `[ConsoleVariables]` or memory poke is needed (open
question 1). The read rate confirms one read per frame (2.3), so step 2's accumulator is read once a frame.

### T-MS2: the batched Raw Input reader feeds sceMouse (2026-11-11, launched by Claude with the user's go, log data/mouse-step2-raw-reader.log)

Build `e27103e`, `GOW3_MOUSE=1`, game build 01.02, borderless 4K at 75%, Reflex cap 141. The user stayed on the
main menu (skipped the intro movies with the pad after the first capture), moved the mouse at 1000 Hz, then
switched the mouse to 8000 Hz and moved it again.

| Check | Result |
|---|---|
| Registration | "registered to the reader" at every capture change: nothing replaced it |
| Counts to the game | up to ~430 counts in one read moving fast, 0 still; counts only while captured |
| Reports per second moving | ~930 at 1000 Hz (12089 in ~13 s of moving reads), ~7100 at 8000 Hz (69114 in ~10 s) |
| Reader wake-ups | 690-704 a second at both rates **and with the mouse still** (batches = wake-ups); ~10 reports a wake-up at 8000 Hz |
| Frame times | the user: no spikes from mouse input that they could see, at 1000 or 8000 Hz |
| Menu | **found:** after a click reached the game, the main menu took no keyboard or pad input. The capturing click (blocked) and movement did not do it (the intro was skipped with the pad after the first capture). Likely (inferred, UE4 4.21 behaviour): the click moved Slate's focus off the menu widget and the console-only game never puts it back |

Follow-ups:

- **Buttons withheld** (fix built after T-MS2): the game gets movement and wheel only; `GOW3_MOUSE_BUTTONS=1`
  passes clicks again for the menu work (step 3, with a focus fix). Gameplay buttons go through the pad (step 7).
- **Idle polling, found, low priority, left as is:** the wait (`MsgWaitForMultipleObjectsEx(..., QS_ALLINPUT,
  MWMO_INPUTAVAILABLE)`, then the 1 ms timer) returns at once even with no input, so the reader polls ~700 times a
  second. It is MGS2's "Every 1 ms" mode line for line, the one verified "rock steady" there (MGS2 commits
  `18fcef2`, `7ca83ac`) and here at 8000 Hz. MGS2's history: per-report wake-ups (the original, frame starts ~3x as
  uneven at 8000 Hz) -> every 1 ms (default) -> once a frame at Present (`4e282c1`, Present waited 0.2-0.3 ms:
  jitter at 8000 Hz). Changing only the idle wait (SDL's `GetQueueStatus` then a wait without
  `MWMO_INPUTAVAILABLE`, keeping the 1 ms gate) would be its own A/B launch at 8000 Hz (the user, 2026-11-11: check
  MGS2's history before changing the reader).

### T-MS3: no mouse buttons to the game (2026-11-11, launched by Claude with the user's go, log data/mouse-buttons-withheld.log)

Build `870f584`, `GOW3_MOUSE=1` (buttons off), same settings as T-MS2. Main menu, Load list (slot 6), a level.

| Check | Result |
|---|---|
| Keyboard and pad | **the user: "all the inputs work"** on the main menu, the Load list and in the level, with clicks, movement and the wheel used freely |
| Load list | the cursor shows while it is open (cursor-hide's rule, as intended). **Found:** a click there snapped the cursor to the window's centre. Log: each click "captured", then "released" in the same instant (5 times): the click took the mouse (`SetMouseCapture`: the 2x2 rectangle at the centre), then `UpdateCursor` let it go because the list has the cursor |

Fix built after T-MS3: a click takes the mouse only while `Gow3Overlay::CapturesInput()` is false (the menu, the
save list and text entry closed), the check `UpdateCursor` already uses.

### T-MS4: no capture from clicks on the save list (2026-11-11, launched by Claude with the user's go, log data/mouse-capture-check.log)

Build `88bf535`, `GOW3_MOUSE=1`, frame limit 237 (the user's new setting). The user: "it all works as expected":
clicks on the Load list leave the cursor where it is; a click in the game takes the mouse and hides the cursor.
Log: one capture before the list, one release when it opened, no capture / release pairs while it was open
(T-MS3 had five); 7355 reports a second at 8000 Hz with 681 reader wake-ups a second.

### T-MS5: mouse yaw into InputRotation (2026-11-11, launched by Claude with the user's go, log data/mouse-yaw-t-ms5.log)

Build `a7c91f7`, `GOW3_MOUSE=1`, 0.022 degrees per count. The user: "it does work (on the X axis only right now),
but it only accepts input when I am giving input to another key (like walking with WASD)". Log: "Dan's camera input
found (InputRotation at +0x430)"; the handler ran 705 times every 5 s (once a frame) whether Dan moved or not, and
the mouse was added on 222-656 of them while moving it; no stale drops, no camera locks.

Confirmed (bytecode, BP_CameraAreaFree.ComputeCamera and BP_CameraManager.TickCamera / IsPlayerControlActive):
the yaw is `SelectFloat((near or TestInputBits(256) ? PreviousYaw : atan2) + InputRotation x 2, PreviousYaw,
playerControlsActive)`, PreviousYaw being control yaw and `playerControlsActive` = |AnalogMovementInput|^2 >= 0.0484.
Standing, InputRotation is ignored and only control yaw (AddControllerYawInput x InputYawScale 2.5) turns the camera.
For the stick the rates therefore differ: 2.5 x Val standing, 2 x Val moving far, 4.5 x Val moving near (inferred:
control yaw already holds this frame's input when TickCamera reads it).

Fix built `b4d9e6f`: the wrapper runs before the original exec (Stack.Code = call + 0xd, the argument), adds
`degrees / 2.5` to the stick-turn local the call's select reads when AllowUserCameraControl is true, calls the
original, puts the local back and adds `degrees / 2` to InputRotation. Standing and moving far then both turn by
`counts x GOW3_MOUSE_YAW`; moving near (both paths) about twice that, like the stick's 1.8x. Bytecode checks added:
EX_False / EX_True / EX_LocalVariable at call + 0x1d / 0x2b / 0x30, the same local at let + 0x4c, and the local a
4-byte property of the ubergraph (layout checked in 01.00 and 01.02).

### T-MS6: mouse yaw through both paths (2026-11-11, launched by the user, log data/mouse-yaw-t-ms6.log)

Build `b4d9e6f`, `GOW3_MOUSE=1`, frame limit 141. The user: "Everything appears to work". Log: the handler ran
once a frame, the mouse was added on up to 660 of 705 calls per 5 s, one stale drop, no camera locks. The user's
notes for the next steps:

1. The mouse must be clicked first before the game takes it; the final build should not need that (menus work
   after the click now).
2. The automatic centring while Dan moves suits a stick but feels wrong with a mouse: find how to turn it off.
3. The near-camera speed (both paths) was not found in play; the camera's other forced moves likely add to it.
   Removing the forced camera moves, for mouse and stick, is part of this work (work queue item 4).
4. Agreed: the forced movement / centring while Dan moves is the issue.

Automatic camera moves seen so far in the bytecode (to map fully before a change): the follow yaw `atan2(camera ->
Dan)` while Dan moves and the camera is 400+ away; `BP_CameraManager.GetVelocityYaw` (Dan's sideways velocity x
the area's `VelocityYawWeight`, eased, added to the yaw every tick); `CheckMovingState`'s boom length and pitch goals
at run start / end and while yawing. `RecenterCamera` is the R3 action (manual), with a fade.

### Step 5 research: the yaw and pitch sites, and what really turns the camera (2026-11-11, no launch)

A research agent read both eboots (01.02 = `out/eboot.elf`, sha256 `310748698af4...`; 01.00 rebuilt from
`Game Files\CUSA11227\eboot.bin` as prepare.py does) and decoded the camera Blueprints' Kismet bytecode (4.21
package reader, scratchpad tools). The site bytes were checked again independently (scratchpad `verify_yaw.py`).

| Item | 01.02 | 01.00 |
|---|---|---|
| Exec-pointer slot (FNameNativePtrPair + 8), Yaw / Pitch | 0x525bc48 / 0x525bc28 | 0x525b6c8 / 0x525b6a8 |
| Exec thunk, Yaw / Pitch | 0x2a290e0 / 0x2a28fa0 | 0x2a26320 / 0x2a261e0 |
| APawn::AddControllerYawInput / PitchInput (pawn vtable +0x730 / +0x728) | 0x23de8f0 / 0x23de890 | 0x23dbb20 / 0x23dbac0 |
| APlayerController::AddYawInput / AddPitchInput (PC vtable +0xb78 / +0xb70) | 0x24927b0 / 0x2492760 | 0x248f9e0 / 0x248f990 |

Signature (both builds, checked): slot -> thunk and slot - 8 -> `"AddControllerYawInput"`; thunk +0x72:
`49 8b 06 c5 fa 10 45 dc ff 90 30 07 00 00` (`call [rax+0x730]`; pitch `... 28 07 00 00`). The thunk prologue
alone is not unique (3003 functions start with the same 13 bytes): never match on it alone.

Read:

- The thunk reads the float through `FFrame::Step` (Blueprint calls), then calls vtable +0x730. APawn's body is
  UE4's: `Val != 0`, a local player controller, then `PC->AddYawInput`, which adds `Val x InputYawScale (2.5,
  BaseGame.ini; nothing in the game changes it)` to `RotationInput.Yaw` (+0x52c) unless `IgnoreLookInput`. A slot
  wrapper sees every call, zero values included.
- **Only `BP_df_character` calls AddControllerYawInput / PitchInput** (all 26,791 packages of 01.02), from its
  TurnRate handler: `InputRotation = select(AllowUserCameraControl, Axis x dt x BaseTurnRate (45) x CameraTurnRate,
  0)` on `BP_CameraManager`, then `AddControllerYawInput` with the same value. The axis event fires with 0 at rest
  (inferred from UE4 4.21: every tick, not while paused); no call while the camera area is invalid, `CameraCanRotate`
  is false or another listener consumes the axis.
- **The camera mostly ignores control yaw.** `BP_CameraManager` (a plain actor, not UE4's PlayerCameraManager)
  ticks `ComputeCamera` on the current camera area and then `SetControlRotation(0, 0, cameraYaw)`. In
  `BP_CameraAreaFree`: `yaw = (horizontal distance < 400 or TestInputBits(256)) ? control yaw : atan2(camera ->
  focus)`, plus `InputRotation x 2`. In the follow branch, extra control yaw is overwritten every tick (inferred
  from the bytecode). The free, spline, cylinder, suggest-direction and Kardok areas integrate `InputRotation`.
- **Pitch is not control rotation:** control pitch is overwritten with 0 each tick and never used. Camera pitch
  comes from Dan's `LookUpAxisValue` (stick position) and the area's eased `UserPitchMin -65 / Max -5`: the
  virtual-stick path of 4.1 stands.

Consequences for step 5: adding mouse yaw through `AddControllerYawInput` (4.1 b as written) would likely turn the
camera only in the near / `TestInputBits(256)` branch. Mouse yaw must reach `BP_CameraManager.InputRotation` (the
value the areas integrate), whose offset is a Blueprint property (resolved at runtime by name). The user chose this (option A, 2026-11-11);
fix built `a7c91f7`: the slot wrapper adds `counts x GOW3_MOUSE_YAW / 2` to InputRotation, with the camera manager
and InputRotation read from Dan's loaded bytecode (`src/mouse_hook.h`). Open: which branch
is typical per level; whether auto-recentring fights a mouse that never sets `IsCameraRotating` / `IsYawing`;
`AllowUserCameraControl` = false looks like a stick at rest to a slot wrapper.

### T-MS8: mouse look on the camera tick (2026-11-11, launched by Claude with the user's go, log data/mouse-look-t-ms8.log)

`7449317`: both axes added in the ComputeCameraSimple wrapper (camera-moves card), wheel buttons, live sensitivity /
ratio / invert. Result: no mouse look on either axis. Found: "Mouse look: no pitch" - the pitch finder matched two
overlapping three-statement runs (Add..FMax and FMin..Subtract) and gave up, and an area without pitch dropped yaw
too (766 counts dropped in 5 s). Fix built `64da6dd`: the finder anchors on the whole Add, FMin, FMax, Subtract
chain and the `Target = L4` after it (a byte test of the Free layout fails on the old finder, passes on the new);
yaw no longer needs pitch. The launcher kept the recommended camera set and mouse keys in medievil.ini.

### T-MS9: both axes (2026-11-11, launched by Claude with the user's go, log data/mouse-look-t-ms9.log)

"Mouse look: pitch found"; up to ~270 degrees yaw and ~53 degrees pitch per 5 s, 0 dropped, 0 locked, the clamp
hit at the limits; camera switches toggled live. The user: "it works quite well". Found: Dan-cam (the aim camera)
"fights" - shakes, does not turn. Its ComputeCamera rebuilds the rotation after ComputeCameraSimple from
`PreviousYaw` and `SmoothedLookUpAxisValue x 40 + Pitch` (the stick sets a position, not a rate), so the mouse moved
only the boom for one frame; the log's ~30 s of "vertical without the area's pitch" was Dan-cam. Fix built
`d76d3d0`: in Dan-cam the counts also go into PreviousYaw (the caller frame's local) and Pitch, clamped to the
first Pitch seen +-40 (the stick's reach); yaw waits for Dan-cam's first 1.5 x CameraBlendTime (Dan's facing).

### T-MS10: Dan-cam (2026-11-11, launched by Claude with the user's go, log data/mouse-look-t-ms10.log)

"Mouse look: Dan-cam found (yaw local +0x8, past local +0x78, stick +0x378, pitch +0x364)"; Dan-cam turned by the
mouse on up to ~1170 of ~1180 ticks per 5 s, each new Dan-cam waited out its 0.3 s, 0 vertical without pitch.
The user: "everything is working as expected". Verified: mouse look on both axes in free areas and Dan-cam, the
wheel buttons, sensitivity / ratio / invert (launcher and menu). Still the yaw-only fallback
`GOW3_MOUSE_INPUT_YAW=1` (the T-MS5/6 path) in the code; fixed and scripted cameras ignore the mouse (camera
study: Free mode in those areas, later).
