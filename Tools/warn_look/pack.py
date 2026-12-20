"""lighting_zones r14: the pixel bed's maps into the two textures the shaders read (and a formula stand-in of the model until Blender has baked it; the same geometry as build_bed.py).
  SlotBedN.png   R, G the normal's x, y (.5 = 0), B the height over the grille (0 the socket's floor .. 1 the glass's top), A how open it is (ambient occlusion)
  SlotBedM.png   R, G, B how much of a texel is the red, the green, the blue lamp; A that share times the light inside the lamp (thick glass is bright: its middle 1, its edge about .45)
One tile = two triads across, two periods up (a brick's shift inside). Usage: /usr/bin/python3 -B pack.py <dir with bed_*.npy> <out dir>      or: pack.py formula <dir>   (writes bed_*.npy)"""
import sys, os
import numpy as np
from PIL import Image

V, HW, HH, RC, DOME, SOCK, LIP, DEEP = 1.0, .0925, .445, .075, .075, .018, .018, .065


def sd(x, y, hw, hh, r):
    qx, qy = np.abs(x) - hw + r, np.abs(y) - hh + r
    return np.hypot(np.maximum(qx, 0), np.maximum(qy, 0)) + np.minimum(np.maximum(qx, qy), 0) - r


def formula(out, N=1024, ss=2):
    n = N * ss
    gx, gy = np.meshgrid((np.arange(n) + .5) / n * 2, (np.arange(n) + .5) / n * 2 * V)
    tri = np.floor(gx); fx = gx - tri
    k3 = np.clip(np.floor(fx * 3), 0, 2)
    lx = fx - (k3 + .5) / 3
    ly = gy / V + .5 * np.mod(tri, 2); ly = (ly - np.floor(ly) - .5) * V
    d = sd(lx, ly, HW + SOCK, HH + SOCK, RC + SOCK)
    t = np.clip(-d / LIP + .5, 0, 1); t = t * t * (3 - 2 * t)
    z = -DEEP * t + .010 * np.clip(d / .05, 0, 1) * (1 - t)
    lo, hi = np.full_like(z, 1e-3), np.ones_like(z) * 1.2
    for _ in range(22):                                     # the ring the point lies on
        m = (lo + hi) / 2
        f = (np.abs(lx) / (HW * m)) ** 3.2 + (np.abs(ly) / np.maximum(HH - HW * (1 - m), 1e-3)) ** 3.2
        lo, hi = np.where(f > 1, m, lo), np.where(f > 1, hi, m)
    k = (lo + hi) / 2; glass = k <= 1
    z = np.where(glass, DOME * np.sqrt(np.clip(1 - k ** 2.4, 0, 1)), z)
    cell = 2.0 / n; gyc = 2 * V / n
    dzx = (np.roll(z, -1, 1) - np.roll(z, 1, 1)) / (2 * cell); dzy = (np.roll(z, -1, 0) - np.roll(z, 1, 0)) / (2 * gyc)
    nn = np.stack([-dzx, -dzy, np.ones_like(z)], -1); nn /= np.linalg.norm(nn, axis=-1, keepdims=True)
    # openness: how much higher the surroundings stand, over three radii
    ao = np.zeros_like(z)
    for rad, w in ((.03, .4), (.07, .35), (.14, .25)):
        a = np.zeros_like(z)
        for i in range(12):
            th = i * np.pi / 6; sx, sy = int(round(np.cos(th) * rad / cell)), int(round(np.sin(th) * rad / gyc))
            a += np.arctan(np.maximum(np.roll(z, (-sy, -sx), (0, 1)) - z, 0) / rad) / (np.pi / 2)
        ao += w * a / 12
    ao = np.clip(1 - 1.6 * ao, 0, 1)
    mask = np.stack([(k3 == i) & glass for i in range(3)], -1).astype(np.float32)
    dn = lambda a: a.reshape(N, ss, N, ss, -1).mean((1, 3)).astype(np.float32)
    for nm, a in (('mask', mask), ('normal', nn * .5 + .5), ('height', np.repeat((z * 5 + .5)[..., None], 3, -1)), ('ao', np.repeat(ao[..., None], 3, -1))):
        np.save(os.path.join(out, 'bed_%s.npy' % nm), dn(a))


def pack(src, out):
    g = lambda n: np.load(os.path.join(src, 'bed_%s.npy' % n))
    mask, nrm, hgt, ao = g('mask'), g('normal'), g('height')[..., 2], g('ao')[..., 0]
    z = (hgt - .5) / 5                                      # in P
    cov = mask.sum(-1)
    top = np.clip(z / DOME, 0, 1)
    light = cov * (.42 + .58 * top ** .8)
    n01 = nrm[..., :2]
    h01 = np.clip((z + DEEP) / (DOME + DEEP), 0, 1)
    to8 = lambda a: (np.clip(a, 0, 1) * 255 + .5).astype(np.uint8)
    N = np.dstack([to8(n01[..., 0]), to8(n01[..., 1]), to8(h01), to8(ao)]); M = np.dstack([to8(mask[..., 0]), to8(mask[..., 1]), to8(mask[..., 2]), to8(light)])
    os.makedirs(out, exist_ok=True)
    Image.fromarray(N[::-1], 'RGBA').save(os.path.join(out, 'SlotBedN.png')); Image.fromarray(M[::-1], 'RGBA').save(os.path.join(out, 'SlotBedM.png'))
    print('lit share of the area', round(float(cov.mean()), 4), 'a channel', [round(float(v), 4) for v in mask.reshape(-1, 3).mean(0)], 'mean of mask x light', round(float(light.mean()), 4), 'mean ao', round(float(ao.mean()), 3))


if __name__ == '__main__':
    if sys.argv[1] == 'formula': os.makedirs(sys.argv[2], exist_ok=True); formula(sys.argv[2])
    else: pack(sys.argv[1], sys.argv[2])
