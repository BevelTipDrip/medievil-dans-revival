Part of [fix-inventory](../fix-inventory.md) · section 12

## Caveats in the evidence

- **Narrow image stages:** N-4/N-5 reported ~9% shorter GPU frames; N-16 corrected it to -0.8% GPU active time (the
  rest was idle variance). Kept for correctness of the stored stages, not as a GPU win.
- **4K memory (checked statically 2026-11-03):** the crash fix at 4K is upstream's "Native 4K framebuffer pool
  (512 MB)" eboot patch with `GOW3_DMEM_MB` (the PS4's 128 MB pool ran out); both stay. The two pak values were ours
  (S2, 2026-10-20) and do nothing useful: `r.GarlicHeapSizeMB` exists in neither eboot (01.00, 01.02; UTF-16 or ASCII,
  while the same search finds `r.Streaming.PoolSize`; "Garlic" appears only in memory-report strings). This build has no
  fixed Garlic heap: at boot it allocates the framebuffer pool (512 MiB, type 3) and then **all the remaining direct
  memory as one memory pool** (6,592 MiB = 7,104 - 512 at 4K, `user/last_run.log`), committing Garlic or Onion pages
  from it per `sceKernelMemoryPoolCommit` type, so `GOW3_DMEM_MB` is the GPU-memory knob; `OVERBITE/Config/PS4/PS4DeviceProfiles.ini` sets
  `r.Streaming.PoolSize=2000` for PS4, PS4_Neo and PS4_Neo_4k, and the eboot applies Engine.ini's `[ConsoleVariables]`
  with SetBy `0x04000000` (01.00 `0x837f61`, `ApplyCVarSettingsFromIni` at `0x837fb0`; UE 4.21: SetBySystemSettingsIni,
  below SetByDeviceProfile `0x05000000`), so the pak's `[SystemSettings]` 1600 loses to the profile's 2000 (had it won,
  it would have shrunk the pool). Not yet confirmed in game (the runtime's `GetFlags` on the cvar would show the
  SetBy). T-S2's "400-800 MB PS4 pool thrashing" is wrong for the same reason; its gain, if it came from these settings, came
  from `GOW3_DMEM_MB` (unverified).
- **study-frame-cost §4** lists separate translucency at 50% and ring reuse as dropped; both were later reversed by
  measurements (N-20 / N-26: effects resolution, default 75%; N-32: ring reuse on).
- **Occlusion queries:** the 2026-10-20 inventory listed "queries off" as the default; since `57dc5c4` the default is
  queries on with HZB through the remap, queries off only where the remap's hooks do not match the eboot.
- **"Lock-free memory map lookups"** switches only `GOW3_OPTIMISTIC_CLAMP` live; `GOW3_REGION_BUCKETS` needs a restart.
- **IDs are reused** across docs and days (S1 / S2, T-S1 / T-S2, T-L1 / T-L2, T-M1, T-P1-T-P5, T-R1): the doc and date
  in this file's evidence say which.
- **01.02 gain:** T-0102-1 ran on another drive than earlier runs; version and drive were not separated. The
  comparison with upstream 1.3.8 as shipped (plan-0102.md: 0.1% low 211.9 mid-fight here vs 44.7 standing there)
  mixes game versions too.
