Part of [study-mouse-input](../study-mouse-input.md) · section 11

## Decision (the user, 2026-11-03)

The recommended design is approved: `sceMouse` from SDL relative mode with `PS4.EnableMouse=1`, the yaw hook on the
game's own AddControllerYawInput, pitch decided after a test, no dedicated high-rate capture thread.
