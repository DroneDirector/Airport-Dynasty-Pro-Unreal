"""To-do 406 step C3: the crew lounge, kitchen, briefing room and standby rest room furniture, own models (Blender 4.2):
  F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/make_crew_rooms.py
Same parts kit and rules as make_crew_furniture.py (C2; its helpers are shared): each model -> Art/TerminalAnnex/<name>.fbx
(Tools/import_annex.py -> /Game/Terminal/Meshes, Nanite on except *glass*), all side by side in
F:/ADP-Export/crewarea/crew_rooms.glb for Tools/find_zfight.py + find_gaps.py.  Frames: origin on the floor (or on the wall
face / at the pivot), front -y, z up, metres.  Moving parts (their pivot at the origin): crew_recliner_back (hinge across
the seat's back edge), crew_recliner_footrest (hinge across the seat's front edge), crew_pod_curtain (its rail's west end;
modelled drawn open, bunched - scale x up to 5.4 to close it), crew_pod_lamp (on the pod's end wall)."""
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'make_crew_furniture.py'), encoding='utf-8').read()
exec(_src[:_src.index('# ---------------------------------------------------------------- lockers')])
COL.update({'MI_T_fabricTeal': (0.08, 0.25, 0.27), 'MI_T_fabricRust': (0.5, 0.2, 0.1), 'MI_T_fabricBlue': (0.1, 0.15, 0.3),
            'MI_T_leather': (0.35, 0.2, 0.1), 'MI_T_walnut': (0.25, 0.15, 0.08), 'MI_T_plant': (0.1, 0.3, 0.08),
            'MI_T_soil': (0.12, 0.08, 0.05), 'MI_T_trunk': (0.3, 0.2, 0.1), 'MI_T_concrete': (0.5, 0.5, 0.5),
            'MI_T_l_FFC870': (1.0, 0.8, 0.45), 'MI_T_l_FFF4D8': (1.0, 0.96, 0.85), 'MI_T_porcelain': (0.9, 0.9, 0.88)})
CHK_NAME = 'crew_rooms.glb'


def feet(xs, ys, r=0.018, h=0.105, m='MI_T_dark'):
    for x in xs:
        for y in ys: cyl((x, y, 0.0), (x, y, h), r, m, 16, r2=r * 0.8)


def handle(x, y, z0, z1, along='z'):
    """a bar pull, 12 mm, on two stand-offs into the door face at y"""
    if along == 'z':
        cyl((x, y - 0.032, z0), (x, y - 0.032, z1), 0.006, 'MI_T_steel', 12)
        for z in (z0 + 0.015, z1 - 0.015): cyl((x, y + 0.002, z), (x, y - 0.034, z), 0.004, 'MI_T_steel', 10)
    else:
        cyl((z0, y - 0.032, x), (z1, y - 0.032, x), 0.006, 'MI_T_steel', 12)
        for z in (z0 + 0.015, z1 - 0.015): cyl((z, y + 0.002, x), (z, y - 0.034, x), 0.004, 'MI_T_steel', 10)


# ================================================================ LOUNGE
# table: oak top 30 mm on a steel column and a cross base with glides
box(-0.40, 0.40, -0.40, 0.40, 0.72, 0.75, 'MI_T_oak', 0.006, 3)
box(-0.20, 0.20, -0.20, 0.20, 0.705, 0.722, 'MI_T_dark', 0.003)
cyl((0, 0, 0.03), (0, 0, 0.708), 0.04, 'MI_T_dark', 24)
for a in (0, 90):
    box(-0.33, 0.33, -0.035, 0.035, 0.010, 0.040, 'MI_T_dark', 0.005, rot=((0, 0, 1), a, (0, 0, 0)))
for x, y in ((0.31, 0), (-0.31, 0), (0, 0.31), (0, -0.31)): cyl((x, y, 0.0), (x, y, 0.012), 0.02, 'MI_T_rubber', 16)
finish('crew_lounge_table')

# chair: oak frame, tapered legs, stretchers, upholstered seat + back
for x in (-0.2, 0.2):
    cyl((x, -0.2, 0.0), (x, -0.2, 0.41), 0.016, 'MI_T_oak', 16, r2=0.02)
    cyl((x, 0.2, 0.0), (x, 0.2, 0.41), 0.016, 'MI_T_oak', 16, r2=0.02)
    cyl((x, 0.2, 0.40), (x, 0.235, 0.86), 0.016, 'MI_T_oak', 16)
    cyl((x, -0.2, 0.16), (x, 0.2, 0.16), 0.009, 'MI_T_oak', 12)
cyl((-0.2, 0.2, 0.16), (0.2, 0.2, 0.16), 0.009, 'MI_T_oak', 12)
box(-0.225, 0.225, -0.225, 0.225, 0.40, 0.44, 'MI_T_oak', 0.004)
box(-0.23, 0.23, -0.24, 0.215, 0.435, 0.48, 'MI_T_fabricTeal', 0.018, 4)
box(-0.215, 0.215, 0.205, 0.255, 0.58, 0.85, 'MI_T_fabricTeal', 0.018, 4)
box(-0.19, 0.19, 0.218, 0.232, 0.42, 0.59, 'MI_T_oak', 0.003)
finish('crew_lounge_chair')

# sectional sofa: modules 0.796 wide on black steel feet, a corner, two arms; cushions are their own parts
SD, SB = 0.95, 0.20
box(-0.398, 0.398, -SD, 0.0, 0.10, 0.30, 'MI_T_fabricGrey', 0.02, 3)
box(-0.398, 0.398, -SB, 0.0, 0.29, 0.62, 'MI_T_fabricGrey', 0.03, 3)
feet((-0.34, 0.34), (-SD + 0.06, -0.06))
finish('crew_sofa_module')
box(-0.475, 0.475, -SD, 0.0, 0.10, 0.30, 'MI_T_fabricGrey', 0.02, 3)
box(-0.475, 0.475, -SB, 0.0, 0.29, 0.62, 'MI_T_fabricGrey', 0.03, 3)
box(0.475 - SB, 0.475, -SD, -SB + 0.01, 0.29, 0.62, 'MI_T_fabricGrey', 0.03, 3)
feet((-0.42, 0.42), (-SD + 0.06, -0.06))
finish('crew_sofa_corner')
box(-0.099, 0.099, -SD, 0.0, 0.10, 0.60, 'MI_T_fabricGrey', 0.04, 4)
cyl((0.0, -SD + 0.02, 0.60), (0.0, -0.02, 0.60), 0.06, 'MI_T_fabricGrey', 24)
ball((0.0, -SD + 0.02, 0.60), 0.06, 'MI_T_fabricGrey', 16); ball((0.0, -0.02, 0.60), 0.06, 'MI_T_fabricGrey', 16)
feet((0.0,), (-SD + 0.06, -0.06))
finish('crew_sofa_arm')
box(-0.392, 0.392, -0.37, 0.37, 0.0, 0.16, 'MI_T_fabricGrey', 0.04, 4)
cyl((-0.39, -0.372, 0.08), (0.39, -0.372, 0.08), 0.006, 'MI_T_dark', 12)           # piping along the front
finish('crew_sofa_seat_cushion')
box(-0.39, 0.39, -0.09, 0.09, 0.0, 0.48, 'MI_T_fabricGrey', 0.05, 4, rot=((1, 0, 0), -10, (0, 0, 0)))
finish('crew_sofa_back_cushion')
box(-0.22, 0.22, -0.06, 0.06, 0.0, 0.42, 'MI_T_fabricRust', 0.05, 4, rot=((1, 0, 0), -14, (0, 0, 0)))
finish('crew_sofa_throw')


def screen(name, w, h, d=0.035):
    """wall display: VESA plate into the wall (y 0), the panel 55 mm off it, a thin bezel, the glass 1.5 mm proud"""
    box(-0.20, 0.20, -0.012, 0.002, -0.15, 0.15, 'MI_T_dark', 0.003)
    for x in (-0.15, 0.15): box(x - 0.02, x + 0.02, -0.058, -0.010, -0.18, 0.18, 'MI_T_steel', 0.003)
    box(-w / 2, w / 2, -0.055 - d, -0.055, -h / 2, h / 2, 'MI_T_dark', 0.004, 3)
    box(-w / 2 + 0.012, w / 2 - 0.012, -0.0565 - d, -0.054 - d, -h / 2 + 0.012, h / 2 - 0.012, 'MI_T_screenBlack', 0.0)
    box(-0.03, 0.03, -0.059 - d, -0.055 - d, -h / 2 - 0.002, -h / 2 + 0.008, 'MI_T_chrome', 0.001)
    finish(name)


screen('crew_tv', 1.44, 0.81)
# TV console under it: oak box, two push doors with a reveal, steel legs
con = box(-0.90, 0.90, -0.42, 0.0, 0.16, 0.58, 'MI_T_oak', 0.004, 2)
cut(con, [(-0.888, 0.888, -0.43, -0.412, 0.175, 0.565)])
for x0, x1 in ((-0.885, -0.002), (0.002, 0.885)): box(x0, x1, -0.418, -0.40, 0.178, 0.562, 'MI_T_walnut', 0.002)
for x in (-0.84, 0.84):
    for y in (-0.37, -0.05): box(x - 0.02, x + 0.02, y - 0.02, y + 0.02, 0.0, 0.165, 'MI_T_dark', 0.003)
finish('crew_tv_console')


def leaf(p, yaw, pitch, L=0.30, W=0.11):
    """one fiddle-leaf: a flattened ellipsoid, its stalk end in the stem at p"""
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=12, v_segments=8, radius=1.0)
    bmesh.ops.scale(bm, vec=Vector((W / 2, 0.006, L / 2)), verts=bm.verts)
    bmesh.ops.translate(bm, vec=Vector((0, 0, L / 2 - 0.01)), verts=bm.verts)
    M = Matrix.Translation(p) @ Matrix.Rotation(math.radians(yaw), 4, 'Z') @ Matrix.Rotation(math.radians(pitch), 4, 'X')
    bmesh.ops.transform(bm, matrix=M, verts=bm.verts)
    o = _obj(bm, 'MI_T_plant')
    for f in o.data.polygons: f.use_smooth = True


# plant: concrete planter (rim, inner soil), three stems with leaves
cyl((0, 0, 0.0), (0, 0, 0.60), 0.26, 'MI_T_concrete', 32, r2=0.30)
cyl((0, 0, 0.59), (0, 0, 0.606), 0.275, 'MI_T_soil', 32)
rail([(0.292 * math.cos(math.radians(15 * k)), 0.292 * math.sin(math.radians(15 * k)), 0.604) for k in range(25)], 0.014, 'MI_T_concrete')
for k, (sx, sy, top) in enumerate(((0.05, 0.02, 1.75), (-0.06, 0.04, 1.45), (0.0, -0.07, 1.20))):
    cyl((sx, sy, 0.50), (sx * 2, sy * 2, top), 0.014, 'MI_T_trunk', 10)
    n = 7 + 2 * k
    for i in range(n):
        t = 0.35 + 0.65 * i / (n - 1); p = Vector((sx + sx * t, sy + sy * t, 0.50 + (top - 0.50) * t))
        leaf(p, 137.5 * i + 40 * k, 35 + 30 * (1 - t))
finish('crew_plant')

# ================================================================ KITCHEN (the run: model x along the wall, 7.2 m)
KL, KD, KH, KT = 7.2, 0.60, 0.87, 0.038
box(0.0, KL, -0.52, -0.002, 0.0, 0.12, 'MI_T_dark', 0.002)                                     # plinth (recessed)
box(0.0, KL, -0.58, 0.0, 0.118, KH, 'MI_T_offwhite', 0.002)                                     # carcasses
top = box(-0.01, KL + 0.01, -0.62, 0.0, KH - 0.002, KH + KT, 'MI_T_marbleDark', 0.003, 2)        # worktop 38 mm
SINK = (2.45, 3.25); HOB = (5.0, 5.6)
cut(top, [(SINK[0] + 0.03, SINK[1] - 0.03, -0.53, -0.12, KH - 0.01, KH + KT + 0.01)])
for i in range(12):                                                                            # doors + drawers, 3 mm gaps
    x0, x1 = 0.6 * i + 0.0015, 0.6 * (i + 1) - 0.0015
    if i in (3, 4):                                                                            # sink base: two doors
        box(x0, x1, -0.60, -0.578, 0.125, KH - 0.008, 'MI_T_offwhite', 0.002)
        handle((x0 + x1) / 2 + (0.24 if i == 3 else -0.24), -0.60, 0.60, 0.80)
    elif i in (8, 9):                                                                          # pan drawers under the hob
        for z0, z1 in ((0.125, 0.47), (0.473, KH - 0.008)):
            box(x0, x1, -0.60, -0.578, z0, z1 - 0.0015, 'MI_T_offwhite', 0.002); handle(z1 - 0.06, -0.60, x0 + 0.15, x1 - 0.15, 'x')
    else:
        box(x0, x1, -0.60, -0.578, 0.125, KH - 0.16, 'MI_T_offwhite', 0.002); handle(x1 - 0.04 if i % 2 else x0 + 0.04, -0.60, 0.42, 0.64)
        box(x0, x1, -0.60, -0.578, KH - 0.157, KH - 0.008, 'MI_T_offwhite', 0.002); handle(KH - 0.07, -0.60, x0 + 0.18, x1 - 0.18, 'x')
# sink bowl (steel, its rim on the worktop) and drain
b0, b1 = SINK[0] + 0.05, SINK[1] - 0.05
bowl = box(SINK[0] + 0.01, SINK[1] - 0.01, -0.545, -0.105, KH - 0.20, KH + KT + 0.004, 'MI_T_steel', 0.002)
cut(bowl, [(b0, b1, -0.515, -0.135, KH - 0.18, KH + KT + 0.02)])
cyl(((b0 + b1) / 2, -0.325, KH - 0.185), ((b0 + b1) / 2, -0.325, KH - 0.178), 0.04, 'MI_T_chrome', 24)
# hob: ceramic glass 4 mm proud, four rings, its touch strip
box(HOB[0], HOB[1], -0.56, -0.05, KH + KT - 0.002, KH + KT + 0.004, 'MI_T_screenBlack', 0.002)
for dx, dy, r in ((0.15, -0.18, 0.09), (0.45, -0.18, 0.07), (0.15, -0.42, 0.07), (0.45, -0.42, 0.10)):
    cyl((HOB[0] + dx, dy, KH + KT + 0.0035), (HOB[0] + dx, dy, KH + KT + 0.0045), r, 'MI_T_dark', 32)
    cyl((HOB[0] + dx, dy, KH + KT + 0.0038), (HOB[0] + dx, dy, KH + KT + 0.005), r - 0.006, 'MI_T_screenBlack', 32)
# wall cabinets on rails into the wall, under-cabinet light strips; the hood over the hob
for i in range(12):
    if i in (8, 9): continue
    x0, x1 = 0.6 * i + 0.0015, 0.6 * (i + 1) - 0.0015
    box(x0, x1, -0.35, 0.001, 1.45, 2.17, 'MI_T_offwhite', 0.002)
    box(x0 + 0.001, x1 - 0.001, -0.37, -0.348, 1.452, 2.168, 'MI_T_offwhite', 0.002)
    handle(1.50, -0.37, x0 + 0.18, x1 - 0.18, 'x')
    box(x0 + 0.05, x1 - 0.05, -0.30, -0.05, 1.444, 1.4505, 'MI_T_l_FFF4D8', 0.0)
box(HOB[0] - 0.18, HOB[1] + 0.18, -0.50, 0.001, 1.62, 1.68, 'MI_T_steel', 0.004)            # hood canopy + chimney
box(HOB[0] + 0.15, HOB[1] - 0.15, -0.30, 0.001, 1.679, 2.40, 'MI_T_steel', 0.003)
box(HOB[0] - 0.15, HOB[1] + 0.15, -0.46, -0.10, 1.615, 1.621, 'MI_T_dark', 0.0)
finish('crew_kitchen_run')

# tap: base on the worktop (into it), swan neck, lever
cyl((0, 0, -0.004), (0, 0, 0.05), 0.026, 'MI_T_chrome', 24)
cyl((0, 0, 0.05), (0, 0, 0.30), 0.016, 'MI_T_chrome', 20)
rail([(0, 0, 0.29), (0, -0.04, 0.36), (0, -0.14, 0.37), (0, -0.20, 0.32), (0, -0.20, 0.27)], 0.014, 'MI_T_chrome')
ball((0, 0, 0.30), 0.016, 'MI_T_chrome', 16)
cyl((0.0, 0.0, 0.12), (0.06, 0.03, 0.15), 0.008, 'MI_T_chrome', 12)
finish('crew_tap')

# fridge-freezer: steel body, two doors with rubber seals in the gaps, full-height bar handles, feet
box(-0.30, 0.30, -0.66, 0.0, 0.03, 1.86, 'MI_T_steel', 0.004)
for z0, z1 in ((0.04, 0.70), (0.708, 1.85)):
    box(-0.297, 0.297, -0.70, -0.664, z0, z1, 'MI_T_steel', 0.006, 2)
    box(-0.29, 0.29, -0.666, -0.658, z0 + 0.008, z1 - 0.008, 'MI_T_rubber', 0.002)
    cyl((-0.25, -0.745, z0 + 0.08), (-0.25, -0.745, z1 - 0.08), 0.011, 'MI_T_chrome', 16)
    for z in (z0 + 0.10, z1 - 0.10): cyl((-0.25, -0.695, z), (-0.25, -0.748, z), 0.007, 'MI_T_chrome', 12)
box(0.08, 0.24, -0.702, -0.699, 1.55, 1.62, 'MI_T_screenBlack', 0.0)
feet((-0.25, 0.25), (-0.60, -0.06), 0.02, 0.035, 'MI_T_rubber')
finish('crew_fridge')

# bean-to-cup coffee machine: body, chrome front, spouts, drip tray with grille, display, bean hopper lid
box(-0.15, 0.15, -0.44, 0.0, 0.0, 0.42, 'MI_T_dark', 0.01, 3)
box(-0.145, 0.145, -0.452, -0.43, 0.20, 0.41, 'MI_T_chrome', 0.004)
box(-0.06, 0.06, -0.50, -0.43, 0.22, 0.26, 'MI_T_dark', 0.006)
for x in (-0.02, 0.02): cyl((x, -0.47, 0.221), (x, -0.47, 0.19), 0.006, 'MI_T_chrome', 12)
box(-0.12, 0.12, -0.52, -0.36, 0.0, 0.04, 'MI_T_dark', 0.004)
box(-0.11, 0.11, -0.51, -0.37, 0.039, 0.044, 'MI_T_steel', 0.001)
box(-0.10, 0.10, -0.455, -0.451, 0.31, 0.38, 'MI_T_screenBlack', 0.0)
cyl((0.0, -0.14, 0.419), (0.0, -0.14, 0.432), 0.07, 'MI_T_dark', 24)
finish('crew_coffee')

# microwave: box, dark glass window, handle bar, keypad strip, rubber feet
box(-0.25, 0.25, -0.38, 0.0, 0.01, 0.30, 'MI_T_steel', 0.006)
box(-0.245, 0.11, -0.392, -0.378, 0.02, 0.29, 'MI_T_dark', 0.004)
box(-0.21, 0.07, -0.394, -0.391, 0.05, 0.26, 'MI_T_screenBlack', 0.0)
cyl((0.09, -0.42, 0.05), (0.09, -0.42, 0.26), 0.008, 'MI_T_chrome', 12)
for z in (0.07, 0.24): cyl((0.09, -0.39, z), (0.09, -0.422, z), 0.005, 'MI_T_chrome', 10)
box(0.13, 0.235, -0.383, -0.379, 0.03, 0.28, 'MI_T_screenBlack', 0.0)
feet((-0.21, 0.21), (-0.33, -0.05), 0.012, 0.012, 'MI_T_rubber')
finish('crew_microwave')

# ================================================================ BRIEFING
TL_, TW_ = 5.0, 1.30                                                                            # table for 12 (model x along)
box(-TL_ / 2, TL_ / 2, -TW_ / 2, TW_ / 2, 0.72, 0.75, 'MI_T_oak', 0.006, 3)
for x in (-2.1, 0.0, 2.1):
    box(x - 0.03, x + 0.03, -0.50, 0.50, 0.0, 0.722, 'MI_T_dark', 0.004)
    box(x - 0.05, x + 0.05, -0.55, 0.55, 0.0, 0.03, 'MI_T_dark', 0.004)
box(-2.13, 2.13, -0.04, 0.04, 0.55, 0.722, 'MI_T_dark', 0.003)                                  # cable spine
for x in (-1.2, 1.2):                                                                          # power + data boxes, flush lids
    box(x - 0.15, x + 0.15, -0.06, 0.06, 0.62, 0.7525, 'MI_T_steel', 0.002)
    box(x - 0.14, x + 0.14, -0.05, 0.05, 0.751, 0.754, 'MI_T_dark', 0.001)
finish('crew_brief_table')
screen('crew_brief_screen', 1.90, 1.07)
# whiteboard: aluminium frame, white enamel, pen tray with 3 markers + eraser, two wall brackets
box(-1.20, 1.20, -0.020, 0.0, -0.60, 0.60, 'MI_T_steel', 0.004)
box(-1.18, 1.18, -0.0215, -0.019, -0.58, 0.58, 'MI_T_whiteGloss', 0.0)
box(-0.80, 0.80, -0.085, 0.0, -0.635, -0.598, 'MI_T_steel', 0.003)
for k, m in enumerate(('MI_T_black', 'MI_T_signRed', 'MI_T_navy')):
    cyl((-0.6 + 0.16 * k, -0.06, -0.590), (-0.47 + 0.16 * k, -0.06, -0.590), 0.009, m, 12)
box(0.35, 0.50, -0.075, -0.025, -0.598, -0.565, 'MI_T_dark', 0.006)
for x in (-0.9, 0.9): box(x - 0.04, x + 0.04, -0.010, 0.002, 0.40, 0.50, 'MI_T_steel', 0.002)
finish('crew_whiteboard')

# ================================================================ REST ROOM
# recliner body: base, rolled arms, seat cushion with piping, wooden feet (back + footrest: own parts)
box(-0.30, 0.30, -0.80, 0.08, 0.08, 0.36, 'MI_T_leather', 0.02, 3)
for s in (-1, 1):
    box(s * 0.30 - 0.0 if s > 0 else -0.425, 0.425 if s > 0 else -0.30, -0.86, 0.10, 0.08, 0.60, 'MI_T_leather', 0.035, 4)
    cyl((s * 0.3625, -0.86, 0.60), (s * 0.3625, 0.08, 0.60), 0.07, 'MI_T_leather', 24)
    ball((s * 0.3625, -0.86, 0.60), 0.07, 'MI_T_leather', 16)
box(-0.30, 0.30, -0.79, 0.02, 0.35, 0.47, 'MI_T_leather', 0.035, 4)
cyl((-0.30, -0.792, 0.41), (0.30, -0.792, 0.41), 0.006, 'MI_T_dark', 12)
feet((-0.38, 0.38), (-0.78, 0.04), 0.025, 0.085, 'MI_T_walnut')
finish('crew_recliner_body')
# back (pivot: the seat's back edge, x across): frame + three stacked cushions with seams + head pillow
box(-0.29, 0.29, 0.0, 0.16, -0.02, 0.66, 'MI_T_leather', 0.03, 3)
for z0, z1 in ((0.0, 0.22), (0.22, 0.44), (0.44, 0.64)): box(-0.285, 0.285, -0.10, 0.02, z0 + 0.004, z1 - 0.004, 'MI_T_leather', 0.04, 4)
box(-0.20, 0.20, -0.13, 0.0, 0.58, 0.74, 'MI_T_leather', 0.05, 4)
finish('crew_recliner_back')
# footrest (pivot: the seat's front edge): padded panel hanging in front of the base, two hinge plates into the base
box(-0.27, 0.27, -0.075, -0.008, -0.25, 0.0, 'MI_T_leather', 0.025, 4)
for x in (-0.20, 0.20): box(x - 0.004, x + 0.004, -0.03, 0.035, -0.06, 0.0, 'MI_T_steel', 0.001)
cyl((-0.21, 0.01, -0.03), (0.21, 0.01, -0.03), 0.008, 'MI_T_steel', 12)
finish('crew_recliner_footrest')
# side table between recliners
cyl((0, 0, 0.53), (0, 0, 0.56), 0.24, 'MI_T_walnut', 32)
cyl((0, 0, 0.012), (0, 0, 0.535), 0.022, 'MI_T_dark', 16)
cyl((0, 0, 0.0), (0, 0, 0.014), 0.18, 'MI_T_dark', 32)
finish('crew_side_table')

# sleep pod stack (2 high): rounded shells, openings with a lip, mattress + sheet + pillow, shelf, USB panel,
# vent grille, warm strip light; curtain rail; the ladder + lamps + curtains are their own parts
PL, PD, PZ = 2.20, 1.15, ((0.10, 1.20), (1.202, 2.30))
OP = (-0.95, 0.55)
box(-PL / 2 + 0.06, PL / 2 - 0.06, -PD + 0.06, -0.06, 0.0, 0.105, 'MI_T_dark', 0.002)
for z0, z1 in PZ:
    sh = box(-PL / 2, PL / 2, -PD, 0.002, z0, z1, 'MI_T_whiteGloss', 0.15, 6)
    cut(sh, [(-PL / 2 + 0.07, PL / 2 - 0.07, -PD + 0.07, -0.07, z0 + 0.07, z1 - 0.07),
             (OP[0], OP[1], -PD - 0.05, -PD + 0.08, z0 + 0.14, z1 - 0.12)])
    rail([(OP[0], -PD - 0.004, z0 + 0.14), (OP[0], -PD - 0.004, z1 - 0.12), (OP[1], -PD - 0.004, z1 - 0.12),
          (OP[1], -PD - 0.004, z0 + 0.14), (OP[0], -PD - 0.004, z0 + 0.14)], 0.012, 'MI_T_dark')
    box(-PL / 2 + 0.072, PL / 2 - 0.072, -PD + 0.15, -0.072, z0 + 0.068, z0 + 0.25, 'MI_T_offwhite', 0.04, 4)   # mattress
    box(0.62, 0.98, -0.85, -0.35, z0 + 0.245, z0 + 0.36, 'MI_T_offwhite', 0.05, 4)                           # pillow
    box(-PL / 2 + 0.07, -PL / 2 + 0.30, -0.40, -0.071, z1 - 0.38, z1 - 0.36, 'MI_T_walnut', 0.003)            # shelf
    box(PL / 2 - 0.074, PL / 2 - 0.068, -0.25, -0.15, z0 + 0.40, z0 + 0.46, 'MI_T_dark', 0.001)              # USB panel
    for k in range(2): box(PL / 2 - 0.0745, PL / 2 - 0.073, -0.235 + 0.04 * k, -0.225 + 0.04 * k, z0 + 0.425, z0 + 0.432, 'MI_T_black', 0.0)
    for k in range(6): box(-0.30 + 0.1 * k, -0.25 + 0.1 * k, -0.074, -0.068, z1 - 0.25, z1 - 0.15, 'MI_T_dark', 0.002)  # vent slots
    box(-PL / 2 + 0.2, PL / 2 - 0.2, -0.40, -0.10, z1 - 0.0705, z1 - 0.066, 'MI_T_l_FFC870', 0.0)             # strip light
    cyl((OP[0] - 0.03, -PD + 0.11, z1 - 0.15), (OP[1] + 0.03, -PD + 0.11, z1 - 0.15), 0.008, 'MI_T_steel', 12)  # curtain rail
    for x in (OP[0] - 0.03, OP[1] + 0.03): box(x - 0.01, x + 0.01, -PD + 0.06, -PD + 0.12, z1 - 0.16, z1 - 0.14, 'MI_T_steel', 0.002)
finish('crew_pod_stack')
# curtain (pivot: its rail's west end): bunched open, pleats + rings on the rail
for k in range(9):
    x = 0.02 + 0.033 * k; dy = 0.012 if k % 2 else -0.012
    box(x - 0.018, x + 0.018, dy - 0.006, dy + 0.006, -0.80, -0.025, 'MI_T_fabricBlue', 0.004, 2)
    cyl((x, -0.014, -0.004), (x, 0.014, -0.004), 0.014, 'MI_T_steel', 12, r2=0.014)
finish('crew_pod_curtain')
# reading light (on the pod's end wall: origin on the wall face, front -y): round rose, short arm, head, warm lens
cyl((0, 0.002, 0), (0, -0.012, 0), 0.035, 'MI_T_dark', 24)
rail([(0, -0.012, 0.0), (0, -0.09, 0.03), (0, -0.14, 0.0)], 0.006, 'MI_T_dark')
cyl((0, -0.14, 0.0), (0, -0.16, -0.05), 0.028, 'MI_T_dark', 24)
cyl((0, -0.16, -0.05), (0, -0.162, -0.054), 0.022, 'MI_T_l_FFC870', 24)
finish('crew_pod_lamp')
# ladder (origin on the floor at the stack's front face): two rails, 6 rungs, hooks over the upper pod's lip, brackets
for x in (-0.17, 0.17):
    cyl((x, -0.12, 0.0), (x, -0.02, 1.36), 0.016, 'MI_T_steel', 16)
    rail([(x, -0.02, 1.36), (x, -0.02, 1.40), (x, 0.045, 1.40), (x, 0.045, 1.33)], 0.016, 'MI_T_steel')
    cyl((x, -0.12, 0.0), (x, -0.12, 0.012), 0.024, 'MI_T_rubber', 16)
    for z in (0.55,): box(x - 0.012, x + 0.012, -0.08, 0.01, z - 0.02, z + 0.02, 'MI_T_steel', 0.002)
for k in range(6):
    z = 0.22 * (k + 1) - 0.02; y = -0.12 + 0.1 * z / 1.36
    cyl((-0.185, y, z), (0.185, y, z), 0.014, 'MI_T_steel', 16)
finish('crew_pod_ladder')

# ---------------------------------------------------------------- check file
bpy.ops.object.select_all(action='DESELECT')
for i, (n, o) in enumerate(DONE.items()):
    o.location = (8.0 * (i % 6), 6.0 * (i // 6), 0); o.select_set(True)
bpy.ops.export_scene.gltf(filepath=CHK + '/' + CHK_NAME, use_selection=True, export_format='GLB', export_apply=True)
bpy.ops.wm.save_as_mainfile(filepath=REPO + '/Art/CrewArea/CrewRooms.blend')
print('ADP_ROOMS done %d models: %s' % (len(DONE), ' '.join('%s:%d' % (n, len(o.data.polygons)) for n, o in DONE.items())))
