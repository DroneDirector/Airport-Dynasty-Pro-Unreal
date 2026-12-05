#!/bin/bash
# Parallel-runway routes (Data/procedures.json, ADPProcedures, SimTraffic runway choice / crossings / exits, AirTraffic per-runway
# occupancy): runs AFTER Tools/runway2_build_pending.sh - waits for its last line in F:/ADP-Logs/runway2-build-summary.txt, then
# for the MetaHuman lock and any Unreal to be free; compiles once, commits any fixes to these files, fetches, pulls and pushes.
# No game run, no pictures. Summary: F:/ADP-Logs/routes-build-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal
SUM=/f/ADP-Logs/routes-build-summary.txt
PRE=/f/ADP-Logs/runway2-build-summary.txt
B=~/.claude/skills/adp-code/scripts/build.sh
FILES="Data/procedures.json Source/AirportDynastyPro/Public/ADPProcedures.h Source/AirportDynastyPro/Private/ADPProcedures.cpp
 Source/AirportDynastyPro/Public/SimTraffic.h Source/AirportDynastyPro/Private/SimTraffic.cpp
 Source/AirportDynastyPro/Public/AirTraffic.h Source/AirportDynastyPro/Private/AirTraffic.cpp Tools/routes_build_pending.sh"
say() { echo "$(date '+%F %T') $*" >> $SUM; }
echo "$(date '+%F %T') waiting for the runway-2 build to finish (its summary's last line)" > $SUM
cd $R || exit 1
for i in $(seq 1 540); do   # (up to 18 h, every 2 min)
  if grep -qE "PUSHED|PUSH FAILED|PULL FAILED|COMPILE FAILED|gave up|aerial pictures|GPU LOCK|PUT BACK FAILED" $PRE 2>/dev/null \
     && [ ! -e /f/ADP-Logs/mh_build.lock ] && ! tasklist | grep -qi "UnrealEditor"; then
    OUT=$(bash $B 2>&1); RC=$?
    if [ $RC -eq 3 ]; then sleep 120; continue; fi
    say "compile exit $RC"; echo "$OUT" | grep -E "error|warning C4|Result|Succeeded|Failed" | tail -25 | cut -c1-300 >> $SUM
    if [ $RC -ne 0 ]; then say "COMPILE FAILED - not pushed (sources committed uncompiled)"; exit 1; fi
    if ! git diff --quiet -- $FILES; then
      git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo commit -q -m "Parallel runways: arrivals and departures per runway end, fixes after the first compile" -- $FILES >> $SUM 2>&1 \
        && say "committed $(git rev-parse --short HEAD)" || say "COMMIT FAILED"
    fi
    git fetch -q origin >> $SUM 2>&1
    git pull --no-rebase -q origin "$(git rev-parse --abbrev-ref HEAD)" >> $SUM 2>&1 || { say "PULL FAILED - not pushed"; exit 1; }
    git push -q origin HEAD >> $SUM 2>&1 && say "PUSHED $(git rev-parse --short HEAD)" || say "PUSH FAILED or nothing to push"
    exit 0
  fi
  sleep 120
done
say "gave up after 18 h - nothing compiled"
