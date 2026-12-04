"""Shared parts of the player-phone kits (game-visual line; player_phone.md sections 1 and 6).

Key-cap atlas rects, hand-built LOD tags (kitlib P-1b), the LCD block (raised surround, recessed window, panel quad and
the anchors FrontRoomsPhoneLcd reads), and a part mover for kits assembled from other kits' builders.
Blender space: x across (+x is the user's right seen from the front), front to -Y, z up.
"""

import math

from mathutils import Matrix, Vector

import kitlib

LCD = "Prop_PhoneLCD"


def register():
    """Slots these kits use that kitlib.SLOTS does not list (Unity materials of these names exist in
    Resources/Surfaces; the colours here are only the Blender preview's)."""
    kitlib.register_slot(LCD, colour=(0.42, 0.47, 0.28), roughness=0.3)
    # the phone bodies' black ABS: Prop_PlasticBlack's maps at six tiles a metre (its own grain is furniture scale,
    # coarse in the hand), half its bump, no world-space dirt (a held phone must not change shade as the player walks)
    kitlib.register_slot("Prop_PhonePlastic", colour=(0.03, 0.03, 0.03), roughness=0.5)
    kitlib.register_slot("Prop_SlideLensRed", colour=(0.30, 0.03, 0.02), roughness=0.1)
    kitlib.register_slot("Prop_SlideLensGreen", colour=(0.04, 0.22, 0.06), roughness=0.1)
    kitlib.register_slot("Prop_VinylCharcoal", colour=(0.235, 0.247, 0.267), roughness=0.5)


def lv(obj, levels):
    """Hand-built LODs: the levels this part is in, e.g. "0", "01", "012", "1", "12" (parts left unmarked are "0")."""
    obj["fr_lods"] = levels
    return obj


def _rect(x0, y0, x1, y1, w, h):
    """Top-origin pixel box -> uv_rect (u0, v0, u1, v1)."""
    return (x0 / w, 1.0 - y1 / h, x1 / w, 1.0 - y0 / h)


# Prop_PhoneKeys (512 x 512, the desk phone's dial): cell x ranges by column, cell tops by row.
PK_X = ((16, 104), (117, 204), (217, 304))
PK_Y = (17, 139, 261, 383)


def dial_rect(row, col, top=10, height=56, inset=4):
    """The digit part of a dial cell (no letters): rows 1 2 3 / 4 5 6 / 7 8 9 / * 0 #."""
    x0, x1 = PK_X[col][0] + inset, PK_X[col][1] - inset
    y0 = PK_Y[row] + top
    return _rect(x0, y0, x1, y0 + height, 512.0, 512.0)


def dial_blank_rect():
    """The empty lower part of the '1' cell: a light key with no legend."""
    return _rect(PK_X[0][0] + 4, PK_Y[0] + 70, PK_X[0][1] - 4, PK_Y[0] + 102, 512.0, 512.0)


# Prop_KeyboardKeys (2048 x 768, the office keyboard's atlas: 23 key units across).
KB_W, KB_H = 2048.0, 768.0
KB_UNIT = KB_W / 23.0
KB_UNIT_Y = (KB_H - 60) / 6.2


def kb_rect(units_before, row):
    """One-unit main-block cap of the keyboard atlas, ``units_before`` units from the block's left edge in texture row
    ``row`` (1 digits, 2 QWERTY, 3 ASDF, 4 ZXCV, 5 space). The atlas draws caps 1 : 1.31 (w : h), so a square cap
    shows its legend at true proportions."""
    top = 30.0 if row == 0 else 30.0 + KB_UNIT_Y + 18.0 + (row - 1) * KB_UNIT_Y
    x0 = 40.0 + units_before * KB_UNIT + 4.0
    y0 = top + 4.0
    return _rect(x0, y0, x0 + KB_UNIT - 8.0, y0 + KB_UNIT_Y - 8.0, KB_W, KB_H)


KB_BLANK = kb_rect(3.5, 5)          # the space bar's left end: plain cap fill, no legend


def key(kit, x, z, w, h, depth, y_face, slot, rect=None, bevel=None, segments=3, name="key", levels="0"):
    """A key cap standing ``depth`` out of the face plane ``y_face`` (front is -Y); ``rect`` maps its legend."""
    y = y_face - depth / 2
    b = min(0.0011, h * 0.2, w * 0.2) if bevel is None else bevel
    if rect is None:
        part = kit.box((w, depth, h), (x, y, z), slot, bevel=b, segments=segments, name=name)
    else:
        part = kit.box((w, depth, h), (x, y, z), slot, bevel=b, segments=segments, name=name, uv="decal",
                       decal_axes="xz")
        part["fr_uv_rect"] = list(rect)
    return lv(part, levels)


def lcd_block(kit, frame_slot, x, z, y_face, win, active, surround, raise_, recess, dots, bevel=0.0008,
              frame_levels=("0", "1"), surround_dz=0.0):
    """The screen: a surround (outer ``surround``, opening ``win``) standing ``raise_`` out of the face plane
    ``y_face``, the panel quad ``recess`` under the surround's face (slot Prop_PhoneLCD, decal UVs over the window),
    and what the runtime reads: anchors "lcd" (the active area's centre on the panel), "lcd_active_tr" (its top-right),
    "lcd_window_tr" (the window's top-right on the surround's face), and the tag lcd_dots_<w>x<h>.
    ``surround_dz`` moves the surround's centre up from the window's (a deeper top frame for a word mark); the window,
    the panel and the anchors stay at (x, z). Returns (surround face y, panel y)."""
    ys = y_face - raise_
    yl = ys + recess
    depth = raise_ + 0.0012
    at = (x, ys + depth / 2, z + surround_dz)
    off = (0.0, -surround_dz)
    lv(kit.frame(surround, win, depth, at, frame_slot, inner_offset=off, bevel=bevel, segments=3, name="surround"),
       frame_levels[0])
    if len(frame_levels) > 1:
        lv(kit.frame(surround, win, depth, at, frame_slot, inner_offset=off, bevel=bevel, segments=1,
                     name="surround_lod1"), frame_levels[1])
    lv(kit.quad(win[0], win[1], (x, yl, z), LCD, facing="-y", name="lcd", uv="decal"), "012")
    kit.anchor("lcd", (x, yl, z))
    kit.anchor("lcd_active_tr", (x + active[0] / 2, yl, z + active[1] / 2))
    kit.anchor("lcd_window_tr", (x + win[0] / 2, ys, z + win[1] / 2))
    kit.tag("lcd_dots_%dx%d" % tuple(dots), "phone_body")
    return ys, yl


def move(parts, rot_deg=(0.0, 0.0, 0.0), offset=(0.0, 0.0, 0.0)):
    """Rotate (XYZ degrees, about the kit origin) then translate parts built by another kit's builder.
    Works on matrix_basis (location, rotation, scale as set), not matrix_world: kitlib places a part by setting its
    location and rotation, and matrix_world keeps the old value until the depsgraph runs, so composing on it lost
    every builder's own rotation (the charge set's cradle lay on its back)."""
    m = Matrix.Translation(Vector(offset)) @ Matrix.Rotation(math.radians(rot_deg[2]), 4, "Z") \
        @ Matrix.Rotation(math.radians(rot_deg[1]), 4, "Y") @ Matrix.Rotation(math.radians(rot_deg[0]), 4, "X")
    for obj in parts:
        if obj.parent is not None:
            raise RuntimeError("move(): parented part " + obj.name)
        obj.matrix_basis = m @ obj.matrix_basis


def new_parts(kit, before):
    """Parts a builder added since ``before`` = len(kit.parts)."""
    return kit.parts[before:]
