#!/bin/bash
# Crew section C5 (2026-12-05): every crew door, drawer, flap and switch usable (E / pad X, NPC IK the same FurnDoor*).
# Queued behind Tools/walkmap_gapfix_chain.sh.  One background run: waits for its last line, F:/ADP-Logs/mh_build.lock gone,
#   no Unreal, the GPU lock free -> imports the rebuilt crew models (import_annex.py; read-only flags off, every .uasset's
#   time must change) -> commits them -> compiles -> commits the C++ only if it compiled -> pushes.  No game run.
# GameUserSettings, careers and saves are put aside and back.   Summary: F:/ADP-Logs/crew-interact-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal; cd "$R" || exit 1
SUM=/f/ADP-Logs/crew-interact-summary.txt; CHAIN=/f/ADP-Logs/walkmap-fix-summary.txt
GPU=/f/ADP-Export/gpu.lock; MH=/f/ADP-Logs/mh_build.lock
UE="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64"
say() { echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
GIT() { git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo "$@"; }
push() { git fetch -q && git pull -q --no-rebase && git push -q 2>&1 | tail -2; }
: > "$SUM"; say "crew C5 queued (waits for walkmap_gapfix_chain's last line, $MH, no Unreal, the GPU lock)"
KD=$(cd Art/TerminalAnnex && ls crew_kd_*.fbx | sed 's/\.fbx$//' | tr '\n' ' ')
NAMES="crew_kitchen_run $KD crew_fridge crew_fridge_door_lo crew_fridge_door_hi crew_coffee crew_coffee_button crew_coffee_stream crew_microwave crew_microwave_door crew_tv_glow crew_pod_lamp crew_pod_lamp_glow"
for n in $NAMES; do [ -f Art/TerminalAnnex/$n.fbx ] || { say "MISSING Art/TerminalAnnex/$n.fbx - nothing done"; exit 1; }; done
chain_done() { tail -1 "$CHAIN" 2>/dev/null | grep -qE " done$|GAVE UP|COMPILE FAILED|GPU LOCK TAKEN"; }
for i in $(seq 1 2880); do
  if chain_done && [ ! -e "$MH" ] && ! tasklist | grep -qi "UnrealEditor" && [ ! -e "$GPU" ]; then break; fi
  [ $i = 2880 ] && { say "GAVE UP after 24 h - nothing done"; exit 1; }
  sleep 30
done
say "free - gapfix chain said: $(tail -1 $CHAIN | cut -c1-120)"
mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN at start - nothing done, run again"; exit 1; }
S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/crewc5-keep-XXXXXX)
PARTS="Careers Saves Autosaves ADP webcache_6613 Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini LastActivity.txt"
for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
  [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
trap putback EXIT
# 1. import
bash Tools/backup.sh $(for n in $NAMES; do [ -f Content/Terminal/Meshes/$n.uasset ] && echo Content/Terminal/Meshes/$n.uasset; done) > /dev/null 2>&1
declare -A T0
for n in $NAMES; do f=Content/Terminal/Meshes/$n.uasset; [ -f "$f" ] && { chmod u+w "$f"; attrib -R "$(cygpath -w $f)" > /dev/null 2>&1; }; T0[$n]=$(stat -c %Y "$f" 2>/dev/null || echo 0); done
timeout 900 "$UE/UnrealEditor-Cmd.exe" "$(cygpath -w $R/AirportDynastyPro.uproject)" "-ExecutePythonScript=$(cygpath -m $R/Tools/import_annex.py) $NAMES" -unattended -nullrhi -nosplash > /f/ADP-Logs/crewc5-import.out 2>&1
grep -a "ADP_ANNEX\|empty slot\|LogPython: Error" Saved/Logs/AirportDynastyPro.log | cut -c1-160 | tail -8 | sed 's/^/   import: /' >> "$SUM"
STALE=""; for n in $NAMES; do [ "$(stat -c %Y Content/Terminal/Meshes/$n.uasset 2>/dev/null || echo 0)" -gt "${T0[$n]}" ] || STALE="$STALE $n"; done
IMPORTOK=1; [ -z "$STALE" ] || { IMPORTOK=0; say "IMPORT FAILED - not rewritten:$STALE - models not committed"; }
if [ $IMPORTOK = 1 ]; then
  FILES=""; for n in $NAMES; do FILES="$FILES Content/Terminal/Meshes/$n.uasset"; done
  GIT add -- $FILES && GIT commit -q -m "Crew section C5 imported: kitchen fronts, fridge, microwave, coffee button, TV and pod-lamp glow as their own pivoted parts" -- $FILES \
    && say "models imported + committed $(git rev-parse --short HEAD)" || say "models commit failed or nothing changed"
fi
# 2. compile (build.sh takes the GPU lock itself)
rmdir "$GPU"
B=$(bash ~/.claude/skills/adp-code/scripts/build.sh 2>&1); BR=$?
echo "$B" | grep -a " error \|error C" | head -6 | cut -c1-220 | sed 's/^/   error: /' >> "$SUM"
echo "$B" | tail -4 | cut -c1-200 | sed 's/^/   build: /' >> "$SUM"
if [ $BR = 0 ]; then
  CODE="Source/AirportDynastyPro/Public/BabylonModel.h Source/AirportDynastyPro/Private/BabylonModel.cpp Source/AirportDynastyPro/Public/UI/ADPHUD.h Source/AirportDynastyPro/Private/UI/ADPHUD.cpp Source/AirportDynastyPro/Public/UI/InputGlyphs.h Source/AirportDynastyPro/Private/UI/InputGlyphs.cpp Tools/crew_interact_pending.sh"
  GIT add -- $CODE && GIT commit -q -m "Crew section C5: lockers, drawers, kitchen doors, fridge, microwave, flaps, switches usable with E / X and by NPC hands; own locker only (ADP.MasterKey=1 opens all)" -- $CODE \
    && say "C++ committed $(git rev-parse --short HEAD)" || say "C++ commit failed"
else say "COMPILE FAILED (exit $BR) - C++ not committed"; fi
say "push: $(push)"
say "done"
