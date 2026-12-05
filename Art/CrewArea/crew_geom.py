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
          ('F1-CREW-LOUNGE', 1, 'Crew lounge', XS1, ZC1, XK, ZN, 'crew_lounge', 'M_WoodFloor'),
          ('F1-CREW-KITCHEN', 1, 'Crew kitchen', XK, ZC1, XR, ZN, 'crew_kitchen', 'MI_T_tileDark'),
          ('F1-CREW-REST-LOCK', 1, 'Standby rest room light lock', XR, ZC1, XL, ZL, 'crew_rest', 'MI_T_carpetBlue'),
          ('F1-CREW-REST', 1, 'Standby rest room', XR, ZL, XE, ZN, 'crew_rest', 'MI_T_carpetBlue'),
          ('F1-CREW-REST-ENTRY', 1, 'Standby rest room (entry)', XL, ZC1, XE, ZL, 'crew_rest', 'MI_T_carpetBlue'),
          ('F2-CREW-LOBBY', 2, 'Crew stair + lift lobby (Floor 2)', XW, ZK, XS0, ZN, 'crew_core', None)]

# doors: id, floor, x, z, along ('x': in a wall of constant z), w, h, type, room a, room b
#   'secure' = badge door (staff only, PaxNav keeps passengers out), 'slide' = sliding glass pair
DOORS = [('D-F1-CREW-ENTRY', 1, -236.0, ZS, 'x', 1.6, 2.4, 'secure', 'F1-CREW-ENTRY', 'OUTSIDE'),
         ('D-F1-CREW-APRON', 1, -231.6, ZN, 'x', 1.2, 2.25, 'secure', 'F1-CREW-SPINE', 'F1-BAGHALL'),
         ('D-F1-CREW-BRIEFING', 1, XS0, 30.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-BRIEFING', 'F1-CREW-SPINE'),
         ('D-F1-CREW-LOUNGE-1', 1, XS1, 26.0, 'z', 1.2, 2.25, 'secure', 'F1-CREW-LOUNGE', 'F1-CREW-SPINE'),
         ('D-F1-CREW-LOUNGE-2', 1, -214.0, ZC1, 'x', 2.4, 2.7, 'slide', 'F1-CREW-LOUNGE', 'F1-CREW-CORRIDOR'),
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
         (XS1 + 1.0, 23.0, XK - 1.0, 50.0, 'lounge tables + sofas'), (XK + 0.2, 23.0, XR - 0.2, 51.6, 'kitchen units'),
         (XR + 0.5, ZL + 0.5, XE - 0.5, 51.5, 'recliners + sleep pods'), (XW + 0.5, 22.0, XS0 - 0.5, 37.8, 'briefing table + screen')]
