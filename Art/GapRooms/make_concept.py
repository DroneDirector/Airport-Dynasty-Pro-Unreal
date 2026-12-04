# Gap room N1 concept (owner 2026-12-04): quick EEVEE render, inside + outside. Not a game asset.
#   F:/Tools/Blender-4.2/blender.exe -b --python Art/GapRooms/make_concept.py
# x along the terminal (room 0..12.6), y from the facade (0) to the apron wall (13.9), z up. Floor 2 at 6.08.
import bpy, bmesh, math, os
from mathutils import Vector, Matrix

OUT = 'F:/ADP-Export/gaprooms'
os.makedirs(OUT, exist_ok=True)
bpy.ops.wm.read_factory_settings(use_empty=True)
sc = bpy.context.scene

ROOM = os.environ.get('GAPROOM', 'N1')          # N1 (12.6 m) or N7 (11.8 m, two lifts along the side wall)
W = {'N7': 11.8, 'N6': 18.3}.get(ROOM, 12.6)
D, F2, RH = 13.9, 6.08, 12.0
TILT = math.radians(7.5)

def mat(name, col, rough=0.5, metal=0.0, trans=0.0, emit=None, alpha=1.0):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*col, 1)
    b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    b.inputs['Transmission Weight'].default_value = trans
    if trans > 0:
        b.inputs['IOR'].default_value = 1.5
        m.surface_render_method = 'DITHERED'
        m.use_raytrace_refraction = True
    if alpha < 1:
        b.inputs['Alpha'].default_value = alpha
        m.surface_render_method = 'BLENDED'
    if emit:
        b.inputs['Emission Color'].default_value = (*emit[0], 1)
        b.inputs['Emission Strength'].default_value = emit[1]
    return m

M = dict(
    glass=mat('glass', (0.80, 0.90, 0.95), 0.02, trans=1.0),
    tint=mat('tint', (0.35, 0.50, 0.60), 0.03, alpha=0.35),
    fin=mat('fin', (0.85, 0.95, 0.97), 0.02, alpha=0.25),
    steel=mat('steel', (0.75, 0.76, 0.78), 0.25, 1.0),
    dark=mat('dark', (0.06, 0.06, 0.07), 0.4, 0.6),
    white=mat('white', (0.86, 0.87, 0.88), 0.45),
    panel=mat('panel', (0.62, 0.65, 0.68), 0.35, 0.5),
    concrete=mat('concrete', (0.42, 0.42, 0.41), 0.85),
    terrazzo=mat('terrazzo', (0.78, 0.76, 0.72), 0.2),
    oak=mat('oak', (0.55, 0.38, 0.22), 0.4),
    carpet=mat('carpet', (0.20, 0.23, 0.28), 0.9),
    seat=mat('seat', (0.10, 0.22, 0.35), 0.5),
    led=mat('led', (1, 0.85, 0.6), 0.3, emit=((1, 0.8, 0.55), 6)),
    paint=mat('paint', (0.9, 0.75, 0.1), 0.5),
    lamp=mat('lamp', (1, 1, 1), 0.3, emit=((1, 0.95, 0.88), 12)),
)

def box(name, x0, x1, y0, y1, z0, z1, m):
    me = bpy.data.meshes.new(name); bm = bmesh.new()
    bmesh.ops.create_cube(bm, size=1)
    bm.transform(Matrix.Diagonal((x1 - x0, y1 - y0, z1 - z0, 1)))
    bm.transform(Matrix.Translation(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2)))
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(name, me); sc.collection.objects.link(o); o.data.materials.append(m); return o

def link(o): sc.collection.objects.link(o); return o

# ---- ground: apron + terminal floors
box('apron', -80, 90, D, 120, -0.2, 0, M['concrete'])
box('f1floor', 0, W, 0, D + 0.3, -0.05, 0.0, M['terrazzo'])
for x in (W * 0.5,):
    pass
# apron markings: a stand lead-in line + safety line
box('leadin', 30, 30.25, D + 4, 110, 0.0, 0.006, M['paint'])
box('safety', -80, 90, D + 6, D + 6.15, 0.0, 0.006, mat('red', (0.75, 0.1, 0.08), 0.5))

# ---- neighbours (plain): viewport box left x -34..0, gate pod right x 12.6..34
box('viewport_f1', -34, 0, 0, D, 0, F2, M['panel'])
box('viewport_f2glass', -34, 0, D - 0.1, D, F2, RH - 0.4, M['tint'])
box('viewport_f2', -34, 0, 0, D - 0.1, F2, RH - 0.4, M['white'])
box('viewport_roof', -34.3, 0, -0.3, D + 0.4, RH - 0.4, RH, M['panel'])
box('pod_f1', W, 34, 0, D, 0, F2, M['panel'])
for i in range(7):
    box(f'pod_f1win{i}', W + 1 + i * 3, W + 3.4 + i * 3, D, D + 0.02, 0.6, 4.6, M['tint'])
box('pod_f2', W, 34, 0, D, F2, RH - 0.4, M['white'])
box('pod_f2glass', W + 0.5, 33.5, D, D + 0.02, F2 + 0.6, RH - 1.2, M['tint'])
# curved pod roof: a stretched half-cylinder
bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=1, depth=34 - W, location=((W + 34) / 2, D / 2, RH - 0.4),
                                    rotation=(0, math.radians(90), 0))
r = bpy.context.object; r.scale = (1.6, D / 2 + 0.4, 1); r.data.materials.append(M['panel'])
# facade behind (corridor side) above the room
box('facade', -34, 34, -0.4, 0, 0, RH, M['white'])
DX0 = 6.4 if ROOM == 'N7' else 3.6
box('corridor_door', DX0, DX0 + 2.4, -0.02, 0.0, 0, 2.8, M['dark'])
box('corridor_door2', DX0, DX0 + 2.4, -0.02, 0.0, F2, F2 + 2.8, M['dark'])

# ---- the room: floor 2 slab with a round stairwell, stopping 4 m before the glass
SX, SY, SR = (3.5 if ROOM == 'N7' else 3.9), 5.0, 3.2          # spiral stair centre + outer radius (owner 12-04: wide + easy for NPCs)
slab = box('f2slab', 0, W, 0, D - 4, F2 - 0.35, F2, M['white'])
bpy.ops.mesh.primitive_cylinder_add(vertices=96, radius=SR + 0.1, depth=2, location=(SX, SY, F2))
cut = bpy.context.object
mod = slab.modifiers.new('hole', 'BOOLEAN'); mod.object = cut; mod.operation = 'DIFFERENCE'
bpy.context.view_layer.objects.active = slab; bpy.ops.object.modifier_apply(modifier='hole')
bpy.data.objects.remove(cut)
slab.data.materials.clear(); slab.data.materials.append(M['oak'])
top = box('f2edge', 0, W, D - 4.05, D - 4, F2 - 0.35, F2, M['steel'])
# glass balustrade at the void edge + around the stairwell
box('balus_void', 0, W, D - 4.03, D - 4.01, F2, F2 + 1.1, M['fin'])
box('balus_rail', 0, W, D - 4.05, D - 3.99, F2 + 1.1, F2 + 1.15, M['steel'])
bpy.ops.mesh.primitive_cylinder_add(vertices=96, radius=SR + 0.12, depth=1.1, location=(SX, SY, F2 + 0.55), end_fill_type='NOTHING')
g = bpy.context.object; g.data.materials.append(M['fin'])
bm = bmesh.new(); bm.from_mesh(g.data)          # open the ring where the stair arrives (the top step's side)
bmesh.ops.delete(bm, geom=[f for f in bm.faces if math.atan2(f.calc_center_median().y, f.calc_center_median().x) > math.radians(38)
                           and math.atan2(f.calc_center_median().y, f.calc_center_median().x) < math.radians(78)], context='FACES')
bm.to_mesh(g.data); bm.free()

# ---- spiral stair: 36 risers of 169 mm, 11 deg each (396 deg), oak treads on a steel spine, glass + steel handrail
N = 38; RISE = F2 / N; STEP = math.radians(8.6)
AEND = math.radians(40)                  # top landing points at the open lounge side (+x), where the seats were
A0 = AEND - N * STEP
bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=0.22, depth=F2, location=(SX, SY, F2 / 2))
bpy.context.object.data.materials.append(M['steel'])
for i in range(N):
    a = A0 + i * STEP; z = (i + 1) * RISE
    me = bpy.data.meshes.new(f't{i}'); bm = bmesh.new()
    pts = []
    for k in range(6):
        aa = a + STEP * 1.08 * k / 5
        pts.append((math.cos(aa) * 0.15, math.sin(aa) * 0.15)); pts.append((math.cos(aa) * SR, math.sin(aa) * SR))
    inner = [p for j, p in enumerate(pts) if j % 2 == 0]; outer = [p for j, p in enumerate(pts) if j % 2 == 1]
    ring = outer + inner[::-1]
    vb = [bm.verts.new((SX + x, SY + y, z - 0.05)) for x, y in ring]
    vt = [bm.verts.new((SX + x, SY + y, z)) for x, y in ring]
    bm.faces.new(vt); bm.faces.new(vb[::-1])
    n = len(ring)
    for j in range(n):
        bm.faces.new((vb[j], vb[(j + 1) % n], vt[(j + 1) % n], vt[j]))
    bm.to_mesh(me); bm.free()
    o = bpy.data.objects.new(f'tread{i}', me); link(o); me.materials.append(M['oak'])
    # baluster post at the outer edge
    px, py = SX + math.cos(a + STEP / 2) * (SR - 0.06), SY + math.sin(a + STEP / 2) * (SR - 0.06)
    box(f'post{i}', px - 0.012, px + 0.012, py - 0.012, py + 0.012, z, z + 1.0, M['steel'])
me = bpy.data.meshes.new('landing'); bm = bmesh.new(); ring = []
for k in range(9):
    aa = AEND + math.radians(38) * k / 8; ring.append((math.cos(aa) * 0.2, math.sin(aa) * 0.2))
outer = []
for k in range(9):
    aa = AEND + math.radians(38) * k / 8; outer.append((math.cos(aa) * (SR + 0.1), math.sin(aa) * (SR + 0.1)))
pts = outer + ring[::-1]
vb = [bm.verts.new((SX + x, SY + y, F2 - 0.35)) for x, y in pts]; vt = [bm.verts.new((SX + x, SY + y, F2)) for x, y in pts]
bm.faces.new(vt); bm.faces.new(vb[::-1])
for j in range(len(pts)): bm.faces.new((vb[j], vb[(j + 1) % len(pts)], vt[(j + 1) % len(pts)], vt[j]))
bm.to_mesh(me); bm.free(); o = bpy.data.objects.new('landing', me); link(o); me.materials.append(M['oak'])
# helical handrail + glass ribbon
def helix(name, r, dz, m, glass=False):
    me = bpy.data.meshes.new(name); bm = bmesh.new(); prev = None
    steps = N * 4
    for k in range(steps + 1):
        a = A0 + STEP * N * k / steps; z = RISE * N * k / steps + dz
        x, y = SX + math.cos(a) * r, SY + math.sin(a) * r
        if glass:
            v0 = bm.verts.new((x, y, z - 0.9)); v1 = bm.verts.new((x, y, z))
            if prev: bm.faces.new((prev[0], v0, v1, prev[1]))
            prev = (v0, v1)
        else:
            vs = [bm.verts.new((x + math.cos(a) * 0.03 * math.cos(t), y + math.sin(a) * 0.03 * math.cos(t), z + 0.03 * math.sin(t)))
                  for t in [j * math.pi / 3 for j in range(6)]]
            if prev:
                for j in range(6): bm.faces.new((prev[j], prev[(j + 1) % 6], vs[(j + 1) % 6], vs[j]))
            prev = vs
    bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(name, me); link(o); me.materials.append(m)
    for p in me.polygons: p.use_smooth = True
helix('handrail', SR - 0.06, 1.05, M['steel'])
helix('stairglass', SR - 0.02, 0.95, M['fin'], glass=True)
helix('stairled', SR - 0.08, 0.04, M['led'])

# ---- APRON VIEW WALL: 8 x 4 point-fixed panes leaning out 7.5 deg, glass fins inside, vents on top
NX, NY = (12 if ROOM == 'N6' else 8), 4; PW, PH = W / NX, RH / NY
def lean(y, z): return y + math.tan(TILT) * z
for i in range(NX):
    for j in range(NY):
        x0, x1 = i * PW + 0.006, (i + 1) * PW - 0.006; z0, z1 = j * PH + 0.006, (j + 1) * PH - 0.006
        door = (j == 0 and i in (NX - 3, NX - 2))
        me = bpy.data.meshes.new(f'pane{i}_{j}'); bm = bmesh.new(); t = 0.03
        if door:
            z1 = 2.7
        vs = [bm.verts.new((x, lean(D, z) + dy, z)) for dy in (0, t) for (x, z) in ((x0, z0), (x1, z0), (x1, z1), (x0, z1))]
        bmesh.ops.contextual_create(bm, geom=vs[:4]); bmesh.ops.contextual_create(bm, geom=vs[4:])
        for k in range(4): bm.faces.new((vs[k], vs[(k + 1) % 4], vs[4 + (k + 1) % 4], vs[4 + k]))
        bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(me.name, me); link(o); me.materials.append(M['glass'])
        for (x, z) in ((x0, z0), (x1, z0), (x1, z1), (x0, z1)):          # stainless point fixings
            bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.045, depth=0.08,
                                                location=(x, lean(D, z) - 0.02, z), rotation=(math.radians(90) - TILT, 0, 0))
            bpy.context.object.data.materials.append(M['steel'])
        if door:
            box(f'doorframe{i}', x0, x1, lean(D, 0) - 0.02, lean(D, 0) + 0.05, 2.7, 2.85, M['steel'])
# glass fins at each vertical joint, inside, with the warm LED line
for i in range(1, NX):
    x = i * PW
    me = bpy.data.meshes.new(f'fin{i}'); bm = bmesh.new()
    pts = [(lean(D, 0) - 0.45, 0), (lean(D, 0) - 0.02, 0), (lean(D, RH) - 0.02, RH), (lean(D, RH) - 0.45, RH)]
    vs = [bm.verts.new((x + dx, y, z)) for dx in (-0.012, 0.012) for (y, z) in pts]
    bmesh.ops.contextual_create(bm, geom=vs[:4]); bmesh.ops.contextual_create(bm, geom=vs[4:])
    bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(me.name, me); link(o); me.materials.append(M['fin'])
    box(f'finled{i}', x - 0.008, x + 0.008, lean(D, 0) - 0.47, lean(D, 0) - 0.44, 0.2, RH - 0.2, M['led'])
    o2 = sc.objects[f'finled{i}']; o2.rotation_euler.x = -TILT; o2.location.y += 0
# ---- SIDE WINDOWS (owner 12-04): the leaning front leaves a wedge at each end; glazed in the same 4 rows,
# point-fixed, with a stainless corner post along the lean edge and transoms at the row joints
for sx, side in ((0.02, 'L'), (W - 0.02, 'R')):
    for j in range(NY):
        z0, z1 = j * PH + 0.006, (j + 1) * PH - 0.006
        quad = [(D + 0.02, z0), (lean(D, z0) - 0.01, z0), (lean(D, z1) - 0.01, z1), (D + 0.02, z1)]
        me = bpy.data.meshes.new(f'side{side}{j}'); bm = bmesh.new(); t = 0.03
        vs = [bm.verts.new((sx + dx, y, z)) for dx in (-t / 2, t / 2) for (y, z) in quad]
        bmesh.ops.contextual_create(bm, geom=vs[:4]); bmesh.ops.contextual_create(bm, geom=vs[4:])
        for k in range(4): bm.faces.new((vs[k], vs[(k + 1) % 4], vs[4 + (k + 1) % 4], vs[4 + k]))
        bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(me.name, me); link(o); me.materials.append(M['glass'])
        for (y, z) in quad[1:3]:
            if y - D > 0.25:
                bpy.ops.mesh.primitive_cylinder_add(vertices=16, radius=0.045, depth=0.08, location=(sx, y - 0.08, z),
                                                    rotation=(0, math.radians(90), 0))
                bpy.context.object.data.materials.append(M['steel'])
        box(f'sidetransom{side}{j}', sx - 0.04, sx + 0.04, D, lean(D, (j + 1) * PH), (j + 1) * PH - 0.03, (j + 1) * PH + 0.03, M['steel'])
    # corner post following the lean
    me = bpy.data.meshes.new(f'corner{side}'); bm = bmesh.new()
    vs = [bm.verts.new((sx + dx, lean(D, z) + dy, z)) for z in (0, RH) for dx in (-0.05, 0.05) for dy in (-0.06, 0.04)]
    for f in ((0, 1, 3, 2), (4, 6, 7, 5), (0, 2, 6, 4), (1, 5, 7, 3), (0, 4, 5, 1), (2, 3, 7, 6)):
        bm.faces.new([vs[i] for i in f])
    bm.to_mesh(me); bm.free(); o = bpy.data.objects.new(me.name, me); link(o); me.materials.append(M['steel'])
    box(f'sidejamb{side}', sx - 0.05, sx + 0.05, D - 0.05, D + 0.05, 0, RH, M['steel'])
# slim stainless head and sill
box('sill', 0, W, D - 0.1, D + 0.15, -0.02, 0.06, M['steel'])
box('head', 0, W, lean(D, RH) - 0.2, lean(D, RH) + 0.15, RH - 0.05, RH + 0.1, M['steel'])

# ---- roof with rooflights, ceiling
box('roof', -0.0, W, -0.4, lean(D, RH) + 0.9, RH + 0.1, RH + 0.45, M['panel'])
for k, x in enumerate((2.5, 7.5)):
    box(f'rooflight{k}', x, x + 3, 3, 7, RH + 0.05, RH + 0.12, M['lamp'])
for x in (2, 6.3, 10.6):                       # downlights on the F2 soffit
    for y in (2.5, 6.5):
        if math.hypot(x - SX, y - SY) > SR + 0.4:
            box(f'dl{x}{y}', x - 0.12, x + 0.12, y - 0.12, y + 0.12, F2 - 0.37, F2 - 0.35, M['lamp'])

# ---- F2: open walking space, NO chairs (owner 12-04)
box('f2carpet', 7.3, W - 0.3, 0.5, D - 4.3, F2, F2 + 0.01, M['carpet'])
# lift (glass shaft) in the corner by the corridor
# two lifts (owner 12-04): shafts 2.6 x 2.8 m. N7: along the side wall, doors facing the stair; else side by side
if ROOM == 'N7':
    shafts = [(W - 2.8, W - 0.2, 0.3, 2.9), (W - 2.8, W - 0.2, 3.1, 5.7)]
else:
    shafts = [(W - 5.6, W - 3.0, 0.3, 3.1), (W - 2.8, W - 0.2, 0.3, 3.1)]
for k, (x0, x1, y0, y1) in enumerate(shafts):
    box(f'lift{k}', x0, x1, y0, y1, 0, RH - 0.5, M['fin'])
    for z in (0.0, F2):
        box(f'liftcar{k}_{int(z)}', x0 + 0.2, x1 - 0.2, y0 + 0.2, y1 - 0.2, z + 0.02, z + 2.4, M['steel']) if z == 0 else None
        if ROOM == 'N7':   # door frame on the stair-facing (-x) side
            box(f'liftdoor{k}_{int(z)}', x0 - 0.04, x0, (y0 + y1) / 2 - 0.6, (y0 + y1) / 2 + 0.6, z, z + 2.2, M['dark'])
        else:              # door frame on the room (+y) side
            box(f'liftdoor{k}_{int(z)}', (x0 + x1) / 2 - 0.6, (x0 + x1) / 2 + 0.6, y1, y1 + 0.04, z, z + 2.2, M['dark'])

# ---- a simple airliner on the stand outside (fuselage + wing + tail) for scale
bpy.ops.mesh.primitive_cylinder_add(vertices=48, radius=1.98, depth=37.6, location=(30, D + 30, 3.4), rotation=(0, math.radians(90), 0))
fus = bpy.context.object; fus.data.materials.append(M['white'])
fus.rotation_euler = (math.radians(90), 0, 0)
box('wing', 30 - 17, 30 + 17, D + 30, D + 36, 2.0, 2.3, M['white'])
box('tail', 29.85, 30.15, D + 46, D + 49.5, 4.5, 12, M['white'])
bpy.ops.mesh.primitive_uv_sphere_add(radius=1.98, location=(30, D + 11.2, 3.4)); bpy.context.object.data.materials.append(M['white'])
for ex in (-5.7, 5.7):
    bpy.ops.mesh.primitive_cylinder_add(vertices=32, radius=1.0, depth=4, location=(30 + ex, D + 30, 1.6), rotation=(math.radians(90), 0, 0))
    bpy.context.object.data.materials.append(M['panel'])

# ---- world + sun (13:00 in December: low, soft)
wd = bpy.data.worlds.new('sky'); sc.world = wd; wd.use_nodes = True
nt = wd.node_tree; sky = nt.nodes.new('ShaderNodeTexSky'); sky.sky_type = 'NISHITA'
sky.sun_elevation = math.radians(22); sky.sun_rotation = math.radians(200); sky.sun_intensity = 0.4
nt.links.new(sky.outputs['Color'], nt.nodes['Background'].inputs['Color']); nt.nodes['Background'].inputs['Strength'].default_value = 0.35
sun = bpy.data.lights.new('sun', 'SUN'); sun.energy = 3.2; sun.angle = math.radians(1.5)
so = bpy.data.objects.new('sun', sun); link(so); so.rotation_euler = (math.radians(68), 0, math.radians(200 - 90 + 180))

sc.render.engine = 'BLENDER_EEVEE_NEXT'
ee = sc.eevee; ee.taa_render_samples = 64; ee.use_raytracing = True; ee.use_shadows = True
try:
    ee.ray_tracing_options.resolution_scale = '1'
except Exception:
    pass
sc.render.resolution_x, sc.render.resolution_y = 3840, 2160
sc.view_settings.view_transform = 'AgX'; sc.view_settings.look = 'AgX - Medium High Contrast'
sc.render.film_transparent = False
sc.view_settings.exposure = -1.3

def shot(name, loc, tgt, lens):
    cam = bpy.data.cameras.new(name); cam.lens = lens
    c = bpy.data.objects.new(name, cam); link(c); c.location = loc
    c.rotation_euler = (Vector(tgt) - Vector(loc)).to_track_quat('-Z', 'Y').to_euler()
    sc.camera = c; sc.render.filepath = f'{OUT}/{name}.png'
    bpy.ops.render.render(write_still=True)
    print('RENDERED', sc.render.filepath)

if ROOM == 'N7':
    shot('N7-outside', (-9.0, D + 30, 3.2), (6.0, D, 5.6), 28)
    shot('N7-inside', (2.0, D - 4.6, F2 + 1.65), (W - 1.0, 2.0, F2 + 1.0), 16)
    shot('N7-inside-floor1', (1.2, 12.6, 1.65), (W - 1.0, 2.5, 3.0), 16)
else:
    R = 'N6' if ROOM == 'N6' else 'N1-N5'
    shot(f'{R}-outside', (W / 2 - 15.0, D + 30 + (6 if ROOM == 'N6' else 0), 3.2), (W / 2, D, 5.6), 28)
    shot(f'{R}-inside', (W - 1.0, 4.0, F2 + 1.65), (3.0, D + 1, 3.0), 16)
    shot(f'{R}-inside-floor1', (1.2, 12.6, 1.65), (W - 1.0, 2.5, 3.0), 16)
if False:
    shot('N1-outside', (-9.0, D + 30, 3.2), (6.0, D, 5.6), 28)
    shot('N1-outside-side', (22.0, D + 8, 2.0), (W, D + 0.8, 6.0), 30)
    shot('N1-inside', (11.4, 3.2, F2 + 1.65), (3.0, D + 2, 3.0), 16)
    shot('N1-inside-floor1', (11.6, 12.4, 1.65), (3.0, 3.0, 4.0), 16)
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(os.path.dirname(__file__), f'GapRoomConcept-{ROOM}.blend'))
print('DONE')
