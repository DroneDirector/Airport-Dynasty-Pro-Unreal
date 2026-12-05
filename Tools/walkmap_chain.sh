#!/bin/bash
# Stop-note item 7 (to-do 405/406): the new walking map, queued behind the MetaHuman chain.  One background run:
#   waits for F:/ADP-Logs/mh_build.lock to go and Unreal to be free -> compiles (adp-code build.sh) -> commits the walk-map
#   C++ -> bakes the Chablais walking map (Tools/bake_paxnav.sh: its bus-gate spiral + crew lobby legs) -> traces the
#   holographic map's walls (-UIMapTrace) -> Tools/check_walkmap.py -> busGateNavReady = true only if EVERY check passed.
# GameUserSettings, careers, saves and menu storage are put aside and back.  Summary: F:/ADP-Logs/walkmap-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal; cd "$R" || exit 1
SUM=/f/ADP-Logs/walkmap-summary.txt; GPU=/f/ADP-Export/gpu.lock; MH=/f/ADP-Logs/mh_build.lock
say() { echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
: > "$SUM"; say "walkmap chain queued (waits for $MH and a free Unreal)"
CODE="Source/AirportDynastyPro/Public/TerminalPlan.h Source/AirportDynastyPro/Private/TerminalPlan.cpp Source/AirportDynastyPro/Public/WalkMap.h Source/AirportDynastyPro/Private/WalkMap.cpp Source/AirportDynastyPro/Private/PaxFlow.cpp Source/AirportDynastyPro/Private/PaxNav.cpp"
GIT() { git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo "$@"; }
push() { git fetch -q && git pull -q --no-rebase && git push -q 2>&1 | tail -2; }
# 1. wait: the MetaHuman chain's lock gone, no Unreal (editor or game) running, the GPU lock free  (at most 14 h)
for i in $(seq 1 1680); do
  if [ ! -e "$MH" ] && ! tasklist | grep -qi "UnrealEditor" && [ ! -e "$GPU" ]; then break; fi
  [ $i = 1680 ] && { say "GAVE UP after 14 h: lock/Unreal still busy - nothing compiled, flag unchanged"; exit 1; }
  sleep 30
done
say "free - compiling"
# 2. compile
B=$(bash ~/.claude/skills/adp-code/scripts/build.sh 2>&1); BR=$?
echo "$B" | tail -12 | sed 's/^/   build: /' >> "$SUM"
[ $BR = 0 ] || { say "COMPILE FAILED (exit $BR) - nothing committed, nothing baked, flag unchanged"; exit 1; }
GIT add -- $CODE && GIT commit -q -m "Walking map (stop-note 7): gap-room spiral stairs, crew stair and lifts as walk stairs (plan walkStairs); FWalkMap staff flag (passengers never into the crew section, badge doors only as fallback), stair walk lines; PaxNav boxes for the gap rooms + gate 17, bus-gate spiral legs, crew lobby shut leg" -- $CODE \
  && say "C++ committed $(git rev-parse --short HEAD); push: $(push)" || say "C++ commit failed"
[ "${BAKE:-1}" = 0 ] && { say "compiled + committed; bake DEFERRED to the one final bake (BAKE=0) - done"; exit 0; }
# 3. bake + trace under the GPU lock, settings/careers put aside
mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN after compile - bake skipped, flag unchanged"; exit 1; }
S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/walkmap-keep-XXXXXX)
PARTS="Careers Saves Autosaves ADP webcache_6613 Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini LastActivity.txt"
for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
  [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
trap putback EXIT
BK=$(bash Tools/bake_paxnav.sh chablais 2>&1); echo "$BK" | grep -a "bake:\|leg FAILED\|legs:\|FAILED\|gap\|crew\|bus" | cut -c1-200 | head -20 | sed 's/^/   bake: /' >> "$SUM"
BAKEOK=0; grep -qa "PaxNav legs: ALL REACHED" Saved/Logs/PaxNavBake.log && BAKEOK=1
say "bake: $([ $BAKEOK = 1 ] && echo 'ALL LEGS REACHED' || echo 'LEGS FAILED')"
BEFORE=$(stat -c %Y Data/holomap-walls.json 2>/dev/null || echo 0)
timeout 600 "C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe" "$(pwd -W)/AirportDynastyPro.uproject" -game -UIShot -UIMapTrace -Site=chablais -LocalTerrain -windowed -ResX=1280 -ResY=720 > /dev/null 2>&1
AFTER=$(stat -c %Y Data/holomap-walls.json 2>/dev/null || echo 0)
TRACEOK=0; [ "$AFTER" -gt "$BEFORE" ] && TRACEOK=1
say "holomap trace: $([ $TRACEOK = 1 ] && grep -a 'Map trace:' Saved/Logs/AirportDynastyPro.log | tail -1 | sed 's/.*Map trace: //' | cut -c1-150 || echo 'NOT WRITTEN')"
# 4. the offline check, then the flag
python Tools/check_walkmap.py > /f/ADP-Logs/walkmap-check.txt 2>&1; CK=$?
grep -v "^  " /f/ADP-Logs/walkmap-check.txt | sed 's/^/   check: /' >> "$SUM"
if [ $CK = 0 ] && [ $BAKEOK = 1 ] && [ $TRACEOK = 1 ]; then
  bash Tools/backup.sh Data/terminal-plan.json Content/Data/terminal-plan.json > /dev/null 2>&1
  python - <<'PY'
import json
for f in ('Data/terminal-plan.json', 'Content/Data/terminal-plan.json'):
    t = open(f, encoding='utf-8', newline='').read(); p = json.loads(t)
    if 'busGateNavReady' in p: t = t.replace('"busGateNavReady": false', '"busGateNavReady": true', 1)
    else: t = t.replace('"ROOF":', '"busGateNavReady": true,' + ('\r\n' if '\r\n' in t else '\n') + ' "ROOF":', 1)
    open(f, 'w', encoding='utf-8', newline='').write(t); assert json.loads(t)['busGateNavReady'] is True
PY
  GIT commit -q -m "Gate 17 on for the remote stands: busGateNavReady (walking map baked and checked)" -- Data/terminal-plan.json \
    && say "busGateNavReady = TRUE, committed $(git rev-parse --short HEAD); push: $(push)"
else
  say "busGateNavReady stays FALSE (check exit $CK, bake $BAKEOK, trace $TRACEOK) - see F:/ADP-Logs/walkmap-check.txt"
fi
say "done"
