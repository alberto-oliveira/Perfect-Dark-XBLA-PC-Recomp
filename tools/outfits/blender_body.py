# Blender (headless) renders of a body for the outfit tools (tools/outfits/README.md).
#
#   blender --background --factory-startup --python blender_body.py -- <body.glb> <out prefix>
#       Front, three-quarter, side and back views of the whole body, and a close-up of the
#       chest and neck, framed on the body's bounds (textured, studio light):
#       <prefix>_front.png, _three, _side, _back, _chest (500x800 each).
#
# glTF is y-up with the front toward +z; Blender's importer turns that into z-up with the
# front toward -y.
import bpy, sys, math, json
from mathutils import Vector
src, prefix = sys.argv[sys.argv.index('--') + 1:][:2]
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=src)
meshes = [o for o in bpy.data.objects if o.type == 'MESH' and not o.name.startswith('Icosphere')]
for o in bpy.data.objects:
    if o.type == 'MESH' and o.name.startswith('Icosphere'): o.hide_render = True
bpy.context.view_layer.update()
pts = [o.matrix_world @ Vector(c) for o in meshes for c in o.bound_box]
lo = Vector((min(p.x for p in pts), min(p.y for p in pts), min(p.z for p in pts)))
hi = Vector((max(p.x for p in pts), max(p.y for p in pts), max(p.z for p in pts)))
scene = bpy.context.scene
scene.render.engine = 'BLENDER_WORKBENCH'
scene.display.shading.light, scene.display.shading.color_type = 'STUDIO', 'TEXTURE'
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); scene.collection.objects.link(cam); scene.camera = cam
cam.data.type = 'ORTHO'
scene.render.resolution_x, scene.render.resolution_y = 500, 800
c = (lo + hi) / 2; size = (hi - lo).z * 1.05
views = [('front', 0, c, size), ('three', 40, c, size), ('side', 90, c, size), ('back', 180, c, size)]
# The chest close-up: the top eighth of the body (the collar and the knot).
top = Vector((c.x, c.y, hi.z - (hi - lo).z * 0.12))
views.append(('chest', 0, top, (hi - lo).z * 0.3))
for name, yaw, t, s in views:  # yaw: around the body (0 = in front)
    a = math.radians(yaw)
    cam.data.ortho_scale = s
    cam.location = t + Vector((math.sin(a), -math.cos(a), 0)) * 500
    cam.rotation_euler = (math.radians(90), 0, a)
    scene.render.filepath = f'{prefix}_{name}.png'
    bpy.ops.render.render(write_still=True)
