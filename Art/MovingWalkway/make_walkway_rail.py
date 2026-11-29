# The Floor 2 moving walkways' balustrades (owner 2026-11-29: "round off like the stair escalators ... round out at
# each end, going down towards the floor, and again round out, the glass following nicely"), made as the escalators'
# balustrade (Art/Escalator/make_escalator.py: the handrail C-profile, the newel half circle, the return into its
# inlet, the glass inside the handrail with its round end, the stainless base and nose) - here flat, no slope.
#   SM_WalkRailRun  a straight 1.00 m section along +X (x 0..1), floor z = 0, centred on y = 0: a 10 cm stainless clamp
#                   strip, 12 mm glass, a stainless handrail guide on the glass and the black handrail on it (top at
#                   z 1.05, 80 mm wide). The game stretches it along X: no end caps.
#   SM_WalkRailEnd  from x = 0 (where a Run ends) the same section 0.40 m further, then the handrail round a half-circle
#                   newel (radius 0.34), back underneath into a black rubber inlet on a stainless housing; the glass
#                   ends round inside the newel; a stainless nose under the newel rounds down to the floor. The game
#                   turns it 180 degrees for the other end.
# Material slots: Handrail (black rubber), Glass, Steel (stainless). Real metres. Each part is its own object in the
# check file F:/ADP-Export/walkrail-check.glb (Tools/find_zfight.py), joined to one mesh per FBX.
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/MovingWalkway/make_walkway_rail.py
import bpy, bmesh, math, os
from mathutils import Vector

HERE = os.path.dirname(os.path.abspath(__file__))
CHECK = os.environ.get('WALKRAIL_CHECK', 'F:/ADP-Export/walkrail-check.glb')

HTOP = 1.05                     # the handrail's top
HW = 0.040                      # half its width (80 mm)
HH = 0.032                      # its height over the path line (its lips)
P = HTOP - HH                   # the handrail's path line (the lips' level)
NEW_R = 0.34                    # the newel's radius (to the lips)
STRAIGHT = 0.40                 # the End's straight run before the newel
ZR = P - 2 * NEW_R              # the return's lips' level (0.338)
GL = 0.006                      # half the glass (12 mm)
CLAMP_H, CLAMP_W = 0.10, 0.020  # the clamp strip: 10 cm high, 40 mm wide
G_IN = 0.025                    # the glass's edge inside the handrail's path line (it sits in the guide's slot)
RG = NEW_R - G_IN               # the glass's round end
XM = 0.214                      # the inlet's mouth (its stainless lip's back face)
XH0, XH1 = 0.040, 0.215         # the inlet housing along X

bpy.ops.wm.read_factory_settings(use_empty=True)


def mat(name, col, rough, metal):
    m = bpy.data.materials.new(name); m.use_nodes = True
    b = m.node_tree.nodes['Principled BSDF']
    b.inputs['Base Color'].default_value = (*col, 1); b.inputs['Roughness'].default_value = rough
    b.inputs['Metallic'].default_value = metal
    if name == 'Glass':
        b.inputs['Alpha'].default_value = 0.25; m.blend_method = 'BLEND'
    m.diffuse_color = (*col, 1)
    return m


M = {'Handrail': mat('Handrail', (0.02, 0.02, 0.02), 0.55, 0.0),
     'Glass': mat('Glass', (0.85, 0.92, 0.95), 0.03, 0.0),
     'Steel': mat('Steel', (0.78, 0.78, 0.8), 0.22, 1.0)}


class Part:
    """one named part: faces with their outward side given, UVs at real size (50 cm a tile) or along a length"""
    def __init__(self, name, key):
        self.name, self.key = name, key
        self.bm = bmesh.new(); self.uv = self.bm.loops.layers.uv.new('UVMap')

    def face(self, vs, out=None, uvs=None):
        vv = [self.bm.verts.new(v) for v in vs]
        f = self.bm.faces.new(vv); f.normal_update()
        if out is not None and f.normal.dot(Vector(out)) < 0:
            f.normal_flip()
            if uvs: uvs = [uvs[0]] + uvs[1:][::-1]
        n = f.normal; ax = max(range(3), key=lambda k: abs(n[k]))
        for i, l in enumerate(f.loops):
            if uvs: l[self.uv].uv = uvs[i]
            else:
                c = l.vert.co; T = 2.0
                l[self.uv].uv = (c.x * T, c.y * T) if ax == 2 else ((c.y * T, c.z * T) if ax == 0 else (c.x * T, c.z * T))
        return f

    def box(self, x0, x1, y0, y1, z0, z1, skip=()):
        c = Vector(((x0 + x1) / 2, (y0 + y1) / 2, (z0 + z1) / 2))
        F = {'-z': [(x0, y0, z0), (x1, y0, z0), (x1, y1, z0), (x0, y1, z0)], '+z': [(x0, y0, z1), (x1, y0, z1), (x1, y1, z1), (x0, y1, z1)],
             '-y': [(x0, y0, z0), (x1, y0, z0), (x1, y0, z1), (x0, y0, z1)], '+y': [(x0, y1, z0), (x1, y1, z0), (x1, y1, z1), (x0, y1, z1)],
             '-x': [(x0, y0, z0), (x0, y1, z0), (x0, y1, z1), (x0, y0, z1)], '+x': [(x1, y0, z0), (x1, y1, z0), (x1, y1, z1), (x1, y0, z1)]}
        for k, vs in F.items():
            if k in skip: continue
            ctr = sum((Vector(v) for v in vs), Vector()) / 4
            self.face(vs, ctr - c)

    def sweep(self, path, prof, closed=True, uvlen=False, caps=()):
        """the profile (px across = y, py along the path's normal in the x-z plane) along the path [(x, z)]; one
        consistent winding, turned so the face at the profile's highest point looks along the normal"""
        rings, nrm = [], []
        for i, (x, z) in enumerate(path):
            j0, j1 = max(0, i - 1), min(len(path) - 1, i + 1)
            tx, tz = path[j1][0] - path[j0][0], path[j1][1] - path[j0][1]; n = math.hypot(tx, tz) or 1
            nx, nz = -tz / n, tx / n
            rings.append([(x + nx * py, px, z + nz * py) for (px, py) in prof]); nrm.append((nx, 0, nz))
        m = len(prof); faces = []
        ks = range(m if closed else m - 1)
        top = max(range(m if closed else m - 1), key=lambda k: prof[k][1] + prof[(k + 1) % m][1])
        L = 0.0
        for i in range(len(rings) - 1):
            d = math.hypot(path[i + 1][0] - path[i][0], path[i + 1][1] - path[i][1])
            for k in ks:
                k1 = (k + 1) % m
                uvs = [(L, k / m), (L + d, k / m), (L + d, (k + 1) / m), (L, (k + 1) / m)] if uvlen else None
                f = self.face([rings[i][k], rings[i + 1][k], rings[i + 1][k1], rings[i][k1]], None, uvs)
                faces.append((f, i, k))
            L += d
        ref = [f for (f, i, k) in faces if i == 0 and k == top][0]
        if ref.normal.dot(Vector(nrm[0])) < 0:
            for (f, i, k) in faces: f.normal_flip()
        for (ri, sgn) in caps:                                    # an end cap (ngon, triangulated later)
            r = rings[ri]; i1 = min(len(path) - 1, ri + 1) if sgn < 0 else ri; i0 = i1 - 1
            t = Vector((path[i1][0] - path[i0][0], 0, path[i1][1] - path[i0][1])).normalized() * sgn
            self.face(r, t)

    def outline(self, pts, y, out):
        """a flat ngon at y from an (x, z) outline"""
        self.face([(x, y, z) for (x, z) in pts], out)

    def obj(self):
        bmesh.ops.remove_doubles(self.bm, verts=self.bm.verts, dist=1e-6)
        ng = [f for f in self.bm.faces if len(f.verts) > 4]
        if ng: bmesh.ops.triangulate(self.bm, faces=ng, quad_method='BEAUTY', ngon_method='EAR_CLIP')
        for f in self.bm.faces: f.smooth = True
        me = bpy.data.meshes.new(self.name); self.bm.to_mesh(me); self.bm.free()
        me.materials.append(M[self.key])
        me.use_auto_smooth = True; me.auto_smooth_angle = math.radians(35)
        ob = bpy.data.objects.new(self.name, me); bpy.context.scene.collection.objects.link(ob)
        return ob


# the handrail's section: a smooth rounded C in black rubber, 4-5 mm thick, its lips curling in under the guide
OUT_, IN_ = [], []
for i in range(25):
    a = math.pi * (1.12 - 1.24 * i / 24)
    s, c = math.sin(a), math.cos(a)
    OUT_.append((HW * c, 0.004 + (HH - 0.004) * s if s > 0 else 0.004 + 0.012 * s))
    IN_.append((0.035 * c, 0.004 + 0.023 * s if s > 0 else 0.004 + 0.008 * s))
RAIL = OUT_ + IN_[::-1]
# the handrail guide: stainless, 50 mm wide, from inside the C down over the glass's top edge, the glass in its slot
GUIDE = [(-0.025, 0.016), (0.025, 0.016), (0.025, -0.035), (0.008, -0.035), (0.008, -0.015), (-0.008, -0.015),
         (-0.008, -0.035), (-0.025, -0.035)]
# the clamp strip: stainless, its top edges chamfered, the glass standing in its slot; no underside (on the floor)
CLAMP = [(-CLAMP_W, 0.0), (-CLAMP_W, CLAMP_H - 0.004), (-CLAMP_W + 0.003, CLAMP_H), (-0.008, CLAMP_H), (-0.008, 0.085),
         (0.008, 0.085), (0.008, CLAMP_H), (CLAMP_W - 0.003, CLAMP_H), (CLAMP_W, CLAMP_H - 0.004), (CLAMP_W, 0.0)]


def clamp(p, x0, x1):
    # (its profile is in y-z, swept straight along X: the profile's "py" is z here)
    p.sweep([(x0, 0.0), (x1, 0.0)], CLAMP, closed=False)


def build_run():
    parts = []
    hr = Part('Run_Handrail', 'Handrail'); hr.sweep([(0.0, P), (1.0, P)], RAIL, uvlen=True); parts.append(hr)
    gd = Part('Run_Guide', 'Steel'); gd.sweep([(0.0, P), (1.0, P)], GUIDE); parts.append(gd)
    cl = Part('Run_Clamp', 'Steel'); clamp(cl, 0.0, 1.0); parts.append(cl)
    gl = Part('Run_Glass', 'Glass')
    for y in (-GL, GL):
        gl.outline([(0.0, 0.09), (1.0, 0.09), (1.0, P - G_IN), (0.0, P - G_IN)], y, (0, y, 0))
    parts.append(gl)
    return parts


def build_end():
    parts = []
    cz = P - NEW_R
    straight = [(0.05 * i, P) for i in range(int(STRAIGHT / 0.05) + 1)]
    arc = [(STRAIGHT + NEW_R * math.sin(a), cz + NEW_R * math.cos(a)) for a in [k * math.pi / 64 for k in range(1, 65)]]
    def back(x_end): return [(STRAIGHT - (STRAIGHT - x_end) * t / 6, ZR) for t in range(1, 7)]
    hr = Part('End_Handrail', 'Handrail'); hr.sweep(straight + arc + back(0.185), RAIL, uvlen=True); parts.append(hr)
    gd = Part('End_Guide', 'Steel')
    gpath = straight + arc + back(0.220); gd.sweep(gpath, GUIDE, caps=((len(gpath) - 1, 1),)); parts.append(gd)
    cl = Part('End_Clamp', 'Steel'); clamp(cl, 0.0, 0.05); parts.append(cl)
    # the glass: its round end inside the newel (in the guide's slot all the way), down onto the inlet and its housing
    gl = Part('End_Glass', 'Glass')
    ol = [(0.0, 0.09), (0.0, P - G_IN), (STRAIGHT, P - G_IN)]
    ol += [(STRAIGHT + RG * math.sin(a), cz + RG * math.cos(a)) for a in [k * math.pi / 48 for k in range(1, 49)]]
    ol += [(0.218, cz - RG), (0.218, 0.40), (0.045, 0.40), (0.045, 0.09)]
    for y in (-GL, GL): gl.outline(ol, y, (0, y, 0))
    parts.append(gl)
    # the inlet's housing: stainless on the floor, the clamp strip and the glass going into it (no underside)
    hs = Part('End_InletHousing', 'Steel'); hs.box(XH0, XH1, -0.030, 0.030, 0.0, 0.28, skip=('-z',)); parts.append(hs)
    # the inlet: a black rubber box on it where the return goes back in; its mouth closed by the stainless lip
    ib = Part('End_Inlet', 'Handrail'); ib.box(0.035, XM + 0.002, -0.055, 0.055, 0.27, 0.405, skip=('+x',))
    ib.face([(0.19, -0.046, 0.300), (0.19, 0.046, 0.300), (0.19, 0.046, 0.346), (0.19, -0.046, 0.346)], (1, 0, 0))   # (the dark inside of the mouth)
    parts.append(ib)
    # the stainless lip round the mouth: a frame, 8 mm deep
    lp = Part('End_InletLip', 'Steel')
    xa, xb = XM, XM + 0.008
    O = [(-0.060, 0.265), (0.060, 0.265), (0.060, 0.410), (-0.060, 0.410)]
    I = [(-0.046, 0.300), (0.046, 0.300), (0.046, 0.346), (-0.046, 0.346)]
    for k in range(4):
        k1 = (k + 1) % 4
        for xx, s in ((xa, -1), (xb, 1)):
            lp.face([(xx, O[k][0], O[k][1]), (xx, O[k1][0], O[k1][1]), (xx, I[k1][0], I[k1][1]), (xx, I[k][0], I[k][1])], (s, 0, 0))
        mo = Vector((0, (O[k][0] + O[k1][0]) / 2, (O[k][1] + O[k1][1]) / 2 - 0.3375))
        lp.face([(xa, O[k][0], O[k][1]), (xb, O[k][0], O[k][1]), (xb, O[k1][0], O[k1][1]), (xa, O[k1][0], O[k1][1])], mo)
        mi = Vector((0, (I[k][0] + I[k1][0]) / 2, (I[k][1] + I[k1][1]) / 2 - 0.323))
        lp.face([(xa, I[k][0], I[k][1]), (xb, I[k][0], I[k][1]), (xb, I[k1][0], I[k1][1]), (xa, I[k1][0], I[k1][1])], -mi)
    parts.append(lp)
    # the newel's nose: stainless under the handrail's return and turn, rounding down to the floor in a quarter circle
    ns = Part('End_Nose', 'Steel')
    NT = 0.298; NR = NT
    prof = [(0.205, NT)] + [(STRAIGHT + 0.0, NT)] + [(STRAIGHT + NR * math.sin(a), NR * math.cos(a)) for a in [k * math.pi / 2 / 24 for k in range(1, 25)]]
    for y in (-CLAMP_W, CLAMP_W):
        ns.outline([(0.205, 0.0)] + prof, y, (0, y, 0))
    for k in range(len(prof) - 1):
        (x0, z0), (x1, z1) = prof[k], prof[k + 1]
        mid = Vector(((x0 + x1) / 2 - STRAIGHT, 0, (z0 + z1) / 2)) if x0 >= STRAIGHT - 1e-6 else Vector((0, 0, 1))
        ns.face([(x0, -CLAMP_W, z0), (x1, -CLAMP_W, z1), (x1, CLAMP_W, z1), (x0, CLAMP_W, z0)], mid)
    parts.append(ns)
    return parts


def join(parts, name):
    obs = [p.obj() for p in parts]
    return obs, name


runs, _ = join(build_run(), 'SM_WalkRailRun')
ends, _ = join(build_end(), 'SM_WalkRailEnd')
bpy.context.view_layer.update()
# the check file: every part its own node
for x in bpy.context.selected_objects: x.select_set(False)
for o in runs + ends: o.select_set(True)
for o in ends: o.location.x += 3.0                    # (apart from the Run in the check file only, so their shared end isn't counted)
os.makedirs(os.path.dirname(CHECK), exist_ok=True)
bpy.ops.export_scene.gltf(filepath=CHECK, export_format='GLB', use_selection=True)
for o in ends: o.location.x -= 3.0
bpy.context.view_layer.update()
out = {}
for obs, name in ((runs, 'SM_WalkRailRun'), (ends, 'SM_WalkRailEnd')):
    for x in bpy.context.selected_objects: x.select_set(False)
    for o in obs: o.select_set(True)
    bpy.context.view_layer.objects.active = obs[0]
    bpy.ops.object.join()
    ob = bpy.context.view_layer.objects.active; ob.name = name; ob.data.name = name
    # (one slot per material: join stacks a slot per part)
    me = ob.data
    keys = []
    for m in me.materials:
        if m.name not in keys: keys.append(m.name)
    want = [keys.index(me.materials[pl.material_index].name) for pl in me.polygons]
    me.materials.clear()
    for k in keys: me.materials.append(M[k])
    for pl, w in zip(me.polygons, want): pl.material_index = w
    out[name] = ob
for name, ob in out.items():
    vs = [ob.matrix_world @ v.co for v in ob.data.vertices]
    lo = [min(v[i] for v in vs) for i in range(3)]; hi = [max(v[i] for v in vs) for i in range(3)]
    used = sorted(set(p.material_index for p in ob.data.polygons))
    print('WALKRAIL %s faces %d slots %s used %s min (%.4f %.4f %.4f) max (%.4f %.4f %.4f)' % (
        name, len(ob.data.polygons), [m.name for m in ob.data.materials], used, *lo, *hi))
bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, 'WalkwayRail.blend'))
for name, ob in out.items():
    for x in bpy.context.selected_objects: x.select_set(False)
    ob.select_set(True); bpy.context.view_layer.objects.active = ob
    bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, name + '.fbx'), use_selection=True, object_types={'MESH'},
                             apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')
print('WALKRAIL saved')
