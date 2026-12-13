---
id: wpr-capture-notes
kind: issue
title: "WPR captures: a note per capture; the first F8 press steals focus"
state: open
opened: 2026-11-15
updated: 2026-11-25
aliases: []
cards:
  - "[[wpr-capture]]"
---
## Now (2026-11-25)

The user (2026-11-15): after each hotkey save, ask for a short note (what was on screen, what was seen) and store it
with the trace before the hotkey re-arms. The numbering bug (a reused tag overwrote jitter-1.etl) is fixed: captures
get a new name each time since 2026-11-25 (card wpr-capture, code commit 8bfe9c7). Not recorded as done: the note per
capture, and the first F8 press stealing focus from the game (the user: only the first time). Small.

## Evidence

- Work queue row (history): docs/plan-work-queue.md, "Found on the way", "WPR captures: a note per capture" row.

## Timeline

- 2026-11-15: asked for (the user); the numbering restart and the F8 focus steal found in wpr-hotkey.ps1.
- 2026-11-25: captures never overwritten (8bfe9c7; card wpr-capture).
