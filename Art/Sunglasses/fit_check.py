# Head-fit check of the pilot aviator sunglasses (to-do 399) on the 16 pilot heads (MH_060..075, F:/ADP-Work/skin2/night).
# Places the glasses the real way per pilot: nose pads resting on the nose, lenses in front of the eyes with a light
# pantoscopic tilt, temples spread just enough to clear the sides of the head, tips curling down behind the ears.
# The front may sit up to 7 mm lower on the nose (wider there = lenses further from the lashes; >= 3 mm lash clearance).
# Per side an optician's ear-root bend: the temple runs straight to the ear root, then bends 'angle_deg' down over 6 mm
# (fit.json temple_bend: point_mm = bend start on the wire centre line, set mm with closed temples; along_temple_mm from
# the hinge). Applied before the end-piece pitch and the spread. Angle 0 = the stock curl already drops behind the ear.
# Writes Art/Sunglasses/fit.json (per pilot + average) and prints the result table.
#   python -I Art/Sunglasses/fit_check.py      (needs F:/ADP-Work/sunglasses/parts.json from make_sunglasses.py)
# Head data: Unreal component space, cm, z up, face looks +y (nose tip = largest y). Glasses set: mm, +x wearer right,
# +y front, +z up, origin = bridge centre. The fit puts the set's +y along the head's facing (+y), no yaw/roll.
# Signed distances use the nearest head vertex and its normal (head mesh 19k verts, ~1-3 mm apart); "head inside a
# glasses part" uses the generalised winding number of the part's closed shells.
import json, math, os, sys
import numpy as np
from scipy.spatial import cKDTree

HERE = os.path.dirname(os.path.abspath(__file__))
HEADS = 'F:/ADP-Work/skin2/night'
PARTS = json.load(open('F:/ADP-Work/sunglasses/parts.json'))
ROSTER = {p['name']: p for p in json.load(open(os.path.join(HERE, '..', '..', 'Data', 'people-roster.json')))}
EYE_BELOW_SELLION = 2.0     # mm: pupil height below the nose-bridge (sellion) point
LENS_EYE_V = 5.0            # mm: the eye looks through the lens 5 mm above its middle line (v = 5 -> set z = -8)
TILTS = (8.0, 5.0, 11.0, 2.0, 14.0)
PITCHES = (0.0, -2.0, 2.0, -4.0, 4.0, -6.0, 6.0, -8.0, 8.0, -10.0, -12.0)   # temple bend at the end piece, deg; real opticians adjust about +-10   # pantoscopic tilt tried, deg (lens bottom towards the cheek); sets the temple height at the ear
SPREADS = np.arange(-3.0, 14.01, 0.5)  # temple spread per side, deg (+ = tips outwards)

def rx(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])

def rz(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])

def winding(P, V, T):
    """Generalised winding number of points P (N,3) w.r.t. triangles V[T]."""
    A, B, C = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; w = np.zeros(len(P))
    for i in range(0, len(P), 64):
        p = P[i:i + 64, None, :]; a, b, c = A[None] - p, B[None] - p, C[None] - p
        la, lb, lc = (np.linalg.norm(x, axis=2) for x in (a, b, c))
        det = np.einsum('ijk,ijk->ij', a, np.cross(b, c))
        den = la * lb * lc + np.einsum('ijk,ijk->ij', a, b) * lc + np.einsum('ijk,ijk->ij', b, c) * la + np.einsum('ijk,ijk->ij', c, a) * lb
        w[i:i + 64] = np.arctan2(det, den).sum(1) / (2 * math.pi)
    return w

def covered(p, sx, V, T, reach=25.0):
    """True when a ray from p straight outwards (x * sx) meets the head mesh within 'reach' mm: something (the auricle)
    lies outside the point, so the point sits between the ear and the skull, not on the outer face of the ear."""
    A, B, C = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    lo = np.minimum(np.minimum(A, B), C); hi = np.maximum(np.maximum(A, B), C)
    m = (lo[:, 1] <= p[1]) & (hi[:, 1] >= p[1]) & (lo[:, 2] <= p[2]) & (hi[:, 2] >= p[2])
    A, B, C = A[m, 1:], B[m, 1:], C[m, 1:]; q = p[1:]
    d = (B[:, 0] - A[:, 0]) * (C[:, 1] - A[:, 1]) - (C[:, 0] - A[:, 0]) * (B[:, 1] - A[:, 1])
    u = ((q[0] - A[:, 0]) * (C[:, 1] - A[:, 1]) - (C[:, 0] - A[:, 0]) * (q[1] - A[:, 1])) / (d + 1e-12)
    v = ((B[:, 0] - A[:, 0]) * (q[1] - A[:, 1]) - (q[0] - A[:, 0]) * (B[:, 1] - A[:, 1])) / (d + 1e-12)
    ok = (np.abs(d) > 1e-9) & (u >= 0) & (v >= 0) & (u + v <= 1)
    x = (V[T[m, 0], 0] * (1 - u - v) + V[T[m, 1], 0] * u + V[T[m, 2], 0] * v)[ok]
    h = (x - p[0]) * sx
    return bool(((h > 0.3) & (h < reach)).any())

def load_head(name):
    f = json.load(open(os.path.join(HEADS, name + '.json')))['face']
    V = np.array(f['v'], float) * 10.0; T = np.array(f['t'], int)
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]])
    N = np.zeros_like(V)
    for k in range(3): np.add.at(N, T[:, k], fn)
    N /= np.linalg.norm(N, axis=1)[:, None] + 1e-12
    tip = V[:, 1].argmax()
    if N[tip, 1] < 0: N = -N                       # outward normals
    return V, T, N

def landmarks(V):
    tip = V[V[:, 1].argmax()]; x0 = tip[0]
    m = (np.abs(V[:, 0] - x0) < 2.5) & (V[:, 2] > tip[2] + 12) & (V[:, 2] < tip[2] + 45) & (V[:, 1] > tip[1] - 45)
    S = V[m]; sel = S[S[:, 1].argmin()]
    return tip, sel, x0

_ARR = {name: (np.array(d['v'], float), np.array(d['t'], int)) for name, d in PARTS.items()}

sys.path.insert(0, HERE)
from sunglasses_dims import temple_path, HINGE
_CL = {}
for _side, _s in (('R', 1), ('L', -1)):                 # temple wire centre line in set mm (closed temples)
    _p, _L = temple_path(_s); _CL[_side] = (np.array(_p) + np.array([_s * HINGE[0], HINGE[1], HINGE[2]]), np.array(_L) + 2.6)
BEND_ZONE, BEND_STEPS = 6.0, 6     # ear-root bend: the wire bends over 6 mm (6 steps) like an optician's hand bend

def bend_point(side, yb):
    """Centre-line point (set mm) and length along the temple from the hinge where the temple wire crosses y = yb."""
    C, L = _CL[side]; i = int(np.clip(np.searchsorted(-C[:, 1], -yb), 1, len(C) - 1))
    f = (C[i - 1, 1] - yb) / (C[i - 1, 1] - C[i, 1] + 1e-12)
    return C[i - 1] + f * (C[i] - C[i - 1]), float(L[i - 1] + f * (L[i] - L[i - 1]))

def bend(v, side, yb, ang):
    """Ear-root bend: everything behind y = yb (set mm, closed temple) turns 'ang' deg down (+) about x, spread over
    BEND_ZONE mm so the wire stays round (no kink)."""
    if not ang: return v
    ys = [yb - i * BEND_ZONE / BEND_STEPS for i in range(BEND_STEPS)]
    cs = np.array([bend_point(side, y)[0] for y in ys]); oy = np.concatenate([v[:, 1], cs[:, 1]])
    P = np.vstack([v, cs]).copy(); R = rx(ang / BEND_STEPS)
    for i, y in enumerate(ys):
        m = oy < y - 1e-9; c = P[len(v) + i].copy(); P[m] = (P[m] - c) @ R.T + c
    return P[:len(v)]

def glasses(spread, only=None, pitch=None, bends=None):
    """Glasses parts in set mm with the temples (and their tips) bent at the ear root ('bends' = {side: (yb, deg)}),
    pitched at the end piece and turned 'spread' deg outwards about their hinges."""
    out = {}
    for name, d in PARTS.items():
        if only and name not in only: continue
        v, t = _ARR[name]
        side = 'R' if name.endswith('_R') else 'L'
        if name.startswith('Temple'):
            b = (bends or {}).get(side)
            if b: v = bend(v, side, b[0], b[1])
            piv = np.array(PARTS['Temple_' + side]['pivot']); a = spread[side] * (1 if side == 'R' else -1)
            pz = (pitch or {}).get(side, 0.0)      # optician's temple angle at the end piece (+ = tip down)
            v = (v - piv) @ rx(pz).T @ rz(a).T + piv   # pitch first, then spread (= Blender XYZ euler)
        out[name] = (v, t)
    return out

def place(G, T0, tilt):
    R = rx(-tilt); return {k: (v @ R.T + T0, t) for k, (v, t) in G.items()}

def sd(P, tree, V, N, k=6):
    """Signed distance (negative = inside the head): distance to the nearest head vertex, side by the majority of the
    6 nearest vertices' normals (single odd normals at the lids/eye holes cannot flip it); further than 6 mm = outside."""
    d, i = tree.query(P, k=k); s = np.einsum('ijk,ijk->ij', P[:, None, :] - V[i], N[i])
    inside = ((s < 0).sum(1) > k // 2) & (d[:, 0] < 6.0)
    depth = np.minimum(0.0, s[:, :3]).mean(1)          # inside: depth below the local surface planes (not the vertex gap)
    return np.where(inside, np.minimum(depth, -1e-4), d[:, 0])

def bend_info(side, b):
    """Ear-root bend for fit.json: bend start on the temple centre line (set mm, closed temple), length from the hinge, angle."""
    p, L = bend_point(side, b[0])
    return {'point_mm': [round(float(c), 2) for c in p], 'along_temple_mm': round(L, 1), 'angle_deg': b[1], 'zone_mm': BEND_ZONE}

def fit(name):
    V, T, N = load_head(name); tree = cKDTree(V)
    tip, sel, x0 = landmarks(V)
    pupil_z = sel[2] - EYE_BELOW_SELLION
    em = (np.abs(V[:, 2] - pupil_z) < 2) & (np.abs(np.abs(V[:, 0] - x0) - 31) < 3) & (V[:, 1] > sel[1] - 40)
    eye_y = V[em, 1].max() if em.any() else sel[1]        # eyelid / eye surface in front of the pupils
    band = (V[:, 2] < pupil_z + 30) & (V[:, 2] > pupil_z - 60) & (V[:, 1] < sel[1] - 50)
    ears = {}
    for side, sx in (('R', 1), ('L', -1)):              # the ear's helix: the outermost 12 mm of the head side
        e = V[band & (V[:, 0] * sx > (V[band, 0] * sx).max() - 12.0)]; ears[side] = (e[e[:, 2].argmax()], (e[:, 0] * sx).max())
    G0 = glasses({'R': 0.0, 'L': 0.0}); front = {k: g for k, g in G0.items() if not k.startswith('Temple')}

    def front_fit(tilt, dz):
        z0 = pupil_z - (-13.0 + LENS_EYE_V) + dz       # set origin z: the lens line v = 5 at pupil height (+- a few mm)
        y = sel[1] + 40.0; step = 1.0
        while y > sel[1] - 25.0:                       # slide back until the pads rest on the nose (1 mm, then 0.1 mm steps)
            Pp = place(front, np.array([x0, y, z0]), tilt)
            pads = np.vstack([Pp['NosePad_L'][0], Pp['NosePad_R'][0]])
            rest = np.vstack([v[::2] for k, (v, t) in Pp.items() if not k.startswith('NosePad')])   # every 2nd vertex while sliding
            hit_pad, hit_rest = sd(pads, tree, V, N).min() <= 0.15, sd(rest, tree, V, N).min() <= 0.15
            if hit_pad or hit_rest:
                if step > 0.1: y += step; step = 0.1; y -= step; continue
                return np.array([x0, y, z0]) if hit_pad and not hit_rest else None   # something else touching first = no fit
            y -= step
        return None

    def temples(T0, tilt):
        spread, tips, pitch, bends = {}, {}, {}, {}
        R = rx(-tilt)
        for side, sx in (('R', 1), ('L', -1)):
            top, hx = ears[side]; ytop = float(((top - T0) @ R)[1])     # helix top in set coords
            opts = [(pz, None) for pz in PITCHES if abs(pz) <= 8]          # small end-piece angle first, no bend
            for pz in (0.0, 2.0, -2.0, 4.0, -4.0, 6.0, 8.0):              # then the ear-root bend: straight to the root, down behind the ear
                for off in (0.0, -6.0, 6.0):
                    yb = float(np.clip(ytop + off, -132.0, -80.0))
                    for ang in (10.0, 20.0, 30.0, -10.0):
                        opts.append((pz, (yb, ang)))
            yb0 = float(np.clip(ytop, -132.0, -80.0))
            opts.sort(key=lambda o: abs(o[0]) / 2 + (abs(o[1][1]) / 10 + (o[1][0] != yb0) * 0.5 if o[1] else 0))
            first = None; base = {}
            for pz, bd in opts:                          # first temple shape that puts the tip behind the ear
                chosen = None; bb = {side: bd} if bd else None
                for a in SPREADS[SPREADS >= base.get(pz, -99.0) - 2.0]:   # smallest spread that clears the head side (light contact = real)
                    G = place(glasses({'R': a, 'L': a}, ('Temple_' + side, 'TempleTip_' + side), {side: pz}, bb), T0, tilt)
                    P = np.vstack([G['Temple_' + side][0], G['TempleTip_' + side][0]])
                    if sd(P, tree, V, N).min() >= 0.2: chosen = float(a); break
                if chosen is None: continue
                if bd is None: base[pz] = chosen
                G = place(glasses({'R': chosen, 'L': chosen}, ('TempleTip_' + side,), {side: pz}, bb), T0, tilt)
                tv = G['TempleTip_' + side][0]; low = tv[tv[:, 2].argmin()]
                # behind the ear = the auricle lies outside the tip's lowest point (within 4 mm in y and z), by at least 2 mm
                m = (np.abs(V[:, 1] - low[1]) < 4) & (np.abs(V[:, 2] - low[2]) < 4)
                # ... and the tip end hangs at least 8 mm below the top of the helix (down the ear root, not over the top)
                # ... and the auricle really covers the tip end from outside (a ray outwards meets the ear: not lying on its face)
                behind = bool(m.any() and (V[m, 0] * sx - low[0] * sx).max() >= 2.0 and low[2] < top[2] - 8.0 and covered(low, sx, V, T))
                res = (chosen, {'touch_mm': round(float(tree.query(tv)[0].min()), 2), 'behind_ear': behind}, pz, bd)
                if first is None: first = res
                if behind: first = res; break
            if first is None: first = (float(SPREADS[-1]), {'touch_mm': -1.0, 'behind_ear': False}, 0.0, None)
            spread[side], tips[side], pitch[side], bends[side] = first
            if bends[side] is None: bends[side] = (yb0, 0.0)   # no extra bend: the stock curl already drops behind the ear root
        return spread, tips, pitch, bends

    # eyes: the face json holds the skin (largest piece) plus eyeballs, lash cards, teeth as separate pieces
    from scipy.sparse import coo_matrix
    from scipy.sparse.csgraph import connected_components
    e = np.vstack([T[:, [0, 1]], T[:, [1, 2]], T[:, [2, 0]]])
    lab = connected_components(coo_matrix((np.ones(len(e)), (e[:, 0], e[:, 1])), shape=(len(V), len(V))), directed=False)[1]
    skin = lab == np.bincount(lab).argmax()
    eyes = {}
    for side, sx in (('R', 1), ('L', -1)):
        win = (np.abs(V[:, 2] - pupil_z) < 12) & ((V[:, 0] - x0) * sx > 14) & ((V[:, 0] - x0) * sx < 50)
        ew = win & ~skin & (np.abs(V[:, 2] - pupil_z) < 7)
        cornea = V[ew][V[ew, 1].argmax()]                      # most forward eye (non-skin) vertex = cornea front
        lid_y = V[win & skin, 1].max()                         # eyelid skin
        lash_y = max(lid_y + 10.0, V[win & ~skin, 1].max())    # lash tips: estimate lid + 10 mm (cards in the json are LOD-short)
        eyes[side] = (cornea, lash_y, sx)

    def eye_checks(G):
        lens = np.vstack([G['Lens_L'][0], G['Lens_R'][0]]); lash, l2e = 99.0, 99.0
        for side, (cornea, lash_y, sx) in eyes.items():
            w = lens[((lens[:, 0] - x0) * sx > 14) & ((lens[:, 0] - x0) * sx < 50) & (np.abs(lens[:, 2] - pupil_z) < 12)]
            if len(w): lash = min(lash, float(w[:, 1].min() - lash_y))
            c = lens[np.hypot(lens[:, 0] - cornea[0], lens[:, 2] - cornea[2]) < 5]      # along the view axis (+y)
            if len(c): l2e = min(l2e, float(c[:, 1].min() - cornea[1]))
        return lash, l2e

    def head_in(G):
        n = 0
        for k, (v, t) in G.items():
            lo, hi = v.min(0) - 0.01, v.max(0) + 0.01; m = np.all((V > lo) & (V < hi), axis=1)
            if m.any(): n += int((winding(V[m], v, t) > 0.5).sum())
        return n

    fronts = []                                      # 1) the front on the nose: lenses, pads, bridge (temples closed)
    for dz in (0.0, -3.0, 3.0, -5.0, -7.0):         # pads seated lower on the wider part of the nose = lenses further forward
        for tilt in TILTS:
            T0 = front_fit(tilt, dz)
            if T0 is None: continue
            F = place(front, T0, tilt)
            s_f = sd(np.vstack([v for v, t in F.values()]), tree, V, N)
            lens_clear = float(tree.query(np.vstack([F['Lens_L'][0], F['Lens_R'][0]]))[0].min())
            lash, l2e = eye_checks(F)
            fronts.append(((int((s_f < -0.05).sum()) + 100 * (lens_clear < 3.0) + 100 * (lash < 3.0), abs(dz), abs(l2e - 12.0)), T0, tilt, dz))
    fronts.sort(key=lambda c: c[0]); cands = []
    for fs, T0, tilt, dz in fronts[:8]:              # 2) temples (spread, end-piece angle, ear-root bend) for the best fronts
        spread, tips, pitch, bends = temples(T0, tilt)
        G = place(glasses(spread, None, pitch, bends), T0, tilt)
        s_all = sd(np.vstack([v for v, t in G.values()]), tree, V, N)
        score = (int((s_all < -0.05).sum()) + (fs[0] - fs[0] % 100), -sum(t['behind_ear'] for t in tips.values()), fs[1], fs[2])
        cands.append((score, T0, tilt, spread, tips, pitch, bends))
        if len(cands) >= 3 and min(c[0][:2] for c in cands) == (0, -2): break   # a clean fit with both tips behind the ears
    if not cands: return {'name': name, 'error': 'pads never reached the nose'}
    cands.sort(key=lambda c: c[0]); best = cands[0]; inside_parts = None
    for c in cands[:6]:                                      # first good candidate with no head point inside the glasses
        n = head_in(place(glasses(c[3], None, c[5], c[6]), c[1], c[2]))
        if c[0][:2] > cands[0][0][:2]: break
        if n == 0: best, inside_parts = c, 0; break
        if inside_parts is None: inside_parts = n
    _, T0, tilt, spread, tips, pitch, bends = best
    G = place(glasses(spread, None, pitch, bends), T0, tilt)
    if inside_parts: inside_parts = head_in(G)
    allv = np.vstack([v for v, t in G.values()]); s_all = sd(allv, tree, V, N)
    lash_clear, lens_to_eye = eye_checks(G)
    lens = np.vstack([G['Lens_L'][0], G['Lens_R'][0]]); lens_clear = float(tree.query(lens)[0].min())
    pads = np.vstack([G['NosePad_L'][0], G['NosePad_R'][0]]); pad_d = float(tree.query(pads)[0].min())
    pivot = T0 / 10.0
    return {'name': name, 'female': ROSTER.get(name, {}).get('female'),
            'location_cm': [round(float(c), 3) for c in pivot], 'tilt_deg': tilt,
            'temple_spread_deg': spread, 'temple_pitch_deg': pitch, 'temple_bend': {sd_: bend_info(sd_, bends[sd_]) for sd_ in ('R', 'L')}, 'head_verts_in_glasses': inside_parts,
            'glasses_verts_in_head': int((s_all < -0.05).sum()), 'deepest_mm': round(float(min(0.0, s_all.min())), 2),
            'lens_clear_mm': round(lens_clear, 2), 'lens_to_cornea_mm': round(lens_to_eye, 1), 'lens_to_lash_tips_mm': round(lash_clear, 2), 'pads_touch_mm': round(pad_d, 2), 'tips': tips,
            'nose_tip_cm': [round(float(c) / 10, 3) for c in tip], 'sellion_cm': [round(float(c) / 10, 3) for c in sel]}

if __name__ == '__main__':
    names = sorted(f[:-5] for f in os.listdir(HEADS) if f.endswith('_pilot.json'))
    from multiprocessing import Pool
    with Pool(min(16, os.cpu_count() or 4)) as pool: res = pool.map(fit, names)   # one head per process
    ok = [r for r in res if 'error' not in r]
    avg = {'location_rel_sellion_cm': [round(float(np.mean([r['location_cm'][i] - r['sellion_cm'][i] for r in ok])), 3) for i in range(3)],
           'tilt_deg': round(float(np.mean([r['tilt_deg'] for r in ok])), 1),
           'temple_spread_deg': round(float(np.mean([(r['temple_spread_deg']['R'] + r['temple_spread_deg']['L']) / 2 for r in ok])), 1),
           'temple_pitch_deg': round(float(np.mean([(r['temple_pitch_deg']['R'] + r['temple_pitch_deg']['L']) / 2 for r in ok])), 1)}
    json.dump({'note': 'location_cm = glasses origin (bridge centre) in head (face mesh) component space, Unreal cm; glasses +y '
                       '(front) along the head facing +y, z up; tilt = pantoscopic tilt (rotation about x, lens bottom back); '
                       'temple_spread_deg: Temple_R turns +a about its hinge z, Temple_L -a (outwards). Sellion = nose-bridge point.',
               'average': avg, 'pilots': res}, open(os.path.join(HERE, 'fit.json'), 'w'), indent=1)
    print('pilot          sex tilt spreadR/L  inHead inGlasses lensClr cornea lashes padTouch tipR(touch,behind) tipL        bendR/L(mm,deg)       PASS')
    npass = 0
    for r in res:
        if 'error' in r: print(r['name'], r['error']); continue
        t, b = r['tips'], r['temple_bend']
        ok = (r['glasses_verts_in_head'] == 0 and not r['head_verts_in_glasses'] and r['lens_to_lash_tips_mm'] >= 3.0
              and r['lens_clear_mm'] >= 3.0 and t['R']['behind_ear'] and t['L']['behind_ear']); npass += ok
        print('%-14s %s  %4.1f  %4.1f/%4.1f  %5d %6d %8.2f %6.1f %6.2f %7.2f   %5.2f %-5s  %5.2f %-5s %5.1f,%5.1f/%5.1f,%5.1f  %s' % (
            r['name'], 'F' if r['female'] else 'M', r['tilt_deg'], r['temple_spread_deg']['R'], r['temple_spread_deg']['L'],
            r['glasses_verts_in_head'], r['head_verts_in_glasses'], r['lens_clear_mm'], r['lens_to_cornea_mm'], r['lens_to_lash_tips_mm'], r['pads_touch_mm'],
            t['R']['touch_mm'], t['R']['behind_ear'], t['L']['touch_mm'], t['L']['behind_ear'],
            b['R']['along_temple_mm'], b['R']['angle_deg'], b['L']['along_temple_mm'], b['L']['angle_deg'], 'PASS' if ok else 'FAIL'))
    print('PASSING %d / %d' % (npass, len(res)))
    print('AVERAGE', avg)
