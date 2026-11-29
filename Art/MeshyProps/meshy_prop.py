# The owner's Meshy props (to-do 389-392, owner 2026-11-29): loaded at real size and reduced ONLY where nobody notices.
# Owner: "every round part or every curved part keeps its shape ... cut on the vertices, polygons, faces in areas that are
# not noticeable, but only if need be"; Nanite and Lumen (the import does Nanite; Lumen lights every opaque mesh).
# How: Blender's collapse (quadric error: it removes faces first where the surface is flat). The result is measured against the original: the ratio is the smallest one whose surface stays within 0.5 mm almost
# everywhere (99.9 %) and within 1.5 mm at most - otherwise the next, gentler ratio is taken, up to no reduction at all.
# Every Meshy OBJ: Y up, front toward +Z (after Blender's import: front toward -Y), normalised to 1.903 m tall.
import bpy, bmesh, glob, math
import numpy as np
from mathutils import Matrix, Vector
from mathutils.bvhtree import BVHTree

TOL_P999, TOL_MAX = 0.0004, 0.0015         # (0.4 mm almost everywhere, 1.5 mm at a single point: the kiosk had one stray point 1.2 mm off at every ratio)


def V(o):
    n = len(o.data.vertices); v = np.zeros(n * 3); o.data.vertices.foreach_get('co', v); return v.reshape(-1, 3)


def only(o):
    for x in bpy.context.scene.objects: x.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active = o


def load(src_glob, height, front='-x', centre_from_below=None):
    """imports the OBJ, joins it, scales it to `height` m, turns its front to `front` (-x or +y), its feet on z 0 and its
    middle on x, y 0 (centre_from_below: the middle taken from the parts under that height, e.g. a chair's 5-star base)"""
    f = glob.glob(src_glob)[0]
    before = set(bpy.context.scene.objects)
    bpy.ops.import_scene.obj(filepath=f)
    new = [o for o in bpy.context.scene.objects if o not in before and o.type == 'MESH']
    o = new[0]
    if len(new) > 1:
        for x in bpy.context.scene.objects: x.select_set(x in new)
        bpy.context.view_layer.objects.active = o; bpy.ops.object.join()
    only(o); bpy.ops.object.transform_apply(location=True, rotation=True, scale=True)
    v = V(o); lo, hi = v.min(0), v.max(0)
    s = height / (hi[2] - lo[2])
    turn = {'-x': -math.pi / 2, '+y': math.pi, '-y': 0.0}[front]          # (the import's front is -y)
    o.data.transform(Matrix.Rotation(turn, 4, 'Z') @ Matrix.Scale(s, 4))
    v = V(o); lo = v.min(0); hi = v.max(0)
    sel = v[v[:, 2] < lo[2] + centre_from_below] if centre_from_below else v
    c = (sel.min(0) + sel.max(0)) / 2
    o.data.transform(Matrix.Translation((-c[0], -c[1], -lo[2])))
    o.data.update()
    return o


def curved_mask(o, deg=6.0):
    """True for vertices whose faces bend more than `deg` (kept exactly); flat and gently curved areas False"""
    bm = bmesh.new(); bm.from_mesh(o.data); bm.verts.ensure_lookup_table(); bm.normal_update()
    lim = math.cos(math.radians(deg)); m = np.zeros(len(bm.verts), bool)
    for e in bm.edges:
        if len(e.link_faces) != 2: m[e.verts[0].index] = m[e.verts[1].index] = True; continue   # (open edges, seams)
        if e.link_faces[0].normal.dot(e.link_faces[1].normal) < lim: m[e.verts[0].index] = m[e.verts[1].index] = True
    bm.free(); return m


def deviation(orig_bvh, orig_v, o):
    """how far the reduced surface lies from the original: original vertices' distances to the reduced mesh"""
    bm = bmesh.new(); bm.from_mesh(o.data); t = BVHTree.FromBMesh(bm); bm.free()
    idx = np.random.default_rng(1).choice(len(orig_v), min(60000, len(orig_v)), replace=False)
    d = np.array([t.find_nearest(Vector(orig_v[i]))[3] for i in idx])
    return float(np.percentile(d, 99.9)), float(d.max())


_KEEP_W = None
def keep_weight():
    """which weight the collapse leaves alone (Blender reads the group one way or the other): tried on a test sphere"""
    global _KEEP_W
    if _KEEP_W is None:
        bpy.ops.mesh.primitive_ico_sphere_add(subdivisions=5); t = bpy.context.object; g = t.vertex_groups.new(name='keep')
        g.add([p.index for p in t.data.vertices if p.co.z > 0], 1.0, 'REPLACE')
        md = t.modifiers.new('d', 'DECIMATE'); md.ratio = 0.2; md.vertex_group = 'keep'; md.vertex_group_factor = 10.0
        bpy.ops.object.modifier_apply(modifier='d')
        up = sum(1 for p in t.data.vertices if p.co.z > 0.05); dn = sum(1 for p in t.data.vertices if p.co.z < -0.05)
        _KEEP_W = 1.0 if up > dn else 0.0
        print('DECIMATE: weight %.0f keeps faces (%d up, %d down)' % (_KEEP_W, up, dn))
        bpy.data.objects.remove(t, do_unlink=True)
    return _KEEP_W


def reduce(o, ratios=(0.15, 0.2, 0.3, 0.45, 0.65)):
    """the smallest ratio that keeps the shape (see the top); returns (faces before, after, p99.9 mm, max mm).
    (Measured on the trash can 11-29: Blender's plain collapse already keeps every round part - 15 % of the faces stayed
    within 0.26 mm (99.9 %) and 0.59 mm at most. A vertex group holding 'curved' vertices did worse: on a dense Meshy
    mesh almost every edge reads as curved, and seams moved by 1-2 cm)"""
    n0 = len(o.data.polygons); orig = o.data.copy(); ov = V(o)
    for r in ratios:
        o.data = orig.copy(); only(o)
        md = o.modifiers.new('d', 'DECIMATE'); md.ratio = r; md.use_collapse_triangulate = True
        bpy.ops.object.modifier_apply(modifier='d')
        p999, mx = deviation(None, ov, o)
        print('REDUCE', o.name, 'ratio', r, 'faces', n0, '->', len(o.data.polygons), 'off by p99.9 %.2f mm, max %.2f mm' % (p999 * 1000, mx * 1000))
        if p999 <= TOL_P999 and mx <= TOL_MAX: return n0, len(o.data.polygons), p999 * 1000, mx * 1000
    o.data = orig                                                   # (nothing kept the shape: the original, untouched)
    return n0, n0, 0.0, 0.0


def finish(o, rough=0.6):
    """smooth shading with crisp edges, the Meshy texture's material kept (roughness set, never an empty slot)"""
    for p in o.data.polygons: p.use_smooth = True
    o.data.use_auto_smooth = True; o.data.auto_smooth_angle = math.radians(35)
    for m in o.data.materials:
        assert m is not None
        b = m.node_tree.nodes.get('Principled BSDF')
        if b: b.inputs['Roughness'].default_value = rough; b.inputs['Specular'].default_value = 0.4
    return o
