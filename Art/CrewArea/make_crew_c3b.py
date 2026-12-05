"""To-do 406 step C3b: the furniture for the rooms cut out of the old 33 x 31 m lounge (ops room, quiet room, supplies,
fitness) and the rest room's lamps, own models (Blender 4.2):
  F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/make_crew_c3b.py
Same parts kit as make_crew_furniture.py / make_crew_rooms.py: each model -> Art/TerminalAnnex/<name>.fbx
(Tools/import_annex.py), all side by side in F:/ADP-Export/crewarea/crew_c3b.glb for Tools/find_zfight.py.
Frames: origin on the floor (wall pieces: on the wall face), front -y, z up, metres."""
import os, math
_src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)), 'make_crew_rooms.py'), encoding='utf-8').read()
exec(_src[:_src.index('# ================================================================ LOUNGE')])
COL.update({'MI_T_screenBlack': (0.02, 0.02, 0.02), 'MI_T_black': (0.01, 0.01, 0.01), 'MI_T_rubber': (0.05, 0.05, 0.05),
            'MI_T_fids-depwall': (0.1, 0.2, 0.5), 'MI_T_fids-opswall': (0.1, 0.4, 0.2), 'MI_T_liftMirror': (0.8, 0.8, 0.85),
            'MI_T_red': (0.6, 0.05, 0.05), 'MI_T_yellow': (0.9, 0.7, 0.05), 'MI_T_navy': (0.05, 0.09, 0.2),
            'MI_T_carpetGrey': (0.3, 0.3, 0.3), 'MI_T_carpetBlue': (0.1, 0.15, 0.3), 'MI_T_whiteGloss': (0.95, 0.95, 0.95)})
CHK_NAME = 'crew_c3b.glb'


def uv01(ob, mat):
    """the faces of one material get 0..1 UVs over their own x/z bounds (a screen picture on the face)"""
    import bmesh
    idx = [i for i, s in enumerate(ob.material_slots) if s.material and s.material.name.startswith(mat)]
    bm = bmesh.new(); bm.from_mesh(ob.data); uv = bm.loops.layers.uv.verify()
    fs = [f for f in bm.faces if f.material_index in idx]
    xs = [v.co.x for f in fs for v in f.verts]; zs = [v.co.z for f in fs for v in f.verts]
    for f in fs:
        for l in f.loops: l[uv].uv = ((l.vert.co.x - min(xs)) / (max(xs) - min(xs)), (l.vert.co.z - min(zs)) / (max(zs) - min(zs)))
    bm.to_mesh(ob.data); bm.free()
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True)
    bpy.ops.export_scene.fbx(filepath='%s/%s.fbx' % (OUT, ob.name), use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')


# ================================================================ OPS ROOM
# dispatch desk 1.6 x 0.8 (origin: the back edge's middle on the floor): oak top on a steel frame with a modesty panel,
# two monitors on a bar, keyboard, mouse, desk phone, PC tower under it
box(-0.80, 0.80, -0.80, 0.0, 0.715, 0.74, 'MI_T_oak', 0.004, 2)
for x in (-0.76, 0.76):
    box(x - 0.025, x + 0.025, -0.74, -0.06, 0.0, 0.03, 'MI_T_dark', 0.004)
    box(x - 0.025, x + 0.025, -0.42, -0.36, 0.03, 0.715, 'MI_T_dark', 0.004)
box(-0.735, 0.735, -0.40, -0.38, 0.30, 0.70, 'MI_T_dark', 0.002)
box(-0.735, 0.735, -0.43, -0.35, 0.69, 0.715, 'MI_T_dark', 0.002)
cyl((0, -0.10, 0.74), (0, -0.10, 0.76), 0.12, 'MI_T_dark', 24)
cyl((0, -0.10, 0.76), (0, -0.10, 1.10), 0.022, 'MI_T_steel', 16)
box(-0.50, 0.50, -0.13, -0.10, 1.03, 1.06, 'MI_T_steel', 0.003)
for s in (-1, 1):
    a = s * 6
    box(s * 0.27 - 0.27, s * 0.27 + 0.27, -0.165, -0.135, 0.89, 1.21, 'MI_T_dark', 0.004, 2, rot=((0, 0, 1), -a, (s * 0.27, -0.15, 0)))
    box(s * 0.27 - 0.26, s * 0.27 + 0.26, -0.1665, -0.164, 0.90, 1.20, 'MI_T_screenBlack', 0.0, rot=((0, 0, 1), -a, (s * 0.27, -0.15, 0)))
box(-0.23, 0.23, -0.58, -0.43, 0.74, 0.762, 'MI_T_dark', 0.004, 2)
for r in range(4):
    for c in range(14): box(-0.215 + 0.031 * c, -0.191 + 0.031 * c, -0.565 + 0.031 * r, -0.541 + 0.031 * r, 0.762, 0.768, 'MI_T_black', 0.001)
box(0.30, 0.36, -0.56, -0.46, 0.74, 0.765, 'MI_T_dark', 0.012, 3)
box(-0.62, -0.42, -0.40, -0.20, 0.74, 0.80, 'MI_T_dark', 0.01, 2, rot=((1, 0, 0), 12, (0, -0.30, 0.74)))
box(-0.62, -0.42, -0.24, -0.20, 0.80, 0.84, 'MI_T_black', 0.01, 3)
box(0.45, 0.65, -0.52, -0.06, 0.0, 0.42, 'MI_T_black', 0.005, 2)
feet((0.47, 0.63), (-0.50, -0.08), 0.01, 0.012, 'MI_T_rubber')
finish('crew_ops_desk')

# wall clock (origin: on the wall face at its centre): rim, white dial, 12 ticks, hands
cyl((0, 0.0, 0), (0, -0.05, 0), 0.18, 'MI_T_dark', 48)
cyl((0, -0.05, 0), (0, -0.052, 0), 0.165, 'MI_T_offwhite', 48)
for k in range(12):
    a = math.radians(30 * k); L = 0.035 if k % 3 == 0 else 0.018
    x, z = math.sin(a), math.cos(a)
    box(-0.005, 0.005, -0.055, -0.052, 0.145 - L, 0.145, 'MI_T_black', 0.0, rot=((0, 1, 0), 30 * k, (0, 0, 0)))
box(-0.006, 0.006, -0.058, -0.055, -0.01, 0.09, 'MI_T_black', 0.0, rot=((0, 1, 0), 70, (0, 0, 0)))
box(-0.004, 0.004, -0.061, -0.058, -0.01, 0.13, 'MI_T_black', 0.0, rot=((0, 1, 0), -40, (0, 0, 0)))
box(-0.0015, 0.0015, -0.064, -0.061, -0.03, 0.14, 'MI_T_red', 0.0, rot=((0, 1, 0), 160, (0, 0, 0)))
cyl((0, -0.052, 0), (0, -0.066, 0), 0.008, 'MI_T_black', 16)
finish('crew_wall_clock')


def fids(name, mat, w=1.10, h=0.63, d=0.04):
    """flight-information screen on a wall mount (origin: on the wall face at its centre), the picture on 0..1 UVs"""
    box(-0.20, 0.20, -0.012, 0.002, -0.15, 0.15, 'MI_T_dark', 0.003)
    for x in (-0.15, 0.15): box(x - 0.02, x + 0.02, -0.058, -0.010, -0.18, 0.18, 'MI_T_steel', 0.003)
    box(-w / 2, w / 2, -0.055 - d, -0.055, -h / 2, h / 2, 'MI_T_dark', 0.004, 3)
    box(-w / 2 + 0.014, w / 2 - 0.014, -0.0565 - d, -0.054 - d, -h / 2 + 0.014, h / 2 - 0.014, mat, 0.0)
    uv01(finish(name), mat)


fids('crew_fids_dep', 'MI_T_fids-depwall')
fids('crew_fids_ops', 'MI_T_fids-opswall')

# ================================================================ SUPPLIES
# steel shelving 1.2 x 0.5 x 2.0 (origin: back middle on the floor): four posts, 5 shelves with lips, crates + boxes
for x in (-0.58, 0.58):
    for y in (-0.48, -0.02): box(x - 0.02, x + 0.02, y - 0.02, y + 0.02, 0.0, 2.0, 'MI_T_steel', 0.002)
SH = (0.12, 0.55, 0.98, 1.41, 1.84)
for z in SH:
    box(-0.56, 0.56, -0.48, -0.02, z, z + 0.012, 'MI_T_steel', 0.001)
    for y in (-0.49, -0.01): box(-0.56, 0.56, y - 0.01, y + 0.01, z - 0.03, z + 0.012, 'MI_T_steel', 0.001)
import random
random.seed(406)
for i, z in enumerate(SH[:-1]):
    x = -0.54
    while True:
        w = random.choice((0.30, 0.40, 0.34)); h = random.choice((0.22, 0.28, 0.32))
        if x + w > 0.54: break
        m = random.choice(('MI_T_navy', 'MI_T_offwhite', 'MI_T_walnut', 'MI_T_yellow'))
        box(x + 0.005, x + w - 0.005, -0.44, -0.06, z + 0.013, z + 0.013 + h, m, 0.008, 2)
        x += w + 0.02
finish('crew_shelf_unit')

# ================================================================ QUIET ROOM / LOUNGE CORNER
# armchair (origin: floor at its middle, front -y): wing back, rolled arms, deep cushion, walnut legs
box(-0.38, 0.38, -0.40, 0.38, 0.18, 0.40, 'MI_T_fabricTeal', 0.03, 3)
for s in (-1, 1):
    box(s * 0.38 - 0.10 if s > 0 else -0.38, 0.38 if s > 0 else -0.28, -0.42, 0.38, 0.18, 0.62, 'MI_T_fabricTeal', 0.04, 4)
box(-0.38, 0.38, 0.20, 0.38, 0.38, 1.02, 'MI_T_fabricTeal', 0.05, 4)
box(-0.275, 0.275, -0.40, 0.20, 0.39, 0.49, 'MI_T_fabricTeal', 0.04, 4)
box(-0.27, 0.27, 0.08, 0.20, 0.48, 0.92, 'MI_T_fabricTeal', 0.05, 4, rot=((1, 0, 0), -8, (0, 0.14, 0.48)))
for x in (-0.33, 0.33):
    for y in (-0.36, 0.33): cyl((x, y, 0.0), (x, y, 0.185), 0.02, 'MI_T_walnut', 16, r2=0.026)
finish('crew_armchair')

# bookshelf 1.0 x 0.34 x 1.9 (origin: back middle on the floor): walnut carcass, 5 shelves, books and box files
bk = box(-0.50, 0.50, -0.34, 0.0, 0.0, 1.90, 'MI_T_walnut', 0.003, 2)
LV = (0.06, 0.42, 0.78, 1.14, 1.50, 1.88)
cut(bk, [(-0.482, 0.482, -0.36, -0.018, LV[k] + 0.0, LV[k + 1] - 0.018) for k in range(5)])
random.seed(7)
BC = ('MI_T_navy', 'MI_T_red', 'MI_T_offwhite', 'MI_T_fabricTeal', 'MI_T_dark', 'MI_T_yellow', 'MI_T_fabricRust')
for k in range(5):
    x = -0.475
    while x < 0.42:
        w = random.uniform(0.022, 0.045); h = random.uniform(0.20, 0.30)
        if random.random() < 0.08: x += 0.06; continue
        box(x, x + w, -0.31, random.uniform(-0.12, -0.08), LV[k] + 0.001, LV[k] + 0.001 + h, random.choice(BC), 0.002)
        x += w + 0.002
finish('crew_bookshelf')

# table lamp (origin: its foot on the table): round base, stem, linen drum shade, warm glowing inner disc
cyl((0, 0, 0.0), (0, 0, 0.022), 0.08, 'MI_T_dark', 32)
cyl((0, 0, 0.022), (0, 0, 0.34), 0.010, 'MI_T_steel', 16)
cyl((0, 0, 0.26), (0, 0, 0.46), 0.15, 'MI_T_offwhite', 40, r2=0.12)
cyl((0, 0, 0.250), (0, 0, 0.258), 0.14, 'MI_T_l_FFC870', 40)        # the glow under the drum shade
cyl((0, 0, 0.458), (0, 0, 0.464), 0.10, 'MI_T_l_FFC870', 32)        # and through its top
finish('crew_table_lamp')

# rug 2.4 x 1.7 (origin: floor at its middle): a grey field with a teal border band
box(-1.20, 1.20, -0.85, 0.85, 0.002, 0.009, 'MI_T_carpetGrey', 0.003, 2)
for (x0, x1, y0, y1) in ((-1.12, 1.12, -0.77, -0.71), (-1.12, 1.12, 0.71, 0.77), (-1.12, -1.06, -0.71, 0.71), (1.06, 1.12, -0.71, 0.71)):
    box(x0, x1, y0, y1, 0.004, 0.0105, 'MI_T_carpetBlue', 0.0)
finish('crew_rug')

# ================================================================ FITNESS
# treadmill (origin: floor at the deck's middle, the console at -y): frame, belt, side rails, uprights, console, handles
box(-0.40, 0.40, -0.95, 0.90, 0.06, 0.20, 'MI_T_dark', 0.02, 3)
box(-0.25, 0.25, -0.80, 0.82, 0.20, 0.215, 'MI_T_rubber', 0.004, 2)
for s in (-1, 1): box(s * 0.325 - 0.065, s * 0.325 + 0.065, -0.80, 0.82, 0.20, 0.225, 'MI_T_steel', 0.006)
cyl((-0.28, 0.86, 0.13), (0.28, 0.86, 0.13), 0.05, 'MI_T_dark', 24)
for s in (-1, 1):
    cyl((s * 0.33, -0.86, 0.20), (s * 0.33, -0.98, 1.20), 0.035, 'MI_T_dark', 20)
    rail([(s * 0.33, -0.95, 1.00), (s * 0.31, -0.55, 1.02), (s * 0.30, -0.35, 1.0)], 0.018, 'MI_T_rubber')
box(-0.36, 0.36, -1.08, -0.92, 1.18, 1.42, 'MI_T_dark', 0.02, 3, rot=((1, 0, 0), 25, (0, -1.0, 1.3)))
box(-0.22, 0.22, -0.985, -0.97, 1.24, 1.37, 'MI_T_screenBlack', 0.0, rot=((1, 0, 0), 25, (0, -1.0, 1.3)))
for x in (-0.35, 0.35):
    for y in (-0.92, 0.86): cyl((x, y, 0.0), (x, y, 0.065), 0.03, 'MI_T_rubber', 16)
finish('crew_treadmill')

# exercise bike (origin: floor at its middle, front -y): base bars, flywheel cover, seat post + saddle, handlebar + console
for y in (-0.48, 0.45): cyl((-0.25, y, 0.04), (0.25, y, 0.04), 0.035, 'MI_T_dark', 20)
for x in (-0.24, 0.24):
    for y in (-0.48, 0.45): cyl((x, y, 0.0), (x, y, 0.012), 0.03, 'MI_T_rubber', 16)
rail([(0, -0.45, 0.04), (0, -0.25, 0.45), (0, -0.20, 1.05)], 0.035, 'MI_T_dark')
rail([(0, 0.42, 0.04), (0, 0.12, 0.40), (0, 0.18, 0.82)], 0.035, 'MI_T_dark')
cyl((-0.06, -0.20, 0.40), (0.06, -0.20, 0.40), 0.26, 'MI_T_steel', 40)
cyl((-0.065, -0.20, 0.40), (0.065, -0.20, 0.40), 0.06, 'MI_T_dark', 24)
for s in (-1, 1): rail([(0, 0.0, 0.32), (s * 0.08, 0.0, 0.32), (s * 0.08, -0.06, 0.24), (s * 0.13, -0.06, 0.24)], 0.012, 'MI_T_steel')
box(-0.08, 0.08, 0.10, 0.36, 0.84, 0.90, 'MI_T_leatherBlack' if False else 'MI_T_black', 0.03, 4)
rail([(-0.25, -0.15, 1.10), (-0.06, -0.20, 1.05), (0.06, -0.20, 1.05), (0.25, -0.15, 1.10)], 0.017, 'MI_T_rubber')
box(-0.10, 0.10, -0.30, -0.20, 1.10, 1.22, 'MI_T_dark', 0.01, 2, rot=((1, 0, 0), 20, (0, -0.25, 1.16)))
finish('crew_exercise_bike')

# flat weight bench (origin: floor at its middle, along y): padded top on a steel frame with feet
box(-0.14, 0.14, -0.60, 0.60, 0.38, 0.44, 'MI_T_black', 0.02, 4)
box(-0.12, 0.12, -0.55, 0.55, 0.34, 0.38, 'MI_T_dark', 0.003)
for y in (-0.45, 0.45):
    box(-0.03, 0.03, y - 0.03, y + 0.03, 0.04, 0.34, 'MI_T_dark', 0.004)
    box(-0.25, 0.25, y - 0.035, y + 0.035, 0.0, 0.05, 'MI_T_dark', 0.006)
finish('crew_gym_bench')

# dumbbell rack (origin: back middle on the floor): two angled steel shelves of 5 pairs
for x in (-0.62, 0.62): box(x - 0.025, x + 0.025, -0.50, -0.02, 0.0, 0.05, 'MI_T_dark', 0.004)
for x in (-0.62, 0.62): box(x - 0.025, x + 0.025, -0.30, -0.25, 0.05, 0.80, 'MI_T_dark', 0.004)
for (z, y) in ((0.42, -0.36), (0.74, -0.20)):
    box(-0.64, 0.64, y - 0.14, y + 0.14, z, z + 0.02, 'MI_T_steel', 0.003, rot=((1, 0, 0), -10, (0, y, z)))
    for k in range(5):
        x = -0.50 + 0.25 * k; r = 0.045 + 0.006 * k
        for yy in (y - 0.06, y + 0.06):
            zz = z + 0.02 + r + (0.0 if yy < y else 0.02)
            cyl((x - 0.11, yy, zz), (x - 0.06, yy, zz), r, 'MI_T_black', 8)
            cyl((x + 0.06, yy, zz), (x + 0.11, yy, zz), r, 'MI_T_black', 8)
            cyl((x - 0.065, yy, zz), (x + 0.065, yy, zz), 0.016, 'MI_T_steel', 12)
finish('crew_dumbbell_rack')

# exercise mat (origin: floor at its middle)
box(-0.90, 0.90, -0.30, 0.30, 0.001, 0.013, 'MI_T_fabricBlue', 0.005, 2)
finish('crew_gym_mat')

# wall mirror 1.8 x 1.6 (origin: the wall face at its bottom middle, 0.4 m above the floor in the room)
box(-0.90, 0.90, -0.025, 0.0, 0.0, 1.60, 'MI_T_steel', 0.004, 2)
box(-0.88, 0.88, -0.0265, -0.024, 0.02, 1.58, 'MI_T_liftMirror', 0.0)
finish('crew_wall_mirror')

# ---------------------------------------------------------------- check file
bpy.ops.object.select_all(action='DESELECT')
for i, (n, o) in enumerate(DONE.items()):
    o.location = (4.0 * (i % 5), 4.0 * (i // 5), 0); o.select_set(True)
bpy.ops.export_scene.gltf(filepath=CHK + '/' + CHK_NAME, use_selection=True, export_format='GLB', export_apply=True)
print('ADP_C3B done %d models: %s' % (len(DONE), ' '.join('%s:%d' % (n, len(o.data.polygons)) for n, o in DONE.items())))
