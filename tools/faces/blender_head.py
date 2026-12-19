# Blender (headless) renders for make_head.py.
#
#   blender --background --factory-startup --python blender_head.py -- front <head.glb> <out.png>
#       One orthographic front view, flat light, textured: the face detector finds the donor's
#       landmarks on it (it reads a render much better than the unwrapped texture). Writes
#       <out.png>.json with the numbers that turn a pixel back into glTF x, y.
#   blender --background --factory-startup --python blender_head.py -- preview <head.glb> <out prefix>
#       Front, three-quarter, side, back and top views (textured, studio light):
#       <prefix>_front.png, _three, _side, _back, _top.
#
# glTF is y-up with the face toward +z; Blender's importer turns that into z-up with the face
# toward -y: glTF (x, y, z) = Blender (x, -z, y).
import json
import math
import sys

import bpy
from mathutils import Vector

FRONT_SIZE = 800          # pixels
FRONT_SCALE = 22.0        # glTF units across the image (a head is about 25 tall)
CENTRE = (0.2, 152.5)     # glTF x, y at the image centre (the face of the game's heads)


def load(path):
    bpy.ops.wm.read_factory_settings(use_empty=True)
    bpy.ops.import_scene.gltf(filepath=path)
    # The importer draws bones with a mesh ("Icosphere"): not part of the head.
    for o in bpy.data.objects:
        if o.type == 'MESH' and o.name.startswith('Icosphere'):
            o.hide_render = True
    scene = bpy.context.scene
    scene.render.engine = 'BLENDER_WORKBENCH'
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam'))
    scene.collection.objects.link(cam)
    scene.camera = cam
    cam.data.type = 'ORTHO'
    return scene, cam


def front(src, out):
    scene, cam = load(src)
    scene.render.resolution_x = scene.render.resolution_y = FRONT_SIZE
    scene.display.shading.light, scene.display.shading.color_type = 'FLAT', 'TEXTURE'
    cam.data.ortho_scale = FRONT_SCALE
    cam.location = Vector((CENTRE[0], -80, CENTRE[1]))      # in front of the face, looking at it
    cam.rotation_euler = (math.radians(90), 0, 0)
    scene.render.filepath = out
    bpy.ops.render.render(write_still=True)
    json.dump({'centre': CENTRE, 'scale': FRONT_SCALE, 'size': FRONT_SIZE}, open(out + '.json', 'w'))


def preview(src, prefix):
    scene, cam = load(src)
    scene.render.resolution_x = scene.render.resolution_y = 400
    scene.display.shading.light, scene.display.shading.color_type = 'STUDIO', 'TEXTURE'
    cam.data.ortho_scale = 27
    target = Vector((0.2, -3, 154))
    # yaw: around the head (0 = in front); pitch: above it (0 = level, 90 = straight down).
    for view, yaw, pitch in (('front', 0, 0), ('three', 40, 0), ('side', 90, 0), ('back', 180, 0), ('top', 0, 70)):
        a, b = math.radians(yaw), math.radians(pitch)
        cam.location = target + Vector((math.sin(a) * math.cos(b), -math.cos(a) * math.cos(b), math.sin(b))) * 80
        cam.rotation_euler = (math.radians(90 - pitch), 0, a)
        scene.render.filepath = f'{prefix}_{view}.png'
        bpy.ops.render.render(write_still=True)


args = sys.argv[sys.argv.index('--') + 1:]
{'front': front, 'preview': preview}[args[0]](*args[1:])
