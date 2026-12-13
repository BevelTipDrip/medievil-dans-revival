Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 05

## 4. Linux specifics a user process can use

### 4.1 Scheduling

| Mechanism | What it gives | Unprivileged? | Fit |
|---|---|---|---|
| EEVDF custom slice (`sched_setattr`, `sched_runtime` for `SCHED_OTHER`, 6.12+) | an earlier virtual deadline on wake-up | yes | platform study P3. On stage B, the recorder and the vblank thread |
| **rtkit** (`org.freedesktop.RealtimeKit1`, system bus) `MakeThreadHighPriority(tid, nice)` | **negative nice down to -15** (rtkit default) for our own threads | **yes**, if rtkit runs (PipeWire setups usually ship it; check `busctl --system status org.freedesktop.RealtimeKit1`) [inferred] | stage B, the vblank thread. Nice -10 weighs ~9x a nice-0 guest thread (9548 vs 1024) on the same CPU |
| rtkit `MakeThreadRealtime(tid, prio ≤ 20)` | `SCHED_RR` | yes, but the process must set `RLIMIT_RTTIME` first; rtkit demotes everything if a canary starves | **vblank / present thread only** (short bursts). Never stage B (it runs ~91%) |
| `PR_SCHED_CORE` | sibling forced idle while stage B runs (1.3) | yes (own threads) | stage B |
| `PR_SET_TIMERSLACK` = 1 ns | precise `sleep_until` | yes | vblank thread (also item G of study-deck-other-threads) |
| `futex_waitv` (5.16+) | one wait on several futexes | yes | stage B waits on "packet published" and "flip request" separately today. A combined wait is tidy, not a speed-up |
| uclamp | — | raising it needs `CAP_SYS_NICE` | no effect in active EPP mode (2.5) |
| `scx_lavd` (sched_ext) | latency-criticality ranking from wake/wait chains; overrides nice/slice semantics | starting it is root (or a Steam developer option, if one exists) | SteamOS 3.8 notes list "support for the LAVD CPU scheduler" [web]; whether it is on by default is unconfirmed. Read `/sys/kernel/sched_ext/state` (platform study §0). If LAVD is active, slices and nice are re-interpreted by it: test the rtkit / slice items under both |

### 4.2 Measurements with no root and no build (they ride on a planned run)

```sh
pid=$(pgrep -o medievil-runti)
tid=$(grep -l DrawRec /proc/$pid/task/*/comm | cut -d/ -f5)
# 1. stage B's real clock, IPC, TLB and miss profile (perf from the distrobox; perf_event_paranoid <= 2)
perf stat -t $tid -e task-clock,cycles,instructions,ls_l1_d_tlb_miss.all,ls_l1_d_tlb_miss.tlb_reload_4k_l2_miss,\
ls_l1_d_tlb_miss.tlb_reload_coalesced_page_hit,ls_tablewalker.dside,ls_refills_from_sys.ls_mabresp_lcl_dram,\
l2_latency.l2_cycles_waiting_on_fills,ex_ret_brn_misp -- sleep 10
#    "cycles / task-clock" = GHz while running: 2.4 -> section 1.2 row 1 (clock), 3.5 -> row 2 (memory)
# 2. run-queue delay: field 2 of schedstat = ns spent runnable but waiting for a CPU
for t in /proc/$pid/task/*; do printf '%s %s\n' "$(cat $t/comm)" "$(cat $t/schedstat)"; done   # twice, 10 s apart
# 3. TLB shootdown IPIs per CPU
grep -E 'TLB' /proc/interrupts   # twice, 10 s apart
# 4. clocks and power profile (the platform study's P0 logger adds these)
cat /sys/devices/system/cpu/cpu*/cpufreq/scaling_cur_freq; d=$(ls -d /sys/class/drm/card*/device|head -1)
grep '\*' $d/pp_power_profile_mode; steamosctl get-all-properties 2>/dev/null
```

- `perf` is not on SteamOS's root image. The distrobox's `perf` works against the host kernel for hardware counters.
  If the Zen 2 event names are missing, use the raw codes from the kernel's `amdzen2/*.json`.
- Light: a few counters on one thread, plus `cat`s. Tell the user it runs (the no-background-load rule).

### 4.3 Transparent huge pages: additions to the platform study [web]

- Per-size mTHP for anonymous memory (`hugepages-<size>kB/enabled`) and shmem (`.../shmem_enabled`, values `always`,
  `inherit`, `never`, `within_size`, `advise`). Boot parameters exist (`thp_anon=`, `thp_shmem=`).
- `MADV_COLLAPSE` ignores the sysfs settings, but handles **PMD size only**. mTHP needs the sysfs switch, so root for a
  test. Shipping it needs SteamOS defaults or a startup check that only reports.
- `PR_SET_THP_DISABLE` / `PR_THP_DISABLE_EXCEPT_ADVISED` exist as per-process controls. Nothing in the port sets them
  [code: no `prctl(PR_SET_THP` in `src/`].
- Partial `mprotect` / `munmap` splits a PMD mapping into PTEs (the folio stays huge, deferred split): the cost the
  platform study noted for 2 MiB. mTHP folios are PTE-mapped from the start, so tracking does not split them.

### 4.4 I/O, cgroups, other

- **io_uring for pak reads:** low value.
  - The guest reads through synchronous HLE file calls on its own threads, not on stage B.
  - The 0.6-1.1 s first-visit hitches (native run 1) are more likely pipeline builds (platform study R6).
  - Check `/proc/<pid>/io` (`read_bytes`) across a hitch before any I/O work. `posix_fadvise(WILLNEED)` on a level's
    pak at load is the cheap step if reads show up.
- **cgroups:** gamescope's session runs games in systemd user scopes [inferred]. `cat /proc/<pid>/cgroup` shows
  which. CPU controller weights there do not limit a single game. There is nothing to tune, but it tells LAVD or
  systemd-oomd behaviour apart if that ever matters.
- **NUMA:** none (one CCX, one memory controller).
- **`perf_event_paranoid`:** read it (platform study §0). At 2, user-space counting and sampling of our own process
  works. Kernel samples and IBS (`perf mem`, `perf c2c`) need ≤ 1 or root.
