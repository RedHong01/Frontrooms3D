"""Forged arrow sets (game visual, 2026-12-17): the turn slices of FrontRoomsWayCueDriver's message 2.

C29 reopened. Red 2026-12-17 in 总控's chat, quoting the proposal "深层再出现"不完全可信"的箭头。老师很喜欢这一点。" then
"就这么改", and Red's own "同时不可信的箭头应该不一样". From B2 down a share of the room set's turns lead along a forged route into
a dead end; they must look different from the building's arrows so a player can learn to tell them apart, and never glow (A24:
the same paper and inks, nothing emissive).

The building's arrows (cue_flipbook.py, set A + M4 + V1) are the field chevrons turned in three 30-degree clicks and fitted, drawn
in the print's ikat layering (grey / pink / slate, and the lower one grey / cream). A forged set is the same motion and the same
paper, with the arrows drawn another way; every rail, diamond, pendant and stripe is K00's, so a forged turn changes only the
field arrows, as a true one does:
  HOLLOW (recommended)  the arrows as outlines only: the stack's outer and inner edges and its cut ends, no fill and no
                        layering (row A in slate, 16 mm; row B in grey, 12 mm, with its cream line inside). A shape
                        difference (an outline against a filled, layered arrow) that reads in a dim room and in grey scale.
  FLAT                  the arrows as one flat deep stamp, no layering: darker and louder than the building's.
Slices (the importer's 4 columns): F1..F3 +u turn 30 / 60 / 90, F4 = F3, F5..F7 -u turn 30 / 60 / 90, F8 = F7;
slice = state - 1 (+4 on -u faces). Forged sets turn only: no flow slices.

Encoding exactly as cue_flipbook.encode_slice (raw density and cream per ink at 4x, box-down, print_encode LUT; R/G, B 0).
Writes <out>/<variant>/encoded/F01..F08.png, <out>/<variant>/forged.json, <out>/<variant>/preview.png and, with --sheet <png>,
the 4 x 2 RGB sheet Unity imports as the array (FrontRoomsPrintArray's importer: Resources/Print/FR_Cue_* = the cue's tabs and
print mips).
Usage: python3 cue_forged.py [--variant HOLLOW|FLAT] [--out <dir>] [--size 2048] [--sheet <path.png>] [--preview-only]
Default out: Tools/print/ink/art_from_graphic/cue_states/forged
"""
import hashlib
import json
import math
import multiprocessing as mp
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
PRINT = os.path.abspath(os.path.join(HERE, "..", "..", ".."))
sys.path.insert(0, os.path.join(PRINT, "patterns"))
sys.path.insert(0, PRINT)
sys.path.insert(0, HERE)
import hard_edge as he          # noqa: E402
import print_tool as pt         # noqa: E402
import cue_flipbook as cf       # noqa: E402

S55 = he.S
TURNS = cf.TURNS
VARIANTS = ("HOLLOW", "FLAT")
OUTLINE = {"A": 16.0, "B": 12.0}     # outline widths, mm (vertical, as the bands' thickness is measured)
CREAM_LINE = 6.0


def xform(g, sign, tu, pts):
    """Group.shapes' turn and fit for any polygon in the group's frame."""
    a = math.radians(90.0 * tu) * sign * g.base
    s = 1.0 + (cf.FIT[g.kind] - 1.0) * tu
    ca, sa = math.cos(a), math.sin(a)
    return [(g.cx + s * ((x - g.cx) * ca - (y - g.cy) * sa), g.cy + s * ((x - g.cx) * sa + (y - g.cy) * ca)) for x, y in pts]


def stack(g):
    """The stack's top edge (left, apex, right) and its whole vertical thickness."""
    top = g.bands[0][1][:3]
    thick = sum(p[-1][1] - p[0][1] for _, p in g.bands)
    return top, thick


def strip(top, t0, t1):
    return [(x, y + t0) for x, y in top] + [(x, y + t1) for x, y in top][::-1]


def forged_group(g, variant, sign, tu):
    top, T = stack(g)
    if variant == "FLAT":
        return [("deep", xform(g, sign, tu, strip(top, 0.0, T)))]
    ol = OUTLINE[g.row]
    ink = "slate" if g.row == "A" else "grey"
    (x0, y0), _, (x1, y1) = top
    polys = [(ink, strip(top, 0.0, ol)), (ink, strip(top, T - ol, T)),
             # the cut ends: a band of the outline's width along each end, across the whole stack
             (ink, [(x0, y0), (x0 + ol, y0 - S55 * ol), (x0 + ol, y0 - S55 * ol + T), (x0, y0 + T)]),
             (ink, [(x1 - ol, y1 - S55 * ol), (x1, y1), (x1, y1 + T), (x1 - ol, y1 - S55 * ol + T)])]
    if g.row == "B":
        polys.append(("cream", strip(top, ol, ol + CREAM_LINE)))
    return [(i, xform(g, sign, tu, poly)) for i, poly in polys]


def state_pieces(variant, sign, tu):
    """cue_flipbook.state_pieces' draw order, the field arrows drawn forged (no flow: click 0)."""
    p = []
    for g in cf.FIELDS:
        p += forged_group(g, variant, sign, tu)
    p += cf.COVER
    for g in cf.MOTIFS:
        p += g.shapes(sign, tu, 0.0)
    p += cf.STRIPES
    p += cf.STATICS
    return cf.wrap(p)


def slices():
    """[(name, sign, turn)] in slice order F1..F8 (F4 = F3, F8 = F7)."""
    out = []
    for sign, tag in ((1, "pu"), (-1, "mu")):
        for i, tu in enumerate(TURNS):
            out.append((f"turn{(i + 1) * 30}_{tag}", sign, tu))
        out.append((f"turn90_{tag}_repeat", sign, 1.0))
    return [(f"F{i + 1:02d}_{n}", s, t) for i, (n, s, t) in enumerate(out)]


def encode(args):
    variant, i, (name, sign, tu), size, out = args
    lab = he.rasterise(state_pieces(variant, sign, tu), size * he.SUPER, size * he.SUPER)
    enc = he.encode_table().astype(np.float32)
    rd = he.box_down(enc[lab, 0], he.SUPER)
    rc = he.box_down(enc[lab, 1], he.SUPER)
    del lab
    ed, ec = pt.print_encode(rd, rc, pt.load_lut())
    rgba = np.stack([ed, ec, np.zeros_like(ed), np.ones_like(ed)], -1)
    path = os.path.join(out, "encoded", f"F{i + 1:02d}.png")
    Image.fromarray((np.clip(rgba, 0, 1) * 255 + .5).astype(np.uint8), "RGBA").save(path)
    return {"file": f"encoded/F{i + 1:02d}.png", "name": name, "encoded_mean": [round(float(ed.mean()), 4), round(float(ec.mean()), 4)]}


def preview(variant, out, ppm=0.4):
    PAL = np.array([he.hexc(he.PALETTE[n]) for n in he.LABELS], np.float32)
    tiles = []
    for name, sign, tu in slices()[:3] + slices()[4:7]:
        w, h = int(he.TW * ppm), int(he.TH * ppm)
        lab = he.rasterise(state_pieces(variant, sign, tu), w * he.SUPER, h * he.SUPER)
        tiles.append((name, np.tile(he.box_down(PAL[lab], he.SUPER), (1, 2, 1))))
    th, tw = tiles[0][1].shape[:2]
    sheet = Image.new("RGB", (3 * (tw + 12) + 12, 2 * (th + 40) + 12), (24, 24, 24))
    d = ImageDraw.Draw(sheet)
    font = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial Bold.ttf", 15)
    for i, (n, t) in enumerate(tiles):
        r, c = divmod(i, 3)
        x, y = 12 + c * (tw + 12), 12 + r * (th + 40)
        sheet.paste(Image.fromarray((np.clip(t, 0, 1) * 255 + .5).astype(np.uint8)), (x, y + 28))
        d.text((x, y + 4), variant + " " + n, fill=(244, 223, 59), font=font)
    sheet.save(os.path.join(out, "preview.png"))


def main(argv):
    variant = argv[argv.index("--variant") + 1] if "--variant" in argv else "HOLLOW"
    if variant not in VARIANTS:
        raise SystemExit("variant must be one of " + ", ".join(VARIANTS))
    root = argv[argv.index("--out") + 1] if "--out" in argv else os.path.join(HERE, "forged")
    size = int(argv[argv.index("--size") + 1]) if "--size" in argv else 2048
    out = os.path.join(root, variant.lower())
    os.makedirs(os.path.join(out, "encoded"), exist_ok=True)
    preview(variant, out)
    if "--preview-only" in argv:
        print("preview in", out)
        return
    sl = slices()
    with mp.get_context("fork").Pool(6) as pool:
        report = pool.map(encode, [(variant, i, s, size, out) for i, s in enumerate(sl)])
    sha = hashlib.sha1(open(pt.LUT_PATH, "rb").read()).hexdigest()
    meta = {"name": "FR_Cue_Forged_HardEdge", "variant": variant, "slices": len(sl), "sliceWidth": size, "sliceHeight": size,
            "tileMetres": list(pt.TILE_METRES), "encoded": True, "lut_sha1": sha,
            "encoding": "R/G = print_encode(raw density, raw cream); B = 0; A = 1; linear",
            "layout": {"plus": [1, 2, 3, 3], "minus": [5, 6, 7, 7], "slice": "state - 1 (+4 on -u faces); F4 = F3, F8 = F7"},
            "outline_mm": OUTLINE if variant == "HOLLOW" else None, "slicesReport": report}
    json.dump(meta, open(os.path.join(out, "forged.json"), "w"), indent=2)
    if "--sheet" in argv:
        dst = argv[argv.index("--sheet") + 1]
        cols, rows = 4, 2
        sheet = np.zeros((rows * size, cols * size, 3), np.uint8)
        for k in range(len(sl)):
            a = np.asarray(Image.open(os.path.join(out, "encoded", f"F{k + 1:02d}.png")).convert("RGBA"))
            r, c = divmod(k, cols)
            sheet[r * size:(r + 1) * size, c * size:(c + 1) * size, 0] = a[..., 0]
            sheet[r * size:(r + 1) * size, c * size:(c + 1) * size, 1] = a[..., 1]
        Image.fromarray(sheet, "RGB").save(dst, optimize=True)
        print("sheet", dst, sheet.shape)
    print(json.dumps({k: v for k, v in meta.items() if k != "slicesReport"}, indent=1))


if __name__ == "__main__":
    main(sys.argv)
