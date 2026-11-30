# Blueprint sheets for the A320 cabin, sized from the game's FlightGear A320 (Art/A320/A320.glb) and real A320 data.
# Stations s = metres aft of the nose (s = 5.16 - Blender y of the imported glb). Writes Blueprints/Aircraft/A320-Cabin/*.png
# #region ── Setup ──
import os, json, math, matplotlib; matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.patches import Rectangle, Circle, Polygon, FancyBboxPatch, Arc, Wedge
ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, 'Blueprints', 'Aircraft', 'A320-Cabin'); os.makedirs(OUT, exist_ok=True)
BG, LN, DIM, TX, FILL, SEAT, CREW, WET = '#0d2a4a', '#e8f1ff', '#ffd166', '#ffffff', '#1d4a78', '#3f7fbf', '#b5651d', '#2a9d8f'
FS_T, FS_L, FS_D = 26, 17, 15
# #endregion

# #region ── Measured on the model (Tools/blueprint_a320_cabin.py notes) ──
R_OUT = 1.988            # fuselage outer radius at the cabin (model: 3.976 m wide; real A320 3.95 m)
ZC = 3.98                # fuselage centre height above ground
FLOOR = 3.455            # cabin floor at door 1 (door L1 sill); 3.559 at door 4 (the aircraft sits slightly nose-down)
WIN_S = [6.06, 6.597, 7.137, 7.667, 8.207, 8.745, 9.282, 9.822, 10.362, 10.902, 11.44, 11.977, 12.517, 13.057, 13.587,
         15.872, 16.427, 16.995, 17.552, 18.12, 18.677, 19.235, 19.802, 20.357, 20.925, 21.482, 22.05, 22.607, 23.165,
         23.732, 24.287, 24.855, 25.412, 25.97, 26.537, 27.095, 27.662]   # window centres (left side; right within 1 cm)
EXITS = [14.412, 15.267]  # overwing emergency exits (each with its own window)
WIN_W, WIN_H = 0.251, 0.330 # traced from the texture (Data/a320-window-cuts.json): 25 x 33 cm, centre about 1.0 m above the floor
DOOR1 = (4.51, 5.52); DOOR4 = (29.17, 30.13)
R_LINE = 1.84            # inner lining (sidewall) at the window belt: 15 cm frames + insulation + air gap
# layout
COCKPIT_WALL = 3.30; FWD_WALL = 6.15; AFT_LAVS = (28.30, 29.12); G5 = (30.20, 30.95); AFT_BULK = 31.00
LAYOUT = json.load(open(os.path.join(ROOT, 'Data', 'a320-cabin.json')))   # the one layout file the 3D cabin is built from
PITCH = LAYOUT['seat']['pitch']
ROWS = [r['s'] for r in LAYOUT['rows']]
FWD_WALL = LAYOUT['partition_fwd']['s']; COCKPIT_WALL = LAYOUT['cockpit_wall']['s']
SEAT_W, ARM, AISLE = 0.457, 0.05, 0.48
TRIPLE = 3 * SEAT_W + 4 * ARM
# #endregion

# #region ── Drawing helpers ──
def sheet(title, sub=''):
    f = plt.figure(figsize=(18, 11), dpi=130, facecolor=BG)
    f.text(0.02, 0.955, title, color=TX, fontsize=FS_T, weight='bold')
    f.text(0.98, 0.915, 'Airport Dynasty Pro  ·  A320-200  ·  metres', color=DIM, fontsize=FS_D, ha='right')
    if sub: f.text(0.02, 0.915, sub, color=TX, fontsize=FS_D)
    return f
def axes(f, rect, name=''):
    a = f.add_axes(rect, facecolor=BG); a.set_aspect('equal'); a.axis('off')
    if name: a.set_title(name, color=TX, fontsize=FS_L + 1, weight='bold', loc='left', pad=8)
    return a
def box(a, x, y, w, h, fc=FILL, lw=1.6, ec=LN, z=2):
    a.add_patch(Rectangle((x, y), w, h, facecolor=fc, edgecolor=ec, lw=lw, zorder=z))
def label(a, x, y, t, fs=FS_D, c=TX, ha='center', va='center', rot=0, w='normal'):
    a.text(x, y, t, color=c, fontsize=fs, ha=ha, va=va, rotation=rot, weight=w, zorder=9)
def dim(a, x1, y1, x2, y2, t, side=1, fs=FS_D):
    a.annotate('', (x1, y1), (x2, y2), arrowprops=dict(arrowstyle='<->', color=DIM, lw=1.5), zorder=8)
    if y1 == y2: a.text((x1 + x2) / 2, y1 + 0.07 * side, t, color=DIM, fontsize=fs, ha='center', va='bottom' if side > 0 else 'top', zorder=9)
    else: a.text(x1 + 0.06 * side, (y1 + y2) / 2, t, color=DIM, fontsize=fs, ha='left' if side > 0 else 'right', va='center', zorder=9)
def half_width_at(s):  # plan half-width of the cabin floor zone (tapers at the very aft)
    return 1.85 if s < 27.0 else 1.85 - (s - 27.0) * 0.11
# #endregion

# #region ── Plan strip ──
def plan(a, s0, s1, show_rows=True):
    # outline: outer skin and inner lining
    for y0 in (R_OUT, -R_OUT): a.plot([s0, s1], [y0, y0], color=LN, lw=2.5)
    a.plot([s0, s1], [R_LINE, R_LINE], color=LN, lw=1, ls='--'); a.plot([s0, s1], [-R_LINE, -R_LINE], color=LN, lw=1, ls='--')
    # windows (both sides) and exits
    for w in WIN_S:
        if s0 <= w <= s1:
            for sg in (1, -1): box(a, w - WIN_W / 2, sg * R_OUT - 0.06 if sg > 0 else -R_OUT - 0.02, WIN_W, 0.08, fc='#9fd3ff', lw=1)
    for e in EXITS:
        if s0 <= e <= s1:
            for sg in (1, -1):
                box(a, e - 0.25, sg * R_OUT - 0.12 if sg > 0 else -R_OUT - 0.02, 0.5, 0.14, fc='#e63946', lw=1.2)
            label(a, e, R_OUT + 0.28, 'EXIT', fs=FS_D - 2, c='#ff8c94')
    # doors
    for d0, d1, nm in ((*DOOR1, '1'), (*DOOR4, '4')):
        if d1 >= s0 and d0 <= s1:
            for sg, side in ((1, 'L'), (-1, 'R')):
                box(a, d0, sg * R_OUT - 0.14 if sg > 0 else -R_OUT - 0.02, d1 - d0, 0.16, fc='#ffd166', lw=1.2)
                label(a, (d0 + d1) / 2, sg * (R_OUT + 0.3), f'DOOR {nm}{side}', fs=FS_D - 1, c=DIM)
    # forward area
    if s0 < FWD_WALL:
        box(a, COCKPIT_WALL - 0.08, -R_LINE, 0.08, 2 * R_LINE, fc=LN)
        label(a, COCKPIT_WALL - 0.35, 0, 'COCKPIT', fs=FS_L, rot=90)
        box(a, COCKPIT_WALL, 0.45, 0.90, R_LINE - 0.45, fc=CREW); label(a, COCKPIT_WALL + 0.45, 1.15, 'G1', fs=FS_D)
        box(a, COCKPIT_WALL, -R_LINE, 0.95, R_LINE - 0.45, fc=WET); label(a, COCKPIT_WALL + 0.47, -1.15, 'LAV A', fs=FS_D)
        box(a, COCKPIT_WALL, -0.45, 0.10, 0.90, fc='#ffd166'); label(a, COCKPIT_WALL + 0.45, 0, 'door', fs=FS_D - 4, rot=90)
        box(a, 4.50, -1.10, 0.12, 0.70, fc=CREW, lw=1); label(a, 4.85, -0.75, 'JS', fs=FS_D - 3)
        box(a, FWD_WALL - 0.06, 0.30, 0.06, R_LINE - 0.30, fc=LN); box(a, FWD_WALL - 0.06, -R_LINE, 0.06, R_LINE - 0.30, fc=LN)
        label(a, 5.85, 1.35, 'bulkhead', fs=FS_D - 4, rot=90)
    # seats
    if show_rows:
        for i, rb in enumerate(ROWS):
            if not (s0 <= rb <= s1): continue
            for sg in (1, -1):
                y_in = AISLE / 2; y_out = y_in + TRIPLE
                ys = (y_in, y_out) if sg > 0 else (-y_out, -y_in)
                box(a, rb - 0.50, ys[0], 0.50, ys[1] - ys[0], fc=SEAT, lw=1.2); box(a, rb - 0.09, ys[0], 0.09, ys[1] - ys[0], fc='#2c5f94', lw=1)
                for k in range(1, 3):
                    yy = ys[0] + ARM + k * (SEAT_W + ARM) - ARM / 2
                    a.plot([rb - 0.50, rb], [yy, yy], color=LN, lw=0.8, zorder=3)
            label(a, rb - 0.25, 0, str(i + 1), fs=FS_D - 3, c=DIM)
    # aft area
    if s1 > AFT_LAVS[0]:
        box(a, AFT_LAVS[0], 0.40, AFT_LAVS[1] - AFT_LAVS[0], R_LINE - 0.45, fc=WET); label(a, (AFT_LAVS[0] + AFT_LAVS[1]) / 2, 1.1, 'LAV D', fs=FS_D)
        box(a, AFT_LAVS[0], -R_LINE + 0.05, AFT_LAVS[1] - AFT_LAVS[0], R_LINE - 0.45, fc=WET); label(a, (AFT_LAVS[0] + AFT_LAVS[1]) / 2, -1.1, 'LAV E', fs=FS_D)
        box(a, G5[0], -1.45, G5[1] - G5[0], 2.9, fc=CREW); label(a, (G5[0] + G5[1]) / 2, 0, 'GALLEY G5', fs=FS_D, rot=90)
        box(a, AFT_BULK, -1.5, 0.08, 3.0, fc=LN); label(a, AFT_BULK + 0.35, 0, 'aft pressure bulkhead', fs=FS_D - 3, rot=90)
        for yy in (0.45, -1.0): box(a, AFT_LAVS[1] - 0.12, yy, 0.12, 0.55, fc=CREW, lw=1)
        label(a, AFT_LAVS[1] + 0.35, -0.2, 'JS', fs=FS_D - 3)
    a.set_xlim(s0 - 0.2, s1 + 0.2); a.set_ylim(-2.85, 2.6)
# #endregion

# #region ── Sheet 1: plan ──
f = sheet('A320 cabin - plan', f'{len(ROWS)} rows x 6 = {len(ROWS) * 6} seats, 3-3, pitch 29 in (0.737 m), exit rows 12-13 · from Data/a320-cabin.json')
a = axes(f, [0.03, 0.50, 0.94, 0.36], 'Forward half (nose on the left)')
plan(a, 2.8, 17.2)
for x in range(3, 18): label(a, x, -2.72, f'{x}', fs=FS_D - 3, c=DIM)
a = axes(f, [0.03, 0.08, 0.94, 0.36], 'Aft half')
plan(a, 16.8, 31.3)
for x in range(17, 32): label(a, x, -2.72, f'{x}', fs=FS_D - 3, c=DIM)
f.text(0.03, 0.035, 'Blue = seats (row numbers on the aisle) · teal = toilets · brown = crew (galleys, JS = attendant jump seats) · yellow = doors · red = overwing exits · light blue = windows',
       color=TX, fontsize=FS_D)
f.savefig(os.path.join(OUT, 'A320-Cabin-1-Plan.png'), facecolor=BG); plt.close(f)
# #endregion

# #region ── Sheet 2: cross-section, seat and window details ──
f = sheet('A320 cabin - cross-section, seats and windows', 'Window holes cut exactly on the painted windows of the fuselage texture; lining 15 cm inside the skin')
a = axes(f, [0.01, 0.06, 0.42, 0.80], 'Cross-section (looking forward)')
fl = FLOOR - ZC
a.add_patch(Circle((0, 0), R_OUT, fill=False, edgecolor=LN, lw=3))
a.add_patch(Circle((0, 0), R_LINE, fill=False, edgecolor=LN, lw=1, ls='--'))
a.plot([-1.80, 1.80], [fl, fl], color=LN, lw=3)
# seats
for sg in (1, -1):
    x_in = AISLE / 2
    for k in range(3):
        x0 = sg * (x_in + ARM + k * (SEAT_W + ARM)) - (SEAT_W if sg < 0 else 0)
        box(a, x0, fl + 0.43, SEAT_W, 0.12, fc=SEAT); box(a, x0, fl + 0.55, SEAT_W, 0.62, fc=SEAT, lw=1)
        for lx in (x0 + 0.06, x0 + SEAT_W - 0.10): box(a, lx, fl, 0.04, 0.43, fc=LN, lw=0.6)
    # bins
    xb = sg * 1.05 - (0.70 if sg < 0 else 0)
    a.add_patch(Polygon([(sg * 0.98, fl + 1.62), (sg * 1.52, fl + 1.52), (sg * 1.40, fl + 2.02), (sg * 0.98, fl + 2.10)], facecolor=FILL, edgecolor=LN, lw=1.6))
    # window
    xw = R_OUT - 0.16 if sg > 0 else -R_OUT
    a.add_patch(Rectangle((xw, fl + 1.0 - WIN_H / 2), 0.16, WIN_H, facecolor='#9fd3ff', edgecolor=LN, lw=1))
a.plot([-0.98, 0.98], [fl + 2.25, fl + 2.25], color=LN, lw=2)
label(a, 0, fl + 2.37, 'ceiling', fs=FS_D - 2)
dim(a, -0.24, fl - 0.12, 0.24, fl - 0.12, 'aisle 0.48', side=-1)
dim(a, 0.0, fl, 0.0, fl + 2.25, '', side=1); label(a, 0.07, fl + 1.42, 'headroom 2.25', fs=FS_D - 1, c=DIM, ha='left')
dim(a, -R_OUT, fl - 0.75, R_OUT, fl - 0.75, f'outer {2 * R_OUT:.2f} (model)', side=-1)
dim(a, 0.29, fl - 0.12, 0.29 + TRIPLE, fl - 0.12, f'triple {TRIPLE:.2f}', side=-1)
label(a, 1.22, fl + 1.80, 'bins', fs=FS_D - 1); label(a, 0, fl - 1.15, 'cargo hold', fs=FS_D)
a.set_xlim(-2.35, 2.35); a.set_ylim(-2.4, 2.35)

a = axes(f, [0.45, 0.47, 0.53, 0.40], 'Seat rows (side view): pitch and legroom')
for i, x in enumerate([0, PITCH, 2 * PITCH]):
    box(a, x, 0.43, 0.46, 0.10, fc=SEAT); a.add_patch(Polygon([(x + 0.46, 0.43), (x + 0.56, 0.43), (x + 0.62, 1.12), (x + 0.52, 1.12)], facecolor=SEAT, edgecolor=LN, lw=1.6))
    box(a, x + 0.06, 0, 0.04, 0.43, fc=LN, lw=0.8); box(a, x + 0.40, 0, 0.04, 0.43, fc=LN, lw=0.8)
    box(a, x + 0.48, 0.70, 0.05, 0.25, fc='#163a60', lw=0.8)
a.plot([-0.2, 2.4], [0, 0], color=LN, lw=3)
dim(a, 0.52, 1.25, 0.52 + PITCH, 1.25, 'pitch 0.737 (29 in)')
label(a, 0.23, 0.30, 'seat', fs=FS_D - 3); label(a, 1.95, 1.45, 'tray table + seat pocket on each back', fs=FS_D - 2)
dim(a, -0.15, 0, -0.15, 0.48, 'cushion 0.48', side=-1, fs=FS_D - 2)
a.set_xlim(-0.8, 2.6); a.set_ylim(-0.2, 1.65)

a = axes(f, [0.45, 0.06, 0.25, 0.36], 'Window cut (section)')
box(a, 0, -0.40, 0.012, 0.80, fc=LN)                    # skin
box(a, 0.012, -0.40, 0.11, 0.80, fc='#163a60', lw=0.6)  # frame / insulation zone
box(a, 0.15, -0.40, 0.012, 0.80, fc=LN)                 # lining
a.add_patch(Rectangle((-0.002, -WIN_H / 2), 0.016, WIN_H, facecolor=BG, edgecolor=BG))
a.add_patch(Polygon([(0.012, WIN_H / 2), (0.15, 0.21), (0.15, -0.21), (0.012, -WIN_H / 2)], facecolor='#0a1f38', edgecolor=LN, lw=1.4))
for xx, nm in ((0.004, 'outer pane'), (0.03, 'inner pane'), (0.148, 'scratch pane')):
    a.plot([xx, xx], [-WIN_H / 2 + 0.01, WIN_H / 2 - 0.01], color='#9fd3ff', lw=2.5)
label(a, -0.04, 0.32, 'skin', fs=FS_D - 2, ha='right'); label(a, 0.20, 0.32, 'lining', fs=FS_D - 2, ha='left')
dim(a, 0.0, -0.48, 0.162, -0.48, '0.15', side=-1, fs=FS_D - 2)
dim(a, -0.06, -WIN_H / 2, -0.06, WIN_H / 2, '0.33', side=-1, fs=FS_D - 2)
label(a, 0.30, 0.0, 'shade\nslides up\nin the\nshroud', fs=FS_D - 3, ha='left')
a.set_xlim(-0.25, 0.55); a.set_ylim(-0.6, 0.45)

a = axes(f, [0.72, 0.06, 0.27, 0.36], 'Window (outside): traced cut + seal')
a.add_patch(FancyBboxPatch((-WIN_W / 2 + 0.06, -WIN_H / 2 + 0.06), WIN_W - 0.12, WIN_H - 0.12, boxstyle='round,pad=0.06', facecolor='#0a1f38', edgecolor='#20262d', lw=9))
a.add_patch(FancyBboxPatch((-WIN_W / 2 + 0.06, -WIN_H / 2 + 0.06), WIN_W - 0.12, WIN_H - 0.12, boxstyle='round,pad=0.06', fill=False, edgecolor='#00e5ff', lw=1.2))
a.add_patch(FancyBboxPatch((-0.15 + 0.07, -0.21 + 0.07), 0.30 - 0.14, 0.42 - 0.14, boxstyle='round,pad=0.07', fill=False, edgecolor=LN, lw=1, ls='--'))
dim(a, -WIN_W / 2, -0.28, WIN_W / 2, -0.28, '0.25', side=-1)
dim(a, 0.22, -WIN_H / 2, 0.22, WIN_H / 2, '0.33', side=1)
label(a, 0, 0.30, 'cyan: cut line from the paint · dark: 10 mm seal\ndashed: inner shroud 0.30 x 0.42', fs=FS_D - 4)
a.set_xlim(-0.40, 0.45); a.set_ylim(-0.42, 0.38)
f.savefig(os.path.join(OUT, 'A320-Cabin-2-Section.png'), facecolor=BG); plt.close(f)
# #endregion

# #region ── Sheet 3: crew areas and modules ──
f = sheet('A320 cabin - crew areas and the modules', 'Every part is its own module, placed from Data/a320-cabin.json - change one without touching the aircraft')
a = axes(f, [0.02, 0.50, 0.46, 0.36], 'Forward: cockpit door, galley G1 (left), LAV A (right), door 1')
plan(a, 2.9, 7.6)
a = axes(f, [0.52, 0.50, 0.46, 0.36], 'Aft: LAV D / E, door 4, galley G5')
plan(a, 26.6, 31.3)
mods = [
    ('Fuselage window cuts', 'the 37 + 37 windows and 4 exit windows cut through the FlightGear skin exactly on the texture\'s painted windows, rounded'),
    ('Sidewall bay (per window)', 'lining panel with the window shroud, pane, pull-down shade; outer skin 0.15 m away'),
    ('Seat triple L / R', 'Airbus-style economy triple, same quality as the coach seats: cushions, belts, tray, pocket, armrests'),
    ('Exit-row triple', 'no recline, armrest table, placard'),
    ('Overhead bin (1.5 m)', 'bin door with handle, PSU underneath: reading lights, call button, signs, air vents, oxygen door'),
    ('Ceiling and lighting', 'curved ceiling panels, mood-light strips, emergency floor path'),
    ('Floor', 'carpet in the aisle and rows, seat tracks, galley / lav floor mats'),
    ('Galley G1 / G5', 'trolleys, ovens, coffee makers, stowage, worktop, curtain'),
    ('Lavatory A / D / E', 'toilet, basin, mirror, door with lock sign'),
    ('Attendant station', 'fold-down jump seats with harness, handset, attendant panel'),
    ('Doors and exits (inner)', 'door liners, assist handles, slide bustle, exit hatch liners'),
    ('Cockpit wall and door', 'secure door, bulkhead, magazine rack'),
]
y = 0.425
for nm, t in mods:
    f.text(0.03, y, nm, color=DIM, fontsize=FS_D, weight='bold'); f.text(0.24, y, t, color=TX, fontsize=FS_D); y -= 0.031
f.savefig(os.path.join(OUT, 'A320-Cabin-3-Crew-and-Modules.png'), facecolor=BG); plt.close(f)
print(len(ROWS), 'rows', ROWS[:3], ROWS[-2:])
# #endregion

# #region ── Sheet 4: window cuts traced from the texture ──
import glob
import numpy as np
from PIL import Image
from shapely.geometry import Polygon as SPoly
from matplotlib.path import Path
import matplotlib.patches as mpatches
SRC = os.path.join(OUT, 'src'); CUTS = json.load(open(os.path.join(ROOT, 'Data', 'a320-window-cuts.json')))['windows']
SEAL = 0.010
f = sheet('A320 cabin - window cuts traced from the paint', 'Each hole follows its own painted window (half-tone edge); a 10 mm dark seal ring covers the cut edge')
pats = sorted(glob.glob(os.path.join(SRC, 'patch_*.json')))
titles = {'L_6.60': 'Left, first window (s 6.60)', 'L_24.85': 'Left, aft (s 24.85)', 'R_24.86': 'Right, aft (s 24.86)'}
for k, pj in enumerate(pats):
    P = json.load(open(pj)); key = os.path.basename(pj)[6:-5]
    a = axes(f, [0.02 + k * 0.33, 0.40, 0.30, 0.44], titles.get(key, key))
    im = Image.open(pj[:-5] + '.png')
    a.imshow(im, extent=(5.16 - P['y0'], 5.16 - P['y1'], P['z0'], P['z1']), zorder=1)
    ol = [(5.16 - y, z) for y, z in P['outline']]
    poly = SPoly(ol).buffer(0)
    ring = poly.buffer(SEAL / 2).difference(poly.buffer(-SEAL / 2))
    for g in getattr(ring, 'geoms', [ring]):
        a.add_patch(Polygon(list(g.exterior.coords), closed=True, facecolor='#20262d', edgecolor='none', alpha=0.85, zorder=3))
        for hole in g.interiors: a.add_patch(Polygon(list(hole.coords), closed=True, facecolor='#9fd3ff', edgecolor='none', alpha=0.25, zorder=4))
    xs, zs = zip(*ol); a.plot(list(xs) + [xs[0]], list(zs) + [zs[0]], color='#00e5ff', lw=1.6, zorder=5)
    a.set_xlim(5.16 - P['y0'], 5.16 - P['y1']); a.set_ylim(P['z0'], P['z1']); a.axis('on')
    a.tick_params(colors=BG, length=0); [sp.set_color(LN) for sp in a.spines.values()]
    note = 'the texture paints this one only in part -\nthe hole takes the full real shape' if P['fixed'] else f"traced {max(xs) - min(xs):.3f} x {max(zs) - min(zs):.3f} m"
    f.text(0.02 + k * 0.33, 0.355, note, color=DIM if P['fixed'] else TX, fontsize=FS_D, va='top')
# whole-fuselage strip: every traced outline
a = axes(f, [0.03, 0.06, 0.94, 0.22], f'All {len(CUTS)} cuts (top: left side, bottom: right side; stations in metres)')
for w in CUTS:
    dz = 0.55 if w['side'] == 'L' else -0.55
    ol = [(5.16 - y, z - 4.5 + dz) for y, z in w['outline']]
    a.add_patch(Polygon(ol, closed=True, facecolor='#9fd3ff' if not w.get('from') else '#ffd166', edgecolor=LN, lw=0.8))
for d0, d1, nm in ((*DOOR1, '1'), (*DOOR4, '4')):
    for dz in (0.55, -0.55): box(a, d0, dz - 0.35, d1 - d0, 0.70, fc='none', ec=DIM, lw=1.2)
for x in range(4, 32, 2): label(a, x, -1.15, str(x), fs=FS_D - 3, c=DIM)
label(a, 3.6, 0.55, 'L', fs=FS_L, c=DIM); label(a, 3.6, -0.55, 'R', fs=FS_L, c=DIM)
label(a, 23.0, 1.20, 'yellow: full shape taken from the left side', fs=FS_D - 2, c=DIM)
a.set_xlim(3.3, 31.0); a.set_ylim(-1.3, 1.4)
f.savefig(os.path.join(OUT, 'A320-Cabin-4-Window-Cuts.png'), facecolor=BG); plt.close(f)
# #endregion

# #region ── Sheet 5: the seat ──
def smooth(a, pts, fc=SEAT, ec=LN, lw=1.8, z=3, tension=0.5):
    """Closed smooth outline through the anchor points (Catmull-Rom turned into cubic Beziers)."""
    n = len(pts); P = [np.array(p, float) for p in pts]; V = [tuple(P[0])]; C = [Path.MOVETO]
    for i in range(n):
        p0, p1, p2, p3 = P[i - 1], P[i], P[(i + 1) % n], P[(i + 2) % n]
        c1 = p1 + (p2 - p0) * tension / 3; c2 = p2 - (p3 - p1) * tension / 3
        V += [tuple(c1), tuple(c2), tuple(p2)]; C += [Path.CURVE4] * 3
    V.append(V[0]); C.append(Path.CLOSEPOLY)
    a.add_patch(mpatches.PathPatch(Path(V, C), facecolor=fc, edgecolor=ec, lw=lw, zorder=z))
def seat_side(a, x0, ghost=False):
    fc = '#21466e' if ghost else SEAT; fc2 = '#173556' if ghost else '#2c5f94'; lw = 1.0 if ghost else 1.8
    X = lambda p: [(x0 + x, y) for x, y in p]
    # legs, track fittings, beams, baggage bar
    for p in ([(0.10, 0.0), (0.135, 0.0), (0.175, 0.30), (0.140, 0.30)], [(0.53, 0.0), (0.565, 0.0), (0.485, 0.30), (0.450, 0.30)]):
        a.add_patch(Polygon(X(p), facecolor='#9aa7b4', edgecolor=LN, lw=lw * 0.6, zorder=2))
    for xx in (0.085, 0.515): box(a, x0 + xx, -0.015, 0.07, 0.03, fc='#6b7785', lw=0.8)
    for xx in (0.16, 0.465): a.add_patch(Circle((x0 + xx, 0.32), 0.024, facecolor='#c9d3dc', edgecolor=LN, lw=lw * 0.6, zorder=4))
    a.add_patch(Circle((x0 + 0.115, 0.11), 0.012, facecolor='#c9d3dc', edgecolor=LN, lw=0.6, zorder=4))
    # pan frame + life-vest pouch
    a.add_patch(FancyBboxPatch((x0 + 0.13, 0.335), 0.23, 0.05, boxstyle='round,pad=0.008', facecolor='#e6a23c' if not ghost else '#5c4a2a', edgecolor=LN, lw=0.8, zorder=3))
    # seat cushion: front roll, slight dish, rear joint
    smooth(a, X([(0.0, 0.41), (0.0, 0.465), (0.06, 0.485), (0.20, 0.482), (0.33, 0.462), (0.45, 0.455), (0.475, 0.425), (0.44, 0.395), (0.20, 0.392), (0.04, 0.395)]), fc=fc, lw=lw)
    # backrest: thin shell, lumbar bulge, headrest
    smooth(a, X([(0.455, 0.43), (0.438, 0.62), (0.445, 0.78), (0.47, 0.95), (0.495, 1.08), (0.52, 1.13), (0.565, 1.14), (0.58, 1.10), (0.568, 0.95), (0.552, 0.70), (0.535, 0.47), (0.50, 0.405)]), fc=fc, lw=lw)
    smooth(a, X([(0.488, 0.97), (0.497, 1.06), (0.52, 1.118), (0.553, 1.122), (0.562, 1.06), (0.548, 0.975), (0.515, 0.955)]), fc=fc2, lw=lw * 0.7, z=4)
    # tray table and pocket on the back of the shell
    a.add_patch(Polygon(X([(0.565, 0.72), (0.575, 0.98), (0.585, 0.98), (0.575, 0.72)]), facecolor='#cfd8e3', edgecolor=LN, lw=0.6, zorder=5))
    a.add_patch(Polygon(X([(0.545, 0.46), (0.556, 0.64), (0.572, 0.64), (0.56, 0.46)]), facecolor='#0f2238', edgecolor=LN, lw=0.6, zorder=5))
    # armrest on its pivot, with the recline button
    smooth(a, X([(0.10, 0.632), (0.13, 0.662), (0.30, 0.667), (0.45, 0.665), (0.478, 0.64), (0.455, 0.612), (0.30, 0.610), (0.13, 0.612)]), fc=fc2, lw=lw * 0.8, z=6)
    a.add_patch(Circle((x0 + 0.455, 0.635), 0.016, facecolor='#c9d3dc', edgecolor=LN, lw=0.6, zorder=7))
    a.add_patch(Polygon(X([(0.445, 0.625), (0.455, 0.33), (0.478, 0.33), (0.468, 0.625)]), facecolor='#9aa7b4', edgecolor=LN, lw=0.6, zorder=5))
    if not ghost:
        box(a, x0 + 0.36, 0.665, 0.03, 0.008, fc='#ffd166', lw=0.4, z=8)
        a.plot([x0 + 0.46, x0 + 0.24], [0.45, 0.50], color='#5f6b78', lw=4, zorder=6, solid_capstyle='round')
        box(a, x0 + 0.21, 0.49, 0.05, 0.025, fc='#c9d3dc', lw=0.6, z=7)

f = sheet('A320 cabin - the economy seat (Airbus-style slimline triple)', 'Curved cushions and shell; every part joins the next - nothing floating')
a = axes(f, [0.02, 0.10, 0.50, 0.76], 'Side view (two rows at 29 in pitch)')
seat_side(a, PITCH, ghost=True); seat_side(a, 0.0)
a.plot([-0.25, PITCH + 0.75], [0, 0], color=LN, lw=3)
callouts = [((0.53, 1.11), 'headrest'), ((0.565, 0.85), 'tray table'), ((0.30, 0.66), 'armrest + recline button'), ((0.56, 0.55), 'seat pocket'),
            ((0.25, 0.505), 'belt + buckle'), ((0.25, 0.36), 'life vest'), ((0.465, 0.32), 'beam tubes'), ((0.12, 0.015), 'track fittings')]
for i, ((x, y), t) in enumerate(callouts):
    ty = 1.30 - i * 0.165
    a.annotate(t, (x, y), (-0.95, ty), color=TX, fontsize=FS_D - 1, ha='left', va='center', arrowprops=dict(arrowstyle='-', color=DIM, lw=0.9), zorder=9)
dim(a, PITCH + 0.70, 0, PITCH + 0.70, 1.14, '1.14', side=1)
dim(a, PITCH + 0.70, 0, PITCH + 0.70, 0.48, '', side=1); label(a, PITCH + 0.76, 0.30, 'cushion 0.45-0.48', fs=FS_D - 2, c=DIM, ha='left')
dim(a, 0.02, -0.12, 0.02 + PITCH, -0.12, 'pitch 0.737', side=-1)
a.set_xlim(-1.0, PITCH + 1.35); a.set_ylim(-0.30, 1.45)

a = axes(f, [0.55, 0.47, 0.43, 0.40], 'Front view (left-hand triple, window on the left)')
for k in range(3):
    xs = ARM + k * (SEAT_W + ARM)
    a.add_patch(FancyBboxPatch((xs + 0.03, 0.50), SEAT_W - 0.06, 0.58, boxstyle='round,pad=0.03,rounding_size=0.06', facecolor=SEAT, edgecolor=LN, lw=1.6, zorder=3))
    a.add_patch(FancyBboxPatch((xs + 0.08, 0.95), SEAT_W - 0.16, 0.14, boxstyle='round,pad=0.02,rounding_size=0.04', facecolor='#2c5f94', edgecolor=LN, lw=1.2, zorder=4))
    a.add_patch(FancyBboxPatch((xs + 0.01, 0.40), SEAT_W - 0.02, 0.08, boxstyle='round,pad=0.01,rounding_size=0.03', facecolor=SEAT, edgecolor=LN, lw=1.4, zorder=5))
    box(a, xs + 0.08, 0.34, SEAT_W - 0.16, 0.05, fc='#e6a23c', lw=0.8)
for k in range(4):
    xa = k * (SEAT_W + ARM)
    a.add_patch(FancyBboxPatch((xa, 0.38), ARM, 0.28, boxstyle='round,pad=0.005,rounding_size=0.02', facecolor='#2c5f94', edgecolor=LN, lw=1.2, zorder=6))
box(a, 0.02, 0.30, TRIPLE - 0.04, 0.045, fc='#c9d3dc', lw=0.8)
for lx in (0.30, 1.22):
    a.add_patch(Polygon([(lx, 0), (lx + 0.04, 0), (lx + 0.04, 0.30), (lx, 0.30)], facecolor='#9aa7b4', edgecolor=LN, lw=0.8, zorder=2))
    box(a, lx - 0.02, -0.015, 0.08, 0.03, fc='#6b7785', lw=0.8)
a.plot([-0.1, TRIPLE + 0.1], [0, 0], color=LN, lw=3)
dim(a, 0, -0.12, TRIPLE, -0.12, f'{TRIPLE:.2f} triple', side=-1)
dim(a, ARM, 1.22, ARM + SEAT_W, 1.22, '0.457 (18 in)', side=1)
label(a, TRIPLE + 0.05, 0.52, 'aisle armrest\nlifts', fs=FS_D - 2, ha='left')
a.set_xlim(-0.15, TRIPLE + 0.55); a.set_ylim(-0.30, 1.45)

y = 0.40
for t in ['Build (Blender, to the vehicle quality standard):',
          '· smooth curved cushions and shell, bevelled edges, no hard boxes',
          '· fabric/leather cover with seams and piping, headrest cover,\n  plastic shell, aluminium legs and tubes',
          '· legs on the tracks, tubes through the legs, backs and armrests\n  on pivots: gap and floating-part checks must read 0',
          '· coach-seat quality; one triple module, mirrored for the right',
          '· exit-row triple: no recline; row 1: tray in the armrest']:
    f.text(0.55, y, t, color=DIM if t.startswith('Build') else TX, fontsize=FS_D, weight='bold' if t.startswith('Build') else 'normal'); y -= 0.065
f.savefig(os.path.join(OUT, 'A320-Cabin-5-Seat.png'), facecolor=BG); plt.close(f)
# #endregion
