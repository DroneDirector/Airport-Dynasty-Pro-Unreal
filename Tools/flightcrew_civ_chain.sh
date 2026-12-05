#!/bin/bash
# Civilian copies of the pilots and cabin crew MH_040..075 (<face>_civ, to-do 406 C4d: they come and go in their own clothes
# and change at the locker - StaffShift.cpp CivviesOf). Waits until crew_refit_chain.sh and the queued compiles (headset,
# walkmap, gapfix, crew-interact, outline, dutyday) are no longer running and F:/ADP-Logs/mh_build.lock is free, takes the
# lock, then: make_metahumans_all.sh 40 75 civ -> fresh probes + hole check (as crew_refit_chain.sh) -> make_people_layers.py all.
# Backups before any overwrite. Never closes an editor or Blender it did not start. Summary: F:/ADP-Logs/flightcrew-civ-summary.txt
R="$(cd "$(dirname "$0")/.." && pwd)"; RW="$(cd "$R" && pwd -W)"; cd "$R"
ED="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
SUM=/f/ADP-Logs/flightcrew-civ-summary.txt; LOG=/f/ADP-Logs/flightcrew-civ-chain.log
LOCK=/f/ADP-Logs/mh_build.lock; PEOPLE=/f/ADP-People; SKIN=/f/ADP-Work/skin/flightcrew-civ-1205
say() { echo "$(date '+%H:%M:%S') $*" >> "$LOG"; echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
: > "$SUM"; say "queued: waits for crew_refit_chain, the queued compiles and $LOCK"
busy() { ps -ef | grep -E "crew_refit_chain|make_metahumans_all|headset_build_pending|walkmap_chain|walkmap_gapfix_chain|crew_interact_pending|outline_furn_pending|dutyday_build_pending" | grep -v grep | grep -q .; }
for i in $(seq 1 2880); do
  if ! busy && mkdir "$LOCK" 2>/dev/null; then break; fi
  [ $i = 2880 ] && { say "GAVE UP after 24 h - nothing built"; say "done"; exit 1; }
  sleep 30
done
trap 'rmdir "$LOCK" 2>/dev/null' EXIT
mkdir -p "$SKIN"; exec >> "$LOG" 2>&1
LIST=$(for i in $(seq 40 75); do for r in pilot cabin; do [ -d "$PEOPLE/Built/MH_$(printf %03d $i)_$r" ] && printf 'MH_%03d_%s_civ ' $i $r; done; done)
say "lock taken; building civilian copies 40-75 ($(echo $LIST | wc -w) people)"
p=(); for n in $LIST; do [ -e "$PEOPLE/$n.uasset" ] && p+=("Content/People/$n.uasset"); [ -d "$PEOPLE/Built/$n" ] && p+=("Content/People/Built/$n"); [ -d "$PEOPLE/Layers/$n" ] && p+=("Content/People/Layers/$n"); done
[ ${#p[@]} -gt 0 ] && bash Tools/backup.sh "${p[@]}" > /dev/null 2>&1
for n in $LIST; do [ -e "$PEOPLE/$n.uasset" ] && attrib -R "$(cygpath -w "$PEOPLE/$n.uasset")" > /dev/null; [ -d "$PEOPLE/Built/$n" ] && attrib -R "$(cygpath -w "$PEOPLE/Built/$n")\\*" /S /D > /dev/null; done
t0=$(date +%s)
bash Tools/make_metahumans_all.sh 40 75 civ | tail -40
ok=0; bad=""; BUILT=""
for n in $LIST; do [ "$(stat -c %Y "$PEOPLE/Built/$n/BP_$n.uasset" 2>/dev/null || echo 0)" -ge $t0 ] && { ok=$((ok + 1)); BUILT="$BUILT $n"; } || bad="$bad $n"; done
say "civ 40-75: $ok new, not new:${bad:- none} ($(( ($(date +%s) - t0) / 60 )) min)"
if [ -n "$BUILT" ]; then
  L=$(echo $BUILT); rm -f "$SKIN"/*.json.tmp
  MSYS2_ARG_CONV_EXCL="*" timeout 3000 "$ED" "$RW/AirportDynastyPro.uproject" -ExecutePythonScript="$RW/Tools/outfit_skin_probe.py ${L// /,} F:/ADP-Work/skin/flightcrew-civ-1205" -abslog="F:/ADP-Logs/flightcrew-civ-probe.log" -unattended -nosplash -RenderOffscreen
  clean=0; holey=""
  for n in $L; do
    [ -f "$SKIN/$n.json" ] || { holey="$holey $n(no probe)"; continue; }
    out=$(python Tools/skin_hole_check.py "$SKIN/$n.json" --png "$SKIN/$n-holes.png" 2>&1); rc=$?
    echo "$n: $(echo "$out" | tail -3 | tr '\n' ' ' | cut -c1-300)"
    [ $rc -eq 0 ] && clean=$((clean + 1)) || holey="$holey $n($(echo "$out" | grep -oiE '[0-9]+ holes?' | head -1 | tr -d ' '))"
  done
  say "hole check: $clean clean, with holes:${holey:- none} (details $LOG, pictures $SKIN/*-holes.png)"
fi
t1=$(date +%s)
timeout 7200 "$ED" "$RW/AirportDynastyPro.uproject" -ExecutePythonScript="$RW/Tools/make_people_layers.py all" -EnablePlugins=GeometryScripting -abslog="F:/ADP-Logs/flightcrew-civ-layers.log" -unattended -nosplash -RenderOffscreen -dx12 > /dev/null 2>&1
say "light meshes: $(grep -oE 'ADP_LAYER: DONE.*' /f/ADP-Logs/flightcrew-civ-layers.log | tail -1 | cut -c12-200) ($(( ($(date +%s) - t1) / 60 )) min)"
say "done"
