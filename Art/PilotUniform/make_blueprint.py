# Blueprint sheet of the pilot uniform add-ons (black background, light text), from the outlines written by
# make_pilot_uniform.py:  python Art/PilotUniform/make_blueprint.py
import json, os
import matplotlib
matplotlib.use('Agg')
import matplotlib.pyplot as plt
from matplotlib.collections import PolyCollection

REPO = os.path.abspath(os.path.join(os.path.dirname(__file__), '..', '..'))
D = json.load(open('F:/ADP-Work/pilot-uniform/outlines.json'))
OUTD = os.path.join(REPO, 'docs', 'Blueprints', 'PilotUniform')
os.makedirs(OUTD, exist_ok=True)
FG = '#e6e6e6'; DIM = '#8fc7ff'
COL = {'Epaulette': ['#1b2233', '#d4a640', '#f2f2f2'], 'Tie': ['#0a0a0a', '#a0a0a8'], 'TieBar': ['#d4a640'], 'Wings': ['#d4a640'],
       'NameBadge': ['#111111', '#d4a640'], 'CrewID': ['#f0f0f0', '#222222']}
PANELS = [('Epaulette_L_MH_060', 'Epaulette, captain (4 bars)'), ('Epaulette_L_MH_061', 'Epaulette, first officer (3 bars)'),
          ('Tie_MH_060', 'Tie with knot (pilot 060)'), ('TieBar', 'Tie bar (scaled to tie width per pilot)'),
          ('Wings_MH_060', 'Pilot wings, generic, no logo'), ('NameBadge_MH_060', 'Name badge (name filled in by the game)'),
          ('CrewID_MH_060', 'Crew ID card on belt clip, generic')]

fig = plt.figure(figsize=(22, 15), facecolor='black')
fig.suptitle('Airport Dynasty Pro - pilot uniform add-ons (worn over the Business Casual shirt)', color=FG, fontsize=20, y=0.985)
for k, (name, title) in enumerate(PANELS):
    d = D[name]; key = name.split('_')[0]; cols = COL[key]
    for row, (ax_i, ax_j, lab) in enumerate(((0, 1, 'top'), (0, 2, 'side'))):
        ax = fig.add_subplot(4, 7, k + 1 + row * 7 + (0 if row == 0 else 0))
        ax.set_facecolor('black')
        polys = [[(p[ax_i], p[ax_j]) for p in t] for t in d['tris']]
        fc = [cols[min(m, len(cols) - 1)] for m in d['mats']]
        ax.add_collection(PolyCollection(polys, facecolors=fc, edgecolors=fc, linewidths=0.2))
        xs = [p[0] for t in polys for p in t]; ys = [p[1] for t in polys for p in t]
        x0, x1, y0, y1 = min(xs), max(xs), min(ys), max(ys)
        pad = max(x1 - x0, y1 - y0) * 0.12
        ax.set_xlim(x0 - pad, x1 + pad); ax.set_ylim(y0 - pad * 2, y1 + pad * 2); ax.set_aspect('equal')
        ax.tick_params(colors='#777777', labelsize=7)
        for s in ax.spines.values(): s.set_color('#444444')
        ax.annotate('', (x0, y0 - pad), (x1, y0 - pad), arrowprops=dict(arrowstyle='<->', color=DIM, lw=0.8))
        ax.text((x0 + x1) / 2, y0 - pad * 1.7, '%.1f cm' % (x1 - x0), color=DIM, ha='center', fontsize=8)
        ax.text(x1 + pad * 0.3, (y0 + y1) / 2, '%.1f' % (y1 - y0), color=DIM, va='center', fontsize=8, rotation=90)
        ax.set_title((title + '\n' if row == 0 else '') + lab + ' view', color=FG, fontsize=9)
notes = [
    'Units cm. Each part is built per pilot from that pilot\'s shirt scan (MH_060..075), so its underside follows the shirt 1.4 mm above it (square to the shirt);',
    'placements (location, rotation, scale, bone) per pilot in Art/PilotUniform/fit.json, measured clearances in F:/ADP-Work/pilot-uniform/fit-check.txt.',
    'Ranks: even ids captain (4 gold bars), odd ids first officer (3 bars) - the people roster has no rank field.',
    'Bones for the Unreal step: Epaulette_L clavicle_l, Epaulette_R clavicle_r; Tie, TieBar, Wings, NameBadge, CollarFill spine_05; CrewID pelvis.',
    'CollarFill: white shirt-cotton closure under the knot (the Business Casual collar is open); tucked 2.5 mm under the shirt edges.',
    'Trousers: Business Casual trousers recoloured black (pilot SecondaryColor 0.02,0.02,0.03 already set by the outfit pipeline), no mesh swap.',
    'Epaulette = shoulder loop: white 40 mm shirt-fabric strap from the shoulder seam toward the collar, 10 mm white button at the collar end;',
    '  navy slip-on slide 86 mm long, 52 mm wide at the sleeve end, 46 mm at the collar end, 4.5 mm thick, gold bars near the sleeve end.',
    'Tie = CLIP-ON (no neckband): rigid pre-formed knot 39 mm top edge -> 24 mm, 45 mm tall; teardrop dimple ~35 mm; blade to 80 mm, symmetric point;',
    '  one continuous mesh, hidden steel clip behind the knot over the collar closure; only the blade follows the shirt. Black satin (dark tie = standard).',
    'Materials: M_PU_SlideWool (navy-black), M_PU_GoldBraid, M_PU_GoldMetal, M_PU_TieSilk (black satin), M_PU_BlackEnamel, M_PU_CrewCard, M_PU_ShirtCotton.',
]
for i, t in enumerate(notes):
    fig.text(0.02, 0.43 - i * 0.022, t, color=FG, fontsize=11)
plt.subplots_adjust(left=0.03, right=0.99, top=0.92, bottom=0.03, hspace=0.45, wspace=0.3)
for ext in ('png', 'pdf'):
    fig.savefig(os.path.join(OUTD, 'PilotUniform.' + ext), facecolor='black', dpi=110)
print('blueprint written')
