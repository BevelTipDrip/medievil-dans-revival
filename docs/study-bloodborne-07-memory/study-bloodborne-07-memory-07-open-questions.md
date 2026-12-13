Part of [study-bloodborne-07-memory](../study-bloodborne-07-memory.md) · section 07

## Open questions

1. Does MediEvil's UE4 RHI use the constant engine (`DumpConstRam`) or `DMA_DATA` over buffers the GPU reads? (Step 1.)
2. How often does UE4 recommit pool memory at another physical address on Linux, and does L2 make it stable? (Steps 1-2.)
3. RADV `VK_AMD_buffer_marker`, marker visibility, GPU write bandwidth into type 5, GTT for 5.4 GiB of chunks (step 0).
4. A MediEvil signal for the overlap leak watchdog (Bloodborne counts its libc's live allocations).
5. Is #32's lead (texture eviction under memory pressure) a risk here? The Deck's texture cache runs near its budget
   once chunks share GTT.
