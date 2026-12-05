## 12-04 ~20:15 tomorrow's order (owner: full permission tomorrow, keep working down the list until he says stop)

1. A320 cabin trim fix (0a below).
2. Finish the A320 check (0b below) and FIX what it finds straight away - owner 12-04: no report first.
3. To-do 405: build the terminal gap rooms N1-N7 (two lifts, no chairs on F2, spiral stair, side windows; big
   3.6 m door into the walk-out gate N1-N6; crew badge doors to ramp services + baggage hall; N7 F1 = bus gate for
   remote stands R0-R7). In steps, one builder at a time.
4. To-do 406: build the CREW SECTION (west end of F1, ~62 x 44 m; concept Art/CrewArea/make_concept.py): crew
   entrance + staff security, 6 changing rooms, lounge + kitchen + TV corner, crew stair + 2 lifts to F2 (wall in
   front fully open to the corridor), corridor to the apron via the baggage hall to Ramp 9, standby rest room
   (8 recliners, 4 sleep pods). Owner: high-quality realistic furniture/tables, ALL parts connected.
   Shift rule: ALL crew arrive + leave in CIVILIAN clothes; they change into work clothes at their locker in
   the changing room, then go to work (and back + change before going home). Each crew person = civilian + work outfit.
   IK use: every seat, sofa, recliner, sleep pod (ladder, lie down, curtain), locker, bench, door, coffee machine,
   fridge usable by NPCs through IK. Access: airport staff only (badge doors), never passengers.
   Pilots + cabin crew: arrive in uniform with a civilian coat over it; coat off at the locker, then briefing.
   Full clothes change only for ground crew, cleaning, catering, security.
5. Ground crew MH_078-091 refit, hole checks, light meshes, daylight pictures with headsets (1-3 below).
6. Headset off/on by IK with to-do 403 (4 below).
7. After 6: build a NEW WALKING MAP for the whole airport (passenger/crew nav data, paxnav + holomap walls) so the
   people walk the changed terminal (gap rooms, crew section, doors, stairs, lifts, bus gate, old gate stairs gone).
   Check people really walk the new routes (stair, lifts, big gate doors, bus gate, crew section).
N7 bus gate: ~24 waiting seats along the left + back walls, lane to the apron doors kept clear (owner 12-04: OK).

## 12-04 ~19:15 stop (owner: the rest of the ground crew tomorrow)

**Done**
- Headset drawn and facing right (4d488394, 1e8a8ca1): cups on the ears, band over the top, boom at the mouth.
- Photo shoots at a fixed 13:00, never the PC clock (72475021): sim clock set + held, sky recaptured, few clouds.
  MH_076 pictures retaken in daylight: F:/ADP-Pictures/people/MH_076_ground_*.png.
- MH_077 refitted with the new ground clothes.

**Half-done**
- MH_078 refit was stopped mid-way: redo it.

**Next, in this order** (owner 12-04 evening: the A320 first tomorrow)
0a. A320 cabin pokes through the skin (owner approved the fix): DoorSurround4L/R, DoorSill4L/R, LiningAftGalley at
    L4/R4, CeilingAft/SoffitAft in the crown, maybe the L1 surround top. Fix in the cabin generator (A319/A321 share it),
    every part >=1 cm inside the skin, reimport, after-renders beside F:/ADP-Export/a320fix/cab-*.png. ~45 min.
0b. Then finish the A320 check, FIND ONLY, report to the owner before fixing: cargo doors, gear doors, avionics/GPU/
    outflow/APU hatches; nose gear "broken in pieces" (model is whole: look at the stand aircraft in Unreal); black flap
    under the engine (RAT stow in A320Parts.cpp Rest() or reverser doors?). ~45 min.
1. `bash Tools/make_metahumans_all.sh 78 91 refit` (lock F:/ADP-Logs/mh_build.lock), ~1h45.
2. Hole check per person (incl. a ground man), then `python Tools/make_people_layers.py all`.
3. Daylight pictures of 077-091 with headsets (people_shots.sh, fixed 13:00), whole body + closer hair shots.
4. Headset off/on by IK hand with fades, together with to-do 403 (pilot cap/sunglasses), one shared system.
Later on his word: stress test, release 0.20.3, cinematic test check (now starts at 13:00, not run).

**Testing issues**: MH_076 views into sleeves/collar/boots (masks can't close, not fixed); December sun low
(soft light at 13:00, date not changed); cinematic test at 13:00 not run.

## 12-04 ~18:00 stop (owner: stop after the MH_076 run, wait for his command; no stress test, no publish today)
Done:
- Ground crew clothes (commit 521b56c2): GroundOutfit (copy of PilotOutfit: navy shirt, black trousers, its shoes hidden under the boots), boots, yellow vest now really textured (M_ADP_HiVisVest). Bug fixed: after_build never saved the re-materialed vest, so every ground vest stayed grey on disk.
- MH_076_ground rebuilt with them; pictures F:/ADP-Pictures/people/MH_076_ground_*.png (sent).
- Hair test (cinematic): ran to its end, no hair/groom errors in the log.
Half-done:
- MH_076 hole check: 56 holes (feet inside the boots = harmless; wrists under the cuffs ~96 cm; neck V 120-128 cm) - not fixed yet.
- 078-090 were rebuilt 16:xx with the OLD clothes (vest + boots only): to be rebuilt again.
- Release 0.20.3: pc-version.json bumped locally, not pushed; nothing packaged.
Next (on his word):
1. Fix 076's wrist + neck holes in the ground masks, then rebuild MH_077-091 once each, hole check, pictures.
2. Stress test (packaged, still-only PNG shots) - cancelled for today.
3. Release 0.20.3 on his word; then 066 L sunglasses, 403, 404, the people-framing camera.

# Stop note - 2026-12-04 ~16:00 (stopped on the owner's word, during release 0.20.3)

**Done**
- Women pilots (Eva MH_069) skin work committed; pilot shirt left as is (owner may buy a Fab suit).
- Tools/skin_hole_check.py: per-person hole check, committed.
- Sunglasses 165/170 mm temples: 15/16 pilots pass.
- Release prep: 54 duplicate textures merged (306 MB less); /Game/Outfits added to always-cooked (commit 023ee5c4).

**Half-done**
- Release 0.20.3 (everything since 0.20.2, 151 commits): pc-version.json bumped to 0.20.3 LOCALLY, not pushed.
  Stopped while baking the light meshes of the 22 people rebuilt today (make_people_layers.py all), before the cook.
- Sunglasses 066 L unfinished.

**Next**
1. Re-run the light meshes (make_people_layers.py all), then `bash Tools/release_pc.sh 0.20.3 0.20.2 0.20.1`,
   exe check, `--upload` (GitHub + PC together).
2. Then 403 cap/sunglasses, 404 animation blending per the earlier order.

---

# Stop note - 2026-12-03 evening (stopped early on the owner's word)

**Done**
- Cabin crew: all 20 at 0 skin points, pictures sent. Passengers 009 + 023 checked: 0.
- Pilot uniform in Blender finished (commit 703aa583): clip-on black satin tie with trapezoid knot, 86 mm shoulder
  boards over white loops, no flicker on all 16 pilots, 066 tie clear of the collar.
- To-do 402 added: heads too big on ~10 people (130, 046, 132, 126, 033, 011, 128, 043, 091, 141).
- Single build queue with a lock (old orphan queues had built people twice at once).

**Half-done**
- Security refit with new masks: stopped after MH_098; the rest of 092-105 left.
- See-through neck masks: Tools/outfit_skin_mask.py has the new see-through test + --fit, UNCOMMITTED (copy in
  F:/ADP-Backups/wip-1203). First hole counts are too high to trust (skin put back from an uncut probe, 2-5 cm off);
  check them against real people, then fit cabin, then the other groups. Mask PNGs unchanged.

**Next, in this order (each person rebuilt only once)**
0. Finish the see-through test in outfit_skin_mask.py and make the new masks (cabin first).
1. Head-size setting per person in Tools/make_metahumans.py (+ height check: 046 +6 cm, 126 +12 cm, 091 +6 cm).
2. Security: 099-105 (7 people).
3. Ground, police, cleaners, fire refits (new masks + heads; fixes 091, 141).
4. Cabin crew refit (neck fix + heads; fixes 046, 043).
5. Passengers 120-126 mask --fit for big bodies + 130/132/033/011/128 heads, one refit.
6. Pilot uniform into Unreal (/Game/Outfits/PilotOutfit, tie/boards as separate attached parts so later changes need
   no rebuild), then ONE refit of the 16 pilots.
7. Picture camera further back and lower (close camera makes heads look bigger).
Estimate ~13-14 h, mostly 7 min per person rebuild.

**Testing issues**: cabin neck see-through (not fixed), heads too big (not fixed), 066 shoulder board stands up
against the collar in side view (not checked in game). Nothing run in the game.

## Queued 12-05 (owner wishes, after C5 openables + C6 duty day)
- C7 ramp rooms 5+: a door into the baggage hall for every ramp room (after the walk-map chain, which bakes the same map).
- C8 staff break needs: benches, WCs, showers used when they want; shower = fully undressed with a censor blur
  on bottom, genitals and breasts (follows the bones), cubicle closed, towel, dress again. `<face>_nude` copies (MH build, ~7 min/face).
- C9 ONE final walking-map bake (owner 12-05: the walking map comes later): walkmap_chain + gapfix now only compile, commit
  and import (BAKE=0). Bake, trace and check ONCE after every room/door change is in (C5 furniture, C7 ramp-room doors,
  C8 showers/WC/benches), right before the first game test: `bash Tools/walkmap_gapfix_chain.sh` steps 4+ (BAKE=1), i.e.
  Tools/bake_paxnav.sh chablais + -UIMapTrace + Tools/check_walkmap.py. Until then busGateNavReady stays false.

## 397 step B / 398: REAL-WORLD ORDER (owner 12-05: "do it like it is in the real world, in the real steps")
1. Before landing: gear won't come down -> crew declare MAYDAY, tower calls a FULL EMERGENCY -> fire trucks leave the
   station and wait BESIDE the runway at the expected stop (never on it); ambulances + police to the meeting point;
   other traffic held. Cabin crew brief passengers (brace position, exits); the aircraft may hold to burn fuel.
2. Touchdown and slide; trucks follow alongside and reach it within seconds of the stop.
3. At the stop: engines + fuel shut off, the captain looks for fire / smoke / fuel / damage and gives the EVACUATE command
   at once (gear-up = evacuation by slides, as at Warsaw 2011: ~90 s). AT THE SAME TIME the trucks put FOAM on the
   engines, the belly and any fuel and keep the slide areas clear - foam and slides together, not one after the other.
4. Doors open, slides inflate and come down (the aircraft sits low, slides lie flat), overwing exits used; passengers
   jump and slide, no bags; crew shout commands, last out check the cabin.
5. Passengers are sent UPWIND, away from the aircraft, toward the terminal side, to an ASSEMBLY POINT ~100 m+ off (not to
   the terminal); firefighters/crew/police guide and count them; medical triage there (all unhurt in our game).
6. APRON BUSES come to the assembly point; everyone in, heads counted against the manifest.
7. Buses drive to a GROUND GATE; passengers go into the terminal to a reception area, then leave (bags later).
8. After: the aircraft stays until investigators release it, is lifted (airbags/cranes) onto a dolly and towed to the
   hangar; runway inspected, foam/debris cleaned, then reopened.

- BUILD STEP B GENERIC (no rebuild later): one emergency type (EEmergency + level Standby / Full / Accident) drives the
  same chain - tower call, trucks pre-positioned, stop, captain's decision (evacuate by slides / disembark normally at
  the stand or by stairs + buses), foam only where there is fire risk. Gear-up is the first type plugged in.
  Owner 12-05: the chain takes ANY arriving aircraft - own fleet AND other airlines' NPC flights. NPC airlines have no
  ADPMaint record, so they get a small fixed chance per flight (a big emergency very rare, tunable later); own fleet
  keeps the maintenance-driven chance. Same tower call, responders, slides, buses and clean-up for both.

## After the list (owner wishes held until the to-do list is done)
- 12-05: PARALLEL RUNWAY on the cargo side (study: docs/Plans/parallel-runway-A-1035m.jpg / -B-760m.jpg,
  Tools/parallel_runway_plan.py). Current runway, passenger terminal + apron stay; cargo, its apron/taxiways + hangars
  move past the new runway. The Rhone bends close at both ends: A = 1,035 m apart, 2,500 m long (landings on both);
  B = 760 m apart, 3,250 m long (one lands, one takes off).
  OWNER CHOSE A (12-05), and it must take Boeing 777s (777F freighters): 2,500 m is enough to land a 777 at full
  landing weight (~2,000-2,100 m needed); a full-weight 777F take-off needs ~2,800-3,000 m at 377 m elevation, so
  heavy 777 departures cross RWY 2 and use RWY 1 (4 km); lighter ones take off on RWY 2. Taxiways/stands code E+.
  A320/A321/A350 on RWY 2: all land on it; A320 + A321 take off on it (only a full A321XLR on a hot day -> RWY 1);
  A350 takes off on it for short/medium flights, full-weight long-haul A350 -> RWY 1. Runway picked per flight weight.
  Owner 12-05 taxiway change: the west B->C link at the runway end is REMOVED; the new B->C link sits at plan
  x -1290 (his red line, ~500 m in from the west end). RWY 2 end connectors C->RWY2->D stay. Owner: "other than that, go ahead".
  Cargo + hangar access (owner 12-05, gap fixed): connectors Q0/Q1/Q2 and lane K move WITH the cargo block; route =
  RWY 1 -> twy B -> link -> twy C -> cross RWY 2 (ends or middle) -> twy D -> Q0/Q1/Q2 -> lane K -> cargo apron / hangars.
- 12-05: after a belly landing, mechanics REPAINT the scraped sections (only where paint came off: the scrape state is
  kept on the aircraft by 397's BellyLanding code). The player can do it too as "mechanic for a day", like the other jobs.
  (The scrape itself is part of 397 and is being built now.)
  Owner 12-05: done AS IN THE REAL WORLD, IN THE HANGAR. Real order: aircraft lifted/towed off the runway (airbags or
  cranes + recovery dolly) -> towed into the hangar -> damage inspection + structural repair to the maker's repair manual
  (scraped skin checked for thinning/cracks, NDT, doubler patches where needed; nacelles/fairings often replaced) -> only
  then paint: wash/degrease, sand the edges, mask, primer, topcoat + livery match (enclosed, ventilated, painters in
  respirators + suits), cure time -> release to service. Grounded for days to weeks; the player as mechanic does the same steps.
- 12-05: MECHANIC PROGRESS TRACKING (every repair job: paint, mechanical, anything): a progress bar showing how far the
  job is; a toggle in the progress view that highlights ON THE 3D AIRCRAFT the areas/parts still left (glow or tint on
  the open sections, gone as each is done); click again to hide it. Native C++ UI, E / pad X like every interaction.
- 12-05: every repair step has its REAL EQUIPMENT, handled by IK (hands on the real grips): e.g. sanders, masking tape +
  paper, spray guns + hoses, respirators, work platforms / scissor lifts, jacks + airbags, torque wrenches, NDT probes,
  rivet guns + bucking bars, engine hoists. Own models, real sizes; used the same way by hired mechanics and the player.
  All this equipment gets the YELLOW INTERACT OUTLINE (InteractOutline), and real sound effects where they make sound
  (sander, spray gun + compressor, rivet gun, hoist, lift motor, airbag inflation, torque-wrench click...).
  NPC mechanics do the whole repair by themselves; the player can take control of any one of them at any moment (and
  hand back), continuing from exactly where that mechanic was - same tools, steps and progress.
- 12-05: ALL KINDS OF EMERGENCIES, not only gear-up, each in its real procedure: engine failure / engine fire,
  hydraulic loss, brake fire / hot brakes, burst tyre, smoke or fire in the cabin / cargo hold, bird strike, rejected
  take-off, pressurisation loss (diversion), medical emergency on board (ambulance at the gate), bomb threat (remote
  stand), fuel leak, nose-gear steering failure (towed off the runway). MECHANICAL ones only come from BAD MAINTENANCE
  over time: the existing ADPMaint condition + overdue checks already set a failure chance - emergencies hang on that
  (a well kept fleet almost never has one). Each type: what the pilots do, the tower's level, which responders, whether
  slides or a normal disembark, the clean-up and the repair in the hangar.
  Owner 12-05: every type can also happen to OTHER AIRLINES' NPC flights (small fixed chance, tweakable later);
  their repair is the airline's own, not the player's hangar job unless that airline contracts it.
- 397 slide calibrated on the OFFICIAL PKBWL LOT 16 report (12-05, F:/ADP-References/emergencies/lot16-report):
  touchdown 127 kt GS, pitch 5.3 deg; 20 s later 91 kt with engines still at thrust (0.09 g); shutdown, rest ~25 s later
  (0.19 g) - ~45 s and ~1.7 km in all. Table now 0.19 / 0.17 / 0.22 g (all-up / nose-up / one-main). A320 ~132 kt -> ~1.2 km.
  Evacuation facts for step B: first passengers on a slide 6 s after rest, all out ~55 s after rest; aft slides lie
  flat with the gear up; foam laid on the runway before the landing; sparks from the engine on the ground caught fire.
