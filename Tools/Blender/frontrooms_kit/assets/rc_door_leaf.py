"""Kit_DoorLeaf_Reception_DA (RG7-DOORS option A, REC candidate): the map's 1.0 x 2.1 m DA hollow-metal leaf painted the
station frames' dark bronze, with a 6 x 34 in polished wired lite centred on the leaf (on the room's axis), glass
2.010 m at the top so the lit EXIT shows whole through E1 from the start door. VARIANT Kit_DoorLeaf_ReceptionAlmond_DA
(option C): almond enamel, square wire. See rc_door_common."""

import sys

import rc_door_common as rc
import interact_door_leaf_steel_da as sda

NAME = "Kit_DoorLeaf_Reception_DA"
LOD1_RATIO = sda.LOD1_RATIO
LOD2_RATIO = sda.LOD2_RATIO
LOD_DISTANCES = sda.LOD_DISTANCES
SMOOTH_ANGLE = sda.SMOOTH_ANGLE
VARIANTS = {"Kit_DoorLeaf_ReceptionAlmond_DA": {rc.PAINT_BRONZE: rc.PAINT_ALMOND, rc.GLASS: rc.GLASS_SQUARE}}


def build(kit):
    rc.build_leaf(kit, rc.FORM_A, sys.modules[__name__], seed=41290)
