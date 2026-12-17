---
id: rune-white-flash
kind: issue
title: "First rune: a white flash fills the screen and stays (AMD, FSR 4 native AA) (issue #11)"
state: in progress
opened: 2026-11-30
updated: 2026-12-17
aliases:
  - "issue #11"
cards:
  - "[[ue4-fsr]]"
---
## Now (2026-12-17)

A second symptom at the same place, found by the user on the Steam Deck (AMD APU, FSR 3.1, output 1280x720, render
scale 70 %; fine with UE4's TAA): a few steps into the crypt room with the first rune the picture stretches
vertically inside the 16:9 area and its bottom 30 % is lost (screenshots docs/data/issue11/).

Cause of the stretch, measured (the Deck's run log, Evidence): in that area the output image of the game's TAAU
dispatch is 1280x1024 instead of 1280x720, and the upscaler front end takes that image's size as the output
rectangle (`Ue4Upscaler::OnTaauDispatch`: "the dispatch's T# size"). FSR then upscales 896x504 to 1280x1024, the
game shows the top 1280x720 of it: 720 / 1024 = 0.70 of the height. Inferred, not checked: UE4 grows its scene
render targets to the largest extent any view asked for, and something in that room renders at a height of 1024
(a scene capture or similar), so the TAAU output texture is larger than the output rectangle inside it.

Why the PC did not show it (inferred): at 4K the scene targets are already larger than such a capture. The
reporter's white screen (FSR 4, native AA, 1440p) is at the same place and may come from the same growth of the
render targets (new, larger images with undefined contents outside the rendered rectangle, read by FSR 4 and kept
as +Inf); not established. The earlier lead (a +Inf sample from a flash poisoning FSR 4's history) stays possible.

Fix built 2026-12-17 (2666186 on deck-lab, not run): the TAAU output rectangle is the texture's size only while
the texture exceeds the scene colour target in both directions; otherwise the size remembered for that view, else
the view's aspect ratio fitted into the texture. (UE 4.21 sizes the TAAU output max(scene colour extent, upscaled
view): from the engine source as remembered, consistent with 1280x1024.)

The user, 2026-12-17: the reporter's settings were already tried on the user's PC (NVIDIA) and did not reproduce the
white screen. Next: FSR 4 on the Steam Deck (an AMD GPU; never tried there; the FSR 4 shader files still have to be
copied to the Deck's data folder, `~/.local/share/medievil-pc/fsr4_shaders`: the Deck was unreachable).

The reporter's follow-up of 2026-12-17 (2.5.3, "nothing changed"; the comment holds a run log, saved as
research-data/issue11/comment-20261217.txt): RX 7900 XTX, driver 2.0.424, game 01.00 (CUSA11227), 2560x1440 output,
render scale 100 %, ultra, FSR 4 native, HDR off. Every upscaler context in it is "2560x1440 -> 2560x1440 (native)"
(once 2541x1440 in a cutscene): the output rectangle never changes, so the Deck's stretch bug (the TAAU path) is not
what this run hit. The pasted log ends shortly after the level starts and has no line at the white screen (no
error, no reset, no context change): it does not show the event.

Run on the Deck 2026-12-17 (AppImage 2666186; the log was not pulled: the Deck was asleep again): the user: the patch fixes the
stretch. FSR 4 ran on the Deck (much heavier) and the white screen did not appear there either. So the white screen
is reproduced on no machine of ours (the PC with NVIDIA, the Deck with an AMD APU); the user follows up with the
reporter. Next (the user): the troubleshooting toolkit for outside users (docs/plan-dev-toolkit.md), so the
reporter can capture it.

## Earlier (2026-11-30)

Not reproducible on the user's NVIDIA PC (with DLSS). The reporter used FSR 4 native AA at 1440p 100 %, ultra, game
01.00, HDR off; the screenshot's scene is flat R=G=B 250/251 (+Inf through the tonemap). Lead (log + code read): a
+Inf colour sample from the flash poisons FSR 4's history (its pre pass clears NaN but keeps +Inf, no reset during
play); possibly not AMD-specific. Check: the reporter's settings on the 4090 at the first rune; reporter: F9 / TAA.
Fix idea: clamp FSR's input / output to finite.

## Evidence

- Deck run 2026-12-17 (release AppImage c711939; log docs/data/deck-fsr-stretch-1.log): "UE4 upscaler: FSR context
  896x504 -> 1280x720 (TAAU)" alternates with "896x504 -> 1280x1024 (TAAU)" (10 times) as the user walks in and out
  of the area; once "890x504 -> 1272x1024". Screenshots 20261217142559 / 142609 (normal) and 142622 (stretched).

- Work queue row (history): docs/plan-work-queue.md, "From GitHub issues" #11.

## Timeline

- 2026-11-30: triaged: research; the +Inf history lead (found).
