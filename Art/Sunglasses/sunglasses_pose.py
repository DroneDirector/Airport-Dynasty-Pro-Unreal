# THE one placement of the pilot sunglasses on a head (to-do 399). fit_check.py (the check), render_fit.py (the picture)
# and later the Unreal attach code all pose the parts with these functions only, so the check and the picture cannot differ.
# Numpy only (runs in Blender 3.3 and plain Python). Units: set millimetres in, head millimetres out.
# Set: +x wearer right (side R, s = +1), +y front, +z up, origin = bridge centre, temples closed (as built).
# Order per temple part (Temple*_<side>, TempleTip*_<side>):
#   1. ear-root bend: everything behind y = yb turns 'angle' deg down about x, over 'zone' mm in 6 steps, each step about
#      the temple wire centre line point where it crosses that y (no kink);
#   2. tip tuck: everything behind the tuck pivot (mask taken on the UNBENT part) rolls about the wire's own direction at
#      the pivot, R by -tuck, L by +tuck (+ = the hanging tip end towards the head);
#   3. end-piece pitch about x, then spread about z (R +spread, L -spread), both about the temple's hinge pivot
#      (= Blender XYZ euler pitch, 0, +-spread on the temple object);
# then the whole set: tilt (rotation -tilt about x) and the move to location (head mm).
import math
import numpy as np
from sunglasses_dims import temple_path, temple_extra, HINGE, TEMPLE_SIZES

BEND_STEPS = 6

def rx(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[1, 0, 0], [0, c, -s], [0, s, c]])

def rz(a):
    c, s = math.cos(math.radians(a)), math.sin(math.radians(a))
    return np.array([[c, -s, 0], [s, c, 0], [0, 0, 1]])

def rot_axis(a, deg):
    a = np.asarray(a, float); a = a / np.linalg.norm(a); c, s = math.cos(math.radians(deg)), math.sin(math.radians(deg))
    K = np.array([[0, -a[2], a[1]], [a[2], 0, -a[0]], [-a[1], a[0], 0]]); return np.eye(3) + s * K + (1 - c) * K @ K

def suffix(size): return '' if abs(size - TEMPLE_SIZES[0]) < 1e-6 else '%d' % round(size)

_CLS = {}
def centre_line(side, size):
    """Temple wire centre line (set mm, closed temple) and length from the hinge for each point."""
    k = (side, round(size, 3))
    if k not in _CLS:
        s = 1 if side == 'R' else -1; p, L = temple_path(s, size=size)
        _CLS[k] = (np.array(p) + np.array([s * HINGE[0], HINGE[1], HINGE[2]]), np.array(L) + 2.6)
    return _CLS[k]

def bend_point(side, size, yb):
    """Centre-line point (set mm) and length along the temple from the hinge where the wire crosses y = yb."""
    C, L = centre_line(side, size); i = int(np.clip(np.searchsorted(-C[:, 1], -yb), 1, len(C) - 1))
    f = (C[i - 1, 1] - yb) / (C[i - 1, 1] - C[i, 1] + 1e-12)
    return C[i - 1] + f * (C[i] - C[i - 1]), float(L[i - 1] + f * (L[i] - L[i - 1]))

def tuck_y(size, yb):
    """Tuck pivot y: the ear-root bend point, never further back than where the stock curl starts down behind the ear."""
    return max(yb, -113.0 - (temple_extra(size) if suffix(size) else 0.0))

def curl_y(size):
    """y where the stock ear curl starts down (set mm, closed temple): the optician's re-bend lifts the curl here."""
    return -113.0 - (temple_extra(size) if suffix(size) else 0.0)

def tuck_pivot(side, size, yb):
    """Pivot point and unit axis of the tip tuck (wire centre line and its direction at y = tuck_y)."""
    yt = tuck_y(size, yb); C, L = centre_line(side, size)
    i = int(np.clip(np.searchsorted(-C[:, 1], -yt), 1, len(C) - 1)); t = C[i] - C[i - 1]
    return bend_point(side, size, yt)[0], t / np.linalg.norm(t)

def _cross(C, y):
    """Point where the (monotonic in y) centre line C crosses y."""
    i = int(np.clip(np.searchsorted(-C[:, 1], -y), 1, len(C) - 1)); f = (C[i - 1, 1] - y) / (C[i - 1, 1] - C[i, 1] + 1e-12)
    return C[i - 1] + f * (C[i] - C[i - 1]), C[i] - C[i - 1]

def _step_bend(v, C, y0, angle, zone):
    """Everything behind y0 turns 'angle' deg about x (+ = down) over 'zone' mm in BEND_STEPS steps; step i pivots about
    the centre line point that crossed y0 - i * zone / steps before this bend (moved by the earlier steps). v and the
    centre line C move together."""
    ys = [y0 - i * zone / BEND_STEPS for i in range(BEND_STEPS)]; cs = np.array([_cross(C, y)[0] for y in ys])
    n, k = len(v), len(C); P = np.vstack([v, C, cs]); oy = P[:, 1].copy(); R = rx(angle / BEND_STEPS)
    for i, y in enumerate(ys):
        c = P[n + k + i].copy(); m = oy < y - 1e-9; P[m] = (P[m] - c) @ R.T + c
    return P[:n], P[n:n + k]

def bend_temple(v, side, size, yb, angle, zone=6.0, tuck=0.0, straighten=0.0):
    """Steps 1 + 2 on one temple part's vertices v (N,3 set mm). Optional optician's re-bend for long heads: 'straighten'
    deg lifts the stock curl at its start (y = curl_y(size)) back towards straight, so the ear-root bend at yb
    (behind it) can drop the tip further back. Then the tip tuck about the wire at tuck_y."""
    v = np.asarray(v, float); C = centre_line(side, size)[0]
    oy = v[:, 1].copy()
    if straighten:
        v, C = _step_bend(v, C, curl_y(size), -abs(straighten), zone)   # at the start of the stock curl (not the hinge)
    if angle:
        v, C = _step_bend(v, C, yb, angle, zone)
    if tuck:
        yt = tuck_y(size, yb); c, t = _cross(C, yt); m0 = oy < yt - 1e-9      # pivot on the (moved) wire, mask on the unbent part
        Rt = rot_axis(t, -tuck if side == 'R' else tuck); v = v.copy(); v[m0] = (v[m0] - c) @ Rt.T + c
    return v

def pose_temple(v, side, pivot, spread, pitch):
    """Step 3: end-piece pitch then spread about the hinge pivot (set mm)."""
    a = spread * (1 if side == 'R' else -1); piv = np.asarray(pivot, float)
    return (np.asarray(v, float) - piv) @ rx(pitch).T @ rz(a).T + piv

def place(v, location_mm, tilt):
    """Set mm -> head mm: tilt (rotation -tilt about x), then the move to the set origin's head position."""
    return np.asarray(v, float) @ rx(-tilt).T + np.asarray(location_mm, float)

def base_name(real):
    """Temple150_R -> Temple_R; other names unchanged."""
    for z in TEMPLE_SIZES[1:]:
        real = real.replace('Temple%d_' % round(z), 'Temple_').replace('TempleTip%d_' % round(z), 'TempleTip_')
    return real

def pose_part(real, v, pivots, size, spread, pitch, bend, location_mm, tilt):
    """One part (real name, e.g. TempleTip150_L) from set mm to head mm. bend = dict like fit.json temple_bend[side]
    (point_mm, angle_deg, zone_mm, tuck_deg, straighten_deg; tuck_point_mm / tuck_axis are information only) or None; pivots = {real temple name: pivot mm}."""
    name = base_name(real); v = np.asarray(v, float)
    if name.startswith('Temple'):
        side = name[-1]
        if bend: v = bend_temple(v, side, size, bend['point_mm'][1], bend.get('angle_deg', 0.0), bend.get('zone_mm', 6.0),
                                 bend.get('tuck_deg', 0.0), bend.get('straighten_deg', 0.0))
        v = pose_temple(v, side, pivots['Temple' + suffix(size) + '_' + side], spread.get(side, 0.0), pitch.get(side, 0.0))
    return place(v, location_mm, tilt)

def pose_record(rec, parts):
    """All parts of this pilot's temple size, posed from a fit.json pilot record. parts = {real name: (v set mm, pivot)}.
    Returns {real name: v head mm}."""
    size = rec.get('temple_size', TEMPLE_SIZES[0]); suf = suffix(size)
    pivots = {n: p for n, (v, p) in parts.items()}; out = {}
    for real, (v, p) in parts.items():
        if real.startswith('Temple') and not (real.startswith('Temple' + suf + '_') or real.startswith('TempleTip' + suf + '_')): continue
        side = base_name(real)[-1]
        out[real] = pose_part(real, v, pivots, size, rec['temple_spread_deg'], rec.get('temple_pitch_deg', {}),
                              rec.get('temple_bend', {}).get(side), np.array(rec['location_cm']) * 10.0, rec['tilt_deg'])
    return out

def tip_low(v):
    """The checked / rendered tip point: the lowest vertex of a posed TempleTip (head mm)."""
    v = np.asarray(v, float); return v[v[:, 2].argmin()]

def fit_key(rec):
    """Identity of one fit.json placement (to tie a render to the exact fit it shows)."""
    import json
    return json.dumps([rec['temple_size'], rec['location_cm'], rec['tilt_deg'], rec['temple_spread_deg'], rec['temple_pitch_deg'],
                       rec['temple_bend']], sort_keys=True)
