#!/bin/bash
# Ground crew refit + civilian copies, one non-stop chain (stop-note item 5 + to-do 406 C4b, 2026-12-05):
#   1. refit MH_078..091_ground (new ground clothes + masks)
#   2. civilian copies <face>_civ of the ground crew 076..091 (StaffShift.cpp SwapBody: the passengers' techwear + its masks)
#   3. fresh probes + hole check (Tools/skin_hole_check.py) of everyone built in 1-2
#   4. daylight pictures at 13:00 on the apron (Tools/people_shots.sh): 3 crew in work clothes with headsets + the same 3
#      in civilian clothes -> F:/ADP-Export/people/crew-refit-*.png (skipped when F:/ADP-Export/gpu.lock is taken)
#   5. light meshes (Tools/make_people_layers.py all: only people newer than their layer are baked)
#   6. civilian copies of security 092..105 and the terminal cleaners 145..152, their probes + hole check, layers again
# One MetaHuman build at a time: F:/ADP-Logs/mh_build.lock (a directory). Backups before any overwrite (Tools/backup.sh).
# Summary: F:/ADP-Logs/crew-refit-summary.txt (written after every stage). Never closes an editor or Blender it did not start.
# Usage: bash Tools/crew_refit_chain.sh [from-stage 1..6]
R="$(cd "$(dirname "$0")/.." && pwd)"; RW="$(cd "$R" && pwd -W)"; cd "$R"
FROM=${1:-1}
ED="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
SUM=/f/ADP-Logs/crew-refit-summary.txt; LOG=/f/ADP-Logs/crew-refit-chain.log
LOCK=/f/ADP-Logs/mh_build.lock; GPU=/f/ADP-Export/gpu.lock
PEOPLE=/f/ADP-People; SKIN=/f/ADP-Work/skin/crew-refit-1205
mkdir "$LOCK" 2>/dev/null || { echo "$(date +%H:%M) STOP: $LOCK is taken (another MetaHuman build runs)" > "$SUM"; exit 1; }
trap 'rmdir "$LOCK" 2>/dev/null' EXIT
mkdir -p "$SKIN" /f/ADP-Export/people
exec >> "$LOG" 2>&1
say() { echo "$(date '+%H:%M:%S') $*"; echo "$(date '+%H:%M') $*" >> "$SUM"; }
echo "crew refit chain started $(date) from stage $FROM" > "$SUM"
names() { local role=$1; shift; for i in "$@"; do printf 'MH_%03d_%s ' $i $role; done; }
bp_time() { stat -c %Y "$PEOPLE/Built/$1/BP_$1.uasset" 2>/dev/null || echo 0; }
unlock_ro() { for n in "$@"; do [ -e "$PEOPLE/$n.uasset" ] && attrib -R "$(cygpath -w "$PEOPLE/$n.uasset")" > /dev/null; [ -d "$PEOPLE/Built/$n" ] && attrib -R "$(cygpath -w "$PEOPLE/Built/$n")\\*" /S /D > /dev/null; done; }
backup() { local p=(); for n in "$@"; do [ -e "$PEOPLE/$n.uasset" ] && p+=("Content/People/$n.uasset"); [ -d "$PEOPLE/Built/$n" ] && p+=("Content/People/Built/$n"); [ -d "$PEOPLE/Layers/$n" ] && p+=("Content/People/Layers/$n"); done; [ ${#p[@]} -gt 0 ] && bash Tools/backup.sh "${p[@]}" | tail -1; }
# build a range with make_metahumans_all.sh and check each person's blueprint really changed
build() {   # build <mode> <first> <last> <role> [suffix]
  local mode=$1 a=$2 b=$3 role=$4 suf=$5 ok=0 bad=""
  local list=$(for i in $(seq $a $b); do printf 'MH_%03d_%s%s ' $i $role "$suf"; done)
  backup $list; unlock_ro $list
  local t0=$(date +%s)
  bash Tools/make_metahumans_all.sh $a $b $mode | tail -$((b - a + 2))
  for n in $list; do [ $(bp_time $n) -ge $t0 ] && ok=$((ok + 1)) || bad="$bad $n"; done
  say "$mode $role $a-$b: $ok new, not new:${bad:- none} ($(( ($(date +%s) - t0) / 60 )) min)"
  BUILT="$BUILT $(for n in $list; do [ $(bp_time $n) -ge $t0 ] && echo -n "$n "; done)"
}
# fresh probe of a list in one editor session, then the hole check per person
holes() {
  local list=$(echo $*); [ -z "$list" ] && return
  rm -f "$SKIN"/*.json.tmp
  MSYS2_ARG_CONV_EXCL="*" timeout 3000 "$ED" "$RW/AirportDynastyPro.uproject" -ExecutePythonScript="$RW/Tools/outfit_skin_probe.py ${list// /,} F:/ADP-Work/skin/crew-refit-1205" -abslog="F:/ADP-Logs/crew-refit-probe.log" -unattended -nosplash -RenderOffscreen -dx12 > /dev/null 2>&1
  local clean=0 holey=""
  for n in $list; do
    [ -f "$SKIN/$n.json" ] || { holey="$holey $n(no probe)"; continue; }
    local out=$(python Tools/skin_hole_check.py "$SKIN/$n.json" --png "$SKIN/$n-holes.png" 2>&1); local rc=$?
    echo "$n: $(echo "$out" | tail -3 | tr '\n' ' ' | cut -c1-300)"
    [ $rc -eq 0 ] && clean=$((clean + 1)) || holey="$holey $n($(echo "$out" | grep -oiE '[0-9]+ holes?' | head -1 | tr -d ' '))"
  done
  say "hole check: $clean clean, with holes:${holey:- none} (details $LOG, pictures $SKIN/*-holes.png)"
}
layers() {
  local t0=$(date +%s)
  timeout 7200 "$ED" "$RW/AirportDynastyPro.uproject" -ExecutePythonScript="$RW/Tools/make_people_layers.py all" -EnablePlugins=GeometryScripting -abslog="F:/ADP-Logs/crew-refit-layers.log" -unattended -nosplash -RenderOffscreen -dx12 > /dev/null 2>&1
  say "light meshes: $(grep -oE 'ADP_LAYER: DONE.*' /f/ADP-Logs/crew-refit-layers.log | tail -1 | cut -c12-200) ($(( ($(date +%s) - t0) / 60 )) min)"
}
SHOTS="MH_078_ground MH_083_ground MH_088_ground"
pictures() {
  mkdir "$GPU" 2>/dev/null || { say "pictures SKIPPED: $GPU is taken"; return; }
  local t0=$(date +%s) list="$SHOTS $(for n in $SHOTS; do echo -n "${n}_civ "; done)"
  # (his careers and saves kept and put back around the run; GameUserSettings: people_shots.sh does it)
  local keep=/f/ADP-Work/crew-refit-saves; rm -rf "$keep"; mkdir -p "$keep"
  for d in Careers Saves Autosaves; do [ -d "Saved/$d" ] && cp -a "Saved/$d" "$keep/"; done
  ADP_SHOTS_LIM=420 bash Tools/people_shots.sh $list | tail -8
  for d in Careers Saves Autosaves; do [ -d "$keep/$d" ] && { rm -rf "Saved/$d"; cp -a "$keep/$d" "Saved/$d"; }; done
  rmdir "$GPU"
  local k=0
  for f in /f/ADP-Pictures/people/MH_*.png; do [ -f "$f" ] && [ $(stat -c %Y "$f") -ge $t0 ] && { cp -p "$f" "/f/ADP-Export/people/crew-refit-$(basename "$f")"; k=$((k + 1)); }; done
  say "pictures: $k -> F:/ADP-Export/people/crew-refit-*.png ($list)"
}
BUILT=""
[ $FROM -le 1 ] && build refit 78 91 ground
[ $FROM -le 2 ] && build civ 76 91 ground _civ
[ $FROM -le 3 ] && holes ${BUILT:-$(names ground $(seq 78 91)) $(for i in $(seq 76 91); do printf 'MH_%03d_ground_civ ' $i; done)}
[ $FROM -le 4 ] && pictures
[ $FROM -le 5 ] && layers
if [ $FROM -le 6 ]; then
  BUILT=""
  build civ 92 105 security _civ
  build civ 145 152 cleaner _civ
  holes $BUILT
  layers
fi
say "CHAIN DONE"
