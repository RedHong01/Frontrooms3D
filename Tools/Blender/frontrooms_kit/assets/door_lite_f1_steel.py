"""Kit_DoorLite_F1_Steel: the 10 x 30 in pressed-steel lite kit of the back-of-house pair (B-2: the A2 lite, door_vision 50).
See door_lite_steel_pair_common."""

import random
import sys

import interact_door_common as dc
import door_pair_common as pc
import door_lite_steel_pair_common as lc

NAME = "Kit_DoorLite_F1_Steel"
# KIT-LOD1 (2026-11-13, Red 11-13 00:31): the lower levels changed what a player reads at the switch (audit in
# W/structures_assets/kits/kit_lod1/audit). LOD2 rebuilt.
LOD_LEVELS = {1: "keep", 2: "q"}
LOD_DISTANCES = (2.0, 8.0, 40.0)
SMOOTH_ANGLE = 35.0


def build(kit):
    lc.build_lite(kit, "F1", pc.F1, random.Random(51161))
    dc.lod_meta(kit, sys.modules[__name__])
