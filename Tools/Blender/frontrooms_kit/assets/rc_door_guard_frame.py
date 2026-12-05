"""Kit_DoorGuard_FrameDA (RG7-DOORS): the Post Room frame's stainless corner guard on the reception (station) face of the
map's DA steel frame (main's Kit_DoorFrame_Steel_DA, dark bronze, 2 in face, 11.1 mm proud). The station's door-frame
language (FrontRoomsStationTrim: stainless corner guards on the station face, y 0.10-1.32 m; D's station face carries
Kit_DoorGuard_Casing38) on the frame a map door wears: a 1.5 mm #4 satin stainless sheet formed over the casing's inner
arris (inside radius = the casing's 3 mm outer bend: it sits on the steel), the face wing over the 2 in band (stops
before its outer bend) and a short side wing on the soffit (30 mm, clear of the DA leaf's radius stile and of the leaf
in every swing: the shut faces are at |X| <= 0.022, the swung face never comes nearer the lining than 12 mm).

Origin: the casing's inner arris (door root X -0.0911 on face P, Z 0.002 hinge jamb / 0.998 latch jamb) at mid-height
y 0.71. Guard frame: +x along the band away from the opening, +z out of the band (the face normal), +y up. Placements
(rotations only, the ends are symmetric): face P hinge jamb LookRotation(-X_door, -Y), face P latch jamb
LookRotation(-X_door, +Y). LOD0 8-step bend and eased edges, LOD1 1-step bend, LOD2 one quad per wing; switch 2 / 8 m,
culled at 30 m. One slot: Station_StainlessGuard. Built with main's door_guard_casing_common.section / grain_uv.
"""

import sys

import bmesh

import door_guard_casing_common as g
import door_pair_common as pc
import interact_door_common as dc

NAME = "Kit_DoorGuard_FrameDA"
LOD_LEVELS = {1: "q", 2: "q"}
LOD_MOVE = (2.0, 8.0, 0.0)
LOD_DISTANCES = (2.0, 8.0, 30.0)
SMOOTH_ANGLE = 35.0
FACE = pc.STEEL_FACE              # the DA frame's 2 in band (interact_door_da_common.STEEL_FACE 0.0508)
SIDE_END = -0.030                 # 30 mm down the soffit


def build(kit):
    name = "guard frame da"
    for level in (0, 1):
        sec = g.section(FACE, SIDE_END, level)
        o = dc.loft_y(kit, [(-g.HALF_L, sec), (g.HALF_L, sec)], g.SLOT, name if level == 0 else name + " lod1")
        g.grain_uv(o)
        if level == 0:
            kit._bevel(o, 0.0006, 2, angle=40.0)
        pc.tag(o, str(level))
    bm = bmesh.new()
    t = pc.GUARD_T
    w_end = FACE - pc.CONVEX
    face_q = [(-t, -g.HALF_L, t), (w_end, -g.HALF_L, t), (w_end, g.HALF_L, t), (-t, g.HALF_L, t)]
    side_q = [(-t, -g.HALF_L, SIDE_END), (-t, -g.HALF_L, t), (-t, g.HALF_L, t), (-t, g.HALF_L, SIDE_END)]
    pc._face(bm, [bm.verts.new(pc.U(*p)) for p in face_q], (0.0, 0.0, 1.0))
    pc._face(bm, [bm.verts.new(pc.U(*p)) for p in side_q], (-1.0, 0.0, 0.0))
    q = dc._part(kit, bm, g.SLOT, name + " lod2")
    pc.tag(q, "2")
    dc.finalize(kit, SMOOTH_ANGLE)
    lo, hi = pc.bounds(pc.level_parts(kit, 0))
    assert abs(hi[1] - g.HALF_L) < 1e-4 and abs(lo[1] + g.HALF_L) < 1e-4
    pc.anchor(kit, "arris", 0.0, 0.0, 0.0)
    kit.meta["guardFace"] = FACE
    kit.meta["guardY"] = [pc.GUARD_Y0, pc.GUARD_Y1]
    kit.meta["origin"] = "the DA frame casing's inner arris (door root X -0.0911, Z 0.002 / 0.998) at mid-height y 0.71; reception face P"
    kit.no_collider()
    kit.tag("door", "guard", "station", "reception")
    dc.lod_meta(kit, sys.modules[__name__])
