# Skin under an outfit removed at build time, HEAD and BODY (owner STANDING: nothing under an outfit shows through it;
# 12-02 a brown skin patch came through the yellow techwear top at a passenger's shoulder/collar). Generalised from
# Tools/cabin_head_mask.py: the MetaHuman head mesh carries the neck, shoulders and upper chest, the body mesh the rest.
# From a built person's meshes (Tools/outfit_skin_probe.py json: face/body/cloth, each v, t, uv per vertex) every skin
# point the cloth covers (cloth in front within FRONT cm) or that pokes through it (cloth behind within 3 cm) is
# hidden; triangles all hidden = black (removed), partly hidden = grey (pulled in under the cloth's edge), white
# islands enclosed by black = under loose cloth, removed as well. The body map is darkened onto a base mask (Epic's
# default-garment one) so nothing it already removed comes back. UVs are the same for every MetaHuman: one map per outfit.
#   python Tools/outfit_skin_mask.py <probe.json> <head.png> <body.png> [base_body_mask.png]
#   python Tools/outfit_skin_mask.py <probe.json> --check     (after a rebuild: skin points still outside the cloth)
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
    return F, Ft, np.array(d[part]['uv'], float) % 1.0, used, under, through   # (the body's UVs sit in the 2nd UDIM tile: u 1-2)


def draw(Ft, UV, hidden, out, base=None):
    img = Image.new('L', (SIZE, SIZE), 255); dr = ImageDraw.Draw(img); full = part = 0
    for pass_ in (0, 1):   # grey edge band first, then black on top
        for tri in Ft:
            h = hidden[tri].sum()
            if h == 0: continue
            pts = [(UV[k][0] * SIZE, UV[k][1] * SIZE) for k in tri]
            if pass_ == 0 and h < 3: part += 1; dr.polygon(pts, fill=77)
            if pass_ == 1 and h == 3: full += 1; dr.polygon(pts, fill=0)
    a = np.array(img); holes = binary_fill_holes(a < 128) & (a >= 128); a[holes] = 0
    if base:
        b = np.array(Image.open(base).convert('L').resize((SIZE, SIZE), Image.BILINEAR)); a = np.minimum(a, b)
    Image.fromarray(a).save(out)
    return full, part, int(holes.sum())


if sys.argv[2] == '--check':
    bad = 0
    for part in ('face', 'body'):
        F, Ft, UV, used, under, through = skin(part, 4.0, 6.0)
        print('%s: %d skin points in use, %d OUTSIDE the cloth (through it), %d under it (within 6 cm)' % (part, len(used), through.sum(), under.sum()))
        if through.sum():
            p = F[through]; print('   outside at z %.0f-%.0f cm, x %.0f..%.0f, y %.0f..%.0f' % (p[:, 2].min(), p[:, 2].max(), p[:, 0].min(), p[:, 0].max(), p[:, 1].min(), p[:, 1].max()))
        bad += int(through.sum())
    print('RESULT: %d skin points outside the cloth' % bad)
    sys.exit(0)
for part, out, near, front, base in (('face', sys.argv[2], 4.0, 6.0, None), ('body', sys.argv[3], 6.0, 8.0, sys.argv[4] if len(sys.argv) > 4 else None)):
    F, Ft, UV, used, under, through = skin(part, near, front)
    full, band, filled = draw(Ft, UV, under, out, base)
    print('%s: %d skin points hidden (%d through the cloth); triangles removed %d, edge band %d, enclosed pixels filled %d -> %s'
          % (part, under.sum(), through.sum(), full, band, filled, out))
