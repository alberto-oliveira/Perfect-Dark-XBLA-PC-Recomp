"""Writes the copies' scripts for a chain of matches (docs/plans/free-play.md).

    python tools/freeplay/make_session.py session.json

session.json: {"copies": 3, "matches": [{"stage": "0x43", "seconds": 40}, ...]}. For each match:
    stage     the arena's stage number, as text
    seconds   how long the autopilots play
    sims      (optional) the simulants' difficulties, 0-5: [2, 2, 4] is three of them
    end       (optional) host: the host leaves after `seconds`; time: 1 minute's limit; score: 3 kills (or 2 minutes);
              rejoin: as host, and client 2 leaves halfway and joins again
    fill      (optional) a weapon table index: all 16 pickup slots are this weapon
    loadouts, slots, skill, mischief, seed   (optional) as run.py plans them
    setup     (optional) more lines for every copy, once in the match, before `auto on`
The result is the scenario `_session` in tools/test-scripts (not in git), for Run-TestCopies.ps1.

After a match every copy lands back in the same lobby, still connected, so the copies go through the
whole chain without a restart.
"""
import json
import pathlib
import sys

ROOT = pathlib.Path(__file__).resolve().parents[1] / "test-scripts" / "_session"
LOBBY, GAME_OVER_BUTTON = "825FA134", "b"

ARENA = """pick 825FA258             # Game Settings
waitmenu 825F9FA4
pick 58B9                 # Advanced Setup
waitmenu 825FAF74
pick 5014                 # Arena
waitmenu 825DDF80
choosestage 825DDF58 {stage}
waitmenu 825FAF74
{sims}{limits}pick 58BD                 # Finished Setup
waitmenu 825FA134
"""


# Simulants stay from match to match, so each match first empties the 8 places. Difficulty: 0 Meat,
# 1 Easy, 2 Normal, 3 Hard, 4 Perfect, 5 Dark.
SIMS_OPEN = """pick 5019                 # Simulants
waitmenu 825DE27C
"""
SIM_ADD = """pick 5054                 # Add Simulant
waitmenu 5065
choose 825DE11C {}
waitmenu 825DE27C
"""
SIMS_CLOSE = """btn b
waitmenu 825FAF74
"""


def simulants(levels):
    clear = "".join(f"roster remove {slot}\n" for slot in range(7, -1, -1))
    # (The roster commands work while the Simulants dialog is open: it is opened even for none.)
    return SIMS_OPEN + clear + "wait 300\n" + "".join(SIM_ADD.format(level) for level in levels) + SIMS_CLOSE


# The limits of the match, in g_MpSetup (0x82641898): +0x12 minutes - 1 (60 and more: none), +0x13
# kills - 1 (100: none). Written while the Game Setup menu is open; leaving it sends them to the others.
def limits(m):
    end = m.get("end", "host")
    # (A score match also gets 2 minutes: nobody may ever make 3 kills.)
    return (f"pokeb 826418AA {0 if end == 'time' else 1 if end == 'score' else 0x3C:02X}\n"
            f"pokeb 826418AB {2 if end == 'score' else 0x64:02X}\n")


LEAVE = ["leavematch 60                # Pause Menu > Exit Game > Yes"]
# From the lobby of one's own into the host's, as lobby-client.txt does.
JOIN = ["choose 825FA244 0", "waitmenu 8CD1", "pickrow 0", "waitmenu 8CC0", "wait 2000", "pickrow 0",
        "waitnet joined 60", f"waitmenu {LOBBY}"]


def setup(m, copy):
    """What copy number `copy` sets up in the match: its weapons and how it plays."""
    lines = list(m.get("setup", []))
    if "loadouts" in m:
        lines.append("auto loadout " + " ".join(f"0x{w:02X}" for w in m["loadouts"][copy]))
    for key in ("skill", "mischief"):
        if key in m:
            lines.append(f"auto {key} {m[key]}")
    return lines


def scripts(matches, copies):
    host, *clients = [["# Written by tools/freeplay/make_session.py", "auto record"] for _ in range(copies)]
    for k, m in enumerate(matches, 1):
        name = f"m{k}"
        def play(copy):
            return [f"auto mark start {k} {m['stage']}", *setup(m, copy), f"auto seed {m.get('seed', k)}{copy}", "auto on"]
        by_itself = m.get("end", "host") in ("time", "score")  # a limit ends it: every copy sees Game Over
        slots = [f"cvar pd_mp_weapons {','.join(map(str, m['slots']))}"] if "slots" in m else []
        if "fill" in m:  # the game's own 6 slots too (bytes at g_MpSetup+0x18)
            slots = [f"pokeb {0x826418B0 + i:X} {m['fill']:02X}" for i in range(6)]
            slots += [f"cvar pd_mp_weapons {','.join([str(m['fill'])] * 10)}"]
        host += [f"# ---- Match {k} ----", f"log session: match {k} stage {m['stage']} lobby", "wait 1000",
                 ARENA.format(stage=m["stage"], sims=simulants(m.get("sims", [])), limits=limits(m)).rstrip(),
                 *slots, "waitplayers {players} 60", f"waitsignal {name}-ready {{clients}} 90", "wait 500",
                 "pick 825FA2F8             # Start", "waitmenu none 60", "wait 2000",
                 f"log session: match {k} stage {m['stage']} playing", *play(0),
                 *(["waitmenu 825DC644 150"] if by_itself else [f"wait {m['seconds'] * 1000}"]), "auto status", "auto off", f"auto mark end {k}", "wait 200",
                 *([] if by_itself else LEAVE), f"signal {name}-over",
                 f"log session: match {k} ending", "wait 1000",
                 f"pressuntil {GAME_OVER_BUTTON} {LOBBY} 25"]
        for copy, client in enumerate(clients, 1):
            if m.get("end") == "rejoin" and copy == 2:
                # Leaves in the middle, and joins again once the host is back in the lobby.
                client += [f"# ---- Match {k} ----", f"log session: match {k} stage {m['stage']} lobby", "wait 1000",
                           "pick 825FA2F8", f"signal {name}-ready-{{copy}}", "waitmenu none 120", "wait 2000",
                           f"log session: match {k} stage {m['stage']} playing", *play(copy),
                           f"wait {m['seconds'] * 500}", "auto status", "auto off", f"auto mark end {k}", *LEAVE,
                           f"log session: match {k} left", "wait 1000",
                           f"pressuntil {GAME_OVER_BUTTON} {LOBBY} 25", f"waitsignal {name}-over 1 {max(m['seconds'], 90) + 90}",
                           "wait 12000", *JOIN, f"log session: match {k} joined again"]
                continue
            client += [f"# ---- Match {k} ----", f"log session: match {k} stage {m['stage']} lobby", "wait 1000",
                   "pick 825FA2F8             # Ready", f"signal {name}-ready-{{copy}}", "waitmenu none 120",
                   "wait 2000", f"log session: match {k} stage {m['stage']} playing", *play(copy),
                   f"waitsignal {name}-over 1 {max(m['seconds'], 90) + 90}", "auto status", "auto off", f"auto mark end {k}",
                   f"log session: match {k} ending", "wait 1000",
                   f"pressuntil {GAME_OVER_BUTTON} {LOBBY} 25"]
    for lines in (host, *clients):
        lines += ["wait 1000", "auto mark done 0", "wait 300", "log session: END", ""]
    return ["\n".join(lines) for lines in (host, *clients)]


def main():
    session = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
    texts = scripts(session["matches"], session.get("copies", 3))
    ROOT.mkdir(parents=True, exist_ok=True)
    for name, text in zip(("host", "client1", "client2", "client3"), texts):
        (ROOT / f"{name}.txt").write_text(text, encoding="ascii")
    print(f"{len(session['matches'])} matches -> {ROOT}")


if __name__ == "__main__":
    main()
