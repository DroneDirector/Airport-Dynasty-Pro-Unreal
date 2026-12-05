from reportlab.lib.pagesizes import mm
from reportlab.pdfgen import canvas
from reportlab.lib.colors import HexColor, white
from reportlab.pdfbase.pdfmetrics import stringWidth
W, H = 110*mm, 230*mm
G = {
 'none':   ('#9e9e9e', 'No dependencies, any time'),
 'people': ('#1e88e5', 'People chain'),
 'voice':  ('#e53935', 'Voice chain'),
 'field':  ('#43a047', 'Airfield chain'),
 'gfx':    ('#8e24aa', 'Graphics chain'),
 'rel':    ('#fb8c00', 'Releases'),
}
# (no, title, estimate, groups, needs, done)   a letter after the number is a part of a long job (each a 2-3 h session)
ITEMS = [
    ('136', 'OWNER 2026-12-05: YES - build it, OFF by default. ASKED (owner, 2026-11-19) - Ray tracing as an on/off switch: not in the game yet (r.RayTracing=False since the start; Lumen traces in software). Turn on ray-tracing support for the project once (bigger shaders, the shader cache recorded again), then Settings > Graphics: Ray-traced lighting and reflections, OFF by default, on/off after a restart. Sharper reflections (glass, escalator metal, puddles, aircraft), exact light indoors; costs frame rate and about 1-2 GB more VRAM (his card runs near 7.8/8 GB at 32:9).', '3-4 h', ['none'], '', False),
    ('395', "OWNER 2026-12-03 (LATER): SECOND, STRICTER LISTENER FOR THE ACCEPTED VOICE LINES. Every accepted Chatterbox line passed only Whisper base.en (small) plus the sound checks (empty, silent, cut off, ran on); tone, clicks, odd stress and near-sounding words ('flight' heard as 'fight', the known name hearings in HEARD_AS) can slip through. Step 1: Whisper MEDIUM re-hears a random sample of ~500 accepted lines (F:/ADP-VoicePremade, _checked.json) and gives the share that fails and why (~30-60 min on the CPU, after the retries). Step 2, if the share is high: the medium listener re-checks every accepted line, failures back into _faults.json for retries. Optional: a 20-30 line random playlist for the owner to judge tone by ear. -- CHECKED 2026-12-05: partly built; left: Stricter Whisper-medium listener added (sample of 500 first); full run over all accepted lines unconfirmed.", 'to do', ['voice'], '', False),
    ('396', "LATER (owner 2026-12-05). OWNER 2026-12-03 (ON HIS APPROVAL ONLY - do not start until he says): REALISTICALLY ANGRY PASSENGER VOICES. A finished line can't be made angry afterwards (louder / faster / pitch only sounds like a sped-up recording), so angry lines are remade in Chatterbox (TURBO decoder): exaggeration ~0.8-1.0 instead of 0.35-0.65, wording/punctuation that pushes it, and best of all an angry voice sample per voice; every remade line goes through the voice check again (strong emotion = more takes). WORK IN CATEGORIES, each approved by him on its own, for example: delayed flight; cancelled flight; missed connection / missed flight; long check-in or security queue; someone pushing in; lost or damaged baggage; overbooked / denied boarding; gate change at the last minute; boarding refused (late, wrong documents, too-big cabin bag); long wait for a bus, taxi or the coach to town; no seat / crowded gate; price complaints (parking, food, baggage fees); rude or slow staff; stuck on the aircraft (no jetway, no stairs, waiting for a bus); noise / crying children; and other situations found in the game's passenger lines. PREVIEWS FIRST: before a category is made in full, a short preview of a few lines in several voices for him to hear; he may ask for many previews (stronger, weaker, other sample, other wording) until he is happy - only then that category is made. HOW BELIEVABLE (told him 12-03): annoyed / frustrated / clearly angry is believable; true rage (shouting, voice cracking) is weak, because Chatterbox and all our voice samples (Globe, VCTK, SLR70) are calm read speech - pushed far it gets fast and odd. Main lever: ANGRY VOICE SAMPLES per voice - emotional-speech recordings with a COMMERCIAL licence (check each; many are non-commercial only), or the owner's own / friends' short angry recordings. Some voices will suit anger better than others. Time when approved: ~1,000 lines an hour with the check, after any running voice job.", 'to do', ['voice'], '', False),
    ('398', "OWNER 2026-12-03 (with 397): FIRST RESPONDERS AT EMERGENCY LANDINGS AND ACCIDENTS, AND THE CLEAN-UP - RECOMMENDED ORDER (real airport fire service practice; told him 12-03, details his to change). ALERT: tower gives the fire station the level - Standby / Full Emergency (gear won't come down) / Accident; trucks pre-position BESIDE the runway at the taxiway exits near the expected stop (never on it); real rule: reach any point of the runway in 3 min (2 is the aim) = player score; ambulances + police at a meeting point; other traffic held or diverted, runway closed. TOUCHDOWN: trucks let it pass, then follow and surround it; park upwind, angled at engines and doors, never blocking slides. AT THE SCENE: fire = roof and bumper nozzle FOAM on the burning engine first, then a foam blanket along the escape side; smoke only = precautionary foam + thermal-camera checks; captain decides evacuation, slides on the side away from fire, firefighters help at the bottom; passengers led upwind, counted against the passenger list, triage by colour tags (good outcome: mostly green, a few slide sprains); buses to a reception area in the terminal. SCENARIOS: 1 gear warning but gear comes down (wait, follow, brake check); 2 belly landing, no fire; 3 belly landing with engine fire; 4 only nose gear or one main gear up; 5 hot brakes / burst tyre after a rejected take-off (cool brakes, stairs); 6 engine fire in flight, normal landing (foam, stairs); 7 runway excursion into the grass; 8 smoke in the cabin (breathing gear); medical = 335. CLEAN-UP: fire out + hot spots re-checked; fuel spill contained, fuel truck DEFUELS before moving; investigators (Swiss SUST) inspect in place, flight recorders out (short in game); lift by air bags or cranes, gear locked down or onto cradles, towed to a remote stand / hangar; runway: sweepers take the foam, debris walk, scrape marks inspected, grip test, lights repaired, then REOPEN (shorter runway earlier if the aircraft is near one end); trucks refill foam + water and return - while refilling the airport's fire cover drops so LARGE AIRCRAFT MAY NOT LAND (player must divert / delay); aftermath: delays, costs, bags returned later, reputation from response speed. Responders are hired crew; the player can do every responder job with the same controls; always a good outcome, scenario varies. Effects: Unreal Niagara (see 397). -- CHECKED 2026-12-05: partly built; left: Scenarios and clean-up commit exists; completeness of full order unverified.", 'to do', ['gfx'], '', False),
    ('399', 'OWNER 2026-12-03: PILOT SUNGLASSES - some pilots wear sunglasses, some do not (decided per pilot in the roster, kept the same every day). No sunglasses asset in the project yet: own aviator-style model (thin metal frame, tinted lenses that look like real glass, nose pads, temple arms), attached to the head so it follows the face; built together with the pilot uniform (white t-shirt, black jeans, gold-bar epaulettes). -- CHECKED 2026-12-05: partly built; left: Aviator glasses fit 13 of 16 pilots; superseded by 403 for on/off.', 'to do', ['people'], '', False),
    ('400', "OWNER 2026-12-03 (LATER): THE 428 VOICE LINES THAT STILL FAIL. Put on hold 14:15 after two remake rounds (each up to 4 takes): they stay locked and silent in the game. List: F:/ADP-Logs/voice-faults.txt (voice, text, why). Look at them later: read the reasons, reword or split very long / name-heavy lines, try other seeds or the full decoder only if he agrees, or record them. Resume with: python Tools/voice_check.py retry --gpu --parts 4. SORTED 12-03 (103 voices): 262 single words (numbers 1-99, city names - announcement pieces; Whisper base hears isolated words badly, the audio may well be fine: listen to a sample, then a single-word check that compares against the number/city list, or Whisper medium = 395); 47 short phrases ('Of course.', 'Hurry, hurry.'); 39 Zuerich with the u-umlaut misheard + 22 where Whisper heard 'Zurich' correctly but the checker turned the umlaut into 'z rich' = CHECKER BUG, fix by folding accents before comparing (22 accepted with no remake); 35 sentences with a sound-alike word (coat/code, cogwheel/cobwheel - add to the sound-alike rule); 7 long lines with names (Chillon, Rochers-de-Naye - name rule); 16 sound faults (silent, never stopped, too long) = remake with new seeds.", 'to do', ['voice'], '', False),
    ('401', "OWNER 2026-12-03 (LATER - after everything in progress and everything already on this list; he says if it moves up) - RAIN ON THE OUTSIDE OF EVERY VEHICLE, STANDING RULE for all current and future vehicles. The same rain as on the glass (295) on the vehicle's outside: paint, roof, bonnet, doors, mirrors, bumpers. Drops land and stay while it rains; when driving fast they roll off backwards (speed and wind), but as long as it rains new drops keep landing, so it is never dry. From the INSIDE VIEW (cab, cockpit): the sound and sight of rain hitting the car - drops landing on roof and glass. After the rain it dries the same natural way as 295. One shared shader piece added to every vehicle paint material (also future ones), no particles, frames measured. -- CHECKED 2026-12-05: partly built; left: Only vehicle windows get rain (295); body rain not built.", 'to do', ['gfx'], '295', False),
    ('405', 'OWNER 2026-12-04: TOMORROW 12-05 No. 3 (after the A320 trim fix and the A320 check) - BUILD THE TERMINAL GAP ROOMS N1-N7 (concept approved, plan in memory gap-rooms-1204 + Art/GapRooms/make_concept.py renders F:/ADP-Export/gaprooms/). Each room: two storeys + roof between the viewport and the next gate pod; Apron View Wall (frameless glass leaning 7.5 deg, 4 rows) + SIDE WINDOWS filling the lean wedge at both ends with frames; NO chairs on floor 2 (walking space); wide easy spiral stair (3.2 m radius, 38 x 160 mm risers, top landing turned to the glass); TWO lifts (N1-N6 side by side at the corridor wall, N7 along the side wall); F1 apron doors. Doors F1: N1-N6 a BIG 3.6 m glass sliding door in the left wall into the walk-out ground gate (N1 Gate 10, N2 12, N3 5, N4 6, N5 7, N6 8); a small badge door for crew in the right wall into ramp services; the back-wall door into the baggage hall = crew badge door. N7 F1 = THE BUS GATE: all remote stands R0-R7 board and deplane by apron bus through N7; the walk-out stands in front of the terminal keep their own ground gates. Old F2->F1 gate stairs (S-G1..G4) removed; holomap, paxnav, gate links and terminal-plan.json updated. N8/N9 wait for the owner. -- CHECKED 2026-12-05: partly built; left: Doors, stairs removed, slab holes closed built; bus gate 17 held shut; rooms N8/N9 glass wall/interiors unverified.', 'about 1-1.5 days AI time', ['field'], '', False),
    ('406', 'OWNER 2026-12-04: TOMORROW 12-05 No. 4 (right after the gap rooms, with the other terminal changes) - BUILD THE CREW SECTION on F1 at the west end of the empty F1-TAXFREE-UNDER (about 62 x 44 m, terminal x -241..-179, z 8..52; concept Art/CrewArea/make_concept.py, renders F:/ADP-Export/crewarea/). Crew only. Crew entrance from outside at the back of the terminal with canopy + staff security (X-ray, arch, guard desk, badge turnstiles); 6 changing rooms (ground crew, cabin crew + pilots, cleaning + catering; M and F each) with lockers, benches, showers, WC, badge doors; crew corridor; crew stair + 2 crew lifts up to the F2 gates, the wall in front of the stair/lifts fully OPEN to the corridor; crew corridor to the apron through the baggage hall (marked walkway) to Ramp services 9; big crew lounge with kitchen (coffee machines, fridge, island with stools), 16 tables x 4 chairs, sofa corner with TV; STANDBY REST ROOM (dark + quiet, light lock at the door, 8 recliners with screens and reading lamps, 4 sleep pods stacked 2 x 2). OWNER: HIGH-QUALITY realistic furniture and tables (no blocky stand-ins) and ALL PARTS CONNECTED (legs on tops, backs on seats, nothing floating). Update terminal-plan.json, holomap and paxnav; crew use it in the game. SHIFT RULE (owner 12-04): EVERY crew member arrives in CIVILIAN clothes, goes through the crew entrance + security to their changing room, changes into work clothes at their locker, then goes to work; at shift end back to the changing room, into civilian clothes, and home. So each crew person needs a civilian outfit AND a work outfit, and the clothes swap happens at the locker (no change in view of anyone). IK USE (owner 12-04): everything NPCs would use is usable by IK - chairs, stools, sofas, recliners (lean back, footrest), sleep pods (climb in by the ladder, lie down, curtain), lockers (open, hang clothes), benches, showers/WC doors, coffee machines, fridge, TV remote; sitting/lying IK on the real surfaces. ACCESS: airport staff only (badge doors, staff security); passengers never enter. PILOTS + CABIN CREW (owner 12-05, replaces the coat of 12-04): a DUTY DAY of 2-4 of the planned flights (EASA 13 h for 2 sectors, -30 min per extra; roster saved in the career); in the morning in civilian clothes by the staff entrance, full change into uniform at the locker, briefing, up to F2 and the aircraft; after each landing out by the jetway and through the passenger terminal to the F1 crew lounge, out again for the next flight; after the last back into civilian clothes and home. C4d code written 12-05, compile queued (Tools/dutyday_build_pending.sh), not run; civilian copies MH_040..075 queued (Tools/flightcrew_civ_chain.sh); left: sitting in the lounge, walks to remote stands. -- CHECKED 2026-12-05: partly built; left: Crew refit, pilot/cabin walk-through, duty day plan built; lounge sitting and builds queued.', 'about 1 day AI time', ['field'], '', False),
    ('407', "OWNER 2026-12-05: LATER, NOT YET (he will say when) - a coat/jacket that pilots and cabin crew can wear OVER their uniform (real-world crew overcoats: dark, uniform-matching, with the rank bars on the pilots' shoulders). Worn outdoors in cold or wet weather and on the way in/out; taken off and hung in the locker. Needs the coat garment (Fab or own model), hidden-face masks so nothing shows through, and a coat-on body per pilot/cabin face swapped like _civ.", 'to be decided', ['field'], '', False),
    ('408', "OWNER 2026-12-05: a door from EVERY ramp room into the baggage hall (today only ramp rooms 1-4 have one), so ground staff reach the hall from all of them; walking map updated.", 'about 1 h', ['field'], '', False),
    ('409', "OWNER 2026-12-05: staff USE the crew-room benches, WCs and showers when they want to (sitting IK on the benches). Shower: undress at the locker, ALWAYS fully naked with a censor blur over bottom, genitals and breasts that follows the body (no underwear option), cubicle door/curtain closed, towel, then dressed again in what they had on. Needs a <face>_nude copy per staff face (~7 min PC each).", 'about 3 h + ~12 h PC', ['field'], '', False),
    ('410', "OWNER 2026-12-05: every usable thing in the crew section (lockers, doors, drawers, flaps, switches, curtains, recliners, coffee button) shows the interact outline when you face it - written, compiles with the C5 crew-furniture build.", '15 min', ['field'], '', False),
]
import os as _os
# (into docs/, wherever it is run from: it used to land in the current folder and docs/ kept an old copy, 2026-11-14)
OUT_PDF = _os.path.join(_os.path.dirname(_os.path.dirname(_os.path.abspath(__file__))), 'docs', 'AirportDynastyPro-ToDo.pdf')
c = canvas.Canvas(OUT_PDF, pagesize=(W, H))
c.setTitle('Airport Dynasty Pro - to-do checklist')
BG, FG, DIM, RULE = HexColor('#1b1b1f'), white, HexColor('#b0b0b8'), HexColor('#44444c')
def header(y):
    c.setFillColor(BG); c.rect(0, 0, W, H, fill=1, stroke=0)
    c.setFillColor(FG); c.setFont('Helvetica-Bold', 11); c.drawString(8*mm, y, 'Airport Dynasty Pro - to-do checklist')
    c.setFont('Helvetica', 6.5); c.setFillColor(DIM)
    c.setFillColor(FG); c.setFont('Helvetica-Bold', 7)
    c.drawString(8*mm, y-10, 'The work is done in sections: every job of a day or more is split')
    c.drawString(8*mm, y-19, 'into parts of 2-3 hours, one part per session. The letters after a')
    c.drawString(8*mm, y-28, 'number (15a, 15b ...) are those parts, in order.')
    c.setFont('Helvetica', 6.5); c.setFillColor(DIM)
    c.drawString(8*mm, y-38, 'In build order. "needs": what must be done before.')
    c.setFillColor(FG); c.setFont('Helvetica-Bold', 7)
    c.drawString(8*mm, y-48, 'ALL TIMES ARE REAL CLOCK TIME: how long the job really takes, from how long')
    c.drawString(8*mm, y-57, 'such jobs have taken. "PC" = time the machine runs on its own.')
    c.drawString(8*mm, y-66, 'A green check mark = done. "asked" = the date the owner asked for it.')
    c.setFont('Helvetica', 6.5); c.setFillColor(DIM)
    c.drawString(8*mm, y-76, 'Updated 2026-12-05: older items removed on the owner request; only what he asked for since 2026-12-03 (plus ray tracing, approved 12-05).')
    c.setFillColor(FG)
    return y-83
y = H - 12*mm
y = header(y)
c.setFont('Helvetica', 6.5)
for key, (col, label) in G.items():
    c.setFillColor(HexColor(col)); c.rect(8*mm, y-5, 5, 5, fill=1, stroke=0)
    c.setFillColor(FG); c.drawString(8*mm+8, y-4, label); y -= 8
y -= 4
def wrap(text, width, font, size):
    words, lines, cur = text.split(), [], ''
    for w in words:
        t = (cur + ' ' + w).strip()
        if stringWidth(t, font, size) <= width: cur = t
        else: lines.append(cur); cur = w
    if cur: lines.append(cur)
    return lines
import json as _json
ASKED = _json.load(open(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), 'todo_requested.json'), encoding='utf-8')) if _os.path.exists(_os.path.join(_os.path.dirname(_os.path.abspath(__file__)), 'todo_requested.json')) else {}   # (owner 12-05: the date each item was asked for; Tools/todo_requested_dates.py)
textw = W - 8*mm - 26*mm - 24*mm
for no, title, est, groups, needs, done in ITEMS:
    lines = wrap(title, textw, 'Helvetica', 7.5)
    rowh = max(22, 9*len(lines) + (8 if needs else 0) + 4)
    if y - rowh < 10*mm:
        c.showPage(); y = H - 12*mm; y = header(y); y -= 4
    x = 8*mm
    if done:
        bx, by = x, y-rowh+3
        c.setFillColor(HexColor('#1f6f3a')); c.rect(bx, by, 9, 9, fill=1, stroke=0)
        c.setStrokeColor(HexColor('#7dffa8')); c.setLineWidth(1.6)
        p_ = c.beginPath(); p_.moveTo(bx+1.8, by+4.6); p_.lineTo(bx+3.8, by+2.2); p_.lineTo(bx+7.6, by+7.4); c.drawPath(p_, stroke=1, fill=0)
        c.setLineWidth(1)
    else:
        c.acroForm.checkbox(name='item_' + no, x=x, y=y-rowh+3, size=9, buttonStyle='check', borderWidth=1, borderColor=white, fillColor=HexColor('#2c2c33'), textColor=white, checked=False, forceBorder=True)
    x += 13
    for g in groups:
        c.setFillColor(HexColor(G[g][0])); c.rect(x, y-rowh+3, 5, 9, fill=1, stroke=0); x += 7
    x = 8*mm + 26
    c.setFillColor(DIM if done else FG); c.setFont('Helvetica-Bold', 7.5); c.drawString(x, y-8, no + '.')
    c.setFont('Helvetica', 7.5)
    for i, ln in enumerate(lines): c.drawString(x+16, y-8-9*i, ln)
    yy = y-8-9*len(lines)
    if needs:
        c.setFont('Helvetica-Oblique', 6.5); c.setFillColor(DIM); c.drawString(x+16, yy, 'needs ' + needs)
    c.setFillColor(DIM if done else FG); c.setFont('Helvetica', 7); c.drawRightString(W-6*mm, y-8, est)
    if ASKED.get(no): c.setFillColor(DIM); c.setFont('Helvetica', 6.5); c.drawRightString(W-6*mm, y-17, 'asked ' + ASKED[no])
    c.setStrokeColor(RULE); c.line(8*mm, y-rowh, W-6*mm, y-rowh)
    y -= rowh + 1
c.showPage(); c.save(); print('ok')
