# Cabin windows and cabins on any aircraft: the method and its fixes

How the A320's windows were cut and its cabin fitted (2026-11-30), written so the same method works on every other
aircraft. Each aircraft keeps its OWN window outlines, sizes, spacing, heights, fuselage shape and cabin layout: only the
method and the fixes below carry over, never the A320's numbers.

Project rule (CLAUDE.md): every window is sealed from outside AND inside.

## The parts and the order they are built in
1. **Back up the untouched aircraft first** (its .glb and .blend), e.g. `Art/<Type>/Backup/<Type>-before-cabin-<date>.glb`.
2. **Trace the window outlines from the aircraft's own texture** (A320: `Tools/trace_a320_windows.py` ->
   `Data/a320-window-cuts.json`): sample the painted windows on the skin, trace each at half-tone, make them smooth and
   even. Windows only partly painted in the texture take the mirrored outline from the other side.
3. **Cut the windows in the aircraft** (A320: `Tools/cut_a320_windows.py`, input = the backup, output =
   `Art/<Type>/<Type>.glb`): an exact boolean through the skin(s), then a dark rubber seal on every cut edge and an outer
   pane set a little into the hole. The model's own plain cabin lining and inner skin move into one part of their own
   (A320: `CabinShellFG`, hidden while the new cabin shows). Nothing is deleted from the model.
4. **Build the cabin from the finished, cut aircraft** (A320: `Tools/make_a320_cabin.py` from the one layout file
   `Data/a320-cabin.json`): sidewall bays with the window shroud, the reveal (the surround from the wall out to the window),
   inner and scratch panes, shades, plus bins, ceiling, galleys, lavs, seats, end walls and the rest.
5. **Check it** (A320: `Tools/check_a320_cabin_gaps.py`) and **look at it the way the game draws it**
   (`Tools/render_a320_cabin.py --cull`).

## The fixes (what went wrong on the A320 and how it is done now)
1. **Removing the cutter's leftover faces took real skin.** After the boolean, the cutter's walls and caps are removed by
   testing which faces lie on a window outline seen from the side. Testing a face's MIDDLE took large skin faces whose
   middle happened to lie over a window: a strip of skin above the whole window row went missing (seen from outside as a
   gap round the seal, from inside as light above each window). Now a face is removed only when EVERY corner lies on or
   inside one outline.
2. **Moving the model's inner skin out of the way took outer skin.** A fixed distance from the fuselage axis ("closer than
   1.93 m = inner skin") fails where the fuselage narrows towards nose and tail (the A320's outer skin is 1.93 m at
   station 27.7 and 1.67 m at the aft door), and big faces sag inward in the middle. Now each face is measured against
   the real outer skin at that spot (met from outside on the untouched model): its middle at least 40 mm inside it, and
   either every corner 25 mm inside or the face not looking outward. Outer skin always looks outward with its corners on
   the surface, so it always stays. Door-frame faces in the door zones go when they don't look outward.
3. **The cabin was built from a broken aircraft.** The window surround finds its last ring by aiming at the skin just
   outside the seal. Where the skin was missing it quietly guessed and ended 4 cm off, leaving a slot at the top of every
   window. Now the cabin is always built from the finished cut aircraft, the aim is retried a little further out, and a
   point that still finds no skin is REPORTED by the build ("reveal points without skin: N") - never guessed. N must be 0.
4. **The surround must meet the seal all round.** The seal runs from the outside of the skin about 35 mm into the hole;
   the surround's last ring sits on the window outline 30 mm in, overlapping the seal's wall, so no gap can show.
5. **Seal and panes must show from both sides.** The game draws only the front of a face. The seal is a solid rubber
   ring (closed, 3 mm thick: lip facing out of the aircraft, wall facing the window's middle), the outer pane has a face
   each way, and their glTF materials are double-sided.
6. **Nothing may poke out through the skin.** Towards the nose and tail the roof and walls come lower and closer than in
   the middle of the cabin (the A320's roof at the cockpit wall is about 9 cm lower at the centre line, 20 cm lower to the
   sides). Every cabin part that would reach past the skin is pulled in to sit 15 mm inside it (door surrounds, sills,
   window reveals and seats are left alone), and the end walls (cockpit wall, aft bulkhead) are cut from the fuselage's
   own section at their station, 15 mm inside the skin, so they always meet the roof.
7. **The gap check must count views straight out to the sky.** A ray that left the aircraft without meeting anything was
   once skipped, so every hole in the skin looked fine. Now: from aisle and window-seat eye points, a ray that meets the
   aircraft's own skin or structure before any cabin part is a gap, and so is a ray that leaves to the sky without meeting
   a cabin part (except through door openings and the cockpit door). Stray parts outside the skin are reported too.
   Result on the A320: no stray parts; what is left are thin slits round the original model's own doors.
8. **Look at it as the game draws it.** Blender draws both sides of every face, which hides problems. Renders for
   checking use `--cull`: faces whose glTF material is single-sided show only their front, as in Unreal.

## The checks for a new aircraft
- Missing skin: rays at the fuselage from outside on both sides, outside the window outlines; the count must equal the
  untouched model's (only the door openings, which the doors fill).
- Every window hole open (rays through each window's middle).
- The cabin build says `reveal points without skin: 0`.
- The gap check: no stray parts, no "OPEN TO OUTSIDE" except at the doors, no larger patches of skin seen from inside.
- One `--cull` render from a window seat.
