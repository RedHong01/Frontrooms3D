"""The pursuer's finer body for Unreal: the same figure from the same script, with real folds, seams and fingers.

Runs creatures/relay_night_shift.py of the modelling kit with finer shells. The skeleton, the pose keys, the heights,
the lens and the material slots are that script's own and stay as they are; only the surface between them is new.

  Blender -b --factory-startup --python Tools/UnrealMigration/build_relay_fine_body.py -- \
      --kit <Unity project>/Tools/Blender/frontrooms_kit --out-root <empty folder> --work <folder> [--no-bake] [--previews]

Outputs, under the out root: Assets/Resources/Creatures/Relay_NightShift.fbx (three levels of detail) with its two json
files, and Assets/Resources/Surfaces/Textures/Creature_*.png for the new UV layout. prepare_relay_lods.py takes the FBX.
"""

import math
import os
import sys

import bmesh
import bpy
import numpy as np
from mathutils import Vector

# Subdivisions of the original shells, and how far the finer ones go on from there.
FINER = {"coverall torso": 4, "coverall legs": 3, "coverall arms": 3, "hood neck": 3, "glove": 2, "boot": 2}

# Name, category, kept in the mesh, triangles in the first level of detail.
PARTS = [
    ("coverall torso", "cloth", True, 10500), ("coverall legs", "cloth", True, 10000),
    ("coverall arms", "cloth", True, 10000), ("hood shell", "cloth", True, 8000),
    ("hood hem", "cloth", True, 2600), ("hood neck", "neck", True, 4600), ("collar", "cloth", True, 2200),
    ("glove l fingers", "glove", True, 3600), ("glove r fingers", "glove", True, 3600),
    ("glove l palm", "glove", True, 1300), ("glove r palm", "glove", True, 1300), ("glove", "glove", True, 900),
    ("boot l sole", "boot", True, 700), ("boot r sole", "boot", True, 700), ("boot", "boot", True, 1900),
    ("tape", "tape", True, 620), ("tool belt", "belt", True, 1000), ("pouch flap", "belt", True, 420),
    ("pouch", "belt", True, 800), ("tool handle", "belt", True, 180), ("key clip", "steel", True, 108),
    ("key ring", "brass", True, 640), ("key ", "brass", True, 260), ("drawcord", "cord", True, 420),
    ("aglet", "steel", True, 120), ("name patch", "patch", True, 124), ("opal lens", "lens", True, 3000),
    ("hood seam", "cloth", True, 420), ("neck seam", "neck", True, 420), ("back yoke seam", "cloth", True, 700),
    ("action pleat", "cloth", True, 420), ("zip placket", "cloth", True, 900), ("pocket flap", "cloth", True, 420),
    # The folds are in the cloth itself now.
    ("strain crease", "cloth", False, 0),
]
# Strips that lie on a shell move with it, vertex for vertex.
LIES_ON = {"zip placket": "coverall torso", "pocket flap": "coverall torso", "back yoke seam": "coverall torso",
           "action pleat": "coverall torso", "tool belt": "coverall torso", "neck seam": "hood neck",
           "hood seam": "hood shell", "tape wrist": "coverall arms", "tape ankle": "coverall legs"}
LOWER = {5500: 24000, 2200: 7500}
# Where today's keys and pouch swing from (Relay_NightShift_Poses.json). The original measures them on the parts' vertices, which are
# spread otherwise here, and the pose file is to stay as it is.
PIVOTS = {"keyring": (0.28754, 0.00544, 1.78930), "pouch": (-0.34699, 0.05941, 1.86873)}


def arguments():
    given = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
    if "--kit" not in given:
        raise SystemExit("--kit <Unity project>/Tools/Blender/frontrooms_kit is required")
    at = given.index("--kit")
    return given[at + 1], given[:at] + given[at + 2:]


KIT, REST = arguments()
sys.path[:0] = [KIT, os.path.join(KIT, "creatures")]

import creature_lib as cl  # noqa: E402
import creature_rig as cr  # noqa: E402
import giant_b_night_shift as gb  # noqa: E402
import relay_night_shift as relay  # noqa: E402

original = {name: getattr(module, name) for module, names in (
    (cl, ("skin_body", "decimate_to")), (cr, ("smooth_weights",)), (gb, ("loop_tube", "ray", "strip")),
    (relay, ("skeleton", "build_bind_body", "rebuild_neck", "decimate", "smart_uv", "compute_weights", "hood_deep"))) for name in names}
smooth_twin = {}     # fine shell -> the original's own shell, for everything that is hung on it by a ray


# ------------------------------------------------------------------ numbers in space
def noise(points, scale, seed):
    """Smooth noise between -1 and 1 with bumps about 1 / scale metres wide."""
    q = points * scale
    cell = np.floor(q).astype(np.int64)
    f = q - cell
    f = f * f * f * (f * (f * 6 - 15) + 10)
    out = np.zeros(len(points))
    for corner in range(8):
        step = np.array([corner & 1, corner >> 1 & 1, corner >> 2 & 1])
        c = cell + step
        h = (c[:, 0] * 374761393 + c[:, 1] * 668265263 + c[:, 2] * 2147483647 + seed * 1274126177) & 0xffffffff
        h = ((h ^ (h >> 13)) * 1274126177) & 0xffffffff
        value = ((h ^ (h >> 16)) & 0xffff) / 32767.5 - 1.0
        out += value * np.prod(np.where(step, f, 1 - f), axis=1)
    return out


def crest(u):
    """Cloth pushed together: broad round tops with narrow valleys at whole numbers; its mean is zero."""
    return 2.0 * np.abs(np.sin(np.pi * u)) ** 0.55 - 1.48


def bump(x, width):
    return np.exp(-(x / width) ** 2)


def ramp(x, a, b):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t * t * (3 - 2 * t)


def unit(v):
    return v / np.maximum(np.linalg.norm(v, axis=-1, keepdims=True), 1e-9)


class Limb:
    """How far along a chain of joints a point lies, and on which side of it."""

    def __init__(self, joints, names):
        self.p = np.array([joints[n][0] for n in names], dtype=float)
        self.at = dict(zip(names, np.concatenate([[0], np.cumsum(np.linalg.norm(np.diff(self.p, axis=0), axis=1))])))

    def locate(self, q):
        best, s, away, axis = np.full(len(q), 1e9), np.zeros(len(q)), np.zeros((len(q), 3)), np.zeros((len(q), 3))
        start = 0.0
        for a, b in zip(self.p, self.p[1:]):
            length = np.linalg.norm(b - a)
            d = (b - a) / length
            t = np.clip((q - a) @ d, 0, length)
            off = q - a - t[:, None] * d
            r = np.linalg.norm(off, axis=1)
            closer = r < best
            best = np.where(closer, r, best)
            s = np.where(closer, start + t, s)
            away[closer], axis[closer] = off[closer], d
            start += length
        return s, unit(away), axis


# ------------------------------------------------------------------ the folds
def fold_sleeve(q, limb, elbow, cuff, crook, scale, seed):
    s, away, axis = limb.locate(q)
    side = unit(np.cross(axis, crook))
    inward, across = np.sum(away * unit(np.cross(side, axis)), axis=1), np.sum(away * side, axis=1)
    outer = (1 - inward) / 2
    warp = 0.55 * noise(q, 5 / scale, seed) + 0.28 * noise(q, 12 / scale, seed + 1)
    strength = 0.65 + 0.45 * noise(q, 4 / scale, seed + 2)
    # Creases meet in the crook of the joint and fan out round it.
    t = s - limb.at[elbow]
    joint = bump(t, 0.17 * scale) * (0.35 + 0.65 * (1 - outer))
    h = 0.0085 * joint * crest(t / ((0.036 + 0.050 * outer) * scale) + warp + 0.35 * across)
    # The cloth stands in rolls above the tape.
    up = limb.at[cuff] - s
    roll = bump(up, 0.115 * scale) * ramp(up, 0.035, 0.065)
    h += 0.0075 * roll * strength * crest(up / (0.036 * scale) + 1.5 * warp + 0.45 * across)
    # Long drag lines wind down the rest of the limb.
    turn = np.arctan2(across, inward) / (2 * np.pi)
    h += 0.0042 * (1 - joint) * (1 - roll) * strength * crest(s / (0.125 * scale) + turn + 1.3 * warp)
    return h * (0.12 + 0.88 * ramp(np.abs(up), 0.035, 0.065))      # flat under the tape


def fold_torso(q, joints, seed):
    names = ["crotch", "pelvis", "belly", "chest", "shoulders", "shrug"]
    limb = Limb(joints, names)
    s, away, _ = limb.locate(q)
    front = np.clip(-away[:, 1], 0, 1)
    back = np.clip(away[:, 1], 0, 1)
    warp = 0.60 * noise(q, 3.4, seed) + 0.30 * noise(q, 8.5, seed + 1)
    strength = 0.65 + 0.45 * noise(q, 3.0, seed + 2)
    # It bends forward, so the belly is pushed together and the back is taut.
    t = s - limb.at["belly"] - 0.03
    h = 0.0100 * bump(t, 0.24) * (0.22 + 0.78 * front) * strength * crest(t / 0.072 + 1.25 * warp + 0.35 * away[:, 0])
    # Bloused over the belt, drawn in under it.
    belt = s - (limb.at["pelvis"] + 0.19)
    h += 0.010 * bump(np.abs(belt) - 0.105, 0.045) - 0.006 * bump(belt, 0.05)
    # Pulled from the arm sockets across chest and back.
    shoulders = np.array(joints["shoulders"][0])
    for sx in (1, -1):
        centre = shoulders + np.array([sx * 0.33, 0.02, -0.10])
        d = q - centre
        r = np.hypot(d[:, 0], d[:, 2])
        angle = np.arctan2(d[:, 2], -sx * d[:, 0])
        h += 0.0062 * ramp(r, 0.05, 0.15) * (1 - ramp(r, 0.24, 0.46)) * (q[:, 0] * sx > 0) * \
            crest(angle * 5.5 / np.pi + 0.8 * warp)
    # Hangs in shallow pleats down the back.
    fall = ramp(s, limb.at["belly"] - 0.05, limb.at["belly"] + 0.15) * (1 - ramp(s, limb.at["shoulders"] - 0.12, limb.at["shoulders"]))
    h += 0.0045 * back * fall * strength * crest(q[:, 0] / 0.095 + 0.9 * warp)
    # Creased over the shoulder blades, where low ceilings hold the shrug down.
    h += 0.0045 * bump(s - limb.at["shoulders"], 0.12) * back * crest((s - limb.at["shoulders"]) / 0.062 + 0.8 * warp)
    return h


def fold_legs(q, joints, seed):
    h = np.zeros(len(q))
    for side, sx in (("l", 1), ("r", -1)):
        limb = Limb(joints, [n + side for n in ("seat_", "hip_", "thigh_", "knee_", "calf_", "tape_", "hem_")])
        mine = (q[:, 0] >= 0) == (sx > 0)
        p = q[mine]
        f = fold_sleeve(p, limb, "knee_" + side, "tape_" + side, np.array([0.0, 1.0, 0.0]), 1.35, seed + sx)
        # Whiskers from the crotch over the front of the thigh.
        crotch = np.array(joints["seat_l"][0]) * np.array([0, 1, 1]) + np.array([0, -0.06, -0.20])
        d = p - crotch
        r = np.hypot(d[:, 0], d[:, 2])
        angle = np.arctan2(d[:, 2], np.abs(d[:, 0]))
        f += 0.0070 * ramp(r, 0.05, 0.13) * (1 - ramp(r, 0.20, 0.42)) * crest(angle * 6.0 / np.pi + 0.7 * noise(p, 5, seed + 9))
        h[mine] = f
    return h


def fold_neck(q, joints, seed):
    names = list(joints)
    limb = Limb(joints, names)
    s, away, axis = limb.locate(q)
    side = unit(np.cross(axis, np.array([0.0, 1.0, 0.3])))
    warp = 0.55 * noise(q, 7, seed) + 0.25 * noise(q, 17, seed + 1)
    # A sleeve that lengthens and shortens keeps the rings it is pushed into.
    return 0.0052 * (0.7 + 0.4 * noise(q, 5, seed + 2)) * crest(s / 0.056 + warp + 0.3 * np.sum(away * side, axis=1))


def fold_glove(q, joints, name, seed):
    if "cuff" in name:
        limb = Limb(joints, ["in", "w", "p"])
        s, _, _ = limb.locate(q)
        return 0.0026 * crest(s / 0.024 + 0.8 * noise(q, 14, seed)) + 0.0010 * noise(q, 40, seed + 1)
    h = 0.0011 * noise(q, 32, seed)
    # Leather creases across the fingers at their joints.
    for joint, (at, radius) in joints.items():
        if joint[0] == "f" and joint[2] in "12" and len(joint) == 3:
            before, after = np.array(joints[joint[:2] + str(int(joint[2]) - 1)][0]), np.array(joints[joint[:2] + str(int(joint[2]) + 1)][0])
            along = unit(after - before)
            d = q - np.array(at)
            near = np.linalg.norm(d, axis=1) < radius * 2.0
            t = d @ along
            h -= near * 0.0016 * (bump(t, 0.0030) + 0.7 * bump(t - 0.0085, 0.0024) + 0.7 * bump(t + 0.0085, 0.0024))
    return h


def fold(obj, name, joints):
    mesh = obj.data
    count = len(mesh.vertices)
    q, normal = np.empty(count * 3), np.empty(count * 3)
    mesh.vertices.foreach_get("co", q)
    mesh.vertex_normals.foreach_get("vector", normal)
    q, normal = q.reshape(-1, 3), normal.reshape(-1, 3)
    seed = sum(ord(c) for c in name)
    crumple = 0.0009 * noise(q, 38, seed + 20) + 0.0005 * noise(q, 85, seed + 21)
    if name == "coverall torso":
        h = fold_torso(q, joints, seed) + crumple
    elif name == "coverall legs":
        h = fold_legs(q, joints, seed) + crumple
    elif name == "coverall arms":
        h = np.zeros(count)
        for side, sx in (("l", 1), ("r", -1)):
            limb = Limb(joints, [n + side for n in ("sh_", "upper_", "bunch_a_", "elbow_", "bunch_b_", "fore_", "cinch_", "sleeve_")])
            mine = (q[:, 0] >= 0) == (sx > 0)
            socket, elbow, wrist = (np.array(joints[n + side][0]) for n in ("sh_", "elbow_", "sleeve_"))
            h[mine] = fold_sleeve(q[mine], limb, "elbow_" + side, "cinch_" + side, unit((socket + wrist) / 2 - elbow), 1.0, seed + sx)
        h += crumple
    elif name == "hood neck":
        h = fold_neck(q, joints, seed) + crumple
    elif name.startswith("glove"):
        h = fold_glove(q, joints, name, seed)
    else:                                    # boot
        ankle, instep = np.array(joints["a"][0]), np.array(joints["i"][0])
        d = np.linalg.norm(q - (ankle * 0.45 + instep * 0.55), axis=1)
        h = 0.0034 * bump(d, 0.085) * crest((q[:, 2] - instep[2]) / 0.021 + 0.8 * noise(q, 11, seed)) + 0.0007 * noise(q, 30, seed)
    q += normal * h[:, None]
    mesh.vertices.foreach_set("co", q.ravel())
    mesh.update()


# ------------------------------------------------------------------ the finer shells
def finer_by(name):
    return next((extra for part, extra in FINER.items() if name.startswith(part)), 0)


def own_uv(obj):
    """Islands cut on the smooth shell, in metres. The folds come later and may not tear them."""
    original["smart_uv"](obj)
    a = relay.uv_array(obj)
    layer = obj.data.uv_layers.active
    layer.name = "UVMap"
    flat = solid = 0.0
    for polygon in obj.data.polygons:
        loops = list(polygon.loop_indices)
        solid += polygon.area
        x, y = a[loops, 0], a[loops, 1]
        flat += abs(0.5 * float(np.dot(x, np.roll(y, -1)) - np.dot(y, np.roll(x, -1))))
    relay.set_uv_array(obj, a * math.sqrt(solid / max(flat, 1e-12)))
    obj["fr_own_uv"] = True


def trousers(joints, bones):
    """Both legs in one piece up to the belt. In the original they end under the torso, a line across the hips at eye height."""
    seat, hip = ((np.array(joints[n + "l"][0]) + np.array(joints[n + "r"][0])) / 2 for n in ("seat_", "hip_"))
    up = unit((seat - hip)[None])[0]
    pelvis = seat - up * 0.08
    whole = {"waist": (tuple(pelvis + up * 0.36), (0.235, 0.195)), "belt": (tuple(pelvis + up * 0.20), (0.297, 0.250)),
             "seat": (tuple(pelvis + up * 0.06), (0.300, 0.250))}
    whole.update((k, v) for k, v in joints.items() if not k.startswith("seat_"))
    kept = [b for b in bones if not b[0].startswith("seat_")]
    return whole, [("waist", "belt"), ("belt", "seat"), ("seat", "hip_l"), ("seat", "hip_r")] + kept


def jacket(joints):
    """The torso ends inside the trousers."""
    return {k: (p, tuple(x * {"crotch": 0.55, "pelvis": 0.78}.get(k, 1.0) for x in r)) for k, (p, r) in joints.items()}


def sleeves(joints, bones):
    """Sleeves that come out of the shoulders. The original's begin in a round end, like the arms of a doll."""
    sockets = {s: np.array(joints["sh_" + s][0]) for s in "lr"}
    middle = (sockets["l"] + sockets["r"]) / 2
    whole = {"yoke_" + s: (tuple(at + (middle - at) * 0.62 - np.array([0, 0, 0.035])), 0.150) for s, at in sockets.items()}
    whole.update(joints)
    return whole, [("yoke_" + s, "sh_" + s) for s in "lr"] + list(bones)


def skin_body(kit, joints, bones, slot, subdiv=2, name="body", smooth=True):
    extra = finer_by(name)
    authored = joints
    if name == "coverall legs":
        joints, bones = trousers(joints, bones)
    elif name == "coverall arms":
        joints, bones = sleeves(joints, bones)
    elif name == "coverall torso":
        joints = jacket(joints)
    twin = original["skin_body"](kit, joints, bones, slot, subdiv, name, smooth)
    if not extra:
        return twin
    kit.parts.remove(twin)
    twin.name = "smooth twin"
    fine = original["skin_body"](kit, joints, bones, slot, subdiv, name, smooth)
    own_uv(fine)
    more = fine.modifiers.new("finer", "SUBSURF")
    more.levels = more.render_levels = extra
    bpy.context.view_layer.objects.active = fine
    bpy.ops.object.modifier_apply(modifier=more.name)
    fold(fine, name, authored)
    smooth_twin[fine.name] = twin
    return fine


def decimate_to(obj, most):
    # The limits of the original are for its own shells.
    twin = smooth_twin.get(obj.name)
    return original["decimate_to"](twin, most) if twin else 0


def ray(objs, origin, direction, fallback=None):
    # Belt, pouch and keys hang where they always did, not a fold further in or out.
    return original["ray"]([smooth_twin.get(o.name, o) for o in objs], origin, direction, fallback)


def strip(kit, src, planes, keep, offset, thickness, slot, name="strip"):
    """The original's strip. The knife leaves slivers in a fine shell, and an even thickness would draw them out to spikes."""
    made = original["strip"](kit, src, planes, keep, offset, thickness, slot, name)
    bm = bmesh.new()
    bm.from_mesh(made.data)
    bmesh.ops.remove_doubles(bm, verts=bm.verts, dist=0.0012)
    bmesh.ops.dissolve_degenerate(bm, edges=bm.edges, dist=0.0006)
    bm.normal_update()
    bm.to_mesh(made.data)
    bm.free()
    for modifier in made.modifiers:
        if modifier.type == "SOLIDIFY":
            modifier.use_even_offset = False
            modifier.use_quality_normals = True
    return made


def loop_tube(kit, pts, radius, slot, normal, verts=10, name="loop"):
    """The original's loops with three points for each of its own, on a curve through them."""
    n, fine = len(pts), 3 if name != "key ring" else 2
    radii = radius if isinstance(radius, (list, tuple)) else [radius] * n
    p, r = [], []
    for i in range(n):
        a, b, c, d = (pts[(i + k) % n] for k in (-1, 0, 1, 2))
        ra, rb, rc, rd = (radii[(i + k) % n] for k in (-1, 0, 1, 2))
        for k in range(fine):
            t = k / fine
            w = (-t ** 3 + 2 * t * t - t, 3 * t ** 3 - 5 * t * t + 2, -3 * t ** 3 + 4 * t * t + t, t ** 3 - t * t)
            p.append((a * w[0] + b * w[1] + c * w[2] + d * w[3]) * 0.5)
            r.append((ra * w[0] + rb * w[1] + rc * w[2] + rd * w[3]) * 0.5)
    tube = original["loop_tube"](kit, p, r, slot, normal, verts * 2 if name != "key ring" else 10, name)
    if name in ("collar", "hood hem"):
        ruffle(tube, 0.0042 if name == "collar" else 0.0016, 22 if name == "collar" else 60)
    return tube


def ruffle(obj, height, scale):
    mesh = obj.data
    q, normal = np.empty(len(mesh.vertices) * 3), np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", q)
    mesh.vertex_normals.foreach_get("vector", normal)
    q, normal = q.reshape(-1, 3), normal.reshape(-1, 3)
    q += normal * (height * (noise(q, scale, 5) + 0.5 * noise(q, scale * 2.3, 6)))[:, None]
    mesh.vertices.foreach_set("co", q.ravel())
    mesh.update()


def hood_deep(kit, H, R, half, lens, k, **_):
    made = original["hood_deep"](kit, H, R, half, lens, k, n=144, shell_rings=38, band_rings=16)
    shell = made["shell"]
    mesh = shell.data
    q, normal = np.empty(len(mesh.vertices) * 3), np.empty(len(mesh.vertices) * 3)
    mesh.vertices.foreach_get("co", q)
    mesh.vertex_normals.foreach_get("vector", normal)
    q, normal = q.reshape(-1, 3), normal.reshape(-1, 3)
    own_uv(shell)
    local = (q - np.array(H)) @ np.array(R)      # the hood's own frame: y runs back from the opening
    cloth = ramp(local[:, 1], 0.03, 0.12)
    warp = 0.6 * noise(q, 5, 71) + 0.3 * noise(q, 12, 72)
    # Slack where it hangs on the neck, gathered lines running back from the drawn opening, and nothing on the mouth itself.
    slack = ramp(local[:, 1], 0.10, 0.24) * (1 - ramp(local[:, 2], -0.02, 0.16))
    angle = np.arctan2(local[:, 2], local[:, 0])
    gather = ramp(local[:, 1], 0.02, 0.07) * (1 - ramp(local[:, 1], 0.12, 0.24))
    h = cloth * (0.0055 * slack * crest(local[:, 2] / 0.062 + 1.1 * warp) + 0.0035 * noise(q, 4.5, 73) + 0.0008 * noise(q, 36, 74))
    h += 0.0034 * gather * crest(angle * 11 / np.pi + 1.4 * warp)
    q += normal * h[:, None]
    mesh.vertices.foreach_set("co", q.ravel())
    mesh.update()
    return made


def build_deep_lens(kit, W_org, R, org, n=81):
    """The original's ribbed glass and sleeve of lit cloth with more rings. Same outline, same depths, same disc of UVs."""
    bm = bmesh.new()
    del relay.LENS_UV[:]

    def vert(p, rho, t):
        relay.LENS_UV.append((0.5 + 0.5 * rho * math.cos(t), 0.5 + 0.5 * rho * math.sin(t)))
        return bm.verts.new(tuple(p - org))
    angles = [2 * math.pi * i / n for i in range(n)]
    rise = relay.LENS_RIM - relay.LENS_APEX
    centre = vert(Vector((0, relay.LENS_APEX, 0)), 0.0, 0.0)
    rows = []
    for f in (0.12, 0.24, 0.36, 0.48, 0.60, 0.72, 0.82, 0.90, 0.96, 1.0):
        y = relay.LENS_RIM - rise * (1.0 - f * f)
        rows.append([vert(relay.lens_point(f, t, y), relay.DOME_UV * f, t) for t in angles])
    rim = [relay.lens_point(1.0, t, relay.LENS_RIM) for t in angles]
    outer, mid = relay.hood_outline(n, 0.016), relay.hood_outline(n, 0.020)
    mid = [Vector((o.x, 0.0, o.z)) * (1.0 + 0.055 * math.cos(9 * t)) for o, t in zip(mid, angles)]
    for k in range(1, 9):
        a = k / 8
        ring = []
        for i, t in enumerate(angles):
            # A curve from the rim of the glass through the pleats to the hem.
            w = ((1 - a) * (1 - 2 * a), 4 * a * (1 - a), a * (2 * a - 1))
            p = rim[i] * w[0] + mid[i] * w[1] + outer[i] * w[2]
            y = relay.LENS_RIM * w[0] + 0.058 * w[1] + 0.012 * w[2]
            rho = relay.DOME_UV * w[0] + 0.82 * w[1] + 1.0 * w[2]
            ring.append(vert(Vector((p.x, y, p.z)), rho, t))
        rows.append(ring)
    faces = []
    for i in range(n):
        j = (i + 1) % n
        faces.append(bm.faces.new((centre, rows[0][i], rows[0][j])))
        for a, b in zip(rows, rows[1:]):
            faces.append(bm.faces.new((a[i], b[i], b[j], a[j])))
    bmesh.ops.recalc_face_normals(bm, faces=faces)
    for face in faces:
        face.normal_update()
        middle = face.calc_center_median()
        if face.normal.dot(Vector((-middle.x, -1.0, -middle.z - org.z))) < 0:
            face.normal_flip()
    obj = kit._new_object("opal lens", bm, relay.LENS, "decal", "xz")
    kit._place(obj, W_org, gb.deg(R))
    return obj


def build_glove(kit, _, wrist_in, wrist, d, palm, thumb_hint, name, k=gb.KG, curl=1.0, spread=1.0):
    """The original's glove on the same points, with joints in the fingers, a heel to the thumb and padded knuckles."""
    d = d.normalized()
    n = (palm - d * palm.dot(d)).normalized()
    s = n.cross(d).normalized()
    thumb = s if s.dot(thumb_hint) > 0 else -s
    cl.skin_body(kit, {"in": (tuple(wrist_in), 0.042 * k), "w": (tuple(wrist), 0.046 * k),
                       "p": (tuple(wrist + d * 0.04 * k), 0.044 * k)},
                 [("in", "w"), ("w", "p")], gb.GLOVE, subdiv=2, name=name + " cuff")
    turn = gb.deg(gb.basis(s, n, d))
    hand = kit.soft_box((0.098 * k, 0.046 * k, 0.096 * k), wrist + d * 0.059 * k - n * 0.002 * k, gb.GLOVE,
                        radius=0.026 * k, segments=56, rings=34, puff=0.004 * k, rot=turn, name=name + " palm")
    pads = [((0.0215, 0.019, 0.034), d * 0.099 + thumb * off - n * 0.007) for off in (0.034, 0.0115, -0.0115, -0.033)]
    pads += [((0.031, 0.029, 0.060), d * 0.052 + thumb * 0.029 + n * 0.012), ((0.025, 0.026, 0.064), d * 0.056 - thumb * 0.029 + n * 0.010),
             ((0.052, 0.042, 0.050), d * 0.024)]
    extra = [kit.soft_box(tuple(a * k * 1.6 for a in size), wrist + at * k, gb.GLOVE, radius=0.05, segments=24, rings=14,
                          rot=turn, name=name + " palm pad") for size, at in pads]
    for pad in extra:
        kit.parts.remove(pad)
    bpy.context.view_layer.update()
    for part in [hand] + extra:
        relay.finish_part(part)
    united = relay.join([hand] + extra, name + " palm")
    remesh = united.modifiers.new("one skin", "REMESH")
    remesh.mode = "VOXEL"
    remesh.voxel_size = 0.0036
    soft = united.modifiers.new("soft", "SMOOTH")
    soft.factor, soft.iterations = 0.7, 16
    relay.finish_part(united)
    if united not in kit.parts:
        kit.parts.append(united)

    joints, bones = {}, []
    for i, (off, ls) in enumerate(((0.034, 0.93), (0.0115, 1.0), (-0.0115, 0.95), (-0.033, 0.80))):
        k0 = wrist + (d * 0.106 + thumb * off * spread - n * 0.004) * k
        fan = thumb * off * (spread - 1.0) * 0.8
        k1 = k0 + (d * (0.044 + 0.010 * (1 - curl)) + n * 0.012 * curl + fan) * ls * k
        k2 = k1 + (d * (0.024 + 0.024 * (1 - curl)) + n * 0.024 * curl + fan) * ls * k
        k3 = k2 + (d * (0.006 + 0.020 * (1 - curl)) + n * 0.022 * curl + fan * 0.5) * ls * k
        back = k0 - d * 0.018 * k
        thick = 1.0 if i < 3 else 0.92
        row = [("b", back, 0.0128), ("0", k0, 0.0136), ("m", k0.lerp(k1, 0.52), 0.0124), ("1", k1, 0.0134),
               ("n", k1.lerp(k2, 0.52), 0.0117), ("2", k2, 0.0125), ("o", k2.lerp(k3, 0.55), 0.0113), ("3", k3, 0.0104)]
        for tag, p, r in row:
            joints["f%d%s" % (i, tag)] = (tuple(p), r * k * thick)
        bones += [("f%d%s" % (i, a[0]), "f%d%s" % (i, b[0])) for a, b in zip(row, row[1:])]
    t0 = wrist + (d * 0.035 + thumb * 0.032 + n * 0.010) * k
    t1 = t0 + (d * 0.035 + thumb * 0.020 + n * 0.020) * k
    t2 = t1 + (d * 0.026 + thumb * 0.002 + n * 0.020) * k
    row = [("0", t0, 0.0185), ("m", t0.lerp(t1, 0.55), 0.0158), ("1", t1, 0.0168), ("n", t1.lerp(t2, 0.55), 0.0146), ("2", t2, 0.0130)]
    for tag, p, r in row:
        joints["t" + tag] = (tuple(p), r * k)
    bones += [("t" + a[0], "t" + b[0]) for a, b in zip(row, row[1:])]
    cl.skin_body(kit, joints, bones, gb.GLOVE, subdiv=2, name=name + " fingers")
    return wrist + (d * 0.20 + n * 0.03) * k


def rebuild_neck(kit, parts, X):
    """The seam up the neck has to lie on the sleeve that is kept, not on the one it replaces."""
    neck = original["rebuild_neck"](kit, parts, X)
    for part in [o for o in parts if o.name.startswith("neck seam")]:
        parts.remove(part)
        if part in kit.parts:
            kit.parts.remove(part)
        bpy.data.objects.remove(part, do_unlink=True)
    root, ctrl, end = X["neck_root"], X["neck_ctrl"], X["neck_end"]
    sideways = (ctrl - root).cross(end - root).normalized()
    convex = -(root - ctrl * 2 + end)
    samples = [(gb.bezier(root, ctrl, end, j / 24), j / 24) for j in range(25)]

    def on_top(co):
        q, t = min(samples, key=lambda st: (st[0] - co).length)
        along = (gb.bezier(root, ctrl, end, min(1, t + 0.02)) - gb.bezier(root, ctrl, end, max(0, t - 0.02))).normalized()
        return (co - q).dot((convex - along * convex.dot(along)).normalized()) > 0.0
    seam = strip(kit, neck, [(root + sideways * 0.0065, sideways), (root - sideways * 0.0065, -sideways)], on_top,
                    0.0, 0.003, relay.TWILL, name="neck seam")
    parts.append(seam)
    return neck


def build_bind_body(kit, bind):
    parts, shift = original["build_bind_body"](kit, bind)
    patch = next(o for o in parts if o.name.startswith("name patch"))
    patch.location += patch.matrix_world.to_3x3().col[2].normalized() * 0.004   # on top of the folds
    return parts, shift


def drop_twins():
    for twin in smooth_twin.values():
        bpy.data.objects.remove(twin, do_unlink=True)
    smooth_twin.clear()


def decimate(obj, target, protect=None):
    if protect is not None:
        target = LOWER[target]
    return original["decimate"](obj, target, protect)


def smart_uv(obj, *more, **named):
    """The joined twill keeps the islands its shells were given; parts that have none yet get them here."""
    if obj.name.startswith("LOW_TWILL_TMP"):
        return
    original["smart_uv"](obj, *more, **named)


def join(objs, name):
    if name == "LOW_TWILL_TMP":
        drop_twins()
        for o in objs:
            if not o.get("fr_own_uv"):
                for layer in list(o.data.uv_layers):
                    o.data.uv_layers.remove(layer)
                own_uv(o)
    return join_objects(objs, name)


class Joints(dict):
    def __setitem__(self, name, joint):
        if name in PIVOTS:
            head, tail, side = joint
            joint = (Vector(PIVOTS[name]), Vector(PIVOTS[name]) + (tail - head), side)
        super().__setitem__(name, joint)


def skeleton(pose):
    joints, frames = original["skeleton"](pose)
    return Joints(joints), frames


join_objects = relay.join


def compute_weights(low, J, bone_names, X, bind):
    """The original's weights. What lies on a shell takes them from the shell's own surface, so it cannot sink in."""
    names = list(relay.PART_NAMES)
    lies = [next((shell for strip, shell in LIES_ON.items() if name.startswith(strip)), None) for name in names]
    relay.PART_NAMES[:] = [shell or name for name, shell in zip(names, lies)]
    try:
        W = original["compute_weights"](low, J, bone_names, X, bind)
    finally:
        relay.PART_NAMES[:] = names
    from mathutils.kdtree import KDTree
    P, part = cr.mesh_positions(low), relay.get_int_attr(low, "fr_part")
    for shell in set(filter(None, lies)):
        source = np.nonzero(np.isin(part, [i for i, name in enumerate(names) if name.startswith(shell)]))[0]
        tree = KDTree(len(source))
        for i in source:
            tree.insert(P[i], int(i))
        tree.balance()
        for v in np.nonzero(np.isin(part, [i for i, on in enumerate(lies) if on == shell]))[0]:
            near = tree.find_n(P[v], 3)
            w = np.array([1.0 / (d + 1e-4) for _, _, d in near])
            W[v] = (W[[i for _, i, _ in near]] * (w / w.sum())[:, None]).sum(axis=0)
    return cr.limit_weights(W, 4)


def smooth_weights(W, edges, iterations=4, lam=0.5, keep=None):
    # The edges are two and a half times shorter, so the same width of smoothing takes six times the passes.
    return original["smooth_weights"](W, edges, iterations * 6, lam, keep)


def previews(folder):
    """Workbench pictures of the finished mesh in its bind pose, whole and close."""
    low = bpy.data.objects[relay.NAME + "_LOD0"]
    views = {"front": ((0.0, -7.5, 1.7), (0, 0, 1.6), 50), "back": ((0.6, 7.5, 1.9), (0, 0, 1.6), 50),
             "hood": ((0.9, -2.6, 2.6), (0, -0.6, 2.65), 60), "hand": ((1.7, -1.5, 1.7), (1.02, -0.1, 1.55), 70),
             "torso": ((1.4, -2.6, 2.3), (0, 0, 2.1), 50), "legs": ((-1.6, -2.8, 1.0), (0, 0, 0.8), 45),
             "shoulders": ((-1.7, 2.3, 3.2), (0, 0.1, 2.6), 50)}
    for name, (eye, at, lens) in views.items():
        relay.preview_render(os.path.join(folder, "fine_%s.png" % name), [low], Vector(eye), Vector(at), lens, res=(1000, 1100))


def main():
    cl.skin_body, cl.decimate_to = skin_body, decimate_to
    cr.smooth_weights = smooth_weights
    gb.loop_tube, gb.ray, gb.strip, gb.build_glove = loop_tube, ray, strip, build_glove
    relay.PART_RULES[:] = PARTS
    for function in (skeleton, build_bind_body, rebuild_neck, decimate, smart_uv, compute_weights, hood_deep, build_deep_lens, join):
        setattr(relay, function.__name__, function)
    more = [a for a in REST if a != "--previews"]
    relay.main(more)
    if "--previews" in REST:
        previews(REST[REST.index("--work") + 1])


if __name__ == "__main__":
    main()
