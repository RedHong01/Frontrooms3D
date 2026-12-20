"""Fit the prism scatter of the L11 lens: the through-lens bake (bake_e) against the two interior layers seen bare (lamp_square, 2026-12-19).
Run: /usr/bin/python3 fit_layers.py <layers dir> <bake dir> [<out dir>]   (inputs as make_depth_tex.py's). Prints the error per gaussian
width (one gaussian, then narrow + wide); 2026-12-19: one gaussian of 24-28 mm at the mid depth, 13.5 % rms; two gaussians only 13.1 %.
ASCII only.
"""
import numpy as np, os, sys
L, B = os.path.abspath(sys.argv[1]), os.path.abspath(sys.argv[2])
OUT = os.path.abspath(sys.argv[3]) if len(sys.argv) > 3 else os.path.dirname(os.path.abspath(__file__))
def o(a): return np.flipud(np.fliplr(a)).astype(np.float64)
def gblur(a, s):
    if s <= 0: return a
    r = int(3 * s + 1); x = np.arange(-r, r + 1); k = np.exp(-(x / s) ** 2 / 2); k /= k.sum()
    a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid"), 0, a)
    return np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid"), 1, a)
mi = o(np.load(os.path.join(L, "layer_mid_img.npy"))); bi = o(np.load(os.path.join(L, "layer_back_img.npy")))
mid_e = mi[..., :3].mean(-1); cov = mi[..., 3]; back_e = bi[..., :3].mean(-1)
T = o(np.load(os.path.join(B, "bake_e.npy"))).mean(-1)
T = gblur(T, 6.0)                                    # the same 3 mm lattice filter as the lens maps
# lens domain inside the layer domain (both 2 px/mm): x -255..255 -> cols 90..1110, y +262..-262 -> rows 76..1124
crop = lambda a: a[76:76 + 1048, 90:90 + 1020]
k = (115.2 - 23.75) / (85.0 - 23.75)
# downsample 4x for the search (0.5 px/mm), then refine
def down(a, f):
    h, w = a.shape; h2, w2 = h // f * f, w // f * f
    return a[:h2, :w2].reshape(h2 // f, f, w2 // f, f).mean(axis=(1, 3))
f = 4
Td = down(T, f)
res = []
for s_mm in (4, 8, 12, 16, 20, 24, 28, 32, 38, 44, 52, 60):
    sp = s_mm * 2.0 / f * f                          # px at 2 px/mm before downsampling
    A1 = crop(gblur(mid_e, s_mm * 2.0)); A2 = crop(gblur(back_e * (1 - cov), s_mm * 2.0 * k))
    X = np.stack([down(A1, f).ravel(), down(A2, f).ravel()], 1)
    coef, *_ = np.linalg.lstsq(X, Td.ravel(), rcond=None)
    pred = X @ coef
    err = np.sqrt(np.mean((pred - Td.ravel()) ** 2)) / Td.mean()
    res.append((err, s_mm, coef))
    print("sigma %3d mm  rel rmse %.4f  coef mid %.4f back %.4f" % (s_mm, err, coef[0], coef[1]))
best = min(res, key=lambda r: r[0])
print("BEST sigma", best[1], "rel rmse %.4f" % best[0], "coef", best[2])
np.save(os.path.join(OUT, "fit_best.npy"), np.array([best[1], best[2][0], best[2][1], k]))

print("--- two gaussians (narrow + wide), each layer scaled by its depth")
res2 = []
for s1 in (3, 6, 10, 14):
    for s2 in (24, 30, 36, 44):
        cols = []
        for s_mm in (s1, s2):
            cols.append(down(crop(gblur(mid_e, s_mm * 2.0)), f).ravel())
            cols.append(down(crop(gblur(back_e * (1 - cov), s_mm * 2.0 * k)), f).ravel())
        X = np.stack(cols, 1)
        coef, *_ = np.linalg.lstsq(X, Td.ravel(), rcond=None)
        err = np.sqrt(np.mean((X @ coef - Td.ravel()) ** 2)) / Td.mean()
        res2.append((err, s1, s2, coef))
for r in sorted(res2, key=lambda r: r[0])[:5]:
    print("s1 %2d s2 %2d rel rmse %.4f coef %s" % (r[1], r[2], r[0], np.round(r[3], 4)))
b2 = min(res2, key=lambda r: r[0])
np.save(os.path.join(OUT, "fit_best2.npy"), np.concatenate([[b2[1], b2[2], k], b2[3]]))
