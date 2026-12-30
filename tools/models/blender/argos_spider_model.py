# The spider that the Argos R1 launches, made from scratch in Blender (headless). make_argos.py runs this.
#
#   blender --background --factory-startup --python argos_spider_model.py -- <out dir> [--quick] [--shape | --textured] [--review <version>]
#
# The design: dataDyne. A low, smooth, dark shell in two parts, a head and an abdomen, on eight thin steel legs
# with two joints each; in the head one large camera eye behind a ring, with two lids. No game model holds it: the game
# code draws it (src/main.cpp ArgosDrawSpider) and moves its legs and lids, so it is made in five loose parts, which
# make_argos.py writes to src/pd_argos_mesh.h:
#   shell    head and abdomen, from the middle of the body: x = left, y = up, z = ahead, in the game's units
#   lens     the eye's glass, about its own middle, looking along +z
#   lid      the upper lid (the lower one is the same, turned): about the eye's middle, closed
#   thigh    from the hip to the knee, along +z from 0 to 1 long (the code stretches it), its outer side up (+y)
#   shin     from the knee to the foot, the same
# argos_model.py puts the same spider, folded, into the launcher.
import json
import math
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import bpy
import numpy as np
import gun_kit as gun
import shredder_model as sh
from dart_model import revolve
from gun_kit import loft
from mathutils import Matrix, Vector
from shredder_model import Gun, rings

EYE = (0.0, 0.6, 11.4)          # the middle of the lens (src/pd_argos.h kEyeAt)
EYE_WIDE = 3.3                  # its radius
GAP = 1.3                       # a ball of light at each knee joins the legs' two parts, which end this far from its middle (pd_argos.h kKneeGap).
                                # In the game it is light that the code draws; here, and in the launcher, a ball stands for it.
LIFT = 0.04                     # what black becomes in the picture (0 to 1)
PARTS = ('shell', 'lens', 'lid', 'thigh', 'shin')


def dome(steps, sides, middle, deep, front=1.0, back=1.0):
    """A shell of level cuts: steps = [(y, half as wide), ...]; `deep`: how much longer than wide it is, ahead of its
    middle by `front` and behind it by `back`."""
    out = []
    for y, r in steps:
        cut = []
        for i in range(sides):
            a = 2 * math.pi * (i + 0.5) / sides
            c, s = math.cos(a), math.sin(a)
            e = 0.80       # a little squarer than a circle
            x, z = math.copysign(abs(c) ** e, c), math.copysign(abs(s) ** e, s)
            cut.append((x * r, middle[0] + y, middle[1] + z * r * deep * (front if z > 0 else back)))
        out.append(cut)
    return rings(out)


def spider(g, part=lambda name: name):
    """The five parts, each at its own origin. `part`: what each is called in the Gun `g`."""
    r = lambda h, l: h if g.high else l
    shell = part('shell')
    # The rounded pieces have the same shape in the high and the low version: so the plates meet them on the same line in
    # both, and the picture has no jagged edges or dark chips there.
    # The abdomen: a drop that narrows to the back, with a raised plate along its spine.
    g.add(shell, 'gunmetal', dome([(-3.2, 4.2), (-2.0, 6.6), (-0.3, 7.4), (2.4, 6.3), (4.9, 2.9)], 16, (0.4, -5.4), 1.0, 0.95, 1.35), 0)
    spine = [(-15.2, 0.7, 0.4, 2.2, 0.3), (-12.0, 1.7, 1.0, 4.6, 0.6), (-7.0, 2.3, 2.0, 6.5, 0.8), (-2.5, 2.1, 2.0, 6.3, 0.8), (0.2, 1.3, 1.4, 5.0, 0.5)]
    g.add(shell, 'alloy', loft(*spine), 0.22)
    for z in (-11.0, -7.6, -4.2): g.detail(shell, 'gap', gun.seam, spine, z, 0.28)
    # The head: lower and flatter, a brow over the eye.
    g.add(shell, 'gunmetal', dome([(-2.8, 3.9), (-1.6, 5.4), (0.0, 5.8), (1.6, 5.2), (3.2, 3.0)], 16, (0.4, 5.0), 1.0, 1.05, 1.0), 0)
    brow = [(1.5, 1.4, 2.2, 4.2, 0.5), (6.0, 2.6, 2.6, 4.9, 0.8), (10.6, 2.5, 3.0, 4.9, 0.7), (12.6, 1.4, 3.6, 4.5, 0.35)]
    g.add(shell, 'alloy', loft(*brow), 0.2)
    # The eye's socket: a steel ring, and a dark funnel behind the glass.
    at = (EYE[0], EYE[1], 0.0)
    w = EYE_WIDE
    socket = [(8.0, w + 0.5), (10.9, w + 0.9), (11.9, w + 0.7), (12.1, w + 0.2), (11.4, w), (10.6, w - 0.5)]
    g.add(shell, 'ring', revolve([socket[k] for k in (0, 1, 3, 5)], 16, at, closed=False), 0)
    # The lens: a glass ball's front.
    bulge = [(0.0, w), (0.5, w * 0.93), (1.1, w * 0.68), (1.45, w * 0.34), (1.55, 0.03)]
    g.add(part('lens'), 'lens', revolve(bulge if g.high else [bulge[k] for k in (0, 1, 2, 4)], r(48, 12), (0, 0, 0), closed=False), 0)
    # The upper lid: a quarter of a ball that lies on the glass. Both closed leave a thin slit.
    def lid(k, lift):
        out = []
        for j in range(r(12, 3) + 1):
            up = math.radians(4 + 80 * j / r(12, 3)) * k
            out.append([((w + lift) * math.sin(math.radians(t)) * math.cos(up), (w + lift) * math.sin(up), 0.55 * (w + lift) * math.cos(math.radians(t)) * math.cos(up) + 0.1)
                        for t in [-90 + 180 * i / r(24, 6) for i in range(r(24, 6) + 1)]])
        return out
    verts = [p for row in lid(1.0, 0.25) for p in row]
    n = r(24, 6) + 1
    faces = [(a * n + i, a * n + i + 1, (a + 1) * n + i + 1, (a + 1) * n + i) for a in range(r(12, 3)) for i in range(n - 1)]
    g.add(part('lid'), 'gunmetal', facing_out(sh.make_object(verts, faces)), 0)
    # The legs, 10 units long here (the code stretches them to what they need).
    def beam(steps, bevel): return rings([[(x, y, z) for x, y in ((a, -b), (a, b * 0.4), (a * 0.45, b), (-a * 0.45, b), (-a, b * 0.4), (-a, -b))] if g.high else
                                          [(a, -b, z), (a, b * 0.7, z), (-a, b * 0.7, z), (-a, -b, z)] for z, a, b in steps])
    g.add(part('thigh'), 'gunmetal', beam([(0.0, 0.8, 0.8), (1.6, 1.25, 1.35), (7.5, 0.95, 1.05), (10.4, 0.8, 0.9)] if g.high else [(0.0, 1.0, 1.0), (1.8, 1.25, 1.35), (10.4, 0.8, 0.9)], 0), 0.15)
    g.add(part('shin'), 'steel', beam([(-0.4, 0.75, 0.85), (1.2, 0.85, 1.0), (4.5, 0.55, 0.65), (10.0, 0.12, 0.15)] if g.high else [(-0.4, 0.85, 1.0), (10.0, 0.14, 0.17)], 0), 0.08)
    return g


def facing_out(obj):
    """A sheet's faces, turned away from the eye's middle."""
    if sum((p.center.normalized()).dot(p.normal) for p in obj.data.polygons) < 0: obj.data.flip_normals()
    return obj


def leg_at(i, stands, body, folded=False, walk=None):
    """Where a leg's hip, knee and foot are (src/pd_argos.h LegAt; `folded`: as it lies in the launcher)."""
    side, row = (1 if i < 4 else -1), i % 4
    hip = Vector((side * 4.6, body, (8.3, 2.9, -2.6, -7.9)[row]))
    if folded:      # tucked in: the knees beside the shell, the feet under it
        knee = Vector((side * 8.4, body + 2.6, hip.z * 1.30))
        foot = Vector((side * 4.4, body - 3.6, hip.z * 0.85))
        return hip, knee, foot
    foot = Vector((side * (16.0, 20.0, 20.0, 16.0)[row], 0.0, (17.0, 6.0, -7.0, -18.0)[row]))
    if walk is not None:    # running: four feet on the ground, four in the air
        t = (walk + (0.5 if (row + (0 if i < 4 else 1)) % 2 else 0.0)) % 1.0
        foot.z += (1 - 4 * t if t < 0.5 else 4 * (t - 0.5) - 1) * 5.5
        foot.y = 5.0 * math.sin((t - 0.5) * 2 * math.pi) if t >= 0.5 else 0.0
    knee = (hip + foot) * 0.5 + Vector((side * 2.0, 0, 0))
    knee.y = hip.y + 3.0 + 6.0 * stands
    return hip, knee, foot


def bone(a, b, up):
    """From a part made along z, 10 long, to its place from a to b."""
    z = (b - a)
    x = up.cross(z).normalized()
    y = z.cross(x).normalized()
    m = Matrix((x, y, z / 10.0)).transposed().to_4x4()
    m.translation = a
    return m


def places(stands=1.0, folded=False, lids=1.0, walk=None):
    """Where each part of a spider in this pose goes: {part: [matrix, ...]}, and the middles of the balls at its knees."""
    body = 4.0 + 7.0 * stands
    middle = Vector((0.0, body, 0.0))
    spots = {'shell': [Matrix.Translation(middle)], 'lens': [Matrix.Translation(middle + Vector(EYE))], 'lid': [], 'thigh': [], 'shin': []}
    knees = []
    for turn in (0, 180):
        spots['lid'].append(Matrix.Translation(middle + Vector(EYE)) @ Matrix.Rotation(math.radians(turn), 4, 'Z') @ Matrix.Rotation(math.radians(-62 * lids), 4, 'X'))
    for i in range(8):
        hip, knee, foot = leg_at(i, stands, body - 1.4, folded, walk)
        up = Vector((0, 1, 0)) if not folded else Vector((1 if i < 4 else -1, 0.3, 0))
        a, b = (hip - knee).normalized() * GAP, (foot - knee).normalized() * GAP
        spots['thigh'].append(bone(hip, knee + a, up))
        spots['shin'].append(bone(knee + b, foot, up))
        knees.append(knee)
    return spots, knees


def assembled(high, stands=1.0, folded=False, lids=1.0, name=lambda n: n, scale=1.0, at=(0, 0, 0), walk=None):
    """A whole spider as pieces [(part, material, object), ...]: `lids` 1 = open, 0 = closed."""
    out = []
    place = Matrix.Translation(Vector(at)) @ Matrix.Scale(scale, 4)
    spots, knees = places(stands, folded, lids, walk)
    for knee in knees:
        ball = revolve([(-1.45, 0.05), (-1.0, 1.05), (0.0, 1.45), (1.0, 1.05), (1.45, 0.05)], 24 if high else 8, tuple(knee), closed=False)
        out.append((name('ball'), 'ball', gun.place(ball, place)))
    for part, matrices in spots.items():
        for m in matrices:
            g = spider(Gun(high))
            for p, material, o in g.pieces:
                if p != part:
                    bpy.data.objects.remove(o)
                    continue
                gun.place(o, place @ m)
                if m.determinant() < 0: o.data.flip_normals()
                out.append((name(part), material, o))
    return out


def glass():
    """The eye: the game code gives it its colour, so here it is only bright, and darker towards its rim."""
    n = sh.Nodes('lens')
    side = n('SeparateXYZ', {'Vector': n('NewGeometry', out=1)}, out=1)       # Blender's -y is ahead
    c = n.mix(n.ramp(n.math('MULTIPLY', side, -1.0), 0.45, 1.0), (0.10, 0.10, 0.10), (0.85, 0.85, 0.85))
    return n.done(n('Emission', {'Color': c, 'Strength': 1.0}))


def showroom(tree, way):
    """What the spider's metal mirrors in the direction `way` (a socket), as a value: a dark room with a pale ceiling, and to
    each side a long lamp that runs from its front to its back, as cars are photographed. They draw a streak along each side
    of the shell and of the legs. The same left and right."""
    def node(kind, *values, **settings):
        n = tree.nodes.new('ShaderNode' + kind)
        for k, v in settings.items(): setattr(n, k, v)
        for i, v in enumerate(values):
            if hasattr(v, 'node'): tree.links.new(v, n.inputs[i])
            elif v is not None: n.inputs[i].default_value = v
        return n
    math_ = lambda op, a, b=0.0: node('Math', a, b, operation=op).outputs[0]
    step = lambda v, a, b: node('MapRange', v, a, b, 0.0, 1.0, interpolation_type='SMOOTHSTEP').outputs[0]     # 0 at a, 1 at b
    split = node('SeparateXYZ', way)
    side, ahead, up = math_('ABSOLUTE', split.outputs[0]), split.outputs[1], split.outputs[2]
    between = lambda v, a, b, soft: math_('MULTIPLY', step(v, a - soft, a + soft), step(v, b + soft, b - soft))
    lamp = math_('MULTIPLY', between(side, 0.36, 0.56, 0.035), step(up, 0.30, 0.45))
    thin = math_('MULTIPLY', between(side, 0.64, 0.69, 0.02), step(up, 0.30, 0.45))
    window = math_('MULTIPLY', between(ahead, 0.50, 0.68, 0.04), step(side, 0.42, 0.30))         # one more behind it, across
    ceiling = math_('MULTIPLY', step(up, 0.1, 1.0), 0.42)
    floor = math_('MULTIPLY', step(up, -0.15, -0.8), 0.16)      # what the ground throws back
    total = math_('ADD', math_('ADD', ceiling, floor), 0.05)
    for light, strength in ((lamp, 3.2), (thin, 1.6), (window, 1.8)): total = math_('ADD', total, math_('MULTIPLY', light, strength))
    return total


def showroom_world():
    world = bpy.data.worlds.new('showroom')
    bpy.context.scene.world = world
    world.use_nodes = True
    tree = world.node_tree
    tree.nodes.clear()
    background, out = tree.nodes.new('ShaderNodeBackground'), tree.nodes.new('ShaderNodeOutputWorld')
    tree.links.new(showroom(tree, tree.nodes.new('ShaderNodeTexCoord').outputs['Generated']), background.inputs[1])
    background.inputs[0].default_value = (0.95, 0.98, 1.0, 1.0)
    tree.links.new(background.outputs[0], out.inputs[0])


# The spider's own metals: dark polished gunmetal with lighter plates (the user's choice, after trying a bright steel shell in
# the game). (colour, roughness, edges)
METALS = {'gunmetal': ((0.135, 0.142, 0.165), 0.17, (0.60, 0.65, 0.72)), 'alloy': ((0.30, 0.32, 0.36), 0.14, (0.80, 0.85, 0.92)),
          'ring': ((0.34, 0.36, 0.40), 0.20, (0.80, 0.85, 0.92)), 'steel': ((0.52, 0.54, 0.58), 0.16, (0.95, 0.97, 1.0))}


def metals():
    m = materials()
    m.update({name: gun.clean('spider ' + name, *how) for name, how in METALS.items()})
    return m


def materials():
    return {'gunmetal': gun.clean('gunmetal', (0.020, 0.021, 0.024), 0.20, (0.30, 0.32, 0.36), metallic=0.0),
            'alloy': gun.clean('alloy', (0.085, 0.090, 0.100), 0.18, (0.55, 0.60, 0.66)),
            'ring': gun.clean('ring', (0.160, 0.170, 0.190), 0.28, (0.55, 0.60, 0.66)),     # around the eye: steel would be white there
            'steel': gun.clean('steel', (0.33, 0.34, 0.36), 0.18, (0.85, 0.88, 0.92)),
            'lens': glass(),
            'gap': sh.flat('gap', (0.004, 0.004, 0.005)), 'ball': gun.shine_of('ball', (1.0, 0.30, 0.22))}


gun.SHAPE_COLOURS.update({'gunmetal': (0.045, 0.047, 0.053), 'alloy': (0.15, 0.16, 0.18), 'steel': (0.42, 0.44, 0.47), 'ring': (0.24, 0.25, 0.27), 'lens': (0.9, 0.06, 0.03), 'ball': (1.0, 0.12, 0.06)})


POSES = (('asleep', dict(stands=0.0, lids=0.15)), ('awake', dict(stands=0.5)), ('running', dict(stands=1.0, walk=0.1)), ('crouching', dict(stands=0.0)),
         ('folded', dict(stands=0.0, folded=True, lids=0.0)))


def shape():
    """--shape: the game's version in plain colours, once in each pose; with --review <version> also a file for the user."""
    class Shown:
        pieces = []
    bpy.ops.wm.read_factory_settings(use_empty=True)
    for k, (pose, how) in enumerate(POSES):
        Shown.pieces += assembled(False, name=lambda n: f'{pose} {n}', at=(100 - 50 * k, 0, 0), **how)
    gun.shape_pictures('spider', lambda high: Shown, (), None)
    if '--review' in gun.ARGS:
        gun.eye_picture(((0, 70, 170), 40, (0, -0.36, -1), (0, 1, 0)), os.path.join(gun.OUT, 'shape_eye.png'))
        gun.review_file(f'spider_shape_v{gun.ARGS[gun.ARGS.index("--review") + 1]}', None)


def shown_as_in_the_game(name, image, tint):
    """The picture as it is, times a colour: the game draws the spider without any light of its own."""
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    nodes, links = m.node_tree.nodes, m.node_tree.links
    nodes.clear()
    glow, end = nodes.new('ShaderNodeEmission'), nodes.new('ShaderNodeOutputMaterial')
    links.new(glow.outputs[0], end.inputs[0])
    if not image:
        glow.inputs[0].default_value = (*tint, 1)
        return m
    texture, mix = nodes.new('ShaderNodeTexImage'), nodes.new('ShaderNodeVectorMath')
    texture.image = image
    mix.operation = 'MULTIPLY'
    mix.inputs[1].default_value = tint
    links.new(texture.outputs[0], mix.inputs[0])
    links.new(mix.outputs[0], glow.inputs[0])
    return m


def textured():
    """--textured --review <version>: the spider exactly as the game has it (spider.json, spider.png), in four poses."""
    parts = json.load(open(os.path.join(gun.OUT, 'spider.json')))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    scene = bpy.context.scene
    scene.view_settings.view_transform = 'Standard'     # the colours as they are in the picture
    image = bpy.data.images.load(os.path.join(gun.OUT, 'spider.png'))
    image.pack()
    metal = shown_as_in_the_game('spider metal', image, (0.88,) * 3)     # (in a well-lit room)
    red, green = (1.0, 0.16, 0.10), (0.24, 1.0, 0.29)
    for k, (pose, how, tint) in enumerate((('awake', dict(stands=0.5), red), ('running', dict(stands=1.0, walk=0.1), green),
                                           ('asleep', dict(stands=0.0, lids=0.15), red), ('crouching', dict(stands=0.0), green))):
        eye, ball = shown_as_in_the_game(pose + ' eye', image, tint), shown_as_in_the_game(pose + ' light', None, tint)
        spots, knees = places(**how)
        shift = gun.to_blender((25 - 50 * (k % 2), 0, 25 - 52 * (k // 2)))
        for part, matrices in spots.items():
            verts, faces, uvs = [], [], []
            for m in matrices:
                for face in parts[part]:
                    corners = [c for i, c in enumerate(face) if c not in face[:i]]
                    faces.append(range(len(verts), len(verts) + len(corners)))
                    verts += [gun.to_blender(m @ Vector(c[:3])) + shift for c in corners]
                    uvs += [c[3:] for c in corners]
            mesh = bpy.data.meshes.new(f'{pose} {part}')
            mesh.from_pydata(verts, [], faces)
            layer = mesh.uv_layers.new()
            for i, uv in enumerate(uvs): layer.data[i].uv = uv
            mesh.materials.append(eye if part == 'lens' else metal)
            scene.collection.objects.link(bpy.data.objects.new(mesh.name, mesh))
        for knee in knees:
            bpy.ops.mesh.primitive_uv_sphere_add(segments=12, ring_count=8, radius=1.45, location=gun.to_blender(knee) + shift)
            bpy.context.object.name = f'{pose} light'
            bpy.context.object.data.materials.append(ball)
    world = bpy.data.worlds.new('room')
    world.use_nodes = True
    world.node_tree.nodes['Background'].inputs[0].default_value = (0.012, 0.035, 0.036, 1)
    scene.world = world
    scene.camera = bpy.data.objects.new('camera', bpy.data.cameras.new('camera'))
    scene.collection.objects.link(scene.camera)
    gun.eye_picture(((0, 105, 150), 34, (0, -0.60, -0.82), (0, 1, 0)), os.path.join(gun.OUT, 'textured.png'))
    gun.review_file(f'spider_textures_v{gun.ARGS[gun.ARGS.index("--review") + 1]}', None)


# Where each part lies for the bake: apart, so that none throws a shadow on another.
APART = {'shell': (0, 0, 0), 'lens': (30, 0, 0), 'lid': (45, 0, 0), 'thigh': (60, 0, 0), 'shin': (70, 0, 0)}
# How much of the picture each gets.
DETAIL = {'shell': 1.0, 'lens': 0.6, 'lid': 1.0, 'thigh': 1.5, 'shin': 1.3}


def bake():
    """spider.png, and spider.json with each part's faces: {part: [[[x, y, z, u, v] for each corner], ...]}."""
    bpy.ops.wm.read_factory_settings(use_empty=True)
    showroom_world()
    guns = [spider(Gun(high)) for high in (True, False)]
    # Each piece of the shell is baked alone, as 'shell 1', 'shell 2'... (a seam goes with its plate). Together, the
    # surfaces inside one another are black, and from afar, where the game reads small versions of the picture, that
    # black spreads into what is seen.
    owner = lambda name: name.split()[0]
    for g in guns:
        count, named = 0, []
        for part, material, o in g.pieces:
            for v in o.data.vertices: v.co += gun.to_blender(APART[part])
            if part == 'shell':
                count += material != 'gap'
                part = f'shell {count}'
            named.append((part, material, o))
        g.pieces = named
    names = {part for part, _, _ in guns[1].pieces}
    sh.JOINT, sh.DETAIL, sh.OUT = {n: n for n in names}, {n: DETAIL[owner(n)] for n in names if owner(n) in DETAIL}, gun.OUT
    high, low = sh.by_part(guns[0], metals()), sh.by_part(guns[1])
    sh.RIGHT, sh.MARGIN = 1.0, 0.012      # it is seen from all sides; and the small versions of the picture mustn't mix its islands
    sh.CAGE = {n: 0.08 for n in names if owner(n) == 'shell'}
    sh.unwrap(low)
    sh.TEX = 256 if sh.QUICK else 1024
    image = sh.bake(high, low, 'spider')
    # The darkest tones a little lighter: near black, the undersides would spread too.
    texels = np.array(image.pixels[:], dtype=np.float32).reshape(-1, 4)
    texels[:, :3] = LIFT + texels[:, :3] * (1.0 - LIFT)
    image.pixels = texels.ravel()
    image.save()
    out = {part: [] for part in PARTS}
    for name, o in low.items():
        part = owner(name)
        uv, faces = o.data.uv_layers.active.data, []
        for p in o.data.polygons:
            corners = []
            for k in p.loop_indices:
                v = o.data.vertices[o.data.loops[k].vertex_index].co
                at = Vector((v.x, v.z, -v.y)) - Vector(APART[part])
                corners.append([round(x, 3) for x in at] + [round(x, 4) for x in uv[k].uv])
            # A face of more than four corners goes in pieces.
            for k in range(1, len(corners) - 1, 2): faces.append([corners[0], *corners[k:k + 3]])
        out[part] += faces
        print(f'[spider] {name}: {len(faces)} faces')
    json.dump(out, open(os.path.join(gun.OUT, 'spider.json'), 'w'))
    for o in high.values(): bpy.data.objects.remove(o)
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(gun.OUT, 'spider.blend'))


if __name__ == '__main__':
    os.makedirs(gun.OUT, exist_ok=True)
    shape() if '--shape' in gun.ARGS else textured() if '--textured' in gun.ARGS else bake()
