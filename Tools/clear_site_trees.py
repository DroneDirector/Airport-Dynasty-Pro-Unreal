"""Clears a site's trees off the airfield after its fence changed (2026-12-05: the parallel runway, its taxiways and the
moved cargo area), without the slow re-run of Tools/make_site_trees.py: every tree inside the fence's keep-out (its
outline from Data/airfield.json, boundary.pts or the box, + 120 m, as make_site_trees.py keeps them out) is taken out of
Data/Sites/<site>/trees.bin and the 256 m cells in trees.json are rebuilt; both copied to Content/Data/Sites/<site>.
  python -I Tools/clear_site_trees.py --site chablais"""
import argparse, json, shutil
from pathlib import Path
import numpy as np
import shapely

ROOT = Path(__file__).resolve().parent.parent

def keep_out(B, margin=120.0):
    if B.get('pts'): return shapely.Polygon(B['pts']).buffer(margin, join_style=2)
    return shapely.box(B['x0'] - margin, B['y0'] - margin, B['x1'] + margin, B['y1'] + margin)

def main():
    ap = argparse.ArgumentParser(); ap.add_argument('--site', default='chablais'); a = ap.parse_args()
    F = json.loads((ROOT / 'Data' / 'airfield.json').read_text(encoding='utf-8'))
    SD = ROOT / 'Data' / 'Sites' / a.site
    G = np.fromfile(SD / 'trees.bin', np.float32).reshape(-1, 6)
    meta = json.loads((SD / 'trees.json').read_text(encoding='utf-8'))
    ko = keep_out(F['boundary']); shapely.prepare(ko)
    inside = shapely.contains_xy(ko, G[:, 0].astype(float), G[:, 1].astype(float))
    print(f'{len(G)} trees, {int(inside.sum())} inside the fence + 120 m: taken out', flush=True)
    if not inside.any(): return
    G = G[~inside]
    cx = np.floor(G[:, 0] / 256).astype(int); cy = np.floor(G[:, 1] / 256).astype(int)
    order = np.lexsort((cy, cx)); G = np.ascontiguousarray(G[order]); cx = cx[order]; cy = cy[order]
    cells = []; start = 0
    for j in range(1, len(G) + 1):
        if j == len(G) or cx[j] != cx[start] or cy[j] != cy[start]:
            cells.append([int(cx[start]), int(cy[start]), start, j - start]); start = j
    G.tofile(SD / 'trees.bin')
    meta.update({'count': int(len(G)), 'cells': cells}); meta.setdefault('stats', {})
    if isinstance(meta['stats'], dict): meta['stats']['clearedForFence'] = int(inside.sum())
    json.dump(meta, open(SD / 'trees.json', 'w'))
    cd = ROOT / 'Content' / 'Data' / 'Sites' / a.site; cd.mkdir(parents=True, exist_ok=True)
    for f in ('trees.bin', 'trees.json'): shutil.copy(SD / f, cd / f)
    print(f'wrote {len(G)} trees in {len(cells)} cells', flush=True)

if __name__ == '__main__':
    main()
