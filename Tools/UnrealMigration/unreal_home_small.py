"""Lamps and small things of a house and a desk, for the Unreal build only: a thrown vase, a ginger-jar lamp with a pleated shade, a foam cup
of cold coffee, a pressed-glass ashtray.

Unity's sizes, anchors and places stay (Tools/Blender/frontrooms_kit/assets/{urn,table_lamp_pleated}.py, station_desk_small.py). What was
looked up is in the job's research.md.
"""
import math
import random

import bmesh
import bpy
from mathutils import Matrix, Vector, noise

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, cable, curve, rounded, tell
from unreal_home_wood import BRASS, LEVELS, STEEL, along, edge, grain, plate, screw, timber, turned
from unreal_wear import TOUCHED, own, use, worn

MODELS = {"urn": ("Kit_Urn", "AB"), "table_lamp_pleated": ("Kit_TableLampPleated", "A"), "coffee_cup": ("Kit_CoffeeCup", "A"), "ashtray": ("Kit_Ashtray", "A"), "torchiere": ("Kit_Torchiere", "A"),
          "hat_stand": ("Kit_HatStand", "A"), "smoking_stand": ("Kit_SmokingStand", "A"), "magazine_rack": ("Kit_MagazineRack", "A")}
SMOOTH_ANGLE = 44.
VARIANTS = {}
GLAZE, CREAM, CLAY, SHADE, GLASS, DARK = "Prop_Ceramic", "Prop_CeramicGlaze", "Prop_AshSand", "Prop_LampShade", "Prop_Glass", "Prop_Rubber"
ASH = "Stair_Frame"                                     # a plain warm grey, a little lighter than the brown it is poured over
for _slot, _look, _rough in ((GLAZE, (.10, .042, .018), .2), (CREAM, (.72, .70, .60), .15), (ASH, (.113, .101, .078), .5), (CLAY, (.27, .25, .21), .95), (SHADE, (.76, .69, .53), .9), (GLASS, (.10, .11, .10), .08), (DARK, (.01, .01, .01), .9)):
    kitlib.register_slot(_slot, _look, _rough)


def skin(kit, name, slot, rings, lods, closed=(False, False), inward=False, uv=None):
    """A skin from ring to ring, the first below; each ring goes round against the clock as seen from above."""
    mesh = bmesh.new()
    rows = [[mesh.verts.new(p) for p in ring] for ring in rings]
    n = len(rows[0])
    for a, b in zip(rows, rows[1:]):
        for i in range(n):
            j = (i + 1) % n
            quad = (a[i], a[j], b[j], b[i])
            if len({v.co.to_tuple(6) for v in quad}) < 3: continue
            mesh.faces.new(quad[::-1] if inward else quad)
    if closed[0]: mesh.faces.new(rows[0] if inward else rows[0][::-1])
    if closed[1]: mesh.faces.new(rows[-1][::-1] if inward else rows[-1])
    bmesh.ops.remove_doubles(mesh, verts=mesh.verts[:], dist=2e-6)
    return tell(kit._new_object(name, mesh, slot, "metres", "xz"), lods, wear=False)


# ------------------------------------------------------------ the vase
def urn(kit, form):
    """Thrown on a wheel: the rings of the fingers still show, the glaze ran and stopped in a thick edge above a foot of bare clay."""
    data, dice = s.dress(kit, "Kit_Urn"), random.Random("urn" + form)
    seed = {"A": 3.7, "B": 21.4}[form]
    bulb = [(.140 * math.cos(math.radians(a)), .158 + .125 * math.sin(math.radians(a))) for a in (-52. + 96. * i / 33. for i in range(34))]
    line = bulb + [(.0935, .2545), (.0850, .2640), (.0768, .2735), (.0700, .2840), (.0648, .2955), (.0608, .3075), (.0580, .3190), (.0556, .3300), (.0560, .3430), (.0596, .3540), (.0652, .3640), (.0694, .3710), (.0700, .3755), (.0680, .3788), (.0640, .3800), (.0598, .3790),
                                                     (.0560, .3750), (.0520, .3680), (.0485, .3560), (.0468, .3400), (.0464, .3200)]
    for lv, lods in LEVELS:
        sides = (48, 24)[lv]
        picks = line if lv == 0 else line[:34:5] + line[34:-1:2] + line[-1:]
        angles = [2. * math.pi * k / sides for k in range(sides)]

        def run(a):
            """How far down the glaze ran."""
            c, n = math.cos(a), math.sin(a)
            return .0205 + .0085 * noise.noise(Vector((c * 1.7, n * 1.7, seed))) + .0060 * max(0., noise.noise(Vector((c * 4.6, n * 4.6, seed + 3.)))) * -1.6

        def point(r, z, a, far=0.):
            c, n = math.cos(a), math.sin(a)
            wobble = 1. + .0055 * noise.noise(Vector((c * .9, n * .9, seed + z * 3.)))
            # The fingers' spiral, strongest on the shoulder and smoothed by the glaze.
            ring = .0011 * math.sin(2. * math.pi * (z / .0270 + a / (2. * math.pi))) * min(1., max(0., z - .03) * 30.) * (1. if z < .345 else 0.) if lv == 0 else 0.
            lump = .0009 * noise.noise(Vector((c * 3.2, n * 3.2, z * 24. + seed)))
            r = r * wobble + ring + lump
            lean = .0016 * (z / .38)
            return Vector((min(.1415, r) * c + lean, min(.1415, r) * n, z))

        # The body of clay: the foot somebody trimmed with a loop, its ring, what the glaze left bare.
        foot = [(.0380, .0042), (.0480, .0036), (.0500, .0006), (.0530, 0.), (.0620, 0.), (.0652, .0012), (.0662, .0040), (.0656, .0080), (.0628, .0120), (.0604, .0160), (.0600, .0220), (.0632, .0310), (.0700, .0430)]
        if lv: foot = [foot[0], foot[3], foot[4], foot[6], foot[9], foot[11], foot[12]]
        skin(kit, "clay", CLAY, [[point(r, z, a) for a in angles] for r, z in foot], lods, (True, False))
        # The glaze: it ends in a roll as thick as a fingernail.
        under = [(.0600, .0120), (.0602, .0220), (.0634, .0310), (.0702, .0430)] + bulb[:3]
        def bare(z):
            for (r0, z0), (r1, z1) in zip(under, under[1:]):
                if z <= z1: return r0 + (r1 - r0) * (z - z0) / (z1 - z0)
            return under[-1][0]
        rings = []
        for t, thick in ((0., -.0006), (.05, .0012), (.14, .0019), (.30, .0016), (.60, .0009)) if lv == 0 else ((0., 0.), (.3, .0014)):
            rings.append([point(bare(z) + thick, z, a) for a, z in ((a, run(a) + (line[0][1] - run(a)) * t) for a in angles)])
        rings += [[point(r + .0004 * max(0., 1. - k / 4.), z, a) for a in angles] for k, (r, z) in enumerate(picks)]
        skin(kit, "glaze", GLAZE, rings, lods)
        # Inside it is glazed only as far as a brush reached; below that it is dark.
        mesh = bmesh.new()
        mesh.faces.new([mesh.verts.new(Vector((.0466 * math.cos(a) + .0014, .0466 * math.sin(a), .3210))) for a in angles])
        tell(kit._new_object("well", mesh, DARK, "metres", "xy"), lods, wear=False)
        if form == "B":
            # A second glaze poured over the lip: grey wood ash that ran down the neck and the shoulder in tongues, each thickest at its end.
            tongues, pour = [], random.Random("pour")
            for k in range(8):
                tongues.append((2. * math.pi * (k + pour.uniform(-.22, .22)) / 8., pour.uniform(.080, .145), pour.choice((.013, .021, .034, .050, .064)) * pour.uniform(.85, 1.1)))
            neck, waist, top = .3195, (.3330, .3430)[lv], .3742
            outside = line[:line.index((.0680, .3788))]
            profile = sorted(((r, z) for r, z in picks if z > .20 and (r, z) in outside), key=lambda p: p[1])      # this level's own skin
            def radius(z):
                for (r0, z0), (r1, z1) in zip(profile, profile[1:]):
                    if z0 <= z <= z1: return r0 + (r1 - r0) * (z - z0) / max(1e-6, z1 - z0)
                return profile[-1][0]
            # Its columns: close together across a tongue, far apart between two. (angle, the tongue, how far from its middle)
            columns, across, gap = [], ((-1.3, -1., -.88, -.50, 0., .50, .88, 1., 1.3), (-1.3, -.88, 0., .88, 1.3))[lv], (.15, .30)[lv]
            for k, (at, half, _) in enumerate(tongues):
                columns += [(at + x * half, tongues[k], abs(x)) for x in across]
                start, after = at + 1.3 * half, tongues[(k + 1) % 8]
                end = after[0] - 1.3 * after[1] + (2. * math.pi if k == 7 else 0.)
                between = int((end - start) / gap)
                columns += [(start + (end - start) * (i + 1) / (between + 1), None, 2.) for i in range(between)]
            def pool(column):
                """One column from where the glaze stopped up to the lip."""
                a, tongue, x = column
                low, cross = neck + .0035 * math.sin(a * 2. + 1.) + .0020 * math.sin(a * 5.), math.sqrt(max(0., 1. - x * x))
                if tongue:
                    wide = tongue[1] * radius(neck)
                    end = low - tongue[2]
                    low -= tongue[2] - wide * (1. - cross) if x < 1. else .0035 * (1.3 - x) / .3
                out, foot = [], ((0., .0006, .0018, .0042, .0095), (0., .0020, .0080))[lv]
                steps = (4, 2)[lv]
                for z in [low + up for up in foot] + [low + foot[-1] + (waist - low - foot[-1]) * k / steps for k in range(1, steps)] + list(((waist, .3430, .3540, .3650, top), (waist, .3640, top))[lv]):
                    thick, b = .0016, a
                    if tongue:
                        mix = min(1., max(0., (z - neck + .006) / .014))
                        drop = max(.0005, (.0021 + .0012 * math.exp(-((z - end - .005) / .009) ** 2)) * cross)
                        thick = drop + (thick - drop) * mix * mix * (3. - 2. * mix)
                        b = tongue[0] + (a - tongue[0]) * min(1., radius(neck) / radius(min(z, neck)))  # as wide below, where the vase is wider
                    full = 1. - min(1., (z - low) / .0024)
                    out.append(point(radius(z) - .0005 + (thick + .0005) * math.sqrt(max(0., 1. - full * full)), z, b))
                return out
            rows = [list(row) for row in zip(*map(pool, columns))]
            rows += [[point(r, z, a) for a, _, _ in columns] for r, z in (((.0692, .3798), (.0641, .3815), (.0590, .3801), (.0549, .3756)), ((.0711, .3769), (.0641, .3818), (.0547, .3760)))[lv]]
            # Inside it stops a finger's breadth below the lip.
            deep = [.0046 + .0022 * noise.noise(Vector((math.cos(a) * 2.2, math.sin(a) * 2.2, seed))) for a, _, _ in columns]
            rows.append([point(.0564 - (.57, .40)[lv] * d, .3750 - d, a) for (a, _, _), d in zip(columns, deep)])
            pour = skin(kit, "poured glaze", ASH, rows, lods)
            # The sides of a long tongue are so steep that some of their faces turned over.
            for f in pour.data.polygons:
                if f.center.z < .366 and f.normal.x * f.center.x + f.normal.y * f.center.y < 0.: f.flip()
    s.fits(kit, data)


def build_Urn(kit): urn(kit, "A")
def build_Urn__B(kit): urn(kit, "B")


# ------------------------------------------------------------ the lamp
def lamp(kit):
    """A ginger jar on a turned foot; a shade of pleated cloth over wire, its seams bound with tape, a harp, a socket with a key, a bulb."""
    data, dice = s.dress(kit, "Kit_TableLampPleated"), random.Random("lamp")
    black = worn("Prop_PlasticBlack")
    use(kit)
    for lv, lods in LEVELS:
        here = Matrix.Identity(4)
        foot = [(.0560, .0012), (.0700, .0010), (.0730, 0.), (.0752, .0010), (.0764, .0036), (.0764, .0068), (.0750, .0090), (.0722, .0100), (.0710, .0112), (.0716, .0130), (.0708, .0156), (.0680, .0182), (.0648, .0200), (.0634, .0218), (.0636, .0246), (.0626, .0262), (.0600, .0266)]
        turned(kit, "foot", BRASS, foot if lv == 0 else foot[2:5:2] + foot[6:16:3] + foot[16:], here, (40, 16)[lv], lods, wear=False, caps=(False, False))
        # The jar: cast in two halves, so a seam runs up either side under the glaze; the shoulder rolls into the neck.
        raw = [(.0560, .0255), (.0585, .0330), (.0690, .0570), (.0800, .0850), (.0905, .1170), (.0985, .1500), (.0998, .1680), (.0985, .1850), (.0940, .2040), (.0850, .2190), (.0720, .2310), (.0580, .2395), (.0500, .2450), (.0478, .2520), (.0484, .2600), (.0505, .2650)]
        jar = [(r * 1.1, .0255 + (z - .0255) * 1.2) for r, z in raw]
        fine = [p for a, b in zip(jar, jar[1:]) for p in (a, ((a[0] + b[0]) / 2. + (.0006 if .06 < a[1] < .25 else 0.), (a[1] + b[1]) / 2.))] + jar[-1:]
        profile, sides = (fine if lv == 0 else jar[::3] + jar[-1:]), (48, 18)[lv]
        rows = []
        for r, z in profile:
            row = []
            for k in range(sides):
                a = 2. * math.pi * k / sides
                seam = .0005 * max(0., 1. - min(abs(math.sin(a)), 1.) * 9.) if .05 < z < .28 else 0.
                wave = .0007 * noise.noise(Vector((math.cos(a) * 2.2, math.sin(a) * 2.2, z * 14.)))
                row.append(Vector(((r + seam + wave) * math.cos(a), (r + seam + wave) * math.sin(a), z)))
            rows.append(row)
        skin(kit, "jar", CREAM, rows, lods)
        # A band of glaze in the clay's colour at its foot, where it was wiped before firing.
        cap = [(.0585, .3130), (.0590, .3150), (.0575, .3172), (.0530, .3186), (.0420, .3200), (.0300, .3225), (.0220, .3260), (.0180, .3272), (.0176, .3290), (.0120, .3296), (.0112, .3310), (.0096, .3316), (.0095, .3480), (.0130, .3486), (.0130, .3498), (.0060, .3500)]
        turned(kit, "cap", BRASS, cap if lv == 0 else cap[:1] + cap[2:7:2] + cap[11:13] + cap[15:], here, (32, 12)[lv], lods, wear=False, caps=(False, False))
        # The saddle and the harp: a bent wire with two sleeves that drop over its feet.
        sz = .3510
        plate(kit, "saddle", BRASS, lambda d: rounded(.080 - 2. * d, .0120 - 2. * d, .0040, (3, 1)[lv]), s.top(sz + .0011), edge(.0022, .0004, 1), lv, lods, wear=False)
        half = [(.0370, sz), (.0385, .3700), (.0460, .4150), (.0560, .4650), (.0620, .5080), (.0600, .5400), (.0480, .5660), (.0280, .5790), (.0090, .5826)]
        path = [Vector((x, 0., z)) for x, z in half] + [Vector((-x, 0., z)) for x, z in half[::-1]]
        cable(kit, "harp", BRASS, curve(path, (4, 1)[lv]), .0019, (7, 4)[lv], lods)
        if lv == 0:
            for sx in (-1, 1): turned(kit, "sleeve", BRASS, [(.0034, sz + .0015), (.0036, sz + .0030), (.0036, sz + .0140), (.0026, sz + .0156)], Matrix.Translation((sx * .0372, 0., 0.)) @ Matrix.Rotation(0., 4, "X"), 10, lods, wear=False)
            turned(kit, "harp seat", BRASS, [(.0095, .5812), (.0100, .5822), (.0100, .5842), (.0090, .5850)], here, 18, lods, wear=False)
        # The socket: a brass shell in two halves, a bead where they snap, a flat key.
        shell = [(.0110, .3530), (.0150, .3560), (.0166, .3600), (.0168, .3760), (.0178, .3772), (.0182, .3790), (.0178, .3808), (.0170, .3818), (.0172, .4060), (.0178, .4090), (.0186, .4130), (.0178, .4150)]
        turned(kit, "socket", BRASS, shell if lv == 0 else shell[::3] + shell[-1:], here, (22, 9)[lv], lods, wear=False)
        if lv == 0:
            cable(kit, "key shaft", BRASS, [(.0160, 0., .3900), (.0262, 0., .3900)], .0014, 8, lods)
            plate(kit, "key", black, lambda d: rounded(.0150 - 2. * d, .0100 - 2. * d, .0042, 4), s.right(.0278, 0., .3900), edge(.0032, .0010, 2), 0, lods, kind=TOUCHED)
        bulb = [(.0128, .4130), (.0132, .4220), (.0160, .4340), (.0218, .4500), (.0268, .4640), (.0296, .4790), (.0299, .4870), (.0286, .4990), (.0246, .5110), (.0180, .5200), (.0095, .5256), (.0004, .5272)]
        turned(kit, "bulb", SHADE, bulb if lv == 0 else bulb[:1] + bulb[3:12:3], here, (22, 9)[lv], lods, wear=False, caps=(False, False))
        shade(kit, lv, lods, random.Random("pleats"))
        finial = [(.0050, .5850), (.0098, .5860), (.0112, .5880), (.0108, .5898), (.0060, .5916), (.0042, .5940), (.0046, .5966), (.0084, .5990), (.0102, .6030), (.0100, .6070), (.0078, .6104), (.0042, .6124), (.0034, .6142), (.0044, .6160), (.0036, .6180), (.0006, .6192)]
        turned(kit, "finial", BRASS, finial if lv == 0 else finial[1:15:3], here, (18, 8)[lv], lods, wear=False)
        # The cord leaves the foot through a grommet, curls up beside it and ends in a plug.
        line = [(0., .0700, .0060), (.003, .0940, .0032), (.030, .1320, .0032), (.090, .1440, .0032), (.130, .1280, .0032)]
        for dx in (-.0013, .0013) if lv == 0 else (0.,):
            pts = curve([Vector(p) for p in line], (7, 3)[lv])
            off = []
            for i, p in enumerate(pts):
                d = (pts[min(i + 1, len(pts) - 1)] - pts[max(i - 1, 0)]).normalized()
                off.append(p + Vector((-d.y, d.x, 0.)).normalized() * dx * 1.05)
            cable(kit, "cord", black, off, .0015 if lv == 0 else .0024, (6, 4)[lv], lods)
        d = Vector((.025, -.012, 0.)).normalized()
        side = Vector((-d.y, d.x, 0.))
        start = Vector((.1290, .1285, .0074))
        rows = []
        for t, w, h in ((0., .0070, .0060), (.004, .0090, .0078), (.012, .0130, .0104), (.0165, .0200, .0124), (.0225, .0220, .0130), (.0255, .0216, .0124)):
            rows.append([start + d * t + side * u + Vector((0., 0., v)) for u, v in rounded(w, h, h * .32, (3, 1)[lv])])
        body = Body()
        made = [[body.mesh.verts.new(p) for p in row] for row in rows]
        for a, b in zip(made, made[1:]):
            for i in range(len(a)): body.mesh.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]))
        body.mesh.faces.new(made[0][::-1]); body.mesh.faces.new(made[-1])
        bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
        body.made(kit, "plug", black, lods)
        for sign in (-1., 1.):
            o = start + d * .0255 + side * sign * .0064
            pts = [o + d * x + Vector((0., 0., z)) + side * y for x, z, y in ((0., -.0032, -.0007), (0., .0032, -.0007), (.0140, .0032, -.0007), (.0158, .0018, -.0007), (.0158, -.0018, -.0007), (.0140, -.0032, -.0007))]
            mesh = bmesh.new()
            a = [mesh.verts.new(p) for p in pts]; b = [mesh.verts.new(p + side * .0014) for p in pts]
            mesh.faces.new(a); mesh.faces.new(b[::-1])
            for i in range(6): mesh.faces.new((a[i], b[i], b[(i + 1) % 6], a[(i + 1) % 6]))
            bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
            tell(kit._new_object("blade", mesh, BRASS, "metres", "xz"), lods, wear=False)
    s.fits(kit, data)


def shade(kit, lv, lods, dice):
    """Cloth laid in knife pleats: each one leans over the next, no two alike; wire rings above and below, a bound tape over them."""
    pleats, z0, z1, r0, r1 = 40, .3450, .6050, .1885, .0995
    per = (6, 2)[lv]
    widths = [dice.uniform(.90, 1.10) for _ in range(pleats)]
    total = sum(widths)
    starts, a = [], 0.
    for w in widths:
        starts.append(a); a += w / total * 2. * math.pi
    starts.append(2. * math.pi)
    loose = [dice.uniform(-.0006, .0010) for _ in range(pleats)]
    # One pleat across: it rises slowly, folds over, goes back under itself.
    shape = ((0., .0, 0.), (.22, .0022, 0.), (.55, .0040, 0.), (.84, .0052, 0.), (1.035, .0054, .0), (1.02, .0026, 0.)) if lv == 0 else ((0., .0004, 0.), (.90, .0052, 0.))
    heights = (0., .025, .10, .50, .90, .975, 1.) if lv == 0 else (0., .05, .95, 1.)
    def at(k, t, lift, h, inside):
        a = starts[k] + (starts[k + 1] - starts[k]) * t
        r = r0 + (r1 - r0) * h
        scale = .50 + .50 * (1. - h)
        belly = .0011 * math.sin(math.pi * h) * math.sin(k * 2.4)
        bound = min(1., min(h, 1. - h) / .030)                       # the tape presses the pleats flat
        out = (lift + loose[k] * (lift > .003)) * scale * (.45 + .55 * bound) + belly
        return Vector(((r - .0032 + out - inside) * math.cos(a), (r - .0032 + out - inside) * math.sin(a), z0 + (z1 - z0) * h))
    for inside, inward in ((0., False), (.0011, True)):
        skin(kit, "shade inside" if inward else "shade", SHADE, [[at(k, t, lift, h, inside) for k in range(pleats) for t, lift, _ in shape] for h in heights], lods, inward=inward)
    if lv == 0:
        for r, low, high, seed in ((r0, z0 - .0008, z0 + .0095, 1.), (r1 + .0006, z1 - .0100, z1 + .0006, 2.)):
            n = 72
            rows = []
            for z, out in ((low, -.0022), (low, .0016), (low + .0012, .0034), ((low + high) / 2., .0038), (high - .0012, .0034), (high, .0020), (high, -.0022)):
                taper = (r0 - r1) / (z1 - z0) * (z - (z0 if r > .15 else z1))
                rows.append([Vector(((r - taper + out + .0004 * math.sin(k * 1.7 * seed)) * math.cos(a), (r - taper + out + .0004 * math.sin(k * 1.7 * seed)) * math.sin(a), z + .0003 * math.sin(k * 2.9))) for k, a in ((k, 2. * math.pi * k / n) for k in range(n))])
            skin(kit, "tape", SHADE, rows, lods)
    # The spider: three wires from the upper ring to a washer under the finial.
    for k in range(3):
        a = math.radians(90. + 120. * k + 4.)
        c, n = math.cos(a), math.sin(a)
        cable(kit, "spider", BRASS, curve([Vector((c * r, n * r, z)) for r, z in ((.0950, z1 - .0040), (.0900, z1 - .0120), (.0450, z1 - .0170), (.0100, .5852))], (4, 1)[lv]), .0015, (6, 3)[lv], lods)
    if lv == 0:
        ring = [Vector((.0955 * math.cos(a), .0955 * math.sin(a), z1 - .0045)) for a in (2. * math.pi * k / 40 for k in range(41))]
        cable(kit, "ring", BRASS, ring, .0015, 6, lods)
        ring = [Vector((.1840 * math.cos(a), .1840 * math.sin(a), z0 + .0045)) for a in (2. * math.pi * k / 56 for k in range(57))]
        cable(kit, "ring", BRASS, ring, .0015, 6, lods)


def build_TableLampPleated(kit): lamp(kit)


# ------------------------------------------------------------ the cup
def cup(kit):
    """Foam, pressed in a mould: a rolled lip, a step inside for the next cup, a rim below. Somebody's thumbnail went round the lip."""
    data, dice = s.dress(kit, "Kit_CoffeeCup"), random.Random("cup")
    use(kit)
    white = worn("Prop_PlasticWhite")
    nails = [(.6 + .23 * k + dice.uniform(-.05, .05), dice.uniform(.5, 1.)) for k in range(7)]
    out = [(.0195, .0030), (.0222, .0026), (.0232, .0002), (.0250, 0.), (.0260, .0010), (.0264, .0040), (.0268, .0100), (.0290, .0300), (.0312, .0500), (.0334, .0700), (.0354, .0872), (.0362, .0886), (.0386, .0900), (.0397, .0920), (.0399, .0942), (.0391, .0960), (.0376, .0966), (.0362, .0960), (.0354, .0944)]
    inside = [(.0346, .0900), (.0340, .0850), (.0333, .0800), (.0328, .0770), (.0318, .0762), (.0313, .0720), (.0298, .0590)]
    for lv, lods in LEVELS:
        sides = (64, 24)[lv]
        line = out + inside if lv == 0 else out[3:6:2] + out[10:19:3] + inside[1::2] + inside[-1:]
        rows = []
        for r, z in line:
            row = []
            for k in range(sides):
                a = 2. * math.pi * k / sides
                oval = 1. + .007 * math.cos(2. * a + .6) * (z / .0966)
                dent = sum(.0011 * deep * max(0., 1. - abs((a - at) * .039) / .0034) for at, deep in nails) if z > .0935 and lv == 0 else 0.
                # The beads of the foam.
                grain = .00016 * noise.noise(Vector((math.cos(a) * r * 420., math.sin(a) * r * 420., z * 420.))) if lv == 0 else 0.
                row.append(Vector(((min(.0399, r * oval) + grain) * math.cos(a), (min(.0399, r * oval) + grain) * math.sin(a), min(z, .0966) - dent)))
            rows.append(row)
        skin(kit, "cup", white, rows, lods, (True, False))
        # Cold coffee: it stood so long that it left rings above itself.
        level = .0590
        n = (48, 20)[lv]
        rings = [[Vector((r * math.cos(a), r * math.sin(a), z)) for a in (2. * math.pi * k / n for k in range(n))] for r, z in ((.0301, level + .0011), (.0294, level + .0003), (.0282, level))]
        mesh = bmesh.new()
        made = [[mesh.verts.new(p) for p in ring] for ring in rings]
        for a, b in zip(made, made[1:]):
            for i in range(n): mesh.faces.new((a[i], a[(i + 1) % n], b[(i + 1) % n], b[i]))
        mesh.faces.new(made[-1])
        for f in mesh.faces:
            f.normal_update()
            if f.normal.z < 0.: f.normal_flip()
        tell(kit._new_object("coffee", mesh, GLAZE, "metres", "xy"), lods, wear=False)
        if lv == 0:
            for z, high in ((.0655, .0007), (.0702, .0004)):
                rim = .0301 + (z - .059) * .116
                strip = bmesh.new()
                ends = [(rim - .0006, z), (rim - .0006 + high * .116, z + high)]
                rows = [[strip.verts.new((r * math.cos(a), r * math.sin(a), h + .0005 * math.sin(a * 3. + z * 900.))) for a in (2. * math.pi * k / 48 for k in range(48))] for r, h in ends]
                for i in range(48):
                    f = strip.faces.new((rows[0][i], rows[1][i], rows[1][(i + 1) % 48], rows[0][(i + 1) % 48])); f.normal_update()
                    mid = f.calc_center_median()
                    if f.normal.x * mid.x + f.normal.y * mid.y > 0.: f.normal_flip()
                tell(kit._new_object("tide mark", strip, GLAZE, "metres", "xy"), lods, wear=False)
            # A drop ran down the outside from where it was drunk.
            a0 = .95
            shape = [(.0009 * (1. + .8 * (v < -.004)) * u, v) for u, v in ((-1., 0.), (-1., -.020), (-1.1, -.027), (0., -.029), (1.1, -.027), (1., -.020), (.7, 0.))]
            place = lambda u, v, w=0.: Vector(((.0357 + .1100 * v + w) * math.cos(a0 + u / .035), (.0357 + .1100 * v + w) * math.sin(a0 + u / .035), .0872 + v))
            Body().fill(shape, [], place, .0003).made(kit, "run", GLAZE, lods, wear=False)
        # The ring it left where it stood before, as Unity has it: thin, and open on one side.
        mesh = bmesh.new()
        n = (72, 28)[lv]
        ring_at = Vector((-.055, -.030, .0003))
        rows = []
        for k in range(n + 1):
            a = 2. * math.pi * k / n
            w = .0011 * (.55 + .9 * abs(noise.noise(Vector((math.cos(a) * 2.2, math.sin(a) * 2.2, 4.)))))
            r = .0273 + .0002 * math.sin(a * 5.)
            rows.append([mesh.verts.new(ring_at + Vector((q * math.cos(a), q * math.sin(a), 0.))) for q in (r - w, r + w)])
        for k, (a, b) in enumerate(zip(rows, rows[1:])):
            if .58 < k / n < .66: continue
            f = mesh.faces.new((a[0], a[1], b[1], b[0])); f.normal_update()
            if f.normal.z < 0.: f.normal_flip()
        tell(kit._new_object("ring stain", mesh, GLAZE, "metres", "xy"), lods, wear=False)
    s.fits(kit, data)


def build_CoffeeCup(kit): cup(kit)


# ------------------------------------------------------------ the ashtray
def ashtray(kit):
    """Pressed glass: a thick wall with flutes outside, three rests cut into the rim, a star pressed into the underside."""
    data = s.dress(kit, "Kit_Ashtray")
    for lv, lods in LEVELS:
        sides, star = (96, 36)[lv], 24
        rests = [math.radians(90. + 120. * k) for k in range(3)]
        def dip(a):
            d = min(abs((a - r + math.pi) % (2. * math.pi) - math.pi) for r in rests) * .053
            return max(0., 1. - (d / .0062) ** 2) ** .5 if d < .0062 else 0.
        line = [(.0300, .0020, 0.), (.0440, .0020, 0.), (.0462, .0004, 0.), (.0500, 0., 0.), (.0530, .0010, .2), (.0562, .0046, 1.), (.0588, .0110, 1.), (.0598, .0200, 1.), (.0599, .0262, .6), (.0594, .0288, .1), (.0580, .0299, 0.), (.0560, .0300, 0.), (.0505, .0300, 0.), (.0478, .0296, 0.),
                (.0460, .0280, 0.), (.0444, .0230, 0.), (.0424, .0160, 0.), (.0398, .0112, 0.), (.0350, .0096, 0.), (.0200, .0092, 0.)]
        if lv: line = line[:1] + line[3:4] + line[5:8:2] + line[9:10] + line[11:13] + line[14:20:2] + line[19:]
        rows = []
        for r, z, flute in line:
            row = []
            for k in range(sides):
                a = 2. * math.pi * k / sides
                f = flute * .0013 * (.5 + .5 * math.cos(a * star)) if lv == 0 else 0.
                deep = .0085 * dip(a) * max(0., min(1., (z - .0190) / .0100)) if .0455 < r else 0.
                row.append(Vector(((r - f) * math.cos(a), (r - f) * math.sin(a), z - deep)))
            rows.append(row)
        skin(kit, "glass", GLASS, rows, lods, (False, True))
        # The star below: every second ray is cut deeper.
        mesh = bmesh.new()
        n = star * 2 if lv == 0 else 24
        rim = [mesh.verts.new((.0300 * math.cos(a), .0300 * math.sin(a), .0020 + (.0016 if k % 2 and lv == 0 else 0.))) for k, a in ((k, 2. * math.pi * k / n) for k in range(n))]
        mid = mesh.verts.new((0., 0., .0024))
        for k in range(n):
            f = mesh.faces.new((mid, rim[(k + 1) % n], rim[k])); f.normal_update()
            if f.normal.z > 0.: f.normal_flip()
        tell(kit._new_object("star", mesh, GLASS, "metres", "xy"), lods, wear=False)
    s.fits(kit, data)


def build_Ashtray(kit): ashtray(kit)


# ------------------------------------------------------------ the floor lamp
def torchiere(kit):
    """Unity's own, which was drawn after a catalogue line by line: here with rounder rounds, a cord of two wires, a moulded plug with its
    blades, a strain relief, and the nuts that hold the lamp holder. Its glass keeps the normals Unity gave it."""
    import torchiere as unity
    data = s.json.loads((s.library() / "Assets/Resources/Props/Models/Kit_Torchiere.json").read_text(encoding="utf-8"))
    unity.BASE_SIDES, unity.CUP_SIDES, unity.LODS = 72, 40, (.24, .075)
    unity.build(kit)
    black = worn("Prop_PlasticBlack")
    for part in [p for p in kit.parts if p.name.startswith(("power cord", "plug body"))]:
        kit.parts.remove(part)
        bpy.data.objects.remove(part)
    line = curve([Vector(p) for p in ((0., .1180, .0092), (.004, .1365, .0036), (.060, .1620, .0036), (.128, .1360, .0036), (.160, .0840, .0036))], 8)
    brass, drop = unity.BRASS, unity.LOD12_DROP
    for side in (-1., 1.):
        off = []
        for i, p in enumerate(line):
            d = (line[min(i + 1, len(line) - 1)] - line[max(i - 1, 0)]).normalized()
            off.append(p + Vector((-d.y, d.x, 0.)).normalized() * .0015 * side)
        obj = cable(kit, "cord", black, off, .0017, 7)
        if side > 0.: unity.LOD2_DROP(obj)
        else: drop(obj)
    drop(turned(kit, "strain relief", "Prop_PlasticBlack", [(.0060, 0.), (.0060, .0030), (.0046, .0034), (.0044, .0060), (.0048, .0062), (.0044, .0090), (.0036, .0130)], Matrix.Translation((0., .1165, .0094)) @ Matrix.Rotation(-math.pi / 2., 4, "X"), 14, wear=False, caps=(False, False)))
    d = Vector((math.sin(math.radians(8.)), -math.cos(math.radians(8.)), 0.))
    side, start = Vector((-d.y, d.x, 0.)), Vector((.1600, .0850, .0080))
    body, made = Body(), []
    for t, w, h in ((0., .0070, .0064), (.005, .0092, .0082), (.014, .0140, .0112), (.0185, .0214, .0136), (.0265, .0240, .0144), (.0300, .0236, .0138)):
        made.append([body.mesh.verts.new(start + d * t + side * u + Vector((0., 0., v))) for u, v in rounded(w, h, h * .32, 3)])
    for a, b in zip(made, made[1:]):
        for i in range(len(a)): body.mesh.faces.new((a[i], a[(i + 1) % len(a)], b[(i + 1) % len(a)], b[i]))
    body.mesh.faces.new(made[0][::-1]); body.mesh.faces.new(made[-1])
    bmesh.ops.recalc_face_normals(body.mesh, faces=body.mesh.faces[:])
    drop(body.made(kit, "plug", black))
    for sign in (-1., 1.):
        o = start + d * .0300 + side * sign * .0064
        mesh = bmesh.new()
        pts = [o + d * x + Vector((0., 0., z)) for x, z in ((0., -.0032), (.0135, -.0032), (.0156, -.0018), (.0156, .0018), (.0135, .0032), (0., .0032))]
        a, b = [mesh.verts.new(p - side * .0007) for p in pts], [mesh.verts.new(p + side * .0007) for p in pts]
        mesh.faces.new(a); mesh.faces.new(b[::-1])
        for i in range(6): mesh.faces.new((a[i], b[i], b[(i + 1) % 6], a[(i + 1) % 6]))
        bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
        drop(tell(kit._new_object("blade", mesh, brass, "metres", "xz"), wear=False))
    for part in kit.parts:
        for k, material in enumerate(part.data.materials):
            if material.name.split(".")[0] == "Prop_PlasticBlack": part.data.materials[k] = kit._material(black)
        part["fr_wear"] = False
    for key in ("pile", "lodDistances", "service"):
        if key in data: kit.meta[key] = data[key]
    use(kit)


def build_Torchiere(kit): torchiere(kit)


# ------------------------------------------------------------ the bentwood stand
def bent(kit, name, slot, points, radius, sides, lods, tree=""):
    """A rod of beech bent in steam: round, its ends rounded off, the grain along the bend."""
    obj = cable(kit, name, timber(slot), points, radius, sides, lods)
    obj["fr_tree"] = tree
    grain(kit)
    along(kit, obj, points[1] - points[0])
    obj["fr_path"] = [c for p in points for c in p]
    obj["fr_round"] = radius(.3) if callable(radius) else radius
    across = (points[1] - points[0]).cross(points[len(points) // 3] - points[0])
    obj["fr_ref"] = list(across.normalized() if across.length > 1e-9 else (points[1] - points[0]).orthogonal().normalized())
    return obj


def hat_stand(kit):
    """Four large hooks and four small ones screwed to a turned pole, four legs bent out to the floor, a hoop that ties them."""
    data, D = s.dress(kit, "Kit_HatStand"), "Prop_WoodDark"
    use(kit)
    grain(kit)
    import hat_stand as unity
    dice = random.Random("hat stand")
    way = lambda a: Vector((math.cos(math.radians(a)), math.sin(math.radians(a)), 0.))
    for lv, lods in LEVELS:
        sides = (12, 6)[lv]
        pole = [(.0110, .0480), (.0180, .0490), (.0205, .0520), (.0210, .0600), (.0190, .0680), (.0178, .0720), (.0200, .0780), (.0212, .2400), (.0214, .6000), (.0205, 1.0500), (.0188, 1.3600), (.0186, 1.3660), (.0212, 1.3690), (.0216, 1.3740), (.0212, 1.3790), (.0186, 1.3820), (.0184, 1.5760),
                (.0184, 1.5860), (.0215, 1.5890), (.0236, 1.5950), (.0240, 1.6020), (.0228, 1.6090), (.0196, 1.6130), (.0172, 1.6200), (.0166, 1.6290), (.0180, 1.6400), (.0222, 1.6570), (.0262, 1.6760), (.0281, 1.6960), (.0284, 1.7160), (.0272, 1.7360), (.0242, 1.7550), (.0198, 1.7700), (.0160, 1.7790), (.0150, 1.7830),
                (.0158, 1.7870), (.0150, 1.7920), (.0116, 1.7970), (.0060, 1.7995), (.0006, 1.8000)]
        turned(kit, "pole", D, pole if lv == 0 else pole[1:3] + pole[7:11:2] + pole[16:17] + pole[19:40:3], Matrix.Identity(4), (22, 9)[lv], lods, tree="pole")
        def rod(path, angle, thick, tip, name, tree):
            n = (26, 9)[lv]
            fine = unity._catmull(path, 40)
            pts = [fine[round((len(fine) - 1) * k / n)] for k in range(n + 1)]
            line = [way(angle) * q + Vector((0., 0., z)) for q, z in pts]
            # Thinner to its end, and the end filed round.
            r_ = lambda t: thick * (1. - .20 * t) * (1. if t < .965 or not tip else math.sqrt(max(.05, 1. - ((t - .965) / .035) ** 2)))
            if tip: line += [line[-1] + (line[-1] - line[-2]).normalized() * .0035]
            return bent(kit, name, D, line, r_, sides, lods, tree)
        for k in range(4):
            a, b = 90. * k + 2.4 * (own("hook", k) - .5), 90. * k + 45. + 2.4 * (own("leg", k) - .5)
            rod([(.0150, 1.5560)] + unity.BIG_HOOK[1:], a, .0118, True, "large hook", f"b{k}")
            rod([(.0140, 1.4320)] + unity.SMALL_HOOK[1:], b, .0098, True, "small hook", f"s{k}")
            rod([(.0170, .5400)] + unity.LEG[1:-1] + [(.2080, .0040)], b, .0140, False, "leg", f"l{k}")
            if lv: continue
            # A screw through every rod where it lies on the pole, and a glide under every foot.
            for angle, z, out, tilt in ((a, 1.5610, .0285, 32.), (b, 1.4270, .0262, -26.), (b, .5230, .0330, -52.)):
                d = way(angle)
                o = d * out + Vector((0., 0., z))
                face = (d * math.cos(math.radians(tilt)) + Vector((0., 0., -math.sin(math.radians(tilt))))).normalized()
                x = Vector((-d.y, d.x, 0.)); y = face.cross(x)
                screw(kit, lambda u, v, w=0., o=o, x=x, y=y, face=face: o + x * u + y * v + face * w, (0., 0.), .0044, STEEL, 0, lods, dice.uniform(0., 180.))
            turned(kit, "glide", "Prop_Rubber", [(.0100, 0.), (.0118, .0012), (.0118, .0050), (.0060, .0052)], Matrix.Translation(way(b) * .2080), 14, lods, wear=False)
        # The hoop: one rod bent round, its two ends laid over each other and screwed.
        ring = unity._leg_r_at(unity.RING_Z) - .0125
        n = (64, 20)[lv]
        pts = [Vector(((ring + .0030 * t) * math.cos(a), (ring + .0030 * t) * math.sin(a), unity.RING_Z + .0060 * (t - .5))) for t, a in ((k / n, math.radians(22. + 372. * k / n)) for k in range(n + 1))]
        bent(kit, "hoop", D, pts, lambda t: .0080 * min(1., .45 + min(t, 1. - t) * 14.), (10, 5)[lv], lods, "hoop")
        if lv == 0:
            for k in range(4):
                d = way(90. * k + 45.)
                x = Vector((-d.y, d.x, 0.))
                o = d * (ring - .0076) + Vector((0., 0., unity.RING_Z))
                screw(kit, lambda u, v, w=0., o=o, x=x, d=d: o - x * u + Vector((0., 0., v)) - d * w, (0., 0.), .0036, STEEL, 0, lods, dice.uniform(0., 180.))
    for part in kit.parts: part["fr_stands"] = True
    s.fits(kit, data)


def build_HatStand(kit): hat_stand(kit)


# ------------------------------------------------------------ two of the waiting room's, which Unity carved finely already
def finer(kit, script, name):
    """Unity's own, its black enamel in the used finish. What Unity notes about it comes from its file."""
    data = s.json.loads((s.library() / "Assets/Resources/Props/Models" / (name + ".json")).read_text(encoding="utf-8"))
    script.build(kit)
    for part in kit.parts:
        part["fr_wear"] = False
        for k, material in enumerate(part.data.materials):
            plain = material.name.split(".")[0]
            if plain in ("Prop_SteelBlack", "Prop_PlasticBlack"): part.data.materials[k] = kit._material(worn(plain))
    for key in ("lodDistances", "budget", "station", "service"):
        if key in data: kit.meta[key] = data[key]
    use(kit)
    return data


def smoking(kit):
    """Twice as many sides to its rounds near by: the bowl, the rim with its three rests, the base."""
    import smoking_stand as unity
    lathe, angles = unity.w.lathe, unity.notch_angles
    unity.w.lathe = lambda kit_, name, slot, profile, verts=32, **more: lathe(kit_, name, slot, profile, verts=verts * 2 if verts >= 24 else verts, **more)
    unity.notch_angles = lambda n, r: angles(n * 2, r)
    try: data = finer(kit, unity, "Kit_SmokingStand")
    finally: unity.w.lathe, unity.notch_angles = lathe, angles


def build_SmokingStand(kit):
    smoking(kit)
    for lv, lods in LEVELS: turned(kit, "bowl collar", "Prop_SteelBlack", [(.1262, .5862), (.1276, .5925), (.1279, .5990)], Matrix.Identity(4), (40, 16)[lv], lods, wear=False, caps=(False, False))


def magazines(kit):
    """The rack is Unity's; the magazines in it are folded sheets with two staples, soft from being read."""
    import magazine_rack as unity
    w, plain = unity.w, unity.magazine

    def magazine(kit_, idx, cell, pocket_x, yf, thick, turn=0., curl=0., lv=0):
        if lv: return plain(kit_, idx, cell, pocket_x, yf, thick, turn=turn, curl=curl, lv=lv)
        dice = random.Random(f"magazine {idx}")
        H, W = unity.MAG_H, unity.MAG_W
        y0, z0 = yf + unity.R_ROD + 2. * unity.R_WIRE + .0002, unity.Z_LIP_W - unity.R_LIP - .0003
        target = z0 - (unity.Z_GRID + unity.R_WIRE)
        th = math.asin(max(0., min(.9, (target - thick * .95) / H)))
        for _ in range(6): th = math.asin(max(0., min(.9, (target - thick * math.cos(th)) / H)))
        b, n, a = Vector((0., math.cos(th), -math.sin(th))), Vector((0., math.sin(th), math.cos(th))), Vector((1., 0., 0.))
        if turn:
            rot = Matrix.Rotation(math.radians(turn), 3, n)
            a, b = rot @ a, rot @ b
        o = Vector((pocket_x, y0, z0))
        hw, NA, NB = W / 2., 8, 10
        sag, twist, ear = dice.uniform(.0035, .0075), dice.uniform(-.0030, .0030), max(curl, .0015) * dice.uniform(1.6, 3.2)
        u0, v0, u1, v1 = cell
        def lift(sa, sb):
            """Leaning, it sinks back in the middle; the corner that was turned stands off; the fold at the spine is round."""
            f, g = (hw - sa) / W, sb / H
            out = -sag * math.sin(math.pi * g) * (.5 + .5 * f) + twist * f * g
            d = max(0., (f - .70) / .30) * max(0., (g - .74) / .26)
            return out + ear * d ** 1.5
        def P(sa, sb, k): return tuple(o + a * sa + b * sb + n * (k * thick * (1. - .5 * max(0., 1. - (hw - sa) / .010) ** 2) + lift(sa, sb) * (.55 + .45 * k)))
        verts, faces, uvs = [], [], []
        def sheet(k, front, inset=0.):
            rows = []
            for j in range(NB + 1):
                row = []
                for i in range(NA + 1):
                    f = i / NA
                    verts.append(P(hw - (W - inset) * f, inset + (H - 2. * inset) * j / NB, k)); row.append((len(verts) - 1, f, j / NB))
                rows.append(row)
            for p, q in zip(rows, rows[1:]):
                for i in range(NA):
                    quad = (p[i], p[i + 1], q[i + 1], q[i])
                    faces.append(tuple(c[0] for c in quad)[::1 if front else -1])
                    uvs.extend([(u0 + (u1 - u0) * c[1], v0 + (v1 - v0) * c[2]) for c in quad][::1 if front else -1])
            return rows
        front = sheet(1., True)
        back = sheet(0., False)
        for j in range(NB):
            quad = (back[j][0], front[j][0], front[j + 1][0], back[j + 1][0])
            faces.append(tuple(c[0] for c in quad)); uvs.extend([(u0 + .012 * (u1 - u0) * (k in (1, 2)), v0 + (v1 - v0) * c[2]) for k, c in enumerate(quad)])
        w.mesh_part(kit_, "magazine %d cover" % idx, unity.COVER, verts, faces, uvs=uvs, face_dirs=[tuple(n)] * (NA * NB) + [tuple(-n)] * (NA * NB) + [tuple(a)] * NB)
        # The pages: sheets that do not end in one line.
        pages = 7
        for k in range(pages):
            d, more = (k + .5) / pages, .0006 + .0011 * dice.random()
            pv, pf, pd = [], [], []
            t0, t1 = d - .42 / pages, d + .42 / pages
            for side, along_ in (((lambda q: (-hw + more, more + (H - 2. * more) * q)), -a), ((lambda q: (hw - .002 - (W - .002 - more) * q, H - more)), b), ((lambda q: (hw - .002 - (W - .002 - more) * q, more)), -b)):
                m = 8
                first = len(pv)
                for q in range(m + 1):
                    sa, sb = side(q / m)
                    pv += [P(sa, sb, t0), P(sa, sb, t1)]
                for q in range(m):
                    pf.append((first + 2 * q, first + 2 * q + 2, first + 2 * q + 3, first + 2 * q + 1)); pd.append(tuple(along_))
            w.mesh_part(kit_, "magazine %d pages" % idx, unity.PAPER, pv, pf, face_dirs=pd)
        for g in (.27, .73):
            line = [P(hw + .0002, H * g + q, .5) for q in (-.0055, .0055)]
            w.tube(kit_, "magazine staple", unity.CHROME, line, .00035, 4, caps=False)
    unity.magazine = magazine
    try: finer(kit, unity, "Kit_MagazineRack")
    finally: unity.magazine = plain


def build_MagazineRack(kit): magazines(kit)
