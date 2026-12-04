# Skin hole check (owner 12-04: "a check for each and every individual we will be making, so we don't have so many
# retries"). Works on a BUILT person's probe (Tools/outfit_skin_probe.py json: face, body, cloth as built, bind pose),
# so no put-back guessing: it renders the person orthographically from 16 directions round them at standing eye height
# (0 and 20 degrees down) and flags every pixel where a viewer would look through the skin or into the clothes:
#   SKIN  - the nearest surface is the BACK of a skin triangle, nothing front-facing before it (a removed triangle in
#           skin that is otherwise there: Eva's forearm specks below the cuffs, 12-04);
#   INTO  - no skin at all along the ray, the nearest surface is the inside of the clothes (an opening with no skin
#           behind it: Eva's open shirt V, where neither face nor body reached, 12-04).
# Exit code 1 when holes are found, so build scripts stop before pictures. With --fix <body.png> <head.png> the missing
# triangles (put back from the full-topology reference, Tools/outfit_skin_mask.py full_body) that are the first thing
# a viewer would meet at a hole pixel are opened in the maps (their pixels made white), never one that would sit in
# front of the cloth; repeated until no hole is left. Change the maps BEFORE the next refit starts (it re-imports them).
#   python Tools/skin_hole_check.py <probe.json> [--png out.png]
#   python Tools/skin_hole_check.py <probe.json> --fix <body.png> <head.png>
import json, os, sys
import numpy as np
from PIL import Image

PX, STEP, MIN_CLUSTER, DEEP = 0.1, 0.045, 3, 6.0   # pixel cm, sample spacing cm, smallest hole counted (pixels), INTO depth cm
NECK = 10.0   # cm above the face mesh's lowest point still checked (the neck in the collar)
VIEWS = [(el, az) for el in (0, 20) for az in range(0, 360, 45)]


def samples(V, T, ids):
    """Sample points over triangles ids (<= STEP apart), with the triangle index of each."""
    a, b, c = V[T[ids, 0]], V[T[ids, 1]], V[T[ids, 2]]
    L = np.maximum.reduce([np.linalg.norm(b - a, axis=1), np.linalg.norm(c - b, axis=1), np.linalg.norm(a - c, axis=1)])
    n = np.clip(np.ceil(L / STEP).astype(int), 1, 40); P, I = [], []
    for k in np.unique(n):
        s = np.nonzero(n == k)[0]; i, j = np.meshgrid(np.arange(k + 1), np.arange(k + 1)); m = (i + j) <= k
        w1, w2 = i[m] / k, j[m] / k; w0 = 1 - w1 - w2
        P.append((a[s, None] * w0[None, :, None] + b[s, None] * w1[None, :, None] + c[s, None] * w2[None, :, None]).reshape(-1, 3))
        I.append(np.repeat(ids[s], len(w0)))
    return np.concatenate(P), np.concatenate(I)


def outward(V, T, part):
    """Unit triangle normals pointed out of the person (MetaHuman winding varies by mesh)."""
    fn = np.cross(V[T[:, 1]] - V[T[:, 0]], V[T[:, 2]] - V[T[:, 0]]); fn /= np.linalg.norm(fn, axis=1, keepdims=True) + 1e-12
    # the sign from what is really frontmost: seen from outside (6 directions, 1 cm pixels) the nearest triangle of a
    # mesh faces the viewer. (A centre-line test read Eva's whole arms as back faces, 12-04.)
    cc = V[T].mean(1); vote = 0.0
    for w in np.vstack([np.eye(3), -np.eye(3)]):
        e1 = np.cross(w, [0, 0, 1.0]) if abs(w[2]) < 0.9 else np.array([1.0, 0, 0]); e1 /= np.linalg.norm(e1); e2 = np.cross(w, e1)
        px, py, dep = np.floor(cc @ e1).astype(int), np.floor(cc @ e2).astype(int), cc @ w
        key = (px - px.min()) * 100000 + (py - py.min()); o = np.lexsort((-dep, key)); first = o[np.r_[True, key[o][1:] != key[o][:-1]]]
        vote += np.sign(fn[first] @ w).sum()
    return fn, (1.0 if vote >= 0 else -1.0)


def layers(mesh, extra=None):
    """Per mesh part: sample points, their triangle, and whether each sample's triangle faces out (by winding)."""
    out = {}
    for part, (V, T) in mesh.items():
        fn, sgn = outward(V, T, part)
        P, I = samples(V, T, np.arange(len(T)))
        nf = fn[I] * sgn
        if part == 'face':   # above the neck the head only hides things: the mouth and eye sockets show inner faces by design
            u = V[np.unique(T)]; nf[P[:, 2] > u[:, 2].min() + NECK] = 0.0
        out[part] = (P, I, nf)
    if extra is not None:   # missing (put-back) skin triangles, for --fix
        for part, (V, T, ids) in extra.items():
            if not len(ids): continue
            fn, sgn = outward(V, T, part)
            P, I = samples(V, T, ids); out['miss_' + part] = (P, I, fn[I] * sgn)
    return out


def render(L, el, az):
    """Z-buffers for one view: nearest depth of skin-front, skin-back, cloth-front, cloth-back (+ missing id)."""
    e, z = np.radians(-el), np.radians(az)
    w = np.array([np.cos(e) * np.cos(z), np.cos(e) * np.sin(z), np.sin(e)])   # toward the viewer
    e1 = np.cross([0, 0, 1.0], w); e1 /= np.linalg.norm(e1); e2 = np.cross(w, e1)
    allP = np.concatenate([L[k][0] for k in L]); x0, y0 = (allP @ e1).min() - 1, (allP @ e2).min() - 1
    W = int(((allP @ e1).max() - x0) / PX) + 2; H = int(((allP @ e2).max() - y0) / PX) + 2
    buf = {}
    for k, (P, I, fn) in L.items():
        facing = ((fn @ w) > 0) | ~fn.any(1)
        px = ((P @ e1 - x0) / PX).astype(int); py = ((P @ e2 - y0) / PX).astype(int); dep = P @ w
        for side, sel in (('f', facing), ('b', ~facing)):
            zb = np.full(W * H, -np.inf); fl = py[sel] * W + px[sel]; np.maximum.at(zb, fl, dep[sel])
            key = k + side; buf[key] = zb
            if k.startswith('miss_') and side == 'f':   # which missing triangle is frontmost per pixel
                ids = np.full(W * H, -1); o = np.argsort(dep[sel]); ids[fl[o]] = I[sel][o]; buf[k + 'id'] = ids
    g = lambda k: buf.get(k, np.full(W * H, -np.inf))
    sf = np.maximum(g('facef'), g('bodyf')); sb = np.maximum(g('faceb'), g('bodyb')); cf, cb = g('clothf'), g('clothb')
    skin_hole = (sb > np.maximum(sf, cf) + 0.05)
    # INTO counts only a real look INSIDE the person: the inside face seen lies > DEEP cm behind the person's front
    # round it (2 cm window). Sleeve, cuff and hem rims seen edge-on show their inside a few cm deep: that is normal.
    from scipy.ndimage import maximum_filter
    front = maximum_filter(np.maximum.reduce([sf, cf, sb]).reshape(H, W), size=int(2 / PX) | 1, mode='constant', cval=-np.inf).ravel()
    into = np.isinf(sf) & np.isinf(sb) & (cb > cf + 0.05) & (cb < front - DEEP)
    return skin_hole, into, buf, (W, H, x0, y0, e1, e2, w)


def clusters(mask, W, H):
    from scipy.ndimage import label
    lab, n = label(mask.reshape(H, W)); sizes = np.bincount(lab.ravel())[1:]
    keep = np.isin(lab, 1 + np.nonzero(sizes >= MIN_CLUSTER)[0])
    return keep.ravel(), int((sizes >= MIN_CLUSTER).sum())


def check(mesh, extra=None, report=True):
    L = layers(mesh, extra); total = 0; found = []
    for el, az in VIEWS:
        sh, it, buf, geo = render(L, el, az); W, H, x0, y0, e1, e2, w = geo
        a, na = clusters(sh, W, H); b, nb = clusters(it, W, H)
        if na or nb:
            idx = np.nonzero(a | b)[0]; hx = x0 + (idx % W + .5) * PX; hy = y0 + (idx // W + .5) * PX
            if report: print('  view el %d az %3d: skin holes %d (%d px), into clothes %d (%d px); height z %.0f..%.0f'
                             % (el, az, na, a.sum(), nb, b.sum(), hy.min(), hy.max()))
            sel = a | b; W_, H_ = W, H; idx = np.nonzero(sel)[0]
            near = np.maximum.reduce([buf[k] for k in buf if k[-1] in 'fb' and not k.startswith('miss_')])[idx]
            pts = np.outer(x0 + (idx % W + .5) * PX, e1) + np.outer(y0 + (idx // W + .5) * PX, e2) + np.outer(near, w)
            found.append((el, az, sel, buf, pts))
        total += na + nb
    return total, found


def pokes(cloth, V, T, ids):
    """Triangles of ids that would be seen IN FRONT of the clothes from any of the views (skin through the shirt,
    Eva's chest patch 12-04): a sample nearer than the cloth's front at its pixel, where there is cloth."""
    P, I = samples(V, T, np.array(sorted(ids), int)); C = samples(*cloth, np.arange(len(cloth[1])))[0]; bad = set()
    for el, az in VIEWS:
        e, z = np.radians(-el), np.radians(az); w = np.array([np.cos(e) * np.cos(z), np.cos(e) * np.sin(z), np.sin(e)])
        e1 = np.cross([0, 0, 1.0], w); e1 /= np.linalg.norm(e1); e2 = np.cross(w, e1)
        x0, y0 = min((C @ e1).min(), (P @ e1).min()) - 1, min((C @ e2).min(), (P @ e2).min()) - 1
        W = int(max((C @ e1).max(), (P @ e1).max()) / PX - x0 / PX) + 2; H = int(max((C @ e2).max(), (P @ e2).max()) / PX - y0 / PX) + 2
        zb = np.full(W * H, -np.inf); fl = ((C @ e2 - y0) / PX).astype(int) * W + ((C @ e1 - x0) / PX).astype(int); np.maximum.at(zb, fl, C @ w)
        pl = ((P @ e2 - y0) / PX).astype(int) * W + ((P @ e1 - x0) / PX).astype(int)
        gap = P @ w - zb[pl]   # skin just in front of the fabric (poking through); the V skin far in front of the back panel is fine
        bad |= set(I[np.isfinite(zb[pl]) & (gap > 0.05) & (gap < 2.5)].tolist())
    return bad


def where(found):
    """Where the holes still found are, by 4 cm cell of the person (x, y, z) with pixel counts."""
    import collections
    c = collections.Counter()
    for f in found:
        for q in f[4]:
            if np.isfinite(q).all(): c[tuple((q // 4 * 4).astype(int))] += 1
    print('holes left, by 4 cm cell (x, y, z): pixels')
    for k, n in c.most_common(25): print('  %s: %d' % (k, n))


def main():
    probe = sys.argv[1]; d = json.load(open(probe)); DRY = '--dry' in sys.argv; GUARD = '--guard' in sys.argv
    # --box x0 x1 z0 z1 (repeatable, cm): only open skin whose centre is inside one of these (e.g. the V, the forearms)
    BOXES = [tuple(map(float, sys.argv[i + 1:i + 5])) for i, a in enumerate(sys.argv) if a == '--box']
    mesh = {p: (np.array(d[p]['v'], float), np.array(d[p]['t'], int)) for p in ('face', 'body', 'cloth')}
    print('skin hole check: %s' % os.path.basename(probe))
    total, found = check(mesh)
    if '--fix' not in sys.argv:
        if total: where(found)
        print('RESULT: %s' % ('OK, no holes' if not total else '%d holes' % total)); sys.exit(1 if total else 0)
    body_png, head_png = sys.argv[sys.argv.index('--fix') + 1: sys.argv.index('--fix') + 3]
    here = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, here)
    sys.argv = ['x', probe, '--none']
    src = open(os.path.join(here, 'outfit_skin_mask.py'), encoding='utf-8').read().split("\nif sys.argv[2]")[0]
    G = {'__name__': 'osm'}; exec(compile(src, 'osm', 'exec'), G)
    full = {p: G['full_body'](d[p], d['face'], p) for p in ('body', 'face')}
    maps = {'body': body_png, 'face': head_png}; img = {p: np.array(Image.open(maps[p]).convert('L')) for p in maps}
    opened = {p: set() for p in maps}
    for rnd in range(8):
        extra = {}
        for p in maps:
            if full[p] is None: continue
            nV, rT, rUV, present, _ = full[p]
            extra[p] = (nV, rT, np.array([i for i in np.nonzero(~present)[0] if i not in opened[p]], int))
        cur = {'face': mesh['face'], 'body': mesh['body'], 'cloth': mesh['cloth']}
        for p in maps:   # skin opened so far counts as there
            if full[p] is not None and opened[p]:
                nV, rT = full[p][0], full[p][1]; base = len(cur[p][0]); ids = np.array(sorted(opened[p]))
                cur[p] = (np.vstack([cur[p][0], nV]), np.vstack([cur[p][1], rT[ids] + base]))
        total, found = check(cur, extra, report=(rnd == 0))
        print('round %d: %d holes' % (rnd, total))
        if not total: break
        new = 0
        for el, az, hole, buf, _ in found:
            for p in maps:
                ids = buf.get('miss_%sid' % p)
                if ids is None: continue
                nV, rT = full[p][0], full[p][1]
                for t in np.unique(ids[hole & (ids >= 0)]):
                    c = nV[rT[t]].mean(0)
                    if BOXES and not any(b[0] <= c[0] <= b[1] and b[2] <= c[2] <= b[3] for b in BOXES): continue
                    if t not in opened[p]: opened[p].add(int(t)); new += 1
        if not new: print('  holes left that no missing triangle covers (cloth itself or a seam): %d' % total); break
    where(found)
    for p in maps if GUARD else []:   # never skin in front of the shirt (opt-in: in the bind pose it caught Eva's good cuff skin and missed her V patch, 12-04)
        if opened[p] and full[p] is not None:
            bad = pokes(mesh['cloth'], full[p][0], full[p][1], opened[p])
            if bad:
                cb = full[p][0][full[p][1][sorted(bad)]].mean(1)
                print('%s: %d opened triangles would show through the clothes, left closed: %s' % (p, len(bad), ' '.join('(%.0f,%.0f,%.0f)' % tuple(q) for q in cb)))
                opened[p] -= bad
    for p in maps:
        if not opened[p] or full[p] is None: continue
        nV, rT, rUV = full[p][:3]; res = img[p].shape[1]; P = G['ue_pixels'](rUV, res)
        for t in opened[p]:
            for x, y in G['cells'](P[rT[t]]): img[p][y, x] = 255
        c = nV[rT[sorted(opened[p])]].mean(1)
        print('%s: %d triangles opened, x %.0f..%.0f z %.0f..%.0f' % (p, len(opened[p]), c[:, 0].min(), c[:, 0].max(), c[:, 2].min(), c[:, 2].max()))
        if not DRY: Image.fromarray(img[p]).save(maps[p]); print('  written', maps[p])


if __name__ == '__main__':
    main()
