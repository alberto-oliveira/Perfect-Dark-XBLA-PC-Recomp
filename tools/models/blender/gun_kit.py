# Shared tools for guns made from scratch in Blender: more shapes, and the steps every gun goes
# through. The Phantom's, Chronos's and the Chameleon's models use it. The basics (pieces, painted
# details, materials, the bake) are the Shredder's: shredder_model.py explains them.
import math
import os
import sys

import bpy
from mathutils import Vector

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import gemini_model as kit
import shredder_model as sh
from gemini_model import ARGS, OUT, fix_normals, join, modify, to_blender, triangles
from shredder_model import rings


# ---- Shapes. A gun is made about x = 0 in the game's gun coordinates: x = left, y = up, z = forward -----

def section(z, wide, low, high, cut, lean=0.0):
    """A cross-section with cut corners: half as wide as `wide`, from `low` to `high`. `lean`: how
    much further forward its top is."""
    points = [(wide, low + cut), (wide, high - cut), (wide - cut, high), (-wide + cut, high), (-wide, high - cut), (-wide, low + cut),
              (-wide + cut, low), (wide - cut, low)]
    return [(x, y, z + lean * (y - low) / (high - low)) for x, y in points]


def loft(*sections, closed=True): return rings([section(*s) for s in sections], closed)


def seam(sections, z, wide=0.13):
    """A dark joint round a loft of `sections`, at z along its middle."""
    for a, b in zip(sections, sections[1:]):
        if a[0] <= z <= b[0]:
            t = (z - a[0]) / (b[0] - a[0])
            a, b = tuple(a) + (0.0,) * (6 - len(a)), tuple(b) + (0.0,) * (6 - len(b))
            w, low, high, cut, lean = (a[k] + (b[k] - a[k]) * t for k in range(1, 6))
            return loft(*[(z + e * wide / 2, w + 0.025, low - 0.025, high + 0.025, cut, lean) for e in (-1, 1)], closed=False)


def plate(a0, a1, steps, sides, centre):
    """A piece of a ring round an axis along the gun, from angle a0 to a1 (degrees, 0 = up,
    90 = left): steps = its outline [(z, radius), ...]."""
    out = []
    for i in range(sides + 1):
        a = math.radians(a0 + (a1 - a0) * i / sides)
        out.append([(centre[0] + r * math.sin(a), centre[1] + r * math.cos(a), z) for z, r in steps])
    return rings(out)


def rib(path, angle, centre, steps, twist=0.0):
    """A curved bone round an axis along the gun: path = [(z, radius, half width, half thickness), ...]
    at `angle` (as plate), turned `twist` degrees further by its front end."""
    out = []
    for i in range(steps + 1):
        t = i / steps
        k = min(int(t * (len(path) - 1)), len(path) - 2)
        f = t * (len(path) - 1) - k
        p = [path[max(k - 1, 0)], path[k], path[k + 1], path[min(k + 2, len(path) - 1)]]
        # A smooth curve through the points (Catmull-Rom).
        z, r, w, h = (0.5 * (2 * p[1][n] + (p[2][n] - p[0][n]) * f + (2 * p[0][n] - 5 * p[1][n] + 4 * p[2][n] - p[3][n]) * f * f +
                             (3 * p[1][n] - p[0][n] - 3 * p[2][n] + p[3][n]) * f ** 3) for n in range(4))
        a = math.radians(angle + twist * t)
        s, c = math.sin(a), math.cos(a)
        out.append([(centre[0] + (r + dr * h) * s + dw * w * c, centre[1] + (r + dr * h) * c - dw * w * s, z)
                    for dw, dr in ((-0.55, 1), (0.55, 1), (1, 0), (0.55, -1), (-0.55, -1), (-1, 0))])
    return rings(out)


def bar(points, half_wide, thick, x=0.0):
    """A flat strap along a side view: points = [(z, y, dz, dy), ...], (dz, dy) across it."""
    w, t = half_wide, thick
    return rings([[(x + w, y + dy * t, z + dz * t), (x - w, y + dy * t, z + dz * t), (x - w, y - dy * t, z - dz * t), (x + w, y - dy * t, z - dz * t)]
                  for z, y, dz, dy in points])


def grip_ring(z, y, deep, wide, tilt):
    """A level cut through a grip: rounded in front and behind."""
    return [(sx * wide * a, y + deep * b * tilt, z + deep * b)
            for sx, a, b in ((1, 0.55, 1), (1, 1, 0.5), (1, 1, -0.5), (1, 0.55, -1), (-1, 0.55, -1), (-1, 1, -0.5), (-1, 1, 0.5), (-1, 0.55, 1))]


def tilt(obj, about, turns, move=(0.0, 0.0, 0.0)):
    """Turns a piece about its point `about` by `turns` (degrees about x, y, z), then moves it."""
    from mathutils import Euler
    m = Euler([math.radians(a) for a in turns]).to_matrix()
    about, move = Vector(about), Vector(move)
    for v in obj.data.vertices:
        v.co = to_blender(m @ (Vector((v.co.x, v.co.z, -v.co.y)) - about) + about + move)
    return obj


def place(obj, matrix, gun_x=0.0):
    """Moves a piece as `matrix` moves the game gun's own part (`gun_x`: where the game gun's middle is)."""
    for v in obj.data.vertices:
        p = matrix @ Vector((v.co.x + gun_x, v.co.z, -v.co.y))
        v.co = to_blender((p.x - gun_x, p.y, p.z))
    return obj


# ---- The steps every gun goes through ----------------------------------------------------------------

def make(name, build, materials, slot, joints, shine, detail, gun_x, tp_scale, tp_at, tp_ratio=0.6, spare=(), hidden=(), pose=None):
    """Makes <name>_fp.glb, <name>_tp.glb and <name>.png in the out folder.
    build(high) -> the Gun; slot = 'tex_XXXX'; joints = the object name of each part that is not on
    the body (g0_bone33); shine = how strongly a part mirrors; detail = how much texture it gets;
    gun_x = the middle of the game's gun, across; tp_* = how the third-person model lies (muzzle
    along -x, up +z); spare = parts only the first person has (what the hand brings); hidden = parts
    left out of the pictures; pose(part, obj) puts a part where it is in the game's hands, for the
    --shape pictures."""
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    if '--shape' in ARGS:       # a quick look at the shape: no texture
        shape_pictures(name, build, () if pose else (*spare, *hidden), pose)
        return
    sh.studio()
    sh.JOINT, sh.DETAIL = joints, detail   # the Shredder's unwrap and bake look them up
    guns = [build(True), build(False)]
    for g in guns:
        for _, _, o in g.pieces:
            for v in o.data.vertices: v.co.x += gun_x
    high, low = sh.by_part(guns[0], materials()), sh.by_part(guns[1])
    print(f'[{name}] {triangles(low.values())} triangles:', {n: triangles([o]) for n, o in low.items()})
    sh.unwrap(low)
    image = sh.bake(high, low, name)
    for o in high.values(): bpy.data.objects.remove(o)
    for part, o in low.items():  # one material for each reflection strength, all with the one texture
        look = slot + (f'_e{shine[part]}_m0' if shine.get(part) else '')
        o.data.materials.clear()
        o.data.materials.append(bpy.data.materials.get(look) or kit.game_material(image, look))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, f'{name}.blend'))
    if '--no-render' not in ARGS: kit.pictures([o for n, o in low.items() if n not in spare and n not in hidden], os.path.join(OUT, 'view'))

    copies = []
    for part, o in low.items():
        if part in spare: continue
        c = o.copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        copies.append(c)
    tp = join(copies, 'g0_bone0')
    modify(tp, 'DECIMATE', ratio=tp_ratio)
    for v in tp.data.vertices:
        x, y, z = v.co.x - gun_x, v.co.z, -v.co.y
        v.co = to_blender((-z * tp_scale + tp_at[0], -x * tp_scale + tp_at[1], y * tp_scale + tp_at[2]))
    tp.data.materials.clear()
    tp.data.materials.append(bpy.data.materials.get(slot) or kit.game_material(image, slot))
    fix_normals(tp)
    print(f'[{name}] third person: {triangles([tp])} triangles')
    kit.export([tp], os.path.join(OUT, f'{name}_tp.glb'))
    bpy.data.objects.remove(tp)

    by_joint = {}
    for part, o in low.items(): by_joint.setdefault(joints.get(part, 'g0_bone33'), []).append(o)
    kit.export([join(parts, joint) for joint, parts in by_joint.items()], os.path.join(OUT, f'{name}_fp.glb'))


def shape_pictures(name, build, leave_out, pose):
    """--shape: the game's version in plain colours, one for each material (about 15 seconds)."""
    colours = {}
    for part, material, o in build(False).pieces:
        if part in leave_out:
            o.hide_render = True
            continue
        if pose: pose(part, o)
        if material not in colours:
            m = bpy.data.materials.new(material)
            m.use_nodes = True
            k = len(colours)
            m.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (*SHAPE_COLOURS.get(material, (0.2 + 0.1 * (k % 4),) * 3), 1)
            colours[material] = m
        o.data.materials.append(colours[material])
    kit.lights()
    seen = [o for o in bpy.context.scene.objects if o.type == 'MESH' and not o.hide_render]
    print(f'[{name}] {triangles(seen)} triangles')
    kit.pictures(seen, os.path.join(OUT, 'shape'))


SHAPE_COLOURS = {'bone': (0.6, 0.57, 0.48), 'soul': (0.3, 0.9, 1.0), 'violet': (0.4, 0.1, 0.9), 'armour': (0.16, 0.15, 0.20), 'metal': (0.06, 0.065, 0.075), 'steel': (0.35, 0.37, 0.40), 'rubber': (0.02, 0.02, 0.022), 'gap': (0.005, 0.005, 0.005)}
