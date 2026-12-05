"""To-do 406 step C2: the crew section's furniture, own models (Blender 4.2, headless):
  F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/make_crew_furniture.py
Each model -> Art/TerminalAnnex/<name>.fbx (Tools/import_annex.py -> /Game/Terminal/Meshes/<name>, every slot a terminal
material of the same name, Nanite on except the *glass* ones), all of them side by side in F:/ADP-Export/crewarea/
crew_furniture.glb for Tools/find_zfight.py + find_gaps.py.  Frames as crew_furnish.py places them: origin on the floor
(or on the wall face / at the hinge axis), the front towards -y, z up, metres.  Every joint overlaps a little (parts meet
inside each other, never face on face) so nothing floats and nothing flickers."""
import bpy, bmesh, math, os, sys
from mathutils import Vector, Matrix

REPO = 'C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal'
sys.path.insert(0, REPO + '/Art/CrewArea')
import crew_geom as C
import crew_furnish as FU

OUT, CHK = REPO + '/Art/TerminalAnnex', 'F:/ADP-Export/crewarea'
os.makedirs(CHK, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
COL = {'MI_T_navy': (0.05, 0.09, 0.2), 'MI_T_offwhite': (0.85, 0.85, 0.82), 'MI_T_chrome': (0.9, 0.9, 0.9), 'MI_T_steel': (0.6, 0.6, 0.62),
       'MI_T_oak': (0.55, 0.38, 0.2), 'MI_T_dark': (0.08, 0.08, 0.09), 'MI_T_black': (0.01, 0.01, 0.01), 'MI_T_brass': (0.8, 0.6, 0.25),
       'MI_T_marbleDark': (0.12, 0.12, 0.13), 'MI_T_whiteGloss': (0.95, 0.95, 0.95), 'MI_T_tile': (0.8, 0.8, 0.78), 'MI_T_tileDark': (0.25, 0.25, 0.27),
       'MI_T_glass': (0.7, 0.85, 0.9), 'MI_T_liftMirror': (0.8, 0.85, 0.9), 'MI_T_rubber': (0.03, 0.03, 0.03), 'MI_T_signGreen': (0.1, 0.8, 0.2),
       'MI_T_signRed': (0.8, 0.05, 0.05), 'MI_T_screenBlack': (0.02, 0.02, 0.03), 'MI_T_fabricGrey': (0.3, 0.3, 0.32), 'MI_T_leatherBlack': (0.04, 0.04, 0.04)}
MATS, PARTS, DONE = {}, [], {}


def mat(n):
    if n not in MATS:
        m = bpy.data.materials.new(n); m.diffuse_color = COL.get(n, (0.8, 0.8, 0.8)) + (1.0,); MATS[n] = m
    return MATS[n]


def _obj(bm, m, keep=True):
    me = bpy.data.meshes.new('p'); bm.to_mesh(me); bm.free()
    ob = bpy.data.objects.new('p', me); bpy.context.scene.collection.objects.link(ob)
    me.materials.append(mat(m))
    if keep: PARTS.append(ob)
    return ob


def _bev(ob, w, seg=2):
    if w > 0:
        b = ob.modifiers.new('b', 'BEVEL'); b.width = w; b.segments = seg; b.limit_method = 'ANGLE'; b.harden_normals = False
    return ob


def box(x0, x1, y0, y1, z0, z1, m, bev=0.0015, seg=2, keep=True, rot=None):
    bm = bmesh.new(); bmesh.ops.create_cube(bm, size=1.0)
    for v in bm.verts:
        v.co = Vector(((x0 + x1) / 2 + v.co.x * (x1 - x0), (y0 + y1) / 2 + v.co.y * (y1 - y0), (z0 + z1) / 2 + v.co.z * (z1 - z0)))
    if rot:                                                     # (axis, degrees, about point)
        ax, deg, pc = rot; M = Matrix.Translation(pc) @ Matrix.Rotation(math.radians(deg), 4, ax) @ Matrix.Translation(-Vector(pc))
        bmesh.ops.transform(bm, matrix=M, verts=bm.verts)
    ob = _obj(bm, m, keep)
    return _bev(ob, min(bev, 0.2 * min(abs(x1 - x0), abs(y1 - y0), abs(z1 - z0)))) if keep else ob


def cyl(p0, p1, r, m, n=16, keep=True, r2=None):
    p0, p1 = Vector(p0), Vector(p1); d = p1 - p0
    bm = bmesh.new(); bmesh.ops.create_cone(bm, cap_ends=True, segments=n, radius1=r, radius2=r if r2 is None else r2, depth=d.length)
    q = Vector((0, 0, 1)).rotation_difference(d.normalized())
    bmesh.ops.transform(bm, matrix=Matrix.Translation((p0 + p1) / 2) @ q.to_matrix().to_4x4(), verts=bm.verts)
    return _obj(bm, m, keep)


def ball(p, r, m, n=12):
    bm = bmesh.new(); bmesh.ops.create_uvsphere(bm, u_segments=n, v_segments=n // 2 + 2, radius=r)
    bmesh.ops.translate(bm, vec=Vector(p), verts=bm.verts)
    ob = _obj(bm, m)
    for f in ob.data.polygons: f.use_smooth = True
    return ob


def cut(ob, boxes):
    """one boolean (exact) with all the cutter boxes joined"""
    bm = bmesh.new()
    for (x0, x1, y0, y1, z0, z1) in boxes:
        t = bmesh.new(); bmesh.ops.create_cube(t, size=1.0)
        for v in t.verts:
            v.co = Vector(((x0 + x1) / 2 + v.co.x * (x1 - x0), (y0 + y1) / 2 + v.co.y * (y1 - y0), (z0 + z1) / 2 + v.co.z * (z1 - z0)))
        me = bpy.data.meshes.new('t'); t.to_mesh(me); t.free(); bm.from_mesh(me); bpy.data.meshes.remove(me)
    c = _obj(bm, 'MI_T_dark', keep=False); c.hide_render = True; c.display_type = 'WIRE'
    b = ob.modifiers.new('cut', 'BOOLEAN'); b.operation = 'DIFFERENCE'; b.solver = 'EXACT'; b.object = c
    CUTTERS.append(c)
    return ob


CUTTERS = []


def rail(pts, r, m):
    """a round rail through the points, a ball in every bend, closed ends"""
    for a, b in zip(pts, pts[1:]): cyl(a, b, r, m, 20)
    for p in pts[1:-1]: ball(p, r, m, 16)


def finish(name):
    """join the parts into one model: modifiers applied, box UVs in metres, sharp edges kept, exported to the FBX"""
    bpy.ops.object.select_all(action='DESELECT')
    for o in PARTS: o.select_set(True)
    bpy.context.view_layer.objects.active = PARTS[0]
    bpy.ops.object.convert(target='MESH')
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active; ob.name = ob.data.name = name
    for c in CUTTERS: bpy.data.objects.remove(c, do_unlink=True)
    CUTTERS.clear(); PARTS.clear()
    bm = bmesh.new(); bm.from_mesh(ob.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.00005)
    uv = bm.loops.layers.uv.verify()
    for f in bm.faces:
        n = f.normal; a = max(range(3), key=lambda i: abs(n[i])); u, v = [(1, 2), (0, 2), (0, 1)][a]
        for l in f.loops: l[uv].uv = (l.vert.co[u], l.vert.co[v])
    bm.to_mesh(ob.data); bm.free()
    try: bpy.ops.object.shade_smooth_by_angle(angle=math.radians(35))
    except Exception: pass
    bpy.ops.object.select_all(action='DESELECT'); ob.select_set(True)
    bpy.ops.export_scene.fbx(filepath='%s/%s.fbx' % (OUT, name), use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')
    DONE[name] = ob
    return ob


# ---------------------------------------------------------------- lockers: steel, full height, vented doors
LW, LD = 0.298, FU.LOCKER_D
car = box(-LW / 2, LW / 2, -LD, 0.0, 0.10, 1.90, 'MI_T_offwhite', 0.002)
cut(car, [(-LW / 2 + 0.012, LW / 2 - 0.012, -LD - 0.02, -0.012, 0.112, 1.888)])
box(-0.145, 0.145, -0.46, -0.004, 0.0, 0.102, 'MI_T_dark', 0.001)                               # plinth (recessed)
box(-0.1375, 0.1375, -0.49, -0.013, 1.55, 1.562, 'MI_T_offwhite', 0.001)                       # hat shelf
cyl((-0.1385, -0.25, 1.48), (0.1385, -0.25, 1.48), 0.009, 'MI_T_chrome')                        # hanging rail
for zc in (0.12 + 0.18, 0.12 + 1.50):                                                          # the two hinges, carcass halves
    cyl((-0.150, -0.514, zc - 0.035), (-0.150, -0.514, zc - 0.001), 0.004, 'MI_T_steel', 12)
    box(-0.1505, -0.1475, -0.514, -0.495, zc - 0.035, zc - 0.001, 'MI_T_steel', 0.0005)
finish('crew_locker')

DW, DH = 0.282, 1.76                                                                           # door: hinge axis at x 0
door = box(0.008, 0.008 + DW, -0.0, 0.012, 0.0, DH, 'MI_T_navy', 0.0025)
SL = [(z0 + 0.028 * i) for z0 in (0.10, 1.48) for i in range(6)]
cut(door, [(0.008 + DW / 2 - 0.088, 0.008 + DW / 2 + 0.088, -0.01, 0.02, z, z + 0.010) for z in SL])
for z in SL:                                                                                   # louvre fins, ends in the door
    box(0.008 + DW / 2 - 0.092, 0.008 + DW / 2 + 0.092, 0.003, 0.009, z - 0.002, z + 0.006, 'MI_T_navy', 0.0,
        rot=((1, 0, 0), 35, (0, 0.006, z + 0.002)))
cyl((0.265, -0.025, 0.95), (0.265, -0.025, 1.10), 0.007, 'MI_T_chrome')                         # pull handle + standoffs
for z in (0.965, 1.085): cyl((0.265, 0.002, z), (0.265, -0.026, z), 0.005, 'MI_T_chrome', 12)
cyl((0.265, 0.002, 0.88), (0.265, -0.006, 0.88), 0.012, 'MI_T_chrome', 20)                      # lock
cyl((0.265, -0.0061, 0.88), (0.265, -0.0063, 0.88), 0.002, 'MI_T_black', 8)
box(0.147 - 0.03, 0.147 + 0.03, -0.0015, 0.0005, 1.40, 1.43, 'MI_T_brass', 0.0005)              # number plate
for zc in (0.18, 1.50):                                                                        # hinges, door halves + leaves
    cyl((0.0, 0.0, zc), (0.0, 0.0, zc + 0.034), 0.004, 'MI_T_steel', 12)
    box(-0.001, 0.03, 0.012, 0.0145, zc, zc + 0.034, 'MI_T_steel', 0.0005)
finish('crew_locker_door')

for d in range(10):                                                                            # the figures, mirrored
    bpy.ops.object.text_add(location=(0, 0, 0)); t = bpy.context.object
    t.data.body = str(d); t.data.size = 0.024; t.data.extrude = 0.0003; t.data.align_x = 'CENTER'; t.data.align_y = 'CENTER'
    t.rotation_euler = (math.radians(90), 0, 0); t.scale = (-1, 1, 1)
    bpy.ops.object.convert(target='MESH'); bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    bm = bmesh.new(); bm.from_mesh(t.data); bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.to_mesh(t.data); bm.free()
    t.data.materials.clear(); t.data.materials.append(mat('MI_T_black')); PARTS.append(t)
    finish('crew_digit_%d' % d)

# ---------------------------------------------------------------- bench: oak slats on steel leg frames
for y in (-0.1575, -0.0525, 0.0525, 0.1575): box(-1.55, 1.55, y - 0.045, y + 0.045, 0.43, 0.46, 'MI_T_oak', 0.004, 3)
for y in (-0.12, 0.12): box(-1.50, 1.50, y - 0.02, y + 0.02, 0.408, 0.431, 'MI_T_steel', 0.002)
finish('crew_bench_slats')
box(-0.06, 0.06, -0.20, 0.20, 0.395, 0.409, 'MI_T_steel', 0.002)                               # top plate under the rails
for y in (-0.16, 0.16):
    box(-0.02, 0.02, y - 0.02, y + 0.02, 0.010, 0.398, 'MI_T_steel', 0.002)                    # posts
    box(-0.03, 0.03, y - 0.03, y + 0.03, 0.0, 0.0125, 'MI_T_rubber', 0.002)                    # feet
    for x in (-0.035, 0.035): cyl((x, y - 0.12 * (1 if y > 0 else -1), 0.407), (x, y - 0.12 * (1 if y > 0 else -1), 0.4125), 0.006, 'MI_T_chrome', 10)  # bolts
box(-0.012, 0.012, -0.145, 0.145, 0.10, 0.125, 'MI_T_steel', 0.002)                            # cross bar
finish('crew_bench_leg')

# ---------------------------------------------------------------- coat hooks: oak board, six chrome double hooks
box(-0.80, 0.80, -0.022, 0.001, -0.06, 0.06, 'MI_T_oak', 0.004, 3)
for x in (-0.76, 0.76): cyl((x, -0.021, 0), (x, -0.024, 0), 0.006, 'MI_T_chrome', 12)
for i in range(6):
    x = -0.65 + 0.26 * i
    cyl((x, -0.020, 0.0), (x, -0.028, 0.0), 0.016, 'MI_T_chrome', 20)
    rail([(x, -0.027, 0.0), (x, -0.085, 0.0), (x, -0.085, 0.035)], 0.006, 'MI_T_chrome'); ball((x, -0.085, 0.035), 0.0085, 'MI_T_chrome')
    rail([(x, -0.027, -0.005), (x, -0.050, -0.02), (x, -0.050, -0.045)], 0.005, 'MI_T_chrome'); ball((x, -0.050, -0.045), 0.007, 'MI_T_chrome')
finish('crew_coat_hooks')

# ---------------------------------------------------------------- vanity: stone top, two basins, taps, mirror
top = box(-1.30, 1.30, -0.55, 0.002, 0.82, 0.85, 'MI_T_marbleDark', 0.003)
cut(top, [(x - 0.205, x + 0.205, -0.28 - 0.155, -0.28 + 0.155, 0.8, 0.9) for x in (-0.65, 0.65)])
box(-1.298, 1.298, -0.02, 0.001, 0.849, 0.95, 'MI_T_marbleDark', 0.002)                        # upstand
for x in (-0.65, 0.65):
    bs = box(x - 0.22, x + 0.22, -0.28 - 0.17, -0.28 + 0.17, 0.68, 0.825, 'MI_T_whiteGloss', 0.03, 4)
    cut(bs, [(x - 0.20, x + 0.20, -0.28 - 0.15, -0.28 + 0.15, 0.70, 0.9)])
    cyl((x, -0.28, 0.699), (x, -0.28, 0.703), 0.03, 'MI_T_chrome', 16)                         # waste
    rail([(x, -0.28, 0.685), (x, -0.28, 0.50), (x, -0.10, 0.50), (x, 0.003, 0.50)], 0.016, 'MI_T_chrome')   # trap to the wall
    cyl((x, -0.06, 0.848), (x, -0.06, 1.00), 0.018, 'MI_T_chrome', 20)                         # tap + spout + lever
    rail([(x, -0.06, 0.99), (x, -0.20, 0.99), (x, -0.20, 0.96)], 0.010, 'MI_T_chrome')
    box(x - 0.005, x + 0.005, -0.06, 0.04, 1.005, 1.015, 'MI_T_chrome', 0.002)
    cyl((x, -0.06, 0.995), (x, -0.06, 1.012), 0.012, 'MI_T_chrome', 16)
for x in (-1.2, 0.0, 1.2):                                                                     # wall brackets
    box(x - 0.015, x + 0.015, -0.012, 0.002, 0.55, 0.821, 'MI_T_steel', 0.002)
    box(x - 0.015, x + 0.015, -0.50, -0.011, 0.80, 0.821, 'MI_T_steel', 0.002)
    box(x - 0.006, x + 0.006, -0.30, -0.011, 0.56, 0.80, 'MI_T_steel', 0.001, rot=((1, 0, 0), -38, (x, -0.011, 0.56)))
fr = box(-1.27, 1.27, -0.016, 0.001, 0.98, 2.02, 'MI_T_steel', 0.002)                          # mirror frame + glass
cut(fr, [(-1.25, 1.25, -0.03, 0.01, 1.0, 2.0)])
box(-1.255, 1.255, -0.010, -0.004, 0.995, 2.005, 'MI_T_liftMirror', 0.0)
finish('crew_vanity')

# ---------------------------------------------------------------- showers: three tiled cubicles, glass fronts
SW, SD, NS = FU.SHOWER_W, FU.SHOWER_D, 3
X0 = -SW * NS / 2
for i in range(NS + 1): box(X0 + SW * i - 0.04, X0 + SW * i + 0.04, -SD, 0.02, 0.0, 2.10, 'MI_T_tile', 0.004)
for j in range(NS):
    a, b = X0 + SW * j + 0.04, X0 + SW * (j + 1) - 0.04; xm = (a + b) / 2
    box(a - 0.005, b + 0.005, -SD + 0.002, 0.01, 0.0, 0.07, 'MI_T_tileDark', 0.003)              # tray
    box(xm - 0.35, xm + 0.35, -0.15, -0.09, 0.065, 0.0725, 'MI_T_chrome', 0.001)                 # linear drain
    for k in range(10): box(xm - 0.33 + 0.07 * k, xm - 0.30 + 0.07 * k, -0.145, -0.095, 0.0723, 0.0728, 'MI_T_dark', 0.0)
    rail([(xm, 0.01, 2.17), (xm, -0.38, 2.17)], 0.011, 'MI_T_chrome')                            # arm + head
    cyl((xm, 0.001, 2.17), (xm, -0.012, 2.17), 0.035, 'MI_T_chrome', 20)
    cyl((xm, -0.38, 2.172), (xm, -0.38, 2.12), 0.010, 'MI_T_chrome', 12)
    cyl((xm, -0.38, 2.125), (xm, -0.38, 2.105), 0.11, 'MI_T_chrome', 32, r2=0.10)
    box(xm - 0.08, xm + 0.08, -0.012, 0.002, 1.05, 1.25, 'MI_T_chrome', 0.003)                   # mixer plate + knob
    cyl((xm, -0.011, 1.15), (xm, -0.05, 1.15), 0.025, 'MI_T_chrome', 20)
    box(xm - 0.006, xm + 0.006, -0.05, -0.04, 1.15, 1.21, 'MI_T_chrome', 0.002)
    box(b - 0.002, b + 0.06, -0.20, -0.08, 1.30, 1.32, 'MI_T_chrome', 0.002)                      # soap shelf on the partition
finish('crew_shower_bank')
GD, GH, GZ = 0.80, 1.95, 0.075                                                                  # door (crew_furnish: hinge at a + 0.004)
for j in range(NS):
    a, b = X0 + SW * j + 0.04, X0 + SW * (j + 1) - 0.04
    pa = a + 0.004 + GD + 0.006
    box(pa, b + 0.003, -SD + 0.004, -SD + 0.012, GZ - 0.007, GZ + GH, 'MI_T_glass', 0.0)          # fixed panel (into the tile)
    box(pa - 0.002, b + 0.004, -SD + 0.001, -SD + 0.015, 0.065, GZ + 0.015, 'MI_T_chrome', 0.001)  # U channel
    box(b - 0.012, b + 0.004, -SD + 0.0015, -SD + 0.0145, GZ + 0.014, GZ + GH, 'MI_T_chrome', 0.001)  # wall channel
finish('crew_shower_glass')
box(0.0, GD, -0.004, 0.004, 0.0, GH, 'MI_T_glass', 0.0)
for z in (0.25, 1.62): box(-0.020, 0.045, -0.012, 0.012, z, z + 0.08, 'MI_T_chrome', 0.003)
for y in (-0.03, 0.03): cyl((0.74, y, 0.95), (0.74, y, 1.25), 0.009, 'MI_T_chrome', 16)
for z in (0.98, 1.22): cyl((0.74, -0.031, z), (0.74, 0.031, z), 0.006, 'MI_T_chrome', 12)
finish('crew_shower_door_glass')

# ---------------------------------------------------------------- WCs: two cubicles, panels on feet, wall-hung pans
WW, WD = FU.WC_W, FU.WC_D
box(-WW + 0.005, WW - 0.005, -0.20, 0.01, 0.0, 1.10, 'MI_T_tile', 0.003)                       # duct
for x in (-WW + 0.009, 0.0, WW - 0.009):
    p = box(x - 0.009, x + 0.009, -WD - 0.01, 0.0, 0.15, 2.02, 'MI_T_navy', 0.002)
    cut(p, [(x - 0.02, x + 0.02, -0.203, 0.02, 0.0, 1.103)])
    for y in (-0.40, -WD + 0.06): cyl((x, y, 0.0), (x, y, 0.155), 0.014, 'MI_T_chrome', 16)
for (a, b) in ((-WW, -1.05), (-0.364, 0.300), (0.986, WW)):                                     # front pilasters
    box(a, b, -WD - 0.024, -WD - 0.006, 0.15, 2.025, 'MI_T_navy', 0.002)
    cyl(((a + b) / 2, -WD - 0.015, 0.0), ((a + b) / 2, -WD - 0.015, 0.155), 0.014, 'MI_T_chrome', 16)
box(-WW, WW, -WD - 0.032, -WD + 0.002, 2.02, 2.06, 'MI_T_chrome', 0.003)                       # head rail
for j in range(2):
    xm = -WW / 2 + WW * j
    pan = box(xm - 0.18, xm + 0.18, -0.75, -0.19, 0.27, 0.42, 'MI_T_whiteGloss', 0.07, 5)
    cut(pan, [(xm - 0.14, xm + 0.14, -0.70, -0.30, 0.32, 0.5)])
    box(xm - 0.185, xm + 0.185, -0.76, -0.23, 0.419, 0.437, 'MI_T_whiteGloss', 0.008, 3)        # seat
    box(xm - 0.18, xm + 0.18, -0.30, -0.20, 0.436, 0.70, 'MI_T_whiteGloss', 0.008, 3, rot=((1, 0, 0), -12, (xm, -0.25, 0.436)))  # lid up
    box(xm - 0.12, xm + 0.12, -0.212, -0.195, 0.93, 1.07, 'MI_T_chrome', 0.003)                 # flush plate
    box(xm - 0.05, xm - 0.005, -0.2125, -0.211, 0.96, 1.04, 'MI_T_steel', 0.0)
    box(xm + 0.005, xm + 0.05, -0.2125, -0.211, 0.96, 1.04, 'MI_T_steel', 0.0)
    px = xm + WW / 2 - 0.018                                                                    # roll holder on the panel
    cyl((px + 0.001, -0.55, 0.70), (px - 0.06, -0.55, 0.70), 0.006, 'MI_T_chrome', 12)
    cyl((px - 0.01, -0.55, 0.70), (px - 0.11, -0.55, 0.70), 0.055, 'MI_T_whiteGloss', 24)
    cyl((px + 0.001, -0.55, 0.70), (px - 0.004, -0.55, 0.70), 0.025, 'MI_T_chrome', 16)
    box(xm - 0.25, xm + 0.25, -0.012, 0.002, 1.25, 1.75, 'MI_T_tile', 0.002)                    # (back wall tile panel)
finish('crew_wc_bank')
WDW = 0.68
box(0.002, 0.002 + WDW, -0.009, 0.009, 0.17, 2.00, 'MI_T_navy', 0.002)
for z in (0.30, 1.75): box(-0.025, 0.04, -0.011, 0.011, z, z + 0.08, 'MI_T_chrome', 0.002)       # hinges (into the pilaster)
for y in (-1, 1):
    cyl((0.62, 0.0, 1.0), (0.62, y * 0.035, 1.0), 0.018, 'MI_T_chrome', 20)                     # turn + indicator
    cyl((0.62, y * 0.034, 1.0), (0.62, y * 0.045, 1.0), 0.010, 'MI_T_chrome', 12)
    box(0.60, 0.64, y * 0.0085, y * 0.0105, 1.06, 1.08, 'MI_T_signGreen', 0.0)
finish('crew_wc_door')

# ---------------------------------------------------------------- staff security
for s in (-1, 1):                                                                              # walk-through scanner
    box(s * 0.38, s * 0.50, -0.30, 0.30, 0.02, 2.20, 'MI_T_offwhite', 0.006)
    box(s * 0.36, s * 0.52, -0.34, 0.34, 0.0, 0.025, 'MI_T_steel', 0.004)
    box(s * 0.3785, s * 0.3815, -0.02, 0.02, 1.0, 1.9, 'MI_T_signGreen', 0.0)
    box(s * 0.36, s * 0.52, -0.302, -0.296, 0.10, 0.18, 'MI_T_dark', 0.0)
box(-0.505, 0.505, -0.31, 0.31, 2.03, 2.25, 'MI_T_offwhite', 0.008)
box(-0.15, 0.15, -0.314, -0.308, 2.08, 2.20, 'MI_T_screenBlack', 0.001)
for x in (-0.10, 0.10): box(x - 0.025, x + 0.025, -0.3145, -0.313, 2.12, 2.16, 'MI_T_signGreen' if x < 0 else 'MI_T_signRed', 0.0)
finish('crew_scanner')

body = box(-0.45, 0.45, -0.80, 0.80, 0.06, 1.35, 'MI_T_offwhite', 0.01)                       # bag X-ray
cut(body, [(-0.33, 0.33, -0.9, 0.9, 0.70, 1.10)])
for x in (-0.38, 0.38):
    for y in (-0.70, 0.70): box(x - 0.04, x + 0.04, y - 0.04, y + 0.04, 0.0, 0.065, 'MI_T_dark', 0.004)
box(-0.30, 0.30, -0.85, 0.85, 0.698, 0.722, 'MI_T_rubber', 0.002)                              # belt
for y in (-0.78, 0.78):                                                                        # curtains
    for k in range(10): box(-0.33 + 0.066 * k + 0.001, -0.33 + 0.066 * (k + 1) - 0.001, y - 0.002, y + 0.002, 0.74, 1.105, 'MI_T_rubber', 0.0)
box(-0.452, 0.452, -0.62, 0.62, 1.30, 1.31, 'MI_T_navy', 0.0)                                  # stripe
for (y0, y1) in ((0.79, 1.9), (-2.2, -0.79)):                                                  # roller tables
    for s in (-1, 1): box(s * 0.30, s * 0.33, y0, y1, 0.66, 0.71, 'MI_T_steel', 0.002)
    n = int((y1 - y0 - 0.06) / 0.08)
    for k in range(n):
        y = y0 + 0.05 + 0.08 * k
        if abs(y) > 0.82: cyl((-0.305, y, 0.70), (0.305, y, 0.70), 0.02, 'MI_T_chrome', 14)
    ye = y1 - 0.04 if y0 > 0 else y0 + 0.04
    for s in (-1, 1): box(s * 0.30, s * 0.33, ye - 0.02, ye + 0.02, 0.0, 0.661, 'MI_T_steel', 0.002)
    box(-0.30, 0.30, ye - 0.015, ye + 0.015, 0.12, 0.15, 'MI_T_steel', 0.002)
box(0.10, 0.16, -0.10, 0.10, 1.349, 1.45, 'MI_T_dark', 0.003)                                  # monitor
box(-0.05, 0.40, -0.03, 0.0, 1.44, 1.72, 'MI_T_dark', 0.004, rot=((1, 0, 0), 12, (0, -0.015, 1.44)))
box(0.0, 0.35, -0.032, -0.029, 1.46, 1.70, 'MI_T_screenBlack', 0.0, rot=((1, 0, 0), 12, (0, -0.015, 1.44)))
cyl((-0.30, -0.799, 1.20), (-0.30, -0.83, 1.20), 0.025, 'MI_T_signRed', 20)                     # e-stop
cyl((-0.30, -0.799, 1.20), (-0.30, -0.808, 1.20), 0.04, 'MI_T_signGreen', 20)
finish('crew_xray')

box(-0.40, 0.40, -0.30, 0.30, 0.72, 0.75, 'MI_T_steel', 0.004)                                 # tray table + trays
for x in (-0.37, 0.37):
    for y in (-0.27, 0.27): box(x - 0.02, x + 0.02, y - 0.02, y + 0.02, 0.0, 0.721, 'MI_T_steel', 0.003)
box(-0.37, 0.37, -0.27, 0.27, 0.15, 0.17, 'MI_T_steel', 0.003)
for i in range(5):
    w = 0.25 - 0.003 * i; z = 0.749 + 0.026 * i
    t = box(-w, w, -0.18 + 0.003 * i, 0.18 - 0.003 * i, z, z + 0.06, 'MI_T_dark', 0.008)
    if i == 4: cut(t, [(-w + 0.01, w - 0.01, -0.17, 0.17, z + 0.01, z + 0.1)])
finish('crew_tray_table')

box(-0.10, 0.10, -0.70, 0.70, 0.0, 1.0, 'MI_T_steel', 0.01)                                    # badge gate post
box(-0.06, 0.06, -0.62, -0.50, 0.999, 1.012, 'MI_T_screenBlack', 0.002)
box(-0.08, 0.08, -0.69, -0.66, 0.85, 0.92, 'MI_T_dark', 0.002)
box(-0.02, 0.02, -0.705, -0.699, 0.88, 0.89, 'MI_T_signGreen', 0.0)
box(-0.101, 0.101, -0.70, 0.70, 0.40, 0.41, 'MI_T_navy', 0.0)
finish('crew_badgegate_post')
cyl((-0.02, 0.0, 0.50), (-0.02, 0.0, 1.00), 0.03, 'MI_T_chrome', 20)                            # flap: hub in the post + glass
box(0.005, 0.28, -0.006, 0.006, 0.45, 1.05, 'MI_T_glass', 0.03, 4)
finish('crew_badgegate_flap_glass')

box(-0.80, 0.80, -0.375, 0.375, 0.72, 0.75, 'MI_T_oak', 0.004, 3)                             # staff desk
for x in (-0.76, 0.76):
    box(x - 0.025, x + 0.025, -0.34, 0.34, 0.0, 0.721, 'MI_T_steel', 0.003)
box(-0.735, 0.735, 0.30, 0.32, 0.30, 0.721, 'MI_T_steel', 0.002)
box(-0.10, 0.10, 0.05, 0.20, 0.749, 0.757, 'MI_T_dark', 0.003)                                # monitor + keyboard
box(-0.02, 0.02, 0.14, 0.17, 0.75, 1.0, 'MI_T_dark', 0.004)
box(-0.30, 0.30, 0.11, 0.14, 0.92, 1.26, 'MI_T_dark', 0.004)
box(-0.285, 0.285, 0.108, 0.111, 0.935, 1.245, 'MI_T_screenBlack', 0.0)
box(-0.22, 0.22, -0.20, -0.06, 0.749, 0.765, 'MI_T_dark', 0.003)
box(0.30, 0.36, -0.15, -0.07, 0.749, 0.762, 'MI_T_dark', 0.006)
finish('crew_sec_desk')

for k in range(5):                                                                             # office chair: star base ...
    a = math.radians(72 * k); d = Vector((math.cos(a), math.sin(a), 0))
    box(0.0, 0.30, -0.02, 0.02, 0.06, 0.09, 'MI_T_dark', 0.008, rot=((0, 0, 1), 72 * k, (0, 0, 0)))
    cyl(tuple(d * 0.29 + Vector((0, 0, 0.06))), tuple(d * 0.29 + Vector((0, 0, 0.035))), 0.008, 'MI_T_steel', 8)
    ball(tuple(d * 0.29 + Vector((0, 0, 0.028))), 0.028, 'MI_T_black')
cyl((0, 0, 0.06), (0, 0, 0.40), 0.03, 'MI_T_dark', 20)
cyl((0, 0, 0.20), (0, 0, 0.42), 0.022, 'MI_T_chrome', 16)
box(-0.12, 0.12, -0.15, 0.15, 0.40, 0.43, 'MI_T_dark', 0.004)
box(-0.24, 0.24, -0.23, 0.22, 0.42, 0.50, 'MI_T_fabricGrey', 0.03, 4)
finish('crew_chair_base')
box(-0.03, 0.03, 0.10, 0.25, 0.405, 0.425, 'MI_T_dark', 0.004)                                  # ... and its back
box(-0.03, 0.03, 0.235, 0.26, 0.41, 0.62, 'MI_T_dark', 0.004)
box(-0.22, 0.22, 0.24, 0.30, 0.58, 1.05, 'MI_T_fabricGrey', 0.03, 4)
finish('crew_chair_back')

# ---------------------------------------------------------------- crew stair: 42 mm steel handrails, both sides, mounted
W = lambda px, py, pz: (-px, -pz, py)                                                          # plan -> Blender
R, LAND = 0.021, C.F0 + C.NR * C.RISE
h1 = lambda x: C.F0 + C.RISE + (C.SX_FOOT - x) / C.GO * C.RISE + 0.9                          # flight 1 nosing line + 0.9
h2 = lambda x: LAND + C.RISE + (x - C.SX_LAND) / C.GO * C.RISE + 0.9


def stair_rail(z, xa, xb, h, ext_a, ext_b, mount_z):
    """rail at plan z from xa to xb on the nosing line h(x), straight ends (ext) and a bracket every ~1.1 m to mount_z"""
    pts = [(xa + ext_a, h(xa)), (xa, h(xa)), (xb, h(xb)), (xb + ext_b, h(xb))]
    rail([W(x, y, z) for x, y in pts], R, 'MI_T_steel')
    for x, y in (pts[0], pts[-1]): ball(W(x, y, z), R, 'MI_T_steel', 16)
    n = max(2, int(abs(xb - xa) / 1.1) + 1)
    for i in range(n + 1):
        x = xa + (xb - xa) * i / n; y = h(x) - 0.06
        cyl(W(x, h(x) - R + 0.004, z), W(x, y, z), 0.008, 'MI_T_steel', 12)
        cyl(W(x, y, z), W(x, y, mount_z), 0.008, 'MI_T_steel', 12)
        ball(W(x, y, z), 0.008, 'MI_T_steel', 10)
        s = 1 if mount_z > z else -1
        cyl(W(x, y, mount_z - s * 0.008), W(x, y, mount_z + s * 0.003), 0.03, 'MI_T_steel', 20)   # rose / clamp (into the face)


stair_rail(41.25, C.SX_FOOT, C.SX_LAND, h1, 0.30, -0.30, 41.305)     # flight 1: north, on its glass
stair_rail(40.045, C.SX_FOOT, C.SX_LAND, h1, 0.30, -0.25, 39.95)     # flight 1: south, on flight 2's side
stair_rail(39.90, C.SX_LAND, C.SX_FOOT, h2, -0.25, 0.30, 39.96)      # flight 2: north, on its glass
stair_rail(38.64, C.SX_LAND, C.SX_FOOT, h2, -0.30, 0.30, C.ZK + 0.075)  # flight 2: south, on the wall
finish('crew_stair_rails')

# ---------------------------------------------------------------- check file: all side by side (rails where they stand)
bpy.ops.object.select_all(action='DESELECT')
for i, (n, o) in enumerate(DONE.items()):
    if n != 'crew_stair_rails': o.location = (4.0 * (i % 8), 6.0 * (i // 8), 0)
    o.select_set(True)
bpy.ops.export_scene.gltf(filepath=CHK + '/crew_furniture.glb', use_selection=True, export_format='GLB', export_apply=True)
bpy.ops.wm.save_as_mainfile(filepath=REPO + '/Art/CrewArea/CrewFurniture.blend')
print('ADP_FURN done %d models: %s' % (len(DONE), ' '.join('%s:%d' % (n, len(o.data.polygons)) for n, o in DONE.items())))
