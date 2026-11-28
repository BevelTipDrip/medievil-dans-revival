#!/usr/bin/env python3
# SPDX-License-Identifier: GPL-2.0-or-later
"""Reads a Dan state trace dump (GOW3_DAN_TRACE=1, dev build; card research/patches/tooling/dan-trace.md,
research/docs/study-dan-stuck-p19.md section 6) and prints the time around the stuck moment: which penetration
branch each resolve ended in, MTDs, the attempted moves of fallback (iv) (before and after fix B), positions,
stick input, step-ups, stuck calls and the pushes (SetInvoluntaryMove with its Blueprint caller).

    py -3.14 research/tools/dan_trace.py <dump.csv>                  summary of the last 2 s + the last 40 ticks
    py -3.14 research/tools/dan_trace.py <dump.csv> --seconds 5 --ticks 120 --events
    py -3.14 research/tools/dan_trace.py <dump.csv> --around 81234   ticks around one tick (from another dump's line)
    py -3.14 research/tools/dan_trace.py --compare a.csv b.csv ...   one column per dump (237 vs 60 FPS: move sizes, fix (b) N rows,
                                                                    blocked moves, pullbacks, step-ups, resolves)

Dumps: user/logs/dan-trace/<date-time>-<n>.csv (one line per dump in the run log: "Dan trace: dump ...").
"""
import argparse
import math
import statistics
import sys
from collections import Counter, defaultdict

F_COLUMNS = ("tick,ns,dt,mode,x0,y0,z0,x1,y1,z1,yaw,vx0,vy0,vz0,vx1,vy1,vz1,ax,ay,az,sx,sy,sz,px,py,pz,duration,"
             "flags,floor_flags,floor_dist,fnx,fny,fnz,floor_actor,floor_class,moves,start_pen,blocked,resolves,"
             "resolved,b_none,b_i,b_ii,b_iii,b_iv,b_iv_zero,last_branch,stepups,stepups_ok,stuck,slides,impulses,"
             "walk_it,fall_it,fly_it,fallbacks,lengthened,lengthened_max,held,still,evidence,moves_free,moves_stuck,"
             "window_time,window_state").split(",")
TEXT_F = {"floor_actor", "floor_class", "last_branch"}
# Event rows: <type>,tick,nest,branch,flags,v0..v14,name0,name1,name2. The v columns per type (src/runtime_dan_trace.c).
V_NAMES = {
    "M": "dx dy dz x0 y0 z0 x1 y1 z1 time nx ny nz depth len".split(),
    "R": "adjx adjy adjz mdx mdy mdz x0 y0 z0 x1 y1 z1 depth iv_len iv_before".split(),
    "P": "mtdx mtdy mtdz nx ny nz depth len time".split(),
    "S": "dx dy dz x0 y0 z0 x1 y1 z1 impact_z inx iny inz dz impact_above".split(),
    "K": "x y z nx ny nz depth time".split(),
    "L": "dx dy dz time nx ny nz result x1 y1 z1".split(),
    "I": "ix iy iz duration sx sy sz".split(),
    "B": "rawx rawy rawz cx cy cz ox oy oz speed minimum before after".split(),
    "W": "x y z fnx fny fnz floor_dist vx vy vz".split(),
    "J": "x0 y0 z0 x1 y1 z1 dist".split(),
    "U": "x0 y0 z0 x1 y1 z1 dist tested occupied".split(),
    "N": "before after target extra dt".split(),
}
NAMES = {"M": ("actor", "class", "component"), "R": ("actor", "class", "component"),
         "P": ("actor", "class", "component"), "S": ("actor", "class", "component"),
         "K": ("actor", "class", "component"), "L": ("actor", "class", "component"),
         "I": ("function", "caller", "caller_class"), "B": ("", "", ""), "W": ("floor_actor", "floor_class", ""),
         "J": ("", "", ""), "U": ("", "", ""), "N": ("", "", "")}
SPOTS = ["along the blocking normals", "along the normals and up", "straight up", "ring", "LastSafeLocation",
         "straight down toward the floor"]
# Fix (b) (GOW3_DAN_MIN_STEP, card ue4/dan-min-step): the N rows' kinds (the row's branch column).
MIN_STEP = {1: "b1 retries", 2: "b2 stand-offs", 4: "b3 from rest"}
UNSTICK_METHODS = {0: "no free spot, left in place", 1: "moved (MoveComponentImpl, no sweep)",
                   2: "set falling (free below)", 3: "move FAILED"}
MODES = {0: "none", 1: "walk", 2: "navwalk", 3: "fall", 4: "swim", 5: "fly", 6: "custom"}
BRANCHES = ["none", "i", "ii", "iii", "iv", "iv-zero"]
BRANCH_TEXT = {"none": "no branch (zero MTD / no primitive)", "i": "(i) teleport by MTD", "ii": "(ii) MTD sweep",
               "iii": "(iii) MTD1+MTD2 sweep", "iv": "(iv) MTD + attempted move",
               "iv-zero": "(iv) skipped: attempted move zero"}


def number(text):
    try:
        return float(text)
    except ValueError:
        return text


def read(path):
    meta, frames, events = {}, [], defaultdict(list)
    with open(path, encoding="utf-8", errors="replace") as f:
        for line in f:
            line = line.rstrip("\n")
            if line.startswith("# dan-trace"):
                for item in line.split()[2:]:
                    if "=" in item:
                        key, value = item.split("=", 1)
                        meta[key] = value
                continue
            if not line or line.startswith("#"):
                continue
            parts = line.split(",")
            kind = parts[0]
            if kind == "F":
                row = {}
                for name, value in zip(F_COLUMNS, parts[1:]):
                    row[name] = value if name in TEXT_F else number(value)
                frames.append(row)
            elif kind in V_NAMES:
                tick, nest, branch, flags = (int(p) for p in parts[1:5])
                values = [float(v) for v in parts[5:20]]
                names = parts[20:23]
                row = {"type": kind, "tick": tick, "nest": nest, "branch": branch, "flags": flags, "names": names}
                for name, value in zip(V_NAMES[kind], values):
                    row[name] = value
                events[tick].append(row)
    return meta, frames, events


def length(*v):
    return math.sqrt(sum(x * x for x in v))


def dist(a, b):
    return length(a[0] - b[0], a[1] - b[1], a[2] - b[2])


def loc1(fr):
    return (fr["x1"], fr["y1"], fr["z1"])


def stats(values):
    if not values:
        return "-"
    values = sorted(values)
    return "%.2f / %.2f / %.2f (n %d)" % (values[0], statistics.median(values), values[-1], len(values))


def describe(e):
    t = e["type"]
    nest = "".join(c for bit, c in ((1, "r"), (2, "s"), (4, "l")) if e["nest"] & bit) if t not in ("R",) else ""
    who = ",".join(n for n in e["names"] if n)
    if t == "M":
        f = e["flags"]
        hit = ("start-pen" if f & 16 else "blocked" if f & 8 else "clear") if f & 4 else "no hit result"
        return ("M %-4s %s move |%.2f| -> %s, %s%s%s" %
                (BRANCHES[e["branch"]] if e["nest"] & 1 else "", "sweep" if f & 1 else "teleport", e["len"],
                 "moved %.2f" % dist((e["x0"], e["y0"], e["z0"]), (e["x1"], e["y1"], e["z1"])) if f & 2 else "failed",
                 hit, (" t %.3f n (%.2f %.2f %.2f) depth %.3f" % (e["time"], e["nx"], e["ny"], e["nz"], e["depth"]))
                 if f & 4 and f & 24 else "", (" [%s]" % nest if nest else "") + (" " + who if who else "")))
    if t == "R":
        f = e["flags"]
        return ("R ended in %-8s %s  MTD |%.3f| (%.2f %.2f %.2f), attempted |%.2f|%s, %d moves, depth %.3f%s" %
                (BRANCHES[e["branch"]], "resolved" if f & 1 else "FAILED", length(e["adjx"], e["adjy"], e["adjz"]),
                 e["adjx"], e["adjy"], e["adjz"], length(e["mdx"], e["mdy"], e["mdz"]),
                 (", (iv) |%.2f| -> |%.2f|%s" % (e["iv_before"], e["iv_len"], " fix B" if f & 2 else ""))
                 if e["iv_len"] >= 0 else "", e["nest"], e["depth"], " " + who if who else ""))
    if t == "P":
        return "P MTD |%.3f| (%.2f %.2f %.2f) depth %.3f %s" % (e["len"], e["mtdx"], e["mtdy"], e["mtdz"], e["depth"], who)
    if t == "S":
        return ("S step-up %s: forward |%.2f|, impact %.1f cm above the centre, dz %.2f %s" %
                ("taken" if e["flags"] & 1 else "rejected", length(e["dx"], e["dy"], e["dz"]), e["impact_above"],
                 e["dz"], who))
    if t == "K":
        return "K OnCharacterStuckInGeometry depth %.3f n (%.2f %.2f %.2f) %s" % (e["depth"], e["nx"], e["ny"], e["nz"], who)
    if t == "L":
        return "L slide |%.2f| time %.3f -> %.3f n (%.2f %.2f %.2f) %s" % (
            length(e["dx"], e["dy"], e["dz"]), e["time"], e["result"], e["nx"], e["ny"], e["nz"], who)
    if t == "I":
        f = e["flags"]
        return ("I SetInvoluntaryMove %s: impulse (%.1f %.1f %.1f) duration %.2f, slide before |%.1f|, from %s"
                % ("accepted" if f & 1 else "refused (involuntary active)", e["ix"], e["iy"], e["iz"], e["duration"],
                   length(e["sx"], e["sy"], e["sz"]), " <- ".join(n for n in e["names"] if n) or "?"))
    if t == "W":
        return ("W landed (PhysFalling's Hit.Time == 0 rule) walking with no walkable floor: floor %.1f cm below, "
                "normal (%.2f %.2f %.2f) flags 0x%x, velocity before (%.0f %.0f %.0f) %s" %
                (e["floor_dist"], e["fnx"], e["fny"], e["fnz"], e["flags"], e["vx"], e["vy"], e["vz"], who))
    if t == "J":
        return "J moved outside the movement component: (%.1f %.1f %.1f) -> (%.1f %.1f %.1f), %.2f cm" % (
            e["x0"], e["y0"], e["z0"], e["x1"], e["y1"], e["z1"], e["dist"])
    if t == "U":
        kind = e["nest"] - 1
        return ("U fix D (stage %d): %s, (%.1f %.1f %.1f) -> (%.1f %.1f %.1f), %.1f cm%s, %d tested, %d occupied" %
                (e["branch"], UNSTICK_METHODS.get(e["flags"], str(e["flags"])), e["x0"], e["y0"], e["z0"], e["x1"],
                 e["y1"], e["z1"], e["dist"], (" " + SPOTS[kind]) if 0 <= kind < len(SPOTS) else "",
                 int(e["tested"]), int(e["occupied"])))
    if t == "N":
        k = e["branch"]
        if k == 1 and e["target"] >= 1 and e["target"] == int(e["target"]) and e["target"] <= 4:
            return ("N fix (b) b1: stock step-up rejected (probe |%.2f|), %d retries, %s" %
                    (e["before"], int(e["target"]), "taken at %.0f cm" % e["after"] if e["extra"] else "all rejected"))
        if k == 1:  # 16b1d36 (lengthened probe, debt)
            return ("N fix (b) b1 (16b1d36): step-up probe |%.2f| -> |%.2f| (30 FPS target %.2f), step-up %s" %
                    (e["before"], e["after"], e["target"], "taken" if e["extra"] else "rejected"))
        if k == 2:
            return ("N fix (b) b2: stand-off %.3f -> %.3f cm (sweep |%.2f|, k %.2f)" %
                    (e["before"], e["after"], e["target"], e["extra"]))
        if k == 4:
            return ("N fix (b) b3: move from rest %.3f -> %.3f cm (moved %.3f, |a| %.0f)" %
                    (e["before"], e["after"], e["target"], e["extra"]))
        return "N fix (b) debt (16b1d36): move %.2f -> %.2f cm (debt left %.2f)" % (e["before"], e["after"], e["target"])
    if t == "B":
        f = e["flags"]
        return ("B (iv) attempted |%.3f| -> |%.3f|%s%s (speed %.0f, one 30 FPS frame %.2f)" %
                (e["before"], e["after"], " lengthened" if f & 1 else "", " velocity direction" if f & 2 else "",
                 e["speed"], e["minimum"]))
    return t


def walking_no_floor(fr):
    """Walking with CurrentFloor not walkable (flags bit 1) or more than 10 cm below (stage 2)."""
    return int(fr["mode"]) == 1 and (not int(fr["floor_flags"]) & 2 or fr["floor_dist"] > 10.0)


def game_stuck_path(evs):
    """What the game's own stuck handling did to Dan (study-dan-stuck-p19.md section 9): resolves by branch and
    whether they moved him, OnCharacterStuckInGeometry, landings with no floor, outside moves, fix D."""
    print("\ngame stuck path (what the engine did about it):")
    resolves = [e for e in evs if e["type"] == "R"]
    for b in range(len(BRANCHES)):
        rs = [e for e in resolves if e["branch"] == b]
        if not rs:
            continue
        moved = [dist((e["x0"], e["y0"], e["z0"]), (e["x1"], e["y1"], e["z1"])) for e in rs]
        ok = sum(1 for e in rs if e["flags"] & 1)
        e = rs[-1]
        target = (e["x0"] + e["adjx"], e["y0"] + e["adjy"], e["z0"] + e["adjz"])
        print("  game unstick %-34s %5d: reported resolved %d, moved Dan in %d (max %.2f cm); last: from (%.1f, %.1f, "
              "%.1f) to (%.1f, %.1f, %.1f), MTD target (%.1f, %.1f, %.1f)%s" %
              (BRANCH_TEXT[BRANCHES[b]], len(rs), ok, sum(1 for m in moved if m >= 0.01), max(moved), e["x0"], e["y0"],
               e["z0"], e["x1"], e["y1"], e["z1"], *target,
               "  [Dan's non-sweep moves are dropped by the game's custom-collider move]" if BRANCHES[b] == "i" else ""))
    ks = [e for e in evs if e["type"] == "K"]
    if ks:
        print("  OnCharacterStuckInGeometry (01.02 0x1ea8100): %d calls; it only sets bJustTeleported (the velocity is "
              "kept), Dan is not moved (last at (%.1f, %.1f, %.1f))" % (len(ks), ks[-1]["x"], ks[-1]["y"], ks[-1]["z"]))
    if not resolves and not ks:
        print("  none: no resolve, no stuck call (no move started penetrating)")
    for e in [e for e in evs if e["type"] in "WJU"][-12:]:
        print("  %s" % describe(e))


def pct(values, q):
    if not values:
        return float("nan")
    values = sorted(values)
    return values[min(len(values) - 1, int(q * (len(values) - 1) + 0.5))]


def pullback(size):
    """The game's sweep copy's PullBackHit back-off for a blocked move of this length (study 3, R2)."""
    if size >= 10.0:
        return 1.0
    return max(0.1, 0.1 * size)


def metrics(meta, frames, events):
    """Per-dump numbers that change with the frame rate (237 vs 60 FPS: study-dan-stuck-p19.md sections 3 and 9)."""
    out = {}
    ticks = [int(fr["tick"]) for fr in frames]
    evs = [e for t in ticks for e in events.get(t, [])]
    dts = [fr["dt"] for fr in frames if fr["dt"] > 0]
    out["reason / build"] = "%s / %s" % (meta.get("reason", "?"), meta.get("build", "?"))
    out["FPS (median dt)"] = "%.0f" % (1.0 / statistics.median(dts)) if dts else "-"
    out["ticks (s)"] = "%d (%.1f s)" % (len(frames), sum(dts))
    held = [fr for fr in frames if int(fr["flags"]) & 16]
    out["stick held, ticks"] = "%d" % len(held)
    moves = [e for e in evs if e["type"] == "M" and e["flags"] & 1]
    main_moves = [e for e in moves if not e["nest"]]
    out["swept moves per tick"] = "%.2f" % (len(moves) / max(1, len(frames)))
    out["main move cm: median / p90"] = "%.3f / %.3f" % (pct([e["len"] for e in main_moves], .5),
                                                         pct([e["len"] for e in main_moves], .9))
    blocked = [e for e in moves if e["flags"] & 8]
    at0 = [e for e in blocked if e["time"] <= 0.01 or e["flags"] & 16]
    out["swept moves blocked / at t = 0 (share of all)"] = "%d / %d (%.0f%%)" % (
        len(blocked), len(at0), 100.0 * len(at0) / max(1, len(moves)))
    out["pullback of blocked moves cm (the rule): median"] = "%.3f" % pct([pullback(e["len"]) for e in blocked], .5)
    out["blocked moves' hit time: median"] = "%.3f" % pct([e["time"] for e in blocked], .5)
    rest = [fr for fr in held if length(fr["vx0"], fr["vy0"], fr["vz0"]) < 1.0]
    out["held ticks starting from rest (|v| < 1 cm/s)"] = "%d (%.0f%%)" % (len(rest), 100.0 * len(rest) / max(1, len(held)))
    steps = [e for e in evs if e["type"] == "S"]
    out["step-ups tried / taken"] = "%d / %d" % (len(steps), sum(1 for e in steps if e["flags"] & 1))
    probes = [length(e["dx"], e["dy"], e["dz"]) for e in steps]
    out["step-up forward probe cm: median / p90"] = "%.3f / %.3f" % (pct(probes, .5), pct(probes, .9))
    out["step-ups with the impact > 46 cm above the centre"] = "%d" % sum(1 for e in steps if e["impact_above"] > 46)
    ups = [e for e in moves if e["nest"] & 2 and e["dz"] > 1 and abs(e["dx"]) + abs(e["dy"]) < 0.01]
    out["step-up up-sweeps / blocked at t = 0"] = "%d / %d" % (
        len(ups), sum(1 for e in ups if e["flags"] & 8 and e["time"] <= 0.01))
    out["start-penetrating moves"] = "%d" % sum(1 for e in moves if e["flags"] & 16)
    resolves = [e for e in evs if e["type"] == "R"]
    by = Counter(BRANCHES[e["branch"]] for e in resolves)
    moved = Counter(BRANCHES[e["branch"]] for e in resolves
                    if dist((e["x0"], e["y0"], e["z0"]), (e["x1"], e["y1"], e["z1"])) >= 0.01)
    out["resolves by branch (of them moved Dan)"] = ", ".join(
        "%s %d (%d)" % (b, by[b], moved[b]) for b in BRANCHES if by[b]) or "-"
    fb = [e for e in evs if e["type"] == "B"]
    out["(iv) attempted move cm: median"] = "%.2f" % pct([e["before"] for e in fb], .5) if fb else "-"
    out["stuck calls / landed no floor / outside moves / fix D"] = "%d / %d / %d / %d" % tuple(
        sum(1 for e in evs if e["type"] == t) for t in "KWJU")
    mins = [e for e in evs if e["type"] == "N"]
    for kind, name in MIN_STEP.items():
        rows = [e for e in mins if e["branch"] == kind]
        if kind == 1:
            taken = [e for e in rows if e["extra"]]
            out["fix (b) %s: n, taken / probe -> cm" % name] = "%d, %d / %.2f -> %.0f" % (
                len(rows), len(taken), pct([e["before"] for e in rows], .5),
                pct([e["after"] for e in taken], .5)) if rows else "-"
        else:
            out["fix (b) %s: n / cm before -> after" % name] = "%d / %.3f -> %.3f" % (
                len(rows), pct([e["before"] for e in rows], .5), pct([e["after"] for e in rows], .5)) if rows else "-"
    out["ticks walking with no walkable floor"] = "%d" % sum(1 for fr in frames if walking_no_floor(fr))
    if "window_state" in frames[0]:
        out["ticks in a stuck window >= 0.5 s (stage 1 / stage 2)"] = "%d / %d" % (
            sum(1 for fr in frames if fr["window_time"] >= 0.5 and int(fr["window_state"]) & 2),
            sum(1 for fr in frames if fr["window_time"] >= 0.5 and int(fr["window_state"]) & 4))
    return out


def compare(paths):
    cols, names = [], []
    for path in paths:
        meta, frames, events = read(path)
        col = metrics(meta, frames, events) if frames else {}
        cols.append(col)
        for name in col:
            if name not in names:
                names.append(name)
    short = [p.replace("\\", "/").split("/")[-1] for p in paths]
    width = max(20, max(len(n) for n in short) + 2)
    print("%-56s" % "" + "".join("%-*s" % (width, n) for n in short))
    for name in names:
        print("%-56s" % name + "".join("%-*s" % (width, c.get(name, "-")) for c in cols))
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("dump", nargs="+", help="a dump (several with --compare)")
    parser.add_argument("--compare", action="store_true", help="one column of metrics per dump")
    parser.add_argument("--seconds", type=float, default=2.0, help="summary window before the trigger (2)")
    parser.add_argument("--ticks", type=int, default=40, help="timeline ticks before the trigger (40)")
    parser.add_argument("--around", type=int, help="centre the timeline on this tick")
    parser.add_argument("--events", action="store_true", help="every event under its tick in the timeline")
    args = parser.parse_args()
    if args.compare:
        return compare(args.dump)
    args.dump = args.dump[0]
    meta, frames, events = read(args.dump)
    if not frames:
        sys.exit("no F rows in %s" % args.dump)
    trigger = int(meta.get("tick", frames[-1]["tick"]))
    by_tick = {int(fr["tick"]): fr for fr in frames}
    end = by_tick.get(trigger, frames[-1])
    print("%s: build %s, reason %s, trigger tick %d, dump %s; %d ticks (%.1f s), %d events; fix B calls %s, "
          "lengthened %s" % (args.dump, meta.get("build", "?"), meta.get("reason", "?"), trigger, meta.get("dump", "?"),
                             len(frames), (frames[-1]["ns"] - frames[0]["ns"]) / 1e9,
                             sum(len(v) for v in events.values()), meta.get("fix_b_calls", "?"),
                             meta.get("fix_b_lengthened", "?")))
    window = [fr for fr in frames if fr["ns"] >= end["ns"] - args.seconds * 1e9 and fr["tick"] <= end["tick"]]
    ticks = [int(fr["tick"]) for fr in window]
    wev = [e for t in ticks for e in events.get(t, [])]
    dts = [fr["dt"] for fr in window if fr["dt"] > 0]
    fps = 1.0 / statistics.median(dts) if dts else 0
    print("\n== last %.1f s before the trigger: %d ticks, ~%.0f FPS, Dan moved %.2f cm (start (%.1f, %.1f, %.1f), "
          "end (%.1f, %.1f, %.1f))" % (args.seconds, len(window), fps, dist(loc1(window[0]), loc1(window[-1])),
                                       *loc1(window[0]), *loc1(window[-1])))
    modes = Counter(MODES.get(int(fr["mode"]), str(fr["mode"])) for fr in window)
    held = sum(1 for fr in window if int(fr["flags"]) & 16)
    print("modes: %s; stick held %d of %d ticks; bJustTeleported set (a resolve reported success, or a stuck call) "
          "%d ticks" %
          (", ".join("%s %d" % kv for kv in modes.most_common()), held, len(window),
           sum(1 for fr in window if int(fr["flags"]) & 1)))
    # The stuck episode: the last stretch within 2 cm of the trigger position.
    start = len(window) - 1
    while start > 0 and dist(loc1(window[start - 1]), loc1(end)) < 2.0:
        start -= 1
    first_pen = next((fr for fr in window[start:] if fr["start_pen"] > 0), None)
    print("within 2 cm of the end position since tick %d (%.3f s before the trigger)%s" %
          (window[start]["tick"], (end["ns"] - window[start]["ns"]) / 1e9,
           ", first start-penetrating move at tick %d" % first_pen["tick"] if first_pen else ", no start-penetrating move"))
    resolves = [e for e in wev if e["type"] == "R"]
    print("\nresolves: %d (%d failed), by the branch they ended in:" % (len(resolves),
                                                                   sum(1 for e in resolves if not e["flags"] & 1)))
    for b in range(len(BRANCHES)):
        rs = [e for e in resolves if e["branch"] == b]
        if rs:
            ok = sum(1 for e in rs if e["flags"] & 1)
            print("  %-36s %5d  (%d resolved, %d failed)" % (BRANCH_TEXT[BRANCHES[b]], len(rs), ok, len(rs) - ok))
    mtd = [e["len"] for e in wev if e["type"] == "P"]
    print("MTD length (cm) min / median / max: %s" % stats(mtd))
    att = [length(e["mdx"], e["mdy"], e["mdz"]) for e in resolves]
    print("attempted move at the resolve (TraceEnd - TraceStart, cm): %s" % stats(att))
    fb = [e for e in wev if e["type"] == "B"]
    if fb:
        print("(iv) fallbacks: %d; attempted move %s -> used %s; lengthened by fix B %d, velocity direction %d, fix B %s"
              % (len(fb), stats([e["before"] for e in fb]), stats([e["after"] for e in fb]),
                 sum(1 for e in fb if e["flags"] & 1), sum(1 for e in fb if e["flags"] & 2),
                 "on" if any(e["flags"] & 4 for e in fb) else "off (observed only)"))
    pen = sum(fr["start_pen"] for fr in window)
    print("moves %d, start-penetrating %d, blocked %d; slides %d; stuck calls %d" %
          (sum(fr["moves"] for fr in window), pen, sum(fr["blocked"] for fr in window),
           sum(fr["slides"] for fr in window), sum(fr["stuck"] for fr in window)))
    steps = [e for e in wev if e["type"] == "S"]
    if steps:
        print("step-ups: %d tried, %d taken; impact above the capsule centre %s; forward probe %s" %
              (len(steps), sum(1 for e in steps if e["flags"] & 1), stats([e["impact_above"] for e in steps]),
               stats([length(e["dx"], e["dy"], e["dz"]) for e in steps])))
    touched = Counter(",".join(n for n in e["names"] if n) for e in wev if e["type"] in "MPRSK" and any(e["names"]))
    if touched:
        print("surfaces touched (actor, class, component: rows):")
        for name, n in touched.most_common(8):
            print("  %5d  %s" % (n, name))
    pushes = [e for e in wev if e["type"] == "I"]
    if pushes:
        print("pushes (SetInvoluntaryMove): %d" % len(pushes))
        for who, n in Counter(" <- ".join(x for x in e["names"] if x) for e in pushes).most_common(6):
            print("  %5d  %s" % (n, who))
    floors = Counter("%s (%s)" % (fr["floor_actor"], fr["floor_class"]) for fr in window if fr["floor_actor"])
    if floors:
        print("floor: %s" % ", ".join("%s %d" % kv for kv in floors.most_common(4)))
    nofloor = sum(1 for fr in window if walking_no_floor(fr))
    if nofloor:
        print("walking with no walkable floor in reach: %d ticks (floor %.1f cm below at the end, flags 0x%x)" %
              (nofloor, end["floor_dist"], int(end["floor_flags"])))
    game_stuck_path(wev)
    print("\n== per-dump metrics (compare dumps with --compare)")
    for name, value in metrics(meta, frames, events).items():
        print("  %-56s %s" % (name, value))
    # Timeline.
    centre = args.around if args.around is not None else int(end["tick"])
    idx = min(range(len(frames)), key=lambda i: abs(frames[i]["tick"] - centre))
    lo = max(0, idx - args.ticks + (args.ticks // 2 if args.around is not None else 0))
    hi = min(len(frames), lo + args.ticks + 1)
    print("\n== timeline, ticks %d-%d (t ms before the trigger; loc = end of tick; v = velocity; a = stick direction; "
          "res = resolve branches, ! = failed)" % (frames[lo]["tick"], frames[hi - 1]["tick"]))
    for fr in frames[lo:hi]:
        t = int(fr["tick"])
        evs = events.get(t, [])
        res = " ".join(BRANCHES[e["branch"]] + ("" if e["flags"] & 1 else "!") for e in evs if e["type"] == "R")
        mt = [e["len"] for e in evs if e["type"] == "P"]
        iv = ["%.2f->%.2f" % (e["before"], e["after"]) for e in evs if e["type"] == "B"]
        a = (fr["ax"], fr["ay"], fr["az"])
        al = length(*a)
        print("%8d %7.1f %5.2fms %-4s (%9.2f %9.2f %8.2f) d%5.2f |v|%6.1f a%s mv %d pen %d%s%s%s%s%s%s%s" % (
            t, (fr["ns"] - end["ns"]) / 1e6, fr["dt"] * 1000, MODES.get(int(fr["mode"]), "?"), *loc1(fr),
            dist((fr["x0"], fr["y0"], fr["z0"]), loc1(fr)), length(fr["vx1"], fr["vy1"], fr["vz1"]),
            "(%5.2f %5.2f)" % (a[0] / al, a[1] / al) if al > 1 else "(  -    -  )", fr["moves"], fr["start_pen"],
            " res " + res if res else "", " mtd " + "/".join("%.2f" % m for m in mt) if mt else "",
            " iv " + " ".join(iv) if iv else "", " step %d/%d" % (fr["stepups_ok"], fr["stepups"]) if fr["stepups"] else "",
            " STUCK" if fr["stuck"] else "", " push" if fr["impulses"] else "",
            " slide |%.0f|" % length(fr["sx"], fr["sy"], fr["sz"]) if length(fr["sx"], fr["sy"], fr["sz"]) > 1 else ""))
        if args.events:
            for e in evs:
                print("           %s" % describe(e))
    return 0


if __name__ == "__main__":
    sys.exit(main())
