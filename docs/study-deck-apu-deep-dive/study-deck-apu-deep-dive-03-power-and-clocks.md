Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 03

## 2. Power and clocks

### 2.1 What is known about the Deck's CPU frequency behaviour [web]

| Source (date) | Setup | Finding |
|---|---|---|
| Vernet, RFC cover letter and replies (LKML, 2026-07-28/30) | **OLED Deck**, amd-pstate **active**, EPP **`balance_performance`** (corrected from "LCD" in the thread), Civilization VI benchmark, single busy thread, 6 interleaved A/B runs, Welch's t-test | Default: busy core **median 2.43 GHz at 98% utilization** |
| same | global EPP `performance` | median **3.5 GHz**, p999 frame time **-40%**, 1% lows **+16%** |
| same | `min_perf` floor at nominal on the busy core | median 3.5 GHz, but **p999 +13-21% worse**. Vernet suspects the SMU's shared CPU/GPU budget (not confirmed: no CPU contention in the traces) |
| same | `epp_boost` (per-core EPP `performance` while a core was ≥50% busy in the last 300 ms; RFC, not merged) | median 3.5 GHz, 1% lows **+31.8%**, p99 +4.1%, average FPS unchanged |
| same, reply | trace analysis | **"any block longer than ~0.2 ms resets the busy core to a sticky ~2.4 GHz plateau"**. EPP governs how fast the core recovers after a sleep, not whether it drops |
| Chips and Cheese (2023-03, LCD, schedutil era) | clock ramp | 1.4 → 1.7 GHz in 0.27 ms, hundreds of ms at 1.7, ~1 s to full clock; L3 "basically missing" in latency tests on default settings |

What it means for us [inferred]:
- **Stage B fits the regressing pattern exactly.** It is busy 91%, but it blocks every frame: in `flip_present` (~1
  ms of waits, run 3), for the recorder (`RunWriteData` ~250 us twice a frame), and when stage A has not published.
  Any of these over 0.2 ms puts it back on the 2.4 GHz plateau.
- The same holds for the game's submit thread (its ident-64 wait, ~6 ms a frame), the recorder (7.3k sleeps/s) and
  stage A.
- Vernet's case is one busy thread. Ours is 3-4 busy threads plus a GPU at ~90%. So the SMU has less spare budget,
  and the `performance` gain can come out smaller, or negative if the GPU loses clock. Measure the GPU clock in the
  same run.

### 2.2 Per-core boost and preferred cores

- All four cores have the same 3.5 GHz ceiling [web]. A single busy core does not boost above it when the others
  idle. Idle cores only leave budget to the busy core and the GPU.
- CPPC preferred-core rankings (amd-pstate `prefcore`, Linux 6.9+) only matter when the platform reports different
  `highest_perf` per core. On a 4-core monolithic APU they are probably equal [inferred]. Read
  `/sys/devices/system/cpu/cpu*/cpufreq/amd_pstate_highest_perf` and `amd_pstate_prefcore_ranking`. If they differ,
  `DedicateCore`'s choice of "the highest core ID" should take the top-ranked core instead (`gow3_threads.h:117+`
  [code]).
- **Per-core clock limits exist on Van Gogh** (amdgpu `pp_od_clk_voltage`, `p <core> <0=min|1=max> <MHz>`, after
  `power_dpm_force_performance_level=manual`) [web, kernel commits]. It is root only. A per-core *min* on stage B's
  core is a `min_perf` floor by another name, the thing that regressed p999 in Vernet's data. And the `manual` level
  also switches the GPU to manual clock ranges. Not recommended beyond one curiosity run.

### 2.3 The CPU/GPU power split

- The SMU balances one budget (~15 W socket on the Deck; the QAM TDP slider lowers the cap). A GPU-bound load leaves
  the CPU 2-3 W [web, C&C].
- Measured here [log]:
  - GPU pinned at 1600 MHz: the CPU fell to ~2 GHz;
  - auto clocks: the GPU sat at 800-1200 MHz at ~90% busy, so the SMU already limits the GPU in favour of the CPU.
- **GPU power profile.** Van Gogh has workload profiles `CAPPED` (8, power-focused) and `UNCAPPED` (9,
  performance-focused) in `pp_power_profile_mode`, added in Linux 6.4 [web]. `steamosctl set-gpu-power-profile`
  wraps the file [web].
  - Which profile Steam sets with and without a frame limit is unknown. Read `pp_power_profile_mode` (the `*` row)
    during a run, no root.
  - If it reads `CAPPED` while we run uncapped, one launch with `UNCAPPED` is a cheap test of the GPU leg. It may
    cost CPU clock: watch both.
- **TDP slider:** leave it at the default (off / 15 W). Lower caps only take from both sides.

### 2.4 SteamOS's power daemons and what a user can change [web]

| Tool | What | Root? |
|---|---|---|
| `steamos-manager` (user daemon on the session bus; a root daemon behind it on the system bus) via `steamosctl` | `get/set-cpu-scaling-governor`, `get/set-cpu-boost-state`, `get/set-tdp-limit`, `get/set-gpu-performance-level` (auto/low/high/manual/profile_peak), `get/set-manual-gpu-clock`, `get/set-gpu-power-profile`, `get/set-performance-profile` | **no** (session D-Bus, the privileged part is the daemon's). The list comes from a third-party man page and the project README: check with `steamosctl get-all-properties` |
| sysfs `energy_performance_preference`, `scaling_governor` | EPP / governor per CPU | yes |
| amd-pstate mode (`/sys/devices/system/amd_pstate/status`) | active / passive / guided | yes |
| `epp_boost` | not in any shipped kernel (RFC); SteamOS 3.8 was on Linux 6.16, and plan-linux-deck records 7.2.7 on this Deck | — |

- In **active mode** the `performance` governor pins EPP to 0 (performance) on every CPU. That is the "global
  `performance`" row above. In passive or guided mode it would pin the frequency request to max.
- So `steamosctl set-cpu-scaling-governor performance` should reach the measured +16% / -40% configuration without
  root. Confirm the driver first (section 0 of the platform study prints it).
- It reverts with `... powersave`, and probably at reboot or session restart [inferred].

### 2.5 What can favour stage B's clock, and what cannot

| Route | Mechanism | Root | Verdict |
|---|---|---|---|
| Governor `performance` (steamosctl) | EPP 0 on all cores: no sticky plateau after sleeps | no (if steamosctl works) | **test first** (rank 2) |
| Stage B never blocks > ~0.2 ms when the wait will be short | bounded spin (≤ 150-200 us, `_mm_pause`) before the futex sleep in stage B's own waits (packet ring empty, recorder hand-off, `flip_present`'s short waits) | no | test after the governor run. It works with any EPP. Costs power, which the platform study's P5 counts against spinning. Spin only on stage B, only when it is the bottleneck (91% busy) |
| Dedicated core + per-CPU PM QoS (`/sys/devices/system/cpu/cpuN/power/pm_qos_resume_latency_us` = 0 on stage B's CPU) | keeps that CPU out of deep C-states, the likely cause of the reset [inferred] | yes | measurement only; ship only through the spin route |
| uclamp (`sched_setattr` `SCHED_FLAG_UTIL_CLAMP_MIN`) | feeds schedutil | raising it needs `CAP_SYS_NICE` | **no effect in active mode**: the hardware picks the frequency (the LKML thread's point) |
| `min_perf` / per-core min clock | floor | yes | regressed p999 13-21% in Vernet's data. Avoid |
| Cutting spin elsewhere | stage A's yield-spin shows up as **kernel time** on the GPU thread: 3.4-9.6 ms per slow frame (run 8 stall lines, `getrusage(RUSAGE_THREAD)` at submission end, `liverpool.cpp:1981`) [log/code]; the recorder's 20 us spins; the DrawPrep workers | no | more budget for the busy cores and the GPU (platform study P5). Already in the work queue |
