# Terminal CCTV (owner, 2026-11-29)

## Step 1 - cameras in the terminal and the live feed (done in code)
- List: `python Tools/make_cctv_blueprint.py --json` writes Data/cctv.json (96 cameras: id, floor, plan x/z, yaw, name,
  category). The drawings (docs/Blueprints/CCTV-*.png) come from the same list, so the numbers match.
- Placing (Source/AirportDynastyPro/Private/TerminalCctv.cpp, spawned with the terminal in ADPGameMode): each camera
  looks for an upright face (normal horizontal within 1 deg) near its plan spot, flat within 1 deg / 5 mm over the plate
  and 1.2 m down the wall, not glass, facing the way it looks (at most ~78 deg off), arm and dome clear, look free for
  2.5 m. Height 3.2 m over its own floor (2.8-3.5 m), at least 40-60 cm under the ceiling. No wall: a drop pole from
  the ceiling. Every camera's spot is logged ("CCTV 07 ..."), over 3 m from the plan is a warning, the summary line
  says how many were on walls, poles, failed.
- Model: the jetways' dome (SM_JwCamDome at 1.6x = a 24 cm PTZ dome), wall plate + arm / ceiling plate + pole from the
  engine cube and cylinder in the dome's own body paint. Instanced; the dome is Nanite.
- Feed: ONE scene capture, only the watched camera, at the screen's size, ~20 fps. PTZ: pan +-170, tilt +10..-70, FOV
  70..15 (zoom 1-5x), motors 90/60 deg/s and 25 deg/s zoom, slower when zoomed in. Switching: the new view is added to
  texture/mesh streaming, at least 6 pictures are taken behind the old one and it cuts once streaming has caught up
  (1.5 s at most). People in the view are set to tick their pose (no URO) while seen, then put back.
- Overlay drawn into the picture: CAM nn + name, floor + group, date/time from the game clock, blinking REC, PAN/TILT/ZOOM.

## Step 2 - the CCTV app (laptop and tablet): API ready
`ATerminalCctv::Get(World)`, `Cameras()` (Id, Name, Category, Floor...), `Categories()`, `Watch(Id)`, `Pan/Tilt/Zoom(delta)`,
`SetScreenSize(w, h)`, `Texture()` (call every frame while shown; the feed stops 2 s after the last call), `StopWatching()`.

## Not proven yet (needs a game run)
Where each camera really landed (log), no camera inside a wall or a sign, the first picture after a cut complete,
people animating in a feed, the feed's cost.
