"""The folders on the open shelves, for the Unreal build only: how thick each is, how wide its tab, and what is stuck on it. unreal_storage_shelves.py
makes them from here; run as a script, this paints them into Prop_PaperAtlas_{A,N,S}, whose other cells stay as they are.

Folders with a tab at their end, as records rooms had them: a white label with a number, and numbers and letters on coloured labels that go
round the edge of the tab, so that a folder in the wrong place shows at once.

  python unreal_storage_prints.py <folder of Unity's pictures> <folder of fonts> <folder for the new ones>
"""
import math
import random
import sys

STRIP, HIGH = .800, .241875                             # metres of shelf on one strip, and how high it is
ATLAS, WIDE, TALL = 2048, 2048, 620                     # pixels; strip A lies above strip B
BODY = .241                                             # a folder's height; its tab ends below that and begins above the shelf
TAB = (.0130, .2240)


def strip(name):
    """The folders of a strip from left to right: where each begins and ends, how wide its tab shows, and what it is made of."""
    dice, x, out = random.Random("folders " + name), 0., []
    number = dice.randrange(10, 60)
    while x < STRIP - .0005:
        r = dice.random()
        t = dice.uniform(.0030, .0052) if r < .24 else dice.uniform(.0055, .0110) if r < .78 else dice.uniform(.0110, .0190) if r < .96 else dice.uniform(.0190, .0270)
        t = min(t, STRIP - x)
        tab = t * .88 if t < .0055 else t - dice.uniform(.0016, .0034) - .10 * t
        board = dice.choices(("manila", "kraft", "red", "green", "blue"), (.86, .07, .03, .02, .02))[0]
        out.append(dict(at=x, end=x + t, tab=tab, board=board, slip=dice.gauss(0., .0011), number=number, year=dice.choices((6, 7, 8, 9), (.2, .35, .35, .1))[0], bare=dice.random() < .035, order=len(out)))
        x += t
        if dice.random() < .62: number += 1
    return out


def top_of(name, x, v):
    """A point of a strip in the picture: x metres from its left end, v metres above the shelf."""
    return x / STRIP * WIDE / ATLAS, 1. - ({"A": 0, "B": TALL}[name] + TALL * (1. - v / HIGH)) / ATLAS


# ---------------------------------------------------------------- the painting
BOARD = {"manila": (212, 187, 141), "kraft": (158, 122, 80), "red": (132, 48, 40), "green": (76, 108, 80), "blue": (74, 96, 128)}
# The colours that one maker of labels gave the ten numbers, and another the letters. Ink on paper, a few years old.
NUMBERS = ((196, 62, 46), (226, 196, 84), (108, 82, 58), (222, 128, 54), (150, 176, 76), (62, 124, 84), (92, 146, 186), (60, 78, 132), (112, 74, 126), (206, 140, 152))
LETTERS = {"A": (196, 62, 46), "B": (60, 78, 132), "C": (150, 176, 76), "D": (222, 128, 54), "E": (92, 146, 186), "F": (112, 74, 126), "G": (62, 124, 84), "H": (206, 140, 152), "K": (226, 196, 84), "L": (108, 82, 58), "M": (196, 62, 46), "N": (92, 146, 186),
           "P": (222, 128, 54), "R": (62, 124, 84), "S": (226, 196, 84), "T": (112, 74, 126), "W": (60, 78, 132)}


def paint(source, fonts, out):
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter, ImageFont
    fine = 3                                            # drawn three times as large
    scale = WIDE / STRIP * fine
    face = lambda file, size: ImageFont.truetype(f"{fonts}/{file}", max(4, round(size * scale)))
    bold, plain, typed = (lambda s: face("Archivo/Archivo-ExtraCondensedBold.ttf", s)), (lambda s: face("RobotoCondensed/RobotoCondensed-Bold.ttf", s)), (lambda s: face("CourierPrime/CourierPrime-Bold.ttf", s))
    noise = np.random.default_rng(7)
    colour = Image.open(f"{source}/Prop_PaperAtlas_A.png").convert("RGB")
    bump, sheen = Image.open(f"{source}/Prop_PaperAtlas_N.png"), Image.open(f"{source}/Prop_PaperAtlas_S.png")
    for name, row in (("A", 0), ("B", TALL)):
        dice, size = random.Random("labels " + name), (WIDE * fine, TALL * fine)
        sheet, rise = Image.new("RGB", size, (34, 28, 21)), Image.new("L", size, 0)
        pen, high = ImageDraw.Draw(sheet), ImageDraw.Draw(rise)
        y = lambda v: (HIGH - v) * scale
        shade = lambda c, k: tuple(max(0, min(255, round(v * k))) for v in c)

        def label(x0, x1, v0, v1, base, text=None, font=None, ink=(246, 244, 236), turn=False, slip=0.):
            """A label round the tab: its print stands on both halves, so the front shows a part of each."""
            w, h = max(2, round((x1 - x0) * scale)), max(2, round((v1 - v0) * scale))
            piece = Image.new("RGB", (w, h), base)
            draw = ImageDraw.Draw(piece)
            if text:
                if turn:
                    wide = Image.new("RGB", (h, w), base)
                    ImageDraw.Draw(wide).multiline_text((round(.0030 * scale), w / 2.), text, ink, font, anchor="lm", spacing=round(.0006 * scale))
                    piece = wide.rotate(90, expand=True)
                else:
                    # One print in the middle of a narrow tab, both where it is wide enough.
                    both, step = x1 - x0 > .0150, .0150 * scale
                    for k in ((-.5, .5) if both else (0.,)): draw.text((w * .5 + k * step + slip * scale, h * .52), text, ink, font, anchor="mm")
            at = (round(x0 * scale), round(y(v1)))
            sheet.paste(piece, at)
            high.rectangle((at[0], at[1], at[0] + w - 1, at[1] + h - 1), fill=230)
            pen.line((at[0], at[1], at[0] + w, at[1]), shade(base, 1.10), 2)
            pen.line((at[0], at[1] + h - 1, at[0] + w, at[1] + h - 1), shade(base, .74), 2)

        for f in strip(name):
            x0, x1, a = f["at"], f["end"], f["at"] + f["tab"]
            base = shade(BOARD[f["board"]], dice.uniform(.90, 1.05))
            # Behind: the other leaf, the papers between, each a line, darker where they lie deep.
            pen.rectangle((x0 * scale, y(BODY), x1 * scale, y(0.)), fill=shade(base, .60))
            inner = a + .0003
            for k in range(round((inner - .0002) * scale), round((x1 - .0006) * scale)):
                tone = dice.uniform(.62, .95)
                pen.line((k, y(.2165 - dice.uniform(0., .004)), k, y(.002)), fill=shade((182, 166, 134), tone))
            pen.rectangle(((x1 - .0007) * scale, y(BODY - .002), x1 * scale, y(.001)), fill=shade(base, .86))
            # The tab in front, its corners cut, paler where it is folded.
            low, top = TAB
            cut = min(.0045, f["tab"] * .6)
            pen.polygon([(x0 * scale, y(low)), (a * scale, y(low + cut)), (a * scale, y(top - cut)), (x0 * scale, y(top))], fill=base)
            high.polygon([(x0 * scale, y(low)), (a * scale, y(low + cut)), (a * scale, y(top - cut)), (x0 * scale, y(top))], fill=150)
            for d, k in ((.0000, 1.16), (.0004, 1.07)): pen.line(((x0 + d) * scale + 1, y(low), (x0 + d) * scale + 1, y(top)), fill=shade(base, k), width=2)
            if f["bare"]: continue
            l, r, s = x0 + .0002, a + .0001, f["slip"]
            tens, ones, hundreds = f["number"] // 10 % 10, f["number"] % 10, (f["number"] // 100 + 4) % 10
            # The labels have yellowed, and on three folders in ten somebody wrote on the board itself: from afar a shelf is brown, not white.
            white, tall = shade((198, 189, 163), dice.uniform(.92, 1.03)) if dice.random() < .70 else base, dice.uniform(.0340, .0440)
            serial = f"{80 + f['year']}-{dice.randrange(0, 9999):04d}" + (f"\n{dice.choice(('11/84', '02/86', '07/85', '10/87'))}   {dice.randrange(1, 4)}" if f["tab"] > .0085 else "")
            label(l, r, .2120 - tall + s, .2120 + s, white, serial if f["tab"] > .0032 else None, typed(.0036 if f["tab"] > .0042 else .0027), (44, 42, 46), True)
            pen.rectangle((l * scale, y(.2120 + s), r * scale, y(.2090 + s)), fill=shade(NUMBERS[(f["number"] // 20) % 10], .95))
            if name == "A":
                for k, digit in enumerate((hundreds, tens, ones)):
                    v = .1285 - .0262 * k + s + dice.gauss(0., .0005)
                    label(l, r, v, v + .0250, shade(NUMBERS[digit], dice.uniform(.92, 1.06)), str(digit), bold(.0200), (30, 28, 26) if digit in (1, 9) else (244, 241, 230), slip=dice.gauss(0., .0010))
            else:
                names = sorted(LETTERS)
                one = names[min(len(names) - 1, f["order"] * len(names) // 105)]
                for k, sign in enumerate((one, names[(f["number"] * 7 + 3) % len(names)])):
                    v = .1180 - .0332 * k + s + dice.gauss(0., .0005)
                    label(l, r, v, v + .0318, shade(LETTERS[sign], dice.uniform(.92, 1.06)), sign, bold(.0225), (30, 28, 26) if sign in "KSH" else (244, 241, 230), slip=dice.gauss(0., .0010))
            stripe = NUMBERS[(f["year"] * 3) % 10]
            label(l, r, .0330 + s, .0490 + s, shade(stripe, 1.02), str(80 + f["year"]), plain(.0088), (30, 28, 26) if stripe[0] > 200 else (244, 241, 230))
        # Hands, dust and years: a cloudy soil, more of it low down and along the edges; scuffed print; the shade between folders.
        small = np.asarray(sheet.resize((WIDE, TALL), Image.LANCZOS)).astype(np.float32)
        cloud = sum(np.asarray(Image.fromarray((noise.random((TALL // n + 2, WIDE // n + 2)) * 255).astype(np.uint8)).resize((WIDE, TALL), Image.BICUBIC)).astype(np.float32) / 255. * k for n, k in ((90, .4), (31, .35), (9, .25)))
        grain = noise.normal(0., 1., (TALL, WIDE, 1)).astype(np.float32)
        grey = small @ np.array([.30, .59, .11], np.float32)
        small = grey[..., None] + (small - grey[..., None]) * .86
        small = small * (1. - .17 * np.clip((cloud - .47) * 4., 0., 1.)[..., None]) * np.linspace(1., .93, TALL)[:, None, None] + grain * 1.6
        scuff = np.clip((np.asarray(Image.fromarray((noise.random((TALL // 3, WIDE // 2)) * 255).astype(np.uint8)).resize((WIDE, TALL), Image.BICUBIC)).astype(np.float32) / 255. - .93) * 14., 0., 1.)
        small = small + (np.array([214., 204., 180.]) - small) * .24 * scuff[..., None]
        for f in strip(name):
            # Where the next folder stands in front of this one's right side.
            a, b = round((f["at"] + f["tab"]) / STRIP * WIDE), round(f["end"] / STRIP * WIDE)
            if b > a: small[:, a:b] *= np.linspace(.84, .58, b - a)[None, :, None]
        colour.paste(Image.fromarray(np.clip(small, 0, 255).astype(np.uint8)), (0, row))
        # The picture of the relief has the same cells; labels stand up by their own thickness.
        for picture, kind in ((bump, "bump"), (sheen, "sheen")):
            k = picture.size[0] / ATLAS
            box = (0, round(row * k), round(WIDE * k), round((row + TALL) * k))
            w, h = box[2] - box[0], box[3] - box[1]
            level = np.asarray(rise.resize((w, h), Image.LANCZOS)).astype(np.float32) / 255.
            if kind == "bump":
                dy, dx = np.gradient(np.asarray(Image.fromarray((level * 255).astype(np.uint8)).filter(ImageFilter.GaussianBlur(.6))).astype(np.float32) / 255.)
                n = np.stack([-dx * .55, dy * .55, np.ones_like(dx)], -1)
                n /= np.linalg.norm(n, axis=-1, keepdims=True)
                picture.paste(Image.fromarray(np.clip(n * 127.5 + 127.5, 0, 255).astype(np.uint8)), box[:2])
            else:
                old = np.asarray(picture).copy()
                cell = old[box[1]:box[3], box[0]:box[2]]
                cell[..., 0] = np.clip(58. + 62. * (level > .7), 0, 255)   # a label is a little smoother than board
                cell[..., 1] = 255
                old[box[1]:box[3], box[0]:box[2]] = cell
                picture.paste(Image.fromarray(old))
    written_on(colour, bump)
    colour.save(f"{out}/Prop_PaperAtlas_A.png")
    bump.save(f"{out}/Prop_PaperAtlas_N.png")
    sheen.save(f"{out}/Prop_PaperAtlas_S.png")


# ---------------------------------------------------------------- what a course left on the boards
# The cells of the picture (x, y, width, height) and how wide each is in the room.
CELLS = {"written": ((0, 1288, 1024, 512), 2.400), "flip": ((1024, 1288, 384, 480), .686), "chalk": ((0, 1800, 512, 248), 2.400), "clean": ((512, 1800, 256, 128), 2.400)}
# Name cards for a course, where Unity's picture is empty: the letters of each name and where it has gaps.
SEATS = ((5,), (4, 3), (6,), (3, 4))
CELLS.update({f"seat{k}": ((1804 + 124 * (k % 2), 1711 + 45 * (k // 2), 118, 42), .200) for k in range(4)})


def seat(k):
    """Where a name card is in the picture: (left, lower, right, upper)."""
    x, y, w, h = CELLS[f"seat{k}"][0]
    return x / ATLAS, 1. - (y + h) / ATLAS, (x + w) / ATLAS, 1. - y / ATLAS
INK = {"blue": (38, 52, 128), "black": (34, 33, 36), "red": (168, 38, 34), "green": (34, 104, 62)}


def written_on(colour, bump):
    """What a day's course left: drawings, and the running hand of somebody who writes on boards all day, which nobody else can read. The game
    speaks ten languages and whatever can be read has to follow the player's, so no cell here holds a word, a time or a sum."""
    import numpy as np
    from PIL import Image, ImageDraw, ImageFilter
    fine, noise = 4, np.random.default_rng(11)

    def cloud(w, h, n): return np.asarray(Image.fromarray((noise.random((h // n + 2, w // n + 2)) * 255).astype(np.uint8)).resize((w, h), Image.BICUBIC)).astype(np.float32) / 255.

    class Hand:
        def __init__(self, name, seed):
            (self.x, self.y, self.w, self.h), wide = CELLS[name]
            self.scale, self.dice = self.w / wide * fine, random.Random(seed)
            self.inks = {}

        def ink(self, name):
            if name not in self.inks: self.inks[name] = Image.new("L", (self.w * fine, self.h * fine), 0)
            return ImageDraw.Draw(self.inks[name])

        def stroke(self, name, a, b, ra, rb):
            """One pull of the pen; metres from the cell's upper left corner."""
            pen, steps = self.ink(name), max(1, int(math.hypot(b[0] - a[0], b[1] - a[1]) * self.scale / 2.))
            for k in range(steps + 1):
                f = k / steps
                x, y, r = (a[0] + (b[0] - a[0]) * f) * self.scale, (a[1] + (b[1] - a[1]) * f) * self.scale, (ra + (rb - ra) * f) * self.scale
                pen.ellipse((x - r, y - r, x + r, y + r), fill=255)

        def words(self, name, x, y, letters, cap, pen=None):
            """A line of joined writing, its foot at y; letters: how many each word has. Returns where it ends."""
            dice, pen, lean = self.dice, pen or cap * .062, self.dice.uniform(.16, .30)
            cap *= dice.uniform(.93, 1.05)
            for count in letters:
                low, at, line = cap * dice.uniform(.44, .54), 0., [(0., cap * .10)]
                for k in range(count):
                    wide = cap * dice.uniform(.34, .50)
                    kind = dice.choices(("arch", "round", "tall", "tail", "flat"), (.36, .25, .17, .08, .14) if k else (.24, .26, .42, .08, 0.))[0]
                    high = low * dice.uniform(.82, 1.12) * (1. if k else 1.25)
                    shape = {"arch": ((.34, high), (.62, 0.), (1., high * .30)), "round": ((.62, high * .96), (.14, high * .56), (.46, 0.), (1., high * .34)),
                             "tall": ((.52, cap * dice.uniform(.92, 1.10)), (.24, cap * .80), (.44, 0.), (1., high * .30)), "flat": ((.55, high * .22), (1., high * .16)),
                             "tail": ((.50, high), (.56, -cap * .34), (.20, -cap * .26), (1., high * .24))}[kind]
                    line += [(at + wide * u + dice.gauss(0., cap * .016), v + dice.gauss(0., cap * .016)) for u, v in shape]
                    at += wide
                line.append((at + cap * dice.uniform(.10, .30), cap * dice.uniform(.02, .14)))
                ends, last, drift = [line[0], *line, line[-1]], None, dice.uniform(-.02, .02)
                for a, b, c, d in zip(ends, ends[1:], ends[2:], ends[3:]):        # a smooth line through all of them
                    for s in range(8):
                        f = s / 8.
                        u, v = (.5 * (2. * b[i] + (c[i] - a[i]) * f + (2. * a[i] - 5. * b[i] + 4. * c[i] - d[i]) * f * f + (3. * b[i] - a[i] - 3. * c[i] + d[i]) * f ** 3) for i in (0, 1))
                        here, press = (x + u + v * lean, y - v - u * drift), pen * (1.06 if c[1] < b[1] else .80)
                        if last: self.stroke(name, last[0], here, last[1], press)
                        last = here, press
                x += at + cap * dice.uniform(.42, .62)
            return x

        def path(self, name, points, pen, shaky=.0035):
            line = [(x + self.dice.gauss(0., shaky), y + self.dice.gauss(0., shaky)) for x, y in points]
            for a, b in zip(line, line[1:]): self.stroke(name, a, b, pen * self.dice.uniform(.85, 1.1), pen * self.dice.uniform(.85, 1.1))

        def box(self, name, x, y, w, h, pen):
            o = lambda: self.dice.uniform(-.008, .008)
            corners = [(x + o(), y + o()), (x + w + o(), y + o()), (x + w + o(), y + h + o()), (x + o(), y + h + o()), (x + o(), y + .004)]
            for a, b in zip(corners, corners[1:]): self.path(name, [(a[0] + (b[0] - a[0]) * k / 5., a[1] + (b[1] - a[1]) * k / 5.) for k in range(6)], pen, .0016)

        def small(self, name): return np.asarray(self.inks[name].resize((self.w, self.h), Image.LANCZOS)).astype(np.float32) / 255.

    def board(hand, ground, strength, dry):
        sheet = ground
        for name in hand.inks:
            line = hand.small(name) * strength
            # A felt tip that is running dry leaves streaks.
            line *= 1. - dry * np.clip((cloud(hand.w, hand.h, 3) * .6 + cloud(hand.w, hand.h, 40) * .6 - .52) * 3., 0., 1.)
            tone = np.array(INK.get(name, (226, 226, 216)), np.float32)
            sheet = sheet + (tone - sheet) * line[..., None]
        return sheet

    def old(name):
        x, y, w, h = CELLS[name][0]
        return np.asarray(colour.crop((x, y, x + w, y + h))).astype(np.float32)

    def put(name, sheet):
        x, y, w, h = CELLS[name][0]
        colour.paste(Image.fromarray(np.clip(sheet, 0, 255).astype(np.uint8)), (x, y))
        k = bump.size[0] / ATLAS
        flat = Image.new(bump.mode, (round(w * k), round(h * k)), (128, 128, 255) if bump.mode == "RGB" else (128, 128, 255, 255))
        bump.paste(flat, (round(x * k), round(y * k)))

    def enamel(w, h, shade, smears):
        """White enamel that was wiped with a dry felt for years: arcs of grey, and what yesterday's words left."""
        ground = np.ones((h, w, 3), np.float32) * np.array(shade, np.float32)
        ground *= (1. - .035 * cloud(w, h, 60) - .020 * cloud(w, h, 17))[..., None]
        arcs, pen = Image.new("L", (w * 2, h * 2), 0), None
        pen = ImageDraw.Draw(arcs)
        dice = random.Random(w + h)
        for _ in range(smears):
            cx, cy, r, a = dice.uniform(0., w * 2.), dice.uniform(h * .4, h * 2.6), dice.uniform(h * .3, h * 1.1), dice.uniform(190., 300.)
            pen.arc((cx - r, cy - r, cx + r, cy + r), a, a + dice.uniform(25., 70.), fill=dice.randrange(60, 200), width=dice.randrange(10, 34))
        veil = np.asarray(arcs.filter(ImageFilter.GaussianBlur(5)).resize((w, h), Image.LANCZOS)).astype(np.float32) / 255. * (.4 + .6 * cloud(w, h, 6))
        return ground - veil[..., None] * np.array([26., 25., 20.], np.float32)

    # The white board: the day's points, who passes a form to whom, four quarters.
    ghost = Hand("written", 3)
    for k, letters in enumerate(((8,), (6,), (4, 3), (7,))): ghost.words("black", .25 + .52 * k, .52 + .24 * (k % 2), letters, .070)
    day = Hand("written", 5)
    end = day.words("blue", .10, .170, (4, 7), .092, .0050)
    day.path("blue", [(.11 + (end - .16) * k / 8., .205) for k in range(9)], .0042, .0018)
    for k, letters in enumerate(((5, 3), (4, 5), (7, 4), (5,), (6, 2, 4), (6,))):
        y = .325 + .126 * k
        day.path("black", [(.112, y - .020), (.134, y - .021)], .0052, .0010)
        end = day.words("black", .185, y, letters, .062)
        if k == 3: day.path("red", [(.190 + (end - .22) * j / 7., y + .024) for j in range(8)], .0038, .0012)
    for x, y, letters in ((1.02, .150, (5,)), (1.02, .420, (3, 3)), (1.02, .690, (6,))):
        day.box("blue", x, y, .360, .135, .0036)
        day.words("blue", x + .055, y + .092, letters, .058)
    for y in (.285, .555): day.path("blue", [(1.200, y + .027 * k) for k in range(6)], .0036, .0012)
    day.words("green", 1.045, .910, (2, 6), .054)
    day.path("black", [(1.600, .14), (1.602, .40), (1.600, .62), (1.601, .800)], .0036, .0010)
    day.path("black", [(1.600, .800), (1.80, .802), (2.05, .800), (2.290, .803)], .0036, .0010)
    for k, high in enumerate((.30, .42, .37, .53)):
        x = 1.655 + .160 * k
        day.box(("red", "blue", "green", "black")[k], x, .800 - high, .096, high, .0034)
        for j in range(int(high / .052)): day.path(("red", "blue", "green", "black")[k], [(x + .012, .785 - .050 * j), (x + .086, .755 - .050 * j)], .0024, .0014)
        day.path("black", [(x + .048, .806), (x + .049, .826)], .0034, .0008)
    day.words("black", 1.660, .190, (5, 3, 5), .046)
    x, y, w, h = CELLS["written"][0]
    ground = enamel(w, h, (224, 226, 220), 10)
    put("written", board(day, board(ghost, ground, .10, .7), .93, .42))
    x, y, w, h = CELLS["clean"][0]
    put("clean", enamel(w, h, (224, 226, 220), 9))
    # The pad: heavier pens on paper that has come through a little.
    pad = Hand("flip", 8)
    end = pad.words("red", .060, .105, (6,), .054, .0036)
    pad.path("red", [(.064 + (end - .09) * k / 8., .126) for k in range(9)], .0024, .0008)
    for k, (ink, letters) in enumerate((("black", (5, 6)), ("blue", (4, 5)), ("black", (6, 4)), ("blue", (5, 5)), ("black", (4, 3, 5)))):
        y = .207 + .068 * k
        pad.path(ink, [(.070, y - .012), (.074, y - .012)], .0052, .0004)
        pad.words(ink, .096, y, letters, .036, .0024)
    cx, cy, r = .440, .690, .115
    ring = [(cx + r * math.cos(math.radians(a)) * (1. + .02 * math.sin(a * .03)), cy + r * math.sin(math.radians(a))) for a in range(-95, 272, 12)]
    pad.path("blue", ring, .0026, .0010)
    for a in (-90., 54., 180.): pad.path("blue", [(cx, cy), (cx + .5 * r * math.cos(math.radians(a)), cy + .5 * r * math.sin(math.radians(a))), (cx + r * math.cos(math.radians(a)), cy + r * math.sin(math.radians(a)))], .0026, .0010)
    for j in range(-2, 11):                                                   # one part hatched, inside its lines
        line = [(u, .9 * u - .017 * j) for u in (.004 * k for k in range(1, 28))]
        line = [(cx + u, cy + v) for u, v in line if math.hypot(u, v) < r * .90 and v < u * .95 and u > .008]
        if len(line) > 2: pad.path("blue", (line[0], line[len(line) // 2], line[-1]), .0016, .0006)
    x, y, w, h = CELLS["flip"][0]
    paper = np.ones((h, w, 3), np.float32) * np.array((229., 226., 214.), np.float32) * (1. - .030 * cloud(w, h, 50))[..., None]
    through = np.asarray(Image.fromarray((pad.small("black") * 255).astype(np.uint8)).transpose(Image.FLIP_LEFT_RIGHT).filter(ImageFilter.GaussianBlur(3))).astype(np.float32) / 255.
    put("flip", board(pad, paper - through[..., None] * 9., .95, .22))
    # Slate: yesterday's chalk wiped into clouds, a few words that were left.
    slate = Hand("chalk", 13)
    end = slate.words("chalk", .16, .205, (5, 4), .100, .0062)
    slate.path("chalk", [(.17 + (end - .24) * k / 7., .250) for k in range(8)], .0045, .0020)
    for k, letters in enumerate(((5,), (4, 4), (7,))): slate.words("chalk", .20, .425 + .170 * k, letters, .084, .0052)
    faint = Hand("chalk", 17)
    for k, letters in enumerate(((8,), (3, 4), (6,))): faint.words("chalk", 1.15 + .12 * k, .330 + .260 * k, letters, .116, .0072)
    x, y, w, h = CELLS["chalk"][0]
    ground = np.ones((h, w, 3), np.float32) * np.array((44., 62., 53.), np.float32) * (1. - .14 * cloud(w, h, 30))[..., None]
    veil = np.clip(.16 * cloud(w, h, 70) + .14 * cloud(w, h, 21) - .06, 0., 1.)
    arcs = enamel(w, h, (224, 226, 220), 16)
    wiped = np.clip((224. - arcs[..., 0]) / 60., 0., 1.)
    ground += (np.array((186., 190., 182.), np.float32) - ground) * np.clip(veil + wiped * .30, 0., .5)[..., None]
    INK["chalk"] = (214, 214, 204)
    put("chalk", board(slate, board(faint, ground, .16, .8), .80, .60))
    # Four cards for the places at the course tables, each with a name in felt pen inside its printed line, as people sign.
    for k, letters in enumerate(SEATS):
        card = Hand(f"seat{k}", 31 + k)
        card.words("black", .100 - .0155 * sum(letters) / 1.9 - .010, .048, letters, .034, .0019)
        x, y, w, h = CELLS[f"seat{k}"][0]
        sheet = np.ones((h, w, 3), np.float32) * np.array((231., 228., 217.), np.float32)
        for box in ((slice(4, 6), slice(4, w - 4)), (slice(h - 6, h - 4), slice(4, w - 4)), (slice(4, h - 4), slice(4, 6)), (slice(4, h - 4), slice(w - 6, w - 4))): sheet[box] = (62., 86., 152.)
        put(f"seat{k}", board(card, sheet, .95, .15))


if __name__ == "__main__":
    paint(*sys.argv[1:4])
