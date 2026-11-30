# The A320 cabin's economy seat triple: an Airbus-style slimline triple, our own model made here in Blender, nothing
# bought or copied (blueprint: Blueprints/Aircraft/A320-Cabin/A320-Cabin-5-Seat.png).
#   1.571 m triple: three 0.457 m (18 in) seats, four 0.05 m armrests; cushion top 0.455 m with a waterfall front edge,
#   backrest top 1.13 m reclined 12 deg, lumbar bulge, headrest with a light cover and soft wings; back shell with tray
#   table + latch and a seat pocket; four aluminium spreaders carry the two cross tubes, the pans, the backs and the
#   armrest pivots; two legs on floor-track fittings, baggage bar; life-vest pouches; lap belts with buckles; recline
#   buttons. Every part touches the next (checked below: parts not joined to the floor through others must be 0).
# Axes like the aircraft (Blender import of Art/A320/A320.glb): +y the way a seated person faces (forward), x across
# the triple (a left-hand triple: wall at -x, aisle at +x), z up; metres; origin on the floor under the triple's middle,
# on the seat-back line (the row's station in Data/a320-cabin.json). The right-hand triple is the mirror (x -> -x).
# Out: Art/A320/Cabin/a320seat.glb (objects A320SeatTripleL, A320SeatTripleR; one mesh each, several materials).
#   python Tools/make_a320_seat.py [--render]
# #region ── Setup ──
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, 'Art', 'A320', 'Cabin'); os.makedirs(ART, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = np.random.default_rng(320)
# #endregion

# #region ── Textures (our own, made here) ──
N = 512
yy, xx = np.mgrid[0:N, 0:N] / N
def blur(a, n=1):
    for _ in range(n): a = (a + np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)) / 5
    return a
def save_img(name, rgb, nonc=False):
    im = bpy.data.images.new(name, N, N, alpha=False)
    px = np.ones((N, N, 4), np.float32); px[..., :3] = np.clip(rgb, 0, 1)
    im.pixels = px.ravel(); im.filepath_raw = os.path.join(ART, name + '.png'); im.file_format = 'PNG'; im.save()
    if nonc: im.colorspace_settings.name = 'Non-Color'
    return im
def normal_from(h, k):
    gy, gx = np.gradient(h); n = np.dstack((-gx * k, -gy * k, np.ones_like(h))); n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5
def fabric(name, base, fleck):
    h = 0.5 + 0.25 * np.sin(xx * math.pi * 2 * 128) * np.sin(yy * math.pi * 2 * 128) + 0.25 * blur(rng.random((N, N)), 1)
    tw = (((xx + yy) * 64) % 1 < 0.5).astype(float) * 0.15                       # a fine twill
    col = np.array(base)[None, None, :] * (0.85 + 0.25 * h[..., None] + tw[..., None] * 0.4)
    sp = blur(rng.random((N, N)), 1) > 0.62
    col = np.where(sp[..., None], col * 0.7 + np.array(fleck)[None, None, :] * 0.3, col)
    return save_img(name, col), save_img(name + '_N', normal_from(h + tw, 5.0), True)
def plain(name, base, grain, k=2.0, streak=False):
    g = blur(rng.random((N, N)), 2)
    if streak: g = 0.6 * blur(np.repeat(rng.random((N, 1)), N, 1), 1) + 0.4 * g
    return save_img(name, np.array(base)[None, None, :] * (1 - grain + 2 * grain * g[..., None])), save_img(name + '_N', normal_from(g, k), True)
def leather(name, base):
    g = blur(rng.random((N, N)), 3); c = blur((rng.random((N, N)) > 0.985).astype(float), 2)
    h = g * 0.6 - c * 0.8
    return save_img(name, np.array(base)[None, None, :] * (0.92 + 0.16 * g[..., None])), save_img(name + '_N', normal_from(h, 6.0), True)
def webbing(name, base):
    h = (np.sin(yy * math.pi * 2 * 160) * 0.5 + 0.5) * 0.7 + 0.3 * (np.sin(xx * math.pi * 2 * 40) * 0.5 + 0.5)
    return save_img(name, np.array(base)[None, None, :] * (0.8 + 0.3 * h[..., None])), save_img(name + '_N', normal_from(h, 3.0), True)
T_FAB = fabric('T_A320Seat_Fabric', (0.055, 0.075, 0.14), (0.25, 0.32, 0.45))
T_HEAD = leather('T_A320Seat_Headrest', (0.50, 0.53, 0.57))
T_SHELL = plain('T_A320Seat_Shell', (0.62, 0.62, 0.61), 0.03, 1.2)
T_DARK = plain('T_A320Seat_DarkPlastic', (0.05, 0.055, 0.06), 0.05, 2.0)
T_ALU = plain('T_A320Seat_Aluminium', (0.70, 0.72, 0.74), 0.06, 1.5, True)
T_WEB = webbing('T_A320Seat_Belt', (0.08, 0.085, 0.09))
T_POUCH = fabric('T_A320Seat_Pocket', (0.07, 0.08, 0.10), (0.14, 0.15, 0.18))
def mat(name, tex, metal, rough, nstr=0.6):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']
    ti = nt.nodes.new('ShaderNodeTexImage'); ti.image = tex[0]; nt.links.new(ti.outputs['Color'], b.inputs['Base Color'])
    tn = nt.nodes.new('ShaderNodeTexImage'); tn.image = tex[1]
    nm = nt.nodes.new('ShaderNodeNormalMap'); nm.inputs['Strength'].default_value = nstr
    nt.links.new(tn.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
    b.inputs['Metallic'].default_value = metal; b.inputs['Roughness'].default_value = rough
    return m
M_FAB = mat('A320Seat_Fabric', T_FAB, 0, 0.92)
M_HEAD = mat('A320Seat_HeadrestCover', T_HEAD, 0, 0.55, 0.15)
M_SHELL = mat('A320Seat_Shell', T_SHELL, 0, 0.42, 0.08)
M_DARK = mat('A320Seat_DarkPlastic', T_DARK, 0, 0.5)
M_ALU = mat('A320Seat_Aluminium', T_ALU, 1, 0.32)
M_WEB = mat('A320Seat_Belt', T_WEB, 0, 0.8)
M_POUCH = mat('A320Seat_Pocket', T_POUCH, 0, 0.9)
# #endregion

# #region ── Helpers ──
ALL = []
def link(name, bm):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o); return o
def apply_mods(o):
    bpy.context.view_layer.objects.active = o; o.select_set(True)
    for md in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=md.name)
    o.select_set(False)
def box_uv(o, scale=4.0):
    me = o.data
    if not me.uv_layers: me.uv_layers.new(name='UVMap')
    uv = me.uv_layers.active.data
    for p in me.polygons:
        n = p.normal; ax = max(range(3), key=lambda i: abs(n[i]))
        for li in p.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co
            u, v = [(c.y, c.z), (c.x, c.z), (c.x, c.y)][ax]
            uv[li].uv = (u * scale, v * scale)
def finish(o, m, smooth=50):
    o.data.materials.clear(); o.data.materials.append(m)
    for p in o.data.polygons: p.use_smooth = True
    try: o.data.set_sharp_from_angle(angle=math.radians(smooth))
    except Exception: pass
    box_uv(o); ALL.append(o); return o
def ss(e0, e1, t):
    t = min(max((t - e0) / (e1 - e0), 0.0), 1.0); return t * t * (3 - 2 * t)
def rblock(name, c, s, r, m, cuts=6, segs=3, sub=1, deform=None, smooth=50):
    """A rounded block (centre c, size s, edge radius r), quads; deform(co, u, v, w) with u, v, w in -1..1 across it."""
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    bmesh.ops.subdivide_edges(bm, edges=bm.edges[:], cuts=cuts, use_grid_fill=True)
    for v in bm.verts: v.co = Vector((c[0] + v.co.x * s[0], c[1] + v.co.y * s[1], c[2] + v.co.z * s[2]))
    o = link(name, bm)
    if r > 0:
        md = o.modifiers.new('b', 'BEVEL'); md.width = r; md.segments = segs; md.limit_method = 'ANGLE'; md.angle_limit = math.radians(30)
    if sub: md = o.modifiers.new('s', 'SUBSURF'); md.levels = sub; md.render_levels = sub
    apply_mods(o)
    if deform:
        for v in o.data.vertices:
            u, vv, w = ((v.co.x - c[0]) / (s[0] / 2), (v.co.y - c[1]) / (s[1] / 2), (v.co.z - c[2]) / (s[2] / 2))
            v.co = deform(Vector(v.co), u, vv, w)
    return finish(o, m, smooth)
def cyl(name, c, r, depth, axis, m, verts=24, bevel=0.0):
    bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=verts, radius1=r, radius2=r, depth=depth)
    rot = {'x': Matrix.Rotation(math.pi / 2, 4, 'Y'), 'y': Matrix.Rotation(math.pi / 2, 4, 'X'), 'z': Matrix.Identity(4)}[axis]
    bmesh.ops.transform(bm, matrix=Matrix.Translation(Vector(c)) @ rot, verts=bm.verts)
    o = link(name, bm)
    if bevel: md = o.modifiers.new('b', 'BEVEL'); md.width = bevel; md.segments = 2; md.limit_method = 'ANGLE'; apply_mods(o)
    return finish(o, m, 40)
def to_mesh(o, m, smooth=40):
    for x in bpy.context.selected_objects: x.select_set(False)
    bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.convert(target='MESH')
    o = bpy.context.view_layer.objects.active; o.select_set(False); return finish(o, m, smooth)
def tube(name, pts, r, m, res=10, flat=0.0):
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '3D'; cu.bevel_depth = r; cu.bevel_resolution = 3 if not flat else 1; cu.use_fill_caps = True; cu.resolution_u = res
    if flat: cu.extrude = flat; cu.twist_mode = 'Z_UP'
    sp = cu.splines.new('BEZIER'); sp.bezier_points.add(len(pts) - 1)
    for p, q in zip(sp.bezier_points, pts): p.co = q; p.handle_left_type = p.handle_right_type = 'AUTO'
    o = bpy.data.objects.new(name, cu); bpy.context.scene.collection.objects.link(o); return to_mesh(o, m)
def profile(name, outer, holes, thick, bevel, m, x, rnd=0.012):
    """A flat cast part in the y-z plane at x: outline (y, z) with its corners rounded (radius rnd) and round holes
    [(y, z, r)], thickness along x, edges bevelled."""
    from shapely.geometry import Polygon as SP, Point as SPt
    g = SP(outer).buffer(rnd, join_style=1).buffer(-2 * rnd, join_style=1).buffer(rnd, join_style=1)
    for hy, hz, hr in holes: g = g.difference(SPt(hy, hz).buffer(hr, 16))
    cu = bpy.data.curves.new(name, 'CURVE'); cu.dimensions = '2D'; cu.fill_mode = 'BOTH'
    cu.extrude = thick / 2 - bevel; cu.bevel_depth = bevel; cu.bevel_resolution = 2
    for loop in [list(g.exterior.coords)[:-1]] + [list(h.coords)[:-1] for h in g.interiors]:
        sp = cu.splines.new('POLY'); sp.points.add(len(loop) - 1); sp.use_cyclic_u = True
        for p, q in zip(sp.points, loop): p.co = (q[0], q[1], 0, 1)
    o = bpy.data.objects.new(name, cu); bpy.context.scene.collection.objects.link(o)
    o = to_mesh(o, m, 35)
    for v in o.data.vertices: v.co = Vector((x + v.co.z, v.co.x, v.co.y))
    return o
def rot_about(o, pivot, ang_x):
    R = Matrix.Translation(Vector(pivot)) @ Matrix.Rotation(ang_x, 4, 'X') @ Matrix.Translation(-Vector(pivot))
    o.data.transform(R); return o
# #endregion

# #region ── Dimensions ──
SEAT_W, ARM_W = 0.457, 0.05
SEATS = [-(SEAT_W + ARM_W), 0.0, SEAT_W + ARM_W]                     # seat middles (window seat at -x)
ARMS = [-1.5 * (SEAT_W + ARM_W), -0.5 * (SEAT_W + ARM_W), 0.5 * (SEAT_W + ARM_W), 1.5 * (SEAT_W + ARM_W)]
HALF = ARMS[-1] + ARM_W / 2                                         # 0.786: the triple's half width
CUSH_BACK, CUSH_FRONT, CUSH_TOP = 0.03, 0.47, 0.455
TUBE_Z, TUBE_Y = 0.30, (0.09, 0.37)
PIVOT = (0.0, 0.035, 0.46)                                          # the back's pivot line (y, z) on the spreaders
RECLINE = math.radians(12)
LEG_X = (-0.40, 0.40)
# #endregion

# #region ── Cushions, backs, headrests ──
def cushion_deform(co, u, v, w):
    top = ss(-1.0, 1.0, w)
    co.z += top * (0.008 * (1 - u * u) + 0.012 * ss(0.55, 0.95, abs(u)) - 0.006 * ss(0.3, 1.0, -v))   # crown, side bolsters
    fr = ss(0.55, 1.0, v)                                            # waterfall front edge rolls down
    co.z -= fr * fr * 0.024 * (0.4 + 0.6 * top); co.y += fr * 0.004 * (1 - top)
    return co
def back_deform(co, u, v, w):
    front = ss(-1.0, 1.0, v)                                         # 1 on the face you lean on
    lum = math.exp(-((w + 0.35) / 0.35) ** 2)                        # lumbar bulge low on the back
    co.y += front * (0.018 * lum + 0.010 * ss(0.6, 0.95, abs(u)) - 0.006 * (1 - u * u) * ss(-0.1, 0.6, w))
    co.y -= (w + 1) * 0.004                                          # a gentle backward curve with height
    return co
def head_deform(co, u, v, w):
    front = ss(-1.0, 1.0, v); co.y += front * 0.020 * ss(0.45, 1.0, abs(u)); co.y -= front * 0.004 * (1 - w * w)   # soft wings
    return co
for k, xc in enumerate(SEATS):
    sd = 'ABC'[k]
    rblock(f'Cushion_{sd}', (xc, (CUSH_BACK + CUSH_FRONT) / 2, CUSH_TOP - 0.038), (SEAT_W - 0.004, CUSH_FRONT - CUSH_BACK, 0.076), 0.026, M_FAB, cuts=10, segs=4, deform=cushion_deform)
    rblock(f'Pan_{sd}', (xc, (CUSH_BACK + CUSH_FRONT) / 2 - 0.01, CUSH_TOP - 0.084), (SEAT_W + 0.002, CUSH_FRONT - CUSH_BACK - 0.03, 0.018), 0.006, M_SHELL, cuts=2, segs=2, sub=0)
    rblock(f'VestPouch_{sd}', (xc, 0.26, CUSH_TOP - 0.112), (0.30, 0.16, 0.040), 0.010, M_DARK, cuts=2, segs=3, sub=1)
    # backrest: cushion, shell, headrest, tray table, pocket - built upright, then reclined about the pivot
    parts = [
        rblock(f'BackCushion_{sd}', (xc, 0.012, 0.79), (SEAT_W - 0.012, 0.070, 0.62), 0.026, M_FAB, cuts=10, segs=4, deform=back_deform),
        rblock(f'BackShell_{sd}', (xc, -0.034, 0.79), (SEAT_W + 0.004, 0.030, 0.68), 0.012, M_SHELL, cuts=6, segs=3, sub=1),
        rblock(f'Headrest_{sd}', (xc, 0.026, 1.035), (SEAT_W - 0.03, 0.074, 0.205), 0.036, M_HEAD, cuts=8, segs=5, deform=head_deform),
        rblock(f'Tray_{sd}', (xc, -0.052, 0.93), (0.40, 0.012, 0.25), 0.006, M_SHELL, cuts=2, segs=3, sub=0),
        rblock(f'TrayLatch_{sd}', (xc, -0.055, 1.066), (0.05, 0.012, 0.018), 0.004, M_DARK, cuts=1, segs=2, sub=0),
        rblock(f'Pocket_{sd}', (xc, -0.055, 0.68), (0.36, 0.014, 0.17), 0.006, M_POUCH, cuts=4, segs=3, sub=1),
        rblock(f'PocketBand_{sd}', (xc, -0.061, 0.762), (0.362, 0.010, 0.016), 0.004, M_DARK, cuts=2, segs=2, sub=0),
        rblock(f'BackHinge_{sd}', (xc, 0.0, 0.475), (SEAT_W - 0.02, 0.07, 0.045), 0.010, M_DARK, cuts=2, segs=2, sub=0),
    ]
    for o in parts: rot_about(o, (0, PIVOT[1], PIVOT[2]), RECLINE)
    # lap belt: a strap from each side's anchor at the cushion's back, meeting at a buckle on the cushion
    for s in (-1, 1):
        tube(f'Belt_{sd}{"lr"[s > 0]}', [Vector((xc + s * 0.215, CUSH_BACK + 0.012, CUSH_TOP - 0.02)), Vector((xc + s * 0.17, 0.09, CUSH_TOP + 0.010)),
                                          Vector((xc + s * 0.06, 0.20, CUSH_TOP + 0.012))], 0.0015, M_WEB, flat=0.022)
    rblock(f'Buckle_{sd}', (xc, 0.205, CUSH_TOP + 0.014), (0.10, 0.045, 0.010), 0.004, M_ALU, cuts=1, segs=2, sub=0)
# #endregion

# #region ── Armrests, spreaders, tubes, legs ──
for i, xa in enumerate(ARMS):
    def arm_deform(co, u, v, w):
        co.z += ss(0.0, 1.0, w) * 0.004 * (1 - u * u)              # a soft padded top
        return co
    rblock(f'Armrest_{i}', (xa, 0.215, 0.640), (ARM_W, 0.36, 0.045), 0.016, M_DARK if i in (1, 2) else M_SHELL, cuts=6, segs=3, deform=arm_deform)
    rblock(f'ArmPad_{i}', (xa, 0.23, 0.6655), (ARM_W - 0.008, 0.30, 0.010), 0.004, M_DARK, cuts=4, segs=2, sub=1)
    cyl(f'ArmPivot_{i}', (xa, 0.055, 0.615), 0.022, ARM_W + 0.012, 'x', M_ALU, 20, 0.003)
    if i in (1, 2, 3):
        cyl(f'ReclineButton_{i}', (xa - 0.026 if i < 3 else xa - 0.026, 0.36, 0.652), 0.007, 0.010, 'x', M_ALU, 16)
    # spreader: carries both tubes, the pans and the armrest pivot (a cast plate with lightening holes)
    profile(f'Spreader_{i}', [(0.055, TUBE_Z - 0.035), (TUBE_Y[1] + 0.04, TUBE_Z - 0.035), (TUBE_Y[1] + 0.045, CUSH_TOP - 0.093),
                              (0.095, CUSH_TOP - 0.093), (0.092, 0.615), (0.072, 0.648), (0.038, 0.648), (0.018, 0.615), (0.018, TUBE_Z - 0.01)],
            [(0.205, 0.318, 0.030), (0.305, 0.318, 0.024)], 0.012, 0.003, M_ALU, xa, rnd=0.006)
for j, y in enumerate(TUBE_Y):
    cyl(f'CrossTube_{j}', (0.0, y, TUBE_Z), 0.022, 2 * HALF - 0.01, 'x', M_ALU, 28)
for k, xl in enumerate(LEG_X):
    profile(f'Leg_{k}', [(TUBE_Y[0] - 0.03, TUBE_Z + 0.02), (TUBE_Y[1] + 0.03, TUBE_Z + 0.02), (TUBE_Y[1] + 0.055, 0.02), (TUBE_Y[1] + 0.02, 0.012),
                         (0.20, 0.13), (TUBE_Y[0] - 0.02, 0.012), (TUBE_Y[0] - 0.12, 0.012), (TUBE_Y[0] - 0.14, 0.03)],
            [(0.24, 0.22, 0.045), (0.11, 0.20, 0.030)], 0.020, 0.004, M_ALU, xl)
    for y0 in (TUBE_Y[0] - 0.12, TUBE_Y[1] + 0.035):
        rblock(f'TrackFitting_{k}_{y0:.2f}', (xl, y0 + 0.03, 0.009), (0.034, 0.10, 0.018), 0.004, M_ALU, cuts=2, segs=2, sub=0)
cyl('BaggageBar', (0.0, TUBE_Y[1] + 0.043, 0.10), 0.010, 2 * HALF - 0.12, 'x', M_ALU, 18)
# #endregion

# #region ── Check: every part is joined to the floor through the others ──
def connected_check(objs, tol=0.004):
    trees = {}
    for o in objs:
        me = o.data; me.calc_loop_triangles()
        trees[o.name] = (BVHTree.FromPolygons([v.co for v in me.vertices], [t.vertices[:] for t in me.loop_triangles]), [v.co.copy() for v in me.vertices])
    names = list(trees); adj = {n: set() for n in names}
    for a in names:
        ta, va = trees[a]
        for b in names:
            if a >= b: continue
            tb, vb = trees[b]
            if ta.overlap(tb): adj[a].add(b); adj[b].add(a); continue
            vs = va if len(va) < len(vb) else vb; tt = tb if vs is va else ta
            for v in vs[::max(1, len(vs) // 400)]:
                hit = tt.find_nearest(v, tol)
                if hit[0] is not None: adj[a].add(b); adj[b].add(a); break
    seen = {n for n in names if n.startswith('TrackFitting')}; todo = list(seen)
    while todo:
        n = todo.pop()
        for m in adj[n]:
            if m not in seen: seen.add(m); todo.append(m)
    loose = [n for n in names if n not in seen]
    return loose
LOOSE = connected_check(ALL)
print('parts', len(ALL), '- not joined to the floor:', len(LOOSE), LOOSE, flush=True)
# #endregion

# #region ── One mesh per triple, the mirror for the right side, export ──
for o in bpy.context.selected_objects: o.select_set(False)
for o in ALL: o.select_set(True)
bpy.context.view_layer.objects.active = ALL[0]; bpy.ops.object.join()
L = bpy.context.view_layer.objects.active; L.name = L.data.name = 'A320SeatTripleL'
R = L.copy(); R.data = L.data.copy(); R.name = R.data.name = 'A320SeatTripleR'; bpy.context.scene.collection.objects.link(R)
R.data.transform(Matrix.Scale(-1, 4, Vector((1, 0, 0)))); R.data.flip_normals()
R.location.x = 2.2                                                  # beside it in the file; the cabin places each one
tris = sum(len(p.vertices) - 2 for p in L.data.polygons)
print('triple triangles', tris, flush=True)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(ART, 'a320seat.blend'))
R.location.x = 0.0
bpy.ops.export_scene.gltf(filepath=os.path.join(ART, 'a320seat.glb'), export_format='GLB', export_yup=True)
print('saved', os.path.join(ART, 'a320seat.glb'))
# #endregion

# #region ── Studio pictures (--render) ──
if '--render' in sys.argv:
    R.hide_render = True
    sc = bpy.context.scene; sc.render.engine = 'CYCLES'; sc.cycles.samples = 48; sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = 1280, 900; sc.view_settings.view_transform = 'AgX'
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (0.55, 0.57, 0.60, 1); w.node_tree.nodes['Background'].inputs[1].default_value = 0.6
    bpy.ops.mesh.primitive_plane_add(size=12); fl = bpy.context.object
    fm = bpy.data.materials.new('floor'); fm.use_nodes = True; fm.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.20, 0.21, 0.24, 1); fl.data.materials.append(fm)
    for loc, en, sz in (((2.5, 2.8, 3.0), 600, 2.5), ((-2.8, 1.0, 2.0), 250, 2.0), ((0.5, -2.8, 2.5), 300, 2.5)):
        Lt = bpy.data.lights.new('l', 'AREA'); Lt.energy = en; Lt.size = sz; lo = bpy.data.objects.new('l', Lt); lo.location = loc
        lo.rotation_euler = (Vector((0, 0.2, 0.6)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); sc.collection.objects.link(lo)
    OUTR = os.path.join(ROOT, 'Blueprints', 'Aircraft', 'A320-Cabin', 'Renders'); os.makedirs(OUTR, exist_ok=True)
    for nm, loc, at, lens in (('Step2-seat-front', (1.55, 1.75, 1.20), (0.0, 0.18, 0.62), 40), ('Step2-seat-back', (1.25, -1.55, 1.30), (0.0, 0.10, 0.72), 40),
                              ('Step2-seat-side', (2.10, 0.30, 0.65), (0.0, 0.20, 0.55), 45)):
        cam = bpy.data.objects.new(nm, bpy.data.cameras.new(nm)); sc.collection.objects.link(cam); cam.data.lens = lens; cam.location = loc
        cam.rotation_euler = (Vector(at) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler(); sc.camera = cam
        sc.render.filepath = os.path.join(OUTR, nm + '.png'); bpy.ops.render.render(write_still=True); print('rendered', nm, flush=True)
# #endregion
