Part of [patches-and-pr-proposal](../patches-and-pr-proposal.md) · section 07

## 5. Inconsistencies and gaps found in the docs

1. **Revert hash**: plan-frame-pacing.md (T-L1) says L1 was reverted in `47735b3`; the revert on `lab` is `bc60b8b`.
2. **Bit 62 used twice**: L1 (`0705e49`, reverted) and later `TargetedHostCopyWaits` (B1). Only B1 remains; old logs
   that mention bit 62 before T-B1 mean L1.
3. **R1 marked "Verified"** in the plan-frame-pacing.md Stages table ("no visual issues (the user)"), but R1 later
   caused V2 and was reverted. The table was not updated.
4. **plan-roadmap.md Progress table is stale**: no entries for R2, R3, V3, P1, M1, V4, C3, D2; I2 still says "R1 (L6)
   built, A/B next"; L1 says "uncommitted" in plan-baseline-issues.md though it is committed.
5. **START-HERE.md** "Current state" is from 2026-10-18 morning: says `research/` is not committed (it is, `a2be9fb`),
   build "not run in game yet", I2 as open; its rules line and CLAUDE.md call `origin` the public upstream
   (bc160201983), while repo-boundaries.md and the state table say `origin` is the BevelTipDrip fork and `upstream`
   is bc160201983. The handoff covers only 2026-10-18; no handoff for 2026-10-19.
6. **Licence**: repo-boundaries.md and START-HERE.md call the Bloodborne port "GPL-2.0"; its files and README say
   GPL-2.0-or-later.
7. **L5 status**: still "one more session to call it verified"; later clean sessions exist but were never recorded
   against it.
8. **I1 log gap**: the run the user verified left no log; log evidence comes from a later run (`i2-profile-4k`). Fine,
   but the PR record must say so. Upstream's different fix for the same issue is not mentioned anywhere in our docs.
9. **D2 has no live A/B** (correction 1), and its comparison runs lacked the 4K boot (correction 2).
10. **V4**: the user's in-game confirmation is "box gone" in the live A/B; the conclusion that missing "torch shadows"
    were the leak rests on RenderDoc, without a recorded user verdict on it.
11. **V3**: validation-layer run planned, never done (now moot for upstream).
12. **Commit messages vs docs**: D2's commit message says each download cost "~3 ms"; T-D1b says ~73 ms of waits per
    second at ~27/s (≈ 2.7 ms), T-SF1 says up to 5.8 ms each: consistent, but the PR should quote the measured
    range, not a round figure.
13. **Untested platforms**: no Linux build of any lab change; no AMD / Intel GPU runs (upstream's #18 shows AMD
    drivers differ on exactly the image-view rules V3 / V4 sit near).
