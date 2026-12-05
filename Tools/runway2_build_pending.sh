#!/bin/bash
# Parallel runway (option A, RWY 15R/33L): waits for the MetaHuman chain (F:/ADP-Logs/mh_build.lock) and any Unreal to finish,
# compiles once, commits any leftover runway-2 files and pushes, then takes 6 aerial pictures (3840x2160, 13:00, full screen,
# Chablais) into F:/ADP-Export/runway2/. GameUserSettings, careers and saves are put aside and back.
# Summary: F:/ADP-Logs/runway2-build-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal
SUM=/f/ADP-Logs/runway2-build-summary.txt
B=~/.claude/skills/adp-code/scripts/build.sh
GPU=/f/ADP-Export/gpu.lock
OUTD=/f/ADP-Export/runway2
UE="/c/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64"
FILES="Data/airfield.json Data/Sites/chablais/site.json Data/Sites/chablais/roads.json Data/holomap-buildings.json
 Tools/make_cargo_site.py Tools/runway2_build_pending.sh Source/AirportDynastyPro/Public/Airfield.h
 Source/AirportDynastyPro/Private/Airfield.cpp Source/AirportDynastyPro/Private/HangarTow.cpp
 Source/AirportDynastyPro/Private/GSEExtra.cpp Source/AirportDynastyPro/Private/VehiclesOwned.cpp
 Source/AirportDynastyPro/Private/GSEService.cpp Source/AirportDynastyPro/Private/WindSocks.cpp
 Source/AirportDynastyPro/Private/GroundDecals.cpp Source/AirportDynastyPro/Private/UI/SHoloMap.cpp
 Source/AirportDynastyPro/Private/PhotoTour.cpp"
say() { echo "$(date '+%F %T') $*" >> $SUM; }
echo "$(date '+%F %T') waiting for mh_build.lock and Unreal to be free" > $SUM
cd $R || exit 1
for i in $(seq 1 360); do   # (up to 12 h, every 2 min)
  if [ ! -e /f/ADP-Logs/mh_build.lock ] && ! tasklist | grep -qi "UnrealEditor"; then
    OUT=$(bash $B 2>&1); RC=$?
    if [ $RC -eq 3 ]; then sleep 120; continue; fi
    say "compile exit $RC"; echo "$OUT" | tail -20 | cut -c1-300 >> $SUM
    if [ $RC -ne 0 ]; then say "COMPILE FAILED - no pictures, nothing more committed"; exit 1; fi
    if ! git diff --quiet -- $FILES; then
      git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo commit -q -m "Parallel runway RWY 15R/33L: fixes after the first compile" -- $FILES >> $SUM 2>&1 \
        && say "committed $(git rev-parse --short HEAD)" || say "COMMIT FAILED"
    fi
    git fetch -q origin >> $SUM 2>&1
    git pull --no-rebase -q origin "$(git rev-parse --abbrev-ref HEAD)" >> $SUM 2>&1 || say "PULL FAILED - not pushed"
    git push -q origin HEAD >> $SUM 2>&1 && say "PUSHED $(git rev-parse --short HEAD)" || say "PUSH FAILED or nothing to push"
    # aerial pictures
    mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN - no pictures taken, run the picture part again"; exit 0; }
    S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/runway2-keep-XXXXXX)
    PARTS="Careers Saves Autosaves ADP Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini LastActivity.txt"
    for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
    putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
      [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
    trap putback EXIT
    SHOTS="$S/Screenshots/WindowsEditor"; mkdir -p "$SHOTS" "$OUTD"; START=$(date +%s)
    ADP_LOG=1 timeout 600 "$UE/UnrealEditor.exe" "$(cygpath -w "$R/AirportDynastyPro.uproject")" -game -PhotoTour -AerialShots -ShotHour=13 \
      -fullscreen -ResX=3840 -ResY=2160 -ForceRes -Site=chablais -LocalTerrain -nosplash -handleensurepercent=0 -log=Runway2Shots.log > /dev/null 2>&1
    say "game exit $?"
    N=0; for f in "$SHOTS"/Aerial_*.png; do [ -f "$f" ] && [ $(stat -c %Y "$f") -ge $START ] && { cp -p "$f" "$OUTD/"; N=$((N+1)); }; done
    say "$N aerial pictures in F:/ADP-Export/runway2/ (6 expected)"
    grep -a "Error\|PhotoTour" "$S/Logs/Runway2Shots.log" 2>/dev/null | cut -c1-200 | tail -8 >> $SUM
    exit 0
  fi
  sleep 120
done
say "gave up after 12 h - nothing compiled"
