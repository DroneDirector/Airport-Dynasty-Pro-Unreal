# Pilot uniform add-ons (12-03): epaulettes (captain 4 bars / first officer 3), slim black tie with knot, tie bar,
# pilot wings, name badge, crew ID card on a belt clip, and a white collar closure under the knot (the Business Casual
# shirt is open at the neck). Own models, real sizes (cm here, metres in Blender), fitted per pilot to the shirt
# surfaces dumped by Tools/outfit_skin_probe.py (F:/ADP-Work/skin2/night/MH_0xx_pilot.json, bind pose, component
# space cm, +Y forward, Z up, +X = the person's left).
# Each part has one shape per body (M/F) made from the mean shirt surface of that body's pilots; per pilot a rigid
# placement (location, rotation, scale) is solved so the underside sits 0.5 mm over the shirt (never in it) with the
# smallest float, then checked against the real shirt mesh. Writes Art/PilotUniform/fit.json, PilotUniform.blend,
# F:/ADP-Work/pilot-uniform/*.glb, outlines.json (for make_blueprint.py) and, with 'render', two preview renders.
#   blender -b --python Art/PilotUniform/make_pilot_uniform.py -- [render]
import bpy, bmesh, json, math, os, sys
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

REPO = 'C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal'
ART = REPO + '/Art/PilotUniform'
TEX = ART + '/Textures'
OUT = 'F:/ADP-Work/pilot-uniform'
PROBE = 'F:/ADP-Work/skin2/night/MH_%s_pilot.json'
ARGS = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
PIDS = ['%03d' % i for i in range(60, 76)]
PRED = []
GAP = 0.14          # cm: wanted clearance under every part (1.4 mm: inside the 0.5-2 mm band, clear of find_zfight's 0.8 mm)
os.makedirs(TEX, exist_ok=True); os.makedirs(OUT, exist_ok=True)

roster = {p['name'][3:6]: p for p in json.load(open(REPO + '/Data/people-roster.json')) if p.get('role') == 'pilot'}
def rank_of(pid):
    r = roster.get(pid, {}).get('rank')
    if r: return 'captain' if 'capt' in str(r).lower() else 'first_officer'
    return 'captain' if int(pid) % 2 == 0 else 'first_officer'

# ---------------------------------------------------------------- pilot surfaces
def load(pid):
    d = json.load(open(PROBE % pid))
    C = np.array(d['cloth']['v']); Ct = d['cloth']['t']
    B = np.array(d['body']['v']); F = np.array(d['face']['v'])
    S = np.vstack([B, F]); St = d['body']['t'] + [[a + len(B), b + len(B), c + len(B)] for a, b, c in d['face']['t']]
    P = dict(pid=pid, C=C, Ct=Ct, S=S, St=St, female=bool(roster.get(pid, {}).get('female')))
    P['bc'] = BVHTree.FromPolygons([Vector(v) for v in C], Ct)
    P['bs'] = BVHTree.FromPolygons([Vector(v) for v in S], St)
    P['top'] = C[:, 2].max()
    return P

def cast(bvhs, p, d, far=40.0):
    best = None
    for b in bvhs:
        h = b.ray_cast(p, d, far)
        if h[0] is not None and (best is None or h[3] < best[3]): best = h
    return best

def v_halfwidth(P, z):
    C = P['C']; m = (np.abs(C[:, 2] - z) < 0.5) & (C[:, 1] > 0)
    return np.abs(C[m, 0]).min() if m.any() else 99

def ridge(P, s):
    pts = []
    for x in np.arange(6, 25.01, 0.5):
        best = None
        for y in np.arange(-9, 9.01, 0.5):
            h = P['bc'].ray_cast(Vector((s * x, y, 260)), Vector((0, 0, -1)))
            if h[0] is not None and (best is None or h[0].z > best.z): best = h[0]
        if best is not None: pts.append(best)
    return pts

def field(bvhs, o, U, V, N, us, vs, lift=6.0):
    H = np.full((len(us), len(vs)), np.nan)
    for i, u in enumerate(us):
        for j, v in enumerate(vs):
            h = cast(bvhs, o + U * float(u) + V * float(v) + N * lift, -N, lift * 3)
            if h is not None: H[i, j] = lift - h[3]
    return H

def frame(U, Nh):
    U = U.normalized(); N = (Nh - U * Nh.dot(U)).normalized(); V = N.cross(U)
    return U, V, N

def detrend(H, uu, vv):
    m = ~np.isnan(H); A = np.c_[np.ones(m.sum()), uu[m], vv[m]]
    c = np.linalg.lstsq(A, H[m], rcond=None)[0]
    return H - (c[0] + c[1] * uu + c[2] * vv)

def upper_hull(u, h):
    # taut line over the profile (a tie hangs over the chest, it does not follow hollows)
    pts = [(a, b) for a, b in zip(u, h) if not np.isnan(b)]
    hull = []
    for p in pts:
        while len(hull) >= 2 and (hull[-1][0] - hull[-2][0]) * (p[1] - hull[-2][1]) - (hull[-1][1] - hull[-2][1]) * (p[0] - hull[-2][0]) >= 0:
            hull.pop()
        hull.append(p)
    hu, hh = zip(*hull)
    return np.interp(u, hu, hh)

# ---------------------------------------------------------------- per-pilot placement frames
EP_L, EP_W = 13.5, 5.0
NU_E, NV_E = 28, 11
def epaulette_frames(P):
    out = {}
    for side, s in (('L', 1), ('R', -1)):
        R = ridge(P, s); xs = [abs(p.x) for p in R]; zs = [p.z for p in R]
        i0 = next(i for i in range(len(R) - 2) if xs[i] >= 7 and zs[i] - zs[i + 2] < 1.2)
        def collar_on(p):
            for dx in (0.0, 0.5):
                for dy in np.arange(-1.5, 1.51, 0.5):
                    q = Vector((p.x + s * dx, p.y + dy, 260))
                    hs = P['bs'].ray_cast(q, Vector((0, 0, -1))); n = 0; z = 260.0
                    if hs[0] is None: continue
                    while n < 4:   # cloth layers above the skin: 2 or more = the collar leaf lies over the shoulder here
                        hc = P['bc'].ray_cast(Vector((q.x, q.y, z)), Vector((0, 0, -1)))
                        if hc[0] is None or hc[0].z < hs[0].z: break
                        n += 1; z = hc[0].z - 0.02
                    if n >= 2: return True
            return False
        sx = 0.3
        while sx < 1.8 and collar_on(R[i0] + Vector((s * sx, 0, 0))): sx += 0.25
        P.setdefault('ep_shift', {})[side] = sx - 0.3
        start = R[i0] + Vector((s * sx, 0, 0))
        start = P['bc'].ray_cast(Vector((start.x, start.y, 260)), Vector((0, 0, -1)))[0]
        L = 0; end = start; prev = start
        for p in R[i0 + 1:]:
            if abs(p.x) <= abs(start.x) + 0.1: continue
            if (p.z - prev.z) / max(abs(p.x - prev.x), 1e-3) < -1.0: break     # past 45 deg: the arm
            seg = (p - prev).length
            if L + seg > EP_L: end = prev + (p - prev) * ((EP_L - L) / seg); L = EP_L; break
            L += seg; end = p; prev = p
        Lp = max(min(L, EP_L), 11.5)   # real 13.5 cm, shorter (down to 11.5) where the shoulder point comes sooner: never down the arm
        U, V, N = frame(end - start, Vector((0, 0, 1)))
        if V.y < 0: pass    # V points to the back on one side: shapes are made symmetric across V
        out['Epaulette_' + side] = dict(o=start, U=U, V=V, N=N, L=Lp, L0=EP_L,
                                        us=np.linspace(0, 1, NU_E), vs=np.linspace(-EP_W / 2, EP_W / 2, NV_E), bvhs=[P['bc']])
    return out

def chest_frame(P, x, z, Uhint):
    h = cast([P['bc']], Vector((x, 40, z)), Vector((0, -1, 0)), 80)
    o = h[0]; n = Vector((0, 0, 0))
    for dx in (-1.5, 0, 1.5):
        for dz in (-1, 0, 1):
            hh = cast([P['bc']], Vector((x + dx, 40, z + dz)), Vector((0, -1, 0)), 80)
            if hh is not None: n += hh[1]
    n = n.normalized()
    if n.y < 0: n = -n        # the shirt's normals point inward
    U, V, N = frame(Uhint - n * Uhint.dot(n), n)
    return o, U, V, N

def collar_fill(P, kt, vb):
    # white shirt closure under the knot: skin + 4 mm where the open collar shows skin, tucked 2.5 mm under the shirt edges
    xs = np.arange(-8, 8.01, 0.4); nz = int((kt + 3.0 - vb) / 0.4) + 1
    ZS = [np.linspace(vb - 1.0, kt + 0.3 + 0.3 * abs(x), nz) for x in xs]   # rows end exactly on the cut line
    zs = ZS[0]
    Y = np.full((len(xs), len(zs)), np.nan); openm = np.zeros_like(Y, bool)
    for i, x in enumerate(xs):
        for j, z in enumerate(ZS[i]):
            hs = cast([P['bs']], Vector((x, 40, z)), Vector((0, -1, 0)), 80)
            if hs is None: continue
            hc = cast([P['bc']], Vector((x, 40, z)), Vector((0, -1, 0)), 80)
            sy = hs[0].y
            if hc is None or hc[0].y < sy: openm[i, j] = True; Y[i, j] = sy + 0.4
            else:
                y = min(sy + 0.4, hc[0].y - 0.25)
                if y > sy + 0.15: Y[i, j] = y
    near = np.zeros_like(openm)
    for di in range(-3, 4):
        for dj in range(-3, 4):
            near |= np.roll(np.roll(openm, di, 0), dj, 1)
    Y[~near] = np.nan
    for _ in range(3):   # light smoothing, never below the skin offset nor through the shirt
        Ys = Y.copy()
        for i in range(1, len(xs) - 1):
            for j in range(1, len(zs) - 1):
                nb = [Y[i + a, j + b] for a, b in ((1, 0), (-1, 0), (0, 1), (0, -1)) if not np.isnan(Y[i + a, j + b])]
                if not np.isnan(Y[i, j]) and nb: Ys[i, j] = min(Y[i, j], 0.5 * Y[i, j] + 0.5 * np.mean(nb)) if not openm[i, j] else 0.5 * Y[i, j] + 0.5 * np.mean(nb)
        Y = Ys
    verts, faces, idx = [], [], {}
    for i, x in enumerate(xs):
        for j, z in enumerate(ZS[i]):
            if not np.isnan(Y[i, j]): idx[i, j] = len(verts); verts.append((x, Y[i, j], z))
    for i in range(len(xs) - 1):
        for j in range(len(zs) - 1):
            q = [(i, j), (i + 1, j), (i + 1, j + 1), (i, j + 1)]
            if all(k in idx for k in q): faces.append([idx[k] for k in q])
    return verts, faces

def pilot_frames(P):
    F = epaulette_frames(P)
    zt = P['top']; kt = vb = None
    for z in np.arange(zt - 1, zt - 35, -0.5):
        hw = v_halfwidth(P, z)
        if kt is None and hw <= 4.5: kt = z
        if hw <= 0.3: vb = z; break
    if vb is None: vb = kt - 15
    P['kt'], P['vb'] = kt, vb
    P['fill'] = collar_fill(P, kt, vb)
    fv, ff = P['fill']
    P['bf'] = BVHTree.FromPolygons([Vector(v) for v in fv], ff)
    waist = zt * 0.66
    P['waist'] = waist
    h = cast([P['bf'], P['bc']], Vector((0, 40, kt - 0.6)), Vector((0, -1, 0)), 80)
    o = h[0]; tip = cast([P['bc']], Vector((0, 40, waist + 2)), Vector((0, -1, 0)), 80)[0]
    U, V, N = frame(tip - o, Vector((0, 1, 0)))
    Lt = (tip - o).length
    F['Tie'] = dict(o=o, U=U, V=V, N=N, L=Lt, us=np.linspace(0, 1, 90), vs=np.linspace(-2.8, 2.8, 15),
                    bvhs=[P['bf'], P['bc']])
    rz = cast([P['bc']], Vector((10, 0, 260)), Vector((0, 0, -1)), 400)[0].z
    for name, x in (('Wings', 9.0), ('NameBadge', -9.0)):
        o, U, V, N = chest_frame(P, x, rz - 14, Vector((1, 0, 0)))
        F[name] = dict(o=o - U * 3.75 if name == 'Wings' else o - U * 3.5, U=U, V=V, N=N,
                       L=7.5 if name == 'Wings' else 7.0, us=np.linspace(0, 1, 16), vs=np.linspace(-1.0, 1.0, 5), bvhs=[P['bc']])
    o, U, V, N = chest_frame(P, -9.0, rz - 16.0, Vector((0, 0, -1)))   # clip on the right breast pocket edge, under the badge
    F['CrewID'] = dict(o=o, U=U, V=V, N=N, L=12.0, us=np.linspace(0, 1, 14), vs=np.linspace(-2.7, 2.7, 7), bvhs=[P['bc']])
    for k, f in F.items():
        uu, vv = np.meshgrid(f['us'] * f['L'], f['vs'], indexing='ij')
        f['H'] = field(f['bvhs'], f['o'], f['U'], f['V'], f['N'], f['us'] * f['L'], f['vs'])
        if f.get('hull'):
            cen = np.abs(f['vs']) <= 1.6
            col = np.where(f['us'] * f['L'] <= 6.0, np.nanmax(f['H'][:, cen], axis=1), np.nanmax(f['H'], axis=1))
            f['H'] = np.repeat(upper_hull(f['us'] * f['L'], col)[:, None], len(f['vs']), 1)
        f['uu'], f['vv'] = uu, vv
    return F

def conform(f):
    # the part's underside = this pilot's shirt, lightly smoothed, never below it, plus the clearance
    H = f['H'].copy()
    for i in range(H.shape[0]):
        if np.isnan(H[i]).all(): H[i] = np.nanmean(H)
        else: H[i][np.isnan(H[i])] = np.nanmax(H[i])
    Hs = H.copy()
    for _ in range(2):
        pd = np.pad(Hs, 1, mode='edge')
        Hs = (pd[:-2, 1:-1] + pd[2:, 1:-1] + pd[1:-1, :-2] + pd[1:-1, 2:] + 4 * pd[1:-1, 1:-1]) / 8
    return np.maximum(Hs, H) + GAP

def solve(f, S):
    H, uu, vv = f['H'], f['uu'], f['vv']; m = ~np.isnan(H)
    h, u, v, s = H[m], uu[m], vv[m], S[m]
    A = np.linspace(-0.12, 0.12, 49)[:, None, None]; B = np.linspace(-0.12, 0.12, 49)[None, :, None]
    best = None
    for k in np.linspace(0.6, 1.4, 17):
        c = k * s[None, None, :] + A * u[None, None, :] + B * v[None, None, :] - h[None, None, :]
        rng = c.max(2) - c.min(2); i, j = np.unravel_index(np.argmin(rng), rng.shape)
        if best is None or rng[i, j] < best[0]:
            best = (rng[i, j], k, A[i, 0, 0], B[0, j, 0], GAP - c[i, j].min())
    PRED.append(best[0] + GAP)
    return best[1:]

# ---------------------------------------------------------------- textures (generated, tiled per cm)
def save_img(name, arr, noncolor=False):
    hgt, wid = arr.shape[:2]
    img = bpy.data.images.new(name, wid, hgt, alpha=False)
    rgba = np.ones((hgt, wid, 4), np.float32); rgba[..., :3] = arr[..., :3]
    img.pixels.foreach_set(rgba.ravel())
    img.filepath_raw = TEX + '/' + name + '.png'; img.file_format = 'PNG'; img.save()
    if noncolor: img.colorspace_settings.name = 'Non-Color'
    return img

def normal_from_height(h, strength):
    gy, gx = np.gradient(h)
    n = np.dstack([-gx * strength, -gy * strength, np.ones_like(h)])
    n /= np.linalg.norm(n, axis=2, keepdims=True)
    return n * 0.5 + 0.5

def to_lin(c): return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)

def make_textures():
    R = 512; y, x = np.mgrid[0:R, 0:R] / R
    rnd = np.random.default_rng(7)
    T = {}
    # metallic braid: one tile = 1 cm along the bar x full bar width; chevron threads, rolled edges
    chev = np.where(y < 0.5, y, 1 - y)
    th = 0.5 + 0.5 * np.sin(2 * math.pi * (x * 14 + chev * 6))
    edge = np.clip(np.minimum(y, 1 - y) / 0.08, 0, 1) ** 0.5
    mid = 1 - np.exp(-((y - 0.5) / 0.015) ** 2) * 0.6
    hb = th * edge * mid + rnd.normal(0, 0.03, (R, R))
    gold = np.array([1.0, 0.71, 0.29])
    T['braid_bc'] = save_img('T_PU_Braid_BC', gold[None, None, :] * (0.55 + 0.45 * hb[..., None]) ** 1.2)
    T['braid_n'] = save_img('T_PU_Braid_N', normal_from_height(hb, 6.0), True)
    T['braid_orm'] = save_img('T_PU_Braid_ORM', np.dstack([np.ones_like(hb), 0.22 + 0.25 * (1 - hb), np.ones_like(hb)]), True)
    # wool twill (slide), one tile = 2 cm
    # 2/2 twill: warp and weft threads crossing (about 30 threads per cm), slight fibre noise
    wa = np.sin(2 * math.pi * (x * 60 + y * 30)); we = np.sin(2 * math.pi * (y * 60 - x * 30))
    hw = np.clip(0.5 + 0.25 * wa + 0.25 * we + rnd.normal(0, 0.08, (R, R)), 0, 1)
    navy = np.array([0.026, 0.030, 0.052])   # sRGB, deep navy wool
    T['wool_bc'] = save_img('T_PU_Wool_BC', navy[None, None, :] * (0.85 + 0.3 * hw[..., None]))
    T['wool_n'] = save_img('T_PU_Wool_N', normal_from_height(hw, 0.9), True)
    T['wool_orm'] = save_img('T_PU_Wool_ORM', np.dstack([np.ones_like(hw), 0.86 + 0.08 * hw, np.zeros_like(hw)]), True)
    # silk tie, fine diagonal rib, one tile = 2 cm
    # woven tie fabric: fine diagonal rib (about 40 per cm) over a plain weave, navy-black
    hs = np.clip(0.55 + 0.3 * np.sin(2 * math.pi * (x - y) * 80) + 0.15 * np.sin(2 * math.pi * x * 120) * np.sin(2 * math.pi * y * 120)
                 + rnd.normal(0, 0.05, (R, R)), 0, 1)
    tie = np.array([0.020, 0.022, 0.034])    # sRGB
    T['silk_bc'] = save_img('T_PU_Silk_BC', tie[None, None, :] * (0.85 + 0.3 * hs[..., None]))
    T['silk_n'] = save_img('T_PU_Silk_N', normal_from_height(hs, 0.7), True)
    T['silk_orm'] = save_img('T_PU_Silk_ORM', np.dstack([np.ones_like(hs), 0.66 + 0.12 * (1 - hs), np.zeros_like(hs)]), True)
    # brushed gold metal (wings, tie bar, badge rim), one tile = 2 cm
    hm = np.repeat(rnd.normal(0, 1, (1, R)), R, 0) * 0.5 + rnd.normal(0, 0.2, (R, R))
    T['metal_bc'] = save_img('T_PU_GoldMetal_BC', gold[None, None, :] * (0.92 + 0.04 * hm[..., None]))
    T['metal_n'] = save_img('T_PU_GoldMetal_N', normal_from_height(hm, 0.3), True)
    T['metal_orm'] = save_img('T_PU_GoldMetal_ORM', np.dstack([np.ones_like(hm), 0.2 + 0.04 * hm, np.ones_like(hm)]), True)
    # black enamel plate
    T['enamel_bc'] = save_img('T_PU_Enamel_BC', np.full((64, 64, 3), 0.01))
    T['enamel_n'] = save_img('T_PU_Enamel_N', np.dstack([np.full((64, 64), 0.5)] * 2 + [np.ones((64, 64))]), True)
    T['enamel_orm'] = save_img('T_PU_Enamel_ORM', np.dstack([np.ones((64, 64)), np.full((64, 64), 0.3), np.zeros((64, 64))]), True)
    # crew card face: white card, navy band, grey photo box, generic lines; no logo, no real name
    cw, ch = 344, 548
    card = np.ones((ch, cw, 3)) * 0.92
    card[:110] = to_lin(np.array([0.08, 0.16, 0.36]))
    card[150:330, 30:170] = 0.35
    for r0 in (360, 400, 440):
        card[r0:r0 + 14, 30:300] = 0.25
    yy, xx = np.mgrid[0:ch, 0:cw]
    for cx0 in range(40, 300, 46):   # the word-free "CREW" bars on the band: simple white blocks
        card[45:70, cx0:cx0 + 30] = 0.95
    T['card_bc'] = save_img('T_PU_CrewCard_BC', card[::-1])
    T['card_n'] = T['enamel_n']
    T['card_orm'] = save_img('T_PU_CrewCard_ORM', np.dstack([np.ones((64, 64)), np.full((64, 64), 0.45), np.zeros((64, 64))]), True)
    # shirt cotton for the collar closure (white, same as the Business Casual shirt colour)
    hc = rnd.normal(0, 1, (R, R)) * 0.3 + 0.5 + 0.2 * np.sin(2 * math.pi * x * 90)
    T['cotton_bc'] = save_img('T_PU_Cotton_BC', np.full((R, R, 3), 0.83) * (0.97 + 0.03 * hc[..., None]))
    T['cotton_n'] = save_img('T_PU_Cotton_N', normal_from_height(hc, 0.5), True)
    T['cotton_orm'] = save_img('T_PU_Cotton_ORM', np.dstack([np.ones((R, R)), np.full((R, R), 0.85), np.zeros((R, R))]), True)
    return T

def material(name, T, key, two_sided=False, sheen=0.0, spec=0.5):
    m = bpy.data.materials.new(name); m.use_nodes = True; m.use_backface_culling = not two_sided
    nt = m.node_tree; b = nt.nodes['Principled BSDF']
    bc = nt.nodes.new('ShaderNodeTexImage'); bc.image = T[key + '_bc']
    nn = nt.nodes.new('ShaderNodeTexImage'); nn.image = T[key + '_n']
    orm = nt.nodes.new('ShaderNodeTexImage'); orm.image = T[key + '_orm']
    nm = nt.nodes.new('ShaderNodeNormalMap'); sep = nt.nodes.new('ShaderNodeSeparateRGB')
    nt.links.new(bc.outputs['Color'], b.inputs['Base Color'])
    nt.links.new(nn.outputs['Color'], nm.inputs['Color']); nt.links.new(nm.outputs['Normal'], b.inputs['Normal'])
    nt.links.new(orm.outputs['Color'], sep.inputs['Image'])
    nt.links.new(sep.outputs['G'], b.inputs['Roughness']); nt.links.new(sep.outputs['B'], b.inputs['Metallic'])
    b.inputs['Sheen'].default_value = sheen; b.inputs['Specular'].default_value = spec
    return m

# ---------------------------------------------------------------- shape building (local cm: X length, Y across, Z out)
HF = [None]   # when set: exact height of this pilot's shirt under (u, v), straight from the scan

def make_hf(f, S):
    cache = {}
    def hf(un, v):
        key = (round(un, 5), round(v, 4))
        if key in cache: return cache[key]
        u = un * f['L']; hs = []
        for du, dv in ((0, 0), (0.25, 0), (-0.25, 0), (0, 0.25), (0, -0.25)):
            h = cast(f['bvhs'], f['o'] + f['U'] * (u + du) + f['V'] * (v + dv) + f['N'] * 6.0, -f['N'], 18.0)
            hs.append(None if h is None else 6.0 - h[3])
        best = hs[0]
        if best is not None:   # bridge a narrow wrinkle valley (chord of opposite neighbours above the centre), no slope bias
            for a, b in ((1, 2), (3, 4)):
                if hs[a] is not None and hs[b] is not None: best = max(best, min(hs[a], hs[b]))   # a step is not a valley
        if best is None: best = float(sample_S_grid(S, f['us'], f['vs'], np.array([un]), np.array([v]))[0]) - GAP
        cache[key] = best + GAP
        return cache[key]
    return hf

def sample_S(S, us, vs, uq, vq):
    if HF[0] is not None:
        uq, vq = np.broadcast_arrays(np.asarray(uq, float), np.asarray(vq, float))
        return np.array([HF[0](float(a), float(b)) for a, b in zip(uq.ravel(), vq.ravel())])
    return sample_S_grid(S, us, vs, uq, vq)

def sample_S_grid(S, us, vs, uq, vq):
    # bilinear lookup in the mean shape (us normalised 0..1, vs cm)
    uq = np.clip(uq, us[0], us[-1]); vq = np.clip(vq, vs[0], vs[-1])
    fi = np.interp(uq, us, np.arange(len(us))); fj = np.interp(vq, vs, np.arange(len(vs)))
    i0 = np.clip(np.floor(fi).astype(int), 0, len(us) - 2); j0 = np.clip(np.floor(fj).astype(int), 0, len(vs) - 2)
    a = fi - i0; b = fj - j0
    return (S[i0, j0] * (1 - a) * (1 - b) + S[i0 + 1, j0] * a * (1 - b) + S[i0, j0 + 1] * (1 - a) * b + S[i0 + 1, j0 + 1] * a * b)

def obj_from(name, verts, faces, uvs, mats, fmat=None, smooth=True):
    me = bpy.data.meshes.new(name)
    me.from_pydata([(x * 0.01, y * 0.01, z * 0.01) for x, y, z in verts], [], faces)
    uvl = me.uv_layers.new(name='UVMap')
    for poly in me.polygons:
        for li in poly.loop_indices: uvl.data[li].uv = uvs[me.loops[li].vertex_index]
    for m in mats: me.materials.append(m)
    if fmat is not None:
        for poly, mi in zip(me.polygons, fmat): poly.material_index = mi
    for p in me.polygons: p.use_smooth = smooth
    o = bpy.data.objects.new(name, me); bpy.context.scene.collection.objects.link(o)
    return o

class MB:   # tiny mesh builder: verts, faces, uvs, face material
    def __init__(s): s.v, s.f, s.uv, s.m = [], [], [], []
    def add(s, p, uv): s.v.append(tuple(float(c) for c in p)); s.uv.append(tuple(float(c) for c in uv)); return len(s.v) - 1
    def face(s, idx, mi=0): s.f.append(list(idx)); s.m.append(mi)

def slab(mb, outline, zbot, ztop, mi_top, mi_side, mi_bot, uvscale, grid=None, bevel=0.06):
    # closed plate: outline (closed list of (x,y)), zbot/ztop functions of (x,y); top face gridded via fan of rings
    # rings shrink toward the centre so the curved surfaces follow zbot/ztop, plus a bevel ring on top and bottom
    cx = sum(p[0] for p in outline) / len(outline); cy = sum(p[1] for p in outline) / len(outline)
    rings = [1.0 - bevel * k for k in (0, 1)] + list(np.linspace(1.0 - 2 * bevel, 0.02, 8))
    def ring(scale, zf, inset):
        return [(cx + (x - cx) * scale, cy + (y - cy) * scale) for x, y in outline]
    def surf(zf, up, mi):
        ids = []
        for r, sc in enumerate(rings):
            pts = ring(sc, zf, r)
            off = (-1 if up else 1) * (bevel * 0.5 if r == 0 else 0)
            ids.append([mb.add((x, y, zf(x, y) + off), (x * uvscale, y * uvscale)) for x, y in pts])
        c = mb.add((cx, cy, zf(cx, cy)), (cx * uvscale, cy * uvscale))
        n = len(outline)
        for r in range(len(rings) - 1):
            for i in range(n):
                q = [ids[r][i], ids[r][(i + 1) % n], ids[r + 1][(i + 1) % n], ids[r + 1][i]]
                mb.face(q if up else q[::-1], mi_side if (r == 0) else mi)
        for i in range(n):
            t = [ids[-1][i], ids[-1][(i + 1) % n], c]
            mb.face(t if up else t[::-1], mi)
        return ids[0]
    top = surf(ztop, True, mi_top); bot = surf(zbot, False, mi_bot)
    n = len(outline)
    for i in range(n):
        mb.face([bot[i], bot[(i + 1) % n], top[(i + 1) % n], top[i]], mi_side)

def rounded_rect(x0, x1, y0, y1, r, nseg=5):
    pts = []
    for cx, cy, a0 in ((x1 - r, y1 - r, 0), (x0 + r, y1 - r, 90), (x0 + r, y0 + r, 180), (x1 - r, y0 + r, 270)):
        for k in range(nseg + 1):
            a = math.radians(a0 + 90 * k / nseg); pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts[::-1] if False else pts

def dense(outline, step=0.4):
    out = []
    for i in range(len(outline)):
        a = outline[i]; b = outline[(i + 1) % len(outline)]
        n = max(1, int(math.hypot(b[0] - a[0], b[1] - a[1]) / step))
        for k in range(n): out.append((a[0] + (b[0] - a[0]) * k / n, a[1] + (b[1] - a[1]) * k / n))
    return out

def build_epaulette(name, S, us, vs, bars, M, L=EP_L):
    # slide 13.5 x 5 cm, 4.5 mm thick, navy wool; button at the collar end; gold braid bars near the sleeve end
    mb = MB(); zf = lambda x, y: float(sample_S(S, us, vs, np.array([x / L]), np.array([y]))[0])
    out = dense(rounded_rect(0.0, L, -EP_W / 2, EP_W / 2, 0.7), 0.5)
    slab(mb, out, lambda x, y: zf(x, y), lambda x, y: zf(x, y) + 0.45, 0, 0, 0, 0.5, bevel=0.03)
    # bars: 0.8 cm wide, 0.45 cm apart, first 1.2 cm from the sleeve end; 1.5 mm thick, 1.0 mm proud of the slide
    for k in range(bars):
        x1 = L - 1.2 - k * 1.25; x0 = x1 - 0.8
        bo = dense(rounded_rect(x0, x1, -EP_W / 2 + 0.12, EP_W / 2 - 0.12, 0.12, 3), 0.35)
        n0 = len(mb.v)
        slab(mb, bo, lambda x, y: zf(x, y) + 0.40, lambda x, y: zf(x, y) + 0.55, 1, 1, 1, 1.0, bevel=0.08)
        for i in range(n0, len(mb.v)):   # braid UV: U along the bar (1 tile / cm), V across the bar (0..1)
            x, y, _ = mb.v[i]; mb.uv[i] = (y, (x - x0) / 0.8)
    # button 1.1 cm, 2.5 mm high, foot 0.5 mm into the slide
    bo = [(1.0 + 0.55 * math.cos(a), 0.55 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 20, endpoint=False)]
    slab(mb, bo, lambda x, y: zf(x, y) + 0.40, lambda x, y: zf(x, y) + 0.68 - 0.15 * ((x - 1.0) ** 2 + y ** 2) / 0.3,
         2, 2, 2, 1.0, bevel=0.12)
    return obj_from(name, mb.v, mb.f, mb.uv, M, mb.m)

TIE_LIFT = {}
def build_tie(name, S, us, vs, L, M):
    # four-in-hand tie, ONE continuous loft from the top of the knot to the point: knot (wrapped band, widest at the top,
    # tapering down) -> dimple where the blade comes out of the knot's bottom -> blade widening to 5.8 cm -> point.
    # The narrow tail end leaves the back of the knot and ends hidden under the blade, 10 cm above the point.
    zf = lambda u, y=0.0: float(sample_S(S, us, vs, np.array([min(max(u, 0.0), L) / L]), np.array([y]))[0])
    KB = 4.2; TS, TE = KB - 0.3, L - 10.0; TT = 0.18
    def width(u):
        if u < 0.35: return 3.0 + 0.8 * math.sqrt(max(u, 0.0) / 0.35)
        if u < 1.2: return 3.8
        if u < KB: return 3.8 - 1.6 * (u - 1.2) / (KB - 1.2)
        if u < KB + 1.5: return 2.2 + 1.2 * (u - KB) / 1.5
        if u < L - 3.5: return 3.4 + 2.4 * (u - KB - 1.5) / max(L - 3.5 - KB - 1.5, 1.0)
        return max(5.8 * (L - u) / 3.5, 0.04)
    def thick(u):
        if u < 0.35: return 0.6 + 0.8 * math.sqrt(max(u, 0.0) / 0.35)
        if u < KB: return 1.4 - 0.9 * ((u - 0.35) / (KB - 0.35)) ** 1.5
        if u < KB + 1.5: return 0.5 - 0.2 * (u - KB) / 1.5
        return 0.30 if u < L - 0.6 else 0.30 - 0.12 * (u - (L - 0.6)) / 0.6
    def front(u, y):   # relief on the front: edges of the wrapped band, the wrap's diagonal fold, the dimple
        d = 0.0
        if u < KB:
            for ug in (0.6, KB - 0.55): d -= 0.07 * math.exp(-((u - ug) / 0.13) ** 2)
            d -= 0.05 * math.exp(-((u - 1.6 - 0.35 * y) / 0.16) ** 2)
        d -= 0.22 * math.exp(-((u - (KB + 0.6)) / 0.7) ** 2) * math.exp(-(y / 0.45) ** 2)
        return d
    def tail_hw(u):
        if u < TS or u > TE: return 0.0
        return 1.5 * min(1.0, (TE - u) / 2.5) + 0.02
    def lift(u, y):   # the blade rides over the tail: lifted by the tail + 0.7 mm air, fading out beside and below it
        if u < TS - 0.5 or u > TE + 1.2: return 0.0
        fu = min(1.0, (u - (TS - 0.5)) / 0.5, (TE + 1.2 - u) / 1.2)
        hw = max(tail_hw(min(max(u, TS), TE)), 0.3)
        fy = min(1.0, max(0.0, (hw + 0.9 - abs(y)) / 0.6))
        return (TT + 0.07) * fu * fy
    TIE_LIFT[name] = lift
    mb = MB(); NA = 28
    us_ = list(np.arange(-0.15, KB + 2.0, 0.12)) + list(np.arange(KB + 2.0, L - 3.5, 0.4)) + list(np.arange(L - 3.5, L + 1e-6, 0.25))
    rings = []
    for u in us_:
        w = width(u) if u >= 0 else 2.4; t = thick(u) if u >= 0 else 0.35
        ring = []
        for k in range(NA):
            a = 2 * math.pi * k / NA; cy, cz = math.cos(a), math.sin(a)
            y = w / 2 * math.copysign(abs(cy) ** 0.5, cy)
            zr = t / 2 + t / 2 * math.copysign(abs(cz) ** 0.5, cz)
            z = zf(u, y) + 0.02 + zr + lift(u, y) + (front(u, y) * max(cz, 0.0) ** 0.5)
            ring.append(mb.add((u, y, z), (y / 2 + 0.25 * a / math.pi, u / 2)))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(NA):
            mb.face([rings[i][k], rings[i][(k + 1) % NA], rings[i + 1][(k + 1) % NA], rings[i + 1][k]][::-1], 0)
    for ring, uc, flip in ((rings[0], us_[0], True), (rings[-1], us_[-1], False)):
        cz_ = sum(mb.v[j][2] for j in ring) / NA
        c = mb.add((uc - (0.05 if flip else 0.0), 0.0, cz_), (0.0, uc / 2))
        for k in range(NA):
            t3 = [ring[k], ring[(k + 1) % NA], c]
            mb.face(t3 if flip else t3[::-1], 0)
    tail_n = len(mb.v)
    tr = []
    for u in np.arange(TS, TE + 1e-6, 0.4):
        hw = tail_hw(u); ring = []
        for k in range(16):
            a = 2 * math.pi * k / 16; cy, cz = math.cos(a), math.sin(a)
            y = hw * math.copysign(abs(cy) ** 0.5, cy); zr = TT / 2 + TT / 2 * math.copysign(abs(cz) ** 0.5, cz)
            ring.append(mb.add((u, y, zf(u, y) + 0.02 + zr), (y / 2, u / 2)))
        tr.append(ring)
    for i in range(len(tr) - 1):
        for k in range(16):
            mb.face([tr[i][k], tr[i][(k + 1) % 16], tr[i + 1][(k + 1) % 16], tr[i + 1][k]][::-1], 0)
    mb.face(tr[0][::-1], 0); mb.face(tr[-1], 0)
    o = obj_from(name, mb.v, mb.f, mb.uv, M, mb.m); o['tail_n'] = tail_n
    return o

def build_plate(name, S, us, vs, L, outline_fn, thick, M, mi_top=0, mi_side=0, uvs=0.5):
    mb = MB(); zf = lambda x, y: float(sample_S(S, us, vs, np.array([x / L]), np.array([y]))[0])
    for ol, z0, z1, mt in outline_fn(L, thick):
        slab(mb, dense(ol, 0.3), lambda x, y, z0=z0: zf(x, y) + z0, lambda x, y, z1=z1: zf(x, y) + z1, mt, mi_side, mt, uvs, bevel=0.05)
    return obj_from(name, mb.v, mb.f, mb.uv, M, mb.m)

def wings_outline(L, t):
    # generic pilot wings, 7.5 x 1.5 cm: round boss with a ring in the middle, three feather rows per wing, each row
    # cut in feathers (the bevels make the grooves); feathers touch side by side, never overlap
    parts = []
    c = L / 2
    parts.append(([(c + 0.75 * math.cos(a), 0.75 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 28, endpoint=False)], 0.0, 0.30, 0))
    parts.append(([(c + 0.45 * math.cos(a), 0.45 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 24, endpoint=False)], 0.20, 0.36, 0))
    rows = [(0.20, 0.70, 3.70, 0.35), (-0.22, 0.20, 3.15, 0.15), (-0.62, -0.22, 2.55, 0.0)]
    for side in (1, -1):
        for y0, y1, xe, lift in rows:
            xs = np.linspace(0.72, xe, 7)
            for k in range(6):
                a, b = xs[k], xs[k + 1]; sw0 = lift * (a / xe) ** 2; sw1 = lift * (b / xe) ** 2
                if k < 5: pts = [(a, y0 + sw0), (b, y0 + sw1), (b, y1 + sw1), (a, y1 + sw0)]
                else: pts = [(a, y0 + sw0), (b, (y0 + y1) / 2 + sw1 + 0.05), (a, y1 + sw0)]
                pts = [(c + side * x, y) for x, y in pts]
                if side < 0: pts = pts[::-1]
                parts.append((pts, 0.0, 0.22 - 0.012 * k, 0))
    return parts

def badge_outline(L, t):
    return [(rounded_rect(0, L, -1.0, 1.0, 0.25), 0.0, 0.10, 1), (rounded_rect(0.12, L - 0.12, -0.88, 0.88, 0.18), 0.08, 0.20, 0)]

def card_outline(L, t):
    # clip strap 1.3 x 3.6 cm (black) over the breast pocket edge, card 5.4 x 8.6 cm held flat on the pocket below it
    return [(rounded_rect(0, 3.6, -0.65, 0.65, 0.3), 0.0, 0.25, 1), (rounded_rect(3.2, 11.8, -2.7, 2.7, 0.3), 0.01, 0.09, 0)]

def build_tiebar(name, M):
    mb = MB()
    slab(mb, dense(rounded_rect(-0.25, 0.25, -2.0, 2.0, 0.08, 3), 0.3), lambda x, y: 0.0, lambda x, y: 0.15, 0, 0, 0, 0.5, bevel=0.1)
    return obj_from(name, mb.v, mb.f, mb.uv, M, mb.m)

# ---------------------------------------------------------------- main
def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    T = make_textures()
    M = {'wool': material('M_PU_SlideWool', T, 'wool', sheen=0.15, spec=0.2), 'braid': material('M_PU_GoldBraid', T, 'braid'),
         'metal': material('M_PU_GoldMetal', T, 'metal'), 'silk': material('M_PU_TieSilk', T, 'silk', sheen=0.15, spec=0.25),
         'enamel': material('M_PU_BlackEnamel', T, 'enamel'), 'card': material('M_PU_CrewCard', T, 'card'),
         'cotton': material('M_PU_ShirtCotton', T, 'cotton', two_sided=True)}
    pilots = {}; frames = {}
    for pid in PIDS:
        P = load(pid); F = pilot_frames(P); pilots[pid] = P; frames[pid] = F
        print('ADP fitted frames', pid, 'female' if P['female'] else 'male', 'knot z %.1f' % P['kt'])
    objs = {'TieBar': build_tiebar('TieBar', [M['metal']])}
    fit = {'units': 'cm, component space of the MetaHuman bind pose (+Y forward, Z up, +X = the person left)',
           'local_axes': 'X along the part (epaulette: collar -> sleeve; tie: knot -> tip; card: clip -> card; wings/badge: '
                         'person right -> left), Y across, Z out of the shirt; glb in metres, one mesh per pilot shaped '
                         'to that pilot shirt', 'rotation': 'quaternion w,x,y,z and matrix columns (X,Y,Z axes)',
           'trousers': 'Business Casual trousers recoloured black through the outfit SecondaryColor the pipeline already sets for pilots '
                       '(0.02,0.02,0.03); no swap to WI_OA_Jeans, so nothing that works on the outfit changes. Not yet seen in a built log.',
           'ranks': 'even id captain (4 bars), odd id first officer (3 bars); Data/people-roster.json has no rank field', 'pilots': {}}
    bones = {'Epaulette_L': 'clavicle_l', 'Epaulette_R': 'clavicle_r', 'Tie': 'spine_05', 'TieBar': 'spine_05',
             'Wings': 'spine_05', 'NameBadge': 'spine_05', 'CrewID': 'spine_05', 'CollarFill': 'spine_05'}
    report = []
    for pid in PIDS:
        P = pilots[pid]; F = frames[pid]; rank = rank_of(pid)
        ent = {'rank': rank, 'female': P['female'], 'parts': {}}
        fv, ff = P['fill']
        fo = obj_from('CollarFill_MH_%s' % pid, fv, ff, [(x / 2, z / 2) for x, y, z in fv], [M['cotton']])
        recalc(fo, outward=Vector((0, 1, 0)))
        objs[fo.name] = fo
        ent['parts']['CollarFill'] = dict(mesh=fo.name, bone=bones['CollarFill'], location_cm=[0, 0, 0], quat_wxyz=[1, 0, 0, 0], scale=[1, 1, 1])
        for item, f in F.items():
            base = item.split('_')[0]; nm = '%s_MH_%s' % (item, pid)
            Sp = conform(f); us, vs, L = f['us'], f['vs'], f['L']; HF[0] = make_hf(f, Sp)
            if base == 'Epaulette':
                o = build_epaulette(nm, Sp, us, vs, 4 if rank == 'captain' else 3, [M['wool'], M['braid'], M['wool']], L)
            elif base == 'Tie': o = build_tie(nm, Sp, us, vs, L, [M['silk']])
            elif base == 'Wings': o = build_plate(nm, Sp, us, vs, L, wings_outline, 0.3, [M['metal']])
            elif base == 'NameBadge': o = build_plate(nm, Sp, us, vs, L, badge_outline, 0.2, [M['enamel'], M['metal']], mi_side=1)
            else:
                o = build_plate(nm, Sp, us, vs, L, card_outline, 0.1, [M['card'], M['enamel']], mi_side=1, uvs=1.0); fix_card_uv(o)
            recalc(o); objs[nm] = o
            SNAPLOG.append('%s %s' % (nm, snap(o, f, P, base)))
            R = Matrix((f['U'], f['V'], f['N'])).transposed(); q = R.to_quaternion(); loc = f['o']
            cols = [[round(c, 6) for c in R.col[i][:]] for i in range(3)]
            ent['parts'][item] = dict(mesh=nm, bone=bones[item] if item in bones else bones[base], location_cm=[round(c, 3) for c in loc],
                                      quat_wxyz=[round(c, 6) for c in q], matrix_cols=cols, scale=[1.0, 1.0, 1.0])
            if base == 'Tie':   # tie bar at mid-chest, on the tie's front
                ub = 0.45 * L   # 1.2 mm over the highest point of the snapped tie front under the bar: no flicker
                zt = max(v.co.z * 100 for v in o.data.vertices if abs(v.co.x * 100 - ub) <= 0.8 and abs(v.co.y * 100) <= 2.1) + 0.12
                lb = loc + R @ Vector((ub, 0, zt))
                wb = 0.75 * (3.2 + (5.5 - 3.2) * (ub - 3.0) / max(L - 6.0, 1)) / 4.0
                ent['parts']['TieBar'] = dict(mesh='TieBar', bone=bones['TieBar'], location_cm=[round(c, 3) for c in lb],
                                              quat_wxyz=[round(c, 6) for c in q], matrix_cols=cols, scale=[1.0, round(wb, 4), 1.0])
        fit['pilots']['MH_%s_pilot' % pid] = ent; HF[0] = None
    # real check against the shirt: underside vertices of each placed part, signed distance to the shirt surface
    check_and_place(objs, fit, pilots, report)
    json.dump(fit, open(ART + '/fit.json', 'w'), indent=1)
    with open(OUT + '/fit-check.txt', 'w') as fh: fh.write('\n'.join(report + SNAPLOG))
    # save + export (parts at their own origin; preview copies are made only when rendering)
    for o in bpy.data.objects:
        if o.get('preview'): bpy.data.objects.remove(o)
    bpy.ops.wm.save_as_mainfile(filepath=ART + '/PilotUniform.blend', compress=True)
    for name, o in objs.items():
        bpy.ops.object.select_all(action='DESELECT'); o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.gltf(filepath=OUT + '/' + name + '.glb', export_format='GLB', use_selection=True, export_apply=True)
    outlines(objs)
    export_checks(objs, fit)
    if 'render' in ARGS: render(objs, fit, pilots, M)

def fix_card_uv(o):
    me = o.data; uvl = me.uv_layers[0]
    for poly in me.polygons:
        if poly.material_index != 0: continue
        for li in poly.loop_indices:
            x, y, z = (me.vertices[me.loops[li].vertex_index].co * 100)
            uvl.data[li].uv = ((y + 2.7) / 5.4, 1 - (x - 3.2) / 8.6)

SNAPLOG = []
def snap(o, f, P, base):
    # shrinkwrap the whole part onto this pilot's shirt along the part normal, then offset by GAP: every underside vertex
    # gets the exact shirt height under it (raw ray; wrinkles narrower than ~7 mm bridged by a small upper envelope) + GAP;
    # every other vertex moves with the underside nearest to it, so thickness and shape stay as built.
    # Tie: the knot (x < 5 cm) lies on the collar closure (CollarFill) and goes under any collar point in front of it.
    me = o.data; me.calc_loop_triangles()
    X = np.array([v.co[:] for v in me.vertices]) * 100.0
    nz = np.array([v.normal.z for v in me.vertices])
    knot = (lambda x: x < 5.0) if base == 'Tie' else (lambda x: False)
    G = np.zeros(len(X), int)
    if base == 'Tie': G[o.get('tail_n', len(X)):] = 2   # the tail end follows its own underside, knot + blade theirs
    tris = [list(t.vertices) for t in me.loop_triangles]
    owns = {g: BVHTree.FromPolygons([Vector(p) for p in X], [t for t in tris if G[t[0]] == g]) for g in set(G.tolist())}
    lift = TIE_LIFT.get(o.name, lambda u, y: 0.0)
    def sh(x, y, bv):
        h = cast(bv, f['o'] + f['U'] * float(x) + f['V'] * float(y) + f['N'] * 6.0, -f['N'], 18.0)
        return None if h is None else 6.0 - h[3]
    und, sv = [], []
    for i in range(len(X)):
        if nz[i] > -0.5: continue
        if owns[G[i]].ray_cast(Vector(X[i]) - Vector((0, 0, 0.01)), Vector((0, 0, -1)), 3.0)[0] is not None: continue
        h = sh(X[i, 0], X[i, 1], [P['bf']] if knot(X[i, 0]) else f['bvhs'])
        if h is None and knot(X[i, 0]): h = sh(X[i, 0], X[i, 1], f['bvhs'])
        if h is None: continue
        und.append(i); sv.append(h)
    und = np.array(und); sv = np.array(sv)
    # a hit far deeper than its neighbours' = a ray through an opening to the far side: not the surface under the part
    P2 = X[und, :2]; dd = ((P2[:, None, :] - P2[None, :, :]) ** 2).sum(2)
    keep = np.array([sv[k] >= np.median(sv[dd[k] <= 1.0]) - 0.8 for k in range(len(und))])
    und, sv = und[keep], sv[keep]; U2 = X[und, :2]
    tgt = sv + GAP + np.array([lift(X[i, 0], X[i, 1]) if G[i] == 0 else 0.0 for i in und])
    dl = tgt - X[und, 2]
    A = ((X[:, None, :2] - U2[None, :, :]) ** 2).sum(2) + 1e6 * (G[:, None] != G[und][None, :])
    nn = np.argsort(A, 1)[:, :4]; w = 1.0 / (np.take_along_axis(A, nn, 1) + 1e-8)
    D = (dl[nn] * w).sum(1) / w.sum(1)
    X[:, 2] += D
    nclamp = nbad = 0
    if base == 'Tie':   # collar cloth in front of a knot vertex: the knot passes under it (pressed flatter), never through
        for i in np.where(X[:, 0] < 5.0)[0]:
            fh = sh(X[i, 0], X[i, 1], [P['bf']])
            if fh is None: continue
            h = P['bc'].ray_cast(f['o'] + f['U'] * float(X[i, 0]) + f['V'] * float(X[i, 1]) + f['N'] * (fh + 0.02), f['N'], 4.0)
            if h[0] is None: continue
            c = fh + 0.02 + h[3]
            if X[i, 2] > c - 0.08:
                if c - 0.08 >= fh + GAP + 0.1: X[i, 2] = c - 0.08; nclamp += 1
                else: nbad += 1
    for v, p in zip(me.vertices, X): v.co = Vector(p * 0.01)
    me.update()
    return 'snapped %d underside pts, shift %.2f..%.2f cm, knot under collar %d, knot vs collar unresolved %d' % (
        len(und), D.min(), D.max(), nclamp, nbad)

def recalc(o, outward=None):
    bm = bmesh.new(); bm.from_mesh(o.data)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
    if outward is not None:
        for f in bm.faces:
            if f.normal.dot(outward) < 0: f.normal_flip()
    bm.to_mesh(o.data); bm.free()

def placed_matrix(p):
    R = Matrix([p['matrix_cols'][i] for i in range(3)]).transposed() if 'matrix_cols' in p else Matrix.Identity(3)
    return Matrix.Translation(Vector(p['location_cm'])) @ R.to_4x4() @ Matrix.Diagonal((*p['scale'], 1))

def check_and_place(objs, fit, pilots, report):
    for pname, ent in fit['pilots'].items():
        P = pilots[pname[3:6]]
        for item, p in ent['parts'].items():
            if item in ('CollarFill', 'TieBar'): continue
            o = objs[p['mesh']]; Mx = placed_matrix(p)
            bvhs = [P['bf'], P['bc']] if item == 'Tie' else [P['bc']]
            dmin, dmax, n, nbad = 1e9, -1e9, 0, 0
            nout = (Mx.to_3x3() @ Vector((0, 0, 1))).normalized()
            o.data.calc_loop_triangles()
            own = BVHTree.FromPolygons([v.co * 100 for v in o.data.vertices], [list(t.vertices) for t in o.data.loop_triangles])
            sds = []; nopen = 0; ntail = 0
            for v in o.data.vertices:
                if v.normal.z > -0.5: continue           # underside only
                if item == 'Tie' and v.index < o.get('tail_n', 10 ** 9) and TIE_LIFT[o.name](v.co.x * 100, v.co.y * 100) > 0.01:
                    ntail += 1; continue                 # blade riding over its tail end: the tail is under it, not the shirt
                if own.ray_cast(v.co * 100 - Vector((0, 0, 0.01)), Vector((0, 0, -1)), 3.0)[0] is not None: continue   # sits on the part itself
                w = Mx @ (v.co * 100)
                kn = item == 'Tie' and v.co.x * 100 < 5.0
                h = cast([P['bf']] if kn else bvhs, w + nout * 3.0, -nout, 8.0)   # shirt straight under this point, along the part's normal
                if h is None and kn: h = cast(bvhs, w + nout * 3.0, -nout, 8.0)
                if kn and h is not None and h[3] - 3.0 > 1.5: nopen += 1; continue   # knot edge over the neck opening: nothing under it
                if h is None: continue
                sd = h[3] - 3.0
                sds.append(sd)
                if sd < dmin: wmin = [round(c, 1) for c in v.co * 100]
                dmin = min(dmin, sd); n += 1; nbad += (sd < 0) or (sd > 0.2)
                if sd > dmax: dmax = sd; worst = [round(c, 1) for c in v.co * 100]
            # pass-through test, every vertex: shirt cloth found above the vertex along the part normal = it is under the shirt
            # (the tie knot may lie under the collar points: counted apart, it must still be 0.8 mm clear of the cloth)
            nunder = nknot = 0
            for v in o.data.vertices:
                w = Mx @ (v.co * 100); h = P['bc'].ray_cast(w + nout * 3.0, -nout, 3.0)
                if h[0] is not None and h[3] < 3.0:
                    if item == 'Tie' and v.co.x * 100 < 5.0 and h[3] < 2.92: nknot += 1
                    else: nunder += 1
            p['clearance_mm'] = [round(dmin * 10, 2), round(dmax * 10, 2)]; p['clearance_p99_mm'] = round(float(np.percentile(sds, 99)) * 10, 2)
            p['over_2mm_pct'] = round(100.0 * sum(1 for x in sds if x > 0.2) / max(len(sds), 1), 1)
            p['verts_under_shirt'] = nunder
            if item == 'Tie': p['knot_verts_under_collar'] = nknot; p['knot_pts_over_neck_opening'] = nopen; p['blade_pts_over_tail'] = ntail
            if item.startswith('Epaulette'): p['moved_out_past_collar_cm'] = round(P.get('ep_shift', {}).get(item[-1], 0.0), 2)
            report.append('%s %-12s min %5.2f mm  max %5.2f mm  (%d underside pts, %d outside 0-2 mm, p99 %.2f) worst-at %s min-at %s under %d knot %d' % (pname, item, dmin * 10, dmax * 10, n, nbad, p['clearance_p99_mm'], worst, wmin, nunder, nknot))

def export_checks(objs, fit):
    # per pilot: every placed part + the shirt in one glb (F:/ADP-Work/pilot-uniform/check_0xx.glb) for Tools/find_zfight.py
    for pname, ent in fit['pilots'].items():
        pid = pname[3:6]; d = json.load(open(PROBE % pid)); made = []
        me = bpy.data.meshes.new('Shirt'); me.from_pydata([(x / 100, y / 100, z / 100) for x, y, z in d['cloth']['v']], [], d['cloth']['t'])
        o = bpy.data.objects.new('Shirt', me); bpy.context.scene.collection.objects.link(o); made.append(o)
        for item, p in ent['parts'].items():
            o = bpy.data.objects.new(item, objs[p['mesh']].data); bpy.context.scene.collection.objects.link(o)
            o.matrix_world = Matrix.Diagonal((0.01, 0.01, 0.01, 1)) @ placed_matrix(p) @ Matrix.Diagonal((100, 100, 100, 1)); made.append(o)
        bpy.ops.object.select_all(action='DESELECT')
        for o in made: o.select_set(True)
        bpy.context.view_layer.objects.active = made[0]
        bpy.ops.export_scene.gltf(filepath=OUT + '/check_%s.glb' % pid, export_format='GLB', use_selection=True, export_apply=True)
        for o in made: bpy.data.objects.remove(o)

def outlines(objs):
    out = {}
    for name in ('Epaulette_L_MH_060', 'Epaulette_L_MH_061', 'Tie_MH_060', 'TieBar', 'Wings_MH_060', 'NameBadge_MH_060', 'CrewID_MH_060'):
        o = objs[name]; me = o.data
        out[name] = dict(tris=[[list((me.vertices[i].co * 100)[:]) for i in p.vertices] for p in me.polygons],
                         mats=[p.material_index for p in me.polygons], dims=[round(d * 100, 2) for d in o.dimensions])
    json.dump(out, open(OUT + '/outlines.json', 'w'))

def render(objs, fit, pilots, M):
    sc = bpy.context.scene
    skin = bpy.data.materials.new('preview_skin'); skin.use_nodes = True
    skin.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.55, 0.36, 0.27, 1)
    skin.node_tree.nodes['Principled BSDF'].inputs['Subsurface'].default_value = 0.1
    shirt = bpy.data.materials.new('preview_shirt'); shirt.use_nodes = True
    shirt.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.83, 0.84, 0.86, 1)
    shirt.node_tree.nodes['Principled BSDF'].inputs['Roughness'].default_value = 0.85
    trou = bpy.data.materials.new('preview_trousers'); trou.use_nodes = True
    trou.node_tree.nodes['Principled BSDF'].inputs['Base Color'].default_value = (0.015, 0.015, 0.018, 1)
    sc.render.engine = 'BLENDER_EEVEE'; sc.eevee.taa_render_samples = 64
    sc.eevee.use_ssr = True; sc.eevee.use_gtao = True; sc.eevee.use_soft_shadows = True
    sc.render.film_transparent = True; sc.render.resolution_x = 1200; sc.render.resolution_y = 1500
    sc.view_settings.view_transform = 'Filmic'
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
    sky = w.node_tree.nodes.new('ShaderNodeTexSky'); sky.sky_type = 'HOSEK_WILKIE'; sky.sun_direction = (0.3, 0.6, 0.75)
    w.node_tree.links.new(sky.outputs['Color'], w.node_tree.nodes['Background'].inputs['Color'])
    w.node_tree.nodes['Background'].inputs['Strength'].default_value = 0.35
    for nm, loc, en in (('key', (1.2, 2.0, 2.4), 300), ('fill', (-1.5, 1.6, 1.8), 120), ('rim', (0, -2, 2.4), 200)):
        l = bpy.data.objects.new(nm, bpy.data.lights.new(nm, 'AREA')); l.data.energy = en; l.data.size = 1.0
        l.location = loc; sc.collection.objects.link(l)
        l.rotation_euler = (Vector((0, 0, 1.3)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
    for o in objs.values(): o.hide_render = True
    for pid in ('060', '069'):
        P = pilots[pid]; ent = fit['pilots']['MH_%s_pilot' % pid]; made = []
        d = json.load(open(PROBE % pid))
        waist = P['waist']
        for k in ('body', 'face', 'cloth'):
            me = bpy.data.meshes.new('pv_' + k); me.from_pydata([(x / 100, y / 100, z / 100) for x, y, z in d[k]['v']], [], d[k]['t'])
            for p in me.polygons: p.use_smooth = True
            if k == 'cloth':
                me.materials.append(shirt); me.materials.append(trou)
                for p in me.polygons: p.material_index = 1 if p.center.z * 100 < waist else 0
            else: me.materials.append(skin)
            o = bpy.data.objects.new('pv_' + k, me); sc.collection.objects.link(o); made.append(o)
        for item, p in ent['parts'].items():
            src = objs[p['mesh']]; o = bpy.data.objects.new('pv_' + item, src.data); sc.collection.objects.link(o)
            m = placed_matrix(p); o.matrix_world = Matrix.Diagonal((0.01, 0.01, 0.01, 1)) @ m @ Matrix.Diagonal((100, 100, 100, 1)); made.append(o)
        top = P['top'] / 100
        views = [('front', Vector((0.25, 1.05, top - 0.12)), Vector((0, 0, top - 0.17)), 40),
                 ('shoulder', Vector((0.50, 0.50, top + 0.08)), Vector((0.08, 0, top - 0.08)), 50)]
        for vn, cl, tg, lens in views:
            cam.location = cl; cam.data.lens = lens
            cam.rotation_euler = (tg - cl).to_track_quat('-Z', 'Y').to_euler()
            sc.render.filepath = OUT + '/pv_%s_%s.png' % (pid, vn); bpy.ops.render.render(write_still=True)
        for o in made: bpy.data.objects.remove(o)

if __name__ == '__main__':
    main()
