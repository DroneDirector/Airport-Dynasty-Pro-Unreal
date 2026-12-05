"""To-do 406 step C2: where the crew section's furniture stands (numbers: crew_geom.py; models: make_crew_furniture.py).
Shared by the layout (Tools/terminal_crew_edit.py) and the check renders (render_crew_furniture.py).

An item: dict(name, asset or None, p=(plan x, y, z) for a room's own item, or l=(x, y, z) in its parent's own model frame
(Blender: x, y = depth, -y = the front, z up) for a part under it, yaw = degrees about up (Blender z), kids=[...]).
Moving parts are their own items with the pivot at their origin: every locker door (LOCKER-nn/DOOR, hinge left), every
shower door (SHOWER-n/DOOR) and WC door (WC-n/DOOR, hinge axis), the badge gate's two glass flaps (BADGE-GATE/FLAP-W/-E).
C3 moving parts: each recliner's BACK + FOOTREST (pivots: seat back edge / seat front edge), each sleep pod's CURTAIN-n
(pivot: the rail's west end, scale x to close). Places to sit (C3): lounge TABLE-nn/CHAIR-1..4, SECTIONAL/SOFA-1..7,
briefing CHAIR-1..12, RECLINER-CHAIR-01..08.
Places to sit, for ABabylonModel::SeatSpots (names with BENCH / CHAIR): each bench's four leg frames are BENCH-1..4, each
with its own SitPoint on the slats and a BackIK behind it (facing the lockers); the security desk's DESK-CHAIR (base +
its back as its own part).
Lockers: one per crew member of the room's people (Data/people-roster.json, 12-05: ground 8 + 8, cabin 10 + 10, pilots
8 + 8, cleaners 4 + 4, catering none yet) and spares: 19 along each room's south wall, 12 more on the west wall in the
two cabin crew + pilots rooms (31 for 18)."""
import crew_geom as C

LOCKER_W, LOCKER_D, N_SOUTH, N_WEST = 0.30, 0.50, 19, 12
BENCH_LEGS = (-1.1625, -0.3875, 0.3875, 1.1625)
SHOWER_W, SHOWER_D, WC_W, WC_D = 1.30, 1.20, 1.35, 1.50
WALL_IN = C.T / 2                                       # a partition's face from its middle line
ZS_IN = C.ZS + 0.06                                     # the outer south wall's inner face (make_crew_section XW_, ZS_)
Y0 = C.F0 - 0.001                                       # standing on the floor finish (1 mm into it: no face on a face)


def _digits(n):
    """the door's number plate, two figures (the game shows the model mirrored: figures drawn mirrored, the tens on +x)"""
    s = '%02d' % n
    return [dict(name='NO-%d' % (k + 1), asset='crew_digit_' + s[k], l=((0.0065 if k == 0 else -0.0065) + 0.147, -0.0015, 1.415), yaw=0)
            for k in range(2)]


def _locker(n, p, yaw):
    door = dict(name='DOOR', asset='crew_locker_door', l=(-0.150, -0.514, 0.12), yaw=0, kids=_digits(n))
    return dict(name='LOCKER-%02d' % n, asset='crew_locker', p=p, yaw=yaw, kids=[door])


def room_items(k):
    x0, x1 = C.changing(k)
    out = []
    n = 0
    for i in range(N_SOUTH):
        n += 1; out.append(_locker(n, (x0 + 0.2 + LOCKER_W * (i + 0.5), Y0, ZS_IN + 0.002), 0))
    if C.CR_NAMES[k].startswith('CABIN'):
        for i in range(N_WEST):
            n += 1; out.append(_locker(n, (x0 + WALL_IN + 0.002, Y0, 9.0 + LOCKER_W * (i + 0.5)), -90))
    legs = [dict(name='BENCH-%d' % (j + 1), asset='crew_bench_leg', l=(bx, 0.0, 0.0), yaw=0,
                 kids=[dict(name='SitPoint', asset=None, l=(0.0, 0.0, 0.46), yaw=0),
                       dict(name='BackIK', asset=None, l=(0.0, -0.3, 0.46), yaw=0)]) for j, bx in enumerate(BENCH_LEGS)]
    out.append(dict(name='SEATING-1', asset=None, p=(x0 + 2.55, Y0, 10.4), yaw=0,
                    kids=[dict(name='SLATS', asset='crew_bench_slats', l=(0, 0, 0), yaw=0)] + legs))
    out.append(dict(name='COAT-HOOKS-1', asset='crew_coat_hooks', p=(x0 + WALL_IN, 1.62, 13.8), yaw=-90))
    out.append(dict(name='VANITY', asset='crew_vanity', p=(x1 - WALL_IN, Y0, 10.2), yaw=90))
    sd = [dict(name='SHOWER-%d/DOOR' % (j + 1), asset='crew_shower_door_glass', l=(-SHOWER_W * 1.5 + SHOWER_W * j + 0.04 + 0.004, -SHOWER_D + 0.008, 0.075), yaw=0)
          for j in range(3)]
    out.append(dict(name='SHOWERS', asset='crew_shower_bank', p=(x1 - WALL_IN, Y0, 13.55), yaw=90,
                    kids=[dict(name='SHOWER-GLASS', asset='crew_shower_glass', l=(0, 0, 0), yaw=0)] + sd))
    wd = [dict(name='WC-%d/DOOR' % (j + 1), asset='crew_wc_door', l=(-WC_W + WC_W * j + 0.302, -WC_D - 0.0145, 0.0), yaw=0) for j in range(2)]
    out.append(dict(name='WCS', asset='crew_wc_bank', p=(x0 + WALL_IN, Y0, 16.55), yaw=-90, kids=wd))
    return 'F1-CREW-CHG-' + C.CR_NAMES[k], out


def security_items():
    flaps = lambda side: [dict(name='FLAP-' + side, asset='crew_badgegate_flap_glass', l=((-0.1, 0.0, 0.0) if side == 'W' else (0.1, 0.0, 0.0)),
                               yaw=180 if side == 'W' else 0)]
    return 'F1-CREW-ENTRY', [
        dict(name='BADGE-GATE/POST-W', asset='crew_badgegate_post', p=(-234.0, Y0, 12.9), yaw=0, kids=flaps('W')),
        dict(name='BADGE-GATE/POST-E', asset='crew_badgegate_post', p=(-233.2, Y0, 12.9), yaw=0, kids=flaps('E')),
        dict(name='TRAY-TABLE', asset='crew_tray_table', p=(-236.4, Y0, 12.6), yaw=0),
        dict(name='XRAY', asset='crew_xray', p=(-236.4, Y0, 15.0), yaw=0),
        dict(name='WALK-THROUGH-SCANNER', asset='crew_scanner', p=(-233.6, Y0, 15.2), yaw=0),
        dict(name='SECURITY-DESK', asset='crew_sec_desk', p=(-239.3, Y0, 14.6), yaw=90),
        dict(name='DESK-CHAIR', asset='crew_chair_base', p=(-240.05, Y0, 14.6), yaw=-90,
             kids=[dict(name='BACK', asset='crew_chair_back', l=(0, 0, 0), yaw=0)])]


# ================================================================ C3: lounge, kitchen, briefing, standby rest room
ZN_IN = C.ZN - 0.1 - 0.009                              # the outer north wall's lining face (make_crew_section LN)
XW_IN = C.XW + 0.06 + 0.009                             # the outer west wall's lining face


def _seat(name, asset, l, yaw, sit, back, kids=()):
    """A place to sit: its own model (reaching the floor) + SitPoint + BackIK (the sitter faces away from BackIK)."""
    return dict(name=name, asset=asset, l=l, yaw=yaw, kids=list(kids) + [dict(name='SitPoint', asset=None, l=sit, yaw=0),
                                                                        dict(name='BackIK', asset=None, l=back, yaw=0)])


def lounge_items():
    out = []
    n = 0
    for px in (-226.0, -222.0, -218.0, -214.0):
        for pz in (29.0, 33.5, 38.0, 42.5):
            n += 1
            ch = [_seat('CHAIR-%d' % (j + 1), 'crew_lounge_chair', l, yaw, (0, -0.02, 0.48), (0, 0.23, 0.48))
                  for j, (l, yaw) in enumerate((((0, 0.66, 0), 0), ((0, -0.66, 0), 180), ((0.66, 0, 0), -90), ((-0.66, 0, 0), 90)))]
            out.append(dict(name='TABLE-%02d' % n, asset='crew_lounge_table', p=(px, Y0, pz), yaw=0, kids=ch))
    cush = lambda dx: [dict(name='SEAT-CUSHION', asset='crew_sofa_seat_cushion', l=(dx, -0.575, 0.295), yaw=0),
                       dict(name='BACK-CUSHION', asset='crew_sofa_back_cushion', l=(dx, -0.30, 0.445), yaw=0)]
    sit = lambda dx: ((dx, -0.55, 0.46), (dx, -0.15, 0.46))
    sofa = [_seat('SOFA-%d' % (j + 1), 'crew_sofa_module', (x, 0, 0), 0, *sit(0), kids=cush(0)) for j, x in enumerate((-2.0, -1.2, -0.4, 0.4))]
    sofa.append(_seat('SOFA-5', 'crew_sofa_corner', (1.275, 0, 0), 0, *sit(-0.09), kids=cush(-0.09)))
    sofa += [_seat('SOFA-%d' % (6 + j), 'crew_sofa_module', (1.75, y, 0), -90, *sit(0), kids=cush(0)) for j, y in enumerate((-1.35, -2.15))]
    sofa += [dict(name='ARM-E', asset='crew_sofa_arm', l=(-2.501, 0, 0), yaw=0),
             dict(name='ARM-N', asset='crew_sofa_arm', l=(1.75, -2.651, 0), yaw=-90)]
    out.append(dict(name='SECTIONAL', asset=None, p=(-205.5, Y0, 46.6), yaw=0, kids=sofa))
    out.append(dict(name='TV-CONSOLE', asset='crew_tv_console', p=(-205.0, Y0, ZN_IN), yaw=180))
    out.append(dict(name='TV', asset='crew_tv', p=(-205.0, 1.45, ZN_IN), yaw=180))
    for k, (px, pz) in enumerate(((-229.4, 51.3), (-198.0, 51.3), (-229.4, 21.8), (-203.2, 51.45), (-206.8, 51.45))):
        out.append(dict(name='PLANT-%d' % (k + 1), asset='crew_plant', p=(px, Y0, pz), yaw=37 * k))
    return 'F1-CREW-LOUNGE', out


def kitchen_items():
    x = C.XR - WALL_IN
    top = 0.87 + 0.038
    return 'F1-CREW-KITCHEN', [
        dict(name='KITCHEN-RUN', asset='crew_kitchen_run', p=(x, Y0, 45.0), yaw=90,
             kids=[dict(name='TAP', asset='crew_tap', l=(2.85, -0.07, top), yaw=0),
                   dict(name='COFFEE-MACHINE', asset='crew_coffee', l=(1.0, -0.30, top), yaw=0),
                   dict(name='MICROWAVE', asset='crew_microwave', l=(6.45, -0.32, top), yaw=0)]),
        dict(name='FRIDGE', asset='crew_fridge', p=(x, Y0, 45.40), yaw=90)]


def briefing_items():
    cx, cz = -237.1, 29.5
    ch = []
    for j in range(6):
        z = cz - 2.0 + 0.8 * j
        for side, (px, yaw) in enumerate(((cx - 1.1, -90), (cx + 1.1, 90))):
            ch.append(dict(name='CHAIR-%d' % (len(ch) + 1), asset='crew_chair_base', p=(px, Y0, z), yaw=yaw,
                           kids=[dict(name='BACK', asset='crew_chair_back', l=(0, 0, 0), yaw=0),
                                 dict(name='SitPoint', asset=None, l=(0, -0.02, 0.50), yaw=0),
                                 dict(name='BackIK', asset=None, l=(0, 0.27, 0.50), yaw=0)]))
    return 'F1-CREW-BRIEFING', [dict(name='BRIEFING-TABLE', asset='crew_brief_table', p=(cx, Y0, cz), yaw=90)] + ch + [
        dict(name='WALL-SCREEN', asset='crew_brief_screen', p=(cx, 1.55, C.ZC1 + WALL_IN), yaw=0),
        dict(name='WHITEBOARD', asset='crew_whiteboard', p=(XW_IN, 1.45, 30.0), yaw=-90),
        dict(name='PLANT-1', asset='crew_plant', p=(-240.5, Y0, 37.9), yaw=0)]


def rest_items():
    out = []
    n = 0
    for px, yaw in ((-190.15, -90), (-180.05, 90)):
        for pz in (28.0, 31.0, 34.0, 37.0):
            n += 1
            out.append(dict(name='RECLINER-CHAIR-%02d' % n, asset='crew_recliner_body', p=(px, Y0, pz), yaw=yaw,
                            kids=[dict(name='BACK', asset='crew_recliner_back', l=(0, 0.02, 0.40), yaw=0),
                                  dict(name='FOOTREST', asset='crew_recliner_footrest', l=(0, -0.80, 0.33), yaw=0),
                                  dict(name='SitPoint', asset=None, l=(0, -0.40, 0.47), yaw=0),
                                  dict(name='BackIK', asset=None, l=(0, 0.12, 0.47), yaw=0)]))
        for k, pz in enumerate((29.5, 32.5, 35.5)):
            out.append(dict(name='SIDE-TABLE-%s%d' % ('W' if yaw < 0 else 'E', k + 1), asset='crew_side_table',
                            p=(px - 0.35 if yaw < 0 else px + 0.35, Y0, pz), yaw=0))
    PD = 1.15
    for s, px in enumerate((-188.2, -184.0)):
        kids = [dict(name='LADDER', asset='crew_pod_ladder', l=(0.30, -PD, 0.0), yaw=0)]
        for j, (z0, z1) in enumerate(((0.10, 1.20), (1.202, 2.30))):
            kids += [dict(name='CURTAIN-%d' % (j + 1), asset='crew_pod_curtain', l=(-0.98, -PD + 0.11, z1 - 0.15), yaw=0),
                     dict(name='LAMP-%d' % (j + 1), asset='crew_pod_lamp', l=(1.03, -0.62, z0 + 0.62), yaw=-90)]
        out.append(dict(name='SLEEP-PODS-%d' % (s + 1), asset='crew_pod_stack', p=(px, Y0, ZN_IN), yaw=180, kids=kids))
    return 'F1-CREW-REST', out


def all_rooms():
    return [room_items(k) for k in range(6)] + [security_items(), lounge_items(), kitchen_items(), briefing_items(), rest_items(),
            ('F1-CREW-CORE', [dict(name='STAIR-RAILS', asset='crew_stair_rails', p=(0.0, 0.0, 0.0), yaw=0)])]
