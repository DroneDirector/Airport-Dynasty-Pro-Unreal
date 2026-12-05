# To-do 405, step A: the gap rooms N1-N5 and N7 in the terminal's layout (run last by Tools/terminal_edit.py, sharing
# its N, byname, add, log): each room's two pieces (Art/TerminalAnnex/make_gap_rooms.py -> /Game/Terminal/Meshes/
# gap_<n>_solid / _glass) and its ceiling lamps like the rest of the terminal's (box#lamp, their lights come with them):
# Floor 1 under the slab (5.33, slab to z 78), Floor 2 under the roof (11.33) - none over the stairwell or a lift shaft.
import importlib.util as _ilu
_sp = _ilu.spec_from_file_location('gap_geom', os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                                   'Art', 'TerminalAnnex', 'make_gap_rooms.py'))
GAPG = _ilu.module_from_spec(_sp); _sp.loader.exec_module(GAPG)


def _gap_lamp_ok(name, x, z):
    for h in GAPG.holes(name):
        if h[0] == 'circle' and (x - h[1]) ** 2 + (z - h[2]) ** 2 < (h[3] + 0.6) ** 2: return False
        if h[0] == 'rect' and h[1] - 0.6 < x < h[2] + 0.6 and h[3] - 0.6 < z < h[4] + 0.6: return False
    return True


for _g, (_x0, _x1) in GAPG.GAPS.items():
    add('F1', 'F1-GAP-%s/SOLID' % _g, 'gap_%s_solid' % _g.lower())
    add('F1', 'F1-GAP-%s/GLASS' % _g, 'gap_%s_glass' % _g.lower())
    # step B1: the spiral stair (one piece, instanced, origin = the stairwell's centre) and the lift core
    #   (Art/TerminalAnnex/make_gap_stairs.py; the cars + sliding doors are ATerminalLift's, spawned in ADPGameMode)
    _c = [h for h in GAPG.holes(_g) if h[0] == 'circle'][0]
    for _part in ('SOLID', 'GLASS'):
        add('F1', 'F1-GAP-%s/STAIR-%s' % (_g, _part), 'gap_spiral_%s' % _part.lower())
        N[-1]['translation'] = [-_c[1], 0.0, _c[2]]
    add('F1', 'F1-GAP-%s/LIFTS' % _g, 'gap_lifts_side')     # (N1-N5 too since 2026-12-05: their F2 walkway door needs the back wall)
    N[-1]['translation'] = [-_x1, 0.0, GAPG.ZB]
    _xs = [_x0 + (_x1 - _x0) * (k + 0.5) / 3 for k in range(3)]
    for _fl, _y, _zs in (('F1', 5.33, (70.5, 74.0, 77.55)), ('F2', 11.33, (70.5, 74.5, 78.3, 81.3))):
        _k = 0
        for _x in _xs:
            for _z in _zs:
                if not _gap_lamp_ok(_g, _x, _z): continue
                _k += 1
                N.append({'name': '%s-GAP-%s/LAMP-%03d' % (_fl, _g, _k), 'translation': [-_x, _y, _z], 'children': [len(N) + 1]})
                N.append({'name': 'box#lamp', 'scale': [1.2, 0.04, 0.6], 'mesh': 186})
                N[byname[_fl]]['children'].append(len(N) - 2)
        log.append('new: %s-GAP-%s/LAMP-001..%03d' % (_fl, _g, _k))

# step B2: N7's Floor 1 is the bus gate for the remote stands R0-R7 - 24 waiting seats (the gate rows' seats, as
#   seat_row makes them: sittable through the seat system), six rows of four facing the apron doors, two blocks with
#   the lane to the apron doors clear between them (plan x 326.6..331.6) and clear of the stair and the lift core
_n7 = GAPG.GAPS['N7']
for _r, _z in enumerate((77.8, 79.4, 81.0)):
    for _b, _cx in enumerate((_n7[0] + 1.9, _n7[1] - 2.3)):
        seat_row('F1-GAP-N7/SEATS-%03d' % (_r * 2 + _b + 1), _cx + 15.19, _z, 4, False)

# step B3: the gap rooms' doors (make_gap_rooms.doors - the same table cut their openings and put them on the plan):
#   the sliding glass pairs are the gates' own apron door (D-F1-GATE-5-1), the badge doors the ramps' staff door
#   (D-F1-RAMP-1-1: leaf on its hinge, card reader + its light), each stretched to its width and height - the frame's posts
#   move out (never wider), the leaves and the head's bars widen, what stands outside the posts (the reader) moves with
#   the post; along a side wall turned a quarter (as the terminal's other doors along z)
import math
_ALONG_Z = [0, -0.7071067811865475, 0, 0.7071067811865476]


def _is_post(n):
    s = n.get('scale', [1, 1, 1]); return n['name'].startswith('box') and s[2] > 0.3 and s[1] > 1.5


def _stretch(k, w0, h0, w, h, inner=False):
    for c in N[k].get('children', []):
        n = N[c]; t = list(n.get('translation', [0, 0, 0])); s = list(n.get('scale', [1, 1, 1]))
        if _is_post(n): t[0] = math.copysign(w / 2 + 0.05, t[0]); s[1] *= h / h0; t[1] *= h / h0
        else:
            if not inner and abs(t[0]) > w0 / 2 + 0.1: t[0] = math.copysign(abs(t[0]) - w0 / 2 + w / 2, t[0])
            else: t[0] *= w / w0
            if s[0] > 0.3: s[0] *= w / w0
            if t[1] > h0 * 0.9: t[1] += h - h0
            elif s[1] > 1.0: s[1] *= h / h0; t[1] *= h / h0
        n['translation'] = t; n['scale'] = s
        if n['name'].startswith('hinge'): _stretch(c, w0, h0, w, h, True)      # (its leaf and handle: from the hinge)


def gap_door(src, w0, h0, name, fl, x, y, z, w, h, along_z):
    d = copy_tree(byname[src], skip=('sign',)); N[d]['name'] = name
    N[d]['translation'] = [-x, y, z]
    if along_z: N[d]['rotation'] = list(_ALONG_Z)
    else: N[d].pop('rotation', None)
    _stretch(d, w0, h0, w, h)
    N[byname[fl]]['children'].append(d); log.append('new: door %s (%.1f x %.2f m)' % (name, w, h))


for _g, (_x0, _x1) in GAPG.GAPS.items():
    for _k, (_wall, _c, _w, _h, _y, _typ, _other, _f) in enumerate(GAPG.doors(_g)):
        _id = ('D-F1-GATE-17-%d' if _g == 'N7' and _f == 1 else 'D-F%d-GAP-%s-%%d' % (_f, _g)) % (_k + 1)
        _x, _z, _az = ((_x0 - 0.005 if _wall == 'L' else _x1 + 0.005), _c, True) if _wall in 'LR' else             (_c, GAPG.ZB + GAPG.LIN / 2 if _wall == 'B' else GAPG.ZG, False)
        _src, _w0, _h0 = ('D-F1-RAMP-1-1', 2.0, 2.25) if _typ == 'secure' else ('D-F1-GATE-5-1', 2.4, 2.7)
        gap_door(_src, _w0, _h0, _id, 'F%d' % _f, _x, _y + (0.01 if _f == 2 else 0.0), _z, _w, _h, _az)


# the ramp badge doors (wall 'R'): the ramps' wall pieces are shared - RAMP-1 and 11 with RAMP-9 (meshes 674/675), RAMP-4
# and 14 with 13 and 15/16 (734/735) - so the rooms getting a door take their own mesh numbers (3000 + the old one, the
# same piece and offset in Data/terminal-pieces.json), and only those are cut (Data/terminal-cuts.json): RAMP-9, 13, 15
# and 16 keep their walls whole
_SPLIT = {'F1-RAMP-1': (674, 675), 'F1-RAMP-11': (674, 675), 'F1-RAMP-4': (734, 735), 'F1-RAMP-14': (734, 735)}
_PF = [TW.D('terminal-pieces.json'), TW.D('terminal-pieces-original.json')]
_PJ = [json.load(open(_f)) for _f in _PF]
for _i, _n in enumerate(N):
    _r, _, _part = _n['name'].partition('/STRUCTURE-')
    if _part in ('concrete', 'white') and _r in _SPLIT and _n.get('mesh') in _SPLIT[_r]:
        _old = _n['mesh']; _n['mesh'] = 3000 + _old
        for _pj in _PJ:
            _o = list(_pj['terminal_mesh_%d' % _old]); _o[0] = _o[0].replace('_cut', '')
            _pj.setdefault('terminal_mesh_%d' % (3000 + _old), _o)
        log.append('split: %s on its own mesh %d (its wall gets a gap room badge door)' % (_n['name'], 3000 + _old))
for _f, _pj in zip(_PF, _PJ): json.dump(_pj, open(_f, 'w'))

# the old F2 -> F1 gate stairs out (to-do 405: the gap rooms' spiral stairs and lifts take their place): S-G1..S-G3 at
# gates 5-7 and the S-G1 copies at gates 10 and 12, with their balustrades and F2 guards; S-G4 (gate 8 and the east
# gates' copies) stays. Their F2 slab holes closed by one patch piece (make_gap_rooms.py, gate 5's hole) laid at each.
_HOLE_DX = {'F1-GATE-5': 0.0, 'F1-GATE-6': 80.55, 'F1-GATE-7': 161.1, 'F1-GATE-10': -161.1, 'F1-GATE-12': -80.55}
_gone = 0
for _i, _n in enumerate(N):
    for _c in list(_n.get('children', [])):
        if N[_c]['name'] in ('S-G1', 'S-G2', 'S-G3'):
            _n['children'].remove(_c); _gone += 1; log.append('out: stair %s under %s (gap room stair replaces it)' % (N[_c]['name'], _n['name']))
for _g, _dx in _HOLE_DX.items():
    add('F1', 'F1-STAIRHOLE-%s' % _g[3:], 'f2_stairhole_patch')
    N[-1]['translation'] = [-_dx, 0.0, 0.0]
log.append('gate stairs out: %d; slab holes closed: %d' % (_gone, len(_HOLE_DX)))
