"""Pictures of the bodies in a running match (scenario "ragdoll-auto", started with pd_ragdoll_log).

    python film.py <seconds> <out.png>

Follows the newest log of the host and of the first client. When a body lies that this copy saw from the
start (1.7 s after the death; it fades away from 3 s on), its player leaves the fight, stands next to the body, takes a picture from two sides and
plays on. At the end the pictures are put on one sheet, and the logs' numbers are summed up."""
import glob
import math
import os
import re
import sys
import time
from PIL import Image

COPIES = {"host": r"F:\Workspace\git\pd-wt\out\build\win-amd64-release", "client": r"F:\Workspace\pd-clients\pd-wt-client"}
seconds, out = float(sys.argv[1]), sys.argv[2]


class Copy:
    def __init__(self, name, folder):
        self.name, self.folder, self.shots, self.free_at, self.late = name, folder, [], 0, set()
        self.log = open(max(glob.glob(os.path.join(folder, "logs", "perfect_dark_*.log")), key=os.path.getmtime), errors="replace")
        self.log.seek(0, 2)

    def film(self, line, now):
        chr_, x, y, z = re.search(r"lies chr (\w+) at (-?\d+) (-?\d+) (-?\d+)", line).groups()
        if chr_ in self.late or now < self.free_at:
            return
        x, y, z = float(x), float(y), float(z)
        lines = ["auto off"]
        for side in range(2):
            angle = math.radians(35 + 180 * side + 50 * len(self.shots))
            # A player looks along (-sin theta, cos theta): from there towards the body.
            cx, cz = x + math.sin(angle) * 170, z - math.cos(angle) * 170
            theta = math.degrees(angle) % 360
            name = f"film-{self.name}-{len(self.shots)}"
            lines += [f"tp {cx:.0f} {y + 90:.0f} {cz:.0f} {theta:.0f}", "wait 60", f"look {theta:.0f} -38", "wait 90", f"shot {name}"]
            self.shots.append(name)
        lines += ["wait 60", "auto on"]
        with open(os.path.join(self.folder, "test_cmd.txt"), "w", newline="\n") as f:
            f.write("\n".join(lines) + "\n")
        self.free_at = now + 1.0

    def tick(self, now):
        for line in self.log.readlines():
            m = re.search(r"start chr (\w+).* (\d+) ticks after the death", line)
            if m:
                (self.late.add if int(m[2]) > 5 else self.late.discard)(m[1])
            elif "[ragdoll] lies" in line:
                self.film(line, now)


copies = [Copy(*c) for c in COPIES.items()]
for old in [p for c in copies for p in glob.glob(os.path.join(c.folder, "screenshots", "film-*.png"))]:
    os.remove(old)
end = time.time() + seconds
while time.time() < end:
    for c in copies:
        c.tick(time.time())
    time.sleep(0.05)
time.sleep(1)
tiles = []
for c in copies:
    for name in c.shots:
        path = os.path.join(c.folder, "screenshots", name + ".png")
        if os.path.exists(path):
            im = Image.open(path).convert("RGB")
            w, h = im.size
            tiles.append(im.crop((w // 5, h // 5, w * 4 // 5, h * 4 // 5)).resize((480, 270)))
sheet = Image.new("RGB", (480 * 4, 270 * max(1, (len(tiles) + 3) // 4)))
for i, im in enumerate(tiles):
    sheet.paste(im.point([min(255, int(255 * (v / 255) ** 0.6)) for v in range(256)] * 3), (480 * (i % 4), 270 * (i // 4)))
sheet.save(out)
print(len(tiles), "pictures")
