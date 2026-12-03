# Skin under an outfit removed at build time, HEAD and BODY (owner STANDING: nothing under an outfit shows through it;
# 12-02 a brown skin patch came through the yellow techwear top at a passenger's shoulder/collar). Generalised from
# Tools/cabin_head_mask.py: the MetaHuman head mesh carries the neck, shoulders and upper chest, the body mesh the rest.
# From a built person's meshes (Tools/outfit_skin_probe.py json: face/body/cloth, each v, t, uv per vertex) every skin
# point the cloth covers (cloth in front within FRONT cm) or that pokes through it (cloth behind within 3 cm) is
# hidden; triangles all hidden = black (removed), partly hidden = grey (pulled in under the cloth's edge), white
# islands enclosed by black = under loose cloth, removed as well. The body map is darkened onto a base mask (Epic's
# default-garment one) so nothing it already removed comes back. UVs are the same for every MetaHuman: one map per outfit.
#   python Tools/outfit_skin_mask.py <probe.json> <head.png> <body.png> [base_body_mask.png]
#   python Tools/outfit_skin_mask.py <probe.json> --fit <head.png> <body.png> [probe2.json ...]   (darken what still pokes through)
#   python Tools/outfit_skin_mask.py <cut_probe.json> --keep-removed <uncut_probe.json> <body.png>   (ALWAYS after drawing from a person the outfit's own map cut)
#   python Tools/outfit_skin_mask.py <probe.json> --check     (after a rebuild: skin points still outside the cloth)
#   python Tools/outfit_skin_mask.py <probe.json> --sim <head.png> <body.png>   (Unreal's removal replayed, then the check)
# 12-02 lesson: Unreal removes a triangle only if EVERY pixel it touches (corner pixels included) is <= 0.1, and reads the
# body's u 1-2 one pixel to the right; plain polygon fills at 2048 px removed nothing. The outfit's own body map is the
# base (Epic's default-garment map does not line up with the techwear body). Draw from an UNCUT person (full meshes).
import json, sys
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import binary_fill_holes
from PIL import Image, ImageDraw

SIZE = 2048
d = json.load(open(sys.argv[1]))
C, Ct = np.array(d['cloth']['v'], float), np.array(d['cloth']['t'], int)
A, B, Cc = C[Ct[:, 0]], C[Ct[:, 1]], C[Ct[:, 2]]
cent = (A + B + Cc) / 3
R = max(np.linalg.norm(X - cent, axis=1).max() for X in (A, B, Cc))
ctree, vtree = cKDTree(cent), cKDTree(C)


def hit(o, dvec, maxd):
    cand = ctree.query_ball_point(o, maxd + R)
    if not cand: return False
    cand = np.array(cand); a, b, c = A[cand], B[cand], Cc[cand]
    e1, e2 = b - a, c - a; pv = np.cross(dvec, e2); det = (e1 * pv).sum(1)
    ok = np.abs(det) > 1e-9; inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
    tv = o - a; u = (tv * pv).sum(1) * inv; qv = np.cross(tv, e1); v = (dvec * qv).sum(1) * inv; t = (e2 * qv).sum(1) * inv
    return bool(np.any(ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0.01) & (t < maxd)))


def skin(part, near, front):
    """The part's vertices, triangles, UVs and which used vertices are under (front) or through (behind) the cloth."""
    F, Ft = np.array(d[part]['v'], float), np.array(d[part]['t'], int)
    fn = np.cross(F[Ft[:, 1]] - F[Ft[:, 0]], F[Ft[:, 2]] - F[Ft[:, 0]]); n = np.zeros_like(F)
    for k in range(3): np.add.at(n, Ft[:, k], fn)
    n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
    used = np.unique(Ft.ravel())
    if part == 'face':   # the skull cap: normals point away from its centre
        ref = used[F[used, 2] > F[used, 2].max() - 12]
    else:                # the torso: normals point away from the body's middle line
        z = F[used, 2]; ref = used[(z > np.percentile(z, 55)) & (z < np.percentile(z, 75))]
    c = F[ref].mean(0); r = F[ref] - c
    if part != 'face': r[:, 2] = 0
    if np.mean((r * n[ref]).sum(1)) < 0: n = -n
    dd, _ = vtree.query(F)
    under = np.zeros(len(F), bool); through = np.zeros(len(F), bool)
    for i in used[dd[used] < near]:
        through[i] = hit(F[i], -n[i], 3.0)
        under[i] = through[i] or hit(F[i], n[i], front)
    return F, Ft, np.array(d[part]['uv'], float), used, under, through   # (the body's UVs sit in the 2nd UDIM tile: u 1-2)


def ue_pixels(UV, res):
    """UV -> the corner coordinates Unreal's geometry removal uses (MetaHumanGeometryRemoval.cpp ShouldStripTriangle:
    floor(FMath::Wrap(uv * res + tiny, 0, res - 1))). The body's u 1-2 lands ONE pixel right of u - 1 (Wrap's range is
    res - 1, not res): drawn without that, every map is off by a pixel."""
    X = (np.asarray(UV, float) + 1e-4) * res; hi = res - 1.0
    over = X > hi; X = np.where(over, np.mod(X - hi, hi), X); X = np.where(over & (X == 0), hi, X)
    return np.floor(X).astype(int)


def cells(P):
    """The pixels Unreal tests for one triangle (corner coordinates P 3x2): every pixel x in [minx, maxx), y in
    [miny, maxy) whose closed square touches the closed triangle (touching counts); a triangle thinner than a pixel
    tests only its corner pixel. Removed only if ALL of them are <= MaxCullValue."""
    mn, mx = P.min(0), P.max(0)
    if mn[0] == mx[0] or mn[1] == mx[1]: return [(mn[0], mn[1])]
    xs, ys = np.meshgrid(np.arange(mn[0], mx[0]), np.arange(mn[1], mx[1])); xs, ys = xs.ravel(), ys.ravel()
    ok = np.ones(len(xs), bool)
    for k in range(3):   # separating axis: each triangle edge normal (x and y axes are the bbox itself)
        a, b, c = P[k], P[(k + 1) % 3], P[(k + 2) % 3]; nrm = np.array([a[1] - b[1], b[0] - a[0]], float)
        side = np.dot(c - a, nrm); lim = np.dot(a, nrm)
        corners = np.stack([np.dot(np.stack([xs + dx, ys + dy], 1), nrm) for dx in (0, 1) for dy in (0, 1)], 1)
        ok &= ~((corners < lim).all(1) if side > 0 else (corners > lim).all(1)) if side != 0 else ok
    return list(zip(xs[ok], ys[ok]))


def draw(Ft, UV, hidden, out, base=None, size=SIZE):
    """Black = removed: every pixel Unreal tests for a fully hidden triangle; grey = partly hidden (pulled in)."""
    P = ue_pixels(UV, size)
    a = np.full((size, size), 255, np.uint8); full = part = 0
    hs = hidden[Ft].sum(1)
    for tri in Ft[(hs > 0) & (hs < 3)]:
        part += 1
        for x, y in cells(P[tri]): a[y, x] = min(a[y, x], 77)
    for tri in Ft[hs == 3]:
        full += 1
        for x, y in cells(P[tri]): a[y, x] = 0
    holes = binary_fill_holes(a < 26) & (a >= 26); a[holes] = 0
    if base:   # the outfit's own map (any size), re-sampled so each pixel holds what Unreal read at that UV
        b = np.array(Image.open(base).convert('L')); bh, bw = b.shape
        body = UV[:, 0].min() >= 1.0; px = np.arange(size)
        u = (px - (1 if body else 0) + 0.5) / size + (1.0 if body else 0.0); v = (px + 0.5) / size
        ix = ue_pixels(u, bw); iy = ue_pixels(v, bh)
        a = np.minimum(a, b[np.ix_(iy.clip(0, bh - 1), ix.clip(0, bw - 1))])
    Image.fromarray(a).save(out)
    return full, part, int(holes.sum())


def simulate(Ft, UV, img, cull=0.1):
    """Unreal's removal on these triangles with this map: the triangles kept."""
    a = np.array(Image.open(img).convert('L')).astype(float) / 255.0; res = a.shape[1]
    P = ue_pixels(UV, res); keep = np.ones(len(Ft), bool)
    dark = a[P[:, 1].clip(0, res - 1), P[:, 0].clip(0, res - 1)] <= cull
    for n in np.nonzero(dark[Ft].any(1))[0]:
        keep[n] = not all(a[y, x] <= cull for x, y in cells(P[Ft[n]]))
    return keep


if sys.argv[2] == '--keep-removed':
    # --keep-removed <full_probe.json> <body.png>: this probe's person was CUT by the outfit's own body map (triangles
    # missing). Our map replaces that map, so every full-topology triangle (from an uncut person's probe) whose UV centroid
    # no triangle of this person covers is painted black in the body map, in place. 12-03 lesson: the Business Casual and
    # security maps drawn from cut probes would have brought back ~2/3 of the body under the clothes.
    cut = d['body']; full = json.load(open(sys.argv[3]))['body']; img = sys.argv[4]; RR = 8192
    cov = Image.new('L', (RR, RR), 0); dr = ImageDraw.Draw(cov)
    cuv = np.array(cut['uv'], float); cuv[:, 0] -= np.floor(cuv[:, 0].min())
    for t in cut['t']: dr.polygon([(cuv[i, 0] * RR, cuv[i, 1] * RR) for i in t], fill=255, outline=255)
    cov = np.array(cov); fuv = np.array(full['uv'], float); ft = np.array(full['t'], int)
    cen = (fuv[ft].mean(1) - [np.floor(fuv[:, 0].min()), 0]) * RR
    gone = cov[cen[:, 1].astype(int).clip(0, RR - 1), cen[:, 0].astype(int).clip(0, RR - 1)] == 0
    a = np.array(Image.open(img).convert('L')); P = ue_pixels(fuv, a.shape[1])
    for tri in ft[gone]:
        for x, y in cells(P[tri]): a[y, x] = 0
    Image.fromarray(a).save(img)
    print('%s: %d of %d full-body triangles already removed by the outfit own map -> kept removed' % (img, gone.sum(), len(ft)))
    sys.exit(0)

if sys.argv[2] == '--fit':
    # --fit <head.png> <body.png> [more probes...]: Unreal's removal replayed, every kept triangle still through the cloth
    # darkened (its touched pixels, plus 1 px around each corner: 12-03 the shoe-sole points of the Business Casual stayed
    # with the touched pixels alone), repeated up to 4 times per probe; the maps are edited in place
    head_img, body_img = sys.argv[3], sys.argv[4]
    for probe in [sys.argv[1]] + sys.argv[5:]:
        d = json.load(open(probe)); C, Ct = np.array(d['cloth']['v'], float), np.array(d['cloth']['t'], int)
        A, B, Cc = C[Ct[:, 0]], C[Ct[:, 1]], C[Ct[:, 2]]; cent = (A + B + Cc) / 3
        R = max(np.linalg.norm(X - cent, axis=1).max() for X in (A, B, Cc)); ctree, vtree = cKDTree(cent), cKDTree(C)
        for part, img in (('face', head_img), ('body', body_img)):
            Ft0, UV0 = np.array(d[part]['t'], int), np.array(d[part]['uv'], float)
            for it in range(4):
                d[part]['t'] = Ft0[simulate(Ft0, UV0, img)].tolist()
                F, Ft, UV, used, under, through = skin(part, 4.0, 6.0)
                if not through.sum(): break
                a = np.array(Image.open(img).convert('L')); P = ue_pixels(UV, a.shape[1])
                for tri in Ft[through[Ft].any(1)]:
                    for x, y in cells(P[tri]): a[y, x] = 0
                    for x, y in P[tri]: a[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2] = 0
                Image.fromarray(a).save(img); print('%s %s: %d through, darkened' % (probe[-24:], part, through.sum()))
            d[part]['t'] = Ft0.tolist()
    sys.exit(0)
if sys.argv[2] == '--patch':
    # --patch <part> <mask.png>: a built (cut) person still shows a few skin points through the cloth (12-03: one or two
    # at the wrist cuff of heavier bodies): the triangles around each such point are darkened in the outfit's map in
    # place - black where all three corners are under the cloth, grey (pulled in) where one is not
    part, img = sys.argv[3], sys.argv[4]
    F, Ft, UV, used, under, through = skin(part, 4.0, 6.0)
    a = np.array(Image.open(img).convert('L')); size = a.shape[1]; P = ue_pixels(UV, size); n = 0
    for tri in Ft[through[Ft].any(1)]:
        val = 0 if under[tri].all() else 77; n += 1
        for x, y in cells(P[tri]): a[y, x] = min(a[y, x], val)
    Image.fromarray(a).save(img)
    print('%s: %d points through the cloth, %d triangles darkened in %s' % (part, through.sum(), n, img))
    sys.exit(0)
if sys.argv[2] in ('--check', '--sim'):
    # --sim <head.png> <body.png>: first Unreal's removal is replayed on the probe's meshes, then the check runs on what is left
    bad = 0
    for part, img in (('face', sys.argv[3] if sys.argv[2] == '--sim' else None), ('body', sys.argv[4] if sys.argv[2] == '--sim' else None)):
        if img:
            Ft0 = np.array(d[part]['t'], int); keep = simulate(Ft0, np.array(d[part]['uv'], float), img)
            print('%s: map removes %d of %d triangles' % (part, (~keep).sum(), len(Ft0))); d[part]['t'] = Ft0[keep].tolist()
        F, Ft, UV, used, under, through = skin(part, 4.0, 6.0)
        print('%s: %d skin points in use, %d OUTSIDE the cloth (through it), %d under it (within 6 cm)' % (part, len(used), through.sum(), under.sum()))
        if through.sum():
            p = F[through]; print('   outside at z %.0f-%.0f cm, x %.0f..%.0f, y %.0f..%.0f' % (p[:, 2].min(), p[:, 2].max(), p[:, 0].min(), p[:, 0].max(), p[:, 1].min(), p[:, 1].max()))
        bad += int(through.sum())
    print('RESULT: %d skin points outside the cloth' % bad)
    sys.exit(0)
for part, out, near, front, base in (('face', sys.argv[2], 4.0, 6.0, None), ('body', sys.argv[3], 6.0, 8.0, sys.argv[4] if len(sys.argv) > 4 else None)):
    F, Ft, UV, used, under, through = skin(part, near, front)
    # a triangle with a corner through the cloth and the rest of it under the cloth goes whole (the grey band's pull-in
    # alone left ~14 neck points out): its corners are all marked hidden
    hid = under.copy(); poke = (through[Ft].any(1)) & (under[Ft].sum(1) >= 2); hid[Ft[poke].ravel()] = True
    full, band, filled = draw(Ft, UV, hid, out, base)
    print('%s: %d skin points hidden (%d through the cloth); triangles removed %d, edge band %d, enclosed pixels filled %d -> %s'
          % (part, under.sum(), through.sum(), full, band, filled, out))
