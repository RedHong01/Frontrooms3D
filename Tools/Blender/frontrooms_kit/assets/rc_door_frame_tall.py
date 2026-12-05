"""Kit_DoorFrame_SteelTall_DA (RG7-DOORS option A8): main's pressed-steel DOUBLE-ACTING frame (Kit_DoorFrame_Steel_DA: the dark-bronze
16 ga sleeve, 2 in x 7/16 in face = the station's 50 mm cased face, brush seals, mortise strike prep, fluted saddle, pivot caps)
built by main's own interact_door_frame_steel_da.build (read only) for the 8'0" opening: the head lining at 2.438 m, the fins
and the head pivot cap with it (rc_door_tall.tall()). Everything else, the section, the strike at 0.968 m, the LOD levels and
the slots, is main's. Door root D as the 2.1 m frame (origin = the pivot axis, floor, wall centre plane; +X = face S)."""

import rc_door_tall as rt
import interact_door_frame_steel_da as fsd

NAME = "Kit_DoorFrame_SteelTall_DA"
LOD1_RATIO = fsd.LOD1_RATIO
LOD2_RATIO = fsd.LOD2_RATIO
LOD_DISTANCES = fsd.LOD_DISTANCES
SMOOTH_ANGLE = fsd.SMOOTH_ANGLE


def build(kit):
    with rt.tall():
        fsd.build(kit)
        rt.tall_meta(kit)
    kit.tag("reception")
    kit.meta["member"] = "Reception"
    kit.meta["frameNote"] = ("RG7 A8: main's Kit_DoorFrame_Steel_DA section at an 8'0\" opening (lining 2.438 m); for the reception doors only, "
                             "on Red's A8 pick (the map carves their opening to 2.438 m)")
