# Study: how DeltaTime reaches the camera in player-controlled play (issue #5, 2026-12-02)

Research pass (read-only; Kismet bytecode of the 01.02 paks, the 01.02 eboot with capstone, the 01.00 Ghidra project).
Tags: [B] read in bytecode / disassembly, [I] inferred, [M] measured. Tools: research/tools/ue4_kismet/; dumps in
research-data/camera-kismet-20261202/. Related: study-camera-moves.md, study-delta-time-alternation.md.

## Answer

Nothing in the player camera (Free / Suggest areas) amplifies DeltaTime variation: every turn and follow step is linear
in the frame's own dt (gain 1); the interpolators use alpha = speed x dt <= 0.1 (gain <= ~1.02). The pan judder is the
dt jitter itself: the fix belongs where DeltaTime is made. Open: the tick order may let the camera follow Dan's
previous-frame position while turning with this frame's dt (the fly-in's own / previous mix).

## The per-frame path

1. Input (PlayerController, TG_PrePhysics): `TurnRate` -> BP_df_character ubergraph 0x1080-0x1361 [B]: v = Axis x
   GetWorldDeltaSeconds() x BaseTurnRate (45) x CameraTurnRate; `CameraManager.InputRotation = AllowUserCameraControl ? v
   : 0`; `AddControllerYawInput(v)` x InputYawScale 2.5 -> ControlRotation in the same tick [I]. Measured 0.1125 deg/ms
   = 45 x 2.5 deg/s with the frame's own dt [M].
2. `BP_CameraManager.ReceiveTick(dt)` -> `TickCamera(dt)` (export 34; TG_PrePhysics, no prerequisites) [B]: ActiveTime
   += dt; GetControlRotation; `area.ComputeCamera(IsPlayerControlActive, dt, controlYaw)`; not blending: yaw +=
   GetVelocityYaw(dt, weight); ApplyCameraPosition (MainCameraActor.K2_SetActorLocationAndRotation);
   SetControlRotation(0, 0, computed yaw) (an integrator, gain 1, no delay standing).
3. Free `ComputeCamera` (export 20) [B]: last frame's camera location; GetDanLocationStickyZ(dt) called 3x; moving (stick
   > 0.22): yaw = (XY distance < 400 or strafe) ? controlYaw : atan2(focus_now - cameraLoc_prev), + 2 x InputRotation;
   standing: controlYaw; ProcessKeepOuts; pitch = SmoothedLookUpAxisValue + PitchEffective; native
   `MedievilSpringArm.ComputeCameraSimple`.
4. The area's own tick [B]: pitch FInterpTo (0.5) / FInterpTo_Constant (100); CheckMovingState(dt): PitchEffective /
   BoomLengthEffective FInterpTo speed 1. Order against the camera manager not fixed [I] (one frame old at worst).
5. View: MainCameraActor is the view target (SetViewTargetWithBlend at BeginPlay); read after all tick groups [I]. Dan's
   own spring arm has camera lag 3 but no view camera on it [B/I].

## dt in nonlinear or delayed places

| Item | dt use | Effect of a +-1 ms swing at 60 |
|---|---|---|
| Stick / keyboard turn (Dan 0x1121 / 0x12a9) | own dt, linear | +-0.1125 deg at full stick (~5 px / ms at 4K); gain 1 |
| Follow yaw, far branch (Free 0x0526) | Dan's displacement | gain 1; which frame's dt depends on tick order (open) |
| Velocity yaw (cm GetVelocityYaw 0x016b, FInterpTo 1) | alpha = dt | gain <= 1.017; last frame's right vector |
| StickyZ (cm ComputeStickyZ) | up FInterpTo(dt, 2); air (dt, 0.125); down on ground FInterpTo(StickyZ, Z, 0.05, 1): fixed alpha | called 3x a frame; frame-rate dependent downhill; low-passes |
| Pitch, BoomLengthEffective, PitchEffective | FInterpTo 0.5 / 1, constant 100 | gain <= 1.02 |
| Boom ease-out | rate x dt x gap | ~+-0.7 mm; unrelated to dt [M] |
| Area blend (TickCamera 0x04c3 / 0x0592) | VInterpTo / RInterpTo with BlendT | linear lerp, transitions only |

Possible 1-frame position lag [I]: BP_CameraManager has no tick prerequisite, Dan's CharacterMovement waits for the PC;
with 4.21's FIFO dispatch the camera manager may run before Dan moves: camera translation / follow yaw from Dan's
previous movement (dt k-1), stick turn with dt k, Dan drawn at frame k: Dan shakes by v x (dt k - dt k-1) (~2.6 px / ms
at 4K, ~850 cm, 812 cm/s). Test: walk straight away from the camera (no turn), correlate the camera's translation step
with dt k vs dt k-1; then strafe around a pillar.

Mouse [I]: mouse_hook adds counts per read with no dt factor; counts per frame follow the interval between the game
thread's reads (the same frame-start jitter) plus 1 kHz report aliasing.

## The spring-arm boom (`MedievilSpringArm.ComputeCameraSimple`, 01.02 impl 0x6366e0; 01.00 0x6368d0)

Arguments (01.02): xmm0 currentDistance (|focus - previous camera|), xmm1 BoomLength, xmm2 5.0, xmm3 rate, xmm4 dt, xmm5
probe radius [B]. Steps [B]: dir = rot.Vector(); sphere sweep (ProbeSize, CDO 25) from origin - 5 dir to origin - Boom
dir, L = hit distance; L = min(L, currentDistance) (never grows by itself); P = origin - L dir; overlap at P: blocked ->
sweep to P, target = hit (pull-in); clear -> sweep to the end: no hit -> end; hit on "Landscape" class or tag
LandscapeCamera -> that hit; else re-sweep from P outward (objects already passed ignored: the only hysteresis). If target
T > L: L += (rate or 1) x dt x (T - L) (Euler ease-out, linear in dt, unclamped); else snap in to the target at once.
outyawprevented always 0. ConfigBoomExtensionRate 1.0 (BaseClass2 CDO); no instance override found in 266 umaps.

The measured +12.6 ... +7.2 cm per frame then +4.15 -> +0.06 -> -0.10 -> -2.89 (trace 211733): an ease-out after a snap
in (gap ~750 cm), T dropping as the sweep catches a corner while turning, then a one-frame snap in; none dt-related [I].

Smoothing, least risk first: (a) in the existing camera_hook exec wrapper (slot 0x4ecc7f8 -> thunk 0x65d570, sees
outloc): post-process the output distance only, never longer than native's, limit the change of the extension step or
ease toward T - margin (~30 cm), pass pull-ins through (low-medium risk); (b) properties (ProbeSizeEffective,
ConfigBoomExtensionRate): change the feel, keep the abrupt stop; (c) leave the pull-in (collision safety).

## Where to damp the dt variation, ranked

1. **The whole game thread**: `UEngine::UpdateTimeAndHandleMaxTickRate` stores the frame's DeltaTime at **0x2752b0d**
   (`vmovsd [r12], xmm1`, r12 = FApp::DeltaTime 0x5601640; xmm1 = the time at 0x581ed38 minus the time at 0x5c285a0,
   which is which [I]); a dt >= 0 check follows at 0x2752b17 [B]. Replace xmm1 with a time bank in whole display
   intervals (study-delta-time-alternation.md, Published schemes), auto-off on hitches, VRR, no grid. Everything
   downstream follows (GetWorldDeltaSeconds, actor ticks, View.GameTime). Medium risk (a code detour; loads / pauses
   must pass through).
2. Camera pans only: in mouse_hook's AddControllerYawInput exec wrapper (slot 0x525bc48) scale the stick value by
   dt_smoothed / dt (and InputRotation, Dan 0x11d9; pitch likewise): low risk, turning in place only.
3. Smoothing the camera's own dt (TickCamera / ComputeCamera): not useful (desyncs it from Dan).
4. Tick order, if the walk test confirms the lag: BP_CameraManager after Dan's CharacterMovement (prerequisite, or
   TG_PostPhysics); medium risk (Dan's camera-relative input then reads a one-frame-older camera).
5. Boom: (a) above.
