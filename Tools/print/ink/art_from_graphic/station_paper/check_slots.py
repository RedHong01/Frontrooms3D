"""The live date slots of a language atlas must equal the English atlas texel for texel (平面视觉): the game draws MM-DD-90 on a patch
of the English texels there (Assets/Resources/Surfaces/Textures/Prop_StationPaper_Dates.json: slots[].patch = x, y, w, h in the cell).
Usage: python -I -B check_slots.py <english atlas> <language atlas> [...]   (reads only; exit 1 when a slot differs)
Per slot: the largest difference inside the patch (must be 0) and how many texels of clear, English-equal margin lie around it."""
import json, os, site, sys
if sys.flags.isolated: sys.path.append(site.getusersitepackages())   # -I drops the user site, where Pillow and numpy live
import numpy as np
from PIL import Image

DATES = ("/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D/"
         "Assets/Resources/Surfaces/Textures/Prop_StationPaper_Dates.json")


def slots():
    d = json.load(open(DATES, encoding="utf-8"))
    return [(s["id"], s["cell"], d["grid"], d["cellPx"], s["patch"]) for s in d["slots"]]


def check(en_path, path):
    en = np.asarray(Image.open(en_path).convert("RGB"), np.int16); a = np.asarray(Image.open(path).convert("RGB"), np.int16)
    assert en.shape == a.shape == (4096, 4096, 3), (en.shape, a.shape)
    diff = np.abs(en - a).max(axis=2)
    ok = True
    for name, cell, grid, cpx, (x, y, w, h) in slots():
        x0, y0 = (cell % grid) * cpx + x, (cell // grid) * cpx + y
        inside = int(diff[y0:y0 + h, x0:x0 + w].max())
        margin = 0
        while margin < 64 and diff[max(0, y0 - margin - 1):y0 + h + margin + 1, max(0, x0 - margin - 1):x0 + w + margin + 1].max() == 0: margin += 1
        ok &= inside == 0
        print(f"  {name:14} cell {cell} patch x {x} y {y} {w} x {h}: largest difference inside {inside}; English-equal margin {margin} texels" + ("" if inside == 0 else "   <-- DIFFERS"))
    return ok


if __name__ == "__main__":
    good = True
    for p in sys.argv[2:]:
        print(p); good &= check(sys.argv[1], p)
    print("SLOTS EQUAL ENGLISH" if good else "A SLOT DIFFERS")
    sys.exit(0 if good else 1)
