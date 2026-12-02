# Blueprint sheet of the apron crew radio headset (owner 12-02): front, side and top views, dimensions, black background.
#   python Art/ApronHeadset/make_apronheadset_blueprint.py   -> Art/ApronHeadset/ApronHeadset-Blueprint.png / .pdf
import math, os, sys
from PIL import Image, ImageDraw, ImageFont
HERE = os.path.dirname(os.path.abspath(__file__)); sys.path.insert(0, HERE)
from headset_dims import *

W, H, S = 3600, 2200, 2600.0                       # sheet px, px per metre
im = Image.new('RGB', (W, H), (0, 0, 0)); d = ImageDraw.Draw(im)
def font(n):
    for f in ('C:/Windows/Fonts/segoeui.ttf', 'C:/Windows/Fonts/arial.ttf'):
        if os.path.exists(f): return ImageFont.truetype(f, n)
    return ImageFont.load_default()
F1, F2, F3 = font(54), font(34), font(28)
YEL, BLK, LINE, DIM, TXT = (223, 255, 0), (120, 120, 128), (210, 210, 215), (90, 190, 255), (235, 235, 235)

class View:
    def __init__(s, ox, oy, title): s.ox, s.oy = ox, oy; d.text((ox - 300, oy - 760), title, font=F2, fill=TXT)
    def p(s, a, b): return (s.ox + a * S, s.oy - b * S)
    def poly(s, pts, col, w=3, close=True, fill=None):
        q = [s.p(*v) for v in pts]
        if fill: d.polygon(q, fill=fill)
        d.line(q + ([q[0]] if close else []), fill=col, width=w, joint='curve')
    def dim(s, a, b, off, text, vertical=False):
        (x0, y0), (x1, y1) = s.p(*a), s.p(*b)
        if vertical:
            x = x0 + off; d.line([(x0, y0), (x, y0)], fill=DIM, width=1); d.line([(x1, y1), (x, y1)], fill=DIM, width=1)
            d.line([(x, y0), (x, y1)], fill=DIM, width=2); [d.polygon([(x, yy), (x - 9, yy + 18 * sg), (x + 9, yy + 18 * sg)], fill=DIM) for yy, sg in ((y0, 1 if y1 > y0 else -1), (y1, -1 if y1 > y0 else 1))]
            d.text((x + 12, (y0 + y1) / 2 - 18), text, font=F3, fill=DIM)
        else:
            y = y0 + off; d.line([(x0, y0), (x0, y)], fill=DIM, width=1); d.line([(x1, y1), (x1, y)], fill=DIM, width=1)
            d.line([(x0, y), (x1, y)], fill=DIM, width=2); [d.polygon([(xx, y), (xx + 18 * sg, y - 9), (xx + 18 * sg, y + 9)], fill=DIM) for xx, sg in ((x0, 1 if x1 > x0 else -1), (x1, -1 if x1 > x0 else 1))]
            tw = d.textlength(text, font=F3); d.text(((x0 + x1) / 2 - tw / 2, y + 6), text, font=F3, fill=DIM)

def ovl(n=96, k=1.0, ay=CUP_AY, az=CUP_AZ): return [oval(2 * math.pi * i / n, ay * k, az * k) for i in range(n)]
band = [(-X_YOKE, BAND_END)] + [band_pt(-math.pi / 2 + math.pi * i / 80) for i in range(81)] + [(X_YOKE, BAND_END)]
def offs(pts, r):   # offset a polyline in its plane
    out = []
    for i, (x, z) in enumerate(pts):
        a, b = pts[max(i - 1, 0)], pts[min(i + 1, len(pts) - 1)]; tx, tz = b[0] - a[0], b[1] - a[1]; L = math.hypot(tx, tz)
        out.append((x + tz / L * r, z - tx / L * r))
    return out

# ---- FRONT (looking at the wearer's face: the wearer's left is on the drawing's right)
f = View(700, 1080, 'FRONT  (facing the wearer; wearer\'s left on the right)')
fx = lambda x: -x
for sx in (-1, 1):
    xs = [fx(sx * X_CUSH), fx(sx * X_SHELL)]; f.poly([(xs[0], -CUP_AZ * .95), (xs[1], -CUP_AZ * .97), (xs[1], CUP_AZ * .97), (xs[0], CUP_AZ * .95)], BLK, 3, fill=(25, 25, 28))
    prof = [(fx(sx * (X_SHELL + shell_u(0, z))), z) for z in [CUP_AZ * (-1 + 2 * i / 60) for i in range(61)]]
    f.poly([(fx(sx * X_SHELL), -CUP_AZ)] + prof + [(fx(sx * X_SHELL), CUP_AZ)], YEL, 4, fill=(60, 70, 0))
    f.poly([(fx(sx * (X_YOKE - .0045)), -0.006), (fx(sx * (X_YOKE + .0045)), -0.006), (fx(sx * (X_YOKE + .0045)), FORK_TOP + .004), (fx(sx * (X_YOKE - .0045)), FORK_TOP + .004)], LINE, 2)
    f.poly([(fx(sx * (X_YOKE - .006)), SLEEVE_Z[0]), (fx(sx * (X_YOKE + .006)), SLEEVE_Z[0]), (fx(sx * (X_YOKE + .006)), SLEEVE_Z[1]), (fx(sx * (X_YOKE - .006)), SLEEVE_Z[1])], LINE, 2)
f.poly([(fx(x), z) for x, z in offs(band, BAND_T / 2)] + [(fx(x), z) for x, z in offs(band, -BAND_T / 2)][::-1], LINE, 3)
pad = [band_pt(-0.75 + 1.5 * i / 40) for i in range(41)]
f.poly([(fx(x), z) for x, z in offs(pad, BAND_T / 2 - .0005)] + [(fx(x), z) for x, z in offs(pad, BAND_T / 2 + 0.0135)][::-1], BLK, 2)
f.poly([(fx(x), z) for x, y, z in BOOM_PTS] + [(fx(MIC[0]), MIC[2])], LINE, 3, close=False)
f.poly([(fx(MIC[0]) + .0075 * math.cos(a), MIC[2] + .0075 * math.sin(a)) for a in [i * math.pi / 16 for i in range(32)]], BLK, 3)
cx = fx(BOOM_SIDE * (X_SHELL + 0.015)); f.poly([(cx, CABLE_YZ[1]), (cx, -0.065), (cx, -0.12)], LINE, 2, close=False)
f.dim((fx(X_CUSH), -0.055), (fx(-X_CUSH), -0.055), 0, 'cushion span %d mm (adjustable)' % round(INNER * 1000))
f.dim((fx(X_OUT), CUP_AZ), (fx(X_OUT), -CUP_AZ), -110, '%d' % round(2 * CUP_AZ * 1000), True)
f.dim((fx(X_CUSH), -CUP_AZ - .01), (fx(X_SHELL), -CUP_AZ - .01), 80, '22')
f.dim((fx(X_SHELL), -CUP_AZ - .01), (fx(X_OUT), -CUP_AZ - .01), 160, '%d' % round(CUP_D * 1000))
f.dim((fx(-X_OUT), 0), (fx(-X_OUT), BAND_TOP), 140, 'band top %d, pad face 130 above cup centres; band slides +-20' % round(BAND_TOP * 1000), True)
f.poly([(-0.004, 0), (0.004, 0)], DIM, 1, close=False); f.poly([(0, -0.004), (0, 0.004)], DIM, 1, close=False)
d.text(f.p(0.006, 0.012), 'origin', font=F3, fill=DIM)

# ---- SIDE (from the wearer's left, front to the left of the drawing)
s = View(1850, 1080, 'SIDE  (wearer\'s left, boom side)')
sy = lambda y: -y
s.poly([(sy(y), z) for y, z in ovl()], YEL, 4, fill=(60, 70, 0))
s.poly([(sy(y), z) for y, z in ovl(k=.62)], YEL, 2)
fork = [(CUP_AY + .0075, 0)] + [(sy(y), z) for y, z in [((CUP_AY + .0075) * math.cos(a), .014 + (FORK_TOP - .014) * math.sin(a)) for a in [i * math.pi / 30 for i in range(31)]]] + [(-(CUP_AY + .0075), 0)]
s.poly(fork, LINE, 3, close=False)
for yy in (-(CUP_AY + .0075), CUP_AY + .0075): s.poly([(sy(yy) + .007 * math.cos(a), .007 * math.sin(a)) for a in [i * math.pi / 12 for i in range(24)]], LINE, 2)
s.poly([(-BAND_W / 2, SLEEVE_Z[0]), (BAND_W / 2 + .002, SLEEVE_Z[0]), (BAND_W / 2 + .002, SLEEVE_Z[1]), (-BAND_W / 2 - .002, SLEEVE_Z[1])], LINE, 2)
s.poly([(-BAND_W / 2, SLEEVE_Z[1]), (-BAND_W / 2, BAND_TOP), (BAND_W / 2, BAND_TOP), (BAND_W / 2, SLEEVE_Z[1])], LINE, 2)
s.poly([(sy(y), z) for x, y, z in BOOM_PTS] + [(sy(MIC[1]), MIC[2])], LINE, 3, close=False)
s.poly([(sy(MIC[1]) + .013 * math.cos(a), MIC[2] + .0075 * math.sin(a)) for a in [i * math.pi / 16 for i in range(32)]], BLK, 3)
s.poly([(sy(KNOB_YZ[0]) + .0075 * math.cos(a), KNOB_YZ[1] + .0075 * math.sin(a)) for a in [i * math.pi / 12 for i in range(24)]], BLK, 2)
s.poly([(sy(HUB_YZ[0]) + .010 * math.cos(a), HUB_YZ[1] + .010 * math.sin(a)) for a in [i * math.pi / 12 for i in range(24)]], BLK, 2)
s.poly([(sy(CABLE_YZ[0]), CABLE_YZ[1]), (sy(CABLE_YZ[0]), -0.27)], LINE, 2, close=False)
for k in range(26): s.poly([(sy(CABLE_YZ[0]) - .006, -0.105 - k * .0038), (sy(CABLE_YZ[0]) + .006, -0.107 - k * .0038)], LINE, 1, close=False)
s.poly([(sy(CABLE_YZ[0]) - .0065, -0.236), (sy(CABLE_YZ[0]) + .0065, -0.236), (sy(CABLE_YZ[0]) + .005, -0.270), (sy(CABLE_YZ[0]) - .005, -0.270)], BLK, 2)
s.dim((sy(CUP_AY), -CUP_AZ), (sy(-CUP_AY), -CUP_AZ), 150 + 0, '%d' % round(2 * CUP_AY * 1000))
s.dim((sy(MIC[1]), MIC[2]), (sy(HUB_YZ[0]), MIC[2]), 90, 'boom ~%d mm along its curve' % round(boom_len() * 1000))
d.text(s.p(.02, -0.25), 'coiled cable + 6.35 mm jack', font=F3, fill=TXT)

# ---- TOP (from above, front down the sheet)
t = View(2950, 1000, 'TOP  (front at the bottom; wearer left on the right)')
for sx in (-1, 1):
    t.poly([(-sx * X_CUSH, -CUP_AY * .93), (-sx * X_SHELL, -CUP_AY * .95), (-sx * X_SHELL, CUP_AY * .95), (-sx * X_CUSH, CUP_AY * .93)], BLK, 3, fill=(25, 25, 28))
    prof = [(-sx * (X_SHELL + shell_u(y, 0)), y) for y in [CUP_AY * (-1 + 2 * i / 60) for i in range(61)]]
    t.poly([(-sx * X_SHELL, -CUP_AY)] + prof + [(-sx * X_SHELL, CUP_AY)], YEL, 4, fill=(60, 70, 0))
t.poly([(-X_YOKE, -BAND_W / 2), (X_YOKE, -BAND_W / 2), (X_YOKE, BAND_W / 2), (-X_YOKE, BAND_W / 2)], LINE, 3)
t.poly([(-x, -y) for x, y, z in BOOM_PTS] + [(-MIC[0], -MIC[1])], LINE, 3, close=False)
t.poly([(-MIC[0] + .0075 * math.cos(a), -MIC[1] + .013 * math.sin(a)) for a in [i * math.pi / 16 for i in range(32)]], BLK, 3)
t.dim((-X_OUT, CUP_AY), (X_OUT, CUP_AY), -170, 'overall width %d mm' % round(2 * X_OUT * 1000))
d.text(t.p(-0.16, -0.17), 'mic ~20 mm before the left mouth corner', font=F3, fill=TXT)

d.text((80, 50), 'APRON CREW RADIO HEADSET  -  ear defenders, radio, boom mic   (Airport Dynasty Pro, own design, no brand)', font=F1, fill=TXT)
notes = ['Shells: fluorescent safety yellow as the hi-vis vest (sRGB #DFFF00, EN ISO 20471 yellow), fine plastic grain, gloss 0.4.',
         'Black: headband + padded top (PU leather), yokes and pivots, cushions (PU leather), boom arm, foam windscreen, volume knob, push-to-talk, strain relief, coiled cable, jack.',
         'Joins: yoke pins in bosses on each cup (front/back), band legs slide +-20 mm in the yoke sleeves, boom hub sits in a collar on the left cup, cable in a strain relief.',
         'Parts (own pivots): Headband, YokeL/R (pin axis y), CupL/R (origin = cushion face centre), Boom (hub, axis x), VolumeKnob, PTT, Cable.',
         'Origin: midpoint between the ear-cup centres, +z up, +y = wearer\'s front, +x = wearer\'s right. Metres in the model, mm here.',
         'References viewed 12-02 (shape only, nothing copied): Wikimedia Commons "GRAS Type 45CB ... with Aviation Headset - NIOSH Acoustics Laboratory" (band, yoke, cushion);',
         '"Over the head earmuffs and other ear protection gear in German hardware store" (industrial ear-defender cups and yokes). No ramp-crew headset photo was found on Commons.']
for i, n in enumerate(notes): d.text((80, H - 330 + i * 44), n, font=F3, fill=TXT)
out = os.path.join(HERE, 'ApronHeadset-Blueprint')
im.save(out + '.png'); from reportlab.pdfgen import canvas; c = canvas.Canvas(out + '.pdf', pagesize=(W * .3, H * .3)); c.drawImage(out + '.png', 0, 0, W * .3, H * .3); c.save(); print('blueprint', out, 'boom %.3f m' % boom_len())
