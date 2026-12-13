Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 01

## Summary

1. **Dan does not move through stock UE 4.21 code alone.** `UOBCharacterMovementComponent` (the game's CMC, vtable
   0x4ec97e0 in both builds) overrides PhysWalking, PhysFalling, PhysFlying (all add the game's slide vector),
   StartNewPhysics (slide deceleration), TickComponent (involuntary impulses) and **MoveUpdatedComponentImpl**: every
   move of Dan is swept once per registered "custom collider" (Dan registers his root capsule 96/50 and
   `PlayerCollision` 96/25) by resizing the root capsule, sweeping with the game's own copy of
   `UPrimitiveComponent::MoveComponentImpl`, and committing the shortest result [confirmed]. Penetration resolution,
   step-up, floor finding and MoveAlongFloor are stock 4.21 [confirmed].
2. **The frame-rate-dependent step that keeps Dan in a wedge is `ResolvePenetrationImpl`'s last fallback**, as
   suspected: (iv) sweeps by MTD + *this frame's attempted move*. In a two-surface wedge the stuck path keeps Dan's
   velocity (OnCharacterStuckInGeometry sets bJustTeleported), so the attempted move is 812 cm/s x dt:
   **27 cm at 30 FPS, 3.4 cm at 237**. At 30 FPS (iv) moves in the stick's direction with a small MTD tilt; at 237 the
   MTD dominates the direction and (iv) degenerates into the MTD sweep (ii) that already failed. It is the only branch
   that uses the player's input [confirmed code, found effect].
3. **The wedge is tighter at 237 FPS before it is entered.** Every blocked sweep is pulled back by
   `PullBackHit`: 1 cm for moves of 10 cm or more, 0.1 x the move for 1-10 cm, 0.1 cm below that [confirmed in the
   game's sweep copy]. Pushing into a corner leaves Dan ~1 cm off each surface at 30 FPS and 0.1-0.34 cm at 237. The
   MTD sweeps (ii)/(iii) of a short MTD (< 1 cm) fail when another surface lies within 0.1 cm along the MTD, so the
   smaller standoff also starves the other fallbacks [found].
4. Further frame-rate-dependent steps ranked below: step-up probes 8x shorter (MaxStepHeight 100 > capsule
   half-height 96, the pipe spout and kerb are step-up candidates), restart-from-rest moves scaling with dt^2,
   per-tick involuntary pushes (book pedestals, 28 references in the Sleeping Village) that accumulate above ~52 FPS.
   The wall knock-back while swinging is time-gated (one per >= 0.2 s) and dt-correct: not amplified at 237. Enemy
   capsules cannot push Dan (no pawn pushing in the CMC; NPC moves are swept).
5. **Recommendation: build the Dan state trace (S1, section 6) first**, then the native minimum-move patch for
   fallback (iv) (fix B) and, as a separate launch, `p.MoveIgnoreFirstBlockingOverlap=1` (fix A). Fix B is the only one
   that removes the confirmed frame-rate dependence; fix A is frame-rate independent help. The unstick net (fix D) only
   if both fail.

Side finding for P18 [confirmed]: the custom-collider move calls `UCapsuleComponent::SetCapsuleSize(..., true)` six
times per Dan move (two per collider, two to restore), each with `UpdateBodyScale` (a PhysX shape update under the
scene write lock) and an overlap update. That is a per-move cost on the game thread, x FPS.

---
