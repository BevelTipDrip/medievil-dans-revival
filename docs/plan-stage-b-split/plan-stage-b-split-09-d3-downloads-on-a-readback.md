Part of [plan-stage-b-split](../plan-stage-b-split.md) · section 09

## D3: downloads on a readback queue (built `5a5d73f`)

Port of the Bloodborne port's `GpuWriteTicks` / `FastReadback` (0.3): the newest GPU write's submission tick per
64 KiB page (shader writes and D2's arena uploads); a download waits for that submission only and copies on a second
queue (a compute family without graphics; arenas shared by both families), not behind the frames queued on the
graphics queue. `GOW3_READBACK_QUEUE=0` off; frame stats: "on the readback queue N". Test T-D3: queries off, the spot
of T-W2b.
