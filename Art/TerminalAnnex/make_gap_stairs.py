"""To-do 405 step B1: the gap rooms' spiral stair and lift cores (plan metres: x east, y up, z north).
   blender -b --python Art/TerminalAnnex/make_gap_stairs.py
gap_spiral_solid / gap_spiral_glass: one stair, origin = the stairwell's centre on F1 (placed per room, instanced).
  38 risers of ~158 mm F1 (0.012) -> F2 (6.0), 8.6 deg per tread, oak on steel pans with ribs, a central column with
  hub sleeves, a frameless glass ribbon on point fixings with a steel handrail, the top landing turned to the glass (+z),
  the F2 well guarded all round (glass on a steel shoe + handrail).
gap_lifts_pair (N1-N5, doors +z) / gap_lifts_side (N7, doors -x): two shafts each, origin (room's x1, 0, ZB); the cars
  and sliding doors are ATerminalLift's (Source/.../TerminalLift.cpp), spawned in ADPGameMode."""
import math, os, sys
import bpy, bmesh
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
import make_gap_rooms as GR

bpy.ops.wm.read_factory_settings(use_empty=True)
src = open(os.path.join(HERE, 'make_annex_west.py'), encoding='utf-8').read()
exec(src[src.index('MATS = {}'):src.index("S = Piece('annex_west_solid')")])

def qf(P, pts, m, d):                      # d: the way the face must look, plan axes
    P.want.append((P.face(pts, m), (-d[0], -d[2], d[1])))
def norm(v):
    l = math.sqrt(sum(c * c for c in v)) or 1.0
    return tuple(c / l for c in v)
def cross(a, b): return (a[1]*b[2]-a[2]*b[1], a[2]*b[0]-a[0]*b[2], a[0]*b[1]-a[1]*b[0])
def add(a, b, s=1.0): return tuple(x + s * y for x, y in zip(a, b))
def P3(r, a, y): return (r * math.cos(a), y, r * math.sin(a))
def RAD(a): return (math.cos(a), 0.0, math.sin(a))
def TAN(a): return (-math.sin(a), 0.0, math.cos(a))
def arcs(a0, a1, step):
    n = max(1, int(math.ceil(abs(a1 - a0) / step - 1e-6)))
    return [a0 + (a1 - a0) * k / n for k in range(n + 1)]

def sector(P, r0, r1, A, y0, y1, m_top, m_bot, m_side, sides=('top', 'bot', 'out', 'in', 'a0', 'a1'), m_out=None):
    """an annular sector prism over the angle list A (radians, rising)."""
    for a, b in zip(A, A[1:]):
        mid = 0.5 * (a + b)
        if 'top' in sides: qf(P, [P3(r0, a, y1), P3(r1, a, y1), P3(r1, b, y1), P3(r0, b, y1)], m_top, (0, 1, 0))
        if 'bot' in sides: qf(P, [P3(r0, a, y0), P3(r0, b, y0), P3(r1, b, y0), P3(r1, a, y0)], m_bot, (0, -1, 0))
        if 'out' in sides: qf(P, [P3(r1, a, y0), P3(r1, b, y0), P3(r1, b, y1), P3(r1, a, y1)], m_out or m_side, RAD(mid))
        if 'in' in sides: qf(P, [P3(r0, a, y0), P3(r0, a, y1), P3(r0, b, y1), P3(r0, b, y0)], m_side, add((0, 0, 0), RAD(mid), -1))
    if 'a0' in sides: qf(P, [P3(r0, A[0], y0), P3(r1, A[0], y0), P3(r1, A[0], y1), P3(r0, A[0], y1)], m_side, add((0, 0, 0), TAN(A[0]), -1))
    if 'a1' in sides: qf(P, [P3(r0, A[-1], y0), P3(r0, A[-1], y1), P3(r1, A[-1], y1), P3(r1, A[-1], y0)], m_side, TAN(A[-1]))

def cylinder(P, r, y0, y1, m, n=32, top=None, bot=None):
    A = [2 * math.pi * k / n for k in range(n + 1)]
    for a, b in zip(A, A[1:]):
        qf(P, [P3(r, a, y0), P3(r, b, y0), P3(r, b, y1), P3(r, a, y1)], m, RAD(0.5 * (a + b)))
    if top: qf(P, [P3(r, a, y1) for a in A[:-1]], top, (0, 1, 0))
    if bot: qf(P, [P3(r, a, y0) for a in A[:-1]], bot, (0, -1, 0))

def tube(P, C, rad, m, nr=10, caps=True):
    """a round tube along the centre line C (list of plan points)."""
    rings = []
    for k, c in enumerate(C):
        t = norm(add(C[min(k + 1, len(C) - 1)], C[max(k - 1, 0)], -1))
        s = norm(cross(t, (0, 1, 0))) if abs(t[1]) < 0.99 else (1, 0, 0)
        u = cross(s, t)
        rings.append([add(add(c, s, rad * math.cos(2 * math.pi * j / nr)), u, rad * math.sin(2 * math.pi * j / nr)) for j in range(nr)])
    for k in range(len(C) - 1):
        for j in range(nr):
            j2 = (j + 1) % nr
            q = [rings[k][j], rings[k + 1][j], rings[k + 1][j2], rings[k][j2]]
            cen = add(C[k], C[k + 1]); cen = (cen[0] / 2, cen[1] / 2, cen[2] / 2)
            mid = tuple(sum(p[i] for p in q) / 4 for i in range(3))
            qf(P, q, m, add(mid, cen, -1))
    if caps:
        qf(P, rings[0], m, add(C[0], C[1], -1)); qf(P, rings[-1], m, add(C[-1], C[-2], -1))

def radial_box(P, a, r0, r1, w, y0, y1, m, sides='all'):
    """a box along the radius at angle a, w wide (tangential), y0..y1 (y0/y1 may be (inner, outer) pairs: a taper)."""
    R_, T_ = RAD(a), TAN(a)
    yb = y0 if isinstance(y0, tuple) else (y0, y0); yt = y1 if isinstance(y1, tuple) else (y1, y1)
    def p(r, s, y): return add(add((0, y, 0), R_, r), T_, s * w / 2)
    F = {'bot': ([p(r0, -1, yb[0]), p(r0, 1, yb[0]), p(r1, 1, yb[1]), p(r1, -1, yb[1])], (0, -1, 0)),
         'top': ([p(r0, -1, yt[0]), p(r1, -1, yt[1]), p(r1, 1, yt[1]), p(r0, 1, yt[0])], (0, 1, 0)),
         'in':  ([p(r0, -1, yb[0]), p(r0, -1, yt[0]), p(r0, 1, yt[0]), p(r0, 1, yb[0])], add((0, 0, 0), R_, -1)),
         'out': ([p(r1, -1, yb[1]), p(r1, 1, yb[1]), p(r1, 1, yt[1]), p(r1, -1, yt[1])], R_),
         'neg': ([p(r0, -1, yb[0]), p(r1, -1, yb[1]), p(r1, -1, yt[1]), p(r0, -1, yt[0])], add((0, 0, 0), T_, -1)),
         'pos': ([p(r0, 1, yb[0]), p(r0, 1, yt[0]), p(r1, 1, yt[1]), p(r1, 1, yb[1])], T_)}
    for k, (pts, d) in F.items():
        if sides == 'all' or k in sides: qf(P, pts, m, d)

# ---------------------------------------------------------------- the spiral stair
F0, F2 = 0.012, GR.F2Y
NR = 38; RISE = (F2 - F0) / NR; STEP = math.radians(8.6)
R_IN, R_OUT, R_HOLE = 0.26, 3.14, GR.STAIR_R
A_TOP = 0.0; A_START = A_TOP - (NR - 1) * STEP           # treads i = 0..36 climb anticlockwise (x -> z); the landing is the 38th
LAND = math.radians(37.5)                                 # the landing: 0..37.5 deg, the slab hole's chord corners every 7.5 deg
OAK, PAN = 0.045, 0.008
def pitch(a): return F0 + RISE * (1 + (a - A_START) / STEP)   # the nosing line

def stair():
    S = Piece('gap_spiral_solid'); G = Piece('gap_spiral_glass')
    for i in range(NR - 1):
        a0 = A_START + i * STEP; a1 = a0 + STEP + (math.radians(1.0) if i < NR - 2 else 0.0)   # 1 deg nosing over the next
        top = F0 + (i + 1) * RISE
        A = arcs(a0, a1, math.radians(3.0))
        sector(S, R_IN, R_OUT, A, top - OAK, top, 'MI_T_oak', 'MI_T_oak', 'MI_T_oak', sides=('top', 'out', 'a0', 'a1'))
        sector(S, R_IN, R_OUT, A, top - OAK - PAN, top - OAK, 'MI_T_steel', 'MI_T_steel', 'MI_T_steel', sides=('bot', 'out', 'a0', 'a1'))
        radial_box(S, a0 + 0.5 * STEP, 0.25, R_OUT - 0.25, 0.05, (top - OAK - PAN - 0.16, top - OAK - PAN - 0.03),
                   top - OAK - PAN, 'MI_T_steel', sides=('bot', 'out', 'neg', 'pos'))
        # the hub sleeve on the column (a 2 mm shadow groove between sleeves)
        y0 = F0 + 0.02 if i == 0 else top - RISE + 0.002
        cylinder(S, 0.27, y0, top - 0.004, 'MI_T_steel', top='MI_T_steel', bot='MI_T_steel' if i else None)
        # the point fixing at the tread's end: a stud to the glass and a chrome rosette outside
        am = a0 + 0.5 * STEP
        radial_box(S, am, R_OUT - 0.01, 3.155, 0.05, top - OAK, top - 0.006, 'MI_T_chrome', sides=('top', 'bot', 'out', 'neg', 'pos'))
        radial_box(S, am, 3.176, 3.192, 0.07, top - 0.06, top + 0.01, 'MI_T_chrome', sides=('top', 'bot', 'out', 'neg', 'pos'))
    # the column, its base plate and cap
    cylinder(S, 0.20, F0, 7.05, 'MI_T_steel')
    cylinder(S, 0.35, F0, F0 + 0.02, 'MI_T_steel', top='MI_T_steel')
    cylinder(S, 0.225, 7.05, 7.08, 'MI_T_chrome', top='MI_T_chrome', bot='MI_T_chrome')
    # the landing (fills the slab hole 0..37.5 deg), its hub and its guard on the open radial edge
    LA = arcs(0.0, LAND, math.radians(7.5))
    sector(S, 0.27, R_HOLE, LA, GR.F1CEIL, F2, 'M_WoodFloor', 'MI_T_offwhite', 'MI_T_steel', sides=('top', 'bot', 'a0', 'a1'))
    cylinder(S, 0.27, GR.F1CEIL, F2 - 0.004, 'MI_T_steel', top='MI_T_steel', bot='MI_T_steel')
    radial_box(S, LAND - math.radians(0.6), 0.30, R_HOLE + 0.10, 0.06, F2, F2 + 0.06, 'MI_T_steel', sides=('top', 'in', 'out', 'neg', 'pos'))
    radial_box(G, LAND - math.radians(0.6), 0.32, R_HOLE + 0.08, 0.016, F2 + 0.04, F2 + 1.025, 'MI_T_glass')
    tube(S, [add((0, F2 + 1.05, 0), RAD(LAND - math.radians(0.6)), r) for r in (0.30, R_HOLE + 0.06)], 0.025, 'MI_T_steel')
    # the stair's glass ribbon (frameless, 20 mm) and its handrail, bottom tread to the landing.
    # (2026-12-05: the ribbon's foot was only 0.25 below the nosing - level with the ribs' undersides - and clear glass has no
    #  edge you can see: from the F1 floor the upper turn's tread ends looked open where the ribbon runs edge-on to you or hides
    #  above the treads. The glass now reaches 0.42 below the nosing, past the steel pans and ribs, and sits in a steel shoe
    #  channel along its whole foot: a solid steel line under every tread end, seen from below, from inside and from outside.
    #  It stops at the steel cheek by the landing instead of running through it.)
    G_END = A_TOP - math.radians(0.42)
    GA = arcs(A_START, G_END - math.radians(0.1), 0.5 * STEP)        # the glass ends 5 mm inside its shoe's end caps
    SA = arcs(A_START - math.radians(0.1), G_END, 0.5 * STEP)
    bot = lambda a: max(pitch(a) - 0.42, F0 + 0.013); tp = lambda a: pitch(a) + 0.925
    ri, ro = 3.16, 3.18
    for a, b in zip(GA, GA[1:]):
        mid = 0.5 * (a + b)
        qf(G, [P3(ro, a, bot(a)), P3(ro, b, bot(b)), P3(ro, b, tp(b)), P3(ro, a, tp(a))], 'MI_T_glass', RAD(mid))
        qf(G, [P3(ri, a, bot(a)), P3(ri, a, tp(a)), P3(ri, b, tp(b)), P3(ri, b, bot(b))], 'MI_T_glass', add((0, 0, 0), RAD(mid), -1))
        qf(G, [P3(ri, a, tp(a)), P3(ro, a, tp(a)), P3(ro, b, tp(b)), P3(ri, b, tp(b))], 'MI_T_glass', (0, 1, 0))
        qf(G, [P3(ri, a, bot(a)), P3(ri, b, bot(b)), P3(ro, b, bot(b)), P3(ro, a, bot(a))], 'MI_T_glass', (0, -1, 0))
    for a, d in ((GA[0], -1), (GA[-1], 1)):
        qf(G, [P3(ri, a, bot(a)), P3(ro, a, bot(a)), P3(ro, a, tp(a)), P3(ri, a, tp(a))], 'MI_T_glass', add((0, 0, 0), TAN(a), d))
    # the shoe: a 40 x 62 mm steel channel (10 mm walls) the glass foot sits in, following the pitch, capped at both ends
    sb = lambda a: bot(a) - 0.012; st = lambda a: bot(a) + 0.05
    rs0, rs1 = 3.15, 3.19
    for a, b in zip(SA, SA[1:]):
        mid = 0.5 * (a + b)
        qf(S, [P3(rs1, a, sb(a)), P3(rs1, b, sb(b)), P3(rs1, b, st(b)), P3(rs1, a, st(a))], 'MI_T_steel', RAD(mid))
        qf(S, [P3(rs0, a, sb(a)), P3(rs0, a, st(a)), P3(rs0, b, st(b)), P3(rs0, b, sb(b))], 'MI_T_steel', add((0, 0, 0), RAD(mid), -1))
        qf(S, [P3(rs0, a, sb(a)), P3(rs0, b, sb(b)), P3(rs1, b, sb(b)), P3(rs1, a, sb(a))], 'MI_T_steel', (0, -1, 0))
        for r0, r1 in ((rs0, ri), (ro, rs1)):           # the channel's two lips beside the glass
            qf(S, [P3(r0, a, st(a)), P3(r1, a, st(a)), P3(r1, b, st(b)), P3(r0, b, st(b))], 'MI_T_steel', (0, 1, 0))
    for a, d in ((SA[0], -1), (SA[-1], 1)):
        qf(S, [P3(rs0, a, sb(a)), P3(rs1, a, sb(a)), P3(rs1, a, st(a)), P3(rs0, a, st(a))], 'MI_T_steel', add((0, 0, 0), TAN(a), d))
    HA = arcs(A_START, A_TOP + math.radians(1.5), math.radians(3.0))
    tube(S, [P3(3.17, a, pitch(min(a, A_TOP)) + 0.95) for a in HA], 0.025, 'MI_T_steel')
    # the F2 well's guard, 37.5 .. 360 deg: steel shoe on the slab, glass, handrail
    WA = arcs(LAND, 2 * math.pi, math.radians(7.5))
    sector(S, 3.31, 3.40, WA, F2, F2 + 0.08, 'MI_T_steel', 'MI_T_steel', 'MI_T_steel', sides=('top', 'out', 'in', 'a1'))
    sector(G, 3.33, 3.35, WA, F2 + 0.06, F2 + 1.025, 'MI_T_glass', 'MI_T_glass', 'MI_T_glass')
    tube(S, [P3(3.34, a, F2 + 1.05) for a in arcs(LAND - math.radians(0.6), 2 * math.pi + math.radians(1.5), math.radians(3.75))], 0.025, 'MI_T_steel')
    # the steel cheek closing the slot between the ribbon and the well guard where the stair meets the landing
    radial_box(S, -math.radians(0.3), R_OUT + 0.01, 3.42, 0.012, GR.F1CEIL, F2 + 1.05, 'MI_T_steel')
    return S.finish(), G.finish()

# ---------------------------------------------------------------- the lift cores
def core(name, M, D, uL, uR, depth, core_d, shafts, doors, end_l, end_r):
    """core frame: u along the front, y up, v from the front face into the core. M(u,y,v) -> plan, D(du,dy,dv) -> plan."""
    P = Piece(name); Y0, YT, FT = F0, GR.F2CEIL, 0.16
    f = lambda pts, m, d: qf(P, [M(*p) for p in pts], m, D(*d))
    def grid(v, u0, u1, holes, m, d):
        us = sorted({u0, u1} | {h[k] for h in holes for k in (0, 1) if u0 < h[k] < u1})
        ys = sorted({Y0, YT} | {h[k] for h in holes for k in (2, 3)})
        for a, b in zip(us, us[1:]):
            for c, e in zip(ys, ys[1:]):
                if any(h[0] <= a and b <= h[1] and h[2] <= c and e <= h[3] for h in holes): continue
                f([(a, c, v), (b, c, v), (b, e, v), (a, e, v)], m, d)
    ops = [(u - 0.55, u + 0.55, fy, fy + 2.35) for u in doors for fy in (Y0, F2)]
    grid(0.0, uL, uR, ops, 'MI_T_liftClad', (0, 0, -1))                    # the front, outside
    for (s0, s1) in shafts:
        grid(FT, s0, s1, [o for o in ops if s0 < o[0] < s1], 'MI_T_concrete', (0, 0, 1))
        f([(s0, Y0, FT), (s0, YT, FT), (s0, YT, depth), (s0, Y0, depth)], 'MI_T_concrete', (1, 0, 0))
        f([(s1, Y0, FT), (s1, Y0, depth), (s1, YT, depth), (s1, YT, FT)], 'MI_T_concrete', (-1, 0, 0))
        f([(s0, Y0, depth), (s0, YT, depth), (s1, YT, depth), (s1, Y0, depth)], 'MI_T_concrete', (0, 0, -1))
    if end_l: f([(uL, Y0, 0), (uL, YT, 0), (uL, YT, core_d), (uL, Y0, core_d)], 'MI_T_liftClad', (-1, 0, 0))
    if end_r: f([(uR, Y0, 0), (uR, Y0, core_d), (uR, YT, core_d), (uR, YT, 0)], 'MI_T_liftClad', (1, 0, 0))
    for (a, b, c, e) in ops:
        f([(a, c, 0), (a, e, 0), (a, e, FT), (a, c, FT)], 'MI_T_liftClad', (1, 0, 0))          # reveals
        f([(b, c, 0), (b, c, FT), (b, e, FT), (b, e, 0)], 'MI_T_liftClad', (-1, 0, 0))
        f([(a, e, 0), (a, e, FT), (b, e, FT), (b, e, 0)], 'MI_T_liftClad', (0, -1, 0))
        f([(a, c + 0.004, 0.02), (b, c + 0.004, 0.02), (b, c + 0.004, FT), (a, c + 0.004, FT)], 'MI_T_steel', (0, 1, 0))  # the threshold plate
        f([(a, c, 0.02), (a, c + 0.004, 0.02), (b, c + 0.004, 0.02), (b, c, 0.02)], 'MI_T_steel', (0, 0, -1))
        # chrome frame, the call panel with its button, the floor indicator (all standing 10-20 mm proud of the front)
        def bx(u0, u1, y0, y1, d, m, skip=()):
            Fc = {'f': ([(u0, y0, -d), (u0, y1, -d), (u1, y1, -d), (u1, y0, -d)], (0, 0, -1)),
                  'l': ([(u0, y0, -d), (u0, y0, 0), (u0, y1, 0), (u0, y1, -d)], (-1, 0, 0)),
                  'r': ([(u1, y0, -d), (u1, y1, -d), (u1, y1, 0), (u1, y0, 0)], (1, 0, 0)),
                  't': ([(u0, y1, -d), (u0, y1, 0), (u1, y1, 0), (u1, y1, -d)], (0, 1, 0)),
                  'b': ([(u0, y0, -d), (u1, y0, -d), (u1, y0, 0), (u0, y0, 0)], (0, -1, 0))}
            for k, (pts, dd) in Fc.items():
                if k not in skip: f(pts, m, dd)
        bx(a - 0.07, a, c, e, 0.015, 'MI_T_chrome', skip=('t', 'b'))
        bx(b, b + 0.07, c, e, 0.015, 'MI_T_chrome', skip=('t', 'b'))
        bx(a - 0.07, b + 0.07, e, e + 0.07, 0.015, 'MI_T_chrome')
        bx(b + 0.17, b + 0.27, c + 1.0, c + 1.3, 0.02, 'MI_T_chrome')
        bx(b + 0.20, b + 0.24, c + 1.12, c + 1.18, 0.03, 'MI_T_whiteGloss', skip=('b',))
        bx(0.5 * (a + b) - 0.2, 0.5 * (a + b) + 0.2, e + 0.15, e + 0.27, 0.012, 'MI_T_black')
    return P.finish()

def cores():
    # N1-N5: x from x1-5.62 to x1-0.1, the front (doors) at z = ZB+3.12 looking +z
    pair = core('gap_lifts_pair', lambda u, y, v: (u, y, 3.12 - v), lambda du, dy, dv: (du, dy, -dv),
                -5.62, -0.10, 2.70, 3.02, [(-5.47, -3.13), (-2.67, -0.33)], [-4.3, -1.5], True, False)
    # N7: z from ZB+0.1 to ZB+5.72, the front at x = x1-2.82 looking -x
    side = core('gap_lifts_side', lambda u, y, v: (-2.82 + v, y, u), lambda du, dy, dv: (dv, dy, du),
                0.10, 5.72, 2.50, 2.72, [(0.43, 2.77), (3.23, 5.57)], [1.6, 4.4], False, True)
    return pair, side

if __name__ == '__main__':
    s, g = stair(); pair, side = cores()
    objs = [s, g, pair, side]
    for o in objs:
        print('GAPSTAIR', o.name, len(o.data.polygons), 'faces', [m.name for m in o.data.materials])
        for x in bpy.context.selected_objects: x.select_set(False)
        o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, o.name + '.fbx'), use_selection=True, object_types={'MESH'},
                                 apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')
    # a check scene: N1 + N7 rooms with their stair and lifts in place (find_zfight, renders)
    bpy.ops.import_scene.gltf(filepath='F:/ADP-Export/gaprooms/gap_rooms.glb')
    for o in list(bpy.context.scene.objects):
        if o.type == 'MESH' and o.name.startswith('gap_n') and not o.name.startswith(('gap_n1_', 'gap_n7_')):
            bpy.data.objects.remove(o)
    def place(src_o, x, z, nm):
        o = bpy.data.objects.new(nm, src_o.data); o.location = (-x, -z, 0.0); bpy.context.scene.collection.objects.link(o)
    for nm in ('N1', 'N7'):
        x0, x1 = GR.GAPS[nm]
        cx, cz = (x0 + 3.5, GR.ZB + 5.0) if nm == 'N7' else (x0 + 3.75, GR.ZB + 5.4)
        place(s, cx, cz, 'stair_s_' + nm); place(g, cx, cz, 'stair_g_' + nm)
        place(side if nm == 'N7' else pair, x1, GR.ZB, 'lifts_' + nm)
    for o in objs: bpy.data.objects.remove(o)
    for x in bpy.context.scene.objects: x.select_set(x.type == 'MESH')
    bpy.ops.export_scene.gltf(filepath='F:/ADP-Export/gaprooms/gap_stairs_check.glb', use_selection=True, export_format='GLB')
    bpy.ops.wm.save_as_mainfile(filepath='F:/ADP-Export/gaprooms/gap_stairs_check.blend')
    print('GAPSTAIR done')
