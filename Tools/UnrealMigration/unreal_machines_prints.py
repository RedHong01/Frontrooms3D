"""Where everything lies on the pictures that the machines carry, for the Unreal build only: unreal_machines*.py takes its coordinates from
here, and so does the script that paints Prop_VendingFront_{A,E,S}. Pixels, from the upper left corner.
"""

WIDTH, HEIGHT = 2048, 4096
# What is on sale: shelf by shelf, each once. (name, kind): what stands on a shelf twice is taken from the same place.
GOODS = (("SALTS", "CRUNCHOS", "ZESTO", "POPPS", "Tater"),
         ("PRETZL", "ZESTO HOT", "CORNEES", "SALTS DILL", "RINGOS"),
         ("Oaties", "PB-Nines", "Fig Squares", "Mini Dunk", "Trail Nut"),
         ("NUTBAR", "Mallo", "Choco", "CARAMEK", "Krispo", "BIG 8", "Almo", "Wafro"),
         ("Gummo", "Fizz", "Minto", "FRUTIES", "Sours", "Licco", "Butter R", "Chewz"))
KINDS = ("bag", "bag", "pack", "bar", "roll")
LETTER = "ABCDE"
CELLS = {}


def _lay(names, x, y, w, h, gap=8):
    for name in names:
        CELLS[name] = (x, y, x + w, y + h)
        x += w + gap


for _row, (_y, _w, _h) in enumerate(((8, 396, 512), (532, 396, 512), (1056, 396, 400), (1468, 244, 400), (1880, 244, 400))):
    _lay([("front", _row, k) for k in range(len(GOODS[_row]))], 8, _y, _w, _h)
# The same things in the second place on the shelf, darker.
_lay([("behind", row, k) for row in (0, 1) for k in range(5)], 8, 2292, 192, 250)
_lay([("behind", 2, k) for k in range(5)] + [("behind", 3, k) for k in range(8)], 8, 2550, 146, 200)
_lay([("behind", 4, k) for k in range(8)], 8, 2758, 146, 200)
for _row in range(5):
    _lay([("tag", _row, k) for k in range(len(GOODS[_row]))], 8, 2966 + 68 * _row, 200, 60)
# What the lamp does to the inside of the cabinet. Liner: front to back, top to bottom. Floor: front to back. Wire: front to back, over to under.
_lay(["side", "rear", "reveal"], 8, 3312, 300, 360)
_lay(["floor", "wire", "chute", "ceiling"], 932, 3312, 100, 360)
_lay(["tube", "tube old"], 1364, 3312, 64, 360)
_lay(["lip"], 1508, 3312, 100, 360)
# The column with the money.
_lay(["steps", "refund"], 8, 3684, 360, 220)
_lay(["bill", "coin words"], 744, 3684, 300, 220)
_lay(["display", "display full", "display change"], 1364, 3684, 220, 76)
_lay(["push", "maker"], 1364, 3772, 330, 62)
KEYS = ("A", "B", "C", "D", "E", "*", "1", "2", "3", "4", "5", "6", "7", "8", "9", "CLR", "0", "#")
_lay([("key", k) for k in KEYS], 8, 3920, 84, 84)
_lay(["rating", "listed"], 1712, 3920, 160, 120)
_lay(["header"], 1364, 3850, 330, 60)


def at(name, u, v):
    """A point of a cell, u to the right and v up, as a mesh wants it."""
    x0, y0, x1, y1 = CELLS[name]
    return ((x0 + (x1 - x0) * u) / WIDTH, 1. - (y1 - (y1 - y0) * v) / HEIGHT)


def price(row, k):
    return ((.65, .65, .75, .65, .65), (.65, .65, .65, .75, .65), (.75, .50, .75, .85, .85), (.60, .60, .60, .60, .55, .65, .60, .55),
            (.50, .50, .50, .55, .50, .50, .50, .45))[row][k]
