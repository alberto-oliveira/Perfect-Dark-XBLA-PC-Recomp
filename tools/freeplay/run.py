"""Unattended test matches: the copies play by themselves, chain after chain, and leave a report.

    python tools/freeplay/run.py --matches 10 --seconds 90
    python tools/freeplay/run.py --matches 3 --arena 0x43 --sims 8 --lag
    python tools/freeplay/run.py --stress --seconds 300

--stress: one match for each weapon of STRESS (or of --weapons), on Felicity with 8 simulants, where everybody
has that weapon only and every pickup is one. The first match has a regular gun, to compare with.

Every match draws an arena (a shuffled deck: none repeats until all were played), weapons (the
pairs of custom weapons that met least so far come first), a number of simulants and a way to end.
All of it comes from --seed, so a session can be played again. The same copies play --chain matches
in a row, then they are started again. A copy that crashes or freezes ends the chain; its files are
kept, and the next chain goes on.

Results: out/freeplay/<date-time>/ - one folder a chain (scripts, recordings, logs, report.md).
Only the copies this script started are closed, by their process ids.
"""
import argparse
import datetime
import json
import pathlib
import random
import re
import shutil
import subprocess
import sys
import time

HERE = pathlib.Path(__file__).resolve().parent
REPO = HERE.parents[1]
CLIENTS = REPO.parents[1] / "pd-clients"
FOLDERS = [REPO / "out/build/win-amd64-release", CLIENTS / f"{REPO.name}-client", CLIENTS / f"{REPO.name}-client-2",
           CLIENTS / f"{REPO.name}-client-3"]  # (the last one only with --copies 4)

ARENAS = {0x32: "Skedar", 0x29: "Pipes", 0x17: "Ravine", 0x20: "G5 Building", 0x42: "Sewers", 0x3C: "Warehouse",
          0x47: "Grid", 0x41: "Ruins", 0x3B: "Area 52", 0x39: "Base", 0x44: "Fortress", 0x45: "Villa (small)",
          0x3D: "Car Park", 0x25: "Temple", 0x1F: "Complex", 0x43: "Felicity",
          0x2C: "Carrington Villa", 0x1D: "Chicago", 0x2F: "Area 51", 0x2D: "Carrington Institute",
          0x3A: "Atrium", 0x3E: "Spires"}
CUSTOM = [0x51, 0x52, 0x44, 0x4F, 0x50, 0x42, 0x43, 0x46, 0x47, 0x48, 0x49, 0x4A, 0x4B, 0x4C, 0x4E, 0x4D, 0x39, 0x3A, 0x3B, 0x3E]
REGULAR = [0x02, 0x05, 0x06, 0x08, 0x0A, 0x0D, 0x0E, 0x10, 0x13, 0x14, 0x18, 0x1E]
# The weapon slots (pd_mp_weapons) take table indices: the custom weapons are 47 to 66.
INDEX = {0x51: 47, 0x52: 48, 0x44: 49, 0x4F: 50, 0x50: 51, 0x42: 52, 0x43: 53, 0x46: 54, 0x47: 55, 0x48: 56,
         0x49: 57, 0x4A: 58, 0x4B: 59, 0x4C: 60, 0x4E: 61, 0x4D: 62, 0x39: 63, 0x3A: 64, 0x3B: 65, 0x3E: 66, 0x0A: 9}
# The weapons worth a stress test, the ones that put most into the world first: the Demolition Bow, Pulsar,
# Scorpion, Arclight MKII, Hydra, PSG, Shredder, Drone, Swap Mine, Gemini, Phantom, Charge Dart Rifle, Warden,
# Chronos. (Not the Stalker and the Longshot, which shoot as regular guns do.) 0x0A, the CMP150, is the comparison.
STRESS = [0x0A, 0x51, 0x4E, 0x4C, 0x4B, 0x4D, 0x4A, 0x52, 0x46, 0x50, 0x47, 0x43, 0x48, 0x49, 0x44, 0x39, 0x3A, 0x3B, 0x3E]
STRESS_SIMS = [1, 2, 2, 2, 2, 3, 3, 3]  # difficulties: good enough to fight, bad enough to let people live


def running():
    """The copies of this checkout that are open: [(id, path)]."""
    text = subprocess.run(["powershell", "-NoProfile", "-Command",
                           "Get-Process perfect_dark -EA SilentlyContinue | % { \"$($_.Id)|$($_.Path)\" }"],
                          capture_output=True, text=True).stdout
    found = [line.split("|", 1) for line in text.splitlines() if "|" in line]
    ours = {str(f.resolve()).lower() for f in FOLDERS}
    return [(int(i), p) for i, p in found if str(pathlib.Path(p).parent).lower() in ours]


def plan(args, rng):
    """The matches of the session."""
    if args.stress:
        weapons = [int(w, 0) for w in args.weapons.split(",")] if args.weapons else STRESS
        stage = int(args.arena or "0x43", 0)
        return [{"stage": f"0x{stage:X}", "arena": f"{ARENAS.get(stage, '?')} 0x{w:02X}", "seconds": args.seconds,
                 "sims": STRESS_SIMS[:args.sims], "end": "host", "skill": 70, "loadouts": [[w]] * args.copies, "fill": INDEX[w],
                 **({"setup": [f"auto only {args.only}"]} if args.only else {}), "mischief": args.mischief, "seed": rng.randint(1, 9999)} for w in weapons]
    deck, met, matches = [], {}, []
    for n in range(args.matches):
        # Now and then the same match again: loading the arena that was just left is a case of its own.
        if matches and not args.arena and rng.random() < 0.10:
            matches.append(dict(matches[-1], seed=rng.randint(1, 9999)))
            continue
        if not deck:
            deck = list(ARENAS)
            rng.shuffle(deck)
        stage = int(args.arena, 0) if args.arena else deck.pop()
        # Six custom weapons whose pairs met least, out of some random tries.
        def novelty(six):
            return sum(met.get(tuple(sorted((a, b))), 0) for i, a in enumerate(six) for b in six[i + 1:])
        pool = [int(w, 0) for w in args.weapons.split(",")] if args.weapons else CUSTOM
        always = [int(args.always, 0)] if args.always else []
        rest = [w for w in pool if w not in always]
        regular = [int(w, 0) for w in args.regular.split(",")] if args.regular else REGULAR
        six = min((always + rng.sample(rest, min(6 - len(always), len(rest))) for _ in range(60)), key=novelty)
        for i, a in enumerate(six):
            for b in six[i + 1:]:
                met[tuple(sorted((a, b)))] = met.get(tuple(sorted((a, b))), 0) + 1
        roll = rng.random()
        if args.sims is not None:
            sims = args.sims
        else:
            sims = 0 if roll < 0.40 else 8 if roll > 0.75 else rng.randint(1, 4)
        end = rng.choice(["host", "host", "time", "score", "rejoin"]) if args.end == "mix" else args.end
        matches.append({
            "stage": f"0x{stage:X}", "arena": ARENAS.get(stage, "?"), "seconds": args.seconds,
            "sims": [rng.randint(0, 4) for _ in range(sims)], "end": end, "skill": rng.randint(50, 90),
            "loadouts": [[six[i % len(six)], six[(i + 3) % len(six)], *(always if always and not args.regular else [*always, rng.choice(regular)])] for i in range(args.copies)],
            **({"setup": [f"auto only {args.only}"]} if args.only else {}), "slots": [INDEX[w] for w in six], "mischief": args.mischief, "seed": rng.randint(1, 9999)})
    return matches


def play(chain, folder, args):
    """Plays one chain of matches. Returns how it went, in a few words."""
    folder.mkdir(parents=True)
    (folder / "session.json").write_text(json.dumps({"copies": args.copies, "matches": chain}, indent=1), encoding="utf-8")
    subprocess.run([sys.executable, str(HERE / "make_session.py"), str(folder / "session.json")], check=True)
    if running():
        sys.exit("copies of this checkout are already running, and this script did not start them: stopping")
    began = time.time()
    extra = "pd_file_override"
    if args.extra:
        extra += " " + args.extra
    if args.lag:
        extra += f" net_sim_latency=60 net_sim_jitter=15 net_sim_loss={args.loss}"
    out = subprocess.run(["powershell", "-NoProfile", "-ExecutionPolicy", "Bypass", "-File",
                          str(REPO / "tools/Run-TestCopies.ps1"), "-Copies", str(args.copies), "-Folders", ",".join(map(str, FOLDERS[:args.copies])), "-MuteAll", "-Scenario", "_session",
                          "-ExtraArgs", extra], capture_output=True, text=True, stdin=subprocess.DEVNULL).stdout
    found = re.search(r"Started process ids: ([\d,]+)", out)
    if not found:
        sys.exit("the copies did not start:\n" + out)
    ids = [int(i) for i in found.group(1).split(",")]
    try:
        how = watch(ids, began, folder, 100 + sum(max(m["seconds"], 120 if m["end"] == "score" else 0) + 60 for m in chain))
    finally:
        subprocess.run(["powershell", "-NoProfile", "-Command",
                        f"Stop-Process -Id {','.join(map(str, ids))} -Force -EA SilentlyContinue"])
    time.sleep(1)
    for f in FOLDERS[:args.copies]:
        for path in list((f / "logs").glob("*")):
            if path.stat().st_mtime >= began and path.suffix in (".log", ".jsonl", ".dmp"):
                copy = "host" if f == FOLDERS[0] else f.name
                shutil.copy2(path, folder / (path.name if path.suffix == ".jsonl" else f"{path.stem}-{copy}{path.suffix}"))
    return how


def newest_logs(began, copies):
    logs = []
    for f in FOLDERS[:copies]:
        # (Not the parts of a very long log, perfect_dark_12.3.log: they are renamed while we look.)
        new = [p for p in (f / "logs").glob("perfect_dark_*.log") if p.stem.count(".") == 0 and p.stat().st_ctime >= began - 1]
        logs.append(max(new, key=lambda p: p.stat().st_ctime, default=None))
    return logs


def watch(ids, began, folder, longest):
    """Until every copy is through, or one crashed, froze or gave up."""
    while time.time() - began < longest:
        time.sleep(3)
        alive = {i for i, _ in running()}
        texts = [p.read_text(encoding="utf-8", errors="replace") if p else "" for p in newest_logs(began, len(ids))]
        done = sum("session: END" in t for t in texts)
        crashed = [i for i, t in enumerate(texts) if "[crash]" in t]
        if done == len(ids):
            return "all matches played"
        if crashed or any(i not in alive for i in ids):
            time.sleep(4)  # the crash dump, and what the others make of it
            return f"CRASH (copies {crashed or [n for n, i in enumerate(ids) if i not in alive]})"
        failed = [re.search(r"\[test\] FAILED.*", t) for t in texts]
        if any(failed):
            time.sleep(4)
            return "a script stopped: " + next(f.group(0) for f in failed if f)[:160]
    return "out of time"


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--matches", type=int, default=5)
    ap.add_argument("--seconds", type=int, default=90, help="how long each match is played")
    ap.add_argument("--chain", type=int, help="matches before the copies are started again (5; with --stress 1)")
    ap.add_argument("--copies", type=int, default=3, choices=[3, 4], help="how many players")
    ap.add_argument("--only", help="only moves of pd_autopilot_weapons.h with this word in their name, where a weapon has some")
    ap.add_argument("--seed", type=int, default=0, help="0 = from the clock")
    ap.add_argument("--arena", help="always this stage number")
    ap.add_argument("--weapons", help="only these custom weapons, e.g. 0x48,0x4A")
    ap.add_argument("--always", help="this custom weapon is in every match, and everybody has it")
    ap.add_argument("--regular", help="the regular guns to draw from, e.g. 0x21,0x0E; with --always, everybody gets one too")
    ap.add_argument("--stress", action="store_true", help="one weapon a match, everywhere (see above)")
    ap.add_argument("--sims", type=int, help="always this many simulants (0-8)")
    ap.add_argument("--end", default="mix", choices=["mix", "host", "time", "score", "rejoin"])
    ap.add_argument("--mischief", type=int, default=15)
    ap.add_argument("--lag", action="store_true", help="60 ms, 15 ms jitter, 1%% loss")
    ap.add_argument("--loss", type=int, default=1, help="with --lag: how much is lost, %%")
    ap.add_argument("--extra", default="", help="more settings for the copies, name=value (short: a command line holds 255 characters)")
    args = ap.parse_args()
    if not args.chain:
        args.chain = 1 if args.stress else 5  # fresh copies for each weapon: a crash costs one match, and the memory can be compared
    seed = args.seed or int(time.time()) % 100000
    top = REPO / "out/freeplay" / datetime.datetime.now().strftime("%Y%m%d-%H%M%S")
    matches = plan(args, random.Random(seed))
    print(f"seed {seed}, {len(matches)} matches -> {top}", flush=True)
    # The copies' settings as they were, in case a session leaves something changed.
    for f in FOLDERS[:args.copies]:
        for path in f.glob("*.toml"):
            backup = top / "settings-before" / (f.name if f != FOLDERS[0] else "host")
            backup.mkdir(parents=True, exist_ok=True)
            shutil.copy2(path, backup / path.name)
    results = []
    for n in range(0, len(matches), args.chain):
        if shutil.disk_usage(REPO).free < 10 * 1024 ** 3:
            print("less than 10 GB left on the disk: stopping")
            break
        folder = top / f"chain-{n // args.chain + 1:02d}"
        chain = matches[n:n + args.chain]
        how = play(chain, folder, args)
        subprocess.run([sys.executable, str(HERE / "analyze.py"), str(folder)], stdout=subprocess.DEVNULL)
        line = f"{folder.name}: {how}; {', '.join(m['arena'] + (' +%d sims' % len(m['sims']) if m['sims'] else '') for m in chain)}"
        results.append(line)
        print(line, flush=True)
        (top / "summary.txt").write_text(f"seed {seed}\n" + "\n".join(results) + "\n", encoding="utf-8")


if __name__ == "__main__":
    main()
