Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 03

## 2. Penetration resolution in this build [confirmed]

`SafeMoveUpdatedComponent` (0x1edadb0): the move runs with flags 4|8 (the cvar is 0), so any initial overlap blocks it
and returns `bStartPenetrating`. Then `ResolvePenetration(GetPenetrationAdjustment(Hit), Hit, Rot)` and, if that moved
Dan, a retry of the original move.

`UMovementComponent::ResolvePenetrationImpl` (0x1edafc0), branches as in 4.21 (no fifth "original move" branch):

| Branch | Code | Move |
|---|---|---|
| (i) | 0x1edb063-0x1edb0ea, 0x1edb1a9 | OverlapTest at TraceStart + MTD with the shape inflated by 0.1; clear -> teleport by the MTD (no sweep) |
| (ii) | 0x1edb0f0-0x1edb168 | flag 4 cleared; sweep by the MTD with a hit |
| (iii) | 0x1edb1e9-0x1edb2ab | if (ii) started penetrating: second MTD from that hit (UCMC +0x478, clamped), sweep by MTD1 + MTD2 |
| (iv) | **0x1edb2ad-0x1edb380** | MoveDelta = ConstrainDirectionToPlane(Hit.TraceEnd - Hit.TraceStart) (= this frame's attempted Delta); if non-zero, sweep by MTD + MoveDelta |

01.00: same function at 0x1ed8340, (iv) at 0x1ed862d; the 0x2a bytes of (iv)'s set-up are byte-identical:
`488b4c2418 498b4500 4c89ef c5fb10414c c5fb104940 c5f85cc1 c5fa104954 c5f25c4948 ff90d8040000`.

The stuck path [confirmed]: MoveAlongFloor -> SafeMove start-penetrating and not resolved -> SlideAlongSurface ->
still penetrating -> OnCharacterStuckInGeometry -> bJustTeleported -> PhysWalking does not recompute velocity from the
(zero) displacement (the test at 0x65205a). So while stuck Dan's velocity is CalcVelocity's: full input reaches 812 cm/s
in ~0.16 s (5120 cm/s^2) and stays there; each frame's attempted move is 812 x dt.
