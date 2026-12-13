Part of [study-mouse-input](../study-mouse-input.md) · section 10

## Method notes

Strings: ASCII and UTF-16 scans of `out/eboot.elf`. Code references: RIP-relative displacements in the executable
segment (file offset 0x4000 = guest 0). Import stubs: `jmp [rip+x]` in guest+0x3bf0000..0x3c00000 matched to the
`DT_SCE_JMPREL` relocations and named through `src/import_names.inc`. Native UFUNCTION thunks: `R_X86_64_RELATIVE`
addends equal to the function-name string, the next slot being the thunk. Disassembly: capstone 5.0.7 under
`py -3.14 -I`. Paks: `ue4_override.read_index / read_file` (all stored, no compression in pakchunk0); Blueprint
contents from their name tables only (no bytecode decoding).
