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
# the window frames: the upper gate windows' (shell.ts sideRun: 0.08 x 0.14 MI_T_mullion, bays split evenly ~1.8 m)
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from winframe import FW, FD, FSTEP, GIN, bays      # the shared frame standard (winframe.py): width, depth, bay, glass into the frame
FD0 = -0.06; FD1 = round(FD0 + FD, 4)               # the frames' depth from the glass's outer face in / out
STAIR_R = 3.3


def holes(name):
    """('circle', cx, cz, r) and ('rect', x0, x1, z0, z1) for the stairwell and the two lift shafts (plan metres)."""
    x0, x1 = GAPS[name]; W = x1 - x0
    # (2026-12-05: N1-N5's lifts moved from the back wall to the east wall like N7's, one behind the other, so the Floor 2
    #  doorway from the gate walkway opens between the stair and the lifts - before, the pair along the back wall left
    #  0.5 m past the stairwell and Floor 2 had no way in: the walk-out gates 5, 6, 7, 10 and 12 had no passenger route)
    lifts = [('rect', x1 - 2.8, x1 - 0.2, ZB + 0.3, ZB + 2.9), ('rect', x1 - 2.8, x1 - 0.2, ZB + 3.1, ZB + 5.7)]
    if name == 'N7':
        return [('circle', x0 + 3.5, ZB + 5.0, STAIR_R)] + lifts
    return [('circle', x0 + 3.75, ZB + 5.4, STAIR_R)] + lifts


def lean_z(y): return ZG + LEAN * y


# step B3 (to-do 405): the doors - one table for the shells here, the layout (Tools/terminal_gaprooms_edit.py) and the
# plan (Tools/terminal_gaprooms_plan.py). Each: (wall, centre along that wall, width, height, floor y, plan type, the room
# on the other side, floor). 'L' the left wall (x0): the big glass sliding pair into the walk-out gate, between the stair's
# foot and the glass; 'B' the back wall (ZB): the crew's badge door into the baggage hall (N7 Floor 2: the passengers' way
# in from the gate walkway, then down the spiral stair or the lifts to the bus gate); 'A' the Apron View Wall (N7: the bus
# gate's glass pair to the apron); 'R' the right wall (x1): the crew's badge door into the ramp services room next door
# (RAMP_NEXT; its wall pieces are split from ramps 9, 13 and 15/16's in Tools/terminal_gaprooms_edit.py and cut in
# Data/terminal-cuts.json, the wall drawn again round the door here).
BIG_Z, BIG_W, BIG_H = 79.5, 3.6, 3.0
RAMP_NEXT = {'N1': 'F1-RAMP-11', 'N2': 'F1-RAMP-1', 'N3': 'F1-RAMP-2', 'N4': 'F1-RAMP-3', 'N5': 'F1-RAMP-4', 'N7': 'F1-RAMP-14'}
RAMP_Z = 75.6           # the ramp doors' centre: clear of the lifts (to z 71.2 / 73.8) and N7's seats (from z 77.5)
RAMP_WALL = 0.23        # the ramp's wall: white slab x1..+0.08, its concrete lining +0.11..+0.23 (the ramp's face)
STAIRHOLE = (-44.3, -41.5, 69.5, 80.5)      # gate 5's old stair hole in the F2 slab (x0, x1, z0, z1; gates 6/7 +80.55 each)
LEFT_GATE = {'N1': 'F1-GATE-10', 'N2': 'F1-GATE-12', 'N3': 'F1-GATE-5', 'N4': 'F1-GATE-6', 'N5': 'F1-GATE-7'}
GATE_WALL = 0.11        # the gate's own wall: its plaster face 0.11 m west of x0 (Data/terminal-cuts.json takes it out)


def glass_cols(name):
    x0, x1 = GAPS[name]; ga, gb = x0 + 0.06, x1 - 0.06
    NX = max(4, round((gb - ga) / 1.55)); return ga, gb, NX, (gb - ga) / NX


def apron_bay(name):
    """N7's door bay in the bottom row of the Apron View Wall: panes 2 and 3 (columns c0..c1-1), x from .. to"""
    if name != 'N7': return None
    ga, gb, NX, PW = glass_cols(name); return (2, 4, ga + 2 * PW, ga + 4 * PW)


def doors(name):
    x0, x1 = GAPS[name]; out = []
    if name in LEFT_GATE: out.append(('L', BIG_Z, BIG_W, BIG_H, 0.0, 'slide', LEFT_GATE[name], 1))
    out.append(('B', 330.9 if name == 'N7' else x0 + 2.0, 1.2, 2.25, 0.0, 'secure', 'F1-BAGHALL', 1))
    if name == 'N7':
        out.append(('B', 331.25, 1.8, 2.5, F2Y, 'slide', 'F2-WALK', 2))
        b = apron_bay(name); out.append(('A', (b[2] + b[3]) / 2, 2.4, 2.7, 0.0, 'slide', 'APRON', 1))
    out.append(('R', RAMP_Z, 1.2, 2.25, 0.0, 'secure', RAMP_NEXT[name], 1))      # (last: the other doors keep their ids)
    if name != 'N7':    # (2026-12-05) the passengers' way in from the gate walkway, as N7's: down the stair or the lifts to
        out.append(('B', round(x1 - 4.1, 2), 1.8, 2.5, F2Y, 'slide', 'F2-WALK', 2))     # the walk-out gate (id ...-4)
    return out


def opening(d):
    """the hole a door's frame fills: its posts stand 0.1 wide outside the leaves, its head 0.14 over them"""
    return d[1] - d[2] / 2 - 0.1, d[1] + d[2] / 2 + 0.1, d[4] + d[3] + 0.14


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
        D = doors(name); DL = [d for d in D if d[0] == 'L']
        if DL:
            # the big door into the walk-out gate: the lining round its opening, the gate's own face drawn again round it
            # (that wall's faces are cut out of the gate's piece, Data/terminal-cuts.json), the reveal through the wall
            za, zb, hh = opening(DL[0]); xg = x0 - GATE_WALL
            for p, q in ((ZB, za), (zb, ZG)): S.box(x0, a, 0.012, F2CEIL, p, q, 'MI_T_plaster', sides=('+x',))
            S.box(x0, a, hh, F2CEIL, za, zb, 'MI_T_plaster', sides=('+x',))
            S.box(x0, a, 0.012, F2CEIL, ZB, ZG, 'MI_T_plaster', sides=('+z',))
            for p, q in ((68.0, za), (zb, 82.0)): S.box(xg, x0, 0.0, F1CEIL, p, q, 'MI_T_plaster', sides=('-x',))
            S.box(xg, x0, hh, F1CEIL, za, zb, 'MI_T_plaster', sides=('-x',))
            S.box(xg, x0, 0.0, 6.0, 68.0, 82.0, 'MI_T_white', sides=('+z',))              # the wall's end at the glass
            qf(S, [(xg, 0.0, za), (a, 0.0, za), (a, hh, za), (xg, hh, za)], 'MI_T_plaster', '+z')
            qf(S, [(xg, 0.0, zb), (xg, hh, zb), (a, hh, zb), (a, 0.0, zb)], 'MI_T_plaster', '-z')
            qf(S, [(xg, hh, za), (a, hh, za), (a, hh, zb), (xg, hh, zb)], 'MI_T_plaster', '-y')
            S.box(xg, x0, 0.0, 0.012, za, zb, 'MI_T_terrazzo', sides=('+y',))             # the threshold
        else:
            S.box(x0, a, 0.012, F2CEIL, ZB, ZG, 'MI_T_plaster', sides=('+x', '+z'))
        DR = [d for d in D if d[0] == 'R']
        if DR:
            # the badge door into ramp services: the lining round its opening; the ramp's own wall (white slab, concrete
            # lining - their faces cut out of the ramp's pieces, Data/terminal-cuts.json) drawn again round it on the
            # ramp's side, the reveal through both, the threshold
            za, zb, hh = opening(DR[0]); xr = x1 + RAMP_WALL
            for p, q in ((ZB, za), (zb, ZG)): S.box(b, x1, 0.012, F2CEIL, p, q, 'MI_T_plaster', sides=('-x',))
            S.box(b, x1, hh, F2CEIL, za, zb, 'MI_T_plaster', sides=('-x',))
            S.box(b, x1, 0.012, F2CEIL, ZB, ZG, 'MI_T_plaster', sides=('+z',))
            for p, q in ((68.0, za), (zb, 82.0)): S.box(x1 + 0.11, xr, 0.0, F1CEIL, p, q, 'MI_T_concrete', sides=('+x',))
            S.box(x1 + 0.11, xr, hh, F1CEIL, za, zb, 'MI_T_concrete', sides=('+x',))
            S.box(x1 + 0.11, xr, 0.0, F1CEIL, 68.0, 82.0, 'MI_T_concrete', sides=('+y',))
            S.box(x1, x1 + 0.08, F1CEIL, 6.0, 68.0, 82.0, 'MI_T_white2', sides=('+x', '+y'))   # the slab over the lining
            S.box(x1, x1 + 0.08, 0.0, 6.0, 68.0, 82.0, 'MI_T_white2', sides=('+z',))           # its end at the glass
            qf(S, [(b, 0.0, za), (xr, 0.0, za), (xr, hh, za), (b, hh, za)], 'MI_T_plaster', '+z')
            qf(S, [(b, 0.0, zb), (b, hh, zb), (xr, hh, zb), (xr, 0.0, zb)], 'MI_T_plaster', '-z')
            qf(S, [(b, hh, za), (xr, hh, za), (xr, hh, zb), (b, hh, zb)], 'MI_T_plaster', '-y')
            S.box(x1, xr, 0.0, 0.012, za, zb, 'MI_T_terrazzo', sides=('+y',))             # the threshold
        else:
            S.box(b, x1, 0.012, F2CEIL, ZB, ZG, 'MI_T_plaster', sides=('-x', '+z'))
        # the back wall's lining, both floors (the slab's edge sits against it between), both its faces, round its doors
        def back(y0, y1, fl):
            xs = a
            for xa, xb, top in sorted(opening(d) for d in D if d[0] == 'B' and d[7] == fl) + [(b, b, None)]:
                if xa - xs > 1e-4: S.box(xs, xa, y0, y1, ZB, ZB + LIN, 'MI_T_plaster', sides=('+z', '-z'))
                if top is None: break
                S.box(xa, xb, top, y1, ZB, ZB + LIN, 'MI_T_plaster', sides=('+z', '-z'))
                qf(S, [(xa, y0, ZB), (xa, y0, ZB + LIN), (xa, top, ZB + LIN), (xa, top, ZB)], 'MI_T_plaster', '+x')
                qf(S, [(xb, y0, ZB), (xb, top, ZB), (xb, top, ZB + LIN), (xb, y0, ZB + LIN)], 'MI_T_plaster', '-x')
                qf(S, [(xa, top, ZB), (xb, top, ZB), (xb, top, ZB + LIN), (xa, top, ZB + LIN)], 'MI_T_plaster', '-y')
                xs = xb
        back(0.012, F1CEIL, 1)
        back(F2Y, F2CEIL, 2)
        # Floor 2: the slab with the stairwell and the lift shafts open
        slab(S, name, a, b)
        S.box(a, b, F2Y - 0.15, F2Y, ZV, ZV + 0.012, 'MI_T_steel', sides=('+y', '+z'))      # the void's fascia lip
        # its guard: 1.1 m glass balustrade with a steel handrail (the void's edge is never open)
        G.box(a, b, F2Y, F2Y + 1.02, ZV - 0.05, ZV - 0.03, 'MI_T_glass', sides=('-z', '+z'))   # (its top inside the rail's shoe: no face there, it fought the rail's underside)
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
        BAY = apron_bay(name); DA = [d for d in D if d[0] == 'A']
        sills = [(x0, x1)]
        if DA: oa, ob, oh = opening(DA[0]); sills = [(x0, oa), (ob, x1)]
        for p, q in sills: S.box(p, q, 0.012, gy0, ZG + FD0, ZG + FD1 + LEAN * gy0, 'MI_T_mullion', sides=('+y', '-z', '+z', '-x', '+x'))  # sill
        if BAY:
            # N7's apron doors stand upright in the bottom row (the wall leans 7.5 degrees out): the bay's fixed glass beside
            # the frame, its steel head and the plate up to the leaning row above, the glass wedges at its two sides
            c0, c1, ba, bb = BAY; ty = gy0 + RH
            for p, q in ((ba + 0.012, oa), (ob, bb - 0.012)):
                G.box(p, q, gy0 + 0.003, oh, ZG - 0.01, ZG + 0.01, 'MI_T_glassOuter')
            S.box(ba + 0.012, bb - 0.012, oh, ty - 0.03, ZG - 0.06, ZG + 0.06, 'MI_T_steel')
            S.box(ba + 0.012, bb - 0.012, ty - 0.03, ty, ZG - 0.06, lean_z(ty) + 0.02, 'MI_T_steel', sides=('-y', '+y', '-z', '+z'))
            for wx, way in ((ba + 0.012, '+x'), (bb - 0.012, '-x')):
                pts = [(wx, gy0 + 0.003, ZG + 0.01), (wx, gy0 + 0.003, lean_z(gy0)), (wx, ty - 0.03, lean_z(ty - 0.03)), (wx, ty - 0.03, ZG + 0.01)]
                qf(G, pts, 'MI_T_glassOuter', way); qf(G, pts[::-1], 'MI_T_glassOuter', '-x' if way == '+x' else '+x')
        # (2026-12-05, owner: "the same kind of window frames as on the upper gate windows") the frames are the gate
        # windows' own (the terminal's glass walls, Airline-Manager-Pro-Babylon/src/sections/terminal/shell.ts sideRun,
        # in the game's layout as F2-GATE-n/STRUCTURE-mullion): MI_T_mullion, 0.08 wide, 0.14 deep round the glass, each
        # run between openings split evenly into bays of about 1.8 m. Here they lean with the glass; a transom of the same
        # profile on each of the 4 rows' joints holds the panes (the walls are double height). The glass sits 15 mm into
        # every frame member (no gap, no face on a face).
        leaned(S, x0, x1, gy1, F2CEIL, FD0, FD1, 'MI_T_mullion', sides=('-y', '-z', '+z'))              # head
        ends = [x0 + FW / 2, x1 - FW / 2] + ([BAY[2], BAY[3]] if BAY else [])
        cols = bays(ends)
        rows = [gy0 + r_ * RH for r_ in range(5)]
        in_bay = lambda x: BAY is not None and BAY[2] - 0.01 < x < BAY[3] + 0.01
        for ty in rows[1:4]:                                          # transoms: between the corner posts
            leaned(S, x0 + FW, x1 - FW, ty - FW / 2, ty + FW / 2, FD0, FD1, 'MI_T_mullion', sides=('-y', '+y', '-z', '+z'))
        for i, cx in enumerate(cols):                                 # mullions, row by row between the rails
            if i in (0, len(cols) - 1): continue                      # (the corner posts below)
            for r_ in range(4):
                if r_ == 0 and BAY and BAY[2] + 0.01 < cx < BAY[3] - 0.01: continue     # (none through the door)
                ya = rows[r_] + (FW / 2 if r_ else 0.0); yb = rows[r_ + 1] - (FW / 2 if r_ < 3 else 0.0)
                leaned(S, cx - FW / 2, cx + FW / 2, ya, yb, FD0, FD1, 'MI_T_mullion', sides=('-x', '+x', '-z', '+z'))
        for r_ in range(4):                                           # the panes, set into the frames
            ya = rows[r_] + (FW / 2 if r_ else 0.0) - GIN; yb = rows[r_ + 1] - (FW / 2 if r_ < 3 else 0.0) + GIN
            for ca, cb in zip(cols, cols[1:]):
                if r_ == 0 and in_bay((ca + cb) / 2): continue
                leaned(G, ca + FW / 2 - GIN, cb - FW / 2 + GIN, ya, yb, 0.0, 0.02, 'MI_T_glassOuter', sides=('-z', '+z'))
        # the side windows: the lean's wedge at both ends (z ZG .. lean, from the lining's end), the corner post along the
        # lean and a transom on each row's joint, all the same profile
        for sx, (wa, wb) in ((x0, (x0 + 0.03, x0 + 0.05)), (x1, (x1 - 0.05, x1 - 0.03))):
            pa, pb = (x0, x0 + FW) if sx == x0 else (x1 - FW, x1)
            leaned(S, pa, pb, gy0, gy1, FD0, FD1, 'MI_T_mullion', sides=('-z', '+z', '-x', '+x'))    # corner post
            for r_ in range(4):
                ya = rows[r_] + (FW / 2 if r_ else 0.0) - GIN; yb = rows[r_ + 1] - (FW / 2 if r_ < 3 else 0.0) + GIN
                for wx, way in ((wa, '-x'), (wb, '+x')):
                    pts = [(wx, ya, ZG), (wx, ya, lean_z(ya) + FD0 + GIN), (wx, yb, lean_z(yb) + FD0 + GIN), (wx, yb, ZG)]
                    if way == '+x': pts = pts[::-1]
                    qf(G, pts, 'MI_T_glassOuter', way)
                if r_:
                    ty = rows[r_]; ya_, yb_ = ty - FW / 2, ty + FW / 2
                    za, zb = lean_z(ya_) + FD0, lean_z(yb_) + FD0          # its far end on the post's inner face
                    for way, pts in (('-y', [(pa, ya_, ZG), (pb, ya_, ZG), (pb, ya_, za), (pa, ya_, za)]),
                                     ('+y', [(pa, yb_, ZG), (pa, yb_, zb), (pb, yb_, zb), (pb, yb_, ZG)]),
                                     ('-x', [(pa, ya_, ZG), (pa, ya_, za), (pa, yb_, zb), (pa, yb_, ZG)]),
                                     ('+x', [(pb, ya_, ZG), (pb, yb_, ZG), (pb, yb_, zb), (pb, ya_, za)]),
                                     ('-z', [(pa, ya_, ZG), (pa, yb_, ZG), (pb, yb_, ZG), (pb, ya_, ZG)])):
                        qf(S, pts, 'MI_T_mullion', way)
        return S.finish(), G.finish()

    def stairhole_patch():
        """the old gate stairs' F2 slab holes closed (S-G1..S-G3 out, to-do 405): the oak floor at the slab's 6.008, the
        F1 ceiling's off-white at 5.36, gate 5's hole exactly (STAIRHOLE); the layout lays it at gates 5-7, 10, 12"""
        P = Piece('f2_stairhole_patch'); hx0, hx1, hz0, hz1 = STAIRHOLE
        P.box(hx0, hx1, 5.36, 6.008, hz0, hz1, 'M_WoodFloor', sides=('+y',))
        P.box(hx0, hx1, 5.36, 6.008, hz0, hz1, 'MI_T_offwhite', sides=('-y',))
        return P.finish()

    objs = [stairhole_patch()]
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
