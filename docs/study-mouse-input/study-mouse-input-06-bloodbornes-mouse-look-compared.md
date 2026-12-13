Part of [study-mouse-input](../study-mouse-input.md) · section 06

## 6. Bloodborne's mouse look, compared (read, `bloodborne_pc` at 3c57da4)

| Part | Bloodborne | Take? |
|---|---|---|
| Capture | `SDL_SetWindowRelativeMouseMode` on a click, F1 / focus loss / menu release (`gpu/shim/window.cpp:126-147`, `198-219`, `236-241`) | Yes |
| Accumulation | in `PollEvents` from `SDL_EVENT_MOUSE_MOTION` xrel / yrel under a mutex (`window.cpp:171-177`); the window thread sleeps 2 ms between polls (`gpu/shim/bbgpu.cpp:287`) | Partly: accumulate in an event watch instead, so the poll interval is not added |
| Camera | right-stick emulation: leaky sum with `LOOK_TAU_US` 60 ms, ~1000 px/s = full deflection, a 16/127 dead-zone offset, replaces the stick while moving (`src/runtime_pad.c:463-497`) | No: rate-based, saturating, lagging |
| Buttons / wheel | bindable like keys; wheel notches become short presses (`runtime_pad.c:407-426`; `docs/CHANGES_0.51.md:17-19`) | Yes for gameplay buttons (look mode) |
| Cursor | hidden in fullscreen and after 3 s still in a window (`window.cpp:245-256`) | The main session's cursor work covers this |
