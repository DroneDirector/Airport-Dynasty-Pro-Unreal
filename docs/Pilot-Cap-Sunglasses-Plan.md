# Pilot cap + sunglasses wiring plan (to-do 403)

Pilots only. The models exist already:
- **Cap:** Art/PilotCap (glb + blend, shape fixed 12-04).
- **Sunglasses:** Art/Sunglasses (glb parts: frame, Temple_R/L, TempleTip_R/L), fitted per pilot in fit.json. 13 of 16 pass; 063 R, 065 and 066 L are being fixed now.

Nothing is imported yet.

## What happens in the game (owner's decisions 12-04)
1. **Cap, random per pilot per game day** (hash of pilot name + game date, new roll every day). One of four:
   - none;
   - terminal only (on walking in the terminal and outdoors, off in the aircraft);
   - aircraft only (put on in the cockpit/cabin, off outside it);
   - both.
   Every on/off is done by hand (IK to the peak), with fades; never pops.
2. **Hair:** while the cap is on, the hair is hidden under it (a flatter groom of the same colour, or the hair strands cut away inside the cap shell; whichever passes the fit check with no strand through the cap). The moment the cap comes off, their own real hair is back exactly as it was. Off = their real hair, always.
3. **Sunglasses (pilots fitted for them):**
   - on outdoors in daylight at random moments;
   - also allowed in the cockpit;
   - some pilots keep them on walking in the terminal (random per pilot per day).
   On/off by the right hand (IK), fading in/out in the hand, placed at the fit.json seat.
4. **Cap and glasses together:** the glasses sit under the visor (checked in the cap fit).

## Pieces to build
| # | Piece | Where | Needs Unreal |
|---|---|---|---|
| A | Import cap + glasses: Nanite off (small, skinny parts), separate temple and tip parts with their hinge pivots, one material each with a dithered `Fade` scalar (0..1) | Tools/import_model.py; Content/People/PilotKit/ | yes |
| B | Cap fit per pilot: the cap's inner band against each head mesh (scale 56–60 cm sizes, sits level 1.5 cm above the brows, no head point inside the shell). Glasses visor clearance. Output `cap` entries in Art/PilotCap/fit.json | new Art/PilotCap/fit_check.py (Blender, like the glasses one) | no |
| C | Hair under the cap: only WHILE the cap is on, the hair is hidden under it (flatter groom of the same colour, or strands cut inside the cap shell), swapped back to their own hair the moment it comes off (swap at the frame the hand covers the head). No refit, nobody rebuilt. Checked in B: no strand through the cap | B's script + PeopleLayers hair slot | swap: yes |
| D | `UADPPilotKit::WearHeadwear(A, Body, Name, Date)`: attaches cap and glasses to the `head` bone with the fit transforms (temples turned by spread/pitch, tips by the tuck angle). Hidden at start; cap shown on cap days | PilotKit.cpp (beside Wear) | yes |
| E | `UPilotShadesComponent`: states Off → Raising → On → Lowering for glasses and for the cap. Uses `UPaxAnimInstance::SetReach` (right hand to the temple hinge / cap peak, eased weight). The part is re-attached from the hand to the head at the placing frame (transform blended over 0.15 s, no jump). Fades through the `Fade` scalar | new PilotShades.cpp/.h | yes |
| F | Triggers: the daily cap roll (none / terminal / aircraft / both), terminal and aircraft entry, daylight + weather for the glasses, the per-day 'glasses in the terminal' roll | StaffPeople.cpp / People.cpp, where Wear is called today | yes |
| G | Visible test: one pilot (Eva), camera on her, not the player: walk out, glasses on, into the terminal, glasses off, cap day vs no-cap day | Tools test script | yes |

Order: B and C (Blender, can run now) → A → D → E → F → G.

Time (AI time, from comparable jobs):
- **B + C:** about 1.5 h.
- **A + D:** about 1 h.
- **E + F:** about 2 h.
- **G:** about 0.5 h.
- **Total:** about 5 h.

## Questions
Answered by the owner 12-04 (above).

## Status 12-05 (code side, PaxProps.cpp)
- D/E/F written in `APaxProps` (not a new component): `PilotHeadwear` (People.cpp, beside `UADPPilotKit::Wear`) and
  `PilotStep`. One reversible clock per part: fade in the hand 0.35 s, right hand up by `SetReach` 0.6 s, onto the head
  0.15 s, hand down 0.4 s; off runs the same backward. Day roll seeded by first name + MH name + game date.
- Seats: `Data/pilot-headwear.json` from `Tools/pilot_headwear_json.py` (16 sunglasses seats from fit.json; cap
  seats only once `Art/PilotCap/fit.json` exists with `pass` entries).
- Still missing (logged once in game, nothing worn): A (import to `/Game/People/PilotKit/SM_Sunglasses`, `SM_PilotCap`,
  material scalar `Fade`), B (cap fit), C (hair under the cap). The glasses are one mesh for now (temples not spread).
- Ground crew headset uses the same moves (`DonHeadset`): round the neck away from aircraft, onto the ears by hand in a
  stand's safety area (7.5 m round a bound A320, 25 m with an engine or the APU running), back down on leaving.
