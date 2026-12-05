#!/bin/bash
# Builds the MetaHuman people one at a time, each in its own hidden editor session (Epic's MetaHuman build doesn't
# take a second person in the same session: the shared parts it saved the first time trip it up). Already built
# people are kept. Usage: Tools/make_metahumans_all.sh [first] [last] [build|refit|civ]   (default 0 119 build; civ = the civilian copy <face>_civ)
# A session that has finished its person but hangs on closing (seen 2026-11-12) is closed after 20 s (owner 12-03: the person is already saved by then); one that
# runs past 25 minutes is stopped and the next person goes on.
R="$(cd "$(dirname "$0")/.." && pwd -W)"
ED="C:/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor-Cmd.exe"
LOG="$R/Saved/Logs/MH_build.log"   # its own log: with the owner's editor open the default name is taken (_2.log)
FIRST=${1:-0}; LAST=${2:-119}; MODE=${3:-build}
for i in $(seq $FIRST $LAST); do
  START=$(date +%s)
  "$ED" "$R/AirportDynastyPro.uproject" -ExecutePythonScript="$R/Tools/make_metahumans.py $MODE 1 $i" -abslog="$LOG" -unattended -handleensurepercent=0 -nosplash -RenderOffscreen -dx12 > /dev/null 2>&1 &
  PID=$!
  DONE_AT=0
  while kill -0 $PID 2>/dev/null; do
    sleep 10
    NOW=$(date +%s)
    if [ $DONE_AT -eq 0 ] && [ -f "$LOG" ] && [ $(stat -c %Y "$LOG") -ge $START ] && grep -qE "ADP_MH: MH_$(printf %03d $i)_[a-z_]* (made|refitted|SEX MISMATCH|not made|already)|LogPython: Error" "$LOG"; then DONE_AT=$NOW; fi
    if { [ $DONE_AT -gt 0 ] && [ $((NOW - DONE_AT)) -gt 20 ]; } || [ $((NOW - START)) -gt 1500 ]; then
      WPID=$(cat /proc/$PID/winpid 2>/dev/null)
      [ -n "$WPID" ] && taskkill //F //T //PID $WPID > /dev/null 2>&1
      kill -9 $PID 2>/dev/null
      echo "(person $i: editor closed by force after $((NOW - START)) s)"
      break
    fi
  done
  wait $PID 2>/dev/null
  grep -E "ADP_MH: MH_[0-9]*_[a-z_]* (made|refitted|SEX MISMATCH|not made|already)|LogPython: Error" "$LOG" | tail -1 | sed 's/^.*ADP_MH: //'
done
echo "PEOPLE DONE"
