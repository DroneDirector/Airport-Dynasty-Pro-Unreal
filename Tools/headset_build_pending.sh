#!/bin/bash
# Waits for the MetaHuman chain (F:/ADP-Logs/mh_build.lock) and any Unreal to finish, compiles once, and only on a clean
# compile commits the headset / pilot headwear files (stop-note 6, to-do 403) and pushes. Summary: F:/ADP-Logs/headset-build-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal
S=/f/ADP-Logs/headset-build-summary.txt
B=~/.claude/skills/adp-code/scripts/build.sh
echo "$(date '+%F %T') waiting for mh_build.lock and Unreal to be free" > $S
for i in $(seq 1 360); do   # (up to 12 h, every 2 min)
  if [ ! -e /f/ADP-Logs/mh_build.lock ] && ! tasklist | grep -qi "UnrealEditor"; then
    OUT=$(bash $B 2>&1); RC=$?
    if [ $RC -eq 3 ]; then sleep 120; continue; fi
    echo "$(date '+%F %T') compile exit $RC" >> $S
    echo "$OUT" | tail -25 | cut -c1-300 >> $S
    if [ $RC -ne 0 ]; then echo "NOT COMMITTED - compile failed" >> $S; exit 1; fi
    cd $R || exit 1
    git add Source/AirportDynastyPro/Private/PaxProps.cpp Source/AirportDynastyPro/Public/PaxProps.h \
      Source/AirportDynastyPro/Private/A320Parts.cpp Source/AirportDynastyPro/Public/A320Parts.h \
      Source/AirportDynastyPro/Private/People.cpp Tools/pilot_headwear_json.py Tools/headset_build_pending.sh \
      Data/pilot-headwear.json docs/Pilot-Cap-Sunglasses-Plan.md docs/Hired-Crew-Plan.md
    git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo commit -m "Headset neck/ears by hand in the stand safety area, pilot sunglasses and day cap on/off by hand with fades (stop-note 6, to-do 403)" \
      -- Source/AirportDynastyPro/Private/PaxProps.cpp Source/AirportDynastyPro/Public/PaxProps.h \
      Source/AirportDynastyPro/Private/A320Parts.cpp Source/AirportDynastyPro/Public/A320Parts.h \
      Source/AirportDynastyPro/Private/People.cpp Tools/pilot_headwear_json.py Tools/headset_build_pending.sh \
      Data/pilot-headwear.json docs/Pilot-Cap-Sunglasses-Plan.md docs/Hired-Crew-Plan.md >> $S 2>&1 || { echo "COMMIT FAILED" >> $S; exit 1; }
    git fetch -q origin >> $S 2>&1
    git pull --no-rebase -q origin "$(git rev-parse --abbrev-ref HEAD)" >> $S 2>&1 || { echo "PULL FAILED - committed $(git rev-parse --short HEAD), not pushed" >> $S; exit 1; }
    git push -q origin HEAD >> $S 2>&1 && echo "PUSHED $(git rev-parse --short HEAD)" >> $S || echo "PUSH FAILED - committed, not pushed" >> $S
    exit 0
  fi
  sleep 120
done
echo "$(date '+%F %T') gave up after 12 h - nothing compiled or committed" >> $S
