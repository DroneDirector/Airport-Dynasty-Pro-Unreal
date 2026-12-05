# Where the grass grows outside the airfield (owner, 2026-11-15: "cover the custom ground ... by grass, not the road or
# the curb ... and the normal globe around the airport, several kilometres ... the exact same grass ... at least 30 m
# away from the ocean, and also if there's a big water"). Two things, from one map:
#  - Data/grass-area.png + .json: a map in plan metres (5 m a pixel) of where the airfield's grass may grow on the
#    globe and on our own land: a ring RING m out round the airfield, and all our land along the roads and the town
#    (its outline from Data/land-corridor.json, and MARGIN m round it) - never within WATER_GAP m of the sea, a lake or
#    a river (the land cover's water). AGrassField reads it (GrassField.cpp): the airfield's own grass, near you.
#  - Content/Data/grass-tiles/{z}/{x}/{y}.png: the globe's grass colour over the same area (Globe.cpp: an overlay on
#    the satellite picture, Cesium's geographic tiles, y counted from the south) - the airfield ground grass's own
#    colour (its scan Art/Ground/Scans/grass_ground, tinted as MI_ggrass: Tools/set_ground.py), a gentle variation in
#    it, fading into the satellite picture over FADE m at its edge, clear over water. From afar the land reads as the
#    same grass where the blades stop.
#   python Tools/make_grass_area.py --site chablais
# A site (Site.h, Data/Sites/<id>) reads its own land, roads and town and writes everything into its own folder:
# Data/Sites/<id>/grass-area.* and grass-tiles/, copied to Content/Data/Sites/<id> (where the game reads them;
# release_pc.sh copies Data into Content/Data, so the tiles ship). Its water is ESA WorldCover's class 80 (10 m, CC BY
# 4.0, F:/ADP-Terrain/worldcover: the lake and the rivers); the globe's land-cover tiles only reach Iceland.
# (2026-11-28: the script wrote only Content/Data/grass-tiles for the old default site, never a site's folder, and
# Content/Data is remade from Data at every release - Chablais had no tiles: "Globe: no grass colour tiles")
import json, math, shutil, sys
from pathlib import Path
import numpy as np
from PIL import Image, ImageDraw
from scipy import ndimage

ROOT = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(ROOT / 'Tools'))
import make_land_corridor as LC

RING = 5000.0        # m round the airfield's boundary
MARGIN = 300.0       # m round our own land (its band along the roads, the town)
WATER_GAP = 30.0     # m kept clear of water
FADE = 250.0         # m the globe's grass colour fades into the satellite picture
STEP = 2.5           # m a pixel of the map (fine enough to keep the far grass off an 8 m road)
TINT = (0.66, 1.16, 0.50)   # MI_ggrass's Color (Tools/set_ground.py)
ZMIN, ZMAX = 0, 5    # the colour tiles' levels, one root over the area (5: about 2 m a pixel)
WORLDCOVER = Path('F:/ADP-Terrain/worldcover')


def worldcover_water(lon, lat):
    """True where ESA WorldCover 2021 says permanent water (class 80) at each point (nearest 10 m pixel)."""
    import rasterio
    from rasterio.windows import from_bounds
    out = np.zeros(len(lon), bool)
    for la0 in range(int(math.floor(lat.min() / 3) * 3), int(math.floor(lat.max() / 3) * 3) + 1, 3):
        for lo0 in range(int(math.floor(lon.min() / 3) * 3), int(math.floor(lon.max() / 3) * 3) + 1, 3):
            f = WORLDCOVER / ('ESA_WorldCover_10m_2021_v200_%s%02d%s%03d_Map.tif' % ('N' if la0 >= 0 else 'S', abs(la0), 'E' if lo0 >= 0 else 'W', abs(lo0)))
            sel = (lat >= la0) & (lat < la0 + 3) & (lon >= lo0) & (lon < lo0 + 3)
            if not sel.any(): continue
            if not f.exists(): sys.exit('no WorldCover tile %s (the water for the grass)' % f)
            with rasterio.open(f) as r:
                w, s_, e, n = lon[sel].min(), lat[sel].min(), lon[sel].max(), lat[sel].max()
                win = from_bounds(w, s_, e, n, r.transform).round_offsets().round_lengths()
                d = r.read(1, window=win, boundless=True, fill_value=0)
                T = r.window_transform(win)
                c = ((lon[sel] - T.c) / T.a).astype(int); rr = ((lat[sel] - T.f) / T.e).astype(int)
                ok = (c >= 0) & (c < d.shape[1]) & (rr >= 0) & (rr < d.shape[0])
                v = np.zeros(sel.sum(), bool); v[ok] = d[rr[ok], c[ok]] == 80
                out[sel] = v
    return out


def main():
    F, H, O, E, N, U = LC.georef()
    D = LC.site_dir()                                                   # (Data, or Data/Sites/<id>)
    C = ROOT / 'Content' / 'Data' / ('Sites/' + LC.SITE if LC.SITE else '')
    print('site', LC.SITE or '(default)', '->', D)
    B = F['boundary']
    cor = json.loads((D / 'land-corridor.json').read_text(encoding='utf-8'))
    outline = [np.array(r, float) for r in cor['outline']]
    allx = np.concatenate([o[:, 0] for o in outline] + [np.array([B['x0'] - RING, B['x1'] + RING])])
    ally = np.concatenate([o[:, 1] for o in outline] + [np.array([B['y0'] - RING, B['y1'] + RING])])
    x0, x1 = allx.min() - MARGIN - FADE - 50, allx.max() + MARGIN + FADE + 50
    y0, y1 = ally.min() - MARGIN - FADE - 50, ally.max() + MARGIN + FADE + 50
    nx, ny = int((x1 - x0) / STEP) + 1, int((y1 - y0) / STEP) + 1
    print('grass map %d x %d (%.1f x %.1f km)' % (nx, ny, (x1 - x0) / 1000, (y1 - y0) / 1000))
    X = x0 + (np.arange(nx) + 0.5) * STEP; Y = y0 + (np.arange(ny) + 0.5) * STEP
    # the ring: distance outside the airfield's box, up to RING (inside the box: the airfield's own grass, not ours)
    dx = np.maximum(np.maximum(B['x0'] - X, X - B['x1']), 0)[None, :]; dy = np.maximum(np.maximum(B['y0'] - Y, Y - B['y1']), 0)[:, None]
    d_air = np.hypot(dx, dy)
    if B.get('pts'):   # (the fence's own outline, 2026-12-05: the distance outside it)
        import shapely
        GX_, GY_ = np.meshgrid(X, Y)
        d_air = shapely.distance(shapely.Polygon(B['pts']), shapely.points(GX_.ravel(), GY_.ravel())).reshape(GX_.shape)
    inside_air = (d_air == 0)
    # our land: its outline filled, then MARGIN round it
    im = Image.new('L', (nx, ny), 0); dr = ImageDraw.Draw(im)
    for o in outline: dr.polygon([((px - x0) / STEP, (py - y0) / STEP) for px, py in o], fill=255)
    land = np.asarray(im) > 0
    GX, GY = np.meshgrid(X, Y)
    d_land = ndimage.distance_transform_edt(~land) * STEP
    # the area, and its distance to the edge (for the colour's fade)
    area = ((d_air <= RING) & ~inside_air) | (d_land <= MARGIN)
    # water, from the land cover: the sea and lakes and rivers; 30 m kept clear
    lon, lat = LC.plan_to_lonlat(GX.ravel(), GY.ravel(), H, O, E, N)
    if LC.SITE: water = worldcover_water(lon, lat).reshape(ny, nx); rgb = None
    else: rgb = LC.landcover_rgb(lon, lat).reshape(ny, nx, 3)
    # (the game's land-cover palette draws water dark blue, about (28, 52, 78): Tools/MakeLandCover.py)
    if rgb is not None: water = (np.abs(rgb[..., 0] - 28) < 22) & (np.abs(rgb[..., 1] - 52) < 22) & (np.abs(rgb[..., 2] - 78) < 26) & (rgb[..., 2] > rgb[..., 0] + 25)
    water = ndimage.binary_opening(water, iterations=1)       # (single specks are the picture's noise, not water)
    d_water = ndimage.distance_transform_edt(~water) * STEP
    grass = area & (d_water >= WATER_GAP)
    # no grass on what is built: every road (its lanes and pavements, 1 m more), the car parks, the junctions' corners,
    # the town's buildings - the far and middle grass measure the ground only every 20 m / 2.5 m and stood on the roads
    # (2026-11-15); the map says where they may not
    built = Image.new('L', (nx, ny), 0); bd = ImageDraw.Draw(built)
    RJ = json.loads((D / 'roads.json').read_text(encoding='utf-8'))
    def px(p): return ((p[0] - x0) / STEP, (p[1] - y0) / STEP)
    def lw(l): return l['w'] if isinstance(l['w'], (int, float)) else max(w for _, w in l['w'])
    for r in RJ['roads']:
        if r.get('test'): continue
        P = [tuple(p[:2]) for p in r['pts']]
        if r.get('closed'): P = P + [P[0]]
        half = max(sum(lw(l) for l in r['lanes']['left']), sum(lw(l) for l in r['lanes']['right']))   # (the road itself: grass right to its edge, 2026-11-15)
        dense = []
        for i in range(len(P) - 1):
            for k in range(4): t = k / 4; dense.append((P[i][0] * (1 - t) + P[i + 1][0] * t, P[i][1] * (1 - t) + P[i + 1][1] * t))
        dense.append(P[-1])
        bd.line([px(p) for p in dense], fill=255, width=max(1, int(round(2 * half / STEP))), joint='curve')
        for p in (dense[0], dense[-1]):
            c = px(p); rr = half / STEP; bd.ellipse([c[0] - rr, c[1] - rr, c[0] + rr, c[1] + rr], fill=255)
        if r.get('closed'):   # a turning circle or a roundabout: its middle too
            cx = sum(p[0] for p in P[:-1]) / (len(P) - 1); cy = sum(p[1] for p in P[:-1]) / (len(P) - 1)
            c = px((cx, cy)); rr = (max(math.dist((cx, cy), p) for p in P) + half) / STEP
            bd.ellipse([c[0] - rr, c[1] - rr, c[0] + rr, c[1] + rr], fill=255)
    for f_ in RJ.get('fills', []): bd.polygon([px(p) for p in f_['pts']], fill=255)
    for lot in RJ.get('lots', []):
        fr = lot.get('frame')
        if fr: o, u, v = fr['o'], fr['u'], fr['v']; corner = lambda a, b: (o[0] + u[0] * a + v[0] * b, o[1] + u[1] * a + v[1] * b)
        else: corner = lambda a, b: (a, b)
        bd.polygon([px(corner(a, b)) for a, b in ((lot['x0'], lot['y0']), (lot['x1'], lot['y0']), (lot['x1'], lot['y1']), (lot['x0'], lot['y1']))], fill=255)
    TB = D / 'town-buildings.json'
    if TB.exists():
        for b in json.loads(TB.read_text(encoding='utf-8'))['buildings'].values():
            o, u, v, sz = b['o'], b['u'], b['v'], b['size']
            corner = lambda a, c: (o[0] + u[0] * a + v[0] * c, o[1] + u[1] * a + v[1] * c)
            bd.polygon([px(corner(a, c)) for a, c in ((sz[0] - 1, sz[1] - 1), (sz[2] + 1, sz[1] - 1), (sz[2] + 1, sz[3] + 1), (sz[0] - 1, sz[3] + 1))], fill=255)
    built = np.asarray(built) > 0
    # (two things in one map: 255 grass ground, 128 grass ground under a road or other built thing - the near and middle
    # grass measure the ground themselves and find the road first, so they read only "grass ground" and grow right to its
    # edge; only the far tufts, on a 20 m grid, keep off the 128s - 2026-11-15: one mark for both left a bare strip by
    # the roads)
    area_px = np.where(grass & ~built, 255, np.where(grass & built, 128, 0)).astype(np.uint8)
    print('built over (roads, car parks, buildings): %.2f km2' % (built.sum() * STEP * STEP / 1e6))
    grass_only = grass & ~built
    print('grass %.1f km2, water near it %.2f km2' % (grass.sum() * STEP * STEP / 1e6, (water & (d_land <= MARGIN + 500)).sum() * STEP * STEP / 1e6))
    # the map for the blades (row 0 = y0, the plan's south... as the json says: pixel (i, j) is at x0 + i*step, y0 + j*step)
    Image.fromarray(area_px).save(D / 'grass-area.png', optimize=True)
    (D / 'grass-area.json').write_text(json.dumps({'source': 'Tools/make_grass_area.py', 'x0': x0, 'y0': y0, 'step': STEP, 'nx': nx, 'ny': ny,
        'ring': RING, 'margin': MARGIN, 'waterGap': WATER_GAP}, indent=1), encoding='utf-8')
    C.mkdir(parents=True, exist_ok=True)
    for f in ('grass-area.png', 'grass-area.json'): shutil.copyfile(D / f, C / f)
    # the colour's strength: full on the grass, fading out over FADE m beyond it; nothing over water (with its gap)
    d_out = ndimage.distance_transform_edt(~(grass | built)) * STEP
    alpha = np.clip(1.0 - d_out / FADE, 0, 1); alpha = alpha * alpha * (3 - 2 * alpha)
    alpha[d_water < WATER_GAP] = np.clip((d_water[d_water < WATER_GAP] - WATER_GAP * 0.4) / (WATER_GAP * 0.6), 0, 1) * alpha[d_water < WATER_GAP]
    # (inside the airfield too: where the land rises above the airfield's own ground, it shows - green, not black sand)
    alpha[inside_air] = 1.0
    # the colour: the airfield grass scan's own mean colour, tinted as MI_ggrass
    scan = np.asarray(Image.open(ROOT / 'Art' / 'Ground' / 'Scans' / 'grass_ground' / 'grass_ground_diff_4k.jpg').convert('RGB').resize((256, 256)), np.float32) / 255.0
    lin = np.where(scan <= 0.04045, scan / 12.92, ((scan + 0.055) / 1.055) ** 2.4).mean((0, 1)) * np.array(TINT)
    srgb = np.where(lin <= 0.0031308, lin * 12.92, 1.055 * np.power(np.clip(lin, 0, None), 1 / 2.4) - 0.055)
    print('grass colour (sRGB)', np.round(srgb * 255).astype(int))
    # tiles: Cesium geographic (2 x 1 roots), y from the south
    out = D / 'grass-tiles'                                             # (in Data: release_pc.sh ships it from there)
    if out.exists(): shutil.rmtree(out)
    corners_lon, corners_lat = LC.plan_to_lonlat(np.array([x0, x1, x0, x1]), np.array([y0, y0, y1, y1]), H, O, E, N)
    W_, E_, S_, N_ = corners_lon.min(), corners_lon.max(), corners_lat.min(), corners_lat.max()
    He = H                                                              # (the site's heading, not airfield.json's)
    rng = np.random.default_rng(3)
    noise_big = ndimage.gaussian_filter(rng.standard_normal((ny // 8 + 2, nx // 8 + 2)), 6)
    noise_big /= max(1e-6, noise_big.std())
    # (Cesium numbers the tiles inside the rectangle it is given: one root tile over the whole area, every tile of every
    # level written - a missing one stops the layer - 2026-11-15)
    count = 0
    for z in range(0, ZMAX + 1):
        n_ = 1 << z
        sx, sy = (E_ - W_) / n_, (N_ - S_) / n_
        for tx in range(n_):
            for ty in range(n_):
                lo0, la0 = W_ + tx * sx, S_ + ty * sy
                u = (np.arange(256) + 0.5) / 256
                LON, LAT = np.meshgrid(lo0 + u * sx, la0 + (1 - u) * sy)            # (rows north first)
                lo, la = np.radians(LON.ravel()), np.radians(LAT.ravel())
                nn = LC.rg.A_ / np.sqrt(1 - LC.rg.E2 * np.sin(la) ** 2)
                P = np.stack([nn * np.cos(la) * np.cos(lo), nn * np.cos(la) * np.sin(lo), nn * (1 - LC.rg.E2) * np.sin(la)], 1) - O[None, :]
                e = P @ E; n = P @ N
                PX = e * math.sin(He) + n * math.cos(He); PY = -e * math.cos(He) + n * math.sin(He)
                ix = ((PX - x0) / STEP).astype(int); iy = ((PY - y0) / STEP).astype(int)
                ok = (ix >= 0) & (ix < nx) & (iy >= 0) & (iy < ny)
                a = np.zeros(len(ix)); a[ok] = alpha[iy[ok], ix[ok]]
                v = np.zeros(len(ix))
                if ok.any(): v[ok] = ndimage.map_coordinates(noise_big, [(PY[ok] - y0) / STEP / 8.0, (PX[ok] - x0) / STEP / 8.0], order=1, mode='nearest')   # (smooth: no squares)
                col = np.clip(srgb[None, :] * (1.0 + 0.06 * v[:, None]), 0, 1)
                img = np.concatenate([col * 255, a[:, None] * 255], 1).reshape(256, 256, 4).astype(np.uint8)
                p = out / str(z) / str(tx); p.mkdir(parents=True, exist_ok=True)
                Image.fromarray(img, 'RGBA').save(p / ('%d.png' % ty), optimize=True)
                count += 1
        print('  level %d done (%d tiles so far)' % (z, count))
    (out / 'tiles.json').write_text(json.dumps({'west': W_, 'south': S_, 'east': E_, 'north': N_, 'minLevel': ZMIN, 'maxLevel': ZMAX}, indent=1), encoding='utf-8')
    if (C / 'grass-tiles').exists(): shutil.rmtree(C / 'grass-tiles')
    shutil.copytree(out, C / 'grass-tiles')
    print('grass colour tiles: %d, %.1f MB' % (count, sum(f.stat().st_size for f in out.rglob('*.png')) / 1e6))


if __name__ == '__main__':
    if '--site' in sys.argv: LC.SITE = sys.argv[sys.argv.index('--site') + 1]
    main()
