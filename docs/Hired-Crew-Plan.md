# Hired crew - your staff are the people in the 3D airport (to-do 206)

Part 1 (2026-11-23): the people and the pool - `StaffPeople.h/.cpp`; `adp.CrewList` dumps everyone. Part 2a: tug, pushback,
ground power. Part 2b: bags, loader, claim safety; the switch `adp.HiredCrew` is now 1 by default (0 = the stand-ins for
everything). All compiled, NOTHING run yet. Part 3: the hiring UI, built 2026-11-23 (compiled, type-checked, not run).

## Boarding into the A320 cabin (2026-11-30, compiled, NOT run) - `PaxCabin.cpp`
- The cabin only in real A320s (FitIf by type). Each departing walker has a seat (one walker per row side, so nobody climbs over anyone; the rest fade).
- Into the cabin only with the jetway Docked and L1 open (else they wait in the cab, logged; 300 s then faded, logged STUCK).
- Door -> aisle -> one queue -> 2.5-5 s stow at the row -> step in -> SitInCabin (the gate sitting IK on the seat's points). Counted aboard when sat.
- Seated ones stay attached; at pushback onto the moving model; removed once 150 m away. Turnaround: boarding now always waits for the bridge task.

## Flight crew board first (2026-11-30, compiled, NOT run) - `PaxCrew.cpp`
- At the boarding call of a jetway departure: captain, first officer, then cabin crew (A320 4, A319 3) are made one by one unseen in the gate room (AgentSpot), roster roles `pilot` / `cabin`, and walk the passengers' own Call -> door line -> jetway -> L1 (CabinGate) path; the door line never re-sorts them.
- Passengers are held (bDue and the Call step) until the last crew member is aboard; logged once. Two minutes with nobody made: the rest are counted aboard, with a warning.
- Cabin: the purser at L1 by the forward jump seat; the others at the aft doors and galley. Aboard they ride with the aircraft (CabSat).
- Pilots (2026-11-30): the cabin model now has the cockpit floor and two pilot seats, `PilotSeat_CPT` / `PilotSeat_FO` (Tools/make_a320_cabin.py, one shared mesh, centred x -/+0.56 m, hip point 2.53 m aft of the nose), and Data/a320-cabin-ik.json has seats `CPT` / `FO` with the passenger point names (Step between the seats, beside each). PaxCrew.cpp walks them in and sits them; `ADPA320Cabin::SeatNumbers` leaves CPT/FO out, so passengers and the cabin camera never get them. Not yet run in the game.
- Not yet: crew at remote stands (bus / walk-out), the A321's fifth cabin crew member, deboarding.

## Part 1 as built
- **Who:** the simulation's people (`FADPPerson`) of your airline, role `ground`, base = this airport, status `on`, no days
  off. Shift: `FADPPerson.Shift` (never set before) - early 06-14, late 14-22, night 22-06 given 2 : 2 : 1; the sim's head
  count (`ADPSchedule::OnShift`, 40% / 20% at night, at least 1) is topped up with the people due next ("called in").
- **Face:** new saved field `FADPPerson.Face`: a built ground MetaHuman of their sex (8 men, 8 women), first tried by the id,
  nobody else's while one is left; then the fire people (7 + 7, not used elsewhere); then shared, logged once. Needed in the
  save: without it a colliding person's face could change when somebody else leaves.
- **Where:** they come out of the 4 ramp rooms that have a staff door onto the apron (`D-F1-RAMP-1..4-2`), made / removed in
  the room behind the shut door when you are not in it; one direction at a time through the door; the door opens by badge
  (`ABabylonModel::StaffDoor`). Standing by in a row along the terminal, plan z 84.2, from 14 m west of the stand line.
- **Pool:** `FindFree(Duty, Near)`, `Claim(Id, Job)` (gives the actor; the caller moves it), `Release(Id)` (only from the
  apron, on their feet), `Missing(Task)`, `Needs(Task)`, `NumFree`, `IdOf(Actor)`.
- With the switch on before part 2 the stand-ins are still there too (the same 16 faces twice): only for testing part 1.
- No people limit exists in the game (real counts): every person on shift is there.

## The sim's roles and the 3D duties
`ground` (shown as "Baggage handlers" / ground crew) is one generic ramp role: it covers ALL of tug driver, pushback handler,
wing walker, GPU handler, tractor driver, baggage handler, belt loader operator. `fuel`, `catering`, `cleaning` have no 3D
job yet; `checkin`, `security`, `mech`, `captain`, `fo`, `fa`, `fire` are other plans (210, 211, 202). `bus`,
`tower`, `ops` have a wage but nobody is made for them in the hiring pool (`ADPStaff::FillPool`).

| Task | Full team | Minimum to start |
|---|---|---|
| Ground power on / off | 1 GPU handler | 1 |
| Bags out (train, make-up) | tractor driver + 1 handler | driver |
| Bags in | tractor driver + 1 handler | driver |
| Belt loader | operator + 1 up at the hold | operator |
| Pushback | tug driver + handler + 3 wing / tail walkers | driver + handler |

One A320 turn-round at once: 4 at the bags and loader, 1 at the GPU, then 5 for the push: 5-6 people; 2 can do it one job
after another (the rule today in `ADPSchedule::MissingStaff`: 2 for the ground power, the bags and the pushback).

## Gate agents as built (2026-11-29, compiled, NOT run) - `PaxGate.cpp`
- A departure boarding (called, not closed) or with late passengers on the way / being told wants its gate room's agent.
  The longest-hired `gate` person of yours here, on shift, at no other gate goes there; face from `UStaffPeople::FaceFor`.
  Nobody hired / all off shift / no face: no body, one log line per gate and flight (`PaxGate: no gate agent at ...`).
- They are `APaxFlow` walkers (`bAgent`, Run -1): appear where nobody sees it, 14 m+ away, only where the walking map has a
  full way to the desk; walk that way corner by corner, step round people (`Follow`/`Held`). No staff door to the public side.
- At the desk (plan x+0.75 of the desk, z1-0.75) they face the queue (+y), idle. Late ones face them; they look back.
- Too late (PaxLate case 4): the agent says the line in their own voice (`VoiceFor(name, sex)`, exaggeration 0.35 - calm).
  No agent there: the old words from the gate at the passenger, logged.
- 90 s after the last need they walk 15 m+ away and are gone once unseen. Crew screen: `APaxFlow::AgentStatus`.
- `gate` stays b3D false (not a ramp-room role in `StaffPeople`), so face sharing counts in `ADPCrew` leave them out.
- Not checked: the walking map behind the desks, the spots, the facing, no uniform (the face's own clothes).

## Part 2a as built (2026-11-23, compiled, not run): the pushback and the ground power
`TugStaff.cpp` (new), the queue in `StaffPeople.cpp`, one-line hooks in `Tugs.cpp`, `TugCrew.cpp`,
`Turnaround.cpp`, `SimTraffic.cpp`.
- **Whose flight:** only the player's airline's (`ATugs::HiredJob`, by the planned leg / flight id). Other airlines keep the
  stand-ins; with the switch on at start these take faces none of your staff wear (then the fire people's), same number; your
  own new faces avoid the stand-ins'. Shared faces only when both lists run out.
- **Queue:** `AskTeam(key, task, departure, ...)` - the whole smallest team or nobody, the earliest departure first (a job
  that needs more people than are on shift holds nobody up); `AskExtra` (wing / tail walkers) only takes who no waiting job
  needs. Someone walking back from a job can be given the next one at once.
- **Tug:** `FTug.bHired`: while it waits the tug stays Parked with its `Key`, `Driver` / `Handler` nobody - never by itself
  (`HiredTick` asks every 2 s). Driver + handler come together; `FCrew` slots are reused, `Crew` is reserved at 512 and never moves.
- **Late:** `ASimTraffic::Ready` asks `ATugs::CrewReady`: no crew aboard = the flight isn't ready; its `Why`, `Hold` and `Est`
  move (boards, Overview), the log and a notice by `ADPSchedule::Tell` after a minute; the Overview's missing-staff line has
  the waiting jobs too (`ADPSchedule::Waiting3D`). A flight called off: the job is dropped, or the crew stands down.
- **Ground power:** `ArrivedHired`; nobody free = the `gpu` task waits; less than 12 min to off-blocks = left out.
- **Ways:** far walks go in to the terminal's front, along it at plan z 85.45 (under the jetways' fixed corridors, columns at
  z 88) and out at the gate (`SafeWay`, `AlongWall`); hired people stop for people and the player and step round them.
- **Decided here, to confirm with the owner:** the push goes with fewer than three walkers (the minimum is driver + handler,
  logged); your driver does not sit in the tug from 3 min before the aircraft arrives (it would bind a person through the
  whole turn-round) but comes 8 min before off-blocks.
- Not checked: the wall lane against real columns and the curved gates, people crossing the train's way at Ramp services 13.

## Part 2b as built (2026-11-23, compiled, not run): the bags, the belt loader, claim safety, on by default
`GSEStaff.cpp` (new), hooks in `GSE*.cpp`, `Turnaround.cpp`, `SimTraffic.cpp`, `TugStaff.cpp`, `StaffPeople.cpp`.
- **Whose:** your own flights (`AGSE::HiredFlight`, the turnaround's `bMine`); other airlines keep the stand-ins. A helper is
  hired when their vehicle's driver is, never a mix.
- **Queue:** `Wants` (arriving bags, departing bags, a loader alone) asked every 2 s through `AskTeam`, a minute ahead of the
  same flight's pushback; `EStaffTask::Bags` = driver + operator together when no loader is at the stand (no driver ever waits
  for an operator another driver waits for). Helpers and the hold loader by `AskExtra`: nobody = goes on without. A job with no
  tractor, carts or loader free claims nobody and waits. The train waits in the lane for its loader; the operator stays while
  one of your trains is for his stand.
- **Late for real:** `SimTraffic::Ready` asks `AGSE::HiredWaits` ("its bags wait: 1 belt loader operator (...)"); `BusyAt` holds
  the bulk task and the push; the Overview's line comes from `AskTeam`. A late crew still loads the first train (10 min at most).
- **Ways:** the wall lane to x 272.5, in by Ramp services 13 at x 272.5 / z 59.5, out at x 271.6 / z 58.6 (nobody head-on), or in to
  the aircraft outside its wingtip; `Release` only outdoors.
- **Claim safety:** a claimed person at no job for 8 s is released (`CheckClaims`). A body gone at work (`ATugs::LostTick`, 2a's
  jobs too): the vehicle stands, the next free person takes over the same acts (first in the queue, climbs in by the door);
  a helper or the hold loader is let go instead. All in the log by name.
- **New game:** fewer than 2 ground crew employed at this base = the handling agent's stand-ins work your flights, all of
  them, logged (`UStaffPeople::Hires`); this also replaces "no ground crew, no bags" for a fresh career until you hire.
- **Small team:** a waiting job that needs more than are on duty calls the next ones in (2 employed = both come).
- **Moving a gate GPU by tractor** (`StartGpu`) is only done by `-GseTest`: no real job to give to anybody.
- **To confirm with the owner:** the threshold of 2 and the agent for free; calling in off-shift people without extra pay; your
  trains start when their aircraft is at its stand (bags before that wait on the carousel).
- **Not checked:** everything in the game; the ways on foot past real wing, loader and train places; a tug pushing when its
  driver vanishes finishes that movement; a sidestep inside the hall is the crew's old one (no wall test).

## Chocks and cones as built (to-do 212, 2026-11-23, not run)
`TugChocks.cpp` (new), hooks in `Tugs.*`, `TugCrew.cpp` (walkers go out after the chocks; the rack is walked round), `TugStaff.cpp`,
`StaffPeople.*` (`EStaffTask::Chocks`, 1 person), `Turnaround.cpp`, `Airfield.cpp` (the rack's box). Models: `Art/ApronSafety`,
blueprint `docs/Blueprints/Apron/ApronSafety.png`.
- **On:** the `chocks` task asks (`ATugs::ChocksOn`): your flight - `AskTeam`, 2 min ahead of its other jobs; others - a free walker,
  else the gate's tug crew. Nose, right main (left too from 2 h on the ground), then five cones in one round. Aircraft standing here at load: in.
- **Vehicles:** `bulk`, `fwd`, `aft`, `water`, `toilet` wait for the chocks, 4 min over their own time at most. GPU and jetway do not wait.
- **Off:** the bags' vehicles gone and the pushback crew there: a wing walker (none: the handler) brings the cones in; hooked on:
  the mains, then the nose chocks; then the walkers go out. `ATugs::Push` is held by `ChkOut`.
- A worker lost: what they carried lies there, the next one goes on.
- **Not checked:** everything in the game - the hands on the rope, cones in the hands while walking (no carry animation: the items hang
  from the hand bones), the way under the fuselage behind the nose gear and beside the jetway's drive column, how late the push gets.

## Cabin cleaning van, part A as built (to-do 212, 2026-11-23): model, kit, blueprint, parking place - no code yet
Models `Art/CleaningVan` (make_cleaningvan.py) and `Art/CleaningKit` (make_cleaningkit.py), blueprint `docs/Blueprints/Apron/CleaningVan.png/.pdf`
(Tools/make_cleaningvan_blueprint.py). Own L3H2 electric crew van 5.998 x 2.050 x 2.522 m, wheelbase 4.035, tyre radius 37.2 cm, axles x +205.1 / -198.4 cm.
**What part B (driving, crew, IK) must know** - every point below is in `Art/CleaningVan/cleaningvan-parts.json` (`points_cm`, model root, Unreal cm, y = right):
- **Place:** `ABabylonModel::Place("CleaningVan")`, kit `Place("CleaningKit")` (meshes BagFull, BagEmpty, BagRoll, Caddy, Vacuum, CleanCart; in the kit file they
  stand 2 m apart along x, each with its own origin: where the hand holds it; `Art/CleaningKit/sizes.json` has sizes and second-hand points).
- **Parts as GSE.cpp names them:** `Tyre_/Rim_/WheelDisc_/Hub_/HubCap_/Nut_` + FL FR RL RR (prefix), `Spindle_/SteerArm_` FL FR (kingpins `PIV_Steer_F*`), the wheels
  turn about `PIV_Wheel_*`; `SteeringWheel` (prefix; `PIV_SteeringWheel`, axis (-0.7071, 0, 0.7071) as the belt loader); lenses end `_Lens`: LowBeam_ HighBeam_ IndicatorF_ IndicatorR_
  TailBrake_ Reverse_ SideMarker_ with `_L_`/`_R_`, TailBrake_C_Lens, `WorkLamp_Lens`, `BeaconLens`; SideMarker_* have no side in the middle of the name but L0../R0...
- **Doors (bind by prefix):** `DoorDriver` (left; hinge `PIV_DoorDriver`, opens 68 deg, checked against the body), `DoorPassenger` (68, mirrored), `SlideDoor` (right:
  first 12.5 cm out, 4 cm back with it, then straight back to 130 cm - checked at 4 / 60 / 130; arm and roller run in the rail at z 123.5), `RearDoorL/R` (right leaf first, 100 deg).
  Handles `IK_Handle_*`, steps `IK_Step_*`, where to stand `IK_Stand_*`, grab handles `IK_Grab_L/R`.
- **Seats:** `IK_Seat_SeatDriver`, `IK_Seat_SeatPassenger`, `IK_Seat_SeatRow0..2` (left, middle, right), buckles `IK_Buckle_*`, belt tongues `IK_BeltTongue_*`,
  wheel hands `IK_Hand_Wheel_L/R`, `IK_Foot_Accel/Brake/Rest`, selector `IK_GearSelect`, aisle in front of the row `IK_Aisle_Row*`.
- **Kit in the van:** `Stock_Caddy_0..2`, `Stock_BagRoll_0..5`, `Stock_BagFull_0..1` (cage; show them only after work), `Stock_BagEmpty_0..1` (never at home: in the hand off the roll), `Stock_CleanCart_0`, `Stock_Vacuum_0..1` (dock on the bulkhead): hide the one
  somebody takes and hold the kit's mesh; places in `stock` of the json. The cart has no ramp: two people lift it out over the rear step (`IK_Cart_Out`).
- **Name:** white panels `NamePanel_L`, `NamePanel_R` (156 x 40 cm, middles `IK_Name_L/R`) and the rear left leaf's panel (`IK_Name_Rear`, 64 x 15, moves with RearDoorL): write the
  airport's name there at run time (airfield.json), facing out. **Livery:** materials `CV_Livery_Body_Paint`, `CV_Livery_Main_Paint` as on the apron bus.
- **Parking place (chosen, not drawn yet):** airfield plan middle (-253.0, 91.0), facing north (hx 0, hy 1), box x -254.75..-251.25, y 87..95, west of stand 9 (its boundary is x -245.4,
  the apron ends at x -265): checked against the stands, the tug / GPU / chock boxes, the jetway zones, the light masts (none west of x -43) and the staff's row (z 84.2). Way out: straight
  north to the service road (y 167..175). B draws the white box in Airfield.cpp and checks the boxes other 212 pieces have taken by then.
- **Not there:** no van / electric drive, sliding-door or vacuum sound in the project (a CC0 one is needed); not run in the game; wipers have pivots (`PIV_Wiper_*`) but only move if B binds them.

## Cabin cleaning van, part B as built (2026-11-23, compiled, NOT run): the shared service vehicles
`Public/ServiceVehicles.h` (the table's fields), `Private/GSEService.cpp` (the table and all the work), hooks in `GSE*`, `Turnaround`, `StaffPeople`, `Tugs/TugCrew`,
`JetwayRigs` (`ServiceSteps`), `Airfield` (the box). The van is one of AGSE's vehicles (`FTractor.Svc`): the same driving, lamps, beacon, wheels, dirt and wash.
- **Flow:** the `clean` task asks 8 min ahead (`SvcAsk`); driver + 1 at least, up to 4 (`AskTeam`, then `AskExtra`); sliding door, seats; out, to x stand + 11.4 / 25.5 m
  behind the nose wheel; rear doors; bag roll, caddy, vacuum, bag roll; they wait at the van until the last passenger is off (`SvcGo`) and the jetway is docked; outside the
  left wingtip to the jetway's service stair, step by step on its real steps, the service door, the cab, the aircraft's door; 30 rows at 40 s each, shared;
  two full bags down; loaded; home; nose out. `clean` ends when all are off the aircraft, so boarding waits; the flight waits while the van is at the stand (45 min at most).
- **Parking place moved** to (-259.6, 91): from (-253, 91) the van could only get back in through stand 9. Way in: down x -247.2, round, straight back in.
- **Stand-ins:** other airlines, and yours with fewer than 2 cleaners: data with its time, as before.
- **Not there:** no cabin exists (to-do 209), so at the aircraft's door they are hidden and no wiping / vacuuming is seen.
- **Not checked:** everything in the game - the hand on the stair rail, the walk past the jetway's drive column, knees at the sliding door, legs along the wing, the 40 s row.


### Cleaners seen in the A320 cabin (2026-11-30, compiled, NOT run)
GSEService.cpp region CabinCleaning: after the jetway service stair (SvcUp) they no longer hide when the flight's aircraft has
the A320 cabin (`ABabylonModel::Cabin`): SvcCabStart takes its rows from ADPA320Cabin::SeatNumbers / AisleStand, the team splits
them into blocks (first in = rear blocks, working forward; front blocks work back), each row: turn to the side, per seat a
stoop to TrayLatch (wiped) then Buckle, SvRowSeconds x Slow per row; RowsDone counts rows really done (the timer skips bCabin
jobs). One aisle: SvcAisleFree makes them wait while a team mate is between them and where they go. Then aisle -> door
spot -> doorway, and the old way down. Other types: hidden at the door as before (to-do 209).
## Part C (2026-11-23, compiled, NOT run): you in every service vehicle (`ServiceDrive.h/.cpp`, hooks in `GSEService.cpp`)
- **E at a door** (`SvcUse`): you step to the door, hand on the handle, door, climb and seat - the crew's own pose functions on your own body. Driver's door: you drive
  (30 km/h, throttle / brake keys, V = from behind); the crew's door: the seat nearest it; the `Cab` seat (own door): also to ride along with the crew. E again: braked, out.
- **Free or taken** (`SvcSeatFree`): idle = all free; on a job the driver's seat only while the whole crew is up in the aircraft, the crew's seats not; `Cab` always while it stands.
- **The job is never lost:** a waiting job says "you have the cleaning van"; taken at the stand, the crew wait there, and once you have got out its driver fetches it back
  (`SvcFetch`) and they go on (`SvcReturn`); the flight waits only for the cabin when the van is more than 60 m off. Left where it cannot be driven from: the reason says so.
- **Solid:** a box against you on foot; while you drive: walls, vehicles, tugs, GPUs stop it, people ahead stop it in time, only the airfield's own surface. It does not pull
  away with a door open. E at the load doors opens / shuts them (one leaf after the other; no hand pose of yours for that yet).
- **Stock:** full bags and used rolls stay in the vehicle (`bUsed`) and change only after 30 s shut in its box with nobody in it; left elsewhere, the next crew drives it to its box first.
- **Wipers** (rain, drive on), **pedals**, the right foot on the pressed one, hands going round with the wheel: shared, for the crew and for you.
- **Livery:** `SvcLivery` puts `FADPAirline::LiveryBody / LiveryMain` ("#rrggbb") on the model's livery paint. NOTHING sets those two yet: no vehicle in the game takes the
  airline's colours so far and the airline has no colours; empty = the model's own.
- **Holomap:** every vehicle and cart of AGSE with its nose (`AGSE::MapShapes`). (The glow was taken out again: the owner wants none on vehicles.)
- **Not checked:** all of it in the game; the mirrored climb on the passenger's side, the wipers on the curved glass (they lift about 1 cm), the glow's thin line round a van.

### How to add the next vehicle (fuel, catering, water, toilet, stairs, de-icing, ambulift)
1. Model: the part and point names of `cleaningvan-parts.json` (`Tyre_FL` .., `PIV_Wheel_*`, `PIV_Steer_F*`, `PIV_DoorDriver`, `IK_Stand/Handle/Step_*`, `IK_Seat_*`, `IK_Grab_L`,
   `IK_Hand_Wheel_*`, `IK_Foot_*`, `IK_Aisle_Row0` = the cab floor; lenses `*_Lens`, `BeaconLens`).
2. Points: `Data/<name>-riders.json` = `{"points": {name: [x, y, z]}}` in Blender metres (y left).
3. Jobs: a duty and a task in `EStaffDuty` / `EStaffTask`; its role, name and team in `StaffPeople.cpp` (`RoleOf`, `DutyName`, `TaskName`, `Needs`); `b3D` true in `Sim/ADPCrew.cpp`.
4. One entry in `ADPService::All()`: task id of `Turnaround.cpp`, model, points, role, team, people, parking box (Airfield draws it), place at the stand
   (`Lat`, `Aft`, `Far`; right of the aircraft = negative), size, turning circle, doors, things carried, seats, name panels; `bJetway` false for work at the vehicle.
5. `Turnaround.cpp`: the three `clean` lines (`SvcFor` / `SvcAsk`, `SvcGo`, `SvcBusy`) for its task id.
6. Work of its own (hoses, a lifting body): a branch in `SvcCabin` (what `bIn` / `RowsDone` mean for it) and its moving parts in `SvcParts`.
7. Yours too, without code: parts `Pedal_Accel` / `Pedal_Brake` with `PIV_Pedal_*`, `IK_Foot_Brake`; in the table `Cab` (a seat with its own door), `Wipers` (part prefix,
   pivot, the blade end's place lying down and wiped up), `LiveryBody` / `LiveryMain` (material names), `PlayerSpeed`; `Doors[1..]` are the load doors, a vehicle with none leaves only `Doors[0]`.
   Nothing of its own may hide or show in view: put what changes behind `bUsed` / `SvcRestock`. Hoses and tanks have no hook yet: step 6.
8. Free places: check `Lat` / `Aft` against the van's and the belt loader's (right, 19.6 m aft), the train's (right, ahead of the wing), the GPU, tug and rack boxes.

## Aircraft refueller, part A as built (to-do 212, 2026-11-24): model, blueprint, parking place - no code yet
Model `Art/Refueller` (make_refueller.py; cab skin by the new `Tools/vehicle_skin.py`, for the next vehicles too), blueprint `docs/Blueprints/Apron/Refueller.png/.pdf`, riders `Data/refueller-riders.json`
(written by the build). Own rigid 6x2, 20 m3: 10.198 x 2.45 (3.00 over the mirrors) x 3.08 m; axles x +370 / -120 / -255 cm, wheelbase 490, tyre radius 50.7. All points: `Art/Refueller/refueller-parts.json`.
**What part B must know**
- **Place:** `ABabylonModel::Place("Refueller")`. Wheels FL FR RL RR as everywhere (`Tyre_` + `Rim_`; all of a wheel's metal is in `Rim_`); the drive axle is twin (`Tyre_RL` + `Tyre_RL_In`, one pivot).
  **Third axle:** `Tyre_TL/TR`, `Rim_TL/TR`, `Spindle_TL/TR`, `PIV_Wheel_T*`, `PIV_Steer_T*`: new for AGSE - spin with the rear, steer OPPOSITE to the front (tan t = 1.35 / 4.90 x tan front; front 38 = tag 12).
- **Drive:** KCentreX 0, HalfL 510, HalfW 123, TurnR 660, MaxSteer 38 (steer sweep to 38 clear), DoorDeg 68, KFloor 119. Steering wheel axis as the belt loader's. Pedals, wipers (`WiperL/R`, tips `IK_WiperTip_*`),
  `BeaconLens`, lenses as the van's. Cab floor 1.18 m: two steps per side (`IK_Step_Door*_Low` 0.49, `IK_Step_Door*` 0.83), grab handles `IK_Grab_*` outside, `IK_GrabIn_*` inside: the shared climb knows ONE step.
- **Doors:** `DoorDriver` / `DoorPassenger` (hinge in front, 68), `PanelDoorL` (pump panel) / `PanelDoorR` (locker): hinge at the BACK, Unreal yaw -110 left / +110 right; stand `IK_Stand_PanelDoor*`, afterwards `IK_Stand_*_Open`, work at `IK_PanelStand`.
- **Panel** (left): `Lever_Pump/HoseL/HoseR/Defuel` (about y through `PIV_Lever_*`, hand `IK_Lever_*`), `GaugeNeedle0..2` (about y, 0 straight up; the dial runs -135 .. +135), `Meter_Face` (write the litres at `IK_Meter_Face`, 28 x 8.5 cm),
  `Printer_Ticket` + `IK_Ticket`, buttons `IK_Button_*`, dead man: `Deadman` (taken in the hand), `Deadman_Button` (its button, a part of its own: move it with it), `DeadmanLead` (the stowed lead: hide it, a thin cable from `IK_DeadmanLead`). `WorkLamp_Lens` = the cabinet's lamp.
- **Hoses:** `HoseReel_L/R` (spin about `PIV_HoseReel_*`), 15 turns each `HoseTurn_L/R_00..14` (00-04 inside, 10-14 outside; the only parts with an origin of their own, the reel centre; hide from 14 down as it pays out: 2.23 / 1.85 / 1.46 m a turn, 27.7 m in all), `HoseTail_L/R` (the stowed run reel - guide - nozzle:
  hide it when the nozzle is taken), then a `UCableComponent` (as the wash hose and the GPU cable: width 6.4, 36 segments, stiff, colliding) from `IK_HoseOut_*` to `IK_Nozzle_*_Hose`. `Nozzle_L/R`: `PIV_Nozzle_*`, two hands `IK_Nozzle_*_Hand_L/R`,
  mating face `IK_Nozzle_*_Mouth` (mouth UP on its holder: it goes on to the wing's coupling the same way up). May glow.
- **Platform:** parts `Platform` + `LeverPlatform` + `GatePlatform` (about `PIV_GatePlatform`, inwards 90) go straight up 0 .. 90 cm (floor 145 .. 235). Scissor: `ScissorA1/B1/A2/B2` (one mesh each, left and right arm): with lift q (cm) `t = asin((31 + q) / 210)`;
  stage s = 1, 2: centre x = -472 + 52.5 cos t, z = 107.5 + (s - 0.5) x 105 sin t (pivots `PIV_Scissor1/2`), A turned nose up and B nose down by t - 8.49 deg. `RamBarrel` / `RamRod` lie from `PIV_Ram` to `PIV_RamEye`: aim both, or leave them.
  Up the back by `IK_Step_Platform_0..3` (hands `IK_Grab_RearSteps_*`, then `IK_Grab_Platform_*`), stand `IK_Platform_Work_L/R` (floor `IK_Platform_Floor`), lever `IK_LeverPlatform` (dead-man style).
  At the wing: the coupling is said to be 3.2 - 3.5 m up; from the lowest floor (1.45 m) a 1.75 m person's head is at 3.20, the hands reach 3.6, and the rails are at 2.55 (3.45 raised): **lift little or nothing on the A320**, measure the coupling on the aircraft first.
- **Bonding first:** `BondReel` (spin about `PIV_BondReel`, crank `IK_BondReel_Crank`), `BondClamp` (in the hand, `IK_BondClamp`), `BondTail` (hide), thin cable from `IK_BondOut`. **Chocks:** `Chock_0/1` (`IK_Chock_*`) to `IK_ChockPlace_0/1` (before / behind the left drive wheel).
  **Extinguishers** `Extinguisher_L/R`, shut-offs `IK_EmergencyL/R`.
- **Name:** `NamePanel_L/R` (240 x 42 cm, `IK_Name_L/R`), `NamePanel_Front` (124 x 8.5), `NamePanel_Rear` (60 x 13, `IK_Name_Rear`). Livery paints `RF_Livery_Body_Paint`, `RF_Livery_Main_Paint` (a fuel company's truck: leave them unless the owner wants the airline's).
- **Parking place (MOVED in part B to (-260.2, 146))** - part A had chosen **(no fuel farm, depot or fuel stand exists in any plan, to-do or airfield.json):** middle (-261.8, 128.0), facing north, box x -263.75..-259.85, y 121.9..134.1: 14 m west of stand 9's line (x -245.4), 1.25 m inside
  the apron edge (x -265), 27 m north of the cleaning van's box and 9 m north of where the van turns, 39 m from the terminal, no mast near. With x -261.8 the shared `SvcDriveHome` loop (2 x 6.6 m beside the box) just fits between the apron edge and stand 9's line
  (worst outer corner about x -265.2 / -245.2, y 133..143): B checks it in `Apron()`. It crosses the mouth of ROAD-TOWER (x -250, y 171).
- **Not there:** no diesel truck, pump, reel or scissor sound checked for; nothing run in the game; the tank top has no ladder of its own (nobody goes up there).

## Aircraft refueller, part B as built (to-do 212, 2026-11-24, compiled, NOT run)
`Private/GSEFuel.cpp`, `Public/GSEFuel.h` (its own parts and work), one table line in `GSEService.cpp`, hooks in `GSE*`, `ServiceDrive`, `StaffPeople`, `TugStaff`, `Turnaround`, `ADPEconomy`.
- **Parking box moved** to (-260.2, 146), facing north: beside stand 9 the shared loop only fitted by centimetres (a 10 m truck sweeps 18.7 m). New shared way home, `HomeRoad`: along the
  service road past the corner onto the tower road's mouth, backed round it and 18 m straight back; 0.6 - 2 m of paving outside its swept path (worked out, not driven).
- **At the stand:** 11.08 m right, 7.45 m behind the nose wheel, facing the terminal, the platform under the coupling. In: down a lane 19.5 m out, two 9 m bends behind the wing, straight under the
  outer wing (3.18 m under 3.75 m); out: backed the same way (new table fields `InLat/InAft/InR`). Swept with its mirrors: 1.1 m and more from cones, engine, belt loader, train.
- **Coupling (measured on Art/A320/A320.glb):** 9.9 m out, 11.75 m behind the nose wheel, wing underside 3.80 m. The wing has NO modelled coupling or panel. Platform 38 cm up: rails 2.93 m.
- **Work, in stages** (a relief goes on from the last finished one): two chocks, bonding clamp on the main gear leg, panel door and hose valve, (last passenger off), nozzle + hose, platform, on,
  down, pump lever, dead man held, off, hose wound in, valve, door, clamp, chocks, home. Hose, bonding cable, dead man lead: `UCableComponent`; reels, hose turns, needles, litres move.
- **Fuel:** `ADPEconomy::LegFuelKg` is the one number: what `BookLeg` charges is what is pumped (0.8 kg a litre, 1000 l a minute, at most 19500 l); Turnaround's `fuel` task lasts as long.
- **Waits:** the flight waits with the reason (called / connecting / litres / disconnecting / leaving). Boarding does not wait, as before. `fuel` waits for the chocks like the other vehicles.
- **People:** one hired fuel driver (`EStaffDuty::FuelDriver`, role fuel, `b3D` true); fewer than two hired, other airlines, stands over 36 m: data with its time, as before.
- **Yours:** E at both cab doors (two-step climb, shared with the crew), right locker door by E; the driver's seat never while its driver has the hose out. The panel (pump) is not worked by you.
- **No glow on any vehicle** (owner): `SvcGlow` and its hook removed.
- **Not there:** truck, pump, reel, scissor sounds; a second bought fuel truck is not a second vehicle in 3D; no fuel farm (filled up by 30 s shut in its box).
- **Not checked:** everything in the game - the way under the wing, the steps of the platform, the hose on the rail, the clamp reach over the wheel, the wipers' upper place (worked out), the turn signs of the levers.

## Catering high-loader, part A as built (to-do 212, 2026-11-24): model, kit, blueprint, parking place - no code yet
Models `Art/CateringTruck` (make_cateringtruck.py; cab, seats, doors, wheels by the new `Tools/truck_cab.py` = the refueller's cab as a text for every next truck) and `Art/CateringKit` (make_cateringkit.py),
blueprint `docs/Blueprints/Apron/CateringTruck.png/.pdf`, riders `Data/cateringtruck-riders.json`. Own 2-axle truck 8.93 x 2.50 (3.00 over the mirrors) x 3.76 m (3.92 with the body's beacon); x -437.8 .. 455.3,
axles +316.3 / -173.7, wheelbase 490, tyre radius 50.7. All points and numbers: `Art/CateringTruck/cateringtruck-parts.json` (`scissor`, `box`, `tail`, `stock`, `points_cm`; root, Unreal cm, y right).
**What part B (driving, crew, IK) must know**
- **Place:** `ABabylonModel::Place("CateringTruck")`, kit `Place("CateringKit")` (instanced). Wheels FL FR RL RR, twin `Tyre_RL` + `Tyre_RL_In` (`Rim_RL` likewise), steering wheel, pedals, wipers, doors, two-step climb, seats (2) exactly as the refueller.
  HalfL 456, HalfW 123, TurnR 660 (38 deg is clear), DoorDeg 68. **Never under a wing: 3.76 m body.**
- **Goes up with the body** (straight up, lift q 0 .. 275 cm, floor 150 .. 425): every part whose name starts with a prefix of `box.moves_with_box` except `box.not` (`BoxStep*`, `TailBrake*` stay): BoxInside / BoxOutside / BoxUnder, Box_WallL/R, BoxDoorL, Roll*, RampFlap,
  Platform, RailPlatform_*, GatePlatform, Tail*, NamePanel_L/R, WorkLamp_Lens, Lever_Lift / Lever_Plat, BoxLight*_Lens (inside lamps), BoxMark*_Lens, BoxRearWork_Lens, BoxBeaconLens (2nd beacon; `BeaconLens` on the cab). Points IK_Box*, IK_Roll*, IK_Platform*, IK_Tail* too.
- **Scissor:** `t = asin((12 + q) / 440)`; centre x = 136.3 - 220 cos t, z = 110 + (12 + q) / 2; `ScissorA` (low in front) turns nose DOWN / tail up by t - 1.563 deg about that centre, `ScissorB` the other way. Rams: base `PIV_Ram_L/R`, eye on A:
  x = 136.3 - 260 cos t, z = 110 + 260 sin t - 1.2, same y; `RamBarrel_*` turns about the base to look at the eye, `RamRod_*` keeps its eye end on the eye. Checked by mesh overlap at q 0 / 60 / 150 / 175 / 205 / 275.
- **Legs:** `StabLeg_FL/FR/RL/RR` straight down 30 cm (then on the ground). Lever `Lever_Stab` (about x through its PIV), hand `IK_Lever_Stab`, stand `IK_Stand_Stab`; stop `IK_Button_StabEStop`. Legs down BEFORE the lift, up after.
- **Into the body:** left side door `BoxDoorL` (hinge in front `PIV_BoxDoorL`, 100 deg), three steps `IK_Step_BoxDoorL_0..2` (41 / 71 / 101 cm, floor 150), rails `IK_Grab_BoxDoor_F/R`, `IK_Stand_BoxDoorL`, `IK_Box_In`. Only with q = 0. Crew ride up inside.
- **Lift panel** inside left of the front door: `Lever_Lift`, `Lever_Plat` (about y through their PIV), `IK_Lever_*`, `IK_Button_EStop`, stand `IK_BoxPanel_Stand`.
- **Platform:** `Platform` + `RailPlatform_L/R` + `GatePlatform` slide +x 0 .. 295 cm; **only at q >= 180** (6 cm over the cab's beacon). Deck `IK_Platform_Work` = 13.5 cm under the floor, so deck at the sill: q = sill - 136.5 (R1 3.87 m: 250.5; R2 3.49: 212.5).
  The rails are modelled lying in the cassette: up = about x through `PIV_RailPlatform_L` / `_R`, left one -90, right one +90 in Blender (right first, it lies on top). The gate lies inside the right rail: it goes with that rail, then opens about z
  through `PIV_GatePlatform` (about 90 across the end; it is 134 long). Hands `IK_Rail_L/R_Hand`, `IK_Handle_GatePlatform` are given standing. Touching: `IK_Platform_Bumper`. `RampFlap` about y through its PIV, forward-down 106 deg, after the front door's lower slats are up.
- **Roll-up doors:** `RollF_00..11` / `RollR_00..11` (00 = lowest, with the grips `IK_Handle_RollF_In/Out`, `RollR`): move all up together by d, hide a slat when its middle passes z 347 (`PIV_RollF/R`, inside the hood); fully open d = 190.
- **Tail lift:** arms `TailArms` about y through `PIV_TailArms` (length 90, modelled at +47.17 deg = floor; ground -53.66); `TailPlatform` stands up, its hinge `PIV_TailPlatform` travels with the arms' tip and it swings back 90 to lie level. Opening edge `IK_Handle_TailPlatform`, buttons `IK_Button_TailUp/Down`
  (right rear, `IK_Tail_Control_Stand`), `IK_Tail_Floor`, `IK_Tail_Stand`. It goes up with the body: fold it up before the lift.
- **Trolleys and boxes** are NOT in the truck: `stock` = 18 `Trolley` + 12 `GalleyBox` places (floor points with Blender yaw; they ride with the body). The trolley is open at both ends: two `TrolleyDoor`s, red + green pedal at each end, four `TrolleyCastor`s, places / hands / angles in `Art/CateringKit/sizes.json`
  (door 175 deg, pedal 14 deg, castor trail 18 mm). Lengthwise in the body, two abreast each side, aisle about 1.05 m. Rack of three shelves right rear. Straps `IK_Strap_*`. They may glow; the truck never.
- **Name:** `NamePanel_L/R` (360 x 62, `IK_Name_L/R`, ride with the body), `NamePanel_Front` (124 x 8.5), `TailPlatform_NamePanel_Rear` (110 x 26, `IK_Name_Rear`). Livery paints `CT_Livery_Body_Paint`, `CT_Livery_Main_Paint`.
- **At the A320** (measured on Art/A320/A320.glb, door drawings on its skin): R1 middle 0.30 m AHEAD of the nose wheel, 1.02 wide, sill 3.87, skin 2.0 m out; R2 middle 24.77 m behind, sill 3.49, skin 1.57 m out and turned about 11 deg (the aircraft's tail narrows).
  The bumper is 531.3 cm ahead of the origin with the platform out: origin 7.34 m right at R1, 6.88 m at R2 (turn it by the 11 deg), nose to the aircraft; the cab stays 0.7 m off. R2: tailplane root starts 27.8 m behind (1.2 m clear). The model's nose stands high (real sills 3.4): measure again in the game.
  `Turnaround.cpp` has `cat1` (R1, 4 trolleys) then `cat2` (R2, 7): one truck drives from one to the other.
- **Parking place (chosen, not drawn yet):** middle (-253.5, 146.0), facing north, box x -255.45..-251.55, y 140.5..151.5, beside the refueller (3.2 m between, with mirrors), 6.4 m off stand 9's line, 3 m off the van's way (x -247.2). Same `HomeRoad` 25: past it on the service road, backed
  round (the arc lies 6.7 m further from the tower road than the refueller's), 18 m straight back. Worked out on paper, not driven; nobody else has that place by 11-24.
- **Not there:** no truck, hydraulic, roller door or trolley sound checked for; nothing run in the game. The cab's aerial is left off (platform).

## Catering high-loader, part B as built (to-do 212, 2026-11-24, compiled, NOT run)
`Private/GSECater.cpp`, `Public/GSECater.h` (its parts, trolleys and work), one table line in `GSEService.cpp` (task `cat1`, `bCater`), hooks in `GSE*`, `ServiceDrive`, `StaffPeople`, `TugStaff`, `Turnaround`.
- **Parking box** (-253.5, 146) facing north, drawn by Airfield; the backed arc by `HomeRoad` swept on paper: inside the apron edge (0.35 m at its front), 2.8 m off the refueller's box, 2.0 m off stand 9's line.
- **At the stand:** down the lane 20.43 m right (the middle between two wingtips: 2.2 / 1.7 m off them, never under a wing), one bend, square on to R1; then back up the lane and on to R2 (turned 11 deg). Dock and sill are taken from the
  aircraft as it stands (R1 7.34 m, R2 6.81 m right; bumper 3 cm off the skin; sill clamped 3.30 - 4.05 m over the truck's ground). Swept: refueller 1.15 m, engine 2.3, tailplane 1.15 - 2.0, parked belt loader 2.85.
- **One on the right-hand lane at a time** (`SvcSideBusy`): the refueller, the catering truck; trains and belt loader leaving wait for it (`CaterMoving`). **A train stands where the truck stands at R2:** the truck waits at R1 until the train is gone,
  trains and the belt loader wait while it is at R2 (`CaterRear`, `CaterRearFree`); the flight says so.
- **Work, in stages** (one of the two works, the other waits): legs down, side door, three steps, up inside, (last passenger off), lift lever held, roll-up door, platform lever held (only from 180 cm), flap, right then left rail, a knock, 4 (R1) / 7 (R2)
  trolleys one trip at a time - pedal, both hands on the handle, out of their row, over the flap to the sill; an empty one back into the row - and all back; legs up; R2; home. The used truck is restocked after 30 s shut in its box.
- **Aircraft doors:** one mesh, no moving door, no cabin (to-do 209): at the sill person and trolley are hidden 14 s (logged), as the cleaners.
- **Plan tasks:** `cat1` asks 8 min ahead and is done when R1 is, `cat2` when R2 is; boarding waits for `cat2` as before. No cost changed (the catering already booked stays the one cost).
- **People:** hired `catering` (driver + loader, `b3D` true); fewer than two hired, other airlines, stands over 36 m: data with its time. One vanished: the other goes on alone and may drive; the last one: a relief.
- **Yours:** E at both cab doors and the side door; the driver's seat not while its crew are at work. No glow.
- **Not there:** truck, hydraulic, roller door, trolley sounds; castors do not swivel; the gate stays folded in the right rail (the fuselage closes the end); tail lift, rear roll-up door and galley boxes are not worked; the player cannot work the lift.
- **Not checked:** everything in the game - hand reach to the outer rows and the rails, the signs of the levers, flap and rams, the drive between the wingtips.

## Potable water truck, part A as built (to-do 212, 2026-11-24): model, blueprint, parking place - no code yet
Model `Art/WaterTruck` (make_watertruck.py) on `Tools/small_truck.py` = the small chassis and cab it shares with the toilet truck (own cab skin; materials, seat, mudguard from `truck_cab.py`), blueprint
`docs/Blueprints/Apron/WaterTruck.*` (`Tools/make_smalltrucks_blueprint.py`), riders `Data/watertruck-riders.json`. 5.785 x 2.00 (2.51 over the mirrors) x 2.52 m with the beacon; x -287.6 .. 290.9, axles +172 / -128,
wheelbase 300, tyre radius 38.3. Every point: `Art/WaterTruck/watertruck-parts.json` (`points_cm`: root, Unreal cm, y right; `hose`, `a320`).
**What part B (driving, crew, IK) must know**
- **Place:** `ABabylonModel::Place("WaterTruck")`. Wheels FL FR RL RR, twin `Tyre_RL` + `Tyre_RL_In` (`Rim_RL` likewise); steering wheel, pedals, wipers, doors (hinge in front, 68), seats (2), names as the refueller.
  **One** step: `IK_Step_DoorDriver` = `_Low` (44 cm), then the floor (82). HalfL 291, HalfW 101 (126 with mirrors), TurnR about 480 (38 deg is clear). Beacon 252 cm: it fits under the tail (belly 2.85 m and more there), never under the engines.
- **Work platform** (fixed, floor 100): steps left `IK_Step_Platform_0/1` (37 / 70), hands `IK_Grab_Platform_F/R`, gate `GatePlatform` (about z through its PIV, 80 deg inwards = Blender -80), `IK_Handle_GatePlatform`, `IK_Platform_In`, `IK_PanelStand`, `IK_ReelStand`, `IK_Platform_Work`; rails `IK_Rail_Back/Right`.
- **Coupling** = one part `Coupling` (PIV at its middle, held mouth up in the blue cup of `CouplingHolder`; grip `IK_Coupling_Hand`, twist ring `IK_Coupling_Ring`, lever `IK_Coupling_Lever`, hose at `IK_Coupling_Hose`, mouth `IK_Coupling_Mouth`). Hose 28 mm, 13.8 m on `HoseReel` (about y through `PIV_HoseReel`;
  turns `HoseTurn_HoseReel_00..13`, the outer layer is 07..13: hide from 13 down); it leaves at `IK_HoseOut`; `HoseTail` is the stowed piece (hide it, draw the hose out). Reel-in button `IK_Button_Rewind`.
- **Panel:** `IK_Button_PumpOn / PumpOff / Light / EStop`, `Lever_Valve` (about y), `IK_Panel_Screen`, gloves `IK_GloveBox`. **Fill point** (left side, hinge in front): `PanelDoorL` 110 deg, `IK_FillCoupling`, `Lever_Fill` (about x).
- **Own chocks** `Chock_0/1` in the right tray (`IK_Chock_*`, `IK_Stand_Chocks`, down at `IK_ChockPlace_0/1`).
- **Name:** `NamePanel_L/R` (156 x 30, `IK_Name_L/R`), `NamePanel_Front` (110 x 8.5), `NamePanel_Rear` (106 x 20, `IK_NamePanel_Rear`). Livery paints `WT_Livery_Body_Paint`, `WT_Livery_Main_Paint` (blue).
- **At the A320:** water door 171AL, 31.3 m behind the nose, 0.3 m LEFT of the middle, 2.6 m up (Airbus AC 5-4-9); on our model 26.2 m behind the nose wheel, belly 2.93 m (it stands 0.33 high). Suggested stand: behind it, nose to the tail, the truck's middle 1.2 m left, rear bar 26.4 m behind the nose wheel
  (truck 26.4 .. 32.2 behind; the tail is 3.1 m and more above it there), come and go from behind-left. The worker stands at the platform's left side and reaches 1.9 m above its floor, 0.6 m out. `Turnaround.cpp` has the task `water`.
- **Hygiene (owner):** water works on the LEFT and parks on the WEST side, toilet works on the RIGHT and parks on the EAST side; hoses, couplings and crews never mix.
- **Parking place (chosen, not drawn yet):** middle (-256.8, 117.0), facing north, box x -258.2..-255.4, y 113.5..120.5. The shared `SvcDriveHome` loop (TurnR 480) comes down x -247.2 (the van's own way in), round at y 132..127, straight back; 1.6 m to the catering box's end (y 140.5),
  18 m north of the van's box. B checks the van's way out (straight north on x -259.6 would pass 0.2 m beside this box) and moves the box 1 m east if it needs it. Worked out on paper, not driven.
- **Not there:** no electric small truck, pump or reel sound checked for; no free photo of a small water truck found (the body follows lavatory trucks' photos and makers' figures); nothing run in the game.

## Toilet truck, part A as built (to-do 212, 2026-11-24): model, blueprint, parking place - no code yet
Model `Art/ToiletTruck` (make_toilettruck.py) on the same `Tools/small_truck.py`; blueprint `docs/Blueprints/Apron/ToiletTruck.*`, riders `Data/toilettruck-riders.json`. Size, wheels, cab, step, doors, chocks, TurnR as the water truck (see there); orange band. Points: `Art/ToiletTruck/toilettruck-parts.json` (`waste_hose`, `rinse_hose`, `lift`, `a320`).
**What part B must know**
- **Place:** `ABabylonModel::Place("ToiletTruck")`.
- **Lift:** everything whose name starts with a prefix of `lift.moves` (`PlatformLift`, `LiftRod`, `GatePlatform`, `Lever_Platform`, `NamePanel_Rear`) goes straight up 0 .. 95 cm (floor 62 .. 157); the points IK_Platform_*, IK_Rail_*, IK_Grab_Platform_*, IK_Lever_Platform, IK_Button_PlatEStop, IK_Handle_GatePlatform, IK_Name_Rear ride too.
  `MastParts` stay. Checked by mesh overlap at 0 / 30 / 60 / 95. At our A320 raise it 73 cm (floor 135), at the real height 40. Down before the truck drives.
- **On to it:** step `IK_Step_Platform_0` (35), gate on the left `GatePlatform` (about z through its PIV, 80 deg inwards = Blender -80), `IK_Platform_In`, `IK_Platform_Hose` (beside the waste coupling), `IK_Platform_RinseStand`, `IK_Platform_Work`. Lever `Lever_Platform` (about y), `IK_Button_PlatEStop`; second lever at the mast `Lever_Lower` (about x, `IK_Stand_Lower`).
- **Waste hose** 4 in (11 cm outside, 4.6 m; 2.7 m straight from its inlet to the panel): `WasteHose` lies in its rack, path and length in `waste_hose`; fixed end `IK_WasteHose_In`. Coupling `WasteCoupling` (PIV, hands `IK_WasteCoupling_Hand_L/R`, cam lever joined to it, `IK_WasteCoupling_Mouth` / `_Hose`), cap `WasteCap` (off first, `IK_WasteCap`). Hide `WasteHose` and draw the hose when it is out.
  `SplashTray` (about y through its PIV, Blender -85 = hangs down) is under the mouth: down before the coupling leaves, up again after. Valve lever `Lever_Vent` on the tank panel (left, `IK_Stand_TankPanel`), emptying valve behind `Lever_Dump` (depot only).
- **Rinse hose** 32 mm, 11.3 m: `RinseReel` (about y, `PIV_RinseReel`, turns `HoseTurn_RinseReel_00..14`), out at `IK_RinseOut`, `RinseTail` stowed, coupling `RinseCoupling` (hand, ring, lever, mouth, hose as on the water truck). Buttons `IK_Button_RinsePump / RinseStop / ReelIn`.
- **Name:** `NamePanel_L/R` (160 x 28), `NamePanel_Front`, `NamePanel_Rear` (96 x 20, rides with the lift). Livery `TT_Livery_Body_Paint`, `TT_Livery_Main_Paint`.
- **At the A320:** waste door 172AR, 31.3 m behind the nose, 0.8 m RIGHT, 2.8 m up, drain 4 in + rinse 1 in (Airbus AC 5-4-10); on our model 26.2 m behind the nose wheel, belly 3.13 m. Suggested: behind it, nose to the tail, the truck's middle 1.5 m right, rear bar 26.4 m behind the nose wheel, from behind-right.
  The panel is then 0.7 m to the RIGHT of the truck's own middle; with the water truck at 1.2 left 0.2 m stays between the mirrors, so better one after the other. The catering truck at R2 stands 23.4 .. 26.1 m behind (mirrors to about 26.3): wait for `cat2` to leave. `Turnaround.cpp` task `toilet`, vehicle `toilettruck`. Gloves, visor, apron for the worker are not modelled.
- **Parking place (chosen, not drawn yet):** the EAST end, middle (554.6, 110.0), facing north, box x 553.2..556.0, y 106.5..113.5: about 5 m off stand 16's line (about x 548.3), loop in at x 564.2 (apron edge 570). Nothing is drawn or parked there (looked through airfield.json and the GSE sources). Worked out on paper.
- **Not there:** no lift, pump or vacuum sound checked for; nothing run in the game.

## Water truck and toilet truck, part B as built (to-do 212, 2026-11-24, compiled, NOT run)
`Private/GSEWater.cpp`, `Public/GSEWater.h` (both trucks), two table lines in `GSEService.cpp` (tasks `water`, `toilet`, field `Wet` 1 / 2), hooks in `GSE*`, `ServiceDrive`, `StaffPeople`, `TugStaff`, `Turnaround`.
- **Boxes** (drawn by Airfield, on paper only): water (-256.4, 117), 0.4 m east of part A's place: 0.7 m mirror to mirror off the van's straight way out, 0.4 m inside stand 9's line on its loop, 1.6 m to the catering box. Toilet (554.6, 110) as chosen.
- **At the stand:** they BACK in: behind the tail, a U-turn of two 4.8 m circles beside the line (y 37 - 46 behind the nose wheel), straight back; out straight forward. Water 0.60 m left, middle 28.60 m behind; toilet 0.85 m right, 28.32 m
  (changed from part A's 1.2 / 1.5: the panel is now over the platform where he can reach it). The panel points come from the aircraft as it stands (at most 22 cm off the place, else logged). The A320 has no modelled panels.
- **Work, in stages** (a relief goes on from the last finished): own chocks; water: steps and gate, coupling off its cup, on the panel with both hands, valve, pump, 240 s (200 l), back, reel button; toilet: tray down, cap off, rinse coupling hung on the rail, waste coupling out, lift by the held lever
  (73 cm), both on, down, drain lever 240 s, rinse 120 s, up again, all back. Hoses: `UCableComponent` without collision; reels and their turns follow.
- **Who waits for whom** (claimed when leaving the box, so no two wait at the stand): water or toilet, one at a time (`WetAt`); the toilet truck waits once the catering truck has its first trolley in at R1 until it has left R2, before that the catering truck waits at R1 for it. Given up: in its box after 40 min
  or when the aircraft is gone (logged, home). **Catering against trains at R2:** a train or belt loader already on its way (from any distance, new) goes first, later ones wait in `TrainApron` / `LoaderApron` while the truck is at R2; none of them waits for a truck at R1, so there is no ring; new: after 20 min at R1 the truck gives up R2 and
  goes home (`cat2` ends, logged); a train too late for its flight now turns back even while the truck is at R2. The flight itself waits 45 min at most, as before.
- **Plan tasks** `water` and `toilet` ask once the aircraft is chocked; they end when the hoses are stowed; the flight waits with the reason. People: role `water` (`b3D` true), one driver each (`EStaffDuty::WaterDriver`); fewer than two hired, other airlines, stands over 36 m: data with its time. Costs unchanged.
- **Yours:** E at both cab doors; the driver's seat not while the driver is at work; the fill point's door by E on the water truck. No glow.
- **Not there:** gloves, visor, apron (no garment); pump, lift, reel, vacuum sounds; the fill and dump work at a depot (30 s shut in its box instead); the mast's lower lever is not used; the cables may touch the truck.
- **Not checked:** everything in the game - reaches (coupling 20 cm over the floor, rinse coupling from the platform), lever turn signs, the walk under the tail, the U-turn beside a leaving cleaning van, the wipers' upper place (worked out), the single step of the cab (the rear handle is out of reach: left out).

## Passenger stairs, part A as built (to-do 212, 2026-11-24): model, blueprint, parking place - no code yet
Model `Art/PassengerStairs` (make_passengerstairs.py, own textures make_textures.py), blueprint `docs/Blueprints/Apron/PassengerStairs.*` (`Tools/make_passengerstairs_blueprint.py` - its Blender half drives every moving part: the reference
for part B), riders `Data/passengerstairs-riders.json`, every point `Art/PassengerStairs/passengerstairs-parts.json` (`points_cm`, `stairs`). 5.97 x 2.00 (2.47 over the mirrors) x 3.43 m; x -298.4 .. 299.0, axles +90 / -145, wheelbase 235,
tyre radius 32, HalfW 101 (124 mirrors), HalfL 299, TurnR about 450 (35 deg is clear), the front corner sweeps 7.1 m. Aircraft's side = the front (+x), the foot of the stairs = the back.
**What part B (driving, crew, IK) must know**
- **Place:** `ABabylonModel::Place("PassengerStairs")`. Wheels FL FR RL RR (single), steering wheel, pedals, wipers, doors (hinge in front, 68 deg), seats (2), names as the water truck. **One** step `IK_Step_DoorDriver` = `_Low` (27 cm), floor 48. Beacon 2.15 m; the platform rails are the top (3.43 m down).
- **Stair height:** n = treads up, 0 .. 10 (any fraction). Everything of the upper flight moves by n x (28, 0, 19) cm along one slope of 34.16 deg: `StairUp` (treads, plates, rails, platform, bumper), `StepLights_Up`, `GateSlide_L/R`, `NamePanel_Plat_L/R` and their points
  (`IK_TreadUp_*`, `IK_Rail_Up_*`, `IK_Rail_Plat_*`, `IK_Handle_Gate_*`, `IK_Stand_Gate_*`, `IK_Plat*`, `IK_LiftTop_*`, `IK_Name_Plat_*`). Platform = 232 + 19 n: **3.46 m n = 6 (L2), 3.84 m n = 8 (L1)** = whole treads, 3 cm under our A320's sills; real 3.4 m: n = 5.5.
- **Folding treads:** `TreadLow_02` .. `_10` (about y through `PIV_TreadLow_*`, modelled folded): open = +34.16 deg about Blender y (nosing UP), folded while `k > 1 + floor(n)`; 0 and 1 are fixed. Let them open over the last / first 3 cm of travel.
- **Lift:** `Lift_L/R_0..3` = 4-stage cylinders from `PIV_Lift_*` (box) to `IK_LiftTop_*`: turn all four to the new line, stage i out by i/3 of the lengthening (1.85 -> 5.2 m).
- **Jacks** `Stab_FL/FR/RL/RR` down 14.1 cm: first thing at the stand, up last; nobody on the stairs before. **Gates** `GateSlide_L/R` forward: 10.8 cm reaches the bumper's plane, up to 40 where the skin runs away (L2 is turned 11 deg); opened by hand at `IK_Handle_Gate_*` from `IK_Stand_Gate_*`.
- **Cab levers** `Lever_StairLever` (yellow, up / down), `Lever_LegLever` (blue), `Lever_GearSelect` (PIVs, tip about 20 deg), `IK_CabEStop`, `Needle_Speed` / `Needle_Battery` (about x through their PIV; the dials run over 270 deg, clockwise for the driver, 0-30 km/h and 0-100 %; modelled at 0 km/h and 72 %), `IK_Screen_Stair` (run-time text over the drawn screen). Platform buttons `IK_Plat_Btn0/1`, stops `IK_PlatEStop`, `IK_GroundEStop`.
- **Walking:** treads are real solid plates (rise 19, going 28, clear 127.7 wide); lower nosing line z = 19.8 + (x + 275) x 0.67857 cm, upper = the same + 3.2 (moved by n). Feet `IK_TreadLow_00..10` (visible while k <= floor(n) + 1), `IK_TreadUp_00..09`, `IK_Plat_Nose/Mid/Front/Agent`, on the ground `IK_Foot` (55 cm behind).
  The step onto the upper flight is 3 .. 22 cm, never more than a lower tread + 3. **Hands:** rails at 98.5 cm over the nosings, lower at |y| 72.2, upper at 65.5; both run past each other for at least 45 cm, so the hand changes tube without letting go; `IK_Rail_Low/Up_L/R_0..5`.
- **Names:** `NamePanel_L/R` (96 x 20), `NamePanel_Plat_L/R` (76 x 28), `NamePanel_Front` (110 x 11). Livery paints `PS_Livery_Body_Paint`, `PS_Livery_Main_Paint` (teal). Lamps: `LowBeam/HighBeam/IndicatorF_L/R_Lens` are the emitters in real reflectors behind a clear cover, rear `TailBrake/IndicatorR/Reverse_L/R_Lens`, `RearFog_Lens`, `BeaconLens`, `SideMarker_*_Lens`; `StepLights_Low/Up` glow by material (no real light).
- **At the A320** (sills measured for the catering truck): L1 middle 0.30 m ahead of the nose wheel, skin 2.0 m out: origin **6.19 m left**; L2 24.77 m behind, skin 1.57 m out, turned 11 deg: origin **5.20 m left**. Nose to the aircraft, bumper 1.95 + 0.28 n m ahead of the origin (the cab's front stays 1.20 / 0.64 m off). In low (n = 0), raise, then the last 30 cm.
  Stands without a jetway: 10, 12, 5 - 8; both doors there, with a jetway only L2. One vehicle is in the plan: two are needed for both doors (a second place: 6 m further north is too near the road; B decides).
- **Parking place (chosen, not drawn yet):** the EAST end, middle **(557.9, 140.0)**, facing north, box x 556.6..559.2, y 136.8..143.2; 0.7 m mirror to mirror off the toilet truck's way out (x 554.6), clear of its way in (564.2); loop in at x 566.9, round at y 155..148, swept 0.5 m inside the apron edge (570). Nothing is drawn or parked there. On paper.
- **Not there:** canopy; sounds (electric drive, hydraulic, jacks) not checked for; nothing run in the game. The paint's orange peel and the lens pillows are our own normal maps; the lamps' clear covers need the game's glass material.

## Passenger stairs, part B as built (to-do 212, 2026-11-24, compiled, NOT run)
- **Code:** `GSEStairs.cpp/.h`, table lines in `GSEService.cpp` (`bStairs`; `bRoof` = the model `PassengerStairsRoof`, its line and box appear only when `/Game/Babylon/PassengerStairsRoof/passengerstairsroof/StaticMeshes/StairUp` exists; same points file, same part names). Boxes: open (557.9, 140), roofed (551.0, 140), the toilet truck's way out (554.6) between them - on paper. Rain or snow: the roofed one first; dry: the open one.
- **When:** only stands with `jetway` false and not cargo (`SvcFor`); a gate with a jetway never. There is no "jetway out of order" state in the game, so no fallback for one. Remote stands R0-R7 work as soon as they are in `airfield.json` (one `x` a stand: `StandGeo`).
- **People:** role "ground" (Ground crew member), duties `StairsDriver` + `StairsHelper`, task `Stairs`; relief = the ordinary ground relief. Nobody free: the flight waits, reason shown.
- **Work:** asked at the "bridge" task (and before boarding); down the left lane (20.43 m), stop 1.5 m short, helper out, chocks in + nothing moving, creep in, jacks by the blue lever, up by the yellow one, the helper up the treads opens the gates (then stands at `IK_Plat_Agent`): ready. "doors" sends them away: gates, helper down, stairs, jacks, back out. "bridge" waits at most 30 min for them, "doors" / off-blocks until they have left; patience 45 min (standing open does not count). Interlocks: no raising without jacks, none with gates out, none with anybody on it, no driving unless stowed.
- **The sill:** `Data/aircraft-doors.json` (A320 L1 / L2 + the model's bounds when measured); the game measures the bounds of the model standing there and moves the doors by the ratio per axis - a rescaled A320 needs no edit.
- **API for walkers:** `AGSE::StairsReady(StandX, Door, Way)` (foot, treads, platform, door, direction), `StairsPose(Ti, up, K, PH, P)` over `StairsSeconds(Ti)` (feet on the real treads, right hand on the rail, keep right so two directions pass), `StairsEnter(+1 / -1)`. Only the helper walks them today: PaxFlow has no way over the apron yet (walkers of a stand without a jetway still end at the gate), no cabin.
- **Two vehicles:** then the rear left door gets one too (never before a waiting front door; the flight waits for the front one only to arrive, for both to leave). With one: front only.
- **You:** doors, seats, drive as the others; E at the ground panel (right side, `IK_Stand_GroundEStop`): legs + up to the aircraft in front / down again. On foot: solid ramps (34.16 deg) that follow the flights, rails, platform; its front shut until the gates are out.
- **Missing:** passengers and cabin crew walking them, levers worked by you from the seat, the run-time screen text, battery needle, hydraulic / jack sounds, tread lights on a switch.

## Passenger stairs, roofed version as built (to-do 212, 2026-11-24): model, blueprint, imported - not run
- **Model** `Art/PassengerStairsRoof` (`make_passengerstairsroof.py` runs the open one's script with `ROOF`; the roof alone is `roof_parts.py`), blueprint `docs/Blueprints/Apron/PassengerStairsRoof.*` (`Tools/make_passengerstairs_blueprint.py roof`). Same part names and the same points (the script stops if they differ: the game reads `passengerstairs-riders.json` for both), no code touched.
- **Roof:** 8 hoops (30 mm, on 12 x 40 straps bolted to the side plates outside the hand rails) a flight, smoked polycarbonate 4 mm (`PS_SmokedRoof_Glass`: the game's vehicle glass), screwed aluminium strips, gutters, rubber lips. The upper roof runs inside the lower one. Hood over the platform on its side walls + visor, open to the aircraft; LED strips are in `StepLights_Up / _Low`.
- **Parts:** frame in `StairUp` / `StairLow`, panes `StairUp_Glass` / `StairLow_Glass` (own parts, so the flights keep Nanite; the name moves them with the flight).
- **Numbers:** clear 2.05 m or more over every nosing and the platform across 1.2 m (2.24 in the middle); roofs 22 mm apart at the nearest over the whole range, overlap 0.48 m at 4.22. Hood's side walls end 48 cm behind the bumper, the visor 12 cm (underside 2.12 over the platform, over the door's top). 5.97 x 2.00 (2.47 mirrors) x **4.60 m when low**: not checked against what it drives under (jetways, pier). Highest 6.5 m.
- **After every import:** `Tools/share_model_materials.py PassengerStairsRoof PassengerStairs` (its meshes use the open one's materials, its 370 MB of copies go; the open one first).
- **Both:** the front bumper's and the gates' stripes are thin plates with plain sides (no yellow shreds on the edge).

## De-icing truck, part A as built (to-do 212, 2026-11-24): model, blueprint, parking place - no code yet
Model `Art/Deicer` (make_deicer.py + deicer_checks.py = every sweep and the pose matrices, own textures make_textures.py), blueprint `docs/Blueprints/Apron/Deicer.*` (`Tools/make_deicer_blueprint.py`, also the reach search),
riders `Data/deicer-riders.json`, every point `Art/Deicer/deicer-parts.json` (`points_cm`, `boom`, `chain`, `cabin`, `a320_reach`). 9.95 x 2.40 (2.92 over the mirrors) x 3.40 m; x -494.7 .. 500.3, axles +350 / -155, wheelbase 505, tyre radius 48, twin rear (`Tyre_RL_In`).
**What part B must know**
- **Place:** `ABabylonModel::Place("Deicer")`. Wheels, steering wheel, pedals, wipers, doors (hinge in front, 68 deg), seats (2) and names as the refueller; HalfL 503, HalfW 121 (146 mirrors), steer 38 deg clear, TurnR about 680. Cab floor 110, two steps a side (`IK_Step_Door*_Low` 47, `IK_Step_Door*` 80).
  `Needle_Speed` (0-100 km/h, at 0) / `Needle_Fuel` (modelled at 72 %), dials 270 deg; `IK_Screen_Dash`, `Lever_GearSelect`, `Lever_PtoLever`.
- **Superstructure (stowed = pointing BACK over the tanks, `pose()` in deicer_checks.py is the reference):** slew about z through `PIV_Slew` (215, 0): `Tur`, `LiftBarrel`, `LiftRod` and all below. Lift 0 .. 60 deg about Blender +y through `PIV_BoomLift` (245, 0, 286): `BoomBase`; `BoomSec2` + half, `BoomSec3` + whole extension (0 .. 6 m, along the boom), `LiftBarrel` / `LiftRod`
  aimed `PIV_Lift` - `PIV_LiftEye` (1.07 -> 1.72 m, the eye turns with the boom). The cabin (`Cabin`, `Cabin_*`, `CabinDoor*`, `CabinWiper*`, `CabinLamp*`, `Joy_*`, `SprayPedal`, `Noz*`, `HoseNozzle`) moves by the tip's shift `PIV_LevelTip` and slews, never tilts. **Never below 15 deg of lift away from the rest; lift straight up 15 deg first, last move straight down.**
- **Hose chain:** `ChainLink_00..69` (own origins; base group, not the whole boom): pitch 9.5, half loop 10.5; with extension e (cm) the loop's x = 55 - e / 2, lower run from x -245 (z 315) to the loop, round, back on z 336 to x = -275 - e; place link i at path length 9.5 (i + 0.5) (pitch turns by -s / r in the loop). `HoseLift`, `HoseTip`, `HoseNozzle` = stowed slack pieces: hide, cable `IK_*_A` - `IK_*_B`.
- **Cabin:** up the rear left `IK_Step_Deck_0..2` (hands `IK_Grab_DeckSteps_*`), `IK_Deck_Door`, `CabinDoor` slides 56 cm towards the boom (`IK_Handle_CabinDoor_*`), sill `IK_CabinStep` 110, floor 107, `IK_Seat_CabinSeat` (looks outwards = back when stowed), `IK_Joy_L/R` (stick +-18 deg), `IK_Foot_Cabin_*`, `SprayPedal`, `IK_Cabin_Screen`, buttons, stop, `CabinWiper` (about x, -40 .. 60), four work lamps, beacon, horn. **Both people get in only while it is stowed.**
- **Nozzles:** `NozPan` + `NozTilt` about z (+-60), `NozTilt` about y (-25 .. 45 checked); spray from `IK_Nozzle_I` (right) / `IK_Nozzle_IV`, along Blender -x when stowed; nozzle 2.05 m ahead of and 1.69 m under the tip.
- **Pump panel** (`PanelDoorL`, hinge at the back, 110): `Valve_*`, `GaugeNeedle_*`, `IK_Button_*`, `CoupCap_W/I/IV` + `IK_FillCoupling_*`. **Hand hose** (`PanelDoorR`): `HoseReel`, `HoseTurn_HoseReel_*` 18.8 m, `HoseTail`, `HandNozzle` (`IK_HandNozzle_Hand/Hose/Mouth`), out at `IK_HoseOut`. `HeaterDoor` 110. Caps `FillCap_W/I/IV` (about y, 100). Sight fluid is fixed. `IK_ReverseHorn`.
- **At the A320 (searched on published sizes, not on our model):** every sample of wing, tailplane, fin and fuselage top is reached, nozzle 2 - 6 m off, cabin >= 1.9 m and boom >= 1.0 m clear. Right side stops (x aft of the nose, y right, heading): 3.2/6.8/0, 9.0/11.0/45, 13.2/17.2/62, 19.5/21.6/20, 25.0/17.0/-62, 24.3/10.5/-60, 29.0/9.6/-30, 33.5/10.0/0, 38.5/8.2/-40; the poses per stop are in
  `a320_reach`; left side mirrored. It needs 23 m beside the aircraft: B checks the neighbour stand (or sends the truck round ahead of / behind the tip) and drives the curve between the stops.
- **Parking place (chosen on paper, not drawn):** EAST end, middle **(561.5, 101.5)**, facing north, box x 559.8..563.2, y 96..107: east of the toilet truck's box, south of its loop; way out north on x 561.5 (0.9 m past the stairs' mirrors). No loop fits (apron edge 570): it backs in from the north. B checks it in `Apron()`.
- **Not there:** outriggers (the type has none), moving tank levels, sounds not checked for, spray / heater smoke; nothing run in the game.

## De-icing truck, part B as built (to-do 212, 2026-11-24, compiled, NOT run)
- **Code:** `GSEDeicer.cpp/.h`, table line in `GSEService.cpp` (`bDeicer`); box (561.5, 101.5), home: from the west on y 122.5 between the toilet truck's box and the stairs', round to north, straight back in. Role "ground", duties `DeicerDriver` + `DeicerOperator`, task `Deice`.
- **When:** `DeiceTick` from `Turnaround.cpp` for your own departures at the A320 stands with people hired, from 10 min before the doors: `DiWeather` (the report + APuddles): falling and +3 C or less, snow on the paving, freezing fog, frost (0 C or less and the dew point within 2.5). It goes in when "doors" is done (shut, jetway back); the flight waits (`SvcWaits`, at most 135 min in all). Holdover 20-60 min by what falls (x 0.6 under -14 C); over while it still stands: again, three rounds at most.
- **Way:** NOT the stops of `a320_reach` (no truck of 6.8 m turning circle drives between them): straight lanes, in forwards, out backwards: 20.43 m beside each wing (turret 25.5 and 13.5 m behind the nose), 12.6 m beside the tail (34, 28.5, 25.8). Left wing, tail left, tail right, right wing. Boom stowed before every move. Places and poses are solved at the stop (published A320 scaled by the bounds of the aircraft standing there; cabin 1.0 m, boom 0.75 m clear, spheres against jetway and buildings). Checked on paper with the same formulas: every place of wing, tailplane and fin reached, routes clear.
- **A lane not free:** another vehicle 15 min, the neighbour's wingtip 5 min, something fixed 30 s - then that lane is left out with the reason in the log.
- **Two-step:** type I at every place of a stop, then type IV while something falls. 110 / 45 l a minute, water mixed by the cold; tanks 2600 / 2400 / 2400 l, filled up in its box (`bUsed`) when low; no money (no service has a price yet).
- **You:** the driver's seat as the others; E at the rear steps: the spray cabin (parked, nobody at work): move keys lift / slew, Shift / Ctrl (triggers) out / in, left / right mouse (RB / LB) type I / IV where you look, Home (pad Y) or E: stowed; out only when stowed.
- **Missing:** the fuselage's top ahead of the wing (snow: not reached from these lanes), wing wetness, spray and pump sounds (only the belt loader's hydraulics), pump panel, valves, gauge needles, hand hose, heater door, dash needles, levers; the truck seen refilling.

## Ambulift, part A as built (to-do 212, 2026-11-24): model, wheelchair, blueprint, parking place
Models `Art/Ambulift` (make_ambulift.py + ambulift_body.py + ambulift_checks.py; `pose()` there moves every part and is the reference for B) and `Art/Wheelchair` (make_wheelchair.py), blueprint `docs/Blueprints/Apron/Ambulift.*`,
riders `Data/ambulift-riders.json`, `Data/wheelchair-riders.json`, all points and numbers `ambulift-parts.json` (`lift`, `platform`, `tail`, `moves_with_body`, `points_cm`). 9.38 x 2.40 (2.92 mirrors) x 3.58 m; x -434 .. 504, axles +230 / -220, wheelbase 450, tyre 48, single wheels; HalfL 504, HalfW 121 (146), steer 38 deg clear, TurnR about 620.
**What part B must know** (Blender metres / degrees; y left)
- **Place:** `ABabylonModel::Place("Ambulift")`. Cab, doors (68 deg), seats, wheel, pedals, wipers, needles and names as the de-icer, 60 cm lower: one step `IK_Step_Door*` (32 cm), floor 50, cab roof 2.14 m. Electric (battery boxes); no exhaust.
- **Body:** every part of `moves_with_body` (prefixes, minus `not`) + points straight up by q 0 .. 2.92 (floor 1.28 .. 4.20). `t = asin((0.12 + q) / 4.60)`; centre x 2.35 - 2.30 cos t, z .97 + (.12 + q) / 2; `ScissorA_` turns +(t - t0), `ScissorB_` the other way about Blender y; `RamBarrel_L/R` (base `PIV_Ram_*`) aim at the eye on A (`lift.ram`), `RamRod_*` end on it.
- **Legs** `StabLeg_FL/FR/RL/RR` down .30: before the lift, up after. Lever `Lever_Stab` (stand `IK_Stand_Stab`, left outside).
- **Front platform** about y through `PIV_Plat` (2.82, 1.25 + q): folded 0 .. 90 level, **only at q >= 1.02**; parts `Platform`, `Bridge`, `RailPlat_*`, `GateSlide_*`. `PlatRamL/R_Barrel` / `_Rod` aim `PIV_PlatRam_*` - `PIV_PlatRamEye_*` (the eye turns with it). Then rails: LEFT first 90 about x through `PIV_RailPlat_L` (with `GateSlide_L`), then right; stowing the other way round. Bridge +x 0 .. .50, gates +x 0 .. .40 (each past the bumper, `IK_Plat_Nose` 4.93). Deck = floor height, so q = sill - 1.28: L1 3.87 q 2.59, L2 3.49 q 2.21. Origin 4.96 m + gap from the skin; cab front 5.04 is under it: the cab's nose reaches 11 cm past the bumper, low under the fuselage's side (on paper the round skin is about 1.1 m further in at the cab's 2.14 m roof; B measures it in the game).
- **Doors** `DoorFrontL/R`, `DoorRearL/R` slide .56 in y outwards (their `_Glass` too). Buttons `Button_DoorFront`, `_DoorFrontOut`, `_DoorRearIn`, `_DoorRearOut`.
- **Tail lift:** `TailArms` about y through `PIV_TailArms`, 0 .. -82 deg (floor .. ground; see `tail`); `TailPlatform` (with `TailRail_*`, `TailFlap`, rear name panel) follows the arms' tip and opens -90 about y through `PIV_TailPlatform`; rails LEFT first, then right, 90 about x (`PIV_TailRail_*`); `TailFlap` +90 stop, -12 ramp. Only with q = 0; stand it up before lifting.
- **Inside:** `IK_Seat_BoxSeat0..4` (look right; `IK_Foot_BoxSeat*_L/R`, `BoxSeatBelt*_Tongue`), bays `IK_Bay_L0/L1/R0/R1` (wheelchair origin, facing forward; straps `Strap_<bay>_<rail><end>` with `IK_` / `PIV_`, `BeltBay<bay>_Tongue`, attendant `IK_Attend_<bay>`; wheelchair hooks `IK_Strap_FL` ..), `Stretcher` (`IK_Stretcher_*`, `PIV_Stretcher`), `IK_Attend_Front`, `IK_Box_*`, handrails `IK_BoxRail_*`.
- **Controls, each its own part + PIV (to-do 238):** cab `Button_CabHazard/CabBlue/CabStop/CabBeacon/CabWork` (`IK_Button_*`), `Button_Horn` (`IK_Horn`), `Lever_GearSelect` (`PIV_GearSelect`), `Lever_PtoLever` (`PIV_PtoLever` = lift power), `Lever_ParkBrake` (`PIV_ParkBrake`), pedals, wheel; legs `Lever_Stab`, `Button_StabEStop`; cabin front left `Lever_Lift`, `Lever_Plat`, `Lever_Bridge` (about x through PIV, +-20), `Button_EStop`, `Button_Light`, `Button_Blue`, `Button_Heater`, `Button_Work`, `IK_BoxPanel_Screen`, stand `IK_BoxPanel_Stand`; cabin rear right `Button_InTailUp/InTailDown/InTailFold/InFlap/InTailStop` (`IK_RearPanel_Stand`); outside rear right `Button_TailUp/Down/Fold/Stop` (`IK_Tail_Control_Stand`); by hand: gates `IK_Handle_Gate_*`, rails `IK_Rail_Hand_*`, bridge `IK_Handle_Bridge`, platform `IK_Handle_TailPlatform`. Buttons press 4 mm. No `PIV_` for the seat belts, only the tongues' `IK_`.
- **Lights:** `BlueFront_F0..7 / R0..7_Lens`, `BlueRear_*`, `BlueGrille_L/R0..1_Lens` (emitters in reflectors behind `*_Cover_Glass`; units 0-3 / 4-7 for left-right flashing), `BeaconLens`, head / tail / indicator lenses as the others, `BoxLight*_Lens` inside, `BoxWork*_Lens`, `BoxCorner*_Lens`, `BoxSideMark*_Lens`. Glass materials: `AL_Glass`, `AL_BlueCover_Glass` (the game's glass material needed).
- **Names:** `NamePanel_L/R` (280 x 30, ride up), `NamePanel_Front`, `TailPlatform_NamePanel_Rear` (90 x 22). Livery `AL_Livery_Body_Paint`, `AL_Livery_Main_Paint` (blue).
- **Wheelchair:** 1.00 x .65 x .93; `Wheel_L/R`, `Castor_*`, `CastorFork_*` (z), `Footrest_*` (z), `FootPlate_*` (x, up 90), `Brake_*` (y), `Belt_*`, `Seat`, `Frame`; `IK_Seat`, `IK_Push_L/R`, `IK_Pusher`, `IK_Arm_*`, `IK_Foot_*`. Footrest lines to the plates: a footrest swings only with its plate.
- **Parking place (on paper, not drawn):** EAST end, middle **(550.6, 92.0)**, facing north, box x 548.9..552.3, y 86.5..97.5: 2.6 m off stand 16's edge (546.3), south-west of the toilet truck's box (553.2; 1.1 m mirror to box on the way out), 7.5 m off the de-icer's. Way in as the de-icer's: from the west on y 113, round to north (ends y 120, its nose 125, under the roofed stairs' box 136.8), straight back 28 m.
- **Not there:** weather hood (the types seen have none), aisle chair, side door (crew ride the tail lift), sounds not checked for; nothing run in the game.

## Ambulift, part B as built (to-do 212, 2026-11-24, compiled, NOT run): crew, wheelchairs, blue lights (you: see Vehicle controls)
- **Code:** `GSEAmbulift.cpp` (parts, interlocks, buttons, blue lamps, the two wheelchairs), `GSEAmbuliftWork.cpp` (calls, passengers, work), `GSEAmbulift.h`; table line in `GSEService.cpp` (`bAmbu`), box (550.6, 92) drawn from it, home as the de-icer (from the west on y 113, round to north, straight back).
- **Who:** role "ground" (`b3D` is true already), duties `AmbuDriver` + `AmbuHelper`, task `Ambulift`; two are always needed. Other airlines / nobody hired: nothing comes, as before.
- **When:** `AGSE::AmbuPax(flight, day, pax)`: 20 % of flights have one, 5 % two, always the same for a flight of a day. Arrival: asked when the chocks are in; "deplane" is not done until they are off. Departure: asked 15 min before boarding, after `cat2`; "board" (so "doors") is not done until they are aboard and the body is down. Nobody free: waits, reason in the messages and in `SvcWaits`; at most 45 min at work / 60 min over the task.
- **R1 only:** catering and ambulift keep each other out (`CaterAtFront`, `AmbuAtFront`): the caterers stay out of the lane while an arriving flight's ambulift is manned or there; if they were first, deplaning is done without the wheelchairs: they stay seated, the ambulift's 45 min do not run while it waits, and boarding (so the doors) and the push wait until they are off. **R2 is not used** (a train and the belt loader stand there).
- **Way:** the caterers' lane and bend to R1 (`CaterIn` / `CaterDock`, reach 499 cm = 3 cm off the skin), backed out the same way. The sill from the aircraft standing there (CaterDock's own L/R1 3.87 m through its transform; `aircraft-doors.json` is not read for R1).
- **Work (stages in `AmbuStage`):** legs by the lever, tail deck by the buttons outside, its rails by hand, the driver up (helper presses), rear doors, then the panel inside; the helper pushes the chair; platform / bridge / lift levers, front door button, rails and gates by hand; everything through `Want`, `AmbuMay` decides.
- **Passengers:** one of `PickBuilt("passenger")`, sat by the crew rig (pelvis, feet on the plates, hands on the arms). The vehicle's OWN wheelchair fetches them: nearest ramp room (`UStaffPeople::RampNear`, the staff door at x0 + 5, taken whole with `RampTake`), they get in / out behind its shut door and only while you are not in the room. Way over the apron: `AmbuRoute` (60 cm grid, vehicles' outlines, what blocks a pawn), stops for people and driving vehicles. No such door in the terminal: the ambulift is not called.
- **Aircraft:** no moving door, no cabin: hidden at the sill 14 s, as the caterers.
- **Lights:** `GBlue` (`AmbuBlue`): on the way, back, and while the body is up (and `bBlue`, for the switch); double flash, halves alternating; material only, no real light. `BlueCover` glass: the game's vehicle glass tinted blue (`VehicleDirt.cpp`).
- **Missing:** belts, floor straps, the chair's brakes, footrests swung away, the stretcher, the box seats, sounds, wipers (no table line yet), dash needles; the gates move together; the aisle turn and the ramp room's small circle are not checked against what stands there.

## Vehicle controls (238): the general layer, built 2026-11-24 (compiled, NOT run), used by the ambulift
- `VehicleControls.h/.cpp` (AVehicleControls): look, prompt or the reason it can't, E / X (held: the motion runs; W / S or the left stick choose a lever's way), hand IK (walker `SetArm`, seat `AServiceDrive::SetReach`), only the lever / button glows, crew's `Job` keeps it, solid pieces that carry you, left open and unattended 2 min: stows itself.
**How to add the next vehicle's controls**
1. In its own file write `TSharedPtr<FVehTable> AGSE::<Vehicle>Controls()` (declare in `GSE.h` beside `AmbuControls`), add its line in `AGSE::CtlTable`. Pattern: the end of `GSEAmbulift.cpp`.
2. `Controls`: one line each - part, hand point (`Data/*-riders.json`), kind Push / Hold / Lever / Hand, label, the piece it rides on, the way it faces, motion with A..B (or a Switch), `bSeat` for the cab.
3. `Frame`: where each piece is now (the same maths as its parts). `Now / Want / May`: the crew's own state, wanted value and interlock; a text for every no. `Press`: its buttons. `Switch`: lights (`bSwHaz`, `bSwWork` ... on FTractor work for all), horn, stop.
4. `Solids`: boxes per piece with their condition, floors flush; `Aboard`: which floor your feet are on (then `YouOn` blocks driving; use `YouOn` / `YouAt` in May). `Stowed`, `Stow`.
5. `Worked`: called when you bring a motion to its end - call what its crew's job calls, so it counts for the turn-round. Refuse a job while it is not stowed (SvcTick, as the ambulift).
- Ambulift, worked: legs, body, front platform, bridge, its rails and gates, tail lift (both panels), tail rails, front and rear doors (in / out), stops, cabin / work / blue lights, hazard, beacon, horn (the electric tractor's `BTHorn`). Flap: by itself.
- No function yet, not faked: `Button_Heater`, `Button_InFlap`, `Lever_PtoLever`, `Lever_GearSelect`, `Lever_ParkBrake`, wipers and headlights (no control part), seat belts, straps, bridge handle, stretcher, box seats, the wheelchairs (so nothing of yours counts for the turn-round yet).

## Vehicle controls (238): fuel truck and water truck, built 2026-11-24 (compiled, NOT run)
- `AGSE::FuelControls()` (end of GSEFuel.cpp), `AGSE::WaterControls()` (end of GSEWater.cpp): they set only the wants, modes and flags the crew's jobs set, so limits and speeds are the crew's.
- New hooks in `FVehTable`: `Say` (empty: hidden), `MaySwitch` (why not, before the press), `Held / Leash / Drop` (a thing in your hand, its hose's length), `Climb` (the crew's own steps animation).
- Carried: nozzle, bonding clamp, chocks, coupling: E at its place takes it, E at the aircraft (or its place) puts it. One at a time; order: chocks, clamp, nozzle; back the other way.
- Fuel flows only with clamp, nozzle, left hose and pump levers, no stop pressed, dead man held. Water: coupling, valve, pump.
- Your litres come off the aircraft's own job; all back in place = job done if it got all, else a crew does the rest.
- Nobody drives while not everything is back (`FuelStowed / WaterStowed`, seats refuse); crews do not take your truck, nor an aircraft you work on (`YouServe`). Left alone it stows as the ambulift does.
- Standing on a crew's vehicle that waits for you: "waits: you are standing on it" (every vehicle with a table).
- Fuel truck, the rest (compiled, NOT run): both hoses are an `FSvcHose` (`F` the left, `F.Rt` the right); one nozzle on the aircraft at a time, each needs its own lever.
- Hose and cable you took or pulled stay out (`FSvcPay`) until wound in by hand at the reel (hold E); then nozzle/clamp in place = stowed.
- Dead man: take it off its hook, 10 m lead; squeeze = hold E looking at nothing (`HandSay/HandDo`); times out at 120 s until let go; crew re-squeeze at 110 s.
- Meter: start, stop, preset (asked amount, 500 to 10000, off), counter; ticket prints at stop or at the printer, take it, pocket it. Crew press preset, start, stop too.
- Defuel lever + start: takes back only what you pumped into that aircraft (aircraft have no fuel quantity). Tank 20,000 l, refilled as before by the box.
- Extinguishers: take, carry, put back. `FuelStowed`, `Drop`, `Stow`, `Leash` cover all of it.
- Not in the model, so not built: fill coupling and lever, charge flap, ticket button; manhole lids are merged with the tank fittings and there is no way up; no fuel depot exists. Button FLOW works the work lights.
- Fuel truck model pass (to-do 235, 2026-11-24, compiled, NOT run): photo paint/plastic/leather/rubber on every flat colour, pillow lenses, faceted reflector bowls; manhole lids own hinged groups (`ManholeLid0/1`, 110 deg), fixed rear ladder + landing (platform front rails end at the posts, 0.84 m opening, no chain); bottom-loading box rear right: `FillFlap` (100 deg, shuts only with the valve shut), `FillLever` (75 deg, only with the flap open), `Button_Ticket` prints (`FuSPrint`). WORK LAMP on the lamp button, FLOW at the dead man (the real flow control). Not built: climbing the ladder (crew or you), fill from a depot.
- Still open: gear selector, park brake, cab switches, glove box.
- Water truck, the rest (compiled, NOT run): hose pulled off by hand at its guide, wound in by the rewind button (hold E, `FSvcPay`); fill lever behind its door (turns about z, 70 deg outwards), tank 2500 l, filled in its box only, 30 s as its crew's.
- Pump buttons' prompts show litres given and tank (50 l/min, stops when empty); fill valve, coupling, pump and emergency stop lock each other; `WaterStowed` / `Stow` cover hose, valve, door.
- Body boxes measured on the GLB; the steps are solid treads and count as standing on it.
- Water truck, merged in the model, so not built: gauges, LCD, sinking buttons, fill cap, glove box, manholes, charge flap. FLOW on the fuel truck: wrong word on the work-light button (make_refueller.py 329), model job.
- Toilet truck (compiled, NOT run): `AGSE::ToiletControls()` + `YouToilet` (end of GSEWater.cpp). Order: chocks; rinse coupling on the rail; up, tray down, cap off (laid on the floor), waste coupling, gate shut, raise, waste on, rinse on; drain lever (240 s), rinse pump (120 s); back in reverse.
- Platform lever on the platform and at the mast (8 cm/s, the crew's height limit at the aircraft); not with the gate open, the stop pressed, you under it (crew too) or your head at the aircraft (`WetLiftHeld`).
- Tanks: rinse 550 l, waste 1500 l (168 + 40 l per aircraft). Emptying lever behind the mast, from the lowered platform, in its box only: 30 s, refills rinse too.
- A crew taking over drains and rinses only what you left (`J.Litres` 360 s); a lever worked with something in your hand: it goes to the left hand.
- Toilet truck, merged or not in the model, so not built: rinse fill cap, gauges, sinking buttons, coupling cam levers, charge flap, manhole; no work-light button, no lockers.
- Catering truck (compiled, NOT run): `AGSE::CaterControls()` + `YouCater` (end of GSECater.cpp). Order: stabilisers, body, front roll-up door, platform, flap, right then left rail, gate; back the other way round; side door, steps, rear door, tail lift, both stops.
- At an aircraft that waits for catering the body stops level with its sill (line traces stop body and platform at the fuselage). Nothing moves under a person (`CaterHeld`, `CaterUnder`).
- Trolleys: take by either end (brake off), push at up to 90 cm/s only where `CaterFree` has room; trigger at the sill hands the full one in (4 front / 7 rear, two in the cabin at once), the empty one comes out after 14 s, back to its place = one exchange (`J.CtYou`). The crew do only the rest (`CtTripsLeft`).
- `CaterStowed` keeps the seat shut; left alone open it puts itself back in the crew's order, loose trolleys straight to their places.
- Catering truck: own chocks (Chock_0/1 in ChockTray, left between drive-wheel fender and side box; IK Chock_0/1, ChockPlace_0/1, Stand_Chocks, Stand_ChockPlace) and two nesting cones (Cone_0/1 on ConeTray's post, right; IK Cone_0/1, ConePlace_0/1, Stand_Cones, Stand_ConePlace_0/1; PIV at each base) are wired to hand controls like the refueller's (GSECater.cpp: tray, hand, set out, yours; the crew's driver sets both chocks and both cones out before the legs go down and takes them back after they are up, walking round the back; you take and set each one by hand, the legs only go down with both chocks at the wheel, the top cone comes off the post first; not yet seen in a game run). Merged or not in the model, so not built: inside light, straps and nets, sinking tail-lift buttons; galley boxes and trolley doors have no function; trolleys not onto the tail lift; one arm on the handle.
- Cab controls, all eight service vehicles (compiled, NOT run): `CabControls.h/.cpp`; `CabAdd` adds the same seat lines to every table, shown where the model has the point. Codes above `ADPCab::First` go to `CabSay/CabMay/CabSwitch`.
- Keys: Space / A park brake, Page Up / Down or B + A gear, L / D-pad down beam, comma / full stop or B + D-pad indicators, F or B + D-pad down hazards, N / R3 beacon, H / L3 horn, J or B + R3 work lights, K or B + L3 wipers, U PTO.
- Park brake or neutral or PTO on: no drive. PTO (ambulift, de-icer) needs brake and neutral; legs, body, platform, tail, boom and spray need it from you. Getting out puts the brake on.
- Hired drivers: `CabTick` (brake, gear, beacon, lights back to normal); indicators as they steer (`Lamps`).
- Merged (hand goes there, nothing moves): gear and park brake of catering, fuel, water, toilet; van gear; stairs and de-icer park brake; stalks; horn hub. Levers that move: ambulift three, de-icer gear + PTO, stairs gear.
- No part (key only): van park brake; hazard, beacon, work-light, headlight switches (ambulift has three buttons). Merged, not built: sun visors, glove boxes, heater knobs, window switches.
- Lamp lights (2026-11-24, compiled, NOT run): `AGSE::BuildBeams` (GSE.cpp, called from `SpawnTractor`) gives every GSE vehicle (8 service vehicles, baggage tractors, belt loaders) real lights beside the lens glow, one per lamp group (kind, side, front/back): dipped beams (spot 36 deg, 3200 lm, 55 m), main beams (15 deg, 9000 lm, 160 m), reversing (spot back, 700 lm, 12 m), work floods (spot out and down 35 deg, 2000 lm; box interior a 3 m point), amber beacons and blue lights (point, 7.5 / 8.5 m, flashing with their lens). No shadows, draw distance 80-250 m. Switched in `AGSE::Lamps` from each group's lens value (`FTractor::Beams`). Tail, brake, marker, indicator: lens only. Not checked in a run: aim, brightness, light on bodywork, cost with many lit at night.
- Horn: `FTractor::SndHorn`. Baggage tractor `BTHorn`; belt loader and all 8 service vehicles `BLHorn` (the diesel horn, matching their BL motor/door/beep sounds). No per-kind horn asset exists; the pushback tug seat line keeps `BTHorn`.
- Passenger stairs, open and roofed (compiled, NOT run): `AGSE::StairsControls()`, `YouStairs`, `StairsHeld`, `StairsTake` (end of GSEStairs.cpp). Legs and stairs by the two cab levers (the stair lever's line tells how far the nearest door is and stops 3 cm under its sill), gates by their handles from the platform, three emergency stops (cab, ground, platform). Nothing moves with anybody on it, up stops before an obstacle, legs stop over a foot; the platform's front opens only at a door. E at the ground panel (old part B) is gone: the model has only a stop there.
- At a door (5 cm too far in to 40 cm short, 35 cm aside, 5 degrees) yours counts with the gates out level with the sill; it stays until the flight sends stairs away, off blocks waits for it, gone over 8 m = done. Left over 2 min and 40 m: its crew take over where it stands; no flight there: it stows itself.
- Own chocks and cones (to-do 238, both stairs, modelled, imported and on hand controls, compiled, NOT run): `Chock_0/1` in a `ChockTray` on the left side box's top (behind the lift foot), set before and behind the left FRONT wheel (`ChockPlace_0/1`; behind the drive wheel the mud flap is in the way); `Cone_0/1` nested over the post of a `ConeTray` on the front deck plate between the lower flight and the cab, reached over the right front fender; points `Chock_0/1`, `Stand_Chocks`, `Stand_ChockPlace`, `Cone_0/1`, `ConePlace_0/1`, `Stand_Cones`, `Stand_ConePlace_0/1`, pivots `PIV_Chock_0/1`, `PIV_Cone_0/1` (bottom middle). Hand controls (GSEStairs.cpp, like the catering truck): in the tray / in a crew hand / set out / in yours; 8 take/put buttons; the helper sets both chocks and both cones before the legs go down (round the back of the stairs) and stows them once the legs are up; the legs need both chocks; 30 m leash while you carry one, dropping puts it back in its tray; a set-out cone is a solid box for you. Not checked in the game: walk routes, hands on the grips, cone 0 at x +4 m under a fuselage; a job with no helper waits for the chocks (warning every 4 min).
- Not in the model, so not built: hand pump, lockers, side flaps, lower gate, canopy flaps, light switch, ground controls. Merged: the stop buttons (do not sink), platform buttons `IK_Plat_Btn0/1` (green, unlabelled: not used, levelling with you on it is forbidden).
- De-icing truck (compiled, NOT run): `AGSE::DeicerControls()`, `DeicerPanel`, `DeicerNear`, `DeicerShut`, `DeicerYou` (GSEDeicer.cpp, before `DeicerYours`). Side panel doors, heater door, four valves, tank caps, pump and heater buttons, lamps, gauges; hand hose (17 m) sprays type I; cabin lamps, wiper, horn, stop. The boom stays on the keys, your hands on both joysticks, which follow the keys; no one-key stow: you fly it into its rest.
- One stop circuit (panel, cabin): boom, spray, pump and heater stand still. Pump off, valve shut, power take-off off, empty tank: nothing comes, and it says why. Cold type I (under 60 C) does not count. Driving only with everything shut (`DeicerShut`).
- Your spray counts place by place (2.5 l type I; 1 l type IV while something falls); from 85 % with the aircraft's doors shut the flight is de-iced by `DeicerNote`, the crew's own code. Litres and share are our numbers.
- Its crew wait while you work there; after 2 min and 40 m it stows itself and they take it. They go on from where you stopped (places with enough fluid are skipped). Left in a lane it backs straight out, or drives straight on, up to 36 m, when that way is clear (`DeicerFree`).
- Merged (hand goes there, nothing moves): panel and cabin buttons, both stops. Missing: cab stop, outriggers, tank levels, cabin horn button. Coupling caps left shut (their turning axis not checked); the reel does not turn.
- Weather: no call in plain rain above 0 C, except rain on an aircraft on blocks for under 60 min (up to +10 C, dew point within 2.5). Frost below -10 C: no holdover, looked over again at departure. What lies on each aircraft is counted from its arrival (`OnIt`, rates ours, not saved: after loading taken from the snow on the ground). Holdover minutes NOT checked against FAA 2026-27.
- Icing weather: two-minute look-over as a task line before the doors (`icecheck`), the flight waits; nobody is seen doing it (no walk-round exists). Open: TugCrew.cpp:910 still also de-ices by timer.
- Belt loader by hand (to-do 238, GSELoaderYou.cpp): compiled, not run. You drive it; boom by the cab joystick (stops at the
  sill, says how far the bulk door is), belt forward / stop / back on both panels, cab belt switch, four stops (one circuit),
  work lamp. Boom only parked, nobody on or under it, no bag on the belt; no driving unless stowed and the belt off.
  Yours at the bulk door counts in LoaderAt and BusyAt; a crew go on after 2 min and 40 m, or when its train waits for it.
  Your hands (GSELoaderBags.cpp), compiled, not run: cart to belt foot, belt top to hold, and back for an arrival, also while
  its crew work (claims: SlotTaken, Stage, bBottomHeld); up the stopped belt on foot (BeltClimb); both hands (SetArmL).
  Bags wait at the top until somebody is up (HoldUp asked again every 5 s); LoaderWaits gives the flight its reason.
  Left: a second loader while you sit in the first, a hold to walk into, moving buttons (parts not bound).
- Baggage tractor by hand (to-do 238, GSETractorYou.cpp): compiled, not run. E at its door, 25 km/h (15 with a train), only when no
  crew has it; crews take another or wait with the reason (`TractorFree`, `CartFree`). Carts follow (`TrainDrag` stops the train when
  a cart would touch something); never backwards with carts, the GPU straight back only. Not off with a pin up, a bar unpinned, a curtain open.
- E at pin, drawbar, GPU bar, straps, hem: the crew's own movements (`HitchPinPose`, `CartBarPose`, `GpuBarPose`, `StrapPose`, `CurtainPose`).
  A cart is uncoupled only back at its place, the GPU only in its place at the stand. Two minutes left, 40 m away: a crew take over.
- Its bags (GSETractorBags.cpp), compiled, not run: E takes/lays a bag at the make-up carousel, cart, arrivals conveyor (`TrainBagDo`, switches
  60-64, also beside a crew's train; wrong flight said). Your train with one flight's bags is that flight's (`YouTrainFor`, `YStandX`): no second
  train, the flight waits with the reason (25 min at most); parked in its place and left 5 s, a crew unload it (`YouTrain`, `TrainJoin`).
- Left: with bags on to the stand or conveyor, empty home, from anywhere a way exists (`WayIn`, `WayTo`), else every minute again. Towed GPU
  and drawn carts stop too (`TowHit`). A loose cart is pushed back straight (`CartFetches`; within 2 m only).
- Next: a run; arriving bags from the belt loader's foot by hand onto your own train.
- Pushback tug by hand (to-do 238, TugYou.cpp): compiled, not run. A seat line in `AGSE::Tractors` (`TugIx`) per tug, same drive and cab.
  E at its door, crew's `ClimbFn`/`SeatFn`; 25 km/h, 7 near an aircraft, its tow bar stops at things too (`BarHit`). Only when no crew or
  flight has it (`YouFree`); the stand's flight waits with the reason (`YouHave`). Two minutes left, 40 m away: its driver drives it home.
- At the nose gear (distance, aside, turn shown) on foot: bar head, bypass pin, headset (`YouStep` 1-3, backwards to uncouple), only with the
  chocks in and the park brake on; the crew go on from the step you left (`CrewCouple`). Never driven with the bar on.
- Next: a run; the push itself (`YouAtWheel`, `YouHook`). Model lacks: wiper, horn button, indicator stalks, pin and headset parts, wheel/pedal pivots.
- The push by hand (TugYou.cpp `PushYou`, `YouDrive`, `YouTow`; `AGSE::TowHit`): compiled, not run. Coupled and there, the departure
  is yours (`Assign`): same waits, the reason at the wheel; dashes along the crew's path; done at 3 m, 10 degrees, park brake on; uncouple
  by hand (`YouUn` 1-4), clear to the side, then it taxies. Left 2 min: `YouTake` (the crew go on), off: `YouDrop`.
- Never waits for you for ever (compiled, not run): a hired handler is called for your push (`YouCrew`: power, chocks, headset; nobody free: the
  reason at the wheel, asked again); left half-uncoupled the crew go on from your step, a driver is asked again (`YouTake`); left off the line
  it is pulled forward onto it, else back to its nearest clear point, else straightened along it (`YouRejoin`, logged).
- Left: parts boxes of the A320 only; chocks cannot be taken off by hand.
- The ground power by hand (to-do 238, GpuYou.cpp; compiled, not run): doors, panel buttons, key, emergency stop, plug and cable; lines of the
  gate's tug (`TugControls`), the crew's states. The crew wait for you (`GpuQueue`), then do only what is left (`GpuPlan`, `Gpu*Now`); left 2 min
  or 40 m, or the plug laid down: a free one finishes (`GpuHelp`). Plug in only on blocks with the chocks in, pull only with the power off.
- Model lacks: working selector and lamp test, contactor lamps, light switches, a cable reel.
- 238 the cabin cleaning van by hand (`GSECleanYou.cpp`): doors by their handles, kit out of / into its places (vacuum and full bags by the crew's climb), put down on the apron, handed in at the aircraft's door, full bags carried down from it; left kit is fetched by a cleaner or by the crew before they drive. Compiled, not played.
- Not built: the cart by two (the prompt says it needs two). Rows stay the cleaners' (no cabin, 209).
- Model lacks: gear and park brake levers, light / hazard / beacon / work lamp / horn buttons, stalks, cart ramp, grab handle at the rear.

Fire truck worked by hand (238, 2026-11-24, compiled, NOT run): Private/FireTruckYou.cpp. From the driver's seat you look at a cab switch, stalk or the joystick, and E / X moves the nearer hand there by the rider's IK; the part moves and sets the same state as the keys (the keys stay). Light switch, hazard, blue lights, siren, work lights (4 spot lights on the light columns, ELamp::Work), pump, foam, indicator stalk, wiper stalk (off / slow / fast, Wiper_L/R sweep).
Joystick: roof turret (6,000 L/min, 85 m) or bumper turret (1,500 L/min, 50 m); yaw +/-90, pitch -20..+45, 20 deg/s; mouse / right stick aims, left button / RB sprays, right button / LB switches. The wash-hose jet: traced, stops at walls, washes vehicles, wets the ground. Tanks 11,400 L water and 1,400 L foam (3 %) run down at the flow and refill at the station (2,000 / 200 L/min). Refusals say why (pump off, tank empty, engine off).
Missing in the model: work-light lamp heads and lenses (light only, no lens). Turret figures and fill rates are the class's usual values, not checked against one data sheet. Not done: wipers clearing rain, crew using the turrets.
Coach doors and bays by hand (238, 2026-11-24, compiled, NOT run): Coaches.cpp `HandSpot/ReachTick`. E reaches first (0.4 s): fingertip on the outside DoorButton_i,
  inside the inner jamb; palm on BayHandle_nnn (follows the lifting door); only then it moves; within 0.88 m of the shoulder; walk off 60 cm = arm back, nothing moved.
  No driver seat, lights or horn for you (not driven). Model lacks: inside door button, wheelchair ramp or lift (none in Tools/make_coach.py).
Taxi bus (239, part B, 2026-11-24, compiled, NOT run): a line of `ADPService::All()` (GSEService.cpp, task `taxi`, model `TaxiBus`), so the shared service
  vehicles' driving, wheels, pedals, wipers, lamps, cab switches (lights, hazard, horn) and seats; parked at the landside kerb, plan (-48, -23) facing west,
  sliding door to the pavement. You: E at the driver's door drives, front passenger door rides, sliding door rides in the back (7 `IK_Seat_SeatR*`).
  `AGSE::TaxiControls` (TaxiBus.cpp): sliding door and rear doors by their handles, never shut on you. Points: `Data/taxibus-riders.json` (fac26109).
  Left (checked 2026-11-24, blocked outside TaxiBus.cpp / GSEService.cpp): (1) hired driver - no `taxi` role in Sim/ADPCrew.cpp, no `TaxiDriver` duty /
  `Taxi` task in StaffPeople.h/.cpp (`X.Team` unset, `HiresRole("taxi")` always false); (2) passengers - kerb people are Mass entities (TerminalCrowd), no
  actor hand-over and no landside taxi demand in PaxFlow; UVehicleRiders is coach-shaped (treads_front, poles) and off; (3) belts - the model has no belt or
  buckle meshes, only `IK_Buckle_*` / `IK_BeltTongue_*` points (needs a model step); (4/5) taximeter / roof sign - no fare state, no taxi tick hook in
  GSE.h/GSE.cpp (`TaxiControls` is private, no tick), the meter has no mesh part (sign: `TaxiSign_F/B_Lens`). Next builder needs: StaffPeople + ADPCrew
  role, a `TaxiTick` hook in GSE.h/GSE.cpp, a PaxFlow kerb hand-over, a belt model step. Also: name on the airport's vehicle lists.
  Belts + meter (239b piece 1, 2026-11-24, model only, NOT imported): Art/TaxiBus/make_taxibus.py gives all 9 seats a 3-point belt - flat
  webbing (`<Seat>_BeltWeb` shoulder, `<Seat>_BeltLap`, cab `BeltD/P_Lap`), the buckle housing `<Seat>_Buckle` + red button, a lap anchor
  `<Seat>_BeltAnchor` on the seat frame, and the tongue as its OWN part (`<Seat>_BeltTongue`, cab `BeltD/P_Tongue`: steel plate + grip) at the
  unchanged `IK_BeltTongue_*` points. The taximeter is its own part `Taximeter` (housing, foot, digit window + bezel); `Taximeter_Btn0-2` own
  parts, `IK_Taximeter_Button` moved 5 mm up (z 135.0). Belts sit in `Seats`, the meter left `CabFittings`. Next: re-import (import_model.py).
  Driver hire (239b piece 2, 2026-11-24, compiled, NOT run): role `taxi` "Taxi bus driver" (Sim/ADPCrew.cpp, area bus, shifts, offered in
  talks, general wage), duty `TaxiDriver` + task `Taxi` (StaffPeople.h/.cpp, team 1), `HiresRole("taxi")` true from 1 hired here, the
  taxi bus line `X.Team = EStaffTask::Taxi`. NOT done: the driver at the wheel - role is b3D false, because every 3D hired person comes
  out of an airside ramp room and there is no staff way to the landside kerb (through the terminal = through walls). Needs: a landside
  staff origin (D-F1-STAFF-ENTR-2 to OUTSIDE at x 156 z 46, its outside way to the forecourt unchecked) in StaffPeople, then a taxi
  crewing hook (GSE.h: claim, walk round the bus front to IK_Stand_DoorDriver, `ClimbIn` = hands on IK_Hand_Wheel_L/R, shift end out).
  Driver at the wheel (239b piece 2b, 2026-11-24, compiled, NOT run): D-F1-STAFF-ENTR-2 (x 156 z 46) checked in terminal-plan.json - it
  opens into F1-EAST-LANE inside the East Hall block, so NOT outside; not used. Landside origin instead (StaffPeople.cpp `bLand`, the
  `taxi` role is 3D there by name, ADPCrew b3D still false): out of a car at the car park (46.25, -58.5, made/gone only unseen), over
  the zebra crossing at x 48 (roads' ends, as the passengers), the pavement z -19.8/-19.5, their place behind the bus (-42.5 + 1.3 m
  a slot) facing the kerb; home the same way. AGSE::TaxiTick (GSEService.cpp, hook in GSE.h/GSE.cpp Tick): bus at its kerb, free, not
  yours -> AskTeam `taxi:kerb`, along the pavement past its front, round the bumper to the road side, `ClimbIn` (driver seat, wheel);
  shift over -> ClimbOut, round the front to the pavement, given back. Wage `taxi` 600 = `bus` (ADPStaff.cpp). While seated the bus's
  Job is Boarding, so you can't take its wheel then (ServiceDrive SvcSeatFree). Not checked: street furniture on the pavement x -53..48.
  Fare state (239b piece 3, 2026-11-24, NOT compiled - a stray UnrealEditor-Cmd import blocked build.sh, NOT run): AGSE::TaxiTick
  owns it (bTaxiFare, distance, time, waiting; GSE.h). TaxiFare(bool, Who) public = the call piece 4 makes when a passenger gets in/out.
  Roof sign lenses (GTaxiSign, amber) lit while on duty (driver at the wheel or you) and free, dark with a fare; the meter's digit window
  (GTaxiMeter, red LED dots, on the `Taximeter` part) lit while a fare runs (AGSE::Lamps, lens material by `TaxiSign_Lens` /
  `Taximeter_Digits`). Meter button (IK_Taximeter_Button, from the driver's seat) starts/ends a fare; its line shows CHF, km, min.
  Tariff is plain, not one town's: 6.50 flag, 3.50/km, 1.00/min under 15 km/h. Ends on shift over / driver lost. The meter mesh was
  already built in piece 1. Left: piece 4 (no passenger hand-over, so no real fare trigger yet).
  Piece 3 compile + piece 4 check (2026-11-24, compiled, NOT run): piece 3 had no code fault - build.sh stops at once while any
  UnrealEditor* process runs (its tasklist check), and an UnrealEditor-Cmd import was running then. Built now: clean, no change.
  Piece 4 NOT built (held, needs the owner's choice): (1) PaxFlow has no kerb pickup demand to follow - coaches take nobody from
  PaxFlow (Coaches.cpp only uses the off UVehicleRiders), arrivals all walk WayFromHall -> crossing -> CarParkSpot and go unseen;
  TerminalCrowd's kerb people are Mass. (2) A seen boarding means handing a PaxFlow actor (APaxFlow::FPx, its own walk/anim) to
  the tug crew system (ATugs::Enlist + AGSE ClimbIn, driver-door only) or a new rear-seat climb through the sliding door for
  passengers - a second people path. (3) Nothing drives a fare: the hired driver only sits at the kerb, so a passenger aboard
  would just wait on the meter. Needs first: where a taxi fare goes (off site by the forecourt road and back?), then piece 4 =
  arrivals' choice at the kerb (x -36.5 z -7) to walk to IK_Stand of the sliding door, climb to IK_Seat_SeatR*, TaxiFare(true),
  and at the drop TaxiFare(false), out, gone unseen.
  Piece 4 (2026-11-24, compiled, NOT run; owner's choice: as the car-park pick-up, no drop-off scene): APaxFlow::OutToTaxi -
  an arrival with no bag (hand luggage only, or no bag after the wait) takes the taxi 1 in 7 when AGSE::TaxiClaim says free
  (driver at the wheel, no fare, not yours, at its kerb; kept 4 min for them). Hall east doors, (x -46.5, z -17.5) clear of
  the staff places, to IK_Stand_SlideDoor; EDo::ToTaxi -> AGSE::TaxiBoard: ATugs::Enlist (as the ambulift's passengers),
  door opens alone, SvcClimbFn to IK_Seat_SeatR1B, door shut, TaxiFare(true). Gone or taken -> crossing x 48, car park.
  AGSE::TaxiTripTick: pulls out into the forecourt's bus lane (roads.json AIRPORT-FORECOURT right lane 6, PullOut 14 m, 120 m
  west; still seen: 60 m more, max 4 times), hidden when unseen (driver, passenger, lamps), 4-10 min away (meter as 40 km/h),
  TaxiFare(false), passenger destroyed unseen, bus back at its kerb when the kerb is unseen. Shift over waits for the trip.
  Not checked: the lane's points west of x -48 (fallback straight on), street furniture on the pavement, other traffic in
  the bus lane, the phone prop vanishing at hand-over (PaxProps::Forget). Bag carriers never take it (bag hand-over not built).
  Deferred by the owner: fade by distance, reappear only when needed / occupied, extra taxis.

## Apron bus, D2 as built (to-do 277, 2026-11-25, NOT run): imported, parked, nothing drives
- `ApronBus.h/.cpp` (`AApronBuses::Get`, spawned by ATugs::Setup), table `Data/apron-buses.json` (copy in Content/Data): BUS 1 (-282, 96), BUS 2 (-273, 96) facing north,
  depot bay 1 (-292, 293) facing south (out of it). Only where Stands holds a remote one. The body is 14 m, the depot bay 14 m: the mirrors stand 0.46 m out in front.
- **Frame:** front = +x, model root cm (Blender x, y, z = x, -y, z). Wheel middles `IK_Wheel_FL/FR/RL/RR` (376 / -334, +-118, 47.9), kingpins `IK_Steer_FL/FR`.
- **Wheels (BindGroup, prefix):** `Tyre_FL/FR/RIL/RIR/ROL/ROR`, `WheelDisc_FL/FR/ROL/ROR`; `WheelHousing_*` stays still.
- **Doors:** seven, two leaves each, `PIV_Door_<side><x>_0/1` with a point (`L+1.95`, `L-1.55`, `L-5.15`, `R+5.55`, `R+1.95`, `R-1.55`, `R-5.15`); the parts of each are named with a p:
  `DoorLeaf_ DoorGlass_ DoorGlassLow_ DoorEdgeRubber_ DoorHandleBar_ DoorPivot_` + `L+1p95_0`. Driver's: `PIV_CabDoor`. Wipers `PIV_Wiper_L/R`.
- **People:** `IK_DriverSeat/Back/HandL/HandR`, `IK_Accelerator`, `IK_Brake`, `IK_DoorControls`, `IK_CabDoorHandle`, `IK_Seat_*`, `IK_StandSpot0..3`, `IK_Hold_Pole*`, `IK_Hold_Strap*`, `IK_Rack_0/1`.
- **Lamps:** `AApronBuses::SetLamps(Bus, kind, 0..1, side)`; all off. **Sounds:** /Game/ApronBus/Sounds/AB* (the Loop and Beep ones loop).
- **Name / livery:** written at run time on the cant rail (the model's own `Livery_Name_*` hidden); `AB_Livery_Body`, `AB_Livery_Main` take the airline's colours.
- **Until its doors open:** SeatSpots skips the model (no sitting in through its side); one solid box (699 x 151 half) keeps people out: the doors step must replace it by walls.

## Apron bus, D3 as built (to-do 277, 2026-11-25, compiled, NOT run): driven, doors, driver
- `GSEBus.cpp` + one line in `ADPService::All()` (bBus): one AGSE vehicle per row of `Data/apron-buses.json`; points `Data/apronbus-riders.json` (copy in Content/Data). AApronBuses only looks (Load, Adopt, SetLamps).
- For D4: `AGSE::BusOf(name)`, `BusDriveTo(Ti, plan point, heading, Done, Why)`, `BusHome(Ti, Done, Why)` (stays at the wheel), `BusLeave(Ti)` (gets out), `BusDoor(Ti, 0..6, open, Why)`, `BusDoorIs`, `BusDoorsShut`.
  Doors 0-2 left front to rear, 3 = R+5.55 (the driver's way in), 4-6 right. False + Why = ask again (nobody free, yours, on its way). Duty BusDriver, task ApronBus, role "bus".
- Driver: button outside, front door, step, cab door, seat (`BusClimbFn`); out the same way. Shift over: home first, then out. A shut door waits (chime again) while you or crew stand in its opening.
- Drive() and yours both stand still while a door is open. Solid: floor, walls between doors, ends, roof, cab, leaves; its one box only while it drives or you are far.
- Yours: cab door buttons + all doors, outside and inside buttons; lights, horn, indicators, hazard, wipers, park brake are every vehicle's (CabAdd).
- Open: kneel; AVAS, whine, regen, compressor and air-brake sounds (only ready / drive loop / shutdown / reverse beep / horn / doors / chime play); poles and seats inside not solid; the inside not in SeatSpots yet;
  crew speed and braking are the shared Drive() ones: 20 km/h (what it can stop from within what it looks ahead), yours 30; a hired driver's way round the bus is by four corner points; passengers are not yet in BusSomebodyIn (D4 must add them).

## Apron bus, D4a as built (to-do 277, 2026-11-25, compiled, NOT run): riding in it
- **Kneel:** 7 cm on one side in 2 s (`FTractor::Knelt/KneelAsk/KneelX`, `AGSE::BusKneel`): its driver with the doors, you by the cab's Kneel control; only standing. It drives off only when up again (`BusKnelt`).
- **Sounds:** `AGSE::BusSounds`: whine by speed, warning sound to 18 km/h (fades by 21; its own backwards), braking current, air brake on/off, compressor + dryer by its air, air conditioning, indicators; outside ones muffled while you are in it.
- **Solid:** walls and floor also while it drives and you are near; wheel houses, seats, racks, poles, cab post. You stand on its floor and go with it; no jumping while it drives.
- **You:** in by an open door; `E` at a pole or strap holds it (`YouHang`, `BusHang`, `AVehicleControls::Hang`), E again, walking off or sitting lets go. Doors do not open while it moves.
- **Seats:** nine cushions (`SeatCushion_*`), not the driver's, not the wheelchair place; `ASeats::Carry` moves them, their taken marks and you with the bus. Not reachable through the side from outside.
- **For the passengers:** `AGSE::BusRider(Ti, actor, on)`: the doors stay open and the bus waits while one is in a doorway (`BusSomebodyIn`).
- Open: seats are 63 cm above their step; no modelled kneel switch (no glow); housing, seat and pole boxes are from the model's measures, not walked.

## Departures by foot and by bus, D4b as built (to-do 277, 2026-11-25, compiled, NOT run)
- **Way:** `APaxFlow::PaxGate/SetStand` from `ADPGround::PaxWay`; jetway flights as before. By bus a ground gate 5-8 (never 10 or 12: no door to the apron); they wait in the Floor 2 room above and come down its stairs when called.
- **`PaxApron.cpp`:** one state per passenger (`FPaxOut::Ph`) and one per flight (`FRunOut::Stage`), both listed at its top. `EPx::Apron`.
- **Bus:** driven to z 90.5 in front of one of the gate's two doors; queue of 3 per open door, one at a time per door; seats first (innermost first, `ASeats::Claim`), then standing with a hand on pole or strap. About 19 places (9 seats + 10 standing).
  Off when nobody is still to come and nobody is getting in; full = it comes back (those outside step back to the wall, plan z 85.3-86.9). At the stand the nearest the door get off first, each one when the one before has stepped away.
- **Stairs:** queue at the foot, 2.2 s apart, hand on the rail, gone at the top (`EDo::Aboard`). By foot: straight out from the door, then square across. Your own served stairs count too (`StairsReady`).
- **Waits, each logged once:** no bus, no driver, no way, no stairs, bus full, you in the way. The aircraft holds while anybody is on the apron. Flight off: bus back to the gate, up the gate's stairs and out.
- **D4c can reuse:** `AGSE::BusFree/BusTry/BusSee/BusSlots/BusW/BusPoseW/BusDoorAt/BusRider`, `FPaWalk`, `ApronPose/ApronUnpose`, `StairsPose(up = false)`, `ApronQueue/ApronDoorSpot`, `FRunOut`.
- **Open:** one flight's bus only serves that flight and one bus at a time; no painted walkway; the crowd of simulated (not walking) passengers does not ride; save while on the apron not checked.

## Arrivals by foot and by bus, D4c as built

- D4b turned round, in PaxApron.cpp: the same phases, buses, seats, poles and rails (`FPx::bArr`); jetway stands unchanged.
- Off a Walk/Bus stand each one appears at the top of the docked passenger stairs, about 2.5 s apart, at most five on the treads (`ApronMay`, `ApronOff`); never with a departing passenger on the same stairs.
- Bus: called to the aircraft when they start to come off, only as many come out as it has places; it leaves with the stairs and its doors clear, to a ground gate door; off row by row, in by that door (`ApronIn`), up to the arrivals walk and on as everybody (`WayArrivals`). The others stay in their seats until it is back.
- Walk: down the stairs, across in front of the aircraft to the nearest ground gate door.
- The turn-round's "passengers off" is done when the last is off the treads; with no stairs or bus for 15 min (45 while one is at work) the rest stay data. Boarding is called only when the aircraft is empty.
- Waits are logged (no stairs, no bus, no driver, no way). A driver lost on the way is replaced; a bus never goes home at shift end with passengers in it.
- Another career loaded: those outside go on in (arriving) or back and home (departing). Not run in the game yet.

## Stairs and bus for every airline and the big stands, D5 as built

- Every passenger aircraft at a stand without a jetway gets the passenger stairs (Turnaround.cpp, `SvcFor`), code E stands too; the rear-door pair is for your own flights only. Other services keep their limits.
- One pair wanted twice: earliest on or off blocks first (`FSvcJob::Want`); the next logs why it waits and its flight waits up to 90 min. A rear-door pair comes away for a waiting front door.
- Reach: sill 235 to 425 cm (platform 232, ten treads of 19). Every flight is drawn as the A320 (L1 sill 387), also on code E stands; a real A330, 787, 777 or A350 (about 4.4 to 5.1 m) is beyond it, then the job logs the numbers and waits. Needs a taller model once wide-body models exist.
- The apron's obstacle map takes a big stand's aircraft at its drawn size, not the stand's span. Not run in the game yet.

## Stairs and bus that did not come by themselves, D6 as built (2026-11-25, compiled, not run)
- StandAsk.cpp: each flight at a stand without a jetway asks 3 game min (and 20 s real) after its stairs (Turnaround.cpp) or bus (PaxApron.cpp) are missing, again every 5; notice, log, closed when served. In memory only: asked anew after a load.
- Urgent stairs: first in the queue and for people; from request 2 the crew still walking to a pair for a rear door or a later flight; a pair that stood 4 min on the way goes home and is asked for anew.
- Urgent bus: from request 2 a waiting bus of a less urgent flight with nobody at it; one ten minutes on its way empty is replaced, with passengers its way is looked for anew.
- No give-up while stairs (and bus) and their roles exist (DeplaneDone, BoardingDone); otherwise after 15 min, with a notice of what is missing.
- No bus for 3 min: those on the treads go back up, after 5 min those on the apron too; they come out again with the next bus.

## One seat record, to-do 293 as built (2026-11-25, compiled, not run)
- ASeats holds every seat: ClaimSeat before walking, Sat when really sitting, Release when up; a vehicle's cab by ClaimCab / CabSat / ReleaseCab.
- You block a seat from the moment you choose it; from one only walking to it you take it, and they pick another (People, PaxFlow, PaxApron, coach).
- Cabs: every driver (GSECrew, TugCrew), rear crew (SvcBoard), taxi passenger and you (ServiceDrive); your seat makes crew wait at the door.
- Order: coach window first and from the back, off from the front and aisle first; hall rows at a wall inner end first (Innermost).

## The vehicle area, E1 as built: the places and buying (2026-11-25, compiled, not run)
- Plan: `Data/vehicle-area.json` (places, kinds, prices; copy in Content/Data), proved by `Tools/check_vehicle_area.py` (0 faults), painted by `make_remote_stands.py`. Bays 1-3 charge buses (16 x 4 m, the mirrors inside), 4-7 any, 8-11 short ones. In by the lane y 273.5 westwards, round, backed in; out the same lane eastwards.
- Buying: `ADPGround::BuyVehicle` with a reason; ten kinds and the baggage tractor (counted only). A free place or nothing is charged. Saved as `FADPAirline::Spares`. With no remote stands only fuel and catering can be bought, counted as before.
- Placed: `AGSE::SpareTick` (GSESpare.cpp) through `SvcSpawn`, only unseen and with the place clear; it logs why one waits.
- LEFT, point 3: crews do not fetch them (`bSpare` is skipped in SvcTick's two picks and in BusTry). Needed: home poses from T.Home instead of Sv.Home* (SvcTick, SvcApron, SvcDriveHome, GSEDeicer 503/561); in/out paths by the lane, also for buses (BusRoute, BusRouteHome fit bays 1-2 only); HiredWay up the bus road x -247.6; the owner check.
- LEFT: walk-out and big stands' own tug (Tugs is gate-bound), belt loader, GPU, the span > 40 m limit in SvcFor; a vehicle of another career stays until the level loads again; the shop's buttons (Content/Web, git-ignored) still show three kinds - the bridge sends `vehicleKinds`.

## The vehicle area, E1b as built: crews use the bought vehicles (2026-11-25, compiled, not run)
- Pick (GSEService SvcTick): the airport's own first; none free, yours, or being restocked: `SparePick`, only the owner's flights (`SpareOk`), never one beside its place there. Stairs: scored below own ones. Buses: PaxApron filters `BusOk`, `BusOwnFirst`.
- Ways (GSESpare.cpp): `HomeOut` (lane, then the road north or south), `SpareHome` (lane, straight back onto T.Home), `HomeMouth`; also the de-icing truck and BusRoute/BusRouteHome.
- On foot: `DepotGo` / `DepotBack` from HiredWay, GiveBackHired and BusLeave: terminal front, road leg, waits for aircraft at taxilane T and links; 160 cm/s; logged.
- Another career loaded (`UADPSim::Loads`): what is not bought there, or stood away from its place, is put away (hidden, no collision) when unseen and idle, and used again later.
- LEFT, point 3: no tug, belt loader or GPU kind in Data/vehicle-area.json (tugs on every stand and the span limit: E1c below).
- LEFT: if an own bus is free but has no clear way, a bought one is tried only after the own one is set aside (NotT).

## Every stand's own tug, E1c as built (2026-11-25, not run)
- `FStand::HasTug` / `TugHead` (Airfield.h): walk-out (5-8, 10, 12) and big jetway stands (13-16) have tug, GPU, chocks and painted boxes; tug on the centre line ahead of the nose (walk-out nose - 18, loop R 8; big nose - 8.4, loop R 9.5).
- R3, R4, R6, R7: 3.1 m of paving ahead of the nose, no room - no tug, and PickStand does not give them out. Cargo stands: no tug, as before.
- Test crews: `LendCrew` - a quiet gate's pair walks over, three walkers too to the remote side; none free: the aircraft waits (logged). Never pushed by nothing.
- SafeWay: 150 m legs of 160 s, and the way back from the remote stands. SvcFor: the span limit only for big cargo stands.
- Bus drivers are 3D people; one is a team. A bus waiting for one is logged.

## Every stand's tug works, E1d as built (2026-11-25, not run)
- airfield.json: each remote stand has `stops` (size -> nose) and `tug` (sizes with room), by make_remote_stands.py; the code C bars (318) are drawn on R3, R4, R6, R7 too. `FStand::Nose` = the drawn size's stop (`DrawnSize` 'C'), `NoseEnd` = the paint's. PickStand logs a type kept off.
- check_remote_stands.py: stops, tug boxes, loops swept (bus road, masts, neighbours, jetway zones, cargo building): ALL OK. Remote loop 2.2 m further back (its bar's tip was over the bus road); big stands radius 12 (0.32 m to the zones), crew 10 m out.
- Cargo: tug, GPU, chocks turned; one test pair on the cargo apron (lent between cargo stands only, never over the runway), push with driver and handler, no wing walkers, no hired people there.
- SimTraffic: a freighter is pushed onto K, taxis K - Q0/Q2 - B - B1/B3; arrivals leave north, B - Q2/Q1 - K (never head-on).
- `ReturnCrew`: a crew lent to a remote stand walks home 30 s after its work there is done, walkers with the last one.

## Part 2: every stand-in use and its replacement (line numbers of 2026-11-23, Source/AirportDynastyPro/Private)

| Where | Today | Replace with | Nobody free |
|---|---|---|---|
| TugCrew.cpp:104 `SetupCrew` (called by Tugs.cpp:84 Setup) | 16 roster people spawned, 2 per tug + 6 walkers | return at once when `UStaffPeople::On()` | - |
| new `ATugs::Enlist(Duty, Near, Job)` | - | FindFree + Claim, an `FCrew` with that actor in a FREE slot of `Crew` (indices are captured in the jobs' lambdas: reuse slots, never remove), `Spot` = where it stood; gives the index or INDEX_NONE | - |
| new `ATugs::Discharge(Ci)` | - | `Unpose`, walk out onto the apron, `Release(id)`, clear the slot (Rig, Rider, Anim, Q, Hold, Follow) | - |
| Tugs.cpp:251 `Assign`, 263 (driver boards) | `T.Driver` fixed | Enlist TugDriver + PushbackHandler into `T.Driver` / `T.Handler`. `T.Driver == INDEX_NONE` today means "the tug works by itself" (Tugs.cpp:263, 344, 360, 374, 575, 585, 623; TugCrew.cpp:547, 778): with the switch on it must mean "wait" | asked again every few seconds; `Tell` "pushback waits: " + Missing(Pushback); the flight runs late |
| Tugs.cpp:268 `Arrived` (`GpuConnect`) | handler or driver | Enlist GpuHandler, Discharge when the cable is in | GPU stays off (Turnaround's `gpu` task waits), asked again |
| Tugs.cpp:275 `Arriving`, 282 `Prepare` | driver sits ready 3 min before | Enlist TugDriver early | skip; Assign asks again |
| TugCrew.cpp:1084 `GpuDisconnect` | handler | the push's handler, else Enlist GpuHandler | push waits |
| TugCrew.cpp:555 `CrewWalkers`, 592 `WalkersDone` | 6 shared walkers, up to 3 | Enlist WingWalker up to 3, Discharge in WalkersDone | goes on with fewer, as now (logged) |
| GSECrew.cpp:81 `Borrow`, 107 `GiveBack` | nearest idle walker / tug crew | `Borrow(Near, Duty)` = Enlist; GiveBack's last act = Discharge | INDEX_NONE, as now |
| GSECrew.cpp:342 `StartTrain` | driver | Borrow TractorDriver | train not started, PollBags asks again; `Tell` bags wait |
| GSECrew.cpp:546 `StartGpu` (GPU towed) | driver | Borrow TractorDriver | not moved, as now |
| GSEBags.cpp:102 make-up, 255 unload | helper | Borrow BaggageHandler | driver alone (works today) |
| GSEArrivals.cpp:73 | helper | Borrow BaggageHandler | driver alone (works today) |
| GSELoader.cpp:128 operator, 188 hold loader | 2 | Borrow LoaderOperator, BaggageHandler | no operator: bags wait, `Tell`; no hold loader: as now |
| Turnaround.cpp ~124 `Crew`, `Need` | head count of the sim | `Missing(Task)` for gpu, bulk, tug; keep the count for bridge and doors (other staff, 115 / 210) | task waits, `ADPSchedule::Tell` says who |
| Turnaround.cpp ~163 `Crew >= 2` before `Gs->Departure` | sim count | `Missing(BagsOut).IsEmpty()` | later |
| Sim/ADPSchedule.cpp:185 `MissingStaff` | 2 on shift | keep (it also runs with no 3D world) | - |
| GSE.cpp:1066, Tugs.cpp:785 / 804 (the watch camera) | crew by index | unchanged (indices stay valid) | - |
| CoachIKTest.cpp:77 | takes ground MetaHumans by name | unchanged (a test) | - |

Keep in part 2: Release only from the apron (GSE's `WalkTo` knows the way out through Ramp services 13); a claimed person
finishes the job after their shift ends; the log and notices by `ADPSchedule::Tell`; the boards follow the planned leg's
`Est`, so a waiting push has to move it (SimTraffic.cpp:312-407 asks `Push` / `IsClear`); `FWho.bWorks` so E-talk knows they
already work for you. Not checked in part 1: the straight way back over a far apron (`Around` knows vehicles, not parked
aircraft - the same as `GiveBack` today).

**Question for the owner:** the other airlines' turn-rounds use the same 16 stand-ins ("their handling agent",
Turnaround `Crew = 99`). When the stand-ins go: does your crew work those flights too (for the handling fee, as the
airport's own handler), or does a small agent team stay for them?

## Part 3 as built (2026-11-23, compiled and type-checked, not run): hiring for every area
- **One table:** `Sim/ADPCrew.h/.cpp` - 21 areas, 23 jobs (3D job or not, counted by the simulation or not, shifts, can be offered
  in a talk) and the 4 shifts. Read by the hiring pool (`FillPool`, the hourly change), `StaffPeople` (`b3D` = which jobs are people in
  3D, the shifts) and the Crew screen (in the bridge's `crew` answer: `areas`, `jobs`, `shifts`). A new job is one line there.
- **New jobs:** water, deice, marshaller, cargo, lounge, shop, claim, parking; gate, bus, tower, ops and fire can now be hired. Wages:
  the existing list; jobs not in it get the existing general wage. No new balancing. Old saves get the new candidates on load.
- **Crew screen** (`screens/sim-crew.ts`): one button per area (people, how many missing), its need, staff (shift, wage, where and what
  now from `UStaffPeople::Status`, else on / off shift and "3D job coming"), manage (pay, shift, base, days off, contract, let go), the
  people looking for that work, adverts. Live every 5 s. Not flight crews, mechanics, firefighters: no 8 hour shift to set.
- **Needs:** the game's own rules (`ADPCrew::Need`: fleet, `TeamNeeds`, the fire category of your biggest aircraft); a job no rule
  needs shows "1 advised", which nothing depends on.
- **Reached from:** the Overview (Crew card with who is missing, the airport card's links), Timetable (its missing-staff line), every
  "hire" link (`go-hire`), the Staff app of the tablet and the computers (`simStaffApp`; `apt-staff.ts` only without a career).
- **Talk:** "would you like to work for you" - on yes the job is chosen (staff their own, a passenger any without a licence), hired by the
  existing `ADPStaff::Hire` with the first week's pay, their own face kept (`FADPPerson.Face`, any built person), starts after the next local
  midnight. Who works for you already says so (also the open point of 2b).
- Airport jobs are hired at this airport, not the hub (the same place today).
- **To confirm with the owner:** the tower cannot be offered in a talk (licence); the start the next day; gate agents do nothing yet
  (passenger service boards the flights).
- **Known limits:** a stand-in or passenger hired in a talk is still seen as before until the next load, so the same face can be
  there twice; clothes are theirs until the clothes work; a candidate has no picture on the Crew screen.

## Part 3: how it was before (kept for reference)
- **Screens** (Airline-Manager-Pro-Babylon/game/src/screens): `sim-crew.ts` - tabs (line 30-32; the `ground` tab = ground,
  fuel, catering, cleaning), hire tab with an advert per role (line 78), hire / dismiss / pay / interview (`sim-hire` line 84);
  built into www/game by `npm run build`. `apt-staff.ts` is the old web rota (its own staff, not the sim's).
- **Bridge:** UI/ADPBridgeSim.cpp: a person's JSON (line 41: status, home, shift), the actions hire / dismiss / pay / base /
  interview / advert / contract / dayoff (line 443-475); all work for any role.
- **Sim:** ADPStaff.cpp `BaseWage` (wages per role), `FillPool` (who can be hired), ADPGround `TeamNeeds`.
- **The newest example:** `checkin` "Passenger service": its own tab and advert, wage, pool entry, `ADPSchedule::OnShift` used
  by PaxFlow (lines 407, 508, 1609), "Hire them under Crew" in the notices.
- **Hiring today (checked in code 2026-11-23), Crew > Hire staff / its tabs:** captain, first officer, cabin crew, mechanics,
  passenger service (check-in and boarding), security, baggage handlers (= all ground crew), fuel drivers, catering, cleaners.
- **Gaps:**
  - ground crew: hireable, but called "Baggage handlers" - no tug driver / pushback / wing walker / GPU / tractor / loader
    duties shown, no shift set (bridge has no action), no "in 3D now / at work on", no needs per turn-round, no face.
  - fire: people are made for it, but no tab, no advert in Crew.
  - gate (boarding), bus drivers, tower, ops: a wage only - nobody made in the pool, no tab, no advert.
  - cargo / marshaller, de-icing, water / toilet service, lounge, shops, baggage claim, car park, medics, police: no role at all.
  - fuel, catering, cleaning: hireable, no 3D people or job; check-in and security: hireable, 3D people are 210 / 211.
  - People's "do you want to work for me" (People.cpp) makes no real `FADPPerson`.

## Vehicles break down, E2 as built (2026-11-25, compiled, not run)
- `GSEBreak.cpp`, rates and faults in `Data/vehicle-breakdowns.json`. Wear by the hours and km driven (own vehicles have years behind them, bought ones are new), saved in `FADPWorld::VehWear`; at most one broken at a time, 6 game hours between any two, 72 for the same one.
- A cleaning van, fuel, catering, water or toilet truck fails on its way: creeps to a place between two stands, stops, hazard lights, one notice. Its flight's job starts anew with another vehicle (own, then bought); none free: it waits and the flight says why. Stairs, ambulift, de-icing truck, buses, baggage tractors and belt loaders finish their work and are found failed on their place. Pushback tugs and the taxi never.
- Mendable: its driver gets out and works at the front, 20 to 60 game minutes (twice that without a mechanic on duty), gets in, goes on or home. Written off: the crew walk back, it goes when nobody sees it; a bought one off the list, the airport's new one after 3 to 6 days. Who waits behind one is led round it.
- Yours: it only rolls to a stop; it never fails by chance with you at the wheel. `adp.BreakVehicle <name> [total]` breaks one now.
- Left: a walking 3D mechanic, a tow, the pushback tugs, a -BreakVehicle flag.

## The bus chargers, E3a as built (2026-11-25)

Model `BusCharger` (`Art/BusCharger/make_buscharger.py`, 28 790 triangles, Nanite; front = +x, origin on the ground): parts `Plinth`, `Cabinet`, `Door`, `Screen`, `Lamp`, `EStop`, `SideMounts`, `Plug`, `Cable`, `Posts`. Cabinet 0.50 x 0.80 m on a plinth 0.75 x 1.00 x 0.15 m, 2.02 m high in all; posts 1.0 m high at x 0.62, y +-0.55. Cable 36 mm, 5.07 m, at rest over the saddle.
Points (node names): `PIV_Plug` / `SOCK_Holster` (0.165, -0.455, 1.05; local x = the way the plug goes in), `SOCK_PlugCable` (the plug's boot end; x = along the cable, away from the plug), `SOCK_CableOut` (-0.22, -0.44, 1.12; x = down, out of the gland), `SOCK_Saddle`, `PIV_Screen`, `PIV_Lamp`, `PIV_EStop`, `PIV_Door`, `PIV_Cable`, `IK_Hand_Plug_R`, `IK_Hand_EStop`, `IK_Stand_Charger`, `IK_Stand_Plug`. (Blender metres, y left.)
Bus: `ChargeFlap` hinges upright at `PIV_ChargeFlap` (-6.6235, -1.5035, 0.7375), open = -110 degrees about z up in Blender's axes; `ChargeInlet` behind it, `SOCK_Inlet` (-6.47, -1.484, 0.737; x = into the bus): plug origin on it = fully in (nose 35.5 mm). Coupling shape for both sides: `Tools/ccs2.py`. Points also in `Data/apronbus-riders.json`.
Places: `Data/vehicle-area.json` "chargers", behind bays 1-3 at y 302.4, front south; cable end to the parked bus's inlet 3.17 m straight; least gap to any vehicle's way 1.67 m (`Tools/check_vehicle_area.py`). C++: `ADPBusCharger::Keep` / `Of(World, "1")` (BusCharger.cpp), solid boxes for cabinet, hanging cable and posts. The at-rest `Cable` is one part: E3b hides it and draws its own when the plug leaves the holster. No logic yet.

## E3b as built (2026-11-25, compiled, not run)

- `GSECharge.cpp`, `BusCharge.h`, numbers in `Data/bus-battery.json`: 100 km or 14 h, 1.5 h empty to full at 150 kW, tapering above 80 %. Used by way, hours with the drive on, heating/cooling, doors. Saved with the wear (`FADPVehWear.Soc`). Shown on the cab's display and on the charger's screen.
- A bus takes a job only with charge for it and the way back (`BusTry`); below 25 % it goes to a free charging bay; empty it creeps on (220 cm/s).
- One free hired ground crew member (`EStaffTask::BusCharge`) opens the flap, carries plug and cable, plugs in; unplugs when full or when no other bus is free. A bus never drives plugged in. Nobody free: it waits and the log says why.
- You by E: flap, plug at the holster, plug at the inlet.
- The remote stands R0-R7 are `built` (make_remote_stands.py); both checks pass.
- Left: the shop's kinds are in the web layer; no charging sound of its own (the motor whine, pitched down); three chargers only; nothing seen in the game.

## Hired roles, 300 as built

| Role (enough for all its jobs) | What they really do |
|---|---|
| ground (2) | bags, tugs, power, chocks, stairs, ambulift, bus charging |
| fuel (1), water (1), catering (2), cleaning (2), bus (1), taxi (1) | their own vehicle, in 3D |
| deice (2) | the de-icing truck, also when an agent does the rest; nobody hired: the simulated agent, never ground crew |
| checkin, security, gate | their number opens check-in and boarding, the security lanes, the gate door |
| fire, mech, captain, fo, fa | the fire category; checks, and breakdowns only if hired here; crews of your flights |
| marshaller, cargo, tower, ops, lounge, shop, claim, parking | nothing yet: the list says "no job in this version yet" (large breaks) |

Checks: `UStaffPeople::CheckRoles` (once at the start, ADP_ERROR), `Tools/check_crew_roles.py`. Bought buses keep bays 2 and 3; buses
1-3 change places at a charging bay while its owner is out with passengers. Left: waiting places without a charger (no room painted).
A bus in the next bay no longer counts as standing in a free one (`Tools/check_charge_bays.py`).

## Beginners hired by the airport, 301 as built

`ADPCrew::FillBeginners` (Sim/ADPCrew.cpp) at a career's start, at its load and at midnight UTC; numbers in `Data/beginners.json` (copied to Content/Data)
(per job and shift, more with the aircraft based here; fire: its watch numbers). Rating 1.0-2.0, level 1, 72 % pay, `bBeginner` saved.
Own people count first; beginners too many leave at midnight. A beginner let go puts the job in `NoBeginners`: not refilled until
nobody at all is left. One notice ever; the staff list's rank reads "beginner (hired by the airport)".
Slower (25-35 %, by rating: `SlowOf`, `SlowTeam`): the simulated turn-round, aircraft checks, vehicle repairs, check-in desks, security
lanes, and in 3D fuelling, water and toilet service, cabin cleaning. Conduct reports a little more often. `FindFree` takes own people first.
Every other ramp job in 3D too: one place, `ATugs::StepCrew` with `FCrew::Slow` (set in `Enlist`): waits last longer and each thing done by hand
is held a moment at its end; walking, climbing, pushing (`bMove`) and driving keep their pace. The belt loader's hold man and the de-icer's jet alike
(less fluid a second, so the tanks last). Job time limits grow with it (`FSvcJob::Slow`, `ATugs::Late`). The gate and the bus doors have no timed step.
Called in up to `OnShift` (40 % of a job) stays as it was: the simulation plans flights by that number, both would have to change.
The shifts share the 30 built faces; a shift never has more of a sex than there are faces.

## The cargo forklift model, as built (2026-11-26, imported, not run)
`Art/CargoForklift/make_cargo_forklift.py` -> `cargoforklift.glb` -> `Content/Babylon/CargoForklift`, parts listed in `Data/babylon-cargoforklift.json`.
One forklift is parked (static) in the export build-up area between stations 1 and 2, forks towards the roller-deck lane (`Airfield.cpp`, after
`ACargoTerminalLife::Make`). Driving, the driver and IK are builder B's work.
Axes as the pushback tug: x forward (forks at +x), y left, z up, metres; origin on the ground halfway between the axles. Size 4.00 x 1.50 x 2.50 m with the forks
(the Meshy proportions: seat 1.29 m and roof sit a little high). 296k faces after the clean-up pass (`Art/CargoForklift/forklift_details.py`); round parts (wheels, cylinders, rollers, steering wheel, lamps) kept round.
Materials: M_Forklift_Body / Tyre / Steel / Plastic plus M_Forklift_Paint / BlackSteel / Rubber / Vinyl / Chrome / LensClear / LensAmber /
LensRed / LensGreen / MirrorGlass / Belt / Marking for the modelled detail parts.
Clean-up pass: Meshy spikes and floating crumbs dropped, flat panels snapped flat, texture paint evened (no baked shadows, wear kept subtle).
Replaced with clean modelled parts: overhead guard (rim + 5 bars), beacon, head and work lamps (housing, bezel, lens), mirrors, seat (cushion,
bolsters, backrest, lap belt), steering wheel (spokes, spinner knob), dash pod (2 gauges, 4 warning lamps), valve block with 3 levers,
3 pedals, ribbed floor mat, left step with studs, left grab handle, mast chains and hoses (joined into MastInner).

| Part | Pivot (game m) | Moves |
|---|---|---|
| Wheel_FL / Wheel_FR (drive, d 0.81) | (0.980, +-0.594, 0.407) | spin about y |
| Wheel_RL / Wheel_RR (steer, d 0.85) | (-0.979, +-0.592, 0.421) | spin about y, steer with the knuckle |
| SteerKnuckle_L / _R | (-0.972, 0.401, 0.446) / (-0.961, -0.398, 0.439) | turn about z (kingpin) |
| MastOuter | tilt pin (0.980, 0, 0.407) | tilt about y |
| MastInner | foot (1.444, 0, 0.155) | lifts along z |
| Carriage | (1.463, 0, 0.065) | lifts along z |
| Fork_L / Fork_R | hook (1.579, +-0.293, 0.748) | slide along y |
| SteeringWheel | hub (0.330, 0, 1.500), rim r 0.150, spinner knob at 115 deg | turns about its local z (column axis -0.50, 0, 0.86) |
| Seat | bottom middle | static |
| Lever_1 / Lever_2 / Lever_3 (lift, tilt, side-shift) | base (0.371, 0.085 / 0.140 / 0.195, 1.238) | each tips about y |
| Pedal_Inching / Pedal_Brake / Pedal_Accel | (0.710, 0.215 / 0.115 / -0.130, 0.900) | each tips about y |

IK empties: IK_Seat_Driver (-0.080, 0, 1.288), IK_Back_Driver (-0.250, 0, 1.578), IK_Hand_L/R (0.330, +-0.150, 1.500),
IK_Hand_Knob (0.247, 0.136, 1.515), IK_Hand_Lever_1/2/3 (0.353, 0.085 / 0.140 / 0.195, 1.399),
IK_Foot_Inching / Brake / Accel (0.613, 0.215 / 0.115 / -0.130, 0.990), IK_Step (0.190, 0.590, 0.664),
IK_Grab_Outside (0.677, 0.526, 1.425). The driver gets on from the left (+y). Points are taken from the modelled parts, not tried with a person.
## The lorry model, as built (2026-11-26, imported, not run)
`Art/Lorry/make_lorry.py` (+ `lorry_details.py`, `make_lorry_maps.py`) -> `lorry.glb` -> `Content/Babylon/Lorry`, parts in `Data/babylon-lorry.json`.
A tractor unit with a 3-axle box semi-trailer, 16.50 x 2.55 m (3.26 m over the mirrors) x 4.00 m, 271,851 faces. One is parked (static) at truck dock
DOCK-01 with its rear doors 8 cm short of the dock shelter (`Airfield.cpp`, after `ACargoTerminalLife::Make`). Driving, the driver and IK are builder B's work.
Axes as the forklift: x forward, y left, z up, metres; the tractor's origin is on the ground halfway between the front axle and the drive tandem's centre.
All 12 wheels are modelled again (Meshy's were lumpy): 1.20 m tyres on 22.5 in rims, 96 sides, 10 nuts; steer single, drive twin, trailer wide singles.
Brands, badges and lettering are painted out of the texture. Replaced with modelled parts: mirrors on arms, head lamps and indicators (housing, chrome reflector,
lens), tail-lamp clusters, amber side markers, cab steps with studs, grab handles on the pillar behind each door, mudflaps, fuel caps, fifth wheel and kingpin,
landing gear. The glass (windscreen, door windows) is real see-through glass (Nanite off). `CabLining` is a dark placeholder box for the cab interior (next step).

| Part | Pivot (game m) | Moves |
|---|---|---|
| Wheel_FL / FR (steer) | (2.326, +-1.12, 0.600) | spin about y, steer with the knuckle |
| SteerKnuckle_L / R | (2.326, 0.901 / -0.914, 0.600) | turn about z |
| Wheel_D1L/R, D2L/R (drive twins) | x -1.611 / -3.041, y +-1.11, z 0.600 | spin about y |
| Trailer | kingpin (-1.975, 0, 1.251) | turns about z on the fifth wheel (top 1.247) |
| Wheel_T1L/R, T2L/R, T3L/R | x -7.988 / -9.277 / -10.567, y +-1.09, z 0.600 (in the tractor's frame while coupled) | spin about y |
| Door_L / R (+ Door_L/R_Glass) | hinge (2.616, +-1.38, 1.390) | open about z, outwards |
| RearDoor_L / R | hinge (-12.545, +-1.223, 1.383) | open about z, up to 270 deg |
| LandingLeg_L / R | top (-4.275, +-0.950, 0.950), foot 0.48 m up when raised | slide along z |
| LandingCrank | (-4.275, -1.080, 1.300) | turns about y |
| Mirror_L / R | arm root (3.266, +-1.57, 2.367) | fold about z |
| FuelCap_L / R | hinge (1.002, +-1.199, 1.160) | flip about y |
| FifthWheelHandle | (-1.925, 0.400, 1.212) | pulls along y |
| LockBar_L / R (one per rear door, cam handle) | axis (-12.58, +-0.420, 1.383) | turns about its own z axis to unlock; rides with its RearDoor |
| DoorHoldBack_L / R (hook on the trailer side) | static, at (-11.45, +-1.36, 2.38) | holds the door open at 270 deg |

IK empties: IK_DoorHandle_L/R (1.45, +-1.40, 2.22), IK_Grab_L/R_Low / High (1.31, +-1.42, 1.68 / 2.38), IK_Step_L/R_1 / 2 (1.369, +-1.43, 0.506 / 0.926),
IK_RearDoorHandle_L/R (-12.565, +-0.150, 1.600), IK_FifthWheelHandle (-1.925, 0.620, 1.212), IK_LandingCrank (-4.275, -1.240, 1.010).
Loading: IK_LockHandle_L/R (-12.59, +-0.100, 2.01), IK_DoorHoldBack_L/R (-11.45, +-1.36, 2.38), IK_LoadEdge (-12.54, 0, 1.383: rear sill centre,
where the leveller lip rests; cargo floor top 1.383 m), IK_FloorFront (0.280, 0, 1.383). Inside box 12.80 x 2.54 m (Meshy's proportions; a real one is 13.6 m).
Pallet slots on the floor (empties, floor centre of each pallet), slot 01 front left, rows towards the doors (code fills back to front):
Slot_01..Slot_30 EUR 1.2 x 0.8 (3 across, 1.2 along, 10 rows); Slot_IND_01..Slot_IND_24 1.2 x 1.0 (2 across, 1.0 along, 12 rows).
The trailer has no modelled inside yet: the rear opening is closed by a cap just behind the doors (the inside goes with the loading work).
The driver gets in from the left (+y) door; the step points are taken from the modelled parts, not tried with a person. Wheel and step numbers are from
the build log (`INFO` lines of `make_lorry.py`).

## The crate fetcher model, as built (2026-11-26, imported, not run)
`Art/CrateFetcher/make_cratefetcher.py` (+ `cratefetcher_details.py`, `make_cratefetcher_maps.py`) -> `cratefetcher.glb` -> `Content/Babylon/CrateFetcher`,
parts listed in `Data/babylon-cratefetcher.json`. A heavy rough-terrain forklift: front mast with carriage and forks, a telescopic boom from a rear
pin that lifts the inner mast, closed cab on the left. One is parked (static) in the export build-up area between stations 2 and 3, lengthwise
along y like the forklift (`Airfield.cpp`, after the lorry). Driving, the driver and IK are later work.
Axes as the forklift: x forward (forks at +x), y left, z up, metres; origin on the ground halfway between the axles. Size 8.19 x 3.10 x 6.08 m
(scale from the class data in the script header; the mast top is a little tall). 250k faces; 0 surfaces fight (`Tools/find_zfight.py`).
Materials: M_CrateFetcher_Body / Steel / Glass (glass: Nanite off) plus Paint / BlackSteel / Rubber / Chrome / RimGrey / LensClear / LensAmber /
LensRed / MirrorSilver / CabLining / BlackPlastic / Tread for the modelled parts. The cab inside is only a dark placeholder (`CabLining`: floor,
back wall, right console) - to be modelled later.
Modelled again: 6 round wheels (twin front, single rear), rear steering knuckles, boom lift cylinder and two carriage tilt cylinders (barrel and
rod separate), head / indicator / tail lamps (housing, reflector, ribbed lens) set where Meshy's melted lamps were cut, 2 roof work lamps, amber
beacon, roof guard, mirrors on arms, two studded steps, grab handle on the flat rear door pillar, door handle, steering wheel and column,
joystick, two levers, three pedals.

| Part | Pivot (game m) | Moves |
|---|---|---|
| Wheel_FL / Wheel_FR (twin, d 1.44, 0.88 wide) | (2.067, +-0.938, 0.720) | spin about y |
| Wheel_RL / Wheel_RR (single, steer, d 1.50) | (-2.067, +-1.158, 0.748) | spin about y, steer with the knuckle |
| SteerKnuckle_L / _R | kingpin (-2.067, +-0.766, 0.748) | turn about z |
| BoomBase | luff pin (-1.566, 0, 2.395) | turns about y |
| BoomTele | foot (-0.097, 0, 4.603) | slides along (0.657, 0, 0.754) out of BoomBase; head pin (0.584, 0, 5.813) on the mast top |
| LiftCyl_Barrel / LiftCyl_Rod | (-0.857, 0, 1.814) / (-0.018, 0, 3.900) | each turns about y; the rod pin rides on BoomBase |
| MastOuter | tilt pin (1.614, 0, 1.447) | tilts about y |
| MastInner | foot (1.591, 0, 2.567) | lifts along z (pulled by the boom head) |
| Carriage | back-bottom (1.831, 0, 3.902) | lifts with MastInner, tilts about y |
| TiltCyl_L/R_Barrel / _Rod | (1.491, +-0.620, 4.152) / (1.781, +-0.620, 5.067) | each turns about y; barrel on MastInner, rod on Carriage |
| Fork_L / Fork_R (tine 2.20) | hook (1.836, +-0.744, 4.045) | ride with Carriage, slide along y |
| Door + Door_Glass | hinge (0.480, 1.318, 1.338) at the front edge | turns about z, opens outwards |
| DoorHandle | (-0.466, 1.318, 1.958) | rides with Door, pulls about x |
| SteeringWheel | hub (0.128, 0.891, 2.458), rim r 0.170 | turns about its local z (column axis -0.91, 0, 0.42) |
| Joystick | base (-0.272, 0.600, 2.198) | tips about x and y |
| Lever_1 / Lever_2 | base (-0.442 / -0.512, 0.580, 2.198) | each tips about y |
| Pedal_Inching / Pedal_Brake / Pedal_Accel | (0.470, 1.091 / 0.961 / 0.741, 1.618) | each tips about y |
| Mirror_L / Mirror_R | arm root (0.610, 1.332 / 0.450, 2.525) | folds about z |
| Beacon, Lamps, RoofGuard, Steps, GrabHandle, CabLining, SteeringColumn | - | static |

IK empties: IK_Seat_Driver (-0.372, 0.891, 2.058), IK_Back_Driver (-0.632, 0.891, 2.378), IK_Hand_L/R (0.128, 1.061 / 0.721, 2.458),
IK_Hand_Knob (0.128, 0.971, 2.601), IK_Hand_Joystick (-0.272, 0.600, 2.398), IK_Hand_Lever_1/2 (-0.442 / -0.512, 0.580, 2.418),
IK_Foot_Inching / Brake / Accel (0.360, 1.091 / 0.961 / 0.741, 1.778), IK_Step_1/2 (-0.038, 1.451, 0.526 / 0.986),
IK_Grab_Low/High (-0.656, 1.348, 1.588 / 2.436), IK_DoorHandle_Out (-0.466, 1.348, 1.958), IK_DoorHandle_In (-0.426, 1.238, 1.958),
IK_HeadLamp_L/R, IK_Hand_DoorGlass. The driver gets in from the left (+y) door. Points are from the build log (`INFO` lines), not tried with a person.
Known: the tilt-cylinder rod eyes sit on Meshy's carriage lugs (touch, by design); the steering wheel sits 0.5 m ahead of the seat point - check
the reach when the cab inside is modelled.

## The X-way mover model, as built (2026-11-26, imported, not run)
`Art/XWayMover/make_xwaymover.py` (+ `xwaymover_details.py`, `make_xwaymover_maps.py`, `render_xwaymover_check.py`) -> `xwaymover.glb` ->
`Content/Babylon/XWayMover`, parts listed in `Data/babylon-xwaymover.json`. A stand-on electric ULD platform vehicle of the HUBTEX X-Way Mover
class (X-Way Mover 70 / 140: 7 / 14 t, 360 deg HX steering, 2,500 mm platform, electro-hydraulic roller deck): a lifting roller deck that
takes a 10 ft pallet, four steered wheels, a stand-on platform at the rear end. One is parked (static) in the export build-up area behind the
crate fetcher (`Airfield.cpp`, x 56.25, y 19.6, lengthwise along y). Driving, the operator, controls and IK use are later work.
Axes: x forward (deck end at +x, stand at -x), y left, z up, metres; origin on the ground halfway between the axles. Size 4.51 x 2.59 x 1.80 m
(deck 3.47 m long, 2.50 m wide, deck top 0.906 m, roller tops 1.028 m; tyres 0.71 m solid). 170k faces; 0 surfaces fight (`Tools/find_zfight.py`).
Materials: M_XWayMover_Body (Meshy texture, cleaned: logos and the embossed side lettering removed) plus Rubber / Blue / BlackSteel / Chrome /
RimGrey / RollerSteel / Tread / HatchGrey / Screen / EStopRed / SignalYellow / LensClear / LensAmber / LensRed / BlackPlastic. No glass.
Modelled again: 4 round wheels (solid tyre, 15 in rim, 8 nuts) with steering yokes, the deck plate with 12 rollers, rails, end stops and centre
guide, the stand base and the deck end wall facing the operator (Meshy's were crumpled), the tread-plate stand floor, the side bands (Meshy's
carried embossed brand lettering), battery hatches with handles, head / indicator lamps, beacon, control column with console, handrail, rear step.
Layout choice: Meshy put the column at the rear of the stand; it now stands at the front so the operator faces the deck.
Cycles check renders (builder's own look): F:/ADP-Renders/xwaymover/ (front34, side, rear34).

| Part | Pivot (game m) | Moves |
|---|---|---|
| Wheel_FL / FR / RL / RR (d 0.71, 0.22 wide) | axle (+-1.043, +-1.125, 0.354) | spin about y, steer with the yoke |
| SteerYoke_FL / FR / RL / RR | kingpin (+-1.043, +-1.125, 0.738) | turn about z, 360 deg |
| Deck | bottom centre, bottom z 0.833 | lifts along z (about 0.10 m) |
| Roller_1..12 (r 0.055) | axis x 1.735 / 1.229 / 0.757 / -0.443 / -0.908 / -1.381, y +-0.625, z 0.973 | spin about y, ride with Deck |
| SteeringWheel (rim r 0.13) | hub (-1.855, -0.120, 1.601) | turns about its local z (-0.53, 0, 0.85) |
| Lever_DeckLift / Lever_Rollers | base (-1.839 / -1.762, 0.200, 1.537 / 1.584) | each tips about y |
| EStop / HornButton / KeySwitch | (-1.873, -0.25, 1.515) / (-1.745, -0.25, 1.595) / (-1.745, 0, 1.595) | press along the console normal |
| Pedal_DeadMan | hinge (-2.095, -0.150, 0.464) | tips about y |
| Hatch_L / Hatch_R (+ HatchHandle_L/R riding with them) | bottom edge, y +-1.247, z 0.26 | fold out about x |
| StandBase, StandFloor, ControlColumn, Handrail, Step, Lamps, Beacon, SideBands, Body | - | static |

IK empties: IK_Stand_Operator (-2.215, 0, 0.464), IK_Foot_L/R (-2.215, +-0.150, 0.464), IK_Foot_DeadMan (-2.165, -0.150, 0.504),
IK_Hand_L/R (-1.855, 0.010 / -0.250, 1.601), IK_Hand_Knob (-1.797, -0.060, 1.696), IK_Hand_Lever_DeckLift / _Rollers (-1.908 / -1.831, 0.200,
1.647 / 1.694), IK_Hand_EStop (-1.891, -0.250, 1.545), IK_Hand_HornButton (-1.752, -0.250, 1.605), IK_Hand_KeySwitch (-1.751, 0, 1.603),
IK_Grab_L/R (-2.275, +-0.860, 1.314), IK_Step_1/2 (-2.505 / -2.245, 0, 0.237 / 0.464), IK_HatchHandle_L/R (0, +-1.30, 0.65), IK_HeadLamp_L/R.
There is no seat (stand-on); the operator gets on over the rear step, through the open back of the handrail. Points are from the build log
(`INFO` lines), not tried with a person.
Known: the deck lift cylinders are not modelled (the deck sits on the body; lifting only moves the part); the steering yokes only sit in the
wheel arches - a full 360 deg turn of a 0.71 m wheel sweeps past the body side (the real machine's wheels sit further in); no tail lamps on the
stand end; the deck top (0.906 m, rollers 1.028 m) is not yet checked against the terminal roller beds.

## Your office: owner's chair, "Your office" spawn, calling staff in (2026-11-26, compiled, not run)

- Owner's chair reserved: `FSeatSpot::bOwnerOnly` (seat node `OC_SitPoint`); `ASeats::ClaimSeat` refuses it and `ASeats::Usable` is false for it, so no seat finder (PaxFlow, People, riders) ever offers it. Only you sit there.
- Holomap button "YOUR OFFICE" (`AADPHUD::GoYourOffice`): you stand behind your chair and `ASeats::SitYours` sits you on it (the seat's sitting IK); a walking key stands you up.
- "Call them into your office" in the talk menu of any hired staff member in 3D (`UOfficeCall`, Source/.../OfficeCall.cpp). Free staff only (`UStaffPeople::CallIn` claims them, job "called to your office"; busy ones are logged and not called). Their body at their place is hidden; a visitor with the same face is made 9 m along the staff corridor while that spot is out of your view, walks to the door, knocks (made-up knock sound), opens it, walks in, shuts it, goes round the furniture to the visitor's chair (waits if you or the dog are in the way) and sits with `SitOn` (side step). The talk opens once you are within 7 m. When it ends they stand, go out the same way, shut the door and walk off; out of view the visitor goes and their own body shows at their job again (`UStaffPeople::CallOver`).
- Knock and door by hand (2026-11-26, compiled, not run): `UPaxAnimInstance::SetReach` (two-bone arm IK, the hand turned to a palm/finger frame, the fingers curled; knuckles or grip point from the rig's middle finger). The visitor raises the right fist to the leaf's corridor face and knocks three times on the sounds of a real recording (Freesound 448359, CC0: Art/Sounds/Office/SOURCES.md, `/Game/Office/Sounds/Knock`, played at the door with 15 m falloff so it is heard in the office). `UOfficeCall::DoorByHand`: they stand half a metre off the face of the handle they use (Door_HandleOut pushing it open / pulling it shut from the corridor, Door_HandleIn pushing it shut / pulling it open in the room), the hand on the handle as it swings (`ABabylonModel::StaffDoorPoint`), and the leaf only moves (`StaffDoorHold`, the door's own tick then leaves it alone) while the hand is on it and they are in place; round the open leaf's free edge with 45 cm to spare. 15 s without getting there: warned and the door's motor does it.
- "Call to my office" from everywhere: the staff list on the PC, laptop, phone and tablet (sim-crew.ts, bridge action `office`), a line by anyone with conduct reports, and the talk menu all go through `UOfficeCall::Ask`: called now, or queued while they are at a job or somebody else is called in (the line says which; the row shows "On the way" / "Busy - comes when free"); the queue is tried every 10 s and drops anyone no longer at the airport.
- Not done yet: the path points, hand positions and knock timing are not checked in a run; the knock sound needs `Tools/import_office_sounds.py` run in the editor if `Content/Office/Sounds/Knock.uasset` is missing (logged once).

## Hangar tow (to-do 311, step A)
- A C or D check of ours at our airport (Sim/ADPMaint): HangarTow.cpp has the hangar tug and your hired crew tow it to
  the nearest free hangar. Key `TOW/<reg>`; the same calls as a pushback (Tugs.h `TowPlan`, `Push`, `Release`), so your
  own tow (step C) can use them with the same limits.
- From every stand (terminal, remote, cargo): a taxiway graph from the centre lines of Data/airfield.json, cut where lines
  meet or cross; shortest way from the stand's join on its lane (T, cargo K) to the hangar's on K (HangarTow `TowBuildNet`,
  `TowNetRoute`; route logged as spoken, e.g. "Tango, Papa 1, Alpha, Alpha 2, cross runway, Bravo 2 ..."). Pushed tail
  first straight back off the stand onto its lane, pulled along the route past the hangar, then pushed tail first onto the bay's new tail-first stop bar (Hangar.h `TailIn`, nose tyre D - 35.5 m in). 8 km/h, 5 in
  turns, easing to an exact stop. Wing walkers, beacon and nav lights (night) on; strobes, landing, taxi off. The door
  opens first (the tow holds until fully open) and shuts 30 s after the tug is clear; cold and dark inside.
- After the check: pulled nose first out and nose-in onto its own stand (or the first free one), handed back to
  ParkedAircraft (`Adopt`). Departures wait while it is towed (SimTraffic `Ready`).
- No crew: the tow waits; the reason goes to the log every 30 s, and the crew notices (`push:TOW/<reg>`).
- Blocks: a GPU still on is taken off by the handler first (`GpuDisconnect`); stand chocks, walkers not ready: the tow
  waits and logs why every 30 s (`Tugs: the hangar tow ... waits - ...`).
- Hangar chocks (HangarTow `Chock`, Tugs `TowChocks`): a walker (else the handler) fetches them from the hall's store and
  sets them fore and aft of the nose tyre and right main gear; the door shuts only once they are in. On the tow back they
  are taken away first once the tug is on; the stand's chocks go in again on arrival.
- Runway: the tow holds short 107.5 m from the centreline until nothing rolls, lands below 400 m or takes off
  (SimTraffic `RunwayBusy`), then 10 s more; departures hold while it is on the strip (`HangarTow::OnRunway`).
- Wing walkers: the tow slows to 2.5 km/h when one is over 4 m from his place and stops over 10 m (logged).
- Wingtips: the tow stops and logs when its A320 shape 3 m ahead comes within 3 m of another aircraft within 90 m.
- The hangar tug reaches remote stands by the apron planner and cargo stands along K beside the nose; hired walkers left
  north of the runway stay there and are let go (logged), never walking across.
- Tower radio for the crossing (hangar step 6, RunwayRadio.h/.cpp): at the holding point the tug driver (and each
  maintenance van's driver, GSEMaint VanCross) calls "<site> Tower, tug 1, towing <reg spelled>, holding short runway
  <in use> at <taxiway>, request crossing to the hangar"; the tower (one controller voice, bf_emma) answers "cross runway
  xx, report vacated" or "hold short runway xx, traffic landing/departing", the driver reads back and reports "runway
  vacated" off the far side. The read-back clearance gates the crossing; it is only given after RunwayBusy (and tows /
  vans on the strip) have been clear 10 s, and is cancelled ("hold position") if traffic appears before the readback.
  Driver heard in his own voice where he sits, the tower from the vehicle's radio (CrewVoice, ~30 m), subtitles near,
  every line logged "Radio: [...]". One frequency for all. Your own tow: at the holding point E calls (shown, not voiced),
  you hear the reply; on the strip uncleared = runway incursion warning + log + the tower's call. Untested in game.
- Not yet: landings
  waiting for a tow, the van ride for crew across the runway (stair crew still use HiredWay over it), the baked chock
  store staying full while its chocks are out, a tow running over a save; untested in game.

## Maintenance van (to-do 311, before step B)
- Art/MaintenanceVan: the cleaning van copied part for part (make_maintenancevan.py, materials MV_*); only new are white
  panels with navy MAINTENANCE lettering on both sides (MaintPanel_L/R, MaintWord_L/R) and on the right rear door
  (RearDoorR_MaintPanel, RearDoorR_MaintWord, moving with the door). The amber roof beacon is the van's own (Beacon_Base,
  BeaconLens, Beacon_Cap, IK_Beacon), lit by the GSE lamp system.
- GSEService.cpp table line Task "maint", points Data/maintenancevan-riders.json (the cleaning van's), home plan
  (-355, 1225) facing east on the hangar apron's north edge between hangars 1 and 2. No job asks for it yet.
- Role "ground" / EStaffTask::PushHelp for now (no mechanic role yet). Step B: the brake rider drives it to the stand and
  back; whether the route planner finds a way from the hangar apron is not tested yet.

## Brake rider (to-do 311, step B)
- GSEMaint.cpp. HangarTow asks AGSE::MaintRider each tick; the tug's push waits (logged every 30 s) until one hired
  crew member (maint job, MaxPeople 1) is in the cockpit and the jetway / stair is clear.
- He drives the maintenance van from the hangar apron and parks it right of the aircraft, 1.5 m past the wingtip
  (Lat -19.5, Aft 8), then walks round behind the tail to the left side.
- Jetway stand: the jetway docks to the tow aircraft (it now carries the stand/A320 tag); he climbs the jetway's apron
  service stair (SvcUp, like the cleaners), not through the terminal - staff have no terminal route from the hangar.
  The jetway then undocks.
- Other stands: a passenger stair is called to the front left door if none is there; he climbs it, the stair leaves.
- Aboard he is hidden and attached to the aircraft; lights from his arrival: beacon on, nav at night, strobes off.
- Back at the stand (MaintOff) he gets off by jetway or stair, walks to the van and drives it home.
- Hangar stair (GSEHangarStair.cpp): one copy of the open passenger stairs per hall (same model, same table line), parked
  inside against the side wall on the aircraft's left, 2.1 m from the wall, 10 m behind the nose tyre (clear of wingtip,
  tail and door track). Its jobs are ordinary stairs jobs whose StandX is the hall's key; only that hall's stair takes them.
- Called while the tow brings the aircraft in (door open): two hired ground crew walk in (they wait outside while the
  door is shut), board, and once the aircraft stands in the hall drive a curve to the front left door; StairsWork docks it.
- The rider climbs down as at a stand (MaintClimb) and waits by the side wall behind the stair, visible; the stair backs
  off into its place (waits if anybody is within 7 m), its crew walk out, then the hall door shuts (HallBusy).
- Tow back: the stair to the door again, the rider up, the stair parked, then the tug comes in. No van fetch: the van
  stays at the stand. Not yet: the hall walk-in uses HiredWay (no path round the hangar apron), untested in game.

## Hangar tug (to-do 311)
- Art/HangarTug: the pushback tug copied as it is (no marking yet), Content/Babylon/HangarTug, 0 flickering pairs.
- One only, on place 11 of the vehicle area (by the bus chargers, nose out), kept for it: `"fixed": "Hangar tug"` in
  Data/vehicle-area.json. Not spawned where there is no vehicle area (no remote stands): then no hangar tows.
- Tugs.cpp `Assign`: a `TOW/` key goes only to the hangar tug (parked, free, your hired crew); stand tugs never tow.
  Stand loops (chocks, GPU, arrivals, you) skip it; the stand's own GPU and chocks stay with its own tug (`StandTug`,
  `JobTug`: its tow crew takes them off).
- Its driver walks to it the vehicle area's way (AGSE `DepotGo`), the handler to the stand (`SafeWay`); after the job
  the driver walks back by `DepotBack`.
- TugTow.cpp `HangarOut`: out of its place the depot's own legs, then to a stand round the apron's things (AGSE `Apron`)
  into the stand tug's way in, or to the hangar down the road onto T and the tow's taxiways. No way yet: retries every 5 s.
- `HangarHome`: from the hangar along the taxiways to the road, or from a stand by `Apron`, then the depot legs, reversed
  into its place. Beacons flash while it runs (Lamps). Not yet: you drive it, a HANGAR marking, an old save with a vehicle
  on place 11, any run in the game.

## Your own hangar tow (to-do 311, step C)
- The hangar tug has a seat ("hangar tug", AGSE `TugSeats`). Its coupling is at the nose of the aircraft waiting for its
  tow (`AHangarTow::YouFit`, TugYou.cpp `YouHook`): the same three steps (bar head, bypass pin, headset).
- Tugs.cpp `Assign`: if you coupled that aircraft and are still there, the `TOW/` job is yours (`bYouPush`). The ATC talk,
  the stand's ground power and chocks (`PushYou` on the stand tug) and the brake rider are the same as for the crew.
- HangarTow.cpp `YouRun` (every frame of your tow): you steer, and `ATugs::YouTowFrame` keeps the aircraft on the bar.
  It stops you for the runway hold-short (busy, then 10 s standing), a door not yet fully open (sent up within 40-60 m of
  the hall), the walkers (> 10 m stops, > 4 m caps 2.5 km/h), the hangar chocks and wingtips (reverse only). The cab line
  says why, or the distance to the stop mark.
- ServiceDrive: 8 km/h, 5 km/h with the bar turned past 8 deg.
- E at the tow bar ends the tow if the nose wheel is within 0.5 m and 3 deg of the mark (`YouEnd` -> `Finish`).
  Otherwise a hint says how far short or past, aside and turned. You uncouple by hand as after a push.
- Left 2 min and 40 m: the crew take over (`YouTake`). `Rejoin` puts the job back on the nearest leg point that faces
  the same way, within 40 m; further away it waits and logs it.
- Not run in the game yet: the coupling distance at the nose, takeover, tow back, lamps while yours.

## Van rides across the runway (to-do 311, 2026-11-26, compiled, NOT run)
- Three maintenance vans every new game ("maintenance van 1-3", one entry), parked nose east between the hangars at plan
  (-385, 1225), (-350, 1225), (-205, 1225); counted as owned from the start (bridge "owned" list, with the hangar tug).
- Nobody walks across the runway: the hall stair crew (to the hall and back), the wing walkers left north after a tow, and the
  brake rider if his van is across take any free van on their side (`AGSE::VanRide`, GSEMaint.cpp). Waiting is logged.
- Seats: the first at the wheel (driver's door), up to three behind through the sliding door, one at a time.
- A van crosses only at the tows' crossing (`AHangarTow::Crossing`): it holds short until `ASimTraffic::RunwayBusy` and no
  tow is on the strip for 10 s; while it is on the strip departures and tows hold (`AHangarTow::OnRunway`, `VanOnStrip`).
- Service jobs: a van on the hangars' side crosses first (SvcApron), and home over the crossing (SvcDriveHome).
- Not built: wing walkers still walk beside the tow across the strip (they follow the aircraft); no crossing known before
  the first hangar tow was planned - vans wait (logged).

## To-do 318: vehicles owned (native page)
- One list of every vehicle you have: `ADPOwned::List` (VehiclesOwned.cpp) - service vehicles, baggage tractors, belt loaders,
  maintenance vans (AGSE), pushback and hangar tugs (ATugs), fire trucks; bought ones still on their way show "being delivered".
- Per vehicle: condition (GSEBreak wear: 100 % new, 0 % at the old-age hours/km), state (at work / parked / broken down /
  written off) and place (own place, vehicle area, stand, hangar, fire station, runway strip, apron).
- Native Slate page (UI/VehiclesPage.cpp), opened from the "Vehicles" icon on the laptop/tablet/phone desktop (ue.adp.vehicles);
  grouped by kind with counts, a Buy button per kind with the price, greyed with the reason (no money, no free place, no place
  for this kind). Buying goes through ADPGround::BuyVehicle, delivered by GSESpare.
- Kinds with no vehicle-area place (pushback tug, hangar tug, baggage tractor, belt loader, maintenance van, fire truck) are
  bought beside their own kind (GSEExtra.cpp): along the row by length + 1.5 m, or beside by width + 1.5 m, never on the runway
  strip, taxiways, roads, stands, red lines, walls or another vehicle; the Buy button says why when there is no spot. Brought by
  the kind's own spawn code when nobody sees the spot; joins the kind's pool (bSpare stays false, the crew use it as their own).
- Tugs and fire trucks keep wear now (GSEBreak.cpp WearOthers: hours on/moving, km): the page shows their condition; they do not break.
- Gaps: a career switch without a new level does not put the bought extras away; the hangar tow's other code still uses the first hangar tug.
- HangarTow Crossing is now worked out at the start (first hangar to a stand), so the maintenance vans can cross from minute one.

### Hangar: check length, Realism, saving (to-do 311) - 2026-11-26, built, not run
- Settings > Realism > Maintenance time: Quick 30 min / Fast 1.5-3 h by fault (default) / Real. Stored in GameUserSettings [ADP.Realism] MaintTime (ADPMaint::MaintTime / SetMaintTime).
- Faults (ADPMaint::Faults): engine 3 h, gear 2.5, brakes 1.5, flaps 2.25, spoilers 1.75, cargo door 2, tail strike 3; A/C/D checks 2/3/3 h. Real lengths: engine 36 h ... tail strike 96 h, checks their rule length.
- A check fixes CheckFault, CheckStart and CheckLenH when it begins; changing the setting affects only new checks. Game time.
- Faults found in flight (ADPFlightsModule) set FaultDue; an "F" check puts it right where it lands, in a hangar if we have one; if it can't start, the aircraft is grounded and it is tried again each half hour.
- Every check kind is towed to the hangar now, not only C and D checks.
- Saving: FADPAircraft::HangarIn is saved; AHangarTow::Restore puts it back in its hall after loading (chocked, check time kept). An aircraft on its way out starts its tow again from its stand.
- Not run: the settings tab, the lengths, the restore after load.

### Hangar: maintenance page on every device (to-do 311) - 2026-11-27, compiled, not run
- Private/UI/MaintPage.cpp: native page, "Maintenance" icon beside Vehicles on laptop, tablet and phone desktops
  (laptop.ts key `uemaint`, main.ts `__ueMaint`, UADPBridge::Maintenance, AADPHUD::OpenMaint/CloseMaint, MaintBox).
- One row per aircraft of ours: registration, type, condition, where, state (flying / at stand / waiting for the tow /
  being towed in / in hangar X / being towed out - AHangarTow::TowOf), check or fault with game time left and a bar.
- Send to hangar (our airport, not flying): A/C/D or its FaultDue, a free hall or "first free", price + length from
  ADPMaint::Quote (StartCheck's sums without paying, current Realism). Refused: not enough money, flying, already in a
  check, no free hall (or Quote/StartCheck's own reason). Starts via ADPMaint::StartCheck.
- FADPAircraft::HangarWant (saved): HangarTow::Start takes that hall if no tow holds it, else the nearest free; cleared
  when it is in the hall. AHangarTow::HallTaken = a hall a tow holds.
- Only a game run can prove: the icon shows (web bundle rebuilt at release), page layout on the phone's small screen,
  the chosen hall really used, the bars and times following game speed.

## Mechanics as built (to-do 311, 2026-11-27, compiled, NOT run)
- Job table: `mech` (Mechanic) now comes in 3D on shifts, like the other ramp staff (same faces, same hi-vis), offered by the hiring pool. Pay 1450 USD/week before the region factor (CH x1.12, about CHF 6,200 a month).
- New game: 2 early, 2 late, 1 night (Data/beginners.json). ADPCrew::Need("mech") = per base, the biggest A-check crew of the types there.
- Sim (ADPMaint): a check starts only with enough FREE hired mechanics at that place (on duty there, less the crews of checks already running: FADPAircraft.CheckCrew). Too few: it waits, FADPAircraft.MaintWait says why, one note per change, and the Maintenance page shows it. No outside team any more.
- 3D: duty Mechanic, task Maint. The maintenance van's brake rider is a mechanic. GSEMechanics.cpp: once the aircraft is in the hall, up to 4 more of its crew ride a van across (or walk the hired way on the hall's side), wait for the open door, walk in on the side away from the hall's stair and stand in a row 7 m right of the centre line beside the nose. The door stays open while they walk (HallBusy). When the check is over they walk out (door opened if shut) before the tow back starts (MaintBack holds, at most 20 min), then ride home by van.
- Talk / Call to my office: the pool's own IdOf / CallIn, nothing new.
- Next: they work at the fault (place, poses); check the far-side row is clear of walls/objects in each hall size.

### At the fault (hangar step 4, 2026-11-27, compiled, NOT run)
- Data/aircraft-workpoints.json (Tools/make_aircraft_workpoints.py): per type, places for each area (each engine, each main gear/wheels, nose gear, inner/outer flaps, spoilers, fwd/aft cargo door, avionics hatch, tail), metres, nose wheel at the root, x right, y aft; facing, hands height, role hold/fasten; keep-out boxes (gear legs, engines). A320, A319, A321 filled from published dimensions.
- Other types: the entry of their model (all use the A320 model today), else the A320's scaled to the model's real bounds, 4 engines from aircraft-types.json (logged once). No code change for new types.
- Crew per job in ADPMaint::Faults (CrewMin/CrewMax/Areas): wheels 2, gear 2-4, flaps 2-4, spoilers 2-3, cargo door 2-3, engine 4-6, tail strike 3-6, A-check 4-8 (narrowbody A rule now 4, widebody 6), C 8-16, D 12-24 (routine: rule's number x table spread). HandsFor: the check takes up to its most of the free mechanics; time x least/hands (Real and Fast). CheckCrew = hands taken.
- 3D (GSEMechWork.cpp): up to 7 besides the brake rider; a fault = one side (same side per registration), a routine check = all areas, pairs by turns. Places inside the hall stair or another's place are skipped. Walk: ATugs::Around with AGSE::WalkOutlines (vehicles + the hall aircraft's gear/engines while a check runs); vehicles still use Outlines only. Stopped > 1 m short = warned.
- Work: simple pose loop on hooks (holder: both hands steady at the part; fastener: one hand turning a tool, looks at it). Full job animations, work stands for flaps/tail (hands now capped at 1.95 m) and tools/jacks: later.
- Not verified: everything in a run (places vs the real model and hall walls, walk round the gear, poses).

### You at the fault (hangar step 5, 2026-11-27, compiled, NOT run)
- GSEMechYou.cpp: within 1.5 m of a free work place (a check running in a hall, or a fault/check of yours still waiting for crew where the aircraft stands, model tagged SIM/<reg>) the prompt "E / X  Work here (place, hold/fasten)" shows (native Slate, ADPHUD); E / X takes it.
- ADPMaint::YouJoin/YouLeave/YouMay: you are one pair of hands like a hired mechanic, up to the job's CrewMax ("full crew" otherwise). Running check: time left x hands/(hands+1); leaving: back. Waiting job: StartCheck tried at once with you counted (starts if you were the missing hand), else it waits with you there. CheckCrew stays hired-only; your hands are not saved.
- A mechanic still walking to your place gets another free place of the job (shared FMechSpot per man) or stands by in the row; a place a mechanic stands at is never yours.
- At work: your arms run the mechanics' own loop (AGSE::MechHands, SetArm/SetArmL); E / X again, walking > 1.5 m away, the aircraft moved (tow to the hall) or the job ending leaves. Every take/leave/start logged ("GSE: you ...", "Maintenance: ... you ...").
- Not done: outline glow on a work place (no part mesh there yet), body lean / full work pose for you (arms only), a stood-by mechanic going back when you leave, a pause if you leave a check nobody hired is on (it goes on at one pair's pace, logged).
- Not verified: everything in a run.

### Hangar clear path (owner 2026-11-27)
Nothing stands in the aircraft's way when it is towed in or out of a hall. Before a tow the mechanics move every stand, jack, cart, ladder, tool chest and the hangar stair out of the swept path (wingtips, tail, nose plus a margin) to wall spots, and people step clear. The doors open and the tug moves only once the path is checked clear; otherwise the tow waits and says why. After parking, chocks and doors closed, the equipment is moved into place at the fault, and all moved away again before the tow out. The player uses the same rule.

## Town coach hub, departures (to-do 373 step B, 2026-11-27, compiled, NOT run)
- ATownHub (Source/.../TownHub.h/.cpp): departing passengers appear unseen along the hub shelter (roads.json TOWN-HUB) and come by coach.
- Timetable: every walker is booked on one coach run worked back from the flight: at the terminal adp.TownHubBufferMin (120) before, 7 min drive + 5 min margin; each run a random 0-90 s delay and 41-50 km/h. They appear 10-18 min before their run leaves.
- Missed coach (still at the shelter or walking when the bays shut, no seat, bays full, no coach free): logged with why, rebooked on a later run in time, else home unseen.
- Drivers are the coach operator's own (appear unseen by the door), not airport hired staff - owner to decide.
- At the terminal: off, own bag from the bay, then PaxFlow::FromCoach (check-in bag, desks, security, gates as before).
- Fallback: adp.TownHub 0, test runs, no hub data, no coach or no loop: the old airport spawn, logged once. Taxis: ATownHub::TaxiFor hook only.
- Arrivals back to town: step C.

## Town coach hub, arrivals + step B fixes (to-do 373 step C, 2026-11-27, compiled, NOT run)
- Arrivals: at their way out (EDo::OutCarPark) PaxFlow::OutToCoach books them with ATownHub::BookArrival. A run leaves the terminal 8-14 min after its first booking (sooner when full), plus 0-90 s late.
- A coach at its terminal stand takes the run. The driver gets in, then out at the door, and opens the bays. Passengers board as at the hub. SendOnRoute(true, bay) drives the one-way loop forward; it reverses only when boxed in.
- At the hub: off, bag from the bay, PaxFlow::HubExit walks them to an unseen shelter spot (SpawnSpot) and removes them once nobody sees it.
- Coach reuse: a coach stays parked in its hub bay (bAtHub) while a departure run is due within 25 min. Dispatch picks it first and it boards right there. Otherwise HubIdle sends it back empty (ToHome). No new coaches are spawned.
- Fix 1: every walk to the coach door and out of the hub is a PaxFlow walk (HubWalk: walking-map path, Held, Idle). The riders take over only at the stop place (waiter phase 9).
- Fix 2: one bag model kind (0..3) all the way: hub mesh, riders GiveBag(kind), PassengerDrop(kind); arrivals keep their belt bag's kind (PaxBagKind).
- Fix 3: Retime moves runs that have not boarded yet with the flight's DepT (PaxFlow::DepOf). EarliestSpawn keeps passengers of a run that moved later from appearing early.
- Fix 4: Rate comes from UADPSim::Speed() (no frame-time measuring). Runs that have not left are re-timed when the speed changes (the drive is real time).
- Not verified: navmesh at the hub and coach stand (off the mesh, Follow walks straight and logs it), behaviour at 5x/10x, coach reuse.

## Stress walk pathing: jetway and baggage hall (2026-11-28, compiled, NOT run)
- Cause, jetway to its cab and back: every jetway stood at rest (no aircraft), but the walk's sleeve points were fixed plan
  points of 11-16; past the first they lay outside the tunnel, the walk found no way and set the walker down, once on the
  apron under the rotunda, where "back to the rotunda" was blocked at (-5030, -9696, 100) by J-1's rotunda column (Jetways model).
- Fix: the to-cab, back, service stair and night-cab legs are laid out from the rig as it stands when they start
  (Frame, CabView, ServiceDoorFrame, ServiceSteps; floors traced from chest height); the service door is opened first.
- Cause, baggage hall: the route ran on z 60, over the baggage carts (CART-002 at x -28, CART-001 at x -60). Now on z 58.2,
  the free strip between the belts (z 57.05) and the carts (z 59.3).
- Only a game run can prove: no "no way found" at these parts, the tunnel floor traced right at rest, the stair walk,
  the night cab spot; the A380 gate and the gate walkway east retries were not looked at.

## Coaches: speed rules and the arriving test (2026-11-28, compiled, NOT run)
- Cause (Views.log 05:51): drivers MH_070/071/072_ground do not exist (070-072 are pilots), so coaches 0, 1, 2, 6 never got
  one (and each try cost about 150 ms a frame). Coaches 3-5 had drivers but the coach 25 m in front blocked their way (RouteFree).
  Also, the lead coach 6 had no driver, so nobody could go. Fix: drivers are 076-081/090 ground crew (Coaches test, TownHub, CoachIKTest).
- Views "coach terminal" holds the steps only until the lead is off. The others go as their way frees. The reason each one waits
  is logged when it changes. "coachwait home" also waits for the ones not yet sent.
- Speed (game): the loop's limits per path point (ACoaches::RouteCaps). The open road is 85 km/h. The town hub's streets
  (within 60 m) and the airport (inside the airfield boundary) use the run's limit, at most 50 km/h.
  Riders::Drive brakes gently (0.5 m/s2) well before a lower limit. Speed and limit are logged per coach every 4 s.
- Test camera: one held look tracks the lead from behind (150 deg) all the way to its stand. Static shots come only before and after.
- Only a run can prove: drivers appear unseen and are seated, the convoy order, the gentle braking, and the camera staying clear of posts.

Fire turnout by its own crew (2026-11-28, compiled, NOT run): Private/FireTruckCrew.cpp, AFireTruck::CrewIn. A ground-crew
person at the driver's door climbs in by the truck's own climb on their own body (no player, no second system), then the
truck drives its route by itself (FollowRoute: eased to a stop at about 1 m/s/s, a gap kept to a truck ahead going the same
way). The views test's `fire crew` / `fire out` / `firewait <s>` (PerfViews.cpp) send both trucks (the station's full set,
docs/fire-station/SPEC.md) in turn to the taxiway A hold, round on taxiway A and back to the forecourt, nose to their bay.
Not built yet: reversing into the bays, the crew getting out again, hired fire people taking this place.

## Door points on the FlightGear A320 (2026-11-28, compiled, NOT run)
- Tools/make_aircraft_doors.py measures every door on Art/A320/A320.glb (L1, L4, R1, R4, Cargo1 fwd, Cargo2 aft, Cargo3
  bulk) and writes Data/aircraft-doors.json: frame, skin + sill + turn + outward direction, hinge, handle out/in (hand IK
  open/close), outside stand (0.6 m out, sill height), inside stand, dock (5 cm off the skin). Order kept: 0 L1, 1 L4.
- Passenger handles = the handle placard decal aft of each door's middle (hinges are forward); cargo doors have no handle
  part in the model: 15 cm up from the lower edge's middle (Airbus layout).
- Reader: Source/.../AircraftDoors.h/.cpp (ADPDoors::Find, AlongM, NoseY). Users: GSECater (R1/R4, ambulift too),
  GSEStairs (own reader, L1/L4), GSELoader + GSELoaderYou (bulk door middle), JetwayRigs SetDoor (L1 of a measured type),
  Tools/make_aircraft_workpoints.py (cargo door work points from the frames).
- Left: nobody puts a hand on an aircraft door handle yet - A320Parts opens the doors from the turnaround tasks; a crew
  hand-IK step at HandleOut/HandleIn is the next step. ADPGround's ground-gate guess still uses its own L1 estimate.

## Lip sync for everyone who speaks (owner STANDING 2026-11-29)
- Source/.../LipSync.h/.cpp, started only from CrewVoice.cpp Play (Chatterbox pieces and Kokoro): every speaker with a
  face gets it, future NPCs too. Words -> misaki phonemes (ADPG2P::Phonemize) or spelling rules -> 16 visemes, spread over
  the speech of the PCM (10 ms loudness; silences >= 150 ms split phrases matched to punctuation), jaw by loudness and mood
  gain, ~70 ms blend window, closed at rest, eased shut 0.12 s after the sound stops; removed when the speaker goes.
- Drives the MetaHuman face's CTRL_expressions_* (jawOpen, mouthLipsTogether/Purse/Funnel/Press, mouthCornerPull/Narrow,
  mouthStretch, mouthLowerLipBite/Depress/RollIn, mouthUpperLipRaise, tongueOut, tongueTipUp) through UTalkFaceAnim, now
  shared with TalkLook's eyes (Users bits 1 eyes, 2 mouth; given back when neither). No rig logic: jaw bone fallback; no
  face: ADP_WARN once per mesh. Only speakers tick (FTSTicker, gone when nobody speaks).
- Needs a run: the shapes' strengths (LipSync.cpp LsShape table) and the jaw bone sign are unmeasured.

## Deboarding from the A320 cabin (2026-11-30, compiled, NOT run)
- PaxDeboard.cpp: an arrival at a jetway gate with an A320 cabin seats its walkers in random free seats (sitting IK) and
  its crew at their places (pilots in CPT / FO, cabin crew at PaxCrew's Places) before door L1 opens.
- Off once docked and L1 open (CabinGate): front rows first, aisle seat before middle before window, one stands only when
  the aisle 1.1 m beside their row is free; in the aisle nobody passes the one in front (boarding's queue, reversed).
- At the door each is handed to the old jetway way (ArrCab / ArrWay, EDo::ArrIn); the door spot one at a time.
- Cabin crew after the last passenger, first officer next, captain last; then off duty to an unseen gate-room spot.
- No cabin found when docked: SpawnArr as before. Walkers beyond the seats: SpawnArr after the cabin's passengers.
- StandUp now puts a cabin sitter back where they sat down from (People.cpp CabStand), not 84 cm into the seat ahead.
- ChainTest stage 3 with -ChainGate: ends 30 s after all walkers and crew are off at ChainFocus, "deboarding stuck" after 10 min.

## Cabin cleaners use their kit (2026-11-30, compiled, NOT run)
- Van: m0 opens the rear doors by hand; once every cleaner has taken their kit (and the deep one is out), m0 shuts them (SvcManAt).
  Back at the van: m0 opens them; anyone else still facing shut doors after 60 s opens them by hand (SvcReturn) - no reaching through.
- Put back in reverse order of taking: the full bag into the cage, then the roll from the hip clip, then the next man (SvcTake).
- At each row (SvcCabRow): the roll holder tears a bag off the roll once (left hand), the roll goes onto the hip clip (SvcKitBag);
  the caddy is squatted down on the aisle floor, the vacuum stood up there (SvcKitPut) and both picked up before moving on.
- Bag holder: pocket rubbish into the bag held open in the left hand, tray wiped and belt crossed with the right; the bag fills per seat.
- Vacuum: both hands, head along each side's leg room (aisle, window, aisle) and the aisle behind (SvcKitVac).
- End: full bag moved to the right hand so the left takes the stair rail (SvcCabin). Carried vacuum now held by the wand (KitGrip).
- Hold: 0 right hand, 1 left, 2 laid/worked (W, WQ), 3 hip clip. Empty bag = its own model (2026-11-30): `Stock_BagEmpty_0..1` (items 6, 7; spec `Liner` = {6,-1,-1,7}; never shown at home), an open 55 x 90 cm bin liner held at one rim point (origin), 0.14 x 0.50 x 0.66 m hanging; shown folded at the tear and shaken open, filled per seat by scaling to (1.9, 0.9, 0.86) at 60 seats, swapped for the full bag where the hands meet to tie it (SvcKitHand's Swap).
- Not verified: baked kit rotations vs Blender mirror, vacuum head on the floor, hand-to-handle fit, bag look.

## Apron crew radio headset worn (2026-12-02, compiled, NOT run)
- Model Art/ApronHeadset imported (/Game/Babylon/ApronHeadset, Nanite, 9 meshes, 0 flicker pairs). Mesh bounds in Unreal: CupL extends to -x, boom forward (-y): (x,-y,z), not mirrored.
- Worn by ground, fuel, catering, marshaller (`APaxProps::ApronRole`): StaffPeople::Body, TugCrew drivers/handlers and walkers call `APaxProps::Headset`.
- Same prop system as the passengers' phones (PaxProps.cpp, kind KHeadset): one instanced list per part, placed from the body's `head` bone every tick; no phone props for them.
- Fit per face asset (reference pose): FACIAL_L/R_Ear bones give the head width and ear line, the face mesh's top the crown (+6 mm hair). Cups slide out (-1..+3 cm), band spreads with them, band slides +-2 cm; the rest moves the cups off the ear line (warned past 1.5 cm).
- Kit measured at load: cups, band, boom centres give up/front/boom side; logs "boom on the wearer's LEFT" or warns MIRRORED.
- Cable not drawn: no belt radio yet (a radio + cable to it is the next piece).
- Not verified: real fit on heads (picture run), ear bone names in our MetaHumans (log says "no ear bones" otherwise), band contact over hair.

## No snap back to the neutral pose (to-do 404 step A, 2026-12-04, compiled, NOT run)
- One shared pose-snapshot blend, `Public/PoseEase.h` + `Private/PoseEase.cpp`, used by both body instances
  (UPaxAnimInstance and UDriverPoseAnim), so passengers, staff, crew, riders and walkers all get it.
- Body handed from one instance to the other (every DriverPose action begun or ended, StaffPeople/TugCrew/People/
  VehicleRiders/PaxApron/ADPWalker): the instance letting go keeps the pose shown, the next eases from it over 0.3 s
  (smoothstep), also through an in-between plain single-node instance.
- Animation asset swapped on the single node (ADPWalker fall <-> move): eased the same way.
- A DriverPose handed pose that jumps more than 15 deg (or 600 deg/s) on any bone in one frame: eased.
- Body yaw jumping more than 10 deg (or 540 deg/s) in one frame without a big move: shown as a smooth turn on the root.
- Twist (shoulder turn) eased in the proxy. The ease goes under the idle movement, grip, hand and feet IK (unchanged).

## C4a - on and off duty through the crew section (to-do 406, 2026-12-05)
- One locker each (FADPPerson.Locker, saved with the career): GROUND rooms for the apron roles, CABIN for captain/fo/fa, CLEAN for cleaning/catering/security; -M/-F by person; lowest free number; full room logged (StaffShift.cpp GiveLockers).
- On duty (StaffShift.cpp CrewStep 1-5): spawned unseen outside D-F1-CREW-ENTRY, badge door, badge gate (hand IK on the reader, flaps open), corridor, changing-room door (badge), locker door opened by IK hand, 5 s change behind it, shut by hand; pilots/cabin to the briefing room (20 s), others up the spine, crew apron door, baggage hall lane z 53.6, their ramp room's baghall door (rooms 1-4 only), then the ramp room's old way out.
- Off duty (CrewStep 11-16): the same backwards; gone unseen outside the entrance.
- Furniture doors: every F1-CREW-*/DOOR and badge-gate FLAP is a hinged door (BabylonModel bFurn; FurnDoor/FurnDoorHold/FurnDoorOpen); E/X works on them; the closer never shuts on someone in the way.
- Staff-only: FPlanRoom.bStaffOnly (F1-/F2-CREW-* or "staffOnly"); PaxNav leaves them out.
- Not yet: civilian clothes/coat assets (logged once per face), staff using WCs/showers/benches, flight crews (PaxCrew, not hired StaffPeople) through the section - C4b.

## C4b - flight crew through the crew section, civilian clothes (to-do 406, 2026-12-05)
- Same StaffShift chain (CrewStep/CrewLegs), no second one. UStaffPeople::Flights holds pilots and cabin crew (FlightIn / FlightGo / FlightTake / FlightHome / StepFlight in StaffShift.cpp).
- On duty: staff entrance, badge gate, free CABIN locker (coat off, 5 s), briefing (20 s), crew core stair up, waiting spot in the F2 staff lobby, then the D-F2-CREW-LOBBY badge door onto F2-WALK. Off duty: CrewLegs part 17 back down to the locker and out.
- Stairs and Floor 2: legs with bFeet follow the leg height (straight line, no step IK yet).
- Civilian clothes: FADPPerson.Civvies (saved with the career), handed out in GiveLockers from the passenger outfits only (techwear). Swap at the locker through SwapBody into the built copy `<face>_civ` / `<face>_coat`.
- NOT yet: those built copies (MetaHuman build with the techwear outfit + its masks); until then CivviesOf logs once and people stay in work clothes.
- No coat asset is assigned: the techwear jacket is only part of the whole outfit. Logged once ("nocoat").
- NOT yet: PaxFlow hookup (StepCrew -> FlightIn/FlightGo/FlightTake, CrewOffDuty -> FlightDoor/FlightHome); PaxCrew still spawns crew at AgentSpot.
- Compiled only, NOT run.

## C4c - PaxFlow hooked to the crew section (to-do 406, 2026-12-05)
- Departures (PaxCrew.cpp CrewSection, from StepRun): FlightIn ~100 min before departure (at once if later); FlightGo pilots 75 min, cabin 65 min before, or at once at the boarding call / when the flight is off.
- FlightTake (now with OutK) hands the same body over at the F2 lobby door: CrewBody makes the FPx, EDo::CrewToGate walks it beside the jetway door, waits (BoardAt far) until StepCrew's own checks (docked, last ones off, 5 min gap) let them board.
- Arrivals: CrewOffDuty walks to UStaffPeople::FlightDoor (EDo::CrewHome); CrewHomeIn -> FlightHome (part 17, locker, staff entrance), Finish keeps the body.
- Fallbacks with ADP_WARN + reason: no crew section/StaffPeople/roster, FlightIn refused, dropped out (bGone) -> gate spawn (AgentSpot) for those only; FlightHome refused -> CrewOffGate (old way).
- FRun: bCrewSec, CrewSecIn/CrewDone/CrewFem bits, bCrewGoP/C. Compiled only, NOT run; at 60x the walk may lag the sim clock.

## C4d - the duty day (to-do 406, owner 2026-12-05; compile queued, NOT run)
- Roster (PaxCrew.cpp DutyRoster, every 30 s): 2-4 of the planned departures (FADPWorld::Planned, no second scheduler) per crew,
  each out and back with the same aircraft, the next one of the same airline >= 60 min after they are back; EASA limit 13 h for 2
  sectors, -30 min per further sector, min 9 h; report 60 min before the first. Saved in the career: FADPWorld::CrewDuties (FADPCrewDuty).
- Morning: in at the staff entrance in civilian clothes (<face>_civ), full change at the locker, briefing, F2 lobby, gate.
- After each landing: DutyForArr gives the arrival the same faces; CrewOffDuty walks the passenger areas to the F2 lobby door;
  CrewHomeIn -> DutyNext: another flight -> FlightRest (CrewLegs 18, crew lounge, 15 standing places), out again by CrewLegs 19
  70/60 min before; last flight -> FlightHome to the morning's locker, back into civilian clothes, staff entrance.
- Fallbacks (ADP_WARN): crew not back 45 min before -> standby crew from the entrance; missing ones appear at the gate; lounge full -> home.
- Left: no sitting in the lounge (no staff sitting API: they stand); no walk to remote stands (no-jetway legs flown unseen);
  pilot/cabin civilian copies MH_040..075_civ: Tools/flightcrew_civ_chain.sh (queued). Compile: Tools/dutyday_build_pending.sh.

## Headset on/off by hand + pilot sunglasses/cap (stop-note 6, to-do 403, 2026-12-05, compile pending, NOT run)
- `APaxProps::DonHeadset` (PaxProps.cpp): apron crew wear the headset round the neck; stepping into a stand's safety
  area (7.5 m round any bound A320, 25 m if an engine or the APU runs; 2 m hysteresis) the right hand goes to the cup
  (`UPaxAnimInstance::SetReach`) and carries it neck -> ears; leaving, the same backward. Not while riding a vehicle.
  `APaxProps::HeadsetOnEars(Worker)` for checks. Safety areas from `ADPA320::Models` (A320Parts.h) twice a second.
- Pilots: `APaxProps::PilotHeadwear` / `PilotStep` - see docs/Pilot-Cap-Sunglasses-Plan.md "Status 12-05".
- Game run must prove: hand meets the cup, neck place looks right (neck_01 + 5 cm front, band 110 deg back), no clash
  with badge-gate / door reaches.
