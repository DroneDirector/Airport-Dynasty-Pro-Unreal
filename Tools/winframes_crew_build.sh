#!/bin/bash
# Crew section (to-do 406): the staff security screen framed like the upper gate windows (owner 2026-12-05) through the
# shared frame standard Art/TerminalAnnex/winframe.py (the gap rooms' Apron View Wall uses the same one). Only Blender +
# the terminal pieces' importer - no C++ changed, nothing to compile.  One background run, AFTER
# Tools/winframes_build_pending.sh (the gap rooms' frames) has ended:
#   waits for it, Tools/walkmap_gapfix_chain.sh, F:/ADP-Logs/mh_build.lock, any Unreal and the GPU lock -> rebuilds the
#   crew section in Blender (headless; crew_lifts.fbx it also writes is put back as it was) -> z-fight check -> imports
#   crew_solid + crew_glass (Tools/import_annex.py), checks both .uasset were rewritten -> commits -> pushes.
# GameUserSettings, careers, saves are put aside and back.   Summary: F:/ADP-Logs/winframes-crew-summary.txt
#   nohup bash Tools/winframes_crew_build.sh > /dev/null 2>&1 &
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal; cd "$R" || exit 1
SUM=/f/ADP-Logs/winframes-crew-summary.txt; GPU=/f/ADP-Export/gpu.lock; MH=/f/ADP-Logs/mh_build.lock
UE="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64"; BL=/f/Tools/Blender-4.2/blender.exe
say() { echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
GIT() { git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo "$@"; }
PIECES="crew_solid crew_glass"
: > "$SUM"; say "crew screen frames queued (waits for winframes_build_pending.sh, walkmap_gapfix_chain.sh, $MH, no Unreal, the GPU lock)"
for i in $(seq 1 1680); do   # (at most 14 h, every 30 s)
  if ! ps -ef | grep -q "[w]inframes_build_pending\|[w]alkmap_gapfix_chain" && [ ! -e "$MH" ] && ! tasklist | grep -qi "UnrealEditor" && [ ! -e "$GPU" ]; then break; fi
  [ $i = 1680 ] && { say "GAVE UP after 14 h - nothing done"; exit 1; }
  sleep 30
done
mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN at start - nothing done, run again"; exit 1; }
S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/winframes-crew-keep-XXXXXX)
PARTS="Careers Saves Autosaves ADP Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini"
for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
  [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
trap putback EXIT
# 1. the pieces in Blender (crew_lifts.fbx, also written, is put back: unchanged, not ours)
LIFTS=Art/TerminalAnnex/crew_lifts.fbx; cp -p "$LIFTS" "$KEEP/lifts.fbx"
timeout 600 "$BL" -b --python "$R/Art/CrewArea/make_crew_section.py" > /f/ADP-Logs/winframes-crew-blender.out 2>&1
cp -p "$KEEP/lifts.fbx" "$LIFTS"
grep -aq "CREW done" /f/ADP-Logs/winframes-crew-blender.out || { say "BLENDER FAILED: $(grep -a 'Error' /f/ADP-Logs/winframes-crew-blender.out | head -2 | cut -c1-150)"; exit 1; }
say "Blender: $(grep -a '^CREW crew_solid\|^CREW crew_glass' /f/ADP-Logs/winframes-crew-blender.out | cut -c1-40 | tr '\n' ' ')"
ZF=$(timeout 300 python Tools/find_zfight.py F:/ADP-Export/crewarea/crew_section.glb /f/ADP-Logs/winframes-crew-zfight.json 2>&1 | tail -1)
say "z-fight: $ZF"; echo "$ZF" | grep -q "^0 pairs" || { say "Z-FIGHT FOUND - not imported, nothing committed"; exit 1; }
# 2. import (read-only flags off first; every .uasset's time must change)
declare -A T0
for n in $PIECES; do f=Content/Terminal/Meshes/$n.uasset; chmod u+w "$f" 2>/dev/null; attrib -R "$(cygpath -w $f)" > /dev/null 2>&1; T0[$n]=$(stat -c %Y "$f" 2>/dev/null || echo 0); done
timeout 900 "$UE/UnrealEditor-Cmd.exe" "$(cygpath -w $R/AirportDynastyPro.uproject)" "-ExecutePythonScript=$(cygpath -m $R/Tools/import_annex.py) $PIECES" -unattended -nullrhi -nosplash > /f/ADP-Logs/winframes-crew-import.out 2>&1
grep -a "ADP_ANNEX\|empty slot\|LogPython: Error" Saved/Logs/AirportDynastyPro.log | cut -c1-160 | tail -8 | sed 's/^/   import: /' >> "$SUM"
STALE=""; for n in $PIECES; do [ "$(stat -c %Y Content/Terminal/Meshes/$n.uasset 2>/dev/null || echo 0)" -gt "${T0[$n]}" ] || STALE="$STALE $n"; done
[ -z "$STALE" ] || { say "IMPORT FAILED - not rewritten:$STALE - nothing committed"; exit 1; }
# 3. commit our files only, push if origin is not ahead after the pull
FILES="Art/CrewArea/make_crew_section.py Art/TerminalAnnex/winframe.py Tools/winframes_crew_build.sh"
for n in $PIECES; do FILES="$FILES Art/TerminalAnnex/$n.fbx Content/Terminal/Meshes/$n.uasset"; done
GIT add -- $FILES && GIT commit -q -m "Crew section: staff security screen framed like the upper gate windows - MI_T_mullion 0.08 x 0.14, uprights ~1.8 m, sill, head, one transom on the lane's head, glass set into the frames (shared Art/TerminalAnnex/winframe.py)" -- $FILES \
  || { say "COMMIT FAILED"; exit 1; }
say "committed $(git rev-parse --short HEAD)"
git fetch -q origin && git pull -q --no-rebase origin "$(git rev-parse --abbrev-ref HEAD)" >> "$SUM" 2>&1 || { say "PULL FAILED - committed, not pushed"; exit 1; }
git push -q origin HEAD >> "$SUM" 2>&1 && say "PUSHED $(git rev-parse --short HEAD) - done" || say "PUSH FAILED - committed, not pushed"
