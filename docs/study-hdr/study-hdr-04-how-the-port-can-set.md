Part of [study-hdr](../study-hdr.md) · section 04

## How the port can set them

- **Override pak** (`scripts/ue4_override.py`, `[SystemSettings]` in a copy of `PS4Engine.ini` inside
  `pakchunk99-ps4_p.pak`): SetBySystemSettingsIni (`0x04`) at startup; `GOW3_UE4_CVARS="r.AllowHDR=1;..."`
  (`ue4_override.py:540-545`) already tests it. Read-only cvars can be set from the ini (`r.DBuffer=0` works). Nothing
  else in the ini hierarchy sets HDR keys. Caveat: OutputDevice from the pak loses to the sink's `0x05`.
- **Runtime** (mechanism A, `src/runtime_extra.c:572-664`, a `ue4_cvars[]` row per cvar): `IConsoleVariable::Set` at
  the cvar's current SetBy, so it always passes; from the main menu on, game thread, values up to 15 characters. Live:
  everything above except HDR availability (fixed at RHI init by the capability; buffer format and output mode change
  only on a viewport create / resize: live on / off might work through the existing r.SetRes resize [I]).
- SetBy (UE 4.21) [I, with V where seen]: Constructor 0, Scalability 1, GameSetting 2 [V], ProjectSetting 3,
  SystemSettingsIni 4 [V], DeviceProfile 5 [V], ConsoleVariablesIni 6, Commandline 7, Code 8 [V], Console 9; a lower
  SetBy is ignored. So once the pak enables HDR, the game's `ApplyOptions` (`0x02`, HDR false) cannot turn it off; the
  1000 / 2000-nit choice must come from the runtime Set (after the sink).
- Side finding: the plan-work-queue.md row on `ue4_override` High/Ultra shadow presets is not a SetBy problem but
  `ue4_override.py` itself (`LOCAL_SHADOWS` / `SUN_SHADOWS` overwrite same-named High/Ultra entries, `preset_values`
  lines 409-418); the real device-profile conflict is `r.Streaming.PoolSize` (2000 at `0x05` beats the pak's `0x04`).
