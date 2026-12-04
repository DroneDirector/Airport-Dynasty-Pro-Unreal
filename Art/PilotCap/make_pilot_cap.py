# Airline pilot's peaked cap (to-do 403, owner 2026-12-04): own model by script, Blender 3.3 headless.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/PilotCap/make_pilot_cap.py [-- render]
# Writes Art/PilotCap/PilotCap.blend + PilotCap.glb + Textures/T_PC_*.png; 'render' adds one check render to
# F:/ADP-Pictures/pilotcap/.
# Real metres. Origin = centre of the head ring (bottom of the band), Z up, front = -Y (Blender front view), so the
# cap is attached to the MetaHuman head bone with one offset. Inner band ring 58.3 cm round (oval 16.7 x 20.4 cm
# inside): a little larger than a MetaHuman head (about 56-57 cm). Crown top 25.2 x 27.5 cm, visor 6 cm deep.
# Parts (node names): Cap_Shell (band + crown, wool outside, satin lining + leather sweatband inside), Cap_Visor
# (patent black top, matte underside), Cap_Cord (two twisted gold cords, two strands each), Cap_Button_L/_R (one
# shared mesh = instanced), Cap_Badge (generic gold wings in the shape of the shirt wings, no airline mark).
import bpy, bmesh, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

ARGS = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
HERE = os.path.dirname(os.path.abspath(__file__))
TEX = HERE + '/Textures'
os.makedirs(TEX, exist_ok=True)
rnd = np.random.default_rng(403)

# ---------------------------------------------------------------- dimensions (metres)
BX, BY = 0.0865, 0.1045        # band OUTER semi-axes (across, front-back); the shell is 2.5 mm thick inward
HB = 0.055                     # band height (real caps 5-6 cm)
SHELL_T = 0.0025
CX, CY, CSHIFT = 0.125, 0.137, -0.012   # crown top rim semi-axes (25 x 27.4 cm), crown pulled 1.2 cm forward over the visor
H0, H1, DOME = 0.0905, 0.0105, 0.005     # rim height mean / front-back half difference, top dome
def rim_h(th): return H0 + H1 * math.cos(th)   # rim height: 10.1 cm at the front (stiffened), 8.0 cm at the back
VIS_D, VIS_TH, VIS_DROP = 0.057, 1.47, math.radians(36)  # visor depth at the front, half angle it spans, droop
N_AROUND = 128

def oval(th, ax, ay, shift=0.0): return Vector((ax * math.sin(th), -ay * math.cos(th) + shift, 0.0))
def oval_n(th, ax, ay):
    p = oval(th, ax, ay); n = Vector((p.x / ax ** 2, p.y / ay ** 2, 0.0)); return n.normalized()

# ---------------------------------------------------------------- textures (arrays are sRGB 0..1)
def save_img(name, arr, noncolor=False):
    h, w = arr.shape[:2]
    img = bpy.data.images.new(name, w, h, alpha=False)
    rgba = np.ones((h, w, 4), np.float32); rgba[..., :3] = np.clip(arr[..., :3], 0, 1)
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = TEX + '/' + name + '.png'; img.file_format = 'PNG'; img.save()
    if noncolor: img.colorspace_settings.name = 'Non-Color'
    return img

def nmap(h, s):
    gy, gx = np.gradient(h); n = np.dstack([-gx * s, -gy * s, np.ones_like(h)])
    return n / np.linalg.norm(n, axis=2, keepdims=True) * 0.5 + 0.5

def orm(h, rough, metal):
    return np.dstack([np.ones_like(h), np.clip(rough, 0, 1), np.full_like(h, metal)])

def blur(a, k=2):
    for _ in range(k): a = (a + np.roll(a, 1, 0) + np.roll(a, -1, 0) + np.roll(a, 1, 1) + np.roll(a, -1, 1)) / 5
    return a

def textures():
    R = 512; y, x = np.mgrid[0:R, 0:R] / R
    T = {}
    # wool gabardine (crown, band): fine 2/2 twill, about 30 ribs per cm on a 2 cm tile, plus fibre noise
    hw = 0.5 + 0.35 * np.sin(2 * math.pi * (x + y) * 60) + 0.15 * blur(rnd.normal(0, 1, (R, R)), 1)
    navy = np.array([0.035, 0.042, 0.075])   # very dark navy wool
    T['wool'] = (navy[None, None] * (0.80 + 0.20 * hw[..., None]), nmap(hw, 0.8), orm(hw, 0.72 + 0.08 * hw, 0.0))
    # satin lining: smooth, faint warp lines
    hl = 0.5 + 0.2 * np.sin(2 * math.pi * x * 200) + 0.05 * rnd.normal(0, 1, (R, R))
    T['lining'] = (np.array([0.10, 0.10, 0.12])[None, None] * (0.9 + 0.2 * hl[..., None]), nmap(hl, 0.3), orm(hl, 0.38 + 0.05 * hl, 0.0))
    # leather sweatband: pebbled grain
    hg = blur(rnd.normal(0, 1, (R, R)), 4); hg = (hg - hg.min()) / (np.ptp(hg) + 1e-9)
    T['sweat'] = (np.array([0.13, 0.08, 0.05])[None, None] * (0.8 + 0.35 * hg[..., None]), nmap(hg, 4.0), orm(hg, 0.5 + 0.2 * hg, 0.0))
    # patent visor: mirror black lacquer, very faint orange peel
    hp = blur(rnd.normal(0, 1, (R, R)), 6); hp = (hp - hp.min()) / (np.ptp(hp) + 1e-9)
    T['patent'] = (np.full((R, R, 3), 0.012), nmap(hp, 0.6), orm(hp, 0.05 + 0.03 * hp, 0.0))
    # visor underside: matte black leatherboard
    T['under'] = (np.full((R, R, 3), 0.03) * (0.9 + 0.2 * hg[..., None]), nmap(hg, 2.0), orm(hg, 0.7 + 0.1 * hg, 0.0))
    # brushed gold (badge, buttons): same gold as the shirt wings (Art/PilotUniform)
    gold = np.array([1.0, 0.71, 0.29])
    hm = np.repeat(rnd.normal(0, 1, (1, R)), R, 0) * 0.5 + rnd.normal(0, 0.2, (R, R))
    T['gold'] = (gold[None, None] * (0.92 + 0.04 * hm[..., None]), nmap(hm, 0.3), orm(hm, 0.2 + 0.04 * hm, 1.0))
    # gold cord thread: fine fibres along the strand (u around, v along: 1 tile = 1 cm of strand)
    hc = 0.5 + 0.45 * np.sin(2 * math.pi * (x * 3 + y * 1.5) * 12) + 0.1 * rnd.normal(0, 1, (R, R))
    T['cord'] = (gold[None, None] * (0.6 + 0.4 * np.clip(hc, 0, 1)[..., None]) ** 1.1, nmap(hc, 3.0), orm(hc, 0.25 + 0.2 * (1 - np.clip(hc, 0, 1)), 1.0))
    out = {}
    for k, (bc, n, o) in T.items():
        out[k] = (save_img('T_PC_%s_BC' % k.capitalize(), bc), save_img('T_PC_%s_N' % k.capitalize(), n, True),
                  save_img('T_PC_%s_ORM' % k.capitalize(), o, True))
    return out

def material(name, imgs, spec=0.5, coat=0.0, sheen=0.0):
    m = bpy.data.materials.new(name); m.use_nodes = True
    nt = m.node_tree; b = nt.nodes['Principled BSDF']
    bc = nt.nodes.new('ShaderNodeTexImage'); bc.image = imgs[0]
    nn = nt.nodes.new('ShaderNodeTexImage'); nn.image = imgs[1]
    om = nt.nodes.new('ShaderNodeTexImage'); om.image = imgs[2]
    nm = nt.nodes.new('ShaderNodeNormalMap'); sep = nt.nodes.new('ShaderNodeSeparateRGB')
    nt.links.new(bc.outputs['Color'], b.inputs['Base Color'])
    nt.links.new(nn.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
    nt.links.new(om.outputs['Color'], sep.inputs['Image'])
    nt.links.new(sep.outputs['G'], b.inputs['Roughness']); nt.links.new(sep.outputs['B'], b.inputs['Metallic'])
    b.inputs['Specular'].default_value = spec; b.inputs['Clearcoat'].default_value = coat
    b.inputs['Clearcoat Roughness'].default_value = 0.03; b.inputs['Sheen'].default_value = sheen; b.inputs['Sheen Tint'].default_value = 1.0
    return m

# ---------------------------------------------------------------- helpers
def new_obj(name, bm, mats):
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    for m in mats: me.materials.append(m)
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    for p in me.polygons: p.use_smooth = True
    me.use_auto_smooth = True; me.auto_smooth_angle = math.radians(40)
    return o

def apply_mods(o):
    bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
    for m in list(o.modifiers): bpy.ops.object.modifier_apply(modifier=m.name)

def grid_faces(bm, rows, closed):
    # rows: list of vertex rings (lists), faces between neighbouring rings; closed = the rings wrap around
    fs = []
    for a, b in zip(rows[:-1], rows[1:]):
        n = len(a)
        for i in range(n if closed else n - 1):
            j = (i + 1) % n
            fs.append(bm.faces.new((a[i], a[j], b[j], b[i])))
    return fs

def set_uv(bm, fn):
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for l in f.loops: l[uv].uv = fn(f, l)

def tree(o):
    # BVH of the object's mesh in world space (modifiers are applied already)
    bm = bmesh.new(); bm.from_mesh(o.data); bm.transform(o.matrix_world)
    t = BVHTree.FromBMesh(bm); bm.free(); return t

# ---------------------------------------------------------------- shell: band + crown (one surface, made solid)
def shell_profile(th):
    # points of one meridian from the band bottom, up the crown side, round the welt, over the top to near the centre
    B = oval(th, BX, BY); R = oval(th, CX, CY, CSHIFT); H = rim_h(th)
    Ct = Vector((0.0, CSHIFT, 0.0))
    pts = []
    for z in np.linspace(0.0, HB, 7):
        lean = 1.0 + 0.012 * (z / HB)                                  # the band opens 1 mm to the top
        pts.append(Vector((B.x * lean, B.y * lean, z)))
    Bt = Vector((B.x * 1.012, B.y * 1.012, HB))
    e = (R - Ct); e.z = 0; e.normalize()
    rw = 0.0045; Wc = R - e * 0.004; zc = H - 0.004                     # welt (piped top edge) centre
    a0 = math.radians(-60)
    Ws = Wc + e * rw * math.cos(a0); Ws.z = zc + rw * math.sin(a0)
    # crown side: cubic Bezier from the band top (going up) to the welt start (going up and out)
    P0, P3 = Bt, Ws
    side = (P3 - P0); side.z = 0
    # short crown wall (3-4 cm front, ~2 cm back): leaves the band 50 deg up-out, meets the welt at its own 30 deg
    L = (P3 - P0).length * 0.35
    P1 = P0 + (e * math.cos(math.radians(50)) + Vector((0, 0, math.sin(math.radians(50))))) * L
    P2 = P3 - (e * math.cos(math.radians(30)) + Vector((0, 0, math.sin(math.radians(30))))) * L
    for t in np.linspace(0, 1, 15)[1:]:
        u = 1 - t
        pts.append(P0 * u ** 3 + P1 * 3 * u * u * t + P2 * 3 * u * t * t + P3 * t ** 3)
    for a in np.linspace(a0, math.radians(90), 9)[1:]:
        p = Wc + e * rw * math.cos(a); p.z = zc + rw * math.sin(a); pts.append(p)
    # top: tilted plane (front higher) with an 8 mm dome; k = fraction of the way out to the welt
    Wt = Vector((Wc.x, Wc.y, 0)); k0 = (Wt - Ct).length / max((R - Ct).length, 1e-6)
    for k in np.linspace(k0, 0.04, 9)[1:]:
        q = Ct + (R - Ct) * k
        q.z = H0 + H1 * (-(q.y - CSHIFT) / CY) + 0.0005 + DOME * (1 - (k / k0) ** 2)   # tilted plane (front up) + dome
        pts.append(q)
    return pts

def build_shell(M):
    bm = bmesh.new()
    ths = [math.pi + 2 * math.pi * i / N_AROUND for i in range(N_AROUND)]   # i = 0 at the back: UV seam there
    prof = [shell_profile(th) for th in ths]
    rows = [[bm.verts.new(prof[i][j]) for i in range(N_AROUND)] for j in range(len(prof[0]))]
    grid_faces(bm, rows, True)
    top = bm.verts.new(Vector((0.0, CSHIFT, H0 + 0.0005 + DOME)))
    last = rows[-1]
    for i in range(N_AROUND): bm.faces.new((last[i], last[(i + 1) % N_AROUND], top))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    # outward check: a band face at the front must face -Y
    f0 = min(bm.faces, key=lambda f: (f.calc_center_median() - Vector((0, -BY, HB / 2))).length)
    if f0.normal.y > 0: bmesh.ops.reverse_faces(bm, faces=bm.faces)
    # UVs: the side (band + crown wall) unrolled by arc length round and length up; the top projected flat; tile 2 cm
    ring_len = {}
    for j, ring in enumerate(rows):
        acc = [0.0]
        for i in range(N_AROUND): acc.append(acc[-1] + (ring[(i + 1) % N_AROUND].co - ring[i].co).length)
        ring_len[j] = acc
    up = [0.0]
    for j in range(1, len(rows)): up.append(up[-1] + (rows[j][0].co - rows[j - 1][0].co).length)
    bm.verts.index_update()
    rowof = {v.index: (i, j) for j, ring in enumerate(rows) for i, v in enumerate(ring)}
    n_side = 7 + 14 + 4              # band + side + half the welt: unrolled; beyond that the top is projected
    def uvf(f, l):
        js = [rowof.get(x.index, (0, 99))[1] for x in f.verts]
        if max(js) <= n_side:
            i, j = rowof[l.vert.index]
            ic = [rowof[x.index][0] for x in f.verts]
            if max(ic) - min(ic) > N_AROUND // 2 and i == 0: i = N_AROUND   # wrap seam at the back
            ring = rows[j]
            return (ring_len[j][i] / 0.02, up[j] / 0.02)
        return (l.vert.co.x / 0.02, l.vert.co.y / 0.02)
    set_uv(bm, uvf)
    o = new_obj('Cap_Shell', bm, [M['wool'], M['lining'], M['sweat']])
    s = o.modifiers.new('solid', 'SOLIDIFY'); s.thickness = SHELL_T; s.offset = -1.0; s.use_rim = True
    s.material_offset = 1; s.material_offset_rim = 2; s.use_even_offset = True
    bv = o.modifiers.new('bevel', 'BEVEL'); bv.width = 0.0007; bv.segments = 2; bv.limit_method = 'ANGLE'
    bv.angle_limit = math.radians(50); bv.harden_normals = False
    apply_mods(o)
    # inside: below the band top = leather sweatband, above = satin lining
    me = o.data
    for p in me.polygons:
        if p.material_index == 1 and p.center.z < HB - 0.004: p.material_index = 2
    return o

# ---------------------------------------------------------------- visor (peak)
def build_visor(M):
    bm = bmesh.new(); NC, NR = 97, 9
    rows = []
    for r in range(NR):
        ring = []
        for c in range(NC):
            th = -VIS_TH + 2 * VIS_TH * c / (NC - 1)
            B = oval(th, BX, BY); n = oval_n(th, BX, BY)
            d = max(VIS_D * max(0.0, 1 - (th / VIS_TH) ** 2) ** 0.55, 0.0025)
            s = d * r / (NR - 1)
            p = B + n * (-0.0012 + s * math.cos(VIS_DROP))               # inner edge tucked 0.4 mm under the band
            p.z = -0.0004 - s * math.sin(VIS_DROP) - 1.0 * s * s                 # droops and curls down a little to the edge
            ring.append(bm.verts.new(p))
        rows.append(ring)
    grid_faces(bm, rows, False)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if sum(f.normal.z for f in bm.faces) < 0: bmesh.ops.reverse_faces(bm, faces=bm.faces)
    set_uv(bm, lambda f, l: (l.vert.co.x / 0.03, l.vert.co.y / 0.03))
    o = new_obj('Cap_Visor', bm, [M['patent'], M['under']])
    s = o.modifiers.new('solid', 'SOLIDIFY'); s.thickness = 0.0030; s.offset = -1.0; s.use_rim = True
    s.material_offset = 1; s.material_offset_rim = 0; s.use_even_offset = True
    bv = o.modifiers.new('bevel', 'BEVEL'); bv.width = 0.0011; bv.segments = 3; bv.limit_method = 'ANGLE'
    bv.angle_limit = math.radians(45)
    apply_mods(o)
    return o

# ---------------------------------------------------------------- twisted gold cords
CORD_TH = 1.33            # cords run from -CORD_TH to +CORD_TH round the front; the buttons sit at the ends
CORD_Z = (0.0095, 0.0170)
HR, SR, PITCH = 0.00135, 0.0013, 0.008      # helix radius, strand radius, twist pitch -> cord 5.3 mm thick
BTN_Z = sum(CORD_Z) / 2

def cord_path(z, n=260):
    P = []
    for t in np.linspace(-CORD_TH, CORD_TH, n):
        B = oval(t, BX * (1 + 0.012 * z / HB), BY * (1 + 0.012 * z / HB)); nn = oval_n(t, BX, BY)
        P.append((B + nn * (0.0009 + HR + SR) + Vector((0, 0, z)), nn))
    return P

def tube(bm, pts, refs, r, segs, uvl):
    rings = []
    for k, p in enumerate(pts):
        T = (pts[min(k + 1, len(pts) - 1)] - pts[max(k - 1, 0)]).normalized()
        N = refs[k] - T * refs[k].dot(T); N.normalize(); Bn = T.cross(N)
        rings.append([bm.verts.new(p + (N * math.cos(a) + Bn * math.sin(a)) * r)
                      for a in np.linspace(0, 2 * math.pi, segs, endpoint=False)])
    fs = grid_faces(bm, rings, True)
    for ring in (rings[0], rings[-1]):
        c = bm.verts.new(sum((v.co for v in ring), Vector()) / len(ring))
        # end caps pushed in a little: rounded strand ends
        T = (rings[1][0].co - rings[0][0].co) if ring is rings[0] else (rings[-2][0].co - rings[-1][0].co)
        c.co -= T.normalized() * r * 0.5
        for i in range(segs): bm.faces.new((ring[i], ring[(i + 1) % segs], c))
    return rings

def build_cords(M):
    bm = bmesh.new()
    for z in CORD_Z:
        path = cord_path(z)
        L = [0.0]
        for a, b in zip(path[:-1], path[1:]): L.append(L[-1] + (b[0] - a[0]).length)
        for ph in (0.0, math.pi):
            pts, refs = [], []
            for (c, nn), s in zip(path, L):
                T = Vector((nn.y, -nn.x, 0)); up = Vector((0, 0, 1))
                a = 2 * math.pi * s / PITCH + ph
                off = (nn * math.cos(a) + up * math.sin(a)) * HR
                pts.append(c + off); refs.append(off.normalized())
            tube(bm, pts, refs, SR, 10, L)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    # UV: cylinder-ish by position along the cord and round the strand (1 tile = 1 cm)
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        for l in f.loops:
            co = l.vert.co; th = math.atan2(co.x / BX, -co.y / BY)
            l[uv].uv = (th * 0.095 / 0.01, (co.z * 3.0 + (co - Vector((0, 0, co.z))).length) / 0.01)
    return new_obj('Cap_Cord', bm, [M['cord']])

def build_buttons(M):
    # one button mesh (14 mm gilt dome on a short shank), used twice (instanced); local +Z = out of the band
    bm = bmesh.new(); seg = 32
    back = 0.0009 + 2 * (HR + SR) + 0.0009          # button back clears the cords by 0.9 mm
    prof = [(0.0010, 0.0003), (0.0010, back - 0.0004), (0.0055, back), (0.0068, back + 0.0004), (0.0069, back + 0.0010),
            (0.0062, back + 0.0020), (0.0045, back + 0.0029), (0.0022, back + 0.0034), (0.0, back + 0.0035)]
    rings = []
    for r, z in prof:
        rings.append([bm.verts.new(Vector((r * math.cos(a), r * math.sin(a), z)))
                      for a in np.linspace(0, 2 * math.pi, seg, endpoint=False)])
    grid_faces(bm, rings, True)
    bm.faces.new(rings[0][::-1])
    bmesh.ops.pointmerge(bm, verts=rings[-1], merge_co=Vector((0, 0, prof[-1][1])))
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-7)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    set_uv(bm, lambda f, l: (l.vert.co.x / 0.02 + 0.5, l.vert.co.y / 0.02 + 0.5 + l.vert.co.z / 0.02))
    me_o = new_obj('Cap_Button_L', bm, [M['gold']])
    objs = [me_o]
    me_o2 = bpy.data.objects.new('Cap_Button_R', me_o.data); bpy.context.collection.objects.link(me_o2); objs.append(me_o2)
    for o, th in ((me_o, CORD_TH), (me_o2, -CORD_TH)):
        # button on the band surface at the cord ends (the shank's foot 0.3 mm off the wool)
        B = oval(th, BX * (1 + 0.012 * BTN_Z / HB), BY * (1 + 0.012 * BTN_Z / HB)); n = oval_n(th, BX, BY)
        z = n; x = Vector((0, 0, 1)).cross(z).normalized(); y = z.cross(x)
        o.matrix_world = Matrix.Translation(B + Vector((0, 0, BTN_Z))) @ Matrix((x, y, z)).transposed().to_4x4()
    return objs

# ---------------------------------------------------------------- badge: generic gold wings on the band front
def wings_parts(S):
    # the shirt-wing shape of Art/PilotUniform (round boss, three feather rows each side), in metres x S;
    # feathers kept 0.15 mm apart (grooves), boss domed; (outline [(x, z)], thickness)
    parts = []
    circ = [(0.0075 * S * math.cos(a), 0.0075 * S * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 36, endpoint=False)]
    parts.append((circ, 0.0024, True))
    rows = [(0.0020, 0.0070, 0.0370, 0.0035), (-0.0022, 0.0018, 0.0315, 0.0015), (-0.0062, -0.0024, 0.0255, 0.0)]
    for side in (1, -1):
        for y0, y1, xe, lift in rows:
            xs = np.linspace(0.0079, xe, 7)
            for k in range(6):
                a, b = xs[k] + 0.0001, xs[k + 1] - 0.0001
                sw0 = lift * (a / xe) ** 2; sw1 = lift * (b / xe) ** 2
                if k < 5: pts = [(a, y0 + sw0), (b, y0 + sw1), (b, y1 + sw1), (a, y1 + sw0)]
                else: pts = [(a, y0 + sw0), (b, (y0 + y1) / 2 + sw1 + 0.0005), (a, y1 + sw0)]
                pts = [(side * x * S, y * S) for x, y in pts]
                if side < 0: pts = pts[::-1]
                parts.append((pts, 0.0018 - 0.00012 * k, False))
    return parts

def build_badge(M, shell):
    S, ZC, GAP = 1.1, 0.036, 0.0009
    bvh = tree(shell)
    bm = bmesh.new()
    def place(x, z, h):
        loc, nrm, _, _ = bvh.ray_cast(Vector((x, -0.5, z + ZC)), Vector((0, 1, 0)))
        if loc is None: raise RuntimeError('badge ray miss at %.4f %.4f; shell bbox %s' % (x, z, [tuple(round(c, 3) for c in v) for v in shell.bound_box][::6]))
        return loc + nrm * (GAP + h)
    for pts, th, dome in wings_parts(S):
        # densify the outline so it follows the curved band
        dense = []
        for i in range(len(pts)):
            a, b = Vector(pts[i]), Vector(pts[(i + 1) % len(pts)])
            n = max(1, int((b - a).length / 0.0015))
            dense += [a.lerp(b, t / n) for t in range(n)]
        cx = sum(p.x for p in dense) / len(dense); cz = sum(p.y for p in dense) / len(dense)
        rmax = max((p - Vector((cx, cz))).length for p in dense)
        def hgt(x, z):
            if not dome: return th
            r = (Vector((x, z)) - Vector((cx, cz))).length / rmax
            return th + 0.0009 * (1 - r * r)
        # top cap = rings shrinking to the centre (convex outlines), bottom = flat ring + centre
        rings_top, rings_bot = [], []
        for f in (1.0, 0.92, 0.6, 0.25):
            ptsf = [Vector((cx, cz)) + (p - Vector((cx, cz))) * f for p in dense]
            rings_top.append([bm.verts.new(place(p.x, p.y, hgt(p.x, p.y) - (0.00025 if f == 1.0 else 0.0))) for p in ptsf])
        bot = [bm.verts.new(place(p.x, p.y, 0.0)) for p in dense]
        n = len(dense)
        grid_faces(bm, [bot] + rings_top, True)
        ct = bm.verts.new(place(cx, cz, hgt(cx, cz))); cb = bm.verts.new(place(cx, cz, 0.0))
        for i in range(n):
            bm.faces.new((rings_top[-1][i], rings_top[-1][(i + 1) % n], ct))
            bm.faces.new((bot[(i + 1) % n], bot[i], cb))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    set_uv(bm, lambda f, l: (l.vert.co.x / 0.02, l.vert.co.z / 0.02))
    o = new_obj('Cap_Badge', bm, [M['gold']])
    o.data.auto_smooth_angle = math.radians(35)
    return o

# ---------------------------------------------------------------- checks + render
def checks(objs):
    bad = []
    for o in objs:
        if any(s.material is None for s in o.material_slots) or not o.material_slots: bad.append('empty slot ' + o.name)
        used = {p.material_index for p in o.data.polygons}
        for i in range(len(o.material_slots)):
            if i not in used: bad.append('unused slot %s %d' % (o.name, i))
    # nothing through anything: every pair's evaluated surfaces must not overlap
    trees = {o.name: tree(o) for o in objs}
    names = list(trees)
    for i in range(len(names)):
        for j in range(i + 1, len(names)):
            if trees[names[i]].overlap(trees[names[j]]): bad.append('overlap %s %s' % (names[i], names[j]))
    ring = 2 * math.pi * math.sqrt(((BX - SHELL_T) ** 2 + (BY - SHELL_T) ** 2) / 2)
    print('PILOTCAP inner ring ~%.1f cm, checks: %s' % (ring * 100, bad or 'clean'))
    return bad

def render(objs):
    out = 'F:/ADP-Pictures/pilotcap'; os.makedirs(out, exist_ok=True)
    sc = bpy.context.scene
    sc.render.engine = 'CYCLES'; sc.cycles.device = 'CPU'; sc.cycles.samples = 96; sc.cycles.use_denoising = True
    sc.render.resolution_x, sc.render.resolution_y = 1600, 1000
    w = bpy.data.worlds.new('W'); w.use_nodes = True; w.node_tree.nodes['Background'].inputs[0].default_value = (0, 0, 0, 1)
    sc.world = w
    sc.view_settings.view_transform = 'Filmic'
    def light(name, loc, e, size):
        L = bpy.data.lights.new(name, 'AREA'); L.energy = e; L.size = size
        o = bpy.data.objects.new(name, L); sc.collection.objects.link(o); o.location = loc
        o.rotation_euler = (Vector((0, 0, 0.06)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    light('Key', (-0.6, -0.7, 0.7), 60, 0.6); light('Fill', (0.7, -0.4, 0.3), 18, 0.8); light('Rim', (0.3, 0.8, 0.6), 40, 0.5)
    cam = bpy.data.objects.new('Cam', bpy.data.cameras.new('Cam')); sc.collection.objects.link(cam); sc.camera = cam
    cam.data.lens = 70
    for tag, loc in (('front34', (-0.50, -0.80, 0.28)), ('side', (-0.97, -0.08, 0.12))):
        cam.location = loc
        cam.rotation_euler = (Vector((0, -0.04, 0.04)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
        sc.render.filepath = out + '/pilotcap_%s.png' % tag
        bpy.ops.render.render(write_still=True)
        print('PILOTCAP render', sc.render.filepath)

def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    T = textures()
    M = {'wool': material('M_Cap_Wool', T['wool'], spec=0.10, sheen=0.0), 'lining': material('M_Cap_Lining', T['lining']),
         'sweat': material('M_Cap_Sweatband', T['sweat']), 'patent': material('M_Cap_Patent', T['patent'], spec=0.6, coat=1.0),
         'under': material('M_Cap_VisorUnder', T['under']), 'gold': material('M_Cap_Gold', T['gold']),
         'cord': material('M_Cap_GoldCord', T['cord'])}
    shell = build_shell(M)
    objs = [shell, build_visor(M), build_cords(M)] + build_buttons(M) + [build_badge(M, shell)]
    root = bpy.data.objects.new('PilotCap', None); bpy.context.collection.objects.link(root)
    for o in objs: o.parent = root
    bad = checks(objs)
    bpy.ops.wm.save_as_mainfile(filepath=HERE + '/PilotCap.blend')
    bpy.ops.object.select_all(action='DESELECT')
    for o in objs + [root]: o.select_set(True)
    bpy.ops.export_scene.gltf(filepath=HERE + '/PilotCap.glb', export_format='GLB', use_selection=True, export_apply=True)
    for o in objs: print('PILOTCAP part %s tris=%d dims=%s' % (o.name, sum(len(p.vertices) - 2 for p in o.data.polygons),
                                                             tuple(round(d, 4) for d in o.dimensions)))
    if 'render' in ARGS: render(objs)

main()
