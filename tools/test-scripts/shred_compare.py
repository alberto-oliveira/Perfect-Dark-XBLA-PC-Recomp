# Compares the Shredder's bolts in the logs of a test run (pd_temp_shred_log).
#
#   python shred_compare.py <log of the shooter's PC> <log of another PC>...
#
# Prints, for every shot the first log's PC fired, how many surfaces it touched, and whether the
# other PCs logged the same surfaces, in any order (within 1 unit).
import re, sys

FIRED = re.compile(r'\[shred\] (\S+) fired (\d+) \(function (\d)\)')
SURFACE = re.compile(r'\[shred\] shot (\d+)( \(shard\))? surface (\d+): at (\S+) (\S+) (\S+), normal .*, energy (\S+)')


def read(path):
    """(shooter, number) -> [function, {(shard, bounce, x, y, z, energy)}]"""
    shots, order = {}, []   # a bolt's own number counts every shot launched on that PC
    for line in open(path, encoding='utf-8', errors='replace'):
        if m := FIRED.search(line):
            order.append((m[1], int(m[2])))
            shots[order[-1]] = [int(m[3]), []]
        elif m := SURFACE.search(line):
            shots[order[int(m[1]) - 1]][1].append(
                (bool(m[2]), int(m[3]), *(float(m[i].rstrip(',')) for i in (4, 5, 6)), float(m[7])))
    return shots


logs = [read(p) for p in sys.argv[1:]]
bad = 0
me = next(iter(logs[0]))[0]
for key, (function, mine) in logs[0].items():
    if key[0] != me: continue
    results = []
    for other in logs[1:]:
        if key not in other: results.append('NOT HEARD'); continue
        left, missing = list(other[key][1]), 0
        for s in mine:
            near = [t for t in left if t[:2] == s[:2] and all(abs(a - b) <= 1.01 for a, b in zip(t[2:5], s[2:5]))]
            if near: left.remove(near[0])
            else: missing += 1
        results.append('same' if not left and not missing else f'{missing} missing, {len(left)} extra')
    bad += any(r != 'same' for r in results)
    most = max((s[1] for s in mine), default=0)
    energy = sorted({s[5] for s in mine}, reverse=True)
    print(f'{key[0]} {key[1]} function {function}: {len(mine)} surfaces, up to {most} bounces, energies {energy} -> {", ".join(results)}')
print('ALL THE SAME' if not bad else f'{bad} shots differ')
