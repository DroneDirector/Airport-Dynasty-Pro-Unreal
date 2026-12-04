#!/bin/bash
# Pictures of people in the game (owner, 2026-12-01: every new airport worker as it becomes available, and some
# passengers; the entire body in frame): each stands in turn in the Grand Hall, a full-length picture and one of the
# face (PhotoTour.cpp, -PeopleShots). The game runs FULL SCREEN on his screen (owner 12-02: he watches); it closes itself.
# Usage: bash Tools/people_shots.sh MH_137_police MH_138_police ...      Pictures: F:/ADP-Pictures/people/
R="$(cd "$(dirname "$0")/.." && pwd)"; cd "$R"
[ $# -eq 0 ] && { echo "usage: people_shots.sh MH_nnn_role ..."; exit 1; }
# (owner 12-02 evening: no more pictures for now) while F:/ADP-Logs/no-people-shots exists, nothing is taken
[ -f /f/ADP-Logs/no-people-shots ] && { echo "pictures skipped: F:/ADP-Logs/no-people-shots is set (owner: none for now)"; exit 0; }
powershell -NoProfile -Command "if (Get-CimInstance Win32_Process -Filter \"Name='UnrealEditor.exe'\" | Where-Object { \$_.CommandLine -match '-game' }) { exit 1 }" || { echo "STOP: a game copy is running"; exit 1; }
read SW SH < <(powershell -NoProfile -ExecutionPolicy Bypass -File "$(cygpath -w "$R/Tools/screen_size.ps1")" | tr -d '\r')
[ -z "$SW" ] && { SW=3840; SH=2160; }
# his saved settings are kept and put back
S="$R/Saved"; GUS="$S/Config/WindowsEditor/GameUserSettings.ini"; KEEP=$(mktemp)
[ -f "$GUS" ] && cp -p "$GUS" "$KEEP"
trap '[ -s "$KEEP" ] && cp -p "$KEEP" "$GUS"; rm -f "$KEEP"' EXIT
SHOTS="$S/Screenshots/WindowsEditor"; mkdir -p "$SHOTS"; START=$(date +%s)
LIST=$(IFS=,; echo "$*"); LIM=${ADP_SHOTS_LIM:-$((180 + 17 * $#))}   # (ADP_SHOTS_LIM: more seconds when the first load is slow - 12-04 it took 2 min)
ADP_LOG=1 timeout $LIM "/c/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64/UnrealEditor.exe" "$(cygpath -w "$R/AirportDynastyPro.uproject")" -game -PhotoTour -PeopleShots=$LIST -ShotHour=13 -fullscreen -ResX=$SW -ResY=$SH -ForceRes -Site=chablais -LocalTerrain -nosplash -handleensurepercent=0 -log=PeopleShots.log > /dev/null 2>&1
echo "game ended ($?) after $(( $(date +%s) - START )) s"
OUT=/f/ADP-Pictures/people; mkdir -p "$OUT"; N=0
for f in "$SHOTS"/MH_*.png; do [ -f "$f" ] && [ $(stat -c %Y "$f") -ge $START ] && { cp -p "$f" "$OUT/"; N=$((N + 1)); }; done
echo "$N pictures -> $OUT"
grep -E "PhotoTour:" "$S/Logs/PeopleShots.log" | sed 's/^.*PhotoTour: //' | tail -$(( $# + 3 ))
