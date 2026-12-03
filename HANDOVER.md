# Handover: where the work stands (2026-11-09; updated 2026-11-11)

Read CLAUDE.md (rules and the agreed plan), TODO.md (open items) and CODE-MAP.md (where everything is) first.

## FOR THE PC CHAT - from the phone chat (2026-12-03 10:15): tax-free entrance portal - FOR LATER (not now)
The owner picked an open entrance (no door) for the tax-free shop, the "angled portal": sides leaning outward so it is
wider at the top, about 4 times as wide as an ordinary room doorway. Blueprint (approved as a design, to be built later
when the owner asks): Blueprints/Terminal/TaxFreePortal/TaxFree-AngledPortal.png (already in your folder; LFS, commit it),
drawn by Blueprints/Terminal/TaxFreePortal/make_taxfree_portal.py. The design:
- Opening 4.80 m wide at the floor, 5.60 m at the top (each side leans out 0.40 m), 3.00 m clear height. No door.
- Lining 0.25 m wide all round (both jambs and the head), lacquered violet (the tax-free colour), wrapping through the
  0.20 m wall and standing 0.05 m proud of both wall faces.
- A warm-white LED strip in the head's soffit lights the entrance floor (Lumen; an emissive strip plus a soft rect light).
- TAX FREE letters on the wall above the portal.
- Closed at night by a roll-down grille hidden above the head (opens/closes with the shop's hours).
- EVERY tax-free shop gets this portal (owner, 10:34), sized to its own opening: the sides always lean out 0.40 m each
  and the height stays 3.00 m; the floor width is the opening's width:
  - F2-TAXFREE-W (the big walk-through beside the baggage claim): it has NO entrance in the plan yet. Give it two portals,
    4.80 m at the floor / 5.60 m at the top: IN from F2-ESCALATOR-HALL (its east side, x -119.15) and OUT to F2-WALK
    (its glass north front, z 52), as real walk-through duty frees work. Add both as 'open' doors to the plan
    (Data/terminal-plan.json) so the walking paths use them.
  - F2-TAXFREE (the walk-through over the Grand Hall): D-F2-TAXFREE-1 to the landing 8.00 m / 8.80 m, and
    D-F2-TAXFREE-2 to the Food Walk 6.00 m / 6.80 m.
  - F2-DUTYFREE (non-Schengen, concourse): the main entrance in its 24 m shop front (z 52) gets a 4.80 m / 5.60 m portal.
  (Ordinary shops, e.g. Books and news and the concourse shops, keep their own fronts.)
- Checked to fit (2026-12-03): floor 2 is 5.4 m floor to ceiling, the portal with its letters needs about 4.3 m. F2-TAXFREE's
  two entrances are in solid walls with room to spare (the landing lift E-01 is 5.5 m away). On a GLASS shop front
  (F2-TAXFREE-W north side, F2-DUTYFREE's 24 m front at z 52) the portal stands in the glazing as a freestanding violet
  frame with glass running out both sides, plus a solid header band above it (full portal width, up to the ceiling or
  1.2 m tall) that carries the TAX FREE letters and hides the night grille.
- Model it in Blender (owner's rule), as a modular piece placed from the layout; the wall gets the angled cut.
Other entrance styles drafted the same day, not chosen (for reference): wrapped portal, soft arch, light reveal,
stepped frame, full-height slot with a sign band.

## FOR THE PC CHAT - from the phone chat (2026-11-30 09:50): the A320 cabin is finished - make it part of the game
ORDER (owner, 10:12): the A320 cabin FIRST, then the cargo terminal windows (the next section).
The owner: "do a handover of this to the other chat, so the cabin can become a part of the game now". FINISH WHAT YOU ARE
ON FIRST (the protective covers are also for today), then take this in. Built in Blender on the phone chat; the newest
files are already copied into your folder (C:/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal/...), not committed (LFS):
- **Art/A320/A320.glb** (14.4 MB) - the FlightGear A320 with all 78 cabin windows cut through the skin exactly on the
  painted windows (Data/a320-window-cuts.json, traced from the texture). New parts: WindowSeals (solid dark rubber ring
  on every cut, double-sided), WindowPanesOuter (outer pane, both faces), CabinShellFG (FlightGear's plain cabin lining
  and inner skin, moved out of Static-Elements/Fuselage - HIDE it whenever the new cabin shows; nothing was deleted).
  Every other part (all doors, cargo doors, gear doors, flaps...) is unchanged, same names and pivots, still openable.
  Made by Tools/cut_a320_windows.py from the BACKUP of the untouched model: Art/A320/Backup/A320-before-cabin-2026-11-30.glb
  (+ A320-fg-before-cabin-2026-11-30.blend).
- **Art/A320/Cabin/a320cabin.glb** (26.4 MB) - the whole cabin in the A320's own frame: it drops in at the aircraft's
  origin, no offset. Sidewall bays per window (lining, shroud, reveal to the seal, inner + scratch panes, shades at
  random heights), door surrounds and sills, exit liners, bins with seat-number placards (as on a real Airbus), PSUs,
  one continuous ceiling and soffits, mood/cove light strips, carpet and vinyl, seat tracks, path lights, 174 seats
  (29 rows at 29 in, rows 12-13 the overwing exit rows), galleys G1 (front left) and G5 (aft), lavs A (front right),
  D and E (aft), cockpit wall, aft bulkhead wall, partitions, 4 jump seats, exit signs. Same modules share one mesh
  (seats, PSUs, jump seats) - import as instanced Nanite meshes. Made by Tools/make_a320_cabin.py from
  Data/a320-cabin.json, the ONE layout file: change a number there and rebuild (modular, nothing else is touched).
- **Art/A320/Cabin/a320seat.glb** - the seat triple alone, left and mirrored right (Tools/make_a320_seat.py).
- **Cockpit door - make it interactive (owner's wish):** CockpitDoor is its own part, closed by default, origin on the
  hinge line (left edge seen from the cabin, at the floor). The player looks at it and presses the use key: it swings
  about its up axis forward into the cockpit (toward the nose), up to about 100°, and closes the same way. Handles on
  both sides; the keypad stays on the wall. The overwing exits stay as they are (owner: fine).
- **IK for boarding:** every seat's points by seat number (A-C left window to aisle, D-F aisle to right window) in
  Data/a320-cabin-ik.json and as empties IK_<seat>_<point> in a320cabin.glb: AisleStand, Step, Hips, Back, Head, HandL,
  HandR, FootL, FootR, Buckle, TrayLatch (none for row 1). Passengers walk in sideways along Step (0.21 m between rows
  at cushion height); knees clear the seat ahead by a hair at 29 in, as on a real A320.
- **Windows and cabins on other aircraft - the method and all the fixes:** docs/Aircraft-Windows-Cabin-Method.md (also
  the standing rule at the end of CLAUDE.md). Every aircraft keeps its own window sizes, spacing, heights and cabin
  layout; only the method and the fixes carry over. The fixes of today, in short: (1) cutter leftovers removed only when
  EVERY corner is on a window outline (testing the middle took a strip of skin above all windows); (2) the model's inner
  skin told from the outer skin by the real outer skin at each spot (a fixed distance took outer skin where the fuselage
  narrows aft); (3) the cabin is built from the finished cut aircraft and reports, never guesses, a window surround that
  finds no skin (that guess left a slot at the top of every window inside); (4) the surround ends 30 mm in on the
  outline, overlapping the seal's 35 mm wall; (5) seal solid and panes two-faced, as the game draws one side only;
  (6) no cabin part pokes out where the roof comes lower towards nose and tail (pulled 15 mm inside the skin; end walls
  cut from the fuselage section); (7) the gap check counts views straight out to the sky; (8) check renders with --cull.
Checked (2026-11-30 09:40): skin outside the windows complete (only the door openings, as on the untouched model), all
78 windows open, "reveal points without skin: 0", gap check: no stray parts, the rest thin slits round FlightGear's own
doors. Render the owner saw: Blueprints/Aircraft/A320-Cabin/Renders/Fix2-window-seat.png. Blueprints:
Blueprints/Aircraft/A320-Cabin/A320-Cabin-1..5.
**To do on the PC:** commit the binaries (LFS); re-import A320.glb (import_model.py; new parts WindowSeals,
WindowPanesOuter, CabinShellFG) keeping single-sided/double-sided as in the glTF (seals and panes double-sided); import
a320cabin.glb as instanced Nanite meshes attached to the aircraft actor; hide CabinShellFG while the cabin shows (e.g.
from the cabin's distance/LOD zone, so the plain shell still stands in when the cabin is unloaded); window glass as a
translucent two-sided material; the mood/cove strips and path lights as emissive (Lumen); collision for walking in the
aisle, between rows and in the galleys; read the IK empties into sockets/data for boarding (AircraftDoors/PaxFlow) so
passengers walk to their seat number and sit; the cockpit door interaction above; chapters and a CODE-MAP.md line for
every new Unreal file. Then the owner looks at it himself in the editor (no renders needed).

## FOR THE PC CHAT - from the phone chat (2026-11-30 10:05): cargo terminal windows cut through - AFTER the A320 cabin
The owner saw window frames on the cargo terminal but no openings: the glazing was a glass panel stuck 5 cm proud of a
solid wall. Now (Art/CargoTerminal/make_cargo_terminal.py) the openings are cut right through the outer walls at the
same places and sizes (office block: 3 floors on airside, landside and west faces; the high-bay ribbon on both long
faces), and the glass sits in them with an aluminium frame, mullions every 1.5 m and an outer sill. Windows stop 0.5 m
short of a door (the airside escape door at x 15) and of the CARGO TERMINAL lettering (on solid wall now); the downpipe
in front of a landside office window moved 3 m to the corner. Nothing else changed: same 311 parts and names, same
materials and textures, same dimensions, inside untouched. The new CargoTerminal.glb and .blend are already in your
folder (LFS, not committed yet): commit them and re-import the cargo terminal; the office interior is now seen through
the windows. Pictures the owner saw (before/after): docs/Blueprints/Cargo/Cargo-Windows-*.png (in your folder).
(Built in Blender 5 here: the sign letters now load DejaVu Sans, the font Blender 3.x used, so they look
the same; the old file's vertex colours were all plain white, so leaving them out changes nothing.)

## FOR THE PC CHAT - from the phone chat (2026-11-26 22:15): protective covers on parked aircraft
The owner wants engine inlet/exhaust covers, pitot covers and the other "REMOVE BEFORE FLIGHT" covers put on aircraft
that stand for a long time, taken off at the walkaround before departure. Full rules and sources in TODO.md section 6:
"Protective covers on parked aircraft", including how they fit flush and how the fabric moves. The owner wants it
built on MONDAY 30 NOVEMBER 2026 - all of it as written there.

## FOR THE PC CHAT - from the phone chat (2026-11-26): your office moves onto the Grand Hall window
The owner wants a clean view over the Grand Hall from his office, a render of how it should look (done:
Blueprints/Terminal/Office/YourOffice-*.png, Tools/render_owner_office.py, all its furniture modelled there), and the
visitor's chair with called-in staff who knock, come in and sit facing him as top-quality MetaHumans. Everything is in
TODO.md: "Your office moves onto the Grand Hall window" - after the buses / remote stands work of 2026-11-23 if that is
under way. Keep the dog's bed and the rest of the pet's things with the office when it moves.

## The passenger and crew chain in a real career (PC chat, 2026-11-23)
`docs/Passenger-Crew-Chain.md` is the table of every step. The player buys / leases A320s and makes the timetable in the Overview
(Fleet, Market, Routes, Schedule: `sim-schedule.ts` -> `UADPBridge::Sim`); `Sim/ADPSchedule` makes the planned legs, sells them and
gives the stand; PaxFlow spawns who booked; `Turnaround` runs on the planned leg (its one timeline); a flight leaves only when
`ASimTraffic::Ready` says the 3D work is done (`ADPSchedule::Ready3D`). Staff on shift: checkin, security, ground - none: the step
waits and a notice says why. Nobody strolls in the terminal without a flight (-Strollers for tests). Test:
`Tools/new_game_test.sh --career [--from N]` (ChainTest.cpp, save points per stage in Saved/NewGameTest/chain).

## FOR THE PC CHAT - from the phone chat (2026-11-23 13:00-14:00): the buses and the remote stands, handed over to build
The owner (14:00): "hand all these details over to the other chat and let it build what needs building, change what needs
changing; if the other chat has started on the same thing, let it finish first and then hand over; keep all projects in
sync." Checked at 14:00: you were on the terminal front, the walking map and the gate arcs - nothing on buses or remote
stands, so this is new work, nothing clashes. FINISH WHAT YOU ARE ON FIRST, then take this in. Every detail is in TODO.md
(section 3, the items dated 2026-11-23); in order:
1. **Bring in the binaries** (copied to your folder from the phone session, not yet committed - LFS):
   `Art/ApronBus/ApronBus.blend`, `apronbus.glb` (rebuilt 14:05 with the active site's name, "Chablais Airport", on the
   name panels; in the game the name is written at run time from the site, never baked), `Art/ApronBus/Renders/*.png`,
   `Art/ApronBus/ApronBus_Name.png`, `Art/TaxiBus/*` (front redone: the owner's bonnet curve, modern lamps), the 21 sounds +
   `ApronBus-SoundDemo.wav` in `Art/Sounds/ApronBus/`, `Blueprints/Vehicles/{ApronBus,TaxiBus}/*.png`,
   `Blueprints/Airfield/RemoteStands-*.png`. (Also older: CargoTerminal and BeltLoaderAlt binaries.)
2. **The apron bus is APPROVED** - import it (as the coach / tugs: one manager, ABabylonModel placement), its livery slots
   (`AB_Livery_Body` yellow, `AB_Livery_Main` navy, `Livery_Name_L/R` the airport's name), its sounds as MetaSounds matching
   the demo (`Tools/make_apron_bus_sound_demo.py` holds the exact gains and speed curves; SOURCES.md there), its 112 IK
   points / pivots (`apronbus-parts.json`). Drivable by the owner's avatar AND by NPC drivers through TruckDriverRig, like
   the fire trucks. The new staff job "Apron bus driver" (ground crew).
3. **The remote stands - APPROVED by the owner ("draw these")**: 8 remote stands R0-R7 (14:05 the owner said yes to R0:
   R0 x -191.5, code C, tail 272, nose 318, west of P1 - the bus depot moves west of taxilane T's end to x -298..-258,
   y 244..304, the apron paved about 45 m further west there; picture Blueprints/Airfield/RemoteStands-Full.png), behind the gates across taxilane T, Billund-style:
   plans `Tools/plan_remote_stands.py`, `Tools/plan_remote_stands_fit.py` (all numbers), look `Tools/render_remote_stands.py`.
   R1 x -68.5, R2 -28 (code C, tail y 272, nose 318); R3 35.75 (flexible: 2 x A321 or 1 x A350 / B777, tail 258);
   R4 231.75 (flexible), R5 292.5 (C); R6 445.5, R7 518 (code E, tail 258); all nose north, taxi in from T, pushed back onto
   T. Concrete pads x -96.5..84 / 183.5..320.5 / 403..560.5, y 244..342.5 with GRASS between every pad and every taxiway
   edge (T, P1-P3, A) - only the paved throats from T; and the owner's last ask (13:58): **no plain squares - real
   pavement edges: curved fillets where pads / throats / links meet the taxiways, rounded corners, paved shoulders along
   the edges, blue taxiway edge lights**. Markings: lead-in lines from T's centre line, stop bars with the type, red
   restraint lines, stand number boxes, GSE boxes. The bus road y 335..342 behind the noses with zebra crossings + STOP at
   P1-P3, the bus depot (6 charging bays, 3 buses) at x -298..-258 (moved for R0), reached by the marked crossing of T at x -245, the bus gate
   (new ground-floor bus lounge door) at the terminal's west end with 2 bus bays (apron ~25 m wider there). All
   clearances ICAO Annex 14 / EASA CS ADR-DSN (43.5 m to links for code E, 51 m by P3 for the A380, 40 m to T). Into
   Data/airfield.json (and the shared layout, so Android's 2D map shows them) + the 3D apron + the sim (ADPGround::AssignStand:
   remote = these stands).
4. **The bus rules and the schedule** (TODO "The apron buses run on the real flight schedule" and "The buses' rules"):
   a world-simulation module (FADPApronBusModule) so it saves, syncs, catches up and passes the two-setup check; only
   remote-stand flights get buses; buses wait for every registered passenger (gate close 30 min before STD ends it), with
   nobody registered a fixed 2 min; 3 apron buses (airport-owned: price, charging, service, drivers' wages in the economy)
   and 5 taxi buses (private, no money to the airport) at the start; more buses can be bought (the buy list shows only
   vehicles with a 3D model).
5. **The airport livery on every airport vehicle** and **drive every airport vehicle yourself with IK** (TODO).
6. **The taxi bus** (not the airport's): IK, photoreal textures, its rank at the landside kerb (TODO).
Keep CODE-MAP.md, TODO.md and this file in step as you build; the phone chat pulls before every change.

## From the phone chat (2026-11-23 11:26-12:30): the apron bus and the taxi bus, with interiors (new, nothing replaced)
- The owner asked for an airport "taxi bus" wireframe in high detail; he meant both: the APRON BUS (airside, between the terminal
  and remote stands) and the TAXI BUS (a minibus taxi waiting at the landside kerb with the buses), "in equal stunning detail as
  the apron vehicles", "with interior". The taxi bus front was redone from his reference picture as a style guide (a modern rounded
  one-box front: short sloping bonnet into a raked windscreen, swept headlamps, rounded bumper), not a copy of that van.
- Scripts: `Tools/make_apron_bus.py`, `Tools/make_taxi_bus.py`, `Tools/make_bus_sheets.py`; research in
  `Blueprints/Vehicles/ApronBus/RESEARCH.md` and `Blueprints/Vehicles/TaxiBus/RESEARCH.md`. All checks 0 (floating, lamp clashes,
  overhang, loose, flicker). The .blend / .glb, the 13 wire views and 4 sheets of each come over through LFS (copy from the phone
  session when the PC is connected, then commit). Not in the game yet: place the apron bus at the remote stands' bus road and the
  taxi bus in the landside taxi rank, with the IK points for MetaHuman passengers and drivers.

## From the phone chat (2026-11-21 ~17:30): a second belt loader design to compare - nothing replaced
- The owner asked the phone chat (15:42) for a belt loader blueprint; the PC chat's belt loader (c77ff083, in the game) came in
  meanwhile. The phone chat's own build is kept APART so nothing of yours is touched: `Tools/make_belt_loader_alt.py`,
  `Art/BeltLoaderAlt/` (rig, parts, flicker check; .blend / .glb to come over through LFS), `Blueprints/Vehicles/BeltLoaderAlt/`
  (RESEARCH.md, make_sheet.py, 4 large-text sheets + 12 wireframe views, also to come over through LFS).
- What it adds over yours: front sill 0.84-4.19 m (yours 0.98-3.42) with the REAR end set separately (two lift arms, each its own
  cylinder; rear arm pinned to the boom, front arm rolling under it), `beltloader-rig.json` with the sums and presets
  (A320 forward / aft / bulk, lowest, highest), so the front comes from each aircraft's sill data. Open operator station with a
  roof guard (yours: half-cab with door). The owner chooses which to keep, or to move the wider range / rig onto yours.

## Standing rule (owner, 2026-11-18): pictures from the phone chat

Whenever the owner sends pictures in the phone chat for you, they are copied onto the PC as soon as it is online, to
`Art\Reference\From-Phone\<date>\` in this repo's folder, and each handover entry names every picture's file and
location there (with what it shows and what he said about it). Open those files; commit them (through LFS) with your
next commit if they belong in the repo.

## From the owner (2026-11-20 20:46-22:14, via the phone): the cargo terminal, with every room real cargo terminals need, sized to the law
- Made in Blender in the phone chat: `Art/CargoTerminal/` (scripts committed; `CargoTerminal.blend` / `.glb` and the 15 blueprint
  sheets for `Blueprints/CargoTerminal/` to be copied to this PC and committed through LFS).
- The building grew from 390 to 465 m (plan x 200-665; `Data/airfield.json` cargoBuilding x1 is now 665) for the special-cargo
  rooms and a border control post. Inside: offices on 3 floors with 3 stairs; export (unloading, known-consignor intake, screening
  hall, high-risk cargo screening, racks, mail, 8 build-up stations) behind a security line; the ETV store (360 positions);
  import; special cargo (cold rooms, valuables, human remains, oversize X-ray, one fire-rated room per dangerous-goods class,
  radioactive store); the border control post (horse and cattle stalls, small animals, inspection with restraint, feed and manure
  stores, chilled / frozen / ambient animal-product stores, detained goods, inspection room, vet office, showers, own access lane).
  Aisles and corridors 6.5 m; escape doors every 30 m on both faces; WC and break room in every hall. The rules are listed
  at the top of `cargo_layout.py` and on the room schedule sheet.
- Doors are plain to see in the model: overhead and sectional doors amber, personnel and escape doors green with exit lights,
  fire shutters red (materials M_Cargo_Door, M_Cargo_PersonnelDoor, M_Cargo_ExitSign, M_Cargo_FireShutter).
- The truck court needs the airport fence moved out from plan y 1320 to y 1441 (gate and gatehouse in it). The empty ULD store and
  repair shed now sit east of the building (local x 470-512), beyond the cargo apron's east edge.
- To bring it in: import `CargoTerminal.glb` at the cargo building's place (local X = plan x - 200, local Y = plan y - 1231,
  airside towards the apron) in place of the plain box, Nanite on; the M_Cargo_* materials get real Unreal materials.

## From the owner (2026-11-20 06:32, via the phone): the game's own icon instead of Unreal's
- Done in the phone chat: `Art/Icon/make_icon.py` (Blender render) and `finish_icon.py` -> `Build/Windows/Application.ico`
  (Unreal builds it into AirportDynastyPro.exe: desktop shortcut, Start menu, taskbar, window) and `Installer/app.ico`.
  `.gitignore` now keeps `Build/Windows/Application.ico` in git (the rest of Build/ stays out).
- Copied straight onto the PC (Git LFS files the phone chat can't upload; the PC chat should commit them):
  `Art\Icon\Icon.blend`, `render.png`, `Icon-1024.png`, `Icon-256.png`, `Icon-sizes-preview.png`, and
  `AirportDynastyPro.png` at the top of the repo (the project's picture in Epic's launcher).
- 06:42: he chose the old neon cube icon instead, made less flat: a glossy die rendered in Blender (`Art/Icon/make_cube_icon.py`)
  with the same white airliner, on violet with a glow and a faint neon grid (`Airline-Manager-Pro-Babylon/tools/make-icons.py`).
  It is now the icon everywhere: Android, the Babylon PC app, the Unreal exe and the installer. Copied to the PC:
  `Art\Icon\Icon-Cube-1024.png` and `Icon-Cube-sizes-preview.png` (LFS; the PC chat commits them).
- 06:52: he wants the cube icon used from now on, wherever Unreal's would show. Also done: the start-up splash
  (`Content/Splash/Splash.bmp`, the editor's `EdSplash.bmp`: the icon, the name and Pixel Norma, the bottom strip left
  for Unreal's own text), the installer's corner picture (`Installer/wizard-small.bmp`, in setup.iss) and the project's
  launcher picture `AirportDynastyPro.png` (copied to the PC, LFS: the PC chat commits it). Engine-only windows (the crash
  reporter) can't be changed.
- It goes out with the next PC release. Windows may keep showing the old icon on an existing shortcut until its icon
  cache refreshes (or the shortcut is made again by the installer).

## From the owner (2026-11-19 17:55-18:35, via the phone): the airport taxi, remade in Blender from his blueprint
- He sent a new blueprint sheet to follow instead (modern taxi saloon: side, front, rear, top, three-quarter and
  dashboard views; 4.70 m long, 1.80 m wide, 1.45 m high): `Art\Reference\From-Phone\2026-11-19\Taxi-Ref-5-blueprint-sheet.jpg`
  - the whole sheet, for measuring and shapes only (its grille is our own pattern, not the sheet's).
- Rule from him: every vehicle (cars, buses, aircraft, helicopters) and every piece of airport equipment or interior is
  modelled in Blender, never drawn with the old Python mesh drawings.
- Done: `Art/Taxi/make_taxi.py` builds it in Blender 5.3 (run with Blender's Python module, or paste into Blender):
  `Art/Taxi/Taxi.blend` (body with live Subdivision Surface and the wheel-arch cut, every other part a separate
  object, one material each, named M_Taxi_*) and `Art/Taxi/Taxi.glb` (for Unreal; front to +X, metres, ground at 0).
  Sizes as measured off his side view: 2.85 m between the wheels (the sheet's "2700" label does not match its own
  drawing), 225/45 R17 tyres. A, B and C pillars gloss black at his request; taillights, plates (TAXI / 1024),
  bumpers with split lines, diffuser, exhausts, parking sensors, third brake light, roof sign, aerial, mirrors, door
  handles, fuel flap, and a simple cabin (dashboard, steering wheel, front seats, rear bench) for the MetaHumans.
- `Taxi.blend` and `Taxi.glb` were copied straight onto the PC (the phone chat can't upload Git LFS files): the PC
  chat should commit them (they go through LFS).
- Check sheet sent to him: `Blueprints\Vehicles\AirportTaxi\Airport-Taxi-Saloon-Blender.png` (`Art/Taxi/render_taxi.py`).
- Next when he approves: a proper cabin (doors that open, seats sized for seated MetaHumans), then into Unreal as a
  Chaos vehicle.

## From the owner (2026-11-19 17:10, via the phone): reference pictures for the airport taxi ("use this as measurement")
- He wants the airport taxi to be a sit-down saloon (not a cab), modern, a little like the new Toyota Camry but not the
  same, built to the measurements of these references (a 1990s full-size taxi saloon: 5.44 m long, 1.97 m wide,
  1.415 m high, 2.945 m wheelbase). The phone chat drew a first look to those sizes:
  `Blueprints\Vehicles\AirportTaxi\Airport-Taxi-Saloon-First-Look.png` (waiting for his OK before the wireframes).
- Photos (stock pictures, watermarked - for measuring only, never used in the game):
  - `Art\Reference\From-Phone\2026-11-19\Taxi-Ref-1-rear-three-quarter-sketch.jpg` - line drawing of the taxi from the rear corner, light and dark (blueprint) versions
  - `Art\Reference\From-Phone\2026-11-19\Taxi-Ref-2-top-wireframe.jpg` - wireframe of the taxi from the top
  - `Art\Reference\From-Phone\2026-11-19\Taxi-Ref-3-side-wireframe.jpg` - wireframe of the taxi from the left side
  - `Art\Reference\From-Phone\2026-11-19\Taxi-Ref-4-front-three-quarter-wireframe.jpg` - wireframe from the front-left corner, from above

## From the owner (2026-11-19 05:26, via the phone): "Missing AirportDynastyPro Modules" on opening the editor
- Photo: `Art\Reference\From-Phone\2026-11-19\Editor-missing-modules-rebuild.jpg` - the editor's box "The following
  modules are missing or built with a different engine version: AirportDynastyPro, ADPEditorTools. Would you like to
  rebuild them now?" (Yes / No).
- Cause: the source changed since the last build (the garage button crash fix in FireTruck.cpp and People.cpp, commit
  5343932d, pushed from the phone chat), so the editor's compiled modules were out of date. The owner was told to press
  Yes. If that rebuild failed, build the editor target (AirportDynastyProEditor Win64 Development) and fix any compile
  error in those two changes.

## From the owner for the PC chat (2026-11-18 22:43, via the phone): crash pressing the fire station's garage button (0.17.26)
- He pressed the garage door button at the fire station and the game crashed ("Fatal error!", then "The game crashed
  last time": EXCEPTION_ACCESS_VIOLATION reading address 0x00000001e3190768, in the terminal (3D), 21:27; where in the
  program: not recorded).
- **Photos** (the PC was off; copy them there when it's back - the phone chat does it as soon as the PC is connected):
  - `Art\Reference\From-Phone\2026-11-18\Crash-0.17.26-crash-report.jpg` - the game's "The game crashed last time" panel
  - `Art\Reference\From-Phone\2026-11-18\Crash-0.17.26-garage-button.jpg` - the garage door panel (OPENING DOORS /
    CLOSING DOOR) with its round button outlined, and the "Fatal error!" box over it
- **Likely cause, already fixed in the code (phone chat, commit after this one; not built yet):** in
  `AFireStationDoors::Tick` (FireTruck.cpp) the new real door recordings (0.17.26) were loaded into plain `static
  USoundBase*` pointers. Nothing held them for the garbage collector, so after a while they were freed and the next
  press spawned a sound from a freed object - an access violation. Now they're kept with AddToRoot. The same pattern
  in People.cpp (the walk blend space) got the same fix. Please check the build compiles, look in the crash folder for
  the call stack to confirm, and search for any other `static U...* = LoadObject` left. Goes in the next release.
- "Where in the program: (not recorded)" - the crash report should carry the call stack; worth fixing in the report too.

## From the owner for the PC chat (2026-11-17 22:35, via the phone): performance dropped again - find out why (FIRST)

His words, briefly: the newest update (0.17.22) plays OK with frame generation, but he gets 60-70 fps, a bit less than
before the update. He would like it better and is sure something is going on "because I added more jetways and stuff",
and the jetways have reflective, see-through windows, which was an issue earlier. You thought it was most likely his
own PC; he doesn't think so. Look deeper, like last time (the 15-second hitch was found in our own code, not the PC).

Read of the code from the phone chat (not measured yet - measure before changing anything that looks different):
1. **Shadow-casting jetway lamps, many more of them now.** JetwayRigs.cpp builds per jetway up to 9 spot lights (lamps
   0-8) and 2 point fills, all movable, all SetCastShadows(true). Lamps 2 and 3 are on whenever a jetway is docked,
   the three floods (4-6) too at night. With 0.17.22 there are about 15 jetways (gates 1-4, 9, 11, 13 x3, 14-16 x2):
   roughly 30 shadow-casting lights by day and about 75 at night with every jetway docked - the scene audit of
   2026-11-16 had 15 in the whole world. Every shadow-casting local light costs virtual shadow map pages, and anything
   moving inside its radius (people, the aircraft, the turning beacons while a jetway drives) re-renders them.
   Test: the stress walk by day and at night, BeaconForce 0 (all lamp lights off) vs normal; `stat gpu`,
   `r.Shadow.Virtual.ShowStats 1`, and count the lights with shadows in the audit.
   Possible fixes to put to him (they change the look slightly, so ask): shadows only on the lamps of the jetways
   near the camera (e.g. within 60-80 m, switched as you move), the rest unshadowed; smaller attenuation radii;
   MaxDrawDistance on the lamp lights; or shadows only on the floods. He asked for shadows so no light shines through
   the cab walls - keep that up close.
2. **The see-through, reflective jetway windows** (translucent glass on every section, cab and rotunda x 15):
   translucency overdraw and Lumen's reflections on translucent surfaces. Last time glass with Nanite on gave the
   engine warning about Nanite and translucent materials (Test-Findings 2026-11-16). Check whether the new jetway glass
   is Nanite-enabled or masked/translucent with the costly lighting mode, and its cost in `stat gpu` (Translucency,
   Lumen reflections) and `profilegpu`, standing at a gate looking along the jetways.
3. **More of everything at the 8 new stands**: aircraft, jetway parts (cable trays, junction boxes, hoses), people.
   Check the non-Nanite triangle and draw-call counts in the scene audit against 2026-11-16 (1,201 non-Nanite meshes,
   1,215 draw calls); the new jetway parts should be Nanite or instanced.
4. **Things that tick every frame**: the hose sway (only near the camera - fine), JetwayRigs::Tick for all rigs
   (cheap while parked: the lamps return early when nothing changed). Check `stat game` and the stall watch anyway.

Then: measure the fair way (shipping build, frame generation on as he plays, no video recording, his own resolution),
compare 0.17.21 vs 0.17.22 if it can be done, tell him the cause in plain words with the numbers, and fix what is code
only straight away; anything that changes the look waits for his OK. Note it all in docs/Test-Findings.md.

## From the owner for the PC chat (2026-11-17 02:46, via the phone): 16 gates instead of 8

- **Change the number of gates from 8 to 16, each with its own aircraft stand** (owner, by voice: "change the current
  number from 8 to 16, with aircraft stands"). He asked whether it still performs well with Lumen; he was told that
  Lumen's cost follows the screen resolution, not the number of gates, and the extra cost (aircraft, jetways, lights,
  passengers) should mean only a small drop from the ~87 fps measured. His answer: "If I have good performance, then
  that's fine, and see how the game runs."
- So: build the 16 gates and stands, then measure in the stress walk (no video recording, the shipping build, frame
  generation on, as in the section below) and tell him the result. If performance drops noticeably, tell him what
  costs it and the options before cutting anything.
- Where the 8 new gates go is a layout choice (a longer pier, a second pier, or the apron extension planned towards
  landside, 2026-11-12): the layout lives in the one layout file shared with Android (walking and taxi times follow
  from it). Suggest the layout to him in a short message (no render needed) and get his OK before building it.
- After the jetway work below (that stays first).

## From the owner for the PC chat (2026-11-16 10:14, sent to the phone chat): about the stress walk

The owner's words: "You recorded a video while playing, which normally affects performance while gaming, plus it was a
build version and no frame rate generation. Complete the jetway first, the one of the stress test."

1. **Don't judge performance from a run that records video at the same time,** or from a test/development build without
   frame generation: those numbers are lower than what he gets when playing. Measure without recording, in the
   shipping build he plays, with frame generation on as in his settings; record a video only in a separate run if one
   is needed. Note this in docs/Test-Findings.md next to the affected results.
2. **First finish the jetway in the stress walk** (the walk's gate 1 and its jetway: the walk must go all the way
   through the jetway as planned, and the jetway itself must be complete), before more performance work.
   If what "complete the jetway" means is unclear, ask him once.
3. **Show him a preview before anything else happens with it** (he asked for this; it is not one of the renders to
   avoid): when the jetway is built, send him preview images (or a short clip) of the jetway **at night with its
   flashing lights on** (the warning/beacon lights flashing). Wait for his OK before moving on.

## From the owner for the PC chat (2026-11-15 14:14, sent to the phone chat by mistake): the dog's animation clip

**After** you finish what you told the owner you'd do on the dog (its jaw and its texture), and **after** the dog is
in the creator's pet section:

1. **Make an animation clip of the dog and send it to the owner:** the dog walks in a little, sits down, breathes
   heavily (pants: the mouth opens and moves, the jaw working, a little breath vapour coming out of its mouth), then
   gets up and walks out again. The owner said "maybe 15 minutes in total": he most likely means about 15 seconds;
   ask him once before rendering if it isn't clear.
2. **The stage: a separate COPY, the real one stays untouched.** Do NOT change the she/he selector stage in "Who are
   you?" (the character creator): it stays exactly as it is. Make a **copy** of that stage and move the copy to its
   own place (its own level / area, e.g. a "PetShowcase" map, not reached from the game's menus), used **only** for
   this dog recording. Change only the copy:
   - not neon: **dark blue blending into turquoise** in the background;
   - **the floor fog stays**;
   - **the big light bars behind are removed**, but the dog is still **lit very well** (soft key and fill light,
     no bars in view).
   Put **the German Shepherd** in the copy with the moves above (walk in, sit, pant with the mouth moving and a little
   breath vapour, get up, walk out).
3. **Record it in full HD (1920 x 1080) at Epic graphics settings** (everything on Epic: Lumen, Nanite, shadows,
   effects; Movie Render Queue or a Sequencer recording) and send the video to the owner. This clip is something he
   asked for, so render it (it is not one of the renders to avoid).
4. **Afterwards, when the owner says OK: delete the copy** (the showcase level/area and anything made only for it),
   so it never ships in the game. Until he says OK, keep it so changes can be made.
5. Time estimate given to the owner: about 5-8 h nonstop (after the jaw and texture fixes).

## NUMBER ONE when you start building again: the wash hose's water jet like the reference (owner, 2026-11-14 22:13)
Reference picture: **Art/Reference/water-jet-reference.jpg** (a real fire hose jet, the owner's photo of a screen). If it
isn't there yet (the PC was offline when the cloud chat had it), ask the owner to attach it in this chat and save it there.
The water coming out of the wash hose must have the same look and realism as that picture:

- **One solid, glassy column of water**, not loose particles: a smooth, bright silvery-white rope of water that
  catches the light round its curved surface (bright along one side, darker along the other edge).
- **Colour: clear, whitish water, NOT red (owner).** The red in the reference is only the lighting where the photo
  was taken; copy the look, the texture and the speed, never the red tint. The water itself is clear and
  white-silver, like real water from a hose in daylight; it only picks up the real light and reflections of where
  it is in the game (daylight, the hangar's or fire station's lamps), never a built-in colour cast.
- **The texture in the water (owner):** the surface is covered in dark flecks, streaks and mottling, elongated along
  the flow, denser and coarser further from the nozzle; small ripples and lumps over the whole surface. That
  pattern races along the jet: the water moves very fast (about 25-35 m/s out of the nozzle).
- **Perfectly connected to the hose (owner):** the jet starts exactly at the nozzle's tip with the nozzle's own
  width, no gap, no thinner or fatter start, no particles first; it stays one piece, widening only very slightly
  along its length, and follows the nozzle every frame as you aim (no lag between the nozzle and the water).
- **Width matches the hose's nozzle** at the start, then the slight taper/spread of a real jet.
- Further out, where the jet loses its speed and falls, it breaks up into ropes and drops, then spray and mist
  (the existing spray and splash effects), and hits the ground or a truck with the existing splash and wet patch.
- How (suggestion): a tube mesh following the jet's arc (spline mesh, rebuilt each frame from the nozzle's position
  and direction, gravity bending it), with a water material: fresnel reflections and Lumen like the windows, a
  slight refraction, a streaked noise for the flecks and ripples (normal and colour) panning along the tube at the
  water's real speed, a subtle wobble and twist; the end of the tube fading into the break-up particles.
- The owner judges it himself in the game (no renders or screenshots). Chapters, CODE-MAP.md as usual.

## NEWEST: STOP AND READ (2026-11-13 12:15, from the owner via the phone chat) — puddles come next

The PC session lost its sign-in at 10:16 today (the game's last test run, 0.17.8 with -UIShot -UIWardrobe, closed
at 10:16:53; nothing since). When you're back:

1. **Commit first.** Everything uncommitted on the PC (0.17.7 below, if still not done, and this morning's 0.17.8
   work) is committed and pushed before anything else, signed DroneDirector, big files through LFS.
2. **If you were working on the t-shirt (the wardrobe / clothing), finish that first.** Otherwise stop what you were
   doing (note where you stopped in TODO.md).
3. **Then build the puddles, the new way below.** This REPLACES the earlier plan (a ground wetness map painted by
   rain and the hose, docs/fire-station/SPEC.md "Puddles and wet ground"), which would take far longer. The owner
   agreed this one: about 4-7 hours.

### Puddles and wet ground, the fast way (owner, 2026-11-13) — like The Matrix Awakens / City Sample
In the Matrix Awakens city nobody placed puddles: they are part of the road materials' procedural texturing, so every
road piece has them the moment it exists. Do the same:

- **A puddle material function** (MF_Puddles) added to the apron, taxiway, runway, road, car-park and paving
  materials: puddles in the low spots (world-space noise mask x the surface's height/normal), only on flat, up-facing
  ground, a darker wet rim around each, a thin glossy water layer (very low roughness, flat normal) so Lumen gives
  real reflections of the sky, lights and aircraft. Every snap-together piece placed at run time gets them by itself;
  nothing baked, nothing hand-placed.
- **One global wetness value** in a Material Parameter Collection (MPC_Weather: Wetness 0-1, plus Puddle amount),
  driven by the existing weather: rises while it rains, falls slowly after (drying from the puddles' edges in).
- **Rain ripples** in the puddles while it rains (animated ripple normals, scaled by rain intensity).
- **Dry under cover:** no puddles under the terminal roof, jetways, hangar overhangs, the fire station's canopy.
  Simplest: each building/cover piece marks the ground under it as sheltered when it's placed (custom primitive data
  on the ground pieces, or a small sheltered-area mask from the layout data); fits the modular terminal.
- **Decals** for the few puddles the owner wants exactly in one spot (by a gate, the fire station's wash area).
- **The fire hose:** it wets the ground locally with a wet/puddle decal where the water lands, fading as it dries
  (same look as rain, no separate wetness map).
- **A puddle tuning panel in the game** (Settings or the debug menu): sliders for wetness (make it rain-wet / dry at
  once), number of puddles, size, shininess, ripple strength and drying speed; changes show live; saved to
  Content/Settings/Puddles.ini (like TruckLamps.ini), and the release keeps the owner's values as the default.
- The owner tunes it himself IN THE GAME with that panel (no renders or screenshots needed); he tells you only what
  the sliders can't change.
- **A "Rainy day" switch** (owner, 2026-11-13): the rain itself isn't simulated yet, but the owner wants to SEE the
  puddles react. One click (in the weather/time menu and on the puddle panel) makes it a rainy day: wetness rises
  over about a minute, puddles fill, ripples start, surfaces darken and shine; switching it off lets everything dry
  slowly. When the real rain arrives, it drives the same wetness value instead.
- Chapters in the code and a line in CODE-MAP.md as usual.
- **Publish the puddles as their own release, straight away** (owner, 2026-11-13: he wants to see them wet and in the
  rain before anything else). He was reminded of the "no small separate releases" rule and still wants this one out
  first; remind him again when you publish it. Everything after it (below) goes back to collected releases.

### Next after the puddles: runway edges, tyre marks and cracks — the same way (owner, 2026-11-13, about 6-11 h)
All inside the ground materials (so every new piece gets them by itself), plus decals only for exact spots. Our own
textures (crack masks, rubber streaks), as the licence rules require.

- **Edges where asphalt/concrete meets grass:** improve the existing edge bands (0.17.7, "still being tuned"): break
  the line up with world-space noise, a band of dirt, gravel and worn paint where they meet, thinner grass near the
  edge. 2-4 h.
- **Tyre marks:** the runway material draws the dark rubber build-up itself in the touchdown zones and along the
  centre line (from the position along the runway), so every runway, also new ones, gets it; curved rubber streaks
  where aircraft turn as decals along the taxi lines. 1-2 h. Then optional: a fresh skid-mark decal where an aircraft
  actually touches down, fading over time. 1-2 h.
- **Cracks:** cracks and black tar repair lines in the asphalt material, slab joints and hairline cracks in the
  concrete apron, varied so they never repeat; a few big ones as decals where the owner wants them. 2-3 h.
- Sliders for these on the same tuning panel (amount of rubber, cracks, edge wear), saved with the puddle settings.


### Self check-in kiosk in the main hall (owner, 2026-11-14) — do this soon, it's small
The cloud chat modelled it from the owner's four reference photos of a real kiosk (our own design: no brand or logo
from the photos; the screen shows our own UI). Files on the PC, not committed yet (commit them, big files via LFS):
- Art/Kiosk/SM_CheckinKiosk.glb (and .fbx, .blend): one mesh, ~10,600 triangles, real metres, 0.64 x 0.68 x 1.69 m
  (base plate to the top of the handle), origin on the floor in the middle of the base plate, front facing -Y in
  Blender. Parts: base plate, faceted white body leaning out to the counter, front door with lock and bag-tag slot,
  black device bay (receipt printer, passport/document scanner, payment terminal with keys and card slot, barcode
  camera), screen tilted back 11 deg in a white housing with black glass, dark grey handle loop with the green
  status light, rear vents, lock and our own type label.
- Art/Kiosk/T_Kiosk_ScreenUI.png (1600x1200, "Self check-in / Touch to start", our plane logo, language buttons) and
  T_Kiosk_Label.png. Tools/kiosk_model.py rebuilds the model (needs the two PNGs next to it, named screen_ui.png and
  label.png).

To do:
1. Import with Nanite on into the terminal's own set (e.g. /Game/Terminal/Props/Kiosk). Replace the imported
   materials with the terminal's masters: white powder coat (lacquered surface), dark grey handle, black plastic,
   the green light emissive.
2. **The screen must reflect like the terminal's windows (owner):** the display uses the same glass treatment as the
   windows (very low roughness, clear coat, Lumen reflections) with the UI texture as emissive UNDER that glass, so
   the hall, the lights and people passing show in it; the black glass bezel round it reflects too.
3. **Place it in the main hall (F1-HALL), near the middle, facing the passengers** (e.g. in front of the check-in
   desks, F1-CHECKIN/DESK-*), and keep it clear: nothing within about 1.5 m in front and 0.6 m round the sides and
   back (move queue posts, bins, planters, seats if needed), the walkers' navigation goes round it, and nothing
   overlaps it.
4. **It will be moved later, so place it from data, not by hand:** an entry in the terminal layout's placed props
   (position, heading, floor) so moving it is changing numbers; later more kiosks can be added the same way.
5. No render or screenshot (the owner looks himself). Chapters and CODE-MAP.md as usual. THIRD-PARTY-NOTICES: the model is
   our own; the screen's text uses the Inter font (SIL Open Font License), so add Inter there if it isn't listed.

### Then: what The Matrix Awakens / City Sample uses that fits this game (owner, 2026-11-13, in this order)

**Set up first (about 30 min): Unreal's MCP server for Claude Code.** In the editor console run
`ModelContextProtocol.GenerateClientConfig ClaudeCode` (it writes .mcp.json at the project root), then work through it
(the unreal-mcp skill): create and change assets, place things and run PCG directly in the open editor instead of
scripts and repeated -game test launches. Epic used it to build the City Sample PCG city. Every job below goes faster.

Licences: engine features come with Unreal; City Sample content and plugins are "UE-only content", allowed in a paid
Unreal game (never sold as assets or used outside Unreal). Never anything with Matrix branding. Every part taken from
City Sample goes in THIRD-PARTY-NOTICES.md.

1. **FIRST: faraway crowds with AnimToTexture** (about 1 day). City Sample's plugin bakes walking animations into
   textures so thousands of distant passengers cost almost nothing (Mass's cheapest LOD). They stay real 3D meshes,
   so they fit the no-picture-impostors rule. Full terminals at peak hours without the frame rate dropping.
2. **FIRST, together with 1: reactive sound with MetaSounds** (about 1 day). The terminal's murmur follows the number
   of passengers, engines spool up and down with each aircraft, announcements echo in the hall, rain on the roof and
   glass follows the Rainy day switch / wetness value, wind by the weather.
   **Why these two come first (owner's choice):** the biggest difference to how alive the airport looks and sounds
   for the least work; they don't depend on the road layout (traffic does), need no engine upgrade (the PCG town
   does), and carry little risk.
3. Edges, tyre marks and cracks (above, 4-8 h).
3b. **The road network with MetaRoad Free, then our own scheduled vehicles and staff commutes** (owner, 2026-11-14;
   go-ahead given for the FREE version; ask him before buying Pro). Roads only, no buildings yet.
   - **First:** read MetaRoad Free's licence on Fab (allowed in a paid game? list it in THIRD-PARTY-NOTICES.md), check
     it runs on Unreal 5.7 (docs list no versions; a 2025 article says 5.5 and 5.6). If either fails, stop and tell
     the owner. Baked roads are plain StaticMesh assets; the plugin is needed at run time only for the road graph.
   - **Build every road from the owner's map plans by a script, never by hand** (so the roads can be regenerated if the
     later switch to Pro doesn't carry them over; Free and Pro are separate plugins, never installed together; test a
     switch on a copy of the project first). Plans: Art/Maps/Airport-Road-Town-Overview-v11.png, Town-Plan-v7.png,
     Airport-Only-v11.png, and their sources (the cloud chat's town/overview scripts; the airfield from the layout).
     - The terminal forecourt: pavement, bus parking (5 buses in line), bus lane and taxi lane (one way), taxi
       parking, spare lane (one way, use to be decided), island, the two-way through road, crossings, the large car
       park (planned) across the through road. 8-12 h.
     - The 7.8 km road to town: two lanes, 90 km/h, no pavements, on the real ground (follow the graded ground, not an
       Unreal landscape: our ground is Cesium), the roundabout by the terminal (turn back to town; straight on CLOSED,
       kept for expansion), the roundabout near town, shark teeth on every lane INTO a roundabout, signs 1-4, km
       markers 1-7. 10-16 h.
     - The town's streets: main street, every loop and cul-de-sac (Norðurbogi, Miðbogi, Torgvegur, Skólavegur,
       Suðurbogi...), pavements 2.5 m both sides, zebra crossings, traffic lights (MetaRoad's Traffic Controller),
       street lights 30-35 m apart, the one-way school road with its turning area, Sign A-D and the side-street airport
       signs; building plots left as marked empty spaces for later. 10-16 h.
   - **Then our own module for scheduled vehicles** (C++, its own chapters, a line in CODE-MAP.md): taxis, buses and
     private cars drive the road graph's lanes (keeping their distance, red lights, giving way at the shark teeth),
     pull into the bus and taxi bays and car parks and leave again. The shared world decides WHEN (a bus at 14:05 with
     these passengers, a taxi collecting a passenger in time for their flight); the vehicle adjusts its speed to arrive
     exactly then, like walking. Passengers get in and out at the bays and walk on. 16-24 h.
   - **Staff and crew commutes in the same module:** when a shift starts, staff and crew arrive by car or the staff
     bus, park in the staff car park, walk to the staff entrance and clock in; at the end of the shift the reverse.
     Times from the shared world's shifts and rosters. 6-10 h.
4. **City Sample's cars** (about half a day): free detailed cars with made-up brands, for the town traffic, car
   rental and the dealership's stock until our own models are made. Licence check and notice first.
5. **Traffic with Mass** (1-2 days): City Sample's MassTraffic plugin (merging, lane changes, signals, parked cars)
   for the road to town, taxis and buses at the terminal, the car park, service vehicles on the apron. ZoneGraph
   can't change at run time, so generate the lanes from the airport layout file (the one file in real metres) and
   rebuild them whenever an extension is built. After the road layout has settled.
6. **The home town with PCG** (1-3 days, plus about a day to upgrade the project to Unreal 5.8): Epic's City Sample
   PCG graphs generate a city entirely inside Unreal; use them as the start for the town's roads, houses and trees.

## START HERE — where the work stopped (written 2026-11-13 00:10, for a NEW PC session)

The previous PC session can't be found any more. Its last work, in order:

- **0.17.7 was built AND published** (GitHub release pc-unreal-v0.17.7, 2026-11-12 22:16), but its source was
  **never committed**. It's sitting uncommitted in the PC's working copy. FIRST JOB: `git pull` (this HANDOVER
  change and the hairdresser note come down cleanly), then commit and push everything from 0.17.7 (signed
  DroneDirector <simon@dronedirector.fo>, big files through LFS; push with GitHub Desktop if the CLI's LFS push
  fails). Uncommitted files found on the PC (changed after the last commit, 2026-11-12 15:31):
  - Source: new **CharacterCreate.cpp/.h** (the new-career scene) and **Wardrobe.cpp/.h** (the office wardrobe);
    changed ADPHUD.cpp/.h (the biggest change), ADPBridge.cpp/.h, ADPWalker.cpp/.h (your MetaHuman as the walking
    body), Airfield.cpp/.h (graded ground under the pavement, edge bands), FireTruck.cpp (getting in and out),
    BabylonModel.cpp/.h, Offices.cpp, AirTraffic.cpp, WindSocks.cpp, AirportDynastyPro.Build.cs
  - Config/DefaultGame.ini, pc-version.json (0.17.7), release-notes-pc/0.17.7.md
  - Tools: make_no_smoking_sign.py, set_no_smoking_sign.py, set_edge_bands.py, make_edge_textures.py,
    make_wardrobe_pdf.py, make_fabrics.py, render_fabrics.py, export_body_meshes.py, set_wardrobe.py,
    retarget_player_anims.py, make_metahumans.py, make_metahumans_all.sh, make_holo_terminal_map.py,
    make_neon_material.py, make_todo_pdf.py
  - docs: Wardrobe-Plan.md and .pdf, AirportDynastyPro-ToDo.pdf (also a copy at the top of the repo),
    terminal-holomap.png, creator-transition-she/he.gif, new-game-who-are-you(.gif, -small.gif)
  - Babylon edition: capacitor.config.json, game/app.config.json, game/capacitor.config.json (changed 21:38;
    check what changed before committing)
  - plus any new Content/ assets from that evening (wardrobe, neon room, fabrics, edge textures, player body):
    check `git status`
  - Leave out: cesium-request-cache.sqlite, the "Selling Airport Dynasty Pro on PC" PDF at the top (the owner's
    own reference, not game files) unless the owner says otherwise.
- **What 0.17.7 contains** (from release-notes-pc/0.17.7.md): the new-career scene (neon room, she/he choice, steps:
  looks, pet, partner, difficulty, start), the airline form trimmed, neon loading screen, no demo content, starting
  money by difficulty, crew always bought, one aircraft until crewed, autosave every 10 min, the office wardrobe,
  your MetaHuman as your walking body, the fire trucks' full getting-in pass, grass distance slider, no-smoking
  stickers, the graded airfield ground with soft concrete/asphalt edges (still being tuned), people builder fixes.
- **Still in progress / next** (TODO.md section 0): finish the MetaHuman people COMPLETELY (builder, uniforms per
  docs/Wardrobe-Plan.md, crowds, every role's actions), then the use outline (hold E). The airfield's edge bands
  were "still being tuned". The new-career panels "Your looks / pet / partner" are placeholders.
- **The owner works from his phone too.** Start this session with Remote Control on (`claude --remote-control
  "Airport Dynasty Pro"`, or `/remote-control` inside a running session) so he can reach it in the Claude app's
  Code tab. Keep this file up to date at the end of every piece of work, so the next session can always pick up.
- Notes from the phone/cloud chat since then: the hairdresser idea (below); the town and road maps, the dealership
  model (in progress in the cloud chat, Blender files to come); none of that touches game code yet.

## The VELDRA car dealership (2026-11-13, from the phone/cloud chat) — FOR THE PC CHAT TO BRING IN

The owner approved the model ("build it all the way"). Files are already in the PC's working copy, NOT committed
yet (commit them through LFS): **Art/Dealership/** — VELDRA-dealership.blend (textures packed), VELDRA-dealership.glb
(the building only), renders/ (exterior, interior), textures/ (seamless 2048 px: asphalt, concrete, gravel, lawn,
beige, made from the owner's reference photos by make_textures.py), dealer.py + lib.py (the Blender script that
builds it all; run with Blender's Python, `python dealer.py -- export`).

- **The building:** a two-storey glass showroom (42 x 26 m, glass 9 m high, mullions every 1.5 m, transom at 4.6 m)
  under a floating fascia (9.6-13.2 m) clad in bronze-brown panels with a lattice of wavy grooves, overhanging 1.2 m
  and 5 m out over the west corner; a dark glossy band with downlights under it; a dark metal entrance portal with
  double glass doors; a sand-coloured service wing (24 x 26 m, 7 m high) with a navy wavy band, three sectional
  doors and a staff room. Fictional brand **VELDRA** (chrome letters and an oval V badge); the dealer is
  "Sandur Bílar"; a pylon sign by the road. Never a real car brand.
- **Inside:** polished floor; 5 cars on the floor plus the hero car on a **turntable that turns all the time** (one
  full turn every 30 s, looping; in Unreal a rotating component on the turntable with the car on it, 12°/s); price
  stands; a curved reception desk; the brand wall over the room block; along the back: the customer lounge (public
  room: sofas, coffee bar, TV, plants), toilets (two, with signs), two glass sales offices, a STAFF ONLY door with a
  keypad, the service reception, and the workshop (staff only) with three lifts, a car on a lift and tool chests.
- **Where it goes:** the car dealer's lot in the home town (marker 3 on the town plan, south of Main Street by the
  roundabout). Also on TODO.md.

## The player's villa (2026-11-13, from the phone/cloud chat) — FOR THE PC CHAT TO BRING IN LATER

Files in the PC's working copy, not committed yet (commit through LFS): **Art/Villa/** — Villa.blend (textures
packed), Villa.glb (the house only), renders/ (garden view, drive view), villa.py (the Blender script; it uses
Art/Dealership/lib.py and its textures). A one-storey modern villa for the player's lot at the end of its own
cul-de-sac (town plan marker 8, glacier view north): an L-shape of a living wing (26 x 11 m, full-height glass to
the north and west, a fireplace in a basalt wall, sofas, dining table with pendants, kitchen island), a bedroom wing
(11 x 17 m) to the south-east and a double garage (9 x 9 m, two dark doors, an electric car charger on the wall) to
the south-west; the entrance (tall dark pivot door in a larch-lined recess) in the courtyard between them under a
canopy; charred dark timber boards, a basalt plinth, thin flat roofs with 1.6 m overhangs and warm larch soffits;
a deck terrace to the north with a hot tub, outdoor sofa and fire pit; a long lit drive from the south; birches,
lava rocks, lawn. Interiors of the bedroom wing and garage are still empty shells.

## The game's website (2026-11-13, from the phone/cloud chat)

A WordPress plugin for Elementor + WooCommerce with its own look (night apron, wayfinding-sign yellow, runway lights,
a split-flap departures board, the holographic map, boarding passes, Nanite/Lumen demos): **Website/airport-dynasty-site/**
(code; its pictures and fonts are in the full zip, Website/airport-dynasty-site.zip, already on the PC, not committed).
Every section is an Elementor widget; texts and pictures are edited in Elementor. Buy button: the WooCommerce product
ID in Settings → Airport Dynasty Pro website (price, straight to checkout); until then "Coming soon" + the launch-day
email list. Rules for the site: never mention AI; say "Coming to PC" (not "PC only"); lists of buildings and features
end with "…and much more"; buildings carry an honest status (In the game / Being built / Coming).
**When the owner asks**: take website screenshots in the game (terminal, hangars, fire station, apron; sunset, day,
bad weather, night; several angles, e.g. with PhotoTour) and send them, so the pictures can be swapped in Elementor.

## Owner's ideas, noted but NOT on the to-do list (2026-11-12, from the airport-layout and town chat) — FOR THE PC CHAT TO KNOW

The owner asked for these to be kept here, visible to every chat, and not added to TODO.md.

- **Hairdresser in the player's home town.** A hairdresser's shop in the town where the player lives. Inside, the player picks a new hairstyle from the MetaHuman hair presets (and can also pick a beard, a different beard or no beard). The haircut happens, and the player walks out with the new hair. It fits the MetaHuman plan: the player's own MetaHuman gets its hair/beard groom swapped, the same way the wardrobe swaps outfits (docs/Wardrobe-Plan.md).

## Fire station and new to-dos (2026-11-11 09:20, from the hangar / fire station chat) — FOR THE PC CHAT
- **Fire station (ARFF), its training tower and two drivable ARFF trucks:** the full brief is `docs/fire-station/SPEC.md`
  (also in the project docs as claude/fire-station-spec.md). Status: design sketch only, shown to the owner; he asked
  for a richer training tower (done in the sketch: drill shaft with floor bands, staggered red-shuttered windows, two
  balconies, a taller charcoal stair shaft with a red crown and the emblem ring, overhanging roof, rappelling arm,
  beacon mast). `docs/fire-station/sketch/` holds the sketch's source (Babylon offscreen renders, a drawing aid only).
  **Do NOT build or publish it until the owner says so.** When he does, start it only after everything else on your
  list is built and published; build it in Unreal C++ the way the hangars are (runtime ISM kit, photo textures made into
  materials by a headless Python script, Lumen lighting at the terminal's strength). Where it stands on the airfield
  is not decided yet: ask the owner.
- **The fire station's textures** are committed and pushed (Git LFS) at `Art/FireStation/` (16 PNGs, colour `_D` and
  normal `_N` for Board, Silver, Charcoal, RedDoor, Apron, Tower, HallFloor, Asphalt). Our own, made from the owner's
  reference photos (`docs/fire-station/sketch/maketex.py`). Only make materials from them when the build starts.
- **Copies of the airport in Europe and America:** new in TODO.md ("3. The airport and buildings"): the airport as it is
  at release, with every change before then, placed twice more on the globe. NOT to build yet; the owner gives the
  coordinates (latitude, longitude, heading) later.
- **The hangars:** the section below was the hangar chat's hand-over; 0.15.0 and 0.15.1 appear to have taken it on.
  Tick off what is done there and leave the rest.

## Hangars and the hangar apron (2026-11-11, from the hangar chat) — FOR THE PC CHAT TO FINISH AND PUBLISH
- New: `Source/.../Hangar.{h,cpp}` (four sizes S/M/L/XL + the crew annex, from `Blueprints/Hangars`), the hangar apron
  west of the cargo apron with taxilane K carried west and link Q0 to B (`Data/airfield.json` aprons/taxiways/"hangars";
  the Android plan.ts has the same), three MEDIUM hangars placed (H1 open, H2 shut, H3 open), each one's lead-in line from
  K to its threshold (Airfield.cpp) carried on inside the hall on its centre line (Hangar.cpp), two light masts at each
  hangar's front corners (LightMasts Spots()), one quick-start per hangar in the full-screen holomap (ADPHUD
  GoHangar, built from the hangar list), and `-UIHangars` (screenshots: outside two hangars, inside, the crew lounge,
  dusk outside and inside, then quits).
- The main hangar doors work as real ones: OPEN (green), CLOSE (black) and the red STOP mushroom on a panel inside by
  the west pocket and on the west pocket's front outside (E / click / gamepad X on a button: AHangar::Press from
  ADPHUD::Interact); fully open or shut takes 10 minutes, STOP holds it where it is, the amber beacons flash while it
  moves. Every personnel door (hangar walls, the annex's entrance, rooms and store) swings open away from you as you come
  and shuts behind you; the wall doors sit in a bay's middle, clear of the columns, with real openings in the walls.
- The code is pushed and compiles without the new materials (plain colours stand in). To finish, on the PC:
  1. The textures (Git LFS, could not be pushed from the cloud) are already in your working copy: `Art/Hangar/*.png`
     and `Blueprints/` (confirmed renders and the owner's photos). Commit them.
  2. Close the editor; clear the read-only flag on `Content/`; run
     `UnrealEditor-Cmd.exe AirportDynastyPro.uproject -ExecutePythonScript="Tools/set_hangar.py" -unattended -nullrhi`
     (makes `Content/Materials/Hangar/M_Hangar*` from the textures); commit the new assets.
  3. Build the editor and the game; run the game with `-UIHangars` and send the six `Hangar_*` screenshots to the owner.
  4. Publish the PC release together with your batch: add the hangar notes below to that version's
     `release-notes-pc/<version>.md`. Android 0.4.8 (the apron and hangar footprints on the maps) is pushed already.
- Release notes for the PC version:
  ## Hangars
  - A new hangar apron west of the cargo apron, with taxilane K carried on along it and a new link, Q0, to taxiway B.
  - Three medium hangars (each sized for an Airbus A320) side by side, with room between them. Each has a yellow lead-in line from K to its door that carries on into the hall to the stop bar.
  - Each hangar: dark grey steel frames, white ribbed walls and lining, a glass rooflight down the middle, twin-strip LED lamps as bright as the terminal's hall, a polished concrete floor, and a sliding main door whose leaves, rails, guides, motors and cables are all there. One hangar's door is shut, two are open.
  - A two-storey crew building against each hangar: lobby with steel stairs, corridor from the hall, toilets, crew lounge, store with roll-up doors, and upstairs a kitchen, an office and a mezzanine.
  - Two apron light masts in front of each hangar, at its corners.
  - Each hangar has its own place in the full-screen map: outside, facing its doors.
  - The main doors open and close as real hangar doors do: OPEN, CLOSE and STOP buttons inside and outside (press with E, a click or X on the gamepad). Fully open or shut takes 10 minutes; the beacons flash while they move.
  - The personnel doors (two on each side wall, into the crew building and through its rooms) swing open as you walk up to them.
  - Textures made from photos of a real hangar.
  - Small, large and extra large hangars (A318/Learjet, A321, A380) are built too, ready for airport expansions and swapping a hangar.

## Android version (Babylon edition, `Airline-Manager-Pro-Babylon/`)
- Last release: 0.4.7 (the control tower at site A in airport mode, quick places in the full-screen map). Note: 0.4.7 bumped only `app.config.json`; `game/app.config.json` still says 0.4.6/114, so bump both to the next version together. Before it, 0.4.6 (walk anywhere in the world, vegetation and ground detail, rain/snow curtains, VIP charter flights,
  ATC radio, own SIDs/STARs for BIAP, the clickable sky map, terrain-aware AI aircraft). 0.4.6 was published without a
  final error check.
- Release flow: bump `app.config.json` and `game/app.config.json` (version and versionCode), add `release-notes/X.md`,
  `npm run typecheck` and `cd game && npx tsc -p tsconfig.json --noEmit`, commit as DroneDirector, fetch and rebase,
  push. `.github/workflows/build.yml` builds the Android APK and the old PC build.
- The 3D viewer's sky dome is `V.sky`; the corner map is `V.skyMap` (reusing `V.sky` made the 3D view black).

## PC version (Unreal Engine 5.7, repo root)
- First commit of the project: `AirportDynastyPro.uproject`, `Config/`, `Source/AirportDynastyPro/`.
- 2026-11-09: switched from 5.8 to 5.7 (the version installed on the owner's PC). Compiles with no changes to the code;
  the editor opens, and running the game logs "Terminal built: 54 rooms, 71 doors" with no errors.
- On Play, `ADPGameMode` adds sun, sky, fog and exposure, builds the terminal from `Data/terminal-plan.json`
  (`TerminalBuilder`), adds the doors, fittings, lifts, jetways, screens and 400 passengers (`TerminalCrowd`, Mass Entities) and spawns the first-person player (`ADPWalker`) with the interface (`UI/ADPHUD`).
  Start map is the empty `/Game/Maps/Airport` (`Content/Maps/Airport.umap`, Git LFS) for both the editor and the game;
  everything in it is spawned at runtime. Legacy input mappings are in `Config/DefaultInput.ini`.
- The editor rewrites `DefaultEngine.ini` and `DefaultInput.ini` with its own defaults when it opens (and drops the
  comments). Revert those rewrites before committing; only commit config changes made on purpose.
- The caches live on drive F: (C: is nearly full): `DefaultEngine.ini` points Zen and the local DDC to
  F:/UnrealCache (keep those lines when reverting the editor's config rewrites); the project's `Intermediate` folder
  is a link to F:/UnrealCache/ADP-Intermediate; the raw terrain data is in F:/ADP-Terrain.
- `.gitattributes` marks .uasset/.umap as LFS "lockable", so committed assets are READ-ONLY on disk and Unreal's
  saves fail silently. Clear the read-only flag on Content first (PowerShell: `$_.IsReadOnly = $false`) before any
  script that changes existing assets.
- Pushing: command-line git on the owner's PC has no GitHub login; push through GitHub Desktop (it's signed in).
- Plan metres to Unreal: `FTerminalPlan::ToWorld(x, height, z)` = (x*100, -z*100, height*100) cm.

- Materials are made by Python scripts run headless: `UnrealEditor-Cmd.exe <uproject> -ExecutePythonScript=<file.py>
  -unattended -nullrhi` (close any open editor of UE 5.7 first: its Live Coding blocks every compile). Kit materials:
  `Content/Materials/Kit/` (`M_Surface` + `MI_<Babylon kit name>`); glass: `Content/Materials/M_Glass`.
- The Babylon terminal to port is `Airline-Manager-Pro-Babylon/src/sections/terminal/` (doors.ts, furnish.ts,
  fixtures.ts, lifts.ts, jetway.ts, fids.ts, ceilings.ts); materials in kit.ts, room materials in shell.ts.

- Releasing the PC edition: set `pc-version.json`, write `release-notes-pc/<version>.md`, commit and push; the
  workflow `unreal-pc.yml` builds on the owner's PC and publishes the release `pc-unreal-v<version>`. The build copies
  `Data/` into `Content/Data/` (staged with the game; ignored by git); `TerminalPlan` reads it from there first.

## The Babylon model as the terminal (in progress, 2026-11-09)
- Exported: `F:/ADP-Export/terminal.glb` (117.8 MB, 17,825 nodes, 2,739 meshes, 708 materials, 355 textures) by
  `Tools/BabylonExport` (`node Tools/BabylonExport/export.mjs`, then open http://localhost:8642/).
- Imported as assets: `Content/Babylon/Terminal/terminal/{StaticMeshes,Materials,Textures}` (terminal_mesh_<glTF mesh
  index>), Nanite on, plus `SceneImport_terminal`.
- NOT YET IN THE MAP: `Tools/import_babylon_model.py` (headless, -nullrhi) places all 17,826 actors via Interchange
  `import_scene` + `wait_until_all_tasks_done`, but saving `/Game/Maps/Airport` does not keep them (the .umap stays
  8 KB). Without -nullrhi the editor crashes in SlateRHIRenderer while saving. Next: place the model at runtime from the
  glTF node tree (a C++ actor reading the GLB's node transforms and spawning the imported meshes), or save the placed
  actors into a separate level / Level Instance. Then check the axes against `FTerminalPlan::ToWorld` (x, -z, y).
- UPDATE: `ABabylonModel` places the model at runtime from `Data/babylon-terminal.json` (14,855 objects, 2,739 meshes as
  instanced lists): it shows in the game (wave roof, pier, jetways, aircraft, museum dome, trees, car park). Open:
  FIXED: orientation (the exporter flips x; the model is turned 180° at placement, no mirroring, no negative scale).
  FIXED: the materials now point at instancing-ready copies of Interchange's base materials (Content/Babylon/Masters,
  Tools/fix_babylon_materials.py); every mesh slot carries its Babylon material (checked). FIXED 2026-11-09: the grey was Unreal's default material: the base materials lacked "used with instanced static
  meshes" (Tools/set_material_usage.py marks every base material and relinks the Babylon chain to Content/Babylon/Masters).
  (was:) everything
  renders grey and the wave roof shows a checker although the materials hold the right colours/textures; next: check
  the copied masters' static switches/texture defaults (the roof's whiteGloss has no texture, so a default texture
  seems to be sampled), and look in the editor viewport. Then the windows: a real glass material (Lumen front-layer
  translucency reflections; strong reflection outside, clear inside, see-through at night). Passengers are off
  (-Crowd brings them back).
  (old) (1) the model looks mirrored north-south (landside trees and car park on the airside): Babylon's exporter keeps
  left-handed coordinates and Interchange swaps y/z; a root scale of y = -1 turned everything black (lighting), so the
  fix has to mirror the mesh data itself (re-export with the z axis negated in Tools/BabylonExport before saving, e.g.
  a root node scaled z = -1 baked by the exporter, or Babylon's useRightHandedSystem); (2) everything renders grey
  although the materials carry the right colours and textures (Interchange's MI_Default_* parents): check vertex
  colours, exposure and the material parents.
- `ADPGameMode` already steps Unreal's stand-ins aside when Content/Babylon/Terminal exists: right now that leaves the
  terminal empty in the game until the model is placed.
- Also seen: every kit material renders light grey with a speckle pattern (the MI colours not applied?): check M_Surface.

## The control tower (added 2026-11-10, Babylon 0.4.7)
- The Babylon edition has the control tower (`Airline-Manager-Pro-Babylon/src/sections/terminal/tower.ts`) at site A
  (plan x -205, y 120, west of the pier), built with the terminal in airport mode: walk-in entrance, a lift from the
  ground to the lift lobby (+13.5 m), spiral stair to the cab (+17.6 m), balcony door with a lift-up desk flap, three
  quick spots (cab, balcony, foot) in the full-screen holographic map. The placeholder tower in `site/index.ts` is gone.
- In Unreal it is built natively, not exported: `TowerADC` (same sizes and place, collision, moving doors, flap and its
  lift through `ATerminalLifts::AddLift`), spawned by `ADPGameMode`; the full map's shortcuts have TOWER: THE CAB,
  THE BALCONY and OUTSIDE, AT ITS DOOR (PC 0.13.2). It is not in the Babylon export, so it is not doubled.

## Now: the interface (owner, 2026-11-09) - see ROADMAP.md "NOW, main priority"
The terminal model rests (it's in and textured). Next: the PC version starts on the Android edition's own title screen
and main menu (its built www/index.html in Unreal's web view, served at https://game.adp.local/), every button and
screen working as on Android; then the bridge so the title screen's walk/airport entries open Unreal's 3D terminal
and back. Babylon www is built with Node.js (installed) by `npm install && npm run build` in Airline-Manager-Pro-Babylon.

## Next steps
The batches and what is done are in ROADMAP.md (PC versions 0.5.0 to 0.9.0 committed; release notes in
release-notes-pc/). Next, in order:
1. Batch 6, the mountains: download Copernicus GLO-90 (public AWS bucket copernicus-dem-90m), the Faroese national DSM
   (Føroyakort, keep a copy of its terms with the download date) and ÍslandsDEM 10 m (LMÍ, CC BY 4.0); write the
   converter to compact height tiles (finest wins) and the runtime terrain read from disk, the airport flattened within
   2.6 km and blended to 4.4 km. Then the ocean, swimming and diving.
2. Batch 7: the Kokoro voice for the announcements (the ten steps in the Kokoro PDF).
3. Batch 4's open part: the bridge from the game (web view) to Unreal for the real flights on the screens and traffic.
4. Waiting on the owner: Unreal 5.8 installed (reminder set for 16:00 on 2026-11-09), then move the project to 5.8
   before the MetaHumans; the build machine registered (Tools/RegisterBuildMachine.ps1); security camera screenshots;
   the ATC tower model.
