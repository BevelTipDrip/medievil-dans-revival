---
id: upload-hash-followups
kind: issue
title: "Upload hashing (GOW3_UPLOAD_HASH): time it, decide the default, maybe move it to the recorder"
state: queued
opened: 2026-12-16
updated: 2026-12-16
aliases:
  - hash timer
  - hash on the recorder
cards:
  - "[[upload-hash]]"
---
## Now (2026-12-16)

The prototype ([[upload-hash]]) is on in the user's setup and off by default. With the source fixes
([[pool-churn-source]]) it hashes about 1 MiB a frame in levels (3 MiB before) and still skips about two thirds.

Queue (the user, 2026-12-16: "add it to the queue, we'll tackle it later"):
1. A timer around the hash in the per-frame table (dev), to measure its share of stage B's time. Estimate only so
   far: 40-100 us per MiB.
2. With that number: whether moving the hash to the VkRecorder thread is worth it (Claude's view 2026-12-16: not now;
   revisit if the hash is a real share of stage B's time where stage B is the limit, e.g. the Deck).
3. Decide the default; before that a longer audited session in more levels, and a look at the two audit mismatches
   that only appeared with [[lock-range]] on.

## Evidence

Runs 2026-12-14 20:51 (89,626 audits equal), 2026-12-15 23:26 (88,624 equal, 2 different, lock-range on),
2026-12-16 01:18 (386,943 equal). Per-frame volumes: graveyard-static-jitter and the upload-hash card.

## Timeline

- 2026-12-14: prototype, audit and fixes (twin check, backing-view hashing).
- 2026-12-16: follow-ups queued.
