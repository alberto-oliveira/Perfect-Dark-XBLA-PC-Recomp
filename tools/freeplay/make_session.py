"""Writes the copies' scripts for a chain of matches (docs/plans/free-play.md).

    python tools/freeplay/make_session.py session.json

session.json: {"matches": [{"stage": "0x43", "seconds": 40}, ...]}. For each match:
    stage     the arena's stage number, as text
    seconds   how long the autopilots play
    sims      (optional) the simulants' difficulties, 0-5: [2, 2, 4] is three of them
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
{sims}pick 58BD                 # Finished Setup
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
    if not levels:
        return clear
    return clear + SIMS_OPEN + "".join(SIM_ADD.format(level) for level in levels) + SIMS_CLOSE


def scripts(matches):
    host, client = ["# Written by tools/freeplay/make_session.py", "auto record"], ["# Written by tools/freeplay/make_session.py", "auto record"]
    for k, m in enumerate(matches, 1):
        name = f"m{k}"
        play = [f"auto mark start {k} {m['stage']}"] + m.get("setup", []) + [f"auto seed {k}{{copy}}", "auto on"]
        host += [f"# ---- Match {k} ----", f"log session: match {k} stage {m['stage']} lobby", "wait 1000",
                 ARENA.format(stage=m["stage"], sims=simulants(m.get("sims", []))).rstrip(),
                 "waitplayers {players} 60", f"waitsignal {name}-ready {{clients}} 90", "wait 500",
                 "pick 825FA2F8             # Start", "waitmenu none 60", "wait 2000",
                 f"log session: match {k} stage {m['stage']} playing", *play,
                 f"wait {m['seconds'] * 1000}", "auto status", "auto off", f"auto mark end {k}", "wait 200",
                 "pressuntil start 825FB654 40   # Pause Menu (a dead player has none: until they are back)",
                 "pick 825FB6C0                # Exit Game", "waitmenu 825DC10C            # Warning",
                 "pick 825DC0D0                # Yes", f"signal {name}-over",
                 f"log session: match {k} ending", "wait 1000",
                 f"pressuntil {GAME_OVER_BUTTON} {LOBBY} 25"]
        client += [f"# ---- Match {k} ----", f"log session: match {k} stage {m['stage']} lobby", "wait 1000",
                   "pick 825FA2F8             # Ready", f"signal {name}-ready-{{copy}}", "waitmenu none 120",
                   "wait 2000", f"log session: match {k} stage {m['stage']} playing", *play,
                   f"waitsignal {name}-over 1 {m['seconds'] + 90}", "auto status", "auto off", f"auto mark end {k}",
                   f"log session: match {k} ending", "wait 1000",
                   f"pressuntil {GAME_OVER_BUTTON} {LOBBY} 25"]
    for lines in (host, client):
        lines += ["wait 1000", "auto mark done 0", "wait 300", "log session: END", ""]
    return "\n".join(host), "\n".join(client)


def main():
    session = json.loads(pathlib.Path(sys.argv[1]).read_text(encoding="utf-8"))
    host, client = scripts(session["matches"])
    ROOT.mkdir(parents=True, exist_ok=True)
    (ROOT / "host.txt").write_text(host, encoding="ascii")
    (ROOT / "client.txt").write_text(client, encoding="ascii")
    print(f"{len(session['matches'])} matches -> {ROOT}")


if __name__ == "__main__":
    main()
