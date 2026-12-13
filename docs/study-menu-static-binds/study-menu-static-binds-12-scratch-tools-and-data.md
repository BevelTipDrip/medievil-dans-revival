Part of [study-menu-static-binds](../study-menu-static-binds.md) · section 12

## Scratch tools and data

In `C:\Users\Ty\AppData\Local\Temp\claude\c--Users-Ty-MediEvil\78f7734e-4522-4580-95d1-94046d666589\scratchpad\`:

- `static-binds\`:
  - `rd.py`: one pak file.
  - `kstr.py`: strings (ASCII and UTF-16) in both eboots; `xref.py`: the code that references an address (the `EKeys` statics); `scan3.py`: name search over every asset header.
  - `ue_enum.py`: user-defined enum values and display names.
  - `ex.py`: an export list.
  - `dtoff.py`: DataTable rows with the `.uexp` offsets of key names, sprites and IDs.
  - `scan.py` / `scan_0102.txt`: input-related names over every asset header.
  - `scan2.py` / `scan2_0100.txt` / `scan2_0102.txt`: action and raw key events per asset.
  - `disall.sh` and `dis\*.txt`: every function of the input-related assets, disassembled.
  - `ogi_input_0100.txt` / `ogi_input_0102.txt`: the game instance's input functions per build.
  - `DefaultInput_0100.ini` / `DefaultInput_0102.ini`.
  - Extracted assets in `x0100`, `x0102`, `y0100`, `y0102`.
- Older tools reused:
  - `kis.py` (Kismet walker);
  - `glyphs\extract.py`, `glyphs\dt.py`;
  - `pc-settings-research\names.py`;
  - `natives.py`, which takes native names as arguments.
