# Blueprint sheets: terminal ceiling loudspeakers and CCTV dome mounts (sizes in mm). Writes Blueprints/Terminal/PA-CCTV/*.png
# #region ── Setup ──
import os, matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, Arc, Polygon, FancyBboxPatch, Wedge
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__))); OUT = os.path.join(ROOT, 'Blueprints', 'Terminal', 'PA-CCTV'); os.makedirs(OUT, exist_ok=True)
BG, LN, DIM, TX, FILL = '#0d2a4a', '#e8f1ff', '#ffd166', '#ffffff', '#1d4a78'
FS_T, FS_L, FS_D = 26, 17, 15
def sheet(title):
    f = plt.figure(figsize=(18, 11), dpi=130, facecolor=BG); f.text(0.02, 0.955, title, color=TX, fontsize=FS_T, weight='bold')
    f.text(0.98, 0.915, 'Airport Dynasty Pro  ·  sizes in mm', color=DIM, fontsize=FS_D, ha='right'); return f
def panel(f, rect, name):
    a = f.add_axes(rect, facecolor=BG); a.set_aspect('equal'); a.axis('off'); a.set_title(name, color=TX, fontsize=FS_L + 2, weight='bold', pad=12); return a
def P(a, patch): patch.set_edgecolor(LN); patch.set_linewidth(2); patch.set_facecolor(patch.get_facecolor() if patch.get_fill() else 'none'); a.add_patch(patch); return patch
def R(a, x, y, w, h, fill=True): return P(a, Rectangle((x, y), w, h, facecolor=FILL, fill=fill))
def dim(a, x1, y1, x2, y2, t, off=0, vert=False):
    if vert: x1 += off; x2 += off
    else: y1 += off; y2 += off
    a.annotate('', (x1, y1), (x2, y2), arrowprops=dict(arrowstyle='<->', color=DIM, lw=1.6))
    mx, my = (x1 + x2) / 2, (y1 + y2) / 2
    a.text(mx + (12 if vert else 0), my + (0 if vert else 10), t, color=DIM, fontsize=FS_D, ha='left' if vert else 'center', va='center' if vert else 'bottom')
def note(a, x, y, t, ha='left'): a.text(x, y, t, color=TX, fontsize=FS_L - 2, ha=ha, va='top', linespacing=1.35)
def ceiling(a, x0, x1, y, lab='ceiling'):
    a.plot([x0, x1], [y, y], color=LN, lw=3); [a.plot([x, x + 25], [y, y + 25], color=LN, lw=1) for x in range(int(x0), int(x1), 40)]
    a.text(x0, y + 35, lab, color=LN, fontsize=FS_D - 2, ha='left')
# #endregion

# #region ── Sheet 1: loudspeakers ──
f = sheet('Airport PA loudspeakers - the three kinds real terminals use')
# A flush ceiling speaker
a = panel(f, [0.02, 0.18, 0.30, 0.68], 'A  Flush ceiling speaker')
ceiling(a, -230, -105, 0, 'ceiling'); ceiling(a, 105, 230, 0, '')
P(a, Rectangle((-125, -8), 250, 8, facecolor=FILL)); P(a, Rectangle((-100, 0), 200, 110, facecolor='#163a60'))
for x in range(-110, 111, 14): a.plot([x, x], [-8, 0], color=LN, lw=0.6)
dim(a, -125, -8, 125, -8, 'Ø 250 grille', off=-45); dim(a, 100, 0, 100, 110, '110 deep', off=60, vert=True)
c = Circle((0, -330), 125, facecolor=FILL); P(a, c)
for r in range(15, 120, 15): P(a, Circle((0, -330), r, fill=False)).set_linewidth(0.6)
a.text(0, -480, 'seen from below', color=LN, fontsize=FS_D, ha='center')
note(a, -200, -520, 'Low ceilings: corridors, gates,\nshops, toilets, offices.\nMatt white, fine round perforations,\nthin 6 mm trim flush with the tiles.')
a.set_xlim(-230, 260); a.set_ylim(-720, 120)
# B pendant
a = panel(f, [0.35, 0.18, 0.30, 0.68], 'B  Pendant speaker')
ceiling(a, -200, 200, 0, 'high ceiling')
P(a, Circle((0, -12), 40, facecolor=FILL)); a.plot([0, 0], [-12, -500], color=LN, lw=2)
P(a, Polygon([(-80, -500), (80, -500), (130, -640), (130, -780), (-130, -780), (-130, -640)], facecolor=FILL))
P(a, Rectangle((-130, -800), 260, 20, facecolor='#163a60'))
dim(a, -130, -800, 130, -800, 'Ø 260', off=-70); dim(a, 130, -500, 130, -800, '300 tall', off=40, vert=True)
dim(a, -160, 0, -160, -500, '', off=0, vert=True); a.text(-175, -250, 'cable 1-6 m', color=DIM, fontsize=FS_D, ha='right', va='center')
note(a, -200, -900, 'Big halls: Grand Hall, check-in,\nbaggage claim (hung to about 6 m\nabove the floor). White or the\nroof colour, steel cable + power lead.')
a.set_xlim(-330, 260); a.set_ylim(-1080, 120)
# C column
a = panel(f, [0.68, 0.18, 0.30, 0.68], 'C  Steerable column array')
P(a, Rectangle((-200, -1000), 30, 1100, facecolor='#163a60')); a.text(-215, 120, 'wall', color=LN, fontsize=FS_D - 2)
P(a, Rectangle((-170, -380), 40, 60, facecolor=FILL))
P(a, Polygon([(-130, -100), (-40, -110), (-40, -1000), (-130, -1010)], facecolor=FILL))
for y in range(-960, -140, 85): P(a, Circle((-85, y), 26, fill=False)).set_linewidth(0.8)
dim(a, -130, -1010, -40, -1010, '90', off=-40); dim(a, -40, -110, -40, -1000, '900 tall', off=40, vert=True)
note(a, 190, -300, 'Tall glass halls where\nsound must reach far:\nsits about 4 m up, tilted\n5° down, aimed along\nthe room. Slim, white\nor dark grey.')
a.set_xlim(-260, 500); a.set_ylim(-1100, 160)
f.text(0.02, 0.07, 'Rule: every one of the ~400 sound points gets a model - A under ceilings lower than 4 m, B under higher ceilings, C on the tall glass halls\' walls and pillars.\nOutdoors (forecourt, apron, car park) a weatherproof horn speaker instead.', color=TX, fontsize=FS_L - 1)
f.savefig(os.path.join(OUT, 'Loudspeakers.png'), facecolor=BG); plt.close(f)
# #endregion

# #region ── Sheet 2: CCTV mounts ──
f = sheet('CCTV dome camera mounts - five ways the 96 domes hang')
def dome(a, x, y, s=1.0):
    P(a, Rectangle((x - 70 * s, y), 140 * s, 60 * s, facecolor=FILL)); P(a, Wedge((x, y), 75 * s, 180, 360, facecolor='#06121f'))
W = 0.19
# 1 gooseneck
a = panel(f, [0.01, 0.22, W, 0.62], '1  Wall gooseneck')
P(a, Rectangle((-60, -120), 25, 340, facecolor='#163a60')); P(a, Circle((-25, 50), 50, facecolor=FILL))
from matplotlib.path import Path; import matplotlib.patches as mp
pth = Path([(-25, 70), (150, 90), (230, 0), (230, -60)], [Path.MOVETO, Path.CURVE4, Path.CURVE4, Path.CURVE4])
a.add_patch(mp.PathPatch(pth, fill=False, edgecolor=LN, lw=14)); a.add_patch(mp.PathPatch(pth, fill=False, edgecolor=FILL, lw=10))
dome(a, 230, -120, 0.9); dim(a, -35, -230, 230, -230, '≈ 270 reach'); note(a, -60, -270, 'Main wall mount.\nCast aluminium,\ncable inside, round\nplate with 4 bolts.')
a.set_xlim(-90, 330); a.set_ylim(-520, 240)
# 2 pendant pole
a = panel(f, [0.205, 0.22, W, 0.62], '2  Ceiling pendant')
ceiling(a, -150, 150, 0); P(a, Rectangle((-55, -15), 110, 15, facecolor=FILL)); P(a, Rectangle((-20, -500), 40, 485, facecolor=FILL))
dome(a, 0, -560, 0.9); dim(a, 80, -15, 80, -500, '300-3000 tube', vert=True); note(a, -150, -680, 'High ceilings: the\ntube is cut so the\ndome sits about\n3.2 m above floor.\nØ 40 tube.')
a.set_xlim(-170, 300); a.set_ylim(-950, 80)
# 3 corner
a = panel(f, [0.40, 0.22, W, 0.62], '3  Corner mount (top view)')
P(a, Polygon([(0, 0), (300, 0), (300, 25), (25, 25), (25, 300), (0, 300)], facecolor='#163a60'))
P(a, Polygon([(25, 160), (160, 25), (200, 65), (65, 200)], facecolor=FILL))
P(a, Circle((230, 230), 75, facecolor='#06121f')); a.plot([130, 200], [130, 200], color=LN, lw=8)
note(a, 0, -40, 'Where two walls\nmeet: an angled\nplate with the\ngooseneck on it -\nsees the whole room.')
a.set_xlim(-30, 330); a.set_ylim(-330, 330)
# 4 pillar band
a = panel(f, [0.595, 0.22, W, 0.62], '4  Pillar / column band')
P(a, Rectangle((-120, -500), 240, 760, facecolor='#163a60')); a.text(0, 280, 'pillar or tree column', color=LN, fontsize=FS_D - 2, ha='center')
P(a, Rectangle((-130, 40), 260, 40, facecolor=FILL)); a.plot([130, 260], [60, 60], color=LN, lw=12); a.plot([130, 260], [60, 60], color=FILL, lw=8)
dome(a, 290, -10, 0.8); note(a, -120, -540, 'Steel band clamped\nround the column,\nshort arm, dome.\nFor the Grand Hall\'s\ntree columns.')
a.set_xlim(-150, 400); a.set_ylim(-800, 320)
# 5 flush
a = panel(f, [0.79, 0.22, W, 0.62], '5  Flush in-ceiling')
ceiling(a, -230, -95, 0, 'ceiling'); ceiling(a, 95, 230, 0, ''); P(a, Rectangle((-90, 0), 180, 120, facecolor='#163a60'))
P(a, Rectangle((-110, -8), 220, 8, facecolor=FILL)); P(a, Wedge((0, -8), 70, 180, 360, facecolor='#06121f'))
dim(a, -110, -140, 110, -140, 'Ø 220 trim'); note(a, -200, -190, 'Low ceilings: only\nthe dark bubble\nshows below the\ntile. Cleanest look\nfor corridors and\ngate areas.')
a.set_xlim(-230, 260); a.set_ylim(-520, 160)
f.text(0.02, 0.07, 'All mounts one colour: the terminal\'s matt white or light grey, with the smoked dome under it. Bubble Ø 150, housing Ø 140 (today\'s SM_JwCamDome).\nChoice per spot: 5 under ceilings lower than 4 m, 2 under higher ceilings, 1 on walls, 3 in corners, 4 on pillars and the tree columns.', color=TX, fontsize=FS_L - 1)
f.savefig(os.path.join(OUT, 'CCTV-Mounts.png'), facecolor=BG); plt.close(f)
print('ok')
# #endregion
