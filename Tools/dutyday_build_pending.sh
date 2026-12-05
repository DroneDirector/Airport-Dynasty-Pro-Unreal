#!/bin/bash
# Crew duty day C4d (owner 12-05): queued compile + commit of the duty-day C++ (roster in the career, morning change, lounge
# between flights, change back at the end). The edits wait OUTSIDE the tree in F:/ADP-Work/dutyday-parked so that the
# compiles queued before this one never see them. Waits until headset_build_pending, walkmap_chain, walkmap_gapfix_chain,
# crew_interact_pending, outline_furn_pending and crew_refit_chain are no longer running, no MetaHuman build
# (F:/ADP-Logs/mh_build.lock), no Unreal, the GPU lock free -> puts the edits in -> compiles (build.sh) -> commits ONLY its
# own files when it compiled, else takes the edits out again (kept in the parked folder). No game run.
# Summary: F:/ADP-Logs/dutyday-build-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal; cd "$R" || exit 1
SUM=/f/ADP-Logs/dutyday-build-summary.txt; P=/f/ADP-Work/dutyday-parked
GPU=/f/ADP-Export/gpu.lock; MH=/f/ADP-Logs/mh_build.lock
say() { echo "$(date '+%m-%d %H:%M') $*" >> "$SUM"; }
GIT() { git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo "$@"; }
CODE="Source/AirportDynastyPro/Public/Sim/ADPSimData.h Source/AirportDynastyPro/Public/StaffPeople.h Source/AirportDynastyPro/Public/PaxFlow.h Source/AirportDynastyPro/Private/StaffShift.cpp Source/AirportDynastyPro/Private/PaxCrew.cpp Source/AirportDynastyPro/Private/PaxDeboard.cpp"
: > "$SUM"; say "duty day C4d queued (waits for the other queued builds, the MetaHuman lock, no Unreal, the GPU lock)"
busy() { ps -ef | grep -E "headset_build_pending|walkmap_chain|walkmap_gapfix_chain|crew_interact_pending|outline_furn_pending|crew_refit_chain|make_metahumans_all" | grep -v grep | grep -q .; }
for i in $(seq 1 2880); do
  if ! busy && [ ! -e "$MH" ] && ! tasklist | grep -qi "UnrealEditor" && [ ! -e "$GPU" ]; then break; fi
  [ $i = 2880 ] && { say "GAVE UP after 24 h - nothing compiled"; say "done"; exit 1; }
  sleep 30
done
git update-index -q --refresh
for f in $CODE; do git diff --quiet HEAD -- "$f" || { say "STOP: $f was changed by someone else meanwhile - edits left parked in $P, nothing compiled"; say "done"; exit 1; }; done
while read f h; do [ "$(git rev-parse "HEAD:$f")" = "$h" ] || { say "STOP: $f was committed by someone else since the edits were made - edits left parked in $P (merge by hand), nothing compiled"; say "done"; exit 1; }; done < "$P/base.txt"
for f in $CODE; do cp -p "$P/$f" "$f"; done
say "edits put in; compiling"
B=$(bash ~/.claude/skills/adp-code/scripts/build.sh 2>&1); BR=$?
echo "$B" | grep -a " error \|error C\|warning C4459" | head -8 | cut -c1-240 | sed 's/^/   error: /' >> "$SUM"
echo "$B" | tail -3 | cut -c1-200 | sed 's/^/   build: /' >> "$SUM"
if [ $BR = 0 ]; then
  F="$CODE Tools/dutyday_build_pending.sh"
  GIT add -- $F && GIT commit -q -m "Crew duty day (to-do 406 C4d): 2-4 planned flights per crew saved in the career, full change at the locker in the morning, crew lounge between flights, change back and home at the end" -- $F \
    && say "C++ committed $(git rev-parse --short HEAD)" || say "C++ commit failed"
  say "push: $(git fetch -q && git pull -q --no-rebase && git push -q 2>&1 | tail -2)"
else
  for f in $CODE; do git show "HEAD:$f" > "$f"; done; git update-index -q --refresh
  say "COMPILE FAILED (exit $BR) - edits taken out again, kept in $P; nothing committed"
fi
say "done"
