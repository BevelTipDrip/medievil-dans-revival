# Issue records to confirm with the user (2026-12-13)

When the work queue's live rows became issue records (commit 648df1b), these looked closed, moot or contradictory
in the record. Each needs the user's decision; then update the record's `state` and Now, and run
`py -3.14 tools/patchmap.py queue`.

1. **QoL 11 cursor** (card cursor-hide): the queue's decisions list says done (`4bb5565` + `638b6a0`), its table row
   says "open, small". No issue record was made; confirm done.
2. **[[s1-boot-crash]]**: the queue says "not fixed"; git has `8e4b78d` (2026-11-25) and the 2.5.2 notes list an
   "S1 crash fix"; no card, no verification recorded. Needs a card and a decision whether to close.
3. Probably closed:
   - [[scarecrow-obstacle-60fps]]: the Grain Grinder fix `236bfa2` was run 2026-11-26 and is in 2.5.2 (no card).
   - [[intro-pan-stutter]] (#5): the DeltaTime bank runs showed even pans; the reporter has not confirmed.
   - [[overlay-pacing-60]] (P20): the 237 case was addressed by queue-priority.
   - [[graphics-settings-live]], [[uma-zero-copy]]: rows never updated.
   - [[options-menu-settings-row]]: its cards are active and on; the queue's "not run" looks stale.
   - [[ue4-override-presets]]: possibly moot after graphics-quality-sync.
4. Rows from the old `hdr` branch that may be moot (plan-hdr-final, 2026-11-22, rebuilt HDR without those parts):
   [[hdr-fog-contrast]], [[hdr-aces-look]], [[hdr-tonemapper-grain]], the test-pattern items in
   [[hdr-review-leftovers]].
5. Unknown whether fixed or covered:
   - [[quit-menu-recorder-hang]]: does the 200 % deadlock fix `3a84125` cover it?
   - [[renderdoc-black-start]]: not re-tested after the warm-up fixes.
   - Issue #10 ([[intel-arc-lds-barriers]]): the fix `ecc0b06` is on gpu-profiling, in no release.
6. [[deltatime-bank-vrr]]: the queue says the bank's default comes "later"; card dt-bank says on by default since
   2026-12-06 (the record follows the card).
