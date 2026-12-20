"""The L11 depth lens's slide against the truth (lamp_square, 2026-12-19, the owner review's finding; v2c).

The truth: the whole fixture rendered through its real cone prisms from oblique eyes (build_square_full.py views obl_<side>_<deg>:
orthographic, lamps on, the door hidden from the camera; side bends = the eye at +y, sockets = -y, across = +x). The model: the
shader's two layers (Troffer_L11_LensDepth.png) read at p + slide x depth, sim_l11.Layers.composite_s, before the level curve and the
marks, which a render in linear light knows nothing of. Per view the render is put on the plate's grid, blurred over the prism lattice
(a 2.7 mm gaussian) and compared: rms over the plate in units of the render's own mean, the model's level and offset free (the
render loses contrast toward flat views, the game's lens keeps the flat map's: header of FrontRoomsTrofferLensDepth.hlsl), so only
where things are is judged.

Run: /usr/bin/python3 fit_oblique.py check <renders dir> <Troffer_L11_LensDepth.png> <depth_params.json>
       per view: the error of the shader's slide (sim_l11.slide, REACH), of v2b's flat slab (tan, no reach), and of no slide at all;
       exit 1 unless the shader's slide beats the flat slab in the weighted mean.
     /usr/bin/python3 fit_oblique.py curve <renders dir> <Troffer_L11_LensDepth.png> <depth_params.json>
       the fit: N2 in s = sin / sqrt(N2 - sin^2) and the socket end's share, over all views.
The renders (about 10 minutes): Blender -b --factory-startup -noaudio --python build_square_full.py -- <dir> --samples 256 --views
obl_bends_0,obl_bends_30,obl_bends_45,obl_bends_57,obl_bends_66,obl_bends_72,obl_sockets_30,obl_sockets_45,obl_sockets_66,
obl_across_30,obl_across_45,obl_across_66. ASCII only.
"""
import glob
import os
import re
import sys

import numpy as np

sys.dont_write_bytecode = True
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import sim_l11 as S                                   # noqa: E402

PX = 1.5                                              # the renders' px a plate mm (build_square_full.py v_obl)
SIDES = {"bends": (0.0, 1.0), "sockets": (0.0, -1.0), "across": (1.0, 0.0)}
WEIGHT = {30: 1.0, 45: 1.0, 57: 0.7, 66: 0.5, 72: 0.35}   # what a player sees of the depth picture: the far fade takes over
X, Y = np.meshgrid(np.arange(-250.0, 251.0, 4.0), np.arange(256.0, -257.0, -4.0))


def blur(a, s):
    r = int(3 * s + 1)
    k = np.exp(-(np.arange(-r, r + 1) / s) ** 2 / 2)
    k /= k.sum()
    f = lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid")
    return np.apply_along_axis(f, 1, np.apply_along_axis(f, 0, a))


def render(path, ax, ay, deg):
    """A render as light on the plate grid: image right = -X, image up = +Y, cos(deg) along the tilt; rows bottom-up."""
    im = blur(np.load(path)[..., :3].mean(-1).astype(np.float64), 4.0)
    c = np.cos(np.radians(deg))
    h, w = im.shape
    u = -X * (c if ax else 1.0) * PX + w / 2 - 0.5
    v = Y * (c if ay else 1.0) * PX + h / 2 - 0.5
    x0 = np.clip(np.floor(u).astype(int), 0, w - 2)
    y0 = np.clip(np.floor(v).astype(int), 0, h - 2)
    fx, fy = np.clip(u - x0, 0, 1), np.clip(v - y0, 0, 1)
    return ((im[y0, x0] * (1 - fx) + im[y0, x0 + 1] * fx) * (1 - fy)
            + (im[y0 + 1, x0] * (1 - fx) + im[y0 + 1, x0 + 1] * fx) * fy)


def error(m, r):
    """rms of r - (a m + b) over the plate, in units of r's mean, a and b the least-squares level and offset."""
    A = np.stack([m.ravel(), np.ones(m.size)], 1)
    c, _, _, _ = np.linalg.lstsq(A, r.ravel(), rcond=None)
    return float(np.sqrt(np.mean((A @ c - r.ravel()) ** 2)) / r.mean())


def load(folder):
    out = []
    for p in glob.glob(os.path.join(folder, "obl_*.npy")):
        side, deg = re.findall(r"obl_(\w+?)_(\d+)\.npy$", p)[0]
        ax, ay = SIDES[side]
        out.append((side, int(deg), ax, ay, render(p, ax, ay, int(deg))))
    return sorted(out, key=lambda v: (v[0], v[1]))


def view(ax, ay, deg):
    t = np.radians(deg)
    return ax * np.sin(t), ay * np.sin(t), np.cos(t)


def main(argv):
    if len(argv) != 5 or argv[1] not in ("check", "curve"):
        print(__doc__)
        return 2
    V = load(argv[2])
    if not V:
        raise SystemExit("no obl_*.npy in " + argv[2])
    L = S.Layers(argv[3], argv[4])
    reach = S.REACH
    wide = ((-1e6, 1e6), (-1e6, 1e6))
    if argv[1] == "check":
        tot = np.zeros(4)
        print("%-8s %3s %8s %8s %8s   (rms in units of the render's mean; weighted toward near views)" % ("side", "deg", "shader", "slab", "none"))
        for side, deg, ax, ay, r in V:
            S.REACH = reach
            e = [error(L.composite(X, Y, view(ax, ay, deg)), r)]
            none = error(L.composite_s(X, Y), r)
            S.REACH = wide
            t = np.tan(np.radians(deg))
            e.append(error(L.composite_s(X, Y, -ax * t, -ay * t), r))
            e.append(none)
            w = WEIGHT.get(deg, 0.0)
            tot += np.array([w * v for v in e] + [w])
            print("%-8s %3d %8.3f %8.3f %8.3f" % tuple([side, deg] + e))
        S.REACH = reach
        m = tot[:3] / tot[3]
        print("weighted     %8.3f %8.3f %8.3f  %s" % (m[0], m[1], m[2], "PASS" if m[0] < m[1] else "FAIL"))
        return 0 if m[0] < m[1] else 1
    best = []
    for n2 in (1.05, 1.1, 1.15, 1.2, 1.25, 1.3, 1.4, 1.6, 2.2201):
        for se in (0.6, 0.7, 0.75, 0.8, 0.9, 1.0):
            e = 0.0
            for side, deg, ax, ay, r in V:
                t = np.radians(deg)
                s = np.sin(t) / np.sqrt(n2 - np.sin(t) ** 2)
                sy = -ay * s
                e += WEIGHT.get(deg, 0.0) * error(L.composite_s(X, Y, -ax * s, sy * se if sy < 0.0 else sy), r)
            best.append((e / sum(WEIGHT.get(v[1], 0.0) for v in V), n2, se))
    best.sort()
    for b in best[:8]:
        print("%.4f  N2 %.4g  socket end %.2f" % b)
    print("the shader's: N2 %.4g, socket end %.2f" % (S.N2, S.SOCKET_END))
    return 0


if __name__ == "__main__":
    sys.exit(main(sys.argv))
