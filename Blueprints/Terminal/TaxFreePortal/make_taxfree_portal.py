# Blueprint: the tax-free shop's angled portal (an open doorway without a door, wider at the top), front, plan and section.
import matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Polygon, Rectangle
BG, FG, DIM, LIN, WALL, OPEN, SIGN = '#0d1b2e', '#e8f0ff', '#8fd3ff', '#a99cf2', '#2a3d5c', '#0d1b2e', '#ffd27a'
B0, B1, HGT, LW, PROUD, WT = 4.8, 5.6, 3.0, 0.25, 0.05, 0.20     # floor width, top width, height, lining, lining proud of wall, wall
fig = plt.figure(figsize=(22, 15), facecolor=BG)
def ax_(r, title):
    a = fig.add_axes(r, facecolor=BG); a.set_aspect('equal'); a.axis('off')
    a.set_title(title, color=FG, fontsize=22, fontweight='bold', loc='left', pad=14); return a
def dim(a, x0, y0, x1, y1, text, off=(0, 0), fs=18, rot=0):
    a.annotate('', (x0, y0), (x1, y1), arrowprops=dict(arrowstyle='<->', color=DIM, lw=2))
    a.text((x0 + x1) / 2 + off[0], (y0 + y1) / 2 + off[1], text, color=DIM, fontsize=fs, ha='center', va='center', rotation=rot,
           bbox=dict(fc=BG, ec='none', pad=2))
# ── front view ──
a = ax_([0.03, 0.30, 0.55, 0.62], 'FRONT VIEW  (from the walkway)')
a.add_patch(Rectangle((-4.4, 0), 8.8, 5.1, fc=WALL, ec=FG, lw=1.5))
h0, h1 = B0 / 2, B1 / 2
a.add_patch(Polygon([(-h1 - LW, HGT + LW), (h1 + LW, HGT + LW), (h0 + LW, 0), (-h0 - LW, 0)], fc=LIN, ec=FG, lw=1.5))
a.add_patch(Polygon([(-h1, HGT), (h1, HGT), (h0, 0), (-h0, 0)], fc=OPEN, ec=FG, lw=1.5))
a.text(0, 4.55, 'TAX FREE', color=SIGN, fontsize=34, fontweight='bold', ha='center', va='center')
a.text(0, 1.6, 'open walk-through\n(no door)', color=FG, fontsize=19, ha='center', va='center')
dim(a, -h0, -0.45, h0, -0.45, '4.80 m at the floor')
dim(a, -h1, HGT + 0.6, h1, HGT + 0.6, '5.60 m at the top  (+0.40 m each side)')
dim(a, h1 + 0.75, 0, h1 + 0.75, HGT, '3.00 m clear', rot=90)
a.annotate('lining 0.25 m', (-h1 - LW / 2, HGT + 0.12), (-4.2, 2.3), color=DIM, fontsize=16, arrowprops=dict(arrowstyle='->', color=DIM, lw=1.5))
a.plot([-4.6, 4.6], [0, 0], color=FG, lw=3); a.text(-4.5, -0.2, 'floor', color=FG, fontsize=15, va='top')
a.set_xlim(-4.8, 4.8); a.set_ylim(-1.0, 5.3)
# ── plan detail: one side of the opening, cut 1 m above the floor ──
p = ax_([0.62, 0.55, 0.36, 0.37], 'PLAN DETAIL  (one side, 1 m above floor)')
w1 = h0 + (h1 - h0) * (1 / HGT)
p.add_patch(Rectangle((w1 + LW, 0), 1.6, WT, fc=WALL, ec=FG, lw=1.5))
p.add_patch(Rectangle((w1, -PROUD), LW, WT + 2 * PROUD, fc=LIN, ec=FG, lw=1.5))
p.text(w1 - 0.55, WT / 2, 'opening', color=FG, fontsize=17, ha='center', va='center')
p.text(w1 + 1.1, 0.62, 'shop side', color=FG, fontsize=16, ha='center'); p.text(w1 + 1.1, -0.48, 'walkway side', color=FG, fontsize=16, ha='center')
dim(p, w1 + LW + 1.75, 0, w1 + LW + 1.75, WT, '', fs=13)
p.text(w1 + LW + 1.85, WT / 2, 'wall\n0.20 m', color=DIM, fontsize=15, va='center')
dim(p, w1, 0.42, w1 + LW, 0.42, '', fs=13)
p.text(w1 + LW / 2, 0.47, 'lining 0.25 m', color=DIM, fontsize=15, ha='center', va='bottom')
p.annotate('0.05 m proud\nof each face', (w1 + LW / 2, -PROUD), (w1 - 1.2, -0.52), color=DIM, fontsize=15, arrowprops=dict(arrowstyle='->', color=DIM, lw=1.5))
p.set_xlim(w1 - 1.3, w1 + 2.6); p.set_ylim(-0.75, 0.85)
# ── section through the head ──
s_ = ax_([0.62, 0.18, 0.36, 0.30], 'SECTION THROUGH THE HEAD')
s_.add_patch(Rectangle((0, HGT + LW), WT, 1.0, fc=WALL, ec=FG, lw=1.5))
s_.add_patch(Rectangle((-PROUD, HGT), WT + 2 * PROUD, LW, fc=LIN, ec=FG, lw=1.5))
s_.plot([-PROUD + 0.03, WT + PROUD - 0.03], [HGT + 0.03, HGT + 0.03], color=SIGN, lw=5)
s_.text(WT + 0.25, HGT + 0.05, 'LED strip in the soffit,\nwarm white, lights the\nentrance floor', color=SIGN, fontsize=15, va='center')
s_.text(WT + 0.25, HGT + 0.75, 'TAX FREE letters on\nthe wall above', color=FG, fontsize=15, va='center')
s_.set_xlim(-0.6, 1.9); s_.set_ylim(HGT - 0.4, HGT + 1.4)
# ── notes ──
fig.text(0.03, 0.20, 'TAX-FREE SHOP ENTRANCE: ANGLED PORTAL', color=FG, fontsize=26, fontweight='bold')
fig.text(0.03, 0.035,
         '•  4 times as wide as an ordinary room doorway; the sides lean out 0.40 m each, so it opens up as you walk in.\n'
         '•  Lining: 0.25 m wide all round, lacquered violet (the tax-free colour), standing 0.05 m proud of both wall faces.\n'
         '•  No door; the shop is closed at night by a roll-down grille hidden above the head.\n'
         '•  Every tax-free shop gets it, sized to its opening (sides lean 0.40 m, 3.00 m high): big tax free 4.8 m, walk-through tax free 8.0 m and 6.0 m, duty free 4.8 m.',
         color=FG, fontsize=17, linespacing=1.6)
fig.savefig('TaxFree-AngledPortal.png', dpi=110, facecolor=BG)
