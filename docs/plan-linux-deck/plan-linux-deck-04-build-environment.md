Part of [plan-linux-deck](../plan-linux-deck.md) · section 04

## 3. Build environment

### 3.1 Options

| Option | Fits? | Pros | Cons |
|---|---|---|---|
| **A. Debian 13 distrobox on the Deck** (podman, preinstalled) | **Recommended** | Nothing to install on this PC. glibc 2.41 should match SteamOS 3.7 (check). Clang 19, SDL3 and FFmpeg 7 come from Debian. Lives in `/home`, so updates keep it. Builds run where the binary runs: no copy of ~100+ MB per iteration | First full build slow on 4 cores (estimate 20-40 min, [inferred]); incremental builds fine. Vulkan-Headers 1.4.363 must be fetched (header-only). Building heats the Deck: plug it in |
| B. WSL2 (Debian 13) on this PC | Good second option | 7800X3D builds fast; Git Bash can reach the files. Same Debian recipe as A | WSL is not installed: admin + reboot + Virtual Machine Platform. Ship ~150 MB of binaries per iteration over Wi-Fi |
| C. Docker / Podman Desktop on this PC | No | — | Both need WSL2 (or Hyper-V) underneath, so B with more layers |
| D. Arch distrobox on the Deck | For experiments | Newest packages, nothing to fetch by hand | Arch glibc is newer than SteamOS's, so binaries run only inside the container. Then the container's Mesa is used, not SteamOS's, and measurements would not match what players get |
| E. Nix | No | `shell.nix` exists | GCC-based and stale (1.3); `/nix` on a read-only root needs workarounds. Nix-built binaries point into `/nix/store` (Bloodborne had to patchelf them) |
| F. Cross-compile from MSYS2 CLANG64 | No | — | Needs a Linux sysroot with every dependency (SDL3, FFmpeg, Boost, Zydis...); fragile |
| G. Steam Runtime "sniper" SDK | No | Valve's recommended native target | Debian 11 base: too old for this C++23 / Vulkan 1.4 tree without rebuilding most dependencies [web] |

### 3.2 Recommended: A, concrete steps

The user does steps 1-2 once (section 6 has the SSH part). Everything else Claude can run over SSH.

1. Check the host: `ldd --version | head -1` (needs ≥ 2.41 for a Debian 13 build to run on the host), `cat /etc/os-release`,
   `which distrobox podman`.
2. Create the container. Distrobox shares `$HOME` and gives the container passwordless `sudo`:
   ```bash
   distrobox create --name mdev --image docker.io/library/debian:trixie --yes
   distrobox enter mdev -- true
   ```
3. Dependencies (README-Linux list + PR #70 corrections; package names [inferred] for Debian 13, check each):
   ```bash
   distrobox enter mdev -- sudo apt-get update
   distrobox enter mdev -- sudo apt-get install -y clang lld cmake ninja-build pkgconf python3 git curl file patchelf \
     binutils g++ glslang-tools spirv-headers libvulkan-dev libsdl3-dev libavcodec-dev libavformat-dev libavutil-dev \
     libswscale-dev libswresample-dev libboost-dev libfmt-dev libtsl-robin-map-dev libxxhash-dev libzydis-dev \
     libvulkan-memory-allocator-dev libx11-dev libxft-dev libfontconfig-dev libfreetype-dev ccache
   # Vulkan headers 1.4.363 (header-only), into a prefix the build finds first:
   distrobox enter mdev -- bash -c 'git clone --depth 1 -b v1.4.363 https://github.com/KhronosGroup/Vulkan-Headers ~/mdeps-src/vh &&
     cmake -S ~/mdeps-src/vh -B ~/mdeps-src/vh/b -DCMAKE_INSTALL_PREFIX=$HOME/mdeps && cmake --install ~/mdeps-src/vh/b'
   ```
   Any package that is missing or too old goes into `~/mdeps` the same way. `MEDIEVIL_DEPS` is the README's
   hook for such a prefix (`appimage.sh:19-20`, `:34-36`).
4. Build (dev builds without LTO, much faster to link; release and measurement builds with LTO on):
   ```bash
   distrobox enter mdev -- bash -c 'cd ~/medievil-dev/src && CC=clang CXX=clang++ GOW3_LTO=OFF \
     CMAKE_PREFIX_PATH=$HOME/mdeps bash build.sh 2>&1 | tail -40'
   distrobox enter mdev -- bash -c 'cd ~/medievil-dev/src && CC=clang CXX=clang++ bash build.sh --test'
   ```
   `CMAKE_PREFIX_PATH` reaches `find_package(Vulkan)` [inferred: may also need `-DVulkan_INCLUDE_DIR`]. The runtime's
   own `$CC` line takes Vulkan includes from `pkg-config` (`build.sh:53`): put `~/mdeps/share/pkgconfig` first in
   `PKG_CONFIG_PATH` or headers from two versions mix.
5. Package as an AppDir (the first run downloads and checks the pinned tools; later runs reuse them):
   ```bash
   distrobox enter mdev -- bash -c 'cd ~/medievil-dev/src && PATCHELF=$(command -v patchelf) bash packaging/linux/appimage.sh'
   ```
   For dev runs use `out/MediEvil.AppDir/AppRun` directly on the **host** (SteamOS's Mesa, glibc, PipeWire). It carries
   its own Python, SDL3 and FFmpeg. The squashed `dist/MediEvil-x86_64.AppImage` is for releases.
6. `build.sh` applies `gpu/patches/fsr-vulkan/*.patch` with `git -C <submodule> apply` (`build.sh:68-72`). A source
   tree deployed by tar has no `.git`. `git apply` works outside a repository, the reverse check succeeds and the
   patch is skipped [inferred; confirm on the first build]. If it does not, deploy with `.git` (section 6.4, option b).
