---
id: pad-map-test-link
kind: issue
title: pad-map-test does not link on Windows (compat_win.c needs winmm)
state: open
opened: 2026-11-12
updated: 2026-11-12
aliases: []
cards:
  - "[[settings-menu]]"
---
## Now (2026-11-12)

The `pad-map-test` CMake target (gpu/CMakeLists.txt) does not link on Windows: src/compat_win.c needs winmm
(`timeBeginPeriod`); it builds by hand with `-lwinmm`. Found 2026-11-12 in the settings-menu work. Not fixed in the
build files as far as the queue records.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "pad-map-test" row.
- Card settings-menu, History.

## Timeline

- 2026-11-12: found building the settings menu tests.
