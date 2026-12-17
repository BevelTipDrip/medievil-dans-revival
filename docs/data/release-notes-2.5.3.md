Everything from the 2.5.2 test build, plus smoother frame pacing, RecompLauncher support and a round of fixes.
Thanks to everyone who tested 2.5.2 and sent reports.

<a href="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/01-graveyard-overlook-hdr.jpg"><img src="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/01-graveyard-overlook-sdr.jpg" alt="The Graveyard at a 237 FPS cap" width="100%"></a>
<img src="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/01-graveyard-overlook-overlay.jpg" alt="The overlay of that picture, enlarged: 234.0 1% low, 232.1 0.1% low, a flat frame-time line" width="100%">

<a href="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/01-graveyard-overlook-hdr.jpg"><b>▶ Open in HDR</b></a> · The Graveyard overlook at a 237 FPS cap (4K, DLSS, RTX 4090): 1% low 234, 0.1% low 232, and a flat frame-time line (enlarged below the picture).

### Smoother frames
- **Frame-time jitter at the frame rate cap is gone.** In heavy views that ran right at the cap, frames used to
  swing by 30-50 FPS. On the test PC (4K, 237 FPS cap) the 0.1% low in such a view went from about 180-195 to about
  230. Several changes are behind it, all on by default and each with its own switch:
  - **Frames queued** (launcher > Display, and the in-game menu) is now **2**. Existing installs are raised from 1
    to 2 once; choose 1 again if you prefer the lowest input delay.
  - **Less data sent to the GPU again every frame** (launcher > Performance): *Small UI vertex buffer*, *Skip
    unchanged uploads* (Windows), *Temporary GPU memory blocks kept longer* and *Landscape description buffer at its
    written size* (the last two for game version 01.02). The game handed over megabytes of unchanged data every
    frame; most of that no longer happens.
- **Even camera motion** (launcher > Performance): the game's time step follows the real pace of frames, so camera
  pans are even instead of slightly jerky.
- **Shaders prepared at start** (launcher > Advanced): shaders seen in an earlier session are made ready while the
  game starts, so they do not hitch the first time they appear again.
- **Steadier frames through DXGI (NVIDIA)** (launcher > Display > Frame rate, experimental): in HDR at a 237 cap, 1%
  lows went from ~165 to ~209 FPS. Windows with NVIDIA only.
- **Lighter sound reverb checks**: less game-thread work every frame; the reverb sounds the same.
- **200 FPS** is a new frame rate limit choice.

<a href="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/02-hilltop-mausoleum-hdr.jpg"><img src="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/02-hilltop-mausoleum-sdr.jpg" alt="The Hilltop Mausoleum at a 237 FPS cap" width="100%"></a>
<img src="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/02-hilltop-mausoleum-overlay.jpg" alt="The overlay of that picture, enlarged: 233.8 1% low, 230.6 0.1% low" width="100%">

<a href="https://raw.githubusercontent.com/BevelTipDrip/medievil-dans-revival/4986852d0cbf88307c4e68797eab0c0a3c4ed936/docs/screenshots/2.5.3/02-hilltop-mausoleum-hdr.jpg"><b>▶ Open in HDR</b></a> · The Hilltop Mausoleum: 1% low 234, 0.1% low 231.

### Displays
- **Display refresh (fixed refresh)** is a new frame rate limit choice for TVs and monitors without G-Sync /
  FreeSync: it follows the display's exact rate (a "60 Hz" TV is often 59.94 Hz), which stops movies and camera
  pans from stuttering beside a whole-number cap.
- **Steam Deck:** the game now sees the refresh rate the Deck is really set to (it used to assume the panel's 90 Hz),
  also when you change it while playing, so the limits that follow the display work.

### Game fixes
On the launcher's **Performance** page, all on by default (switch one off to compare). The PS4 game ran at 30 FPS,
and at high frame rates some of its behaviour changed:
- **Unstick Dan from geometry**: Dan could get wedged in some corners (the Sleeping Village's drain pipes, for
  example) or hang in the air after a jump. He is now moved to the nearest free spot, or dropped to the ground.
- **Movement steps like 30 FPS**: Dan no longer catches on raised tiles and lips he walks over at 30 FPS.
- **Pushable objects at any frame rate**: hay bales and other pushables move at the 30 FPS speed.
- **Grain Grinder at any frame rate** (Scarecrow Fields): its pull matches 60 FPS, so it is passable at 144-240 FPS.
- **One hit effect per contact**: swinging a sword at a wall no longer makes big frame-time spikes. Damage is
  unchanged.

### Fixed
- Dark horizontal stripes on Dan on Intel Arc graphics (not yet confirmed on Intel hardware: please report).
- A rare crash during start-up, and crash dumps that could fail to be written.

### Also
- **RecompLauncher** can install and start the port: a `recomplauncher.json` ships in every download.
- The port has its own icon; shortcuts made by the launcher use the icon of your own copy of the game.
- The project is **MediEvil: Dan's Revival** (the repository was renamed; old links and older launchers' update
  check still work).

### Downloads
The files have new names. Updating from inside the launcher works as before.
- `MediEvil-Windows-x64.zip`: Windows 10 / 11.
- `MediEvil-Linux-x64.AppImage`: Linux / Steam Deck. If a Steam shortcut points at the old file name, rename the
  download to match or point the shortcut at the new file.
- `MediEvil-Linux-x64.tar.xz`: the same Linux build as a folder.
- `medievil-dans-revival-2.5.3-source.tar.gz`: the complete source of these builds (this commit and its six
  submodules), GPL-2.0.
