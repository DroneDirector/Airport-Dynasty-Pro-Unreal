# Shared numbers + curves of the pilot aviator sunglasses (to-do 399), used by the blueprint (make_sunglasses_blueprint.py)
# and the Blender model (make_sunglasses.py). Pure Python, millimetres here (the model converts to metres).
# Axes as the other people props (ApronHeadset): +x = the wearer's right, +y = the wearer's front, +z up.
# Origin = the bridge centre: the top of the lower (nose) bridge bar, midway between the lenses.
# Own design from generic reference photos of classic aviators (no brand, no logo); sizes = the common 58-14-140 fit.
import math

LENS_W, LENS_H = 58.0, 50.0      # teardrop lens, mm
DBL = 14.0                       # bridge = distance between the lenses
LENS_CX = DBL / 2 + LENS_W / 2   # lens centre |x| = 36
LENS_Z0 = -13.0                  # z of the lens's local v = 0 (lens top at z = +10, bottom at z = -40)
R_BASE = 88.0                    # front curve of the lens (base 6)
WRAP = 0.08                      # face-form wrap: outer edge set back 0.08 mm per mm
Y0 = 3.5                         # lens centre in front of the bridge centre
LENS_T = 1.8                     # glass thickness
LENS_IN = 0.0                    # lens V-edge apex sits on the rim wire's centre line (in its groove)
LENS_V = 0.9 / math.tan(math.radians(30))  # V-bevel run: faces 30 deg off the lens plane, apex at mid-thickness
RIM_W, RIM_D = 0.70, 1.10        # rim wire half width (in the lens plane) / half depth (along the lens normal)
BROW_R, BRIDGE_R = 0.85, 0.80    # top (brow) bar and lower nose bridge, wire radius
ARM_R = 0.45                     # nose-pad arms
END_R = 0.75                     # end piece (rim -> hinge)
HINGE = (68.6, -10.8, 2.0)       # right hinge axis centre (left = mirrored x); axis = z
KN_R, KN_BORE, PIN_R = 1.30, 0.50, 0.42   # hinge knuckles, bore, screw
KN_FRAME = (-1.0, 1.0)           # frame knuckle z range (relative to the hinge)
KN_CONE = 0.32                   # frame knuckle ends domed: 0.32 mm lower at the rim than on the axis
KN_TOP, KN_BOT = (1.04, 2.8), (-2.8, -1.04) # temple knuckles (0.04 mm running gap to the frame knuckle)
TEMPLE_R = 0.75                  # temple wire
PAD_CUP = (1.3, 1.7, 1.25, 0.6)   # rounded pad cup on the arm end: centre behind the pad centre, half size along pad a / b / n (grips the pad back)
WELD_R = 0.95                    # solder fillets where wires meet the rims
TIP_R, TIP_LEN = 1.70, 45.0      # plastic temple tip (sleeve) radius / length
TEMPLE_LEN = 141.7               # hinge to temple end, along the built temple (sunglasses_dims.py prints it)
PAD = dict(c=(9.6, -10.0, -19.0), n=(-0.88, 0.10, -0.40), a=(-0.30, 0.15, 1.0), size=(7.0, 4.5, 1.2))  # right pad

# teardrop outline control points (u = outwards from the nose, v = up), mm; normalised to 58 x 50 after sampling
# unisex pilot teardrop: level top line (runs with the brow bar), near-vertical outer side, rounded bottom whose lowest
# point under the lens centre, nasal side slanting along the nose (no flared, drooping outer-lower corner)
_CP = [(-28.6, 13), (-26.8, 19.6), (-19, 22.6), (-6, 23), (8, 23), (20, 22.6), (26.4, 20.2), (28.6, 13.5), (29, 4), (27.8, -6),
       (24, -15), (17, -22.4), (8, -26.6), (0, -27), (-8, -25), (-15, -19.8), (-20.6, -12.4), (-25, -3.6), (-28.2, 5)]
# inner lower edge = a straight diagonal down and away from the nose (classic aviator drop), top stays level
V_TOP = 23.0                     # normalised: u in [-29, 29], v in [-27, 23]

def catmull(pts, per, closed):
    out = []; n = len(pts); segs = n if closed else n - 1
    for i in range(segs):
        p0 = pts[(i - 1) % n] if closed or i > 0 else pts[0]
        p1, p2 = pts[i], pts[(i + 1) % n]
        p3 = pts[(i + 2) % n] if closed or i + 2 < n else pts[-1]
        for k in range(per):
            t = k / per; t2, t3 = t * t, t * t * t
            out.append(tuple(0.5 * (2 * p1[j] + (-p0[j] + p2[j]) * t + (2 * p0[j] - 5 * p1[j] + 4 * p2[j] - p3[j]) * t2
                                    + (-p0[j] + 3 * p1[j] - 3 * p2[j] + p3[j]) * t3) for j in range(len(p1))))
    if not closed: out.append(tuple(pts[-1]))
    return out

def outline(per=8):
    """Closed teardrop (u, v), counter-clockwise, exactly LENS_W x LENS_H."""
    p = catmull(_CP, per, True)
    u0, u1 = min(q[0] for q in p), max(q[0] for q in p); v0, v1 = min(q[1] for q in p), max(q[1] for q in p)
    p = [(-LENS_W / 2 + (q[0] - u0) / (u1 - u0) * LENS_W, V_TOP - LENS_H + (q[1] - v0) / (v1 - v0) * LENS_H) for q in p]
    a = sum(p[i][0] * p[(i + 1) % len(p)][1] - p[(i + 1) % len(p)][0] * p[i][1] for i in range(len(p)))
    return p if a > 0 else p[::-1]

def offset(poly, d):
    """Closed CCW polygon moved d outwards along its normals."""
    n = len(poly); out = []
    for i in range(n):
        a, b = poly[i - 1], poly[(i + 1) % n]; tx, ty = b[0] - a[0], b[1] - a[1]; l = math.hypot(tx, ty) or 1
        out.append((poly[i][0] + d * ty / l, poly[i][1] - d * tx / l))
    return out

def lens_xyz(s, u, v, back=0.0):
    """Point on the lens: front surface moved 'back' mm inwards along its normal; s = +1 right lens, -1 left lens."""
    y = Y0 - (u * u + (v + 2) ** 2) / (2 * R_BASE) - WRAP * (u + LENS_W / 2)
    n = lens_normal(s, u, v)
    return (s * (LENS_CX + u) - n[0] * back, y - n[1] * back, LENS_Z0 + v - n[2] * back)

def lens_normal(s, u, v):
    n = (s * (u / R_BASE + WRAP), 1.0, (v + 2) / R_BASE); l = math.sqrt(sum(c * c for c in n))
    return tuple(c / l for c in n)

def nearest(poly, u, v):
    return min(range(len(poly)), key=lambda i: (poly[i][0] - u) ** 2 + (poly[i][1] - v) ** 2)

def rim_point(s, u, v):
    """Point on the rim wire's centre line nearest (u, v)."""
    rim = offset(outline(), LENS_IN); i = nearest(rim, u, v)
    return lens_xyz(s, rim[i][0], rim[i][1], LENS_T / 2)

def brow_path():
    a, b = rim_point(-1, -15, 23), rim_point(1, -15, 23); yc = max(a[1], b[1]) + 1.0
    a = (a[0], a[1], a[2] + 0.45); b = (b[0], b[1], b[2] + 0.45)
    return catmull([a, (-9.0, yc - 0.3, 11.0), (0.0, yc, 11.3), (9.0, yc - 0.3, 11.0), b], 8, False)

def bridge_path():
    a, b = rim_point(-1, -29, 6), rim_point(1, -29, 6)
    ym = (a[1] + 0.0) / 2
    return catmull([a, (-4.6, ym, -2.7), (0.0, 0.0, 0.0), (4.6, ym, -2.7), b], 8, False)

def end_path(s):
    r = rim_point(s, 27.5, 15.5); hx, hy, hz = HINGE
    pts = [r, (r[0] + s * 2.2, r[1] - 0.6, r[2] + 0.2 * (hz - r[2])), (s * (hx - 0.15), hy + 2.8, hz), (s * hx, hy + 0.6, hz)]
    return catmull(pts, 6, False)

TEMPLE_SIZES = (141.7, 150.0, 155.0, 160.0, 165.0, 170.0)    # sold temple sizes (hinge to end; 155 large aviators, 160-170 XL / long-head frames): same design, the long ones only longer before the ear root
def _temple_cp(extra):
    cp = [(0.0, -2.6, 0.0), (0.0, -4.0, -0.3), (1.0, -30, -3.6), (2.0, -80, -12.0), (2.4, -103, -16.6), (2.4, -113, -20.0),
          (2.0, -120.5, -25.5), (1.5, -125.5, -32.5), (1.0, -128.5, -38.5)]   # slopes down ~9 deg to the ear root, then curls down behind the ear
    if extra:                    # longer size: the straight run to the ear root grows along its own line; ear curl unchanged
        d = [cp[3][i] - cp[2][i] for i in range(3)]; l = math.sqrt(sum(c * c for c in d)); d = [c / l * extra for c in d]
        cp = cp[:3] + [tuple(q[i] + d[i] for i in range(3)) for q in cp[3:]]
    return cp

def temple_extra(size):
    """Extra straight run (mm) that makes the built temple 'size' mm long (hinge to end)."""
    e = 0.0
    for _ in range(6): e += size - temple_path(1, size=None, _extra=e)[1][-1] - 2.6
    return e

def temple_path(s, step=1.0, size=TEMPLE_SIZES[0], _extra=None):
    """Hinge-relative temple wire centre line (right: s = +1), resampled every 'step' mm; plus its length.
    size = temple size in mm (TEMPLE_SIZES); the stock 141.7 mm one is the original curve exactly."""
    extra = _extra if _extra is not None else (0.0 if abs(size - TEMPLE_SIZES[0]) < 1e-6 else temple_extra(size))
    cp = _temple_cp(extra)
    p = catmull(cp, 20, False)
    out = [p[0]]; acc = 0.0; L = [0.0]
    for q in p[1:]:
        d = math.dist(q, out[-1])
        if d >= step: out.append(q); acc += d; L.append(acc)
    if math.dist(p[-1], out[-1]) > 1e-6: acc += math.dist(p[-1], out[-1]); out.append(p[-1]); L.append(acc)
    return [(s * x, y, z) for x, y, z in out], L

def pad(s):
    c, n, a = PAD['c'], PAD['n'], PAD['a']
    return dict(c=(s * c[0], c[1], c[2]), n=(s * n[0], n[1], n[2]), a=(s * a[0], a[1], a[2]), size=PAD['size'])

def pad_arm_path(s):
    r = rim_point(s, -28.5, -4); P = pad(s); c, n = P['c'], P['n']
    l = math.sqrt(sum(q * q for q in n)); n = tuple(q / l for q in n)
    m = tuple(c[i] - n[i] * PAD_CUP[0] for i in range(3)); m2 = tuple(m[i] - n[i] * 2.4 for i in range(3))   # arm ends inside the pad's cup
    return catmull([r, (r[0] + s * 2.2, r[1] - 3.0, r[2] - 1.0), m2, m], 8, False)

if __name__ == '__main__':
    o = outline(); print('outline pts', len(o), 'u', min(q[0] for q in o), max(q[0] for q in o), 'v', min(q[1] for q in o), max(q[1] for q in o))
    for sz in TEMPLE_SIZES:
        t, L = temple_path(1, size=sz); print('temple size %.1f: length hinge->end %.2f mm, extra run %.2f mm' % (sz, L[-1] + 2.6, temple_extra(sz) if sz != TEMPLE_SIZES[0] else 0.0))
    print('frame width %.1f mm' % (2 * (HINGE[0] + KN_R)))
    print('brow', brow_path()[0], 'bridge', bridge_path()[0], 'end', end_path(1)[0], end_path(-1)[0])
