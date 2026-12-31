"""stack.py <out> <name>...: puts pictures of out/ragdoll-lab under each other"""
import sys
from PIL import Image
D = "out/ragdoll-lab/%s.png"
a = [Image.open(D % n) for n in sys.argv[2:]]
o = Image.new("RGB", (max(i.width for i in a), sum(i.height for i in a)))
y = 0
for i in a: o.paste(i, (0, y)); y += i.height
o.save(D % sys.argv[1])
