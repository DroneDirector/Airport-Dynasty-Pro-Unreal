# To-do 405 step B3 check pictures: the gap rooms' shells (F:/ADP-Export/gaprooms/gap_rooms.glb) with their doors as
# stand-ins from make_gap_rooms.doors (frame posts, head, two glass leaves or a single leaf) - a look at the openings,
# not the game's own picture.
#   blender -b --python Art/TerminalAnnex/render_gap_doors.py
import bpy, math, os, sys
from mathutils import Vector
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import make_gap_rooms as G
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath='F:/ADP-Export/gaprooms/gap_rooms.glb')
B = lambda x, y, z: Vector((-x, -z, y))                          # plan metres -> Blender (as the Piece writes them)
for m in bpy.data.materials:
    if not m.use_nodes: continue
    bs = m.node_tree.nodes.get('Principled BSDF')
    if not bs: continue
    col = {'glass': (0.6, 0.75, 0.8, 1), 'steel': (0.35, 0.37, 0.4, 1), 'chrome': (0.8, 0.8, 0.82, 1), 'terrazzo': (0.75, 0.73, 0.7, 1),
           'concrete': (0.55, 0.55, 0.53, 1), 'Wood': (0.5, 0.35, 0.2, 1), 'roof': (0.45, 0.47, 0.5, 1)}
    c = next((v for k, v in col.items() if k in m.name), (0.88, 0.87, 0.84, 1))
    bs.inputs['Base Color'].default_value = c
    if 'glass' in m.name:
        bs.inputs['Alpha'].default_value = 0.25; m.blend_method = 'BLEND' if hasattr(m, 'blend_method') else None


def mat(name, c, a=1.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; bs = m.node_tree.nodes['Principled BSDF']
    bs.inputs['Base Color'].default_value = c; bs.inputs['Alpha'].default_value = a
    if a < 1: m.blend_method = 'BLEND'
    return m


FR, GL, LF = mat('frame', (0.3, 0.32, 0.35, 1)), mat('doorglass', (0.55, 0.7, 0.75, 1), 0.3), mat('leaf', (0.8, 0.8, 0.78, 1))


def cube(c, size, m):
    bpy.ops.mesh.primitive_cube_add(size=1, location=c); o = bpy.context.object; o.scale = size; o.data.materials.append(m)


for name, (x0, x1) in G.GAPS.items():
    for d in G.doors(name):
        wall, c, w, h, y, typ, other, f = d
        if wall in 'LR':
            xw = x0 - 0.005 if wall == 'L' else x1 + 0.005
            at = lambda u, v, dep, xw=xw: B(xw + dep, y + v, c + u); sz = lambda su, sv, sd: (sd, su, sv)
        else:
            zz = G.ZB + G.LIN / 2 if wall == 'B' else G.ZG
            at = lambda u, v, dep, zz=zz: B(c + u, y + v, zz + dep); sz = lambda su, sv, sd: (su, sd, sv)
        for s in (-1, 1): cube(at(s * (w / 2 + 0.05), h / 2, 0), sz(0.1, h, 0.32), FR)
        cube(at(0, h + 0.07, 0), sz(w + 0.2, 0.14, 0.32), FR)
        if typ == 'secure': cube(at(0, h / 2, 0), sz(w - 0.04, h - 0.03, 0.05), LF)
        else:
            for s in (-1, 1): cube(at(s * w / 4, h / 2, 0), sz(w / 2 - 0.02, h - 0.04, 0.04), GL)
sc = bpy.context.scene; sc.render.engine = 'BLENDER_EEVEE_NEXT' if 'BLENDER_EEVEE_NEXT' in [e.identifier for e in bpy.types.RenderSettings.bl_rna.properties['engine'].enum_items] else 'BLENDER_EEVEE'
sc.render.resolution_x, sc.render.resolution_y = 1600, 900
w = bpy.data.worlds.new('w'); w.use_nodes = True; w.node_tree.nodes['Background'].inputs[1].default_value = 1.2; sc.world = w
bpy.ops.object.light_add(type='SUN', rotation=(math.radians(50), 0, math.radians(30))); bpy.context.object.data.energy = 3
cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
cam.data.lens = 18
# (to-do 405 last step: "new" - the ramp badge door in N1's right wall from inside, and gate 5's closed stair hole; for
#  that one the old terminal export F:/ADP-Export/terminal.glb comes in round it with its stair S-G1 taken out)
SHOTS = (('N1', (G.GAPS['N1'][0] + 10.5, 1.7, 81.6), (G.GAPS['N1'][0] + 0.5, 1.6, 73.0)),
         ('N7', (328.6, 2.0, 92.0), (328.6, 2.2, 79.0)))
if 'new' in sys.argv:
    x1 = G.GAPS['N1'][1]
    SHOTS = (('rampdoor-N1', (x1 - 6.5, 1.7, 79.8), (x1, 1.3, 75.6)),)
    if 'slab' in sys.argv:
        bpy.ops.import_scene.gltf(filepath='F:/ADP-Export/terminal.glb')
        gone = [o for o in bpy.data.objects if o.name.split('.')[0] == 'S-G1' and o.parent and o.parent.name.split('.')[0] == 'F1-GATE-5']
        kill = set()
        for o in gone: kill.add(o); kill.update(o.children_recursive)
        print('SLAB: S-G1 objects out', len(kill))
        for o in kill: bpy.data.objects.remove(o)
        SHOTS = (('slab-closed', (-37.5, 7.9, 77.5), (-42.9, 6.0, 74.5)), ('slab-closed-below', (-37.5, 1.7, 76.0), (-42.9, 5.36, 75.0)))
for name, eye, look in SHOTS:
    for o in list(bpy.data.objects):
        if o.type == 'LIGHT' and o.name.startswith('lamp_'): bpy.data.objects.remove(o)
    if name in ('N1', 'rampdoor-N1'):           # the room's own ceiling light
        bpy.ops.object.light_add(type='AREA', location=B(G.GAPS['N1'][0] + 6, 5.2, 75)); L = bpy.context.object
        L.name = 'lamp_in'; L.data.energy = 4000; L.data.size = 8
    cam.location = B(*eye); cam.rotation_euler = (B(*look) - B(*eye)).to_track_quat('-Z', 'Y').to_euler()
    sc.render.filepath = 'F:/ADP-Export/gaprooms/build-doors-%s.png' % name
    bpy.ops.render.render(write_still=True); print('RENDER', name, sc.render.filepath)
