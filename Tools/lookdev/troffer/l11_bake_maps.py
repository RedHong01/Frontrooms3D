"""FRONTROOMSSS L11 lens bakes -> texture painter inputs (lamp_square, 2026-12-19).

Run: /usr/bin/python3 l11_bake_maps.py <bake dir> <out dir>
<bake dir> holds bake_e.npy and bake_a.npy from build_square_full.py (views bake_e, bake_a: the whole fixture's lens
seen straight up, orthographic, 2 px/mm over the lens plate 510 x 524 mm; e = lamps on in white light, no room light;
a = lamps off, room light from below). Writes:
  <out>/L11_bake_E.png  16-bit grey, linear light, the 99.5th percentile at 0.8 of full scale
  <out>/L11_bake_A.png  8-bit RGB, sRGB-encoded, the 99.5th percentile of its grey at 0.92
both 1020 x 1048, oriented as the atlas region (rows from +Y down, columns from -X to +X), with the 4.8 mm prism
lattice filtered out (gaussian, sigma 3 mm): gen_lamp_textures.py matches their levels to the painted maps and puts the
lattice back from its own prisms(). The blur leaves out what sits on the plate itself, the 2.5 mm tray lip round it and the
four retainer clips (10 mm wide, 9 mm in, mid-sides: build_square_full.py): a normalised convolution fills them from the
lens beside them, and gen_lamp_textures.py paints them back sharp (the game-visual line's review, 2026-12-19: a plain blur smeared the lip about
8 mm into the lens, a soft dark frame). bake_e and bake_a are rendered with the lens's brown film off (the painter adds it).
"""
import os
import sys
import numpy as np
from PIL import Image

PX_PER_MM = 2.0
SIGMA_MM = 3.0


def gblur(a, s):
    r = int(3 * s + 1)
    x = np.arange(-r, r + 1, dtype=np.float64)
    k = np.exp(-(x / s) ** 2 / 2)
    k /= k.sum()
    pad = lambda v: np.pad(v, r, mode="edge")
    a = np.apply_along_axis(lambda v: np.convolve(pad(v), k, "valid"), 0, a)
    return np.apply_along_axis(lambda v: np.convolve(pad(v), k, "valid"), 1, a)


def plate_marks(h, w):
    """True on the tray lip and the clips, at the bake's pixel centres (plate mm, 2 px/mm, rows from +Y)."""
    y = 262.0 - (np.arange(h) + 0.5) / PX_PER_MM
    x = -255.0 + (np.arange(w) + 0.5) / PX_PER_MM
    X, Y = np.meshgrid(x, y)
    dx, dy = 255.0 - np.abs(X), 262.0 - np.abs(Y)
    lip = np.minimum(dx, dy) <= 2.5
    clip = ((dx <= 9.0) & (np.abs(Y) <= 5.0)) | ((dy <= 9.0) & (np.abs(X) <= 5.0))
    return lip | clip


def mblur(a, keep, s):
    """Gaussian blur of a over the kept pixels only (normalised convolution)."""
    k = keep.astype(np.float64)
    return gblur(a * k, s) / np.maximum(gblur(k, s), 1e-3)


def load(path):
    a = np.load(path).astype(np.float64)
    # Blender's pixels run bottom-up and the camera looking up had -X on its right: flip both ways
    return np.flipud(np.fliplr(a))


def main():
    src, out = sys.argv[1], sys.argv[2]
    os.makedirs(out, exist_ok=True)
    s = SIGMA_MM * PX_PER_MM
    e = load(os.path.join(src, "bake_e.npy")).mean(-1)
    keep = ~plate_marks(*e.shape)
    e = mblur(e, keep, s)
    e = np.clip(e / np.percentile(e, 99.5) * 0.8, 0, 1)
    Image.fromarray((e * 65535 + 0.5).astype(np.uint16)).save(os.path.join(out, "L11_bake_E.png"))
    a = load(os.path.join(src, "bake_a.npy"))
    a = np.stack([mblur(a[..., c], keep, s) for c in range(3)], -1)
    a = np.clip(a / np.percentile(a.max(-1), 99.5) * 0.92, 0, 1)          # by the brightest channel: nothing clips by hue
    a = np.where(a <= 0.0031308, a * 12.92, 1.055 * a ** (1 / 2.4) - 0.055)
    Image.fromarray((np.clip(a, 0, 1) * 255 + 0.5).astype(np.uint8), "RGB").save(os.path.join(out, "L11_bake_A.png"))
    print("L11 bakes", e.shape[1], e.shape[0], "->", out)


main()
