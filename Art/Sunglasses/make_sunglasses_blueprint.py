# Blueprint sheet of the pilot aviator sunglasses (to-do 399): front, side and top views with dimensions, black background.
#   python Art/Sunglasses/make_sunglasses_blueprint.py   -> Art/Sunglasses/Sunglasses-Blueprint.png
import math, os, sys
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from sunglasses_dims import *

W, H, S = 3600, 2200, 8.0                     # sheet px, px per mm
im = Image.new('RGB', (W, H), (0, 0, 0)); d = ImageDraw.Draw(im)
def font(n):
    for f in ('C:/Windows/Fonts/segoeui.ttf', 'C:/Windows/Fonts/arial.ttf'):
        if os.path.exists(f): return ImageFont.truetype(f, n)
    return ImageFont.load_default()
F1, F2, F3 = font(54), font(34), font(26)
GOLD, LENS, PADC, TIP, DIM, TXT, GRID = (230, 200, 120), (120, 200, 160), (200, 200, 220), (170, 140, 110), (90, 190, 255), (235, 235, 235), (40, 40, 48)

class View:
    def __init__(s, ox, oy, ax, title, flip=(1, 1), ty=420):
        s.ox, s.oy, s.ax, s.f = ox, oy, ax, flip; d.text((ox - 40, oy - ty), title, font=F2, fill=TXT)
    def p(s, q):
        a, b = q[s.ax[0]] * s.f[0], q[s.ax[1]] * s.f[1]
        return (s.ox + a * S, s.oy - b * S)
    def line(s, pts, col, w=3, close=False):
        q = [s.p(v) for v in pts]; d.line(q + ([q[0]] if close else []), fill=col, width=w, joint='curve')
    def dim(s, a, b, off, text, vertical=False):
        (x0, y0), (x1, y1) = s.p(a), s.p(b)
        if vertical:
            x = max(x0, x1) + off
            for yy in (y0, y1): d.line([(min(x0, x1), yy), (x, yy)], fill=DIM, width=1)
            d.line([(x, y0), (x, y1)], fill=DIM, width=2); d.text((x + 10, (y0 + y1) / 2 - 16), text, font=F3, fill=DIM)
        else:
            y = max(y0, y1) + off if off > 0 else min(y0, y1) + off
            for xx in (x0, x1): d.line([(xx, y0 if xx == x0 else y1), (xx, y)], fill=DIM, width=1)
            d.line([(x0, y), (x1, y)], fill=DIM, width=2)
            for xx, sg in ((x0, 1 if x1 > x0 else -1), (x1, -1 if x1 > x0 else 1)):
                d.polygon([(xx, y), (xx + 16 * sg, y - 7), (xx + 16 * sg, y + 7)], fill=DIM)
            tw = d.textlength(text, font=F3); d.text(((x0 + x1) / 2 - tw / 2, y + (6 if off > 0 else -36)), text, font=F3, fill=DIM)

O = outline(); RIM = offset(O, LENS_IN)
def lens3(s, poly, back): return [lens_xyz(s, u, v, back) for u, v in poly]
def ellipse(P, k=28):
    c, n, a, sz = P['c'], P['n'], P['a'], P['size']
    ln = math.sqrt(sum(x * x for x in n)); n = [x / ln for x in n]
    dot = sum(a[i] * n[i] for i in range(3)); a = [a[i] - dot * n[i] for i in range(3)]; la = math.sqrt(sum(x * x for x in a)); a = [x / la for x in a]
    b = [n[1] * a[2] - n[2] * a[1], n[2] * a[0] - n[0] * a[2], n[0] * a[1] - n[1] * a[0]]
    return [tuple(c[i] + a[i] * sz[0] * math.cos(t) + b[i] * sz[1] * math.sin(t) for i in range(3)) for t in [2 * math.pi * j / k for j in range(k)]]

def draw(v, hinge_mark=True):
    for s in (-1, 1):
        v.line(lens3(s, O, 0), LENS, 2, True); v.line(lens3(s, RIM, LENS_T / 2), GOLD, 4, True)
        v.line(end_path(s), GOLD, 4); v.line(pad_arm_path(s), GOLD, 2); v.line(ellipse(pad(s)), PADC, 2, True)
        t, L = temple_path(s); hx = (s * HINGE[0], HINGE[1], HINGE[2]); tt = [(hx[0] + q[0], hx[1] + q[1], hx[2] + q[2]) for q in t]
        cut = next(i for i, l in enumerate(L) if l >= L[-1] - TIP_LEN)
        v.line(tt[:cut + 1], GOLD, 3); v.line(tt[cut:], TIP, 7)
        if hinge_mark: x, y = v.p(hx); d.ellipse([x - 9, y - 9, x + 9, y + 9], outline=DIM, width=2)
    v.line(brow_path(), GOLD, 4); v.line(bridge_path(), GOLD, 4)
    x, y = v.p((0, 0, 0)); d.line([(x - 14, y), (x + 14, y)], fill=(255, 90, 90), width=2); d.line([(x, y - 14), (x, y + 14)], fill=(255, 90, 90), width=2)

d.text((60, 40), 'AIRPORT DYNASTY PRO - PILOT AVIATOR SUNGLASSES (to-do 399)   own design, generic, no brand / logo', font=F1, fill=TXT)
d.text((60, 110), 'scale 8 px = 1 mm   |   58-14-140 fit   |   origin (red +) = bridge centre (top of the nose bridge bar)   |   +x wearer right, +y front, +z up', font=F3, fill=TXT)

# FRONT (x right, z up) seen from the front: wearer's right drawn on the left
fv = View(760, 620, (0, 2), 'FRONT (from the front)', (-1, 1)); draw(fv)
l0 = lens_xyz(1, -LENS_W / 2, 0); l1 = lens_xyz(1, LENS_W / 2, 0)
fv.dim((LENS_CX - 29, 0, LENS_Z0 - 27), (LENS_CX + 29, 0, LENS_Z0 - 27), 60, '58 lens')
fv.dim((-(LENS_CX - 29), 0, LENS_Z0 + 23), ((LENS_CX - 29), 0, LENS_Z0 + 23), -70, '14 bridge')
fv.dim((-(HINGE[0] + KN_R), 0, LENS_Z0 - 27), ((HINGE[0] + KN_R), 0, LENS_Z0 - 27), 140, '%.0f frame width' % (2 * (HINGE[0] + KN_R)))
fv.dim((-(LENS_CX + 29), 0, LENS_Z0 + 23), (-(LENS_CX + 29), 0, LENS_Z0 - 27), 60, '50 lens', vertical=True)

# SIDE (y right = front, z up), seen from the wearer's right
sv = View(2900, 620, (1, 2), 'SIDE (wearer\'s right)'); draw(sv, False)
t, L = temple_path(1)
sv.dim((0, HINGE[1], HINGE[2] + 6), (0, HINGE[1] - 128, HINGE[2] + 6), -60, '%.0f temple (hinge to tip, along the temple)' % (L[-1] + 2.6))
d.text(sv.p((0, -75, -14)), 'plastic tip %.0f mm, 3.4 mm thick' % TIP_LEN, font=F3, fill=TIP)

# TOP (x right, y up = front), seen from above
tv = View(2900, 1570, (1, 0), '', (1, -1), 620); d.text((1800, 960), 'TOP (from above, front to the right)', font=F2, fill=TXT); draw(tv)
d.text(tv.p((-30, -85, 0)), 'temples splay 2 mm, bend down from 100 mm', font=F3, fill=TXT)

# notes
x0, y0 = 60, 1320
notes = [
    'PARTS (each its own mesh, own pivot):',
    '  Frame  - rims (oval wire 1.4 x 2.2 mm, lens in its groove), brow bar dia 1.7, nose bridge dia 1.6,',
    '           pad arms dia 0.9 ending in rounded pad cups, end pieces dia 1.5 + hinge leaf, frame knuckle dia 2.6 x 2 mm,',
    '           solder fillets at every wire-to-rim joint.   Gold; Silver variant.',
    '  Lens_L / Lens_R - unisex pilot teardrop 58 x 50 (level top, upright outer side), base-6, 1.8 mm, G-15 type near-black',
    '           grey-green (~12-15 % through), glossy, V-edge seated in the rim groove; pivot = lens centre',
    '  NosePad_L / NosePad_R - clear silicone oval 14 x 9 x 2.4 mm held in the pad cups; pivot = pad centre',
    '  Temple_L / Temple_R - wire dia 1.5, clevis lugs with 2 knuckles + screw; pivot = hinge axis (vertical z),',
    '           0.04 mm running gap to the frame knuckle (domed ends); fold: Temple_R -90 deg about z, Temple_L +90 deg;',
    '           slopes ~9 deg down to the ear root, tip curls down behind the ear; worn spread per pilot in fit.json',
    '  TempleTip_L / TempleTip_R - dark plastic sleeves, mouth hugging the wire (children of the temples)',
    '',
    'FIT: frame 140 mm wide; checked on all 16 pilot heads (fit_check.py, fit.json); nose pads 22 mm apart, 17 mm behind',
    '     the bridge centre; lens wrap 0.08 mm/mm, lens sits 3.5 mm in front of the bridge centre.',
    '     per pilot: tilt 2-8 deg, temple spread 0.5-12.5 deg and temple bend -12..+8 deg at the end piece (optician fit).',
    '',
    'REFERENCES (generic photos looked at, nothing copied; Wikimedia Commons):',
    '  File:Aviator_sunglasses.jpg   File:Aviator_sunglasses_2.jpg',
    '  File:American_Optical_Original_Pilot_Aviator_sunglasses.jpg (hinge, pad and temple detail)',
    '  Size: common aviator 58-14-140 (lens - bridge - temple, as printed inside real frames)',
]
for i, t in enumerate(notes): d.text((x0, y0 + i * 40), t, font=F3, fill=TXT)
out = os.path.join(HERE, 'Sunglasses-Blueprint.png'); im.save(out); print('wrote', out)
