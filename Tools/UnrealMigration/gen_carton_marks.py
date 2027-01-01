#!/usr/bin/env python3
"""What people wrote on the records boxes, for the Unreal build only: Carton_Marks_M.png, 2048^2, one value.

Block capitals by felt marker and by pen, drawn here stroke by stroke with a hand that is never twice the same, and two things from
the fonts the game already owns: the small captions of the printed form and the lines of a typed sticker. The value is the distance to
the edge of the ink, half at the edge, one step of 255 is RANGE / 127.5 metres, so letters stay sharp from close by and melt into the
board from afar. FrontRoomsCartonShader.h knows the same cells.

Plain office words only. Nothing here may read like a hint: no arrows, no exits, no names.

Run (numpy + Pillow, no downloads, the same result every time):
  python Tools/UnrealMigration/gen_carton_marks.py [--fonts Assets/Fonts/Period1990] [--out Migration/Unreal/SourceArt]
"""
import argparse
import math
import random
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
TEXTURES = Path("Assets/Resources/Surfaces/Textures")
SIZE, SCALE, RANGE = 2048, 2048 / .72, .0028        # texels, texels a metre, metres from the edge that the value can hold

# Strokes in units of a capital's height; "~" in front: a round one.
GLYPHS = {
    "A": (.72, [[(0, 0), (.36, 1)], [(.34, 1), (.72, 0)], [(.12, .36), (.6, .36)]]),
    "B": (.62, [[(.02, 0), (.02, 1)], ["~", (0, .98), (.38, .97), (.52, .78), (.36, .55), (.04, .52)], ["~", (.04, .52), (.46, .5), (.62, .26), (.42, .02), (0, .02)]]),
    "C": (.64, [["~", (.62, .82), (.42, 1), (.14, .86), (0, .5), (.14, .12), (.42, 0), (.64, .16)]]),
    "D": (.64, [[(.02, 0), (.02, 1)], ["~", (0, .99), (.36, .95), (.62, .68), (.6, .3), (.34, .03), (0, .01)]]),
    "E": (.54, [[(.02, 1), (.02, 0), (.54, 0)], [(.02, .98), (.54, 1)], [(.02, .52), (.44, .53)]]),
    "F": (.52, [[(.02, 1), (.02, 0)], [(0, .98), (.54, 1)], [(.02, .52), (.42, .53)]]),
    "G": (.68, [["~", (.64, .84), (.42, 1), (.14, .87), (0, .5), (.14, .12), (.42, 0), (.66, .14)], [(.66, .12), (.66, .44), (.4, .44)]]),
    "H": (.58, [[(0, 1), (0, 0)], [(.58, 1), (.58, 0)], [(0, .5), (.58, .52)]]),
    "I": (.16, [[(.08, 1), (.08, 0)]]),
    "J": (.44, [["~", (.44, 1), (.44, .28), (.32, .02), (.12, .04), (0, .24)]]),
    "K": (.58, [[(0, 1), (0, 0)], [(.54, 1), (.02, .42)], [(.16, .56), (.58, 0)]]),
    "L": (.5, [[(0, 1), (0, 0), (.5, .01)]]),
    "M": (.74, [[(0, 0), (.06, 1), (.36, .3), (.66, 1), (.74, 0)]]),
    "N": (.58, [[(0, 0), (0, 1), (.58, 0), (.58, 1)]]),
    "O": (.68, [["~", (.36, 1), (.08, .82), (0, .48), (.1, .14), (.34, 0), (.6, .16), (.68, .5), (.58, .84), (.3, 1)]]),
    "P": (.58, [[(.02, 0), (.02, 1)], ["~", (0, .99), (.42, .96), (.58, .74), (.42, .5), (.02, .46)]]),
    "R": (.6, [[(.02, 0), (.02, 1)], ["~", (0, .99), (.42, .96), (.58, .74), (.42, .5), (.02, .46)], [(.26, .47), (.6, 0)]]),
    "S": (.56, [["~", (.54, .84), (.36, 1), (.1, .92), (.06, .7), (.28, .54), (.52, .38), (.5, .12), (.26, 0), (0, .12)]]),
    "T": (.64, [[(0, .98), (.64, 1)], [(.32, .98), (.32, 0)]]),
    "U": (.6, [["~", (0, 1), (0, .34), (.1, .06), (.3, 0), (.52, .08), (.6, .36), (.6, 1)]]),
    "V": (.64, [[(0, 1), (.32, 0), (.64, 1)]]),
    "W": (.86, [[(0, 1), (.2, 0), (.42, .7), (.64, 0), (.86, 1)]]),
    "X": (.58, [[(0, 1), (.58, 0)], [(.58, 1), (0, 0)]]),
    "Y": (.6, [[(0, 1), (.3, .5), (.6, 1)], [(.3, .5), (.3, 0)]]),
    "Z": (.6, [[(0, .98), (.56, 1), (0, .02), (.6, 0)]]), "Q": (.7, [["~", (.36, 1), (.08, .82), (0, .48), (.1, .14), (.34, 0), (.6, .16), (.68, .5), (.58, .84), (.3, 1)], [(.42, .24), (.7, -.06)]]),
    "0": (.54, [["~", (.28, 1), (.06, .8), (0, .46), (.08, .14), (.28, 0), (.48, .18), (.54, .52), (.44, .86), (.24, 1)]]),
    "1": (.24, [[(0, .78), (.2, 1), (.2, 0)]]),
    "2": (.56, [["~", (.02, .78), (.14, .97), (.36, .98), (.5, .76), (.38, .48), (0, .02)], [(0, .02), (.56, 0)]]),
    "3": (.54, [["~", (.04, .9), (.26, 1), (.48, .84), (.42, .6), (.18, .53)], ["~", (.18, .53), (.5, .44), (.54, .18), (.3, 0), (0, .1)]]),
    "4": (.58, [[(.4, 0), (.4, 1), (0, .34), (.58, .34)]]),
    "5": (.54, [[(.5, 1), (.08, .98), (.04, .56)], ["~", (.04, .56), (.32, .62), (.54, .4), (.46, .1), (.2, 0), (0, .1)]]),
    "6": (.52, [["~", (.46, .98), (.2, .8), (.02, .4), (.08, .08), (.3, 0), (.5, .16), (.46, .42), (.24, .5), (.05, .34)]]),
    "7": (.54, [[(0, .98), (.54, 1), (.18, 0)]]),
    "8": (.54, [["~", (.28, .54), (.06, .74), (.16, .97), (.38, .97), (.5, .76), (.28, .54), (.02, .28), (.14, .02), (.4, .02), (.54, .26), (.28, .54)]]),
    "9": (.52, [["~", (.5, .7), (.34, .5), (.1, .56), (.04, .82), (.22, 1), (.44, .94), (.5, .7), (.44, .3), (.28, 0)]]),
    "-": (.38, [[(.02, .46), (.36, .48)]]), "/": (.36, [[(0, -.06), (.36, 1.06)]]), ".": (.1, [[(.04, .02), (.06, .03)]]),
    "'": (.1, [[(.07, 1.06), (.02, .8)]]), "#": (.6, [[(.2, 0), (.28, 1)], [(.42, 0), (.5, 1)], [(.06, .34), (.58, .36)], [(.08, .68), (.62, .7)]]),
    "&": (.62, [["~", (.6, 0), (.2, .66), (.2, .92), (.38, .98), (.46, .8), (.1, .36), (.06, .1), (.26, 0), (.6, .4)]]),
}
BIG = ("PAYROLL", "INVOICES A-F", "INVOICES G-M", "TIME CARDS", "TAX 1984", "A/P", "A/R CLOSED", "LEASES", "PERSONNEL", "OLD FORMS", "CLAIMS", "MISC",
       "LEDGERS", "CORRESP.", "PURCH. ORDERS", "MANUALS", "RECEIPTS", "MAINT. LOGS", "EXPENSE RPTS", "BANK STMTS", "VENDOR FILES", "STATIONERY",
       "TELEX", "MINUTES 85-89", "SUPPLIES", "#", "##")            # the last two: crossed out
SECOND = ("1986", "'87", "FY 88", "3 OF 7", "84-85", "KEEP", "HOLD", "BOX 12", "1989", "N-Z", "1 OF 2", "REC 4B", "INACTIVE", "'90", "COPIES", "SHRED", "BOX 5", "JAN-JUN")
ROWS = ("ACCTG.", "FACILITIES", "PAYROLL", "LEGAL", "BOX 4 OF 9", "12-31-88", "7 YRS", "JAN-DEC 87", "CANCELLED CHECKS", "GEN. LEDGER", "W. WING", "6-30-91", "CLOSED ACCTS", "PETTY CASH",
        "B. 17", "OFFICE SVCS", "FREIGHT BILLS", "2ND COPY", "SEE INDEX", "RM 114", "DUPLICATES", "AUDIT 86", "A THRU K", "L THRU Z")
CAPTIONS = ("RECORD SERIES", "BOX NO.", "DEPARTMENT", "DATES", "CONTENTS", "DESTROY AFTER", "LIFT WITH LEGS", "200 LB TEST")
TYPED = (("ACCOUNTING", "CLOSED FILES A-K", "FY 1986    BOX 12"), ("PERSONNEL", "INACTIVE 1979-85", "RETAIN 7 YEARS"), ("PURCHASING", "REQUISITIONS", "JAN-JUN 1988"), ("RECORDS CTR.", "SERIES 40-C", "SHELF 3    TIER 2"))
# x, y from the top, width, height in texels of one cell, and how many lie side by side. The shader has the same numbers.
GROUPS = {"big": (0, 682, 128, 3), "second": (1152, 341, 128, 6), "rows": (1536, 512, 64, 4), "captions": (1920, 256, 32, 4), "typed": (1920, 256, 128, 4)}


def round_line(points, steps=7):
    points = [2 * points[0] - points[1]] + points + [2 * points[-1] - points[-2]]
    out = []
    for a, b, c, d in zip(points, points[1:], points[2:], points[3:]):
        for k in range(steps):
            t = k / steps
            out.append(.5 * (2 * b + (c - a) * t + (2 * a - 5 * b + 4 * c - d) * t * t + (3 * b - a - 3 * c + d) * t ** 3))
    return out + [points[-2]]


def written(text, width, height, cap, pen, hand):
    """Lines of text in a cell (metres from its lower left), every letter a little off; (a, b, half width of the ink)."""
    spacing = hand.uniform(.17, .23)
    wide = sum(.42 if c == " " else GLYPHS[c][0] + spacing for c in text) - spacing
    size = min(cap, (width - .016) / wide)
    pen = min(pen, .0007 + size * .062) if pen > .001 else pen
    x = hand.uniform(.25, .6) * (width - wide * size)
    slant, rise = hand.uniform(-.03, .13), hand.uniform(-.018, .022)
    base = (height - size) / 2
    lines = []
    for c in text:
        if c == " ":
            x += .42 * size
            continue
        advance, strokes = GLYPHS[c]
        grow, drop, lean = hand.gauss(1, .035), hand.gauss(0, .022), slant + hand.gauss(0, .025)
        for stroke in strokes:
            soft = stroke[0] == "~"
            pts = [np.array(p, float) + (hand.gauss(0, .017), hand.gauss(0, .017)) for p in (stroke[1:] if soft else stroke)]
            if soft: pts = round_line(pts)
            elif len(pts) == 2:                                            # nobody draws a straight line
                a, b = pts
                side = np.array([a[1] - b[1], b[0] - a[0]]) * hand.gauss(0, .018)
                pts = round_line([a, (a + b) / 2 + side, b], 4)
            pts = [np.array([x + size * grow * (p[0] + lean * p[1]), base + size * (grow * p[1] + drop) + rise * x]) for p in pts]
            n = len(pts) - 1
            press = [pen * (1 + .10 * math.cos(math.pi * i / n) + hand.gauss(0, .02)) for i in range(n + 1)]     # down hard, off lightly
            lines += [(a, b, r, s) for a, b, r, s in zip(pts, pts[1:], press, press[1:])]
        x += (advance * grow + spacing) * size
    return lines


def crossed(width, height, hand, often):
    """What goes over an old word: a few hard strokes, or a zigzag."""
    lines, pen = [], .0021
    if often == 1:
        for k in range(2):
            y = height * (.40 + .2 * k)
            pts = round_line([np.array([width * t, y + hand.gauss(0, .0022)]) for t in (.06, .3, .55, .8, .95)], 6)
            lines += [(a, b, pen, pen) for a, b in zip(pts, pts[1:])]
    else:
        # Forth and back, tight where the hand got going and wider towards the end.
        n = 34
        pts = [np.array([width * (.05 + .88 * (k / (n - 1)) ** 1.25) + (.0045 if k % 2 else -.0045) + hand.gauss(0, .0022),
                         height * ((.24 if k % 2 else .76) + hand.gauss(0, .055))]) for k in range(n)]
        pts = round_line(pts, 5)
        lines += [(a, b, pen, pen) for a, b in zip(pts, pts[1:])]
    return lines


def distance(lines, width, height):
    """Metres from the middle of every texel to the edge of the ink, below 0 inside it."""
    x, y = np.meshgrid((np.arange(width) + .5) / SCALE, (height - .5 - np.arange(height)) / SCALE)
    out = np.full((height, width), 1., np.float32)
    for a, b, r, s in lines:
        reach = max(r, s) + RANGE
        low, high = np.minimum(a, b) - reach, np.maximum(a, b) + reach
        x0, x1 = max(0, int(low[0] * SCALE)), min(width, int(high[0] * SCALE) + 2)
        y0, y1 = max(0, int(height - high[1] * SCALE)), min(height, int(height - low[1] * SCALE) + 2)
        if x0 >= x1 or y0 >= y1: continue
        px, py = x[y0:y1, x0:x1] - a[0], y[y0:y1, x0:x1] - a[1]
        d = b - a
        t = np.clip((px * d[0] + py * d[1]) / max(float(d @ d), 1e-12), 0, 1)
        out[y0:y1, x0:x1] = np.minimum(out[y0:y1, x0:x1], np.hypot(px - t * d[0], py - t * d[1]) - (r + (s - r) * t))
    return out


def printed(lines, width, height, font, size, left, leading):
    """The same for letters of a font: drawn eight times larger, then the way to the nearest texel of the other kind."""
    fine = 8
    image = Image.new("L", (width * fine, height * fine), 0)
    draw, face = ImageDraw.Draw(image), ImageFont.truetype(str(font), round(size * SCALE * fine))
    for k, line in enumerate(lines):
        draw.text((left * SCALE * fine, (height * fine - leading * SCALE * fine * (len(lines) - 1)) / 2 + k * leading * SCALE * fine), line, 255, face, anchor="lm")
    ink = np.asarray(image) > 127
    border = ink.copy()
    border[1:, :] ^= ink[:-1, :]
    border[:, 1:] |= ink[:, 1:] ^ ink[:, :-1]
    edge = np.argwhere((np.diff(ink.astype(np.int8), axis=0, prepend=0) != 0) | (np.diff(ink.astype(np.int8), axis=1, prepend=0) != 0)).astype(np.float32)
    centre = ink[fine // 2::fine, fine // 2::fine]
    ys, xs = np.mgrid[0:height, 0:width]
    at = np.stack([ys.ravel() * fine + fine / 2, xs.ravel() * fine + fine / 2], 1).astype(np.float32)
    best = np.full(len(at), 1e9, np.float32)
    for k in range(0, len(edge), 512):
        part = edge[k:k + 512]
        best = np.minimum(best, ((at[:, None, 0] - part[None, :, 0]) ** 2 + (at[:, None, 1] - part[None, :, 1]) ** 2).min(1))
    d = np.sqrt(best).reshape(height, width) / fine / SCALE
    return np.where(centre, -d, d)


def main():
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--fonts", type=Path, default=HERE.parents[1] / "Assets/Fonts/Period1990")
    options.add_argument("--out", type=Path, default=HERE.parents[1] / "Migration/Unreal/SourceArt")
    options = options.parse_args()
    sheet = np.full((SIZE, SIZE), 1., np.float32)

    def put(group, index, d, shift=0):
        y, width, height, across = GROUPS[group]
        x0, y0 = shift + index % across * width, y + index // across * height
        sheet[y0:y0 + height, x0:x0 + width] = d

    for group, texts, cap, pen in (("big", BIG, .029, .0021), ("second", SECOND, .029, .0021), ("rows", ROWS, .0125, .00055)):
        _, width, height, _ = GROUPS[group]
        for k, text in enumerate(texts):
            hand = random.Random(f"{group} {k} {text}")
            if set(text) == {"#"}: lines = crossed(width / SCALE, height / SCALE, hand, len(text))
            else: lines = written(text, width / SCALE, height / SCALE, cap * hand.uniform(.86, 1.06), pen * hand.uniform(.85, 1.15), hand)
            put(group, k, distance(lines, width, height))
    for k, text in enumerate(CAPTIONS):
        put("captions", k, printed([text], *GROUPS["captions"][1:3], options.fonts / "Archivo/Archivo-ExtraCondensedBold.ttf", .0054, .003, 0))
    for k, text in enumerate(TYPED):
        put("typed", k, printed(text, *GROUPS["typed"][1:3], options.fonts / "CourierPrime/CourierPrime-Bold.ttf", .0072, .005, .0105), 1024)
    value = np.clip(np.rint(127.5 - sheet / RANGE * 127.5), 0, 255).astype(np.uint8)
    out = options.out / TEXTURES
    out.mkdir(parents=True, exist_ok=True)
    Image.fromarray(np.stack([value] * 3, -1)).save(out / "Carton_Marks_M.png", optimize=True)
    print("Carton_Marks_M", value.shape, round(float((value > 127).mean()), 4), "ink")


if __name__ == "__main__":
    main()
