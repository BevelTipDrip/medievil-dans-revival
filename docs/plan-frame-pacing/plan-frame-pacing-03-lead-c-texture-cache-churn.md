Part of [plan-frame-pacing](../plan-frame-pacing.md) · section 03

## Lead C: texture-cache churn (second)

`BindResources` → `ResolveOverlap` → `FreeImage` → `SignalImpl::Protect` → `VirtualProtect` (~11% of stage B).
Measure which images are freed / re-created per frame and why the overlap repeats; compare Bloodborne's collector
fixes (#4).
