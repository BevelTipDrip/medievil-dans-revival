---
id: startup-device-lost
kind: issue
title: "Start-up stop "Device lost during submit" 7-9 s into a launch (5 of 14 launches on 2026-12-14)"
state: open
priority: high
opened: 2026-12-16
updated: 2026-12-16
aliases:
  - device lost at start
---
## Now (2026-12-16)

`SubmitExecution: Assertion Failed! Device lost during submit` (vk_scheduler.cpp) right after the HDR swapchain is
created, before any level loads. 5 of the user's 14 launches on 2026-12-14 21:27-21:47, with every Deck-switch
combination tried; also once each on 12-01, 12-02 and 12-13. A relaunch works. Not investigated (the user,
2026-12-14: "We'll investigate it later").

First check: about ten quick launches with `GOW3_SUBMIT_SPLIT` and `GOW3_UPLOAD_HASH` removed against ten with them,
to see whether the rate belongs to the new switches or to quick relaunches. A release should not ship a build that
does this one launch in three.

## Evidence

Run logs `user/logs/runs/run-20261214-2127*` to `-2147*`; table in graveyard-static-jitter (2026-12-14).

## Timeline

- 2026-12-14: found while the user tested the Deck switches; first taken for an early_frame_eop crash.
