# The moving walkways' tread (aluminium pallets, ribbed) and handrail (black rubber/leather) from the owner's two
# pictures (2026-11-29): cut at whole ribs and whole plates, the light evened out, the edges cross-faded into each other
# so the tiles repeat with no seam. Writes T_WalkTread_D/N and T_Handrail_D/N next to this file.
#   python Art/MovingWalkway/make_walkway_textures.py
import os
import numpy as np
from PIL import Image, ImageFilter

HERE = os.path.dirname(os.path.abspath(__file__))

def load(n): return np.asarray(Image.open(os.path.join(HERE, n)).convert('RGB'), np.float32)

def even(a, r):
    """the slow light changes over the picture divided out (a tile must look the same at both ends)"""
    l = a.mean(2)
    blur = np.asarray(Image.fromarray(np.clip(l, 0, 255).astype(np.uint8), 'L').filter(ImageFilter.GaussianBlur(r)), np.float32)
    return np.clip(a * (l.mean() / np.maximum(blur, 1))[..., None], 0, 255)

def seamless(a, x0, y0, w, h, ox, oy):
    """the crop (x0, y0, w, h) with what follows it (ox, oy pixels) cross-faded over its start: right edge meets left"""
    t = a[y0:y0 + h + oy, x0:x0 + w + ox].copy()
    if ox:
        k = np.linspace(0, 1, ox, dtype=np.float32)[None, :, None]
        t[:, :ox] = t[:, w:w + ox] * (1 - k) + t[:, :ox] * k
    t = t[:, :w]
    if oy:
        k = np.linspace(0, 1, oy, dtype=np.float32)[:, None, None]
        t[:oy] = t[h:h + oy] * (1 - k) + t[:oy] * k
    return t[:h]

def normal(d, strength):
    h = d.mean(2) / 255.0
    gx = (np.roll(h, -1, 1) - np.roll(h, 1, 1)) * strength
    gy = (np.roll(h, -1, 0) - np.roll(h, 1, 0)) * strength
    n = np.dstack([-gx, gy, np.ones_like(h)]); n /= np.linalg.norm(n, axis=2, keepdims=True)
    return ((n * 0.5 + 0.5) * 255).astype(np.uint8)

def save(a, name, size):
    Image.fromarray(np.clip(a, 0, 255).astype(np.uint8)).resize(size, Image.LANCZOS).save(os.path.join(HERE, name))

# the tread: ribs every ~21.3 px, the plates' joints at rows 161 and 789 (two plates, 0.4 m each = 628 px)
t = even(load('source-tread.png'), 60)
lum = t.mean(2).mean(0); lum -= lum.mean()
# the width: the whole number of ribs nearest 1500 px whose ends look most alike
best = min(range(1460, 1560), key=lambda w: np.abs(lum[40:40 + 60] - lum[40 + w:40 + w + 60]).sum())
W, H = best, 628
# (the cut lands on whole ribs and joints: only a narrow blend left for what the picture's own wobble leaves)
tile = seamless(t, 40, 161, W, H, 24, 24)
save(tile, 'T_WalkTread_D.png', (2048, 1024))
save(normal(tile, 6.0), 'T_WalkTread_N.png', (2048, 1024))
print('tread: %d x %d px = %.3f x 0.8 m (ribs along V)' % (W, H, W * 0.8 / H))

# the handrail: no pattern, a wide cross-fade both ways
h = even(load('source-handrail.png'), 80)
tile = seamless(h, 20, 20, 1500, 750, 200, 100)
save(tile, 'T_Handrail_D.png', (2048, 1024))
save(normal(tile, 3.0), 'T_Handrail_N.png', (2048, 1024))
print('handrail: 1500 x 750 px')
