Part of [plan-baseline-issues](../plan-baseline-issues.md) · section 01

## Run 1 (2026-10-18 01:42-02:07, the user)

- Build `783b25a`, game CUSA11227 01.00 (eboot sha256 matches). RTX 4090, Ryzen 7 7800X3D (8c/16t).
- Settings: [data/baseline-run1-2026-10-18.ini](../data/baseline-run1-2026-10-18.ini): `render_resolution=4K_native`
  (live `r.SetRes 3840x2160` about 10 s in), `ue4_quality=ultra`, `engine_fps=240`, `vsync=1` (Fifo, 480 Hz virtual
  vblank), `output_res=1920x1080`, borderless, `async_shaders=1`, `deferred_readback=1`. Patch applied: Native 4K
  framebuffer pool (11 writes).
- Log: [data/baseline-run1-2026-10-18.log](../data/baseline-run1-2026-10-18.log); per-second series (FPS, pacing,
  draws/frame, stage waits): [data/baseline-run1-2026-10-18-series.txt](../data/baseline-run1-2026-10-18-series.txt).
