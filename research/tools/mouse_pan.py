"""Constant-rate mouse movement for camera-cadence tests (issue #5, 2026-12-02; Windows).

    py -3.14 research/tools/mouse_pan.py [--rate 1200] [--dy 0] [--max-seconds 30] [--log FILE]

Press numpad * (--key picks another: num+, num-, num/, pause, scrolllock, f7, ...) with the game focused or not to
start a pan, again to stop it (or it stops after --max-seconds). The key is read directly: the game sees nothing.
While on, relative mouse movement is injected with SendInput at --rate counts per second, by time: every wake-up
(about each millisecond) sends exactly the counts owed for the time elapsed since the start, so the input is even in
time and independent of the game's frames. Each frame the game then receives the counts of its own input window:
if those windows grow and shrink from frame to frame, the camera's step per frame alternates although the input
does not (compare with the game's DeltaTime: research/tools/camera_cadence.py on a GOW3_STALE_DETECT=2 capture).

The log (default research-data/mouse-pan-<time>.csv) has one row per burst: start / stop on QueryPerformanceCounter
(ns, the flip trace's steady_clock on Windows) and on the wall clock, counts sent and the rate, to line them up with
a flip trace. Ctrl+C quits.
"""
import argparse
import ctypes
import ctypes.wintypes as wt
import datetime
import os
import time

user32 = ctypes.WinDLL('user32', use_last_error=True)
winmm = ctypes.WinDLL('winmm')
kernel32 = ctypes.WinDLL('kernel32', use_last_error=True)

INPUT_MOUSE = 0
MOUSEEVENTF_MOVE = 0x0001
VK_PAUSE = 0x13
# --key names: the keyboard key that starts / stops a pan (read with GetAsyncKeyState, so the game sees nothing).
KEYS = {'pause': 0x13, 'scrolllock': 0x91, 'insert': 0x2D, 'home': 0x24, 'end': 0x23, 'pageup': 0x21,
        'pagedown': 0x22, 'numlock': 0x90, **{f'f{i}': 0x6F + i for i in range(1, 25)},
        # The numpad's operator keys send the same code with Num Lock on or off (the digits do not).
        'num*': 0x6A, 'num+': 0x6B, 'num-': 0x6D, 'num/': 0x6F, **{f'num{i}': 0x60 + i for i in range(10)}}


class MOUSEINPUT(ctypes.Structure):
    _fields_ = [('dx', wt.LONG), ('dy', wt.LONG), ('mouseData', wt.DWORD), ('dwFlags', wt.DWORD),
                ('time', wt.DWORD), ('dwExtraInfo', ctypes.c_size_t)]


class INPUT(ctypes.Structure):
    class _U(ctypes.Union):
        _fields_ = [('mi', MOUSEINPUT), ('pad', ctypes.c_byte * 32)]
    _anonymous_ = ('u',)
    _fields_ = [('type', wt.DWORD), ('u', _U)]


def send_move(dx, dy):
    inp = INPUT(type=INPUT_MOUSE)
    inp.mi = MOUSEINPUT(dx=dx, dy=dy, mouseData=0, dwFlags=MOUSEEVENTF_MOVE, time=0, dwExtraInfo=0)
    if user32.SendInput(1, ctypes.byref(inp), ctypes.sizeof(INPUT)) != 1:
        raise OSError(ctypes.get_last_error(), 'SendInput failed')


def qpc_ns():
    c, f = ctypes.c_int64(), ctypes.c_int64()
    kernel32.QueryPerformanceCounter(ctypes.byref(c))
    kernel32.QueryPerformanceFrequency(ctypes.byref(f))
    return c.value * 1_000_000_000 // f.value


def pressed_edge(state):
    down = bool(user32.GetAsyncKeyState(state[1]) & 0x8000)
    edge = down and not state[0]
    state[0] = down
    return edge


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument('--rate', type=float, default=1200.0, help='horizontal counts per second (negative: left)')
    ap.add_argument('--dy', type=float, default=0.0, help='vertical counts per second')
    ap.add_argument('--max-seconds', type=float, default=30.0)
    ap.add_argument('--key', default='num*', choices=sorted(KEYS),
                    help='the keyboard key that starts / stops a pan (default: numpad *)')
    here = os.path.dirname(os.path.abspath(__file__))
    default_log = os.path.join(here, '..', '..', 'research-data',
                               'mouse-pan-' + datetime.datetime.now().strftime('%Y%m%d-%H%M%S') + '.csv')
    ap.add_argument('--log', default=default_log)
    a = ap.parse_args()
    winmm.timeBeginPeriod(1)
    os.makedirs(os.path.dirname(os.path.abspath(a.log)), exist_ok=True)
    log = open(a.log, 'w', buffering=1)
    log.write('event,qpc_ns,wall_ns,counts_x,counts_y,rate_x,rate_y\n')
    print(f'{a.key}: start / stop a pan at {a.rate:g} counts/s (dy {a.dy:g}/s, at most {a.max_seconds:g} s). '
          f'Log: {os.path.abspath(a.log)}. Ctrl+C quits.', flush=True)
    key = [False, KEYS[a.key]]
    try:
        while True:
            if not pressed_edge(key):
                time.sleep(0.01)
                continue
            t0 = time.perf_counter()
            q0, w0 = qpc_ns(), time.time_ns()
            log.write(f'start,{q0},{w0},0,0,{a.rate},{a.dy}\n')
            print(f'pan on  ({datetime.datetime.now():%H:%M:%S.%f})', flush=True)
            sent_x = sent_y = 0
            while True:
                time.sleep(0.001)
                el = time.perf_counter() - t0
                want_x, want_y = int(a.rate * el), int(a.dy * el)
                if want_x != sent_x or want_y != sent_y:
                    send_move(want_x - sent_x, want_y - sent_y)
                    sent_x, sent_y = want_x, want_y
                if pressed_edge(key) or el >= a.max_seconds:
                    break
            q1, w1 = qpc_ns(), time.time_ns()
            log.write(f'stop,{q1},{w1},{sent_x},{sent_y},{a.rate},{a.dy}\n')
            print(f'pan off ({datetime.datetime.now():%H:%M:%S.%f}): {sent_x} x, {sent_y} y counts in '
                  f'{(q1 - q0) / 1e9:.2f} s', flush=True)
    except KeyboardInterrupt:
        pass
    finally:
        winmm.timeEndPeriod(1)
        log.close()


if __name__ == '__main__':
    main()
