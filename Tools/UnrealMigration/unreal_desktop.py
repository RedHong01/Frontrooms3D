"""What lies on and under an office desk, for the Unreal build only: paper in heaps, and the bin.

Unity's paper stack is a few white blocks. Here a heap is made of thin bundles that were never squared up, pages that curl, folders with
papers in them; three heaps in all: a day's work, a printout that nobody tore apart, and a pile somebody meant to file. The bin has a liner
or what was thrown into it. Sizes, stands and anchors stay Unity's (assets/{paper_stack,trash_bin}.py).

Every page and every edge is one finish that knows what it is (FrontRoomsPropUse.h, Carried); which letter, form or printout a page is
follows from its number and the place.
"""
import math
import random

import bmesh
from mathutils import Matrix, Vector, noise

import unreal_shapes as s
from unreal_shapes import Body, block, rounded, tell
from unreal_wear import EDGES, FOLDER, NOTE, PAGE, own, use, worn

SMOOTH_ANGLE, REFINE = 40.0, False
SLOTS = {}
LETTER = (.216, .279)


class Heap:
    """Paper that lies on paper: every piece goes onto what is there."""

    def __init__(self, kit, name):
        self.kit, self.name, self.top, self.count = kit, name, 0., 0
        self.slot = worn("Prop_PlasticWhite")
        self.dice = random.Random(name)
        self.risen = []                                 # pages that do not lie flat: what comes on top of them follows them

    def add(self, name, mesh, kind, number=None):
        self.count += 1
        obj = self.kit._new_object(name, mesh, self.slot, "keep", "xz")
        return tell(obj, "0", kind, own(f"{self.name} {name}", self.count) if number is None else number)

    def under(self, x, y):
        """How high one has to lie there, to lie on all that rises."""
        high = 0.
        for (ax, ay), c, r, (w, l), height in self.risen:
            u, v = ((x - ax) * c + (y - ay) * r) / w, ((y - ay) * c - (x - ax) * r) / l
            # Past its edge one goes on as high: paper does not drop over the edge of a page.
            if abs(u) <= .7 and abs(v) <= .7: high = max(high, height(x, y, max(-.5, min(.5, u)), max(-.5, min(.5, v))) + .0011)
        return high

    def slab(self, size, at, turn, thick, kind=EDGES, top=PAGE, lift=0., grid=None):
        """A bundle: its edges, and the page on top. lift(u, v): how far the top page rises from the bundle (metres, -.5 to .5)."""
        w, l = size
        c, r = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        place = lambda u, v, z: Vector((at[0] + u * c - v * r, at[1] + u * r + v * c, z))
        z0, z1 = self.top, self.top + thick
        sides = bmesh.new()
        uv = sides.loops.layers.uv.new("UVMap")
        corners = [(-w / 2., -l / 2.), (w / 2., -l / 2.), (w / 2., l / 2.), (-w / 2., l / 2.)]
        far = 0.
        if thick > .0003:
            for (ua, va), (ub, vb) in zip(corners, corners[1:] + corners[:1]):
                long = math.hypot(ub - ua, vb - va)
                face = sides.faces.new([sides.verts.new(p) for p in (place(ua, va, z0), place(ub, vb, z0), place(ub, vb, z1), place(ua, va, z1))])
                for loop, t in zip(face.loops, ((far, z0), (far + long, z0), (far + long, z1), (far, z1))): loop[uv].uv = (t[0], 1. - t[1])
                far += long
            self.add("edges", sides, kind)
        else: sides.free()
        sheet = bmesh.new()
        uv = sheet.loops.layers.uv.new("UVMap")
        nu, nv = grid or ((1, 1) if not lift else (6, 8))
        rows = []
        below = Heap.under.__get__(type("Below", (), {"risen": list(self.risen)})())                    # as it is before this one
        height = lambda x, y, u, v: max(z1 + .00012, below(x, y)) + lift(u, v)
        k = .6 if top == NOTE else 1.                   # what is written was laid out for a smaller note
        for j in range(nv + 1):
            row = []
            for i in range(nu + 1):
                u, v = w * (i / nu - .5), l * (j / nv - .5)
                p = place(u, v, z1 + .00012)
                if lift: p.z = height(p.x, p.y, u / w, v / l)
                row.append((sheet.verts.new(p), (k * (u + w / 2.), 1. - k * (v + l / 2.))))
            rows.append(row)
        for a, b in zip(rows, rows[1:]):
            for i in range(nu):
                for way in (1, -1) if lift else (1,):
                    quad = [a[i], a[i + 1], b[i + 1], b[i]][::way]
                    if way < 0: quad = [(sheet.verts.new(p.co - Vector((0., 0., .0002))), t) for p, t in quad]
                    face = sheet.faces.new([p for p, _ in quad])
                    for loop, (_, t) in zip(face.loops, quad): loop[uv].uv = t
        self.add("page", sheet, top)
        if lift: self.risen.append((at, c, r, size, height))
        self.top = z1 + .0002

    def bundle(self, at, turn, thick, land=False, loose=1., last=None, top=PAGE):
        """Many slabs that slid against each other."""
        size = LETTER[::-1] if land else LETTER
        left = thick
        while left > 0.:
            t = min(left, self.dice.uniform(.0006, .0026))
            left -= t
            shift = (at[0] + self.dice.gauss(0., .0022 * loose), at[1] + self.dice.gauss(0., .0022 * loose))
            self.slab(size, shift, turn + self.dice.gauss(0., .75 * loose), t, lift=last if left <= 0. and last else 0., top=top)

    def folder(self, at, turn, inside=.004, tab=0, bulge=.002):
        """A manila folder with papers in it, its front leaf a little open."""
        w, l = .298, .238
        self.slab((w, l), at, turn, .0006, FOLDER, FOLDER)
        c, r = math.cos(math.radians(turn)), math.sin(math.radians(turn))
        x = -w / 2. + .050 + tab * .099
        y = -l / 2. - .0060
        spot = (at[0] + x * c - y * r, at[1] + x * r + y * c)
        below = self.top
        self.top -= .0008
        self.slab((.088, .0130), spot, turn, .0004, FOLDER, FOLDER)
        self.top = below
        self.slab((LETTER[1], LETTER[0]), (at[0] + .004, at[1] - .004), turn + self.dice.uniform(-1.2, 1.2), inside)
        self.slab((w, l - .012), (at[0] - .006 * r, at[1] + .006 * c), turn, .0006, FOLDER, FOLDER, lift=(lambda u, v: bulge * max(0., .5 - v) ** 2 * (1. + .8 * u)) if bulge else 0., grid=(4, 6))


def curl(amount, corner=(1, 1), reach=.55):
    """One corner comes up."""
    return lambda u, v: amount * max(0., (u * corner[0] + v * corner[1]) - (1. - reach)) ** 2 * 6.


def sag(heap, edge, amount):
    return lambda u, v: -amount * max(0., -v - edge) ** 2 * 40.


def paper_stack(form):
    def build(kit):
        h = Heap(kit, "stack " + form)
        if form == "A":
            h.bundle((-.030, .014), 2., .030, loose=1.2)
            h.slab(LETTER, (-.036, .002), 5., .0002, lift=lambda u, v: .0001 + .004 * max(0., v - .25) ** 2)
            h.bundle((.010, -.004), -4., .019, land=True, loose=1.4)
            h.bundle((-.036, .016), -8., .011, loose=1.3)           # only what nothing lies on may curl
            h.folder((-.002, -.008), 4., .0045, 1)
            h.slab((.140, .216), (-.066, .002), -13., .0002, lift=curl(.0148))
        elif form == "B":
            # Continuous paper, folded as it came out of the printer, with the last page thrown back.
            z = 0.
            for k in range(26):
                h.slab((.280, .2794), (h.dice.gauss(0., .0012), h.dice.gauss(0., .0016)), h.dice.gauss(0., .22), .0021, top=PAGE)
            h.slab((.280, .2794), (.002, .0), .4, .0002, lift=lambda u, v: .0009 + .030 * max(0., v - .12) ** 1.8)
            h.slab(LETTER, (-.036, .004), 11., .0002, lift=curl(.009, (-1, 1)))
            h.slab((.076, .076), (.092, -.085), -6., .0002, top=NOTE, lift=lambda u, v: .006 * max(0., -v) ** 1.6)
        else:
            h.folder((.004, .004), -3., .007, 0, 0.)
            h.bundle((-.012, .006), 6., .010, land=True, loose=2.2)
            h.folder((-.006, .010), 7., .006, 2, 0.)
            h.bundle((.014, -.006), -11., .009, loose=2.6)
            h.folder((.000, .000), 1.5, .010, 1, 0.)
            h.bundle((-.020, .008), -5., .006, loose=2.4)
            h.slab((.108, .140), (.060, -.030), 21., .0002, lift=curl(.008))
        clip(kit, h, form)
        data = s.dress(kit, "Kit_PaperStack")
        s.fits(kit, data, .012)
    return build


def clip(kit, heap, form):
    """A black spring clip on the edge of the top folder, in the first and the last heap."""
    if form == "B": return
    K = worn("Prop_SteelBlack")
    z, x, turn = heap.top, (.146, .147)[form == "C"], math.radians(4. if form == "A" else 1.5)
    spin = Matrix.Translation((0., -.008 if form == "A" else 0., 0.)) @ Matrix.Rotation(turn, 4, "Z")
    at = lambda u, v, w=0.: spin @ Vector((x + w, v, z + u))
    profile = [(-.0115, -.011), (-.0100, .0068), (.0020, .0068), (.0034, -.011)]
    body = Body()
    rows = [[body.mesh.verts.new(at(u, v, w)) for u, w in profile] for v in (-.016, .016)]
    for i in range(3): body.mesh.faces.new((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i])[::-1])
    for side in (0, 1): body.mesh.faces.new(rows[side][::1 if side else -1])
    body.made(kit, "clip", K, "0")
    wire = [at(.0036, -.0105, -.0100), at(.0052, -.0080, -.0220), at(.0052, .0, -.0320), at(.0052, .0080, -.0220), at(.0036, .0105, -.0100)]
    s.cable(kit, "clip wire", "Prop_Chrome", s.curve(wire, 4), .0009, 6)


# ---------------------------------------------------------------- the bin
def bin_(form):
    def build(kit):
        import trash_bin as unity
        unity.build(kit)
        G = worn("Prop_PlasticGrey")
        for part in kit.parts:
            for k, material in enumerate(part.data.materials):
                if material.name == "Prop_PlasticGrey": part.data.materials[k] = kit._material(G)
        dice = random.Random("bin " + form)
        ring = lambda z, grow: [Vector((u, v, z)) for u, v in rounded(2. * (unity.BASE_HX + unity._t(z) + grow), 2. * (unity.BASE_HY + unity._t(z) + grow), unity.BASE_R + unity._t(z) + grow, 10)]
        if form == "B":
            # A liner, pulled over the rim in folds.
            slot = worn("Prop_PlasticBlack")
            skirt = Body()
            rows = []
            for k, (z, grow) in enumerate(((.318, .0100), (.340, .0125), (.362, .0146), (.377, .0138), (.3835, .0070), (.3835, -.0030), (.376, -.0100), (.358, -.0112), (.330, -.0106), (.240, -.0098), (.120, -.0100), (.016, -.0120))):
                points = ring(z, grow)
                for i, p in enumerate(points):
                    fold = noise.noise(Vector((i * .9, k * .35, 3.))) * (.0042 if k < 3 else .0026)
                    out = Vector((p.x, p.y, 0.)).normalized()
                    p += out * fold
                    if k == 0: p.z += .009 * noise.noise(Vector((i * .55, 7., 1.)))
                rows.append(points)
            skirt.rings([r for r in rows][::-1], inward=True)
            skirt.made(kit, "liner", slot, "0", wear=False)
        # What was thrown in: balls of paper.
        # They lie on one another and on a layer of more, so that only what shows from above is there.
        def creased(body, name, k):
            """Paper keeps every fold as a hard line."""
            body.normal_update()
            bmesh.ops.split_edges(body, edges=[e for e in body.edges if len(e.link_faces) == 2 and e.calc_face_angle(0.) > .16])
            uv = body.loops.layers.uv.new("UVMap")
            turn = Matrix.Rotation(dice.uniform(0., 6.28), 2)
            for face in body.faces:
                for loop in face.loops:
                    at = turn @ loop.vert.co.xy
                    loop[uv].uv = (at.x + .11, 1. - (at.y + .13))
            tell(kit._new_object(name, body, worn("Prop_PlasticWhite"), "keep", "xz"), "0", PAGE, own("ball " + form, k))

        def ridge(at):
            return 1. - min(1., 2.3 * abs(noise.noise(at)))

        bed, first, second = {"A": (.118, .160, .215), "B": (.222, .262, .312)}[form]
        layer, rows = bmesh.new(), []
        for k, share in enumerate((1., .84, .66, .48, .30, .13)):
            row = []
            for i, p in enumerate(ring(bed, -.0125)):
                if i % 2: continue
                at = Vector((p.x * share, p.y * share, 0.))
                at.z = bed + .030 * ridge(at * 21. + Vector((3., 9., 1.))) + .013 * ridge(at * 47.) - .034
                row.append(layer.verts.new(at))
            rows.append(row)
        for one, two in zip(rows, rows[1:]):
            for i in range(len(one)):
                j = (i + 1) % len(one)
                layer.faces.new((one[i], one[j], two[j])), layer.faces.new((one[i], two[j], two[i]))
        layer.faces.new(rows[-1])
        bmesh.ops.triangulate(layer, faces=layer.faces[:])
        if sum(f.normal.z for f in layer.faces) < 0: bmesh.ops.reverse_faces(layer, faces=layer.faces[:])
        creased(layer, "paper layer", 0)
        balls = []
        for height, count in ((first, 5), (second, 2)):
            for _ in range(count):
                size, best = dice.uniform(.034, .046), None
                for _ in range(80):
                    at = Vector((dice.uniform(-.100, .100), dice.uniform(-.052, .052), height + dice.uniform(-.007, .007)))
                    gap = min([(at - q).length - .84 * (size + r) for q, r in balls] or [1.])
                    if best is None or gap > best[0]: best = (gap, at)
                    if gap > 0.: break
                balls.append((best[1], size))
        for k, (place, size) in enumerate(balls):
            ball = bmesh.new()
            bmesh.ops.create_icosphere(ball, subdivisions=3, radius=1.)
            shift = Vector((dice.uniform(0., 90.), dice.uniform(0., 90.), k))
            for v in ball.verts:
                d = v.co.normalized()
                v.co = d * size * (.66 + .30 * ridge(d * 1.25 + shift) + .15 * ridge(d * 2.9 + shift))
            ball.transform(Matrix.Translation(place) @ Matrix.Rotation(dice.uniform(0., 3.1), 4, "Z") @ Matrix.Diagonal((1.12, .96, .86, 1.)))
            creased(ball, "paper ball", 1 + k)
        kit.meta["lodBudget"] = [5000]
    return build


FORMS = {"Kit_PaperStack": (paper_stack, "ABC", ("Prop_PlasticWhite_Worn",)), "Kit_TrashBin": (bin_, "AB", ("Prop_PlasticGrey_Worn",))}
for _kit, (_make, _forms, _slots) in FORMS.items():
    for _form in _forms:
        _name = _kit if _form == "A" else f"{_kit}__{_form}"
        SLOTS[_name] = (_slots,)

        def _build(kit, make=_make, form=_form):
            use(kit)
            make(form)(kit)
        globals()["build" + _name[3:]] = _build
