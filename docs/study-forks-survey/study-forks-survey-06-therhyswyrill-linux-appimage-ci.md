Part of [study-forks-survey](../study-forks-survey.md) · section 06

## 5. TheRhysWyrill: Linux AppImage CI

[`507265e`](https://github.com/TheRhysWyrill/medievil_2019_pc_port-linux/commit/507265e7c347d7f9be4a6360a3f70e2ceea9c054)
(final version; `b6167d3` and `a693ef4` are earlier versions, plus 2 merges), 2026-11-01, no PR [code]:
- **Workflow**: `.github/workflows/linux-appimage.yml` builds on Ubuntu 24.04 (glibc 2.39) with clang + lld (LTO
  stays on), then opens the launcher from the AppImage under Xvfb in five containers: ubuntu:24.04, debian:13,
  fedora:42, archlinux, opensuse/tumbleweed (`smoke-test.sh`). A `linux-v*` tag publishes it.
- **`appimage.sh` `host_lib`**: also leaves `libasound`, `libpulse*`, `libpipewire-*`, `libudev` and `libwayland-*`
  to the host.
- **Tk text stack**: bundles fontconfig, freetype, libexpat and libXft for the launcher's Tk (`collect_launcher_libs`),
  so `import tkinter` works on non-desktop systems.

Ours:
- **Partly.** `deck-lab`'s `appimage.sh:172-184` leaves `libwayland-*` and `libgbm` to the host (spacepepperoni
  `22d6f92`), but not the sound and udev libraries. It also has no launcher library collection and no smoke test.
- The glibc 2.39 base matters less now that the Deck runs SteamOS 3.9.5.

Value: low to medium, and only if we publish Linux builds. Tag: Deck.
