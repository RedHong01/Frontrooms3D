"""CPU model of the L11 depth lens (FrontRoomsTrofferLensDepth.shader / .hlsl): parity checks, the flat map's lens plate
painted from the same model, the D8 view gain table and its checks (lamp_square, 2026-12-19; v2: LOD-0 reads, far fade,
painted parity, footprint-filtered plate marks; v2b, the v2 reviews' fixes: the far fade at 16 / 32 mm a pixel, the gain
table over the slide and over the part of the plate the eye sees, the walk and levels checks, a strict command line; v2c, the
owner review's: the slide fitted to the fixture's own oblique renders, the reads kept inside the cavity).
ASCII only.

Import it, or run /usr/bin/python3 sim_l11.py <command> ... (an unknown command or flag, a flag without =value or a wrong
argument count prints this and exits 2):
  parity <Troffer_L11_LensDepth.png> <depth_params.json | .mat> <Lens_E.png> [out.png] [--max-rel=0.02]
    the depth light seen straight up at every lens texel of the flat map (as the GPU samples it: sRGB decoded, bilinear,
    clamped, mip 0) against the flat map's own plate: rms, correlation, band means; out.png = flat | depth | difference.
    --max-rel: exit 1 unless the relative rms is below the bound (rebuild_l11_maps.zsh: 0.02 on the staged maps). A
    material (Troffer_L11_LensDepth.mat) in place of the json is read for the knots and layer depths the GPU will use.
  paint <Troffer_L11_LensDepth.png> <depth_params.json> <generator Lens_E.png> <out Lens_E.png>
    v2 D3: the generator's map with its lens plate (columns 0..791, all 1024 rows) replaced by this model at zero offset:
    straight(), level(composite) x marks point sampled at the atlas texel centres, grey R = G = B, sRGB 8-bit. Columns
    792..1023 (the return walls etc.) stay the generator's byte for byte. out may be the generator's own file: it is
    written through a temporary file, then re-read and checked (the drive drops writes).
  views <Troffer_L11_LensDepth.png> <depth_params.json | .mat>
    the whole plate's mean of level(composite) x marks(fw), without the D8 gain, for views 0, 30, 45, 60, 72 deg from the
    plate normal (tilted along y, the eye on either end's side, and along x) and pixel footprints fw 0, 2, 8, 16, 32 mm,
    against the straight-up mean at fw 0 (= the painted flat plate's mean, what slot 0 shows at every distance).
  gain <Troffer_L11_LensDepth.png> <depth_params.json | .mat> <out Troffer_L11_LensGain.png>
    D8: the view gain table (gain_table): GAIN_N x GAIN_N texel centres over the slide s = -V.xy / sqrt(N2 - sin^2) (what the
    layer reads depend on, linear in their shift) at -GAIN_SMAX .. GAIN_SMAX per axis; each texel the straight-up mean
    over the mean seen at s, both over the part of the plate the eye sees past the door frame; written as 16 bits of
    gain / GAIN_SCALE (R the high, G the low byte), re-read and checked; exit 1 unless the round trip holds and s = 0 is 1.
  walk <Troffer_L11_LensDepth.png> <depth_params.json | .mat> <Troffer_L11_LensGain.png>
    D8's check: a far eye walking away from the lamp (1080p, vertical FOV 76 deg, the eye 1.28 m under the plate,
    horizontal distances 0.5 .. 8 m every 0.25 m, toward the bends (the eye at +y, world -Z), the sockets (-y, +Z) and
    across (+x)): the visible plate's lens light over its flat light with the far fade applied as the shader applies it,
    (1 - w) + w lens / flat, the gain read from the table as the shader reads it (gain_lookup). Exit 1 unless every value
    is within 1 +- WALK_TOL. With a material, its _LensFarMM and _LensGainTable (N, range, scale) are the ones used, and
    its N must be the PNG's.
  levels <painted Lens_E.png> <approved Lens_E.png>
    the painted plate's linear levels inside 4 mm of the plate edge, the clips left out (mean, p50, p95), against the
    approved painted map (kit/tex/LampOpt_L11_Lens_E.png, the 12:3x calibration the level curve is rank-matched to):
    exit 1 unless the mean and the p50 are within LEVELS_TOL (1 %). The p95 sits about 3 % low (accepted: 12 even knots
    cannot follow the approved tube cores' plateau at composite .92-.96), so it is printed, not gated.

Conventions (the shader's): plate mm p = (x across, y along the legs), +y toward the U bends; the layer texture spans
+-domain/2 mm, u = x / domain + 0.5, v = y / domain + 0.5, its PNG rows from +Y (top) and columns from -X; the flat map's
lens region is columns 0..791 and rows 0..1023 of the 1024 atlas, texel i -> x = i / 791 * 510 - 255, PNG row r -> y = 262 -
r / 1023 * 524 (Atlas.uv's texel-centre mapping, _LensRegionUV). The layer texture is read at LOD 0 (v2 D1: imported
without mips, bilinear, clamped): its content is the interior already blurred by the prism scatter, so the level curve
always sees true composites. The eye's ray through plate point p meets depth h at p + s h, s = -V.xy / sqrt(N2 - sin^2) (V the
unit tangent-space view toward the eye; v2c: N2 and the socket end's share fitted to the whole fixture rendered through its
real prisms from 11 oblique eyes, fit_oblique.py), and a read past the cavity's end stays at REACH (the
pan's lit end walls). marks(x, y, fw) is the CPU twin of
FRLensPlateMarks (v2 D4) and must stay numerically identical to the HLSL: fw floored at 1e-3 mm for the box coverage, and
point sampled at or under it (painting and parity use fw 0). straight() is not clamped, as the shader's depth light is not:
where the model exceeds 1 (the bends' end, 0.27 % of the plate texels, up to 1.025 on 2026-12-19) the 8-bit flat map holds
1, the one parity residual beyond 8-bit rounding (and, on the GPU, the flat map's block compression).
"""
import json
import os
import re
import sys

import numpy as np
from PIL import Image

PLATE_W, PLATE_L = 510.0, 524.0
LIP = 2.5
LATTICE = 4.8
CONE_MEAN = np.pi / 12.0            # the mean of the cone saturate(1 - 2 r) over one lattice cell
FAR_MM = (16.0, 32.0)               # _LensFarMM's default: mm of plate per pixel where the far fade starts and ends (v2 D2;
                                    # v2b 16 / 32: at 1080p from about 3.75 to 5.3 m, at a 5K desktop's 2880 rows 6 to 8.5 m)
REGION_UV = (0.5 / 1024, 0.5 / 1024, 791.0 / 1024, 1023.0 / 1024)    # _LensRegionUV, as plate_grid() maps the texels
N2 = 1.2                            # the shader's slide s = -V.xy / sqrt(N2 - sin^2) (v2c, fitted to the fixture's oblique
                                    # renders, fit_oblique.py curve), so |s| <= 2.236
SOCKET_END = 0.75                   # the slide's share toward -y, the socket end (the caps and holders stand nearer the lens)
REACH = ((-262.0, 262.0), (-295.0, 295.0))     # FR_LENS_LO / _HI: the layer reads stay within these, mm, x and y
FLOOR, FLOOR_SOFT = 0.16, 0.06      # FR_LENS_FLOOR, _SOFT: the soft floor under the composite, coming in with the slide
FRAME_MM = 20.5                     # the door frame's face sits 20.5 mm below the plate: it hides 20.5 tan(theta) mm
HIDE_MAX = 300.0                    # gain_table: the hidden strip's cap (tan runs away edge-on; 86 degrees)
GAIN_N = 61                         # D8 v2b: the gain table's texels a side, centres at s = -GAIN_SMAX .. GAIN_SMAX (bilinear
                                    # leaves at most 0.84 % at the cell centres of the reachable |s| <= 5; 41: 1.79 %, 81: 0.45 %)
GAIN_SMAX = 2.25                    # the slide's range per axis (it ends at 2.236)
GAIN_SCALE = 4.0                    # stored as gain / GAIN_SCALE in 16 bits (R the high byte, G the low byte: bilinear stays
                                    # exact); v2c's gains: .97 .. 1.24 where a view can read, 2.04 at the table's corners
EYE_M = 1.28                        # the walk's eye: 1.28 m under the plate (the player's eye under the 2.9 m ceiling)
WALK_ROWS, WALK_FOV = 1080, 76.0    # the walk's screen: 1080 rows, vertical field of view 76 deg (the pixel at the centre)
WALK_DISTS = tuple(0.5 + 0.25 * k for k in range(31))      # horizontal distances 0.5 .. 8 m
WALK_SIDES = (("bends", "the eye at +y: the bends' end, world -Z", 0.0, 1.0),
              ("sockets", "the eye at -y: the sockets' end, world +Z", 0.0, -1.0),
              ("across", "the eye at +x: across the tubes", 1.0, 0.0))
WALK_TOL = 0.05                     # walk: every visible lens / flat within 1 +- .05
LEVELS_TOL = 0.01                   # levels: the painted plate's mean and p50 within 1 % of the approved map's


def dec(c8):
    x = np.asarray(c8, np.float64) / 255.0
    return np.where(x <= 0.04045, x / 12.92, ((x + 0.055) / 1.055) ** 2.4)


def enc(x):
    x = np.clip(x, 0.0, 1.0)
    return np.where(x <= 0.0031308, x * 12.92, 1.055 * x ** (1.0 / 2.4) - 0.055)


def read_params(path):
    """depth_params.json (make_depth_tex.py), or the depth material (make_depth_assets.py): its _LensCurve0..2 knots and
    _LensLayerMM / _LensPlateMM depths, checked against the plate this model assumes, and (material only) its _LensFarMM
    as far_mm and its _LensGainTable (N, slide range, scale, 0) as gain_table, None where the material has none."""
    if not path.endswith(".mat"):
        return json.load(open(path))
    num = r"([-+0-9.eE]+)"
    pat = re.compile(r"\s*- (_\w+): \{r: %s, g: %s, b: %s, a: %s\}\s*$" % (num, num, num, num))
    col = {}
    for line in open(path):
        m = pat.match(line)
        if m:
            col[m.group(1)] = [float(m.group(i)) for i in range(2, 6)]
    for name in ("_LensCurve0", "_LensCurve1", "_LensCurve2", "_LensLayerMM", "_LensPlateMM", "_LensRegionUV"):
        if name not in col:
            raise ValueError("%s: no %s" % (path, name))
    lm, pm, ru = col["_LensLayerMM"], col["_LensPlateMM"], col["_LensRegionUV"]
    if abs(lm[2] - LIP) > 1e-6 or abs(pm[0] - PLATE_W) > 1e-6 or abs(pm[1] - PLATE_L) > 1e-6:
        raise ValueError("%s: lip / plate %s %s differ from this model's" % (path, lm, pm))
    if max(abs(a - b) for a, b in zip(ru, REGION_UV)) > 1e-6:
        raise ValueError("%s: _LensRegionUV %s differs from the texel mapping %s" % (path, ru, REGION_UV))
    return dict(knots=col["_LensCurve0"] + col["_LensCurve1"] + col["_LensCurve2"], depth_mid_mm=lm[0],
                depth_back_mm=lm[1], domain_mm=pm[2], mid_albedo=lm[3], far_mm=col.get("_LensFarMM"),
                gain_table=col.get("_LensGainTable"))


def slide(view):
    """The shader's slide per mm of depth (FRLensSlide) for the unit tangent-space view direction (vx, vy, vz) toward the
    eye: s = -V.xy / sqrt(N2 - sin^2), toward -y SOCKET_END of it."""
    vx, vy = np.asarray(view[0], np.float64), np.asarray(view[1], np.float64)
    d = np.sqrt(np.maximum(N2 - vx * vx - vy * vy, N2 - 1.0))
    sy = -vy / d
    return -vx / d, np.where(sy < 0.0, sy * SOCKET_END, sy)


def slide_tan(s):
    """tan(theta) of the view whose slide, before SOCKET_END, has the length s (s past 2.236, where no view reaches, as edge-on)."""
    sn = np.sqrt(N2) * s / np.sqrt(1.0 + s * s)
    sn = np.minimum(sn, 0.9999)
    return sn / np.sqrt(1.0 - sn * sn)


class Layers(object):
    """The layer texture as the GPU reads it at mip 0: RGB sRGB-decoded, A linear, bilinear between texel centres, clamped."""

    def __init__(self, png, params):
        im = np.asarray(Image.open(png).convert("RGBA"), np.float64)
        self.n = im.shape[0]
        # index [j, i] with j growing with v (up) and i with u (right)
        self.R = dec(im[..., 0])[::-1]
        self.G = dec(im[..., 1])[::-1]
        self.B = dec(im[..., 2])[::-1]
        self.A = (im[..., 3] / 255.0)[::-1]
        self.p = read_params(params)
        self.knots = np.asarray(self.p["knots"], np.float64)
        self.dm = float(self.p["depth_mid_mm"])
        self.db = float(self.p["depth_back_mm"])
        self.dom = float(self.p["domain_mm"])

    def sample(self, ch, u, v):
        n = self.n
        x = u * n - 0.5
        y = v * n - 0.5
        x0 = np.floor(x)
        y0 = np.floor(y)
        fx = x - x0
        fy = y - y0
        xa = np.clip(x0, 0, n - 1).astype(int)
        xb = np.clip(x0 + 1, 0, n - 1).astype(int)
        ya = np.clip(y0, 0, n - 1).astype(int)
        yb = np.clip(y0 + 1, 0, n - 1).astype(int)
        top = ch[ya, xa] * (1 - fx) + ch[ya, xb] * fx
        bot = ch[yb, xa] * (1 - fx) + ch[yb, xb] * fx
        return top * (1 - fy) + bot * fy

    def composite_s(self, x, y, sx=0.0, sy=0.0):
        """FRLensInterior's light at plate mm (x, y) for slide (sx, sy) per mm of depth: mid + back x (1 - mid cover)."""
        um = np.clip(x + sx * self.dm, *REACH[0]) / self.dom + 0.5
        vm = np.clip(y + sy * self.dm, *REACH[1]) / self.dom + 0.5
        ub = np.clip(x + sx * self.db, *REACH[0]) / self.dom + 0.5
        vb = np.clip(y + sy * self.db, *REACH[1]) / self.dom + 0.5
        r = self.sample(self.R, um, vm)
        g = self.sample(self.G, um, vm)
        b = self.sample(self.B, ub, vb)
        c = r + b * (1.0 - g)
        lifted = 0.5 * (c + FLOOR + np.sqrt((c - FLOOR) ** 2 + FLOOR_SOFT ** 2))
        t = np.clip((np.asarray(sx, np.float64) ** 2 + np.asarray(sy, np.float64) ** 2) * 4.0, 0.0, 1.0)
        return c + (lifted - c) * t

    def composite(self, x, y, view=(0.0, 0.0, 1.0)):
        sx, sy = slide(view)
        return self.composite_s(x, y, sx, sy)

    def level(self, c):
        return np.interp(np.clip(c, 0.0, 1.0), np.linspace(0.0, 1.0, 12), self.knots)


def overlap(a0, a1, b0, b1):
    """Length of [a0, a1] inside [b0, b1] (arrays)."""
    return np.clip(np.minimum(a1, b1) - np.maximum(a0, b0), 0.0, None)


def marks(x, y, fw=0.0):
    """The plate's own marks (FRLensPlateMarks), box-filtered over a pixel footprint of fw mm (0: point sampled).
    Returns (emission factor, albedo factor)."""
    hx, hy = PLATE_W * 0.5, PLATE_L * 0.5
    ax, ay = np.abs(x), np.abs(y)
    film = np.clip(np.exp(-(hx - ax) / 45.0) * 0.8 + 0.18, 0.0, 1.0)
    corner = np.exp(-(hx - ax) / 55.0) * np.exp(-(hy - ay) / 55.0)
    cx = (x / LATTICE) % 1.0 - 0.5
    cy = (y / LATTICE) % 1.0 - 0.5
    cone = np.clip(1.0 - np.hypot(cx, cy) * 2.0, 0.0, 1.0)
    fwv = np.broadcast_to(np.asarray(fw, np.float64), np.shape(x))
    k = np.clip(fwv / (LATTICE * 0.5) - 0.5, 0.0, 1.0)
    cone = cone * (1.0 - k) + CONE_MEAN * k
    e = (1.0 - 0.15 * film) * (1.0 - 0.10 * corner) * (0.95 + 0.05 * (1.0 - cone))
    a = (1.0 - 0.06 * film) * (1.0 - 0.08 * corner) * (0.975 + 0.03 * (1.0 - cone))
    dx, dy = hx - ax, hy - ay
    w = np.maximum(fwv, 1e-3)
    h = w * 0.5
    # coverage of the pixel's box by the tray lip (within LIP of either edge, inside the plate) and by the four clips
    lipx = overlap(dx - h, dx + h, 0.0, LIP) / w
    lipy = overlap(dy - h, dy + h, 0.0, LIP) / w
    on_lip = np.clip(lipx + lipy - lipx * lipy, 0.0, 1.0)
    clip_x = overlap(dx - h, dx + h, 0.0, 9.0) / w * overlap(y - h, y + h, -5.0, 5.0) / w
    clip_y = overlap(dy - h, dy + h, 0.0, 9.0) / w * overlap(x - h, x + h, -5.0, 5.0) / w
    point = fwv <= 1e-3
    on_lip = np.where(point, (np.minimum(dx, dy) <= LIP).astype(np.float64), on_lip)
    clip_x = np.where(point, ((dx <= 9.0) & (np.abs(y) <= 5.0)).astype(np.float64), clip_x)
    clip_y = np.where(point, ((dy <= 9.0) & (np.abs(x) <= 5.0)).astype(np.float64), clip_y)
    block = np.clip(on_lip + clip_x + clip_y, 0.0, 1.0)
    return e * (1.0 - block), a * (1.0 - block) + 0.80 * block


def far_weight(fw, far=FAR_MM):
    """v2 D2: the weight both passes multiply their output by, 1 - smoothstep(far0, far1, fw) (0: slot 0's flat map alone)."""
    t = np.clip((np.asarray(fw, np.float64) - far[0]) / (far[1] - far[0]), 0.0, 1.0)
    return 1.0 - t * t * (3.0 - 2.0 * t)


def plate_grid(rows=1024, cols=792):
    r, i = np.mgrid[0:rows, 0:cols].astype(np.float64)
    x = i / (cols - 1) * PLATE_W - PLATE_W * 0.5
    y = PLATE_L * 0.5 - r / (rows - 1) * PLATE_L
    return x, y


def cell_grid(rows, cols):
    """A cell-centred plate grid (rows from +y, as the PNG's): the 1-D cell centres xc (cols) and yc (rows), the cell
    sizes dx, dy (mm) and the 2-D x, y; for means over a part of the plate (visible_weights)."""
    dx, dy = PLATE_W / cols, PLATE_L / rows
    xc = -PLATE_W * 0.5 + (np.arange(cols) + 0.5) * dx
    yc = PLATE_L * 0.5 - (np.arange(rows) + 0.5) * dy
    x, y = np.meshgrid(xc, yc)
    return xc, yc, dx, dy, x, y


def visible_weights(xc, yc, dx, dy, sx, sy, hide_x=None, hide_y=None):
    """The share of each cell of a cell_grid that the eye sees past the door frame. The frame's face sits FRAME_MM below
    the plate, so it hides the strip FRAME_MM tan(theta) mm wide (per axis) at the plate's near edge, on the eye's side: s.x < 0
    (the eye at +x) hides x > W / 2 - that, s.x > 0 the strip at -x, likewise in y; theta is the view's whose slide is s
    (slide_tan; the strip capped at HIDE_MAX), or hide_x, hide_y give the widths. Returns rows x cols weights in 0..1, exact strip
    coverage, so the means move smoothly with s."""
    uy = sy / SOCKET_END if sy < 0.0 else sy                 # the view's direction: the slide before its socket-end share
    sl = float(np.hypot(sx, uy))
    hid = min(FRAME_MM * float(slide_tan(sl)), HIDE_MAX) / sl if sl > 0.0 else 0.0
    hx = hid * abs(sx) if hide_x is None else hide_x
    hy = hid * abs(uy) if hide_y is None else hide_y
    x0, x1 = -PLATE_W * 0.5, PLATE_W * 0.5
    y0, y1 = -PLATE_L * 0.5, PLATE_L * 0.5
    if sx < 0.0:
        x1 -= hx
    elif sx > 0.0:
        x0 += hx
    if sy < 0.0:
        y1 -= hy
    elif sy > 0.0:
        y0 += hy
    wx = overlap(xc - dx * 0.5, xc + dx * 0.5, x0, x1) / dx
    wy = overlap(yc - dy * 0.5, yc + dy * 0.5, y0, y1) / dy
    return wy[:, None] * wx[None, :]


def plate_keep(x, y):
    """Inside 4 mm of the plate edge (past the 2.5 mm tray lip), the four clips left out: the region the level curve is
    rank-matched on (make_depth_tex.py) and the levels check reads."""
    dx, dy = PLATE_W * 0.5 - np.abs(x), PLATE_L * 0.5 - np.abs(y)
    clip = ((dx <= 9.0) & (np.abs(y) <= 5.0)) | ((dy <= 9.0) & (np.abs(x) <= 5.0))
    return (np.minimum(dx, dy) > 4.0) & ~clip


def straight(layers, x, y):
    """The depth light straight up (zero offset): level(composite) x the plate marks (point sampled, as at mip 0)."""
    return layers.level(layers.composite(x, y)) * marks(x, y)[0]


def parity(depth_png, params, flat_png, out=None, stats=None):
    """The depth light straight up against the flat map's plate; stats (a dict, optional) receives the numbers."""
    L = Layers(depth_png, params)
    x, y = plate_grid()
    d = straight(L, x, y)
    e = dec(np.asarray(Image.open(flat_png).convert("RGB"), np.float64)[:1024, :792]).mean(-1)
    keep = (np.minimum(PLATE_W * 0.5 - np.abs(x), PLATE_L * 0.5 - np.abs(y)) > 4.0)
    rel = np.sqrt(np.mean((d - e)[keep] ** 2)) / e[keep].mean()
    cor = np.corrcoef(d[keep], e[keep])[0, 1]
    print("parity: plate mean depth %.4f flat %.4f | rel rms %.4f | corr %.4f" % (d[keep].mean(), e[keep].mean(), rel, cor))
    for name, m in (("long edges 5-35 mm", (PLATE_W * 0.5 - np.abs(x) > 5) & (PLATE_W * 0.5 - np.abs(x) < 35)),
                    ("long edges 35-60 mm", (PLATE_W * 0.5 - np.abs(x) > 35) & (PLATE_W * 0.5 - np.abs(x) < 60)),
                    ("socket end 5-60 mm", (y < -PLATE_L * 0.5 + 60) & (y > -PLATE_L * 0.5 + 5)),
                    ("bend end 35-100 mm", (y > PLATE_L * 0.5 - 100) & (y < PLATE_L * 0.5 - 35)),
                    ("ballast valley |x| < 25", (np.abs(x) < 25) & (np.abs(y) < 200)),
                    ("tube legs", (np.abs(np.abs(x) - 152) < 20) & (np.abs(y) < 200))):
        mm = m & keep
        print("  %-24s depth/flat %.3f" % (name, d[mm].mean() / max(e[mm].mean(), 1e-9)))
    over = d > 1.0
    absd = np.abs(d - e)
    print("  max |depth - flat| %.4f (p99.9 %.4f); depth above 1 (the 8-bit map holds 1) at %d texels, max %.4f"
          % (absd[keep].max(), np.percentile(absd[keep], 99.9), int(over.sum()), d.max()))
    if out:
        diff = np.clip(0.5 + (d - e) * 1.5, 0, 1)
        row = np.concatenate([enc(e), np.ones((1024, 8)), enc(d), np.ones((1024, 8)), diff], 1)
        Image.fromarray((row * 255 + 0.5).astype(np.uint8), "L").save(out)
        print("wrote", out)
    if stats is not None:
        stats.update(rel=float(rel), corr=float(cor), mean_depth=float(d[keep].mean()), mean_flat=float(e[keep].mean()),
                     max_abs=float(absd[keep].max()), over1=int(over.sum()), max_depth=float(d.max()))
    return d, e


def paint(depth_png, params, gen_png, out_png):
    """v2 D3: out = the generator's map with its plate (columns 0..791, all 1024 rows) painted from straight(): grey,
    sRGB 8-bit; the other columns are the generator's byte for byte. Returns the plate's linear levels (1024 x 792)."""
    L = Layers(depth_png, params)
    x, y = plate_grid()
    d = straight(L, x, y)
    with Image.open(gen_png) as src:
        mode = src.mode
        orig = np.array(src)
    if mode not in ("RGB", "RGBA") or orig.shape[:2] != (1024, 1024):
        raise SystemExit("paint: %s is %s %s, not a 1024 x 1024 RGB(A) atlas" % (gen_png, mode, orig.shape))
    g8 = (enc(d) * 255.0 + 0.5).astype(np.uint8)
    im = orig.copy()
    for c in range(3):
        im[:1024, :792, c] = g8
    tmp = out_png + ".part"
    Image.fromarray(im, mode).save(tmp, format="PNG", optimize=True)
    os.replace(tmp, out_png)
    with Image.open(out_png) as chk_im:
        chk = np.asarray(chk_im)
    if chk.shape != im.shape or not np.array_equal(chk, im) or not np.array_equal(chk[:, 792:], orig[:, 792:]):
        raise SystemExit("paint: %s did not read back as written" % out_png)
    lin = dec(g8)
    print("paint: plate 792 x 1024 from %s at zero offset -> %s (re-read: as written; columns 792..1023 the generator's)"
          % (os.path.basename(depth_png), out_png))
    print("  plate (linear, as stored): mean %.4f p50 %.4f p95 %.4f | model above 1 (held at 255): %d texels, max %.4f"
          % (lin.mean(), np.percentile(lin, 50), np.percentile(lin, 95), int((d > 1.0).sum()), d.max()))
    return d


VIEW_ANGLES = (0, 30, 45, 60, 72)
VIEW_FWS = (0.0, 2.0, 8.0, 16.0, 32.0)


def views(depth_png, params, angles=VIEW_ANGLES, fws=VIEW_FWS):
    """Plate means of level(composite at the view) x marks(fw), over the 792 x 1024 plate texels, against the straight-up
    mean at fw 0; no D8 gain. Returns {(axis, angle): [ratio per fw]}."""
    L = Layers(depth_png, params)
    x, y = plate_grid()
    ref = straight(L, x, y).mean()
    mk = [marks(x, y, fw)[0] for fw in fws]
    print("views: plate mean of level(composite) x marks(fw) over the 792 x 1024 plate texels, layer texture at LOD 0, no gain")
    print("  reference: straight up at fw 0 (= the painted flat plate, slot 0 at every distance and angle): mean %.4f" % ref)
    print("  far fade w = 1 - smoothstep(%g, %g, fw) (_LensFarMM): %s" % (FAR_MM[0], FAR_MM[1], "  ".join(
        "fw %g: %.3f" % (fw, far_weight(fw)) for fw in fws)))
    print("  %-30s %5s  %s   (mean / reference)" % ("tilt (eye side)", "angle", "".join("%8s" % ("fw %g" % fw) for fw in fws)))
    out = {}
    for name, ax in (("along y, eye at +y (bends)", (0.0, 1.0)), ("along y, eye at -y (sockets)", (0.0, -1.0)),
                     ("along x, eye at +x (across)", (1.0, 0.0))):
        for ang in angles:
            s, c = np.sin(np.radians(ang)), np.cos(np.radians(ang))
            lv = L.level(L.composite(x, y, (ax[0] * s, ax[1] * s, c)))
            row = [float((lv * m).mean() / ref) for m in mk]
            out[(name, ang)] = row
            print("  %-30s %5d  %s" % (name, ang, "".join("%8.3f" % v for v in row)))
    return out


def gain_table(layers, n=GAIN_N, smax=GAIN_SMAX, rows=256, cols=198):
    """D8: for the slide s = (sx, sy) at n x n points -smax .. smax per axis, the straight-up depth light's mean over
    the visible part of the plate (visible_weights at s: the door frame hides 20.5 tan(theta) mm at the near edges) over the mean
    of level(composite at s) x marks there (fw 0, the plate on a rows x cols cell grid: the content is blurred 26-39 mm, so
    the means are converged). The shader multiplies the depth light by it, so the plate part a player sees keeps the flat
    map's mean brightness at every angle (as slot 0's flat emission does) while its picture still slides. Indexed by s, not
    by V.xy: s is what the layer reads depend on (linear in their shift) and it is defined everywhere in the square, even
    where no view reaches (as edge-on); s = 0 is 1 exactly (n odd puts a texel centre on each axis, where the
    visible strips kink). Returns the n x n gains, row j = sy, column i = sx, both from -smax."""
    if n % 2 != 1:
        raise ValueError("gain_table: n must be odd (a texel centre on s = 0)")
    xc, yc, dx, dy, x, y = cell_grid(rows, cols)
    m0 = marks(x, y)[0]
    flat = layers.level(layers.composite_s(x, y)) * m0
    s = np.linspace(-smax, smax, n)
    g = np.ones((n, n))
    for j in range(n):
        for i in range(n):
            wv = visible_weights(xc, yc, dx, dy, s[i], s[j])
            lens = layers.level(layers.composite_s(x, y, s[i], s[j])) * m0
            g[j, i] = float(np.sum(wv * flat)) / max(float(np.sum(wv * lens)), 1e-9)
    return g


def gain_write(g, out_png, scale=GAIN_SCALE):
    """The table as an RGBA8 PNG for a linear (non-sRGB), uncompressed, mipless, bilinear, clamped, NPOT-kept texture: R the
    high byte and G the low byte of round(gain / scale x 65535), B 0, A 255; PNG row 0 is the top (v = 1: sy = +smax).
    Written through a temporary file, then re-read and checked (the drive drops writes)."""
    if not (np.all(np.isfinite(g)) and g.min() > 0.0 and g.max() < scale):
        raise SystemExit("gain: the table spans %.4f .. %.4f, outside 0 .. %g (GAIN_SCALE): raise the scale" % (
            float(np.nanmin(g)), float(np.nanmax(g)), scale))
    v = np.clip(np.round(g / scale * 65535.0), 0, 65535).astype(np.uint32)
    img = np.zeros(g.shape + (4,), np.uint8)
    img[..., 0] = (v >> 8).astype(np.uint8)
    img[..., 1] = (v & 255).astype(np.uint8)
    img[..., 3] = 255
    tmp = out_png + ".tmp.png"
    Image.fromarray(img[::-1], "RGBA").save(tmp)
    os.replace(tmp, out_png)
    with Image.open(out_png) as chk_im:
        chk = np.asarray(chk_im.convert("RGBA"))
    if chk.shape != img.shape or not np.array_equal(chk, img[::-1]):
        raise SystemExit("gain: %s did not read back as written" % out_png)


def gain_read(png, scale=GAIN_SCALE):
    """The decoded table (row j = sy, column i = sx, both from -smax): (R x 256 + G) / 65535 x scale."""
    a = np.asarray(Image.open(png).convert("RGBA"), np.float64)[::-1]
    if a.shape[0] != a.shape[1]:
        raise ValueError("%s: the gain table is %d x %d, not square" % (png, a.shape[1], a.shape[0]))
    return (a[..., 0] * 256.0 + a[..., 1]) / 65535.0 * scale


def gain_lookup(t, sx, sy, n=None, smax=GAIN_SMAX):
    """The shader's FRLensGain on a decoded table t (gain_read) at slide (sx, sy) (arrays): uv = .5 + s / smax x (n - 1) /
    (2 n), n the material's _LensGainTable.x (default: the table's own size), then bilinear between the texture's texel
    centres, clamped. With n the table's size the texel centres sit at s = -smax .. smax."""
    nt = t.shape[0]
    n = float(nt if n is None else n)
    k = (n - 1.0) / (2.0 * n)
    fi = (0.5 + np.asarray(sx, np.float64) / smax * k) * nt - 0.5
    fj = (0.5 + np.asarray(sy, np.float64) / smax * k) * nt - 0.5
    i0 = np.floor(fi)
    j0 = np.floor(fj)
    a = fi - i0
    b = fj - j0
    ia = np.clip(i0, 0, nt - 1).astype(int)
    ib = np.clip(i0 + 1, 0, nt - 1).astype(int)
    ja = np.clip(j0, 0, nt - 1).astype(int)
    jb = np.clip(j0 + 1, 0, nt - 1).astype(int)
    return (t[ja, ia] * (1 - a) * (1 - b) + t[ja, ib] * a * (1 - b) + t[jb, ia] * (1 - a) * b + t[jb, ib] * a * b)


def walk(layers, gain_fn, far=FAR_MM, dists=WALK_DISTS, rows=512, cols=396):
    """D8's check (the v2 review's fade_walk): an eye EYE_M under the plate walking away from it along each of WALK_SIDES, on
    a WALK_ROWS-row screen of vertical field WALK_FOV with the lamp at its centre. At horizontal distance d: theta =
    atan(d / EYE_M) off the plate normal, the pixel footprint fw = slant x pixel angle / cos(theta) (mm of plate along the
    view), w = far_weight(fw, far); the visible part (the door frame hides the near edge's 20.5 tan(theta) mm); the lens
    light level(composite at the slide) x marks(fw) x gain_fn(view), view = (vx, vy, vz) toward the eye; the flat light
    straight(). Each value: (1 - w) + w x (visible lens mean) / (visible flat mean), what both passes and slot 0 add up to.
    Returns {side: [(d, theta deg, fw, w, value), ...]}."""
    xc, yc, dx, dy, x, y = cell_grid(rows, cols)
    flat = straight(layers, x, y)
    px = 2.0 * np.tan(np.radians(WALK_FOV * 0.5)) / WALK_ROWS
    out = {}
    for key, _, ax, ay in WALK_SIDES:
        res = []
        for d in dists:
            th = float(np.arctan2(d, EYE_M))
            fw = float(np.hypot(d, EYE_M) * px * 1000.0 / np.cos(th))
            w = float(far_weight(fw, far))
            view = (ax * np.sin(th), ay * np.sin(th), np.cos(th))
            value = 1.0
            if w > 0.0:
                sx, sy = slide(view)
                hid = FRAME_MM * np.tan(th)
                wv = visible_weights(xc, yc, dx, dy, float(sx), float(sy), hid * abs(ax), hid * abs(ay))
                lens = layers.level(layers.composite_s(x, y, sx, sy)) * marks(x, y, fw)[0] * float(gain_fn(view))
                value = (1.0 - w) + w * float(np.sum(wv * lens) / np.sum(wv * flat))
            res.append((d, np.degrees(th), fw, w, value))
        out[key] = res
    return out


def walk_print(res, tol=WALK_TOL, label="walk"):
    """Prints the walk's table; returns True when every value is within 1 +- tol."""
    print("%s: visible lens / flat seen by an eye %.2f m under the plate, %d rows, FOV %g, far fade applied; within 1 +- %g?"
          % (label, EYE_M, WALK_ROWS, WALK_FOV, tol))
    print("  sides: " + "; ".join("%s = %s" % (k, t) for k, t, _, _ in WALK_SIDES))
    keys = [k for k, _, _, _ in WALK_SIDES]
    print("  %6s %6s %7s %5s  %s" % ("d m", "theta", "fw mm", "w", "".join("%10s" % k for k in keys)))
    worst = 0.0
    for r in range(len(res[keys[0]])):
        d, th, fw, w, _ = res[keys[0]][r]
        vals = [res[k][r][4] for k in keys]
        worst = max([worst] + [abs(v - 1.0) for v in vals])
        print("  %6.2f %6.1f %7.1f %5.2f  %s" % (d, th, fw, w, "".join("%10.3f" % v for v in vals)))
    for k in keys:
        vs = [r[4] for r in res[k]]
        print("  %-8s min %.3f max %.3f" % (k, min(vs), max(vs)))
    ok = worst <= tol
    print("%s %s: max |value - 1| %.4f %s %g" % (label, "PASS" if ok else "FAIL", worst, "<=" if ok else ">", tol))
    return ok


def levels(painted_png, approved_png, tol=LEVELS_TOL):
    """The painted plate's linear levels against the approved painted map's over plate_keep (mean, p50 gated, p95 shown).
    Returns True when the mean and the p50 are within tol."""
    x, y = plate_grid()
    keep = plate_keep(x, y)
    st = []
    for p in (painted_png, approved_png):
        with Image.open(p) as im:
            a = np.asarray(im.convert("RGB"), np.float64)
        if a.shape[:2] != (1024, 1024):
            raise SystemExit("levels: %s is %s, not a 1024 x 1024 atlas" % (p, a.shape))
        e = dec(a[:1024, :792]).mean(-1)[keep]
        st.append((float(e.mean()), float(np.percentile(e, 50)), float(np.percentile(e, 95))))
    (mp, pp, qp), (ma, pa, qa) = st
    rm, rp, rq = mp / ma - 1.0, pp / pa - 1.0, qp / qa - 1.0
    ok = abs(rm) <= tol and abs(rp) <= tol
    print("levels: the plate inside 4 mm of its edge, the clips left out (%d texels), linear" % int(keep.sum()))
    print("  painted  %s: mean %.4f p50 %.4f p95 %.4f" % (painted_png, mp, pp, qp))
    print("  approved %s: mean %.4f p50 %.4f p95 %.4f" % (approved_png, ma, pa, qa))
    print("  painted / approved - 1: mean %+.4f p50 %+.4f (gated, within %g) | p95 %+.4f (shown: about 3 %% low, accepted)"
          % (rm, rp, tol, rq))
    print("levels %s" % ("PASS" if ok else "FAIL"))
    return ok


COMMANDS = {"parity": ((3, 4), ("max-rel",)), "paint": ((4,), ()), "views": ((2,), ()), "gain": ((3,), ()),
            "walk": ((3,), ()), "levels": ((2,), ())}


def _usage():
    print(__doc__)
    return 2


def _cli(argv):
    flags = {}
    args = []
    for a in argv[1:]:
        if a.startswith("-"):
            m = re.match(r"^--([^=]+)=(.+)$", a)
            if not m:
                print("sim_l11: %r is not a --name=value flag" % a)
                return _usage()
            flags[m.group(1)] = m.group(2)
        else:
            args.append(a)
    cmd, args = (args[0], args[1:]) if args else ("", [])
    if cmd not in COMMANDS:
        print("sim_l11: unknown command %r" % cmd)
        return _usage()
    counts, known = COMMANDS[cmd]
    if len(args) not in counts:
        print("sim_l11: %s takes %s arguments, not %d" % (cmd, " or ".join(str(c) for c in counts), len(args)))
        return _usage()
    for k in flags:
        if k not in known:
            print("sim_l11: %s has no flag --%s" % (cmd, k))
            return _usage()
    if cmd == "parity":
        bound = None
        if "max-rel" in flags:
            try:
                bound = float(flags["max-rel"])
            except ValueError:
                print("sim_l11: --max-rel=%s is not a number" % flags["max-rel"])
                return _usage()
        st = {}
        parity(args[0], args[1], args[2], args[3] if len(args) > 3 else None, st)
        if bound is None:
            return 0
        ok = st["rel"] < bound
        print("parity %s: rel rms %.4f %s %g (%s | %s)" % ("PASS" if ok else "FAIL", st["rel"], "<" if ok else ">=", bound,
                                                         args[0], args[2]))
        return 0 if ok else 1
    if cmd == "paint":
        paint(args[0], args[1], args[2], args[3])
        return 0
    if cmd == "views":
        views(args[0], args[1])
        return 0
    if cmd == "gain":
        L = Layers(args[0], args[1])
        n, smax, scale = GAIN_N, GAIN_SMAX, GAIN_SCALE
        gt = L.p.get("gain_table")
        if gt is not None:
            n, smax, scale = int(round(gt[0])), gt[1], gt[2]
        g = gain_table(L, n, smax)
        gain_write(g, args[2], scale)
        back = gain_read(args[2], scale)
        err = float(np.max(np.abs(back - g)))
        c0 = float(gain_lookup(back, 0.0, 0.0, n, smax))
        print("gain table %d x %d over the slide -%g .. %g -> %s: range %.4f .. %.4f, at s = 0 %.6f, scale %g, 16-bit round"
              " trip max %.2e" % (n, n, smax, smax, args[2], g.min(), g.max(), c0, scale, err))
        print("  along the walk's sides (the view theta off the normal; the lookup as the shader's):")
        for ang in (30, 45, 60, 66, 70, 72, 74, 76, 78, 80):
            sn, cs = np.sin(np.radians(ang)), np.cos(np.radians(ang))
            vals = []
            for _, _, ax, ay in WALK_SIDES:
                sx, sy = slide((ax * sn, ay * sn, cs))
                vals.append(float(gain_lookup(back, sx, sy, n, smax)))
            print("  %2d deg: %s" % (ang, "  ".join("%s %.3f" % (k, v) for (k, _, _, _), v in zip(WALK_SIDES, vals))))
        return 0 if err < 1e-3 and abs(c0 - 1.0) < 1e-3 else 1
    if cmd == "walk":
        L = Layers(args[0], args[1])
        n, smax, scale = None, GAIN_SMAX, GAIN_SCALE
        far = FAR_MM
        gt = L.p.get("gain_table")
        if gt is not None:
            n, smax, scale = gt[0], gt[1], gt[2]
        if L.p.get("far_mm") is not None:
            far = tuple(L.p["far_mm"][:2])
        t = gain_read(args[2], scale)
        if n is not None and int(round(n)) != t.shape[0]:
            print("walk FAIL: %s is %d x %d, the material's _LensGainTable says %g" % (args[2], t.shape[0], t.shape[0], n))
            return 1
        print("walk: far fade %g / %g mm, gain table %s (%d x %d, range %g, scale %g)" % (
            far[0], far[1], args[2], t.shape[0], t.shape[0], smax, scale))
        res = walk(L, lambda view: gain_lookup(t, *slide(view), n=n, smax=smax), far)
        return 0 if walk_print(res) else 1
    if cmd == "levels":
        return 0 if levels(args[0], args[1]) else 1
    return _usage()


if __name__ == "__main__":
    sys.exit(_cli(sys.argv))
