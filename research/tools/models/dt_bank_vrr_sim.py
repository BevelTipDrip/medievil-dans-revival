"""Model of the VRR time step (research/docs/design-dt-bank-vrr.md): the game's measured DeltaTime through
(a) raw, (b) the whole-period bank (GOW3_DT_BANK=1) and (c) the smoothed bank (a second-order loop with a rate
re-lock), over synthetic frame starts at a 237 FPS cap.

    py -3.14 research/tools/models/dt_bank_vrr_sim.py [--jitter-ms 0.5] [--kp 16] [--ki 128] [--relock 0.1]

Per case: the time step's frame-to-frame change (p99 / max, % of the step), how far game time trails or leads real
time (max ms), and for the whole-period bank the frames given two periods (a hitch under VRR).
"""
import argparse

import numpy as np


def smoothed(dts, pace, kp, ki, relock):
    """S: the rate (seconds a frame); E: a fast average (~8 frames); bank: measured minus given time."""
    S = pace if pace > 0 else dts[0]
    E, bank, out = S, 0.0, []
    for dt in dts:
        if dt < 0.25 * S or dt > 4 * S:  # a load / pause / hitch: raw, the bank emptied
            out.append(dt)
            bank = 0.0
            continue
        E += (dt - E) / 8
        if relock and abs(E - S) > relock * S:  # a real rate change: follow it at once
            S = E
        x = bank + dt - S  # time owed beyond one frame at the current rate (S settles on the true rate)
        o = min(max(S + kp * x, 0.5 * S), 2 * S)
        bank += dt - o
        S += ki * x
        out.append(o)
    return np.array(out)


def whole_periods(dts, pace):
    bank, out = 0.0, []
    for dt in dts:
        bank += dt
        o = max(1, round(bank / pace)) * pace
        bank -= o
        out.append(o)
    return np.array(out)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument('--jitter-ms', type=float, default=0.5, help='frame-start jitter, uniform +- (default 0.5)')
    ap.add_argument('--kp', type=float, default=16, help='bank gain 1/kp (default 16)')
    ap.add_argument('--ki', type=float, default=128, help='rate gain 1/ki (default 128)')
    ap.add_argument('--relock', type=float, default=0.1, help='re-lock when the fast average is this far off (0: none)')
    a = ap.parse_args()
    rng = np.random.default_rng(1)
    P, N, j = 1 / 237, 6000, a.jitter_ms / 1e3

    def starts(period, n, t0=0.0):
        return t0 + np.arange(1, n + 1) * period + rng.uniform(-j, j, n)

    def dts(s):
        return np.diff(np.concatenate([[0.0], s]))

    s1 = starts(P, 3000)
    cases = {
        'on the cap': dts(starts(P, N)),
        '0.3 % under the cap': dts(starts(P * 1.003, N)),
        '237 -> 180 FPS at once': dts(np.concatenate([s1, starts(1 / 180, 3000, s1[-1])])),
        'ramp 237 -> 160 FPS': dts(np.cumsum(np.linspace(P, 1 / 160, N)) + rng.uniform(-j, j, N)),
        '2:1 alternation 0.8 / 1.2 P': np.array([P * (0.8 if i % 2 else 1.2) for i in range(N)]),
    }
    print(f'frame starts +-{a.jitter_ms} ms; smoothed: kp 1/{a.kp:g}, ki 1/{a.ki:g}, re-lock {a.relock:g}')
    for name, d in cases.items():
        raw = np.abs(np.diff(d[200:])) / d[201:]
        o = smoothed(d, P, 1 / a.kp, 1 / a.ki, a.relock)
        ch = np.abs(np.diff(o[200:])) / o[201:]
        lag = np.abs(np.cumsum(d) - np.cumsum(o))[200:]
        doubles = int((whole_periods(d, P) > 1.5 * P).sum())
        print(f'  {name:28s} raw change p99 {np.percentile(raw, 99) * 100:5.1f} %  |  smoothed change p99 '
              f'{np.percentile(ch, 99) * 100:4.2f} % max {ch.max() * 100:5.2f} %, game - real max {lag.max() * 1e3:5.2f} ms'
              f'  |  whole periods: {doubles} frames of 2P')


if __name__ == '__main__':
    main()
