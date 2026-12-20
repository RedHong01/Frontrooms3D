"""L11 depth lens: the interior layer texture and the level curve (lamp_square, 2026-12-19).

Run: /usr/bin/python3 make_depth_tex.py <layers dir> <bake dir> <flat Lens_E.png> <out dir>
  <layers dir>  layer_mid_img.npy, layer_mid_diffcol.npy, layer_back_img.npy, layer_back_diffcol.npy (build_square_full.py views
                layer_mid, layer_back: the interior straight up without the lens, 2 px/mm over +-300 mm, Blender's rows bottom-up)
  <bake dir>    bake_e.npy (build_square_full.py view bake_e: the lens straight up through its real cone prisms, lamps on)
  <flat Lens_E> the flat map whose plate levels the curve is rank-matched to: whatever map is passed. The v2 rebuild
                (rebuild_l11_maps.zsh, design D3) passes the approved painted map kit/tex/LampOpt_L11_Lens_E.png (the
                12:3x calibration), not the staged map, because the flat plate is painted from this model afterwards
                (sim_l11.py paint: level(composite) x marks at zero offset, so slot 0's flat map, the far fade, the phone
                tier and glass reflections show the depth light's own straight-up picture). The staged map is then the
                model's output: matching the curve to it would only feed the curve back to itself, so the levels come
                from the approved calibration and the painted plate inherits them (2026-12-19 dry run, inside the lip and
                clips: mean 0.394 vs 0.393 and p50 0.275 vs 0.275 match; the 12 evenly spaced knots leave p95 at 0.880 vs
                0.905, about 3 % low, which a least-squares knot fit does not mend: the approved tube cores are flat-topped
                just above composite 10/11).
Writes <out dir>/Troffer_L11_LensDepth.png (256 x 256 RGBA over +-300 mm of the cavity, rows from +Y, columns from -X):
  R mid light (lamps, caps, holders, wires, clips, ballast cover) after the prism scatter, scaled for the composite, sRGB-encoded
  G mid cover after the scatter, sRGB-encoded (the GPU decodes both to linear)
  B back light (pan top, walls; past the socket end of the plate the lit end wall, v2c) after the scatter, scaled for the
    composite, sRGB-encoded
  A back diffuse colour after the scatter, linear
and <out dir>/depth_params.json: the scatter widths, layer depths, composite scale and the level curve's 12 knots (the depth material's
_LensCurve0..2, _LensLayerMM). The prism scatter is a gaussian of SIG_MID at the mid depth, SIG_MID x depth ratio at the back,
fitted by fit_layers.py (26 mm: 13.7 % rms against the through-prism bake). The curve: composite (normalised so its 99.9th
percentile over the plate is 1) rank-matched to the flat map's levels with the plate marks divided out and the tray lip and clips left
out on both sides (the shader multiplies the marks after the curve). The shader reads this texture at LOD 0 (v2 D1: no mips,
bilinear, clamped; its content is already blurred by the 26 / 38.8 mm scatter, 2.34 mm texels), so the curve, fitted on the
full-resolution composite, always sees true composites. ASCII only.
"""
import numpy as np, os, json
from PIL import Image
import sys
L, BAKED, STAGE_E, OUTD = [os.path.abspath(a) for a in sys.argv[1:5]]
os.makedirs(OUTD, exist_ok=True)
SIG_MID = 26.0                                     # mm, fitted (fit_layers.py)
K = (115.2 - 23.75) / (85.0 - 23.75)               # back depth / mid depth
N = 256
def o(a): return np.flipud(np.fliplr(a)).astype(np.float64)
def gblur(a, s):
    r = int(3 * s + 1); x = np.arange(-r, r + 1); k = np.exp(-(x / s) ** 2 / 2); k /= k.sum()
    a = np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid"), 0, a)
    return np.apply_along_axis(lambda v: np.convolve(np.pad(v, r, mode="edge"), k, "valid"), 1, a)
def down(a, n):
    return np.asarray(Image.fromarray(a.astype(np.float32), "F").resize((n, n), Image.BOX), np.float64)
mi = o(np.load(os.path.join(L, "layer_mid_img.npy"))); md = o(np.load(os.path.join(L, "layer_mid_diffcol.npy")))
bi = o(np.load(os.path.join(L, "layer_back_img.npy"))); bd = o(np.load(os.path.join(L, "layer_back_diffcol.npy")))
s_m, s_b = SIG_MID * 2.0, SIG_MID * K * 2.0        # px at 2 px/mm
# the back layer past the cavity (|x|, |y| > 290 mm: the pan's walls, then nothing) takes the value just inside: a ray that
# leaves the top's footprint meets a wall, lit about as the top's edge is (edge extension, before the scatter blur)
def extend(a, lim_mm=290.0):
    n = a.shape[0]
    i0, i1 = int(round((300 - lim_mm) * 2)), int(round((300 + lim_mm) * 2)) - 1
    a = a.copy()
    a[:i0, :] = a[i0, :][None, :]; a[i1 + 1:, :] = a[i1, :][None, :]
    a[:, :i0] = a[:, i0][:, None]; a[:, i1 + 1:] = a[:, i1][:, None]
    return a
bi = np.stack([extend(bi[..., c]) for c in range(4)], -1)
bd = np.stack([extend(bd[..., c]) for c in range(4)], -1)
R = gblur(mi[..., :3].mean(-1), s_m)
G = gblur(mi[..., 3], s_m)
Bv = gblur(bi[..., :3].mean(-1), s_b)
A = gblur(bd[..., :3].mean(-1), s_b)
# the shader's composite at zero offset: c = a1 R + a2 B (1 - G); fit a1, a2 to the through-lens bake
T = o(np.load(os.path.join(BAKED, "bake_e.npy"))).mean(-1)
T = gblur(T, 6.0)
crop = lambda a: a[76:76 + 1048, 90:90 + 1020]
X = np.stack([crop(R).ravel(), crop(Bv * (1 - G)).ravel()], 1)
(a1, a2), *_ = np.linalg.lstsq(X[::7], T.ravel()[::7], rcond=None)
c_full = a1 * R + a2 * Bv * (1 - G)
err = np.sqrt(np.mean((crop(c_full) - T) ** 2)) / T.mean()
# normalise so the composite over the lens plate spans about 0..1 (its 99.9th percentile at 1)
norm = float(np.percentile(crop(a1 * R + a2 * Bv * (1 - G)), 99.9))
Rn, Bn = a1 * R / norm, a2 * Bv / norm
print("a1 %.4f a2 %.4f norm %.3f  rel rmse at zero offset %.4f" % (a1, a2, norm, err))
# the level curve: composite (normalised) -> the flat Lens_E's levels over the lens plate, rank by rank
c0 = crop(Rn + Bn * (1 - G))                       # 1048 x 1020 at 2 px/mm over the plate
e = np.asarray(Image.open(STAGE_E).convert("RGB"), np.float64)[:, :792].mean(-1) / 255.0
e = np.where(e <= 0.04045, e / 12.92, ((e + 0.055) / 1.055) ** 2.4)
# the shader multiplies the plate's own marks after the curve (FrontRoomsTrofferLensDepth.hlsl FRLensPlateMarks): take them out
# of the target, and leave out the tray lip and the clips (the marks zero them) on both sides of the match
def marks(x, y):
    film = np.clip(np.exp(-(255.0 - np.abs(x)) / 45.0) * 0.8 + 0.18, 0, 1)
    corner = np.exp(-(255.0 - np.abs(x)) / 55.0) * np.exp(-(262.0 - np.abs(y)) / 55.0)
    cx, cy = (x / 4.8) % 1.0 - 0.5, (y / 4.8) % 1.0 - 0.5
    cone = np.clip(1.0 - np.hypot(cx, cy) * 2.0, 0, 1)
    return (1 - 0.15 * film) * (1 - 0.10 * corner) * (0.95 + 0.05 * (1 - cone))
def keep(x, y):
    dx, dy = 255.0 - np.abs(x), 262.0 - np.abs(y)
    clip = ((dx <= 9.0) & (np.abs(y) <= 5.0)) | ((dy <= 9.0) & (np.abs(x) <= 5.0))
    return (np.minimum(dx, dy) > 4.0) & ~clip
ye, xe = np.mgrid[0:e.shape[0], 0:e.shape[1]].astype(np.float64)
xe = xe / (e.shape[1] - 1) * 510.0 - 255.0; ye = 262.0 - ye / (e.shape[0] - 1) * 524.0
yc, xc = np.mgrid[0:c0.shape[0], 0:c0.shape[1]].astype(np.float64)
xc = -255.0 + (xc + 0.5) / 2.0; yc = 262.0 - (yc + 0.5) / 2.0
e = (e / marks(xe, ye))[keep(xe, ye)]
c0 = c0[keep(xc, yc)]
c0s = np.sort(c0.ravel()); es = np.sort(e.ravel())
q = np.linspace(0, 1, 2001)
cq = np.interp(q, np.linspace(0, 1, c0s.size), c0s); eq = np.interp(q, np.linspace(0, 1, es.size), es)
knots_c = np.linspace(0, 1, 12)
cq_u, idx = np.unique(cq, return_index=True)
knots_l = np.interp(knots_c, cq_u, eq[idx])
knots_l = np.maximum.accumulate(knots_l)
print("composite range %.3f..%.3f" % (c0.min(), c0.max()))
print("curve knots (c = 0, 1/11 .. 1):", np.round(knots_l, 4).tolist())
lv = np.interp(c0, knots_c, knots_l)
print("curve vs flat map (marks out, lip and clips left out) at zero offset: mean %.3f vs %.3f, p95 %.3f vs %.3f" % (lv.mean(), e.mean(), np.percentile(lv, 95), np.percentile(e, 95)))
def enc(x):
    x = np.clip(x, 0, 1); return np.where(x <= 0.0031308, x * 12.92, 1.055 * x ** (1 / 2.4) - 0.055)
# v2c: the pan's end wall behind the sockets, seen only by oblique eyes (the slide carries their reads past the plate's end, down to
# FR_LENS_LO.y = -295 mm): from y -264 to -292 mm the back light eases into the wall's, lit about like the gaps between the lamps
# (build_square_full.py obl_bends_45 / _66: .22-.26 on the lamps' columns, .25-.34 between them, .16-.20 under the ballast cover);
# eased, so the lamps end softly, as in the render, not on a line.
# The texel rows the plate's own end reads (down to y -263.7) are left as they were, so the straight-up picture, the level curve
# and the flat map painted from it do not change.
WALL_LIGHT = 0.32
Bd = down(Bn, N)
ycen = 300.0 - (np.arange(N) + 0.5) * 600.0 / N
t = np.clip((-264.0 - ycen) / 28.0, 0.0, 1.0)[:, None]
t = t * t * (3.0 - 2.0 * t)
Bd = Bd * (1.0 - t) + WALL_LIGHT * t
img = np.stack([enc(down(Rn, N)), enc(down(G, N)), enc(Bd), np.clip(down(A, N), 0, 1)], -1)
Image.fromarray((img * 255 + 0.5).astype(np.uint8), "RGBA").save(os.path.join(OUTD, "Troffer_L11_LensDepth.png"))
json.dump(dict(sigma_mid_mm=SIG_MID, sigma_back_mm=SIG_MID * K, depth_mid_mm=85.0 - 23.75, depth_back_mm=115.2 - 23.75,
               a1=float(a1), a2=float(a2), norm=norm, domain_mm=600.0, knots=[float(v) for v in knots_l],
               mid_albedo=float(np.percentile(md[..., :3].mean(-1)[mi[..., 3] > 0.99], 50))),
          open(os.path.join(OUTD, "depth_params.json"), "w"), indent=1)
print("wrote", os.path.join(OUTD, "Troffer_L11_LensDepth.png"))
