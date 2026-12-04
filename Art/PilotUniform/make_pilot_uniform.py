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
import bpy, bmesh, json, math, os, sys, time
T0 = time.time()
import numpy as np
from mathutils import Vector, Matrix
from mathutils.bvhtree import BVHTree

REPO = 'C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal'
ART = REPO + '/Art/PilotUniform'
TEX = ART + '/Textures'
OUT = 'F:/ADP-Work/pilot-uniform'
PROBE = 'F:/ADP-Work/skin2/night/MH_%s_pilot.json'
ARGS = sys.argv[sys.argv.index('--') + 1:] if '--' in sys.argv else []
PIDS = ([a[5:].split(',') for a in ARGS if a.startswith('only=')] or [['%03d' % i for i in range(60, 76)]])[0]   # only=065,066: a quick partial run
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
EP_L, EP_W = 11.5, 5.0      # owner 12-04 (2): a straight, flat slide-on board 11.5 cm long (10.0 where the shoulder is shorter), 5.0 cm wide
EP_LMIN, EP_T = 10.0, 0.45  # shortest board; board thickness 4.5 mm
EDGE_SLOPE, EDGE_MARGIN = 1.0, 0.5   # shoulder edge = where the shoulder top falls away steeper than 45 deg over 2 cm; the board ends 5 mm inside it
# (the white shirt strap is no longer a visible part: the board covers it; only its small white button shows at the collar end)
# per-sex placement offsets of the chest parts (owner 12-04: women's wings up off the bust, badge + ID card under it)
PLACE = json.load(open(REPO + '/Data/pilot-uniform-placement.json'))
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
        # owner 12-04 (2): the board runs straight across the shoulder top at one depth (the ridge's highest point jumped
        # front/back on some shirts and turned the board diagonal, off the shoulder); it ends 5 mm inside the shoulder edge
        y0 = float(np.median([p.y for p in R[i0:] if abs(p.x) <= abs(R[i0].x) + 12.0]))
        def top(ax):
            h = P['bc'].ray_cast(Vector((s * ax, y0, 260)), Vector((0, 0, -1)))
            return h[0]
        # the cast at y0 may drop into the neck hole near the collar: step out until it lands on the shoulder top
        x0 = abs(start.x); st = top(x0)
        while (st is None or st.z < start.z - 3.0) and x0 < abs(start.x) + 3.0:
            x0 += 0.25; st = top(x0)
        if st is None: st = start
        start = st; L = 0.0; end = start; prev = start; hist = []
        # edge test over a 2 cm baseline (5 mm steps tripped on shirt wrinkles and seams); the first 2 cm never count
        for ax in np.arange(x0 + 0.5, x0 + 16.01, 0.5):
            p = top(float(ax))
            if p is None or p.z < prev.z - 2.0: break
            if len(hist) >= 4 and (p.z - hist[-4].z) / 2.0 < -EDGE_SLOPE: break
            L += (p - prev).length; end = p; prev = p
            if ax - x0 >= 2.0: hist.append(p)   # the collar's own slope (first 2 cm) never counts as the edge
        run = max(L - EDGE_MARGIN, 0.5)
        P.setdefault('ep_run', {})[side] = round(run, 2)
        U, V, N = frame(end - start, Vector((0, 0, 1)))
        if V.y < 0: pass    # V points to the back on one side: shapes are made symmetric across V
        # collar end: the strap ends just before the collar (the collar never lies on it). Wherever two cloth sheets lie
        # within 1.2 cm of each other under the footprint (+2 mm margin), the collar leaf is over the shoulder: the strap
        # starts 3.5 mm past the last such point.
        def double(q):
            h1 = P['bc'].ray_cast(q + N * 8.0, -N, 16.0)
            if h1[0] is None: return False
            h2 = P['bc'].ray_cast(h1[0] - N * 0.02, -N, 1.2)
            return h2[0] is not None
        cut = 0.0
        for uu in np.arange(0.0, 5.01, 0.25):
            if any(double(start + U * float(uu) + V * float(vv)) for vv in np.linspace(-EP_W / 2 - 0.2, EP_W / 2 + 0.2, 11)):
                cut = uu + 0.35
        Lp = min(EP_L, run - cut)
        if Lp < EP_LMIN:   # short shoulder: the board keeps 10 cm and ends at the edge margin, its collar end over the collar edge
            Lp = min(EP_LMIN, run); cut = max(0.0, run - Lp)
        P.setdefault('ep_cut', {})[side] = cut
        start = start + U * cut
        out['Epaulette_' + side] = dict(o=start, U=U, V=V, N=N, L=Lp, L0=EP_L, flat=True,
                                        us=np.linspace(0, 1, NU_E), vs=np.linspace(-EP_W / 2 - 0.1, EP_W / 2 + 0.1, NV_E), bvhs=[P['bc']])
    # a pair of boards is one length: the longer one gives up length at its collar end (its shoulder-edge end stays put)
    m = min(f['L'] for f in out.values())
    for k, f in out.items():
        d = f['L'] - m
        if d > 0.01:
            f['o'] = f['o'] + f['U'] * d; f['L'] = m; P['ep_cut'][k[-1]] += d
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
    # per-sex offsets (Data/pilot-uniform-placement.json; the sex = Data/people-roster.json 'female'): up_cm moves a part up the chest
    off = dict(PLACE.get('female' if P['female'] else 'male', {}))
    off.update(PLACE.get('pilots', {}).get('MH_%s_pilot' % P['pid'], {}))   # 12-04: one pilot's own entry (part by part) wins
    dz = lambda part: float(off.get(part, {}).get('up_cm', 0.0))
    dx = lambda part: float(off.get(part, {}).get('x_cm', 0.0))
    for name, x in (('Wings', 9.0), ('NameBadge', -9.0)):
        o, U, V, N = chest_frame(P, x + dx(name), rz - 14 + dz(name), Vector((1, 0, 0)))
        F[name] = dict(o=o - U * 3.75 if name == 'Wings' else o - U * 3.5, U=U, V=V, N=N,
                       L=7.5 if name == 'Wings' else 7.0, us=np.linspace(0, 1, 16), vs=np.linspace(-1.0, 1.0, 5), bvhs=[P['bc']])
    o, U, V, N = chest_frame(P, -9.0 + dx('CrewID'), rz - 16.0 + dz('CrewID'), Vector((0, 0, -1)))   # clip on the right breast pocket edge, under the badge
    F['CrewID'] = dict(o=o, U=U, V=V, N=N, L=12.0, us=np.linspace(0, 1, 14), vs=np.linspace(-2.7, 2.7, 7), bvhs=[P['bc']])
    for k, f in F.items():
        uu, vv = np.meshgrid(f['us'] * f['L'], f['vs'], indexing='ij')
        f['H'] = field(f['bvhs'], f['o'], f['U'], f['V'], f['N'], f['us'] * f['L'], f['vs'])
        if f.get('flat'):
            # owner 12-04 (2): a rigid flat board. Its plane = the best fit to the shirt under its footprint, then raised until
            # the highest shirt point under it is GAP (+0.2 mm) below its underside: it rests on the shoulder, never in it
            m = ~np.isnan(f['H'])
            c = np.linalg.lstsq(np.c_[np.ones(m.sum()), uu[m], vv[m]], f['H'][m], rcond=None)[0]
            U2 = (f['U'] + f['N'] * float(c[1])).normalized(); N2 = U2.cross(f['V'] + f['N'] * float(c[2])).normalized()
            f['o'] = f['o'] + f['N'] * float(c[0]); f['U'], f['V'], f['N'] = U2, N2.cross(U2), N2
            f['H'] = field(f['bvhs'], f['o'], f['U'], f['V'], f['N'], f['us'] * f['L'], f['vs'])
            f['z0'] = float(np.nanmax(f['H'])) + GAP + 0.02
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
    navy = np.array([0.060, 0.072, 0.145])   # sRGB, navy-black wool
    T['wool_bc'] = save_img('T_PU_Wool_BC', navy[None, None, :] * (0.85 + 0.3 * hw[..., None]))
    T['wool_n'] = save_img('T_PU_Wool_N', normal_from_height(hw, 0.9), True)
    T['wool_orm'] = save_img('T_PU_Wool_ORM', np.dstack([np.ones_like(hw), 0.86 + 0.08 * hw, np.zeros_like(hw)]), True)
    # silk tie, fine diagonal rib, one tile = 2 cm
    # woven tie fabric: fine diagonal rib (about 40 per cm) over a plain weave, navy-black
    hs = np.clip(0.55 + 0.3 * np.sin(2 * math.pi * (x - y) * 80) + 0.15 * np.sin(2 * math.pi * x * 120) * np.sin(2 * math.pi * y * 120)
                 + rnd.normal(0, 0.05, (R, R)), 0, 1)
    tie = np.array([0.015, 0.015, 0.016])    # sRGB, black satin
    T['silk_bc'] = save_img('T_PU_Silk_BC', tie[None, None, :] * (0.85 + 0.3 * hs[..., None]))
    T['silk_n'] = save_img('T_PU_Silk_N', normal_from_height(hs, 0.35), True)
    T['silk_orm'] = save_img('T_PU_Silk_ORM', np.dstack([np.ones_like(hs), 0.42 + 0.08 * (1 - hs), np.zeros_like(hs)]), True)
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
    # shirt cotton for the collar closure and the strap tab (white as the Business Casual shirt; 12-04: 0.83 read grey beside it)
    hc = rnd.normal(0, 1, (R, R)) * 0.3 + 0.5 + 0.2 * np.sin(2 * math.pi * x * 90)
    T['cotton_bc'] = save_img('T_PU_Cotton_BC', np.full((R, R, 3), 0.90) * (0.97 + 0.03 * hc[..., None]))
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
    b.inputs['Sheen'].default_value = sheen; b.inputs['Sheen Tint'].default_value = 1.0; b.inputs['Specular'].default_value = spec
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

def build_epaulette(name, z0, bars, M, L):
    # owner 12-04 (2): slip-on slide as a straight, flat board (no bend): L long (11.5 cm, 10 on short shoulders), 5.0 cm
    # wide, 4.5 mm thick, rounded corners, navy wool, underside on the plane z0 of its frame; gold bars near the sleeve end
    # (0.8 cm wide, 0.45 cm apart, first 1.0 cm from the end, 1.0 mm proud); the shirt strap under it is not modelled
    # (covered), only its 9 mm white button shows on the board's collar end. Materials: 0 wool, 1 braid, 2 cotton (button).
    mb = MB()
    out = dense(rounded_rect(0.0, L, -EP_W / 2, EP_W / 2, 0.6), 0.4)
    slab(mb, out, lambda x, y: z0, lambda x, y: z0 + EP_T, 0, 0, 0, 0.5, bevel=0.03)
    for k in range(bars):
        x1 = L - 1.0 - k * 1.25; xa = x1 - 0.8; hw = EP_W / 2 - 0.12
        bo = dense(rounded_rect(xa, x1, -hw, hw, 0.12, 3), 0.35)
        n0 = len(mb.v)
        slab(mb, bo, lambda x, y: z0 + EP_T - 0.05, lambda x, y: z0 + EP_T + 0.10, 1, 1, 1, 1.0, bevel=0.08)
        for i in range(n0, len(mb.v)):   # braid UV: U along the bar (1 tile / cm), V across the bar (0..1)
            x, y, _ = mb.v[i]; mb.uv[i] = (y, (x - xa) / 0.8)
    bx = 0.9
    bo = [(bx + 0.45 * math.cos(a), 0.45 * math.sin(a)) for a in np.linspace(0, 2 * math.pi, 20, endpoint=False)]
    slab(mb, bo, lambda x, y: z0 + EP_T - 0.05, lambda x, y: z0 + EP_T + 0.22 - 0.08 * ((x - bx) ** 2 + y ** 2) / 0.2025,
         2, 2, 2, 1.0, bevel=0.12)
    return obj_from(name, mb.v, mb.f, mb.uv, M, mb.m)

TIE_LIFT = {}
KB = 4.5                      # knot length along the tie (cm)
KNOT = {}                     # tie name -> rigid knot back (u, y) -> height
def knot_w(u):                # 0 = rigid knot, 1 = blade pressed onto the shirt; smooth hand-over just below the knot
    t = min(1.0, max(0.0, (u - (KB + 0.3)) / 3.0)); return t * t * (3 - 2 * t)

def low_layer(P, f, u, y):
    # height (along the frame normal) of the lowest cloth sheet above the skin under (u, y): the collar closure or the
    # shirt body - never a collar point lying over it
    q = f['o'] + f['U'] * float(u) + f['V'] * float(y) + f['N'] * 6.0; d = -f['N']
    hs = P['bs'].ray_cast(q, d, 30.0); dskin = hs[3] if hs[0] is not None else 30.0
    best = None
    for b in (P['bf'], P['bc']):
        p = q
        for _ in range(6):
            h = b.ray_cast(p, d, 30.0)
            if h[0] is None: break
            dd = (h[0] - q).dot(d)
            if dd >= dskin - 0.05: break
            best = dd if best is None else max(best, dd)
            p = h[0] + d * 0.02
    return None if best is None else 6.0 - best

def knot_setup(name, P, f):
    # the knot is one rigid shape: its back = a smooth quadratic surface fitted to the closure under it, raised until it
    # is GAP clear of that closure everywhere (the shirt's own wrinkles never reach the knot)
    pts = []
    # only under the knot's own footprint; hits far below the shirt surface (through the open V onto the back panel)
    # are not closure and are dropped
    for u in np.arange(0.0, KB + 1.81, 0.2):
        hw = 2.0 if u < KB else 1.4
        for y in np.arange(-hw, hw + 0.01, 0.25):
            h = low_layer(P, f, u, y)
            if h is not None and h > -1.5: pts.append((u, y, h))
    a = np.array(pts); u, y, h = a[:, 0], a[:, 1], a[:, 2]
    A = np.c_[np.ones_like(u), u, u * u * 0.0, y, y * y * 0.0, u * y * 0.0]   # a plane: a rigid knot does not bend
    c = np.linalg.lstsq(A, h, rcond=None)[0]
    c[0] += (h + GAP + 0.06 - A @ c).max()
    air = A @ c - h
    KNOT[name + '_low'] = lambda uq, yq: low_layer(P, f, uq, yq)
    # BLADE PROXY: a tie hangs from the knot and only touches the chest where the chest pushes it out. Smooth surface =
    # low-order fit (u^4, y^2, u*y) to the outer shirt under the blade, then raised along u by a dilated + blurred
    # envelope so every real shirt sample (wrinkle crests included) stays >= GAP below it. No wrinkle reaches the blade.
    Lt = f['L']; bs_ = []
    for u in np.arange(KB, Lt + 0.51, 0.25):
        hw = (1.2 + 2.8 * ((u - KB) / max(Lt - 4.0 - KB, 1.0)) ** 0.85 if u < Lt - 4.0 else 4.0 * (Lt - u) / 4.0) + 0.25
        for y in np.arange(-hw, hw + 0.01, 0.3):   # only under the blade's own footprint
            q = f['o'] + f['U'] * float(u) + f['V'] * float(y) + f['N'] * 6.0
            h = P['bc'].ray_cast(q, -f['N'], 12.0)
            if h[0] is not None: bs_.append((u, y, 6.0 - h[3]))
    b = np.array(bs_); bu, by, bh = b[:, 0], b[:, 1], b[:, 2]; un = (bu - KB) / max(Lt - KB, 1.0)
    B = np.c_[np.ones_like(un), un, un ** 2, un ** 3, un ** 4, by, by * by, un * by]
    cb = np.linalg.lstsq(B, bh, rcond=None)[0]
    ug = np.arange(KB - 1.0, Lt + 1.01, 0.25); defi = np.zeros(len(ug))
    def raise_pass(base):
        r = np.full(len(ug), -1e3)
        for k in range(len(bu)):
            j = int(round((bu[k] - ug[0]) / 0.25)); r[j] = max(r[j], bh[k] + GAP + 0.02 - base[k])
        r = np.maximum(r, 0.0)
        r = np.array([r[max(0, j - 3):j + 4].max() for j in range(len(r))])          # dilate 0.75 cm
        g = np.exp(-((np.arange(-8, 9) * 0.25) ** 2) / (2 * 0.6 ** 2)); g /= g.sum()
        return np.convolve(np.pad(r, 8, mode='edge'), g, 'valid')                     # blur 0.8 cm
    fitv = B @ cb
    defi = raise_pass(fitv)
    for _ in range(3):   # top up wherever the blur left a crest above the surface
        cur = fitv + np.interp(bu, ug, defi)
        miss = np.maximum(bh + GAP + 0.02 - cur, 0.0)
        if miss.max() <= 1e-4: break
        defi += raise_pass(cur) * 1.05 + 0.005
    def blade(uq, yq, cb=cb, defi=defi):
        uqc = min(max(uq, KB), Lt + 0.5); u_ = (uqc - KB) / max(Lt - KB, 1.0); yq = max(-4.4, min(4.4, yq))
        return float(cb @ np.array([1, u_, u_ ** 2, u_ ** 3, u_ ** 4, yq, yq * yq, u_ * yq]) + np.interp(uqc, ug, defi))
    KNOT[name + '_blade'] = blade
    KNOT[name] = lambda uq, yq, c=c: float(c[0] + c[1] * uq + c[2] * uq * uq + c[3] * yq + c[4] * yq * yq + c[5] * uq * yq)
    return 'knot back over closure %.1f..%.1f mm (%d samples)' % (air.min() * 10, air.max() * 10, len(pts))

TIE_W = {}
KNOT_S = {}                   # tie name -> knot width scale (pass 5: per body, < 1 only where the collar points lie on the knot)
def build_tie(name, S, us, vs, L, M):
    # CLIP-ON pilot tie (no band round the neck, so a pulled tie cannot choke): a firm pre-formed four-in-hand knot,
    # black satin, ONE continuous loft from the knot's straight top edge to the point - knot (inverted trapezoid,
    # 3.9 cm at the top, tapering evenly to 2.4 cm, 4.5 cm tall, gently rounded front, no wrinkles) -> soft teardrop
    # dimple (about 3.5 cm) where the blade leaves the knot -> blade widening evenly to 8.0 cm -> symmetric point.
    # The knot is rigid (its back is a smooth fitted surface over the collar closure); only the blade follows the shirt.
    # A small hidden spring-steel clip lies behind the knot on the closure (material 1). Materials: 0 satin, 1 metal.
    zs_ = lambda u, y=0.0: float(sample_S(S, us, vs, np.array([min(max(u, 0.0), L) / L]), np.array([y]))[0])
    kb = KNOT[name]; klow = KNOT[name + '_low']
    def zf(u, y=0.0):   # rigid knot back -> blade on the shirt
        w = knot_w(u); bl = KNOT[name + '_blade'](u, y); z = (1 - w) * kb(u, y) + w * bl
        if u >= KB - 0.5: z = 0.5 * (z + bl + math.sqrt((z - bl) ** 2 + 0.01))   # smooth max: never under the blade proxy
        return z
    def width(u):
        ks = KNOT_S.get(name, 1.0)   # narrower knot keeps its trapezoid: only the part over the blade's 2.4 cm scales
        if u < 0.3: return 2.4 + 1.5 * ks
        if u < KB: return 2.4 + 1.5 * ks * (1.0 - (u - 0.3) / (KB - 0.3))
        if u < L - 4.0: return 2.4 + 5.6 * ((u - KB) / max(L - 4.0 - KB, 1.0)) ** 0.85
        return max(8.0 * (L - u) / 4.0, 0.04)
    TIE_W[name] = width
    def thick(u):
        if u < 0.25: return 0.75 + 0.45 * math.sin(0.5 * math.pi * max(u, 0.0) / 0.25)
        if u < KB: return 1.2 - 0.6 * ((u - 0.25) / (KB - 0.25)) ** 1.3
        if u < KB + 1.5: return 0.6 - 0.3 * (u - KB) / 1.5
        return 0.30 if u < L - 0.6 else 0.30 - 0.12 * (u - (L - 0.6)) / 0.6
    def front(u, y):   # the dimple only: one soft pinched teardrop fold under the knot, narrow at the top
        if u < KB - 0.1 or u > KB + 4.2: return 0.0
        t = (u - KB + 0.1) / 3.8
        return -0.20 * math.sin(math.pi * min(t, 1.0)) ** 0.8 * math.exp(-(y / (0.22 + 0.35 * t)) ** 2)
    TIE_LIFT[name] = lambda u, y: 0.0
    mb = MB(); NA = 32
    us_ = list(np.arange(0.0, KB + 4.5, 0.12)) + list(np.arange(KB + 4.5, L - 4.0, 0.4)) + list(np.arange(L - 4.0, L + 1e-6, 0.25))
    rings = []
    for u in us_:
        w = width(u); t = thick(u)
        ring = []
        for k in range(NA):
            a = 2 * math.pi * k / NA; cy, cz = math.cos(a), math.sin(a)
            ex = 0.75 if u < KB else 0.5     # rounder front on the knot
            y = w / 2 * math.copysign(abs(cy) ** ex, cy)
            zr = t / 2 + t / 2 * math.copysign(abs(cz) ** ex, cz)
            z = zf(u, y) + 0.02 + zr + (front(u, y) * max(cz, 0.0) ** 0.5)
            ring.append(mb.add((u, y, z), (y / 2 + 0.25 * a / math.pi, u / 2)))
        rings.append(ring)
    for i in range(len(rings) - 1):
        for k in range(NA):
            mb.face([rings[i][k], rings[i][(k + 1) % NA], rings[i + 1][(k + 1) % NA], rings[i + 1][k]][::-1], 0)
    for ring, uc, flip in ((rings[0], us_[0], True), (rings[-1], us_[-1], False)):
        cz_ = sum(mb.v[j][2] for j in ring) / NA
        c = mb.add((uc - (0.03 if flip else 0.0), 0.0, cz_), (0.0, uc / 2))
        for k in range(NA):
            t3 = [ring[k], ring[(k + 1) % NA], c]
            mb.face(t3 if flip else t3[::-1], 0)
    tail_n = len(mb.v)
    # hidden clip: 1.4 x 2.2 cm spring steel, 1.2 mm over the closure, its top buried in the knot back (no face can flicker)
    def czf(x, y):
        h = klow(x, y)
        return (kb(x, y) - GAP - 0.02) if h is None else h
    clip = dense(rounded_rect(0.6, 2.8, -0.7, 0.7, 0.25), 0.25)
    slab(mb, clip, lambda x, y: czf(x, y) + 0.15, lambda x, y: kb(x, y) + 0.2, 1, 1, 1, 1.0, bevel=0.1)   # top is buried in the knot
    o = obj_from(name, mb.v, mb.f, mb.uv, M, mb.m); o['tail_n'] = tail_n; o['clip_n'] = tail_n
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
    # (the strap's underside sits 0.4 mm above the card's: never two faces on one plane)
    return [(rounded_rect(0, 3.6, -0.65, 0.65, 0.3), 0.04, 0.25, 1), (rounded_rect(3.2, 11.8, -2.7, 2.7, 0.3), 0.0, 0.09, 0)]

def build_tiebar(name, M):
    mb = MB()
    slab(mb, dense(rounded_rect(-0.25, 0.25, -2.0, 2.0, 0.08, 3), 0.3), lambda x, y: 0.0, lambda x, y: 0.15, 0, 0, 0, 0.5, bevel=0.1)
    return obj_from(name, mb.v, mb.f, mb.uv, M, mb.m)

# ---------------------------------------------------------------- main
def main():
    bpy.ops.wm.read_factory_settings(use_empty=True)
    T = make_textures()
    M = {'wool': material('M_PU_SlideWool', T, 'wool', sheen=0.15, spec=0.2), 'braid': material('M_PU_GoldBraid', T, 'braid'),
         'metal': material('M_PU_GoldMetal', T, 'metal'), 'silk': material('M_PU_TieSilk', T, 'silk', sheen=0.25, spec=0.4),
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
           'tie': 'CLIP-ON, as airlines issue to pilots (no band round the neck, a grabbed tie comes away): firm pre-formed '
                  'four-in-hand knot, inverted trapezoid 39 mm at the straight top edge tapering to 24 mm, 45 mm tall, smooth '
                  'rounded front; one soft teardrop dimple about 35 mm; blade widening evenly to 80 mm with a symmetric point; '
                  'knot, dimple and blade are one continuous mesh. A small hidden steel clip (material 1) sits behind the knot '
                  'on the collar closure behind the top button. The knot is rigid; only the blade follows the shirt. Black satin '
                  '(sRGB 0.015, roughness 0.3): a dark tie is the airline standard.',
           'epaulette': 'owner 12-04 (2): navy slip-on board, straight and flat (rigid, no bend), 115 mm long (100 on short '
                        'shoulders), 50 mm wide, 4.5 mm thick, gold bars near the sleeve end, from just beside the collar to 5 mm '
                        'inside the shoulder edge, on clavicle; it covers the shirt strap (not modelled), whose 9 mm white button '
                        'shows at the collar end.',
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
                o = build_epaulette(nm, f['z0'], 4 if rank == 'captain' else 3, [M['wool'], M['braid'], M['cotton']], L)
                recalc(o); rs = 'flat board %.1f cm, underside %.2f cm over the fitted plane, shoulder run %.1f cm, collar cut %.2f cm' % (
                    L, f['z0'], P['ep_run'][item[-1]], P['ep_cut'][item[-1]])
            elif base == 'Tie':
                SNAPLOG.append('%s %s' % (nm, knot_setup(nm, P, f)))
                for ks in (1.0,):   # (narrowing the knot was tried in pass 5: no help, the collar tips lie below the knot)
                    KNOT_S[nm] = ks; o = build_tie(nm, Sp, us, vs, L, [M['silk'], M['metal']])
                    recalc(o); rs = snap(o, f, P, base)
                    if o['knot_bad'] == 0 or ks == 1.0: break
                    me_ = o.data; bpy.data.objects.remove(o); bpy.data.meshes.remove(me_)
                SNAPLOG.append('%s knot width x%.2f (top %.1f cm) %s' % (nm, ks, 2.4 + 1.5 * ks, o.get('bad_at', '') + ' ' + o.get('tip_lift', '')))
            elif base == 'Wings': o = build_plate(nm, Sp, us, vs, L, wings_outline, 0.3, [M['metal']])
            elif base == 'NameBadge': o = build_plate(nm, Sp, us, vs, L, badge_outline, 0.2, [M['enamel'], M['metal']], mi_side=1)
            else:
                o = build_plate(nm, Sp, us, vs, L, card_outline, 0.1, [M['card'], M['enamel']], mi_side=1, uvs=1.0); fix_card_uv(o)
            if base not in ('Tie', 'Epaulette'): recalc(o); rs = snap(o, f, P, base)
            objs[nm] = o
            SNAPLOG.append('%s %s' % (nm, rs)); print('ADP part', nm, round(time.time() - T0, 1), flush=True)
            R = Matrix((f['U'], f['V'], f['N'])).transposed(); q = R.to_quaternion(); loc = f['o']
            cols = [[round(c, 6) for c in R.col[i][:]] for i in range(3)]
            ent['parts'][item] = dict(mesh=nm, bone=bones[item] if item in bones else bones[base], location_cm=[round(c, 3) for c in loc],
                                      quat_wxyz=[round(c, 6) for c in q], matrix_cols=cols, scale=[1.0, 1.0, 1.0])
            if base == 'Tie':   # tie bar at mid-chest, on the tie's front
                ub = 0.45 * L   # 1.2 mm over the highest point of the snapped tie front under the bar: no flicker
                zt = max(v.co.z * 100 for v in o.data.vertices if abs(v.co.x * 100 - ub) <= 0.8 and abs(v.co.y * 100) <= 2.1) + 0.12
                lb = loc + R @ Vector((ub, 0, zt))
                wb = 0.75 * TIE_W[nm](ub) / 4.0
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
    # shrinkwrap the part onto this pilot's shirt along the part normal: every underside vertex gets the exact shirt
    # height under it + GAP measured square to the shirt (GAP / cos of the shirt's slope, slope averaged over 1 cm), so a
    # steep shoulder keeps its 1.4 mm too; every other vertex moves with the underside nearest to it. Three passes (the
    # underside set changes as the part bends). Tie: the knot is rigid (not shrinkwrapped); where collar cloth lies over
    # it the knot is pressed flatter, smoothly, keeping 0.9 mm under the cloth. Epaulette strap (+button) 0.3 mm higher.
    me = o.data; tie = base == 'Tie'
    lift = TIE_LIFT.get(o.name, lambda u, y: 0.0)
    def sh(x, y, bv):
        h = cast(bv, f['o'] + f['U'] * float(x) + f['V'] * float(y) + f['N'] * 6.0, -f['N'], 18.0)
        return None if h is None else (6.0 - h[3], abs(h[1].dot(f['N'])))
    for it in range(3):
        me.update(); me.calc_loop_triangles()
        X = np.array([v.co[:] for v in me.vertices]) * 100.0
        nz = np.array([v.normal.z for v in me.vertices])
        G = np.zeros(len(X), int)
        if tie: G[o.get('tail_n', len(X)):] = 2
        if 'strap_n' in o: G[o['strap_n']:] = 3
        if 'clip_n' in o: G[o['clip_n']:] = 4
        tris = [list(t.vertices) for t in me.loop_triangles]
        owns = {g: BVHTree.FromPolygons([Vector(p) for p in X], [t for t in tris if G[t[0]] == g]) for g in set(G.tolist())}
        und, sv, cs = [], [], []
        for i in range(len(X)):
            if nz[i] > -0.5: continue
            if (tie and G[i] == 0 and knot_w(X[i, 0]) <= 0.0) or G[i] == 4: continue
            if owns[G[i]].ray_cast(Vector(X[i]) - Vector((0, 0, 0.01)), Vector((0, 0, -1)), 3.0)[0] is not None: continue
            r = sh(X[i, 0], X[i, 1], f['bvhs'])
            if r is None: continue
            und.append(i); sv.append(r[0]); cs.append(r[1])
        und = np.array(und); sv = np.array(sv); cs = np.array(cs)
        P2 = X[und, :2]; dd = ((P2[:, None, :] - P2[None, :, :]) ** 2).sum(2)
        keep = np.array([sv[k] >= np.median(sv[dd[k] <= 1.0]) - 0.8 for k in range(len(und))])
        cosm = np.array([max(np.median(cs[dd[k] <= 1.0]), 0.45) for k in range(len(und))])
        und, sv, cosm = und[keep], sv[keep], cosm[keep]; U2 = X[und, :2]
        extra = np.array([(lift(X[i, 0], X[i, 1]) if (tie and G[i] == 0) else 0.0) + (0.03 if G[i] == 3 else 0.0) for i in und])
        dl = sv + GAP / cosm + extra - X[und, 2]
        if tie:   # below the knot the blade bridges the shirt's small creases (max over 6 mm, then a soft blur): no crumple
            du = ((U2[:, None, :] - U2[None, :, :]) ** 2).sum(2); zt = X[und, 2] + dl
            zm = np.array([zt[du[k] <= 0.36].max() for k in range(len(und))])
            wt = np.exp(-du / 0.5); zb = (wt @ zm) / wt.sum(1)
            zb = np.maximum(zb, zt)
            sel = (G[und] == 0) & (X[und, 0] < KB + 6.0)
            dl = np.where(sel, zb - X[und, 2], dl)
        D = np.zeros(len(X)); Gu = G[und]; U2f = U2.astype(np.float32)
        for c0 in range(0, len(X), 400):   # chunked (memory)
            Xc = X[c0:c0 + 400, :2].astype(np.float32)
            A = ((Xc[:, 0:1] - U2f[None, :, 0]) ** 2 + (Xc[:, 1:2] - U2f[None, :, 1]) ** 2) + 1e6 * (G[c0:c0 + 400, None] != Gu[None, :])
            nn = np.argpartition(A, 3, 1)[:, :4]; w = 1.0 / (np.take_along_axis(A, nn, 1).astype(np.float64) + 1e-8)
            D[c0:c0 + 400] = (dl[nn] * w).sum(1) / w.sum(1)
        if tie: D[:] = 0.0
        else: D += 0.02   # epaulettes, badges: 0.2 mm more so steep edges stay > 0.8 mm (zfight)
        X[:, 2] += D
        for v, p in zip(me.vertices, X): v.co = Vector(p * 0.01)
        if it == 0: D0 = D.copy(); n_und = len(und)
    me.update()
    nlift = 0
    if base == 'Epaulette':
        # pass 5: the shrinkwrap above measures the gap straight down the part normal only. Where the strap's collar end
        # and the slide's collar end run down the steep shoulder-to-neck slope (065, 066), the NEAREST shirt is sideways
        # and was 0.02-0.8 mm away (flicker). Here every vertex gets its true nearest-shirt distance; closer than 1.0 mm
        # = lifted along the normal (by the slope), spread softly (4 mm, at most 2.5 mm in all) over its own piece so top and bottom move together.
        T = np.zeros(len(me.vertices))   # total lift so far: capped at 2.5 mm, never a floating slide
        for it in range(8):
            X = np.array([v.co[:] for v in me.vertices]) * 100.0
            need = np.zeros(len(X)); near = []
            for i in (range(len(X)) if it == 0 else cand):   # later passes: only the vertices that were within 3 mm
                p = X[i]
                h = P['bc'].find_nearest(f['o'] + f['U'] * float(p[0]) + f['V'] * float(p[1]) + f['N'] * float(p[2]), 0.3)
                if h[0] is None: continue
                near.append(i)
                if h[3] >= 0.10: continue
                need[i] = min((0.105 - h[3]) / max(abs(h[1].dot(f['N'])), 0.5), 0.08)
            if it == 0: cand = near
            sel = np.nonzero(need > 0)[0]
            if not len(sel): break
            nlift += len(sel)
            dxy = ((X[:, None, :2] - X[None, sel, :2]) ** 2).sum(2)
            R = (need[None, sel] * np.exp(-dxy / 0.16) * (G[:, None] == G[None, sel])).max(1)
            R = np.minimum(R, 0.25 - T); T += R
            X[:, 2] += R
            for v, p in zip(me.vertices, X): v.co = Vector(p * 0.01)
            me.update()
    nclamp = nbad = 0
    if tie:
        kb = KNOT[o.name]
        K = np.where((G == 0) & (X[:, 0] < KB + 1.8))[0]
        back = np.array([kb(X[i, 0], X[i, 1]) for i in K])
        need = np.zeros(len(K)); cc = np.zeros(len(K))
        for j, i in enumerate(K):
            lo = low_layer(P, f, X[i, 0], X[i, 1])
            if lo is None: continue
            h = P['bc'].ray_cast(f['o'] + f['U'] * float(X[i, 0]) + f['V'] * float(X[i, 1]) + f['N'] * (lo + 0.03), f['N'], 4.0)
            if h[0] is None: continue
            c = lo + 0.03 + h[3]; cc[j] = c
            if X[i, 2] > c - 0.09 and X[i, 2] - back[j] > 0.03:
                need[j] = min(1.0, 1.0 - (c - 0.09 - back[j]) / (X[i, 2] - back[j]))
        # smooth press: s(u, y) = 1 - soft max of the needed squeeze (gaussian, 6 mm), the back stays where it is
        sel = need > 0
        if sel.any():
            Q = X[K][:, :2]; Qs = Q[sel]; ns = need[sel]
            R = (ns[None, :] * np.exp(-((Q[:, None, :] - Qs[None, :, :]) ** 2).sum(2) / 0.36)).max(1)
            R = np.minimum(R, 0.8)
            X[K, 2] = back + (X[K, 2] - back) * (1 - R)
            nclamp = int(sel.sum()); nbad = int((need > 0.8).sum())
            if nbad: o['bad_at'] = 'u %.1f..%.1f |y| %.1f..%.1f room %.2f..%.2f cm' % (X[K][need > 0.8, 0].min(), X[K][need > 0.8, 0].max(), np.abs(X[K][need > 0.8, 1]).min(), np.abs(X[K][need > 0.8, 1]).max(), min(0.0, 0.0) + (1 - need[need > 0.8]).min() * 1, (1 - need[need > 0.8]).max())
            # pass 5: where a collar point lies flat on the closure right under the knot (066: blade edges 4-6 cm down,
            # 9-14 mm off the centre) there is no room under it; the blade edge rides 1 mm OVER that collar tip instead
            # of cutting through it (soft 6 mm blend, the knot itself keeps its shape)
            bad = np.where(need > 0.8)[0]
            if len(bad):
                Q = X[K][:, :2]
                lift = np.array([max(0.0, cc[j] + 0.10 - X[K][((Q - Q[j]) ** 2).sum(1) <= 0.0225, 2].min()) for j in bad])
                G0 = np.where(G == 0)[0]
                Rl = (lift[None, :] * np.exp(-((X[G0][:, None, :2] - Q[bad][None, :, :]) ** 2).sum(2) / 0.36)).max(1)
                X[G0, 2] += Rl
                for i in G0: me.vertices[i].co = Vector(X[i] * 0.01)
                gap = np.array([X[K][((Q - Q[j]) ** 2).sum(1) <= 0.0225, 2].min() - cc[j] for j in bad])
                o['tip_lift'] = 'blade edge over collar tips: %d pts, %d lifted (max %.1f mm), gap after %.1f..%.1f mm' % (
                    len(bad), int((lift > 0).sum()), lift.max() * 10, gap.min() * 10, gap.max() * 10)
                nbad = int((gap < 0.09).sum())   # real crossings left (the old count also took blade points lying OVER the tip)
            for i in K: me.vertices[i].co = Vector(X[i] * 0.01)
            me.update()
    o['knot_bad'] = nbad
    return 'snapped %d underside pts, shift %.2f..%.2f cm, knot pts pressed under collar %d, knot vs collar unresolved %d, clearance lifts %d' % (
        n_und, D0.min(), D0.max(), nclamp, nbad, nlift)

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
                kn = item == 'Tie' and v.co.x * 100 < KB + 1.8
                kb_ = [P['bf']] if kn else bvhs
                h = cast(kb_, w + nout * 3.0, -nout, 8.0)   # shirt straight under this point, along the part's normal
                if h is None and kn: kb_ = bvhs; h = cast(bvhs, w + nout * 3.0, -nout, 8.0)
                if h is None: continue
                sd = h[3] - 3.0
                if sd >= 0:   # clearance = distance to the nearest shirt point (square to the shirt, not along the normal)
                    sd = min([sd] + [b.find_nearest(w)[3] for b in kb_ if b.find_nearest(w)[0] is not None])
                if kn and sd > 0.2: nopen += 1   # rigid knot back more than 2 mm off the closure (counted, kept in the stats)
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
                    if item == 'Tie' and v.co.x * 100 < KB + 1.8 and h[3] < 2.92: nknot += 1
                    else: nunder += 1
            if not sds:
                report.append('%s %-12s NO underside point over the shirt found (check not possible)' % (pname, item)); print('ADP no underside', pname, item); continue
            p['clearance_mm'] = [round(dmin * 10, 2), round(dmax * 10, 2)]; p['clearance_p99_mm'] = round(float(np.percentile(sds, 99)) * 10, 2)
            p['over_2mm_pct'] = round(100.0 * sum(1 for x in sds if x > 0.2) / max(len(sds), 1), 1)
            p['verts_under_shirt'] = nunder
            if item == 'Tie': p['knot_verts_under_collar'] = nknot; p['knot_pts_over_neck_opening'] = nopen; p['blade_pts_over_tail'] = ntail
            if item.startswith('Epaulette'):
                p['moved_out_past_collar_cm'] = round(P.get('ep_shift', {}).get(item[-1], 0.0), 2)
                p['strap_shortened_at_collar_cm'] = round(P.get('ep_cut', {}).get(item[-1], 0.0), 2)
            report.append('%s %-12s min %5.2f mm  max %5.2f mm  (%d underside pts, %d outside 0-2 mm, p99 %.2f) worst-at %s min-at %s under %d knot %d knotair %d' % (pname, item, dmin * 10, dmax * 10, n, nbad, p['clearance_p99_mm'], worst, wmin, nunder, nknot, nopen))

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
    sc.render.engine = 'BLENDER_EEVEE'; sc.eevee.taa_render_samples = 32
    sc.eevee.use_ssr = True; sc.eevee.use_gtao = True; sc.eevee.use_soft_shadows = True
    sc.render.film_transparent = True; sc.render.resolution_x = 1200; sc.render.resolution_y = 1500
    sc.view_settings.view_transform = 'Filmic'; sc.view_settings.look = 'Medium High Contrast'; sc.view_settings.exposure = -0.6   # white keeps its folds
    w = bpy.data.worlds.new('w'); sc.world = w; w.use_nodes = True
    sky = w.node_tree.nodes.new('ShaderNodeTexSky'); sky.sky_type = 'HOSEK_WILKIE'; sky.sun_direction = (0.3, 0.6, 0.75)
    w.node_tree.links.new(sky.outputs['Color'], w.node_tree.nodes['Background'].inputs['Color'])
    w.node_tree.nodes['Background'].inputs['Strength'].default_value = 0.35
    for nm, loc, en in (('key', (1.2, 2.0, 2.4), 160), ('fill', (-1.5, 1.6, 1.8), 50), ('rim', (0, -2, 2.4), 120)):
        l = bpy.data.objects.new(nm, bpy.data.lights.new(nm, 'AREA')); l.data.energy = en; l.data.size = 1.0
        l.location = loc; sc.collection.objects.link(l)
        l.rotation_euler = (Vector((0, 0, 1.3)) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    cam = bpy.data.objects.new('cam', bpy.data.cameras.new('cam')); sc.collection.objects.link(cam); sc.camera = cam
    for o in objs.values(): o.hide_render = True
    for pid in ([a[5:].split(',') for a in ARGS if a.startswith('pids=')] or [('060', '069')])[0]:
        P = pilots[pid]; ent = fit['pilots']['MH_%s_pilot' % pid]; made = []
        d = json.load(open(PROBE % pid))
        waist = P['waist']
        for k in ('body', 'face', 'cloth'):
            me = bpy.data.meshes.new('pv_' + k); me.from_pydata([(x / 100, y / 100, z / 100) for x, y, z in d[k]['v']], [], d[k]['t'])
            for p in me.polygons: p.use_smooth = True
            if k == 'cloth':
                me.materials.append(shirt); me.materials.append(trou)
                # colour by the outfit's own pieces (shirt / trousers / belt / shoes are separate shells), never by a
                # height line: a line cuts whole triangles and draws a fake saw-tooth hem
                V = np.round(np.array(d[k]['v']), 3); T = np.array(d[k]['t'])
                _, inv = np.unique(V, axis=0, return_inverse=True); inv = inv.ravel(); par = np.arange(inv.max() + 1)
                def root(x):
                    while par[x] != x: par[x] = par[par[x]]; x = par[x]
                    return x
                for a, b, c in inv[T]:
                    ra = root(a); par[root(b)] = ra; par[root(c)] = ra
                shell = np.array([root(x) for x in inv[T[:, 0]]])
                dark = {}
                for s in np.unique(shell):
                    z = V[T[shell == s].ravel(), 2]
                    dark[s] = z.max() < waist + 4   # trousers, shoes, belt end below the hem; the shirt reaches the collar
                for i, p in enumerate(me.polygons): p.material_index = 1 if dark[shell[i]] else 0
            else: me.materials.append(skin)
            o = bpy.data.objects.new('pv_' + k, me); sc.collection.objects.link(o); made.append(o)
        for item, p in ent['parts'].items():
            src = objs[p['mesh']]; o = bpy.data.objects.new('pv_' + item, src.data); sc.collection.objects.link(o)
            m = placed_matrix(p); o.matrix_world = Matrix.Diagonal((0.01, 0.01, 0.01, 1)) @ m @ Matrix.Diagonal((100, 100, 100, 1)); made.append(o)
        top = P['top'] / 100
        views = [('front', Vector((0.25, 1.05, top - 0.12)), Vector((0, 0, top - 0.17)), 40),
                 ('shoulder', Vector((0.50, 0.50, top + 0.08)), Vector((0.08, 0, top - 0.08)), 50),
                 ('knot', Vector((0.06, 0.42, top - 0.06)), Vector((0.0, 0.07, (P['kt'] - 2.5) / 100)), 85)]
        for vn, cl, tg, lens in views:
            cam.location = cl; cam.data.lens = lens
            cam.rotation_euler = (tg - cl).to_track_quat('-Z', 'Y').to_euler()
            sc.render.filepath = OUT + '/pv_%s_%s.png' % (pid, vn); bpy.ops.render.render(write_still=True)
        for o in made: bpy.data.objects.remove(o)

if __name__ == '__main__':
    main()
