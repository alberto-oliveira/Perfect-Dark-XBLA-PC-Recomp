"""Reads what the copies recorded of a chain of test matches and writes what looks wrong.

    python tools/freeplay/analyze.py <folder> [-o report.md]

<folder> holds each copy's recording (freeplay-*.jsonl, src/pd_flight_recorder.h) and log
(perfect_dark_*.log), as Run-FreePlay.ps1 collects them. The recordings share the PC's clock, so
the copies are compared moment by moment. Each check is a function below that yields findings.
"""
import argparse
import bisect
import collections
import json
import pathlib
import re

import sys

CUSTOM = {0x51: "Demolition Bow", 0x52: "Shredder", 0x44: "Chronos", 0x4F: "Stalker", 0x50: "Swap Mine",
          0x42: "Longshot", 0x43: "Phantom", 0x46: "Drone", 0x47: "Gemini", 0x48: "Charge Dart Rifle",
          0x49: "Warden", 0x4A: "PSG", 0x4B: "Arclight MKII", 0x4C: "Scorpion", 0x4E: "Pulsar DD-4E", 0x4D: "Hydra",
          0x39: "Toxious N5", 0x3A: "Argos R1", 0x3B: "CI Rogue", 0x3E: "Hunter"}
# The longest each effect may last without a break, in seconds, with a margin on the default settings.
LONGEST = {"stun": 8, "coil": 30, "bond": 45, "salvo": 15, "spirit": 15, "ghost": 90, "my slow": 65, "my haste": 15,
           "my wall": 20, "my static": 10, "mark": 45, "beam": 20, "hover": 18, "faulty": 120}

NOT_A_NUMBER = 999999999

Finding = collections.namedtuple("Finding", "check match t who text")


class Copy:
    def __init__(self, path):
        self.path, self.rows, self.name = path, [], path.stem
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            line = re.sub(r"(?<=[\[,:])-?(?:nan|inf)(?:\(ind\))?(?=[,\]}])", str(NOT_A_NUMBER), line)  # (JSON has no nan)
            try:
                self.rows.append(json.loads(line))
            except ValueError:
                pass  # the last line of a copy that was closed
        # Which match each row belongs to; 0 = between matches.
        self.starts, self.ends = {}, {}
        match = 0
        for r in self.rows:
            if r["e"] == "mark" and r["what"] == "start":
                match = r["match"]
                self.starts[match] = r
            if r["e"] == "mark" and r["what"] == "end":
                self.ends[match] = r["t"]
                match = 0
            r["match"] = match
        self.snaps = [r for r in self.rows if r["e"] == "snap"]
        if self.snaps:
            self.name = self.snaps[-1]["me"]["n"] or self.name

    def of(self, match):
        return [s for s in self.snaps if s["match"] == match]


def spells(snaps, test):
    """(first t, last t) of each unbroken run of snapshots for which `test` holds."""
    first = last = None
    for s in snaps:
        if test(s):
            first = s["t"] if first is None else first
            last = s["t"]
        elif first is not None:
            yield first, last
            first = None
    if first is not None:
        yield first, last


def alive(copies):
    for c in copies:
        for m in c.starts:
            snaps = c.of(m)
            for a, b in zip(snaps, snaps[1:]):
                if b["t"] - a["t"] > 5000:
                    yield Finding("frozen", m, a["t"], c.name, f"nothing for {(b['t'] - a['t']) / 1000:.1f} s while playing")
        last_match = max(c.starts, default=0)
        if not any(r["e"] == "mark" and r["what"] == "done" for r in c.rows):
            yield Finding("did not finish", last_match, c.rows[-1]["t"] if c.rows else 0, c.name,
                          "the recording stops before the end of the chain")


def leftovers(copies):
    for c in copies:
        for m in c.starts:
            for s in c.of(m)[:1]:
                # A gun's own things need time to be made: whatever is there at once is from before.
                old = {k: v for k, v in s["w"].items()}
                if old:
                    yield Finding("left over", m, s["t"], c.name, f"already there when the match begins: {old}")


def movement(copies):
    for c in copies:
        for r in c.rows:
            if r["e"] == "auto" and r["what"].startswith("stuck"):
                yield Finding("stuck", r["match"], r["t"], c.name, r["what"])
        for m in c.starts:
            snaps = c.of(m)
            for name in {n for s in snaps for n in s["who"]}:
                mine = [(s["t"], s["who"][name]) for s in snaps if name in s["who"]]
                # Dead for too long (only its own copy decides that; a simulant: every copy).
                if name == c.name or name.startswith("#"):
                    for a, b in spells([s for s in snaps if name in s["who"]], lambda s: s["who"][name][4]):
                        if b - a > 20000:
                            yield Finding("stays dead", m, a, c.name, f"{name} for {(b - a) / 1000:.0f} s")
                # A height that no arena has. (A simulant that isn't in the match yet is at 0, 0, very low.)
                for a, b in spells([s for s in snaps if name in s["who"]],
                                   lambda s: abs(s["who"][name][1]) > 20000 and (s["who"][name][0] or s["who"][name][2])):
                    first = next(s for s in snaps if s["t"] == a)
                    yield Finding("height runs away", m, a, c.name, f"{name} for {(b - a) / 1000:.1f} s, from {first['who'][name][:3]}")
                # Out of the level: far below everybody else.
                floor = min((s["who"][n][1] for s in snaps for n in s["who"] if n != name), default=None)
                if floor is not None:
                    # (A few seconds only: a deadly drop, which some arenas have.)
                    for a, b in spells([s for s in snaps if name in s["who"]],
                                       lambda s: s["who"][name][1] < floor - 1500 and not s["who"][name][4]):
                        if b - a > 8000:
                            yield Finding("fell out", m, a, c.name, f"{name} is under {floor - 1500:.0f} for {(b - a) / 1000:.0f} s")
                # A simulant that stands still for long, seen on the host only.
                if name.startswith("#") and c is copies[0]:
                    start = 0
                    for i, (t, w) in enumerate(mine):
                        a = mine[start][1]
                        if abs(w[0] - a[0]) + abs(w[2] - a[2]) > 60 or w[4]:
                            start = i
                        elif t - mine[start][0] > 20000:
                            yield Finding("simulant stands still", m, mine[start][0], c.name,
                                          f"{name} at {w[0]:.0f} {w[1]:.0f} {w[2]:.0f} with weapon 0x{w[3]:X}")
                            break


def effects(copies):
    for c in copies:
        for m in c.starts:
            snaps = c.of(m)
            for key in {k for s in snaps for k in s["w"]}:
                kind = key if key.startswith("my ") else key.split(" ")[0]
                for a, b in spells(snaps, lambda s: key in s["w"]):
                    if kind in LONGEST and b - a > LONGEST[kind] * 1000:
                        yield Finding("lasts too long", m, a, c.name, f"{key}: {(b - a) / 1000:.0f} s")
            for s in snaps:
                if s["me"]["clip"] < 0:
                    yield Finding("ammo", m, s["t"], c.name, f"{s['me']['clip']} rounds in the clip")
                    break


def agree(copies):
    """The same moment on two copies: positions, weapons, and what lies in the world."""
    for m in sorted({m for c in copies for m in c.starts}):
        for i, a in enumerate(copies):
            for b in copies[i + 1:]:
                pairs, j, theirs = [], 0, b.of(m)
                for s in a.of(m):
                    while j + 1 < len(theirs) and abs(theirs[j + 1]["t"] - s["t"]) <= abs(theirs[j]["t"] - s["t"]):
                        j += 1
                    if theirs and abs(theirs[j]["t"] - s["t"]) < 200:
                        pairs.append((s, theirs[j]))
                shots = [dict(t=s["t"], a=s, b=o) for s, o in pairs]
                both = f"{a.name} / {b.name}"
                names = {n for s, o in pairs for n in list(s["who"]) + list(o["who"])}
                for n in sorted(names):
                    here = lambda p: n in p["a"]["who"] and n in p["b"]["who"]
                    def apart(p):
                        if not here(p) or p["a"]["who"][n][4] or p["b"]["who"][n][4]:
                            return False
                        u, v = p["a"]["who"][n], p["b"]["who"][n]
                        return ((u[0] - v[0]) ** 2 + (u[1] - v[1]) ** 2 + (u[2] - v[2]) ** 2) ** 0.5 > 500
                    tests = (("in two places", apart, 2000),
                             ("missing", lambda p: not here(p), 4000),
                             ("weapon differs", lambda p: here(p) and not p["a"]["who"][n][4] and not p["b"]["who"][n][4]
                              and p["a"]["who"][n][3] != p["b"]["who"][n][3], 2500),
                             ("dead on one only", lambda p: here(p) and p["a"]["who"][n][4] != p["b"]["who"][n][4], 4000))
                    for check, test, least in tests:
                        for t0, t1 in spells(shots, test):
                            if t1 - t0 >= least:
                                p = next(p for p in shots if p["t"] == t0)
                                yield Finding(check, m, t0, both, f"{n} for {(t1 - t0) / 1000:.1f} s: "
                                              f"{p['a']['who'].get(n)} against {p['b']['who'].get(n)}")
                for key in sorted({k for s, o in pairs for k in list(s["w"]) + list(o["w"]) if not k.startswith("my ")}):
                    for t0, t1 in spells(shots, lambda p: p["a"]["w"].get(key, 0) != p["b"]["w"].get(key, 0)):
                        if t1 - t0 >= 2500:
                            p = next(p for p in shots if p["t"] == t0)
                            yield Finding("count differs", m, t0, both, f"{key} for {(t1 - t0) / 1000:.1f} s: "
                                          f"{p['a']['w'].get(key, 0)} against {p['b']['w'].get(key, 0)}")


# The Argos R1's spiders (src/pd_argos.h), as each snapshot lists them:
# [owner/number, function, state, x, y, z, whom it attacks, how many look at it, how far it is off its floor or wall].
FLIES, SLEEPS, NOTICES, ATTACKS, CROUCHES, LEAPS = range(6)
STATES = ("flies", "sleeps", "notices", "attacks", "crouches", "leaps")
LONGEST_STATE = {FLIES: 6, NOTICES: 2, CROUCHES: 2.5, LEAPS: 2.5}  # seconds, with a margin for a lost message


def spiders(copies):
    for c in copies:
        for m in c.starts:
            snaps = [dict(t=s["t"], sp={x[0]: x for x in s.get("spiders", [])}, who=s["who"]) for s in c.of(m)]
            for name in sorted({n for s in snaps for n in s["sp"]}):
                here = [i for i, s in enumerate(snaps) if name in s["sp"]]
                part = snaps[here[0]:here[-1] + 2]  # only while it was there: there can be thousands of spiders
                mine = lambda test: [(a, b) for a, b in spells(part, lambda s: name in s["sp"] and test(s["sp"][name], s))]
                owner = name.rsplit("/", 1)[0]
                for state, longest in LONGEST_STATE.items():
                    for a, b in mine(lambda x, s: x[2] == state):
                        if b - a > longest * 1000:
                            yield Finding("spider stuck in a state", m, a, c.name, f"{name} {STATES[state]} for {(b - a) / 1000:.1f} s")
                for a, b in mine(lambda x, s: x[2] in (NOTICES, ATTACKS, CROUCHES, LEAPS) and s["who"].get(x[6], [0] * 5)[4] == 1):
                    if b - a > 2500:
                        yield Finding("spider after a dead one", m, a, c.name, f"{name} for {(b - a) / 1000:.1f} s")
                for a, b in mine(lambda x, s: owner not in s["who"]):
                    if b - a > 2000:
                        yield Finding("spider without owner", m, a, c.name, f"{name} for {(b - a) / 1000:.1f} s")
                # (Asleep it may rest on a crate or a ledge, which isn't the level's floor; running it falls to the floor.)
                for a, b in mine(lambda x, s: x[1] == 1 and x[2] == ATTACKS and (x[8] > 60 or x[8] < -20)):
                    if b - a > 1500:
                        x = next(s["sp"][name] for s in snaps if s["t"] == a)
                        yield Finding("hunter off the floor", m, a, c.name, f"{name} for {(b - a) / 1000:.1f} s: {x}")
                for a, b in mine(lambda x, s: x[1] == 0 and x[2] != FLIES and x[8] == 1):
                    if b - a > 1500:
                        x = next(s["sp"][name] for s in snaps if s["t"] == a)
                        yield Finding("watcher on nothing", m, a, c.name, f"{name} for {(b - a) / 1000:.1f} s: {x}")
        # The same spider on two copies.
        for o in copies[copies.index(c) + 1:]:
            for m in sorted(set(c.starts) & set(o.starts)):
                pairs, j, theirs = [], 0, o.of(m)
                for s in c.of(m):
                    while j + 1 < len(theirs) and abs(theirs[j + 1]["t"] - s["t"]) <= abs(theirs[j]["t"] - s["t"]):
                        j += 1
                    if theirs and abs(theirs[j]["t"] - s["t"]) < 200:
                        pairs.append(dict(t=s["t"], a={x[0]: x for x in s.get("spiders", [])}, b={x[0]: x for x in theirs[j].get("spiders", [])}))
                both = f"{c.name} / {o.name}"
                when = collections.defaultdict(list)
                for i, p in enumerate(pairs):
                    for n in set(p["a"]) | set(p["b"]):
                        when[n].append(i)
                for name, at in sorted(when.items()):
                    part = pairs[at[0]:at[-1] + 2]
                    here = lambda p: name in p["a"] and name in p["b"]
                    far = lambda p: sum((u - v) ** 2 for u, v in zip(p["a"][name][3:6], p["b"][name][3:6])) ** 0.5
                    tests = (("spider on one copy only", lambda p: (name in p["a"]) != (name in p["b"]), 2000),
                             ("spider in two places", lambda p: here(p) and far(p) > 150, 1500),
                             ("spider's state differs", lambda p: here(p) and p["a"][name][2] != p["b"][name][2], 2000))
                    for check, test, least in tests:
                        for t0, t1 in spells(part, test):
                            if t1 - t0 >= least:
                                p = next(p for p in part if p["t"] == t0)
                                yield Finding(check, m, t0, both, f"{name} for {(t1 - t0) / 1000:.1f} s: {p['a'].get(name)} against {p['b'].get(name)}")


def hunts(copies):
    """What came of the spiders, as the host saw it: [(line, players, simulants)]."""
    host = copies[0]
    rows = collections.Counter()
    kind = lambda who: "bot" if who.startswith("#") else "player"
    for c in copies:
        for r in c.rows:
            if r["e"] == "dealt" and r["w"] == 0x3A:
                rows["damage by laser and poison", kind(r["on"])] += r["dmg"]
            if r["e"] == "argos" and r["what"] in ("poisons", "stopped by a barrier"):
                rows[r["what"], kind(r["who"])] += 1
            if c is host and r["e"] == "argos":
                name = ("Watcher " if r["f"] == 0 else "Hunter ") + r["what"]
                if r["what"] in ("fired", "breaks", "folds", "stuck"):
                    rows[name, "by " + kind(r["s"])] += 1
                elif r["what"] in ("wakes", "stops", "crouches", "burst"):
                    rows[name, kind(r["who"])] += 1
    return rows


# The Hunter's beetles (src/pd_beetle.h), as each snapshot lists them: [owner/number, state, x, y, z, hits]; and "hunter", what
# the copy's own player has: [beetles, owns the gun, looks through one, calls it back, 60ths of a second until the next view].
FLOWN, RETURNS, WATCHES = range(3)
HUNTER, MOST_BEETLES = 0x3E, 6


def beetles(copies):
    for c in copies:
        for m in c.starts:
            snaps = [dict(t=s["t"], be={x[0]: x for x in s.get("beetles", [])}, my=s.get("hunter", [0] * 5), who=s["who"],
                          clip=s["me"]["clip"]) for s in c.of(m)]
            def mine(s):
                return next((x for n, x in s["be"].items() if n.rsplit("/", 1)[0] == c.name), None)
            up = lambda s: s["who"].get(c.name, [0] * 5)[4] == 0
            holds = lambda s: up(s) and c.name in s["who"] and s["who"][c.name][3] == HUNTER
            for check, test, least in (
                    ("view without a beetle", lambda s: s["my"][2] and (mine(s) is None or mine(s)[1] != WATCHES), 500),
                    ("beetle watched, but no view", lambda s: not s["my"][2] and mine(s) is not None and mine(s)[1] == WATCHES, 500),
                    ("view of a dead player", lambda s: s["my"][2] and not up(s), 1000),
                    ("holds the gun with no beetles", lambda s: holds(s) and s["my"][0] == 0, 2000),
                    ("too many beetles", lambda s: s["my"][0] > MOST_BEETLES, 0),
                    ("dead, but has beetles", lambda s: not up(s) and s["my"][0] > 0, 1500),
                    ("called back, but doesn't arrive", lambda s: s["my"][3] and mine(s) is not None, 10000)):
                for a, b in spells(snaps, test):
                    if b - a >= least:
                        s = next(s for s in snaps if s["t"] == a)
                        yield Finding(check, m, a, c.name, f"for {(b - a) / 1000:.1f} s: {s['my']}, {mine(s)}")
            # After a view the body must walk again: 12 s on one spot, alive and without another view, is too long.
            for a, b in spells(snaps, lambda s: s["my"][2]):
                then = [s for s in snaps if b < s["t"] <= b + 12000]
                spots = [s["who"][c.name] for s in then if up(s) and not s["my"][2] and c.name in s["who"]]
                if len(spots) == len(then) >= 44 and max(abs(p[0] - spots[0][0]) + abs(p[2] - spots[0][2]) for p in spots) < 20:
                    yield Finding("can't walk after a view", m, b, c.name, f"at {spots[0][:3]}")
            for name in sorted({n for s in snaps for n in s["be"]}):
                here = [i for i, s in enumerate(snaps) if name in s["be"]]
                part, owner = snaps[here[0]:here[-1] + 2], name.rsplit("/", 1)[0]
                floor = min((w[1] for s in part for w in s["who"].values()), default=0)
                for check, test, least in (
                        ("beetle without owner", lambda s: owner not in s["who"], 2000),
                        ("beetle of a dead one", lambda s: s["who"].get(owner, [0] * 5)[4] == 1, 2000),
                        ("beetle long on its way home", lambda s: s["be"][name][1] == RETURNS, 9000),
                        ("beetle out of the level", lambda s: s["be"][name][3] < floor - 1000, 1000)):
                    for a, b in spells(part, lambda s: name in s["be"] and test(s)):
                        if b - a >= least:
                            x = next(s["be"][name] for s in part if s["t"] == a)
                            yield Finding(check, m, a, c.name, f"{name} for {(b - a) / 1000:.1f} s: {x}")
        for r in c.rows:
            if r["e"] == "beetle" and r["what"] == "through a wall":
                how = ("flown", "comes home by itself", "watched")[r["state"]] + (", called back" if r["back"] else "")
                yield Finding(f"beetle through a wall ({how})", r["match"], r["t"], c.name, f"{r['b']} at {r['at']}")
        # The same beetle on two copies.
        for o in copies[copies.index(c) + 1:]:
            for m in sorted(set(c.starts) & set(o.starts)):
                pairs, j, theirs = [], 0, o.of(m)
                for s in c.of(m):
                    while j + 1 < len(theirs) and abs(theirs[j + 1]["t"] - s["t"]) <= abs(theirs[j]["t"] - s["t"]):
                        j += 1
                    if theirs and abs(theirs[j]["t"] - s["t"]) < 200:
                        pairs.append(dict(t=s["t"], a={x[0]: x for x in s.get("beetles", [])}, b={x[0]: x for x in theirs[j].get("beetles", [])}))
                when = collections.defaultdict(list)
                for i, p in enumerate(pairs):
                    for n in set(p["a"]) | set(p["b"]):
                        when[n].append(i)
                for name, at in sorted(when.items()):
                    part = pairs[at[0]:at[-1] + 2]
                    here = lambda p: name in p["a"] and name in p["b"]
                    far = lambda p: sum((u - v) ** 2 for u, v in zip(p["a"][name][2:5], p["b"][name][2:5])) ** 0.5
                    for check, test, least in (("beetle on one copy only", lambda p: (name in p["a"]) != (name in p["b"]), 1500),
                                               ("beetle in two places", lambda p: here(p) and far(p) > 300, 1000),
                                               ("beetle's state differs", lambda p: here(p) and p["a"][name][1] != p["b"][name][1], 1500),
                                               ("beetle's hits differ", lambda p: here(p) and p["a"][name][5] != p["b"][name][5], 2000)):
                        for t0, t1 in spells(part, test):
                            if t1 - t0 >= least:
                                p = next(p for p in part if p["t"] == t0)
                                yield Finding(check, m, t0, f"{c.name} / {o.name}", f"{name} for {(t1 - t0) / 1000:.1f} s: {p['a'].get(name)} against {p['b'].get(name)}")


def flights(copies):
    """What the beetles did, as each beetle's own PC told it: {(what, owner's kind): n}; and the messages each copy got."""
    rows, got = collections.Counter(), []
    kind = lambda who: "bot" if who.startswith("#") else "player"
    for i, c in enumerate(copies):
        seen = collections.Counter()
        for r in c.rows:
            if r["e"] == "dealt" and r["w"] == HUNTER:
                rows["damage to " + ("simulants" if r["on"].startswith("#") else "players"), kind(r["by"])] += r["dmg"]
            if r["e"] != "beetle" or r["what"] == "through a wall":
                continue
            seen[r["what"]] += 1
            if r["what"] == "came twice":  # (thrown away: only with lag and lost messages are there any)
                continue
            if not r["known"] and r["what"] not in ("leaves",):
                seen["of a beetle unknown here"] += 1
            if i == 0:
                what = r["what"] + (" (misses)" if r.get("miss") else "") + (" at somebody" if r["what"] == "lasers" and r["who"] else "")
                rows[what, kind(r["b"])] += 1
        views = sum(1 for m in c.starts for _ in spells(c.of(m), lambda s: s.get("hunter", [0] * 5)[2]))
        rows["views through it", "player"] += views
        got.append(seen)
    return rows, got


def performance(copies):
    for c in copies:
        for m in c.starts:
            slow = [s for s in c.of(m)[8:] if s["slowest"] > 250]
            if slow:
                worst = max(slow, key=lambda s: s["slowest"])
                yield Finding("slow frame", m, worst["t"], c.name,
                              f"{len(slow)} over 250 ms, the worst {worst['slowest']} ms; in the world: {worst['w']}")


def logs(folder, copies):
    names = r"\[crash\]|\[test\] FAILED|\bassert|\[error\]"
    for path in sorted(folder.glob("perfect_dark_*.log")):
        seen = collections.Counter()
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            if re.search(names, line):
                text = re.sub(r"^\[[^]]*\] ", "", line)[:220]
                seen[re.sub(r"\d+", "#", text)] += 1
                if seen[re.sub(r"\d+", "#", text)] == 1:
                    yield Finding("log", 0, 0, path.name, text)


def walking(folder):
    """How the autopilots found their way, per arena: {stage: [walked, other ways, no way, stuck]}. From
    the logs' "[auto] status" lines, which count on from match to match."""
    table = {}
    for path in folder.glob("perfect_dark_*.log"):
        before = [0, 0, 0, 0]
        for line in path.read_text(encoding="utf-8", errors="replace").splitlines():
            m = re.search(r"\[auto\] status .*stage (\d+),.*no way (\d+), other way (\d+), stuck (\d+), walked (\d+)", line)
            if m:
                stage, noway, other, stuck, walked = map(int, m.groups())
                now = [walked, other, noway, stuck]
                row = table.setdefault(stage, [0, 0, 0, 0])
                for i in range(4):
                    row[i] += now[i] - before[i]
                before = now
    return table


def appeared(copies):
    """How often each effect or thing began, as each copy saw it: {kind: [n, n, n]}. The numbers of a
    thing everybody sees should be about the same; "my ..." is only known to its own player's copy."""
    table = collections.defaultdict(lambda: [0] * len(copies))
    for i, c in enumerate(copies):
        for m in c.starts:
            snaps = c.of(m)
            for key in {k for s in snaps for k in s["w"]}:
                kind = key if key.startswith("my ") else key.split(" ")[0]
                table[kind][i] += sum(1 for _ in spells(snaps, lambda s: key in s["w"]))
    return table


def coverage(copies):
    """Pairs of custom weapons that were both held within 2000 units of each other by two fighters."""
    met = collections.Counter()
    for c in copies:
        for s in c.snaps:
            if not s["match"]:
                continue
            who = [w for w in s["who"].values() if w[3] in CUSTOM and not w[4]]
            for i, u in enumerate(who):
                for v in who[i + 1:]:
                    if (u[0] - v[0]) ** 2 + (u[2] - v[2]) ** 2 < 2000 ** 2 and u[3] != v[3]:
                        met[tuple(sorted((u[3], v[3])))] += 1
    return {p for p, n in met.items() if n >= 8}  # 2 s together


def weapons(copies):
    """Per custom weapon: the moves made with it, hits and kills while it was in hand, and what it put
    in the world. Hits and kills are told by the victim's copy (hits on simulants by the host's; their
    deaths aren't counted); the weapon is the one the attacker held
    then, so a mine or an orb that goes off later may be counted for the next weapon."""
    table = {w: dict(moves=collections.Counter(), hits=0, kills=0, clips=set(), held=0) for w in CUSTOM}
    held = {}  # name -> [(t, weapon)], from its own copy; simulants from the first copy
    for i, c in enumerate(copies):
        for s in c.snaps:
            if not s["match"]:
                continue
            for n, w in s["who"].items():
                if n == c.name or (n.startswith("#") and i == 0):
                    held.setdefault(n, []).append((s["t"], w[3]))
            w = s["who"].get(c.name)
            if w and w[3] in table:
                table[w[3]]["clips"].add(s["me"]["clip"])
                table[w[3]]["held"] += 0.25
        for r in c.rows:
            if r["e"] == "auto" and r["what"].startswith("move "):
                _, w, move = r["what"].split(" ", 2)
                if int(w) in table:
                    table[int(w)]["moves"][move] += 1
    def weapon_of(name, t):
        line = held.get(name, [])
        i = bisect.bisect(line, (t, 1 << 30)) - 1
        return line[i][1] if i >= 0 else None
    for c in copies:
        for r in c.rows:
            who = r.get("from") if r["e"] == "hit" else r.get("by") if r["e"] == "killed" else None
            w = weapon_of(who, r["t"]) if who else None
            if w in table and who != r.get("on", c.name):
                table[w]["hits" if r["e"] == "hit" else "kills"] += 1
    return table


def idle_guns(table):
    for w, row in table.items():
        n = sum(row["moves"].values())
        if n >= 12 and len(row["clips"]) == 1:
            yield Finding("nothing fired", 0, 0, CUSTOM[w], f"{n} moves, and the clip stayed at {row['clips']}")


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("folder", type=pathlib.Path)
    ap.add_argument("-o", "--out", type=pathlib.Path)
    args = ap.parse_args()
    copies = [Copy(p) for p in sorted(args.folder.glob("freeplay-*.jsonl"))]
    copies.sort(key=lambda c: (c.name != "Zqhost", c.name))
    if not copies:
        sys.exit("no recordings in " + str(args.folder))
    found = [f for check in (alive, leftovers, movement, effects, agree, spiders, beetles, performance) for f in check(copies)]
    found += list(logs(args.folder, copies))

    table = weapons(copies)
    found += list(idle_guns(table))

    import datetime
    clock = lambda t: datetime.datetime.fromtimestamp(t / 1000).strftime("%H:%M:%S") if t else "-"
    lines = ["# Free play report", ""]
    for c in copies:
        deaths = sum(r["e"] == "died" for r in c.rows)
        killers = collections.Counter(r["by"] for r in c.rows if r["e"] == "killed")
        mb = [s["mb"] for s in c.snaps if "mb" in s]
        fps = [s["fps"] for s in c.snaps if s["match"]]
        up = [s for s in c.snaps if s["match"] and s["who"].get(c.name, [0] * 5)[4] == 0]
        seen = 100 * sum(s["me"].get("see", 0) for s in up) // max(1, len(up))
        lines.append(f"- **{c.name}**: {len(c.starts)} matches, an enemy in sight {seen}% of its life, {deaths} deaths (by {dict(killers)}), "
                     f"{sum(r['e'] == 'hurt' for r in c.rows)} times hurt, "
                     f"triggers {c.snaps[-1]['me']['trig'] if c.snaps else 0}, "
                     f"median {sorted(fps)[len(fps) // 2] if fps else 0} frames a second, "
                     f"slowest 5% under {sorted(fps)[len(fps) // 20] if fps else 0}, "
                     f"fullest drawing buffers {max((max(s['draw']) for s in c.snaps if 'draw' in s), default=0)} KB, "
                     f"fewest free props {min((s['props'] for s in c.snaps if s['match'] and 'props' in s), default='?')}, "
                     f"memory {mb[0] if mb else '?'} -> {mb[-1] if mb else '?'} MB")
    if any(row["held"] for row in table.values()):
        lines += ["", "| Weapon | Held (s) | Moves | Hits | Kills |", "|---|---|---|---|---|"]
        for w, row in table.items():
            if row["held"]:
                lines.append(f"| {CUSTOM[w]} | {row['held']:.0f} | "
                             f"{', '.join(f'{m} {n}' for m, n in row['moves'].most_common()) or '-'} | {row['hits']} | {row['kills']} |")
    things = appeared(copies)
    if things:
        lines += ["", f"| Effect or thing | Times it began ({', '.join(c.name for c in copies)}) |", "|---|---|"]
        lines += [f"| {kind} | {' / '.join(map(str, n))} |" for kind, n in sorted(things.items())]
    rows = hunts(copies)
    if rows:
        lines += ["", "| Argos R1 | of players' / at players | of simulants' / at simulants |", "|---|---|---|"]
        for what in sorted({w for w, _ in rows}):
            lines.append(f"| {what} | {rows[what, 'player'] + rows[what, 'by player']:.0f} | {rows[what, 'bot'] + rows[what, 'by bot']:.0f} |")
        most = [max((len(s.get("spiders", [])) for s in c.snaps), default=0) for c in copies]
        lasers = [max((s.get("lasers", 0) for s in c.snaps), default=0) for c in copies]
        lines += ["", f"Most spiders at once: {most}; most lasers in the air (256 is the limit): {lasers}"]
    rows, got = flights(copies)
    if any(rows.values()):
        lines += ["", "| Hunter | players | simulants |", "|---|---|---|"]
        lines += [f"| {what} | {rows[what, 'player']:.0f} | {rows[what, 'bot']:.0f} |" for what in sorted({w for w, _ in rows})]
        most = [max((len(s.get("beetles", [])) for s in c.snaps), default=0) for c in copies]
        usual = [sorted(len(s.get("beetles", [])) for s in c.snaps if s["match"]) for c in copies]
        lines += ["", f"Beetles at once: most {most}, median {[u[len(u) // 2] if u else 0 for u in usual]}",
                  "", f"| Messages got ({', '.join(c.name for c in copies)}) | |", "|---|---|"]
        lines += [f"| {what} | {' / '.join(str(g[what]) for g in got)} |" for what in sorted({w for g in got for w in g})]
    walks = walking(args.folder)
    if walks:
        lines += ["", "| Arena (stage) | Walked | Took another way | Found no way | Stuck |", "|---|---|---|---|---|"]
        lines += [f"| 0x{stage:X} | {w[0]} | {w[1]} | {w[2]} | {w[3]} |" for stage, w in walks.items()]
    pairs = coverage(copies)
    lines += ["", f"Arenas: {', '.join(sorted({s['more'] for c in copies for s in c.starts.values()}))}",
              f"Custom weapon pairs that met: {len(pairs)} of {len(CUSTOM) * (len(CUSTOM) - 1) // 2}", "", f"## {len(found)} findings", ""]
    by = collections.defaultdict(list)
    for f in found:
        by[f.check].append(f)
    for check, items in sorted(by.items(), key=lambda kv: len(kv[1])):
        lines += [f"### {check} ({len(items)})", "", "| Match | Time | Copy | What |", "|---|---|---|---|"]
        lines += [f"| {f.match} | {clock(f.t)} | {f.who} | {f.text} |" for f in items[:25]]
        if len(items) > 25:
            lines.append(f"| | | | ... and {len(items) - 25} more |")
        lines.append("")
    text = "\n".join(lines)
    (args.out or args.folder / "report.md").write_text(text, encoding="utf-8")
    print(text)


if __name__ == "__main__":
    main()
