# To-do 406 step C1: the crew section at the F1 west end in the terminal's layout (run last by Tools/terminal_edit.py,
# sharing its N, byname, add, log, copy_tree and the gap rooms' gap_door): its three pieces (Art/CrewArea/
# make_crew_section.py -> /Game/Terminal/Meshes/crew_solid / crew_glass / crew_lifts; the lift cars + doors are
# ATerminalLift's, spawned in ADPGameMode), its ceiling lamps like the rest of the terminal's (box#lamp, their lights come
# with them: none over the stair well or the lift core; the standby rest room dim, under its low ceiling) and its badge
# doors (the ramps' staff door, stretched; the lounge's sliding glass pair).  The tax free's old empty-floor lamps over
# it and the two tax free wall bays where the Floor 2 staff lobby is now go.
import importlib.util as _ilu
_sp = _ilu.spec_from_file_location('crew_geom', os.path.join(os.path.dirname(os.path.dirname(os.path.abspath(__file__))),
                                   'Art', 'CrewArea', 'crew_geom.py'))
CREW = _ilu.module_from_spec(_sp); _sp.loader.exec_module(CREW)


def _unhook(pred, why):
    gone = 0
    for _n in N:
        kids = _n.get('children')
        if not kids: continue
        keep = [c for c in kids if not pred(N[c])]
        if len(keep) != len(kids):
            for c in kids:
                if pred(N[c]): log.append('out: %s (%s)' % (N[c]['name'], why))
            _n['children'] = keep; gone += len(kids) - len(keep)
    return gone


_unhook(lambda n: n.get('name', '').startswith('F1-TAXFREE-UNDER/LAMP-') and -n['translation'][0] < CREW.XE + 0.5,
        'the crew section has its own lamps')
_unhook(lambda n: n.get('asset') == 'tf_wallbay_lux' and n.get('translation', [0, 0, 0])[1] > 3.0
        and n['translation'][2] > CREW.ZK, 'the crew core\'s Floor 2 staff lobby')

add('F1', 'F1-CREW/SOLID', 'crew_solid')
add('F1', 'F1-CREW/GLASS', 'crew_glass')
add('F1', 'F1-CREW/LIFTS', 'crew_lifts'); N[-1]['translation'] = [-CREW.LIFT_X1, 0.0, CREW.LIFT_Z]


def _lamp_ok(x, z, f):
    w = CREW.WELL; c = CREW.LIFT_CORE
    if f == 1 and w[0] - 0.6 < x < w[1] + 0.6 and w[2] - 0.6 < z < w[3] + 0.6: return False
    return not (c[0] - 0.6 < x < c[1] + 0.6 and c[2] - 0.6 < z < c[3] + 0.6)


def _grid(x0, x1, z0, z1, nx, nz):
    return [(x0 + (x1 - x0) * (i + 0.5) / nx, z0 + (z1 - z0) * (j + 0.5) / nz) for i in range(nx) for j in range(nz)]


_LAMPS = [('F1-CREW-ENTRY', 1, 5.33, _grid(CREW.XW, CREW.XC, CREW.ZS, CREW.ZC0, 3, 2)),
          ('F1-CREW-STORE', 1, 5.33, _grid(CREW.XR, CREW.XE, CREW.ZS, CREW.ZC0, 2, 1)),
          ('F1-CREW-CORRIDOR', 1, 5.33, [(-238.0 + 5.0 * i, 19.5) for i in range(12)]),
          ('F1-CREW-SPINE', 1, 5.33, [(-231.6, z) for z in (25.0, 31.0, 37.0, 43.0, 49.0)]),
          ('F1-CREW-BRIEFING', 1, 5.33, _grid(CREW.XW, CREW.XS0, CREW.ZC1, CREW.ZK, 2, 3)),
          ('F1-CREW-CORE', 1, 5.33, [(-240.2, 40.0), (-239.0, 44.6), (-235.5, 44.6), (-240.3, 50.4)]),
          ('F1-CREW-LOUNGE', 1, 5.33, _grid(CREW.XS1, CREW.XK, CREW.ZC1, CREW.ZN, 6, 6)),
          ('F1-CREW-KITCHEN', 1, 5.33, _grid(CREW.XK, CREW.XR, CREW.ZC1, CREW.ZN, 1, 5)),
          ('F1-CREW-REST', 1, 3.13, _grid(CREW.XR, CREW.XE, CREW.ZL, CREW.ZN, 2, 2) + [(-189.1, 22.5), (-183.1, 22.5)]),
          ('F2-CREW-LOBBY', 2, 11.33, [(-237.0, 40.0), (-237.0, 45.0), (-240.0, 50.4)])]
_LAMPS += [('F1-CREW-CHG-' + CREW.CR_NAMES[k], 1, 5.33, _grid(*CREW.changing(k), CREW.ZS, CREW.ZC0, 1, 2)) for k in range(6)]
for _room, _f, _y, _pts in _LAMPS:
    _k = 0
    for _x, _z in _pts:
        if not _lamp_ok(_x, _z, _f): continue
        _k += 1
        N.append({'name': '%s/LAMP-%03d' % (_room, _k), 'translation': [-_x, _y, _z], 'children': [len(N) + 1]})
        N.append({'name': 'box#lamp', 'scale': [1.2, 0.04, 0.6], 'mesh': 186})
        N[byname['F%d' % _f]]['children'].append(len(N) - 2)
    log.append('new: %s/LAMP-001..%03d' % (_room, _k))

# the doors (crew_geom.DOORS: the same table cut the openings and puts them on the plan)
for (_id, _f, _x, _z, _along, _w, _h, _typ, _a, _b) in CREW.DOORS:
    _src, _w0, _h0 = ('D-F1-RAMP-1-1', 2.0, 2.25) if _typ == 'secure' else ('D-F1-GATE-5-1', 2.4, 2.7)
    if abs(_z - CREW.ZS) < 0.01: _z = CREW.ZS - 0.07                    # (in the middle of the outer wall: cedar + concrete)
    gap_door(_src, _w0, _h0, _id, 'F%d' % _f, _x, (CREW.F2 + 0.01) if _f == 2 else 0.0, _z, _w, _h, _along == 'z')

# to-do 406 step C2: the furniture (Art/CrewArea/crew_furnish.py places it, make_crew_furniture.py models it): lockers
# with their own doors + number plates, benches (seats), coat hooks, vanities, showers + WCs with their own doors, the
# staff security (scanner, X-ray, tray table, desk + chair, badge gate with its own flaps), the crew stair's handrails.
import sys as _sys
_sys.path.insert(0, os.path.dirname(CREW.__file__))
_sf = _ilu.spec_from_file_location('crew_furnish', os.path.join(os.path.dirname(CREW.__file__), 'crew_furnish.py'))
FURN = _ilu.module_from_spec(_sf); _sf.loader.exec_module(FURN)


def _furn(parent_i, path, it, top):
    _yaw = math.radians(it.get('yaw', 0)) / 2
    _x, _y, _z = it['p'] if top else it['l']
    _n = {'name': path + '/' + it['name'], 'translation': [-_x, _y, _z] if top else [_x, _z, -_y], 'children': []}
    if _yaw: _n['rotation'] = [0.0, math.sin(_yaw), 0.0, math.cos(_yaw)]
    if it.get('asset'): _n['mesh'] = 90000 + len(N); _n['asset'] = it['asset']
    N.append(_n); _i = len(N) - 1; N[parent_i]['children'].append(_i)
    for _k in it.get('kids', []): _furn(_i, _n['name'], _k, False)
    return 1 + sum(1 for _k in it.get('kids', []))


for _room, _items in FURN.all_rooms():
    _c = sum(_furn(byname['F1'], _room, _it, True) for _it in _items)
    log.append('new: %s furniture, %d items' % (_room, len(_items)))
