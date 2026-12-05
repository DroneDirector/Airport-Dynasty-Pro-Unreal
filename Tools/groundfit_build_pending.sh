#!/bin/bash
# The ground round the parallel runway (2026-12-05): runs AFTER Tools/runway2_build_pending.sh (waits for its summary to
# say it is done) and for Unreal to be free, then: compiles once (the fence's own outline, FAirfieldData::InsideM), remakes
# the terrain tiles over the airport flattened to the new fence (MakeTerrain.py, the airport level kept), the land along the
# roads (make_land_corridor.py, the -DumpLand land meshes), the road bake and the walkers' map, all for Chablais.
# GameUserSettings, careers and saves are put aside and back. Commits only its own sources after a good compile.
# Summary: F:/ADP-Logs/groundfit-build-summary.txt
R=/c/Users/Simon/Documents/Airport-Dynasty-Pro-Unreal
SUM=/f/ADP-Logs/groundfit-build-summary.txt
RW=/f/ADP-Logs/runway2-build-summary.txt
B=~/.claude/skills/adp-code/scripts/build.sh
GPU=/f/ADP-Export/gpu.lock
UE="/c/Program Files/Epic Games/UE_5.7/Engine/Binaries/Win64"
FILES="Data/airfield.json Tools/groundfit_build_pending.sh Tools/clear_site_trees.py Tools/MakeTerrain.py Tools/make_site_trees.py
 Tools/make_land_corridor.py Tools/make_grass_area.py Tools/check_ground_poke.py Tools/road_ground.py Tools/make_cargo_site.py
 Source/AirportDynastyPro/Public/Airfield.h Source/AirportDynastyPro/Private/Airfield.cpp Source/AirportDynastyPro/Private/Globe.cpp
 Source/AirportDynastyPro/Private/RoadNetwork.cpp Source/AirportDynastyPro/Private/LandCorridor.cpp Source/AirportDynastyPro/Private/GrassField.cpp"
say() { echo "$(date '+%F %T') $*" >> $SUM; }
echo "$(date '+%F %T') waiting for the runway-2 build to finish, then for Unreal to be free" > $SUM
cd $R || exit 1
done_rw() { [ -f $RW ] && grep -q "aerial pictures in\|COMPILE FAILED\|GPU LOCK TAKEN\|gave up" $RW; }
for i in $(seq 1 540); do   # (up to 18 h, every 2 min)
  if done_rw && [ ! -e /f/ADP-Logs/mh_build.lock ] && ! tasklist | grep -qi "UnrealEditor"; then
    OUT=$(bash $B 2>&1); RC=$?
    if [ $RC -eq 3 ]; then sleep 120; continue; fi
    say "compile exit $RC"; echo "$OUT" | tail -12 | cut -c1-300 >> $SUM
    if [ $RC -ne 0 ]; then say "COMPILE FAILED - nothing baked, nothing committed"; exit 1; fi
    if ! git diff --quiet -- $FILES; then
      git -c user.name=DroneDirector -c user.email=simon@dronedirector.fo commit -q -m "Ground round the parallel runway: fixes after the first compile" -- $FILES >> $SUM 2>&1 \
        && say "committed $(git rev-parse --short HEAD)" || say "COMMIT FAILED"
      git fetch -q origin >> $SUM 2>&1
      [ "$(git rev-list --count HEAD..@{u} 2>/dev/null)" = "0" ] && { git push -q origin HEAD >> $SUM 2>&1 && say "PUSHED"; } || say "origin ahead or no upstream - not pushed"
    fi
    # 1) the terrain tiles over the airport, flattened to the fence's outline (CPU; the airport level kept)
    timeout 10800 python -I Tools/MakeTerrain.py --out F:/ADP-Terrain/tiles-v2 --bbox 6.8747 46.3332 6.9359 46.3898 --minz 9 --resume --keep-site-height \
      > /f/ADP-Logs/groundfit-terrain.log 2>&1
    say "terrain tiles exit $? ($(tail -1 /f/ADP-Logs/groundfit-terrain.log | cut -c1-160))"
    # 2) the land data along the roads and the grass ring (CPU)
    python -I Tools/make_land_corridor.py --site chablais > /f/ADP-Logs/groundfit-corridor.log 2>&1; say "land corridor exit $?"
    python -I Tools/make_grass_area.py --site chablais > /f/ADP-Logs/groundfit-grass.log 2>&1; say "grass area exit $?"
    # 3) the Unreal bakes (game windows of our own; settings put aside and back)
    mkdir "$GPU" 2>/dev/null || { say "GPU LOCK TAKEN - land meshes, road bake and walkers' map NOT made; run steps 3 again"; exit 0; }
    S="$R/Saved"; KEEP=$(mktemp -d /f/ADP-Logs/groundfit-keep-XXXXXX)
    PARTS="Careers Saves Autosaves ADP Config/Windows/GameUserSettings.ini Config/WindowsEditor/GameUserSettings.ini LastActivity.txt"
    for p in $PARTS; do [ -e "$S/$p" ] && { mkdir -p "$KEEP/$(dirname $p)"; cp -rp "$S/$p" "$KEEP/$p"; }; done
    putback() { local OK=1; for p in $PARTS; do [ -e "$KEEP/$p" ] || continue; rm -rf "$S/$p"; mkdir -p "$S/$(dirname $p)"; cp -rpT "$KEEP/$p" "$S/$p" || OK=0; done
      [ $OK = 1 ] && rm -rf "$KEEP" || say "PUT BACK FAILED - copy kept in $KEEP"; rmdir "$GPU" 2>/dev/null; }
    trap putback EXIT
    # the land meshes (Tools/make_land_nanite.sh, here with the Chablais site named)
    rm -rf "$R/Content/Land/Corridor"
    timeout 900 "$UE/UnrealEditor.exe" "$(cygpath -w "$R/AirportDynastyPro.uproject")" -game -DumpLand -Site=chablais -LocalTerrain -windowed -ResX=640 -ResY=360 \
      -nosplash -log=DumpLand.log > /dev/null 2>&1
    say "DumpLand exit $? - $(grep -a "Land corridor" "$S/Logs/DumpLand.log" | tail -1 | cut -c30-200)"
    python "$R/Tools/land_nanite.py" > /f/ADP-Logs/groundfit-landnanite.log 2>&1; say "land_nanite exit $?"
    timeout 1800 "$UE/UnrealEditor-Cmd.exe" "$(cygpath -w "$R/AirportDynastyPro.uproject")" -ExecutePythonScript="$(cygpath -w "$R/Tools/set_land_corridor.py")" \
      -unattended -nullrhi -nosplash > /dev/null 2>&1
    say "set_land_corridor exit $? - $(grep -a "ADP_LAND\|LogPython: Error" "$S/Logs/AirportDynastyPro.log" | tail -2 | cut -c30-200 | tr '\n' ' ')"
    bash Tools/bake_roads.sh chablais > /f/ADP-Logs/groundfit-roads.log 2>&1; say "road bake exit $? ($(tail -1 /f/ADP-Logs/groundfit-roads.log | cut -c1-160))"
    bash Tools/bake_paxnav.sh chablais > /f/ADP-Logs/groundfit-paxnav.log 2>&1; say "walkers' map exit $? ($(tail -1 /f/ADP-Logs/groundfit-paxnav.log | cut -c1-160))"
    say "DONE - not looked at in the game (no pictures taken)"
    exit 0
  fi
  sleep 120
done
say "gave up after 18 h - nothing compiled"
