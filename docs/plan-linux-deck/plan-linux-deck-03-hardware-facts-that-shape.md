Part of [plan-linux-deck](../plan-linux-deck.md) · section 03

## 2. Hardware facts that shape the plan

| Fact | Value | Source |
|---|---|---|
| Deck CPU | Zen 2, 4 cores / 8 threads, up to 3.5 GHz | the user |
| Deck GPU | RDNA2 "VANGOGH", 8 CU, RADV | [web] Geekbench entry |
| Memory | 16 GB LPDDR5, shared | the user |
| Display | 1280x800, 60 Hz LCD (40-60 Hz selectable in Game Mode); not VRR | [web] |
| UMA frame buffer (BIOS) | 1 GB default, 4 GB maximum. SteamOS balances RAM and VRAM regardless of the setting, so it matters less than on Windows | [web] |
| RADV memory types (general) | Type 0 device-local, 1 host-visible coherent, 2 device-local + host-visible, 3 host-visible cached, across VRAM, CPU-visible VRAM and GTT heaps. **The Deck's exact table is unknown: read it with `vulkaninfo` first (S0)** | [web] Mesa commit "radv: Use enum for memory heaps" |
| `radv_enable_unified_heap_on_apu` | driconf option, default false, enabled per game (RDR2): one heap on APUs | [web] Phoronix, Mesa MR 18884 |
| RADV host-pointer import of a memfd | **Fails** (`ErrorInvalidExternalHandle`); Bloodborne uses Vulkan memory exported as dma-buf on AMD instead | `bloodborne_pc/docs/CHANGES_after_0.4.md:35-43` |
| SteamOS glibc | 2.41 on 3.7 per one forum post. Check with `ldd --version` (S0) | [web] Godot forum |
| SteamOS root | read-only; `/home` survives updates; updates can reset `/etc` (re-enable sshd) | [web] |

The port's thread heuristics already account for a 4c/8t CPU. Copy threads are a quarter of the hardware threads
(2 on the Deck, `gpu/shim/gow3_copy.cpp:26-30`). The two-stage draw pipe turns on at 8+ threads, so it is on for the
Deck (START-HERE knobs). The texture cache's garbage collector uses the driver's current budget on integrated GPUs, a
Bloodborne Deck fix this port inherited (`texture_cache/texture_cache.cpp:1975-2000`, `vk_instance.cpp:1024-1035`).
