#!/bin/bash
# THE VOICE TEST (owner 2026-11-29), on his screen, full screen 3840 x 1080, visible (never -RenderOffscreen):
#   bash Tools/voice_test.sh video    recorded: ddagrab + h264_nvenc and the game's own sound (-RecordAudio), no pictures
#   bash Tools/voice_test.sh watch    the same run for him to watch and hear live: nothing recorded
# The steps: Tools/views/voice-test.txt (PerfViews.cpp: pa, late, missed, say, chase, agents). It continues the career save
# point two hours before its flight (VT_CAREER=<save> for another; Saved/NewGameTest/chain/chaintest-3.json) through
# -UINewGame -ChainTest=3 (the new career resumes that save point: ADPCareer.cpp; Continue needs the menus' own save), so the terminal is full of real passengers; without that save it runs in the plain test world.
# Out: F:/ADP-Export/voice-test/ (the video, its -recorder.txt, the wav) and voice-test-<mode>-summary.txt there: how the game
# ended, the recorder's result and every "Announcer:", "Voice:", "PaxLate:" and "PaxGate:" line. His careers / saves and
# GameUserSettings are put aside and back; /f/ADP-Export/gpu.lock is taken for the run.
R="$(cd "$(dirname "$0")/.." && pwd)"; cd "$R"
M="${1:-}"; case "$M" in video|watch) ;; *) echo "use: bash Tools/voice_test.sh video|watch"; exit 2 ;; esac
VF="${VT_VIEWS:-Tools/views/voice-test.txt}"; NM=voice-test   # (VT_VIEWS=<steps file>: another story, e.g. Tools/views/cinematic-reveal-delay-at-gate.txt)
[ -f "$VF" ] || { echo "STOP: steps file $VF not found (give a full path or run from the repo)"; exit 2; }
OUT=/f/ADP-Export/voice-test; mkdir -p "$OUT"
CAR="${VT_CAREER:-Saved/NewGameTest/chain/chaintest-3.json}"
[ -e /f/ADP-Export/gpu.lock ] && { echo "STOP: /f/ADP-Export/gpu.lock is taken (another run uses the graphics card)"; exit 1; }
tasklist | grep -qiE "UnrealEditor.exe|AirportDynastyPro" && { echo "STOP: the game or editor is running"; exit 1; }
echo "voice-test $M $(date +%F_%T)" > /f/ADP-Export/gpu.lock
STAMP=$(date +%m%d-%H%M); SUMF="$OUT/voice-test-$M-summary.txt"
KEEP=$(mktemp -d "$OUT/keep-XXXXXX")
# (the New game walk writes the menus' storage too: put aside with the careers, as new_game_test.sh does)
PARTS="Careers Saves Autosaves ADP webcache_6613 LastActivity.txt"
for p in $PARTS; do [ -e "Saved/$p" ] && cp -rp "Saved/$p" "$KEEP/$p"; done
S="$(cygpath "$LOCALAPPDATA")/AirportDynastyPro/Saved"
for d in Saved/Config/WindowsEditor "$S/Config/Windows"; do [ -f "$d/GameUserSettings.ini" ] && cp "$d/GameUserSettings.ini" "$KEEP/gus-$(echo "$d" | tr '/:' '__').ini"; done
putback() { [ -d "$KEEP/Careers" ] || [ -d "$KEEP/Saves" ] || { echo "putback: the kept copy $KEEP is missing - nothing removed"; return; }   # (11-29: a late putback once removed the saves after the copy was moved)
  for i in $(seq 1 20); do tasklist | grep -qi "EpicWebHelper" || break; sleep 1; done
  for p in $PARTS; do rm -rf "Saved/$p"; [ -e "$KEEP/$p" ] && cp -rpT "$KEEP/$p" "Saved/$p"; done
  for d in Saved/Config/WindowsEditor "$S/Config/Windows"; do G="$KEEP/gus-$(echo "$d" | tr '/:' '__').ini"; [ -f "$G" ] && cp -f "$G" "$d/GameUserSettings.ini"; done
  find Saved/Screenshots -newer "$KEEP" \( -name 'Continue_*.png' -o -name 'NewGame_*.png' \) -delete 2>/dev/null   # (the Continue walk's own step pictures: not wanted)
  rm -rf "$KEEP"; rm -f /f/ADP-Export/gpu.lock; }
trap putback EXIT
rm -f Saved/Logs/Views.log Saved/Logs/Views-Progress.txt Saved/Logs/Views-Exit.txt
case "$VF" in /*|?:*) FW="$(cygpath -w "$VF")" ;; *) FW="$(cygpath -w "$R/$VF")" ;; esac   # (a full path stays as it is)
# (VT_HD=1: the game draws Full HD itself, in a window in the middle of the screen - half the pixels of 3840 x 1080, owner
#  11-29: 17 fps when the whole screen was drawn and half cut away; the recorder takes the window's picture only)
if [ -n "${VT_HD:-}" ]; then SCR=(-windowed -ResX=1920 -ResY=1080 -WinX=960 -WinY=0); else SCR=(-fullscreen -ResX=3840 -ResY=1080); fi
GAMEARGS=(-game "${SCR[@]}" -ForceRes -Site=chablais -LocalTerrain "-UIPerfViews=$FW" -StallWatch -nosplash -log=Views.log ${VT_EXTRA:-})
if [ -f "$CAR" ]; then mkdir -p Saved/Careers; cp "$CAR" Saved/Careers/career-chablais.json; GAMEARGS+=(-UINewGame -ChainTest=3); WHERE="career $CAR"
else GAMEARGS+=(-UIShot -UIChablais); WHERE="the plain test world (no career save $CAR)"; fi
[ "$M" = video ] && GAMEARGS+=(-RecordAudio -ViewsNoShots "-RecordAudioDir=F:/ADP-Export/voice-test") || GAMEARGS+=(-ViewsNoShots)
run() { powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$R/Tools/run_exit.ps1")" 1800 "C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$R/AirportDynastyPro.uproject")" "${GAMEARGS[@]}" > "$OUT/views-console.txt" 2>&1; }
if [ "$M" = video ]; then
  VID="$OUT/$NM-$STAMP.mp4"
  # (VT_HD=1: Full HD, 1920 x 1080 from the middle of the screen; the shots are framed on the middle - owner 11-29)
  [ -n "${VT_HD:-}" ] && { export REC_WINDOW=1; VID="$OUT/$NM-$STAMP-fullhd.mp4"; }
  python Tools/record_test.py "$(cygpath -w "$VID")" "$(cygpath -w "$R/Saved/Logs/Views.log")" 40 > "$OUT/recorder-console.txt" 2>&1 & RP=$!
  run; EC=$?
  wait $RP; REC=$?
else
  run; EC=$?
fi
L=Saved/Logs/Views.log
{ echo "VOICE TEST ($M, $VF, $WHERE) $(date '+%F %H:%M')"
  echo "game exit $EC; Windows: $(tr -cd '[:print:]' < Saved/Logs/Views-Exit.txt 2>/dev/null)"
  echo "sections: $(grep -c 'Views: ---- section\|finished ' Saved/Logs/Views-Progress.txt 2>/dev/null) - $(head -2 Saved/Logs/Views-Progress.txt 2>/dev/null | tr '\n' ' ')"
  echo "left out / missing: $(grep -c 'Views: .*\(left out\|subject missing\)' "$L" 2>/dev/null)"
  grep -a 'Views: .*\(left out\|subject missing\|chase -\|agents\|board:\|NEWGAME TEST: FAILED\)' "$L" 2>/dev/null | sed 's/.*Views: /  /' | cut -c1-200 | head -20
  if [ "$M" = video ]; then echo "recorder exit $REC (0 = picture + sound in):"; cut -c1-220 "${VID%.mp4}-recorder.txt" 2>/dev/null | tail -8; fi
  echo "---- the calls and voices, in order:"
  grep -aE 'Announcer:|Voice:|PaxLate:|PaxGate:|Views: (pa|say|late|missed) ' "$L" 2>/dev/null | sed 's/^\[[^]]*\]\[[^]]*\]//; s/LogTemp: //; s/Display: //' | cut -c1-240
} > "$SUMF"
head -40 "$SUMF"
