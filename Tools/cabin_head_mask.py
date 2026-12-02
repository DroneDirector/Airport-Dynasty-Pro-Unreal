# The cabin crew's HEAD hidden-face map (owner, 12-02: skin came through the waistcoat of MH_044 in the 12-01 pictures).
# The MetaHuman head mesh carries the neck and the top of the chest and shoulders down to the collarbones; the cabin
# outfit (white shirt, waistcoat, tie) only had a BODY mask, so that head skin stayed under the collar and the top of
# the waistcoat and came through it (68 head-skin points outside the cloth, up to ~2 cm, on MH_044: a woman).
# This draws the head mask in the head's UV space from a built person's meshes (dumped by an editor probe as json:
# face/cloth vertices, triangles, face triangle UVs): head-skin triangles the cloth covers or that poke through it are
# black (removed at build), their edge band grey (pulled in under the collar, MaxShrinkDistance). The head's UVs are
# the same for every MetaHuman, so one map serves every cabin crew member.
#   python Tools/cabin_head_mask.py <probe.json> Art/Outfits/T_ADP_CabinHeadMask.png
import json, sys
import numpy as np
from scipy.spatial import cKDTree
from PIL import Image, ImageDraw

SIZE = 2048
d = json.load(open(sys.argv[1]))
mesh = lambda p: (np.array(d[p]['v'], float), np.array(d[p]['t'], int))
C, Ct = mesh('cloth')
F, Ft = mesh('face')
UV = d['face']['uv']
A, B, Cc = C[Ct[:, 0]], C[Ct[:, 1]], C[Ct[:, 2]]
cent = (A + B + Cc) / 3
R = max(np.linalg.norm(A - cent, axis=1).max(), np.linalg.norm(B - cent, axis=1).max(), np.linalg.norm(Cc - cent, axis=1).max())
ctree = cKDTree(cent)


def hit(o, dvec, maxd):
    cand = ctree.query_ball_point(o, maxd + R)
    if not cand: return False
    cand = np.array(cand); a, b, c = A[cand], B[cand], Cc[cand]
    e1, e2 = b - a, c - a; pv = np.cross(dvec, e2); det = (e1 * pv).sum(1)
    ok = np.abs(det) > 1e-9; inv = np.where(ok, 1 / np.where(ok, det, 1), 0)
    tv = o - a; u = (tv * pv).sum(1) * inv; qv = np.cross(tv, e1); v = (dvec * qv).sum(1) * inv; t = (e2 * qv).sum(1) * inv
    return bool(np.any(ok & (u >= 0) & (v >= 0) & (u + v <= 1) & (t > 0.01) & (t < maxd)))


fn = np.cross(F[Ft[:, 1]] - F[Ft[:, 0]], F[Ft[:, 2]] - F[Ft[:, 0]]); n = np.zeros_like(F)
for k in range(3): np.add.at(n, Ft[:, k], fn)
n /= np.linalg.norm(n, axis=1, keepdims=True) + 1e-12
used = np.unique(Ft.ravel())
cap = used[F[used, 2] > F[used, 2].max() - 12]          # the skull cap: normals point away from its centre
if np.mean(((F[cap] - F[cap].mean(0)) * n[cap]).sum(1)) < 0: n = -n
dd, _ = cKDTree(C).query(F)
hidden = np.zeros(len(F), bool)   # under the cloth (cloth in front within 6 cm) or through it (cloth behind within 3 cm)
for i in used[dd[used] < 4]:
    front = hit(F[i], n[i], 6.0)
    hidden[i] = front or hit(F[i], -n[i], 3.0)
img = Image.new('L', (SIZE, SIZE), 255)
dr = ImageDraw.Draw(img)
full = part = 0
for pass_ in (0, 1):   # grey edge band first, then black on top
    for t, tri in enumerate(Ft):
        h = hidden[tri].sum()
        if h == 0 or len(UV[t]) != 3: continue
        if pass_ == 0 and h < 3: part += 1; dr.polygon([(u * SIZE, v * SIZE) for u, v in UV[t]], fill=77)
        if pass_ == 1 and h == 3: full += 1; dr.polygon([(u * SIZE, v * SIZE) for u, v in UV[t]], fill=0)
# skin islands left white INSIDE the removed area lie under loose cloth (more than 4 cm off it): removed as well
from scipy.ndimage import binary_fill_holes
a = np.array(img); holes = binary_fill_holes(a < 128) & (a >= 128)
a[holes] = 0; img = Image.fromarray(a)
img.save(sys.argv[2])
print('head skin points hidden by the outfit: %d; triangles removed %d, edge band %d, enclosed pixels filled %d -> %s' % (hidden.sum(), full, part, holes.sum(), sys.argv[2]))
