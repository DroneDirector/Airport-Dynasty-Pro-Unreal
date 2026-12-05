"""To-do 406 step C1: the crew section's numbers (plan metres: x east, y up, z north), shared by the model
(Art/CrewArea/make_crew_section.py), the layout (Tools/terminal_crew_edit.py), the plan (Tools/terminal_crew_plan.py)
and the shells it cuts (make_taxfree.py: the entrance + the core's slab; make_pier_extension.py: the baggage hall door,
the Floor 2 staff lobby's wall).  The F1 west end under the tax free, x -241.1..-179.1, z 8..52 (concept:
Art/CrewArea/make_concept.py; the stair + lifts moved to the NW corner so they land in a staff lobby, not the shop)."""
XW, XE, ZS, ZN = -241.1, -179.1, 8.0, 52.0     # the section (XW, ZS: the tax free's outer walls; ZN: the baggage hall wall)
F0, F1C, F2, F2C = 0.012, 5.40, 6.0, 11.4       # floor finish, F1 ceiling, F2 floor, F2 ceiling
T = 0.15                                         # partitions
ZC0, ZC1 = 18.0, 21.0                            # the crew corridor (full length)
XC = -229.1                                      # entrance/security | changing rooms
CW = 38.0 / 6                                    # six changing rooms x -229.1..-191.1
XR = -191.1                                      # changing rooms | store; kitchen | rest room
XK = -197.1                                      # lounge | kitchen (open)
XS0, XS1 = -233.1, -230.1                        # the crew spine: corridor -> baggage hall (badge door) -> ramp 9
ZK = 38.5                                        # briefing room | stair + lift core
XL = -187.1; ZL = 24.0                           # the rest room's light lock x -191.1..-187.1, z 21..24
# C3b (owner 12-05: the 33 x 31 m lounge read as an empty hall): the block x XS1..XK split by real partitions -
#   a crew hall (XH0..XH1) from the corridor north; west of it the crew ops room, the quiet room + supplies store, the
#   second briefing room + fitness room; east of it the crew dining room (south) and the lounge (north, 14 x 14), both open
#   to the kitchen; the rest room cut at ZP into a recliner room (south) and a sleep pod room (north)
XH0, XH1 = -214.1, -211.1                        # the crew hall
ZO, ZQ, XQ = 33.0, 42.0, -222.1                  # ops | quiet + store | briefing 2 + fitness;  quiet/brief2 | store/fitness
ZD = 38.0                                        # dining | lounge
ZP = 38.0                                        # recliner rest room | sleep pod room
CEIL = 2.85                                      # the suspended ceilings' underside in every crew room (not the stair core)
# the core: dog-leg stair (2 x 17 risers of 0.1765, going 0.28), mid landing at 3.0 by the west wall, two lifts north
RISE, GO, NR = (F2 - F0) / 34, 0.28, 17
SX_FOOT, SX_LAND = -234.7, -234.7 - 16 * GO      # flight 1 foot / landing edge (-239.18)
SZ1 = (40.0, 41.3)                               # flight 1 band (up westward)
SZ2 = (38.6, 39.95)                              # flight 2 band (up eastward to F2)
WELL = (SX_LAND, SX_FOOT, 38.6, 41.3)            # the F2 slab's hole over both flights
LIFT_X1, LIFT_Z = -233.3, 52.0                   # crew_lifts origin (doors -z, front at z 48.88)
LIFT_CORE = (-238.92, -233.4, 48.88, 51.9)
LIFT_CARS = ((-237.6, 50.3), (-234.8, 50.3))     # ATerminalLift (yaw -90 = doors -z)
CORE = (XW, XS0, ZK, 51.9)

def changing(k):
    x0 = XC + k * CW; return x0, x0 + CW

CR_NAMES = ['GROUND-M', 'GROUND-F', 'CABIN-M', 'CABIN-F', 'CLEAN-M', 'CLEAN-F']
CR_TITLE = ['Ground crew changing (men)', 'Ground crew changing (women)', 'Cabin crew + pilots changing (men)',
            'Cabin crew + pilots changing (women)', 'Cleaning + catering changing (men)', 'Cleaning + catering changing (women)']

# rooms: id, floor, name, x0, z0, x1, z1, kind, floor finish
ROOMS = [('F1-CREW-ENTRY', 1, 'Crew entrance + staff security', XW, ZS, XC, ZC0, 'staff_security', 'MI_T_terrazzo')]
ROOMS += [('F1-CREW-CHG-' + CR_NAMES[k], 1, CR_TITLE[k], changing(k)[0], ZS, changing(k)[1], ZC0, 'crew_changing', 'MI_T_tile')
          for k in range(6)]
ROOMS += [('F1-CREW-STORE', 1, 'Crew store', XR, ZS, XE, ZC0, 'crew_store', 'MI_T_epoxy'),
          ('F1-CREW-CORRIDOR', 1, 'Crew corridor', XW, ZC0, XE, ZC1, 'crew_corridor', 'MI_T_terrazzo'),
          ('F1-CREW-SPINE', 1, 'Crew corridor to the apron', XS0, ZC1, XS1, ZN, 'crew_corridor', 'MI_T_terrazzo'),
          ('F1-CREW-BRIEFING', 1, 'Crew briefing room', XW, ZC1, XS0, ZK, 'crew_briefing', 'MI_T_carpetGrey'),
          ('F1-CREW-CORE', 1, 'Crew stair + lifts', XW, ZK, XS0, ZN, 'crew_core', 'MI_T_terrazzo'),
          ('F1-CREW-HALL', 1, 'Crew hall', XH0, ZC1, XH1, ZN, 'crew_corridor', 'MI_T_crewVinyl'),
          ('F1-CREW-OPS', 1, 'Crew room + dispatch', XS1, ZC1, XH0, ZO, 'crew_ops', 'MI_T_carpetGrey'),
          ('F1-CREW-QUIET', 1, 'Crew quiet room', XS1, ZO, XQ, ZQ, 'crew_quiet', 'MI_T_carpetBlue'),
          ('F1-CREW-SUPPLIES', 1, 'Crew supplies store', XQ, ZO, XH0, ZQ, 'crew_store', 'MI_T_epoxy'),
          ('F1-CREW-BRIEFING-2', 1, 'Crew briefing room 2', XS1, ZQ, XQ, ZN, 'crew_briefing', 'MI_T_carpetGrey'),
          ('F1-CREW-FITNESS', 1, 'Crew fitness room', XQ, ZQ, XH0, ZN, 'crew_fitness', 'MI_T_rubber'),
          ('F1-CREW-DINING', 1, 'Crew dining room', XH1, ZC1, XK, ZD, 'crew_lounge', 'M_WoodFloor'),
          ('F1-CREW-LOUNGE', 1, 'Crew lounge', XH1, ZD, XK, ZN, 'crew_lounge', 'M_WoodFloor'),
          ('F1-CREW-KITCHEN', 1, 'Crew kitchen', XK, ZC1, XR, ZN, 'crew_kitchen', 'MI_T_tileDark'),
          ('F1-CREW-REST-LOCK', 1, 'Standby rest room light lock', XR, ZC1, XL, ZL, 'crew_rest', 'MI_T_carpetBlue'),
          ('F1-CREW-REST', 1, 'Standby rest room', XR, ZL, XE, ZP, 'crew_rest', 'MI_T_carpetBlue'),
          ('F1-CREW-SLEEP', 1, 'Standby sleep pod room', XR, ZP, XE, ZN, 'crew_rest', 'MI_T_carpetBlue'),
          ('F1-CREW-REST-ENTRY', 1, 'Standby rest room (entry)', XL, ZC1, XE, ZL, 'crew_rest', 'MI_T_carpetBlue'),
          ('F2-CREW-LOBBY', 2, 'Crew stair + lift lobby (Floor 2)', XW, ZK, XS0, ZN, 'crew_core', None)]

# doors: id, floor, x, z, along ('x': in a wall of constant z), w, h, type, room a, room b
#   'secure' = badge door (staff only, PaxNav keeps passengers out), 'slide' = sliding glass pair
DOORS = [('D-F1-CREW-ENTRY', 1, -236.0, ZS, 'x', 1.6, 2.4, 'secure', 'F1-CREW-ENTRY', 'OUTSIDE'),
         ('D-F1-CREW-APRON', 1, -231.6, ZN, 'x', 1.2, 2.25, 'secure', 'F1-CREW-SPINE', 'F1-BAGHALL'),
         ('D-F1-CREW-BRIEFING', 1, XS0, 30.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-BRIEFING', 'F1-CREW-SPINE'),
         ('D-F1-CREW-OPS-1', 1, XS1, 26.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-OPS', 'F1-CREW-SPINE'),
         ('D-F1-CREW-HALL', 1, -212.6, ZC1, 'x', 2.2, 2.5, 'slide', 'F1-CREW-HALL', 'F1-CREW-CORRIDOR'),
         ('D-F1-CREW-OPS-2', 1, XH0, 28.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-OPS', 'F1-CREW-HALL'),
         ('D-F1-CREW-QUIET', 1, XS1, 37.5, 'z', 1.2, 2.25, 'secure', 'F1-CREW-QUIET', 'F1-CREW-SPINE'),
         ('D-F1-CREW-SUPPLIES', 1, XH0, 37.5, 'z', 1.2, 2.25, 'secure', 'F1-CREW-SUPPLIES', 'F1-CREW-HALL'),
         ('D-F1-CREW-BRIEFING-2', 1, XS1, 47.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-BRIEFING-2', 'F1-CREW-SPINE'),
         ('D-F1-CREW-FITNESS', 1, XH0, 47.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-FITNESS', 'F1-CREW-HALL'),
         ('D-F1-CREW-DINING-1', 1, -204.1, ZC1, 'x', 2.4, 2.5, 'slide', 'F1-CREW-DINING', 'F1-CREW-CORRIDOR'),
         ('D-F1-CREW-DINING-2', 1, XH1, 30.0, 'z', 1.6, 2.25, 'open', 'F1-CREW-DINING', 'F1-CREW-HALL'),
         ('D-F1-CREW-LOUNGE-1', 1, XH1, 40.5, 'z', 1.6, 2.25, 'open', 'F1-CREW-LOUNGE', 'F1-CREW-HALL'),
         ('D-F1-CREW-LOUNGE-2', 1, -200.1, ZD, 'x', 1.6, 2.25, 'open', 'F1-CREW-LOUNGE', 'F1-CREW-DINING'),
         ('D-F1-CREW-SLEEP', 1, -185.1, ZP, 'x', 1.2, 2.25, 'secure', 'F1-CREW-SLEEP', 'F1-CREW-REST'),
         ('D-F1-CREW-STORE', 1, -185.1, ZC0, 'x', 1.2, 2.25, 'secure', 'F1-CREW-STORE', 'F1-CREW-CORRIDOR'),
         ('D-F1-CREW-REST-1', 1, -189.1, ZC1, 'x', 1.2, 2.25, 'secure', 'F1-CREW-REST-LOCK', 'F1-CREW-CORRIDOR'),
         ('D-F1-CREW-REST-2', 1, XL, 22.5, 'z', 1.2, 2.25, 'secure', 'F1-CREW-REST-LOCK', 'F1-CREW-REST-ENTRY'),
         ('D-F2-CREW-LOBBY', 2, -240.0, ZN, 'x', 1.2, 2.25, 'secure', 'F2-CREW-LOBBY', 'F2-WALK')]
DOORS += [('D-F1-CREW-CHG-%s' % CR_NAMES[k], 1, changing(k)[0] + 3.2, ZC0, 'x', 1.2, 2.25, 'secure',
           'F1-CREW-CHG-' + CR_NAMES[k], 'F1-CREW-CORRIDOR') for k in range(6)]
SEC_GAP = (-237.3, -232.1)                       # the staff security lane through the glass at z 18 (scanner: C2)

def hole(d):
    """a door's opening (along its wall: s0, s1, y0, y1): posts 0.1 outside the leaves, head 0.14 over them"""
    c = d[2] if d[4] == 'x' else d[3]; y = F2 if d[1] == 2 else 0.0
    return c - d[5] / 2 - 0.1, c + d[5] / 2 + 0.1, y, y + d[6] + 0.14

def holes_on(along, at, floor=1):
    return [hole(d) for d in DOORS if d[4] == along and d[1] == floor and abs((d[3] if along == 'x' else d[2]) - at) < 0.01]

# Clear floor zones for C2/C3 furniture (x0, z0, x1, z1, what)
ZONES = [(changing(k)[0] + 0.2, ZS + 0.15, changing(k)[1] - 0.2, ZS + 0.75, 'lockers') for k in range(6)] + \
        [(changing(k)[0] + 0.6, ZS + 2.2, changing(k)[1] - 1.8, ZS + 2.6, 'bench') for k in range(6)] + \
        [(changing(k)[1] - 1.4, ZS + 3.6, changing(k)[1] - 0.1, ZS + 7.5, 'showers') for k in range(6)] + \
        [(changing(k)[0] + 0.3, ZS + 7.0, changing(k)[0] + 2.4, ZC0 - 0.3, 'wc') for k in range(6)] + \
        [(SEC_GAP[0], 12.0, SEC_GAP[1], 17.8, 'staff scanner lane'), (XW + 0.4, 9.0, -237.8, 17.0, 'security desk + trays'),
         (XH1 + 0.3, ZD + 0.3, XK - 0.3, ZN - 0.3, 'lounge: sofa + TV, 3 tables, quiet corner'),
         (XH1 + 0.3, ZC1 + 0.3, XK - 0.3, ZD - 0.3, 'dining tables'), (XK + 0.2, 23.0, XR - 0.2, 51.6, 'kitchen units'),
         (XS1 + 0.3, ZC1 + 0.3, XH0 - 0.3, ZO - 0.3, 'ops desks + flight screens + crew tables'),
         (XS1 + 0.3, ZO + 0.3, XQ - 0.3, ZQ - 0.3, 'quiet armchairs + reading lamps'), (XQ + 0.3, ZO + 0.3, XH0 - 0.3, ZQ - 0.3, 'shelving'),
         (XS1 + 0.3, ZQ + 0.3, XQ - 0.3, ZN - 0.3, 'briefing 2 table + screen'), (XQ + 0.3, ZQ + 0.3, XH0 - 0.3, ZN - 0.3, 'gym'),
         (XR + 0.5, ZL + 0.5, XE - 0.5, ZP - 0.3, 'recliners + side tables'), (XR + 0.5, ZP + 0.3, XE - 0.3, ZN - 0.3, 'sleep pods'), (XW + 0.5, 22.0, XS0 - 0.5, 37.8, 'briefing table + screen')]


def g6(v, off=0.0):
    """the ceiling grid (600 mm tiles, one grid for the whole section: tees on multiples of 0.6 m)"""
    import math
    return 0.6 * math.floor((v - off) / 0.6 + 0.5) + off


def _lgrid(x0, x1, z0, z1, nx, nz):
    """lamps nx x nz over a room, each snapped to the ceiling grid (1200 x 600 panels: centre on a tee across x)"""
    return [(g6(x0 + (x1 - x0) * (i + 0.5) / nx), g6(z0 + (z1 - z0) * (j + 0.5) / nz, 0.3)) for i in range(nx) for j in range(nz)]


LAMP_Y = CEIL - 0.015                            # the lamp's 40 mm box sits through the tile plane (no face on a face)
# ceiling lamps per room: room, floor, height, points (Tools/terminal_crew_edit.py adds them; the C++ lamp code lights them)
LAMPS = [('F1-CREW-ENTRY', 1, LAMP_Y, _lgrid(XW, XC, ZS, ZC0, 3, 3)),
         ('F1-CREW-STORE', 1, LAMP_Y, _lgrid(XR, XE, ZS, ZC0, 3, 2)),
         ('F1-CREW-CORRIDOR', 1, LAMP_Y, [(g6(-238.0 + 4.0 * i), 19.5) for i in range(15)]),
         ('F1-CREW-SPINE', 1, LAMP_Y, [(-231.6, g6(z, 0.3)) for z in (23.5, 28.0, 32.5, 37.0)] + [(-231.6, g6(z, 0.3)) for z in (42.0, 46.5, 51.0)]),
         ('F1-CREW-BRIEFING', 1, LAMP_Y, _lgrid(XW, XS0, ZC1, ZK, 2, 4)),
         ('F1-CREW-CORE', 1, 5.33, [(-240.2, 40.0), (-239.0, 44.6), (-235.5, 44.6), (-240.3, 50.4)]),
         ('F1-CREW-HALL', 1, LAMP_Y, [(g6((XH0 + XH1) / 2), g6(z, 0.3)) for z in (24.0, 29.0, 34.0, 39.0, 44.0, 49.0)]),
         ('F1-CREW-OPS', 1, LAMP_Y, _lgrid(XS1, XH0, ZC1, ZO, 4, 3)),
         ('F1-CREW-QUIET', 1, LAMP_Y, _lgrid(XS1, XQ, ZO, ZQ, 2, 2)),
         ('F1-CREW-SUPPLIES', 1, LAMP_Y, _lgrid(XQ, XH0, ZO, ZQ, 2, 2)),
         ('F1-CREW-BRIEFING-2', 1, LAMP_Y, _lgrid(XS1, XQ, ZQ, ZN, 2, 3)),
         ('F1-CREW-FITNESS', 1, LAMP_Y, _lgrid(XQ, XH0, ZQ, ZN, 2, 3)),
         ('F1-CREW-DINING', 1, LAMP_Y, _lgrid(XH1, XK, ZC1, ZD, 3, 4)),
         ('F1-CREW-LOUNGE', 1, LAMP_Y, _lgrid(XH1, XK, ZD, ZN, 3, 3)),
         ('F1-CREW-KITCHEN', 1, LAMP_Y, _lgrid(XK, XR, ZC1, ZN, 1, 6)),
         ('F1-CREW-REST', 1, LAMP_Y, _lgrid(XR, XE, ZL, ZP, 2, 2) + [(g6(-189.1), 22.5), (g6(-183.1), 22.5)]),
         ('F1-CREW-SLEEP', 1, LAMP_Y, _lgrid(XR, XE, ZP, ZN, 2, 2)),
         ('F2-CREW-LOBBY', 2, 11.33, [(-237.0, 40.0), (-237.0, 45.0), (-240.0, 50.4)])]
LAMPS += [('F1-CREW-CHG-' + CR_NAMES[k], 1, LAMP_Y, _lgrid(*changing(k), ZS, ZC0, 2, 3)) for k in range(6)]
DIM_ROOMS = ('F1-CREW-REST', 'F1-CREW-SLEEP')       # warm + dim (the render's; the game's lamp code has its own levels)
