**Pre-release for testers.** Two changes on top of 2.5.3. If nothing comes up, they go into the next regular release.

### Fixed
- **A stretched picture with DLSS or FSR below render scale 100.** At output resolutions under about 1024 lines
  (the Steam Deck's 1280x720, for example), some rooms made the picture stretch vertically and cut off its bottom
  part. Found in the crypt with the first rune; other places can trigger it too.

### New: the Diagnose page
The launcher has a new page, **Diagnose**, for recordings that help find a problem. Nothing on it sends anything by
itself. Its first tool:

- **Graphics capture.** For a picture that looks wrong (a white or black screen, missing or broken objects, wrong
  colours). It uses [RenderDoc](https://renderdoc.org/builds), a free graphics debugger, to record everything the
  game drew in one frame.
  1. Install RenderDoc (the stable version) and press **Check again** on the Diagnose page.
  2. Tick **Record graphics captures on the next launch** and press PLAY. The box clears itself; the game runs
     slower during that launch.
  3. Go to where the picture is wrong and press **F12** (or Print Screen) while it is wrong on screen.
  4. Quit the game. **Show captures folder** opens the folder with the capture (a `.rdc` file).
  5. A capture is large (1 to 3 GB) and holds the game's own pictures and models: **do not post it publicly.** Write
     a bug report as usual, say that you have a capture, and send the file over Discord or a private link.

Windows and Linux desktops; not on the Steam Deck in Game Mode yet.

### Downloads
- `MediEvil-Windows-x64.zip`: Windows 10 / 11.
- `MediEvil-Linux-x64.AppImage`: Linux / Steam Deck.
- `MediEvil-Linux-x64.tar.xz`: the same Linux build as a folder.
- `medievil-dans-revival-2.5.4-source.tar.gz`: the complete source of these builds (this commit and its six
  submodules), GPL-2.0.
