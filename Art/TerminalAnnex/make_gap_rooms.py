# To-do 405, step A: the shells of the terminal's gap rooms N1-N5 and N7 (owner-approved 2026-12-04), between each
# gate pod and its western neighbour (view bay or walk-out gate), from the walkway / baggage hall wall (z 68.1) to the
# airside. N6 is gate 13's swing lobby already (Art/TerminalEast/make_arrivals.py) and is not built here.
# Each room: the Floor 1 floor (terrazzo), plaster linings on the neighbours' walls and the back wall (nothing drawn into
# a gate), the Floor 2 slab to z 78 (a 4 m double-height void at the glass) with the spiral stair's well (r 3.3) and two
# lift shafts left open (stair, lifts and doors come in step B), the roof (12.0 like its neighbours, with the overhang),
# the Apron View Wall - frameless glass leaning out 7.5 deg, 4 rows, panes split evenly per room, glass fins and steel
# point fixings - and the side windows filling the lean's wedge at both ends, framed in steel.
# Plan metres (x east, y up, z north); one piece per room so each room can be swapped on its own.
#   F:/Tools/Blender-4.2/blender.exe -b --python Art/TerminalAnnex/make_gap_rooms.py
# The rooms' numbers (x0 = inner left face, x1 = inner right face) and the openings: GAPS / holes() below; the layout
# (lamps, nodes) in Tools/terminal_gaprooms_edit.py reads the same numbers from here (GAPS, holes).
import math, os, sys
try:
    import bpy, bmesh
except ImportError:
    bpy = None

GAPS = {'N1': (-165.62, -153.23), 'N2': (-85.07, -72.68), 'N3': (-4.52, 7.87), 'N4': (76.03, 88.42),
        'N5': (156.58, 168.97), 'N7': (323.48, 335.12)}
ZB, ZG, ZV = 68.1, 82.0, 78.0          # back wall face, the glass's foot, the F2 slab's void edge
F1CEIL, F2Y, F2CEIL, ROOF = 5.40, 6.0, 11.4, 12.0
LEAN = math.tan(math.radians(7.5))
LIN = 0.10                              # lining thickness
STAIR_R = 3.3


def holes(name):
    """('circle', cx, cz, r) and ('rect', x0, x1, z0, z1) for the stairwell and the two lift shafts (plan metres)."""
    x0, x1 = GAPS[name]; W = x1 - x0
    if name == 'N7':
        return [('circle', x0 + 3.5, ZB + 5.0, STAIR_R), ('rect', x1 - 2.8, x1 - 0.2, ZB + 0.3, ZB + 2.9),
                ('rect', x1 - 2.8, x1 - 0.2, ZB + 3.1, ZB + 5.7)]
    return [('circle', x0 + 3.75, ZB + 5.4, STAIR_R), ('rect', x1 - 5.6, x1 - 3.0, ZB + 0.3, ZB + 3.1),
            ('rect', x1 - 2.8, x1 - 0.2, ZB + 0.3, ZB + 3.1)]


def lean_z(y): return ZG + LEAN * y


if bpy is not None and __name__ == '__main__':
    HERE = os.path.dirname(os.path.abspath(__file__))
    bpy.ops.wm.read_factory_settings(use_empty=True)
    src = open(os.path.join(HERE, 'make_annex_west.py'), encoding='utf-8').read()
    exec(src[src.index('MATS = {}'):src.index("S = Piece('annex_west_solid')")])
    OUTW = {'-y': (0, 0, -1), '+y': (0, 0, 1), '-x': (1, 0, 0), '+x': (-1, 0, 0), '-z': (0, 1, 0), '+z': (0, -1, 0)}

    def qf(P, pts, m, way):                     # a face that must look `way` (plan side, as box sides)
        P.want.append((P.face(pts, m), OUTW[way]))

    def prism(P, quad, y0, y1, m_top, m_bot, edges):
        """quad: 4 (x, z) corners in order; edges: {edge index: (material, way)} for the side faces to draw."""
        if m_top: qf(P, [(x, y1, z) for x, z in quad], m_top, '+y')
        if m_bot: qf(P, [(x, y0, z) for x, z in reversed(quad)], m_bot, '-y')
        for i, (m, way) in edges.items():
            (ax, az), (bx, bz) = quad[i], quad[(i + 1) % 4]
            qf(P, [(ax, y0, az), (bx, y0, bz), (bx, y1, bz), (ax, y1, az)], m, way)

    def leaned(P, x0, x1, y0, y1, d0, d1, m, sides='all'):
        """a box leaning with the glass: z from lean_z(y) + d0 to + d1 (d < 0 inside)."""
        c = lambda i, j, k: (x1 if i else x0, y1 if j else y0, lean_z(y1 if j else y0) + (d1 if k else d0))
        F = {'-y': [c(0,0,0), c(1,0,0), c(1,0,1), c(0,0,1)], '+y': [c(0,1,0), c(0,1,1), c(1,1,1), c(1,1,0)],
             '-x': [c(0,0,0), c(0,0,1), c(0,1,1), c(0,1,0)], '+x': [c(1,0,0), c(1,1,0), c(1,1,1), c(1,0,1)],
             '-z': [c(0,0,0), c(0,1,0), c(1,1,0), c(1,0,0)], '+z': [c(0,0,1), c(1,0,1), c(1,1,1), c(0,1,1)]}
        for k, f in F.items():
            if sides == 'all' or k in sides: qf(P, f, m, k)

    def slab(P, name, xa, xb):
        """the F2 slab xa..xb, z ZB..ZV, y F1CEIL..F2Y, with the holes cut by strips (circle by chords)."""
        H = holes(name); circ = [h for h in H if h[0] == 'circle'][0]; rects = [h for h in H if h[0] == 'rect']
        _, cx, cz, r = circ; NSEG = 24
        xs = {xa, xb}
        for k in range(NSEG + 1): xs.add(cx + r * math.cos(math.pi * k / NSEG))
        for h in rects: xs.update((h[1], h[2]))
        xs = sorted(x for x in xs if xa <= x <= xb)
        half = lambda x: math.sqrt(max(0.0, r * r - (x - cx) ** 2))
        for a, b in zip(xs, xs[1:]):
            if b - a < 1e-4: continue
            m = 0.5 * (a + b); cuts = []           # (lo_a, lo_b, hi_a, hi_b)
            if cx - r < m < cx + r: cuts.append((cz - half(a), cz - half(b), cz + half(a), cz + half(b), 'c'))
            for h in rects:
                if h[1] < m < h[2]: cuts.append((h[3], h[3], h[4], h[4], 'r'))
            cuts.sort(key=lambda c: c[0] + c[1])
            lo = (ZB, ZB, None)
            for c in cuts + [(ZV, ZV, ZV, ZV, 'end')]:
                q = [(a, lo[0]), (b, lo[1]), (b, c[1]), (a, c[0])]
                ed = {}
                if lo[2] is not None: ed[0] = ('MI_T_concrete' if lo[2] == 'r' else 'MI_T_offwhite', '-z')
                ed[2] = ('MI_T_steel', '+z') if c[4] == 'end' else ('MI_T_concrete' if c[4] == 'r' else 'MI_T_offwhite', '+z')
                prism(P, q, F1CEIL, F2Y, 'M_WoodFloor', 'MI_T_offwhite', ed)
                if c[4] == 'end': break
                lo = (c[2], c[3], c[4])
        for h in rects:                             # the lift shafts' x sides
            _, hx0, hx1, hz0, hz1 = h
            if hx0 > xa: qf(P, [(hx0, F1CEIL, hz0), (hx0, F1CEIL, hz1), (hx0, F2Y, hz1), (hx0, F2Y, hz0)], 'MI_T_concrete', '+x')
            if hx1 < xb: qf(P, [(hx1, F1CEIL, hz0), (hx1, F2Y, hz0), (hx1, F2Y, hz1), (hx1, F1CEIL, hz1)], 'MI_T_concrete', '-x')

    def room(name):
        x0, x1 = GAPS[name]; W = x1 - x0
        S = Piece('gap_%s_solid' % name.lower()); G = Piece('gap_%s_glass' % name.lower())
        a, b = x0 + LIN, x1 - LIN                                   # between the linings
        # F1 floor: concrete bed and terrazzo (its south edge under the glass sill)
        S.box(x0, x1, -0.3, 0.0, ZB, ZG + 0.15, 'MI_T_concrete', sides=('+z',))
        S.box(x0, x1, 0.0, 0.012, ZB, ZG + 0.15, 'MI_T_terrazzo', sides=('+y', '+z'))
        # linings on the neighbours' walls (only the room side and the glass-side end)
        S.box(x0, a, 0.012, F2CEIL, ZB, ZG, 'MI_T_plaster', sides=('+x', '+z'))
        S.box(b, x1, 0.012, F2CEIL, ZB, ZG, 'MI_T_plaster', sides=('-x', '+z'))
        # the back wall's lining, both floors (the slab's edge sits against it between)
        S.box(a, b, 0.012, F1CEIL, ZB, ZB + LIN, 'MI_T_plaster', sides=('+z',))
        S.box(a, b, F2Y, F2CEIL, ZB, ZB + LIN, 'MI_T_plaster', sides=('+z',))
        # Floor 2: the slab with the stairwell and the lift shafts open
        slab(S, name, a, b)
        S.box(a, b, F2Y - 0.15, F2Y, ZV, ZV + 0.012, 'MI_T_steel', sides=('+y', '+z'))      # the void's fascia lip
        # its guard: 1.1 m glass balustrade with a steel handrail (the void's edge is never open)
        G.box(a, b, F2Y, F2Y + 1.02, ZV - 0.05, ZV - 0.03, 'MI_T_glass', sides=('-z', '+z', '+y'))
        S.box(a, b, F2Y + 1.02, F2Y + 1.10, ZV - 0.08, ZV, 'MI_T_steel', sides=('-y', '+y', '-z', '+z'))
        # the roof: soffit, the flat top, the overhang with its white fascia
        S.box(x0, x1, F2CEIL, ROOF, ZB, ZG, 'MI_T_offwhite', sides=('-y',))
        S.box(x0, x1, ROOF - 0.002, ROOF, ZB, ZG, 'MI_T_roofZinc', sides=('+y',))
        S.box(x0, x1, F2CEIL, ROOF, ZG, ZG + 1.75, 'MI_T_white', sides=('-y', '+z', '-x', '+x'))
        S.box(x0, x1, ROOF - 0.002, ROOF, ZG, ZG + 1.75, 'MI_T_roofZinc', sides=('+y',))
        # the Apron View Wall: 4 rows from the sill (0.10) to the head (11.30), panes even per room, 6 mm joints
        gy0, gy1 = 0.10, F2CEIL - 0.10; RH = (gy1 - gy0) / 4
        ga, gb = x0 + 0.06, x1 - 0.06
        NX = max(4, round((gb - ga) / 1.55)); PW = (gb - ga) / NX
        S.box(x0, x1, 0.012, gy0, ZG - 0.06, ZG + 0.10, 'MI_T_steel', sides=('+y', '-z', '+z'))  # sill
        leaned(S, x0, x1, gy1, F2CEIL, -0.06, 0.10, 'MI_T_steel', sides=('-y', '-z', '+z'))              # head
        for r_ in range(4):
            for c_ in range(NX):
                leaned(G, ga + c_ * PW + 0.003, ga + (c_ + 1) * PW - 0.003, gy0 + r_ * RH + 0.003, gy0 + (r_ + 1) * RH - 0.003,
                       0.0, 0.02, 'MI_T_glassOuter')
        for c_ in range(1, NX):                                      # glass fins behind each vertical joint
            fx = ga + c_ * PW
            leaned(G, fx - 0.01, fx + 0.01, gy0 + 0.02, gy1 - 0.02, -0.30, -0.002, 'MI_T_glass')
        for r_ in range(5):                                          # point fixings (spiders' bolts) on every joint
            for c_ in range(NX + 1):
                fy = min(max(gy0 + r_ * RH, gy0 + 0.04), gy1 - 0.04); fx = min(max(ga + c_ * PW, ga + 0.04), gb - 0.04)
                leaned(S, fx - 0.035, fx + 0.035, fy - 0.035, fy + 0.035, -0.05, 0.035, 'MI_T_chrome')
        # the side windows: the lean's wedge at both ends (z ZG .. lean, from the lining's end), transoms on the rows, the
        # corner post along the lean
        for sx, (wa, wb), inward in ((x0, (x0 + 0.02, x0 + 0.04), '+x'), (x1, (x1 - 0.04, x1 - 0.02), '-x')):
            pa, pb = (x0, x0 + 0.06) if sx == x0 else (x1 - 0.06, x1)
            leaned(S, pa, pb, gy0, gy1, 0.0, 0.10, 'MI_T_steel', sides=('-z', '+z', '-x', '+x'))    # corner post
            for r_ in range(4):
                ya, yb = gy0 + r_ * RH + 0.03, gy0 + (r_ + 1) * RH - 0.03
                for wx, way in ((wa, '-x'), (wb, '+x')):
                    pts = [(wx, ya, ZG), (wx, ya, lean_z(ya)), (wx, yb, lean_z(yb)), (wx, yb, ZG)]
                    if way == '+x': pts = pts[::-1]
                    qf(G, pts, 'MI_T_glassOuter', way)
                if r_:
                    ty = gy0 + r_ * RH
                    S.box(pa, pb, ty - 0.03, ty + 0.03, ZG, lean_z(ty - 0.03), 'MI_T_steel', sides=('-y', '+y', '-x', '+x'))
        return S.finish(), G.finish()

    objs = []
    for nm in GAPS: objs += room(nm)
    for o in objs:
        print('GAP', o.name, len(o.data.polygons), 'faces', [m.name for m in o.data.materials])
        for x in bpy.context.selected_objects: x.select_set(False)
        o.select_set(True); bpy.context.view_layer.objects.active = o
        bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, o.name + '.fbx'), use_selection=True, object_types={'MESH'},
                                 apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')
    for x in bpy.context.selected_objects: x.select_set(False)
    for o in objs: o.select_set(True)
    bpy.ops.export_scene.gltf(filepath='F:/ADP-Export/gaprooms/gap_rooms.glb', use_selection=True, export_format='GLB')
    print('GAP done')
