Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 03

## I2. Frame times: oscillating 50 ↔ 120+ FPS, GPU not saturated

**The user:** "it oscillates between 120+ and 50 fps, very jarring, and GPU load isn't anywhere near 100% ... 70-80%
at most in super busy areas." Level-select map: 65 FPS with GPU ~100% but low temperature.

What the log shows (measured, run 1; see the series file):

| Scene | FPS | draws/frame | stage B (draw recording) busy | stage A waited | decode thread blocked on host copies | blocked on GPU | write faults/s |
|---|---|---|---|---|---|---|---|
| Gameplay, light (s 233-234) | 126 | ~1000-1200 | 95-96% | 56-58% | ~ | ~0 | ~ |
| Gameplay, busy (s 237-239) | 108 / 51 / 54 | 973 / 3915 / 3227 | 94-97% | 38-42% | 11-18% | 1-3% | 84k-111k |
| Level-select map (s 149-152) | 63 | ~840 | 96-97% | 65-67% | 6% | **30-31%** | 46k |

Reading:
1. **Gameplay is bound by one CPU thread: stage B (`DrawRec`, draw translation + Vulkan recording) is 93-97% busy
   whenever the game is busy.** Its throughput is roughly fixed (~200k draws/s), so FPS follows draws/frame: 973 →
   108 FPS, 3915 → 51 FPS. That is the oscillation, and why the GPU sits at 70-80%. Same limit Bloodborne's notes
   describe after its 0.3 work (plan-gpu-threading.md).
2. Texture binding is fully serial: `Texture helper: 0 binds in parallel, ... 976896 serial`. The helper is opt-in
   (`GOW3_TEXTURE_HELPER=1`, `vk_rasterizer.cpp:1445-1453`; "measured neutral on 16 threads" for Bloodborne).
3. Stage A blocks on host copies 11-18% in busy gameplay, ~105-131 waits/frame: plan-gpu-threading.md candidate #1
   (targeted host-copy waits) addresses exactly this.
4. 46k-220k write faults/s (GPU page tracking, VEH on the game's threads). Cost per fault on Windows not measured;
   the stall reports' "write faults 0.1-0.4 ms" counts only handler time, not exception dispatch. **Unknown, measure.**
5. The map is different: ~840 draws/frame, stage A blocked on the GPU 30% → GPU-side at 4K native + ultra. Low GPU
   temperature at "100%" suggests the GPU is mostly waiting (sync, barriers, small serialized submissions), not
   shading. Needs a GPU-side look (RenderDoc / GPU timestamps); compare with `render_resolution=native`.
6. Long single stalls (130-1350 ms) in the log are loading / level transitions (few draws, 100-700 MB image uploads,
   "image refresh" up to 114 ms): separate item, after the steady-state work.

Stage B's own breakdown is not in the log: **a sampling profile is the next measurement.**
