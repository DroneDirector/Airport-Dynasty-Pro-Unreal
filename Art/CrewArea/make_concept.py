# Crew section concept (owner 2026-12-04): quick EEVEE render, west end of F1-TAXFREE-UNDER. Not a game asset.
#   F:/Tools/Blender-4.2/blender.exe -b --python Art/CrewArea/make_concept.py
# Local x 0..62 = terminal x -241..-179 (lounge 12..50, standby rest room 50..62); y 0 = outside (landside) wall (terminal z 8), y 44 = baggage hall wall (z 52).
import bpy, bmesh, math, os
from mathutils import Vector, Matrix

OUT = 'F:/ADP-Export/crewarea'
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene
L, DP, H = 62.0, 44.0, 5.4
LX = 50.0                            # lounge east wall = rest room west wall          # length, depth, floor-to-ceiling
T = 0.2                              # wall thickness

def mat(name, col, rough=0.5, metal=0.0, alpha=1.0, emit=None):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*col, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    if alpha < 1:
        b.inputs['Alpha'].default_value = alpha; m.surface_render_method = 'BLENDED'
    if emit:
        b.inputs['Emission Color'].default_value = (*emit[0], 1)
        b.inputs['Emission Strength'].default_value = emit[1]
    return m

M = dict(
    wall=mat('wall', (0.72, 0.72, 0.70), 0.6),
    accent=mat('accent', (0.16, 0.32, 0.45), 0.5),
    floor=mat('floor', (0.55, 0.53, 0.50), 0.35),
    wood=mat('wood', (0.58, 0.40, 0.24), 0.4),
    oakfl=mat('oakfl', (0.50, 0.36, 0.22), 0.45),
    tile=mat('tile', (0.80, 0.82, 0.83), 0.2),
    steel=mat('steel', (0.75, 0.76, 0.78), 0.25, 1.0),
    dark=mat('dark', (0.06, 0.06, 0.07), 0.4, 0.5),
    sofa=mat('sofa', (0.28, 0.30, 0.33), 0.8),
    chair=mat('chair', (0.85, 0.45, 0.12), 0.5),
    locker=mat('locker', (0.30, 0.45, 0.55), 0.35, 0.6),
    glass=mat('glass', (0.75, 0.88, 0.95), 0.05, alpha=0.3),
    green=mat('green', (0.1, 0.8, 0.2), 0.3, emit=((0.1, 1, 0.2), 4)),
    tv=mat('tv', (0.05, 0.1, 0.2), 0.1, emit=((0.25, 0.45, 0.8), 2.5)),
    lamp=mat('lamp', (1, 1, 1), 0.3, emit=((1, 0.95, 0.88), 10)),
    yellow=mat('yellow', (0.95, 0.75, 0.05), 0.5),
    concrete=mat('concrete', (0.45, 0.45, 0.44), 0.85),
    text=mat('text', (0.02, 0.02, 0.025), 0.6),                       # dark labels on light floors
    textlt=mat('textlt', (0.9, 0.85, 0.6), 0.5, emit=((1, 0.9, 0.6), 0.6)),  # pale labels on dark floors
    carpet=mat('carpet', (0.07, 0.08, 0.11), 0.95),
    pod=mat('pod', (0.55, 0.57, 0.60), 0.3),
    recl=mat('recl', (0.16, 0.12, 0.10), 0.7),
    fabric=mat('fabric', (0.12, 0.13, 0.16), 0.9),
    glow=mat('glow', (0.3, 0.2, 0.1), 0.5, emit=((1, 0.6, 0.3), 3)),
    blue=mat('blue', (0.05, 0.1, 0.2), 0.5, emit=((0.2, 0.4, 1.0), 2)),
    plant=mat('plant', (0.15, 0.45, 0.18), 0.7),
)

def box(name, x0, x1, y0, y1, z0, z1, m):
    me = bpy.data.meshes.new(name); bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bm.transform(Matrix.Diagonal((x1 - x0, y1 - y0, z1 - z0, 1)))
    bm.transform(Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)))
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o); o.data.materials.append(m); return o

def wall_x(name, y, x0, x1, gaps=(), m=None, h=H):
    """wall running along x at y, gaps = [(gx0, gx1, door_h)]"""
    xs = [x0]
    for g in sorted(gaps): xs += [g[0], g[1]]
    xs.append(x1)
    for i in range(0, len(xs), 2):
        if xs[i + 1] - xs[i] > 0.01: box(f'{name}{i}', xs[i], xs[i + 1], y - T / 2, y + T / 2, 0, h, m or M['wall'])
    for g in gaps: box(f'{name}lint{g[0]:.0f}', g[0], g[1], y - T / 2, y + T / 2, g[2], h, m or M['wall'])

def wall_y(name, x, y0, y1, gaps=(), m=None, h=H):
    ys = [y0]
    for g in sorted(gaps): ys += [g[0], g[1]]
    ys.append(y1)
    for i in range(0, len(ys), 2):
        if ys[i + 1] - ys[i] > 0.01: box(f'{name}{i}', x - T / 2, x + T / 2, ys[i], ys[i + 1], 0, h, m or M['wall'])
    for g in gaps: box(f'{name}lint{g[0]:.0f}', x - T / 2, x + T / 2, g[0], g[1], g[2], h, m or M['wall'])

def badge(name, x, y, side=1):
    """card reader on a post beside a door"""
    box(name, x - 0.05, x + 0.05, y + side * 0.12, y + side * 0.16, 1.1, 1.3, M['dark'])
    box(name + 'led', x - 0.02, x + 0.02, y + side * 0.165, y + side * 0.17, 1.25, 1.28, M['green'])

def label(txt, x, y, size=1.1, light=False):
    cu = bpy.data.curves.new(txt, 'FONT'); cu.body = txt; cu.size = size; cu.align_x = 'CENTER'; cu.extrude = 0.01
    o = bpy.data.objects.new(txt, cu); sc.collection.objects.link(o); o.location = (x, y, 0.03)
    o.data.materials.append(M['textlt' if light else 'text']); o['label'] = 1; return o

def obox(name, cx, cy, cz, sx, sy, sz, m, rx=0.0):
    """box centred on its own origin, tilted rx about x (for sloped parts)"""
    o = box(name, -sx / 2, sx / 2, -sy / 2, sy / 2, -sz / 2, sz / 2, m)
    o.location = (cx, cy, cz); o.rotation_euler.x = rx; return o

# ---- ground outside + baggage hall stub + floors
box('outside', -20, 75, -30, 0, -0.2, -0.02, M['concrete'])
box('baghall', -20, 75, DP, DP + 16, -0.05, 0, M['concrete'])
box('floor', 0, L, 0, DP, -0.05, 0, M['floor'])
box('loungefl', 12, LX, 13, DP, 0, 0.01, M['oakfl'])

# ---- outer walls (outside wall y=0 with the crew entrance door x 4..6.4)
wall_x('wout', 0, 0, L, gaps=[(4.0, 6.4, 2.6)], m=M['accent'])
box('entrglass', 4.0, 6.4, -0.03, 0.03, 0, 2.6, M['glass'])
box('canopy', 2.5, 7.9, -2.5, 0, 3.0, 3.2, M['steel'])
badge('b_out', 6.7, 0, -1)
wall_x('wbag', DP, 0, L, gaps=[(8.4, 10.8, 2.6)])
badge('b_bag', 11.0, DP, -1)
wall_y('wwest', 0, 0, DP)
wall_y('weast', L, 0, DP)

# ---- entrance + staff security (x 0..12, y 0..10)
wall_y('wsec', 12, 0, 10)
box('xray', 2.0, 3.0, 4.0, 7.5, 0, 1.4, M['steel'])                     # X-ray for bags
box('xbelt', 2.1, 2.9, 2.5, 9.0, 0.75, 0.8, M['dark'])
for a in (0, 1):                                                       # walk-through arch
    box(f'arch{a}', 4.6 + a * 1.0, 4.75 + a * 1.0, 5.2, 5.8, 0, 2.2, M['steel'])
box('archtop', 4.6, 5.75, 5.2, 5.8, 2.2, 2.4, M['steel'])
box('guarddesk', 7.5, 10.5, 3.5, 4.3, 0, 1.1, M['wood'])
for i in range(3):                                                     # badge turnstiles
    gx = 4.0 + i * 1.6
    box(f'gate{i}', gx, gx + 0.3, 9.2, 9.9, 0, 1.0, M['steel'])
    box(f'gatel{i}', gx + 0.3, gx + 1.2, 9.5, 9.55, 0.8, 1.0, M['glass'])
    box(f'gateled{i}', gx + 0.05, gx + 0.25, 9.3, 9.4, 1.0, 1.02, M['green'])
wall_x('wsecn', 10, 0, 12, gaps=[(3.8, 9.0, 2.6)], m=M['glass'], h=2.6)

# ---- changing rooms (y 0..10, x 12..50): 6 rooms of 6.33 m, door on the corridor side
CH = ['GROUND CREW M', 'GROUND CREW F', 'CABIN CREW + PILOTS M', 'CABIN CREW + PILOTS F', 'CLEANING + CATERING M', 'CLEANING + CATERING F']
cw = (L - 12) / 6
for i, nm in enumerate(CH):
    x0 = 12 + i * cw; x1 = x0 + cw
    if i: wall_y(f'wch{i}', x0, 0, 10)
    box(f'chfl{i}', x0, x1, 0, 10, 0, 0.01, M['tile'])
    for k in range(7):                                                 # lockers on the side wall
        lx = x0 + 0.4 + k * 0.55
        box(f'lock{i}_{k}', lx, lx + 0.5, 0.15, 0.7, 0, 2.0, M['locker'])
        box(f'lockh{i}_{k}', lx + 0.4, lx + 0.43, 0.68, 0.72, 1.0, 1.2, M['steel'])
    box(f'bench{i}', x0 + 0.6, x1 - 1.6, 2.2, 2.6, 0.42, 0.48, M['wood'])
    for k in range(2):
        box(f'benchleg{i}{k}', x0 + 0.8 + k * (cw - 2.8), x0 + 0.9 + k * (cw - 2.8), 2.3, 2.5, 0, 0.42, M['steel'])
    for k in range(3):                                                 # shower cubicles at the back
        sx = x1 - 1.4
        sy = 3.6 + k * 1.3
        box(f'shw{i}{k}', sx, x1 - T / 2, sy, sy + 0.05, 0, 2.1, M['glass'])
    box(f'shwfl{i}', x1 - 1.4, x1 - T / 2, 3.6, 7.5, 0.01, 0.03, M['dark'])
    box(f'wc{i}', x0 + 0.3, x0 + 2.4, 7.6, 9.6, 0, 2.4, M['wall'])           # toilet box
    label(nm.split(' M')[0].split(' F')[0], (x0 + x1) / 2, 5.0, 0.5)
    label(nm[-1], (x0 + x1) / 2, 3.9, 0.8)
wall_x('wchn', 10, 12, L, gaps=[(12 + i * cw + 2.6, 12 + i * cw + 3.8, 2.4) for i in range(6)])
for i in range(6): badge(f'b_ch{i}', 12 + i * cw + 4.0, 10, 1)

# ---- corridor y 10..13, full length (crew only)
box('corrfl', 0, L, 10, 13, 0, 0.01, M['tile'])
label('CREW CORRIDOR', 31, 11.1, 0.8)
wall_x('wcorr', 13, 12, LX, gaps=[(20, 24, 2.8), (40, 44, 2.8)], m=M['glass'], h=3.0)   # stair/lift block fully open to the corridor (owner 12-04)

# ---- stair + lift block (x 0..12, y 13..44): crew stair + lift to F2, corridor to the apron
wall_y('wblk', 12, 13, DP, gaps=[(24, 27, 2.8)])
N = 38; run = 0.29
for k in range(N):                                                     # straight crew stair up to F2 (6.0 m)
    y0 = 14.0 + k * run
    box(f'step{k}', 0.4, 2.6, y0, y0 + run + 0.02, k * 6.0 / N, (k + 1) * 6.0 / N, M['wood'])
slope = math.atan2(6.0, N * run); rl = math.hypot(6.0, N * run)
obox('stairrail', 2.675, 14.0 + N * run / 2, 3.95, 0.05, rl, 0.08, M['steel'], slope)
for k in range(2):                                                     # two crew lifts
    lx = 4.0 + k * 3.0
    box(f'lift{k}', lx, lx + 2.6, 14.0, 16.8, 0, H, M['glass'])
    box(f'liftcar{k}', lx + 0.3, lx + 2.3, 14.3, 16.5, 0, 2.4, M['steel'])
    box(f'liftdoor{k}', lx + 0.75, lx + 1.85, 16.8, 16.9, 0, 2.2, M['dark'])
    badge(f'b_lift{k}', lx + 2.1, 16.8, 1)
label('CREW STAIR', 1.5, 26.5, 0.4)
label('UP TO GATES', 1.5, 25.8, 0.4)
label('2 CREW LIFTS', 6.8, 18.3, 0.5)
wall_y('wapr', 7.6, 27, DP)                                            # corridor to the apron
box('aprfl', 7.6, 11.6, 27, DP, 0, 0.01, M['tile'])
label('TO APRON', 9.6, 36, 0.6)
label('Ramp 9 >', 9.6, 35, 0.45)
# marked crew walkway across the baggage hall to Ramp services 9 (its door onto the apron)
for s in (8.4, 10.8):
    box(f'walk{s}', s - 0.08, s + 0.08, DP, DP + 16, 0, 0.008, M['yellow'])
for k in range(10):
    box(f'zebra{k}', 8.5, 10.7, DP + 1 + k * 1.5, DP + 1.6 + k * 1.5, 0, 0.008, M['yellow'])
label('BAGGAGE HALL', 31, DP + 7, 1.4)

# ---- crew lounge (x 12..50, y 13..44)
label('CREW LOUNGE', 26, 30.3, 1.4)
# kitchen along the east wall
box('kcounter', 47.6, 49.9, 15, 41, 0, 0.92, M['wall'])
box('ktop', 47.5, 49.9, 15, 41, 0.92, 0.96, M['dark'])
box('kupper', 49.3, 49.9, 15, 41, 1.6, 2.4, M['wood'])
for k in range(4):
    box(f'coffee{k}', 48.0, 48.6, 17 + k * 1.2, 17.8 + k * 1.2, 0.96, 1.6, M['steel'])
box('fridge', 47.9, 49.9, 38.0, 41.0, 0, 2.1, M['steel'])
box('island', 42.0, 44.0, 19, 35, 0, 0.92, M['wood'])
box('islandtop', 41.9, 44.1, 19, 35, 0.92, 0.96, M['tile'])
for k in range(8):
    box(f'stool{k}', 41.0, 41.5, 20 + k * 1.9, 20.5 + k * 1.9, 0, 0.75, M['chair'])
label('KITCHEN', 45.5, 42.5, 0.6)
# dining tables, 4 chairs each
for i in range(4):
    for j in range(4):
        tx = 15.5 + i * 6.0; ty = 15.5 + j * 3.6
        box(f'tab{i}{j}', tx, tx + 1.6, ty, ty + 1.0, 0.72, 0.76, M['wood'])
        box(f'tleg{i}{j}', tx + 0.7, tx + 0.9, ty + 0.4, ty + 0.6, 0, 0.72, M['steel'])
        for dx, dy in ((0.15, -0.55), (0.95, -0.55), (0.15, 1.1), (0.95, 1.1)):
            cx, cy = tx + dx, ty + dy
            box(f'ch{i}{j}{dx}{dy}', cx, cx + 0.48, cy, cy + 0.45, 0.42, 0.47, M['chair'])
            by = cy - 0.05 if dy < 0 else cy + 0.45
            box(f'chb{i}{j}{dx}{dy}', cx, cx + 0.48, by, by + 0.05, 0.47, 0.9, M['chair'])
            for lx in (cx + 0.03, cx + 0.42):
                box(f'chl{i}{j}{dx}{dy}{lx}', lx, lx + 0.03, cy + 0.2, cy + 0.23, 0, 0.42, M['steel'])
# sofa corner with TV on the baggage-hall wall
box('rug', 15, 31, 33.5, 43.0, 0.01, 0.02, M['accent'])
box('sofa1', 16, 30, 34.0, 35.0, 0, 0.45, M['sofa'])
box('sofa1b', 16, 30, 33.6, 34.0, 0, 0.9, M['sofa'])
box('sofa2', 15.2, 16.2, 35.0, 41.0, 0, 0.45, M['sofa'])
box('sofa2b', 14.8, 15.2, 34.0, 41.0, 0, 0.9, M['sofa'])
box('sofa3', 28.8, 29.8, 35.0, 41.0, 0, 0.45, M['sofa'])
box('sofa3b', 29.8, 30.2, 34.0, 41.0, 0, 0.9, M['sofa'])
box('ctable', 20, 25, 37, 39, 0, 0.4, M['wood'])
box('tvunit', 18, 27, 43.3, 43.9, 0, 0.5, M['dark'])
box('tv', 19.0, 26.0, 43.75, 43.85, 1.1, 5.0 - 0.95, M['tv'])
label('TV CORNER', 22.5, 40.2, 0.6, light=True)
for px, py in ((13, 14), (13, 42.8), (39.5, 14), (39.5, 42.8)):
    box(f'pot{px}{py}', px, px + 0.6, py, py + 0.6, 0, 0.5, M['dark'])
    box(f'plant{px}{py}', px - 0.1, px + 0.7, py - 0.1, py + 0.7, 0.5, 1.6, M['plant'])
# ---- standby rest room (x 50..62, y 13..44): dark + quiet, recliners and sleep pods, crew only
wall_y('wrest', LX, 13, DP)                                            # solid wall to the lounge/kitchen
wall_x('wrests', 13, LX, L, gaps=[(52.0, 53.6, 2.4)])                  # solid wall + one door from the corridor
badge('b_rest', 53.9, 13, -1)
box('restfl', LX, L, 13, DP, 0, 0.012, M['carpet'])
box('vest1', LX, 55.2, 15.4, 15.5, 0, 2.6, M['fabric'])               # sound/light lock inside the door
box('vest2', 55.1, 55.2, 13, 15.5, 0, 2.6, M['fabric'])
rest_lights = []
for k in range(8):                                                     # 8 recliners in 2 rows, privacy screens
    row, col = divmod(k, 4)
    cx = 51.6 + col * 2.6; cy = 19.5 + row * 6.5
    obox(f'rseat{k}', cx, cy, 0.38, 0.75, 0.9, 0.22, M['recl'])
    obox(f'rback{k}', cx, cy - 0.62, 0.86, 0.72, 0.16, 0.85, M['recl'], math.radians(28))   # leans back 28 deg
    obox(f'rfoot{k}', cx, cy + 0.85, 0.30, 0.75, 0.7, 0.14, M['recl'], math.radians(-12))
    obox(f'rbase{k}', cx, cy, 0.14, 0.5, 0.6, 0.28, M['dark'])
    for sgn in (-1, 1):
        obox(f'rarm{k}{sgn}', cx + sgn * 0.42, cy, 0.55, 0.1, 0.8, 0.3, M['recl'])
    box(f'rscreen{k}', cx + 1.15, cx + 1.2, cy - 1.4, cy + 1.3, 0, 1.5, M['fabric'])
    box(f'rtable{k}', cx - 0.95, cx - 0.6, cy - 0.3, cy + 0.05, 0, 0.55, M['wood'])
    box(f'rlampg{k}', cx - 0.85, cx - 0.7, cy - 0.2, cy - 0.05, 0.55, 0.62, M['glow'])
    li = bpy.data.lights.new(f'RL{k}', 'POINT'); li.energy = 6; li.color = (1, 0.7, 0.4); li.shadow_soft_size = 0.1
    lo = bpy.data.objects.new(f'RL{k}', li); sc.collection.objects.link(lo); lo.location = (cx - 0.78, cy - 0.12, 0.7)
    rest_lights.append(lo)
label('8 RECLINERS', 56, 31.5, 0.55, light=True)
for k in range(4):                                                     # 4 sleep pods on the back wall, 2 x 2 stacked
    col, lev = divmod(k, 2)
    px0 = 52.0 + col * 5.0; px1 = px0 + 2.3; pz0 = 0.15 + lev * 1.35; pz1 = pz0 + 1.25
    py0 = 41.4; py1 = DP - 0.2
    box(f'pbot{k}', px0, px1, py0, py1, pz0, pz0 + 0.08, M['pod'])
    box(f'ptop{k}', px0, px1, py0, py1, pz1 - 0.08, pz1, M['pod'])
    box(f'pl{k}', px0, px0 + 0.08, py0, py1, pz0, pz1, M['pod'])
    box(f'pr{k}', px1 - 0.08, px1, py0, py1, pz0, pz1, M['pod'])
    box(f'pback{k}', px0, px1, py1 - 0.08, py1, pz0, pz1, M['pod'])
    box(f'pmat{k}', px0 + 0.1, px1 - 0.1, py0 + 0.1, py1 - 0.1, pz0 + 0.08, pz0 + 0.22, M['fabric'])
    box(f'pcurt{k}', px1 - 0.6, px1 - 0.1, py0 - 0.02, py0, pz0 + 0.1, pz1 - 0.1, M['fabric'])   # half-drawn curtain
    box(f'pled{k}', px0 + 0.1, px1 - 0.1, py0 + 0.05, py0 + 0.08, pz1 - 0.12, pz1 - 0.1, M['blue'])
    pli = bpy.data.lights.new(f'PL{k}', 'POINT'); pli.energy = 4; pli.color = (1, 0.75, 0.5)
    plo = bpy.data.objects.new(f'PL{k}', pli); sc.collection.objects.link(plo); plo.location = ((px0 + px1) / 2, (py0 + py1) / 2, pz1 - 0.3)
    if lev: box(f'pladder{k}', px1 + 0.05, px1 + 0.12, py0 - 0.25, py0 - 0.15, 0, pz0 + 0.1, M['steel'])
label('4 SLEEP PODS', 56, 39.0, 0.55, light=True)
label('STANDBY REST', 56, 35.5, 0.7, light=True)
label('QUIET', 56, 34.4, 0.6, light=True)
for k in range(3):                                                     # dim warm cove lights only
    li = bpy.data.lights.new(f'RC{k}', 'AREA'); li.energy = 40; li.size = 2.0; li.color = (1, 0.75, 0.5)
    lo = bpy.data.objects.new(f'RC{k}', li); sc.collection.objects.link(lo); lo.location = (56, 18 + k * 9, H - 0.05)
    rest_lights.append(lo)
# lounge windows onto the outside? (no: lounge is inner) -> warm ceiling lights
ceil = box('ceiling', 0, L, 0, DP, H, H + 0.2, M['wall'])
lamps = []
for i in range(9):
    for j in range(5):
        x = 4 + i * 7.0; y = 3 + j * 9.5
        if x + 1.2 > LX and y + 1.2 > 13: continue                     # rest room keeps its own dim light
        lamps.append(box(f'lp{i}{j}', x, x + 1.2, y, y + 1.2, H - 0.03, H, M['lamp']))
        li = bpy.data.lights.new(f'L{i}{j}', 'AREA'); li.energy = 900; li.size = 1.2; li.color = (1, 0.93, 0.85)
        lo = bpy.data.objects.new(f'L{i}{j}', li); sc.collection.objects.link(lo); lo.location = (x + 0.6, y + 0.6, H - 0.05)

# ---- world + sun (13:00 December)
wd = bpy.data.worlds.new('sky'); sc.world = wd; wd.use_nodes = True
nt = wd.node_tree; sky = nt.nodes.new('ShaderNodeTexSky'); sky.sky_type = 'NISHITA'
sky.sun_elevation = math.radians(22); sky.sun_rotation = math.radians(200); sky.sun_intensity = 0.4
nt.links.new(sky.outputs['Color'], nt.nodes['Background'].inputs['Color']); nt.nodes['Background'].inputs['Strength'].default_value = 0.35
sun = bpy.data.lights.new('sun', 'SUN'); sun.energy = 3.2; sun.angle = math.radians(1.5)
so = bpy.data.objects.new('sun', sun); sc.collection.objects.link(so); so.rotation_euler = (math.radians(55), 0, math.radians(200))

sc.render.engine = 'BLENDER_EEVEE_NEXT'
ee = sc.eevee; ee.taa_render_samples = 48; ee.use_raytracing = True; ee.use_shadows = True
sc.render.resolution_x, sc.render.resolution_y = 3840, 2160
sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'
sc.view_settings.exposure = -1.6

def shot(name, loc, tgt, lens):
    cam = bpy.data.cameras.new(name); cam.lens = lens; cam.clip_end = 500
    c = bpy.data.objects.new(name, cam); sc.collection.objects.link(c); c.location = loc
    c.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    sc.camera = c; sc.render.filepath = f'{OUT}/{name}.png'
    bpy.ops.render.render(write_still=True)
    print('RENDERED', sc.render.filepath)

# 1) cutaway from above (no ceiling, labels on)
ceil.hide_render = True
for o in lamps: o.hide_render = True
shot('Crew-overview', (31, -32, 56), (31, 22, 0), 22)
# 2) inside views: ceiling on, labels off
ceil.hide_render = False
for o in lamps: o.hide_render = False
for o in sc.objects:
    if o.get('label'): o.hide_render = True
shot('Crew-lounge', (14.0, 14.5, 1.65), (44, 40, 1.2), 16)
shot('Crew-kitchen', (30, 40, 1.65), (48, 22, 1.2), 18)
shot('Crew-changing', (12 + cw * 0.5, 9.2, 1.65), (12 + cw * 0.9, 1.0, 1.2), 14)
for o in lamps: o.hide_render = True                                   # rest room: its own dim light only
for o in sc.objects:
    if o.type == 'LIGHT' and o.name.startswith('L') and o.name[1:].isdigit(): o.hide_render = True
for nm, a in (('rpW', (LX + 0.11, LX + 0.15, 13.2, DP - 0.1)), ('rpE', (L - 0.15, L - 0.11, 13.2, DP - 0.1)),
              ('rpN', (LX + 0.1, L - 0.1, DP - 0.15, DP - 0.11))):         # dark acoustic panels, rest room only
    box(nm, a[0], a[1], a[2], a[3], 0, H - 0.01, M['fabric'])
box('rceil', LX + 0.1, L - 0.1, 13.1, DP - 0.1, H - 0.08, H - 0.04, M['fabric'])
for k in range(10):                                                    # tiny warm 'star' dots in the dark ceiling
    box(f'rstar{k}', 51 + (k * 3.7) % 10, 51.1 + (k * 3.7) % 10, 15 + k * 2.8, 15.1 + k * 2.8, H - 0.09, H - 0.08, M['glow'])
sc.view_settings.exposure = 0.3
shot('Crew-restroom', (61.0, 37.0, 1.7), (51.5, 17.0, 0.4), 16)
shot('Crew-sleeppods', (56.0, 33.5, 1.5), (55.5, 43.5, 1.0), 18)
sc.view_settings.exposure = -1.6
bpy.ops.wm.save_as_mainfile(filepath=f'{OUT}/CrewAreaConcept.blend')
print('DONE')
