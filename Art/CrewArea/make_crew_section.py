"""To-do 406 step C1: the crew section's room shells at the F1 west end (numbers: crew_geom.py).
   F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/make_crew_section.py
crew_solid  walls, floors, the core's slab (stair well + lift core left open), the dog-leg stair, the rest room's low
            dark ceiling, the Floor 2 staff lobby's walls        -> Art/TerminalAnnex/crew_solid.fbx
crew_glass  the staff security screen, the stair's glass guards  -> Art/TerminalAnnex/crew_glass.fbx
crew_lifts  the two-lift core (make_gap_stairs.core; cars + doors are ATerminalLift's) -> Art/TerminalAnnex/crew_lifts.fbx
Origins: crew_solid/_glass at the plan's origin, crew_lifts at (LIFT_X1, 0, LIFT_Z).  Check scene:
F:/ADP-Export/crewarea/crew_section.glb (find_zfight).  No furniture (C2/C3: crew_geom.ZONES stay clear)."""
import os, sys
HERE = os.path.dirname(os.path.abspath(__file__)); ANNEX = os.path.join(os.path.dirname(HERE), 'TerminalAnnex')
sys.path.insert(0, HERE); sys.path.insert(0, ANNEX)
import bpy
import make_gap_stairs as GS          # (resets the scene; brings the annex Piece and the lift core)
import crew_geom as C
Piece = GS.Piece
S, G = Piece('crew_solid'), Piece('crew_glass')
T = C.T


def _in(hs, s, y):
    return any(h[0] < s < h[1] and h[2] < y < h[3] for h in hs)


TILE_H, SK_H, SK_D = 2.1, 0.10, 0.015                # wet walls tiled to 2.1 m; painted walls get a 100 mm walnut skirting
SKIRTED = ('crewPaint',)
PAINT, CLAY, DEEP, TILE = 'MI_T_crewPaint', 'MI_T_crewPaintClay', 'MI_T_crewPaintDeep', ('MI_T_tile', 'MI_T_crewPaint')


def _band(m, ya, yb):
    return m if not isinstance(m, tuple) else (m[0] if yb <= TILE_H + 1e-6 else m[1])


def wall(along, at, s0, s1, y0, y1, m_neg, m_pos, holes=(), caps=(), P=None, t=T):
    """a partition in the plane z=at (along 'x') or x=at (along 'z'), s0..s1 along it; holes (s0, s1, y0, y1);
    caps: which free ends get a face ('0', '1'); the openings' reveals and heads get theirs"""
    P = P or S
    cs = sorted({s0, s1} | {max(s0, min(s1, h[k])) for h in holes for k in (0, 1)})
    for a, b in zip(cs, cs[1:]):
        if b - a < 1e-4: continue
        m = (a + b) / 2; spans = [(y0, y1)]
        for h in holes:
            if h[0] <= a + 1e-6 and b <= h[1] + 1e-6:
                spans = [q for sp in spans for q in ((sp[0], min(sp[1], h[2])), (max(sp[0], h[3]), sp[1])) if q[1] - q[0] > 1e-4]
        if isinstance(m_neg, tuple) or isinstance(m_pos, tuple):
            spans = [q for sp in spans for q in ((sp, ) if not sp[0] < TILE_H < sp[1] else ((sp[0], TILE_H), (TILE_H, sp[1])))]
        for ya, yb in spans:
            ym = (ya + yb) / 2
            mn, mp = (_band(m, ya, yb) for m in (m_neg, m_pos))
            e0 = (abs(a - s0) < 1e-6 and '0' in caps) or _in(holes, a - 0.01, ym)
            e1 = (abs(b - s1) < 1e-6 and '1' in caps) or _in(holes, b + 0.01, ym)
            low = ya > y0 + 1e-6 and abs(ya - TILE_H) > 1e-6
            if along == 'x':
                box = (a, b, ya, yb, at - t / 2, at + t / 2)
                n0, n1, sa, sb = '-z', '+z', '-x', '+x'
            else:
                box = (at - t / 2, at + t / 2, ya, yb, a, b)
                n0, n1, sa, sb = '-x', '+x', '-z', '+z'
            P.box(*box, mn, sides=(n0,)); P.box(*box, mp, sides=(n1,))
            ends = tuple(s for s, on in ((sa, e0), (sb, e1)) if on) + (('-y',) if low else ())
            if ends: P.box(*box, mp, sides=ends)
            if abs(ya - y0) < 1e-6 and y0 < 0.05 and P is S:
                for m, sgn in ((mn, -1), (mp, 1)):
                    if not any(k in m for k in SKIRTED): continue
                    ta = a + (SK_D if abs(a - s0) < 1e-6 and along == 'z' else 0.0)
                    tb = b - (SK_D if abs(b - s1) < 1e-6 and along == 'z' else 0.0)
                    f0 = at + sgn * t / 2; f1 = f0 + sgn * SK_D
                    lo_, hi_ = min(f0, f1), max(f0, f1)
                    sk = (ta, tb, 0.0, SK_H, lo_, hi_) if along == 'x' else (lo_, hi_, 0.0, SK_H, ta, tb)
                    P.box(*sk, 'MI_T_walnut', sides=((n0 if sgn < 0 else n1), '+y', sa, sb))


H = (0.0, C.F1C)
XW_, ZS_, ZN_ = C.XW + 0.06, C.ZS + 0.06, C.ZN - 0.1          # the existing walls' inner faces
# ---------------- Floor 1 partitions ----------------
wall('x', C.ZC0, C.XC, C.XE - T / 2, *H, TILE, PAINT, C.holes_on('x', C.ZC0), caps='0')
wall('x', C.ZC1, XW_, C.XS0 + T / 2, *H, PAINT, PAINT, caps='1')
wall('x', C.ZC1, C.XS1 - T / 2, C.XE - T / 2, *H, PAINT, PAINT, C.holes_on('x', C.ZC1), caps='0')
wall('x', C.ZL, C.XR + T / 2, C.XL - T / 2, *H, DEEP, DEEP)
wall('x', C.ZK, XW_, C.XS0 + T / 2, *H, PAINT, 'MI_T_concrete', caps='1')
wall('z', C.XC, ZS_, C.ZC0 - T / 2, *H, PAINT, TILE)
for k in range(1, 7):
    x = C.changing(k)[0] if k < 6 else C.XR
    wall('z', x, ZS_, C.ZC0 - T / 2, *H, TILE, PAINT if k == 6 else TILE)
wall('z', C.XS0, C.ZC1 + T / 2, C.ZK - T / 2, *H, PAINT, PAINT, C.holes_on('z', C.XS0))
wall('z', C.XS1, C.ZC1 + T / 2, ZN_, *H, PAINT, CLAY, C.holes_on('z', C.XS1))
wall('z', C.XR, C.ZC1 + T / 2, ZN_, *H, TILE, DEEP)
wall('z', C.XL, C.ZC1 + T / 2, C.ZL - T / 2, *H, DEEP, DEEP, C.holes_on('z', C.XL))
wall('z', C.XE, ZS_, ZN_, *H, PAINT, PAINT)
# linings on the old outer walls (8 mm, 1 mm off their faces): the lounge's clay, the kitchen's tiles, the rest room's deep
# blue-grey on the north wall; the briefing room's paint on the west wall (furniture on them: crew_furnish ZN_IN / XW_IN)
LN = 0.008
wall('x', ZN_ - LN / 2 - 0.001, C.XS1 + T / 2, C.XK, *H, CLAY, 'MI_T_concrete', caps='0', t=LN)
wall('x', ZN_ - LN / 2 - 0.001, C.XK, C.XR - T / 2, *H, TILE, 'MI_T_concrete', caps='1', t=LN)
wall('x', ZN_ - LN / 2 - 0.001, C.XR + T / 2, C.XE - T / 2, *H, DEEP, 'MI_T_concrete', caps='01', t=LN)
wall('z', XW_ + LN / 2 + 0.001, C.ZC1 + T / 2, C.ZK - T / 2, *H, 'MI_T_concrete', PAINT, caps='01', t=LN)
# the staff security screen: glass on a steel head, the lane open (the scanner + its desk come in C2)
wall('x', C.ZC0, XW_, C.XC, 0.0, C.F1C, 'MI_T_glass', 'MI_T_glass', [(C.SEC_GAP[0], C.SEC_GAP[1], 0.0, 2.75)], caps='', P=G, t=0.02)
S.box(C.SEC_GAP[0], C.SEC_GAP[1], 2.6, 2.75, C.ZC0 - 0.05, C.ZC0 + 0.05, 'MI_T_steel', sides=('-y', '-z', '+z'))

# ---------------- floors ----------------
FLOOR = {'F1-CREW-CORRIDOR': 'MI_T_crewVinyl', 'F1-CREW-SPINE': 'MI_T_crewVinyl'}
for (rid, f, nm, x0, z0, x1, z1, kind, fin) in C.ROOMS:
    fin = FLOOR.get(rid, fin)
    if fin: S.box(max(x0, XW_), x1, 0.0, C.F0, max(z0, ZS_), min(z1, ZN_), fin, sides=('+y',))

# ---------------- crew walkway through the baggage hall (from the crew apron door to the ramp, F1-RAMP-9) ----------------
WX0, WX1, WZ0, WZ1 = C.DOORS[1][2] - 1.0, C.DOORS[1][2] + 1.0, C.ZN + 0.12, 67.9
for x in (WX0, WX1 - 0.10): S.box(x, x + 0.10, 0.0, 0.003, WZ0, WZ1, 'MI_T_yellow', sides=('+y',))
z = WZ0 + 0.6
while z + 0.5 < WZ1:
    S.box(WX0 + 0.25, WX1 - 0.25, 0.0, 0.003, z, z + 0.5, 'MI_T_signGreen', sides=('+y',)); z += 1.5

# ---------------- the core: its slab (well + lift core open), the stair, the Floor 2 lobby ----------------
cx0, cx1, cz0, cz1 = C.CORE
HOLES = [C.WELL, C.LIFT_CORE]
xs = sorted({cx0, cx1} | {h[k] for h in HOLES for k in (0, 1)}); zs = sorted({cz0, cz1} | {h[k] for h in HOLES for k in (2, 3)})
def hole_at(x, z): return any(h[0] < x < h[1] and h[2] < z < h[3] for h in HOLES)
for a, b in zip(xs, xs[1:]):
    for c, d in zip(zs, zs[1:]):
        mx, mz = (a + b) / 2, (c + d) / 2
        if hole_at(mx, mz): continue
        well = lambda x, z: C.WELL[0] < x < C.WELL[1] and C.WELL[2] < z < C.WELL[3]      # (the lift core's own front closes the rest)
        edges = tuple(s for s, (px, pz) in (('-x', (a - 0.01, mz)), ('+x', (b + 0.01, mz)), ('-z', (mx, c - 0.01)), ('+z', (mx, d + 0.01)))
                      if well(px, pz))
        S.box(a, b, 5.40, 5.42, c, d, 'MI_T_offwhite', sides=('-y',))
        if edges: S.box(a, b, 5.40, C.F2, c, d, 'MI_T_concrete', sides=edges)
        S.box(a, b, C.F2 - 0.01, C.F2, c, d, 'MI_T_terrazzo', sides=('+y',))
# the dog-leg stair: solid concrete flights to the floor, dark tile treads
for i in range(16):                                   # flight 1: up westward from the foot (x -234.7)
    xa, xb, top = C.SX_FOOT - (i + 1) * C.GO, C.SX_FOOT - i * C.GO, C.F0 + (i + 1) * C.RISE
    S.box(xa, xb, C.F0, top, *C.SZ1, 'MI_T_tileDark', sides=('+y',)); S.box(xa, xb, C.F0, top, *C.SZ1, 'MI_T_concrete', sides=('+x', '+z'))
    G.box(xa, xb, top, top + 1.0, C.SZ1[1] + 0.005, C.SZ1[1] + 0.025, 'MI_T_glass', sides=('-z', '+z', '+y'))
LAND = C.F0 + C.NR * C.RISE
S.box(XW_, C.SX_LAND, C.F0, LAND, C.SZ2[0], C.SZ1[1], 'MI_T_tileDark', sides=('+y',))
S.box(XW_, C.SX_LAND, C.F0, LAND, C.SZ2[0], C.SZ1[1], 'MI_T_concrete', sides=('+z',))
S.box(C.SX_LAND - 0.01, C.SX_LAND, C.F0 + 16 * C.RISE, LAND, *C.SZ1, 'MI_T_concrete', sides=('+x',))          # its riser
G.box(XW_, C.SX_LAND, LAND, LAND + 1.0, C.SZ1[1] + 0.005, C.SZ1[1] + 0.025, 'MI_T_glass', sides=('-z', '+z', '+y'))
for j in range(16):                                   # flight 2: up eastward from the landing to Floor 2
    xa, xb, top = C.SX_LAND + j * C.GO, C.SX_LAND + (j + 1) * C.GO, LAND + (j + 1) * C.RISE
    S.box(xa, xb, C.F0, top, *C.SZ2, 'MI_T_tileDark', sides=('+y',)); S.box(xa, xb, C.F0, top, *C.SZ2, 'MI_T_concrete', sides=('-x', '+z'))
    G.box(xa, xb, top, top + 1.0, C.SZ2[1] + 0.01, C.SZ2[1] + 0.03, 'MI_T_glass', sides=('-z', '+z', '+y'))
# the well's guard on Floor 2 (north, west; east over flight 1's foot - flight 2 arrives at the rest)
w0, w1, wz0, wz1 = C.WELL
G.box(w0, w1, C.F2, C.F2 + 1.05, wz1 + 0.01, wz1 + 0.03, 'MI_T_glass', sides=('-z', '+z'))          # (its top: under the handrail)
G.box(w0 - 0.03, w0 - 0.01, C.F2, C.F2 + 1.05, wz0, wz1 + 0.03, 'MI_T_glass', sides=('-x', '+x', '+y'))
G.box(w1 + 0.01, w1 + 0.03, C.F2, C.F2 + 1.05, C.SZ1[0], wz1 + 0.01, 'MI_T_glass', sides=('-x', '+x', '+y'))
S.box(w0, w1, C.F2 + 1.05, C.F2 + 1.09, wz1 + 0.0, wz1 + 0.04, 'MI_T_steel')                                  # handrail
# the Floor 2 staff lobby: its walls to the shop (south, east), plaster inside
wall('x', C.ZK, XW_, C.XS0 + T / 2, C.F2, C.F2C, 'MI_T_white', 'MI_T_plaster', caps='1')
wall('z', C.XS0, C.ZK + T / 2, ZN_, C.F2, C.F2C, 'MI_T_plaster', 'MI_T_white')
# the standby rest room: a low dark ceiling (quiet, dim; the lamps hang under it)
S.box(C.XR + T / 2, C.XE - T / 2, 3.2, 3.22, C.ZC1 + T / 2, ZN_, DEEP, sides=('-y',))

# ---------------- the lift core ----------------
LIFTS = GS.core('crew_lifts', lambda u, y, v: (u, y, -3.12 + v), lambda du, dy, dv: (du, dy, dv),
                -5.62, -0.10, 2.70, 3.02, [(-5.47, -3.13), (-2.67, -0.33)], [-4.3, -1.5], True, True)

objs = [S.finish(), G.finish(), LIFTS]
for o in objs:
    print('CREW', o.name, len(o.data.polygons), 'faces', [m.name for m in o.data.materials])
    for x in bpy.context.selected_objects: x.select_set(False)
    o.select_set(True); bpy.context.view_layer.objects.active = o
    bpy.ops.export_scene.fbx(filepath=os.path.join(ANNEX, o.name + '.fbx'), use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')
LIFTS.location = (-C.LIFT_X1, -C.LIFT_Z, 0.0)
os.makedirs('F:/ADP-Export/crewarea', exist_ok=True)
for x in bpy.context.scene.objects: x.select_set(x.type == 'MESH')
bpy.ops.export_scene.gltf(filepath='F:/ADP-Export/crewarea/crew_section.glb', use_selection=True, export_format='GLB')
print('CREW done')
