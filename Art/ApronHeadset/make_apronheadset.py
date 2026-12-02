# The apron crew's radio headset (owner 12-02): hearing-protection ear defenders with a radio and a boom mic, worn by every
# apron crew member (pushback, belt loader, baggage, fuel, catering, marshaller). Own design from reference photos, no brand.
# Numbers: headset_dims.py (shared with the blueprint). Shells in hi-vis yellow (sRGB #DFFF00); black plastic band, yokes,
# pivots, knob, push-to-talk; black PU-leather cushions and band pad; black foam windscreen; rubber coiled cable, metal jack.
# Every part sits in a real mount: yoke pins in bosses on the cups, yoke stalks in the band's sleeves, the boom hub in a
# collar on the left cup, the knob and the button in their bezels, the cable in its strain relief.
# Parts (each one mesh, own origin = its pivot): Headband, YokeL, YokeR, CupL, CupR, Boom, VolumeKnob, PTT, Cable.
# Origin of the set: midpoint between the ear-cup centres, +z up, +y = the wearer's front, +x = the wearer's right.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/ApronHeadset/make_apronheadset.py
import bpy, bmesh, math, os, sys, json, subprocess
from mathutils import Vector, Matrix
HERE = os.path.dirname(os.path.abspath(__file__)); ROOT = os.path.dirname(os.path.dirname(HERE))
sys.path[:0] = [HERE, os.path.join(ROOT, 'Tools')]
from headset_dims import *
import vehicle_kit as K
K.reset()
T = lambda f, t: os.path.join(ROOT, 'Art', f, 'Textures')

# ---------------------------------------------------------------- materials (CC0 ambientCG photo sets already in the project)
def mat(name, folder, tex, tile, tint, rough_mul=1.0, normal=0.6, metal=0.0):
    m = K.pmat(name, (1, 1, 1)); return K.photo(m, T(folder, tex), tex, tile=tile, tint=tint, metal=metal, rough_mul=rough_mul, normal=normal)
M_YEL = mat('HS_HiVisShell', 'BaggageTractor', 'Plastic013A', .12, (.88, 1.0, .0), .85, .35)      # #DFFF00 over a white plastic
M_BLK = mat('HS_BlackPlastic', 'PassengerStairs', 'Plastic012A', .12, (.42, .42, .44), .95, .4)
M_GLS = mat('HS_GlossBlack', 'PushbackTug', 'Plastic006', .10, None, 1.0, .3)
M_LEA = mat('HS_Cushion', 'BaggageTractor', 'Leather026', .06, (.55, .55, .55), 1.0, .9)
M_FOAM = mat('HS_Foam', 'BaggageCart', 'Fabric074', .025, (.10, .06, .03), 1.0, 1.2)
M_RUB = mat('HS_Rubber', 'PushbackTug', 'Rubber004', .05, (.45, .45, .45), .9, .5)
M_MET = mat('HS_JackMetal', 'PushbackTug', 'Metal027', .05, (1.6, 1.6, 1.6), .35, .2, 1.0)

# ---------------------------------------------------------------- mesh helpers (every piece a closed body)
PIECES = []
def obj(name, bm, m, smooth=35):
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=1e-7)
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    me = bpy.data.meshes.new(name); bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); bpy.context.collection.objects.link(o)
    me.materials.append(m)
    for p in me.polygons: p.use_smooth = True
    me.use_auto_smooth = True; me.auto_smooth_angle = math.radians(smooth); PIECES.append(o); return o

def rings_mesh(name, rings, m, cap0=True, cap1=True, smooth=35, c0=None, c1=None):
    """Quads between rings of equal size (each ring closed); fan caps at both ends (centre c0/c1 or the ring's middle)."""
    bm = bmesh.new(); R = [[bm.verts.new(v) for v in r] for r in rings]; n = len(rings[0])
    for A, B in zip(R, R[1:]):
        for i in range(n): bm.faces.new((A[i], A[(i + 1) % n], B[(i + 1) % n], B[i]))
    for cap, ring, cc in ((cap0, R[0], c0), (cap1, R[-1], c1)):
        if cap:
            c = bm.verts.new(Vector(cc) if cc is not None else sum((v.co for v in ring), Vector()) / n)
            for i in range(n): bm.faces.new((ring[i], ring[(i + 1) % n], c))
    return obj(name, bm, m, smooth)

def sweep(name, path, prof, m, ref=None, scale=None, closed=False, smooth=45, caps=True):
    """A profile [(a, b)] swept along a path: a along the reference direction, b along tangent x reference."""
    path = [Vector(p) for p in path]; n = len(path); rings = []
    prev = None
    for i, P in enumerate(path):
        if closed: t = (path[(i + 1) % n] - path[i - 1]).normalized()
        else: t = (path[min(i + 1, n - 1)] - path[max(i - 1, 0)]).normalized()
        if ref is not None: r = Vector(ref)
        else: r = prev if prev is not None else (Vector((0, 0, 1)) if abs(t.z) < .9 else Vector((1, 0, 0)))
        b1 = (r - t * r.dot(t)).normalized(); b2 = t.cross(b1); prev = b1      # parallel transport when ref is None
        k = scale(i / (n - 1)) if scale else 1.0
        rings.append([P + b1 * (a * k) + b2 * (b * k) for a, b in prof])
    if closed:
        bm = bmesh.new(); R = [[bm.verts.new(v) for v in r] for r in rings]; q = len(prof)
        for j in range(n):
            A, B = R[j], R[(j + 1) % n]
            for i in range(q): bm.faces.new((A[i], A[(i + 1) % q], B[(i + 1) % q], B[i]))
        return obj(name, bm, m, smooth)
    return rings_mesh(name, rings, m, caps, caps, smooth)

def rrect(w, h, r, n=6):
    """A rounded rectangle outline (w along a, h along b)."""
    pts = []
    for cx, cy, a0 in ((w / 2 - r, h / 2 - r, 0), (-w / 2 + r, h / 2 - r, 90), (-w / 2 + r, -h / 2 + r, 180), (w / 2 - r, -h / 2 + r, 270)):
        for k in range(n + 1):
            a = math.radians(a0 + 90 * k / n); pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    return pts

def circ(r, n=16): return [(r * math.cos(2 * math.pi * i / n), r * math.sin(2 * math.pi * i / n)) for i in range(n)]

def lathe(name, prof, M, m, segs=48, sx=1.0, sy=1.0, ridges=0, ridge_amp=0.0, smooth=40):
    """Turned about local z: prof = [(r, z)] from the bottom centre round to the top centre (open ends get fans)."""
    c0 = M @ Vector((0, 0, prof[0][1])) if prof[0][0] == 0 else None; c1 = M @ Vector((0, 0, prof[-1][1])) if prof[-1][0] == 0 else None
    prof = prof[(1 if c0 is not None else 0):(len(prof) - 1 if c1 is not None else len(prof))]
    rings = []
    for r, z in prof:
        ring = []
        for k in range(segs):
            a = 2 * math.pi * k / segs; rr = max(r, 1e-6) * (1 + (ridge_amp * (0.5 + 0.5 * math.cos(ridges * a)) if ridges and r > 0 else 0))
            ring.append(M @ Vector((rr * math.cos(a) * sx, rr * math.sin(a) * sy, z)))
        rings.append(ring)
    return rings_mesh(name, rings, m, True, True, smooth, c0, c1)

def frame(origin, axis, up=Vector((0, 0, 1))):
    z = Vector(axis).normalized(); x = (up - z * up.dot(z)); x = x.normalized() if x.length > 1e-6 else Vector((1, 0, 0)); y = z.cross(x)
    M = Matrix.Identity(4)
    for i in range(3): M[i][0], M[i][1], M[i][2], M[i][3] = x[i], y[i], z[i], origin[i]
    return M

def catmull(pts, per=10):
    P = [Vector(p) for p in pts]; P = [P[0] * 2 - P[1]] + P + [P[-1] * 2 - P[-2]]; out = []
    for i in range(1, len(P) - 2):
        p0, p1, p2, p3 = P[i - 1], P[i], P[i + 1], P[i + 2]
        for k in range(per):
            t = k / per
            out.append(0.5 * ((2 * p1) + (-p0 + p2) * t + (2 * p0 - 5 * p1 + 4 * p2 - p3) * t * t + (-p0 + 3 * p1 - 3 * p2 + p3) * t ** 3))
    out.append(P[-2]); return out

def surf(sx, y, z):
    """A point on a cup's shell (side sx = +1 right, -1 left) over (y, z) and the shell's outward normal there."""
    u = shell_u(y, z); e = 1e-5
    du_y = (shell_u(y + e, z) - shell_u(y - e, z)) / (2 * e); du_z = (shell_u(y, z + e) - shell_u(y, z - e)) / (2 * e)
    return Vector((sx * (X_SHELL + u), y, z)), Vector((sx, -du_y, -du_z)).normalized()

def join(name, origin):
    """The pieces made since the last part become one named part; its origin (= its pivot) at 'origin'."""
    ps = [p for p in PIECES]; PIECES.clear()
    bpy.ops.object.select_all(action='DESELECT')
    for p in ps: p.select_set(True)
    bpy.context.view_layer.objects.active = ps[0]; bpy.ops.object.join(); o = bpy.context.view_layer.objects.active
    o.name = name; o.data.name = name
    o.data.transform(Matrix.Translation(-Vector(origin))); o.location = origin; K.ALL.append(o); return o

# ---------------------------------------------------------------- the cups
NA = 144                                                  # points round the cup outline
TH = [2 * math.pi * i / NA for i in range(NA)]
def cup(sx, tag):
    # shell: chamfered base edge, a short straight lip, then the superellipse dome (rounded shoulder, flat-ish face)
    prof = [(0.0, .986), (.0012, 1.0), (LIP, 1.0)]
    for j in range(1, 37):
        ph = (math.pi / 2) * j / 36; c, s = math.cos(ph), math.sin(ph)
        prof.append((LIP + (CUP_D - LIP) * s ** (2 / DOME_N), c ** (2 / DOME_N)))
    prof = prof[:-1]                                      # the last ring would be a point: the end fan closes it
    rings = [[Vector((sx * (X_SHELL + u), *oval(t, CUP_AY * k, CUP_AZ * k))) for t in TH] for u, k in prof]
    rings_mesh('Shell' + tag, rings, M_YEL, True, True, 50, None, (sx * (X_SHELL + CUP_D), 0, 0))
    # black base plate (carries the cushion; a thin black line shows between shell and cushion)
    bp = [(-.0020, .955), (-.0016, .972), (-.0006, .976), (.0025, .976)]
    rings_mesh('Base' + tag, [[Vector((sx * (X_SHELL + u), *oval(t, CUP_AY * k, CUP_AZ * k))) for t in TH] for u, k in bp], M_BLK, True, True, 50)
    # speaker cloth behind the cushion opening (2 mm in front of the base plate, held by the cushion's inner wall)
    cl = [(-.0045, .64), (-.0040, .66)]
    rings_mesh('Cloth' + tag, [[Vector((sx * (X_SHELL + u), *oval(t, CUP_AY * k, CUP_AZ * k))) for t in TH] for u, k in cl], M_FOAM, True, True, 60)
    # cushion: a pillow ring swept round the oval (soft round face to the head, flatter back in the base plate)
    mid = [Vector((sx * (X_CUSH + CUSH_T / 2), *oval(t, CUP_AY * .76, CUP_AZ * .79))) for t in TH]
    cp = []
    for i in range(28):
        a = 2 * math.pi * i / 28; c, s = math.cos(a), math.sin(a)
        da = 0.0109 * sgnpow(c, 2 / 3.2); db = 0.0080 * sgnpow(s, 2 / 2.4)
        if da < 0: db *= 1 - 0.10 * (-c)                  # the head side rounds off more (a pillow, not a block)
        cp.append((sx * da, db))
    sweep('Cushion' + tag, mid, cp, M_LEA, ref=(1, 0, 0), closed=True, smooth=60)
    # yoke pivot bosses, front and back, set into the shell's side wall (black)
    for sy in (-1, 1):
        lathe('Boss%s%d' % (tag, sy), [(0, 0), (.0055, 0), (.0060, .0004), (.0060, .0096), (.0056, .0100), (0, .0100)],
              frame(Vector((sx * X_YOKE, sy * (CUP_AY - .0040), 0)), Vector((0, sy, 0)), Vector((1, 0, 0))), M_BLK, 32)

def collar(name, sx, yz, r, h_out, depth, m, segs=40):
    """A round collar set into the dome along its normal; returns its top centre and the normal."""
    P, N = surf(sx, *yz)
    lathe(name, [(0, -depth), (r, -depth), (r, h_out - .0008), (r - .0008, h_out), (0, h_out)], frame(P, N), m, segs)
    return P + N * h_out, N

cup(-1, 'L'); hubTop, hubN = collar('KnobCollarL', -1, KNOB_YZ, .0085, .0030, .006, M_GLS)
HP, HN = surf(-1, *HUB_YZ)
lathe('HubCollarL', [(0, -.014), (.0118, -.014), (.0118, .0012), (.0110, .0020), (0, .0020)], frame(HP, Vector((-1, 0, 0))), M_GLS, 48)   # 1 mm proud at its middle
HUBX = HP.x - .0050                                                        # the hub (8 mm thick) sits 1 mm into the collar's face
relief_top, _ = surf(-1, CABLE_YZ[0], -.030)
join('CupL', (-X_CUSH, 0, 0))
cup(1, 'R'); pttTop, pttN = collar('PTTBezelR', 1, PTT_YZ, .0125, .0025, .005, M_GLS, 56)
lathe('PTTWellR', [(0, .0016), (.0095, .0016), (.0095, .0030), (0, .0030)], frame(surf(1, *PTT_YZ)[0], pttN), M_BLK, 48)   # (cover of the bezel's inner floor)
join('CupR', (X_CUSH, 0, 0))

# ---------------------------------------------------------------- yokes: a forked arch round the cup, pins in the bosses, a stalk up into the band
def yoke(sx, tag):
    R = CUP_AY + .0075
    arch = [(R * math.cos(a), .014 + (FORK_TOP - .014) * math.sin(a)) for a in [math.pi * k / 48 for k in range(49)]]
    path = [Vector((sx * X_YOKE, R, -.0005))] + [Vector((sx * X_YOKE, y, z)) for y, z in arch] + [Vector((sx * X_YOKE, -R, -.0005))]
    sweep('Fork' + tag, path, rrect(.0085, .0050, .0018), M_BLK, ref=(1, 0, 0))
    for sy in (-1, 1):                                                       # the pin pads (round) and screw caps
        lathe('Pad%s%d' % (tag, sy), [(0, 0), (.0068, 0), (.0072, .0006), (.0072, .0054), (.0068, .0060), (0, .0060)],
              frame(Vector((sx * X_YOKE, sy * (R - .0030), 0)), Vector((0, sy, 0)), Vector((1, 0, 0))), M_BLK, 36)
        lathe('Cap%s%d' % (tag, sy), [(0, 0), (.0032, 0), (.0032, .0006), (.0026, .0013), (0, .0015)],
              frame(Vector((sx * X_YOKE, sy * (R + .0026), 0)), Vector((0, sy, 0)), Vector((1, 0, 0))), M_GLS, 24)
    K_hub = K.box('YHub' + tag, (sx * X_YOKE, 0, FORK_TOP + .002), (.0100, .016, .011), M_BLK, .0025, 3); PIECES.append(K.ALL.pop())
    # the height stalk: a flat bar with adjustment notches, rising into the band's sleeve
    for k in range(9):
        z0 = FORK_TOP + .006 + k * .0045
        K.box('Stalk%s%d' % (tag, k), (sx * X_YOKE, 0, z0 + .0019 if k < 8 else z0 + .004), (.0020, .0100 if k % 2 == 0 else .0092, .0045 if k < 8 else .012), M_BLK, .0006, 1)
        PIECES.append(K.ALL.pop())
    join('Yoke' + tag, (sx * X_YOKE, 0, 0))
yoke(-1, 'L'); yoke(1, 'R')

# ---------------------------------------------------------------- headband: spring band, end sleeves, padded top
band = [band_pt(-math.pi / 2 + math.pi * k / 120) for k in range(121)]
path = [Vector((-X_YOKE, 0, SLEEVE_Z[0] + .012))] + [Vector((x, 0, z)) for x, z in band] + [Vector((X_YOKE, 0, SLEEVE_Z[0] + .012))]
sweep('Band', path, [(a, b) for a, b in rrect(BAND_W, BAND_T, .0019)], M_BLK, ref=(0, 1, 0))
for sx in (-1, 1):                                           # sleeves: the band's ends ride in them; the yoke stalk slides inside
    K.box('Sleeve%d' % sx, (sx * X_YOKE, 0, sum(SLEEVE_Z) / 2), (.0115, BAND_W + .004, SLEEVE_Z[1] - SLEEVE_Z[0]), M_BLK, .0035, 4); PIECES.append(K.ALL.pop())
    K.box('SleeveLip%d' % sx, (sx * X_YOKE, 0, SLEEVE_Z[0] + .0005), (.0128, BAND_W + .0052, .003), M_GLS, .0012, 2); PIECES.append(K.ALL.pop())
pad = [band_pt(-0.80 + 1.60 * k / 90) for k in range(91)]
# pad: centre line 7.5 mm inside the band's centre line (its back 0.5 mm into the band), 34 x 14 mm, ends rounded off
padp = []
for i in range(24):
    a = 2 * math.pi * i / 24; padp.append((0.017 * sgnpow(math.cos(a), 2 / 3.0), 0.0070 * sgnpow(math.sin(a), 2 / 2.2)))
PADK = lambda t: max(.18, min(1.0, math.sin(math.pi * t) ** .35 * 1.08))   # the pad's ends round off; its back stays 0.45 mm in the band
pp = []
for k, (x, z) in enumerate(pad):
    a, b = pad[max(k - 1, 0)], pad[min(k + 1, len(pad) - 1)]; tx, tz = b[0] - a[0], b[1] - a[1]; L = math.hypot(tx, tz)
    off = BAND_T / 2 - .00045 + .0070 * PADK(k / (len(pad) - 1))
    pp.append(Vector((x + tz / L * off, 0, z - tx / L * off)))
sweep('BandPad', pp, padp, M_LEA, ref=(0, 1, 0), scale=PADK, smooth=60)
join('Headband', (0, 0, 0))

# ---------------------------------------------------------------- the boom: hub on the left cup, flexible arm, capsule, foam windscreen
HUBC = Vector((HUBX, BOOM_PTS[0][1], BOOM_PTS[0][2]))
lathe('BoomHub', [(0, -.0040), (.0094, -.0040), (.0099, -.0035), (.0099, .0035), (.0094, .0040), (0, .0040)], frame(HUBC, Vector((-1, 0, 0))), M_BLK, 48, ridges=36, ridge_amp=.03)
arm = catmull(BOOM_PTS, 14)
sweep('BoomArm', [HUBC] + arm[1:], circ(.0026, 16), M_BLK, scale=lambda t: 1.45 if t < .12 else 1.0 + .45 * max(0, (0.2 - t) / .08))
end = arm[-1]; td = (end - arm[-3]).normalized(); mic = Vector(MIC)
lathe('MicCapsule', [(0, -.011), (.0050, -.011), (.0058, -.007), (.0058, .006), (.0050, .008), (0, .008)], frame(mic, (mic - end).normalized()), M_GLS, 32)
prof = [(.0001 + .0076 * math.sin(math.pi * k / 24) * (1 + .03 * math.sin(math.pi * k / 4)), -.0130 * math.cos(math.pi * k / 24)) for k in range(25)]
lathe('Windscreen', prof, frame(mic, (mic - end).normalized()), M_FOAM, 40, smooth=70)
join('Boom', tuple(HUBC))

# ---------------------------------------------------------------- volume knob (knurled) and push-to-talk button
lathe('Knob', [(0, -.0015), (.0068, -.0015), (.0072, .0002), (.0072, .0068), (.0064, .0082), (0, .0085)], frame(hubTop, hubN), M_GLS, 72, ridges=30, ridge_amp=.035)
lathe('KnobMark', [(0, .0080), (.0010, .0080), (.0010, .0088), (0, .0088)], frame(hubTop + hubN * 0 + frame(hubTop, hubN).to_3x3() @ Vector((.0045, 0, 0)), hubN), M_YEL, 16)
join('VolumeKnob', tuple(hubTop))
PT = surf(1, *PTT_YZ)[0]
lathe('PTTButton', [(0, -.0020), (.0080, -.0020), (.0080, .0042), (.0074, .0052), (.0060, .0058), (0, .0059)], frame(PT, pttN), M_RUB, 48, sx=1.0, sy=1.0)
for k in range(3):
    lathe('PTTRib%d' % k, [(0, .0050), (.0050 - .0012 * abs(k - 1), .0050), (.0050 - .0012 * abs(k - 1), .0064), (0, .0064)],
          frame(PT, pttN) @ Matrix.Translation(Vector(((k - 1) * .0030, 0, 0))) @ Matrix.Diagonal((.30, 1, 1, 1)), M_RUB, 24)
join('PTT', tuple(PT))

# ---------------------------------------------------------------- cable: strain relief, straight lead, coil, straight lead, jack
cx, cy = -(X_SHELL + .014), CABLE_YZ[0]
z_top = relief_top.z
lathe('Relief', [(0, 0), (.0052, 0), (.0052, -.010), (.0046, -.014), (.0048, -.016), (.0040, -.020), (.0042, -.022), (.0034, -.026), (.0036, -.028), (.0026, -.034), (0, -.034)],
      Matrix.Translation(Vector((cx, cy, z_top))), M_RUB, 32)
z0 = z_top - .030
path = [Vector((cx, cy, z0)), Vector((cx, cy, z0 - .030))]
RC, PITCH, TURNS = .0062, .0040, 24
zc0 = z0 - .040
path.append(Vector((cx + RC * .5, cy, zc0 + .004)))
for k in range(TURNS * 24 + 1):
    a = 2 * math.pi * k / 24; path.append(Vector((cx + RC * math.cos(a) * (1 if k else 1), cy + RC * math.sin(a), zc0 - PITCH * k / 24)))
zc1 = zc0 - PITCH * TURNS
path += [Vector((cx + RC * .5, cy, zc1 - .006)), Vector((cx, cy, zc1 - .014)), Vector((cx, cy, zc1 - .030))]
sweep('Cord', path, circ(.0017, 12), M_RUB)
zj = zc1 - .028                                                    # the jack's overmould starts here (the cord ends inside it)
lathe('JackBody', [(0, 0), (.0030, 0), (.0040, -.008), (.0062, -.016), (.0066, -.040), (.0060, -.044), (0, -.044)], Matrix.Translation(Vector((cx, cy, zj))), M_RUB, 32, ridges=8, ridge_amp=.04)
segs = [(-.043, -.061, .00318, M_MET), (-.061, -.063, .00318, M_BLK), (-.063, -.071, .00318, M_MET), (-.071, -.073, .00318, M_BLK)]
for i, (a, b, r, m) in enumerate(segs):
    lathe('Jack%d' % i, [(0, a), (r, a), (r, b), (0, b)], Matrix.Translation(Vector((cx, cy, zj))), m, 32)
lathe('JackTip', [(0, -.073), (.00318, -.073), (.00318, -.077), (.0035, -.078), (.0030, -.081), (.0015, -.0825), (0, -.0828)], Matrix.Translation(Vector((cx, cy, zj))), M_MET, 32)
join('Cable', (cx, cy, z_top))

# ---------------------------------------------------------------- UVs, checks, save, export
for o in K.ALL: assert o.data.materials and all(o.data.materials) and all(p.material_index < len(o.data.materials) for p in o.data.polygons), o.name
for o in K.ALL:
    bpy.context.view_layer.objects.active = o
    for x in bpy.context.selected_objects: x.select_set(False)
    o.select_set(True); bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.smart_project(angle_limit=math.radians(60), island_margin=0.002, scale_to_bounds=False); bpy.ops.object.mode_set(mode='OBJECT'); o.select_set(False)
    # smart project packs each part into 0..1: rescale the islands so 1 UV unit = 1 m (texture tile in metres as set)
    d = max(o.dimensions); uv = o.data.uv_layers.active.data
    for l in uv: l.uv = l.uv * d
col = bpy.data.collections.new('ApronHeadset'); bpy.context.scene.collection.children.link(col)
for o in K.ALL:
    for c in list(o.users_collection): c.objects.unlink(o)
    col.objects.link(o)
blend = os.path.join(HERE, 'ApronHeadset.blend'); glb = os.path.join(HERE, 'apronheadset.glb'); zf = os.path.join(HERE, 'zfight-check.json')
for o in bpy.context.scene.objects: o.select_set(o in K.ALL)
bpy.ops.export_scene.gltf(filepath=glb, export_format='GLB', use_selection=True, export_apply=True)
r = subprocess.run([r'C:/Python311/python.exe', '-I', os.path.join(ROOT, 'Tools', 'find_zfight.py'), glb, zf], capture_output=True, text=True)
zres = (r.stdout.strip().splitlines() or ['?'])[-1]
bpy.ops.wm.save_as_mainfile(filepath=blend)
info = {'note': 'metres, Blender axes: origin = midpoint between the ear-cup centres, +z up, +y = the wearer\'s front, +x = the wearer\'s right; '
                'Unreal (x, -y, z) * 100. Each part\'s location = its pivot.',
        'parts': {o.name: {'pivot': [round(v, 4) for v in o.location], 'size': [round(v, 4) for v in o.dimensions], 'tris': sum(len(p.vertices) - 2 for p in o.data.polygons),
                           'materials': [m.name for m in o.data.materials]} for o in K.ALL},
        'fit': {'cups_move_along_x': 'CupL/CupR (+YokeL/YokeR, Boom, VolumeKnob, PTT, Cable with the left/right cup) move out in x for a wider head; '
                                     'cushion span %d mm at rest' % round(INNER * 1000),
                'yoke_pivot_axis': 'y through the yoke pivot (cup tilt)', 'yoke_slide': 'z (height, the stalk slides in the band sleeve, about +-15 mm)',
                'boom_axis': 'x through the Boom pivot (swing up/down)', 'knob_axis': 'its own z (normal of the cup)', 'ptt_press': '-normal 1.5 mm',
                'band_top_above_cup_centre': BAND_TOP, 'boom_length': round(boom_len(), 3), 'mic': MIC},
        'mirror_note': 'built true-handed (boom on the wearer\'s LEFT = -x). If the game\'s loader mirrors x (Tools/import_model.py note), the boom '
                       'lands on the right: then build with the parts mirrored, not by a negative scale.',
        'flicker': zres}
json.dump(info, open(os.path.join(HERE, 'sizes.json'), 'w'), indent=1)
print('DONE HS', {o.name: info['parts'][o.name]['tris'] for o in K.ALL}, 'ZFIGHT:', zres)
