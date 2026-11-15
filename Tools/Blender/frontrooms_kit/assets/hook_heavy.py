"""Kit_HookHeavy: the empty heavy watchclock hook with the strap's buckle loop (30L S26 as reworded in §10.3) (built by station_desk_small.hook_heavy; plan 70; 游戏视觉 station-look-v1).

ORIGIN: the wall face at floor level, hook at y 1.60. Budget 1200, 400, 0. No collider. No pile block.
"""

import _station_common as sc
import station_desk_small as small

NAME = "Kit_HookHeavy"
# SMALL-LOD (2026-11-13, Red 11-13 00:31: no level may change where a player sees it): LOD1 as before from 11.5 m (was 3; the rebuilt LOD1 still moved 18 px)
LOD_LEVELS = {1: "keep"}
LOD_MOVE = (11.5, 11.5, 25.0)
LODS = (0.94, 0.0)    # small desk/wall kit: LOD1 drops sub-pixel parts only (no collapse), no LOD2
SMOOTH_ANGLE = 40.0


def build(kit):
    small.hook_heavy(kit)
    sc.lods(kit, 3.0, 8.0, 25.0, (1200, 400, 0))
    sc.station_meta(kit, "the wall face at floor level, hook at y 1.60", "")
