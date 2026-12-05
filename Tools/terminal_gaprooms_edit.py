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
    add('F1', 'F1-GAP-%s/LIFTS' % _g, 'gap_lifts_side' if _g == 'N7' else 'gap_lifts_pair')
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
