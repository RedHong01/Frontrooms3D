"""Measure an L11 lens map pair the way the game-visual review of 2026-12-19 did (lamp_square). ASCII only.
Run: /usr/bin/python3 measure_l11_maps.py <label> <Lens_E.png> <Lens_A.png> [...more label E A triples]"""
import sys
import numpy as np
from PIL import Image

def lin(a):
    return np.where(a <= 0.04045, a / 12.92, ((a + 0.055) / 1.055) ** 2.4)

args = sys.argv[1:]
for i in range(0, len(args), 3):
    lab, pe, pa = args[i:i + 3]
    e = lin(np.asarray(Image.open(pe).convert("RGB"), np.float64)[:, :792].mean(-1) / 255.0)
    a = np.asarray(Image.open(pa).convert("RGB").resize((1024, 1024), Image.BILINEAR), np.float64)[:, :792].mean(-1) / 255.0
    h, w = e.shape
    x = (np.arange(w) / (w - 1) - 0.5) * 510.0
    y = (0.5 - np.arange(h) / (h - 1)) * 524.0
    X, Y = np.meshgrid(x, y)
    mid = np.abs(y) < 150
    col = lambda xv: np.argmin(np.abs(x - xv))
    e250 = 0.5 * (e[mid, col(250)].mean() + e[mid, col(-250)].mean())
    e230 = 0.5 * (e[mid, col(235)].mean() + e[mid, col(-235)].mean())
    ec = e[mid][:, np.abs(x) < 20].mean()
    edge_a = 0.5 * (a[mid, col(250)].mean() + a[mid, col(-250)].mean())
    cen_a = a[mid][:, np.abs(x) < 120].mean()
    valley = e[np.abs(y) < 200][:, np.abs(x) < 4].mean(1)
    vr = valley.std() / max(valley.mean(), 1e-6) * 100
    thr = np.percentile(e, 99)
    top = e >= thr
    third = np.abs(Y) < 524 / 6
    bend = Y > 524 / 6
    print("%-12s E(|x|=250) %.3f  E(|x|=235) %.3f  E(centre) %.3f | A edge/centre %.3f | ballast valley rms %.2f %% | top 1%%: middle third %.0f %%, bend end %.0f %%"
          % (lab, e250, e230, ec, edge_a / cen_a, vr, 100 * (top & third).sum() / top.sum(), 100 * (top & bend).sum() / top.sum()))
