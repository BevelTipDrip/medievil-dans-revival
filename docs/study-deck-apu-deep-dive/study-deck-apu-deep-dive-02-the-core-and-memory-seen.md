Part of [study-deck-apu-deep-dive](../study-deck-apu-deep-dive.md) · section 02

## 1. The core and memory, seen from stage B

### 1.1 Numbers [web]

| Item | Zen 2 / Van Gogh | Note for stage B |
|---|---|---|
| Clocks | 2.4-2.8 GHz base, **3.5 GHz max on every core** (no higher single-core boost) | per-core frequency through CPPC (amd-pstate). Idle cores give power to the busy ones and the GPU, but no core goes above 3.5 |
| L1D | 32 KiB, 8-way, 4-5 cycles; 2 loads + 1 store a cycle | |
| L2 | 512 KiB private, 8-way, 12 cycles, inclusive of L1 | the per-thread hot set should fit here |
| L3 | **4 MiB for the whole APU** (one CCX), 16-way, ~38-40 cycles at full clock; a **victim cache** of the L2s | Chips and Cheese found it "basically missing" from latency tests on default power settings (2023, schedutil) |
| DRAM | **~150 ns** (LCD, LPDDR5-5500, 88 GB/s peak); OLED LPDDR5-6400, 102.4 GB/s peak, latency not published | the CPU alone reached ~25 GB/s; the GPU over 70 GB/s. A 150 ns miss is ~360 cycles at 2.4 GHz and ~525 at 3.5 |
| Out of order | ROB 224, load queue 44, store queue 48, **up to 22 outstanding L1D misses** | memory-level parallelism is the lever: independent misses overlap, dependent ones (pointer chains) do not |
| L1 DTLB | 64 entries, fully associative, any page size; **coalesces contiguous 4 KiB pages** (PMU events `ls_l1_d_tlb_miss.tlb_reload_coalesced_page_*`) | 7-cpu: "behaves as 192 entries in 4 KiB mode" |
| L2 DTLB | 2,048 entries, 16-way, 4 KiB and 2 MiB | 8 MB of reach with 4 KiB pages |
| L2 ITLB | 512 entries | 2 MB of code with 4 KiB pages |
| Page walk | **2 walkers**, a 64-entry page-directory cache (PML4E/PDPE) | a walk whose PTE line misses the caches costs a DRAM trip |
| Branch prediction | L1 BTB 512, L2 BTB 7,168, 4,096-op op cache; **mispredict ~18 cycles**; return stack split 2×15 under SMT | indirect calls through closures (`UniqueFunction`) are what to watch |
| SMT | retire queue/ROB, store queue and micro-op queue **statically partitioned** between busy siblings; caches, TLBs and schedulers competitively shared (Mike Clark, AMD) | a busy sibling halves stage B's out-of-order window: fewer overlapping misses |
| TLB shootdown | **no INVLPGB** (Zen 3+; Linux uses it since 6.15) | every `munmap` or permission revoke on a shared mm sends IPIs to every CPU running the process |
| Power | APU capped near 15-16 W, shared; the GPU can take over 10 W with the CPU left 2-3 W (Chips and Cheese) | GPU work saved is CPU clock gained, and the reverse |

### 1.2 What 4.7x is made of [inferred, from [log] numbers]

Deck packet 11.04 us, PC 2.35 us (run 3, sections on). The 7800X3D runs at ~5.0 GHz in this load.

| Assumption | Deck cycles a packet | PC cycles | Cycle ratio | Clock share | IPC share (Zen 4 vs Zen 2, ~1.3x) | Left for caches and DRAM |
|---|---|---|---|---|---|---|
| Stage B at 2.43 GHz (Vernet's median for a busy thread) | ~26.8k | ~11.8k | 2.3x | 2.06x | 1.3x | **~1.7x** |
| Stage B at 3.5 GHz | ~38.6k | ~11.8k | 3.3x | 1.43x | 1.3x | **~2.5x** |

- The memory-heavy parts (texslow 6.7x, vertex 5.6x, obt_sync 6.3x) sit above the average in both cases. That fits a
  memory share either way.
- **Which row holds is the first measurement** (section 4.2, `perf stat`). It decides between "fix the clock" (row 1)
  and "fix the memory pattern" (row 2).
- Either way, ~1.7-2.5x of the gap is the 4 MiB L3 and 150 ns DRAM. A draw's 26-39k cycles hold room for ~50-75
  serialized DRAM misses at 2.4 GHz [inferred]. Cutting dependent misses is the code-side lever.

### 1.3 SMT and stage B

- **Measured** [log, plan-linux-deck.md "Decode pacing"]: with a dedicated core and a free sibling (Linux
  `DedicateCore`), stage B busy fell from 79% to 70%: ~11% less stage B time for the same work. FPS did not follow,
  because the game's threads were squeezed onto 6 of 8 CPUs.
- **Why** [web]: Zen 2 splits the ROB, store queue and micro-op queue in half while both siblings run. Stage B lives
  on overlapped cache misses, which need a large out-of-order window.
- **New route: core scheduling** [web, kernel doc].
  - What it does: `prctl(PR_SCHED_CORE, PR_SCHED_CORE_CREATE, <stage B tid>, PR_SCHED_CORE_SCOPE_THREAD, 0)` gives
    stage B its own cookie. While stage B runs, its sibling may run only tasks with the same cookie, so it is "forced
    idle". When stage B sleeps, the sibling runs anything.
  - Permission: ptrace read access to the target, which a process has to its own threads. No root.
  - Kernel: needs `CONFIG_SCHED_CORE` (check `zcat /proc/config.gz | grep SCHED_CORE` on the Deck).
  - Against the dedicated core: it takes the sibling only while stage B runs (~91% of the time today, less once it is
    faster), and it moves no other thread's affinity.
  - Caveats: the kernel doc warns of synchronization overhead and says core scheduling "isn't guaranteed to beat"
    SMT off. One forced idle CPU out of 8 is still expensive when the game wants 3+ cores.
  - Test: a toggle (apply or clear the cookie live), A/B in one launch. Report stage B us per draw, FPS, the game's
    ident-64 wait and per-thread run delay (section 4.2). Expected: stage B -5-10% per draw; FPS anywhere from -5% to
    +5% [inferred].
- **Draw-prep workers are SCHED_IDLE, which does not keep them off stage B's sibling** (study-deck-other-threads §3).
  With core scheduling on stage B they cannot share its core while it runs. That takes the place of "2 workers" as a
  sibling fix, but not as a CPU-budget fix.

### 1.4 TLB and page walks: what the platform study did not cover

1. **PTE coalescing plus mTHP** [web: kernel PMU list, transhuge doc; coalescing rules partly undocumented].
   - The L1 DTLB merges neighbouring 4 KiB PTEs into one entry when the pages are virtually and physically contiguous
     with equal attributes. The size is 16-32 KiB, depending on the source.
   - Linux's multi-size THP gives exactly that contiguity, with no 2 MiB alignment:
     - anonymous memory: `/sys/kernel/mm/transparent_hugepage/hugepages-{16,32,64}kB/enabled`;
     - shmem, our guest memfd: `.../hugepages-64kB/shmem_enabled`. The `advise` value makes it opt-in through
       `MADV_HUGEPAGE` on our mappings.
   - For the guest memory it fits unusually well:
     - guest pages are 16 KiB, so write tracking `mprotect`s whole 16 KiB runs, which leaves 4 KiB groups with equal
       permissions;
     - UE4 decommits in 64 KiB units, so a 64 KiB folio is freed whole by the hole punch, never split;
     - the 2 MiB route in the platform study (M1/M4) splits a PMD on every 16 KiB `mprotect` and every 64 KiB punch.
   - Root: the per-size sysfs switches, one launch, revert at reboot. `MADV_COLLAPSE` covers PMD sizes only.
   - Measure first (no root): `perf stat -e ls_l1_d_tlb_miss.all,ls_l1_d_tlb_miss.tlb_reload_coalesced_page_hit,ls_l1_d_tlb_miss.tlb_reload_4k_l2_miss,ls_tablewalker.dside -t <DrawRec tid>`.
     If 4 KiB L2 misses and D-side walks are a few per draw or more, mTHP is worth a launch.
2. **Shootdowns without INVLPGB.**
   - Zen 2 invalidates other CPUs' TLBs by IPI. Every pool decommit (`munmap` + `mmap` on Linux, L2 in
     plan-linux-deck), every write-revoking `mprotect` (~4 a frame, ~770 pages [log, run 8 stall lines]) and every
     `fallocate(PUNCH_HOLE)` of mapped pages sends one to each CPU currently running a thread of the process, stage B
     included.
   - Each IPI costs the receiver an interrupt and the flushed entries [inferred: a few us].
   - Test (no root): `grep TLB /proc/interrupts` before and after 10 s of the heavy view, per CPU. Stage B's CPU is
     known when it is dedicated.
   - At more than ~2k/s on stage B's CPU, L2 (keep-views on Linux) moves up the queue: it removes the decommit
     shootdowns.
3. **2 page walkers, 64-entry page-directory cache.** Hits in the upper levels are cheap. The PTE line itself misses
   when the working set is large. Huge pages remove that level, and mTHP coalescing removes many of the walks
   altogether.

### 1.5 Prefetching for a pointer-chasing thread

- **Hardware prefetchers** (L1 stride and next-line, L2 stream and up/down [web, AMD guides via 7-cpu/C&C]) see only
  regular address streams. Hash buckets, page-table slots and slot vectors indexed by IDs look random to them. The
  sequential copies (register blocks, record chunks) are already prefetched.
- **The L3 is a victim cache.** A line that stage A (or a DrawPrep worker) reads or writes lands in *its* L2, not in
  the L3. Stage B then pulls it core to core. A helper thread warming data for stage B therefore buys about an
  L3-class access, not an L2 hit [inferred from the victim design].
- **Software look-ahead in stage B** [inferred, code idea]:
  - Stage B receives packets from a ring that stage A fills ahead (`published` > `consumed`, `vk_draw_pipe.h:272`).
    When it starts packet N, it can issue `__builtin_prefetch` for packet N+1's lookup targets, once their addresses
    are known from the packet:
    - the buffer-cache direct-mapped table slots for the vertex, index and storage ranges;
    - the image-descriptor cache slots for the texture sharps;
    - the `SlotVector<Image>` entries the memoized set will touch.
  - Up to 22 misses can be in flight, so 5-10 independent prefetches overlap with packet N's ~10 us of work.
  - Zen 2 counts the result: `ls_sw_pf_dc_fill.*` (useful), `ls_inef_sw_pref.*` (wasted). These go in the perf list,
    so the gain can be checked without guessing.
  - Expected: 0.3-1 us a draw if a large share of the per-draw misses are these lookups; 0 if they already hit L2
    [inferred]. Effort S-M (the addresses come from packet fields stage A already decoded). Risk L: a prefetch never
    faults.
- **Batch independent lookups inside one draw.** `ObtainBuffer` runs 3-4 times a draw (study-stage-b-per-draw C5).
  Computing all keys first and probing after turns 3-4 dependent miss chains into overlapping ones. This pairs with
  C4 (one recorded command per draw).

### 1.6 Working set and data layout

- **What shares the 4 MiB L3:** the game's own threads (guest code and data), stage A, B and the recorder, the
  DrawPrep and copy workers, Mesa/RADV, Wwise. At ~65 FPS each frame's per-draw state is touched once per draw, so
  only what stays in stage B's 512 KiB L2, or in the L3 between draws, is cheap.
- **Rules that pay on this core** [inferred, standard]:
  - **Hot/cold split** of the per-draw objects. Keep the fields the memo-hit paths read (image ID, view, layout state,
    region stamp, last-use tick) in a dense parallel array indexed by slot ID, and the creation-time data in the
    `Image` object. The texset memo hit (0.85 us on the Deck, 5.7x) is a loop of image checks that each fetch an
    `Image`: one line each instead of several.
  - **32-bit IDs instead of pointers** in memo keys and tables: twice as many entries per line.
  - **Open-addressing tables that store the hash or key in the slot** (`tsl::robin_map` with `StoreHash`), so a probe
    does not chase into the value. The direct-mapped buffer table is already the right shape. Check its slot size
    with `pahole` (distrobox, no root).
  - **No allocation on the per-draw path**: the `std::function` per signal (study-stage-b-per-draw §3) touches the
    allocator's metadata as well as the object.
- Measure before changing (`perf stat`, no root):
  - `l2_latency.l2_cycles_waiting_on_fills` (×4 ÷ L2 misses = average L2 miss latency in core cycles, both threads);
  - `ls_refills_from_sys.ls_mabresp_lcl_dram` (demand fills from DRAM);
  - `ls_refills_from_sys.ls_mabresp_lcl_cache` (from the L3 or another core).

  These give stage B's DRAM misses a draw and the real latency under the GPU's bandwidth load. The 150 ns figure was
  measured with the GPU idle.

### 1.7 False sharing between stage A, stage B, the recorder and the copy threads [code]

`vk_draw_pipe.h:272-277` aligns `published`, `consumed` and `wake` to 64 bytes: good. `vk_scheduler.h` does not
separate fields written by different threads:

| Fields, in declaration order (`vk_scheduler.h`) | Writers | Readers |
|---|---|---|
| `num_pending_ops` (:1070), next to `pending_polls` and the pending-ops queue and mutex | stage B / A | every draw (`PopPendingOperations`, one atomic load per draw) |
| `chunk_lock` (:1089) | whoever records: stage B on every `Record` | — |
| `wake_deadline_ns` (:1162), `recorder_busy`, `queued_chunks` (:1170), `recorder_sleeping` | the recorder and stage B | stage B on every kick |
| `host_copies_done` (:1174) | the copy threads | stage B |
| `deferred_signals_issued` (:1189) | stage B | the recorder |

- Each write by one thread invalidates the line in the others' L1/L2. Inside one CCX the next access is a
  core-to-core transfer, of the order of an L3 hit or worse at a low fclk [inferred].
- **Fix:** group the fields by writing thread, one `alignas(64)` group per writer. Effort S, risk L.
- Expected: small but certain, 0.05-0.2 us a draw [inferred]. It also removes noise from every stage B measurement.
- **`Gow3Stats` counters** (`gow3_toggles.h:116-279`, ~64 `fetch_add` sites) are adjacent `inline std::atomic`
  globals. They are written from several threads whenever `GOW3_FRAME_STATS` is on, which is every Deck run.
  - Locked RMWs on shared lines inflate the stage B figures the Deck decisions rest on.
  - Per-thread counters summed at print time remove that. This matters for measurement, not for players.
- `perf c2c` would find false sharing directly, but on AMD it needs IBS. That is probably root or
  `perf_event_paranoid` ≤ 1 [inferred]. Use the table above instead.

### 1.8 Branch prediction

- Per draw, stage B makes ~6 `Record` calls (closures built for the recorder), dispatches its ordered tasks through
  `UniqueFunction`, and runs the memo lookups' data-dependent branches.
- The L2 BTB (7k) and the indirect predictor cover a loop this size. The recorder thread pays the closures'
  *indirect calls*, not stage B [code].
- Measure `ex_ret_brn_misp` and `ex_ret_brn_ind_misp` against `ex_ret_brn` on DrawRec. Below ~1 mispredict per
  100 instructions, leave it; PGO (platform study B3) is the general answer.

### 1.9 Bandwidth shared with the GPU

- The GPU is ~90% busy and can pull over 70 GB/s; the CPU alone ~25 GB/s [web].
- Under GPU load the CPU's DRAM latency rises (loaded latency), and on Van Gogh mclk follows fclk (platform study P0).
- So **GPU bandwidth saved shortens stage B's misses** as well as freeing power [inferred]. Examples: effects
  resolution, VRS (platform study R3), fewer full-screen passes.
- The loaded latency is what `l2_latency` measures in a real run (1.6).
