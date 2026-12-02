"""Security uniform (owner 12-02): the police outfit's patch texture with SECURITY instead of POLICE.

Reads the police copy's exported Patches_Diffuse.png + NormalMap__1_.png (1024 px, exported from
/Game/outfit_67_Security/outfit_67/textures), writes *_SECURITY.png next to them:
  * shield badge: white satin-stitched letters on black twill, on an arc -> SECURITY on the same arc
  * shoulder tab: gold letters on navy canvas, reading bottom to top   -> SECURITY the same way
Old letters are covered with the patch's own cloth (mirror-tiled from a clean square of the same patch), new
letters get a stitch grain, a soft bevel and a thin drop shadow. The normal map is flattened where the old letters
were embossed and the new letters are embossed with the slope measured from the old ones (same strength, same
green-channel convention). Only the security copy imports the result (Tools/security_uniform_ue.py).
usage: python Tools/security_uniform_patches.py F:/ADP-Work/security-uniform/png
"""
import sys, os
import numpy as np, cv2
from PIL import Image, ImageDraw, ImageFont

D = sys.argv[1] if len(sys.argv) > 1 else 'F:/ADP-Work/security-uniform/png'
FONT = 'C:/Windows/Fonts/bahnschrift.ttf'
rng = np.random.default_rng(12)

dif = np.array(Image.open(os.path.join(D, 'Patches_Diffuse.png')).convert('RGBA')).astype(np.float32)
nrm = np.array(Image.open(os.path.join(D, 'NormalMap__1_.png')).convert('RGBA')).astype(np.float32)
H, W = dif.shape[:2]
R, G, B = dif[..., 0], dif[..., 1], dif[..., 2]


def box(mask, x0, y0, x1, y1):
    out = np.zeros_like(mask); out[y0:y1, x0:x1] = mask[y0:y1, x0:x1]; return out


def clean_square(ok, region, s):
    """top-left of the first s x s square inside region where every pixel is plain cloth"""
    x0, y0, x1, y1 = region
    ii = cv2.integral((~ok).astype(np.uint8))
    best = None
    for y in range(y0, y1 - s, 4):
        for x in range(x0, x1 - s, 4):
            if ii[y + s, x + s] - ii[y, x + s] - ii[y + s, x] + ii[y, x] == 0:
                c = abs(x + s / 2 - (x0 + x1) / 2)
                if best is None or c < best[0]: best = (c, x, y)
    if best is None: raise SystemExit('no clean cloth square in %s' % (region,))
    return best[1], best[2]


def mirror_tile(src, x, y, s, shape):
    t = src[y:y + s, x:x + s]
    t = np.concatenate([t, t[:, ::-1]], 1); t = np.concatenate([t, t[::-1]], 0)
    reps = (shape[0] // t.shape[0] + 2, shape[1] // t.shape[1] + 2) + (1,) * (t.ndim - 2)
    big = np.tile(t, reps)
    oy, ox = rng.integers(0, s, 2)
    return big[oy:oy + shape[0], ox:ox + shape[1]]


def cover(img, mask, sq, s, feather=2.0):
    fill = mirror_tile(img, sq[0], sq[1], s, img.shape[:2])
    a = cv2.GaussianBlur(mask.astype(np.float32), (0, 0), feather)
    a = np.clip(a * 1.6, 0, 1)[..., None]
    out = img.copy(); out[..., :3] = img[..., :3] * (1 - a) + fill[..., :3] * a
    return out


def glyph(ch, cap, variation='Bold Condensed'):
    f = ImageFont.truetype(FONT, int(cap * 1.42))
    try: f.set_variation_by_name(variation)
    except Exception: pass
    l, t, r, b = f.getbbox(ch)
    im = Image.new('L', (r - l + 16, b - t + 16), 0)
    ImageDraw.Draw(im).text((8 - l, 8 - t), ch, font=f, fill=255)
    return im


def stitched(img, mask_new, base, grain_angle, grain_amp, gap_dark):
    """paint satin-stitch letters: grain along grain_angle, a soft bevel, a thin shadow on the cloth"""
    m = mask_new.astype(np.float32) / 255.0
    noise = rng.normal(0, 1, img.shape[:2]).astype(np.float32)
    k = np.zeros((15, 15), np.float32); k[7, :] = 1
    rot = cv2.getRotationMatrix2D((7, 7), grain_angle, 1.0); k = cv2.warpAffine(k, rot, (15, 15)); k /= k.sum()
    grain = cv2.filter2D(noise, -1, k); grain /= grain.std() + 1e-6
    dist = cv2.distanceTransform((m > 0.5).astype(np.uint8), cv2.DIST_L2, 3)
    bevel = 0.72 + 0.28 * np.clip(dist / 4.0, 0, 1)
    shade = np.clip(bevel * (1 + grain_amp * grain) - gap_dark * (grain < -1.3), 0.3, 1.25)
    col = base[None, None, :] * shade[..., None]
    sh = cv2.GaussianBlur(np.roll(np.roll(m, 2, 0), 2, 1), (0, 0), 1.6)
    out = img.copy()
    out[..., :3] *= (1 - 0.55 * np.clip(sh - m, 0, 1))[..., None]
    a = cv2.GaussianBlur(m, (0, 0), 0.6)[..., None]
    out[..., :3] = out[..., :3] * (1 - a) + np.clip(col, 0, 255) * a
    return out


def emboss(nmap, old_mask, new_mask, sq, s, region):
    """flatten the old letters' relief, emboss the new letters with the slope the old ones had"""
    x0, y0, x1, y1 = region
    h0 = cv2.GaussianBlur(old_mask.astype(np.float32) / 255.0, (0, 0), 2.5)
    gx0, gy0 = cv2.Sobel(h0, cv2.CV_32F, 1, 0, ksize=3), cv2.Sobel(h0, cv2.CV_32F, 0, 1, ksize=3)
    sel = (np.abs(gx0) + np.abs(gy0) > 0.05); sel[:y0] = False; sel[y1:] = False; sel[:, :x0] = False; sel[:, x1:] = False
    kx = float(np.sum((nmap[..., 0][sel] - 128) * gx0[sel]) / np.sum(gx0[sel] ** 2))
    ky = float(np.sum((nmap[..., 1][sel] - 128) * gy0[sel]) / np.sum(gy0[sel] ** 2))
    cover_m = cv2.dilate(old_mask, np.ones((7, 7), np.uint8))
    out = cover(nmap, cover_m > 0, sq, s)
    h1 = cv2.GaussianBlur(new_mask.astype(np.float32) / 255.0, (0, 0), 2.5)
    kx, ky = 2 * kx, 2 * ky   # the least-squares slope reads low (blurred mask vs crisp stitch edges): x2 matches the old relief by eye
    out[..., 0] += kx * cv2.Sobel(h1, cv2.CV_32F, 1, 0, ksize=3)
    out[..., 1] += ky * cv2.Sobel(h1, cv2.CV_32F, 0, 1, ksize=3)
    print('normal slope from the old letters: kx %.1f ky %.1f' % (kx, ky))
    return out


def comps(mask):
    n, lab, st, cen = cv2.connectedComponentsWithStats(mask)
    return [(st[i], cen[i]) for i in range(1, n) if st[i][4] > 300]


# ---------------- shield badge: white letters on an arc
SH = (400, 185, 912, 374)
white = (np.minimum(np.minimum(R, G), B) > 120) & ((np.max(dif[..., :3], 2) - np.min(dif[..., :3], 2)) < 45)
gold = (R > 140) & (B < 110) & (R - B > 60)
sw = box(white.astype(np.uint8) * 255, *SH)
cs = sorted(comps(cv2.erode(sw, np.ones((3, 3), np.uint8))), key=lambda c: c[1][0])
print('shield letters found:', len(cs), [tuple(int(v) for v in c[1]) for c in cs])
cx = np.array([c[1][0] for c in cs]); cy = np.array([c[1][1] for c in cs])
A = np.c_[2 * cx, 2 * cy, np.ones_like(cx)]; sol = np.linalg.lstsq(A, cx ** 2 + cy ** 2, rcond=None)[0]
ox, oy = sol[0], sol[1]; rad = float(np.sqrt(sol[2] + ox ** 2 + oy ** 2))
caps = [c[0][3] + 2 for c in cs]; cap = float(np.median(caps))
a_first = np.arctan2(cy[0] - oy, cx[0] - ox); a_last = np.arctan2(cy[-1] - oy, cx[-1] - ox)
print('arc centre (%.0f, %.0f) radius %.0f, cap %.0f px' % (ox, oy, rad, cap))
old_s = cv2.dilate(sw, np.ones((9, 9), np.uint8)) & ~cv2.dilate(gold.astype(np.uint8) * 255, np.ones((5, 5), np.uint8))
black = (np.max(dif[..., :3], 2) < 70) & ~(old_s > 0)
s_sq = clean_square(black, (360, 185, 950, 420), 40)
base_w = np.median(dif[..., :3][cv2.erode(sw, np.ones((5, 5), np.uint8)) > 0], 0)
new_s = np.zeros((H, W), np.uint8)
word = 'SECURITY'; capn = cap * 0.92
ims = [glyph(c, capn) for c in word]
widths = np.array([im.size[0] - 16 for im in ims], np.float32); gap = capn * 0.10
total = widths.sum() + gap * (len(word) - 1)
span = (a_last - a_first) * rad + (widths[0] + widths[-1]) * 0.15
scale = min(1.0, span / total)
pos = -total * scale / 2
for im, w in zip(ims, widths):
    if scale < 1: im = im.resize((max(1, int(im.size[0] * scale)), im.size[1]), Image.LANCZOS)
    mid = (a_first + a_last) / 2 + (pos + w * scale / 2) / rad
    px, py = ox + rad * np.cos(mid), oy + rad * np.sin(mid)
    r = im.rotate(-np.degrees(mid + np.pi / 2), resample=Image.BICUBIC, expand=True)
    x, y = int(round(px - r.size[0] / 2)), int(round(py - r.size[1] / 2))
    tile = np.array(r); sub = new_s[y:y + tile.shape[0], x:x + tile.shape[1]]
    np.maximum(sub, tile[:sub.shape[0], :sub.shape[1]], out=sub)
    pos += (w + gap) * scale
dif2 = cover(dif, old_s > 0, s_sq, 40)
dif2 = stitched(dif2, new_s, base_w, 75, 0.10, 0.08)
nrm2 = emboss(nrm, old_s, new_s, s_sq, 40, SH)

# ---------------- shoulder tab: gold letters on navy, reading bottom to top
TB = (49, 272, 190, 925)
tg = box(gold.astype(np.uint8) * 255, *TB)
tg = cv2.morphologyEx(tg, cv2.MORPH_CLOSE, np.ones((3, 3), np.uint8))
ys, xs = np.nonzero(tg)
lx0, lx1, ly0, ly1 = xs.min(), xs.max(), ys.min(), ys.max()
print('tab letters bbox x %d-%d y %d-%d' % (lx0, lx1, ly0, ly1))
old_t = box(cv2.dilate(tg, np.ones((7, 7), np.uint8)), *TB)
sm = cv2.GaussianBlur(dif[..., :3], (0, 0), 2.0)
navy = (sm[..., 2] > sm[..., 0] + 10) & (sm[..., 2] > 55) & (sm[..., 0] < 100) & ~(old_t > 0)
t_sq = clean_square(navy, (48, 230, 192, 960), 24)
base_g = np.median(dif[..., :3][cv2.erode(tg, np.ones((3, 3), np.uint8)) > 0], 0)
length, height = ly1 - ly0, lx1 - lx0
ims = [glyph(c, height * 0.95, 'Bold SemiCondensed') for c in word]
widths = np.array([im.size[0] - 16 for im in ims], np.float32); gap = height * 0.07
total = widths.sum() + gap * 7
sx = min(1.0, length / total)
row = Image.new('L', (int(length) + 4, int(height) + 24), 0)
p = (length - total * sx) / 2
for im, w in zip(ims, widths):
    im = im.resize((max(1, int(round(im.size[0] * sx))), im.size[1]), Image.LANCZOS)
    row.paste(im, (int(round(p)) - 8, int((row.size[1] - im.size[1]) / 2)), im)
    p += (w + gap) * sx
col = np.array(row.rotate(90, expand=True))           # reads bottom to top like the old word
new_t = np.zeros((H, W), np.uint8)
cxm, cym = (lx0 + lx1) / 2, (ly0 + ly1) / 2
y, x = int(round(cym - col.shape[0] / 2)), int(round(cxm - col.shape[1] / 2))
new_t[y:y + col.shape[0], x:x + col.shape[1]] = col
dif2 = cover(dif2, old_t > 0, t_sq, 24, feather=1.5)
dif2 = stitched(dif2, new_t, base_g, 0, 0.22, 0.25)
nrm2 = emboss(nrm2, old_t, new_t, t_sq, 24, TB)

dif2[..., 3] = dif[..., 3]; nrm2[..., 3] = nrm[..., 3]
Image.fromarray(np.clip(dif2, 0, 255).astype(np.uint8), 'RGBA').save(os.path.join(D, 'Patches_Diffuse_SECURITY.png'))
Image.fromarray(np.clip(nrm2, 0, 255).astype(np.uint8), 'RGBA').save(os.path.join(D, 'NormalMap__1__SECURITY.png'))
print('clean cloth squares: shield', s_sq, 'tab', t_sq)
