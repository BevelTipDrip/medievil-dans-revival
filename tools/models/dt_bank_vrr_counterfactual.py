"""On a real run (flip trace with View buffers + PresentMon -Qpc): the on-screen speed per frame as it was (raw game
dt), with the smoothed bank (design-dt-bank-vrr.md) applied to the same game dt, with a constant step, and ideal
(the step equal to the displayed gap). Pan windows are hard-coded for the 2026-12-04 23:29 run; edit them per run.

    py -3.14 research/tools/models/dt_bank_vrr_counterfactual.py <flip-trace.csv> <pm.csv>
"""
import sys, argparse, numpy as np
sys.path.insert(0, 'research/tools'); sys.path.insert(0, 'research/tools/models')
import camera_cadence as cc
from dt_bank_vrr_sim import smoothed
cap = {}
def grab(a, tt, dyaw, px_yaw, px_10m, dt, sgap, pgap, dgap=None):
    cap.update(tt=tt, dyaw=dyaw, px=px_yaw, dt=dt, pgap=pgap, dgap=dgap)
cc.pans = grab
a = argparse.Namespace(trace=sys.argv[1], presentmon=sys.argv[2], qpc_hz=1e7, pans=True, min_yaw=0.02, width=3840.0,
                       min_pan=3.0, trim=1.0, worst=0, rows=0, pan_log=None, t0=0, t1=1e9)
cc.run(a, 300, 1e9)
tt, px, dt, dgap = cap['tt'], np.abs(cap['px']), cap['dt'], cap['dgap']
P = 1 / 237
for name, (t0, t1) in {'slow (2.7 px/ms)': (302, 328), 'middle (6.7)': (340.5, 373.8), 'fast (10.8)': (384.5, 408)}.items():
    s = np.where((tt >= t0) & (tt <= t1) & np.isfinite(dgap) & (dgap > 0.5) & (dt > 0))[0]
    rate = np.median(px[s] / dt[s])          # px per ms of game time: the pan's own speed
    out = smoothed(dt[s] / 1e3, P, 1 / 16, 1 / 128, 0.1) * 1e3
    def stats(step):
        v = step / dgap[s]
        ch = np.abs(np.diff(v)) / np.median(v)
        med = cc.rolling_median(v, 15); off = np.abs(v - med) / med
        return f'change p99 {np.percentile(ch, 99)*100:5.1f} %, max {ch.max()*100:5.1f} %; off local p99 {np.percentile(off,99)*100:5.1f} %, frames > 5 % {np.mean(off>0.05)*100:4.1f} %'
    print(f'== {name}: {len(s)} frames; displayed gap sd {np.std(dgap[s]):.3f} ms ({np.std(dgap[s])/np.mean(dgap[s])*100:.1f} %), game dt sd {np.std(dt[s]):.3f} ms')
    print('   now (raw dt)        ', stats(px[s]))
    print('   smoothed bank (=2)  ', stats(rate * out))
    print('   constant step P     ', stats(rate * np.full(len(s), P * 1e3)))
    print('   ideal (dt = gap)    ', stats(rate * dgap[s]))
print('--- big steps')
s = np.where((tt >= 302) & (tt <= 408) & (np.abs(cap['dyaw']) > 0.02) & np.isfinite(dgap))[0]
big = s[dt[s] > 1.4 * np.median(dt[s])]
print(f'{len(big)} of {len(s)} panning frames with game dt > 1.4x median ({np.median(dt[s]):.3f} ms): '
      f'{len(big) / ((tt[s[-1]] - tt[s[0]]) / 60):.1f} a minute; their displayed gap median {np.median(dgap[big]):.3f} ms, '
      f'game dt median {np.median(dt[big]):.3f}; the frame after: game dt median {np.median(dt[big + 1]):.3f}')
