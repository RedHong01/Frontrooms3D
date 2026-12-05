"""Kit_DoorLeaf_ReceptionTallP_DA (RG7-DOORS option A8's other hand): Kit_DoorLeaf_ReceptionTall_DA with the lite kit's six
oval-head screws on face P (-X), for a door whose face S looks into the station (the removable stop is screwed from the
secure side, Level 0). Everything else identical (rc_door_leaf_p does the same for option A)."""

import random
import sys

import rc_door_common as rc
import rc_door_tall as rt
import rc_door_leaf_p as rcp
import interact_door_lite_common as lite
import interact_door_leaf_steel_da as sda

NAME = "Kit_DoorLeaf_ReceptionTallP_DA"
LOD1_RATIO = sda.LOD1_RATIO
LOD2_RATIO = sda.LOD2_RATIO
LOD_DISTANCES = sda.LOD_DISTANCES
SMOOTH_ANGLE = sda.SMOOTH_ANGLE


def build(kit):
    form = rt.FORM_A8
    with rt.tall():
        sda.ENAMEL = rc.PAINT_BRONZE
        lite.GLASS_SLOT = rc.GLASS
        rng = random.Random(41296)
        lrng = random.Random(41301)

        def extra(k, lv, cuts):
            lite.add_lite(k, lv, cuts, rc.PAINT_BRONZE, "steel", None, "Prop_Chrome", form=form)   # rng None: no screws on S
            if lv == 0:
                k.meta["liteScrews"] = k.meta.get("liteScrews", 0) + rcp.screws_p(k, form.rect, lrng)

        sda.build_steel(kit, rng, extra=extra)
        lite.lite_meta(kit, "steel", form=form)
        kit.meta["liteAsserts"] = lite.assert_lite(kit, "steel", form=form)
        rc.meta(kit, sys.modules[__name__], form)
        kit.meta["liteScrewFace"] = "P"
        rt.tall_meta(kit)
