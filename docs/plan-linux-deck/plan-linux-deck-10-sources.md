Part of [plan-linux-deck](../plan-linux-deck.md) · section 10

## Sources

- Upstream issues and PRs (bc160201983/medievil_2019_pc_port):
  - #13 [Linux build and AppImage](https://github.com/bc160201983/medievil_2019_pc_port/pull/13) (review follow-ups, Deck AppImage numbers)
  - #16 [Steam deck performance](https://github.com/bc160201983/medievil_2019_pc_port/issues/16)
  - #21 [Low FPS in 2nd stage on Steam Deck](https://github.com/bc160201983/medievil_2019_pc_port/issues/21)
  - #30 [Linux (Fedora 44 / RADV) ~2.5x slower](https://github.com/bc160201983/medievil_2019_pc_port/issues/30)
  - #40 [Steam Deck graphics flickering](https://github.com/bc160201983/medievil_2019_pc_port/issues/40)
  - #50 [Map softlock on Steam Deck](https://github.com/bc160201983/medievil_2019_pc_port/issues/50)
  - #68 [AvPlayer hang fix](https://github.com/bc160201983/medievil_2019_pc_port/pull/68)
  - #69 [Mesa 25.0 RADV black picture](https://github.com/bc160201983/medievil_2019_pc_port/pull/69)
  - #70 [README-Linux accuracy](https://github.com/bc160201983/medievil_2019_pc_port/pull/70)
- Distrobox and Podman preinstalled on SteamOS 3.5+: [distrobox Steam Deck guide](https://distrobox.it/posts/steamdeck_guide)
- SSH on the Deck (`passwd`, `systemctl enable --now sshd`, updates reset `/etc`): [pimylifeup](https://pimylifeup.com/steam-deck-ssh/), [gist](https://gist.github.com/andygeorge/eee2825fa6446b629745ea92e862593a)
- rsync used on SteamOS without install, Valve devkit upload by rsync: [overkill.wtf backup guide](https://overkill.wtf/how-to-clone-backup-your-steam-deck), [rubenwardy devkit post](https://blog.rubenwardy.com/2022/10/16/steam-deck-upload-game/), [Steamworks: load games](https://partner.steamgames.com/doc/steamdeck/loadgames)
- RADV memory heaps / types: [Mesa commit "radv: Use enum for memory heaps"](https://android.googlesource.com/platform/external/mesa3d/+/4ae84ef%5E%21/); VANGOGH device name: [Geekbench entry](https://browser.geekbench.com/v5/compute/5462115)
- Unified heap on APUs: [Phoronix](https://www.phoronix.com/news/RADV-RDR2-APU-Fix), [Mesa MR 18884](https://gitlab.freedesktop.org/mesa/mesa/-/merge_requests/18884)
- `VK_EXT_external_memory_host` rules: [Vulkan refpage](https://docs.vulkan.org/refpages/latest/refpages/source/VK_EXT_external_memory_host.html)
- UMA frame buffer size: [Windows Central](https://www.windowscentral.com/gaming/pc-gaming/how-to-increase-vram-on-steam-deck), [pimylifeup](https://pimylifeup.com/steam-deck-increase-vram/)
- SteamOS glibc 2.41: [Godot forum](https://forum.godotengine.org/t/steam-deck-cant-launch-linux-build-due-to-outdated-glibc-version-build-targeting-newer-glibc-version/143218)
- Steam Linux Runtime sniper SDK: [steam-runtime](https://github.com/ValveSoftware/steam-runtime)
- Deck frame limiter latency and 40 Hz: [Tom's Hardware](https://www.tomshardware.com/uk/news/steam-deck-framerate-limiter-egregiously-raises-input-latency), [GamingOnLinux](https://gamingonlinux.com/2023/11/valve-refines-new-steam-deck-unified-frame-limit-slider-to-show-refresh-rate), [overkill.wtf settings guide](https://overkill.wtf/how-to-graphic-settings-steam-deck)
- NTSync in SteamOS 3.7.20: [pulse.bot](https://www.pulse.bot/gaming/news/steamos-3720-released-with-ntsync-driver-plus-big-new-steam-client-update-for-all-f9741ba6-4bb8-47ed-9b68-92cdfb4d26e9)
