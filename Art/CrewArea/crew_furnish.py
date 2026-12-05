"""To-do 406 step C2: where the crew section's furniture stands (numbers: crew_geom.py; models: make_crew_furniture.py).
Shared by the layout (Tools/terminal_crew_edit.py) and the check renders (render_crew_furniture.py).

An item: dict(name, asset or None, p=(plan x, y, z) for a room's own item, or l=(x, y, z) in its parent's own model frame
(Blender: x, y = depth, -y = the front, z up) for a part under it, yaw = degrees about up (Blender z), kids=[...]).
Moving parts are their own items with the pivot at their origin: every locker door (LOCKER-nn/DOOR, hinge left), every
shower door (SHOWER-n/DOOR) and WC door (WC-n/DOOR, hinge axis), the badge gate's two glass flaps (BADGE-GATE/FLAP-W/-E).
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


def all_rooms():
    return [room_items(k) for k in range(6)] + [security_items(),
            ('F1-CREW-CORE', [dict(name='STAIR-RAILS', asset='crew_stair_rails', p=(0.0, 0.0, 0.0), yaw=0)])]
