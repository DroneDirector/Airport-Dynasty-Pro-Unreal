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
for _k in ('OMP_NUM_THREADS', 'OPENBLAS_NUM_THREADS', 'MKL_NUM_THREADS'): os.environ.setdefault(_k, '1')   # one thread per head process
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

sys.path.insert(0, HERE)
from sunglasses_pose import rx, rz, rot_axis  # noqa: E402  (the one shared pose: sunglasses_pose.py)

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

def ray_hits(p, d, V, T, reach):
    """Distances (mm, sorted) at which a ray from p along unit d meets the head mesh within 'reach' (0.2 mm skipped)."""
    A, B, C = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]; e1, e2 = B - A, C - A; d = np.asarray(d, float)
    h = np.cross(d, e2); a = (e1 * h).sum(1); ok = np.abs(a) > 1e-9; f = 1.0 / np.where(ok, a, 1.0)
    s = p - A; u = f * (s * h).sum(1); q = np.cross(s, e1); v = f * (q @ d); t = f * (e2 * q).sum(1)
    return np.sort(t[ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0.2) & (t < reach)])

def in_retro_slot(p, V, T):
    """The tip point sits in the slot BEHIND the auricle, not in the bowl of the ear (concha) or on the cheek in front:
    straight back (-y) it is open (no head surface within 30 mm: the slot opens backwards, the bowl has the antihelix
    wall right behind), and straight ahead (+y) the ear root / skull is within 25 mm."""
    return len(ray_hits(p, (0, -1.0, 0), V, T, 30.0)) == 0 and len(ray_hits(p, (0, 1.0, 0), V, T, 25.0)) > 0

def skull_air(P, sx, V, T, reach=25.0):
    """Air (mm) from the points P straight inwards (x * -sx) to the head mesh: for a tip end tucked behind the ear this
    is the gap to the skull (the auricle lies outside it, so it cannot stand in for the skull). 99 = nothing within reach."""
    A, B, C = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    lo = np.minimum(np.minimum(A, B), C); hi = np.maximum(np.maximum(A, B), C); best = 99.0
    for p in P:
        m = (lo[:, 1] <= p[1]) & (hi[:, 1] >= p[1]) & (lo[:, 2] <= p[2]) & (hi[:, 2] >= p[2])
        a, b, c = A[m], B[m], C[m]; q = p[1:]
        d = (b[:, 1] - a[:, 1]) * (c[:, 2] - a[:, 2]) - (c[:, 1] - a[:, 1]) * (b[:, 2] - a[:, 2])
        u = ((q[0] - a[:, 1]) * (c[:, 2] - a[:, 2]) - (c[:, 1] - a[:, 1]) * (q[1] - a[:, 2])) / (d + 1e-12)
        v = ((b[:, 1] - a[:, 1]) * (q[1] - a[:, 2]) - (q[0] - a[:, 1]) * (b[:, 2] - a[:, 2])) / (d + 1e-12)
        ok = (np.abs(d) > 1e-9) & (u >= 0) & (v >= 0) & (u + v <= 1)
        x = (a[:, 0] * (1 - u - v) + b[:, 0] * u + c[:, 0] * v)[ok]; h = (p[0] - x) * sx
        h = h[(h > 0.0) & (h < reach)]          # inwards only (the auricle just outside the tip is not the skull)
        if len(h): best = min(best, float(h.min()))
    return best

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
from sunglasses_dims import TEMPLE_SIZES, temple_extra
import sunglasses_pose as SP
SIZE = [TEMPLE_SIZES[0]]           # temple size being fitted (mm); the long parts are Temple150_* / TempleTip150_*, Temple155_* ...
suffix = SP.suffix
TIP_AIR = (1.0, 3.0)               # mm of air wanted between the tip end and the skull behind the ear
TUCK_IN = (8.0, 16.0, 24.0, 32.0, 40.0)   # deg: inward roll of the curl tried when the stock curl ends on the auricle (long sizes)
TIP_END = 15.0                     # tip end = the last 15 mm of the sleeve (round its lowest point)
BEND_ZONE, BEND_STEPS = 6.0, SP.BEND_STEPS   # ear-root bend: the wire bends over 6 mm (6 steps) like an optician's hand bend

def bend_point(side, yb): return SP.bend_point(side, SIZE[0], yb)
def tuck_y(yb): return SP.tuck_y(SIZE[0], yb)
def tuck_axis(side, yb): return SP.tuck_pivot(side, SIZE[0], yb)   # yb = tuck_y already (tuck_y is idempotent)

def bend_rec(side, b):
    """(yb, angle, tuck) -> the fit.json temple_bend entry; the pose always goes through this record (sunglasses_pose)."""
    p, L = bend_point(side, b[0]); tp, a = tuck_axis(side, tuck_y(b[0]))
    return {'point_mm': [round(float(c), 2) for c in p], 'along_temple_mm': round(L, 1), 'angle_deg': b[1], 'zone_mm': BEND_ZONE,
            'tuck_deg': b[2] if len(b) > 2 else 0.0, 'straighten_deg': b[3] if len(b) > 3 else 0.0, 'tuck_point_mm': [round(float(c), 3) for c in tp], 'tuck_axis': [round(float(c), 4) for c in a]}

_PIV = {n: d['pivot'] for n, d in PARTS.items()}
def glasses(spread, only=None, pitch=None, bends=None, T0=None, tilt=0.0):
    """Glasses parts posed by sunglasses_pose.pose_part from the rounded fit.json-style record (bends = {side: (yb, deg, tuck)}),
    in set mm (T0 None) or placed on the head (T0 = set origin, head mm; tilt)."""
    out = {}; suf = suffix(SIZE[0]); loc = np.zeros(3) if T0 is None else T0
    for name in ('Frame', 'Lens_L', 'Lens_R', 'NosePad_L', 'NosePad_R', 'Temple_L', 'Temple_R', 'TempleTip_L', 'TempleTip_R'):
        if only and name not in only: continue
        real = name.replace('Temple_', 'Temple' + suf + '_').replace('TempleTip_', 'TempleTip' + suf + '_')   # this size's parts
        v, t = _ARR[real]; side = 'R' if name.endswith('_R') else 'L'
        b = (bends or {}).get(side)
        out[name] = (SP.pose_part(real, v, _PIV, SIZE[0], spread, pitch or {}, bend_rec(side, b) if b else None,
                                  loc, tilt if T0 is not None else 0.0), t)
    return out

def place(G, T0, tilt):
    return {k: (SP.place(v, T0, tilt), t) for k, (v, t) in G.items()}

def sd(P, tree, V, N, k=6):
    """Signed distance (negative = inside the head): distance to the nearest head vertex, side by the majority of the
    6 nearest vertices' normals (single odd normals at the lids/eye holes cannot flip it); further than 6 mm = outside."""
    d, i = tree.query(P, k=k); s = np.einsum('ijk,ijk->ij', P[:, None, :] - V[i], N[i])
    inside = ((s < 0).sum(1) > k // 2) & (d[:, 0] < 6.0)
    depth = np.minimum(0.0, s[:, :3]).mean(1)          # inside: depth below the local surface planes (not the vertex gap)
    return np.where(inside, np.minimum(depth, -1e-4), d[:, 0])

bend_info = bend_rec

def passes(r):
    t = r.get('tips', {})
    return ('error' not in r and r['glasses_verts_in_head'] == 0 and not r['head_verts_in_glasses'] and r['lens_to_lash_tips_mm'] >= 3.0
            and r['lens_clear_mm'] >= 3.0 and all(t[s]['behind_ear'] and t[s]['tip_tucked'] for s in ('R', 'L')))

def fit(name):
    """Shortest temple size that passes (the long size only when the stock one cannot reach behind the ears)."""
    r = None
    for z in TEMPLE_SIZES:
        r = fit_size(name, z)
        if passes(r): break
    return r

_FRONT = {}
def fit_size(name, size):
    SIZE[0] = size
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
        key = (name, tilt, dz)                         # the front does not depend on the temple size: fit it once
        if key not in _FRONT: _FRONT[key] = _front_fit(tilt, dz)
        return _FRONT[key]

    def _front_fit(tilt, dz):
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
        R = rx(-tilt); YMIN = -132.0 - (temple_extra(SIZE[0]) if suffix(SIZE[0]) else 0.0)   # ear-root reach grows with the size
        for side, sx in (('R', 1), ('L', -1)):
            top, hx = ears[side]; ytop = float(((top - T0) @ R)[1])     # helix top in set coords
            opts = [(pz, None) for pz in PITCHES if abs(pz) <= 8]          # small end-piece angle first, no bend
            for pz in (0.0, 2.0, -2.0, 4.0, -4.0, 6.0, 8.0):              # then the ear-root bend: straight to the root, down behind the ear
                for off in (0.0, -6.0, 6.0):
                    yb = float(np.clip(ytop + off, YMIN, -80.0))
                    for ang in (10.0, 20.0, 30.0, 40.0, -10.0):
                        opts.append((pz, (yb, ang)))
            if SIZE[0] >= TEMPLE_SIZES[1]:                 # long sizes, long head: optician's re-bend, curl lifted straighter at
                for pz in (0.0, -2.0, 2.0):                # its start (SP.curl_y), then bent down 2-14 mm further back (behind the ear root)
                    for st in (10.0, 20.0, 30.0, 40.0):
                        for k in (2.0, 6.0, 10.0, 14.0):
                            yb = SP.curl_y(SIZE[0]) - k
                            for ang in (20.0, 35.0, 50.0, 65.0, 80.0):
                                opts.append((pz, (yb, ang, 0.0, st)))
            if SIZE[0] >= 160.0:                           # XL temples, very long head: end-piece angled down a little more and a
                for pz in (-6.0, -9.0):                    # firmer re-bend so the curl clears the helix and drops behind the ear
                    for st in (28.0, 35.0, 42.0):
                        for k in (2.0, 6.0):
                            for ang in (30.0, 40.0, 45.0, 50.0, 55.0):
                                opts.append((pz, (SP.curl_y(SIZE[0]) - k, ang, 0.0, st)))
            yb0 = float(np.clip(ytop, YMIN, -80.0))
            opts = list(dict.fromkeys(opts))                # clipped offsets repeat the same shape: try each once
            opts.sort(key=lambda o: abs(o[0]) / 2 + (abs(o[1][1]) / 10 + (o[1][0] != yb0) * 0.5 + (10 + o[1][3] / 15 if len(o[1]) > 3 else 0) if o[1] else 0))
            first = None; base = {}; wide = SIZE[0] >= TEMPLE_SIZES[1]   # roll-in search only for the long sizes (long, wide heads)
            for pz, bd in opts:                          # first temple shape that puts the tip behind the ear
                chosen = None; bb = {side: bd} if bd else None
                for a in SPREADS[SPREADS >= base.get(pz, -99.0) - 2.0]:   # smallest spread that clears the head side (light contact = real)
                    G = place(glasses({'R': a, 'L': a}, ('Temple_' + side, 'TempleTip_' + side), {side: pz}, bb), T0, tilt)
                    P = np.vstack([G['Temple_' + side][0][::2], G['TempleTip_' + side][0][::2]])   # every 2nd vertex while searching (final check uses all)
                    if sd(P, tree, V, N).min() >= 0.2: chosen = float(a); break
                if chosen is None: continue
                if bd is None: base[pz] = chosen
                # tip tuck: roll the curl about the wire at the ear root until its end has 1-3 mm air to the skull
                yt = bd[0] if bd else yb0; tuck, air = None, None
                def shape(tk):
                    b2 = {side: ((bd[0], bd[1], tk) + tuple(bd[3:]) if bd else (yb0, 0.0, tk))}
                    G = place(glasses({'R': chosen, 'L': chosen}, ('Temple_' + side, 'TempleTip_' + side), {side: pz}, b2), T0, tilt)
                    tv = G['TempleTip_' + side][0]; low = tv[tv[:, 2].argmin()]
                    end = tv[np.linalg.norm(tv - low, axis=1) < TIP_END]
                    P = np.vstack([G['Temple_' + side][0][::2], tv[::2]])
                    if os.environ.get("FITDBG"):
                        dd = sd(P, tree, V, N); i = dd.argmin(); print("DBGP", side, tk, "min at", np.round(P[i], 1), "low", np.round(low, 1), "endsd", round(float(sd(end, tree, V, N).min()), 2))
                    return skull_air(end[::3], sx, V, T), float(sd(P, tree, V, N).min()), b2[side]
                def behind_of(bb_):
                    G = place(glasses({'R': chosen, 'L': chosen}, ('TempleTip_' + side,), {side: pz}, bb_), T0, tilt)
                    tv = G['TempleTip_' + side][0]; low = SP.tip_low(tv)
                    # behind the ear = the auricle lies outside the tip's lowest point (within 4 mm in y and z), by at least 2 mm
                    m = (np.abs(V[:, 1] - low[1]) < 4) & (np.abs(V[:, 2] - low[2]) < 4)
                    # ... and the tip end hangs at least 8 mm below the top of the helix (down the ear root, not over the top)
                    # ... and the auricle really covers the tip end from outside (a ray outwards meets the ear: not lying on its face)
                    if os.environ.get("FITDBG") and m.any(): print("DBGB", side, bb_, np.round(low, 1), "out", round(float((V[m, 0] * sx - low[0] * sx).max()), 1), "below", round(float(top[2] - low[2]), 1), "cov", covered(low, sx, V, T))
                    return tv, bool(m.any() and (V[m, 0] * sx - low[0] * sx).max() >= 2.0 and low[2] < top[2] - 8.0 and covered(low, sx, V, T)
                                    and in_retro_slot(low, V, T))
                tv, behind = behind_of(bb); t0 = 0.0
                if not behind and wide:                      # wide head: the stock curl ends on/in the auricle; the optician
                    for tk in TUCK_IN:                       # rolls the curl in towards the skull until its end drops behind the ear
                        b2 = {side: ((bd[0], bd[1], tk) + tuple(bd[3:]) if bd else (yb0, 0.0, tk))}
                        if shape(tk)[1] < 0.2: continue      # temple or tip in the head with this roll
                        if behind_of(b2)[1]: t0, bb = tk, b2; behind = True; break
                if not behind:                               # tip not behind the ear with this shape: next shape
                    if first is None: first = (chosen, {'touch_mm': round(float(tree.query(tv)[0].min()), 2), 'behind_ear': False,
                                                        'tip_air_mm': -1.0, 'tip_tucked': False}, pz, bd)
                    continue
                a0, _, _ = shape(t0); sg = 1.0 if a0 > TIP_AIR[1] else -1.0 if a0 < TIP_AIR[0] else 0.0
                coarse = [t0] + ([t0 + sg * k * 4.0 for k in range(1, 12)] if sg else []); prev = t0
                for tk in coarse:                             # 4 deg steps, then 1 deg inside the step that crossed the band
                    a_, all_, b_ = shape(tk)
                    if os.environ.get("FITDBG"): print("DBG", side, pz, bd, chosen, tk, round(a_, 2), round(all_, 2))
                    if TIP_AIR[0] <= a_ <= TIP_AIR[1] and all_ >= 0.2: tuck, air, bb = tk, a_, {side: b_}; break
                    if all_ < 0.2 or (a_ - TIP_AIR[0]) * sg < 0:   # overshot the band (or touched): refine between prev and tk
                        for k in range(1, 4):
                            t2 = prev + sg * k; a2, all2, b2_ = shape(t2)
                            if all2 < 0.2: break
                            if TIP_AIR[0] <= a2 <= TIP_AIR[1]: tuck, air, bb = t2, a2, {side: b2_}; break
                        break
                    prev = tk
                if tuck is None: tuck, air = t0, a0
                tv, behind = behind_of(bb)
                tucked = bool(TIP_AIR[0] <= air <= TIP_AIR[1])
                res = (chosen, {'touch_mm': round(float(tree.query(tv)[0].min()), 2), 'behind_ear': behind, 'tip_air_mm': round(air, 2),
                                'tip_tucked': tucked}, pz, (bb or {}).get(side, bd))
                if first is None or (behind and not first[1]['behind_ear']): first = res
                if behind and tucked: first = res; break
            if first is None: first = (float(SPREADS[-1]), {'touch_mm': -1.0, 'behind_ear': False, 'tip_air_mm': -1.0, 'tip_tucked': False}, 0.0, None)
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
        score = (int((s_all < -0.05).sum()) + (fs[0] - fs[0] % 100), -sum(t['behind_ear'] + t['tip_tucked'] for t in tips.values()), fs[1], fs[2])
        cands.append((score, T0, tilt, spread, tips, pitch, bends))
        if len(cands) >= 3 and min(c[0][:2] for c in cands) == (0, -4): break   # a clean fit with both tips behind the ears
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
    rec = {'name': name, 'female': ROSTER.get(name, {}).get('female'), 'temple_size': size,
            'temple_parts': ['Temple%s_%s' % (suffix(size), s) for s in 'RL'] + ['TempleTip%s_%s' % (suffix(size), s) for s in 'RL'],
            'location_cm': [round(float(c), 3) for c in pivot], 'tilt_deg': tilt,
            'temple_spread_deg': spread, 'temple_pitch_deg': pitch, 'temple_bend': {sd_: bend_info(sd_, bends[sd_]) for sd_ in ('R', 'L')}, 'head_verts_in_glasses': inside_parts,
            'glasses_verts_in_head': int((s_all < -0.05).sum()), 'deepest_mm': round(float(min(0.0, s_all.min())), 2),
            'lens_clear_mm': round(lens_clear, 2), 'lens_to_cornea_mm': round(lens_to_eye, 1), 'lens_to_lash_tips_mm': round(lash_clear, 2), 'pads_touch_mm': round(pad_d, 2), 'tips': tips,
            'nose_tip_cm': [round(float(c) / 10, 3) for c in tip], 'sellion_cm': [round(float(c) / 10, 3) for c in sel]}
    # the record IS the placement: pose it again from the written values (sunglasses_pose, as render_fit.py and Unreal do)
    # and make sure it is the shape just checked; the tip verdicts are taken on the record's own tip points
    PR = SP.pose_record(rec, record_parts(size))
    for k, (v, t) in G.items():
        real = k.replace('Temple_', 'Temple' + suffix(size) + '_').replace('TempleTip_', 'TempleTip' + suffix(size) + '_')
        dmax = float(np.abs(PR[real] - v).max()); assert dmax < 0.05, 'record pose differs from the checked pose: %s %.3f mm' % (k, dmax)
    for s_ in 'RL':
        low = SP.tip_low(PR['TempleTip' + suffix(size) + '_' + s_]); tips[s_]['tip_low_mm'] = [round(float(c), 2) for c in low]
        if tips[s_]['behind_ear'] and not in_retro_slot(low, V, T): tips[s_]['behind_ear'] = False
    return rec

def record_parts(size=None):
    """parts.json as {real name: (v set mm, pivot)} for sunglasses_pose.pose_record."""
    return {n: (_ARR[n][0], PARTS[n]['pivot']) for n in PARTS}

RENDER_TIPS = 'F:/ADP-Work/sunglasses/render_tips'
fit_key = SP.fit_key

def verify_render(res):
    """Assert: the tip points render_fit.py really rendered (read back from the Blender scene) = the checked tip points."""
    n = 0
    for r in res:
        f = os.path.join(RENDER_TIPS, r['name'] + '.json')
        if 'error' in r or not os.path.exists(f): continue
        d = json.load(open(f))
        if d['fit_key'] != fit_key(r): print('RENDER_TIPS stale (older fit) for', r['name']); continue
        for s_ in 'RL':
            dist = float(np.linalg.norm(np.array(d['tip_low_mm'][s_]) - np.array(r['tips'][s_]['tip_low_mm'])))
            assert dist < 0.1, 'rendered tip %s %s is %.2f mm from the checked tip' % (r['name'], s_, dist)
        n += 1
    print('RENDER_TIPS_MATCH %d rendered pilots: rendered tip = checked tip (< 0.1 mm)' % n)

if __name__ == '__main__':
    names = sorted(f[:-5] for f in os.listdir(HEADS) if f.endswith('_pilot.json'))
    if '--one' in sys.argv:                                   # one pilot in its own process -> F:/ADP-Work/sunglasses/fit_parts/<name>.json
        n = sys.argv[sys.argv.index('--one') + 1]; os.makedirs('F:/ADP-Work/sunglasses/fit_parts', exist_ok=True)
        if '--size' in sys.argv:                              # one temple size only -> fit_sizes/<name>_<size>.json (pick the shortest pass)
            z = float(sys.argv[sys.argv.index('--size') + 1]); os.makedirs('F:/ADP-Work/sunglasses/fit_sizes', exist_ok=True)
            json.dump(fit_size(n, z), open('F:/ADP-Work/sunglasses/fit_sizes/%s_%g.json' % (n, z), 'w')); sys.exit(0)
        json.dump(fit(n), open('F:/ADP-Work/sunglasses/fit_parts/%s.json' % n, 'w')); sys.exit(0)
    if '--verify' in sys.argv:                                # only compare the rendered tips with fit.json
        verify_render(json.load(open(os.path.join(HERE, 'fit.json')))['pilots']); sys.exit(0)
    only = [a for a in sys.argv[1:] if a.startswith('MH_')]   # optional: refit only these pilots, keep the rest from fit.json
    from multiprocessing import Pool
    if '--merge' in sys.argv:                                 # gather the --one results (missing pilots keep their fit.json entry)
        d = 'F:/ADP-Work/sunglasses/fit_parts'; new = [json.load(open(os.path.join(d, f))) for f in sorted(os.listdir(d)) if f.endswith('.json')]
        only = [r['name'] for r in new]
    else:
        with Pool(min(16, os.cpu_count() or 4)) as pool: new = pool.map(fit, only or names)   # one head per process
    old = {r['name']: r for r in json.load(open(os.path.join(HERE, 'fit.json')))['pilots']} if only else {}
    old.update({r['name']: r for r in new}); res = [old[n] for n in names if n in old]
    ok = [r for r in res if 'error' not in r]
    avg = {'location_rel_sellion_cm': [round(float(np.mean([r['location_cm'][i] - r['sellion_cm'][i] for r in ok])), 3) for i in range(3)],
           'tilt_deg': round(float(np.mean([r['tilt_deg'] for r in ok])), 1),
           'temple_spread_deg': round(float(np.mean([(r['temple_spread_deg']['R'] + r['temple_spread_deg']['L']) / 2 for r in ok])), 1),
           'temple_pitch_deg': round(float(np.mean([(r['temple_pitch_deg']['R'] + r['temple_pitch_deg']['L']) / 2 for r in ok])), 1),
           'temple_size_count': {str(z): sum(1 for r in ok if r.get('temple_size', TEMPLE_SIZES[0]) == z) for z in TEMPLE_SIZES}}
    json.dump({'note': 'location_cm = glasses origin (bridge centre) in head (face mesh) component space, Unreal cm; glasses +y '
                       '(front) along the head facing +y, z up; tilt = pantoscopic tilt (rotation about x, lens bottom back); '
                       'temple_spread_deg: Temple_R turns +a about its hinge z, Temple_L -a (outwards). Sellion = nose-bridge point.',
               'average': avg, 'pilots': res}, open(os.path.join(HERE, 'fit.json'), 'w'), indent=1)
    print('pilot          sex size  tilt spreadR/L  inHead inGlasses lensClr cornea lashes padTouch tipR(air,behind) tipL          bendR/L(mm,deg)       PASS')
    npass = 0
    for r in res:
        if 'error' in r: print(r['name'], r['error']); continue
        t, b = r['tips'], r['temple_bend']
        ok = passes(r); npass += ok
        print('%-14s %s %5.1f %4.1f  %4.1f/%4.1f  %5d %6d %8.2f %6.1f %6.2f %7.2f   %5.2f %-5s  %5.2f %-5s %5.1f,%5.1f/%5.1f,%5.1f  %s' % (
            r['name'], 'F' if r['female'] else 'M', r['temple_size'], r['tilt_deg'], r['temple_spread_deg']['R'], r['temple_spread_deg']['L'],
            r['glasses_verts_in_head'], r['head_verts_in_glasses'], r['lens_clear_mm'], r['lens_to_cornea_mm'], r['lens_to_lash_tips_mm'], r['pads_touch_mm'],
            t['R']['tip_air_mm'], t['R']['behind_ear'], t['L']['tip_air_mm'], t['L']['behind_ear'],
            b['R']['along_temple_mm'], b['R']['angle_deg'], b['L']['along_temple_mm'], b['L']['angle_deg'], 'PASS' if ok else 'FAIL'))
    print('PASSING %d / %d' % (npass, len(res)))
    verify_render(res)
    print('AVERAGE', avg)
