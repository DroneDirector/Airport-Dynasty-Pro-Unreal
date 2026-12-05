#!/bin/bash
# Gap rooms N1-N5 Floor 2 doors (2026-12-05), queued behind Tools/walkmap_chain.sh.  One background run:
#   waits until walkmap_chain.sh has written its last line, F:/ADP-Logs/mh_build.lock is gone, no Unreal runs and the GPU
#   lock is free -> compiles (ADPGameMode.cpp: N1-N5's lift cars along the east wall) and commits that file only if it
#   compiled -> clears the read-only flags and imports the rebuilt gap rooms (Tools/import_annex.py, the terminal pieces'
#   FBX importer), checks every .uasset's time changed -> commits them -> bakes, traces and checks the walking map as
#   walkmap_chain.sh does -> busGateNavReady true only if bake, trace and check all passed (false again otherwise).
# GameUserSettings, careers, saves and menu storage are put aside and back.   Summary: F:/ADP-Logs/walkmap-fix-summary.txt
#   bash Tools/walkmap_gapfix_chain.sh      (run in the background)
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal; cd "$R" || exit 1
SUM=/f/ADP-Logs/walkmap-fix-summary.txt; CHAIN=/f/ADP-Logs/walkmap-summary.txt
GPU=/f/ADP-Export/gpu.lock; MH=/f/ADP-Logs/mh_build.lock
UE="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64"
say() { echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
GIT() { git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo "$@"; }
push() { git fetch -q && git pull -q --no-rebase && git push -q 2>&1 | tail -2; }
: > "$SUM"; say "gap-room fix chain queued (waits for walkmap_chain.sh's last line, $MH, no Unreal, the GPU lock)"
ROOMS="gap_n1_solid gap_n1_glass gap_n2_solid gap_n2_glass gap_n3_solid gap_n3_glass gap_n4_solid gap_n4_glass gap_n5_solid gap_n5_glass gap_n7_solid gap_n7_glass"
# 1. wait (at most 16 h)
chain_done() { tail -1 "$CHAIN" 2>/dev/null | grep -qE " done$|GAVE UP|COMPILE FAILED|GPU LOCK TAKEN"; }
for i in $(seq 1 1920); do
  if chain_done && [ ! -e "$MH" ] && ! tasklist | grep -qi "UnrealEditor" && [ ! -e "$GPU" ]; then break; fi
  [ $i = 1920 ] && { say "GAVE UP after 16 h (chain line: $(tail -1 $CHAIN 2>/dev/null | cut -c1-80)) - nothing done"; exit 1; }
  sleep 30
done
say "free - walkmap_chain said: $(tail -1 $CHAIN | cut -c1-120)"
mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN at start - nothing done, run again"; exit 1; }
S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/gapfix-keep-XXXXXX)
PARTS="Careers Saves Autosaves ADP webcache_6613 Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini LastActivity.txt"
for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
  [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
trap putback EXIT
# 2. compile (build.sh takes the GPU lock itself: hand it over for the build)
rmdir "$GPU"
B=$(bash ~/.claude/skills/adp-code/scripts/build.sh 2>&1); BR=$?
echo "$B" | tail -6 | cut -c1-200 | sed 's/^/   build: /' >> "$SUM"
mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN after compile - nothing imported, flag unchanged"; exit 1; }
[ $BR = 0 ] || { say "COMPILE FAILED (exit $BR) - ADPGameMode.cpp not committed, nothing imported, flag unchanged"; exit 1; }
GIT commit -q -m "Gap rooms N1-N5: lift cars along the east wall like N7's (their F2 walkway door takes the back wall)" -- Source/AirportDynastyPro/Private/ADPGameMode.cpp \
  && say "C++ committed $(git rev-parse --short HEAD)" || say "C++ commit: nothing to commit or failed"
# 3. import the rebuilt rooms (read-only flags off first; every .uasset's time must change)
declare -A T0
for n in $ROOMS; do f=Content/Terminal/Meshes/$n.uasset; chmod u+w "$f" 2>/dev/null; attrib -R "$(cygpath -w $f)" > /dev/null 2>&1; T0[$n]=$(stat -c %Y "$f" 2>/dev/null || echo 0); done
timeout 900 "$UE/UnrealEditor-Cmd.exe" "$(cygpath -w $R/AirportDynastyPro.uproject)" "-ExecutePythonScript=$(cygpath -m $R/Tools/import_annex.py) $ROOMS" -unattended -nullrhi -nosplash > /f/ADP-Logs/gapfix-import.out 2>&1
grep -a "ADP_ANNEX\|empty slot\|LogPython: Error" Saved/Logs/AirportDynastyPro.log | cut -c1-160 | tail -14 | sed 's/^/   import: /' >> "$SUM"
STALE=""; for n in $ROOMS; do [ "$(stat -c %Y Content/Terminal/Meshes/$n.uasset 2>/dev/null || echo 0)" -gt "${T0[$n]}" ] || STALE="$STALE $n"; done
[ -z "$STALE" ] || { say "IMPORT FAILED - not rewritten:$STALE - nothing committed, flag unchanged"; exit 1; }
FILES=""; for n in $ROOMS; do FILES="$FILES Content/Terminal/Meshes/$n.uasset"; done
GIT add -- $FILES && GIT commit -q -m "Gap rooms N1-N5 imported: Floor 2 doors to the gate walkway, lifts along the east wall; balustrade glass top off the rail" -- $FILES \
  && say "rooms imported + committed $(git rev-parse --short HEAD); push: $(push)" || say "rooms commit failed"
[ "${BAKE:-1}" = 0 ] && { rmdir "$GPU" 2>/dev/null; say "rooms in; bake DEFERRED to the one final bake (BAKE=0) - done"; exit 0; }
# 4. bake + trace + check, as walkmap_chain.sh
BK=$(bash Tools/bake_paxnav.sh chablais 2>&1); echo "$BK" | grep -a "bake:\|leg FAILED\|legs:\|FAILED" | cut -c1-200 | head -14 | sed 's/^/   bake: /' >> "$SUM"
BAKEOK=0; grep -qa "PaxNav legs: ALL REACHED" Saved/Logs/PaxNavBake.log && BAKEOK=1
say "bake: $([ $BAKEOK = 1 ] && echo 'ALL LEGS REACHED' || echo 'LEGS FAILED')"
BEFORE=$(stat -c %Y Data/holomap-walls.json 2>/dev/null || echo 0)
timeout 600 "$UE/UnrealEditor.exe" "$(cygpath -w $R/AirportDynastyPro.uproject)" -game -UIShot -UIMapTrace -Site=chablais -LocalTerrain -windowed -ResX=1280 -ResY=720 > /dev/null 2>&1
AFTER=$(stat -c %Y Data/holomap-walls.json 2>/dev/null || echo 0)
TRACEOK=0; [ "$AFTER" -gt "$BEFORE" ] && TRACEOK=1
say "holomap trace: $([ $TRACEOK = 1 ] && grep -a 'Map trace:' Saved/Logs/AirportDynastyPro.log | tail -1 | sed 's/.*Map trace: //' | cut -c1-150 || echo 'NOT WRITTEN')"
python Tools/check_walkmap.py > /f/ADP-Logs/walkmap-fix-check.txt 2>&1; CK=$?
grep -v "^  " /f/ADP-Logs/walkmap-fix-check.txt | cut -c1-220 | sed 's/^/   check: /' >> "$SUM"
OK=0; [ $CK = 0 ] && [ $BAKEOK = 1 ] && [ $TRACEOK = 1 ] && OK=1
bash Tools/backup.sh Data/terminal-plan.json Content/Data/terminal-plan.json > /dev/null 2>&1
WANT=$([ $OK = 1 ] && echo true || echo false); export WANT
python - <<'PY'
import json, os
want = os.environ['WANT']
for f in ('Data/terminal-plan.json', 'Content/Data/terminal-plan.json'):
    t = open(f, encoding='utf-8', newline='').read(); p = json.loads(t)
    if 'busGateNavReady' in p: t = t.replace('"busGateNavReady": %s' % ('false' if want == 'true' else 'true'), '"busGateNavReady": ' + want, 1)
    elif want == 'true': t = t.replace('"ROOF":', '"busGateNavReady": true,' + ('\r\n' if '\r\n' in t else '\n') + ' "ROOF":', 1)
    open(f, 'w', encoding='utf-8', newline='').write(t); assert json.loads(t).get('busGateNavReady', False) is (want == 'true')
PY
if git diff --quiet -- Data/terminal-plan.json; then say "busGateNavReady already $WANT (ok=$OK: check $CK, bake $BAKEOK, trace $TRACEOK)"
else GIT commit -q -m "busGateNavReady $WANT: walking map after the gap rooms' Floor 2 doors (check $CK, bake $BAKEOK, trace $TRACEOK)" -- Data/terminal-plan.json \
  && say "busGateNavReady = $WANT, committed $(git rev-parse --short HEAD); push: $(push)"; fi
[ $OK = 1 ] || say "NOT PASSED - see F:/ADP-Logs/walkmap-fix-check.txt and Saved/Logs/PaxNavBake.log"
say "done"
