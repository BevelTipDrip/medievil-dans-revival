Part of [plan-linux-deck](../plan-linux-deck.md) · section 08

## 7. Proposed order, with tests

Each launch needs the user's go and changes one thing. Builds and deploys never overlap a run on the Deck. A run on the
PC is not affected by Deck builds, but Deck builds over SSH should not overlap the user's PC measurement runs either
(memory rule).

| Step | What | Test / exit criterion |
|---|---|---|
| **S0** | Deck facts, no launch: `cat /etc/os-release`, `uname -r`, `ldd --version`, `which rsync python3 distrobox podman vulkaninfo`, `vulkaninfo --summary` (Mesa version, VANGOGH), `vulkaninfo` memory heaps / types, BIOS UMA size, free space | The table in §2 filled with Deck values. Decides: glibc for the build container, Mesa ≥ 25.3 (PR #69), the heap sizes U1 works with |
| **S1** | SSH + keys + layout (§6) | `ssh deck true` with no prompt; deploy and pull back a test file; `next-run.env` written and read back |
| **S2** | Proton baseline with the current `lab` Windows package (§4), 1280x800 (or 720), console quality, limit 30. Two spots: crypt spawn, graveyard | `last_run.log` pulled. FPS, 1% / 0.1% lows from the per-second lines, stage-B busy, host-copy waits; then one run with `GOW3_GPU_PROFILE=1`. Compare with the upstream numbers (§1.5) |
| **S3** | Build environment: distrobox `mdev`, deps, `build.sh`, `build.sh --test`, AppDir | Builds with clang; unit tests pass; `out/MediEvil.AppDir/AppRun --vulkan-info` on the host lists RADV VANGOGH. Fix `lab` compile breaks (expected small, all behind `_WIN32` guards), one commit each |
| **S4** | Must-have fixes: port PR #68 (AvPlayer join); `appimage.sh` bundles an allowlist (SDL3, FFmpeg libs, xxHash and their non-system dependencies), the #13 follow-ups and PR #70 README corrections; drop or repair `vulkan_check` and its test | Unit tests; `ldd` of the AppDir shows no bundled libzstd / libexpat / libwayland / libdrm. First native launch (the user's go): five starts in a row pass the logo into the crypt |
| **S5** | Native baseline, same spots and settings as S2 | Native vs Proton, one launch each. If native is not ahead, look at the faults and the decommits first (L2, U4) |
| **S6** | Handheld settings, one per launch: tick = cap (L1) first, then `display_vrr=0` / fixed cap, effects 50, render scale, quality | CPU usage drop from L1 (`/proc/stat` sampled by the run script, or the Steam overlay), lows and frame time at 30/40. Ends in the Handheld preset |
| **S7** | RADV GPU diagnosis (L6): per-pass profile at 800p compared with the same passes on the PC; RGP capture of a slow pass; one-launch diagnostics (`RADV_DEBUG=nohiz`, feedback-loop layouts off, `GOW3_SKIP_READ_BARRIERS=0` A/B) | Name the cause of the 10-25x passes; a fix shows up as GPU ms per frame in the profile. Also check #40's flicker |
| **S8** | U1 heap audit and sizing; L2 Linux keep-views; L3 waits; U4 uffd A/B | Heap log line and no "memory pressure" lines in a 10-minute run; decommit cost (add a Linux counter); toggle A/B within one launch where a toggle exists |
| **S9** | Probes for U2/U5 on the Deck (`sparse_host_probe`, `host_import_probe`, standalone) | Can mapped DEVICE_LOCAL\|HOST_VISIBLE memory back the arena? Cached-host read bandwidth vs carve-out |
| **S10** | U2 behind a toggle bit; U3 after it | A/B in one launch through `GOW3_TOGGLE_FILE`: render-pass ends from uploads → ~0, stage-B µs per draw, lows. Then the same A/B on the PC (ReBAR) |
| **S11** | U5 decision | Only if S9 passes and S10 leaves uploads or faults as a measured limit. Its own design doc first |
| Later | Release: AppImage on the fork's releases, README-Linux "tested on Steam Deck" with numbers | the user's go to publish |
