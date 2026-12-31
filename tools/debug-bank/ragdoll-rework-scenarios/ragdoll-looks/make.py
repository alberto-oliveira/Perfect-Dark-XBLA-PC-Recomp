"""Writes host.txt and client.txt of the "ragdoll-looks" scenario: staged deaths in front of a camera.

    python make.py              # the open deck of Felicity (0x43)

The host holds bot0 on the spot, one hit from death (test verb `hurt bot0 here`), jumps to where it
shoots from and kills it; the client films it from the side (looks-<death>-<picture>.png in its
screenshots folder), the host from where it shot (looks-host-<death>-<picture>.png)."""
import os

HERE = os.path.dirname(os.path.abspath(__file__))
SPOT = "3048 -660 473"
CAMERA = "2790 -660 400 270"
# name, weapon, which way bot0 looks (0: at the shooter), where the shot comes from
DEATHS = [
    ("pistol-front", 2, 0, "3048 -660 640 180"),
    ("pistol-back", 2, 180, "3048 -660 640 180"),
    ("shotgun-side", 19, 90, "3048 -660 620 180"),
    ("rifle-front", 15, 0, "3048 -660 720 180"),
    ("rocket", 24, 0, "3048 -660 950 180"),
]
AT = [150, 150, 150, 150, 250, 400, 900, 1500]  # ms before each of the client's pictures

lobby = open(os.path.join(HERE, "lobby.txt")).read()
host = ["# Scenario \"ragdoll-looks\", written by make.py. Runs after lobby-host.txt. 2 copies + 1 simulant.", lobby]
client = ["# Scenario \"ragdoll-looks\", client: the camera. Written by make.py. Runs after lobby-client.txt.",
          "pick 825FA2F8             # Ready", "signal ready-{copy}", "waitmenu none 120", "wait 1500", f"tp {CAMERA}"]
for weapon in sorted({d[1] for d in DEATHS}):
    host.append(f"give {weapon}")
for i, (name, weapon, turn, shooter) in enumerate(DEATHS):
    host += [f"log death {i}: {name}", f"equip {weapon}", "wait 1700", f"tp {SPOT} {turn}", "wait 200", "hurt bot0 here",
             f"signal placed{i}", f"waitsignal watching{i} 1 60", f"tp {shooter}", "wait 300",
             "hurt bot0", "face bot0", "trig 0 255 250", f"signal killed{i}", "face bot0", "trig 0 255 250",
             f"shot looks-host-{i}-0", "wait 900", f"shot looks-host-{i}-1", f"waitsignal filmed{i} 1 60",
             f"shot looks-host-{i}-2", "wait 2600               # bot0 respawns"]
    client += [f"waitsignal placed{i} 1 90", f"tp {CAMERA}", "face bot0 -12", f"signal watching{i}",
               f"waitsignal killed{i} 1 60"]
    for n, ms in enumerate(AT):
        client += [f"wait {ms}", "face bot0 -14", f"shot looks-{i}-{n}"]
    client.append(f"signal filmed{i}")
host.append("log ragdoll-looks: END")
client.append("wait 4000")
for name, lines in (("host.txt", host), ("client.txt", client)):
    open(os.path.join(HERE, name), "w", newline="\n").write("\n".join(lines) + "\n")
