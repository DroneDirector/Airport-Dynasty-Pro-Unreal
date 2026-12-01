"""Hire-card portraits (owner 12-01): one 512x512 PNG per built person, named by face id.

Reads F:/ADP-Pictures/people/<face>_face.png (made by Tools/people_shots.sh, the game's -PeopleShots face shot, 3840x2160),
crops a square round the face and writes <out>/<face>.png at 512x512. The game reads them from
Content/Data/Portraits/<face>.png (UStaffPeople::PortraitFile, UI/HirePage.cpp); Content/Data is staged with the game as
plain files (Config/DefaultGame.ini DirectoriesToAlwaysStageAsNonUFS "Data"). A face without a picture keeps its initials.

The face shot frames the head in the middle of the picture; the crop is a square of --frac of the picture's height round
(--cx, --cy) (fractions of width and height). Check a few results before writing to Content.

  python Tools/make_portraits.py                       # all faces -> Content/Data/Portraits
  python Tools/make_portraits.py --out <dir> --only MH_044_cabin --frac 0.6 --cy 0.45
"""
import argparse
import glob
import os
import sys

from PIL import Image

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
SIZE = 512


def crop_square(im, frac, cx, cy):
    w, h = im.size
    side = max(16, int(round(min(w, h) * frac)))
    side = min(side, w, h)
    x0 = int(round(w * cx - side / 2))
    y0 = int(round(h * cy - side / 2))
    x0 = max(0, min(w - side, x0))  # (kept inside the picture)
    y0 = max(0, min(h - side, y0))
    return im.crop((x0, y0, x0 + side, y0 + side))


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--src", default="F:/ADP-Pictures/people", help="folder with <face>_face.png")
    ap.add_argument("--out", default=os.path.join(ROOT, "Content", "Data", "Portraits"))
    ap.add_argument("--only", nargs="*", default=None, help="face ids to do (default: every <face>_face.png)")
    ap.add_argument("--frac", type=float, default=0.8, help="square side as a fraction of the picture height")
    ap.add_argument("--cx", type=float, default=0.475, help="centre x as a fraction of the width")
    ap.add_argument("--cy", type=float, default=0.47, help="centre y as a fraction of the height")
    a = ap.parse_args()

    files = sorted(glob.glob(os.path.join(a.src, "*_face.png")))
    if a.only:
        want = set(a.only)
        files = [f for f in files if os.path.basename(f)[: -len("_face.png")] in want]
    if not files:
        print(f"make_portraits: no *_face.png in {a.src}" + (f" for {a.only}" if a.only else ""))
        return 1
    os.makedirs(a.out, exist_ok=True)
    done, bad = 0, []
    for f in files:
        face = os.path.basename(f)[: -len("_face.png")]
        try:
            with Image.open(f) as im:
                sq = crop_square(im.convert("RGB"), a.frac, a.cx, a.cy).resize((SIZE, SIZE), Image.LANCZOS)
            sq.save(os.path.join(a.out, face + ".png"), optimize=True)
            done += 1
        except Exception as e:  # (one bad shot does not stop the rest; listed at the end)
            bad.append(f"{face}: {e}")
    print(f"make_portraits: {done} of {len(files)} portraits {SIZE}x{SIZE} -> {a.out}")
    for b in bad:
        print("  failed", b)
    return 1 if bad else 0


if __name__ == "__main__":
    sys.exit(main())
