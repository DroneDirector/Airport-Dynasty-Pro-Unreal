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
#   python Tools/outfit_skin_mask.py <probe.json> --pilot-fix <head.png> <body.png> [tip_cm] [ear_z]   (pilots only: V-tip skin kept in place, no pull-in at the ears)
#   python Tools/outfit_skin_mask.py <probe.json> --vcut <head.png>   (women pilots: face skin through the shirt below the collar V removed)
#   python Tools/outfit_skin_mask.py <probe.json> --sim <head.png> <body.png>   (Unreal's removal replayed, then the check)
# 12-02 lesson: Unreal removes a triangle only if EVERY pixel it touches (corner pixels included) is <= 0.1, and reads the
# body's u 1-2 one pixel to the right; plain polygon fills at 2048 px removed nothing. The outfit's own body map is the
# base (Epic's default-garment map does not line up with the techwear body). Draw from an UNCUT person (full meshes).
import json, os, sys
import numpy as np
from scipy.spatial import cKDTree
from scipy.ndimage import binary_fill_holes, maximum_filter
from PIL import Image, ImageDraw

SIZE = 2048
# 12-03 (owner: the cabin crew's neck stopped too high - through the open collar you looked INTO the clothes): a removed
# skin triangle a viewer can SEE through an opening is a hole. seen() casts its rays: from each removed triangle out over
# the half-sphere a viewer sees it from (cameras at standing eye height up to 60 degrees above, all around: elevations
# ELEV x AZ azimuths, orthographic), blocked by the cloth and the skin still there; any ray out = the triangle is KEPT.
# Built persons' bodies are already cut (their removed triangles are missing from the probe): the full body is put back
# from an uncut probe of the same topology (REFS, matched by UV) with the missing skin moved along with what is there
# (harmonic fill of the offsets), so the removed skin can be tested where it would be.
# 12-04: the earlier refs were cut themselves (MH_060's body 55,914 of 60,816 triangles; heads not put back at all), so
# the counts were off. MH_046 built with white maps is the exact full reference (head 34,514, body 60,816; cabin, pilot,
# fire share that topology); ground/security/police/cleaner have their own body topology, MH_077 (48,096) the fullest
# known. Checked: MH_046 exact (uncut, maps replayed) 37 head + 1,297 body holes vs 20 + 1,706 put back - same places.
ELEV, AZ, EYE, VIEW = (-5, 0, 10, 20, 30, 45, 60), 24, 165.0, 400.0
FAR = {}
# 12-04: F:/ADP-Work/skin3/MH_046_uncut.json = MH_046 built with WHITE maps (nothing cut): the exact full head + body
# topology (the older refs were partly cut); the fullest ref wins (most triangles), so a part is put back in full.
REFS = ['F:/ADP-Work/skin3/MH_046_uncut.json', 'F:/ADP-Work/skin2/night/MH_060_pilot.json', 'F:/ADP-Work/skin2/night/MH_077_ground.json', 'F:/ADP-Work/skin2/night/MH_109_fire.json']
_refs = {}


def full_body(b, face=None, part='body'):
    """A cut probe body (or head: part='face') -> (v, t, uv, present, ref) in the full topology of the best-matching uncut probe, or None."""
    from scipy.sparse import coo_matrix, diags, identity
    from scipy.sparse.linalg import spsolve
    V, T, UV = np.array(b['v'], float), np.array(b['t'], int), np.array(b['uv'], float); best = None
    for rp in REFS:
        if rp not in _refs:
            try: r = json.load(open(rp))
            except OSError: continue
            _refs[rp] = {q: (np.array(r[q]['v'], float), np.array(r[q]['t'], int), np.array(r[q]['uv'], float),
                         np.array(r['face']['v'], float), np.array(r['face']['uv'], float)) for q in ('face', 'body')}
        rV, rT, rUV = _refs[rp][part][:3]
        if len(rT) <= len(T): continue
        dist, idx = cKDTree(rUV).query(UV); frac = (dist < 1e-3).mean()
        if frac > 0.97 and (best is None or (round(frac, 3), len(rT)) > best[0]): best = ((round(frac, 3), len(rT)), rp, dist, idx)
    if best is None: return None
    _, rp, dist, idx = best; rV, rT, rUV, rF, rFuv = _refs[rp][part]; ok = dist < 1e-3
    m = np.full(len(rV), -1); m[idx[ok]] = np.nonzero(ok)[0]; a = m >= 0
    key = np.unique(np.round(rV, 3), axis=0, return_inverse=True)[1].ravel(); nW = key.max() + 1
    off = np.zeros((nW, 3)); cnt = np.zeros(nW)
    np.add.at(off, key[a], V[m[a]] - rV[a]); np.add.at(cnt, key[a], 1); known = cnt > 0; off[known] /= cnt[known, None]
    if face is not None and part == 'body':   # the body's top (neck ring, under the head mesh) moves with the head's lowest ring
        pF = np.array(face['v'], float); pF = pF[np.unique(np.array(face['t'], int))]
        pl = pF[pF[:, 2] < pF[:, 2].min() + 4]; rl = rF[rF[:, 2] < rF[:, 2].min() + 4]   # (face topologies differ: by position)
        if len(pl) and len(rl):
            sh = pl.mean(0) - rl.mean(0); fo = pl[cKDTree(pl).query(rl + sh)[1]] - rl
            dn, ni = cKDTree(rl).query(rV, k=8); top = (dn[:, 0] < 10) & ~a; ring = fo[ni[top]].mean(1)
            off[key[top]] = ring; cnt[key[top]] = 1; known = cnt > 0
    E = key[np.concatenate([rT[:, [0, 1]], rT[:, [1, 2]], rT[:, [2, 0]]])]; E = np.unique(np.sort(E[E[:, 0] != E[:, 1]], 1), axis=0)
    Adj = coo_matrix((np.ones(2 * len(E)), (np.r_[E[:, 0], E[:, 1]], np.r_[E[:, 1], E[:, 0]])), shape=(nW, nW)).tocsr()
    unk, kn = np.nonzero(~known)[0], np.nonzero(known)[0]
    if len(unk):
        deg = np.asarray(Adj.sum(1)).ravel()
        Luu = (diags(deg[unk]) - Adj[unk][:, unk] + 1e-6 * identity(len(unk))).tocsc(); rhs = Adj[unk][:, kn] @ off[kn]
        off[unk] = np.column_stack([spsolve(Luu, rhs[:, k]) for k in range(3)])
    nV = rV + off[key]; nV[a] = V[m[a]]
    pt = T[ok[T].all(1)]; have = set(map(tuple, np.sort(idx[pt], 1)))
    present = np.array([tuple(t) in have for t in np.sort(rT, 1)])
    return nV, rT, rUV, present, rp


def load(probe, full=True):
    """The probe as globals (cloth ray tree; the body put back to its full topology when it was cut)."""
    global d, C, Ct, A, B, Cc, cent, R, ctree, vtree, CUT
    d = json.load(open(probe)); CUT = {}; face0 = d['face']
    for part in ('body', 'face'):   # (12-04: the head too - the cabin's neck ring was cut from the HEAD mesh)
        fb = full_body(d[part], face0, part) if full else None
        if fb:
            d[part] = {'v': fb[0], 't': fb[1], 'uv': fb[2]}; CUT[part] = fb[3]
            if (~fb[3]).any(): print('%s: %d triangles missing from the probe, put back from %s' % (part, (~fb[3]).sum(), fb[4][-21:]))
        else: CUT[part] = np.ones(len(d[part]['t']), bool)
    C, Ct = np.array(d['cloth']['v'], float), np.array(d['cloth']['t'], int)
    A, B, Cc = C[Ct[:, 0]], C[Ct[:, 1]], C[Ct[:, 2]]
    cent = (A + B + Cc) / 3
    R = max(np.linalg.norm(X - cent, axis=1).max() for X in (A, B, Cc))
    ctree, vtree = cKDTree(cent), cKDTree(C)


def samples(V, T, step=0.35):
    """Points over the triangles no further apart than step cm (the occluders' z-buffer is splatted from them)."""
    if not len(T): return np.zeros((0, 3))
    a, b, c = V[T[:, 0]], V[T[:, 1]], V[T[:, 2]]
    L = np.maximum.reduce([np.linalg.norm(b - a, axis=1), np.linalg.norm(c - b, axis=1), np.linalg.norm(a - c, axis=1)])
    n = np.clip(np.ceil(L / step).astype(int), 1, 16); out = []
    for k in np.unique(n):
        s = n == k; i, j = np.meshgrid(np.arange(k + 1), np.arange(k + 1)); mm = (i + j) <= k
        w1, w2 = i[mm] / k, j[mm] / k; w0 = 1 - w1 - w2
        out.append((a[s, None] * w0[None, :, None] + b[s, None] * w1[None, :, None] + c[s, None] * w2[None, :, None]).reshape(-1, 3))
    return np.concatenate(out)


def seen(keep):
    """keep: part -> kept-triangle mask (full topology). Returns part -> mask of REMOVED triangles a viewer can see
    through an opening (some ray from them gets out without hitting cloth or kept skin)."""
    mesh = {p: (np.array(d[p]['v'], float), np.array(d[p]['t'], int)) for p in ('face', 'body')}
    res = {p: np.zeros(len(keep[p]), bool) for p in keep}; FAR.clear()
    cands = []
    for p in keep:
        V, T = mesh[p]; ids = np.nonzero(~keep[p])[0]
        # only skin within 8 cm of the cloth can be seen through it (12-03: MH_040's head map also removes 108 triangles
        # at eye height that share the neck's UV pixels - away from any cloth, counted apart in FAR, never opened here)
        far = vtree.query(V[T[ids]].mean(1))[0] > 8; FAR[p] = int(far.sum()); ids = ids[~far]; t = T[ids]
        if not len(t): continue
        fn = np.cross(V[t[:, 1]] - V[t[:, 0]], V[t[:, 2]] - V[t[:, 0]]); fn /= np.linalg.norm(fn, axis=1, keepdims=True) + 1e-12
        cands.append((p, ids, V[t].mean(1), fn))
    if not cands: return res
    # outward normals: the part's vertex normals were flipped by skin(); here: away from the body's middle line / skull
    occ = np.concatenate([samples(C, Ct)] + [samples(mesh[p][0], mesh[p][1][keep[p]]) for p in keep])
    zmin = min(c[2][:, 2].min() for c in cands); occ = occ[occ[:, 2] > zmin - 12]
    axis = np.array(d['body']['v'], float); mid = axis[:, :2].mean(0)
    px, eps = 0.4, 0.25
    for p, ids, cc, fn in cands:
        if p == 'face':
            V = mesh['face'][0]; cap = V[V[:, 2] > V[:, 2].max() - 12].mean(0); ref = cc - cap
        else: ref = cc.copy(); ref[:, :2] -= mid; ref[:, 2] = 0
        fn = np.where(((fn * ref).sum(1) < 0)[:, None], -fn, fn)   # (MetaHuman winding varies: point each normal outward)
        c = cc + 0.15 * fn; vis = np.zeros(len(ids), bool)
        # (a camera at standing eye height EYE cm, VIEW cm away or nearer, looks down on skin below it: no looking up a
        #  trouser leg or sleeve from below)
        lowest = np.degrees(np.arctan2(EYE - cc[:, 2], VIEW)) - 3
        for el in ELEV:
            for az in range(AZ):
                e, z = np.radians(el), 2 * np.pi * az / AZ
                w = np.array([np.cos(e) * np.cos(z), np.cos(e) * np.sin(z), np.sin(e)])
                f = (~vis) & ((fn @ w) > 0.17) & (el >= lowest)
                if not f.any(): continue
                e1 = np.cross(w, [0, 0, 1.0]); e1 /= np.linalg.norm(e1); e2 = np.cross(w, e1); Mx = np.stack([e1, e2, w], 1)
                q = c[f] @ Mx; o = occ @ Mx
                x0, y0 = np.floor(q[:, :2].min(0) / px) - 1; x1, y1 = np.floor(q[:, :2].max(0) / px) + 2
                ox, oy = np.floor(o[:, 0] / px), np.floor(o[:, 1] / px)
                s = (ox >= x0) & (ox < x1) & (oy >= y0) & (oy < y1)
                W = int(x1 - x0); zb = np.full(int((y1 - y0) * W), -np.inf)
                fl = ((oy[s] - y0) * W + ox[s] - x0).astype(int); od = o[s, 2]; srt = np.argsort(od)
                zb[fl[srt]] = od[srt]   # (sorted ascending: the nearest occluder is written last)
                # 12-04: each occluder sample covers its 3x3 cells - single-cell splats left pin-holes between the samples
                # of oblique cloth and rays leaked through solid cloth (cabin 51,626 'holes')
                zb = maximum_filter(zb.reshape(-1, W), size=3, mode='constant', cval=-np.inf).ravel()
                cf = ((np.floor(q[:, 1] / px) - y0) * W + np.floor(q[:, 0] / px) - x0).astype(int)
                vis[np.nonzero(f)[0][q[:, 2] >= zb[cf] - eps]] = True
        # put-back skin (not in the probe) lies within a few cm of where it was: put back OUTSIDE the cloth (cloth behind
        # it) it was really under it - not a hole (validated 12-03: put-back error 2 cm median, 4 cm at the 90th percentile)
        for k in np.nonzero(vis & ~CUT[p][ids])[0]:
            if hit(c[k], -fn[k], 5.0): vis[k] = False
        res[p][ids[vis]] = True
    return res


load(sys.argv[1], sys.argv[2] not in ('--keep-removed', '--patch'))


def hit(o, dvec, maxd):
    cand = ctree.query_ball_point(o, maxd + R)
    if not cand: return False
    cand = np.array(cand); a, b, c = A[cand], B[cand], Cc[cand]
    e1, e2 = b - a, c - a; pv = np.cross(dvec, e2); det = (e1 * pv).sum(1)
    ok = np.abs(det) > 1e-9; inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
    tv = o - a; u = (tv * pv).sum(1) * inv; qv = np.cross(tv, e1); v = (dvec * qv).sum(1) * inv; t = (e2 * qv).sum(1) * inv
    return bool(np.any(ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0.01) & (t < maxd)))


MAXS, GREY = {'face': 2.0, 'body': 0.0}, 26   # MaxShrinkDistance per map (make_metahumans OUTFIT_MASKS); GREY = kept, pulled in ~2 cm


def shrink_of(part, UV, img):
    """Per vertex, how far Unreal pulls it in (MetaHumanGeometryRemoval.cpp: along -normal, MaxShrinkDistance x
    (1 - (value - 0.1) / 0.8) read at the vertex's own pixel). 12-04: the head's grey band was not replayed before."""
    if not MAXS[part]: return None
    a = np.array(Image.open(img).convert('L')).astype(float) / 255.0; P = ue_pixels(UV, a.shape[1])
    v = a[P[:, 1].clip(0, a.shape[0] - 1), P[:, 0].clip(0, a.shape[1] - 1)]
    return MAXS[part] * (1 - np.clip((v - 0.1) / 0.8, 0, 1))


def skin(part, near, front, shrink=None):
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
    if shrink is not None: F = F - n * shrink[:, None]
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
    # with the touched pixels alone); when nothing pokes through any more, every removed triangle seen through an opening
    # (seen()) is opened again (its pixels white, except pixels darkened for skin through the cloth: those stay black, the
    # cloth wins). Repeated up to 8 times per probe; the maps are edited in place
    IMG = {'face': sys.argv[3], 'body': sys.argv[4]}; LOCK = {}; HARD = {}
    for probe in [sys.argv[1]] + sys.argv[5:]:
        if probe != sys.argv[1]: load(probe)
        T0 = {p: np.array(d[p]['t'], int) for p in IMG}; UV0 = {p: np.array(d[p]['uv'], float) for p in IMG}
        for it in range(8):
            keep = {p: simulate(T0[p], UV0[p], IMG[p]) for p in IMG}; act = ''
            for p in IMG:
                d[p]['t'] = T0[p][keep[p] & CUT[p]].tolist(); F, Ft, UV, used, under, through = skin(p, 4.0, 6.0, shrink_of(p, UV0[p], IMG[p])); d[p]['t'] = T0[p].tolist()
                if not through.sum(): continue
                a = np.array(Image.open(IMG[p]).convert('L')); P = ue_pixels(UV, a.shape[1])
                lk = LOCK.setdefault(p, np.zeros(a.shape, bool))
                hd = HARD.setdefault(p, np.zeros(a.shape, bool))
                for tri in Ft[through[Ft].any(1)]:
                    for x, y in P[tri]: hd[y, x] |= a[y, x] == GREY   # (pulled in and still through: black for good)
                    for x, y in cells(P[tri]): a[y, x] = 0; lk[y, x] = True
                    for x, y in P[tri]: a[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2] = 0; lk[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2] = True
                Image.fromarray(a).save(IMG[p]); act += ' %s %d through, darkened;' % (p, through.sum())
            # (ADP_FIT_DARKEN_ONLY=1: a closing round after the full fit - one probe's opening can bring back a triangle that
            #  pokes through on another person; skin through the cloth wins, so the last round only darkens. 12-04)
            if not act and os.environ.get('ADP_FIT_DARKEN_ONLY'): break
            if not act:
                s = seen(keep); opened = False
                for p in IMG:
                    if not s[p].any(): continue
                    a = np.array(Image.open(IMG[p]).convert('L')); P = ue_pixels(UV0[p], a.shape[1])
                    lk = LOCK.setdefault(p, np.zeros(a.shape, bool)); stuck = grey = 0
                    for tri in T0[p][s[p]]:
                        free = [(x, y) for x, y in cells(P[tri]) if not lk[y, x]]
                        if not free and MAXS[p] and not any(HARD.get(p, lk)[y, x] for x, y in P[tri]):
                            # 12-04 (the cabin's neck ring): cloth-held AND seen = kept but pulled in under the collar
                            for x, y in P[tri]: a[y, x] = GREY; lk[y, x] = False
                            grey += 1; continue
                        if not free: stuck += 1
                        for x, y in free: a[y, x] = 255
                    Image.fromarray(a).save(IMG[p]); act += ' %s %d seen through an opening, opened (%d pulled in, %d held by cloth);' % (p, s[p].sum(), grey, stuck)
                    opened |= stuck < s[p].sum()
            if not act or ('darkened' not in act and not opened): break
            print('%s pass %d:%s' % (probe[-24:], it + 1, act))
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
if sys.argv[2] == '--open-edge':
    # --open-edge <head.png> <body.png> [margin_cm=3] [band=128] (12-04, PILOTS ONLY: maps read linear, body shrink > 0 in
    # make_metahumans OUTFIT_MASKS). The pilot's open V and rolled sleeves showed a stepped cut and a gap at the cuffs:
    # skin the cloth does NOT cover was cut. On the probe (a real refit, missing skin put back) every skin vertex with no
    # cloth in front (within 6 cm along its normal) is OPEN; every vertex within margin cm of an open one is the BAND
    # (the skin running on under the cloth edge). Triangles touching an open or band vertex are kept: their cells raised
    # to >= 40; then each such vertex's own pixel decides its pull-in (Unreal's shrink reads the vertex's pixel):
    # open 255 (stays), band <band> (pulled in a little under the cloth), through the cloth 0 (pulled in fully).
    IMG = {'face': sys.argv[3], 'body': sys.argv[4]}
    MARGIN = float(sys.argv[5]) if len(sys.argv) > 5 else 3.0; BAND = int(sys.argv[6]) if len(sys.argv) > 6 else 128
    for p in IMG:
        a = np.array(Image.open(IMG[p]).convert('L')); a0 = a.copy()
        F, Ft, UV, used, under, through = skin(p, 4.0, 6.0)
        # open = nothing of the cloth in front within 30 cm along the vertex normal (skin far under loose cloth is not
        # open just because no cloth vertex is near it); the normals as skin() orients them
        G, = (np.array(d[p]['v'], float),); fn = np.cross(G[Ft[:, 1]] - G[Ft[:, 0]], G[Ft[:, 2]] - G[Ft[:, 0]]); nn = np.zeros_like(G)
        for k in range(3): np.add.at(nn, Ft[:, k], fn)
        nn /= np.linalg.norm(nn, axis=1, keepdims=True) + 1e-12
        if p == 'face': ref = used[G[used, 2] > G[used, 2].max() - 12]
        else: z = G[used, 2]; ref = used[(z > np.percentile(z, 55)) & (z < np.percentile(z, 75))]
        rr = G[ref] - G[ref].mean(0)
        if p != 'face': rr[:, 2] = 0
        if np.mean((rr * nn[ref]).sum(1)) < 0: nn = -nn
        openv = np.zeros(len(F), bool)
        for i in used:
            openv[i] = not through[i] and not under[i] and not hit(G[i], nn[i], 30.0)
        if p == 'body': openv &= G[:, 2] > 15.0   # (the feet are in the shoes: a sole's downward ray misses the shoe, never open)
        dist, _ = cKDTree(F[openv]).query(F) if openv.any() else (np.full(len(F), 1e9), None)
        band = np.zeros(len(F), bool); band[used] = (dist[used] <= MARGIN) & ~openv[used]
        if p == 'body': band &= G[:, 2] > 15.0
        P = ue_pixels(UV, a.shape[1]); keep = (openv | band)[Ft].any(1)
        was = simulate(Ft, UV, IMG[p]); new = keep & ~was
        for tri in Ft[new]:
            for x, y in cells(P[tri]): a[y, x] = max(a[y, x], 40)
        vt = np.unique(Ft[keep].ravel()); val = {}
        for i in vt:
            v = 0 if through[i] else (255 if openv[i] else (BAND if band[i] else 40))   # (through: full pull-in)
            k = (P[i, 1], P[i, 0]); val[k] = min(val.get(k, 255), v)
        for (y, x), v in val.items(): a[y, x] = v
        Image.fromarray(a).save(IMG[p])
        print('%s: %d open, %d band (<= %.1f cm under the cloth edge), %d through; %d triangles newly kept, %d pixels changed' % (
            p, openv.sum(), band.sum(), MARGIN, through.sum(), new.sum(), (a != a0).sum()))
    sys.exit(0)
if sys.argv[2] == '--smooth-open':
    # --smooth-open <head.png> <body.png> [zlo=115] [zhi=150] [xmax=14] (12-04, PILOTS ONLY, after --open-edge): the open
    # V showed dark notches - its skin vertices' pixels were a salt-and-pepper mix of 0/40/128/255 (2 / 1.9 / 1 / 0 cm
    # pulled in side by side). The pull-in becomes ONE smooth field over head + body (welded at the neck seam): skin seen
    # from the front (no cloth in front along +y, the way the person faces) stays exactly where it is (0 cm: the body's own shape - collarbones,
    # throat, chest), skin through the cloth is pulled in fully, everything between is the harmonic blend of its
    # neighbours. Triangles touching seen skin are kept; corners of removed triangles away from it keep their pixel.
    from scipy.sparse import coo_matrix
    IMG = {'face': sys.argv[3], 'body': sys.argv[4]}
    ZLO, ZHI, XM = [float(sys.argv[k]) if len(sys.argv) > k else dflt for k, dflt in ((5, 115.0), (6, 150.0), (7, 14.0))]
    M = {}; FRONT = np.array([0.0, 1.0, 0.0])   # (the probe faces +y: nose y 15.6, chest y 28)
    for p in IMG:
        a = np.array(Image.open(IMG[p]).convert('L'))
        F, Ft, UV, used, under, through = skin(p, 4.0, 6.0)
        kept = simulate(Ft, UV, IMG[p]); P = ue_pixels(UV, a.shape[1])
        reg = np.zeros(len(F), bool); reg[used] = True
        reg &= (F[:, 2] > ZLO - 4) & (F[:, 2] < ZHI + 4) & (np.abs(F[:, 0]) < XM + 4)
        nn = np.zeros_like(F); fn = np.cross(F[Ft[:, 1]] - F[Ft[:, 0]], F[Ft[:, 2]] - F[Ft[:, 0]])
        for k in range(3): np.add.at(nn, Ft[:, k], fn)
        nn /= np.linalg.norm(nn, axis=1, keepdims=True) + 1e-12
        if p == 'face': ref = used[F[used, 2] > F[used, 2].max() - 12]
        else: z = F[used, 2]; ref = used[(z > np.percentile(z, 55)) & (z < np.percentile(z, 75))]
        rr = F[ref] - F[ref].mean(0)
        if p != 'face': rr[:, 2] = 0
        if np.mean((rr * nn[ref]).sum(1)) < 0: nn = -nn
        # (only skin facing the front: the back of the neck's +y ray runs through the neck itself, no cloth on it)
        box = reg & (F[:, 2] > ZLO) & (F[:, 2] < ZHI) & (np.abs(F[:, 0]) < XM) & ~through & (nn[:, 1] > 0.25)
        # seen from the front: the nearest front-most skin along the ray, no cloth in front
        seenv = np.zeros(len(F), bool)
        for i in np.nonzero(box)[0]: seenv[i] = not hit(F[i], FRONT, 40.0)
        M[p] = dict(a=a, a0=a.copy(), F=F, Ft=Ft, P=P, kept=kept, reg=reg, seen=seenv, through=through & reg)
        print('%s: %d region vertices, %d seen from the front (y %.1f..%.1f), %d through' % (
            p, reg.sum(), seenv.sum(), F[seenv, 1].min() if seenv.any() else 0, F[seenv, 1].max() if seenv.any() else 0, (through & reg).sum()))
    # one graph over both meshes; the neck seam's coincident vertices linked
    off = {'face': 0, 'body': len(M['face']['F'])}; N = off['body'] + len(M['body']['F'])
    rows, cols = [], []
    for p in M:
        Ft = M[p]['Ft'] + off[p]
        for i, j in ((0, 1), (1, 2), (2, 0)): rows += [Ft[:, i], Ft[:, j]]; cols += [Ft[:, j], Ft[:, i]]
    pairs = cKDTree(M['face']['F']).query_ball_tree(cKDTree(M['body']['F']), 0.05)
    sf = np.array([i for i, l in enumerate(pairs) for _ in l], int); sb = np.array([j for l in pairs for j in l], int) + off['body']
    rows += [sf, sb]; cols += [sb, sf]
    r, c = np.concatenate(rows), np.concatenate(cols)
    W = coo_matrix((np.ones(len(r)), (r, c)), shape=(N, N)).tocsr(); W.data[:] = 1.0; deg = np.asarray(W.sum(1)).ravel()
    s = np.zeros(N); fixed = np.zeros(N, bool)
    for p in M:
        m = M[p]; o = off[p]; n = len(m['F']); pv = m['a'][m['P'][:, 1], m['P'][:, 0]] / 255.0
        sv = 2.0 * (1 - np.clip((pv - 0.1) / 0.8, 0, 1))
        Ft = m['Ft']; touch = m['seen'][Ft].any(1); m['touch'] = touch
        cutc = np.zeros(n, bool); cutc[Ft[~m['kept'] & ~touch].ravel()] = True; cutc[Ft[touch].ravel()] = False
        sv[m['seen']] = 0.0; sv[m['through']] = 2.0
        s[o:o + n] = sv; fixed[o:o + n] = ~m['reg'] | m['seen'] | m['through'] | cutc
    fp = fixed[sf] | fixed[sb]; fixed[sf] |= fp; fixed[sb] |= fp
    for _ in range(800):
        s = np.where(fixed, s, (W @ s) / np.maximum(deg, 1))
    for p in M:
        m = M[p]; o = off[p]; n = len(m['F']); a = m['a']; sv = s[o:o + n]
        for tri in m['Ft'][m['touch'] & ~m['kept']]:   # triangles touching seen skin kept
            for x, y in cells(m['P'][tri]): a[y, x] = max(a[y, x], 40)
        ch = (m['reg'] & ~fixed[o:o + n]) | m['seen'] | m['through']; val = {}
        for i in np.nonzero(ch)[0]:
            px = 255 if sv[i] < 0.02 else int(np.clip(np.round((0.1 + 0.8 * (1 - sv[i] / 2.0)) * 255), 26, 255))
            if m['through'][i]: px = 26 if m['touch'][np.nonzero((m['Ft'] == i).any(1))[0]].any() else 0
            k = (m['P'][i, 1], m['P'][i, 0]); val[k] = min(val.get(k, 255), px)
        for (y, x), v in val.items(): a[y, x] = v
        Image.fromarray(a).save(IMG[p])
        q = m['reg'] & ~m['through'] & ~m['seen']
        print('%s: %d vertex pixels set, %d pixels changed; blended pull-in cm p50 %.2f p90 %.2f max %.2f' % (
            p, len(val), (a != m['a0']).sum(), *(np.percentile(sv[q], [50, 90, 100]) if q.any() else (0, 0, 0))))
    sys.exit(0)
if sys.argv[2] == '--pilot-fix':
    # --pilot-fix <head.png> <body.png> [tip_cm=4] [ear_z=154] (12-04, PILOTS ONLY, after --smooth-open; probe = a refit
    # cut by these maps). Two flaws of the owner's MH_060 pictures:
    # 1. the bottom of the open V showed a dark gap where the shirt edges meet: the harmonic field pulled the skin in
    #    there (seen skin only one vertex wide, through-the-cloth skin 1-2 cm away). Every skin vertex not through the
    #    cloth in the last tip_cm above the V's lowest seen point, out to 0.5 cm beside the seen skin, stays exactly in
    #    place (0 cm) (2.5 cm out made skin flaps poke sideways through the shirt at the tip, so 0.5 cm); a 3 cm ring round it is blended again between that and the field as it was (the rest untouched).
    # 2. shards on the ears: --open-edge's band put 128 (1 cm pull-in) on ear vertices (their normal ray hits the
    #    shoulder cloth, so not 'open', yet within 3 cm of open skin); refits moved them exactly 1.0 cm. Every head vertex
    #    above ear_z cm and more than 4 cm from any cloth vertex gets no pull-in (255) unless its pixel is shared with
    #    a vertex nearer the cloth.
    from scipy.sparse import coo_matrix
    IMG = {'face': sys.argv[3], 'body': sys.argv[4]}
    TIP = float(sys.argv[5]) if len(sys.argv) > 5 else 4.0; EARZ = float(sys.argv[6]) if len(sys.argv) > 6 else 154.0
    FRONT = np.array([0.0, 1.0, 0.0]); M = {}
    for p in IMG:
        a = np.array(Image.open(IMG[p]).convert('L'))
        F, Ft, UV, used, under, through = skin(p, 4.0, 6.0); P = ue_pixels(UV, a.shape[1])
        nn = np.zeros_like(F); fn = np.cross(F[Ft[:, 1]] - F[Ft[:, 0]], F[Ft[:, 2]] - F[Ft[:, 0]])
        for k in range(3): np.add.at(nn, Ft[:, k], fn)
        nn /= np.linalg.norm(nn, axis=1, keepdims=True) + 1e-12
        u = np.zeros(len(F), bool); u[used] = True
        box = u & (F[:, 2] > 110) & (F[:, 2] < 155) & (np.abs(F[:, 0]) < 14) & (F[:, 1] > 0) & ~through & (np.abs(nn[:, 1]) > 0.25)
        seenv = np.zeros(len(F), bool)
        for i in np.nonzero(box)[0]: seenv[i] = not hit(F[i], FRONT, 40.0)
        M[p] = dict(a=a, a0=a.copy(), F=F, Ft=Ft, P=P, u=u, through=through, seen=seenv)
    # the V's tip: the lowest seen skin near the middle line (a lone seen vertex far out at the side is not the V)
    S_ = np.concatenate([M[p]['F'][M[p]['seen'] & (np.abs(M[p]['F'][:, 0]) < 4)] for p in M])
    zb = S_[:, 2].min(); xb = S_[S_[:, 2] < zb + 0.5, 0].mean(); print('V tip at z %.1f x %.1f' % (zb, xb))
    off = {'face': 0, 'body': len(M['face']['F'])}; N = off['body'] + len(M['body']['F'])
    rows, cols = [], []
    for p in M:
        Ft = M[p]['Ft'] + off[p]
        for i, j in ((0, 1), (1, 2), (2, 0)): rows += [Ft[:, i], Ft[:, j]]; cols += [Ft[:, j], Ft[:, i]]
    pairs = cKDTree(M['face']['F']).query_ball_tree(cKDTree(M['body']['F']), 0.05)
    sf = np.array([i for i, l in enumerate(pairs) for _ in l], int); sb = np.array([j for l in pairs for j in l], int) + off['body']
    rows += [sf, sb]; cols += [sb, sf]; r, c = np.concatenate(rows), np.concatenate(cols)
    W = coo_matrix((np.ones(len(r)), (r, c)), shape=(N, N)).tocsr(); W.data[:] = 1.0; deg = np.asarray(W.sum(1)).ravel()
    s = np.zeros(N); core = np.zeros(N, bool); ring = np.zeros(N, bool); X = np.zeros((N, 3))
    for p in M:
        m = M[p]; o = off[p]; n = len(m['F']); F = m['F']; X[o:o + n] = F
        pv = m['a'][m['P'][:, 1], m['P'][:, 0]] / 255.0; s[o:o + n] = 2.0 * (1 - np.clip((pv - 0.1) / 0.8, 0, 1))
        zs = m['seen'] & (np.abs(F[:, 0] - xb) < 4)
        hw = np.array([np.abs(F[zs & (np.abs(F[:, 2] - z) < 0.75), 0] - xb).max(initial=0.0) for z in F[:, 2]])
        cz = m['u'] & ~m['through'] & (F[:, 2] > zb - 1.5) & (F[:, 2] < zb + TIP) & (F[:, 1] > 0) & (np.abs(F[:, 0] - xb) < hw + 0.5)
        core[o:o + n] = cz
    tree = cKDTree(X[core]); dc, _ = tree.query(X)
    for p in M:
        m = M[p]; o = off[p]; n = len(m['F'])
        ring[o:o + n] = m['u'] & ~m['through'] & ~core[o:o + n] & (dc[o:o + n] < 3.0) & (m['F'][:, 1] > 0)
    s[core] = 0.0; fixed = ~ring
    fp = fixed[sf] | fixed[sb]; fixed[sf] |= fp; fixed[sb] |= fp
    for _ in range(400): s = np.where(fixed, s, (W @ s) / np.maximum(deg, 1))
    for p in M:
        m = M[p]; o = off[p]; n = len(m['F']); a = m['a']; sv = s[o:o + n]; ch = core[o:o + n] | ring[o:o + n]; val = {}
        for i in np.nonzero(ch)[0]:
            px = 255 if sv[i] < 0.02 else int(np.clip(np.round((0.1 + 0.8 * (1 - sv[i] / 2.0)) * 255), 26, 255))
            k = (m['P'][i, 1], m['P'][i, 0]); val[k] = min(val.get(k, 255), px)
        # (a pixel shared with a vertex through the cloth keeps its value)
        lock = {(m['P'][i, 1], m['P'][i, 0]) for i in np.nonzero(m['through'])[0]}
        nset = 0
        for (y, x), v in val.items():
            if (y, x) not in lock: a[y, x] = v; nset += 1
        print('%s: V tip %d vertices kept in place, %d ring vertices blended, %d pixels set' % (p, core[o:o + n].sum(), ring[o:o + n].sum(), nset))
    m = M['face']; F = m['F']; dcl, _ = vtree.query(F); pv = m['a'][m['P'][:, 1], m['P'][:, 0]]
    far = m['u'] & (F[:, 2] > EARZ) & (dcl > 4.0); pull = far & (pv > 26) & (pv < 255)
    near = {(m['P'][i, 1], m['P'][i, 0]) for i in np.nonzero(m['u'] & ~far)[0]}
    ear = {(m['P'][i, 1], m['P'][i, 0]) for i in np.nonzero(pull)[0]} - near
    for y, x in ear: m['a'][y, x] = 255
    print('face: %d vertices above z %.0f far from the cloth were pulled in (ears %d), %d pixels set to 255' % (
        pull.sum(), EARZ, (pull & (np.abs(F[:, 0]) > 6) & (F[:, 2] > 158)).sum(), len(ear)))
    for p in M:
        Image.fromarray(M[p]['a']).save(IMG[p]); print('%s: %d pixels changed in %s' % (p, (M[p]['a'] != M[p]['a0']).sum(), IMG[p]))
    sys.exit(0)
if sys.argv[2] == '--fix-real':
    # --fix-real <head.png> <body.png> [open_value]: the probe is a REAL refit cut by these maps (12-04: the cloth fits up
    # to 6 cm differently once the body is cut, so replays from an uncut person never reached 0/0). What the real build
    # shows is fixed in place: every kept skin point through the cloth darkened (cells + 1 px round its corners, locked);
    # every removed triangle seen through an opening (seen() on the REAL removal) opened, the head's pulled in (grey,
    # open_value, default 40: 26 sat on Unreal's 0.1 cut-off) and the body's white, except locked pixels (the cloth wins).
    IMG = {'face': sys.argv[3], 'body': sys.argv[4]}; OPEN = int(sys.argv[5]) if len(sys.argv) > 5 else 40
    for p in IMG:
        sim = simulate(np.array(d[p]['t'], int), np.array(d[p]['uv'], float), IMG[p])
        print('%s: replay differs from the real build on %d triangles (%d kept by the replay, removed for real)' % (p, (sim != CUT[p]).sum(), (sim & ~CUT[p]).sum()))
    s = seen(dict(CUT))
    for p in IMG:
        T0 = np.array(d[p]['t'], int); a = np.array(Image.open(IMG[p]).convert('L'))
        d[p]['t'] = T0[CUT[p]].tolist(); F, Ft, UV, used, under, through = skin(p, 4.0, 6.0); d[p]['t'] = T0.tolist()
        P = ue_pixels(UV, a.shape[1]); lk = np.zeros(a.shape, bool); dk = op = stuck = 0
        for tri in Ft[through[Ft].any(1)]:
            for x, y in cells(P[tri]): a[y, x] = 0; lk[y, x] = True
            for x, y in P[tri]: a[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2] = 0; lk[max(y - 1, 0):y + 2, max(x - 1, 0):x + 2] = True
            dk += 1
        for tri in T0[s[p]]:
            free = [(x, y) for x, y in cells(P[tri]) if not lk[y, x]]
            if not free: stuck += 1
            for x, y in free: a[y, x] = max(a[y, x], OPEN if MAXS[p] else 255)
            if MAXS[p]:   # (12-04: head triangles with a black corner came out missing even with grey cells - the whole
                # triangle pulled in evenly: its corner pixels and their 3x3 grey too, unless the cloth holds them)
                for x, y in P[tri]:
                    w = (slice(max(y - 1, 0), y + 2), slice(max(x - 1, 0), x + 2)); a[w] = np.where(lk[w], a[w], np.maximum(a[w], OPEN))
            op += 1
        Image.fromarray(a).save(IMG[p])
        print('%s: %d points through -> %d triangles darkened; %d seen holes opened (%d held by the cloth)' % (p, through.sum(), dk, op, stuck))
    sys.exit(0)
if sys.argv[2] == '--vcut':
    # --vcut <head.png> (12-04, women pilots' head map T_ADP_PilotHeadMaskF): face skin still through the closed shirt
    # just below the collar V (|x| < 4, z 118-134 cm, front; MH_069: 4 points at z 126-127) - every pixel its triangles
    # touch black (removed). Checked on MH_069 with --sim: 17 more triangles removed, all at that spot, no new holes.
    p = 'face'; a = np.array(Image.open(sys.argv[3]).convert('L'))
    F, Ft, UV, used, under, through = skin(p, 4.0, 6.0); P = ue_pixels(UV, a.shape[1])
    box = (np.abs(F[:, 0]) < 4) & (F[:, 2] > 118) & (F[:, 2] < 134) & (F[:, 1] > 0); vm = through & box
    # (a pixel also touched by a triangle reaching z 136 or higher is left alone: MH_069's second pass removed a
    #  front-neck triangle at z 148 that shares pixels with the V's)
    keep_px = {c for tri in Ft[(F[Ft][:, :, 2] >= 136).any(1)] for c in cells(P[tri])}   # (the neck above the V stays)
    for tri in Ft[vm[Ft].any(1)]:
        for x, y in cells(P[tri]):
            if (x, y) not in keep_px: a[y, x] = 0
    Image.fromarray(a).save(sys.argv[3]); print('%d skin points through at the V, their triangles removed' % vm.sum())
    sys.exit(0)
if sys.argv[2] in ('--check', '--sim'):
    # --sim <head.png> <body.png>: first Unreal's removal is replayed on the probe's meshes, then the check runs on what is left.
    # Two numbers: skin points OUTSIDE the cloth, and see-through holes (removed skin triangles a viewer sees through an
    # opening, seen()). --check (no maps) can only count holes for what is missing from the probe (the body, put back)
    bad = 0; keep = {}
    for part, img in (('face', sys.argv[3] if sys.argv[2] == '--sim' else None), ('body', sys.argv[4] if sys.argv[2] == '--sim' else None)):
        Ft0 = np.array(d[part]['t'], int)
        keep[part] = simulate(Ft0, np.array(d[part]['uv'], float), img) if img else CUT[part]
        print('%s: %s removes %d of %d triangles' % (part, 'map' if img else 'probe', (~keep[part]).sum(), len(Ft0)))
        d[part]['t'] = Ft0[keep[part] & CUT[part]].tolist()   # (outside: only skin really in the probe; put-back skin is approximate)
        F, Ft, UV, used, under, through = skin(part, 4.0, 6.0, shrink_of(part, np.array(d[part]["uv"], float), img) if img else None)
        print('%s: %d skin points in use, %d OUTSIDE the cloth (through it), %d under it (within 6 cm)' % (part, len(used), through.sum(), under.sum()))
        if through.sum():
            p = F[through]; print('   outside at z %.0f-%.0f cm, x %.0f..%.0f, y %.0f..%.0f' % (p[:, 2].min(), p[:, 2].max(), p[:, 0].min(), p[:, 0].max(), p[:, 1].min(), p[:, 1].max()))
        bad += int(through.sum()); d[part]['t'] = Ft0.tolist()
    s = seen(keep); holes = 0
    for part in keep:
        n = int(s[part].sum()); holes += n
        if n:
            V, T = np.array(d[part]['v'], float), np.array(d[part]['t'], int); p = V[T[s[part]]].mean(1)
            zb = np.bincount((p[:, 2] // 10).clip(0).astype(int)); uv = np.array(d[part]['uv'], float)[T[s[part]]].mean(1)
            print('%s: %d see-through holes at z %.0f-%.0f cm (per 10 cm: %s; uv %.3f-%.3f, %.3f-%.3f)' % (part, n, p[:, 2].min(), p[:, 2].max(),
                  ' '.join('%d:%d' % (k * 10, v) for k, v in enumerate(zb) if v), uv[:, 0].min(), uv[:, 0].max(), uv[:, 1].min(), uv[:, 1].max()))
    if any(FAR.values()): print('removed skin away from the cloth (not tested, UV shared with covered skin): %s' % FAR)
    print('RESULT: %d skin points outside the cloth, %d see-through holes' % (bad, holes))
    sys.exit(0)
for part, out, near, front, base in (('face', sys.argv[2], 4.0, 6.0, None), ('body', sys.argv[3], 6.0, 8.0, sys.argv[4] if len(sys.argv) > 4 else None)):
    F, Ft, UV, used, under, through = skin(part, near, front)
    # a triangle with a corner through the cloth and the rest of it under the cloth goes whole (the grey band's pull-in
    # alone left ~14 neck points out): its corners are all marked hidden
    hid = under.copy(); poke = (through[Ft].any(1)) & (under[Ft].sum(1) >= 2); hid[Ft[poke].ravel()] = True
    full, band, filled = draw(Ft, UV, hid, out, base)
    print('%s: %d skin points hidden (%d through the cloth); triangles removed %d, edge band %d, enclosed pixels filled %d -> %s'
          % (part, under.sum(), through.sum(), full, band, filled, out))
