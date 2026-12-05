# Cuts the A320's cabin windows through the FlightGear fuselage skin, exactly on the painted windows of its texture
# (outlines traced by Tools/trace_a320_windows.py into Data/a320-window-cuts.json), and adds what makes them real windows:
#   WindowSeals      an 8 mm dark rubber seal on every cut edge, 35 mm into the hole (the cabin's window reveal meets it)
#   WindowPanesOuter the outer pane, set 10 mm into the hole, clear glass
# Input: the untouched model (Art/A320/Backup/A320-before-cabin-2026-11-30.glb by default); output Art/A320/A320.glb.
# FlightGear's plain cabin lining moves out of Static-Elements into its own part CabinShellFG (kept, not deleted).
# Nothing else in the model changes (same parts, names and places). Blender as a Python module (bpy):
#   python Tools/cut_a320_windows.py [--in <glb>] [--out <glb>] [--blend]
# #region ── Setup ──
import bpy, bmesh, json, math, os, sys
import numpy as np
from mathutils import Vector
from mathutils.bvhtree import BVHTree
from shapely.geometry import Polygon as SPoly, LinearRing, Point
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
arg = lambda k, d: sys.argv[sys.argv.index(k) + 1] if k in sys.argv else d
SRC = arg('--in', os.path.join(ROOT, 'Art', 'A320', 'Backup', 'A320-before-cabin-2026-11-30.glb'))
DST = arg('--out', os.path.join(ROOT, 'Art', 'A320', 'A320.glb'))
SEAL_W, SEAL_DEPTH, PANE_IN, N_PTS = 0.008, 0.035, 0.010, 96
bpy.ops.wm.read_factory_settings(use_empty=True)
bpy.ops.import_scene.gltf(filepath=SRC)
FUS = bpy.data.objects['Fuselage']
CUTS = json.load(open(os.path.join(ROOT, 'Data', 'a320-window-cuts.json')))['windows']
# #endregion

# #region ── Outlines: even, smooth, on the skin ──
def even_outline(pts, n=N_PTS):
    """The traced outline as n evenly spaced points, lightly smoothed (Chaikin), counter-clockwise in (y, z)."""
    ring = LinearRing(pts)
    for _ in range(2):
        p = np.array(ring.coords[:-1]); q = np.roll(p, -1, 0)
        p = np.array([v for a, b in zip(p, q) for v in (0.75 * a + 0.25 * b, 0.25 * a + 0.75 * b)])
        ring = LinearRing(p)
    L = ring.length
    out = np.array([ring.interpolate(L * i / n).coords[0] for i in range(n)])
    if SPoly(out).exterior.is_ccw is False: out = out[::-1]
    return out
me0 = FUS.data; me0.calc_loop_triangles(); MW = FUS.matrix_world
_V = [MW @ v.co for v in me0.vertices]
BVH = BVHTree.FromPolygons(_V, [t.vertices[:] for t in me0.loop_triangles])
def on_skin(y, z, side, off=0.0):
    loc, nor, i, d = BVH.ray_cast(Vector((5 * side, y, z)), Vector((-side, 0, 0)))
    if loc is None: return None
    n = Vector((side, 0, 0)) if nor is None else (nor if nor.x * side > 0 else -nor)
    return loc + n * off, n
# #endregion

# #region ── The cutters (one prism per window: through the skin and FlightGear's inner skin 17 cm in) ──
def cutter_mesh(name, items):
    bm = bmesh.new()
    for side, ol in items:
        top, bot = [], []
        for y, z in ol:
            p, n = on_skin(y, z, side)
            top.append(bm.verts.new(p + Vector((side * 0.10, 0, 0)))); bot.append(bm.verts.new(p - Vector((side * 0.30, 0, 0))))
        k = len(ol)
        bm.faces.new(top if side > 0 else top[::-1]); bm.faces.new(bot[::-1] if side > 0 else bot)
        for i in range(k):
            j = (i + 1) % k
            f = [top[i], top[j], bot[j], bot[i]]
            bm.faces.new(f if side < 0 else f[::-1])
    me = bpy.data.meshes.new(name); bm.normal_update(); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); return o
OUT = {}
for w in CUTS:
    side = -1 if w['side'] == 'L' else 1
    OUT.setdefault(side, []).append((side, even_outline(w['outline'])))
cutter = cutter_mesh('WindowCutters', OUT[-1] + OUT[1])
mod = FUS.modifiers.new('cut', 'BOOLEAN'); mod.operation = 'DIFFERENCE'; mod.object = cutter; mod.solver = 'EXACT'
mod.use_hole_tolerant = True; mod.use_self = False
bpy.context.view_layer.objects.active = FUS; FUS.select_set(True)
before = len(FUS.data.polygons)
bpy.ops.object.modifier_apply(modifier='cut')
# the exact boolean reads the open skin as a solid and closes each hole with the cutter's walls and end caps: those faces
# (all corners on or inside a window outline, seen from the side) are removed, so each window is a clean hole through both skins
from shapely.prepared import prep
OUTL = {side: [(prep(SPoly(ol).buffer(0.0015)), SPoly(ol)) for _, ol in OUT[side]] for side in OUT}
bm = bmesh.new(); bm.from_mesh(FUS.data); Mf = FUS.matrix_world; gone = []
for f in bm.faces:
    c = Mf @ f.calc_center_median(); side = -1 if c.x < 0 else 1
    if c.z < 3.6 or c.z > 5.4 or abs(c.x) < 1.55: continue
    # every corner on or inside one outline: a cutter wall or cap. (A large skin face can have its middle over a window
    # while reaching far past it - testing only the middle took away a strip of real skin above the windows.)
    pts = [Point((Mf @ v.co).y, (Mf @ v.co).z) for v in f.verts]
    if any(all(pp.contains(q) for q in pts) for pp, _ in OUTL[side]): gone.append(f)
bmesh.ops.delete(bm, geom=gone, context='FACES'); bm.to_mesh(FUS.data); bm.free()
print('fuselage faces', before, '->', len(FUS.data.polygons), '(cutter walls and caps removed:', len(gone), ')', flush=True)
bpy.data.objects.remove(cutter, do_unlink=True)
# #endregion

# #region ── Seals and outer panes ──
def mat(name, rgb, rough, metal=0.0, alpha=1.0, trans=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True; b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*rgb, 1); b.inputs['Roughness'].default_value = rough; b.inputs['Metallic'].default_value = metal
    try: b.inputs['Specular IOR Level'].default_value = 0.25 if rough > 0.5 else 0.5
    except Exception: pass
    if alpha < 1:
        b.inputs['Alpha'].default_value = alpha
        try: m.blend_method = 'BLEND'
        except Exception: pass
    return m
M_SEAL = mat('A320_WindowSeal', (0.03, 0.031, 0.033), 0.88)
M_PANE = mat('A320_WindowPane', (0.55, 0.62, 0.66), 0.03, alpha=0.18)
bs, bp = bmesh.new(), bmesh.new()
uvs = bs.loops.layers.uv.new('UVMap'); uvp = bp.loops.layers.uv.new('UVMap')
for side in (-1, 1):
    for _, ol in OUT[side]:
        poly = SPoly(ol); k = len(ol)
        # unit normals of the outline in the side plane (outward from the window's middle)
        nn = []
        for i in range(k):
            a, b = ol[i - 1], ol[(i + 1) % k]; t = np.array(b) - np.array(a); n2 = np.array([t[1], -t[0]]); n2 /= np.linalg.norm(n2) + 1e-9
            if not poly.contains(Point(*(np.array(ol[i]) - n2 * 0.002))): n2 = -n2
            nn.append(n2)
        outer, edge, deep = [], [], []
        for (y, z), n2 in zip(ol, nn):
            yo, zo = y + n2[0] * SEAL_W, z + n2[1] * SEAL_W
            po, no = on_skin(yo, zo, side, 0.0015); pe, ne = on_skin(y, z, side, 0.0015)
            outer.append(bs.verts.new(po)); edge.append(bs.verts.new(pe))
            deep.append(bs.verts.new(pe - ne * SEAL_DEPTH))
        for i in range(k):
            j = (i + 1) % k
            for ring in ((outer[i], outer[j], edge[j], edge[i]), (edge[i], edge[j], deep[j], deep[i])):
                f = bs.faces.new(ring[::-1] if side < 0 else ring)   # lip faces out of the aircraft, wall faces the window's middle
                for l in f.loops: l[uvs].uv = (0.5, 0.5)
        # outer pane: a flat sheet 12 mm in, just inside the seal wall
        cs = [on_skin(y - n2[0] * 0.003, z - n2[1] * 0.003, side, 0.0) for (y, z), n2 in zip(ol, nn)]
        # both faces of the pane (2 mm apart), so the glass shows from outside and from the cabin
        for d_, flip in ((PANE_IN, side < 0), (PANE_IN + 0.002, side > 0)):
            pv = [bp.verts.new(p - n * d_) for p, n in cs]
            f = bp.faces.new(pv if flip else pv[::-1])
            for l in f.loops: l[uvp].uv = (l.vert.co.y * 2, l.vert.co.z * 2)
def finish(bm, name, m, solid=0.0):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5); bm.normal_update()
    if solid:
        # a real thickness, so the rubber is a closed body: no side of it is ever hidden (the game draws one side of a face)
        bmesh.ops.solidify(bm, geom=bm.faces[:], thickness=solid); bm.normal_update()
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for p in me.polygons: p.use_smooth = True
    me.materials.append(m); o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); return o
finish(bs, 'WindowSeals', M_SEAL, solid=0.003); finish(bp, 'WindowPanesOuter', M_PANE)
# #endregion

# #region ── The FlightGear model's own plain cabin shell goes to its own part ──
# FlightGear's Static-Elements holds a plain cabin lining (floor, walls, ceiling) that would block the new windows; its
# faces inside the cabin (cockpit wall to aft bulkhead, above the floor line, inside the skin) move to a part of their
# own, CabinShellFG, so the game shows it only when the new cabin is not there. Nothing is deleted.
st = bpy.data.objects['Static-Elements']; bm = bmesh.new(); bm.from_mesh(st.data); Mw = st.matrix_world
cab = []
for f in bm.faces:
    c = Mw @ f.calc_center_median()
    if -25.90 < c.y < 1.60 and c.z > 3.30 and math.hypot(c.x, c.z - 3.98) < 1.965: cab.append(f)
bm.faces.index_update(); ids = {f.index for f in cab}
bm2 = bm.copy(); bm2.faces.ensure_lookup_table()
bmesh.ops.delete(bm, geom=cab, context='FACES')
bmesh.ops.delete(bm2, geom=[f for f in bm2.faces if f.index not in ids], context='FACES')
bm.to_mesh(st.data); bm.free()
me2 = bpy.data.meshes.new('CabinShellFG'); bm2.to_mesh(me2); bm2.free()
for m in st.data.materials: me2.materials.append(m)
sh = bpy.data.objects.new('CabinShellFG', me2); sh.matrix_world = st.matrix_world; bpy.context.scene.collection.objects.link(sh)
print('FlightGear cabin shell faces moved:', len(ids), flush=True)
# FlightGear's fuselage also has an inner skin about 17 cm inside the outer one (inside the new cabin wall): its faces in
# the cabin, away from the door frames, join CabinShellFG too
bm = bmesh.new(); bm.from_mesh(FUS.data); Mf = FUS.matrix_world; inner = []
DOORS = ((4.30, 5.75), (28.95, 30.35))
for f in bm.faces:
    c = Mf @ f.calc_center_median(); s_ = 5.16 - c.y; zc = 3.98 + (s_ - 9.16) * 0.0042
    if not (3.30 < s_ < 31.05 and c.z > 3.35 and math.hypot(c.x, c.z - zc) < 1.93): continue   # door frames too: the cabin's door surrounds take over
    # measured against the real outer skin at that spot (the uncut model, met from outside): its middle 40 mm or more
    # inside it, and either every corner 25 mm inside or the face not looking outward (outer skin always looks outward
    # with its corners on the surface, so it always stays). A fixed distance fails towards the tail, where the outer skin itself narrows to 1.93 m and
    # less, and a face's middle sags inward on big faces. Door-frame faces (in the two door zones) go when they don't
    # look outward
    rad = Vector((c.x, 0, c.z - zc)).normalized(); nw = (Mf.to_3x3() @ f.normal).normalized()
    ax = Vector((0, c.y, zc)); h_ = BVH.ray_cast(ax + rad * 3.0, -rad, 3.0)[0]
    r_out = (h_ - ax).length if h_ is not None else 1.93
    rmax = max(math.hypot((Mf @ v.co).x, (Mf @ v.co).z - zc) for v in f.verts)
    in_door = any(a < s_ < b for a, b in DOORS)
    rmid = math.hypot(c.x, c.z - zc)
    if (rmid < r_out - 0.04 and (rmax < r_out - 0.025 or nw.dot(rad) < 0.6)) or (in_door and nw.dot(rad) < 0.6): inner.append(f)
bm.faces.index_update(); iid = {f.index for f in inner}
bm3 = bm.copy(); bm3.faces.ensure_lookup_table()
bmesh.ops.delete(bm, geom=inner, context='FACES'); bm.to_mesh(FUS.data); bm.free()
bmesh.ops.delete(bm3, geom=[f for f in bm3.faces if f.index not in iid], context='FACES')
tmp = bpy.data.meshes.new('tmp'); bm3.to_mesh(tmp); bm3.free()
for m in FUS.data.materials: tmp.materials.append(m)
t_o = bpy.data.objects.new('tmpInner', tmp); t_o.matrix_world = FUS.matrix_world; bpy.context.scene.collection.objects.link(t_o)
for x in bpy.context.selected_objects: x.select_set(False)
sh.select_set(True); t_o.select_set(True); bpy.context.view_layer.objects.active = sh; bpy.ops.object.join()
print('FlightGear inner skin faces moved:', len(iid), flush=True)
# #endregion

# #region ── Save ──
if '--blend' in sys.argv: bpy.ops.wm.save_as_mainfile(filepath=os.path.splitext(DST)[0] + '-cut.blend')
bpy.ops.export_scene.gltf(filepath=DST, export_format='GLB', export_apply=False, export_yup=True)
print('saved', DST, os.path.getsize(DST))
# every node at the origin (owner 12-05: the hinge parts' origins sat on their hinges; Unreal keeps each mesh in its node's
# frame and the game places node-named parts at the identity - the nose gear stood in pieces): Tools/bake_glb_nodes.py
import subprocess
print(subprocess.run(['python', os.path.join(ROOT, 'Tools', 'bake_glb_nodes.py'), DST, DST], capture_output=True, text=True).stdout.strip())
# #endregion
