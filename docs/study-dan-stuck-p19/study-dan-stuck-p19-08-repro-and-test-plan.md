Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 08

## 7. Repro and test plan

Each step is one launch with the user's go; no periodic logging; medievil.ini re-read before each launch.

| # | Build / change | Where / what | Expect / decides |
|---|---|---|---|
| T1 | dev build + `GOW3_DAN_TRACE=1`, 237 cap | Sleeping Village, the door of the screenshot (arched door, drain pipe with a low spout, kerb): walk and attack into the corner between arch and pipe, push away with the stick, 2-3 min; also fight an enemy there | auto or hotkey dumps. Read: which branch the last frames end in, MoveDelta / MTD lengths, step-up onto the spout or kerb, impulse rows |
| T2 | same, cap 60 (then 30 if the limiter allows) | same routine, same time | the same corner should produce fewer or no dumps; compare standoffs (M rows' distance to the surface), (iv) lengths, step-up results |
| T3 | fix B on, 237 | same | stuck frames end in a successful (iv); no wedge in the same time. Watch for visible pops |
| T4 | fix B off, `GOW3_UE4_CVARS=p.MoveIgnoreFirstBlockingOverlap=1`, 237 | same | fewer resolves (moves out of an overlap pass directly); watch NPCs and projectiles for odd hits |
| T5 | `p.PenetrationPullbackDistance=0.5` alone | same | fewer repeated start-penetrating moves |
| T6 | regression pass with the chosen fix | Scarecrow Fields grinder, a book pedestal, pushables, stairs and ledges in SV / Hilltop | no new behaviour beyond the fix's |

Determinism aid if the spot does not reproduce: a manual save next to the door (the user's save rules), and a fixed
camera; the trace's location rows give the exact capsule position to return to.
