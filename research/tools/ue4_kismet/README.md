# UE4 4.21 Kismet / eboot helpers (camera research, 2026-12-02)

Kept from the camera DeltaTime study (research/docs/study-camera-dt-path.md); the earlier camera study's decoder was lost
with its scratchpad. Scratch-quality: paths are hard-coded to this machine (game at E:\MediEvil\CUSA11227-0102, the
eboot at out/eboot.elf).

- `kis.py`: a minimal Kismet 4.21 bytecode disassembler for cooked packages, printing in-memory script offsets
  (FScriptName 12 bytes, pointers 8). Cooked UFunction layout: None, int, Super, children count N, N refs, then the
  bytecode size and storage size. Uses research/tools/uasset_props.py.
- `dis.py`: capstone disassembly of the 01.02 eboot at an image offset.
- `scan.py`: scans every umap in the paks for a property name (uses research/tools/ue4_override.py's pak index).

The study's dumps (BP_CameraManager, the Free / Suggest / base camera areas, Dan's ubergraph, the 01.00 decompile and
01.02 disassembly of MedievilSpringArm.ComputeCameraSimple) are in research-data/camera-kismet-20261202/ (D:, not in
git). Note: the Ghidra project in research-data/ghidra/proj is the **01.00** eboot (image base 0x1000000): 01.02
offsets decompile as garbage there.
