Part of [study-dan-stuck-p19](../study-dan-stuck-p19.md) · section 06

## 5. Recommendation

1. **S1, the Dan state trace (section 6)**, dev build, off by default. It answers which branch fails at the P19 spot and
   whether R3 (step-up), R5 (impulses) or R2/R4 are involved, so the fix order below follows data, not toggles.
2. **Fix B** if the trace shows the stuck frames ending in a failed (iv) with a short MoveDelta (expected).
3. **Fix A** (`p.MoveIgnoreFirstBlockingOverlap=1`) as its own launch, then `p.PenetrationPullbackDistance=0.5` as
   another.
4. Fix C only with impulse rows at the wedge; fix D only if B + A leave wedges.
