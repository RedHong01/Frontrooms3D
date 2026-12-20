"""FRONTROOMSSS L11 whole fixture (lamp_square, 2026-12-19).

Red 2026-12-19 15:2x PST in the lamp_square chat: refine the lens (the lamp cover) and the lamp structure, and try to
build the whole fixture directly. This builds every part of L11 at its real size, in L11's rings (build_lamps.py
LENSED["L11"]: T-bar inner edge 288, flange 8, channel 13 on the long sides and 6 at the ends, door 12, lens seat 20.5):

  ceiling   T-bar grid (24 face, web, bulb) and lay-in tiles round the lamp
  housing   steel pan (walls, top, bottom lip, the upturn that walls the channel), the light trap over the channel,
            sloped white reflector walls on the hinge and latch sides, white end walls
  ballast   the ballast on the pan top under its white cover (two screws)
  holders   four white tombstone lampholders on the socket end wall, their pin slots, the wires to the ballast cover
  lamps     two U-bent T12 lamps (FB40 U6 type: 38 across, legs 152 apart), aluminium caps, black ends
  clips     the support clips at the bends
  door      formed steel frame: white face, lit return, the tray the lens sits on, dark outer wall, mitred corners,
            two hinges (+X), two cam latches (-X)
  lens      clear Pattern 12 acrylic, 3.2 thick, cone prisms on its room face (4.8 square on 45 deg, 2.0 deep),
            a brown film toward the channel sides, four retainer clips

Then it renders the fixture in Cycles. No text, brand or logo anywhere. ASCII only.

Run (Blender 4.3):
  Blender --background --python build_square_full.py -- <outdir> [--views a,b] [--samples N] [--res WxH]
         [--save-blend] [--preview]
Views: front_on deg45_on deg45_off open_on whole exploded detail_on (bake_e bake_a: the lens seen straight up,
orthographic; layer_mid layer_back: the interior seen straight up without the lens, for the depth lens shader: mid = the
lamps, caps, holders, wires, clips and ballast cover, back = the pan top and walls; each writes its lamps-on light with alpha and
its diffuse colour as EXR and .npy, 2 px/mm over +-300 mm, the camera clipped below z 24.5 mm so the door and lens drop out;
obl_<bends|sockets|across>_<deg>: the lens from an oblique eye, orthographic, the truth the depth lens shader is checked
against, depth/fit_oblique.py).
Frame: mm in the code (metres in Blender), X across the lamps (hinges +X, latches -X), Y along the legs (sockets -Y,
bends +Y), Z up into the ceiling, Z = 0 the tile face. Unity sees (-x, z, -y) (build_lamps.py).
"""
import bpy
import bmesh
import math
import os
import sys
from mathutils import Vector, Matrix

ARGV = sys.argv[sys.argv.index("--") + 1:] if "--" in sys.argv else []
OUT = os.path.abspath(ARGV[0]) if ARGV and not ARGV[0].startswith("--") else os.path.join(os.path.dirname(os.path.abspath(__file__)), "full_out")


def opt(name, default):
    if name in ARGV:
        return ARGV[ARGV.index(name) + 1]
    return default


VIEWS = [v for v in opt("--views", "front_on,deg45_on,deg45_off,open_on,whole,exploded").split(",") if v]
SAMPLES = int(opt("--samples", "128"))
RES = [int(v) for v in opt("--res", "1600x900").split("x")]
SAVE_BLEND = "--save-blend" in ARGV
PREVIEW = "--preview" in ARGV
os.makedirs(OUT, exist_ok=True)
MM = 0.001

# --------------------------------------------------------------------------- L11 rings (build_lamps.py lensed_rings)
T_BAR = 24.0
HXT = HYT = 300.0 - T_BAR / 2              # 288 T-bar inner edge
FL, CH, EG = 8.0, 13.0, 6.0                # flange, channel (long sides), end gap
HXF = HYF = HXT - FL                       # 280 flange inner edge, where the housing turns up
HXDO, HYDO = HXT - FL - CH, HYT - FL - EG  # 267, 274 door outer edge
DW = 12.0
HXDI, HYDI = HXDO - DW, HYDO - DW          # 255, 262 door inner edge (the lit return)
ZSEAT = 20.5                               # the lens sits here (top of the return)
LENS_T = 3.2
TRAY = 2.5                                 # the tray lip under the lens edge
LEGS = (-228.0, -76.0, 76.0, 228.0)
ZT = 85.0                                  # lamp axis
RT = 38.1 / 2                              # T12
WALL = 295.2                               # housing interior face (sides and ends)
ZTOP = 115.2                               # housing top, interior face
Y_CAP0 = -278.0                            # lamp cap face (pins into the holder)
Y_GLASS0 = -253.0                          # glass starts past the 25 mm cap
Y_BEND_OUT = 282.0                         # bend, outer surface (lamp 560 long: the 600 module's)
BEND_R = 76.0
Y_BEND_C = Y_BEND_OUT - RT - BEND_R        # bend centre
HINGE_Y = (-144.0, 144.0)
CEIL_X = (-5100.0, 5100.0)
CEIL_Y = (-5100.0, 4500.0)


# --------------------------------------------------------------------------- geometry helpers (mm)
class Geo:
    def __init__(self):
        self.V, self.F, self.M = [], [], []

    def add(self, V, F, mat=0):
        o = len(self.V)
        self.V += [tuple(v) for v in V]
        self.F += [[i + o for i in f] for f in F]
        self.M += mat if isinstance(mat, list) else [mat] * len(F)
        return self

    def obj(self, name, mats, coll, smooth_angle=None, recalc=True):
        return new_mesh(name, self.V, self.F, mats, self.M, coll, smooth_angle, recalc)


def new_mesh(name, verts, faces, mats, face_mat, coll, smooth_angle=None, recalc=True):
    me = bpy.data.meshes.new(name)
    me.from_pydata([(v[0] * MM, v[1] * MM, v[2] * MM) for v in verts], [], [list(f) for f in faces])
    me.validate(clean_customdata=False)
    for m in mats:
        me.materials.append(m)
    if face_mat:
        me.polygons.foreach_set("material_index", face_mat[:len(me.polygons)])
    if recalc:
        bm = bmesh.new()
        bm.from_mesh(me)
        bmesh.ops.recalc_face_normals(bm, faces=bm.faces)
        bm.to_mesh(me)
        bm.free()
    if smooth_angle is not None:
        me.polygons.foreach_set("use_smooth", [True] * len(me.polygons))
        me.set_sharp_from_angle(angle=math.radians(smooth_angle))
    me.update()
    ob = bpy.data.objects.new(name, me)
    coll.objects.link(ob)
    return ob


def box_vf(x0, y0, z0, x1, y1, z1):
    V = [(x, y, z) for z in (z0, z1) for y in (y0, y1) for x in (x0, x1)]
    F = [(0, 2, 3, 1), (4, 5, 7, 6), (0, 1, 5, 4), (2, 6, 7, 3), (0, 4, 6, 2), (1, 3, 7, 5)]
    return V, F


def prism_vf(poly, a0, a1, to3d):
    """Extrude a convex 2D polygon (u, v) along a from a0 to a1; to3d(u, v, a) -> (x, y, z)."""
    n = len(poly)
    V = [to3d(u, v, a0) for u, v in poly] + [to3d(u, v, a1) for u, v in poly]
    F = [list(range(n))[::-1], list(range(n, 2 * n))]
    for i in range(n):
        j = (i + 1) % n
        F.append((i, j, n + j, n + i))
    return V, F


XY = lambda u, v, a: (u, v, a)              # polygon in plan, extruded in z
XZ = lambda u, v, a: (u, a, v)              # polygon in x-z, extruded along y
YZ = lambda u, v, a: (a, u, v)              # polygon in y-z, extruded along x


def cyl_vf(p0, p1, r, n=24, caps=True):
    p0, p1 = Vector(p0), Vector(p1)
    ax = (p1 - p0).normalized()
    e1 = ax.cross(Vector((0, 0, 1)))
    if e1.length < 1e-6:
        e1 = ax.cross(Vector((1, 0, 0)))
    e1.normalize()
    e2 = ax.cross(e1)
    ring = lambda p: [tuple(p + (e1 * math.cos(2 * math.pi * k / n) + e2 * math.sin(2 * math.pi * k / n)) * r) for k in range(n)]
    V = ring(p0) + ring(p1)
    F = [(k, (k + 1) % n, n + (k + 1) % n, n + k) for k in range(n)]
    if caps:
        F += [list(range(n))[::-1], list(range(n, 2 * n))]
    return V, F


def dome_vf(cx, cy, z, r, h, n=16, rings=3, down=True):
    """Low dome on a disc at z, bulging toward -z (down) by h: rivets, screw heads."""
    s = -1.0 if down else 1.0
    V, F = [], []
    for j in range(rings):
        t = j / rings
        rr = r * math.cos(t * math.pi / 2)
        zz = z + s * h * math.sin(t * math.pi / 2)
        V += [(cx + rr * math.cos(2 * math.pi * k / n), cy + rr * math.sin(2 * math.pi * k / n), zz) for k in range(n)]
    V.append((cx, cy, z + s * h))
    for j in range(rings - 1):
        for k in range(n):
            k1 = (k + 1) % n
            F.append((j * n + k, j * n + k1, (j + 1) * n + k1, (j + 1) * n + k))
    top = len(V) - 1
    for k in range(n):
        F.append(((rings - 1) * n + k, (rings - 1) * n + (k + 1) % n, top))
    F.append(list(range(n))[::-1])
    return V, F


def stadium(cx, cy, w, l, n=8):
    """Plan outline of a slot shape: w across x, l along y, round ends."""
    r = w / 2
    pts = []
    for k in range(n + 1):
        a = math.pi * k / n
        pts.append((cx + r * math.cos(a), cy + l / 2 - r + r * math.sin(a)))
    for k in range(n + 1):
        a = math.pi + math.pi * k / n
        pts.append((cx + r * math.cos(a), cy - l / 2 + r + r * math.sin(a)))
    return pts


def fillet_closed(pts, radii, segs):
    n = len(pts)
    out = []
    for i in range(n):
        P, A, B = Vector(pts[i]), Vector(pts[i - 1]), Vector(pts[(i + 1) % n])
        r = radii[i]
        if r <= 0 or segs <= 0:
            out.append((P.x, P.y))
            continue
        u1, u2 = (A - P).normalized(), (B - P).normalized()
        ang = math.acos(max(-1.0, min(1.0, u1.dot(u2))))
        if ang < 1e-3 or ang > math.pi - 1e-3:
            out.append((P.x, P.y))
            continue
        td = min(r / math.tan(ang / 2), (A - P).length * 0.49, (B - P).length * 0.49)
        r = td * math.tan(ang / 2)
        T1, T2 = P + u1 * td, P + u2 * td
        C = P + (u1 + u2).normalized() * (r / math.sin(ang / 2))
        a1 = math.atan2(T1.y - C.y, T1.x - C.x)
        a2 = math.atan2(T2.y - C.y, T2.x - C.x)
        da = (a2 - a1 + math.pi) % (2 * math.pi) - math.pi
        for k in range(segs + 1):
            a = a1 + da * k / segs
            out.append((C.x + r * math.cos(a), C.y + r * math.sin(a)))
    return out


def ring_sweep(prof, hx, hy, mat_of=None):
    """Sweep a closed (d, z) profile round the rectangle |x| = hx + d, |y| = hy + d: a closed ring, mitred corners."""
    V, F, M = [], [], []
    n = len(prof)
    for d, z in prof:
        X, Y = hx + d, hy + d
        V += [(X, -Y, z), (X, Y, z), (-X, Y, z), (-X, -Y, z)]
    for i in range(n):
        j = (i + 1) % n
        m = mat_of(prof[i], prof[j]) if mat_of else 0
        for s in range(4):
            s1 = (s + 1) % 4
            F.append((4 * i + s, 4 * i + s1, 4 * j + s1, 4 * j + s))
            M.append(m)
    return V, F, M


# --------------------------------------------------------------------------- materials
MATS = {}


def principled(name, base, rough=0.5, metal=0.0, spec=0.5, coat=0.0):
    m = bpy.data.materials.new(name)
    m.use_nodes = True
    p = m.node_tree.nodes.get("Principled BSDF")
    p.inputs["Base Color"].default_value = (*base, 1.0)
    p.inputs["Roughness"].default_value = rough
    p.inputs["Metallic"].default_value = metal
    p.inputs["Specular IOR Level"].default_value = spec
    p.inputs["Coat Weight"].default_value = coat
    MATS[name] = m
    return m


def node(nt, kind, loc=(0, 0), **inputs):
    n = nt.nodes.new(kind)
    n.location = loc
    for k, v in inputs.items():
        n.inputs[k].default_value = v
    return n


def make_materials():
    principled("Enamel", (0.80, 0.79, 0.75), 0.36, coat=0.15)
    principled("DoorEnamel", (0.78, 0.76, 0.70), 0.40, coat=0.1)
    principled("Channel", (0.030, 0.029, 0.027), 0.65, spec=0.3)
    principled("Zinc", (0.70, 0.71, 0.72), 0.36, metal=1.0)
    principled("Aluminium", (0.82, 0.82, 0.81), 0.30, metal=1.0)
    principled("Phenolic", (0.05, 0.045, 0.04), 0.45)
    principled("Holder", (0.85, 0.83, 0.77), 0.42)
    principled("Slot", (0.015, 0.015, 0.014), 0.6)
    principled("TBar", (0.78, 0.77, 0.73), 0.48, coat=0.05)
    principled("PanSteel", (0.56, 0.57, 0.57), 0.48, metal=0.55)
    principled("Ballast", (0.07, 0.07, 0.068), 0.55)
    for nm, c in (("WireRed", (0.45, 0.04, 0.03)), ("WireBlue", (0.03, 0.10, 0.40)), ("WireYellow", (0.60, 0.45, 0.04)),
                  ("WireWhite", (0.75, 0.74, 0.70))):
        principled(nm, c, 0.35)
    # ceiling tile: mineral fibre, fissures and pinholes
    m = principled("Tile", (0.70, 0.675, 0.60), 0.92, spec=0.3)
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    tc = node(nt, "ShaderNodeTexCoord", (-1200, 0))
    vor = node(nt, "ShaderNodeTexVoronoi", (-900, 200), Scale=260.0)
    nz = node(nt, "ShaderNodeTexNoise", (-900, -100), Scale=38.0, Detail=6.0, Roughness=0.6)
    nz2 = node(nt, "ShaderNodeTexNoise", (-900, -350), Scale=3.0, Detail=3.0)
    nt.links.new(tc.outputs["Object"], vor.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], nz.inputs["Vector"])
    nt.links.new(tc.outputs["Object"], nz2.inputs["Vector"])
    pits = node(nt, "ShaderNodeMapRange", (-650, 200), **{"From Min": 0.0, "From Max": 0.16, "To Min": -1.0, "To Max": 0.0})
    pits.clamp = True
    nt.links.new(vor.outputs["Distance"], pits.inputs["Value"])
    fis = node(nt, "ShaderNodeMapRange", (-650, -100), **{"From Min": 0.38, "From Max": 0.62, "To Min": 0.0, "To Max": 1.0})
    nt.links.new(nz.outputs["Fac"], fis.inputs["Value"])
    h = node(nt, "ShaderNodeMath", (-450, 100))
    h.operation = "ADD"
    nt.links.new(pits.outputs["Result"], h.inputs[0])
    nt.links.new(fis.outputs["Result"], h.inputs[1])
    bump = node(nt, "ShaderNodeBump", (-250, -200), Strength=0.35, Distance=0.0006)
    nt.links.new(h.outputs["Value"], bump.inputs["Height"])
    nt.links.new(bump.outputs["Normal"], p.inputs["Normal"])
    mix = node(nt, "ShaderNodeMixRGB", (-250, 250))
    mix.inputs["Color1"].default_value = (0.64, 0.61, 0.53, 1)
    mix.inputs["Color2"].default_value = (0.73, 0.705, 0.63, 1)
    nt.links.new(nz2.outputs["Fac"], mix.inputs["Fac"])
    nt.links.new(mix.outputs["Color"], p.inputs["Base Color"])

    # lamp glass: phosphor white, emission, black ends near the caps (object y, both legs start at Y_GLASS0)
    m = principled("Tube", (0.90, 0.89, 0.86), 0.22, coat=0.4)
    nt = m.node_tree
    p = nt.nodes["Principled BSDF"]
    tc = node(nt, "ShaderNodeTexCoord", (-1300, 0))
    sep = node(nt, "ShaderNodeSeparateXYZ", (-1100, 0))
    nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
    dim = node(nt, "ShaderNodeMapRange", (-850, 150), **{"From Min": Y_GLASS0 * MM, "From Max": (Y_GLASS0 + 30) * MM, "To Min": 0.22, "To Max": 1.0})
    dim.clamp = True
    nt.links.new(sep.outputs["Y"], dim.inputs["Value"])
    blk = node(nt, "ShaderNodeMapRange", (-850, -150), **{"From Min": (Y_GLASS0 + 4) * MM, "From Max": (Y_GLASS0 + 16) * MM, "To Min": 0.0, "To Max": 1.0})
    blk.clamp = True
    nt.links.new(sep.outputs["Y"], blk.inputs["Value"])
    col = node(nt, "ShaderNodeMixRGB", (-600, -150))
    col.inputs["Color1"].default_value = (0.16, 0.15, 0.14, 1)
    col.inputs["Color2"].default_value = (0.90, 0.89, 0.86, 1)
    nt.links.new(blk.outputs["Result"], col.inputs["Fac"])
    nt.links.new(col.outputs["Color"], p.inputs["Base Color"])
    on = node(nt, "ShaderNodeValue", (-850, 350))
    on.name = "LAMP_ON"
    on.outputs[0].default_value = 0.0
    emul = node(nt, "ShaderNodeMath", (-600, 250))
    emul.operation = "MULTIPLY"
    nt.links.new(on.outputs[0], emul.inputs[0])
    nt.links.new(dim.outputs["Result"], emul.inputs[1])
    p.inputs["Emission Color"].default_value = (1.0, 0.93, 0.80, 1.0)
    nt.links.new(emul.outputs["Value"], p.inputs["Emission Strength"])

    # lens: clear acrylic; the room face carries the cone prisms (a bump field), the lamp face is smooth with the film;
    # shadow rays pass (so lamp light reaches the lit return and room light the cavity without caustics)
    for nm, prisms in (("LensPrism", True), ("LensTop", False)):
        m = bpy.data.materials.new(nm)
        m.use_nodes = True
        MATS[nm] = m
        nt = m.node_tree
        p = nt.nodes["Principled BSDF"]
        out = nt.nodes["Material Output"]
        p.inputs["Transmission Weight"].default_value = 1.0
        p.inputs["IOR"].default_value = 1.49
        p.inputs["Roughness"].default_value = 0.035
        tc = node(nt, "ShaderNodeTexCoord", (-1700, 0))
        sep = node(nt, "ShaderNodeSeparateXYZ", (-1500, 300))
        nt.links.new(tc.outputs["Object"], sep.inputs["Vector"])
        # film toward the channel (long) sides: exp(-(255 - |x|) / 45 mm)
        ax = node(nt, "ShaderNodeMath", (-1300, 300)); ax.operation = "ABSOLUTE"
        nt.links.new(sep.outputs["X"], ax.inputs[0])
        d = node(nt, "ShaderNodeMath", (-1150, 300)); d.operation = "SUBTRACT"; d.inputs[0].default_value = HXDI * MM
        nt.links.new(ax.outputs[0], d.inputs[1])
        q = node(nt, "ShaderNodeMath", (-1000, 300)); q.operation = "DIVIDE"; q.inputs[1].default_value = -0.045
        nt.links.new(d.outputs[0], q.inputs[0])
        e = node(nt, "ShaderNodeMath", (-850, 300)); e.operation = "EXPONENT"
        nt.links.new(q.outputs[0], e.inputs[0])
        f = node(nt, "ShaderNodeMath", (-700, 300)); f.operation = "MULTIPLY_ADD"; f.inputs[1].default_value = 0.55; f.inputs[2].default_value = 0.10
        nt.links.new(e.outputs[0], f.inputs[0])
        tint = node(nt, "ShaderNodeMixRGB", (-500, 300))
        tint.name = "FILM_TINT"
        tint.inputs["Color1"].default_value = (0.975, 0.965, 0.93, 1)
        tint.inputs["Color2"].default_value = (0.62, 0.50, 0.33, 1) if not prisms else (0.975, 0.965, 0.93, 1)
        nt.links.new(f.outputs[0], tint.inputs["Fac"])
        nt.links.new(tint.outputs["Color"], p.inputs["Base Color"])
        if prisms:
            mm = node(nt, "ShaderNodeVectorMath", (-1500, -200)); mm.operation = "MULTIPLY"
            mm.inputs[1].default_value = (1000.0, 1000.0, 0.0)
            nt.links.new(tc.outputs["Object"], mm.inputs[0])
            rot = node(nt, "ShaderNodeVectorRotate", (-1300, -200)); rot.rotation_type = "Z_AXIS"
            rot.name = "PRISM_ROT"
            rot.inputs["Angle"].default_value = math.radians(45.0)
            nt.links.new(mm.outputs[0], rot.inputs["Vector"])
            dv = node(nt, "ShaderNodeVectorMath", (-1100, -200)); dv.operation = "DIVIDE"
            dv.inputs[1].default_value = (4.8, 4.8, 1.0)
            nt.links.new(rot.outputs[0], dv.inputs[0])
            fr = node(nt, "ShaderNodeVectorMath", (-950, -200)); fr.operation = "FRACTION"
            nt.links.new(dv.outputs[0], fr.inputs[0])
            sb = node(nt, "ShaderNodeVectorMath", (-800, -200)); sb.operation = "SUBTRACT"
            sb.inputs[1].default_value = (0.5, 0.5, 0.0)
            nt.links.new(fr.outputs[0], sb.inputs[0])
            fl = node(nt, "ShaderNodeVectorMath", (-650, -200)); fl.operation = "MULTIPLY"
            fl.inputs[1].default_value = (1.0, 1.0, 0.0)
            nt.links.new(sb.outputs[0], fl.inputs[0])
            ln = node(nt, "ShaderNodeVectorMath", (-500, -200)); ln.operation = "LENGTH"
            nt.links.new(fl.outputs[0], ln.inputs[0])
            # cone: height 2.0 mm at the centre, 0 at r = 0.5 cell (2.4 mm); flat between the cones
            hh = node(nt, "ShaderNodeMapRange", (-330, -200), **{"From Min": 0.0, "From Max": 0.5, "To Min": 2.0, "To Max": 0.0})
            hh.clamp = True
            nt.links.new(ln.outputs["Value"], hh.inputs["Value"])
            bump = node(nt, "ShaderNodeBump", (-150, -200), Strength=1.0, Distance=0.001)
            nt.links.new(hh.outputs["Result"], bump.inputs["Height"])
            nt.links.new(bump.outputs["Normal"], p.inputs["Normal"])
        lp = node(nt, "ShaderNodeLightPath", (100, 400))
        tr = node(nt, "ShaderNodeBsdfTransparent", (100, -300))
        tr.inputs["Color"].default_value = (0.90, 0.89, 0.85, 1)
        mix = node(nt, "ShaderNodeMixShader", (350, 100))
        nt.links.new(lp.outputs["Is Shadow Ray"], mix.inputs[0])
        nt.links.new(p.outputs["BSDF"], mix.inputs[1])
        nt.links.new(tr.outputs["BSDF"], mix.inputs[2])
        nt.links.new(mix.outputs["Shader"], out.inputs["Surface"])


# --------------------------------------------------------------------------- parts
def build_ceiling(coll):
    tb = Geo()
    gx = [x + 300.0 for x in range(int(CEIL_X[0]) - 300, int(CEIL_X[1]) + 1, 600)]
    gy = [y + 300.0 for y in range(int(CEIL_Y[0]) - 300, int(CEIL_Y[1]) + 1, 600)]
    gx = [x for x in gx if CEIL_X[0] - 1 <= x <= CEIL_X[1] + 1]
    gy = [y for y in gy if CEIL_Y[0] - 1 <= y <= CEIL_Y[1] + 1]
    for x in gx:                                     # main runners along Y
        tb.add(*box_vf(x - 12, gy[0], -1.0, x + 12, gy[-1], 0.0))
        tb.add(*box_vf(x - 1.5, gy[0], 0.0, x + 1.5, gy[-1], 32.0))
        tb.add(*box_vf(x - 3.5, gy[0], 32.0, x + 3.5, gy[-1], 40.0))
    for y in gy:                                     # cross tees between the runners
        for xa, xb in zip(gx[:-1], gx[1:]):
            tb.add(*box_vf(xa + 12, y - 12, -1.0, xb - 12, y + 12, 0.0))
            tb.add(*box_vf(xa + 1.5, y - 1.5, 0.0, xb - 1.5, y + 1.5, 30.0))
    tb.obj("TBar", [MATS["TBar"]], coll)
    tl = Geo()
    for x0, x1 in zip(gx[:-1], gx[1:]):
        for y0, y1 in zip(gy[:-1], gy[1:]):
            cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
            if abs(cx) < 1 and abs(cy) < 1:
                continue
            tl.add(*box_vf(x0 + 1.5, y0 + 1.5, 0.05, x1 - 1.5, y1 - 1.5, 15.9))
    tl.obj("Tiles", [MATS["Tile"]], coll)


def build_housing(coll):
    g = Geo()
    E, P, K = 0, 1, 2          # enamel inside, pan steel outside, channel black
    # pan: four walls and the top, 0.8 thick, interior enamel
    o, i = WALL + 0.8, WALL
    for (x0, y0, x1, y1) in ((i, -o, o, o), (-o, -o, -i, o), (-i, i, i, o), (-i, -o, i, -i)):
        g.add(*box_vf(x0, y0, 0.8, x1, y1, ZTOP + 0.8), E)
    g.add(*box_vf(-o, -o, ZTOP, o, o, ZTOP + 0.8), E)
    # bottom lip 296 -> 280 at z 0..0.8 (seen 280..288 inside the T-bar), the upturn at 280 that walls the channel
    lip = [(HXF, 0.0), (o, 0.0), (o, 0.8), (HXF + 0.8, 0.8), (HXF + 0.8, 20.0), (HXF, 20.0)]
    lip = fillet_closed(lip, [0.9, 0, 0, 0, 0, 0], 4)
    V, F, M = ring_sweep([(d - HXF, z) for d, z in lip], HXF, HYF,
                         lambda a, b: K if (abs(a[0]) < 0.05 and abs(b[0]) < 0.05 and max(a[1], b[1]) > 1.5) else E)
    g.add(V, F, M)
    # light trap over the channel: a V on the long sides (apex 14), flat at the end gaps (z 20)
    for sx in (1, -1):
        xa, xm, xb = sx * HXF, sx * (HXF + HXDO) / 2, sx * HXDO
        for (u0, z0, u1, z1) in ((xa, 20.0, xm, 14.0), (xm, 14.0, xb, 20.0)):
            poly = [(u0, z0), (u1, z1), (u1, z1 + 0.6), (u0, z0 + 0.6)]
            if sx < 0:
                poly = poly[::-1]
            g.add(*prism_vf(poly, -HYDO, HYDO, XZ), K)
    for sy in (1, -1):
        g.add(*box_vf(-HXF, min(sy * HYDO, sy * HYF), 20.0, HXF, max(sy * HYDO, sy * HYF), 20.6), K)
    # sloped reflector walls (hinge and latch sides), white enamel both faces
    for sx in (1, -1):
        poly = [(HXF + 0.5, 20.6), (262.0, ZTOP), (262.0 + 0.8, ZTOP), (HXF + 1.3, 20.6)]
        poly = [(sx * u, v) for u, v in poly]
        if sx < 0:
            poly = poly[::-1]
        g.add(*prism_vf(poly, -WALL, WALL, XZ), E)
    return g.obj("Housing", [MATS["Enamel"], MATS["PanSteel"], MATS["Channel"]], coll, smooth_angle=40)


def build_ballast(coll):
    g = Geo()
    sec = [(-36.0, 68.0), (36.0, 68.0), (44.0, ZTOP - 0.8), (54.0, ZTOP - 0.8), (54.0, ZTOP), (-54.0, ZTOP),
           (-54.0, ZTOP - 0.8), (-44.0, ZTOP - 0.8)]
    sec = fillet_closed(sec, [3.0, 3.0, 2.0, 0.4, 0, 0, 0.4, 2.0], 5)
    g.add(*prism_vf(sec[::-1], -WALL + 0.3, WALL - 0.3, XZ), 0)
    for y in (-170.0, 170.0):
        g.add(*dome_vf(0.0, y, 68.0, 4.2, 1.8), 1)
        g.add(*box_vf(-0.5, y - 2.8, 66.1, 0.5, y + 2.8, 66.6), 2)
        g.add(*box_vf(-2.8, y - 0.5, 66.1, 2.8, y + 0.5, 66.6), 2)
    cover = g.obj("BallastCover", [MATS["Enamel"], MATS["Zinc"], MATS["Slot"]], coll, smooth_angle=35)
    b = Geo()
    b.add(*box_vf(-30.0, -118.0, ZTOP - 40.0, 30.0, 118.0, ZTOP - 0.05), 0)
    ballast = b.obj("Ballast", [MATS["Ballast"]], coll)
    return cover, ballast


def build_holders(coll):
    g = Geo()
    y_face = Y_CAP0 - 0.5
    for x in LEGS:
        tomb = [(x - 14.0, 63.0), (x + 14.0, 63.0)]
        for k in range(1, 12):
            a = math.pi * k / 12
            tomb.append((x + 14.0 * math.cos(a), 92.0 + 14.0 * math.sin(a)))
        tomb = [(x + 14.0, 92.0)] + tomb[2:] + [(x - 14.0, 92.0)]
        tomb = [(x - 14.0, 63.0), (x + 14.0, 63.0)] + tomb
        tomb = fillet_closed(tomb, [1.2, 1.2] + [0] * (len(tomb) - 2), 3)
        g.add(*prism_vf(tomb, -WALL, y_face, XZ), 0)
        # the pin slot down the face and the pin hole
        g.add(*box_vf(x - 1.6, y_face - 0.4, 63.5, x + 1.6, y_face + 0.1, ZT), 1)
        g.add(*cyl_vf((x, y_face - 0.4, ZT), (x, y_face + 0.1, ZT), 3.6, 16), 1)
        # mounting rib on the wall
        g.add(*box_vf(x - 9.0, -WALL, 104.0, x + 9.0, -WALL + 5.0, 110.0), 0)
    return g.obj("Lampholders", [MATS["Holder"], MATS["Slot"]], coll, smooth_angle=35)


def curve_obj(name, pts, radius, mat, coll, res=4):
    cu = bpy.data.curves.new(name, "CURVE")
    cu.dimensions = "3D"
    cu.bevel_depth = radius * MM
    cu.bevel_resolution = res
    cu.use_fill_caps = True
    sp = cu.splines.new("POLY")
    sp.points.add(len(pts) - 1)
    for k, p in enumerate(pts):
        sp.points[k].co = (p[0] * MM, p[1] * MM, p[2] * MM, 1.0)
    sp.use_smooth = True
    cu.materials.append(mat)
    ob = bpy.data.objects.new(name, cu)
    coll.objects.link(ob)
    return ob


def build_wires(coll):
    obs = []
    yw = -WALL + 9.0
    cols = {-228.0: ("WireBlue", "WireRed"), -76.0: ("WireYellow", "WireWhite"), 76.0: ("WireWhite", "WireYellow"), 228.0: ("WireRed", "WireBlue")}
    for x in LEGS:
        for k, dy in enumerate((-2.2, 2.2)):
            xe = 45.0 if x > 0 else -45.0
            zz = 108.0 + 2.2 * k
            pts = [(x + (2.0 if k else -2.0), yw + dy, 104.0), (x + (2.0 if k else -2.0), yw + dy, zz),
                   ((x + xe) / 2, yw + dy + 3.0, zz + 1.0), (xe, yw + dy + 6.0, zz + 0.5), (xe * 0.9, yw + dy + 14.0, zz)]
            obs.append(curve_obj("Wire", pts, 0.95, MATS[cols[x][k]], coll, 3))
    return obs


def u_path(xa, xb):
    xc = (xa + xb) / 2
    pts = [(xa, Y_GLASS0, ZT), (xa, Y_BEND_C, ZT)]
    n = 40
    for k in range(1, n):
        a = math.pi - math.pi * k / n
        pts.append((xc + BEND_R * math.cos(a), Y_BEND_C + BEND_R * math.sin(a), ZT))
    pts += [(xb, Y_BEND_C, ZT), (xb, Y_GLASS0, ZT)]
    return pts


def build_lamps(coll):
    obs = []
    for xa, xb in ((LEGS[0], LEGS[1]), (LEGS[2], LEGS[3])):
        obs.append(curve_obj("Lamp", u_path(xa, xb), RT, MATS["Tube"], coll, 6))
    g = Geo()
    for x in LEGS:
        g.add(*cyl_vf((x, Y_CAP0, ZT), (x, Y_GLASS0 + 0.5, ZT), RT + 0.35, 32), 0)
        g.add(*cyl_vf((x, Y_GLASS0 - 4.0, ZT), (x, Y_GLASS0 - 2.0, ZT), RT + 0.75, 32), 0)
        g.add(*cyl_vf((x, Y_CAP0 - 0.5, ZT), (x, Y_CAP0 + 0.1, ZT), 12.5, 24), 1)
    obs.append(g.obj("LampCaps", [MATS["Aluminium"], MATS["Phenolic"]], coll, smooth_angle=30))
    return obs


def build_clips(coll):
    g = Geo()
    for xc in ((LEGS[0] + LEGS[1]) / 2, (LEGS[2] + LEGS[3]) / 2):
        g.add(*box_vf(xc - 6.0, Y_BEND_OUT + 2.0, ZT + RT + 1.0, xc + 6.0, WALL, ZT + RT + 1.8))
        g.add(*box_vf(xc - 6.0, Y_BEND_OUT + 2.0, ZT - 4.0, xc + 6.0, Y_BEND_OUT + 2.8, ZT + RT + 1.8))
        g.add(*box_vf(xc - 6.0, WALL - 0.8, ZT + RT + 1.0, xc + 6.0, WALL, ZT + RT + 9.0))
    return g.obj("SupportClips", [MATS["Zinc"]], coll)


def door_profile():
    """Closed door-frame section, d outward from the return (x = 255 / y = 262), z up: tray lip, return, rolled face,
    outer wall (formed 0.9 mm steel)."""
    t = 0.9
    pts = [(-TRAY, ZSEAT), (-TRAY, ZSEAT - t), (0.0, ZSEAT - t), (0.0, 0.0), (DW, 0.0), (DW, 20.0), (DW - t, 20.0),
           (DW - t, t), (t, t), (t, ZSEAT)]
    rad = [0.3, 0.3, 0.6, 1.4, 1.8, 0.3, 0.3, 0.6, 0.6, 0.3]
    return fillet_closed(pts, rad, 4)


def build_door(coll):
    """The door group: frame, hinge leaves, latches, mitre seams (its pivot is set by the caller)."""
    g = Geo()
    prof = door_profile()

    def mat_of(a, b):
        # face and rolls: door enamel; return (d ~ 0, z > 1.5): enamel (lit by the lens); outer wall face: channel dark
        if abs(a[0] - DW) < 0.05 and abs(b[0] - DW) < 0.05 and max(a[1], b[1]) > 2.0:
            return 1
        return 0
    V, F, M = ring_sweep(prof, HXDI, HYDI, mat_of)
    g.add(V, F, M)
    # mitre seams: dark slivers on the face along the corner diagonals
    for sx, sy in ((1, 1), (-1, 1), (-1, -1), (1, -1)):
        a = Vector((sx * (HXDI + 0.8), sy * (HYDI + 0.8)))
        b = Vector((sx * (HXDO - 0.8), sy * (HYDO - 0.8)))
        n = (b - a).normalized()
        p = Vector((-n.y, n.x)) * 0.22
        quad = [(a - p).to_tuple(), (b - p).to_tuple(), (b + p).to_tuple(), (a + p).to_tuple()]
        if sx * sy < 0:
            quad = quad[::-1]
        g.add(*prism_vf([(q[0], q[1]) for q in quad], -0.06, 0.02, XY), 2)
    # hinge leaves (+X) with two rivets each; the knuckles are on the housing side (build_knuckles)
    for y in HINGE_Y:
        g.add(*prism_vf(stadium(HXDO - 4.6, y, 8.0, 40.0)[::-1], -0.8, 0.0, XY), 3)
        for dy in (-11.0, 11.0):
            g.add(*dome_vf(HXDO - 4.6, y + dy, -0.8, 1.6, 0.6, 10, 2), 3)
    # cam latches (-X): stadium plate, the cam head with its slot
    for y in HINGE_Y:
        g.add(*prism_vf(stadium(-HXDO + 6.0, y, 10.0, 30.0)[::-1], -0.9, 0.0, XY), 0)
        g.add(*cyl_vf((-HXDO + 6.0, y + 4.0, -1.5), (-HXDO + 6.0, y + 4.0, -0.85), 4.2, 20), 3)
        g.add(*box_vf(-HXDO + 6.0 - 0.6, y + 4.0 - 3.3, -1.62, -HXDO + 6.0 + 0.6, y + 4.0 + 3.3, -1.3), 2)
        g.add(*box_vf(-HXDO + 3.0, y - 13.5, -1.3, -HXDO + 9.0, y - 9.5, -0.85), 3)
    return g.obj("DoorFrame", [MATS["DoorEnamel"], MATS["Channel"], MATS["Slot"], MATS["Zinc"]], coll, smooth_angle=40)


def build_knuckles(coll):
    g = Geo()
    for y in HINGE_Y:
        for a, b in ((-20.0, -7.3), (-6.7, 6.7), (7.3, 20.0)):
            g.add(*cyl_vf((HXDO + 0.6, y + a, 1.2), (HXDO + 0.6, y + b, 1.2), 2.2, 16))
    return g.obj("HingeKnuckles", [MATS["Zinc"]], coll, smooth_angle=35)


def build_lens(coll):
    g = Geo()
    x0, x1 = -(HXDI + 0.4), HXDI + 0.4
    y0, y1 = -(HYDI + 0.4), HYDI + 0.4
    z0, z1 = ZSEAT + 0.05, ZSEAT + 0.05 + LENS_T
    V, F = box_vf(x0, y0, z0, x1, y1, z1)
    M = [0, 1, 1, 1, 1, 1]                          # face 0 is the room face (z0): prisms
    g.add(V, F, M)
    lens = g.obj("Lens", [MATS["LensPrism"], MATS["LensTop"]], coll)
    c = Geo()
    for (cx, cy, ax) in ((HXDI, 0.0, "x"), (-HXDI, 0.0, "x"), (0.0, HYDI, "y"), (0.0, -HYDI, "y")):
        if ax == "x":
            s = 1 if cx > 0 else -1
            c.add(*box_vf(min(cx - s * 9.0, cx + s * 1.5), -5.0, z1 + 0.05, max(cx - s * 9.0, cx + s * 1.5), 5.0, z1 + 0.65))
            c.add(*box_vf(min(cx + s * 0.9, cx + s * 1.5), -5.0, ZSEAT - 1.5, max(cx + s * 0.9, cx + s * 1.5), 5.0, z1 + 0.65))
        else:
            s = 1 if cy > 0 else -1
            c.add(*box_vf(-5.0, min(cy - s * 9.0, cy + s * 1.5), z1 + 0.05, 5.0, max(cy - s * 9.0, cy + s * 1.5), z1 + 0.65))
            c.add(*box_vf(-5.0, min(cy + s * 0.9, cy + s * 1.5), ZSEAT - 1.5, 5.0, max(cy + s * 0.9, cy + s * 1.5), z1 + 0.65))
    clips = c.obj("LensClips", [MATS["Zinc"]], coll)
    return lens, clips


# --------------------------------------------------------------------------- scene, lights, cameras
def look_at(ob, pos, target, up=(0, 0, 1)):
    pos, target = Vector(pos), Vector(target)
    f = (target - pos).normalized()
    r = f.cross(Vector(up)).normalized()
    u = r.cross(f)
    M = Matrix(((r.x, u.x, -f.x), (r.y, u.y, -f.y), (r.z, u.z, -f.z)))
    ob.matrix_world = Matrix.Translation(pos) @ M.to_4x4()


def area_light(name, size, energy, color, coll):
    ld = bpy.data.lights.new(name, "AREA")
    ld.shape = "RECTANGLE"
    ld.size, ld.size_y = size
    ld.energy = energy
    ld.color = color
    ob = bpy.data.objects.new(name, ld)
    coll.objects.link(ob)
    ob.visible_camera = False
    return ob


def setup_render():
    sc = bpy.context.scene
    sc.render.engine = "CYCLES"
    try:
        prefs = bpy.context.preferences.addons["cycles"].preferences
        prefs.compute_device_type = "METAL"
        prefs.get_devices()
        for d in prefs.devices:
            d.use = True
        sc.cycles.device = "GPU"
    except Exception as ex:                          # CPU is fine, only slower
        print("GPU setup:", ex)
    sc.cycles.samples = SAMPLES
    sc.cycles.use_adaptive_sampling = True
    sc.cycles.adaptive_threshold = 0.01
    sc.cycles.use_denoising = True
    try:
        sc.cycles.denoiser = "OPENIMAGEDENOISE"
    except Exception:
        pass
    sc.cycles.max_bounces = 10
    sc.cycles.transmission_bounces = 12
    sc.cycles.transparent_max_bounces = 12
    sc.cycles.glossy_bounces = 6
    sc.cycles.sample_clamp_indirect = 8.0
    sc.render.resolution_x, sc.render.resolution_y = RES
    sc.render.resolution_percentage = 100
    sc.render.image_settings.file_format = "PNG"
    sc.render.image_settings.color_depth = "8"
    sc.view_settings.view_transform = "AgX"
    sc.view_settings.look = "None"
    w = bpy.data.worlds.new("World")
    w.use_nodes = True
    w.node_tree.nodes["Background"].inputs["Color"].default_value = (0.002, 0.002, 0.002, 1)
    sc.world = w


def main():
    sc = bpy.context.scene
    for o in list(bpy.data.objects):
        bpy.data.objects.remove(o, do_unlink=True)
    make_materials()
    root = sc.collection
    C = {n: bpy.data.collections.new(n) for n in ("Ceiling", "Housing", "Ballast", "Holders", "Lamps", "Door", "Lens", "Lights")}
    for c in C.values():
        root.children.link(c)
    build_ceiling(C["Ceiling"])
    housing = [build_housing(C["Housing"]), build_knuckles(C["Housing"]), build_clips(C["Housing"])]
    cover, ballast = build_ballast(C["Ballast"])
    housing.append(ballast)
    holders = [build_holders(C["Holders"])] + build_wires(C["Holders"])
    lamps = build_lamps(C["Lamps"])
    door = [build_door(C["Door"])]
    lens, clips = build_lens(C["Lens"])

    # pivots: the door group turns about the hinge axis (x = 267.6, z = 1.2), every group can drop for the exploded view
    def pivot(name, loc, kids):
        e = bpy.data.objects.new(name, None)
        root.objects.link(e)
        e.location = loc
        inv = Matrix.Translation(Vector(loc)).inverted()      # the empty's world matrix is not evaluated yet
        for k in kids:
            k.parent = e
            k.matrix_parent_inverse = inv
        return e
    bpy.context.view_layer.update()
    P_door = pivot("P_Door", ((HXDO + 0.6) * MM, 0.0, 1.2 * MM), door + [lens, clips])
    P_lamps = pivot("P_Lamps", (0, 0, 0), lamps)
    P_cover = pivot("P_Cover", (0, 0, 0), [cover])
    bpy.context.view_layer.update()

    setup_render()
    cam_d = bpy.data.cameras.new("Cam")
    cam_d.sensor_fit = "VERTICAL"
    cam = bpy.data.objects.new("Cam", cam_d)
    root.objects.link(cam)
    sc.camera = cam
    room = area_light("Room", (12.0, 12.0), 900.0, (1.0, 0.93, 0.80), C["Lights"])
    room.location = (0, -1.2, -2.6)
    room.rotation_euler = (math.pi, 0, 0)
    key = area_light("Key", (1.6, 1.6), 0.0, (1.0, 0.96, 0.90), C["Lights"])
    fill = area_light("Fill", (2.0, 2.0), 0.0, (0.90, 0.94, 1.0), C["Lights"])
    rim = area_light("Rim", (1.2, 1.2), 0.0, (1.0, 1.0, 1.0), C["Lights"])
    lamp_on = MATS["Tube"].node_tree.nodes["LAMP_ON"]
    tube_bsdf = MATS["Tube"].node_tree.nodes["Principled BSDF"]
    prism_rot = MATS["LensPrism"].node_tree.nodes["PRISM_ROT"]
    film_tint = MATS["LensTop"].node_tree.nodes["FILM_TINT"]
    FILM_BROWN = tuple(film_tint.inputs["Color2"].default_value)

    def reset():
        P_door.rotation_euler = (0, 0, 0)
        P_door.location = ((HXDO + 0.6) * MM, 0.0, 1.2 * MM)
        P_lamps.location = (0, 0, 0)
        P_cover.location = (0, 0, 0)
        for c in C.values():
            c.hide_render = False
        for l in (key, fill, rim):
            l.data.energy = 0.0
        room.data.energy = 0.0
        lamp_on.outputs[0].default_value = 0.0
        tube_bsdf.inputs["Emission Color"].default_value = (1.0, 0.93, 0.80, 1.0)
        prism_rot.inputs["Angle"].default_value = math.radians(45.0)
        film_tint.inputs["Color2"].default_value = FILM_BROWN
        sc.cycles.samples = SAMPLES
        sc.cycles.use_denoising = True
        cam_d.type = "PERSP"
        cam_d.clip_start, cam_d.clip_end = 0.01, 200.0
        sc.render.film_transparent = False
        sc.render.use_compositing = False
        for o in bpy.data.objects:
            if o.type in ("MESH", "CURVE"):
                o.is_holdout = False
                o.visible_camera = True
        sc.view_settings.exposure = 0.0
        sc.render.resolution_x, sc.render.resolution_y = RES
        sc.world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.002, 0.002, 0.002, 1)

    def studio(target=(0, 0, 0.03)):
        C["Ceiling"].hide_render = True
        sc.world.node_tree.nodes["Background"].inputs["Color"].default_value = (0.020, 0.020, 0.021, 1)
        look_at(key, (-1.6, -2.0, -1.4), target)
        key.data.energy = 420.0
        look_at(fill, (2.2, -0.8, -1.0), target)
        fill.data.energy = 160.0
        look_at(rim, (1.2, 2.2, 1.6), target)
        rim.data.energy = 220.0

    LAMP = 26.0
    views = {}

    def v_front_on():
        lamp_on.outputs[0].default_value = LAMP
        room.data.energy = 520.0
        cam_d.angle = math.radians(60.0)
        look_at(cam, (0, 0, -1.28), (0, 0, 0), up=(0, 1, 0))
        sc.view_settings.exposure = -1.0
    views["front_on"] = v_front_on

    def v_deg45_on():
        lamp_on.outputs[0].default_value = LAMP
        room.data.energy = 520.0
        cam_d.angle = math.radians(60.0)
        look_at(cam, (0, 1.28, -1.28), (0, 0, 0.0))
        sc.view_settings.exposure = -1.0
    views["deg45_on"] = v_deg45_on

    def v_deg45_off():
        room.data.energy = 620.0
        cam_d.angle = math.radians(60.0)
        look_at(cam, (0, 1.28, -1.28), (0, 0, 0.0))
        sc.view_settings.exposure = 0.0
    views["deg45_off"] = v_deg45_off

    def v_open_on():
        lamp_on.outputs[0].default_value = LAMP * 0.35
        room.data.energy = 1400.0
        P_door.rotation_euler = (0, math.radians(-82.0), 0)
        cam_d.angle = math.radians(46.0)
        look_at(cam, (-0.25, 0.85, -0.50), (0.0, -0.20, 0.06))
        sc.view_settings.exposure = -0.8
    views["open_on"] = v_open_on

    def v_whole():
        studio()
        cam_d.angle = math.radians(30.0)
        look_at(cam, (-1.05, -1.25, -0.62), (0, 0, 0.02))
    views["whole"] = v_whole

    def v_exploded():
        studio((0, 0, -0.22))
        P_cover.location = (0, 0, -0.17)
        P_lamps.location = (0, 0, -0.32)
        P_door.location = ((HXDO + 0.6) * MM, 0.0, 1.2 * MM - 0.50)
        cam_d.angle = math.radians(29.0)
        look_at(cam, (-1.70, -1.20, -0.62), (0, 0, -0.23))
    views["exploded"] = v_exploded

    def v_detail_on():
        lamp_on.outputs[0].default_value = LAMP
        room.data.energy = 520.0
        cam_d.angle = math.radians(42.0)
        look_at(cam, (0.10, -0.05, -0.34), (0.16, -0.20, 0.02), up=(0, 1, 0))
        sc.view_settings.exposure = -1.0
    views["detail_on"] = v_detail_on

    def v_bake(on):
        def f():
            C["Ceiling"].hide_render = True
            cam_d.type = "ORTHO"
            cam_d.sensor_fit = "AUTO"
            W, L = 2 * HXDI * MM, 2 * HYDI * MM
            cam_d.ortho_scale = max(W, L)
            look_at(cam, (0, 0, -0.30), (0, 0, 0), up=(0, 1, 0))
            px = 2.0                                     # px per mm
            sc.render.resolution_x = int(round(2 * HXDI * px))
            sc.render.resolution_y = int(round(2 * HYDI * px))
            sc.view_settings.view_transform = "Standard"
            # the game's lens: the prism lattice on the lens axes (gen_lamp_textures.prisms), white light (the lamp's
            # colour comes from _EmissionColor), no denoiser (it would smear the lattice), many samples
            prism_rot.inputs["Angle"].default_value = 0.0
            tube_bsdf.inputs["Emission Color"].default_value = (1.0, 1.0, 1.0, 1.0)
            # no brown film on the lens: gen_lamp_textures paints L11's film after the match, as it paints L03's (the game-visual line's review,
            # 2026-12-19: a baked film was counted twice)
            film_tint.inputs["Color2"].default_value = tuple(film_tint.inputs["Color1"].default_value)
            sc.cycles.samples = max(SAMPLES, 768)
            sc.cycles.use_denoising = False
            if on:
                lamp_on.outputs[0].default_value = LAMP
            else:
                room.data.energy = 2600.0
        return f
    views["bake_e"] = v_bake(True)
    views["bake_a"] = v_bake(False)

    # obl_<side>_<deg>: the lens from an eye far off at <deg> off its normal (orthographic), toward the bends (+Y), the sockets
    # (-Y) or across (+X): what the depth lens shader must show there. As bake_e (lattice on the lens axes, white light, no film,
    # ceiling out), the door hidden from the camera alone (it still lights and shades), 1.5 px a plate mm across the tilt and
    # 1.5 cos(deg) along it. Image right = -X (cos along it for "across"), image up = +Y (cos along it for the two ends).
    SIDES = {"bends": (0.0, 1.0), "sockets": (0.0, -1.0), "across": (1.0, 0.0)}

    def v_obl(side, deg):
        def f():
            C["Ceiling"].hide_render = True
            ax, ay = SIDES[side]
            th = math.radians(deg)
            cam_d.type = "ORTHO"
            cam_d.sensor_fit = "AUTO"
            px = 1.5
            W = 2 * HXDI * (math.cos(th) if ax else 1.0)
            L = 2 * HYDI * (math.cos(th) if ay else 1.0)
            sc.render.resolution_x = int(round(W * px))
            sc.render.resolution_y = int(round(L * px))
            cam_d.ortho_scale = max(sc.render.resolution_x, sc.render.resolution_y) / px * MM
            e = (ax * math.sin(th), ay * math.sin(th), -math.cos(th))
            look_at(cam, (e[0], e[1], ZSEAT * MM + e[2]), (0, 0, ZSEAT * MM), up=(0, 1, 0))
            sc.view_settings.view_transform = "Standard"
            prism_rot.inputs["Angle"].default_value = 0.0
            tube_bsdf.inputs["Emission Color"].default_value = (1.0, 1.0, 1.0, 1.0)
            film_tint.inputs["Color2"].default_value = tuple(film_tint.inputs["Color1"].default_value)
            sc.cycles.samples = SAMPLES
            sc.cycles.use_denoising = False
            lamp_on.outputs[0].default_value = LAMP
            for o in bpy.data.objects:
                if o.type in ("MESH", "CURVE") and o.name.split(".")[0].startswith(("Door", "Hinge", "Latch", "Retainer", "Clip")):
                    o.visible_camera = False
        return f
    for _s in SIDES:
        for _d in (0, 15, 30, 45, 57, 66, 72):
            views["obl_%s_%d" % (_s, _d)] = v_obl(_s, _d)

    MID = ("Lamp", "LampCaps", "Lampholders", "Wire", "SupportClips", "BallastCover")

    def is_mid(o):
        return o.name.split(".")[0] in MID

    def v_layer(which):
        def f():
            C["Ceiling"].hide_render = True
            cam_d.type = "ORTHO"
            cam_d.sensor_fit = "AUTO"
            cam_d.ortho_scale = 0.600
            look_at(cam, (0, 0, -0.30), (0, 0, 0), up=(0, 1, 0))
            cam_d.clip_start, cam_d.clip_end = 0.3245, 2.0          # nothing below z 24.5 mm: door, lens, lip, trap
            sc.render.resolution_x = sc.render.resolution_y = 1200
            sc.view_settings.view_transform = "Standard"
            sc.render.film_transparent = True
            tube_bsdf.inputs["Emission Color"].default_value = (1.0, 1.0, 1.0, 1.0)
            sc.cycles.samples = max(SAMPLES, 512)
            sc.cycles.use_denoising = False
            lamp_on.outputs[0].default_value = LAMP
            for o in bpy.data.objects:
                if o.type not in ("MESH", "CURVE"):
                    continue
                if which == "mid":
                    o.is_holdout = not is_mid(o)                 # the back cuts out: alpha = the mid layer's cover
                else:
                    o.visible_camera = not is_mid(o) and o.name != "Ballast"   # mid parts still light and shade
            sc.render.use_compositing = True
            sc.use_nodes = True
            nt = sc.node_tree
            for n in list(nt.nodes):
                nt.nodes.remove(n)
            rl = nt.nodes.new("CompositorNodeRLayers")
            fo = nt.nodes.new("CompositorNodeOutputFile")
            fo.base_path = OUT
            fo.format.file_format = "OPEN_EXR"
            fo.format.color_depth = "32"
            fo.format.color_mode = "RGBA"
            fo.file_slots[0].path = "layer_%s_img_" % which
            fo.file_slots.new("diffcol")
            fo.file_slots[1].path = "layer_%s_diffcol_" % which
            nt.links.new(rl.outputs["Image"], fo.inputs[0])
            nt.links.new(rl.outputs["DiffCol"], fo.inputs[1])
        return f
    views["layer_mid"] = v_layer("mid")
    views["layer_back"] = v_layer("back")
    bpy.context.view_layer.use_pass_diffuse_color = True

    if SAVE_BLEND:
        bpy.ops.wm.save_as_mainfile(filepath=os.path.join(OUT, "L11_full.blend"))
    for v in VIEWS:
        reset()
        sc.view_settings.view_transform = "AgX"
        cam_d.sensor_fit = "VERTICAL"
        views[v]()
        bpy.context.view_layer.update()
        if PREVIEW:
            sc.cycles.samples = 24
        sc.render.filepath = os.path.join(OUT, v + ".png")
        if v.startswith("layer"):
            sc.render.image_settings.file_format = "PNG"
            sc.render.image_settings.color_depth = "8"
            bpy.ops.render.render(write_still=False)
            import numpy as np
            import glob
            for kind in ("img", "diffcol"):
                hits = sorted(glob.glob(os.path.join(OUT, "%s_%s_*.exr" % (v, kind))))
                im = bpy.data.images.load(hits[-1], check_existing=False)
                w, h = im.size
                px = np.empty(w * h * 4, np.float32)
                im.pixels.foreach_get(px)
                np.save(os.path.join(OUT, "%s_%s.npy" % (v, kind)), px.reshape(h, w, 4))
                bpy.data.images.remove(im)
                print("SAVED", v, kind, w, h, os.path.basename(hits[-1]))
            continue
        if v.startswith(("bake", "obl")):
            sc.render.image_settings.file_format = "OPEN_EXR"
            sc.render.image_settings.color_depth = "32"
            sc.render.filepath = os.path.join(OUT, v + ".exr")
        else:
            sc.render.image_settings.file_format = "PNG"
            sc.render.image_settings.color_depth = "8"
        bpy.ops.render.render(write_still=True)
        print("RENDERED", v, sc.render.filepath)
        if v.startswith(("bake", "obl")):
            # numpy copy for the texture painter (rows bottom-up, the camera's right is -X: gen flips it)
            import numpy as np
            im = bpy.data.images.load(sc.render.filepath, check_existing=False)
            w, h = im.size
            px = np.empty(w * h * 4, np.float32)
            im.pixels.foreach_get(px)
            np.save(os.path.join(OUT, v + ".npy"), px.reshape(h, w, 4)[..., :3])
            bpy.data.images.remove(im)
            print("SAVED", v, w, h)
    stats = {}
    for o in bpy.data.objects:
        if o.type == "MESH":
            stats[o.name] = sum(len(p.vertices) - 2 for p in o.data.polygons)
    print("TRIS", stats)


main()
