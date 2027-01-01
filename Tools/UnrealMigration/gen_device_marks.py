#!/usr/bin/env python3
"""The small print on office machines, for the Unreal build only: Device_Marks_M.png, 2048^2, one value.

Key legends (the order of WORDS in unreal_computers.py) and the lines of an asset tag, from a font the game already owns. As in
gen_carton_marks.py the value is the distance to the edge of the ink, half at the edge; here a texel is a tenth of a millimetre and one
step of 255 is RANGE / 127.5 metres. FrontRoomsPropUse.h knows the same cells.

Run (numpy + Pillow, no downloads, the same result every time):
  python Tools/UnrealMigration/gen_device_marks.py [--fonts Assets/Fonts/Period1990] [--out Migration/Unreal/SourceArt]
"""
import argparse
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw, ImageFont

HERE = Path(__file__).resolve().parent
TEXTURES = Path("Assets/Resources/Surfaces/Textures")
SIZE, SCALE, RANGE, FINE = 2048, 10000., .0004, 4          # texels, texels a metre, metres, how much finer it is drawn
KEY = (170, 140, 12)                                        # width and height of a key's cell, how many lie side by side
LEFT, TOP = .0033, .0031                                    # where a legend begins on its cap
UP = {"`": "~", "1": "!", "2": "@", "3": "#", "4": "$", "5": "%", "6": "^", "7": "&", "8": "*", "9": "(", "0": ")", "-": "_", "=": "+", "[": "{", "]": "}", "\\": "|", ";": ":", "'": '"', ",": "<", ".": ">", "/": "?"}
ROWS = ("Esc", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "Backspace", "Tab", "Q", "W", "E", "R", "T", "Y", "U",
        "I", "O", "P", "[", "]", "\\", "Caps Lock", "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'", "Enter", "Shift", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/", "Shift", "Ctrl", "Alt", "", "Alt", "Ctrl",
        "Num|Lock", "#/", "#*", "#-", "#7|Home", "#8|^", "#9|PgUp", "#4|<", "#5", "#6|>", "#1|End", "#2|v", "#3|PgDn", "#+", "Enter", "#0|Ins", "#.|Del",
        "Print|Screen", "Insert", "Delete", "@<", "Scroll|Lock", "Home", "End", "@v", "Pause", "Page|Up", "Page|Down", "@>", "@^")
LINES = ("PROPERTY NO.", "DO NOT REMOVE", "INVENTORY 88", "LEASED EQUIP.", "OFFICE SVCS")
Y_DIGITS, DIGIT, Y_LINES, LINE = 1260, (48, 64), 1324, (340, 40)


def arrow(draw, way, x, y, size):
    """A small arrow as it is moulded into cursor keys."""
    a, b = size * .5, size * .28
    points = {"^": [(0, -a), (b, -a * .1), (-b, -a * .1)], "v": [(0, a), (b, a * .1), (-b, a * .1)], "<": [(-a, 0), (-a * .1, b), (-a * .1, -b)], ">": [(a, 0), (a * .1, b), (a * .1, -b)]}[way]
    draw.polygon([(x + p, y + q) for p, q in points], 255)
    dx, dy = {"^": (0, 1), "v": (0, -1), "<": (1, 0), ">": (-1, 0)}[way]
    draw.line([(x, y), (x + dx * a, y + dy * a)], 255, max(1, round(size * .13)))


def legend(draw, words, face):
    x, y = LEFT * SCALE * FINE, TOP * SCALE * FINE
    mm = lambda v: v * .001 * SCALE * FINE
    if words.startswith("@"): return arrow(draw, words[1], x + mm(2.6), y + mm(2.8), mm(4.4))
    if words in UP:
        draw.text((x, y - mm(.35)), UP[words], 255, face(.0042))
        draw.text((x, y + mm(3.9)), words, 255, face(.0045))
        return
    pad = words.startswith("#")
    first, _, second = words.lstrip("#").partition("|") if words != "#" else (words, "", "")
    if len(first) == 1:
        draw.text((x, y - mm(.7)), first, 255, face(.0060))
        if second in ("^", "v", "<", ">"): arrow(draw, second, x + mm(1.6), y + mm(6.6), mm(3.2))
        elif second: draw.text((x, y + mm(5.3)), second, 255, face(.0026))
        return
    size = .0032 if not pad else .0027
    draw.text((x, y), first, 255, face(size))
    if second: draw.text((x, y + mm(3.3)), second, 255, face(size))


def distance(image, width, height):
    ink = np.asarray(image) > 127
    edge = np.argwhere((np.diff(ink.astype(np.int8), axis=0, prepend=0) != 0) | (np.diff(ink.astype(np.int8), axis=1, prepend=0) != 0)).astype(np.float32)
    if not len(edge): return np.full((height, width), 1., np.float32)
    centre = ink[FINE // 2::FINE, FINE // 2::FINE]
    out = np.full((height, width), 1e9, np.float32)
    # Only texels near the ink matter.
    y0, x0 = np.maximum((edge.min(0) // FINE - 6).astype(int), 0)
    y1, x1 = np.minimum((edge.max(0) // FINE + 7).astype(int), (height, width))
    ys, xs = np.mgrid[y0:y1, x0:x1]
    at = np.stack([ys.ravel() * FINE + FINE / 2, xs.ravel() * FINE + FINE / 2], 1).astype(np.float32)
    best = np.full(len(at), 1e9, np.float32)
    for k in range(0, len(edge), 400):
        part = edge[k:k + 400]
        best = np.minimum(best, ((at[:, None, 0] - part[None, :, 0]) ** 2 + (at[:, None, 1] - part[None, :, 1]) ** 2).min(1))
    out[y0:y1, x0:x1] = np.sqrt(best).reshape(y1 - y0, x1 - x0) / FINE / SCALE
    return np.where(centre, -out, out)


def main():
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--fonts", type=Path, default=HERE.parents[1] / "Assets/Fonts/Period1990")
    options.add_argument("--out", type=Path, default=HERE.parents[1] / "Migration/Unreal/SourceArt")
    options = options.parse_args()
    known = {}

    def face(size, name="RobotoCondensed/RobotoCondensed-Bold.ttf"):
        key = (name, size)
        if key not in known: known[key] = ImageFont.truetype(str(options.fonts / name), round(size * SCALE * FINE))
        return known[key]
    sheet = np.full((SIZE, SIZE), 1., np.float32)

    def put(x, y, width, height, paint):
        image = Image.new("L", (width * FINE, height * FINE), 0)
        paint(ImageDraw.Draw(image))
        sheet[y:y + height, x:x + width] = distance(image, width, height)
    for k, words in enumerate(ROWS):
        if words: put(k % KEY[2] * KEY[0], k // KEY[2] * KEY[1], *KEY[:2], lambda draw: legend(draw, words, face))
    for k in range(10): put(k * DIGIT[0], Y_DIGITS, *DIGIT, lambda draw: draw.text((DIGIT[0] * FINE / 2, DIGIT[1] * FINE / 2), str(k), 255, face(.0056, "CourierPrime/CourierPrime-Bold.ttf"), anchor="mm"))
    for k, words in enumerate(LINES): put(k * LINE[0], Y_LINES, *LINE, lambda draw: draw.text((.0006 * SCALE * FINE, LINE[1] * FINE / 2), words, 255, face(.0028, "RobotoCondensed/RobotoCondensed-Bold.ttf"), anchor="lm"))
    value = np.clip(np.rint(127.5 - sheet / RANGE * 127.5), 0, 255).astype(np.uint8)
    out = options.out / TEXTURES
    out.mkdir(parents=True, exist_ok=True)
    Image.fromarray(np.stack([value] * 3, -1)).save(out / "Device_Marks_M.png", optimize=True)
    print("Device_Marks_M", value.shape, len(ROWS), "keys", round(float((value > 127).mean()), 4), "ink")


if __name__ == "__main__":
    main()
