"""The handles of the map's doors for the Unreal build only: a commercial lever of about 1987 and its rose.

A lever is one casting: a turned hub, a neck that sweeps into the grip without a joint, a grip that is flatter than it is high and grows a
little towards the hand, and an end that returns to the door so that no sleeve catches. In the neck is the hole through which a pin lets it
off its spindle. The rose is pressed sheet with a rolled rim over the spring's collar, held through the door by two screws.

FrontRoomsDoorHandles.cpp turns the lever about the origin, the spindle's axis on the rose's face; the far side is the same lever mirrored.
Unity's axes of these parts are x to the hinge, y up, z to the room (interact_lock_lever.py, interact_lock_rose.py); Blender's are -x, z, -y.
"""
import math

import unreal_shapes as s
from unreal_building import Body
from unreal_shapes import Vector

MODELS = {"interact_lock_lever": ("Kit_Lock_Lever", "A"), "interact_lock_rose": ("Kit_Lock_Rose", "A")}
SMOOTH_ANGLE, REFINE = 42., False
SLOTS = {}
VARIANTS = {"Kit_Lock_Lever": {"Kit_Lock_Lever_Brass": {"Prop_Chrome": "Prop_Brass"}}, "Kit_Lock_Rose": {"Kit_Lock_Rose_Brass": {"Prop_Chrome": "Prop_Brass"}}}
METAL, DARK = "Prop_Chrome", "Prop_PlasticBlack"


def oval(half_up, half_out, power, sides):
    """A section between an ellipse (2) and a rectangle with round corners (4)."""
    out = []
    for k in range(sides):
        a = 2. * math.pi * (k + .5) / sides
        c, n = math.cos(a), math.sin(a)
        out.append((math.copysign(abs(c) ** (2. / power), c) * half_up, math.copysign(abs(n) ** (2. / power), n) * half_out))
    return out


def build_Lock_Lever(kit):
    data = s.dress(kit, "Kit_Lock_Lever")
    for lv in (0, 1, 2):
        lods, sides = str(lv), (24, 14, 8)[lv]
        # The line of the casting in the plane of hinge and room: (x to the hinge, z to the room), half height, half depth, squareness.
        line = [((0., .0115), .00860, .00860, 2.), ((0., .0200), .00835, .00835, 2.), ((0., .0270), .00830, .00830, 2.)]
        elbow, bend, mid = (7, 4, 2)[lv], .0165, .0466
        for k in range(1, elbow + 1):
            t = k / elbow
            a = math.pi / 2. * t
            grow = t * t * (3. - 2. * t)
            line.append(((bend * (1. - math.cos(a)), mid - bend + bend * math.sin(a)), .00830 + .00090 * grow, .00830 - .00170 * grow, 2. + .5 * grow))
        for x, up, out in ((.0420, .00930, .00670), (.0700, .00965, .00690), (.0940, .00975, .00700)) if lv < 2 else ((.0940, .00975, .00700),): line.append(((x, mid), up, out, 2.55))
        back, turn, end = .0145, (7, 4, 2)[lv], .1142
        for k in range(1, turn + 1):
            a = math.pi / 2. * k / turn
            line.append(((end - back + back * math.sin(a), mid - back + back * math.cos(a)), .00975 - .00040 * k / turn, .00700 - .00030 * k / turn, 2.55))
        for z, share in ((.0250, 1.), (.0222, .93), (.0203, .74), (.0193, .40)) if lv < 2 else ((.0215, 1.), (.0193, .5)): line.append(((end, z), .00935 * share, .00670 * share, 2.5))
        rings = []
        for k, ((x, z), up, out, power) in enumerate(line):
            a, b = line[max(k - 1, 0)][0], line[min(k + 1, len(line) - 1)][0]
            way = Vector((b[0] - a[0], b[1] - a[1])).normalized()
            if k == 0: way = Vector((0., 1.))
            if k >= len(line) - (4 if lv < 2 else 2): way = Vector((0., -1.))
            # Across the line in its plane; for the neck that is away from the hinge, for the grip to the room.
            side = Vector((-way.y, way.x))
            rings.append([Vector((-(x + side.x * o), -(z + side.y * o), u)) for u, o in oval(up, out, power, sides)])
        body = Body()
        body.rings(rings, close=True)
        # The hub: turned, with two fine lines and a chamfer, and a hair of a gap to the rose.
        turned = [(.0112, .0004), (.0120, .0009), (.0120, .0046), (.01165, .0049), (.01165, .0054), (.0120, .0057), (.0120, .0088), (.0114, .0101), (.0100, .0110), (.0090, .0118), (.00862, .0135), (.0080, .0138)]
        if lv: turned = [(.0120, .0004), (.0120, .0088), (.0102, .0109), (.00862, .0135), (.0079, .0138)] if lv == 1 else [(.0120, .0004), (.0115, .0100), (.0079, .0138)]
        face = s.front(0.)
        round_ = (36, 18, 10)[lv]
        hub = Body().rings([[face(u, v, w) for u, v in s.circle(r, round_)] for r, w in turned[::-1]])
        hub.made(kit, "lever hub", METAL, lods, wear=False)
        made = body.made(kit, "lever", METAL, lods, wear=False)
        facing(made)
        if lv == 0:
            # The pin's hole below the neck.
            below = lambda u, v, w=0.: Vector((u, -.0222 + v, -.00834 - w))
            Body().rings([[below(u, v, o) for u, v in s.circle(r, 10)] for r, o in ((.0015, .00002), (.0011, -.0008))], inward=True, close=True).made(kit, "pin hole", METAL, lods, wear=False)
    s.fits(kit, data, .0012)


def facing(part):
    """A skin that was swept from several sides, turned outwards."""
    import bmesh
    mesh = bmesh.new()
    mesh.from_mesh(part.data)
    bmesh.ops.recalc_face_normals(mesh, faces=mesh.faces[:])
    mesh.to_mesh(part.data)
    mesh.free()


def build_Lock_Rose(kit):
    data = s.dress(kit, "Kit_Lock_Rose")
    face = s.front(0.)
    for lv in (0, 1, 2):
        lods, sides = str(lv), (56, 28, 14)[lv]
        # From the middle outwards: the collar with a step for the lever's hub, a cove, the pressed dish and its rolled rim.
        line = [(.0126, .0092), (.0130, .0100), (.0152, .0100), (.0160, .0096), (.0163, .0088), (.0163, .0068), (.0168, .0056), (.0180, .0048), (.0196, .0046),
                (.0201, .0043), (.0206, .0045), (.0290, .0040), (.0325, .0034), (.0340, .0028), (.0348, .0018), (.0350, .0008), (.0350, 0.)]
        if lv == 1: line = [(.0126, .0092), (.0130, .0100), (.0160, .0097), (.0163, .0068), (.0185, .0047), (.0300, .0039), (.0340, .0028), (.0350, .0008), (.0350, 0.)]
        if lv == 2: line = [(.0010, .0100), (.0160, .0097), (.0165, .0050), (.0325, .0036), (.0350, 0.)]
        body = Body().rings([[face(u, v, w) for u, v in s.circle(r, sides)] for r, w in line])
        if lv == 2: body.fill(s.circle(.0010, sides), [], face, .0100)
        body.made(kit, "rose", METAL, lods, wear=False)
        if lv < 2: Body().fill(s.circle(.0126, sides), [], face, .0092).made(kit, "collar", DARK, lods, wear=False)
        for z, turn in ((.0258, 1.25), (-.0258, 2.05)):
            if lv == 2: continue
            n = (18, 10)[lv]
            ring = lambda r, o: [face(u, v, o) for u, v in s.circle(r, n, (0., z))]
            base = .0043
            if lv == 0: Body().rings([ring(.0037, base), ring(.0041, base - .0006)]).fill(s.circle(.0037, n, (0., z)), [], face, base).made(kit, "screw seat", METAL, lods, wear=False)
            dome = [(.0012, base + .0012), (.0024, base + .0009), (.0031, base + .0005), (.0034, base - .0003)] if lv == 0 else [(.0016, base + .0011), (.0034, base - .0003)]
            Body().rings([ring(r, o) for r, o in dome]).fill(s.circle(dome[0][0], n, (0., z)), [], face, dome[0][1]).made(kit, "rose screw", METAL, lods, wear=False)
            c, k = math.cos(turn), math.sin(turn)
            strip = [(-.0029, .00052), (-.0018, .00106), (-.0009, .00128), (.0009, .00128), (.0018, .00106), (.0029, .00052)]
            slot = Body()
            rows = [[slot.mesh.verts.new(face(a * c - b * k, z + a * k + b * c, base + o)) for b in (-.00042, .00042)] for a, o in strip]
            for p, q in zip(rows, rows[1:]): slot.mesh.faces.new((p[0], q[0], q[1], p[1]))
            slot.made(kit, "rose screw slot", DARK, lods, wear=False)
    s.fits(kit, data, .0012)
