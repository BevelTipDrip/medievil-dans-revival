Part of [study-bloodborne-07-memory](../study-bloodborne-07-memory.md) · section 01

## Answer

- **What 0.7 is.** One path on every GPU (`docs/CHANGES_0.7.md:44-47`):
  - the game's direct memory is Vulkan-visible system memory at the game's own addresses;
  - every buffer binding is resolved by the "layer's memory module" (`gpu/layer/`) to a range of a chunk's own
    `VkBuffer`. No sparse arena by default. Bindings of 64 MiB and more go through a page table read by the translated
    shaders;
  - on discrete GPUs, hot known data gets VRAM "mirrors". On an integrated GPU (the Deck) there are none
    (`GarlicInVram()` is off, `buffer_cache.cpp:119-125`): everything is read and written in place;
  - buffer write tracking by page protection is gone. Writers announce their writes; only pages under images keep
    traps;
  - fences, labels, GPU idle and frame pacing follow the GPU timeline (buffer markers and a signal thread).
  - If the driver cannot do this, the game stops; there is no fallback to the 0.3 copy model any more.
- **Deck results:**
  - standing in the world: `0 write faults/s, 0 mirrors, host copies 0/frame, write traps hit 0`
    (`docs/unified_memory.md:18-19`) [doc-m];
  - FPS: 68.6 → 72 from CPU-side work, 63.5 → 65 from narrowing one memory wait (section 2).
  - Their Deck problems were memory-model problems: GTT double counting (device lost after ~80 min); stage A waiting
    for the GPU on every constant-RAM dump (12% of stage A); a rare heap-corruption crash still open (#32).
- **What ports.**
  - Nearly as is: the fence and label machinery, the frame pacing, the dma-buf chunk allocator and its startup probe,
    and the runtime's chunk plumbing.
  - Adapted: binding in place. MediEvil's pool commits and the UE4 commit churn favour the sparse arena (still in 0.7
    as `BB_LAYER_MEMORY=0`) over the layer module. The write-after-read waits for command-processor writes over
    in-place memory are also adapted.
  - Not applicable on the Deck: mirrors, the Windows import paths, lazy udmabuf imports.
- **First step:** extend the U5-0 probes with 0.7's own dma-buf check (offset mapping, CPU read speed through the
  driver's mapping) and with `VK_AMD_buffer_marker`. Then run gate 2 (already committed in `3efee7a`). Then port the
  signal thread (GPU-ordered fences, GPU idle and frame pacing) under the copy model.
