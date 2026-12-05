"""Kit_DoorLeaf_ReceptionTall_DA (RG7-DOORS option A8): option A's leaf on an 8'0" door. The map's DA hollow-metal leaf (main's
build_steel, read only) at 0.015-2.435 m, painted the station frames' dark bronze, with A's 6 x 34 in polished wired lite
centred on the leaf (the room's axis) under a 10 in top rail: visible glass 1.3079-2.1715 m. The lite kit's six screws on
face S (the hand for doors whose face S looks at Level 0); Kit_DoorLeaf_ReceptionTallP_DA is the other hand.
Numbers and the patch of main's 2.1 m constants: rc_door_tall. No inspect block, liteNoPassage (rc_door_common.meta)."""

import sys

import rc_door_common as rc
import rc_door_tall as rt
import interact_door_leaf_steel_da as sda

NAME = "Kit_DoorLeaf_ReceptionTall_DA"
LOD1_RATIO = sda.LOD1_RATIO
LOD2_RATIO = sda.LOD2_RATIO
LOD_DISTANCES = sda.LOD_DISTANCES
SMOOTH_ANGLE = sda.SMOOTH_ANGLE


def build(kit):
    with rt.tall():
        rc.build_leaf(kit, rt.FORM_A8, sys.modules[__name__], seed=41296)
        rt.tall_meta(kit)
