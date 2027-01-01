#!/usr/bin/env python3
"""Larger copies of the surface maps that are too coarse at arm's length, for the Unreal build only.

Unity keeps its own sizes. The files land under Migration/Unreal/SourceArt with the path the Unity map has under the
repository root, and export_asset_bridge.mjs imports such a file instead of the Unity one. Asset and material names, the
repeat in metres, the average colour and the average gloss stay as they are, so the light balance does not move.

Run (numpy + Pillow, no downloads, the same result every time):
  python Tools/UnrealMigration/gen_unreal_maps.py [--lookdev Tools/lookdev] [--out Migration/Unreal/SourceArt]

  Run_SoffitPaint_{A,N,S}  2048^2 over 2.4 m (853 px a metre, from 427): the painted concrete soffit of the corridors. The
                           Unity map, sampled twice as finely, plus what needed the room: the stipple a roller leaves and
                           the pinholes of cast concrete. Formulas: soffit() of the corridor's texture script.
  DoorVeneer_S             2048 x 4096 over 1.25 x 2.75 m, the size of the colour map: Unity's script draws the gloss at
                           this size and halves it. A pore is then a dull dash one texel wide, as in the colour map.

  Metal_Handled_D          1024^2 over 0.5 m, a map Unity does not have: brass, chrome and stainless steel are one flat value
                           there. Hairline scratches, finger grease and a little tarnish, in the code of Unity's detail maps
                           (RG slopes 0.5 + slope x 4, B gloss, A tone). Every channel averages to its middle, so a metal keeps
                           its colour and gloss; FrontRoomsSurfaceBinding.cpp adds it to bare metal without maps of its own.

  Office_Drywall_{A,N,S}   2048^2 over 1.2 m (from 1024): the sprayed coat of the office walls. The drops of the Unity map are two to
                           three centimetres wide and look like foam at arm's length; a spray gun leaves drops of 3 to 8 mm that
                           the roller flattened, denser here and thinner there. Average colour, gloss and cavity stay.

  Prop_Steel{Putty,Black,Brown}_{A,N,S}  the size they have: the enamel of cabinets, partitions, shelves and frames. The Unity maps are
                           mottled and wrinkled like leather. Baked enamel is one colour with the fine skin of an orange, and here and
                           there a scratch or a dull patch where people brush past. Average colour, gloss and cavity stay.

  Prop_PaperAtlas_{A,N,S}  the size it has: the rows of colour-coded folders on the open shelves, thirty years later. The labels have
                           faded and yellowed, some are gone, folders were pushed in or shorter ones filed, and here and there a
                           few lean on their neighbour. The folders keep their places, because the shelf models are cut between them.

  Prop_Plastic{Beige,Grey,Black,White}_{A,N,S}  the size they have: moulded housings. The Unity maps come from a scan of creased film, and a
                           monitor looked as if it were wrapped in it. Injection moulding leaves one colour, a fine even grain and a skin
                           that is flat to a fraction of a degree, a little shinier where hands go. Average colour, gloss and cavity stay.

DoorVeneer_N stays as it is. The owner asked for a flat lacquer, so that map holds nothing steeper than one degree (five of
its 256 steps): a larger copy would repeat the same five steps. AccessFloor stays too: its flecks are 15 mm wide, so 853 px a
metre already hold all of it.
"""
import argparse
import sys
from pathlib import Path

import numpy as np
from PIL import Image, ImageDraw

HERE = Path(__file__).resolve().parent
TEXTURES = Path("Assets/Resources/Surfaces/Textures")


def definitions(script, end=None):
    """The functions of a look-development script, without the part that writes files."""
    source = script.read_text(encoding="utf-8")
    if end:
        source = source[:source.index(end)]
    argv, sys.argv = sys.argv, [str(script), str(HERE), str(HERE)]
    try:
        names = {"__name__": script.stem, "__file__": str(script)}
        exec(compile(source, str(script), "exec"), names)
    finally:
        sys.argv = argv
    return names


def codes(values):
    return (np.clip(values, 0, 1) * 255 + .5).astype(np.uint8)


def finer(a):
    """A periodic map at twice the size with nothing added (zero padding in frequency)."""
    n = a.shape[0]
    f = np.fft.fftshift(np.fft.fft2(a))
    pad = np.zeros((2 * n, 2 * n), complex)
    pad[n // 2:n // 2 + n, n // 2:n // 2 + n] = f
    # The old Nyquist row and column stood for both signs.
    pad[n // 2, :] *= .5
    pad[:, n // 2] *= .5
    pad[n // 2 + n, :] = np.conj(np.roll(pad[n // 2, ::-1], 1))
    pad[:, n // 2 + n] = np.conj(np.roll(pad[::-1, n // 2], 1))
    return np.real(np.fft.ifft2(np.fft.ifftshift(pad))).astype(np.float32) * 4


def soffit(common, unity, out):
    spectral, band, blur, normals = (common[k] for k in ("spectral", "band", "blur", "normal_from_height"))
    small, n, tile = 1024, 2048, 2.4
    mottle, fine = finer(spectral(small, small, 2.2, 401)), finer(band(small, small, 200, 600, 402))

    rows, columns = np.mgrid[0:n, 0:n].astype(np.float32)
    # finer() keeps the old samples on the even texels, half a new texel off the old centres.
    u, v = (columns / 2 + .5) / small * tile, (1 - (rows / 2 + .5) / small) * tile
    form_u, form_v = np.minimum(u % 1.2, 1.2 - u % 1.2), np.minimum(v % 2.4, 2.4 - v % 2.4)
    seam = np.exp(-(np.minimum(form_u, form_v) / .004) ** 2)
    tie_u, tie_v = np.minimum(u % .6, .6 - u % .6), np.minimum((v + .3) % .6, .6 - (v + .3) % .6)
    tie = np.exp(-((tie_u ** 2 + tie_v ** 2) / .012 ** 2))

    # A roller leaves a stipple 2.5 to 5 mm wide; it gathers where the coat is thick, so its strength drifts.
    stipple = band(n, n, 480, 960, 403) - .5
    stipple = stipple / stipple.std() * (.55 + .9 * spectral(n, n, 2.0, 404))
    # Air holes of the pour, 1.5 to 4 mm, painted over: a few on every hand's breadth, in clouds.
    holes = band(n, n, 260, 520, 405) - .5
    holes = np.clip((holes / holes.std() - 2.95 + 1.3 * (spectral(n, n, 1.8, 406) - .5)) / .4, 0, 1)

    colour = .93 + .07 * (mottle - .5) - .05 * seam - .25 * tie + .008 * stipple - .22 * holes
    gloss = .22 + .05 * fine - .1 * tie + .008 * stipple - .1 * holes
    cavity = 1 - .5 * tie - .2 * seam - .6 * holes
    # Heights are in the Unity script's units: one step a small texel, so slopes over the finer grid need twice the strength.
    height = -.6 * tie + .3 * seam + .15 * fine + .2 * mottle
    relief = normals(blur(height, 1.6) + .011 * stipple - .11 * blur(holes, .7), 2.4)

    old = {k: np.asarray(Image.open(unity / f"Run_SoffitPaint_{k}.png").convert("RGBA")).astype(np.float32) / 255 for k in "ANS"}
    linear, encoded = common["srgb_to_lin"], common["lin_to_srgb"]
    light = linear(np.clip(colour, 0, 1))
    colour = encoded(light * (linear(old["A"][..., 0]).mean() / light.mean()))
    gloss += old["S"][..., 0].mean() - np.clip(gloss, 0, 1).mean()
    Image.fromarray(np.repeat(codes(colour)[..., None], 3, -1)).save(out / "Run_SoffitPaint_A.png", optimize=True)
    # Flat lies on code 128, as in the door's map: on the edge between two codes a flat coat would mottle.
    Image.fromarray(codes(relief * .5 + .5 + .5 / 255)).save(out / "Run_SoffitPaint_N.png", optimize=True)
    mask = np.stack([gloss, cavity, np.zeros_like(gloss), np.ones_like(gloss)], -1)
    Image.fromarray(codes(mask)).save(out / "Run_SoffitPaint_S.png", optimize=True)


def door(script, unity, out):
    names = definitions(script, "\nfor n in ONLY:")
    options = dict(names["OPTIONS"][names["FINAL_OPTION"]], **names["FINAL_FACE"], **names["FINAL_LACQUER"])
    options["micro"] = 0  # only the colour uses the scanned grain
    halve = names["half"]
    names["half"] = lambda a: a
    _, _, gloss, cavity, _ = names["face"]("final", options, names["FINAL_LIFT"])
    old = np.asarray(Image.open(unity / "DoorVeneer_S.png").convert("RGB"))
    for channel, values in enumerate((gloss, cavity)):
        gap = np.abs(codes(halve(np.clip(values, 0, 1))).astype(int) - old[..., channel])
        if gap.max() > 1:
            raise SystemExit(f"The door's gloss map no longer matches the Unity one (channel {channel}, {gap.max()} steps off).")
    mask = np.stack([gloss, cavity, np.zeros_like(gloss)], -1)
    Image.fromarray(codes(mask)).save(out / "DoorVeneer_S.png", optimize=True)


def coat(common, unity, out):
    spectral, band, blur, normals = (common[k] for k in ("spectral", "band", "blur", "normal_from_height"))
    n, texel = 2048, 1200 / 2048  # mm
    step = lambda x, a, b: np.clip((x - a) / (b - a), 0, 1) ** 2 * (3 - 2 * np.clip((x - a) / (b - a), 0, 1))
    even = lambda a: (a - a.mean()) / a.std()

    # The gun swings past, so the drops lie thicker in clouds a forearm wide.
    dense = even(spectral(n, n, 1.7, 421, 3.))
    drops = step(even(band(n, n, 95, 215, 422)) + .26 * dense, .02, 1.12)
    spray = step(even(band(n, n, 240, 560, 423)) + .18 * dense, .2, 1.5)
    # Boards and filler under the paint are never quite flat.
    hollow = even(band(n, n, 3, 11, 424))
    height = .235 * drops * (.72 + .28 * step(even(band(n, n, 20, 70, 425)), -1, 1)) + .07 * spray + .12 * hollow
    relief = normals(blur(height, 1.1), 1 / texel)

    old = {k: np.asarray(Image.open(unity / f"Office_Drywall_{k}.png")).astype(np.float32) / 255 for k in "AS"}
    colour = old["A"].mean((0, 1)) * (1 + .010 * (drops - drops.mean()) + .009 * even(spectral(n, n, 1.6, 426)))[..., None]
    gloss = old["S"][..., 0].mean() + .025 * (drops - drops.mean()) + .008 * even(spectral(n, n, 1.8, 427))
    cavity = np.minimum(old["S"][..., 1].mean() + .05 * (drops - drops.mean()) + .02 * (spray - spray.mean()), 1)
    Image.fromarray(codes(colour)).save(out / "Office_Drywall_A.png", optimize=True)
    Image.fromarray(codes(relief * .5 + .5 + .5 / 255)).save(out / "Office_Drywall_N.png", optimize=True)
    mask = np.stack([gloss, cavity, np.zeros_like(gloss), np.ones_like(gloss)], -1)
    Image.fromarray(codes(mask)).save(out / "Office_Drywall_S.png", optimize=True)


def enamel(common, unity, out):
    band, blur, normals = (common[k] for k in ("band", "blur", "normal_from_height"))
    n = 1024                                                    # a texel is a millimetre
    even = lambda a: (a - a.mean()) / a.std()
    for number, name in enumerate(("Prop_SteelPutty", "Prop_SteelBlack", "Prop_SteelBrown")):
        dice = np.random.default_rng(610 + number)
        old = {k: np.asarray(Image.open(unity / f"{name}_{k}.png")).astype(np.float32) / 255 for k in "AS"}
        skin, wave, cloud = even(band(n, n, 190, 420, 611 + number)), even(band(n, n, 2, 6, 621 + number)), even(band(n, n, 1, 9, 631 + number))
        touched = np.clip(even(band(n, n, 3, 14, 641 + number)) - .7, 0, 1.6) / 1.6
        lines = Image.new("L", (3 * n, 3 * n))
        draw = ImageDraw.Draw(lines)
        for _ in range(46):
            x, y, turn, long = *dice.uniform(0, n, 2), dice.normal(0, .5), dice.gamma(2.2, 16)
            tint = int(dice.uniform(60, 200))
            for dx in (-n, 0, n):
                for dy in (-n, 0, n):
                    a = (3 * (x + dx), 3 * (y + dy))
                    draw.line([a, (a[0] + 3 * long * np.cos(turn), a[1] + 3 * long * np.sin(turn))], fill=tint, width=2)
        lines = np.asarray(lines).astype(np.float32).reshape(n, 3, n, 3).mean((1, 3)) / 255
        height = .030 * skin + .10 * wave - .05 * lines
        relief = normals(blur(height, .6), 1.)
        colour = old["A"][..., :3].mean((0, 1)) * (1 + .010 * cloud - .035 * touched + .30 * lines * (1 if number else -.6))[..., None]
        gloss = old["S"].copy()
        gloss[..., 0] = old["S"][..., 0].mean() + .018 * cloud - .07 * (touched - touched.mean()) - .10 * lines
        gloss[..., 1] = old["S"][..., 1].mean()
        Image.fromarray(codes(colour)).save(out / f"{name}_A.png", optimize=True)
        Image.fromarray(codes(relief * .5 + .5 + .5 / 255)).save(out / f"{name}_N.png", optimize=True)
        Image.fromarray(codes(gloss)).save(out / f"{name}_S.png", optimize=True)


def plastics(common, unity, out):
    band, blur, normals = (common[k] for k in ("band", "blur", "normal_from_height"))
    n = 1024                                                    # a texel is a millimetre
    even = lambda a: (a - a.mean()) / a.std()
    for number, name in enumerate(("Prop_PlasticBeige", "Prop_PlasticGrey", "Prop_PlasticBlack", "Prop_PlasticWhite")):
        old = {k: np.asarray(Image.open(unity / f"{name}_{k}.png")).astype(np.float32) / 255 for k in "AS"}
        grain, wave, cloud = even(band(n, n, 260, 500, 711 + number)), even(band(n, n, 3, 9, 721 + number)), even(band(n, n, 1, 8, 731 + number))
        touched = np.clip(even(band(n, n, 4, 16, 741 + number)) - .8, 0, 1.6) / 1.6
        height = .018 * grain + .07 * wave                      # the mould's grain, and a skin that sank by hundredths of a millimetre
        relief = normals(blur(height, .6), 1.)
        colour = old["A"][..., :3].mean((0, 1)) * (1 + .008 * grain + .010 * cloud)[..., None]
        gloss = old["S"].copy()
        gloss[..., 0] = old["S"][..., 0].mean() + .014 * cloud - .012 * grain + .05 * (touched - touched.mean())
        gloss[..., 1] = old["S"][..., 1].mean()
        Image.fromarray(codes(colour)).save(out / f"{name}_A.png", optimize=True)
        Image.fromarray(codes(relief * .5 + .5 + .5 / 255)).save(out / f"{name}_N.png", optimize=True)
        Image.fromarray(codes(gloss)).save(out / f"{name}_S.png", optimize=True)


def painted(common, unity, out):
    """Sprayed enamel on a door: fine orange peel, and sheet steel that is never quite flat. The old relief was four to eight millimetres wide, like leather."""
    band, normals = common["band"], common["normal_from_height"]
    n = 1024                                                    # a texel is a millimetre
    even = lambda a: (a - a.mean()) / a.std()
    peel, sheet = even(band(n, n, 210, 420, 811)) + .45 * even(band(n, n, 110, 200, 812)), even(band(n, n, 2, 7, 813))

    def slope(height, wanted):
        """The relief whose slopes deviate by so much."""
        return height * wanted / max(normals(height * .01, 1.)[..., 0].std() / .01, 1e-9)

    relief = normals(slope(peel, .019) + slope(sheet, .006), 1.)
    Image.fromarray(codes(relief * .5 + .5 + .5 / 255)).save(out / "PaintedMetal_N.png", optimize=True)


def files(script, unity, out):
    names = definitions(script, "\ndef main():")
    cells, down2, mm = names["CELLS"], names["down2"], names["STRIP_MM"]
    atlas = {k: np.asarray(Image.open(unity / f"Prop_PaperAtlas_{k}.png")).astype(np.float32) / 255 for k in "ANS"}
    drawn = names["label_bands"]
    height = np.zeros((names["SIZE"], names["SIZE"]), np.float32)
    behind = {"A": np.array((.052, .044, .036), np.float32), "H": -1.6, "R": .2, "C": .35}
    for scheme, seed in (("A", names["SEED_A"]), ("B", names["SEED_B"])):
        dice = np.random.default_rng(seed + 90)
        layout = names["folder_layout"](seed, mm)
        count = len(layout)
        # A drawer of one year aged together, so neighbours have faded alike.
        years = np.interp(np.arange(count), np.arange(0, count + 9, 9), dice.uniform(0, 1, len(np.arange(0, count + 9, 9))))
        bare = dice.random(count) < .13

        def bands(scheme, i, x0, rng):
            labels = []
            for low, high, colour, stripe in drawn(scheme, i, x0, rng):
                if bare[i] or dice.random() < .05:
                    continue
                colour = np.array(colour, np.float32)
                fade = np.clip(.25 + .27 * years[i] + dice.uniform(-.09, .09), 0, 1)
                pale = .45 * colour.mean() + .55 * np.array((.70, .64, .50), np.float32)
                labels.append((low, high, tuple((colour * (1 - fade) + pale * fade) * dice.uniform(.80, .95)), stripe))
            return labels

        names["label_bands"] = bands
        x, y, w, h = cells["FILES_" + scheme]
        cell = names["cell_files"](w, h, seed, scheme)
        maps = {k: getattr(cell, k) for k in "AHRC"}
        maps["A"] = maps["A"] * 1
        across = lambda at: int(round(at / cell.mm))
        for i, (x0, x1, kind) in enumerate(layout):
            part = slice(across(x0), max(across(x1), across(x0) + 1))
            tint = np.array((.95, .905, .80), np.float32) * (.86 + .14 * dice.random()) * (1 - .05 * years[i])
            grey = maps["A"][:, part].mean(-1, keepdims=True)
            maps["A"][:, part] = (maps["A"][:, part] * (.72 if kind > 1 else .90) + grey * (.28 if kind > 1 else .10)) * tint
            # Hands take a folder at the middle of its edge.
            rows = (cell.h - cell.y[:, :1] - .5) * cell.mm
            hold = np.exp(-((rows - dice.uniform(105, 165)) / dice.uniform(22, 45)) ** 2) * dice.uniform(0, .20)
            maps["A"][:, part] *= (1 - hold)[..., None]
            if dice.random() < .05 and x1 - x0 > 7:
                # A sheet that was put back in a hurry.
                left = across(x1 - dice.uniform(2.6, 3.4))
                low, high = dice.uniform(8, 60), dice.uniform(120, 215)
                sheet = ((rows[:, 0] > low) & (rows[:, 0] < high)).nonzero()[0]
                wide = slice(left, left + across(dice.uniform(1.0, 1.9)))
                maps["A"][sheet[0]:sheet[-1], wide] = np.array((.66, .63, .55), np.float32) * dice.uniform(.8, 1)
                maps["H"][sheet[0]:sheet[-1], wide], maps["C"][sheet[0]:sheet[-1], wide] = .75, 1
            chance = dice.random()
            low = across(dice.uniform(1.5, 4.5) if chance < .30 else dice.uniform(4.5, 10) if chance < .42 else 0)
            if low:
                for k, a in maps.items():
                    a[low:, part] = a[:-low, part].copy()
                    a[:low, part] = behind[k]
        # A few that lean: they need a little more room at the foot than they have, and leave a dark wedge on both sides.
        i = int(dice.integers(3, 9))
        while i < count - 8:
            number = int(dice.integers(2, 6))
            a, b = across(layout[i][0]), across(layout[i + number - 1][1])
            wide, slip = b - a, across(dice.uniform(2.5, 7.0))
            if wide > 5 * slip:
                rows = np.arange(cell.h)[:, None] / cell.h          # 0 at the top
                left = dice.random() < .5
                shift = slip * (rows if left else 1 - rows)
                source = (np.arange(wide)[None] - shift) * wide / (wide - slip)
                inside = (source >= 0) & (source < wide)
                taken = np.clip(source, 0, wide - 1).astype(int)
                for k, m in maps.items():
                    block = np.take_along_axis(m[:, a:b], taken[..., None] if m.ndim == 3 else taken, 1)
                    m[:, a:b] = np.where(inside[..., None] if m.ndim == 3 else inside, block, behind[k])
            i += number + int(dice.integers(7, 19))
        atlas["A"][y:y + h, x:x + w] = down2(np.clip(maps["A"], 0, 1))
        height[y:y + h, x:x + w] = down2(maps["H"]) / (2 * cell.mm)
        gloss, cavity = down2(np.clip(maps["R"], .18, .95)), down2(maps["C"])
        atlas["S"][y // 2:(y + h) // 2, x // 2:(x + w) // 2, :2] = down2(np.stack([gloss, cavity], -1))
        down, right = np.gradient(height[y:y + h, x:x + w])
        relief = np.stack([-right * .8, down * .8, np.ones_like(right)], -1)
        relief = down2(relief / np.linalg.norm(relief, axis=-1, keepdims=True))
        atlas["N"][y // 2:(y + h) // 2, x // 2:(x + w) // 2, :3] = relief / np.linalg.norm(relief, axis=-1, keepdims=True) * .5 + .5
        names["label_bands"] = drawn
    for k, a in atlas.items():
        Image.fromarray(codes(a)).save(out / f"Prop_PaperAtlas_{k}.png", optimize=True)


def metal(common, out):
    spectral, blur = common["spectral"], common["blur"]
    n, tile = 2048, .5  # drawn at 0.24 mm a texel, stored at half that
    dice = np.random.default_rng(407)
    grooves = Image.new("L", (n, n), 0)
    pen = ImageDraw.Draw(grooves)

    def stroke(x, y, heading, length, bend, weight, width=1):
        """One scratch in metres. It wraps, so the sheet tiles."""
        steps = max(2, int(length / .003))
        turns = heading + bend * np.linspace(-.5, .5, steps)
        points = np.stack([x + np.cumsum(np.cos(turns)) * length / steps, y + np.cumsum(np.sin(turns)) * length / steps], 1) / tile * n
        low, high = np.floor(points.min(0) / n).astype(int), np.floor(points.max(0) / n).astype(int)
        for i in range(low[0], high[0] + 1):
            for j in range(low[1], high[1] + 1):
                pen.line([tuple(q) for q in points - np.array([i, j]) * n], fill=int(255 * weight), width=width)

    # Cloths leave bundles of faint near-parallel hairlines, keys and rings single deeper ones.
    for _ in range(70):
        x, y, heading = dice.uniform(0, tile), dice.uniform(0, tile), dice.uniform(0, np.pi)
        for _ in range(dice.integers(6, 18)):
            stroke(x + dice.normal(0, .006), y + dice.normal(0, .006), heading + dice.normal(0, .06), dice.uniform(.012, .05),
                   dice.normal(0, .25), dice.uniform(.12, .32))
    for _ in range(330):
        stroke(dice.uniform(0, tile), dice.uniform(0, tile), dice.uniform(0, np.pi), min(.07, dice.lognormal(-4.6, .7)),
               dice.normal(0, .35), dice.uniform(.35, 1.), 1 + int(dice.random() < .15))
    grooves = blur(np.asarray(grooves).astype(np.float32) / 255, .8)
    steep = 1.1
    across, down = (np.roll(grooves, -1, 1) - np.roll(grooves, 1, 1)) * .5, (np.roll(grooves, -1, 0) - np.roll(grooves, 1, 0)) * .5
    # A groove is a dip; v runs up against the rows.
    slope = np.stack([-across * steep, down * steep], -1)

    # A few fingertips in twos and threes, each a soft oval with a clean heart where the skin pressed the grease away.
    rows, columns = np.mgrid[0:n, 0:n].astype(np.float32) / n * tile
    grease = np.zeros((n, n), np.float32)
    for _ in range(8):
        x, y, heading = dice.uniform(0, tile), dice.uniform(0, tile), dice.uniform(0, np.pi)
        for finger in range(dice.integers(1, 4)):
            cx, cy = x + finger * .019 * np.cos(heading), y + finger * .019 * np.sin(heading) + dice.normal(0, .004)
            dx = (columns - cx + tile / 2) % tile - tile / 2
            dy = (rows - cy + tile / 2) % tile - tile / 2
            tip = heading + np.pi / 2 + dice.normal(0, .2)
            a, b = dx * np.cos(tip) + dy * np.sin(tip), -dx * np.sin(tip) + dy * np.cos(tip)
            r = np.sqrt((a / .0115) ** 2 + (b / .0075) ** 2)
            print_ = np.clip((1.3 - r) / .7, 0, 1) ** 1.5 * (.5 + .5 * np.clip(r, 0, 1)) * dice.uniform(.3, 1)
            grease = np.maximum(grease, print_)
    grain = spectral(n, n, 1.1, 408) - .5
    grease *= np.clip(1 + 4.5 * grain, .1, 1.6)
    # The cloth only spreads the rest: short smears along each wipe.
    smear = np.zeros((n, n), np.float32)
    for index, angle in enumerate((.35, 1.5, 2.6)):
        fy, fx = np.fft.fftfreq(n)[:, None] * n, np.fft.fftfreq(n)[None, :] * n
        along, side = fx * np.cos(angle) + fy * np.sin(angle), -fx * np.sin(angle) + fy * np.cos(angle)
        noise = np.fft.fft2(np.random.default_rng(411 + index).standard_normal((n, n)))
        streak = np.real(np.fft.ifft2(noise * np.exp(-(along / 9.) ** 2 - (side / 70.) ** 2) * (np.hypot(along, side) > 3)))
        smear += streak / streak.std() * np.clip(spectral(n, n, 2., 414 + index) * 2.4 - 1.1, 0, 1)
    film, tarnish = spectral(n, n, 2.1, 409, 3.) - .5, spectral(n, n, 1.7, 410, 2.) - .5

    half = lambda a: a.reshape(n // 2, 2, n // 2, 2, *a.shape[2:]).mean((1, 3))
    gloss = half(-.34 * grooves - .10 * grease - .018 * smear + .13 * film)
    tone = half(-.09 * grooves - .025 * grease + .14 * tarnish)
    slope = half(slope)
    sheet = np.concatenate([.5 + 4 * (slope - slope.mean((0, 1))), (.5 + (gloss - gloss.mean()) / .8)[..., None],
                            (.5 + (tone - tone.mean()) / .4)[..., None]], -1)
    Image.fromarray(codes(sheet + .5 / 255)).save(out / "Metal_Handled_D.png", optimize=True)


def main():
    root = HERE.parents[1]
    options = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    options.add_argument("--lookdev", type=Path, default=root / "Tools/lookdev", help="folder of the Unity texture scripts")
    options.add_argument("--out", type=Path, default=root / "Migration/Unreal/SourceArt")
    options.add_argument("--only", nargs="*", choices=("soffit", "door", "coat", "metal", "enamel", "plastics", "painted", "files"))
    options = options.parse_args()
    unity, out = root / TEXTURES, options.out / TEXTURES
    out.mkdir(parents=True, exist_ok=True)
    common = definitions(options.lookdev / "gen_common.py")
    makers = {"soffit": lambda: soffit(common, unity, out), "door": lambda: door(options.lookdev / "gen_door_wood.py", unity, out),
              "coat": lambda: coat(common, unity, out), "metal": lambda: metal(common, out),
              "enamel": lambda: enamel(common, unity, out), "plastics": lambda: plastics(common, unity, out), "painted": lambda: painted(common, unity, out),
              "files": lambda: files(options.lookdev / "structures/gen_structures_g3a2.py", unity, out)}
    for name in options.only or makers:
        makers[name]()
    for file in sorted(out.glob("*.png")):
        means = [np.round(np.asarray(Image.open(p)).reshape(-1, len(Image.open(p).getbands())).mean(0), 2)
                 for p in (file, unity / file.name) if p.exists()]
        print(f"{file.name}: {Image.open(file).size}, mean {means[0]}" + (f", Unity {means[1]}" if len(means) > 1 else ""))


if __name__ == "__main__":
    main()
