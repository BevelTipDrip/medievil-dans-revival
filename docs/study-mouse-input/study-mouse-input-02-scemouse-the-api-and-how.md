Part of [study-mouse-input](../study-mouse-input.md) · section 02

## 2. sceMouse: the API and how UE4 uses it

### 2.1 Imports and the runtime today

| Where | What |
|---|---|
| `src/import_names.inc:253-258` | `sceMouseInit`, `sceMouseClose`, `sceMouseOpen`, `sceMouseRead` (libSceMouse), between `sceSysmoduleLoadModule` and the `scePad*` imports. |
| `src/runtime_services.c:546-554` | `mouse_open` returns a new id; `mouse_read` zeroes 40 bytes and returns 1 (connected = 0); `mouse_close` returns 0. |
| `src/runtime_services.c:716` | the four exports (`sceMouseInit` = `ok_void`). |

The game never gets that far today: with `PS4.EnableMouse` at 0 it does not call `sceMouseOpen` or `sceMouseRead`
(read, below), so the stub's "absent mouse" answer is never consulted.

### 2.2 The data layout (read from the consumer's offsets)

`sceMouseRead(handle, SceMouseData *data, 8)` returns the number of entries; each entry is 40 bytes (the loop
indexes `rbx = i*5`, `[rbp + rbx*8 - 0x190]`):

| Offset | Field | Use in the game (guest+0xb759a4..0xb75c9e) |
|---|---|---|
| +0x00 | `uint64 timestamp` | not read |
| +0x08 | `bool connected` | entry skipped when 0; OR of all entries stored at `[app+0xaa0]` ("a mouse is connected") |
| +0x0c | `uint32 buttons` | entry skipped when negative (bit 31 = `SCE_MOUSE_BUTTON_INTERCEPTED`); compared with the previous buttons through a 5-pair table at guest+0x3cc34e0: `1 -> Left, 2 -> Right, 4 -> Middle, 8 -> Thumb01, 16 -> Thumb02` |
| +0x10 / +0x14 | `int32 xAxis / yAxis` | relative counts (below) |
| +0x18 | `int32 wheel` | `OnMouseWheel((float)wheel)` when non-zero |
| +0x1c | `int32 tilt`, +0x20 `reserve[8]` | not read |

`SceMouseOpenParam` is one byte set to 1 (`behaviorFlag`, merged: all mice as one) and the call is
`sceMouseOpen(userId, 0 /* standard port */, 0, &param)` (guest+0xb7092d..0xb70934, the same at +0xb70a72 and
+0xb74af7). The PLT stubs were resolved from the eboot's own relocation table: guest+0x3bf3690
`sceSysmoduleLoadModule`, +0x3bf5840 `sceMouseInit`, +0x3bf5850 `sceMouseOpen`, +0x3bf5860 `sceMouseRead`,
+0x3bf58b0 `scePadOpen`.

### 2.3 The engine side (read)

`PS4.EnableMouse` is an `FAutoConsoleVariableRef` on the int at guest+0x5b1d2b0 (registration guest+0xb77eb7..
0xb77ed2, flags 4 = `ECVF_ReadOnly`: the console cannot change it, an ini can). Its readers:

| Site | What it gates |
|---|---|
| guest+0xb71361 (input interface constructor) | `sceSysmoduleLoadModule(0xA9)` then `sceMouseInit()` |
| guest+0xb70918, +0xb70a56, +0xb74adb | `sceMouseOpen` right after each `scePadOpen` (one handle per user; without it the handle slot keeps `0x80df0003`) |
| guest+0xb7595e | the per-poll `sceMouseRead`, in the same function that reads the pad (it starts near guest+0xb74d20) |

The same constructor reads `[PS4Application] bDS4TouchEvents / bDS4TouchAxisButtons / bDS4MouseEvents /
bDS4MotionEvents` from the engine ini (guest+0xb713b3..0xb71419). `bDS4MouseEvents` is the DS4 touchpad driving the
cursor (guest+0xb758d9..0xb7595b, cursor clamped to -20..1940 x -20..1100), not the USB mouse.

Per mouse entry (guest+0xb75a06..0xb75c66):

```
if cursor object [app+0xa90]:  pos = cursor->GetPosition() + (dx, dy) * PS4.MouseSensitivity (float at guest+0x5605cc8, 1.0)
                               cursor->SetPosition((int)x, (int)y)          no clamp in this path
MessageHandler->OnRawMouseMove(dx, dy)                                      vtable +0x78, raw ints, not scaled
double-click distance += (dx, dy)
wheel != 0:  MessageHandler->OnMouseWheel(wheel)                            vtable +0x60
per button that changed:  down -> OnMouseDoubleClick (+0x50) if within PS4.DoubleClickDelay (0.5 s) and
                          PS4.DoubleClickArea (10), else OnMouseDown (+0x30);  up -> OnMouseUp (+0x40)
```

The vtable slots fit UE4 4.21's `FGenericApplicationMessageHandler` order (inferred from the call pattern; the
eboot reports `++UE4+Release-4.21`). How often: once per call of this function, which also reads the pad, so once
per game frame on the game thread (inferred from it sharing the pad read; the runtime counts pad reads in
`src/runtime_pad.c:492`).

**Inferred, from UE4 4.21 source (not this eboot):** `FSlateApplication::OnRawMouseMove` makes a pointer event
with that delta; `FSceneViewport::OnMouseMove` adds the delta to `MouseDelta` only while the viewport has mouse
capture (Y negated), and `ProcessAccumulatedPointerInput` sends `EKeys::MouseX / MouseY` to `UPlayerInput` once per
frame. `UPlayerInput` then applies the ini's axis config (sensitivity 0.07, `bEnableMouseSmoothing=True`,
`bEnableFOVScaling=True` with `FOVScale=0.01111`).
