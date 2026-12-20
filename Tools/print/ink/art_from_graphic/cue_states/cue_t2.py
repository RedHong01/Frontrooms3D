"""T2 glyph array for the chase arrows (game visual, 2026-12-19; for the graphic line's cue_states folder).

Red 2026-12-19 18:24:13 in 关卡设计 · 第一间房与追逐信号, after the T0 film and the ask "追逐时的箭头：保持 T0，还是做 T1 或 T2？":
「做 T2」. Documentation/Course/CHASE_SIGNALS_RESEARCH.md 2.2 T2: every arrow turns continuously about its own centre in
FrontRooms/Surface, with springs and a smooth jitter (the map's driver writes the turn as _FR_WayTurn).

The shader draws each arrow group of set A + M4 + V1 (cue_flipbook.py, read only: its groups, fit, rows and draw order) at any
turn, so it needs the groups apart from the tile instead of pre-turned tiles:
  T0  the tile without its field and motif arrows: stripes, diamonds and pendants over ground (the rail cover is ground).
      R/G ink as the print; B = field-arrow mask (the field windows, where the arrows show between the rails);
      A = motif-arrow mask (the motif band minus the diamonds and pendants, which sit on top of the motif arrows).
  T1  the upper field stack (grey / pink / slate) alone over ground, centred in a FIELD_BOX mm box; A = its coverage.
  T2  the lower field stack (grey / cream), the same way.
  T3  one motif arrow (grey / pink / slate, pointing down), centred in a MOTIF_BOX mm box; A = its coverage.
  T4  the upper field stack as a forged set draws it (cue_forged.py HOLLOW: the outline only), over ground, A = coverage.
  T5  the lower field stack, forged (HOLLOW), the same way. A forged set's motif arrows are the true ones (T3).
Red 2026-12-19 20:3x in the T2 shader chat, on today's T0 cross-fade: 「这几帧是不行的，我希望它的变化是没有这种模糊帧的」. So
forged sets turn on T2 as well: the same springs, no cross-fade, their hollow look still the tell.
Glyphs are drawn at the turn-0 pose (the print's), in the print's y-down mm; the shader turns them by a = 90 deg x turn
(x sign x base: field +1, motif -1, as Group.shapes) and scales them by 1 + (FIT - 1) x saturate(turn / (1 - 12/90)).

Encoding exactly as cue_flipbook.encode_slice (raw density and cream per ink at 4x, box-down, print_encode LUT); masks and
coverage are the 4x box-down of the same rasterisation. The importer's print mips (FrontRoomsPrintMips: R by the cream-weighted
rule, G, B and A boxed) make every level compose like the print's.
The shader reads set A's groups, fit, rows and draw order through this array and its own constants (FrontRooms/Surface FR_T2_*):
regenerate the array (and check those constants) whenever cue_flipbook.py, cue_forged.py, hard_edge.py, print_tool.py or the LUT
change; t2.json
records the sha1 of each so a stale array shows at once.
Writes <out>/encoded/T0..T5.png (RGBA), <out>/t2.json, <out>/preview.png and, with --sheet <png>, the 6 x 1 RGBA sheet Unity
imports as the array (FrontRoomsPrintArray's importer: Resources/Print/FR_Cue_T2_* = the cue's tabs, kept RGBA: BC7 on desktop).
Usage: python3 cue_t2.py [--out <dir>] [--size 2048] [--sheet <path.png>] [--preview-only]
Default out: Tools/print/ink/art_from_graphic/cue_states/t2
"""
import hashlib
import json
import os
import sys

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = os.path.dirname(os.path.abspath(__file__))
CUE_STATES = os.environ.get("CUE_STATES", HERE)
PRINT = os.path.abspath(os.path.join(CUE_STATES, "..", "..", ".."))
sys.path.insert(0, os.path.join(PRINT, "patterns"))
sys.path.insert(0, PRINT)
sys.path.insert(0, CUE_STATES)
import hard_edge as he          # noqa: E402
import print_tool as pt         # noqa: E402
import cue_flipbook as cf       # noqa: E402
import cue_forged as cfo        # noqa: E402

TW, TH, UNIT, SS = he.TW, he.TH, he.UNIT, he.SUPER
FIELD_BOX = 400.0              # mm; the upper stack is 206.7 x 297.6, the lower 206.7 x 237.6
MOTIF_BOX = 200.0              # mm; the motif arrow is 49.8 x 183.6
FIT_TURN = 1.0 - 12.0 / 90.0   # the shader's scale reaches FIT here: the +-12 deg jitter and any overshoot turn the angle only
GROUPS = (("FIELD_A", cf.FIELDS[0], FIELD_BOX), ("FIELD_B", cf.FIELDS[1], FIELD_BOX), ("MOTIF", cf.MOTIFS[0], MOTIF_BOX))
FORGED = (("FORGED_A", cf.FIELDS[0], FIELD_BOX), ("FORGED_B", cf.FIELDS[1], FIELD_BOX))


def encode(lab):
    enc = he.encode_table().astype(np.float32)
    rd = he.box_down(enc[lab, 0], SS)
    rc = he.box_down(enc[lab, 1], SS)
    ed, ec = pt.print_encode(rd, rc, pt.load_lut())
    return ed, ec


def in_box(pieces, x0, y0, box, px):
    """he.rasterise over a box x 'box' mm window at (x0, y0), y down, px x px samples."""
    return he.rasterise([(ink, [((x - x0) * TW / box, (y - y0) * TH / box) for x, y in p]) for ink, p in pieces], px, px)


def full_height(x0, x1, ink="cream"):
    return [(ink, [(x0 + u * UNIT, -1.0), (x1 + u * UNIT, -1.0), (x1 + u * UNIT, TH + 1.0), (x0 + u * UNIT, TH + 1.0)]) for u in (-1, 0, 1, 2)]


def slice_bg(size):
    lab = he.rasterise(cf.wrap(list(cf.STRIPES) + list(cf.STATICS)), size * SS, size * SS)
    ed, ec = encode(lab)
    del lab
    field = he.box_down((he.rasterise(full_height(he.FIELD_X0, he.FIELD_X1), size * SS, size * SS) > 0).astype(np.float32), SS)
    statics = [("ground", p) for _, p in cf.wrap(list(cf.STATICS))]
    lab = he.rasterise(full_height(he.BAND_X0, he.BAND_X1) + statics, size * SS, size * SS)
    motif = he.box_down((lab > 0).astype(np.float32), SS)
    return np.stack([ed, ec, field, motif], -1)


def slice_glyph(g, box, size, pieces=None):
    lab = in_box(list(g.bands) if pieces is None else pieces, g.cx - box / 2, g.cy - box / 2, box, size * SS)
    ed, ec = encode(lab)
    cov = he.box_down((lab > 0).astype(np.float32), SS)
    return np.stack([ed, ec, np.zeros_like(cov), cov], -1)


def to8(a):
    return (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)


def preview(out, slices):
    """The six slices, R/G as the reference palette would not show the masks: R, G, B, A side by side, 256 px each. Each channel
    is reduced on its own (an RGBA resize premultiplies by A, which blanked T0's B where its A, the motif mask, is 0)."""
    rows = []
    for a in slices:
        chans = [np.asarray(Image.fromarray(to8(a[..., c]), "L").resize((256, 256), Image.BOX)) for c in range(4)]
        rows.append(np.concatenate([np.stack([ch] * 3, -1) for ch in chans], 1))
    sheet = Image.fromarray(np.concatenate(rows, 0))
    d = ImageDraw.Draw(sheet)
    font = ImageFont.truetype("/System/Library/Fonts/Supplemental/Arial Bold.ttf", 13)
    for r, name in enumerate(("T0 BG", "T1 FIELD_A", "T2 FIELD_B", "T3 MOTIF", "T4 FORGED_A", "T5 FORGED_B")):
        for c, ch in enumerate("RGBA"):
            d.text((c * 256 + 6, r * 256 + 4), name + " " + ch, fill=(244, 223, 59), font=font)
    sheet.save(os.path.join(out, "preview.png"))


def main(argv):
    out = argv[argv.index("--out") + 1] if "--out" in argv else os.path.join(CUE_STATES, "t2")
    size = int(argv[argv.index("--size") + 1]) if "--size" in argv else 2048
    os.makedirs(os.path.join(out, "encoded"), exist_ok=True)
    slices = [slice_bg(size)] + [slice_glyph(g, box, size) for _, g, box in GROUPS]
    # the forged stacks at the print's pose (turn 0: cue_forged's xform is the identity there)
    slices += [slice_glyph(g, box, size, cfo.forged_group(g, "HOLLOW", 1, 0.0)) for _, g, box in FORGED]
    preview(out, slices)
    if "--preview-only" in argv:
        print("preview in", out)
        return
    report = []
    for k, a in enumerate(slices):
        path = os.path.join(out, "encoded", "T%d.png" % k)
        Image.fromarray(to8(a), "RGBA").save(path, optimize=True)
        report.append({"file": "encoded/T%d.png" % k, "mean": [round(float(a[..., c].mean()), 4) for c in range(4)],
                       "sha1": hashlib.sha1(open(path, "rb").read()).hexdigest()})
    g0 = he.encode_table()[0]
    gd, gc = pt.print_encode(np.array([g0[0]]), np.array([g0[1]]), pt.load_lut())
    def sha(path):
        return hashlib.sha1(open(path, "rb").read()).hexdigest()
    meta = {"name": "FR_Cue_T2_HardEdge", "slices": 6, "sliceWidth": size, "sliceHeight": size, "tileMetres": list(pt.TILE_METRES),
            "encoded": True, "lut_sha1": sha(pt.LUT_PATH),
            "source_sha1": {"cue_flipbook.py": sha(cf.__file__), "cue_forged.py": sha(cfo.__file__), "hard_edge.py": sha(he.__file__),
                            "print_tool.py": sha(pt.__file__)},
            "encoding": "R/G = print_encode(raw density, raw cream); T0: B field-arrow mask, A motif-arrow mask; T1..T5: B 0, A coverage; linear",
            "set": "A + M4 + V1 (cue_flipbook.py)", "fit": {k: round(v, 4) for k, v in cf.FIT.items()}, "fitTurn": round(FIT_TURN, 6),
            "fieldBox_mm": FIELD_BOX, "motifBox_mm": MOTIF_BOX,
            "groups_mm": {n: [round(g.cx, 4), round(g.cy, 4)] for n, g, _ in GROUPS + FORGED}, "forged": "HOLLOW (cue_forged.py)",
            "lattice_mm": {"unit": UNIT, "drop": he.UNIT2_DROP, "motifPeriod": he.PERIOD, "rowA": list(cf.ROW_A), "rowB": list(cf.ROW_B)},
            "groundEncoded": [float(gd[0]), float(gc[0])], "groundEncoded8": [int(round(float(gd[0]) * 255)), int(round(float(gc[0]) * 255))],
            "slicesReport": report}
    json.dump(meta, open(os.path.join(out, "t2.json"), "w"), indent=2)
    if "--sheet" in argv:
        dst = argv[argv.index("--sheet") + 1]
        sheet = np.concatenate([np.asarray(Image.open(os.path.join(out, "encoded", "T%d.png" % k)).convert("RGBA")) for k in range(6)], 1)
        Image.fromarray(sheet, "RGBA").save(dst, optimize=True)
        print("sheet", dst, sheet.shape)
    print(json.dumps({k: v for k, v in meta.items() if k != "slicesReport"}, indent=1))


if __name__ == "__main__":
    main(sys.argv)
