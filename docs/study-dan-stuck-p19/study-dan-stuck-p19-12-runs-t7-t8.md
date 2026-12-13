Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 12

## 10. Runs T7 / T8 (2026-11-27)

- **T7, 60 FPS lock, trace only (dumps 20261127-0420xx..0422xx):** the user could not get Dan stuck at the drain pipe /
  farmhouse corner: "he just slides off; at 247 FPS he can 'stand' in the air at that spot". `dan_trace.py --compare`
  (237 stuck dumps vs 60): start-penetrating moves 488-904 vs 0-6, stuck calls 116-211 vs 0, walking with no floor
  620 vs 0, step-up forward probe median 0.10-0.24 vs 1.3-1.4 cm, step-up up-sweeps blocked at t = 0 up to 995 of
  1,251 vs 14-53 of 634-3,515. Frame-rate dependence: confirmed.
- **T8, 237 FPS, fix D + trace (run 2026-11-27 05:00):** the user: "the fix worked, Dan no longer gets stuck, I tried
  for quite a while at 240 FPS". 23 unstick lines, almost all 2.3-2.4 cm along the blocking normals (one 8.5 cm, one
  25.2 cm). Gap: twice at (68192.5, -8387.4, 989.4), stage 2 about 1 m up, "no free spot (86 candidates within 60 cm
  and LastSafeLocation tested, 86 occupied); left in place" — the stage-2 search should look downward to the floor.
  Correction (the user, 2026-11-27): he never felt stuck in that run; after both moments Dan moved on by himself (the
  next fix D lines are elsewhere; the second had 2 of 460 moves pointing out of their surface: pushing into the wall,
  turning the stick freed him). A small downward search is still worth having; stage 2 may also skip states where the
  stick pushes into the blocking surface.
- **The user, 2026-11-27:** movement generally feels fine; interpolated fixed-step movement is too heavy-handed; clamp
  the step-up probe, the pull-back and the first move from rest to a minimum. Even at 60 FPS Dan gets hung up on
  raised tiles / bumped-out geometry when starting from a stop; at 30 FPS he steps over while holding the stick; at
  240 FPS he can get hung up at full speed (screenshot: raised broken paving slabs by the SV quay,
  research-data/dan-stuck-research-20261126/snag-raised-slabs-20261127.png). So the minimums target 30 FPS sizes.
