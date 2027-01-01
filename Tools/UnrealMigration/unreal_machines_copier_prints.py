"""Where everything lies on Prop_CopierPanel_{A,N,S} in the Unreal build: the copier's panel, its keys, the cards on the paper drawers, its
plates, and a few small prints for the water cooler. Both the models and the script that paints the picture read it. Pixels, from the upper
left corner.
"""

WIDTH, HEIGHT = 2048, 1024
PANEL = (0, 0, 2048, 507)                               # the whole panel, 436 by 108 millimetres
# The keys that stand on the panel: middle, size, height in metres, finish, how round (share of the shorter side), and the words on them.
KEYS = {
    "auto": (118, 372, 104, 56, .0018, "pale", .12), "lighter": (246, 372, 104, 56, .0018, "pale", .12), "darker": (374, 372, 104, 56, .0018, "pale", .12),
    "paper": (610, 430, 168, 56, .0018, "pale", .12),
    "reduce": (902, 430, 112, 56, .0018, "pale", .12), "full": (1040, 430, 112, 56, .0018, "pale", .12), "enlarge": (1178, 430, 112, 56, .0018, "pale", .12),
    "1": (1402, 108, 78, 62, .0022, "pale", .16), "2": (1500, 108, 78, 62, .0022, "pale", .16), "3": (1598, 108, 78, 62, .0022, "pale", .16),
    "4": (1402, 200, 78, 62, .0022, "pale", .16), "5": (1500, 200, 78, 62, .0022, "pale", .16), "6": (1598, 200, 78, 62, .0022, "pale", .16),
    "7": (1402, 292, 78, 62, .0022, "pale", .16), "8": (1500, 292, 78, 62, .0022, "pale", .16), "9": (1598, 292, 78, 62, .0022, "pale", .16),
    "interrupt": (1402, 384, 78, 62, .0022, "pale", .16), "0": (1500, 384, 78, 62, .0022, "pale", .16), "clear": (1598, 384, 78, 62, .0022, "red", .16),
    "reset": (1780, 120, 120, 62, .0020, "pale", .2), "start": (1852, 350, 178, 110, .0032, "grey", .48),
}
CELLS = {"panel": PANEL}


def _lay(items, y, gap=6):
    x = gap
    for name, w, h in items:
        assert x + w <= WIDTH and y + h <= HEIGHT, (name, x + w, y + h)
        CELLS[name] = (x, y, x + w, y + h)
        x += w + gap


_lay([(("key", k), round(KEYS[k][2] * 1.15), round(KEYS[k][3] * 1.15)) for k in ("1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "clear", "interrupt", "auto", "lighter", "darker")], 516)
_lay([(("key", k), round(KEYS[k][2] * 1.15), round(KEYS[k][3] * 1.15)) for k in ("paper", "reduce", "full", "enlarge", "reset", "start")] + [("band", 900, 50)], 600)
_lay([("letter", 300, 216), ("legal", 300, 216), ("ledger", 300, 216), ("rating", 340, 212), ("service", 400, 102)], 784)
CELLS["hot"], CELLS["cold"], CELLS["cooler badge"], CELLS["water"], CELLS["counter"], CELLS["cooler rating"] = (1272, 894, 1362, 934), (1272, 942, 1362, 982), (1370, 894, 1670, 944), (1682, 662, 2042, 1018), (1370, 952, 1580, 1022), (1040, 662, 1240, 776)
for _a in CELLS:
    for _b in CELLS:
        # No two prints may share a place.
        assert _a == _b or CELLS[_a][0] >= CELLS[_b][2] or CELLS[_b][0] >= CELLS[_a][2] or CELLS[_a][1] >= CELLS[_b][3] or CELLS[_b][1] >= CELLS[_a][3], (_a, _b)


def at(name, u, v):
    """A point of a cell, u to the right and v up, as a mesh wants it."""
    x0, y0, x1, y1 = CELLS[name]
    return ((x0 + (x1 - x0) * u) / WIDTH, 1. - (y1 - (y1 - y0) * v) / HEIGHT)
