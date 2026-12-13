Part of [study-fork-spacepepperoni](../study-fork-spacepepperoni.md) · section 01

## Summary

- **Most of their Deck speed comes from settings and from running natively, not from one big GPU fix.** Their Deck
  mode does these things:
  - 30 FPS cap;
  - 720p scene inside a 1080p output;
  - Low preset with `r.TiledDeferredShading=0` (Hilltop Mausoleum 21-23 to 30 FPS [msg]);
  - preshadows off;
  - native AppImage instead of Proton.

  On the GPU thread they removed waits:
  - compute-queue drains and compute fences;
  - fence-time host-copy waits;
  - end-of-shader fences;
  - constant-ring polling;
  - a yield-spinning drain.

  In the runtime they shortened the region-table lock work on Linux. `lab` already has about half of the GPU-thread
  items in its own form (E1, W2, V3, R3, lock-free region reads, lean barriers (a), D3 + twins). The rest are small
  and portable. Section 2 lists both.
- **General fixes we lack, worth porting:**
  - stencil clears that write only the clearing draw's pixels (issue #40 flicker, Pumpkin Gorge shadows);
  - compute-queue drain and fence pipelining;
  - `DrawPipe::Drain` sleeping instead of yield-spinning;
  - display-buffer label waits that are already met no longer drain;
  - constant ring `Retire` reusing the known tick;
  - copy threads reading guest memory through the backing view (crash as a cinematic ended);
  - AvPlayer: one join at a time, wake before join, never 0 channels;
  - audio NaN guard;
  - skin cache and morph targets off (stretched shield);
  - the firefly jitter byte edit.
- **One warning that touches our defaults.** They tried keeping sampled depth in
  `DepthReadOnlyStencilAttachmentOptimal`, which is our lean-barriers part (b), on by default. It "hung the render
  thread" on their Deck-APU machine, and they reverted it the same morning (`64454ab` then `ec81d34`). Our
  `GOW3_DEPTH_SAMPLE_IN_PLACE=0` is the switch to test first if the Deck hangs or loses the device.
- **Their fork changes nothing in presentation** (swapchain, window, vblank thread). It runs natively, not under
  Proton, so it does not explain our Proton black screen. Its one relevant hint: its Deck mode avoids 1280x720 output
  on purpose (`2e0c6c2`). Our Proton run used 1280x720 output with our "Boot display size 1280x720" eboot patch, and
  that patch was never run at 720p on the PC (plan-stage-b-split.md:1009, "Not run yet: 720p"). Section 3 ranks the
  suspects.
- **Their button prompts are repainted at start from the player's own textures.** They erase the PS symbols and draw
  letters with a system font. No outside art, nothing shipped. The detile / retile code matches our study-glyphs.md
  rule exactly, and its cooking pipeline is reusable. Its coverage is smaller than our plan's (section 4).
- **Surprise: their AppImage needs glibc 2.41 (SteamOS 3.7+).** The user's Deck is on SteamOS 3.6.20 (glibc 2.39), so
  their release would not start there until the update.
