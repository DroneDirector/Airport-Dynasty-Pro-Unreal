"""The terminal's one window-frame standard (owner 2026-12-05): every window in the new terminal sections is framed like
the upper (Floor 2) gate windows (Airline-Manager-Pro-Babylon/src/sections/terminal/shell.ts sideRun, in the game's
layout as F2-GATE-n/STRUCTURE-mullion): MI_T_mullion (off-white, slightly metallic), profile FW wide x FD deep,
floor-to-ceiling uprights about FSTEP apart (each run between openings split evenly), the same profile for the corner
posts, sill and head, crossbars only where a glass row joint needs one, the glass set GIN into every member.
Used by Art/TerminalAnnex/make_gap_rooms.py (the leaning Apron View Wall: its own lean, these numbers and bays()) and
by upright_run() for plain upright glass walls (Art/CrewArea/make_crew_section.py: the staff security screen).
No bpy here: the plan tools import make_gap_rooms outside Blender."""
FW, FD, FSTEP, GIN = 0.08, 0.14, 1.8, 0.015      # profile width, depth, bay, glass into the frame
MAT = 'MI_T_mullion'
GT = 0.02                                          # the glass's thickness (centred in the frame's depth)


def bays(ends, step=FSTEP):
    """the uprights' centre lines: each run between two neighbouring ends split evenly into bays of about `step`"""
    ends = sorted(ends); cols = []
    for p, q in zip(ends, ends[1:]):
        n = max(1, round((q - p) / step))
        cols += [p + (q - p) * k / n for k in range(n)]
    return cols + [ends[-1]]


def upright_run(S, G, along, at, s0, s1, y0, y1, openings=(), transoms=(), glass='MI_T_glass', walls=(True, True),
                floor=True, ceiling=True):
    """An upright glass wall in the plane z=at (along 'x') or x=at (along 'z'), from s0 to s1 (the faces it meets) and
    y0 (floor) to y1 (ceiling), framed by the standard: corner posts s0..s0+FW and s1-FW..s1 floor to ceiling, sill and
    head between them, a transom (centre line, FW high) at each y in `transoms` - an opening's head must be one of
    them - uprights about FSTEP apart, row by row between the rails. openings: (a, b) door bays from the floor to the
    lowest transom: kept clear (their jambs stand outside a..b, no sill, no glass); S takes the frame, G the panes.
    walls / floor / ceiling: a member's face that lies on that wall, floor or ceiling is left out (no face on a face).
    Returns the uprights' centre lines."""
    def box(P, sa, sb, ya, yb, da, db, m, sides):
        if along == 'x':
            P.box(sa, sb, ya, yb, at + da, at + db, m, sides=tuple({'-s': '-x', '+s': '+x', '-d': '-z', '+d': '+z'}.get(k, k) for k in sides))
        else:
            P.box(at + da, at + db, ya, yb, sa, sb, m, sides=tuple({'-s': '-z', '+s': '+z', '-d': '-x', '+d': '+x'}.get(k, k) for k in sides))
    h = FD / 2; dd = ('-d', '+d')
    opn = sorted(openings)
    rails = [y0 + FW / 2] + sorted(transoms) + [y1 - FW / 2]          # the rails' centre lines: sill, transoms, head
    ends = [s0 + FW / 2, s1 - FW / 2] + [e for a, b in opn for e in (a - FW / 2, b + FW / 2)]
    cols = bays(ends)
    in_opening = lambda s: any(a - 1e-6 < s < b + 1e-6 for a, b in opn)
    # the corner posts, floor to ceiling
    for sa, sb, wall_side, on in ((s0, s0 + FW, '-s', walls[0]), (s1 - FW, s1, '+s', walls[1])):
        sides = dd + tuple(k for k in ('-s', '+s') if not (k == wall_side and on))
        sides += tuple(k for k, on_ in (('-y', floor), ('+y', ceiling)) if not on_)
        box(S, sa, sb, y0, y1, -h, h, MAT, sides)
    # sill (broken at the openings), transoms and head, between the corner posts
    sill = [(s0 + FW, s1 - FW)]
    for a, b in opn:
        sill = [q for p in sill for q in ((p[0], min(p[1], a - FW)), (max(p[0], b + FW), p[1])) if q[1] - q[0] > 1e-4]
    for sa, sb in sill:
        box(S, sa, sb, y0, y0 + FW, -h, h, MAT, dd + ('+y',) + (() if floor else ('-y',)))
    for ty in sorted(transoms):
        box(S, s0 + FW, s1 - FW, ty - FW / 2, ty + FW / 2, -h, h, MAT, dd + ('-y', '+y'))
    box(S, s0 + FW, s1 - FW, y1 - FW, y1, -h, h, MAT, dd + ('-y',) + (() if ceiling else ('+y',)))
    # the uprights, row by row between the rails (the jambs of an opening reach the floor: no sill there)
    for i, cx in enumerate(cols):
        if i in (0, len(cols) - 1): continue
        jamb = any(abs(cx - (a - FW / 2)) < 1e-6 or abs(cx - (b + FW / 2)) < 1e-6 for a, b in opn)
        for r in range(len(rails) - 1):
            if r == 0 and in_opening(cx): continue
            ya = rails[r] + FW / 2; yb = rails[r + 1] - FW / 2
            low = r == 0 and jamb
            if low: ya = y0
            box(S, cx - FW / 2, cx + FW / 2, ya, yb, -h, h, MAT, dd + ('-s', '+s'))
    # the panes, set GIN into every member round them
    for r in range(len(rails) - 1):
        ya = rails[r] + FW / 2 - GIN; yb = rails[r + 1] - FW / 2 + GIN
        for ca, cb in zip(cols, cols[1:]):
            if r == 0 and in_opening((ca + cb) / 2): continue
            box(G, ca + FW / 2 - GIN, cb - FW / 2 + GIN, ya, yb, -GT / 2, GT / 2, glass, dd)
    return cols
