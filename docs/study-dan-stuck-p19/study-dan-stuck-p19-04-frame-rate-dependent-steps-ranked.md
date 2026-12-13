Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 04

## 3. Frame-rate-dependent steps, ranked

Numbers per frame at 30 / 60 / 120 / 237 FPS:

| Quantity | 30 | 60 | 120 | 237 | Source |
|---|---|---|---|---|---|
| attempted move while stuck, 812 x dt | 27.1 cm | 13.5 | 6.8 | 3.4 | section 2 |
| (iv) direction off the stick direction for a 1 / 3 / 5 cm MTD at right angles | 2 / 6 / 11 deg | 4 / 13 / 20 | 8 / 24 / 36 | 16 / 41 / 56 | atan(MTD / move) |
| standoff left by PullBackHit after a blocked walking move | 1.0 cm | 1.0 | 0.68 | 0.34 | 0x64da14-0x64da76: back-off = max(0.1, 0.1 x Dist) up to 10 cm, then 1 cm, + 0.1% |
| move from rest (after a frame that set velocity to the displacement), a x dt^2 at 5120 | 5.7 cm | 1.4 | 0.36 | 0.09 | PhysWalking 0x652096 |
| step-up forward probe (the blocked remainder of the move) | <= 27 cm | <= 13.5 | <= 6.8 | <= 3.4 | MoveAlongFloor -> StepUp |
| per-tick involuntary impulse that survives the frame's deceleration (book pedestal, 49 cm/s per tick) | none (85.7 decel) | +6 | +28 | +38 cm/s per tick | study-npc-tick-rate 3b arithmetic |

### R1 (high). Fallback (iv) loses the player's input [confirmed code; effect found]

In a corner made of two separate meshes (door-frame stone and the pipe) the first MTD points out of one surface and
into the other; (ii) fails, (iii) fails when the combined MTD still points into one of them or another surface is within
the back-off distance. (iv) is the escape: "MTD plus the way the player pushes". At 30 FPS its direction is the stick's
(2-11 deg off for MTDs of 1-5 cm), so pushing away from the corner gets Dan out in one frame. At 237 FPS the same
push is 3.4 cm against the same MTD: the direction swings 16-56 deg toward the MTD, i.e. back toward the sweep that
already failed. Pushing away no longer works reliably; Dan stays wedged for as long as each frame repeats the same
failure. With no stick input MoveDelta is zero and (iv) is skipped entirely (both frame rates).

### R2 (medium). Tighter approach, less room for (ii)/(iii) [confirmed arithmetic; link to wedging found]

Fighting against a wall means many short blocked moves. Each leaves Dan 0.34 cm (walking) or 0.1 cm (moves under
1 cm) off the surface at 237 FPS, vs ~1 cm at 30. A sweep shorter than 1 cm whose first hit lies within 0.1 cm is
pulled back to Time 0 and does not move (the copy's "sanity check" sets the new location to the start). In a two-surface
corner the MTD of one surface is a short sweep toward the other, which is now within that distance: (ii) and (iii)
fail more often, leaving (iv), which R1 has weakened. 8x more sweeps per second against the same seams also means 8x
more chances to start a move in a reported initial overlap at a mesh seam.

### R3 (medium). Step-up onto narrow features with 3.4 cm probes [found; the trace decides]

MaxStepHeight 100 > half-height 96; StepUp is tried for any blocking hit whose impact is less than 46 cm above the
capsule centre (142 cm above the feet). At the P19 spot the kerb edge, the arch's base stones and the pipe's
knee-high spout are all step-up candidates. StepUp lifts by up to 100, moves forward by the blocked remainder of this
frame's move and steps down 104.8. At 30 FPS a 27 cm probe overshoots a narrow top or runs into the wall/pipe above it
(rejected, reverted); at 237 the 3.4 cm probe lands Dan on the near edge of the spout or a stone and the down-sweep
accepts it (edge tolerance = inside the 50 cm radius; perching is off: PerchRadiusThreshold 0). Dan then stands half
on a feature between the frame and the pipe, a position from which every move starts in contact with two or three
surfaces.

### R4 (medium-low). Restart from rest after a blocked frame [confirmed code; effect found]

When a move is blocked without the stuck path (slid to a stop against a corner), PhysWalking sets
`Velocity = displacement / dt - slide` = ~0. The next frame accelerates from zero: 0.09 cm at 237 vs 5.7 cm at 30 per
frame (dt^2). Moves under 1 cm are pulled back 0.1 cm when they hit anything, so at 237 the alternation "tiny move,
pulled back, velocity zero" can hold Dan in place in a corner with the stick held, and if a penetration occurs in that
state the (iv) MoveDelta is 0.09 cm.

### R5 (spot-dependent). Per-tick involuntary pushes [confirmed native, Blueprint list from study-npc-tick-rate]

Duration-0 impulses added every tick (`Interactive_Book_Pedestal.RepelDan` while Dan is on a pedestal, the Scarecrow
Fields Grain Grinder, `Slide_Pusher`, the TD wheels) build up above ~52 FPS (pedestal) / ~79 FPS (grinder outer ring)
to MaxSlideSpeed 1828.8 cm/s, 2.25x Dan's walk, and pin him into whatever lies in the push direction. Not visible in
the P19 screenshot (no pedestal in view), so probably not this instance; the trace's impulse rows settle it.

### R6 (low). Wall knock-back while swinging [confirmed: dt-correct]

`BP_PlayerWeaponBase.GenerateHitFX` -> `SetInvoluntaryMotion(-forward x 10, 0, force)`: 10 x 0.9525 x 30 x 16/14 =
326.6 cm/s of slide, once per >= 0.2 s, only with no enemy near. The slide decays at 2571.75 cm/s^2 x dt: ~21 cm at
237 FPS, ~26 cm at 30 (the PS4's coarse steps hold it a whole frame). Not amplified at high FPS; with E1 (one hit
effect per contact, on by default) the repeats that feed it are gone anyway. It does push Dan backwards from the struck
surface, at this spot toward the pipe and post: an input to the wedge geometry, not a frame-rate cause.

### R7 (low). Enemies [confirmed engine behaviour]

The CMC has no pawn-pushes-pawn path; NPC moves are swept against Dan's capsule and stop. NPCs reach Dan only through
impulses: Dan's own knock-back when hit (`ProcessDamageInternal`, one-shot, dt-correct) can throw him into the corner.
The depenetration cap against pawns (100) is irrelevant at these depths.

### Not frame-rate dependent, noted

- `p.InitialOverlapTolerance` does not reach Dan (sweep copy hard-codes 0.0); movers without custom colliders (NPCs included: their UOB move falls through to the engine's MoveComponent when +0x74c is 0) use it.
- The custom colliders: redundant second capsule, six SetCapsuleSize per move (P18 cost, summary).
- OnCharacterStuckInGeometry's counter is disabled (period -1): no free stuck counter to read.
