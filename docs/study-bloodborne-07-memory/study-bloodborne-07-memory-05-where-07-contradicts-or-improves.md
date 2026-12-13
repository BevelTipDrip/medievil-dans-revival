Part of [study-bloodborne-07-memory](../study-bloodborne-07-memory.md) · section 05

## 4. Where 0.7 contradicts or improves design-u5-deck-memory.md (changes to make there)

1. **Summary / §2 "Bloodborne's road".**
   - 0.7's Deck path is the layer module, not "bound in place into the sparse arena".
   - "host copies 0/frame" counts waits, and small constants are still copied on the Deck (1.4).
   - The ~80 min device loss came from overlapping **udmabuf imports**, not from eager allocation. The eager-allocation
     lesson is "~1.5 GB allocated never used" (heap grow).
2. **§3 PS4 type as the policy input.**
   - 0.7 dropped the type entirely (`buffer_residency.cpp:614-616`) and, on an integrated GPU, puts every class in
     place at once.
   - Keep the fault map by type as a diagnostic. Replace "one toggle bit per in-place class, ordered by type" with one
     buffers-in-place switch plus debug bits (read-only > 16 KiB / GPU-written / texture sources).
   - Re-order U5-5 / U5-6 by binding kind, not by PS4 type.
3. **§4 chunks.**
   - Keep the lazy 256 MiB grid, but give the MediEvil-specific reasons:
     - one 5 GiB pool block;
     - UE4 recommit churn (never a chunk per commit);
     - Bloodborne's whole-allocation chunks need its heap-grow hook.
   - Add 0.7's details:
     - make the Vulkan allocation with the runtime lock released;
     - an optional made-ahead thread;
     - `memset` on release;
     - the `DmaBufWorks` check incl. CPU read speed;
     - the GTT `Memory:` line.
4. **§5 binding.**
   - State the trade-off explicitly. The arena is per block and indifferent to grid cells and fragmented runs. The
     layer module needs whole-chunk, physically contiguous bindings or a shader page table; Bloodborne needed heap
     fences and still saw piece-boundary vertex explosions.
   - The arena first remains right for MediEvil, but it is now Bloodborne's legacy AMD-only path (less tested).
   - Add L2 (stable VA → phys over decommit / recommit) as a hard prerequisite of in-place binding, its own step.
5. **§7 "a new wait class".** 0.7's Deck item (63.5 → 65) was a **write-after-read** wait: CPU-side command-processor
   writes (`DumpConstRam`, DMA, fills) over memory the GPU still reads in place. It was not about stage A reading
   GPU-written data. Add:
   - DMA / fills on the GPU in stream order when the range is in place;
   - const-RAM dumps waiting only for in-place reads (`gpu_reads`), not for every queued packet;
   - ordered tasks reading guest memory counted as recording-thread reads;
   - pending-GPU-write constants bound in place.
   Keep the read-after-write part (`WriteTicks`) for stage A reads of GPU-written ranges.
6. **§8 fences.**
   - Replace "GPU idle after the last submission's tick, with an overlap of K submissions" with 0.7's pacing: the lock
     released at decode; a frame's first K=2 submissions free; later submissions and `sceGnmSubmitDone` wait for the
     previous frame's **GPU completion**; GPU idle IRQ via the signal thread with a generation check.
   - The leak watchdog needs a MediEvil signal (not Bloodborne's libc counts).
   - WRITE_DATA: `vkCmdUpdateBuffer` for all sizes (not a marker for ≤ 8 bytes); > 8 bytes invalidate images.
   - Batching defaults: 2000 us, idle flush under 64 KiB backlog, drain flush, decoder idle 0.2 ms.
   - EOP markers need the target in a chunk: U5-4 must follow U5-3, as planned. Under the copy model U5-2 is the signal
     thread only.
7. **§9 constants.** U5-9 contradicts 0.7's default. 0.7 keeps ≤ 16 KiB read-only bindings copied even on the Deck
   (buffer renaming in decode order); `BB_CONSTANTS_IN_PLACE` is opt-in. Make U5-9 an experiment after item 5's waits,
   and compare with ring dedup (`BB_RING_DEDUP`, hash-based, in our port the C-rated "ring reuse").
8. **§11 failure modes.** Add:
   - heap-piece / grid-boundary crossings;
   - texture eviction write-backs after unprotect;
   - dead images deleted after the address was reused;
   - the pin/punch race;
   - #32 still open (soak with the texture cache under pressure).
9. **§1 scope (Windows).** 0.7 does run in place on Windows (host import or private regions), so "no Vulkan memory at
   fixed guest addresses" is too strong. But MediEvil's pool does not fit "one mapping per allocation"; keep Windows
   out, with that reason.
10. **§2 table.** Update the 0.5 refs (`buffer_cache.cpp:406-408` etc.) to the 0.7 paths above.
