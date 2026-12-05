# Runway + approach lights (ICAO Annex 14 Vol I, ch. 5.3): our own fittings, origin at ground level (masts: see below),
# up +Z, the light's main beam along +Y (lens LensF); a bidirectional fitting shows LensB along -Y. Real sizes:
#   SM_RwyInset   - 12-inch (305 mm) inset light: threshold, runway end, inset edge lights where a taxiway joins.
#                   Flush steel body, 13 mm raised top, two prism windows (+Y LensF, -Y LensB)
#   SM_RwyInsetS  - 8-inch (203 mm) inset light: runway centreline, touchdown-zone barrettes, inset approach lights
#   SM_RwyEdge    - elevated runway edge light (36 cm): bolted flange, frangible stem with break groove, housing,
#                   glass split into two coloured halves by a dark filter plate, top cap
#   SM_ApprBar    - CAT I approach barrette head (4 m, 5 PAR lamps on yokes on a square crossbar, mast clamp);
#                   ORIGIN = top of its mast (the game puts it on SM_ApprMast)
#   SM_ApprMast   - frangible fibreglass mast tube, 1 m (scaled in Z by the game to the light plane), origin bottom
#   SM_ApprBase   - concrete footing + flange + frangible coupling the mast stands in (top of coupling 0.25 m)
#   SM_ApprFlash  - sequenced flasher head on a mast clamp 0.45 m under the barrette (origin = mast top, as ApprBar)
#   SM_PapiBox    - PAPI light unit: concrete plinth, three levelling legs, housing with two lens bezels and hoods
#   SM_PapiLens   - the two PAPI lenses alone (same origin as the box; lit red or white per unit by the game)
# Slots: JwBcnSteel, JwBcnDark, Concrete, LensF, LensB. No coplanar overlapping faces (parts cross or are apart).
#   "C:/Program Files/Blender Foundation/Blender 3.3/blender.exe" -b --python Art/AirfieldLights/make_runway_lights.py
import bpy, bmesh, os, math
HERE = os.path.dirname(os.path.abspath(__file__))
MATS = {}
def mat(n):
    if n not in MATS:
        MATS[n] = bpy.data.materials.get(n) or bpy.data.materials.new(n); MATS[n].use_nodes = True
    return MATS[n]

def build(name, make):
    for o in list(bpy.data.objects): bpy.data.objects.remove(o, do_unlink=True)
    parts = []
    def add(o, m):
        o.data.materials.append(mat(m)); parts.append(o); return o
    def cyl(z0, z1, r, m, v=20, r2=None, fill='NGON', loc=(0, 0)):
        d = z1 - z0
        if r2 is None: bpy.ops.mesh.primitive_cylinder_add(vertices=v, radius=r, depth=d, location=(loc[0], loc[1], (z0 + z1) / 2), end_fill_type=fill)
        else: bpy.ops.mesh.primitive_cone_add(vertices=v, radius1=r, radius2=r2, depth=d, location=(loc[0], loc[1], (z0 + z1) / 2), end_fill_type=fill)
        return add(bpy.context.object, m)
    def ycyl(y0, y1, r, m, x=0.0, z=0.0, v=20, fill='NGON'):   # a cylinder along Y
        bpy.ops.mesh.primitive_cylinder_add(vertices=v, radius=r, depth=y1 - y0, location=(x, (y0 + y1) / 2, z), rotation=(math.pi / 2, 0, 0), end_fill_type=fill)
        return add(bpy.context.object, m)
    def box(cx, cy, cz, sx, sy, sz, m, bev=0.0):
        bpy.ops.mesh.primitive_cube_add(size=1, location=(cx, cy, cz)); o = bpy.context.object; o.scale = (sx, sy, sz)
        add(o, m)
        if bev > 0:
            bpy.ops.object.transform_apply(location=False, rotation=False, scale=True)
            md = o.modifiers.new('bev', 'BEVEL'); md.width = bev; md.segments = 2; md.limit_method = 'ANGLE'
            bpy.ops.object.modifier_apply(modifier=md.name)
        return o
    def halfcyl(z0, z1, r, side, gap, m, v=12):                 # a half glass shell on the +Y (side 1) or -Y (-1) side
        me = bpy.data.meshes.new('hc'); bm = bmesh.new()
        ring = []
        for zz in (z0, z1):
            ring.append([bm.verts.new((r * math.cos(math.pi * k / v), side * (gap + r * math.sin(math.pi * k / v)), zz)) for k in range(v + 1)])
        for k in range(v): bm.faces.new((ring[0][k], ring[0][k + 1], ring[1][k + 1], ring[1][k]) if side > 0 else (ring[0][k + 1], ring[0][k], ring[1][k], ring[1][k + 1]))
        bm.faces.new(ring[1] if side > 0 else list(reversed(ring[1])))   # its top (the cap sits over it, a little higher)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces); bm.normal_update(); bm.to_mesh(me); bm.free()
        o = bpy.data.objects.new('hc', me); bpy.context.collection.objects.link(o)
        return add(o, m)
    make(cyl, ycyl, box, halfcyl)
    for x in bpy.context.selected_objects: x.select_set(False)
    for o in parts: o.select_set(True)
    bpy.context.view_layer.objects.active = parts[0]
    bpy.ops.object.join()
    ob = bpy.context.object; ob.name = name
    bpy.ops.object.transform_apply(location=False, rotation=True, scale=True)
    bpy.ops.object.shade_smooth()
    ob.data.use_auto_smooth = True; ob.data.auto_smooth_angle = math.radians(35)
    me = ob.data
    if not me.uv_layers: me.uv_layers.new(name='UVMap')
    bpy.ops.object.mode_set(mode='EDIT'); bpy.ops.mesh.select_all(action='SELECT')
    bpy.ops.uv.cube_project(cube_size=0.5); bpy.ops.object.mode_set(mode='OBJECT')
    assert all(s.material for s in ob.material_slots), 'empty material slot'
    print('LIGHT', name, len(me.polygons), 'faces', [m.name for m in me.materials], 'dims', tuple(round(d, 3) for d in ob.dimensions))
    bpy.ops.wm.save_as_mainfile(filepath=os.path.join(HERE, name + '.blend'))
    bpy.ops.export_scene.fbx(filepath=os.path.join(HERE, name + '.fbx'), use_selection=True, object_types={'MESH'}, apply_scale_options='FBX_SCALE_UNITS', mesh_smooth_type='FACE', path_mode='STRIP')
    bpy.ops.export_scene.gltf(filepath=os.path.join(HERE, name.lower() + '.glb'), use_selection=True, export_format='GLB')

def inset(R):   # R: body radius (0.1525 for 12-inch, 0.1015 for 8-inch)
    def f(cyl, ycyl, box, halfcyl):
        cyl(-0.06, 0.008, R, 'JwBcnSteel', v=32)                               # the flush body (8 mm proud of the paving)
        cyl(0.005, 0.016, R * 0.85, 'JwBcnDark', v=32, r2=R * 0.72)            # its raised top (13 mm, ICAO <= 25 mm)
        for a in range(6):                                                     # the six cover bolts round the rim
            x, y = R * 0.925 * math.cos(a * math.pi / 3 + 0.52), R * 0.925 * math.sin(a * math.pi / 3 + 0.52)
            cyl(0.002, 0.0115, R * 0.045, 'JwBcnSteel', v=6, loc=(x, y))
        for s, slot in ((1, 'LensF'), (-1, 'LensB')):                          # the prism windows (half inside the top)
            box(0, s * R * 0.47, 0.0135, R * 0.6, R * 0.17, 0.011, slot, bev=0.0015)
    return f

def edge(cyl, ycyl, box, halfcyl):
    cyl(-0.03, 0.025, 0.10, 'JwBcnDark', v=28)                   # base flange, its foot in the ground
    for a in range(4):
        x, y = 0.075 * math.cos(a * math.pi / 2 + 0.785), 0.075 * math.sin(a * math.pi / 2 + 0.785)
        cyl(0.01, 0.037, 0.009, 'JwBcnSteel', v=6, loc=(x, y))     # the anchor bolts
    cyl(0.015, 0.15, 0.026, 'JwBcnSteel', v=18)                  # lower stem
    cyl(0.145, 0.163, 0.020, 'JwBcnDark', v=18)                  # frangible break groove
    cyl(0.158, 0.27, 0.026, 'JwBcnSteel', v=18)                  # upper stem
    cyl(0.262, 0.30, 0.062, 'JwBcnDark', v=24, r2=0.058)         # lamp housing
    halfcyl(0.292, 0.345, 0.055, 1, 0.002, 'LensF')               # the glass, its +Y half
    halfcyl(0.292, 0.345, 0.055, -1, 0.002, 'LensB')              # and its -Y half
    box(0, 0, 0.318, 0.112, 0.006, 0.05, 'JwBcnDark')            # the filter divider between them
    cyl(0.342, 0.36, 0.06, 'JwBcnDark', v=24, r2=0.05)           # the top cap

def appr_bar(cyl, ycyl, box, halfcyl):
    cyl(-0.16, 0.07, 0.068, 'JwBcnDark', v=20)                   # mast clamp (the mast's top ends inside it)
    box(0, 0, 0.10, 0.16, 0.12, 0.07, 'JwBcnDark', bev=0.008)    # the clamp's saddle under the bar
    box(0, 0, 0.165, 4.10, 0.07, 0.07, 'JwBcnSteel', bev=0.006)  # the square crossbar, 4.1 m
    for sx in (-1, 1):
        box(sx * 2.05, 0, 0.165, 0.012, 0.085, 0.085, 'JwBcnDark')   # end caps
    for i in range(5):                                           # five PAR-56 lamps, 1 m apart, on their yokes
        x = -2.0 + i
        box(x, 0, 0.235, 0.05, 0.05, 0.09, 'JwBcnDark')          # yoke post (foot inside the bar)
        box(x, 0, 0.275, 0.25, 0.04, 0.012, 'JwBcnDark')         # yoke cross piece
        for sx in (-1, 1): box(x + sx * 0.112, 0, 0.33, 0.016, 0.04, 0.12, 'JwBcnDark')   # yoke arms
        ycyl(-0.10, 0.10, 0.105, 'JwBcnSteel', x=x, z=0.38, v=24)   # the lamp can
        ycyl(0.09, 0.112, 0.092, 'LensF', x=x, z=0.38, v=24)        # its lens (2 mm proud of the rim)
        ycyl(-0.112, -0.09, 0.05, 'JwBcnDark', x=x, z=0.38, v=12)    # the cable gland at the back

def appr_mast(cyl, ycyl, box, halfcyl):
    cyl(0.0, 1.0, 0.05, 'JwBcnSteel', v=20)                      # fibreglass tube, 1 m, scaled in Z by the game

def appr_base(cyl, ycyl, box, halfcyl):
    box(0, 0, -0.14, 0.7, 0.7, 0.32, 'Concrete', bev=0.02)       # the footing (2 cm above the ground)
    cyl(0.015, 0.045, 0.14, 'JwBcnDark', v=24)                   # base flange on it
    for a in range(4):
        x, y = 0.11 * math.cos(a * math.pi / 2 + 0.785), 0.11 * math.sin(a * math.pi / 2 + 0.785)
        cyl(0.03, 0.062, 0.012, 'JwBcnSteel', v=6, loc=(x, y))     # anchor bolts
    cyl(0.04, 0.12, 0.07, 'JwBcnSteel', v=20)                    # frangible coupling, lower half
    cyl(0.115, 0.135, 0.06, 'JwBcnDark', v=20)                   # its break ring
    cyl(0.13, 0.25, 0.068, 'JwBcnSteel', v=20)                   # upper half (the mast stands in it from 0.20 m)

def appr_flash(cyl, ycyl, box, halfcyl):
    cyl(-0.52, -0.40, 0.064, 'JwBcnDark', v=20)                  # clamp ring round the mast, under the barrette
    box(0, 0.11, -0.46, 0.07, 0.12, 0.06, 'JwBcnDark', bev=0.006)  # the arm forward
    ycyl(0.15, 0.33, 0.11, 'JwBcnSteel', z=-0.46, v=24)          # the flasher head
    ycyl(0.32, 0.342, 0.095, 'LensF', z=-0.46, v=24)             # its clear lens (lit in sequence by the game)
    ycyl(0.31, 0.40, 0.106, 'JwBcnDark', z=-0.46, v=24, fill='NOTHING')   # the sun hood (open tube)

PAPI_LENS = ((-0.13, 0.66), (0.13, 0.66))
def papi_box(cyl, ycyl, box, halfcyl):
    box(0, 0, -0.06, 1.5, 1.0, 0.28, 'Concrete', bev=0.02)        # plinth (8 cm above the ground)
    for x, y in ((-0.45, -0.3), (0.45, -0.3), (0, 0.32)):          # three levelling legs with their foot plates
        cyl(0.075, 0.095, 0.07, 'JwBcnDark', v=16, loc=(x, y))
        cyl(0.09, 0.47, 0.022, 'JwBcnSteel', v=12, loc=(x, y))
        cyl(0.30, 0.33, 0.04, 'JwBcnDark', v=6, loc=(x, y))        # the levelling nut
    box(0, 0, 0.66, 1.18, 0.86, 0.40, 'JwBcnSteel', bev=0.03)    # the housing (legs end inside it)
    box(0, -0.43, 0.66, 0.5, 0.04, 0.22, 'JwBcnDark', bev=0.01)  # rear access panel (2 cm proud)
    for x, z in PAPI_LENS:
        ycyl(0.42, 0.47, 0.105, 'JwBcnDark', x=x, z=z, v=28)     # lens bezel
        ycyl(0.40, 0.62, 0.125, 'JwBcnDark', x=x, z=z, v=28, fill='NOTHING')   # its hood (open tube)

def papi_lens(cyl, ycyl, box, halfcyl):
    for x, z in PAPI_LENS:
        ycyl(0.45, 0.478, 0.088, 'LensF', x=x, z=z, v=28)        # the projector lens (8 mm proud of the bezel)

build('SM_RwyInset', inset(0.1525))
build('SM_RwyInsetS', inset(0.1015))
build('SM_RwyEdge', edge)
build('SM_ApprBar', appr_bar)
build('SM_ApprMast', appr_mast)
build('SM_ApprBase', appr_base)
build('SM_ApprFlash', appr_flash)
build('SM_PapiBox', papi_box)
build('SM_PapiLens', papi_lens)
print('RWY LIGHTS DONE')
