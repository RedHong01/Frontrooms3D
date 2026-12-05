"""Kit_PhoneChargeCard: the charging set's printed card (closeup_brief.md 2.1-2.4, 7.1; the game-visual line's).

The maker's card that came with the charger: a 5 x 3 in index-card blank (127.0 x 76.2 mm, landscape), white board
coated one side, 0.30 mm (12 pt caliper), guillotined with square corners; one corner (the reader's lower right, where
a thumb holds it to read) very slightly softened by handling (0.8 mm). The face is a matte-satin coat carrying the
one-colour print (slot Print_PhoneCard: Resources/Print/PhoneCard/phone_card_print, the language swap base); the back
is uncoated and carries the stand-in mark (slot Print_PhoneCardBack: phone_card_back); the cut edges take the back.
A bow of 0.6 mm along the length (the short ends lift toward the coat, as board coated one side curls in conditioned
air), so the light reads card, not plane. The blade rolled the face edge (a 0.15 mm 45-degree chamfer, which catches a
hairline of light as the card turns); the back edge is square.

build_parts(kit, level) is shared with Kit_PhoneChargeSet (the card as found, under the cradle's foot):
  level 0  the bowed slab: 16 strips along the length, the rolled face edge, the softened corner (this kit's LOD0)
  level 1  the flat slab, 12 triangles (this kit's LOD1; the found card's LOD0)
  level 2  the face alone, 2 triangles (this kit's LOD2; the found card's LOD1)
UVs: the face 0-1 over the trim, u to the reader's right, v toward the title edge (the print's top); the back 0-1 over
the trim, mirrored in u, so its mark reads when the card is turned about its text-up axis; edges and the chamfer on the
back slot, mapped onto the back print's blank border (EDGE_UV inside it).

Card frame (Blender): the back's centre on z = 0 (where the bowed card rests), the face up (+Z), the title edge toward
+Y, the reader's right +X; in Unity the face looks up (+Y), the title edge is -Z, the reader's right -X. Anchors:
"face" (the face's centre), "face_dir" and "up" (face + 0.1 m along the face normal / toward the title edge: the
presenter builds the card's rotation from them, as FrontRoomsPhoneCharger builds the phone's from the cradle's seat_up
and seat_front), "base". Kit_PhoneChargeSet's "card", "card_dir", "card_up" are the same three points of the card as
found, so this card spawns exactly where that one lay.
No collider and no inspect block: FrontRoomsPhoneSetShot spawns it with inspectable: false and builds its own def.
Tags phone_charge_card, paper. ASCII only.
"""

import math

import bmesh
import bpy

import kitlib
import _phone_common as pc

NAME = "Kit_PhoneChargeCard"
LODS = None
SMOOTH_ANGLE = 30.0

FACE = "Print_PhoneCard"
BACK = "Print_PhoneCardBack"

L, W, T = 0.1270, 0.0762, 0.0003       # 5 x 3 in, 12 pt caliper
ROLL = 0.00015                         # the face edge's chamfer (the blade's roll)
BOW = 0.0006                           # the short ends stand this far above the middle, toward the face
STRIPS = 16                            # bow strips along the length
SOFT_R, SOFT_SEGS = 0.0008, 4          # the handled corner (the reader's lower right)
EDGE_UV = 0.004                        # edges sample the back print this far inside its border

PRINT_ART = ("STAND-IN (TeX Gyre Heros and the WORLD_TYPE sans) until \u5e73\u9762\u89c6\u89c9 / \u4fe1\u606f\u8bbe\u8ba1 "
             "deliver: structures_assets/kits/player_phone/research/closeup/closeup_brief.md")


def register_slots():
    """The card's two slots (Unity: Resources/Surfaces/Print_PhoneCard.mat, Print_PhoneCardBack.mat); the colours are
    only the Blender preview's (the stock, sRGB 238 235 226 coated and 229 226 216 uncoated, as linear)."""
    kitlib.register_slot(FACE, colour=(0.855, 0.831, 0.761), roughness=0.70)
    kitlib.register_slot(BACK, colour=(0.783, 0.761, 0.686), roughness=0.85)


def _bow(x):
    """Height of the back above its centre at x along the length, and the slope's angle there."""
    k = 2.0 * x / L
    return BOW * k * k, math.atan(8.0 * BOW * x / (L * L))


def _outline(inset, soft):
    """The trim in plan, counter-clockwise from the lower left, ``inset`` inside it; the lower-right corner rounded by
    SOFT_R (less the inset) when ``soft``. Both insets give the same number of points, so they pair up for the chamfer."""
    hx, hy = L / 2 - inset, W / 2 - inset
    pts = [(-hx, -hy)]
    if soft:
        r = SOFT_R - inset
        cx, cy = L / 2 - SOFT_R, -W / 2 + SOFT_R
        for i in range(SOFT_SEGS + 1):
            a = math.radians(-90.0 + 90.0 * i / SOFT_SEGS)
            pts.append((cx + r * math.cos(a), cy + r * math.sin(a)))
    else:
        pts.append((hx, -hy))
    pts += [(hx, hy), (-hx, hy)]
    return pts


def _face_uv(x, y):
    return (x + L / 2) / L, (y + W / 2) / W


def _back_uv(x, y, edge):
    u, v = (L / 2 - x) / L, (y + W / 2) / W
    if edge:
        u = min(max(u, EDGE_UV), 1.0 - EDGE_UV)
        v = min(max(v, EDGE_UV), 1.0 - EDGE_UV)
    return u, v


def _slab(bm, roll, soft, strips):
    """A closed slab of the card in bm: the face (inset by the roll) at z = T, the chamfer down to the trim at
    z = T - roll, the wall, the back at z = 0; cut into ``strips`` along the length."""
    inner = _outline(roll, soft)
    outer = _outline(0.0, soft)
    n = len(outer)
    top = [bm.verts.new((x, y, T)) for x, y in inner]
    if roll > 0.0:
        mid = [bm.verts.new((x, y, T - roll)) for x, y in outer]
    else:
        mid = top
    bot = [bm.verts.new((x, y, 0.0)) for x, y in outer]
    bm.faces.new(top)
    bm.faces.new(list(reversed(bot)))
    for k in range(n):
        j = (k + 1) % n
        if roll > 0.0:
            bm.faces.new((top[k], mid[k], mid[j], top[j]))
        bm.faces.new((mid[k], bot[k], bot[j], mid[j]))
    bmesh.ops.recalc_face_normals(bm, faces=bm.faces[:])
    for i in range(1, strips):
        x = -L / 2 + L * i / strips
        geom = bm.verts[:] + bm.edges[:] + bm.faces[:]
        bmesh.ops.bisect_plane(bm, geom=geom, dist=1e-9, plane_co=(x, 0.0, 0.0), plane_no=(1.0, 0.0, 0.0))


def _paint(bm, quad_only=False):
    """Material index and UVs by face, from the flat card: the face (index 0) and everything else on the back slot."""
    layer = bm.loops.layers.uv.verify()
    bm.normal_update()
    for f in bm.faces:
        face = f.normal.z > 0.99 and all(abs(v.co.z - T) < 1e-9 for v in f.verts)
        back = f.normal.z < -0.99
        f.material_index = 0 if (face or quad_only) else 1
        for loop in f.loops:
            x, y = loop.vert.co.x, loop.vert.co.y
            loop[layer].uv = _face_uv(x, y) if (face or quad_only) else _back_uv(x, y, edge=not back)


def _bend(bm):
    """The bow: every point keeps its height above the back along the bowed back's normal."""
    for v in bm.verts:
        x, y, z = v.co
        h, a = _bow(x)
        v.co = (x - z * math.sin(a), y, h + z * math.cos(a))


def _emit(kit, name, bm, slots, adopt):
    me = bpy.data.meshes.new(name)
    bm.to_mesh(me)
    bm.free()
    obj = bpy.data.objects.new(name, me)
    bpy.context.scene.collection.objects.link(obj)
    for s in slots:
        obj.data.materials.append(kit._material(s))
    if adopt:
        return kit.adopt(obj, list(slots), uv="keep")
    return obj


def build_parts(kit, level, adopt=True, name="card"):
    """The card at one quality level in the card frame (see the module doc); returns the part. ``adopt`` False leaves it
    out of kit.parts (Kit_PhoneChargeSet keeps the found card as its own renderer)."""
    register_slots()
    bm = bmesh.new()
    if level == 2:
        hx, hy = L / 2, W / 2
        bm.faces.new([bm.verts.new((x, y, T)) for x, y in ((-hx, -hy), (hx, -hy), (hx, hy), (-hx, hy))])
        _paint(bm, quad_only=True)
        return _emit(kit, name, bm, (FACE,), adopt)
    if level == 1:
        _slab(bm, 0.0, False, 1)
        _paint(bm)
        return _emit(kit, name, bm, (FACE, BACK), adopt)
    _slab(bm, ROLL, True, STRIPS)
    _paint(bm)
    _bend(bm)
    return _emit(kit, name, bm, (FACE, BACK), adopt)


def build(kit):
    register_slots()
    pc.lv(build_parts(kit, 0, name="card"), "0")
    pc.lv(build_parts(kit, 1, name="card_lod1"), "1")
    pc.lv(build_parts(kit, 2, name="card_lod2"), "2")
    kit.anchor("face", (0.0, 0.0, T))
    kit.anchor("face_dir", (0.0, 0.0, T + 0.1))
    kit.anchor("up", (0.0, 0.1, T))
    kit.anchor("base", (0.0, 0.0, 0.0))
    kit.no_collider()
    kit.tag("phone_charge_card", "paper")
    kit.meta["lodDistances"] = [1.5, 4.0, 10.0]
    kit.meta["budget"] = [400, 24, 2]
    kit.meta["partFrame"] = ("origin = the back's centre; face up (+Y), title edge -Z, reader's right -X; anchors face, "
                             "face_dir, up (+0.1 m along the normal / toward the title edge), base")
    kit.meta["standIn"] = True
    kit.meta["printArt"] = PRINT_ART
