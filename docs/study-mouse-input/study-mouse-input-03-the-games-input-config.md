Part of [study-mouse-input](../study-mouse-input.md) · section 03

## 3. The game's input config and camera

### 3.1 DefaultInput.ini (read, `OVERBITE/Config/DefaultInput.ini` in pakchunk0)

| Setting | Value | Note |
|---|---|---|
| `AxisConfig MouseX / MouseY` | DeadZone 0, Sensitivity 0.07, Exponent 1 | UE4 defaults |
| `AxisMappings` | `Turn = MouseX`, `LookUp = MouseY x -1`; `TurnRate = Gamepad_RightX, Left/Right keys`; `LookUpRate = Gamepad_RightY` | |
| Mouse options | `bEnableMouseSmoothing=True`, `bEnableFOVScaling=True`, `bCaptureMouseOnLaunch=True`, `bDefaultViewportMouseLock=True`, `DefaultViewportMouseCaptureMode=CapturePermanently_IncludingInitialMouseDown`, `DefaultViewportMouseLockMode=LockOnCapture`, `bUseMouseForTouch=False` | the template's PC settings, never used on PS4 |
| Action mappings | keyboard / D-pad for `GUI*`, `Movement*`, `Pause`; `Attack1`, `Jump` etc. `Key=None` | no mouse buttons anywhere |

01.00 and 01.02 differ by one line (01.02 adds `RecenterCamera = Gamepad_RightThumbstick`). The engine-level
`Engine/Config/PS4/PS4Input.ini` only has a commented debug binding; `PS4Engine.ini` sets
`[MobileSlateUI] bTouchFallbackToMouse=false`.

### 3.2 Who consumes the axes (read: name tables of the cooked Blueprints)

| Asset | What its names show |
|---|---|
| `Blueprints/InputManager/InputAxisEnum` | the game's axis list: `LookUp, LookUpRate, MoveForward, MoveRight, Turn, TurnRate` |
| `Blueprints/InputManager/BP_InputDelegateActor` | axis events only for `LookUpRate`, `MoveForward`, `MoveRight`, `TurnRate` (`InpAxisEvt_*_K2Node_InputAxisEvent`); forwards them with `InvokeAxisHandlers(AxisID, AxisValue)` |
| `Blueprints/GameInstance/OverbiteGameInstance` | `RegisterAxisEvent`, `BlockAllAxisEvents`, `CameraTurnRate` / `SetCameraTurnRate`, `ControlsInverted` |
| `Characters/Dan/BP_df_character` | `OnInputAxisTurnRate`, `OnInputAxisLookUpRate`, `BaseTurnRate`, `BaseLookUpRate`, `GetCameraTurnRate`, `GetWorldDeltaSeconds`, `AddControllerYawInput`, `AddControllerPitchInput`, `LookUpAxisValue`, `SetInputMode_GameOnly`, `SetInputMode_GameAndUIEx` |
| `Blueprints/Camera/BP_CameraManager` | `GetControlRotation`, `InputRotation`, `InputRotationRaw`, `ComputeCamera`, `RInterpTo`, `FInterpTo` |
| `Blueprints/Camera/BP_CameraAreaFree` | `LookUpAxisValue`, `TargetLookUpAxisValue`, `SmoothedLookUpAxisValue`, `UserPitchInterpolationSpeed`, `UserPitchAutoInterpolationSpeed`, `UserPitchMin/Max/Weight`, `IsYawing` |

In the eboot, the only code using the wide strings `TurnRate`, `LookUp`, `LookUpRate` is the ArchVisCharacter
plugin's constructor (guest+0x4b8a07..0x4b8b06); no game C++ binds `Turn`. The game's C++ camera is
`UMedievilSpringArmComponent` (`/Script/OVERBITE`): `ComputeCameraSimple`, `ComputeCameraWithSpringyRotation`
(smoothing parameters `BoomSmoothing`, `FinalSmoothing`, `TargetOffsetSmoothing`) and `YawCamera`. `YawCamera`'s
body (guest+0x6339a0, called from its thunk guest+0x65e70f) is a collision search over yaw steps (a loop of up to
0x91 probes through guest+0x6334d0), not an input integrator.

**Inferred chain (names only, the Blueprint bytecode was not decoded):** right stick -> `TurnRate` (dead zone 0.25)
-> character: `AddControllerYawInput(TurnRate x BaseTurnRate x CameraTurnRate x dt)` -> control rotation ->
camera manager reads it (`InputRotation`) -> camera area constraints (`ConstrainYaw`, keep-outs, yaw limits) ->
spring arm with smoothing. Pitch: `LookUpRate` -> a target pitch offset, eased back by
`UserPitchAutoInterpolationSpeed` when the stick returns.

### 3.3 What a pak edit could and could not do

- Adding `+AxisMappings=(AxisName="TurnRate",Scale=k,Key=MouseX)` is possible (an override pak, as
  `scripts/ue4_override.py:132-145` writes for `PS4Engine.ini`). UE4 sums all keys of an axis, so `TurnRate` would
  get stick + mouse. But the character multiplies by `dt`: a mouse delta per frame (already proportional to the
  frame time) times `dt` again makes the turn per centimetre halve when the frame rate doubles. That is the
  frame-rate dependent, rate-shaped feel to avoid. The runtime could pre-divide the reported delta by the interval
  between reads (UE4's `dt` measures the same interval one frame later), which cancels it while frame times are
  steady and errs at hitches. Useful as a no-hook experiment, not as the final path.
- Binding `Turn` (direct `AddControllerYawInput(value)`, the PC template's mouse path) needs a new axis event in a
  cooked Blueprint: not a pak-text edit. The port's byte-checked Blueprint edits (`scripts/ue4_override.py:256-299`, same-length
  edits checked per game version) change constants, not graphs.
- `bEnableMouseSmoothing=False` and `bEnableFOVScaling=False` should go into the same edit whenever the native
  `MouseX` path is used, so UE4 adds no smoothing of its own.
