# Stop note - 2026-12-01, 19:50

## Done
- Voice library (Chatterbox, all voices): pass 1 ran 17:34-19:50 on 3 GPU parts, stopped cleanly on the owner's time.
  4,103 voice files on disk (count in F:/ADP-Logs/voice-files-on-disk.txt, history in voice-files-history.txt).
- Every take is checked as it is made (silent, too long, too short, never stopped): 11 broken takes remade by itself.
- Fault lock (Tools/voice_check.py): every line that fails is locked in F:/ADP-VoicePremade/_faults.json and can be
  retried as often as wanted (scan / retry / report); word check by Whisper. Tested: a dropped word fixed on take 2.
- Tools/voice_files_count.sh: file count written every time the voice run stops.

## Half-done
- Pass 1 (NPC lines): about 13 % (~3,200 of 24,640). Pass 2 (player lines) and the word check not started.
- 3 lines not made because of a graphics card error: the scan will lock them and the retry remakes them.
- Cabin crew: vest poke-through on women (MH_044) and grooming-rule hair/beards not fixed. People rebuild paused at 072.

## Next
1. Restart the voice run (it skips finished files): pass 1 ~13 h, then pass 2, then scan + retries + report.
2. After the voices: cabin crew fixes, then the people rebuild from 072/073 (never beside the GPU voice run).
3. No publish until the owner says so.

# Stop note - 2026-11-30, evening

## Done
- 1f1b20a8 (pushed): crew hold what they carry with both hands on the grip (IK); whole-subject framing for crew and
  vehicles; sharp 4K pictures; sun hour for tests.
- Sunset gate test (16:15 sun, 17 min): landing, taxi-in, all GSE, crew, deboarding and baggage claim, shown live.
  30 of 30 passengers off. 20 good 4K pictures sent. FAILED on 1 problem: 8 times someone was stuck at the walking-map
  edge (6 at the arrivals escalators to belts 1/3, 2 waiting for the town coach).
- Camera fixes, written after the run (see below for whether they are committed): the crew camera swings around
  walls, glass and fuselage instead of sitting inside them; the outside jetway view frames the whole jetway
  (nose, cab, tunnel, rotunda).
- New standing rules saved: vehicles always in view; lights come on when crew or passengers get into a vehicle;
  the whole jetway in frame; NPC talk voiced (Chatterbox, proximity), in turns, making sense, the schedule wins.

## Half-done
- Vehicle lights on entry: rule saved, not built. There is no shared headlight switch yet (only GSEFuel work lights).

## Next
1. FIRST on 12-01: Epic's built-in MetaHuman clothing and shoes on every passenger and crew member (nobody barefoot).
2. Arrival bags go onto check-in desk 1's belt (DepBelts) and not onto the claim belt: 0 bags collected.
3. NPC conversations: strict turns (a line started 1 s into the speaker's own line), Chatterbox only (some Kokoro),
   no repeated lines, the schedule breaks off a chat.
4. Stuck at the escalator/coach walking-map edge (8 times).
5. Testing issues open: barefoot base clothes; orange glow under the nose from the GPU lamp; van lights off with a
   driver in; the airfield dark in the mountain's shadow at 16:15; white-stick trees; a bent floodlight mast;
   livery lettering garbled at an angle; green specks in the sky; jagged lake edges; "no baggage handler free";
   the crew camera fix not yet seen in a run.

# Stop note - 2026-11-29, evening

## Done (all pushed)
- Recording fps 16.8 -> 43.3 (515f51e4); the cinematic "reveal delay at gate" in Full HD uploaded.
- ee101c6f: loading waits for the ground fleet (no 9.3 s freeze after loading - seen in the run); the camera cuts away
  when a person steps into a close-up (3 cuts in the run); the jetway corridor door shut except for you (always opens for
  you) and for passengers while their flight boards/gets off there (you opening it NOT run); shadow detail LOW 256 MB by
  default, slider shows 256 / 512 / 1024 MB.
- To-do 393 added (hair jumping on walking people).

## Half-done
- Hair try 1 (to-do 393) FAILED in his live look: the face no longer has its own slower update rate and ticks after the
  body (PaxFlow.cpp, after the update-rate loop). Compiled, NOT committed - left in the working copy; drop it or keep it
  tomorrow (backup F:/ADP-Backups before that edit).
- Graphics memory still ~610 MB over the card's budget (7565 of 6951 MB). Nanite pool: owner said leave it alone.

## Next
1. Hair try 2: look at the groom itself (cards at forced level 5, binding to the face, the hair's own bounds /
   motion vectors with frame generation on - check with frame generation off first).
2. Testing issues open: a 1.6 s hitch when about 20 passengers come before their models are loaded; ~46 InverseFast
   NaN matrix errors while loading (older); glass material warnings on terminal_mesh_834 (older).

# Stop note - 2026-11-27, evening

## Done
- Bus-station bay signs now count the way the road paints them (A1 at the east end), proved from the rebuilt
  model's own node positions. Commit `cdf14f46`, pushed.
- The plan doc corrected: plan y is not world y (`ToWorld` flips the sign).
- One full stress walk on the packaged **0.20.2** build (terminal route + coaches route, 13:00, visible,
  20:22-20:39, ended by itself). 65 fps drawn on average, slowest 1 % 43 fps, worst frame 71 ms, 3 bad frames
  after warm-up. Findings stored in memory (`stress-walk-1127-findings`) and indexed in the testing notes.
- A repeatable picture run `Tools/views/pics-cargo-hangar.txt` (commit `a30614e2`, pushed) and nine 4K PNGs of
  the cargo terminal and the hangars sent.

## Half-done
- Nothing is half-built. No code was changed for any of the seven issues below.
- One picture (`hangar-h1-inside-out`) came out a dud and was dropped, not retaken.

## Next, when the PC comes on again
He asked to be reminded: **the first job is fixing the seven issues the stress test found**, worst first.

1. A coach cannot be walked into - the feet stay 1.63 m out of the coach's own frame the whole aisle leg.
2. The coach's front door does not answer E ("nothing in reach" at 141 cm / 122 cm) - follows from 1.
3. The forecourt kerb `SM_RoadCurbs_1` (plan x 75.1, y -54.6) blocks the way to the zebra crossing.
4. Pathing gives up in three places and sets the walker down at the point: jetway to its cab, back to the
   rotunda (a Babylon instanced mesh at world -5030.0, -9696.2, 100.3), the crew-side baggage hall past the belts.
5. The load hitch at the start: 37 bad frames, one frame 3.6 s of game thread.
6. No grass colour tiles (`Tools/make_grass_area.py`); the office laptop has no imported `Screen` part.
7. A black untextured box on the cargo apron and flat-black slabs under every dock door - a missing material
   in the cargo dock kit.

Then, in the order agreed before: coaches into bays A1-A12, the bus-station picture run, to-do 373 (town hub
passengers), the hangar chain (366, 364, 367, 368, step 7, then the hangar visual test), to-do 374.

## Testing issues
The seven above, none fixed. Nothing else was run.

## 2026-11-29 ~15:25 - voice test stopped (camera jumping)
- Done: lip sync (0ea506dd), belt hum (a7e07651), voice-test remake (f043bc7f), voice_test.sh fix (654b0f4b).
- Half-done: spring-arm camera for every moving subject (NPCs + vehicles) + hair jitter cause - builder writing it.
- Next: compile, commit, rerun bash Tools/voice_test.sh video, send a phone video under 30 MB.
