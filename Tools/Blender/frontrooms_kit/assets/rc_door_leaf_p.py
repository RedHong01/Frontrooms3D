"""Kit_DoorLeaf_ReceptionP_DA (RG7-DOORS, option A's hand): the same leaf as Kit_DoorLeaf_Reception_DA with the lite kit's six
oval-head screws on face P (-X) instead of face S. The removable stop is screwed from the secure side (Level 0); the map turns
face S of a door toward one side or the other by its hinge parity, so the member's dresser picks this leaf when face S looks
into the station (rc_door_common; research/double_doors/20_design.md Part R). Everything else is identical. VARIANT
Kit_DoorLeaf_ReceptionAlmondP_DA (option C's hand)."""

import random
import sys

import kitlib  # noqa: F401
import rc_door_common as rc
import interact_door_common as dc
import interact_door_da_common as da
import interact_door_lite_common as lite
import interact_door_leaf_steel_da as sda

NAME = "Kit_DoorLeaf_ReceptionP_DA"
LOD1_RATIO = sda.LOD1_RATIO
LOD2_RATIO = sda.LOD2_RATIO
LOD_DISTANCES = sda.LOD_DISTANCES
SMOOTH_ANGLE = sda.SMOOTH_ANGLE
VARIANTS = {"Kit_DoorLeaf_ReceptionAlmondP_DA": {rc.PAINT_BRONZE: rc.PAINT_ALMOND, rc.GLASS: rc.GLASS_SQUARE}}


def screws_p(kit, rect, rng):
    """lite._rect_screws on face P: the same six points, the heads at X -0.0245 looking -X."""
    z0, z1, y0, y1 = rect
    h = y1 - y0
    z = (z0 + z1) / 2
    ys = [y0 + 0.15, y1 - 0.15] if h > 0.45 else [y0 + h / 4, y1 - h / 4]
    pts = [(y0 - 0.012, z), (y1 + 0.012, z)] + [(y, z0 - 0.012) for y in ys] + [(y, z1 + 0.012) for y in ys]
    for y, zz in pts:
        s = dc.oval_head(kit, (-0.0245, y, zz), (-1, 0, 0), "Prop_Chrome", rng, d=0.0055, half_segs=5, dome_k=0.16, name="lite screw")
        da.tag_lods(s, "0")
    return len(pts)


def build(kit):
    form = rc.FORM_A
    sda.ENAMEL = rc.PAINT_BRONZE
    lite.GLASS_SLOT = rc.GLASS
    rng = random.Random(41290)
    lrng = random.Random(41295)

    def extra(k, lv, cuts):
        lite.add_lite(k, lv, cuts, rc.PAINT_BRONZE, "steel", None, "Prop_Chrome", form=form)   # rng None: no screws on S
        if lv == 0:
            k.meta["liteScrews"] = k.meta.get("liteScrews", 0) + screws_p(k, form.rect, lrng)

    sda.build_steel(kit, rng, extra=extra)
    lite.lite_meta(kit, "steel", form=form)
    kit.meta["liteAsserts"] = lite.assert_lite(kit, "steel", form=form)
    rc.meta(kit, sys.modules[__name__], form)
    kit.meta["liteScrewFace"] = "P"
