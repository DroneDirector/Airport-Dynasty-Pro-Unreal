#!/bin/bash
# Gap rooms N1-N5, N7: the Apron View Wall's frames made the upper gate windows' kind (owner 2026-12-05): MI_T_mullion,
# 0.08 x 0.14, bays ~1.8 m, transoms of the same profile (Art/TerminalAnnex/make_gap_rooms.py). Only Blender + the
# terminal pieces' importer - no C++ changed, so nothing to compile.  One background run:
#   waits until Tools/walkmap_gapfix_chain.sh has ended (it imports the same gap_n* pieces), F:/ADP-Logs/mh_build.lock is
#   gone, no Unreal runs and the GPU lock is free -> rebuilds the pieces in Blender (headless) -> z-fight check ->
#   imports them (Tools/import_annex.py), checks every .uasset was rewritten -> commits script, FBX, .uasset -> pushes.
# GameUserSettings, careers, saves are put aside and back.   Summary: F:/ADP-Logs/winframes-build-summary.txt
#   nohup bash Tools/winframes_build_pending.sh > /dev/null 2>&1 &
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal; cd "$R" || exit 1
SUM=/f/ADP-Logs/winframes-build-summary.txt; GPU=/f/ADP-Export/gpu.lock; MH=/f/ADP-Logs/mh_build.lock
UE="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64"; BL=/f/Tools/Blender-4.2/blender.exe
say() { echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
GIT() { git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo "$@"; }
ROOMS="gap_n1_solid gap_n1_glass gap_n2_solid gap_n2_glass gap_n3_solid gap_n3_glass gap_n4_solid gap_n4_glass gap_n5_solid gap_n5_glass gap_n7_solid gap_n7_glass"
: > "$SUM"; say "window frames queued (waits for walkmap_gapfix_chain.sh to end, $MH, no Unreal, the GPU lock)"
for i in $(seq 1 1440); do   # (at most 12 h, every 30 s)
  if ! ps -ef | grep -q "[w]alkmap_gapfix_chain" && [ ! -e "$MH" ] && ! tasklist | grep -qi "UnrealEditor" && [ ! -e "$GPU" ]; then break; fi
  [ $i = 1440 ] && { say "GAVE UP after 12 h - nothing done"; exit 1; }
  sleep 30
done
mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN at start - nothing done, run again"; exit 1; }
S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/winframes-keep-XXXXXX)
PARTS="Careers Saves Autosaves ADP Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini"
for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
  [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
trap putback EXIT
# 1. the pieces in Blender (the stair-hole patch it also writes is put back as it was: not ours)
PATCH=Art/TerminalAnnex/f2_stairhole_patch.fbx; cp -p "$PATCH" "$KEEP/patch.fbx"
timeout 600 "$BL" -b --python "$R/Art/TerminalAnnex/make_gap_rooms.py" > /f/ADP-Logs/winframes-blender.out 2>&1
cp -p "$KEEP/patch.fbx" "$PATCH"
grep -aq "GAP done" /f/ADP-Logs/winframes-blender.out || { say "BLENDER FAILED: $(grep -a 'Error' /f/ADP-Logs/winframes-blender.out | head -2 | cut -c1-150)"; exit 1; }
say "Blender: $(grep -a '^GAP gap_n1_solid' /f/ADP-Logs/winframes-blender.out | cut -c1-60)"
ZF=$(timeout 300 python Tools/find_zfight.py F:/ADP-Export/gaprooms/gap_rooms.glb /f/ADP-Logs/winframes-zfight.json 2>&1 | tail -1)
say "z-fight: $ZF"; echo "$ZF" | grep -q "^0 pairs" || { say "Z-FIGHT FOUND - not imported, nothing committed"; exit 1; }
# 2. import (read-only flags off first; every .uasset's time must change)
declare -A T0
for n in $ROOMS; do f=Content/Terminal/Meshes/$n.uasset; chmod u+w "$f" 2>/dev/null; attrib -R "$(cygpath -w $f)" > /dev/null 2>&1; T0[$n]=$(stat -c %Y "$f" 2>/dev/null || echo 0); done
timeout 900 "$UE/UnrealEditor-Cmd.exe" "$(cygpath -w $R/AirportDynastyPro.uproject)" "-ExecutePythonScript=$(cygpath -m $R/Tools/import_annex.py) $ROOMS" -unattended -nullrhi -nosplash > /f/ADP-Logs/winframes-import.out 2>&1
grep -a "ADP_ANNEX\|empty slot\|LogPython: Error" Saved/Logs/AirportDynastyPro.log | cut -c1-160 | tail -8 | sed 's/^/   import: /' >> "$SUM"
STALE=""; for n in $ROOMS; do [ "$(stat -c %Y Content/Terminal/Meshes/$n.uasset 2>/dev/null || echo 0)" -gt "${T0[$n]}" ] || STALE="$STALE $n"; done
[ -z "$STALE" ] || { say "IMPORT FAILED - not rewritten:$STALE - nothing committed"; exit 1; }
# 3. commit our files only, push if origin is not ahead after the pull
FILES="Art/TerminalAnnex/make_gap_rooms.py Tools/winframes_build_pending.sh"
for n in $ROOMS; do FILES="$FILES Art/TerminalAnnex/$n.fbx Content/Terminal/Meshes/$n.uasset"; done
GIT add -- $FILES && GIT commit -q -m "Gap rooms: Apron View Wall framed like the upper gate windows - MI_T_mullion 0.08 x 0.14, bays ~1.8 m, transoms of the same profile, glass set into the frames" -- $FILES \
  || { say "COMMIT FAILED"; exit 1; }
say "committed $(git rev-parse --short HEAD)"
git fetch -q origin && git pull -q --no-rebase origin "$(git rev-parse --abbrev-ref HEAD)" >> "$SUM" 2>&1 || { say "PULL FAILED - committed, not pushed"; exit 1; }
git push -q origin HEAD >> "$SUM" 2>&1 && say "PUSHED $(git rev-parse --short HEAD) - done" || say "PUSH FAILED - committed, not pushed"
