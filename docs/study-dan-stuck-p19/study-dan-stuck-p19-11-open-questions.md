Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 11

## Open questions

1. Which branch fails at the P19 spot (T1). Everything above R1 is a ranking until then.
2. The root capsule's placement call (OBCapsuleComponent vtable +0x800) and the 32-byte placement from collider
   vtable +0x4a8 were not decoded; if PlayerCollision had an offset the second collider could matter. The trace's
   optional per-collider rows answer it.
3. `UWorld::FindTeleportSpot` behaviour in this build (not read; fix D uses its own search with OverlapTest, 9.4).
5. The instruction in UOB MoveUpdatedComponentImpl / the commit 0x64ec60 that drops Dan's non-sweep moves (9.2).
4. Whether `Interactive_Book_Pedestal.RepelDan` really runs every tick on a pedestal (study-npc-tick-rate.md list,
   not re-read here), and where the SV pedestals are relative to the P19 door.
