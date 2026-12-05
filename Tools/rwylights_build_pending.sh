#!/bin/bash
# Waits for the MetaHuman chain (F:/ADP-Logs/mh_build.lock) and any Unreal to finish, compiles once (the runway lights in
# AirfieldLights.cpp), then imports the runway/approach/PAPI fittings headless (Tools/import_runway_lights.py) and, only
# when both are clean, commits the new /Game/AirfieldLights assets and pushes (if origin is not ahead).
# Summary: F:/ADP-Logs/rwylights-build-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal
S=/f/ADP-Logs/rwylights-build-summary.txt
B=~/.claude/skills/adp-code/scripts/build.sh
L=/f/ADP-Export/gpu.lock
LOG=F:/ADP-Logs/rwylights-import.log
UE="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
echo "$(date '+%F %T') waiting for mh_build.lock and Unreal to be free" > $S
for i in $(seq 1 360); do   # (up to 12 h, every 2 min)
  if [ ! -e /f/ADP-Logs/mh_build.lock ] && ! tasklist | grep -qi "UnrealEditor"; then
    OUT=$(bash $B 2>&1); RC=$?
    if [ $RC -eq 3 ]; then sleep 120; continue; fi
    echo "$(date '+%F %T') compile exit $RC" >> $S
    echo "$OUT" | tail -25 | cut -c1-300 >> $S
    if [ $RC -ne 0 ]; then echo "NOT IMPORTED, NOT COMMITTED - compile failed" >> $S; exit 1; fi
    for j in $(seq 1 60); do mkdir $L 2>/dev/null && break; sleep 60; done
    [ -d $L ] || { echo "gpu.lock busy for an hour - compiled, not imported" >> $S; exit 1; }
    echo "$(date '+%F %T') importing the fittings" >> $S
    timeout 1500 "$UE" "$R/AirportDynastyPro.uproject" -ExecutePythonScript="$R/Tools/import_runway_lights.py" -unattended -nullrhi -nosplash -nosound -abslog="$LOG" > /dev/null 2>&1
    IRC=$?; rmdir $L
    grep -a "ADP_RWYL" "$LOG" | sed 's/.*ADP_RWYL/ /' | cut -c1-200 > /tmp/rwyl_lines.txt
    echo "import exit $IRC, $(grep -c ' ok ' /tmp/rwyl_lines.txt) meshes ok" >> $S
    grep -E "FAILED|EMPTY|MISSING|UNKNOWN" /tmp/rwyl_lines.txt | head -10 >> $S
    if ! grep -q " done" /tmp/rwyl_lines.txt || grep -qE "FAILED|EMPTY|UNKNOWN" /tmp/rwyl_lines.txt; then echo "NOT COMMITTED - import incomplete (log $LOG)" >> $S; exit 1; fi
    cd $R || exit 1
    FILES=$(ls Content/AirfieldLights/SM_Rwy*.uasset Content/AirfieldLights/SM_Appr*.uasset Content/AirfieldLights/SM_Papi*.uasset \
      Content/AirfieldLights/MI_Rwy*.uasset Content/AirfieldLights/MI_Appr*.uasset Content/AirfieldLights/MI_Papi*.uasset 2>/dev/null)
    git add $FILES Tools/rwylights_build_pending.sh
    git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo commit -m "Runway lights: fittings imported (edge, threshold, end, centreline, touchdown zone, CAT I approach barrettes + flashers, PAPI), compiled clean" \
      -- $FILES Tools/rwylights_build_pending.sh >> $S 2>&1 || { echo "COMMIT FAILED" >> $S; exit 1; }
    git fetch -q origin >> $S 2>&1
    AHEAD=$(git rev-list --count HEAD..@{u} 2>/dev/null || echo 0)
    if [ "$AHEAD" != "0" ]; then echo "origin is $AHEAD ahead - committed $(git rev-parse --short HEAD), NOT pushed" >> $S; exit 0; fi
    git push -q origin HEAD >> $S 2>&1 && echo "PUSHED $(git rev-parse --short HEAD)" >> $S || echo "PUSH FAILED - committed, not pushed" >> $S
    exit 0
  fi
  sleep 120
done
echo "$(date '+%F %T') gave up after 12 h - nothing compiled or committed" >> $S
