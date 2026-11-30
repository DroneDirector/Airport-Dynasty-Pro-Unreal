# Samples the painted fuselage around a few windows (3 mm grid, as seen from the side) to PNGs for the cabin blueprint.
# Output: Blueprints/Aircraft/A320-Cabin/src/patch_<side>_<s>.png + .json (extent in metres). Blender as a Python module.
import bpy, mathutils, numpy as np, json, os
from mathutils.bvhtree import BVHTree
from mathutils.geometry import barycentric_transform
from PIL import Image
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'Blueprints', 'Aircraft', 'A320-Cabin', 'src'); os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, 'Art', 'A320', 'A320.glb'))
o = bpy.data.objects['Fuselage']; me = o.data; me.calc_loop_triangles(); M = o.matrix_world
verts = [M @ v.co for v in me.vertices]; bvh = BVHTree.FromPolygons(verts, [t.vertices[:] for t in me.loop_triangles])
uvl = me.uv_layers[0].data
img = [n for n in me.materials[0].node_tree.nodes if n.type == 'TEX_IMAGE'][0].image
W, H = img.size; PX = np.array(img.pixels[:]).reshape(H, W, 4)
cuts = json.load(open(os.path.join(ROOT, 'Data', 'a320-window-cuts.json')))['windows']
for side, s in (('L', 6.6), ('L', 24.85), ('R', 24.86)):
    w = min((x for x in cuts if x['side'] == side), key=lambda x: abs(x['s'] - s)); sg = -1 if side == 'L' else 1
    yc = 5.16 - w['s']; zc = (max(p[1] for p in w['outline']) + min(p[1] for p in w['outline'])) / 2
    ys = np.arange(yc + 0.30, yc - 0.30, -0.003); zs = np.arange(zc + 0.30, zc - 0.30, -0.003)
    A = np.zeros((len(zs), len(ys), 3))
    for i, z in enumerate(zs):
        for j, y in enumerate(ys):
            loc, nor, k, d = bvh.ray_cast(mathutils.Vector((5 * sg, y, z)), mathutils.Vector((-sg, 0, 0)))
            if loc is None: continue
            t = me.loop_triangles[k]; a, b, c = [verts[v] for v in t.vertices]
            ua, ub, uc = [mathutils.Vector((*uvl[l].uv, 0)) for l in t.loops]
            uv = barycentric_transform(loc, a, b, c, ua, ub, uc)
            A[i, j] = PX[int((uv.y % 1) * H) % H, int((uv.x % 1) * W) % W, :3]
    nm = f'patch_{side}_{w["s"]:.2f}'
    Image.fromarray((np.clip(A, 0, 1) * 255).astype(np.uint8)).save(os.path.join(OUT, nm + '.png'))
    json.dump(dict(side=side, s=w['s'], y0=float(yc + 0.30), y1=float(yc - 0.30), z0=float(zc - 0.30), z1=float(zc + 0.30), outline=w['outline'], fixed=w.get('from', '')), open(os.path.join(OUT, nm + '.json'), 'w'))
    print(nm, flush=True)
