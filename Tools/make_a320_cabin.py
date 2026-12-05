# The A320 cabin: every module built here in Blender (our own models) and placed from Data/a320-cabin.json inside the
# game's A320 (Art/A320/A320.glb with the windows cut, Tools/cut_a320_windows.py). Out: Art/A320/Cabin/a320cabin.glb,
# in the aircraft's own frame (Blender import of A320.glb: y forward, x right, z up, metres) so it drops straight in.
# Modules (objects named <Module>_<n>; the same module shares one mesh, so a change is made once):
#   SidewallL/R_<k>   lining bay per window (shroud, reveal to the seal, inner + scratch pane, shade), dado + air grille
#   DoorSurround_*    lining round doors 1 and 4 with the reveal to the door frame; ExitLiner_* the overwing hatches
#   Bin_*  PSU_*      overhead bins (1.575 m) with doors and handles; a passenger service unit over every row
#   Ceiling_*         centre ceiling panels with light strips; CoveLight_* along the bin tops
#   Floor             carpet + galley/door vinyl, seat tracks, floor-path light strips
#   SeatL/R_<row>     the seat triples (Art/A320/Cabin/a320seat.glb, Tools/make_a320_seat.py)
#   GalleyG1, GalleyG5, LavA, LavD, LavE, CockpitWall, CockpitDoor (its own part, origin on the hinge: turn about up to open), Partition*, JumpSeat_*
#   FloorCockpit, PilotSeat_CPT / PilotSeat_FO (one mesh; IK points CPT / FO in Data/a320-cabin-ik.json)
#   python Tools/make_a320_cabin.py [--render views] [--samples n]
# #region ── Setup ──
import bpy, bmesh, json, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree
from shapely.geometry import Polygon as SPoly
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
ART = os.path.join(ROOT, 'Art', 'A320', 'Cabin'); os.makedirs(ART, exist_ok=True)
LAY = json.load(open(os.path.join(ROOT, 'Data', 'a320-cabin.json')))
CUTS = json.load(open(os.path.join(ROOT, 'Data', 'a320-window-cuts.json')))['windows']
bpy.ops.wm.read_factory_settings(use_empty=True)
rng = np.random.default_rng(3200)
F = LAY['floor']; SLOPE = (F['h_door4'] - F['h_door1']) / (F['s_door4'] - F['s_door1'])
def zfloor(s): return F['h_door1'] + (s - F['s_door1']) * SLOPE
def M(x, s, h): return Vector((x, 5.16 - s, zfloor(s) + h))       # cabin (x, s, h) -> model frame
INSET = LAY['lining_inset']; HC = LAY['centre_above_floor']
SKIN_GAP = 0.013                                                  # every cabin part stays this far inside the outer skin (owner: >= 1 cm)
# #endregion

# #region ── The skin, measured: lining radius by station and angle ──
bpy.ops.import_scene.gltf(filepath=os.path.join(ROOT, 'Art', 'A320', 'A320.glb'))
FUS = bpy.data.objects['Fuselage']; me = FUS.data; me.calc_loop_triangles(); MW = FUS.matrix_world
SKIN = BVHTree.FromPolygons([MW @ v.co for v in me.vertices], [t.vertices[:] for t in me.loop_triangles])
# the outer skin as the outside sees it: the fuselage plus the four door panels (in a door zone the fuselage has a hole and
# the door IS the skin; measured on the fuselage alone the door surrounds and sills of door 4 stood out through the doors)
_V, _T = [], []
for _n in ('Fuselage', 'DoorL1', 'DoorR1', 'DoorL4', 'DoorR4'):
    _o = bpy.data.objects.get(_n)
    if _o is None: continue
    _m = _o.data; _m.calc_loop_triangles(); _b = len(_V)
    _V += [_o.matrix_world @ v.co for v in _m.vertices]; _T += [tuple(_b + i for i in t.vertices) for t in _m.loop_triangles]
SKIN_OUT = BVHTree.FromPolygons(_V, _T)
_o = bpy.data.objects.get('WindowPanesOuter'); PANES = None      # the outer panes too, for the reveal guard (as the checker)
if _o is not None:
    _m = _o.data; _m.calc_loop_triangles()
    PANES = BVHTree.FromPolygons([_o.matrix_world @ v.co for v in _m.vertices], [t.vertices[:] for t in _m.loop_triangles])
    _b = len(_V); _V += [_o.matrix_world @ v.co for v in _m.vertices]; _T += [tuple(_b + i for i in t.vertices) for t in _m.loop_triangles]
SKIN_RAY = BVHTree.FromPolygons(_V, _T)                          # skin + outer panes: the checker's ray skin
for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
_cache = {}
def skin_r(s, ang):
    """Distance from the cabin axis (h = HC) to the outer skin at station s, angle ang (0 = right, pi/2 = up)."""
    key = (round(s, 2), round(ang, 3))
    if key in _cache: return _cache[key]
    o = M(0, s, HC); d = Vector((math.cos(ang), 0, math.sin(ang)))
    best = None
    for r0 in (0.4, 1.0):                                           # from inside: the outer skin is the far hit
        loc, n, i, dist = SKIN.ray_cast(o + d * r0, d, 3.0)
        if loc is not None: best = (loc - o).length
    if best is None: best = 1.98
    # skip FlightGear's inner skin: take the farthest hit along the ray
    p = o + d * (best + 0.003)
    loc, n, i, dist = SKIN.ray_cast(p, d, 0.5)
    while loc is not None and (loc - o).length < 2.3:
        best = (loc - o).length; p = loc + d * 0.003; loc, n, i, dist = SKIN.ray_cast(p, d, 0.5)
    # ...but never beyond the nearest outward-facing outer skin (fuselage or door panel): the farthest hit could be the fin
    # root above the aft crown (2.0-2.6 m) or a door frame behind a door hole. Three rays a hair apart, the smallest, so a
    # seam in the skin (the crown centre line at the fin) is not read as open sky. Follows every type's own section/taper.
    rays = []
    for da in (0.0, -0.03, 0.03):
        d2 = Vector((math.cos(ang + da), 0, math.sin(ang + da))); p = o + d2 * 0.9; r_ = None
        for _ in range(12):
            loc, n, i, dist = SKIN_OUT.ray_cast(p, d2, 2.0)
            if loc is None: break
            if n.dot(d2) > 0: r_ = (loc - o).length; break
            p = loc + d2 * 0.002
        rays.append(r_)
    side_ = [r_ for r_ in rays[1:] if r_ is not None]
    near = rays[0]
    if side_ and (near is None or near > min(side_) + 0.03): near = min(side_)   # a seam/gap: the neighbours' skin
    if near is not None: best = min(best, near)
    _cache[key] = best; return best
def lining_pt(s, ang, extra=0.0):
    r = skin_r(s, ang) - INSET - extra
    return Vector((r * math.cos(ang), 0, r * math.sin(ang)))      # (x, -, h - HC)
def L3(s, ang, extra=0.0):
    p = lining_pt(s, ang, extra); return M(p.x, s, p.z + HC)
# #endregion

# #region ── Materials (our own textures, made here) ──
N = 256
yy, xx = np.mgrid[0:N, 0:N] / N
def blur(a, n=1):
    for _ in range(n): a = (a + np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)) / 5
    return a
def img(name, rgb, nonc=False):
    im = bpy.data.images.new(name, N, N, alpha=False); px = np.ones((N, N, 4), np.float32); px[..., :3] = np.clip(rgb, 0, 1)
    im.pixels = px.ravel(); im.filepath_raw = os.path.join(ART, name + '.png'); im.file_format = 'PNG'; im.save()
    if nonc: im.colorspace_settings.name = 'Non-Color'
    return im
def nrm(h, k):
    gy, gx = np.gradient(h); n = np.dstack((-gx * k, -gy * k, np.ones_like(h))); n /= np.linalg.norm(n, axis=2, keepdims=True); return n * 0.5 + 0.5
def tex_plain(name, base, grain, k=1.5):
    g = blur(rng.random((N, N)), 2); return img(name, np.array(base)[None, None] * (1 - grain + 2 * grain * g[..., None])), img(name + '_N', nrm(g, k), True)
def tex_carpet(name):
    g = blur(rng.random((N, N)), 1); stripe = (np.sin(xx * math.pi * 2 * 6) > 0.85).astype(float)
    dots = ((((xx * 24) % 1) - 0.5) ** 2 + (((yy * 24) % 1) - 0.5) ** 2 < 0.02).astype(float)
    col = np.array((0.10, 0.12, 0.17))[None, None] * (0.8 + 0.4 * g[..., None]) + stripe[..., None] * np.array((0.06, 0.07, 0.09)) + dots[..., None] * np.array((0.10, 0.10, 0.12))
    return img(name, col), img(name + '_N', nrm(g * 0.8 + dots * 0.3, 6.0), True)
def tex_grille(name):
    h = (np.abs(((yy * 40) % 1) - 0.5) < 0.22).astype(float)
    return img(name, np.dstack([0.55 - 0.4 * h] * 3)), img(name + '_N', nrm(blur(h, 1), 5.0), True)
def tex_perf(name):
    h = ((((xx * 32) % 1) - 0.5) ** 2 + (((yy * 32) % 1) - 0.5) ** 2 < 0.06).astype(float)
    return img(name, np.dstack([0.75 - 0.5 * h, 0.76 - 0.5 * h, 0.77 - 0.5 * h])), img(name + '_N', nrm(blur(h, 1), 3.0), True)
def mat(name, tex, metal, rough, emit=None, strength=0.0, alpha=1.0, tile=1.0, nstr=0.12):
    m = bpy.data.materials.new(name); m.use_nodes = True; nt = m.node_tree; b = nt.nodes['Principled BSDF']
    ti = nt.nodes.new('ShaderNodeTexImage'); ti.image = tex[0]; nt.links.new(ti.outputs['Color'], b.inputs['Base Color'])
    tn = nt.nodes.new('ShaderNodeTexImage'); tn.image = tex[1]; nm = nt.nodes.new('ShaderNodeNormalMap'); nm.inputs['Strength'].default_value = nstr
    nt.links.new(tn.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
    b.inputs['Metallic'].default_value = metal; b.inputs['Roughness'].default_value = rough
    if emit: b.inputs['Emission Color'].default_value = (*emit, 1); b.inputs['Emission Strength'].default_value = strength
    if alpha < 1: b.inputs['Alpha'].default_value = alpha
    return m
T_LIN = tex_plain('T_A320Cab_Lining', (0.86, 0.85, 0.82), 0.02, 1.0)
M_LIN = mat('A320Cab_Lining', T_LIN, 0, 0.55)
M_DADO = mat('A320Cab_Dado', tex_plain('T_A320Cab_Dado', (0.55, 0.56, 0.58), 0.03), 0, 0.6)
M_GRILLE = mat('A320Cab_Grille', tex_grille('T_A320Cab_Grille'), 0, 0.6, nstr=0.6)
M_BIN = mat('A320Cab_Bin', tex_plain('T_A320Cab_Bin', (0.90, 0.90, 0.88), 0.015, 0.8), 0, 0.45)
M_DARK = mat('A320Cab_DarkPlastic', tex_plain('T_A320Cab_Dark', (0.06, 0.065, 0.07), 0.05), 0, 0.5)
M_PSU = mat('A320Cab_PSU', tex_plain('T_A320Cab_PSU', (0.70, 0.71, 0.72), 0.02), 0, 0.5)
M_LIGHT = mat('A320Cab_LightStrip', tex_plain('T_A320Cab_White', (0.95, 0.95, 0.95), 0.01), 0, 0.3, (1.0, 0.93, 0.82), 4.0)
M_MOOD = mat('A320Cab_MoodLight', tex_plain('T_A320Cab_Mood', (0.95, 0.95, 0.95), 0.01), 0, 0.3, (0.62, 0.78, 1.0), 7.0)
M_SIGN = mat('A320Cab_SignLit', tex_plain('T_A320Cab_SignW', (0.9, 0.9, 0.9), 0.01), 0, 0.3, (0.9, 0.95, 1.0), 1.5)
M_CARPET = mat('A320Cab_Carpet', tex_carpet('T_A320Cab_Carpet'), 0, 0.95, nstr=0.6)
M_VINYL = mat('A320Cab_Vinyl', tex_plain('T_A320Cab_Vinyl', (0.28, 0.29, 0.31), 0.05, 2.0), 0, 0.7)
M_ALU = mat('A320Cab_Aluminium', tex_plain('T_A320Cab_Alu', (0.70, 0.72, 0.74), 0.05), 1, 0.30)
M_STEEL = mat('A320Cab_Steel', tex_plain('T_A320Cab_Steel', (0.62, 0.63, 0.64), 0.06), 1, 0.25)
M_LAM = mat('A320Cab_Laminate', tex_plain('T_A320Cab_Laminate', (0.78, 0.78, 0.76), 0.02), 0, 0.4)
M_GLASS = mat('A320Cab_PaneGlass', tex_plain('T_A320Cab_Glass', (0.7, 0.75, 0.78), 0.0), 0, 0.03, alpha=0.12)
M_SHADE = mat('A320Cab_Shade', tex_plain('T_A320Cab_Shade', (0.80, 0.80, 0.78), 0.03), 0, 0.5)
M_RED = mat('A320Cab_RedPlacard', tex_plain('T_A320Cab_Red', (0.65, 0.05, 0.05), 0.02), 0, 0.5)
M_EXIT = mat('A320Cab_ExitSign', tex_plain('T_A320Cab_Green', (0.1, 0.8, 0.3), 0.01), 0, 0.3, (0.1, 1.0, 0.35), 3.0)
M_PATH = mat('A320Cab_FloorPath', tex_plain('T_A320Cab_Path', (0.85, 0.9, 0.7), 0.02), 0, 0.5, (0.9, 0.95, 0.6), 0.6)
M_JSFAB = mat('A320Cab_JumpSeatFabric', tex_plain('T_A320Cab_JSFab', (0.10, 0.11, 0.14), 0.06, 3.0), 0, 0.9)
M_OVEN = mat('A320Cab_OvenGlass', tex_plain('T_A320Cab_Oven', (0.04, 0.04, 0.045), 0.02), 0, 0.15)
M_PERF = mat('A320Cab_PerfPanel', tex_perf('T_A320Cab_Perf'), 0, 0.5)
# #endregion

# #region ── Helpers ──
ALL = {}
def obj(name, bm, m_list):
    mesh = bpy.data.meshes.new(name); bm.normal_update(); bm.to_mesh(mesh); bm.free()
    for m in m_list: mesh.materials.append(m)
    o = bpy.data.objects.new(name, mesh); bpy.context.scene.collection.objects.link(o)
    for p in o.data.polygons: p.use_smooth = True
    try: o.data.set_sharp_from_angle(angle=math.radians(40))
    except Exception: pass
    box_uv(o); ALL[name] = o; return o
def box_uv(o, scale=2.0):
    me = o.data
    if not me.uv_layers: me.uv_layers.new(name='UVMap')
    uv = me.uv_layers.active.data
    for p in me.polygons:
        n = p.normal; ax = max(range(3), key=lambda i: abs(n[i]))
        for li in p.loop_indices:
            c = me.vertices[me.loops[li].vertex_index].co; u, v = [(c.y, c.z), (c.x, c.z), (c.x, c.y)][ax]; uv[li].uv = (u * scale, v * scale)
def rbox(bm, c, s, r=0.0, mi=0, segs=2, rot=None):
    """A box into bm (cabin-model coordinates already), optionally bevelled; material index mi."""
    tmp = bmesh.new(); bmesh.ops.create_cube(tmp, size=1.0)
    for v in tmp.verts: v.co = Vector((v.co.x * s[0], v.co.y * s[1], v.co.z * s[2]))
    if r > 0: bmesh.ops.bevel(tmp, geom=tmp.edges[:] + tmp.verts[:], offset=r, segments=segs, affect='EDGES', profile=0.5)
    if rot is not None: bmesh.ops.transform(tmp, matrix=rot, verts=tmp.verts)
    bmesh.ops.translate(tmp, vec=Vector(c), verts=tmp.verts)
    for f in tmp.faces: f.material_index = mi
    me = bpy.data.meshes.new('tmp'); tmp.to_mesh(me); tmp.free(); bm.from_mesh(me); bpy.data.meshes.remove(me)
def cylz(bm, c, r, depth, axis, mi=0, segs=20):
    tmp = bmesh.new(); bmesh.ops.create_cone(tmp, cap_ends=True, segments=segs, radius1=r, radius2=r, depth=depth)
    rot = {'x': Matrix.Rotation(math.pi / 2, 4, 'Y'), 'y': Matrix.Rotation(math.pi / 2, 4, 'X'), 'z': Matrix.Identity(4)}[axis]
    bmesh.ops.transform(tmp, matrix=Matrix.Translation(Vector(c)) @ rot, verts=tmp.verts)
    for f in tmp.faces: f.material_index = mi
    me = bpy.data.meshes.new('tmp'); tmp.to_mesh(me); tmp.free(); bm.from_mesh(me); bpy.data.meshes.remove(me)
def grid_surface(bm, P, nu, nv, mi=0, flip=False):
    """A quad sheet from P(u, v) (u, v in 0..1) into bm."""
    vs = [[bm.verts.new(P(i / nu, j / nv)) for j in range(nv + 1)] for i in range(nu + 1)]
    for i in range(nu):
        for j in range(nv):
            q = [vs[i][j], vs[i + 1][j], vs[i + 1][j + 1], vs[i][j + 1]]
            f = bm.faces.new(q[::-1] if flip else q); f.material_index = mi
    return vs
def ang_of_h(s, h, side):
    """The lining angle at height h above the floor on a side (-1 left, 1 right)."""
    a = math.asin(max(-0.99, min(0.99, (h - HC) / 1.83)))
    return math.pi - a if side < 0 else a
# #endregion

# #region ── Window outlines in the cabin frame ──
WINS = []
for w in CUTS:
    side = -1 if w['side'] == 'L' else 1
    ol = [(5.16 - y, z) for y, z in w['outline']]
    s_c = sum(p[0] for p in ol) / len(ol); hz = sum(p[1] for p in ol) / len(ol) - zfloor(s_c)
    WINS.append(dict(side=side, s=s_c, h=hz, outline=[(p[0], p[1] - zfloor(p[0])) for p in ol]))
# #endregion
print('setup done', flush=True)

# #region ── Lining geometry: a point on the cabin wall from (s, h, depth) ──
def ang_at(s, h, side):
    a = math.asin(max(-0.99, min(0.99, (h - HC) / 1.83)))
    for _ in range(3):
        ang = math.pi - a if side < 0 else a
        r = skin_r(s, ang) - INSET
        a = math.asin(max(-0.99, min(0.99, (h - HC) / r)))
    return math.pi - a if side < 0 else a
def W(s, h, side, out=0.0):
    """The lining at station s, height h on a side, moved `out` metres outward (toward the skin)."""
    ang = ang_at(s, h, side); r = skin_r(s, ang) - INSET + out
    return M(r * math.cos(ang), s, HC + r * math.sin(ang))
DADO_H, BIN_H = 0.32, LAY['bins']['bottom_h']
# #endregion

# #region ── Sidewall bays: lining with the window shroud, reveal, panes, shade ──
def shroud_pts(sc, hc, w=0.30, hh=0.42, rad=0.10, k=48):
    """A rounded rectangle (the shroud opening) as k points, counter-clockwise in (s, h)."""
    pts = []
    for i in range(k):
        t = 2 * math.pi * i / k; cx, cy = math.cos(t), math.sin(t)
        # superellipse-ish rounded rectangle
        e = 4.0; sx = math.copysign(abs(cx) ** (2 / e), cx); sy = math.copysign(abs(cy) ** (2 / e), cy)
        pts.append((sc + sx * w / 2, hc + sy * hh / 2))
    return pts
def resample(ol, k=48, sc=None, hc=None):
    """The window outline as k points at the same angles from its middle as the shroud's."""
    P = SPoly(ol); c = P.centroid; sc = sc or c.x; hc = hc or c.y; out = []
    from shapely.geometry import LineString
    for i in range(k):
        t = 2 * math.pi * i / k; far = (sc + 2 * math.cos(t), hc + 2 * math.sin(t))
        hit = P.exterior.intersection(LineString([(sc, hc), far]))
        pt = hit if hit.geom_type == 'Point' else min(getattr(hit, 'geoms', [hit]), key=lambda g: (g.x - sc) ** 2 + (g.y - hc) ** 2)
        out.append((pt.x, pt.y))
    return out
def rect_hit(sc, hc, t, s0, s1, h0, h1):
    dx, dy = math.cos(t), math.sin(t); ts = []
    if dx > 1e-9: ts.append((s1 - sc) / dx)
    if dx < -1e-9: ts.append((s0 - sc) / dx)
    if dy > 1e-9: ts.append((h1 - hc) / dy)
    if dy < -1e-9: ts.append((h0 - hc) / dy)
    tt = min(ts); return (sc + dx * tt, hc + dy * tt)
def bay(name, side, s0, s1, win=None, exit_=None, shade=0.0):
    bm = bmesh.new(); K = 48
    # dado (floor to DADO_H) with an air-return grille band
    grid_surface(bm, lambda u, v: W(s0 + (s1 - s0) * u, DADO_H * v, side), 12, 8, mi=1, flip=side > 0)
    rbox(bm, W((s0 + s1) / 2, 0.20, side, -0.004), (0.006, (s1 - s0) - 0.06, 0.06), 0.002, mi=2,
         rot=Matrix.Rotation(ang_at((s0 + s1) / 2, 0.2, side) - math.pi / 2, 4, 'Y') if False else None)
    if win is None:
        grid_surface(bm, lambda u, v: W(s0 + (s1 - s0) * u, DADO_H + (BIN_H - DADO_H) * v, side), 4, 10, mi=0, flip=side > 0)
    else:
        sc, hc = win['s'], win['h']
        hole = shroud_pts(sc, hc, k=K); ring = []
        for i, (ps, ph) in enumerate(hole):
            t = math.atan2(ph - hc, ps - sc); ring.append(rect_hit(sc, hc, t, s0, s1, DADO_H, BIN_H))
        rows = 6; vs = []
        for j in range(rows + 1):
            f = j / rows; vs.append([bm.verts.new(W(hole[i][0] + (ring[i][0] - hole[i][0]) * f, hole[i][1] + (ring[i][1] - hole[i][1]) * f, side)) for i in range(K)])
        for j in range(rows):
            for i in range(K):
                q = [vs[j][i], vs[j][(i + 1) % K], vs[j + 1][(i + 1) % K], vs[j + 1][i]]
                f_ = bm.faces.new(q if side < 0 else q[::-1]); f_.material_index = 0
        # the reveal: from the shroud on the lining out to the window. Its last ring is placed exactly on the seal - found
        # on the skin itself (as Tools/cut_a320_windows.py placed the seal) and 30 mm in, 5 mm inside the seal's 35 mm
        # wall - so the reveal and the seal overlap and no gap can show round the window
        win_r = resample(win['outline'], K, sc, hc); depth = INSET - 0.035; rv = []
        END = []
        for (ws_, wh_) in win_r:
            # the outline lies on the hole's edge: aim 8 mm outside it so the ray meets the skin, then step back in
            ds, dh = ws_ - sc, wh_ - hc; ln = math.hypot(ds, dh) or 1.0; off = (ds / ln * 0.008, dh / ln * 0.008)
            loc = None
            for k_ in (0.008, 0.004, 0.014, 0.022):        # a little further out if the skin is not met at once
                off = (ds / ln * k_, dh / ln * k_)
                pm = M(0, ws_ + off[0], wh_ + off[1]); org = Vector((3.0 * side, pm.y, pm.z))
                loc, nor, i_, d_ = SKIN.ray_cast(org, Vector((-side, 0, 0)), 1.3)
                if loc is not None: break
            if loc is None:
                MISSED.append((side, round(win['s'], 2), round(wh_, 3))); END.append(W(ws_, wh_, side, depth)); continue
            n_ = nor if nor.x * side > 0 else -nor
            back = M(0, ws_, wh_) - pm
            END.append(loc - n_ * 0.030 + Vector((0, back.y, back.z)))
        def Q(i, f):
            e = f * f * (3 - 2 * f)
            p_ = W(hole[i][0] + (win_r[i][0] - hole[i][0]) * e, hole[i][1] + (win_r[i][1] - hole[i][1]) * e, side, depth * f)
            return p_ + (END[i] - W(win_r[i][0], win_r[i][1], side, depth)) * (f * f)
        NR = 8
        for j in range(NR + 1): rv.append([bm.verts.new(Q(i, j / NR)) for i in range(K)])
        for j in range(NR):
            for i in range(K):
                q = [rv[j][i], rv[j][(i + 1) % K], rv[j + 1][(i + 1) % K], rv[j + 1][i]]
                f_ = bm.faces.new(q[::-1] if side < 0 else q); f_.material_index = 0
        # inner pane near the window, scratch pane at the shroud's mouth
        for frac in (0.90, 0.12):
            pv = [bm.verts.new(Q(i, frac)) for i in range(K)]
            f_ = bm.faces.new(pv); f_.material_index = 3
        # the shade: pulled down by `shade` (0 open .. 1 closed), in its slot just behind the scratch pane
        if shade > 0.02:
            top = hc + 0.21; bot = top - 0.42 * shade; frac = 0.22; e = frac * frac * (3 - 2 * frac)
            sv = [(p[0], p[1]) for p in hole if p[1] >= bot - 1e-6] or [(sc, top)]
            pts = [(p[0] + (w_[0] - p[0]) * e, max(bot, p[1] + (w_[1] - p[1]) * e)) for p, w_ in zip(hole, win_r) if p[1] >= hc]
            pts = sorted(pts, key=lambda q: -math.atan2(q[1] - hc, q[0] - sc))
            if len(pts) > 2:
                L_ = min(q[0] for q in pts); R_ = max(q[0] for q in pts)
                poly = pts + [(R_, bot), (L_, bot)]
                sh = [bm.verts.new(W(q[0], q[1], side, depth * frac)) for q in poly]
                try: f_ = bm.faces.new(sh); f_.material_index = 4
                except ValueError: pass
        if exit_:
            # the hatch liner's outline (a dark groove), the red handle cover and the EXIT placard
            es, eh0 = exit_['s'], exit_['sill']
            for (a_, b_) in (((es - 0.25, eh0), (es + 0.25, eh0)), ((es - 0.25, eh0 + 0.90), (es + 0.25, eh0 + 0.90)),
                             ((es - 0.25, eh0), (es - 0.25, eh0 + 0.90)), ((es + 0.25, eh0), (es + 0.25, eh0 + 0.90))):
                horiz = abs(b_[1] - a_[1]) < 1e-6; wdt = 0.006
                def Pg(u, v, a_=a_, b_=b_, horiz=horiz):
                    s_ = a_[0] + (b_[0] - a_[0]) * u; h_ = a_[1] + (b_[1] - a_[1]) * u
                    if horiz: h_ += (v - 0.5) * wdt * 2
                    else: s_ += (v - 0.5) * wdt * 2
                    return W(s_, h_, side, -0.0015)
                grid_surface(bm, Pg, 8, 1, mi=5, flip=side > 0)
            rbox(bm, W(es, eh0 + 0.92 - 0.06, side, -0.018), (0.04, 0.16, 0.05), 0.012, mi=6)
            rbox(bm, W(es, eh0 + 0.20, side, -0.004), (0.01, 0.22, 0.06), 0.003, mi=7)
    return obj(name, bm, [M_LIN, M_DADO, M_GRILLE, M_GLASS, M_SHADE, M_DARK, M_RED, M_EXIT])
MISSED = []   # reveal points that found no skin (should stay empty: the build says so if not)
# where the sidewall runs (between the door surrounds and the galley/lav walls)
SIDE_SPAN = (5.72, 28.30)
BAYS = []
for side in (-1, 1):
    ws = sorted([w for w in WINS if w['side'] == side and SIDE_SPAN[0] < w['s'] < SIDE_SPAN[1]], key=lambda w: w['s'])
    edges = [SIDE_SPAN[0]] + [(a['s'] + b['s']) / 2 for a, b in zip(ws, ws[1:])] + [SIDE_SPAN[1]]
    for k, w in enumerate(ws):
        ex = next((e for e in LAY['exits'] if abs(e['s'] - w['s']) < 0.2), None)
        shade = float(rng.choice([0, 0, 0, 0.3, 0.5, 1.0]))
        BAYS.append(bay(f'Sidewall{"LR"[side > 0]}_{k:02d}', side, edges[k], edges[k + 1], w, ex, 0 if ex else shade))
print('reveal points without skin:', len(MISSED), MISSED[:6], flush=True)
print('sidewall bays', len(BAYS), flush=True)
# #endregion

# #region ── Door surrounds (doors 1 and 4): lining round the door, jamb out to the skin, assist handle ──
def door_surround(name, side, s0, s1, ds0, ds1, dh=1.86, extra_h=None):
    bm = bmesh.new(); r_ = 0.14
    # door opening outline in (s, h) with rounded top corners
    op = [(ds0, 0.0), (ds1, 0.0)]
    for i in range(9): t = math.pi / 2 * i / 8; op.append((ds1 - r_ + r_ * math.cos(t), dh - r_ + r_ * math.sin(t)))
    for i in range(9): t = math.pi / 2 + math.pi / 2 * i / 8; op.append((ds0 + r_ + r_ * math.cos(t), dh - r_ + r_ * math.sin(t)))
    # panels: fore of the door, aft of the door, above it (floor to bin height)
    grid_surface(bm, lambda u, v: W(s0 + (ds0 - s0) * u, BIN_H * v, side), 2, 10, flip=side > 0)
    grid_surface(bm, lambda u, v: W(ds1 + (s1 - ds1) * u, BIN_H * v, side), 2, 10, flip=side > 0)
    top = max(dh, BIN_H)
    if extra_h is None: extra_h = 2.02
    grid_surface(bm, lambda u, v: W(ds0 + (ds1 - ds0) * u, dh + (extra_h - dh) * v, side), 6, 3, flip=side > 0)
    grid_surface(bm, lambda u, v: W(s0 + (ds0 - s0) * u, BIN_H + (extra_h - BIN_H) * v, side), 2, 4, flip=side > 0)
    grid_surface(bm, lambda u, v: W(ds1 + (s1 - ds1) * u, BIN_H + (extra_h - BIN_H) * v, side), 2, 4, flip=side > 0)
    # the jamb: the opening's edge carried out to the skin
    jv0 = [bm.verts.new(W(p[0], p[1], side)) for p in op]; jv1 = [bm.verts.new(W(p[0], p[1], side, INSET - SKIN_GAP)) for p in op]
    for i in range(len(op) - 1):
        q = [jv0[i], jv0[i + 1], jv1[i + 1], jv1[i]]; f_ = bm.faces.new(q if side < 0 else q[::-1]); f_.material_index = 0
    # assist handle beside the door and an EXIT sign above it
    hs = ds1 + 0.08 if True else ds0 - 0.08
    p0 = W(hs, 0.95, side, -0.06); p1 = W(hs, 1.45, side, -0.06)
    cylz(bm, (p0 + p1) / 2, 0.014, (p1 - p0).length, 'z', mi=1)
    for pp in (p0, p1): rbox(bm, pp + (W(hs, 1.2, side) - W(hs, 1.2, side, -0.06)) * 0.5, (0.03, 0.03, 0.03), 0.006, mi=1)
    rbox(bm, M(0.0 if False else W((ds0 + ds1) / 2, 0, side).x * 0.55, (ds0 + ds1) / 2, 2.10), (0.06, 0.26, 0.08), 0.01, mi=2)
    return obj(name, bm, [M_LIN, M_STEEL, M_EXIT])
d1, d4 = LAY['doors']['1']['s'], LAY['doors']['4']['s']
for side in (-1, 1):
    door_surround(f'DoorSurround1{"LR"[side > 0]}', side, 4.45, SIDE_SPAN[0], d1[0] + 0.02, d1[1] - 0.02)
    door_surround(f'DoorSurround4{"LR"[side > 0]}', side, 29.12, 30.22, d4[0] + 0.02, d4[1] - 0.02)
# #endregion

# #region ── Overhead bins, PSUs, ceiling, cove lights ──
def bin_section(s, side):
    """The bin's outline in this station's cross-section: (x, h) points from the wall round the door to the ceiling side."""
    wall_lo = W(s, BIN_H, side); wall_hi = W(s, 2.02, side)
    sg = -1 if side < 0 else 1
    pts = [(wall_lo.x, BIN_H - 0.024), (sg * 1.02, BIN_H - 0.024), (sg * 0.985, BIN_H + 0.02)]
    for i in range(1, 9):                                           # the door: a convex curve up to the top lip
        t = i / 8; pts.append((sg * (0.985 + 0.05 * math.sin(math.pi * t * 0.9) + 0.05 * t), BIN_H + 0.02 + t * 0.44))
    pts += [(sg * 1.10, 2.10), (wall_hi.x - sg * 0.03, 2.08), (wall_hi.x, 2.02)]
    return pts
def bin_module(name, side, s0, s1):
    bm = bmesh.new(); n = 4; secs = []
    for j in range(n + 1):
        s = s0 + (s1 - s0) * j / n; sec = bin_section(s, side)
        secs.append([bm.verts.new(M(x, s, h)) for x, h in sec])
    k = len(secs[0])
    for j in range(n):
        for i in range(k - 1):
            q = [secs[j][i], secs[j][i + 1], secs[j + 1][i + 1], secs[j + 1][i]]
            f_ = bm.faces.new(q if side > 0 else q[::-1]); f_.material_index = 0 if 2 <= i <= 10 else 1
    for sec in (secs[0], secs[-1]):                                 # end caps
        try: f_ = bm.faces.new(sec if side > 0 else sec[::-1]); f_.material_index = 1
        except ValueError: pass
    sg = -1 if side < 0 else 1
    for sh in (0.33, 0.67):                                         # the latch handles near the door's top
        s = s0 + (s1 - s0) * sh; rbox(bm, M(sg * 1.09, s, 2.0), (0.03, 0.14, 0.035), 0.01, mi=2)
    rbox(bm, M(sg * 1.06, (s0 + s1) / 2, 2.118), (0.05, s1 - s0 - 0.01, 0.008), 0.003, mi=3)   # cove light on top, clear above the ceiling's edge
    return obj(name, bm, [M_BIN, M_LIN, M_DARK, M_MOOD])
B0, B1 = LAY['bins']['s']; BL = LAY['bins']['length']; nb = round((B1 - B0) / BL)
for side in (-1, 1):
    for k in range(nb): bin_module(f'Bin{"LR"[side > 0]}_{k:02d}', side, B0 + k * BL + 0.003, B0 + (k + 1) * BL - 0.003)
CW = LAY['cockpit_wall']['s']; AB = LAY['aft_bulkhead']['s']; CEIL_H = 2.22
def ceil_edge(s_):
    """Half-width where the centre ceiling meets the bins or soffits: 1.10 m, less where the fuselage narrows aft."""
    a = math.asin((2.10 - HC) / 1.98)
    for _ in range(3): a = math.asin(min(0.99, (2.10 - HC) / skin_r(s_, a)))
    return min(1.10, skin_r(s_, a) * math.cos(a) - 0.06)
def ceiling_panel(name, s0, s1):
    bm = bmesh.new()
    def P(u, v):
        s_ = s0 + (s1 - s0) * v; xe = ceil_edge(s_)
        return M(-xe + 2 * xe * u, s_, 2.10 + 0.15 * math.cos((u - 0.5) * math.pi) ** 1.2)
    grid_surface(bm, P, 16, max(4, int((s1 - s0) / 0.4)), flip=True)
    for sg in (-1, 1): rbox(bm, M(sg * 0.62 * ceil_edge((s0 + s1) / 2) / 1.10, (s0 + s1) / 2, 2.19), (0.10, s1 - s0 - 0.02, 0.01), 0.004, mi=1)
    return obj(name, bm, [M_LIN, M_LIGHT])
# one continuous ceiling: over the bins, and fore and aft of them over the door areas, galleys and lavatories
for k in range(nb): ceiling_panel(f'Ceiling_{k:02d}', B0 + k * BL, B0 + (k + 1) * BL)
ceiling_panel('CeilingFwd', CW, B0); ceiling_panel('CeilingAft', B1, AB)
# soffits where there are no bins: the same line as the bins' tops, but shallow, so the door openings (1.86 m) fit under
SOFF_H = 1.95
def soffit_section(s_, side):
    """The soffit's underside: from the wall at SOFF_H, a soft curve up to the ceiling's edge (one surface, no back)."""
    sg = -1 if side < 0 else 1; xe = ceil_edge(s_); xl = abs(W(s_, SOFF_H - 0.03, side).x)
    pts = [(sg * xl, SOFF_H - 0.03)]
    for i in range(1, 9):
        t = i / 8; pts.append((sg * (xl + (xe - xl) * t - 0.06 * math.sin(math.pi * t)), SOFF_H - 0.03 + (2.096 - SOFF_H + 0.03) * (t ** 0.8)))
    pts.append((sg * (xe - 0.02), 2.096))   # its top laps 2 cm under the ceiling's edge, 4 mm down (2026-12-05: met it at 2.10 and fought)
    return pts
def soffit(name, side, s0, s1):
    bm = bmesh.new(); n = max(3, int((s1 - s0) / 0.3)); secs = []
    for j in range(n + 1):
        s_ = s0 + (s1 - s0) * j / n; secs.append([bm.verts.new(M(x, s_, h)) for x, h in soffit_section(s_, side)])
    k = len(secs[0])
    for j in range(n):
        for i in range(k - 1):
            q = [secs[j][i], secs[j][i + 1], secs[j + 1][i + 1], secs[j + 1][i]]
            f_ = bm.faces.new(q if side > 0 else q[::-1]); f_.material_index = 0
    sg = -1 if side < 0 else 1
    rbox(bm, M(sg * (ceil_edge((s0 + s1) / 2) - 0.05), (s0 + s1) / 2, 2.088), (0.05, s1 - s0 - 0.02, 0.012), 0.004, mi=1)   # cove light (under the ceiling's edge, clear of it: 2026-12-05 it stood up through CeilingAft)
    return obj(name, bm, [M_LIN, M_MOOD])
# where there are no bins, the lining runs up behind the soffit; behind the galleys and lavatories it runs from the floor
def lining_band(name, side, s0, s1, h0, h1, out=0.0):
    bm = bmesh.new(); grid_surface(bm, lambda u, v: W(s0 + (s1 - s0) * u, h0 + (h1 - h0) * v, side, out), max(2, int((s1 - s0) / 0.25)), max(2, int((h1 - h0) / (0.03 if out else 0.12))), flip=side > 0)
    return obj(name, bm, [M_LIN])
for side in (-1, 1):
    sd = 'LR'[side > 0]
    soffit(f'SoffitFwd{sd}', side, CW, B0 + 0.01); soffit(f'SoffitAft{sd}', side, B1 - 0.01, AB)
    lining_band(f'LiningFwdGalley{sd}', side, CW, 4.45, 0.0, SOFF_H - 0.025, 0.003)
    lining_band(f'LiningFwdBin{sd}', side, SIDE_SPAN[0], B0 + 0.02, BIN_H - 0.03, SOFF_H - 0.025, 0.004)   # behind the bay's top, the soffit's wall edge and the first bin (laps)   # behind the bay's top and the soffit's wall edge (5 mm laps)
    lining_band(f'LiningAftLav{sd}', side, SIDE_SPAN[1], 29.12, 0.0, SOFF_H - 0.025, 0.003)
    lining_band(f'LiningAftBin{sd}', side, B1, SIDE_SPAN[1] + 0.001, BIN_H - 0.03, SOFF_H - 0.025, 0.004)   # behind the bay's top and the soffit's wall edge (5 mm laps)
    lining_band(f'LiningAftGalley{sd}', side, 30.22, AB, 0.0, SOFF_H - 0.03, 0.003)
    # (2026-12-05: the floor-high bands stop 5 mm into the soffit's wall edge; up to 2.02 m they lay in the soffit's own
    #  face from 1.92 m up - LiningAftGalleyL/SoffitAftL overlapped; 3 mm behind it, as the bin bands; the aft galley's band ends at the soffit's edge: its first strip runs along the wall there)
# door sills: the floor carried out to the door frame
for d_ in (LAY['doors']['1']['s'], LAY['doors']['4']['s']):
    for side in (-1, 1):
        bm = bmesh.new(); grid_surface(bm, lambda u, v, d_=d_, side=side: W(d_[0] - 0.02 + (d_[1] - d_[0] + 0.04) * u, 0.004, side, (INSET - SKIN_GAP) * v), 4, 2, flip=side < 0)
        obj(f'DoorSill{"14"[d_ is LAY["doors"]["4"]["s"]]}{"LR"[side > 0]}', bm, [M_ALU])
# under-bin strip (the PSU rail) along each side and one PSU over every row
def psu_rail(name, side):
    bm = bmesh.new(); sg = -1 if side < 0 else 1
    grid_surface(bm, lambda u, v: M(sg * 1.02 + (W(B0 + (B1 - B0) * v, BIN_H, side).x - sg * 1.02) * u, B0 + (B1 - B0) * v, BIN_H - 0.026), 2, 40, flip=side < 0)   # 2 mm under the bins' floor: the rail's mounting gap
    return obj(name, bm, [M_PSU])
for side in (-1, 1): psu_rail(f'PSURail{"LR"[side > 0]}', side)
def psu_unit():
    bm = bmesh.new()
    rbox(bm, (0, 0, -0.002), (0.42, 0.36, 0.012), 0.004, mi=0)                    # panel: underside -8 mm as before, top +4 mm
    for k, x in enumerate((-0.12, 0.0, 0.12)):
        cylz(bm, (x, 0.08, -0.010), 0.022, 0.008, 'z', mi=1, segs=20)                # reading lights
        cylz(bm, (x, -0.05, -0.014), 0.016, 0.018, 'z', mi=2, segs=16)               # air vents (gaspers)
        cylz(bm, (x + 0.045, 0.08, -0.010), 0.007, 0.006, 'z', mi=2, segs=12)        # call / light buttons
    rbox(bm, (0, -0.14, -0.010), (0.16, 0.05, 0.006), 0.002, mi=3)                  # no-smoking / seat-belt signs
    return bm
PSU_MESH = None
def place_mesh(name, bm_maker, mats, mat_world):
    global PSU_MESH
    o = bpy.data.objects.new(name, bm_maker); bpy.context.scene.collection.objects.link(o); o.matrix_world = mat_world; ALL[name] = o; return o
psu_bm = psu_unit(); PSU_ME = bpy.data.meshes.new('PSU'); psu_bm.to_mesh(PSU_ME); psu_bm.free()
for m in (M_PSU, M_LIGHT, M_DARK, M_SIGN): PSU_ME.materials.append(m)
for p in PSU_ME.polygons: p.use_smooth = True
TILT = Matrix.Rotation(-math.atan(SLOPE), 4, 'X')
for r in LAY['rows']:
    for side in (-1, 1):
        sg = -1 if side < 0 else 1; x = sg * 1.24; s = r['s'] - 0.40
        h = BIN_H - 0.026 - 0.0015 - 0.004                                         # the panel's top 1.5 mm under the rail
        o = bpy.data.objects.new(f'PSU{"LR"[side > 0]}_{r["row"]:02d}', PSU_ME); bpy.context.scene.collection.objects.link(o)
        o.matrix_world = Matrix.Translation(M(x, s, h)) @ TILT; ALL[o.name] = o
print('bins, ceiling, PSUs', flush=True)
# #endregion

# #region ── Seat-number placards on the bin lips (row number + letters, as on an Airbus) ──
M_PLAC = mat('A320Cab_Placard', tex_plain('T_A320Cab_Placard', (0.93, 0.93, 0.92), 0.01), 0, 0.35, (1.0, 0.97, 0.92), 0.25)
M_INK = mat('A320Cab_PlacardInk', tex_plain('T_A320Cab_Ink', (0.04, 0.05, 0.07), 0.01), 0, 0.5)
def text_mesh(body, size, align='CENTER'):
    cu = bpy.data.curves.new('t', 'FONT'); cu.body = body; cu.size = size; cu.extrude = 0.0006; cu.align_x = align; cu.align_y = 'CENTER'
    o = bpy.data.objects.new('t', cu); bpy.context.scene.collection.objects.link(o)
    for x in bpy.context.selected_objects: x.select_set(False)
    bpy.context.view_layer.objects.active = o; o.select_set(True); bpy.ops.object.convert(target='MESH')
    o = bpy.context.view_layer.objects.active; me_ = o.data; bpy.data.objects.remove(o, do_unlink=True); return me_
for r in LAY['rows']:
    for side in (-1, 1):
        sg = -1 if side < 0 else 1; letters = 'A B C' if side < 0 else 'D E F'
        bm = bmesh.new()
        rbox(bm, (0, 0, 0), (0.005, 0.24, 0.046), 0.002, mi=0)                       # the plate (local: x out of the face)
        for body, size, dy in ((str(r['row']), 0.032, 0.062 * sg), (letters, 0.016, -0.040 * sg)):
            tm = text_mesh(body, size)
            tb = bmesh.new(); tb.from_mesh(tm); bpy.data.meshes.remove(tm)
            # text lies in its own x-y plane: stand it on the plate's face (y along the bin, z up), facing the aisle
            R_ = Matrix.Rotation(-math.pi / 2, 4, 'Z') @ Matrix.Rotation(math.pi / 2, 4, 'X') if sg > 0 else Matrix.Rotation(math.pi / 2, 4, 'Z') @ Matrix.Rotation(math.pi / 2, 4, 'X')
            bmesh.ops.transform(tb, matrix=Matrix.Translation(Vector((-sg * 0.0026, dy, -0.002))) @ R_, verts=tb.verts)
            for f_ in tb.faces: f_.material_index = 1
            me2 = bpy.data.meshes.new('tmp'); tb.to_mesh(me2); tb.free(); bm.from_mesh(me2); bpy.data.meshes.remove(me2)
        o = obj(f'RowPlacard{"LR"[side > 0]}_{r["row"]:02d}', bm, [M_PLAC, M_INK])
        # on the bin's lower lip, tilted down toward the aisle, over the row's middle
        tilt = Matrix.Rotation(sg * math.radians(25), 4, 'Y')
        o.matrix_world = Matrix.Translation(M(sg * 1.002, r['s'] - 0.25, BIN_H - 0.012)) @ TILT @ tilt
print('placards', flush=True)
# #endregion

# #region ── Floor: carpet, vinyl, seat tracks, floor-path lights ──
def floor_part(name, s0, s1, m, nx=10):
    bm = bmesh.new()
    def P(u, v):
        s = s0 + (s1 - s0) * v; xw = abs(W(s, 0.0, 1).x) + 0.01
        return M(-xw + 2 * xw * u, s, 0.003)
    grid_surface(bm, P, nx, max(2, int((s1 - s0) / 0.5)), flip=False)
    return obj(name, bm, [m])
floor_part('FloorVinylFwd', LAY['cockpit_wall']['s'], 6.10, M_VINYL)
floor_part('FloorCarpet', 6.10, 28.30, M_CARPET)
floor_part('FloorVinylAft', 28.30, LAY['aft_bulkhead']['s'], M_VINYL)
SEAT_X = LAY['seat']['aisle_gap_to_triple'] + 0.7855
bm = bmesh.new()
for sg in (-1, 1):
    for xl in (SEAT_X - 0.40, SEAT_X + 0.40):
        rbox(bm, (M(sg * xl, 17.2, 0.002) + M(sg * xl, 17.2, 0.002)) / 2, (0.032, 22.1, 0.004), 0.001, mi=0)
    rbox(bm, M(sg * 0.262, 17.2, 0.004), (0.012, 22.0, 0.005), 0.002, mi=1)   # floor-path light strip along the aisle
tracks = obj('SeatTracks', bm, [M_ALU, M_PATH])
tracks.data.transform(Matrix.Translation(-M(0, 17.2, 0.002)))
tracks.matrix_world = Matrix.Translation(M(0, 17.2, 0.002)) @ TILT
# #endregion

# #region ── Seats (the seat triple model) and the IK points of every seat ──
bpy.ops.import_scene.gltf(filepath=os.path.join(ART, 'a320seat.glb'))
SEAT_L, SEAT_R = bpy.data.objects['A320SeatTripleL'].data, bpy.data.objects['A320SeatTripleR'].data
for n_ in ('A320SeatTripleL', 'A320SeatTripleR'): bpy.data.objects.remove(bpy.data.objects[n_], do_unlink=True)
SEAT_W, ARM_W = LAY['seat']['seat_width'], LAY['seat']['armrest']
IK = {'note': 'IK points of every seat, named by seat number (A-C left window to aisle, D-F aisle to right window). Frame: the A320 model (Blender import of Art/A320/A320.glb: x right, y forward, z up, metres). Passengers face +y. Same names as the IK_<seat>_<point> empties in Art/A320/Cabin/a320cabin.glb. Points: AisleStand (in the aisle beside the row), Step (sidestep path point in front of the seat, between the rows), Hips (pelvis when seated), Back (chest contact), Head (headrest contact), HandL/HandR (armrest tops), FootL/FootR (floor in front), Buckle (seat-belt buckle), TrayLatch (the tray-table latch on the seat ahead).', 'seats': {}}
def empty(name, p):
    e = bpy.data.objects.new(name, None); e.empty_display_size = 0.03; e.location = p; bpy.context.scene.collection.objects.link(e); ALL[name] = e
prev_s = None
for r in LAY['rows']:
    s = r['s']
    for side in (-1, 1):
        sg = -1 if side < 0 else 1; xc = sg * SEAT_X
        o = bpy.data.objects.new(f'Seat{"LR"[side > 0]}_{r["row"]:02d}', SEAT_L if side < 0 else SEAT_R); bpy.context.scene.collection.objects.link(o)
        o.matrix_world = Matrix.Translation(M(xc, s, 0.0)) @ TILT; ALL[o.name] = o
        letters = 'ABC' if side < 0 else 'DEF'
        for k in range(3):
            xs = xc + (-(SEAT_W + ARM_W) + k * (SEAT_W + ARM_W)) * (1 if side < 0 else 1)
            if side > 0: xs = xc + (-(SEAT_W + ARM_W) + k * (SEAT_W + ARM_W))
            seat = f'{r["row"]}{letters[k]}'
            # arm rests either side of this seat
            xa, xb = xs - (SEAT_W + ARM_W) / 2, xs + (SEAT_W + ARM_W) / 2
            pts = {
                'AisleStand': M(sg * 0.12, s - 0.58, 0.0), 'Step': M(xs, s - 0.60, 0.0),
                'Hips': M(xs, s - 0.14, 0.555), 'Back': M(xs, s - 0.02, 0.85), 'Head': M(xs, s + 0.03, 1.05),
                'HandL': M(xa, s - 0.24, 0.672), 'HandR': M(xb, s - 0.24, 0.672),
                'FootL': M(xs - 0.10, s - 0.58, 0.0), 'FootR': M(xs + 0.10, s - 0.58, 0.0),
                'Buckle': M(xs, s - 0.205, 0.47),
            }
            if prev_s is not None: pts['TrayLatch'] = M(xs, prev_s + 0.055, 1.066)
            IK['seats'][seat] = {k_: [round(v.x, 4), round(v.y, 4), round(v.z, 4)] for k_, v in pts.items()}
            IK['seats'][seat].update({'row': r['row'], 'exit_row': bool(r.get('exit_row')), 'side': 'LR'[side > 0]})
            for k_, v in pts.items(): empty(f'IK_{seat}_{k_}', v)
    prev_s = s
json.dump(IK, open(os.path.join(ROOT, 'Data', 'a320-cabin-ik.json'), 'w'), indent=1)
# the dado stands 4 mm clear behind a seat's outer side where that side would lie on it (only behind the seat, unseen)
def dado_clear_of_seats(gap=0.004, reach=0.012):
    trees = {}
    for side, me_ in ((-1, SEAT_L), (1, SEAT_R)):
        trees[side] = BVHTree.FromPolygons([v.co.copy() for v in me_.vertices], [list(p.vertices) for p in me_.polygons])
    seats = [o for n, o in ALL.items() if n.startswith('Seat') and o.type == 'MESH']
    moved = 0
    for o in BAYS:
        side = -1 if o.name.startswith('SidewallL') else 1; Mw = o.matrix_world; Mi = Mw.inverted()
        near = [(so, so.matrix_world.inverted()) for so in seats if so.name[4] == 'LR'[side > 0]]
        for v in o.data.vertices:
            p = Mw @ v.co; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_)
            if not (0.01 < h_ < DADO_H - 0.01): continue
            if abs((p - W(s_, h_, side)).length) > 0.0005: continue                     # the grille and other fittings stay
            for so, si in near:
                if abs((5.16 - so.matrix_world.translation.y) - s_) > 1.2: continue
                hit = trees[side].find_nearest(si @ p, reach)
                if hit[0] is not None:
                    v.co = Mi @ W(s_, h_, side, gap); moved += 1; break
    return moved
print('dado points moved clear of seats:', dado_clear_of_seats(), flush=True)
print('seats + IK', len(IK['seats']), flush=True)
# #endregion

# #region ── Galleys: trolleys, ovens, coffee makers, standard units, worktop ──
def trolley(bm, c, depth, face_dir):
    """A full-size galley trolley: aluminium box, handle bar, door latches, red/green brake pedals."""
    w, h = 0.30, 1.03; bm_out = bm; bm = bmesh.new()
    c = Vector((c.x, c.y, zfloor(5.16 - c.y) + 0.005))                     # 2 mm over the floor (at 3 mm) under its middle
    rbox(bm, c + Vector((0, 0, h / 2)), (w, depth, h), 0.010, mi=2)
    fy = c.y + face_dir * depth / 2
    rbox(bm, Vector((c.x, fy + face_dir * 0.004, c.z + 0.93)), (w - 0.04, 0.012, 0.022), 0.005, mi=3)      # handle
    for z_ in (0.25, 0.75): rbox(bm, Vector((c.x, fy + face_dir * 0.004, c.z + z_)), (0.06, 0.010, 0.03), 0.004, mi=3)
    rbox(bm, Vector((c.x - 0.07, fy + face_dir * 0.01, c.z + 0.03)), (0.06, 0.03, 0.02), 0.004, mi=4)       # brake (red)
    rbox(bm, Vector((c.x + 0.07, fy + face_dir * 0.01, c.z + 0.03)), (0.06, 0.03, 0.02), 0.004, mi=5)       # release (green)
    bmesh.ops.transform(bm, matrix=Matrix.Rotation(-math.atan(SLOPE), 4, 'X'), space=Matrix.Translation(-c), verts=bm.verts)  # floor's slope
    me_t = bpy.data.meshes.new('tmp'); bm.to_mesh(me_t); bm.free(); bm_out.from_mesh(me_t); bpy.data.meshes.remove(me_t)
def monument_body(bm, s0, s1, x0, x1, h_top, mi=0):
    """A galley / lavatory body: its cross-section is the box x0..x1 x 0..h_top cut by the curved cabin wall, so its
    outer top follows the wall like a real monument (no corner through the lining); closed, extruded s0..s1."""
    from shapely.geometry import Polygon as SP, box as sbox
    s0 = max(s0, LAY['cockpit_wall']['s'] + 0.003)                     # 3 mm clear of the cockpit wall
    secs = []
    for s_ in (s0, s1):
        wall = SP([(W(s_, h, -1).x + 0.006, h) for h in np.linspace(0, 2.25, 16)] + [(W(s_, h, 1).x - 0.006, h) for h in np.linspace(2.25, 0, 16)])
        g = sbox(x0, 0.0, x1, h_top).intersection(wall)
        g = max(getattr(g, 'geoms', [g]), key=lambda q: q.area)
        ring = list(g.exterior.coords)[:-1]
        secs.append(ring)
    n = min(len(secs[0]), len(secs[1]))
    from shapely.geometry import LinearRing
    rs = []
    for k_, ring in enumerate(secs):
        lr = LinearRing(ring); L_ = lr.length
        rs.append([lr.interpolate(L_ * i / 40).coords[0] for i in range(40)])
    v0 = [bm.verts.new(M(x, s0, h)) for x, h in rs[0]]; v1 = [bm.verts.new(M(x, s1, h)) for x, h in rs[1]]
    for i in range(40):
        j = (i + 1) % 40; f_ = bm.faces.new([v0[i], v0[j], v1[j], v1[i]]); f_.material_index = mi
    for vv in (v0, v1[::-1]):
        try: f_ = bm.faces.new(vv); f_.material_index = mi
        except ValueError: pass
def galley(name, s_face, s_back, x0, x1, face_dir, n_trolleys, h_top=2.00, ceiling_clip=None):
    """Galley monument between stations s_face (the working face) and s_back, across x0..x1."""
    bm = bmesh.new(); d = abs(s_back - s_face); sm = (s_face + s_back) / 2
    c0 = M((x0 + x1) / 2, sm, 0)
    monument_body(bm, min(s_face, s_back), max(s_face, s_back), x0, x1, h_top)                                  # body
    fy = M(0, s_face, 0).y; fz0 = zfloor(s_face); dirv = face_dir                                            # face plane (model y)
    # trolley bays (recessed) with trolleys in them
    bw = 0.32; xs = [x0 + 0.05 + bw / 2 + k * (bw + 0.02) for k in range(n_trolleys)]
    for x in xs:
        rbox(bm, Vector((x, fy + dirv * 0.002, fz0 + 0.53)), (bw, 0.006, 1.06), 0.003, mi=1)
        trolley(bm, Vector((x, fy - dirv * (0.81 / 2 - 0.02), fz0 + 0.005)), 0.81, dirv)
    # worktop
    rbox(bm, Vector(((x0 + x1) / 2, fy + dirv * 0.10, fz0 + 1.06)), (x1 - x0 - 0.02, 0.22, 0.03), 0.006, mi=3)
    # ovens and the coffee maker above the worktop, standard units in a grid to the top
    xr = x0 + 0.06
    while xr + 0.36 < x1 - 0.04:
        rbox(bm, Vector((xr + 0.18, fy + dirv * 0.006, fz0 + 1.36)), (0.34, 0.012, 0.26), 0.006, mi=6)       # oven door (dark glass)
        rbox(bm, Vector((xr + 0.18, fy + dirv * 0.016, fz0 + 1.47)), (0.20, 0.014, 0.016), 0.004, mi=3)      # oven handle
        xr += 0.38
    xc_ = x1 - 0.22
    rbox(bm, Vector((xc_, fy + dirv * 0.07, fz0 + 1.20)), (0.20, 0.12, 0.24), 0.01, mi=2)                   # coffee maker
    cylz(bm, Vector((xc_, fy + dirv * 0.11, fz0 + 1.13)), 0.05, 0.12, 'z', mi=7)                           # coffee jug
    for row in range(2):
        for k in range(int((x1 - x0 - 0.08) / 0.28)):
            x = x0 + 0.06 + 0.14 + k * 0.28; z = fz0 + 1.62 + row * 0.18
            rbox(bm, Vector((x, fy + dirv * 0.006, z)), (0.26, 0.012, 0.16), 0.006, mi=2)                 # standard unit
            rbox(bm, Vector((x, fy + dirv * 0.014, z + 0.05)), (0.05, 0.010, 0.018), 0.004, mi=4)          # red latch
    rbox(bm, Vector((x0 + 0.20, fy + dirv * 0.004, fz0 + 1.97)), (0.30, 0.008, 0.05), 0.004, mi=8)          # attendant panel light
    return obj(name, bm, [M_LAM, M_DARK, M_ALU, M_STEEL, M_RED, M_EXIT, M_OVEN, M_GLASS, M_LIGHT])
g1 = LAY['galley_fwd']; galley('GalleyG1', g1['s'][1], g1['s'][0], g1['x'][0] + 0.06, g1['x'][1], -1, 2)
g5 = LAY['galley_aft']; galley('GalleyG5', g5['s'][0], g5['s'][1], g5['x'][0], g5['x'][1], 1, 6, h_top=1.95)
# #endregion

# #region ── Lavatories, cockpit wall and door, partitions, jump seats ──
def lav(name, s0, s1, x0, x1, door_face):
    bm = bmesh.new(); sm = (s0 + s1) / 2
    monument_body(bm, s0, s1, x0, x1, 2.04)
    fs = s0 if door_face == 'fwd' else s1; sgn = 1 if door_face == 'fwd' else -1
    fy = M(0, fs, 0).y + sgn * 0.003
    dx = (x0 + x1) / 2 + (0.15 if x0 > 0 else -0.15)
    rbox(bm, Vector((dx, fy, zfloor(fs) + 0.96)), (0.56, 0.010, 1.80), 0.008, mi=1)                         # folding door
    rbox(bm, Vector((dx, fy + sgn * 0.004, zfloor(fs) + 0.96)), (0.004, 0.012, 1.74), 0, mi=2)              # fold line
    rbox(bm, Vector((dx + 0.20, fy + sgn * 0.012, zfloor(fs) + 1.02)), (0.04, 0.02, 0.10), 0.006, mi=3)     # handle + lock
    rbox(bm, Vector((dx + 0.20, fy + sgn * 0.012, zfloor(fs) + 1.15)), (0.05, 0.014, 0.025), 0.004, mi=4)   # occupied sign
    rbox(bm, Vector((dx, fy + sgn * 0.010, zfloor(fs) + 1.70)), (0.16, 0.012, 0.05), 0.004, mi=5)           # lavatory sign
    return obj(name, bm, [M_LAM, M_LIN, M_DARK, M_STEEL, M_EXIT, M_SIGN])
la = LAY['lav_fwd']; lav('LavA', la['s'][0], la['s'][1], la['x'][0], la['x'][1], 'aft')
for lv in LAY['lavs_aft']: lav('Lav' + lv['name'], lv['s'][0], lv['s'][1], lv['x'][0], lv['x'][1], 'aft')
def cockpit_wall(name, s, door_w, door_h):
    bm = bmesh.new(); n = 40
    # the fuselage's own section at this station, 15 mm inside the skin, up to 2.30 m: towards the nose the roof is lower
    # than that, and the wall must meet it all round
    from shapely.geometry import Polygon as SP, box as sbox
    ring = [(math.cos(a) * (skin_r(s, a) - 0.015), HC + math.sin(a) * (skin_r(s, a) - 0.015)) for a in np.linspace(0, 2 * math.pi, 145)[:-1]]
    P2 = SP(ring).buffer(0).intersection(sbox(-3.0, 0.0, 3.0, 2.30))
    if door_w > 0: P2 = P2.difference(sbox(-door_w / 2, -0.1, door_w / 2, door_h))
    geoms = getattr(P2, 'geoms', [P2])
    import shapely
    for g in geoms:
        tris = shapely.constrained_delaunay_triangles(g)
        for t in tris.geoms:
            cs = list(t.exterior.coords)[:3]
            vs = [bm.verts.new(M(x, s, h)) for x, h in cs]
            try: bm.faces.new(vs)
            except ValueError: pass
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    fy = M(0, s, 0).y
    if door_w <= 0: return obj(name, bm, [M_LIN, M_LAM, M_STEEL, M_DARK])
    rbox(bm, Vector((0.48, fy - 0.03, zfloor(s) + 1.25)), (0.08, 0.02, 0.12), 0.006, mi=3)                      # keypad (on the wall)
    wall = obj(name, bm, [M_LIN, M_LAM, M_STEEL, M_DARK])
    # the door is a part of its own, closed, its origin on the hinge line (left edge seen from the cabin, at the floor),
    # so the game turns it about its up axis to open it: it swings forward into the cockpit, as on the real aircraft
    hinge = Vector((-door_w / 2 + 0.005, fy - 0.01, zfloor(s)))
    bd = bmesh.new()
    rbox(bd, Vector((0, fy - 0.01, zfloor(s) + door_h / 2)), (door_w - 0.01, 0.05, door_h - 0.01), 0.006, mi=0)   # the leaf
    rbox(bd, Vector((0.28, fy - 0.04, zfloor(s) + 1.02)), (0.04, 0.03, 0.14), 0.008, mi=1)                       # handle (cabin side)
    rbox(bd, Vector((0.28, fy + 0.02, zfloor(s) + 1.02)), (0.04, 0.03, 0.14), 0.008, mi=1)                       # handle (cockpit side)
    cylz(bd, Vector((0, fy - 0.037, zfloor(s) + 1.55)), 0.012, 0.012, 'y', mi=1)                               # viewer
    for z_ in (0.25, door_h - 0.25):                                                                           # hinge knuckles
        cylz(bd, Vector((hinge.x - 0.004, fy - 0.01, zfloor(s) + z_)), 0.010, 0.08, 'z', mi=1, segs=16)
    bmesh.ops.translate(bd, verts=bd.verts, vec=-hinge)
    door = obj('CockpitDoor', bd, [M_LAM, M_STEEL]); door.location = hinge
    return wall
cw = LAY['cockpit_wall']; cockpit_wall('CockpitWall', cw['s'], cw['door_w'], cw['door_h'])
cockpit_wall('AftBulkheadWall', LAY['aft_bulkhead']['s'] - 0.03, 0.0, 0.0)
def partition(name, side, s):
    bm = bmesh.new(); sg = -1 if side < 0 else 1; xw = W(s, 0.9, side).x
    x_in = sg * 0.34
    rbox(bm, M((xw + x_in) / 2, s, 0.76), (abs(xw - x_in), 0.04, 1.52), 0.01, mi=0)
    rbox(bm, M((xw + x_in) / 2, s + 0.025, 0.95), (abs(xw - x_in) - 0.2, 0.012, 0.30), 0.004, mi=1)             # magazine rack (aft face)
    return obj(name, bm, [M_LAM, M_DARK])
for side in (-1, 1): partition(f'Partition{"LR"[side > 0]}', side, LAY['partition_fwd']['s'])
def jump_seat(double):
    bm = bmesh.new(); w = 0.86 if double else 0.45
    rbox(bm, (0, -0.03, 0.85), (w, 0.04, 0.55), 0.015, mi=0)                    # back cushion on the wall
    rbox(bm, (0, -0.07, 0.48), (w, 0.10, 0.36), 0.015, mi=0)                    # seat pan, folded up
    rbox(bm, (0, -0.02, 0.52), (w + 0.04, 0.03, 0.40), 0.006, mi=1)             # frame
    for k in range(2 if double else 1):
        xo = (-0.21 + 0.42 * k) if double else 0
        for sx in (-0.10, 0.10): rbox(bm, (xo + sx, -0.057, 0.95), (0.045, 0.006, 0.42), 0.002, mi=2)   # shoulder straps
        rbox(bm, (xo, -0.060, 0.74), (0.08, 0.008, 0.06), 0.004, mi=1)          # harness buckle
    rbox(bm, (0, -0.03, 1.32), (0.30, 0.02, 0.10), 0.004, mi=3)                # handset
    me_ = bpy.data.meshes.new('JumpSeat2' if double else 'JumpSeat1'); bm.to_mesh(me_); bm.free()
    for m in (M_JSFAB, M_STEEL, M_DARK, M_LAM): me_.materials.append(m)
    for p in me_.polygons: p.use_smooth = True
    return me_
JS1, JS2 = jump_seat(False), jump_seat(True)
for k, js in enumerate(LAY['jump_seats']):
    o = bpy.data.objects.new(f'JumpSeat_{k}', JS2 if js.get('double') else JS1); bpy.context.scene.collection.objects.link(o)
    facing_aft = 'facing aft' in js['where']
    R_ = Matrix.Rotation(math.pi, 4, 'Z') if facing_aft else Matrix.Identity(4)
    o.matrix_world = Matrix.Translation(M(js['x'], js['s'] + (0.0 if facing_aft else 0.0), 0)) @ TILT @ R_; ALL[o.name] = o
# #region ── The cockpit: floor and the two pilot seats (captain left, first officer right), with their sitting IK points ──
# Our own seat, after photos of A320 flight decks (Wikimedia Commons: "Cockpit of Virgin America Airbus A319-112 N529VA @ SNA 1",
# "Cockpit of Kam Air Airbus A320"): a seat on a column and carriage that runs fore/aft on two floor tracks, seat pan and
# reclining back under a pale sheepskin-style cover, a separate headrest on two posts, an armrest each side (pivot at the
# back, adjust wheel under the front end), four-point harness, fore/aft and lateral release levers. Sizes (published
# figures for transport-category pilot seats): cushion 0.46 x 0.48 m, cushion top 0.48 m above the floor (low-middle of
# its travel), back 10 deg reclined, headrest top about 1.28 m. Both seats are the same symmetric mesh (one instance mesh),
# centred 0.56 m either side of the centre line; the hip point 2.53 m aft of the nose tip, under the sliding side window.
PS_S, PS_X, PS_H, PS_REC = 2.42, 0.56, 0.48, math.radians(10.0)
def tex_sheepskin(name):
    g = blur(rng.random((N, N)), 1); c = blur(rng.random((N, N)), 3)
    curl = 0.5 + 0.5 * np.sin((xx * 31 + 3 * c) * math.pi * 2) * np.sin((yy * 29 + 3 * g) * math.pi * 2)
    h = 0.55 * g + 0.45 * curl
    col = np.array((0.80, 0.77, 0.70))[None, None] * (0.82 + 0.30 * h[..., None])
    return img(name, col), img(name + '_N', nrm(h, 5.0), True)
M_SHEEP = mat('A320Cab_PilotSeatCover', tex_sheepskin('T_A320Cab_Sheep'), 0, 0.95, nstr=0.5)
def merge_into(bm, tb):
    me = bpy.data.meshes.new('tmp'); tb.to_mesh(me); tb.free(); bm.from_mesh(me); bpy.data.meshes.remove(me)
def pilot_seat():
    # seat frame: origin on the floor under the seat's centre, +y forward, x right, z up; materials 0 cover, 1 frame,
    # 2 steel, 3 track aluminium, 4 harness webbing
    bm = bmesh.new(); H = PS_H
    for x in (-0.16, 0.16):
        rbox(bm, (x, 0.0, 0.0125), (0.045, 0.82, 0.025), 0.004, mi=3)                         # floor track
        for y in (-0.36, -0.12, 0.12, 0.36): cylz(bm, (x, y, 0.0255), 0.008, 0.004, 'z', mi=2, segs=10)   # track bolts
        rbox(bm, (x, -0.05, 0.044), (0.07, 0.46, 0.042), 0.006, mi=1)                         # carriage shoe on the track
    rbox(bm, (0, -0.05, 0.079), (0.40, 0.40, 0.030), 0.006, mi=1)                             # carriage plate
    rbox(bm, (0, -0.06, (0.092 + H - 0.10) / 2), (0.26, 0.26, H - 0.10 - 0.092), 0.02, mi=1)    # column (height unit)
    rbox(bm, (0, 0.0, H - 0.075), (0.48, 0.50, 0.06), 0.012, mi=1)                              # seat pan frame
    rbox(bm, (0, 0.01, H - 0.035), (0.46, 0.48, 0.075), 0.03, mi=0, segs=3)                     # seat cushion
    rbox(bm, (0, 0.27, H - 0.09), (0.12, 0.04, 0.016), 0.006, mi=2)                             # fore/aft release bar
    rbox(bm, (0.25, 0.12, H - 0.09), (0.02, 0.10, 0.016), 0.005, mi=2)                          # lateral release lever
    # the back, its headrest and the harness: built upright about the recline hinge, then reclined
    tb = bmesh.new()
    rbox(tb, (0, -0.06, 0.33), (0.48, 0.07, 0.62), 0.02, mi=1)                                  # back shell
    rbox(tb, (0, 0.005, 0.31), (0.44, 0.07, 0.56), 0.03, mi=0, segs=3)                          # back cushion
    rbox(tb, (0, 0.03, 0.17), (0.38, 0.04, 0.16), 0.018, mi=0, segs=3)                          # lumbar pad
    for x in (-0.08, 0.08): cylz(tb, (x, -0.06, 0.66), 0.009, 0.10, 'z', mi=2, segs=12)         # headrest posts
    rbox(tb, (0, -0.01, 0.72), (0.30, 0.09, 0.17), 0.035, mi=0, segs=3)                         # headrest
    for x in (-0.09, 0.09): rbox(tb, (x, 0.0435, 0.34), (0.045, 0.006, 0.46), 0.002, mi=4)      # shoulder straps
    rbox(tb, (0, 0.046, 0.04), (0.10, 0.01, 0.05), 0.004, mi=2)                                 # harness buckle (rotary)
    bmesh.ops.transform(tb, matrix=Matrix.Translation((0, -0.25, H - 0.03)) @ Matrix.Rotation(PS_REC, 4, 'X'), verts=tb.verts)
    merge_into(bm, tb)
    for sx in (-1, 1):
        rbox(bm, (sx * 0.247, -0.25, H - 0.03), (0.03, 0.09, 0.09), 0.006, mi=2)                # recline hinge bracket
        cylz(bm, (sx * 0.265, -0.25, H - 0.03), 0.012, 0.012, 'x', mi=2, segs=12)               # hinge pin head
        x = sx * 0.265
        rbox(bm, (sx * 0.255, -0.30, H + 0.18), (0.05, 0.06, 0.06), 0.008, mi=1)                # armrest pivot on the back
        rbox(bm, (x, -0.06, H + 0.16), (0.06, 0.42, 0.045), 0.012, mi=1)                        # armrest
        rbox(bm, (x, -0.06, H + 0.193), (0.068, 0.38, 0.03), 0.012, mi=0)                       # armrest pad
        cylz(bm, (x, 0.12, H + 0.13), 0.018, 0.02, 'x', mi=2, segs=16)                          # armrest adjust wheel
    me_ = bpy.data.meshes.new('PilotSeat'); bm.normal_update(); bm.to_mesh(me_); bm.free()
    for m in (M_SHEEP, M_DARK, M_STEEL, M_ALU, M_JSFAB): me_.materials.append(m)
    for p in me_.polygons: p.use_smooth = True
    try: me_.set_sharp_from_angle(angle=math.radians(40))
    except Exception: pass
    return me_
PILOT_SEAT = pilot_seat()
# the cockpit floor: from just aft of the rudder pedals to the cockpit wall, edge to edge on the skin's own section
def floor_half(s):
    lo, hi = -math.pi / 2, -0.02                                     # the angle where the skin crosses the floor (h = 0)
    for _ in range(30):
        a = (lo + hi) / 2; r = skin_r(s, a) - 0.02
        if r * math.sin(a) + HC < 0: lo = a
        else: hi = a
    return (skin_r(s, lo) - 0.02) * math.cos(lo)
bm = bmesh.new(); s0_, s1_ = 1.85, LAY['cockpit_wall']['s']
grid_surface(bm, lambda u, v: M((2 * u - 1) * floor_half(s0_ + (s1_ - s0_) * v), s0_ + (s1_ - s0_) * v, 0.003), 12, 6)
obj('FloorCockpit', bm, [M_VINYL])
for seat, sg in (('CPT', -1), ('FO', 1)):
    o = bpy.data.objects.new(f'PilotSeat_{seat}', PILOT_SEAT); bpy.context.scene.collection.objects.link(o)
    Ws = Matrix.Translation(M(sg * PS_X, PS_S, 0.0)) @ TILT; o.matrix_world = Ws; ALL[o.name] = o
    H = PS_H
    def L_(x, y, z): return Ws @ Vector((x, y, z))
    pts = {
        'AisleStand': M(0.0, 3.25, 0.0),                              # the middle of the cockpit, just inside the door
        'Step': L_(-sg * 0.54, -0.05, 0.0),                           # between the seats, beside this one (in from the inside)
        'Hips': L_(0, -0.11, H + 0.10), 'Back': L_(0, -0.23, H + 0.39), 'Head': L_(0, -0.28, H + 0.59),
        'HandL': L_(-0.265, 0.0, H + 0.22), 'HandR': L_(0.265, 0.0, H + 0.22),
        'FootL': L_(-0.10, 0.36, 0.003), 'FootR': L_(0.10, 0.36, 0.003),
        'Buckle': L_(0, -0.05, H + 0.07),
    }
    IK['seats'][seat] = {k_: [round(v.x, 4), round(v.y, 4), round(v.z, 4)] for k_, v in pts.items()}
    IK['seats'][seat].update({'row': 0, 'exit_row': False, 'side': 'LR'[sg > 0], 'crew': 'captain' if seat == 'CPT' else 'first officer'})
    for k_, v in pts.items(): empty(f'IK_{seat}_{k_}', v)
    a_ = math.atan2(PS_H + 0.19 - HC, PS_X + 0.30)
    print(f'pilot seat {seat}: outboard edge {PS_X + 0.30:.2f} m, skin there {skin_r(PS_S, a_) * math.cos(a_):.2f} m;'
          f' roof above the floor {skin_r(PS_S - 0.30, math.pi / 2) + HC:.2f} m (head top about {PS_H + 0.74:.2f} m);'
          f' floor half width at the seat {floor_half(PS_S):.2f} m', flush=True)
IK['note'] += ' CPT and FO are the two pilot seats in the cockpit (flight crew only, never given to passengers).'
json.dump(IK, open(os.path.join(ROOT, 'Data', 'a320-cabin-ik.json'), 'w'), indent=1)
print('cockpit: floor + 2 pilot seats, IK points CPT / FO', flush=True)
# #endregion

# exit signs over the overwing exits, on the ceiling
bm = bmesh.new()
for e in LAY['exits']:
    rbox(bm, M(0, e['s'] + 0.42, 2.20), (0.32, 0.05, 0.08), 0.008, mi=0)
obj('ExitSigns', bm, [M_EXIT])
print('galleys, lavs, walls, jump seats', flush=True)
# #endregion

# #region ── Monuments follow the curved wall: nothing pokes through the lining (galleys, lavatories, partitions) ──
def clamp_to_lining(o, gap=0.004):
    me_ = o.data; Mw = o.matrix_world; Mi = Mw.inverted(); moved = 0
    for v in me_.vertices:
        p = Mw @ v.co; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_)
        ang = math.atan2(h_ - HC, p.x); r = math.hypot(p.x, h_ - HC); rl = skin_r(s_, ang) - INSET - gap
        if r > rl and h_ > 0.05:
            k_ = rl / r; v.co = Mi @ M(p.x * k_, s_, HC + (h_ - HC) * k_); moved += 1
    return moved
def drop_outside(o, gap=0.0):
    # galley fittings (units, ovens) that would sit beyond the curved wall are left out, not squeezed
    bm_ = bmesh.new(); bm_.from_mesh(o.data); Mw = o.matrix_world; out = []
    for v in bm_.verts:
        p = Mw @ v.co; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_)
        ang = math.atan2(h_ - HC, p.x); r = math.hypot(p.x, h_ - HC)
        if h_ > 0.05 and r > skin_r(s_, ang) - INSET - gap + 0.002: out.append(v)
    bmesh.ops.delete(bm_, geom=out, context='VERTS'); bm_.to_mesh(o.data); bm_.free(); return len(out)
n_dr = sum(drop_outside(ALL[n]) for n in ('GalleyG1', 'GalleyG5') if n in ALL)
n_cl = sum(clamp_to_lining(ALL[n]) for n in ('LavA', 'LavD', 'LavE', 'PartitionL', 'PartitionR') if n in ALL)
print('galley fitting points beyond the wall left out:', n_dr, flush=True)
print('monument points kept inside the wall:', n_cl, flush=True)
# #endregion

# #region ── Export (and the progress pictures) ──
for o in list(bpy.data.objects):
    if o.name not in ALL: bpy.data.objects.remove(o, do_unlink=True)
# #region ── Nothing pokes out through the skin ──
# Towards the nose (and the tail) the fuselage roof and walls come lower and closer than in the middle of the cabin: any
# cabin part reaching past the skin is pulled in to sit 15 mm inside it. (The door surrounds reach the door frames on
# purpose, the window reveals stop at the seals, and seats and the like never come near, so those are left alone.)
# 2026-12-05: the door surrounds and sills too (they reached past the door panels at door 4); the pull keeps every part
# SKIN_GAP + 2 mm inside, and Tools/check_a320_cabin_skin.py measures the result against the real skin.
SKIP = ('CockpitDoor', 'Sidewall', 'Seat', 'IK_', 'RowPlacard', 'PSU', 'JumpSeat')
pulled = {}
for name, o in ALL.items():
    if name.startswith(SKIP) or o.type != 'MESH': continue
    Mw_ = o.matrix_world; Mi_ = Mw_.inverted(); n_ = 0
    for v in o.data.vertices:
        p = Mw_ @ v.co; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_); r_ = math.hypot(p.x, h_ - HC)
        if r_ < 0.9: continue
        ang = math.atan2(h_ - HC, p.x); lim = skin_r(s_, ang) - SKIN_GAP - 0.002
        if r_ > lim:
            k = lim / r_; q = M(p.x * k, s_, HC + (h_ - HC) * k); v.co = Mi_ @ q; n_ += 1
    if n_: pulled[name] = n_; o.data.update()
def skin_ray(s_, ang):
    """The checker's measure: nearest outward-facing outer-skin face on the ray from the cabin axis (or the nearer neighbour ray at a seam)."""
    o_ = Vector((0, 5.16 - s_, zfloor(s_) + HC)); rays = []
    for da in (0.0, -0.03, 0.03):
        d2 = Vector((math.cos(ang + da), 0, math.sin(ang + da))); q_ = o_ + d2 * 0.9; rr = None
        for _ in range(12):
            loc, nr, i, dist = SKIN_RAY.ray_cast(q_, d2, 2.0)
            if loc is None: break
            if nr.dot(d2) > 0: rr = (loc - o_).length; break
            q_ = loc + d2 * 0.002
        rays.append(rr)
    sd_ = [x for x in rays[1:] if x is not None]; rs_ = rays[0]
    if sd_ and (rs_ is None or rs_ > min(sd_) + 0.03): rs_ = min(sd_)
    return rs_
# the window reveals stay as they meet the seals, but no reveal corner comes closer than SKIN_GAP to the metal itself
# (a guard: such points step straight inward; the 2026-12-05 build found none)
for name, o in ALL.items():
    if not name.startswith('Sidewall') or o.type != 'MESH': continue
    Mw_ = o.matrix_world; Mi_ = Mw_.inverted(); n_ = 0
    for v in o.data.vertices:
        for _ in range(3):
            p = Mw_ @ v.co; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_); r_ = math.hypot(p.x, h_ - HC)
            if r_ < 1.3: break
            loc, nr, i, dist = SKIN_OUT.find_nearest(p, SKIN_GAP)
            need = 0.0 if loc is None else SKIN_GAP + 0.001 - dist
            if PANES is not None:                                       # 12 mm off the outer pane (SidewallR_00: 8.8 mm)
                loc, nr, i, dist = PANES.find_nearest(p, 0.012)
                if loc is not None: need = max(need, 0.0121 - dist)
            if need <= 0: break
            k = (r_ - need) / r_; v.co = Mi_ @ M(p.x * k, s_, HC + (h_ - HC) * k); n_ += 1
        # ...and along the ray from the cabin axis (as the checker measures): >= 12 mm inside the skin there too
        # (2026-12-05: SidewallR_00, by door 1 where the nose narrows, had 4 points at 8.8 mm on that ray)
        p = Mw_ @ v.co; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_); r_ = math.hypot(p.x, h_ - HC)
        if r_ >= 1.3:
            ang = math.atan2(h_ - HC, p.x); o_ = Vector((0, 5.16 - s_, zfloor(s_) + HC)); rays = []
            for da in (0.0, -0.03, 0.03):                               # the checker's own rays, uncached (skin_r is cached)
                d2 = Vector((math.cos(ang + da), 0, math.sin(ang + da))); q_ = o_ + d2 * 0.9; rr = None
                for _ in range(12):
                    loc, nr, i, dist = SKIN_RAY.ray_cast(q_, d2, 2.0)
                    if loc is None: break
                    if nr.dot(d2) > 0: rr = (loc - o_).length; break
                    q_ = loc + d2 * 0.002
                rays.append(rr)
            sd_ = [x for x in rays[1:] if x is not None]; rs_ = rays[0]
            if sd_ and (rs_ is None or rs_ > min(sd_) + 0.03): rs_ = min(sd_)
            lim = 9.0 if rs_ is None else rs_ - 0.012
            if r_ > lim: k = lim / r_; v.co = Mi_ @ M(p.x * k, s_, HC + (h_ - HC) * k); n_ += 1
    # face middles too (the checker measures them): a face whose middle lies closer than 12 mm moves its corners in
    for pg in o.data.polygons:
        p = Mw_ @ pg.center; s_ = 5.16 - p.y; h_ = p.z - zfloor(s_); r_ = math.hypot(p.x, h_ - HC)
        if r_ < 1.3: continue
        rs_ = skin_ray(s_, math.atan2(h_ - HC, p.x))
        if rs_ is None or r_ <= rs_ - 0.012: continue
        dr = r_ - (rs_ - 0.012)
        for vi in pg.vertices:
            v = o.data.vertices[vi]; q = Mw_ @ v.co; sq = 5.16 - q.y; hq = q.z - zfloor(sq); rq = math.hypot(q.x, hq - HC)
            k = (rq - dr) / rq; v.co = Mi_ @ M(q.x * k, sq, HC + (hq - HC) * k)
        n_ += 1
    if n_: pulled[name] = n_; o.data.update()
print('pulled inside the skin:', pulled, flush=True)
# #endregion

# (a trial build goes to its own file: ADP_CABIN_OUT=<path>; the real one is Art/A320/Cabin/a320cabin.glb)
OUT_GLB = os.environ.get('ADP_CABIN_OUT') or os.path.join(ART, 'a320cabin.glb')
bpy.ops.export_scene.gltf(filepath=OUT_GLB, export_format='GLB', export_yup=True)
print('saved', OUT_GLB, os.path.getsize(OUT_GLB), 'objects', len(ALL), flush=True)
# #endregion
