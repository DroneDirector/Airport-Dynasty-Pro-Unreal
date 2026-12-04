# Pilot aviator sunglasses (to-do 399: some pilots wear sunglasses). Own design from generic reference photos, no brand.
# Numbers and curves: sunglasses_dims.py (shared with the blueprint, Sunglasses-Blueprint.png).
# Parts (each one mesh, own origin = its pivot):
#   Frame (origin = bridge centre = the set's origin): rims with the lens groove, brow bar, nose bridge, pad arms,
#         end pieces, the frame's hinge knuckles. Gold (M_Sunglass_Gold); silver variant M_Sunglass_Silver (kept in the
#         .blend and exported as Sunglasses_Silver.glb).
#   Lens_L / Lens_R (origin = lens centre): curved teardrop glass, dark grey-green, glossy, slightly see-through.
#   NosePad_L / NosePad_R (origin = pad centre): clear silicone.
#   Temple_L / Temple_R (origin = hinge axis, fold about local z): clevis lugs with two knuckles + screw, the wire.
#   TempleTip_L / TempleTip_R (children of the temples): dark plastic sleeves.
# Set: +x = the wearer's right, +y = the wearer's front, +z up, metres (as Art/ApronHeadset).
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/Sunglasses/make_sunglasses.py [-- render]
import bpy, bmesh, math, os, sys, json
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from sunglasses_dims import *

OUT = 'F:/ADP-Work/sunglasses'; os.makedirs(OUT, exist_ok=True)
MMS = 0.001
bpy.ops.wm.read_factory_settings(use_empty=True)
scn = bpy.context.scene; scn.unit_settings.system = 'METRIC'

# ---------------------------------------------------------------- materials
def mat(name, col, metal, rough, alpha=1.0, trans=0.0, ior=1.5):
    m = bpy.data.materials.new(name); m.use_nodes = True; p = m.node_tree.nodes['Principled BSDF']
    p.inputs['Base Color'].default_value = (*col, 1); p.inputs['Metallic'].default_value = metal
    p.inputs['Roughness'].default_value = rough; p.inputs['IOR'].default_value = ior
    p.inputs['Transmission'].default_value = trans
    if alpha < 1:
        p.inputs['Alpha'].default_value = alpha; m.blend_method = 'BLEND'; m.shadow_method = 'HASHED'
        m.use_backface_culling = False
    p.inputs['Specular'].default_value = 0.35 if alpha < 1 else 0.5
    return m
GOLD = mat('M_Sunglass_Gold', (0.83, 0.62, 0.30), 1.0, 0.22)
SILVER = mat('M_Sunglass_Silver', (0.88, 0.88, 0.90), 1.0, 0.20); SILVER.use_fake_user = True
LENS = mat('M_Sunglass_Lens', (0.0025, 0.0050, 0.0032), 0.0, 0.03, alpha=0.88, ior=1.52)   # G-15 type: ~15 % through, near-black green-grey
SILI = mat('M_Sunglass_NosePad', (0.85, 0.88, 0.86), 0.0, 0.30, alpha=0.45, trans=0.6, ior=1.41)
TIPM = mat('M_Sunglass_TempleTip', (0.025, 0.020, 0.018), 0.0, 0.38)

# ---------------------------------------------------------------- mesh helpers (millimetres; parts scaled at the end)
def _uvl(bm): return bm.loops.layers.uv.verify()

def sweep(bm, pts, rad, frames=None, closed=False, caps=True, S=14):
    """Tube along pts (mm). rad(i) -> (r_side, r_up). frames: list of (side, up) vectors or None (parallel transport)."""
    P = [Vector(p) for p in pts]; n = len(P)
    T = []
    for i in range(n):
        a = P[(i - 1) % n] if (closed or i > 0) else P[i]; b = P[(i + 1) % n] if (closed or i < n - 1) else P[i]
        T.append((b - a).normalized())
    if frames is None:
        up = Vector((0, 0, 1)) if abs(T[0].z) < 0.9 else Vector((1, 0, 0))
        side = T[0].cross(up).normalized(); frames = []
        for i in range(n):
            if i: side = (side - T[i] * side.dot(T[i])).normalized()
            frames.append((side, T[i].cross(side).normalized()))
    s_acc = [0.0]
    for i in range(1, n): s_acc.append(s_acc[-1] + (P[i] - P[i - 1]).length)
    rings = []
    for i in range(n):
        sd, upv = frames[i]; rx, ry = rad(i); ring = []
        for k in range(S):
            t = 2 * math.pi * k / S
            ring.append(bm.verts.new(P[i] + sd * (math.cos(t) * rx) + upv * (math.sin(t) * ry)))
        rings.append(ring)
    uv = _uvl(bm); circ = [2 * math.pi * max(rad(i)) for i in range(n)]
    segs = n if closed else n - 1
    for i in range(segs):
        j = (i + 1) % n; s0, s1 = s_acc[i], (s_acc[j] if j else s_acc[-1] + (P[0] - P[-1]).length)
        for k in range(S):
            k2 = (k + 1) % S
            f = bm.faces.new((rings[i][k], rings[i][k2], rings[j][k2], rings[j][k]))
            for lp, (ss, kk) in zip(f.loops, ((s0, k), (s0, k + 1), (s1, k + 1), (s1, k))):
                lp[uv].uv = (ss * 0.05, kk / S * circ[i] * 0.05)
    if caps and not closed:
        for ring, c, flip in ((rings[0], P[0], True), (rings[-1], P[-1], False)):
            cv = bm.verts.new(c); sd, upv = frames[0] if flip else frames[-1]
            for k in range(S):
                vs = (ring[(k + 1) % S], ring[k], cv) if flip else (ring[k], ring[(k + 1) % S], cv)
                f = bm.faces.new(vs)
                for lp in f.loops:
                    d = lp.vert.co - c; lp[uv].uv = (d.dot(sd) * 0.05, d.dot(upv) * 0.05)
    return rings

def cyl(bm, c, r_out, z0, z1, r_in=0.0, S=20):
    """Vertical cylinder (z) around c (mm); with r_in > 0 a tube with a bore. UVs unrolled."""
    uv = _uvl(bm); c = Vector(c)
    def ring(r, z): return [bm.verts.new(c + Vector((r * math.cos(2 * math.pi * k / S), r * math.sin(2 * math.pi * k / S), z))) for k in range(S)]
    o0, o1 = ring(r_out, z0), ring(r_out, z1)
    def wall(a, b, r, out):
        for k in range(S):
            k2 = (k + 1) % S
            vs = (a[k], a[k2], b[k2], b[k]) if out else (a[k2], a[k], b[k], b[k2])
            f = bm.faces.new(vs)
            for lp, (kk, z) in zip(f.loops, ((k, z0), (k + 1, z0), (k + 1, z1), (k, z1)) if out else ((k + 1, z0), (k, z0), (k, z1), (k + 1, z1))):
                lp[uv].uv = (kk / S * 2 * math.pi * r * 0.05, z * 0.05)
    wall(o0, o1, r_out, True)
    def disk_uv(f):
        for lp in f.loops: d = lp.vert.co - c; lp[uv].uv = (d.x * 0.05, d.y * 0.05)
    if r_in > 0:
        i0, i1 = ring(r_in, z0), ring(r_in, z1); wall(i0, i1, r_in, False)
        for k in range(S):
            k2 = (k + 1) % S
            disk_uv(bm.faces.new((o1[k], o1[k2], i1[k2], i1[k])))
            disk_uv(bm.faces.new((o0[k2], o0[k], i0[k], i0[k2])))
    else:
        disk_uv(bm.faces.new(o1)); disk_uv(bm.faces.new(o0[::-1]))

def box(bm, lo, hi, bev=0.2):
    r = bmesh.new(); bmesh.ops.create_cube(r, size=1.0)
    lo, hi = Vector(lo), Vector(hi)
    for v in r.verts: v.co = Vector(((lo[i] + hi[i]) / 2 + v.co[i] * (hi[i] - lo[i]) for i in range(3)))
    bmesh.ops.bevel(r, geom=list(r.edges) + list(r.verts), offset=bev, segments=2, affect='EDGES', profile=0.5)
    uv = _uvl(r)
    for f in r.faces:
        a = max(range(3), key=lambda i: abs(f.normal[i])); ax = [i for i in range(3) if i != a]
        for lp in f.loops: lp[uv].uv = (lp.vert.co[ax[0]] * 0.05, lp.vert.co[ax[1]] * 0.05)
    m = bpy.data.meshes.new('tmp'); r.to_mesh(m); r.free(); bm.from_mesh(m); bpy.data.meshes.remove(m)

def obox(bm, c, axes, half, bev=0.15):
    """Box centred at c (mm) with its edges along axes (a, b, n) and half sizes 'half'."""
    r = bmesh.new(); bmesh.ops.create_cube(r, size=2.0)
    bmesh.ops.bevel(r, geom=list(r.edges) + list(r.verts), offset=bev / min(half), segments=2, affect='EDGES', profile=0.5)
    a, b, n = axes; M = Matrix((a * half[0], b * half[1], n * half[2])).transposed()
    for v in r.verts: v.co = Vector(c) + M @ v.co
    uv = _uvl(r)
    for f in r.faces:
        for lp in f.loops: lp[uv].uv = (lp.vert.co.x * 0.05 + lp.vert.co.y * 0.05, lp.vert.co.z * 0.05)
    m = bpy.data.meshes.new('tmp'); r.to_mesh(m); r.free(); bm.from_mesh(m); bpy.data.meshes.remove(m)

def knuckle(bm, c, r, z0, z1, cone, S=20):
    """Solid knuckle (z axis) with shallow cone ends: full length on the axis, 'cone' mm shorter at the rim."""
    c = Vector(c); uv = _uvl(bm)
    rg = [[bm.verts.new(c + Vector((r * math.cos(2 * math.pi * k / S), r * math.sin(2 * math.pi * k / S), z))) for k in range(S)]
          for z in (z0 + cone, z1 - cone)]
    tops = (bm.verts.new(c + Vector((0, 0, z0))), bm.verts.new(c + Vector((0, 0, z1))))
    for k in range(S):
        k2 = (k + 1) % S
        for f in (bm.faces.new((rg[0][k], rg[0][k2], rg[1][k2], rg[1][k])), bm.faces.new((rg[1][k], rg[1][k2], tops[1])),
                  bm.faces.new((rg[0][k2], rg[0][k], tops[0]))):
            for lp in f.loops: d = lp.vert.co - c; lp[uv].uv = ((d.x + d.y) * 0.05, d.z * 0.05)

def pad_axes(s):
    P = pad(s); n = Vector(P['n']).normalized(); a = Vector(P['a']); a = (a - n * a.dot(n)).normalized(); b = n.cross(a)
    return P, a, b, n

def ellipsoid(bm, c, axes, size, seg=20, rings=12):
    r = bmesh.new(); r.loops.layers.uv.verify(); bmesh.ops.create_uvsphere(r, u_segments=seg, v_segments=rings, radius=1.0, calc_uvs=True)
    a, b, n = axes; M = Matrix((a * size[0], b * size[1], n * size[2])).transposed()
    for v in r.verts: v.co = Vector(c) + M @ v.co
    uv = r.loops.layers.uv.verify()
    for f in r.faces:                                   # re-scale the sphere's 0..1 UVs to real millimetres
        for lp in f.loops: lp[uv].uv = (lp[uv].uv.x * 2 * math.pi * size[0] * 0.05, lp[uv].uv.y * math.pi * size[1] * 0.05)
    m = bpy.data.meshes.new('tmp'); r.to_mesh(m); r.free(); bm.from_mesh(m); bpy.data.meshes.remove(m)

def part(name, bm, origin_mm, material, sharp_deg=None):
    """bmesh (set coordinates, mm) -> object in metres with its origin at origin_mm."""
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-5)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = Vector(origin_mm)
    me.transform(Matrix.Translation(-o)); me.transform(Matrix.Scale(MMS, 4))
    for p in me.polygons: p.use_smooth = True
    if sharp_deg: me.use_auto_smooth = True; me.auto_smooth_angle = math.radians(sharp_deg)
    me.materials.append(material)
    ob = bpy.data.objects.new(name, me); scn.collection.objects.link(ob); ob.location = o * MMS
    return ob

# ---------------------------------------------------------------- Frame
O = outline(); RIM = offset(O, LENS_IN)
bm = bmesh.new()
for s in (-1, 1):
    pts, fr = [], []
    for i, (u, v) in enumerate(RIM):
        c = Vector(lens_xyz(s, u, v, LENS_T / 2)); nrm = Vector(lens_normal(s, u, v))
        a, b = RIM[i - 1], RIM[(i + 1) % len(RIM)]
        t = (Vector(lens_xyz(s, *b, LENS_T / 2)) - Vector(lens_xyz(s, *a, LENS_T / 2))).normalized()
        side = t.cross(nrm).normalized()
        pts.append(c); fr.append((side, nrm))
    sweep(bm, pts, lambda i: (RIM_W, RIM_D), fr, closed=True, S=16)
    sweep(bm, end_path(s), lambda i: (END_R, END_R))
    sweep(bm, pad_arm_path(s), lambda i: (ARM_R, ARM_R), S=10)
    hx, hy, hz = s * HINGE[0], HINGE[1], HINGE[2]
    knuckle(bm, (hx, hy, hz), KN_R, KN_FRAME[0], KN_FRAME[1], KN_CONE)   # frame knuckle, slightly domed ends (the screw runs through it)
    sweep(bm, [(hx, hy + 3.9, hz), (hx, hy + 2.1, hz), (hx, hy + 0.2, hz)], lambda i: (0.8, 0.95), S=16)   # hinge leaf: end piece -> knuckle
    P, a, b, n = pad_axes(s)                                   # pad box (cup) on the arm end, gripping the pad's back
    ellipsoid(bm, Vector(P['c']) - n * PAD_CUP[0], (a, b, n), PAD_CUP[1:], 16, 10)
    for q in (pad_arm_path(s)[0], end_path(s)[0]): ellipsoid(bm, q, (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))), (WELD_R,) * 3, 12, 8)
for q in (brow_path()[0], brow_path()[-1], bridge_path()[0], bridge_path()[-1]):   # solder fillets into both rims
    ellipsoid(bm, q, (Vector((1, 0, 0)), Vector((0, 1, 0)), Vector((0, 0, 1))), (WELD_R * 1.1,) * 3, 12, 8)
sweep(bm, brow_path(), lambda i: (BROW_R, BROW_R))
sweep(bm, bridge_path(), lambda i: (BRIDGE_R, BRIDGE_R))
FRAME = part('Frame', bm, (0, 0, 0), GOLD)

# ---------------------------------------------------------------- Lenses
def lens(s):
    bm = bmesh.new(); uv = _uvl(bm)
    inner = offset(O, -LENS_V)                 # V-bevel edge (as a metal-frame lens): apex on the outline, in the rim groove
    cu = sum(u for u, v in O) / len(O); cv = sum(v for u, v in O) / len(O)
    K = 8; N = len(O)
    def surf(back):
        centre = bm.verts.new(lens_xyz(s, cu, cv, back)); rings = []
        for j in range(1, K + 1):
            f = j / K; rings.append([bm.verts.new(lens_xyz(s, cu + (u - cu) * f, cv + (v - cv) * f, back)) for u, v in inner])
        return centre, rings
    cF, rF = surf(0.0); cB, rB = surf(LENS_T)
    eA = [bm.verts.new(lens_xyz(s, u, v, LENS_T / 2)) for u, v in O]
    def F(vs):
        f = bm.faces.new(vs)
        for lp in f.loops: lp[uv].uv = ((lp.vert.co.x * s) * 0.05, lp.vert.co.z * 0.05)
        return f
    for c, rings, front in ((cF, rF, True), (cB, rB, False)):
        for i in range(N):
            i2 = (i + 1) % N
            F((c, rings[0][i], rings[0][i2]) if front else (c, rings[0][i2], rings[0][i]))
            for j in range(K - 1):
                a, b = rings[j], rings[j + 1]
                F((a[i], b[i], b[i2], a[i2]) if front else (a[i2], b[i2], b[i], a[i]))
    for A, B in ((rF[-1], eA), (eA, rB[-1])):
        for i in range(N):
            i2 = (i + 1) % N; F((A[i], B[i], B[i2], A[i2]))
    return part('Lens_' + ('R' if s > 0 else 'L'), bm, lens_xyz(s, cu, cv, LENS_T / 2), LENS, sharp_deg=20)
LENSES = [lens(-1), lens(1)]

# ---------------------------------------------------------------- Nose pads
PADS = []
for s in (-1, 1):
    P, a, b, n = pad_axes(s)
    bm = bmesh.new(); ellipsoid(bm, P['c'], (a, b, n), P['size'])
    PADS.append(part('NosePad_' + ('R' if s > 0 else 'L'), bm, P['c'], SILI))

# ---------------------------------------------------------------- Temples (+ tips)
TEMPLES, TIPS, LONG = [], [], []       # LONG = the long temple sizes (Temple150_L/R + TempleTip150_L/R, Temple155_*), same design, longer
BY_SIZE = {}                          # long size -> its temples + tips
for size, s in [(z, q) for z in TEMPLE_SIZES for q in (-1, 1)]:
    suf = '' if size == TEMPLE_SIZES[0] else '%d' % round(size)
    hx, hy, hz = s * HINGE[0], HINGE[1], HINGE[2]; H = Vector((hx, hy, hz))
    bm = bmesh.new()
    for z0, z1 in (KN_TOP, KN_BOT):
        cyl(bm, H, KN_R, z0, z1, r_in=KN_BORE)                                     # temple knuckles (bored)
        box(bm, (hx - 0.85, hy - 4.4, hz + z0 + 0.1), (hx + 0.85, hy - 0.9, hz + z1 - 0.1), 0.2)  # clevis lugs
    box(bm, (hx - 0.95, hy - 4.6, hz + KN_BOT[0] + 0.1), (hx + 0.95, hy - 3.2, hz + KN_TOP[1] - 0.1), 0.25)  # lug web
    cyl(bm, H, PIN_R, KN_BOT[0] - 0.2, KN_TOP[1] + 0.2)                            # screw shank
    cyl(bm, H, 0.95, KN_TOP[1] - 0.05, KN_TOP[1] + 0.35); cyl(bm, H, 0.95, KN_BOT[0] - 0.35, KN_BOT[0] + 0.05)  # screw head / nut
    path, L = temple_path(s, size=size)
    path = [H + Vector(p) for p in path]
    cut = next(i for i, l in enumerate(L) if l >= L[-1] - TIP_LEN)
    wire_end = next(i for i, l in enumerate(L) if l >= L[-1] - TIP_LEN + 4.0)       # wire runs 4 mm into the tip
    sweep(bm, path[:wire_end + 1], lambda i: (TEMPLE_R, TEMPLE_R))
    tmp = part('Temple' + suf + '_' + ('R' if s > 0 else 'L'), bm, H, GOLD); (LONG if suf else TEMPLES).append(tmp); BY_SIZE.setdefault(size, []).append(tmp)
    # tip: sleeve from 'cut' to the end, mouth 1.05 -> 1.7 over 2 mm, round end
    tp = path[cut:]; tl = [l - L[cut] for l in L[cut:]]; Lt = tl[-1]
    def r_tip(i):
        x = tl[i]
        if x < 2.0: r = TEMPLE_R + 0.03 + (TIP_R - TEMPLE_R - 0.03) * (x / 2.0)   # mouth hugs the wire
        elif x > Lt - TIP_R: r = max(0.25, TIP_R * math.sqrt(max(0.0, 1 - ((x - (Lt - TIP_R)) / TIP_R) ** 2)))
        else: r = TIP_R
        return (r, r)
    # finer samples near the round end
    bm = bmesh.new(); sweep(bm, tp, r_tip, S=16)
    tip = part('TempleTip' + suf + '_' + ('R' if s > 0 else 'L'), bm, tp[0], TIPM); tip.parent = tmp
    tip.location = tip.location - tmp.location; (LONG if suf else TIPS).append(tip); BY_SIZE[size].append(tip)

ALL = [FRAME] + LENSES + PADS + TEMPLES + TIPS
# ---------------------------------------------------------------- checks
bad = [o.name for o in ALL + LONG if not o.data.materials or any(m is None for m in o.data.materials)]
assert not bad, 'empty material slots: %s' % bad
bpy.context.view_layer.update()
info = {'note': 'metres, Blender axes: origin = bridge centre (top of the nose bridge bar), +x = wearer right, +y = wearer front, +z up',
        'pivots': {o.name: [round(c, 5) for c in o.matrix_world.translation] for o in ALL + LONG},
        'fold': 'Temple_R rotates -90 deg about its local z to fold, Temple_L +90 deg (0 = open, worn)',
        'sizes_mm': {'lens': [LENS_W, LENS_H], 'bridge': DBL, 'temple': TEMPLE_LEN, 'temple_sizes': list(TEMPLE_SIZES), 'frame_width': round(2 * (HINGE[0] + KN_R), 1)},
        'materials': {'Frame/Temple': 'M_Sunglass_Gold (variant M_Sunglass_Silver)', 'Lens': 'M_Sunglass_Lens (translucent)',
                      'NosePad': 'M_Sunglass_NosePad (translucent)', 'TempleTip': 'M_Sunglass_TempleTip'},
        'variants': dict([('Sunglasses.glb', 'temple size 141.7 mm (Temple_L/R, TempleTip_L/R)')] + [('Sunglasses_T%d.glb' % round(z), 'temple size %g mm (Temple%d_L/R, TempleTip%d_L/R); fit.json temple_size picks it' % (z, round(z), round(z))) for z in TEMPLE_SIZES[1:]]),
        'tris': {o.name: sum(len(p.vertices) - 2 for p in o.data.polygons) for o in ALL + LONG}}
json.dump(info, open(os.path.join(HERE, 'sizes.json'), 'w'), indent=1)
print('TRIS', info['tris'])
xs = [ (o.matrix_world @ v.co).x for o in ALL for v in o.data.vertices]
print('WIDTH_MM %.1f' % ((max(xs) - min(xs)) * 1000))

# parts in set millimetres for Art/Sunglasses/fit_check.py (vertices, vertex normals, triangles, pivots)
dump = {}
for o in ALL + LONG:
    me = o.data; me.calc_loop_triangles(); M = o.matrix_world
    dump[o.name] = {'v': [[round(c * 1000, 4) for c in M @ v.co] for v in me.vertices],
                    'n': [[round(c, 4) for c in (M.to_3x3() @ v.normal).normalized()] for v in me.vertices],
                    't': [list(t.vertices) for t in me.loop_triangles], 'pivot': [c * 1000 for c in M.translation]}
json.dump(dump, open(os.path.join(OUT, 'parts.json'), 'w'))

# ---------------------------------------------------------------- export + save
def export(objs, temples, fname):
    for o in bpy.context.scene.objects: o.select_set(False)
    for o in objs: o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, fname + '.glb'), export_format='GLB', use_selection=True, export_apply=True)
    for o in (FRAME, *temples): o.data.materials[0] = SILVER
    bpy.ops.export_scene.gltf(filepath=os.path.join(OUT, fname + '_Silver.glb'), export_format='GLB', use_selection=True, export_apply=True)
    for o in (FRAME, *temples): o.data.materials[0] = GOLD
export(ALL, TEMPLES, 'Sunglasses')
for z in TEMPLE_SIZES[1:]:                       # the long temple sizes (150-170 mm), each its own glb + .blend collection
    tl = [o for o in BY_SIZE[z] if o.name.startswith('Temple%d_' % round(z))]
    export([FRAME] + LENSES + PADS + BY_SIZE[z], tl, 'Sunglasses_T%d' % round(z))
    col = bpy.data.collections.new('Temple%d' % round(z)); scn.collection.children.link(col)   # kept apart in the .blend
    for o in BY_SIZE[z]: scn.collection.objects.unlink(o); col.objects.link(o)
    col.hide_render = True
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'Sunglasses.blend'))
print('SAVED')

# ---------------------------------------------------------------- one simple render (only with "-- render")
if 'render' in (sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []):
    w = bpy.data.worlds.new('W'); scn.world = w; w.use_nodes = True
    w.node_tree.nodes['Background'].inputs[0].default_value = (0.02, 0.02, 0.025, 1)
    bpy.ops.mesh.primitive_plane_add(size=1.0, location=(0, -0.05, -0.045)); fl = bpy.context.object
    fm = mat('M_floor', (0.06, 0.06, 0.065), 0.0, 0.6); fl.data.materials.append(fm)
    for loc, e, sz in (((0.25, 0.35, 0.3), 30, 0.25), ((-0.3, 0.1, 0.25), 12, 0.3), ((0.0, -0.3, 0.3), 10, 0.3)):
        ld = bpy.data.lights.new('L', 'AREA'); ld.energy = e; ld.size = sz; lo = bpy.data.objects.new('L', ld)
        scn.collection.objects.link(lo); lo.location = loc; lo.rotation_euler = (Vector((0, -0.03, 0)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cd = bpy.data.cameras.new('C'); cd.lens = 70; cam = bpy.data.objects.new('C', cd); scn.collection.objects.link(cam)
    cam.location = (0.20, 0.27, 0.10); cam.rotation_euler = (Vector((0.005, -0.045, -0.012)) - cam.location).to_track_quat('-Z', 'Y').to_euler()
    scn.camera = cam; scn.render.engine = 'CYCLES'; scn.cycles.device = 'CPU'; scn.cycles.samples = 48
    scn.render.resolution_x, scn.render.resolution_y = 1600, 900
    scn.render.filepath = os.path.join(HERE, 'Sunglasses-Render.png'); bpy.ops.render.render(write_still=True)
    tgt = Vector((0.040, -0.010, -0.008))                      # close view: right hinge + right nose pad
    cam.location = tgt + Vector((0.09, 0.11, 0.04)); cd.lens = 70
    cam.rotation_euler = (tgt - cam.location).to_track_quat('-Z', 'Y').to_euler()
    scn.render.filepath = os.path.join(HERE, 'Sunglasses-Render-Close.png'); bpy.ops.render.render(write_still=True)
    print('RENDERED')
