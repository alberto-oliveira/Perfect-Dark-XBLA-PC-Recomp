# Gemini's model, made from scratch in Blender (headless). make_gemini.py runs this.
#
#   blender --background --factory-startup --python gemini_model.py -- <out dir> [--quick] [--no-render]
#
# The design: a Maian surgical instrument that looks grown, not built. A smooth pearl body
# with a grip splits into two horns that curve forward and nearly meet; each ends in a
# crystal (amber on the left, cyan on the right), and the twin cell lies between them.
#
# How it is made:
#   1. Every part is described by curves (loft: a tube of ellipses along a path) in the GAME's
#      gun coordinates: x = left, y = up, z = forward (the muzzle), in XBLA mesh units (the
#      Phoenix, whose skeleton and hand positions Gemini uses, is 35 long).
#   2. HIGH: a detailed version. The body's pieces are fused (voxel remesh, smoothing), so they
#      flow into each other. LOW: the game's version, about 2000 triangles.
#   3. The materials are procedural (pearl, veins, pores, crystal). The engine has no normal
#      maps, so Cycles BAKES colour, fine relief and shadowing from HIGH into LOW's texture.
#   4. Written: gemini_fp.glb and gemini_tp.glb (first and third person, for glb2xbla.py),
#      gemini.png (the texture both use), and pictures to look at.
import math
import os
import sys

import bpy
import numpy as np
from mathutils import Vector

ARGS = sys.argv[sys.argv.index('--') + 1:]
OUT = ARGS[0]
QUICK = '--quick' in ARGS
TEX = 512
AMBER, CYAN = (1.0, 0.50, 0.06), (0.05, 0.72, 1.0)
LEFT, RIGHT = 1, -1  # the sign of x


def to_blender(p): return Vector((p[0], -p[2], p[1]))  # game (x, y, z) -> Blender's z-up


# ---- Geometry ---------------------------------------------------------------------------

def spline(points, t):
    """A smooth (Catmull-Rom) curve through `points` (tuples of any length), t from 0 to 1."""
    n = len(points) - 1
    f = min(max(t, 0.0), 1.0) * n
    i = min(int(f), n - 1)
    f -= i
    p = [points[max(0, i - 1)], points[i], points[i + 1], points[min(n, i + 2)]]
    out = []
    for a, b, c, d in zip(*p):
        out.append(0.5 * (2 * b + (c - a) * f + (2 * a - 5 * b + 4 * c - d) * f * f + (3 * b - a - 3 * c + d) * f ** 3))
    return out


def loft(name, points, rings, sides, up=(0, 1, 0), turn=0.0, smooth=True):
    """A closed tube along points (x, y, z, r_side, r_up): ellipses of those radii, `up` giving
    the second radius's direction. Its vertices carry `along` (0-1) for the materials."""
    verts, faces, along = [], [], []
    up = Vector(up)
    centre = lambda t: Vector(spline([p[:3] for p in points], t))
    for r in range(rings):
        t = r / (rings - 1)
        c = centre(t)
        d = (centre(t + 0.01) - centre(t - 0.01)).normalized()
        side = up.cross(d).normalized()
        top = d.cross(side)
        ra, rb = (max(0.02, v) for v in spline([p[3:5] for p in points], t))
        for s in range(sides):
            a = 2 * math.pi * (s + turn) / sides
            verts.append(to_blender(c + side * (ra * math.cos(a)) + top * (rb * math.sin(a))))
            along.append(t)
    for r in range(rings - 1):
        for s in range(sides):
            a, b = r * sides + s, r * sides + (s + 1) % sides
            faces.append((a, b, b + sides, a + sides))
    for t, ring in ((0.0, 0), (1.0, rings - 1)):  # the two ends, closed with a point
        verts.append(to_blender(centre(t)))
        along.append(t)
        k = len(verts) - 1
        for s in range(sides):
            a, b = ring * sides + s, ring * sides + (s + 1) % sides
            faces.append((b, a, k) if ring == 0 else (a, b, k))
    mesh = bpy.data.meshes.new(name)
    mesh.from_pydata(verts, [], faces)
    attr = mesh.attributes.new('along', 'FLOAT', 'POINT')
    attr.data.foreach_set('value', along)
    mesh.polygons.foreach_set('use_smooth', [smooth] * len(mesh.polygons))
    obj = bpy.data.objects.new(name, mesh)
    bpy.context.scene.collection.objects.link(obj)
    fix_normals(obj)
    return obj


def select(objs, active=None):
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs: o.select_set(True)
    bpy.context.view_layer.objects.active = active or objs[0]


def fix_normals(obj):
    select([obj])
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.mesh.normals_make_consistent(inside=False)
    bpy.ops.object.mode_set(mode='OBJECT')


def modify(obj, kind, **settings):
    m = obj.modifiers.new(kind, kind)
    for k, v in settings.items(): setattr(m, k, v)
    select([obj])
    bpy.ops.object.modifier_apply(modifier=m.name)


def join(objs, name):
    select(objs)
    if len(objs) > 1: bpy.ops.object.join()
    o = bpy.context.view_layer.objects.active
    o.name = name
    return o


# The parts' curves: (x, y, z, radius sideways, radius up).
# The gun's line is level from the back to the horns: the shell's top stays near y 6.5, then
# rounds off between them (the first version sloped down there, and looked bent).
SHELL = [(0, 5.0, -17.6, 0.3, 0.3), (0, 5.2, -15.5, 1.5, 1.1), (0, 4.9, -11.5, 2.2, 1.8), (0, 4.6, -6.5, 2.5, 2.2),
         (0, 4.3, -1.0, 3.2, 2.2), (0, 4.1, 3.5, 3.3, 1.9), (0, 4.0, 7.5, 2.2, 1.2), (0, 4.0, 10.0, 0.5, 0.4)]
RIDGE = [(0, 5.7, -18.6, 0.2, 0.2), (0, 6.6, -13.0, 0.55, 0.6), (0, 6.7, -7.0, 0.75, 0.8), (0, 6.4, -2.0, 0.6, 0.6),
         (0, 5.6, 1.0, 0.2, 0.2)]
# the grip, in the Phoenix's place: the same slant, a little thicker in the palm
GRIP = [(0, 3.2, -9.0, 1.25, 2.0), (0, 0.5, -10.0, 1.15, 1.75), (0, -2.8, -11.2, 1.35, 1.75), (0, -5.6, -12.6, 1.2, 1.6),
        (0, -7.6, -14.4, 0.75, 1.3), (0, -8.2, -15.4, 0.2, 0.3)]
# a thin guard growing from the shell's belly to the grip, round the trigger finger
GUARD = [(0, 2.4, -1.0, 0.7, 0.5), (0, -0.4, -2.6, 0.5, 0.35), (0, -1.6, -5.0, 0.45, 0.3), (0, -1.9, -7.6, 0.45, 0.35),
         (0, -1.6, -10.0, 0.6, 0.5)]
TRIGGER = [(0, 2.4, -5.6, 0.35, 0.45), (0, 1.0, -5.9, 0.35, 0.4), (0, 0.0, -5.2, 0.2, 0.25)]


def root(s):  # the socket on the body that a horn grows from
    return [(s * 0.8, 4.4, -3.5, 1.0, 1.0), (s * 2.3, 4.3, -0.5, 1.9, 1.9), (s * 3.5, 4.3, 2.6, 1.75, 1.75),
            (s * 4.1, 4.3, 4.2, 1.2, 1.2)]


def horn(s):
    return [(s * 2.7, 4.3, 0.5, 1.2, 1.2), (s * 4.2, 4.3, 4.5, 1.35, 1.45), (s * 5.0, 4.45, 8.5, 1.2, 1.3),
            (s * 4.7, 4.75, 12.2, 0.95, 1.05), (s * 3.7, 5.05, 15.0, 0.75, 0.85)]


def collar(s):  # the ring that hides where a horn enters its socket
    return [(s * 3.88, 4.3, 3.3, 1.72, 1.72), (s * 3.98, 4.3, 3.7, 1.92, 1.92), (s * 4.12, 4.3, 4.3, 1.86, 1.86),
            (s * 4.24, 4.31, 4.7, 1.5, 1.52)]


def crystal(s):
    return [(s * 4.1, 4.9, 14.0, 0.35, 0.35), (s * 3.3, 5.1, 15.9, 0.95, 1.0), (s * 2.2, 5.35, 17.9, 0.6, 0.65),
            (s * 0.9, 5.5, 19.8, 0.04, 0.04)]


def lobe(s, at=(0.0, 0.0, 0.0), k=1.0):  # one half of the twin cell
    x, y, z = at
    return [(x + s * 0.75 * k, y + 5.1 * k, z + 0.2 * k, 0.1, 0.1), (x + s * 0.8 * k, y + 5.0 * k, z + 1.2 * k, 0.75 * k, 0.8 * k),
            (x + s * 0.85 * k, y + 5.05 * k, z + 3.6 * k, 0.95 * k, 1.0 * k), (x + s * 0.8 * k, y + 5.05 * k, z + 6.0 * k, 0.75 * k, 0.8 * k),
            (x + s * 0.7 * k, y + 5.05 * k, z + 7.0 * k, 0.1, 0.1)]


def band(y, z, r, at=(0.0, 0.0, 0.0)):  # the ring that holds the cell's two halves together
    x0, y0, z0 = at
    return [(x0, y0 + y, z0 + z - 0.55, r * 1.5, r * 0.8), (x0, y0 + y, z0 + z - 0.35, r * 1.75, r), (x0, y0 + y, z0 + z + 0.35, r * 1.75, r),
            (x0, y0 + y, z0 + z + 0.55, r * 1.5, r * 0.8)]


# ---- Materials ---------------------------------------------------------------------------
# Built from nodes. `N` is a tiny helper: N(type, inputs..., settings...) makes a node and
# links or sets its inputs by name or number.

class Nodes:
    def __init__(self, name):
        self.mat = bpy.data.materials.new(name)
        self.mat.use_nodes = True
        self.tree = self.mat.node_tree
        self.tree.nodes.clear()

    def __call__(self, kind, inputs=None, out=0, **settings):
        node = self.tree.nodes.new('ShaderNode' + kind)
        for k, v in settings.items(): setattr(node, k, v)
        for k, v in (inputs or {}).items():
            socket = node.inputs[k]
            if isinstance(v, bpy.types.NodeSocket): self.tree.links.new(v, socket)
            else: socket.default_value = v
        return node.outputs[out] if len(node.outputs) else None

    def math(self, op, a, b=0.0, clamp=False):
        return self('Math', {0: a, 1: b}, operation=op, use_clamp=clamp)

    def ramp(self, value, lo, hi):  # 0 below lo, 1 above hi
        return self('MapRange', {'Value': value, 'From Min': lo, 'From Max': hi}, interpolation_type='SMOOTHSTEP')

    def mix(self, t, a, b):
        c = lambda v: v if isinstance(v, bpy.types.NodeSocket) or len(v) == 4 else (*v, 1.0)
        node = self.tree.nodes.new('ShaderNodeMix')
        node.data_type = 'RGBA'
        for i, v in ((0, t), (6, c(a)), (7, c(b))):
            if isinstance(v, bpy.types.NodeSocket): self.tree.links.new(v, node.inputs[i])
            else: node.inputs[i].default_value = v
        return node.outputs[2]

    def done(self, shader):
        self('OutputMaterial', {'Surface': shader})
        return self.mat


def pearl(name, light, dark):
    """The body: pearl above, mauve below and in the hollows, faint veins under its skin. Near
    the horns the veins are lit, each side in its crystal's colour."""
    n = Nodes(name)
    pos = n('NewGeometry')
    warp = n('TexNoise', {'Vector': pos, 'Scale': 0.35, 'Detail': 3.0}, out=1)
    at = n('VectorMath', {0: pos, 1: n('VectorMath', {0: warp, 'Scale': 2.2}, operation='SCALE')}, operation='ADD')
    stretched = n('Mapping', {'Vector': at, 'Scale': (1.0, 0.35, 1.0)})  # veins run along the gun
    veins = n.ramp(n('TexVoronoi', {'Vector': stretched, 'Scale': 0.55}, feature='DISTANCE_TO_EDGE'), 0.07, 0.0)
    cloud = n('TexNoise', {'Vector': at, 'Scale': 0.5, 'Detail': 6.0})
    edge = n('NewGeometry', out=7)  # pointiness: ridges light, hollows dark
    hollow = n('AmbientOcclusion', {'Distance': 3.5}, out=1, samples=16)
    x = n('SeparateXYZ', {0: pos})
    back = n('SeparateXYZ', {0: pos}, out=1)  # Blender's y: the game's z, backwards
    above = n('SeparateXYZ', {0: n('NewGeometry', out=1)}, out=2)  # how far a surface looks up
    shade = n.math('ADD', n.math('MULTIPLY', above, 0.30), n.math('MULTIPLY', cloud, 0.9))
    colour = n.mix(n.ramp(shade, 0.12, 0.72), dark, light)
    colour = n.mix(n.math('MULTIPLY', veins, 0.30), colour, (0.20, 0.10, 0.23))
    side = n.mix(n.ramp(x, -0.4, 0.4), CYAN, AMBER)
    colour = n.mix(n.math('MULTIPLY', veins, n.ramp(back, 7.0, -4.0)), colour, side)
    colour = n.mix(n.ramp(hollow, 0.75, 0.25), colour, (0.13, 0.07, 0.17))
    colour = n.mix(n.math('MULTIPLY', n.ramp(edge, 0.515, 0.56), 0.45), colour, (0.80, 0.75, 0.82))
    height = n.math('ADD', n.math('MULTIPLY', cloud, 0.25), n.math('MULTIPLY', veins, 0.4))
    bump = n('Bump', {'Height': height, 'Strength': 0.7, 'Distance': 0.25})
    return n.done(n('BsdfPrincipled', {'Base Color': colour, 'Roughness': 0.38, 'Normal': bump}))


def glow_seam(n, tint):  # the light under a horn's skin: a line along its inner side
    return n('Emission', {'Color': (*tint, 1.0), 'Strength': 1.0})


def horn_mat(name, tint, light, dark):
    """A horn: the body's pearl darkening towards the crystal, ringed as grown horn is, its
    veins lit by its crystal's colour near the tip."""
    n = Nodes(name)
    pos = n('NewGeometry')
    along = n('Attribute', attribute_name='along', out=2)
    wobble = n('TexNoise', {'Vector': pos, 'Scale': 0.6, 'Detail': 3.0})
    rings = n.math('SINE', n.math('ADD', n.math('MULTIPLY', along, 95.0), n.math('MULTIPLY', wobble, 7.0)))
    rings = n.ramp(rings, 0.55, 1.0)
    stretched = n('Mapping', {'Vector': pos, 'Scale': (1.0, 0.3, 1.0)})
    veins = n.ramp(n('TexVoronoi', {'Vector': stretched, 'Scale': 0.9}, feature='DISTANCE_TO_EDGE'), 0.075, 0.0)
    tip = n.ramp(along, 0.25, 1.0)
    hollow = n('AmbientOcclusion', {'Distance': 2.5}, out=1, samples=16)
    colour = n.mix(tip, light, dark)
    colour = n.mix(n.math('MULTIPLY', rings, 0.45), colour, (0.09, 0.05, 0.11))
    colour = n.mix(n.ramp(hollow, 0.7, 0.2), colour, (0.09, 0.05, 0.12))
    bump = n('Bump', {'Height': n.math('SUBTRACT', 0.0, rings), 'Strength': 0.6, 'Distance': 0.2})
    skin = n('BsdfPrincipled', {'Base Color': colour, 'Roughness': 0.35, 'Normal': bump})
    lit = n('Emission', {'Color': (*tint, 1.0), 'Strength': 1.0})
    amount = n.math('MULTIPLY', veins, n.ramp(along, 0.30, 0.95))
    return n.done(n('MixShader', {0: amount, 1: skin, 2: lit}))


def crystal_mat(name, tint):
    """A crystal lit from inside: white-hot at its heart, its colour towards the facets' edges."""
    n = Nodes(name)
    pos = n('NewGeometry')
    along = n('Attribute', attribute_name='along', out=2)
    streaks = n('TexNoise', {'Vector': n('Mapping', {'Vector': pos, 'Scale': (3.0, 0.5, 3.0)}), 'Scale': 1.0, 'Detail': 4.0})
    facing = n('VectorMath', {0: n('NewGeometry', out=1), 1: (0.35, -0.3, 0.88)}, operation='DOT_PRODUCT', out=1)
    shade = n.math('ADD', n.math('MULTIPLY', facing, 0.35), n.math('MULTIPLY', streaks, 0.9))
    shade = n.math('ADD', shade, n.math('MULTIPLY', along, 0.25))
    deep = tuple(c * 0.32 for c in tint)
    hot = tuple(0.25 * c + 0.75 for c in tint)
    colour = n.mix(n.ramp(shade, 0.15, 0.65), deep, tint)
    colour = n.mix(n.ramp(shade, 0.70, 1.15), colour, hot)
    return n.done(n('Emission', {'Color': colour, 'Strength': 1.0}))


def plain_mat(name, colour, rough=0.35):
    n = Nodes(name)
    pos = n('NewGeometry')
    noise = n('TexNoise', {'Vector': pos, 'Scale': 1.6, 'Detail': 5.0})
    hollow = n('AmbientOcclusion', {'Distance': 1.5}, out=1, samples=16)
    c = n.mix(n.ramp(noise, 0.3, 0.7), colour, tuple(min(1.0, v * 1.5 + 0.02) for v in colour))
    c = n.mix(n.ramp(hollow, 0.7, 0.2), c, (0.03, 0.02, 0.04))
    return n.done(n('BsdfPrincipled', {'Base Color': c, 'Roughness': rough}))


# ---- The two versions ----------------------------------------------------------------------

ORB_AT = (6.45, 2.5 - 5.05 * 0.85, 5.85 - 3.6 * 0.85)  # the spare cell, where the left hand holds the Phoenix's orb


def make_parts(high):
    """Every part: {name: object}. The name says its gun joint: see JOINTS."""
    r = lambda h, l: h if high else l  # rings or sides for the detailed / the game's version
    parts = {}
    # The body: its pieces fused into one skin, the hollow for the cell cut out first.
    pieces = [loft('p', c, 40, 24) for c in (SHELL, RIDGE, GRIP, GUARD, root(LEFT), root(RIGHT))]
    body = join(pieces, 'body')
    modify(body, 'REMESH', mode='VOXEL', voxel_size=0.25)  # finer leaves a slit along the ridge
    cutter = loft('cutter', [(0, 5.9, -0.8, 0.3, 0.3), (0, 5.5, 1.0, 1.9, 1.2), (0, 5.3, 3.6, 2.15, 1.45),
                             (0, 5.3, 6.6, 1.9, 1.2), (0, 5.3, 9.5, 1.5, 1.0)], 24, 24)
    b = body.modifiers.new('cut', 'BOOLEAN')
    b.operation, b.object, b.solver = 'DIFFERENCE', cutter, 'EXACT'
    select([body])
    bpy.ops.object.modifier_apply(modifier='cut')
    bpy.data.objects.remove(cutter)
    modify(body, 'REMESH', mode='VOXEL', voxel_size=0.16 if not QUICK else 0.25)
    modify(body, 'SMOOTH', factor=0.5, iterations=10)
    if not high:
        modify(body, 'DECIMATE', ratio=880 / max(1, sum(len(p.vertices) - 2 for p in body.data.polygons)), use_symmetry=True,
               symmetry_axis='X')
    body.data.polygons.foreach_set('use_smooth', [True] * len(body.data.polygons))
    parts['body'] = body
    parts['trigger'] = loft('trigger', TRIGGER, r(16, 4), r(16, 5))
    for s, side in ((LEFT, 'left'), (RIGHT, 'right')):
        parts['horn_' + side] = loft('horn_' + side, horn(s), r(48, 10), r(32, 9))
        parts['collar_' + side] = loft('collar_' + side, collar(s), r(12, 4), r(32, 10))
        parts['crystal_' + side] = loft('crystal_' + side, crystal(s), 4, 6, smooth=False)
        parts['cell_' + side] = loft('cell_' + side, lobe(s), r(24, 7), r(24, 8))
        parts['spare_' + side] = loft('spare_' + side, lobe(s, ORB_AT, 0.85), r(24, 6), r(24, 8))
    parts['band'] = loft('band', band(5.05, 3.6, 1.12), r(8, 4), r(32, 12))
    parts['spareband'] = loft('spareband', band(5.05 * 0.85, 3.6 * 0.85, 0.96, ORB_AT), r(8, 4), r(32, 12))
    return parts


# The horns could have joints of their own (35 and 36), to move in animations made for Gemini. With
# the Phoenix's they must not: its reload carries joint 35 away in the left hand.
JOINTS = {'body': 'g0_bone33', 'trigger': 'g0_bone33', 'band': 'g0_bone33', 'cell_left': 'g0_bone33', 'cell_right': 'g0_bone33',
          'horn_left': 'g0_bone33', 'crystal_left': 'g0_bone33', 'horn_right': 'g0_bone33', 'crystal_right': 'g0_bone33',
          'collar_left': 'g0_bone33', 'collar_right': 'g0_bone33',
          'spare_left': 'g1_bone37', 'spare_right': 'g1_bone37', 'spareband': 'g1_bone37'}


def swelling(p):
    """How much of a point of the gun moves with the joints that swell when a new cell goes in: 38 round the cell,
    39 the shell behind it, 35 and 36 the left and the right horn. The game's code places these four by itself each
    frame (src/main.cpp GeminiPoseGun; the Phoenix's reload would carry them away), at rest exactly with the gun."""
    x, y, z = p
    step = lambda v, lo, hi: (lambda t: t * t * (3 - 2 * t))(min(max((v - lo) / (hi - lo), 0.0), 1.0))
    held = step(y, 0.0, 3.0)                                      # the grip and the guard stay as they are: the hand is there
    horn = step(z, 3.0, 8.0) * step(z, 15.0, 10.0) * step(abs(x), 2.0, 3.6)
    cell = step(z, -6.0, 0.5) * step(z, 9.0, 4.0) * (1 - horn)
    back = step(z, -18.0, -12.0) * step(z, -1.0, -7.0)
    total = max(1.0, horn + cell + back)
    return {35 if x > 0 else 36: held * horn / total, 38: held * cell / total, 39: held * back / total}


def materials():
    light, dark = (0.56, 0.49, 0.58), (0.27, 0.19, 0.31)
    horn_light, horn_dark = (0.62, 0.55, 0.64), (0.17, 0.11, 0.20)
    left, right = crystal_mat('crystal_left', AMBER), crystal_mat('crystal_right', CYAN)
    metal = plain_mat('dark', (0.10, 0.07, 0.12))
    return {'body': pearl('pearl', light, dark), 'trigger': metal, 'band': metal, 'spareband': metal, 'collar_left': metal, 'collar_right': metal,
            'horn_left': horn_mat('horn_left', AMBER, horn_light, horn_dark),
            'horn_right': horn_mat('horn_right', CYAN, horn_light, horn_dark),
            'crystal_left': left, 'crystal_right': right, 'cell_left': left, 'cell_right': right,
            'spare_left': left, 'spare_right': right}


def lights(sun=2.2, sky=0.75):
    world = bpy.data.worlds.new('sky')
    bpy.context.scene.world = world
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs[0].default_value = (0.86, 0.90, 1.0, 1.0)
    world.node_tree.nodes['Background'].inputs[1].default_value = sky
    lamp = bpy.data.objects.new('sun', bpy.data.lights.new('sun', 'SUN'))
    lamp.data.energy, lamp.data.angle = sun, 0.9  # a very soft light from above
    lamp.rotation_euler = (math.radians(12), math.radians(8), 0)
    bpy.context.scene.collection.objects.link(lamp)


# ---- The bake --------------------------------------------------------------------------------

def unwrap(low):
    """All parts' surfaces laid out in one square. The spare cell and the loaded one share."""
    select(list(low.values()))
    bpy.ops.object.mode_set(mode='EDIT')
    bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(62), island_margin=0.006, area_weight=0.4, scale_to_bounds=False)
    bpy.ops.uv.average_islands_scale()
    bpy.ops.uv.pack_islands(margin=0.006, rotate=True)
    bpy.ops.object.mode_set(mode='OBJECT')


def fill_gaps(image):
    """Colours the space between the islands from the nearest baked texels: seen from afar the
    game reads small mip levels, where that space blends into the islands' edges."""
    texels = np.array(image.pixels[:], dtype=np.float32).reshape(TEX, TEX, 4)
    done = (texels[..., 3] > 0.5) & (texels[..., :3].sum(-1) > 0.03)  # black: a ray that met nothing
    while not done.all():
        total, count = np.zeros_like(texels), np.zeros((TEX, TEX, 1), np.float32)
        for dy, dx in ((0, 1), (0, -1), (1, 0), (-1, 0)):
            near = np.roll(done, (dy, dx), (0, 1))[..., None]
            total += np.roll(texels, (dy, dx), (0, 1)) * near
            count += near
        new = ~done & (count[..., 0] > 0)
        texels[new] = (total / np.maximum(count, 1))[new]
        done |= new
    texels[..., 3] = 1.0
    image.pixels = texels.ravel()


def bake(high, low):
    scene = bpy.context.scene
    scene.render.engine = 'CYCLES'
    scene.cycles.device = 'CPU'
    scene.cycles.samples = 12 if QUICK else 48
    scene.cycles.use_denoising = False
    image = bpy.data.images.new('gemini', TEX, TEX, alpha=True)
    image.generated_color = (0, 0, 0, 0)  # alpha 0 = nothing baked here
    target = bpy.data.materials.new('target')
    target.use_nodes = True
    node = target.node_tree.nodes.new('ShaderNodeTexImage')
    node.image = image
    target.node_tree.nodes.active = node
    first = True
    bk = scene.render.bake
    bk.use_selected_to_active, bk.cage_extrusion, bk.max_ray_distance = True, 0.6, 1.6
    bk.margin, bk.margin_type = 6, 'EXTEND'
    bk.use_pass_direct = bk.use_pass_indirect = bk.use_pass_diffuse = bk.use_pass_emit = True
    bk.use_pass_glossy = bk.use_pass_transmission = False  # highlights belong to the engine's own light
    for name, obj in low.items():  # part by part: a part's rays only meet its own detailed version
        obj.data.materials.clear()
        obj.data.materials.append(target)
        # the spare cell isn't there while the gun is held: neither shades the other
        for n, h in high.items(): h.hide_render = n.startswith('spare') != name.startswith('spare')
        for n, o in low.items(): o.hide_render = o is not obj
        select([high[name], obj], active=obj)
        bk.use_clear = first
        first = False
        bpy.ops.object.bake(type='COMBINED')
    fill_gaps(image)
    image.filepath_raw = os.path.join(OUT, 'gemini.png')
    image.file_format = 'PNG'
    image.save()
    for o in low.values(): o.hide_render = False
    return image


def game_material(image, name='tex_0D1D'):
    """The material glb2xbla.py reads: its name is the texture slot. No reflection (_e<strength>):
    with one the first-person gun came out grey, with black triangles."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    tree = m.node_tree
    tex = tree.nodes.new('ShaderNodeTexImage')
    tex.image = image
    bsdf = tree.nodes['Principled BSDF']
    bsdf.inputs['Roughness'].default_value = 0.6
    tree.links.new(tex.outputs[0], bsdf.inputs['Base Color'])
    return m


# ---- Out --------------------------------------------------------------------------------------

def export(objs, path, bones=()):   # bones: the armature that bends them (gun_kit.py skeleton)
    # The game's meshes count v upwards, glTF downwards, and glb2xbla.py copies it as it is: flipped here.
    for o in objs:
        for uv in o.data.uv_layers.active.data: uv.uv[1] = 1.0 - uv.uv[1]
    select([*objs, *bones])
    bpy.ops.export_scene.gltf(filepath=path, export_format='GLB', use_selection=True, export_yup=True,
                              export_materials='EXPORT', export_image_format='NONE')


def triangles(objs): return sum(len(p.vertices) - 2 for o in objs for p in o.data.polygons)


def pictures(objs, prefix):
    scene = bpy.context.scene
    engines = [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items]
    scene.render.engine = 'BLENDER_EEVEE' if 'BLENDER_EEVEE' in engines else 'BLENDER_EEVEE_NEXT'
    scene.view_settings.view_transform = 'Standard'
    scene.render.resolution_x, scene.render.resolution_y = 900, 640
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
    scene.collection.objects.link(cam)
    scene.camera = cam
    for o in scene.objects:
        if o.type == 'MESH': o.hide_render = o not in objs
    pts = [o.matrix_world @ Vector(c) for o in objs for c in o.bound_box]
    lo, hi = (Vector([f(p[i] for p in pts) for i in range(3)]) for f in (min, max))
    mid, size = (lo + hi) / 2, max(hi - lo)
    cam.data.clip_end = size * 20
    # the last one: about how a player sees it in first person (behind, above, to its left)
    for name, d, flat in (('side', (1, 0, 0), True), ('top', (0, 0.001, 1), True), ('front', (0.15, -1, 0.25), False),
                          ('three', (1.0, -1.1, 0.75), False), ('right', (-1.0, -0.8, 0.45), False), ('held', (0.42, 1.0, 0.62), False)):
        d = Vector(d).normalized()
        cam.data.type = 'ORTHO' if flat else 'PERSP'
        cam.data.ortho_scale = size * 1.1
        cam.location = mid + d * size * (3 if flat else 1.7)
        cam.rotation_euler = (-d).to_track_quat('-Z', 'Y').to_euler()
        scene.render.filepath = f'{prefix}_{name}.png'
        bpy.ops.render.render(write_still=True)


def main():
    os.makedirs(OUT, exist_ok=True)
    bpy.ops.wm.read_factory_settings(use_empty=True)
    lights()
    high, low = make_parts(True), make_parts(False)
    mats = materials()
    for name, o in high.items():
        o.data.materials.clear()
        o.data.materials.append(mats[name])
    unwrap(low)
    image = bake(high, low)
    for o in high.values(): bpy.data.objects.remove(o)
    look = game_material(image)
    for o in low.values():
        o.data.materials.clear()
        o.data.materials.append(look)
    print(f'[gemini] {triangles(low.values())} triangles:', {n: triangles([o]) for n, o in low.items()})
    if '--no-render' not in ARGS: pictures([o for n, o in low.items() if not n.startswith('spare')], os.path.join(OUT, 'view'))

    # Third person and pickup: the same mesh without the spare cell and the trigger, thinned
    # out, as the Phoenix's third-person model lies: muzzle along -x, up +z, 10 times larger.
    copies = []
    for name in ('body', 'horn_left', 'horn_right', 'crystal_left', 'crystal_right', 'cell_left', 'cell_right', 'band',
                 'collar_left', 'collar_right'):
        c = low[name].copy()
        c.data = c.data.copy()
        bpy.context.scene.collection.objects.link(c)
        copies.append(c)
    tp = join(copies, 'g0_bone0')
    modify(tp, 'DECIMATE', ratio=0.6)
    for v in tp.data.vertices:
        x, y, z = v.co.x, v.co.z, -v.co.y  # back to game coordinates
        # ... and into the third-person model's axes (its own x, y, z), then to Blender's
        v.co = to_blender((-z * 10.0 - 30.0, -x * 10.0 - 16.5, y * 10.0 - 18.0))
    tp.data.materials.clear()
    tp.data.materials.append(look)
    fix_normals(tp)
    print(f'[gemini] third person: {triangles([tp])} triangles')
    export([tp], os.path.join(OUT, 'gemini_tp.glb'))
    bpy.data.objects.remove(tp)

    # First person: one object for each gun joint, named as glb2xbla.py wants (g<group>_bone<joint>).
    by_joint = {}
    for name, o in low.items(): by_joint.setdefault(JOINTS[name], []).append(o)
    objs = [join(parts, joint) for joint, parts in by_joint.items()]
    sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
    import gun_kit  # (here: it borrows this file's helpers itself)
    gun = next(o for o in objs if o.name.startswith('g0'))
    export(objs, os.path.join(OUT, 'gemini_fp.glb'), [gun_kit.skeleton([(gun, 33, swelling)])])


if __name__ == '__main__': main()  # shredder_model.py borrows the helpers above
