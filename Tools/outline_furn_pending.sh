#!/bin/bash
# Commits the crew-furniture outline (InteractOutline.cpp) once crew_interact_pending.sh has compiled the tree cleanly.
cd /c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal || exit 1
S=/f/ADP-Logs/crew-interact-summary.txt; O=/f/ADP-Logs/outline-furn-summary.txt
until [ -f "$S" ] && grep -qE "C\+\+ committed|COMPILE FAILED|C\+\+ commit failed" "$S"; do sleep 120; done
if grep -q "C++ committed" "$S"; then
  F="Source/AirportDynastyPro/Private/InteractOutline.cpp Tools/outline_furn_pending.sh"
  git add -- $F && git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo commit -q -m "Crew section: every usable piece (lockers, doors, drawers, flaps, switches, curtains, recliners, coffee button) outlined when you face it, the same pick as the E / X prompt" -- $F \
    && git fetch -q && git pull -q --no-rebase && git push -q && echo "$(date '+%F %T') outline committed $(git rev-parse --short HEAD)" > "$O" || echo "$(date '+%F %T') outline commit failed" > "$O"
else echo "$(date '+%F %T') compile failed - outline not committed" > "$O"; fi
