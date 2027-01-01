"""The office computer for the Unreal build only: monitor, desktop case, keyboard and mouse of about 1989, the way they were moulded.
Openings have a rim and a depth, housings meet in a gap, every key is a cap with a hollow for the finger, and the switches stand in wells.

Unity's sizes, collision, anchors, stands and heaps stay (Tools/Blender/frontrooms_kit/assets/{crt_monitor,pc_desktop,keyboard,mouse}.py).
The glass is Unity's own, because the terminal lays its picture on it. Each comes in a few forms; FrontRoomsPropForms.cpp picks one by the
place, and FrontRoomsPropUse.h yellows, wears and dusts each one differently.

Blender axes: -y is the side a person sees, z up, the origin on the desk.
"""
import math
import random

import bpy
from mathutils import Matrix, Vector

import kitlib
import unreal_shapes as s
from unreal_shapes import Body, block, hole, opening, rounded, tell
from unreal_wear import GREY_KEY, KEY, NOTE, PLAIN, TAG, TOUCHED, VENT, own, use, worn

SMOOTH_ANGLE, REFINE = 28.0, False
SLOTS = {}


def finishes():
    return tuple(worn("Prop_Plastic" + c) for c in ("Beige", "Grey", "Black", "White"))


def paper(kit, name, plane, at, size, turn, slot, lods, lv, kind, number, curl=0., out=.0002, scale=1.):
    """A label or a note on a face. It hangs by its upper edge, and the rest may have come off a little."""
    w, h = size
    nu, nv = ((3, 7), (1, 3), (1, 1))[lv]
    c, s_ = math.cos(math.radians(turn)), math.sin(math.radians(turn))
    body = Body()
    uv = body.mesh.loops.layers.uv.new("UVMap")
    rows = []
    for j in range(nv + 1):
        row = []
        for i in range(nu + 1):
            a, b = w * i / nu, h * j / nv
            off = max(0., .72 - b / h) / .72
            lift = curl * off ** 1.7 * (1. + .35 * (i / nu - .5))
            u, v = (a - w / 2.) * c - (b - h / 2.) * s_, (a - w / 2.) * s_ + (b - h / 2.) * c
            row.append((body.mesh.verts.new(plane(at[0] + u, at[1] + v, out + lift)), (a * scale, 1. - b * scale)))
        rows.append(row)
    for lower, upper in zip(rows, rows[1:]):
        for i in range(nu):
            for side in (1, -1) if curl else (1,):
                quad = [lower[i], lower[i + 1], upper[i + 1], upper[i]][::side]
                if side < 0: quad = [(body.mesh.verts.new(p.co), at_) for p, at_ in quad]
                face = body.mesh.faces.new([p for p, _ in quad])
                for loop, (_, at_) in zip(face.loops, quad): loop[uv].uv = at_
    obj = kit._new_object(name, body.mesh, slot, "keep", "xz")
    return tell(obj, lods, kind, number)


def take(kit, build, names, lowest=None):
    """Some parts of Unity's own model, with the levels that Unity gave them, in finishes that wear."""
    mine = list(kit.parts)
    build(kit)
    for part in [p for p in kit.parts if p not in mine]:
        name = part.name.split(".")[0]
        if name not in names:
            kit.parts.remove(part)
            bpy.data.objects.remove(part)
            continue
        level = part.data.attributes.get("fr_lod")
        level = next((a for a in part.data.attributes if a.domain == "FACE" and a.data_type == "INT" and a.name.startswith("fr_")), level)
        value = level.data[0].value if level and len(level.data) else 0
        if level: part.data.attributes.remove(level)
        tell(part, {0: "01", 1: "0", 2: "1"}[value], names[name] if isinstance(names, dict) else None, wear=len(part.data.polygons) < 40)
        change(part)


def change(part):
    from unreal_wear import WORN
    for k, material in enumerate(part.data.materials):
        if material.name in WORN:
            slot = worn(material.name)
            shade = bpy.data.materials.get(slot) or bpy.data.materials.new(slot)
            part.data.materials[k] = shade


# ---------------------------------------------------------------- the monitor
FACE, MIDDLE, SCREEN = -.205, .2345, .0135        # the front of the bezel, the middle of the housing, the glass above that middle


def monitor(form):
    def build(kit):
        B, G, K, P = finishes()
        for lv in (0, 1):
            lods, n = str(lv), (6, 3)[lv]
            face = s.front(FACE, 0., MIDDLE)
            sec = lambda w, h, r, dz, y: [s.front(y, 0., MIDDLE + dz)(u, v) for u, v in rounded(w, h, r, n)]
            W, H = .372, .345
            outline = lambda inset: rounded(W - 2. * inset, H - 2. * inset, .012 - inset, n)
            body = Body()
            # Bezel, the gap behind it, the front of the cover, a shoulder, and the taper round the neck of the tube.
            skin = s.bevel(face, outline, .0042, (4, 2)[lv]) + [sec(W, H, .012, 0., -.1525)]
            skin += [sec(W - .0036, H - .0036, .0102, 0., -.1525), sec(W - .0036, H - .0036, .0102, 0., -.1507)] if lv == 0 else []
            skin += [sec(W - .0022, H - .0022, .0109, 0., -.1500), sec(W - .0022, H - .0022, .0109, 0., -.0640), sec(W - .0050, H - .0050, .013, 0., -.0560)]
            skin += [sec(.353, .326, .020, -.001, -.0470), sec(.318, .292, .030, .003, .004), sec(.272, .246, .034, .009, .068), sec(.238, .209, .032, .0135, .124),
                     sec(.221, .191, .028, .0160, .158), sec(.212, .182, .024, .0165, .1660), sec(.198, .168, .018, .0165, .1690)]
            body.rings(skin, close=True)
            # The opening for the glass: a round lip, a slope down to the tube, and the black mask round it.
            glass = hole(.300, .228, .0135, n, (0., SCREEN))
            lip, steps = .0030, (3, 1)[lv]
            slope = [[face(u, v, -lip * (1. - math.cos(a))) for u, v in glass(lip * (1. - math.sin(a)))] for a in (math.pi / 2. * k / steps for k in range(steps + 1))]
            slope.append([face(u, v, -.0104) for u, v in rounded(.2844, .2144, .0122, n, (0., SCREEN))])
            body.rings(slope, inward=True)
            mask = Body().rings([slope[-1], [face(u, v, -.0118) for u, v in rounded(.2852, .2152, .0122, n, (0., SCREEN))],
                                 [face(u, v, -.0222) for u, v in rounded(.2985, .2265, .0100, n, (0., SCREEN))]], inward=True)
            mask.made(kit, "tube mask", K, lods, wear=False)
            chin = .098 - MIDDLE
            openings = [lambda d: glass(lip + d)]
            controls, power, lamp, badge = hole(.0600, .0120, .0030, 3, (-.1210, chin)), hole(.0300, .0150, .0026, 3, (.1360, chin)), hole(.0062, .0030, .0012, 2, (.1085, chin)), hole(.0560, .0105, .0012, 2, (0., chin + .003))
            if lv == 0:
                openings += [opening(kit, "control well", body, face, controls, .0042, lv, floor=K, lods=lods), opening(kit, "power well", body, face, power, .0042, lv, floor=K, lods=lods),
                             opening(kit, "power lamp", body, face, lamp, .0007, lv, edge=.0004, floor=G, lods=lods), opening(kit, "badge well", body, face, badge, .0006, lv, edge=.0003, floor=worn("Prop_SteelPutty"), lods=lods)]
            else:
                for what, name, slot in ((controls, "control well", K), (power, "power well", K), (badge, "badge well", worn("Prop_SteelPutty"))): Body().fill(what(0.), [], face, .0002).made(kit, name, slot, lods, wear=False)
            body.fill(lambda d: outline(.0042 + d), openings, face)
            body.made(kit, "housing", B, lods)
            kit.bulged_panel(.298, .226, .012, (0., -.183, .248), "Prop_ScreenCRT", segments=(16, 8)[lv], name="screen glass")
            tell(kit.parts[-1], lods)
            for k, x in enumerate((-.1355, -.1065)):
                teeth = 26 if lv == 0 else 0
                if teeth:
                    rim = [(.0113 + (.0005 if j % 2 else 0.), 2. * math.pi * j / (2 * teeth)) for j in range(2 * teeth)]
                    wheel = Body()
                    at = s.top(MIDDLE + chin, x, FACE + .0082)
                    wheel.rings([[at(r * .97 * math.cos(a), r * .97 * math.sin(a), .0040) for r, a in rim], [at(r * math.cos(a), r * math.sin(a), .0034) for r, a in rim],
                                 [at(r * math.cos(a), r * math.sin(a), -.0034) for r, a in rim], [at(r * .97 * math.cos(a), r * .97 * math.sin(a), -.0040) for r, a in rim]])
                    wheel.made(kit, "thumbwheel", G, lods, TOUCHED, wear=False)
                else: block(kit, "thumbwheel", G, face, (.0150, .0078, .0028), .0008, .0006, 1, lods, (x, chin), 0.)
            block(kit, "power button", B, face, (.0276, .0126, .0056 if lv == 0 else .0014), .0020, .0009, lv, lods, (.1360, chin), -.0042 if lv == 0 else 0., kind=TOUCHED, dish=.0006 if lv == 0 else 0.)
            if lv == 0:
                s.letters(kit, "badge words", "COLOR DISPLAY", .0052, face, K, lods, at=(0., chin + .0030), out=-.0004, spacing=1.12)
                for words, x in (("BRIGHT", -.1355), ("CONTRAST", -.1065)): s.letters(kit, "control words", words, .0027, face, G, lods, at=(x, chin - .0098), spacing=1.1)
                s.letters(kit, "control words", "POWER", .0027, face, G, lods, at=(.1360, chin - .0112), spacing=1.1)
                # Air leaves through the top and both sides: slots between ribs.
                grille(kit, s.top(MIDDLE + (H - .0022) / 2., 0., -.1070), .2850, .0520, 47, B, K, lods)
                for side in (s.right((W - .0022) / 2., -.1070, MIDDLE - .070), s.left(-(W - .0022) / 2., -.1070, MIDDLE - .070)): grille(kit, side, .0560, .0720, 9, B, K, lods)
                rear = s.back(.1690, 0., MIDDLE + .0165)
                Body().fill(rounded(.060, .032, .0015, 2, (.050, -.050)), [], rear, .0003).made(kit, "rating plate", worn("Prop_SteelPutty"), lods, wear=False)
                s.letters(kit, "rating words", "120 V~  60 Hz  1.6 A\nCAUTION: NO USER PARTS INSIDE", .0033, rear, K, lods, at=(.050, -.050), out=.0005)
                for x, y in ((-.082, -.066), (.082, -.066), (-.082, .066), (.082, .066)): Body().fill(s.circle(.0044, 14, (x, y)), [], rear, .0003).made(kit, "screw hole", K, lods, wear=False)
            else:
                Body().fill(rounded(.2850, .0520, .003, 2), [], s.top(MIDDLE + (H - .0022) / 2., 0., -.1070), .0003).made(kit, "vent", G, lods, wear=False)
            # The foot: a plate, a bowl on it, and the housing's socket that turns in the bowl.
            block(kit, "foot plate", B, s.top(0., 0., .020), (.250, .230, .0125), .050, .0040, lv, lods)
            sides = (48, 20)[lv]
            ring = lambda r, z: [s.top(z, 0., .030)(u, v) for u, v in s.circle(r, sides)]
            Body().rings([ring(.0600, .0430), ring(.0650, .0330), ring(.0790, .0225), ring(.0870, .0165), ring(.0880, .0120)]).made(kit, "foot bowl", B, lods, wear=False)
            Body().rings([ring(.0960, .0632), ring(.0945, .0560), ring(.0830, .0470), ring(.0640, .0400)]).made(kit, "foot socket", B, lods, wear=False)
            Body().rings([ring(.0800, .1750), ring(.0808, .0745), ring(.0860, .0672), ring(.0960, .0632)]).made(kit, "foot neck", B, lods, wear=False)       # it goes up into the housing
            steps = (5, 2)[lv]
            zc = MIDDLE
            # They hang down and go in under the foot: on a cabinet or in a heap there is no table for them to lie on.
            for name, r, line in (("power cable", .0033, [(.035, .166, zc - .045), (.037, .186, zc - .052), (.040, .199, zc - .085), (.041, .197, .090), (.040, .184, .036), (.036, .158, .0084), (.032, .128, .0058), (.030, .0800, .0058)]),
                                  ("video cable", .0040, [(-.035, .166, zc - .050), (-.038, .184, zc - .057), (-.042, .197, zc - .092), (-.043, .195, .085), (-.042, .181, .034), (-.038, .156, .0090), (-.034, .128, .0062), (-.032, .0800, .0062)])):
                s.cable(kit, name, K, s.curve(line, steps), r, (10, 5)[lv], lods)
            # What people stuck on, never over the glass: a terminal is read there.
            tag = {"A": (.0840, chin - .018, -1.), "B": (-.0500, chin + .0035, .8), "C": (.0700, chin + .0045, -.5)}[form]
            paper(kit, "asset tag", face, tag[:2], (.0340, .0130), tag[2], P, lods, lv, TAG, own("monitor tag " + form, 0))
            if form == "B": paper(kit, "note", face, (.1690, .0420), (.0380, .0510), -3.5, P, lods, lv, NOTE, own("monitor note", 1), .0060, .0004)
            if form == "C":
                paper(kit, "note", face, (-.1690, .0950), (.0380, .0510), 2.5, P, lods, lv, NOTE, own("monitor note", 2), .0050, .0004)
                paper(kit, "note", face, (-.1685, .0300), (.0380, .0510), -4., P, lods, lv, NOTE, own("monitor note", 3), .0085, .0004)
        finish(kit, "Kit_CRTMonitor")
    return build


def grille(kit, plane, width, height, slots, skin, dark, lods):
    """A field of slots: dark below, ribs between, a frame round it."""
    Body().fill(rounded(width, height, .002, 2), [], plane, .0002).made(kit, "vent ground", dark, lods, wear=False)
    step = (width - .004) / slots
    ribs = Body()
    # The skins look away from the plane, whichever way round it was laid out.
    o = plane(0., 0., 0.)
    right = (plane(1., 0., 0.) - o).cross(plane(0., 1., 0.) - o).dot(plane(0., 0., 1.) - o) > 0.
    skinned = lambda corners: ribs.mesh.faces.new(corners if right else corners[::-1])
    for k in range(slots + 1):
        x = -width / 2. + .002 + step * k
        w, t, h = step * .42, .0015, height - .003
        pts = [(x - w / 2., 0.), (x - w / 2. + .0003, t), (x + w / 2. - .0003, t), (x + w / 2., 0.)]
        rows = [[ribs.mesh.verts.new(plane(u, v, o)) for u, o in pts] for v in (-h / 2., h / 2.)]
        for i in range(3): skinned((rows[0][i], rows[0][i + 1], rows[1][i + 1], rows[1][i]))
    for v in (-height / 2. + .001, height / 2. - .001):
        for a, b in (((-width / 2., v - .0012), (width / 2., v + .0012)),):
            corners = [(a[0], a[1]), (b[0], a[1]), (b[0], b[1]), (a[0], b[1])]
            top_, low = [ribs.mesh.verts.new(plane(u, w_, .0016)) for u, w_ in corners], [ribs.mesh.verts.new(plane(u, w_, 0.)) for u, w_ in corners]
            skinned(top_)
            for i in range(4): skinned((top_[i], low[i], low[(i + 1) % 4], top_[(i + 1) % 4]))
    ribs.made(kit, "vent ribs", skin, lods, VENT, wear=False)


def finish(kit, base):
    data = s.dress(kit, base)
    s.fits(kit, data, .006)


# ---------------------------------------------------------------- the case
def case(form):
    def build(kit):
        import _deskgear as dg
        import pc_desktop as unity
        B, G, K, P = finishes()
        STEEL = worn("Prop_SteelPutty")
        # The back, the feet and the cord are seldom seen and good enough; the front is made anew.
        take(kit, unity.build, {n: PLAIN for n in ("foot", "rear panel", "psu plate", "fan opening", "fan hub", "fan guard ring", "fan guard spoke", "power inlet", "monitor outlet", "voltage switch",
                                                   "inlet plug", "inlet plug strain relief", "power cord", "plug body", "plug blade", "ps2 port", "parallel port", "serial A", "serial B", "VGA", "rear vent",
                                                   "LOD1 io field", "slot shut line", "game port", "audio jack", "rj45 jack")})
        zr, W, FRONT, PANEL = unity.zr, unity.W, unity.FRONT, unity.PANEL
        z0, z1 = unity.BEZEL_Z0, unity.BEZEL_Z1
        zc, H = (z0 + z1) / 2., z1 - z0
        for lv in (0, 1):
            lods, n = str(lv), (4, 2)[lv]
            face = s.front(FRONT, 0., zc)
            up = lambda z: z - zc
            outline = lambda inset: rounded(W - 2. * inset, H - 2. * inset, .0062 - inset, n)
            body = Body()
            body.rings(s.bevel(face, outline, .0030, (3, 1)[lv]) + [[s.front(unity.BEZEL_BACK, 0., zc)(u, v) for u, v in rounded(W, H, .0062, n)],
                                                                   [s.front(unity.BEZEL_BACK, 0., zc)(u, v) for u, v in rounded(W - .010, H - .008, .0040, n)], [s.front(unity.BEZEL_BACK + .0016, 0., zc)(u, v) for u, v in rounded(W - .010, H - .008, .0040, n)]])
            bay_x, big, small, upper = .095, up(zr(.088)), up(zr(.040)), up(zr(.088))
            px = -.040
            wells = []
            large, little = hole(.1492, .0424, .0010, 1, (bay_x, big)), hole(.1032, .0262, .0008, 1, (bay_x, small))
            button, reset, lock = hole(.0212, .0212, .0034, 3, (px, upper)), lambda more: s.circle(.0048 + more, 14, (px, up(zr(.061)))), lambda more: s.circle(.0086 + more, 18, (px, up(zr(.036))))
            lamps = [hole(.0078, .0032, .0006, 1, (-.0905, upper + d)) for d in (.0052, -.0052)]
            badge, groove = hole(.0500, .0112, .0010, 1, (-.1500, upper + .002)), hole(.3960, .0016, .0008, 1, (0., up(.0168)))
            slots = [hole(.1180, .0031, .0015, 2, (-.1280, up(zr(.040)) - .0155 + .0062 * k)) for k in range(6)]
            if lv == 0:
                wells += [opening(kit, "bay", body, face, large, .0150, lv, .0005, K, lods), opening(kit, "bay", body, face, little, .0110, lv, .0005, K, lods), opening(kit, "button well", body, face, button, .0050, lv, .0006, K, lods),
                          opening(kit, "button well", body, face, reset, .0040, lv, .0004, K, lods), opening(kit, "lock well", body, face, lock, .0014, lv, .0005, STEEL, lods), opening(kit, "badge well", body, face, badge, .0005, lv, .0003, STEEL, lods),
                          opening(kit, "plinth groove", body, face, groove, .0014, lv, .0003, K, lods)]
                wells += [opening(kit, "lamp", body, face, lamp, .0007, lv, .0003, G, lods) for lamp in lamps]
                wells += [opening(kit, "vent ground", body, face, slot, .0050, lv, .0005, K, lods) for slot in slots]
            else:
                for what, slot in [(large, K), (little, K), (button, K), (badge, STEEL), (groove, K)] + [(slot_, K) for slot_ in slots]: Body().fill(what(0.), [], face, .0002).made(kit, "front dark", slot, lods, wear=False)
            body.fill(lambda d: outline(.0030 + d), wells, face)
            body.made(kit, "front bezel", B, lods)
            # The drives were bought in and are of another lot of plastic.
            drives(kit, face, form, lv, lods, bay_x, big, small, B, G, K)
            block(kit, "power button", B if form != "B" else G, face, (.0196, .0196, .0066 if lv == 0 else .0016), .0030, .0011, lv, lods, (px, upper), -.0050 if lv == 0 else 0., kind=TOUCHED, dish=.0008 if lv == 0 else 0.)
            if lv == 0:
                block(kit, "reset button", B, face, (.0082, .0082, .0042), .0040, .0006, 0, lods, (px, up(zr(.061))), -.0040, kind=TOUCHED)
                barrel = Body().rings(s.bevel(face, lambda inset: s.circle(.0068 - inset, 18, (px, up(zr(.036)))), .0006, 2, .0012) + [[face(u, v, -.0014) for u, v in s.circle(.0068, 18, (px, up(zr(.036))))]])
                barrel.fill(s.circle(.0062, 18, (px, up(zr(.036)))), [], face, .0012)
                barrel.made(kit, "key lock", "Prop_Chrome", lods, wear=False)
                Body().fill(rounded(.0013, .0066, .0005, 1, (px, up(zr(.036)))), [], face, .0014).made(kit, "keyway", K, lods, wear=False)
                s.letters(kit, "front words", "POWER", .0026, face, G, lods, at=(-.0840, upper + .0052), align="LEFT")
                s.letters(kit, "front words", "DISK", .0026, face, G, lods, at=(-.0840, upper - .0052), align="LEFT")
                s.letters(kit, "badge words", "PC  286 / 12", .0052, face, K, lods, at=(-.1500, upper + .0020), out=-.0003, spacing=1.06)
            # The cover: one bent sheet with a fold at each long edge, a swage across the top, slots in its sides, screws at the back.
            hw, top_, r = W / 2. - .003, unity.H - .0005, .0040
            bend = (4, 1)[lv]
            arc = [(-hw + r - r * math.cos(math.pi / 2. * k / bend), top_ - r + r * math.sin(math.pi / 2. * k / bend)) for k in range(bend + 1)]
            line = [(-hw, .0068)] + arc + [(-x, z) for x, z in arc[::-1]] + [(hw, .0068)]
            cover = Body()
            stations = [unity.BEZEL_BACK + .0016, PANEL - .0690, PANEL - .0672, PANEL - .0628, PANEL - .0610, PANEL] if lv == 0 else [unity.BEZEL_BACK + .0016, PANEL]
            lift = {2: .0011, 3: .0011} if lv == 0 else {}
            rows = [[cover.mesh.verts.new((x, y, z + (lift.get(j, 0.) if z > top_ - .0002 else 0.))) for x, z in line] for j, y in enumerate(stations)]
            for a, b in zip(rows, rows[1:]):
                for i in range(len(line) - 1): cover.mesh.faces.new((a[i], a[i + 1], b[i + 1], b[i]))
            cover.made(kit, "steel cover", B, lods)
            for sx, plane in ((1, s.right(hw, unity.COVER_FRONT + .094, zr(.062))), (-1, s.left(-hw, unity.COVER_FRONT + .094, zr(.062)))):
                for k in range(8):
                    at = (-.056 + .016 * k) * sx
                    Body().fill(rounded(.0038, .0320, .0019, (3, 1)[lv], (at, 0.)), [], plane, .0002).made(kit, "side louvre", K, lods, VENT, wear=False)
                    if lv == 0: lip(kit, plane, (at, 0.), .0038, .0320, B, lods)
            tag = {"A": (.168, .060, 88.), "B": (-.150, .075, 2.), "C": (.120, -.070, -3.)}[form]
            paper(kit, "asset tag", s.top(unity.H - .0005, 0., -.060), tag[:2], (.0340, .0130), tag[2], P, lods, lv, TAG, own("case tag " + form, 0))
        s.fits(kit, __import__("json").loads((s.library() / "Assets/Resources/Props/Models/Kit_PCDesktop.json").read_text(encoding="utf-8")), .006)
    return build


def lip(kit, plane, at, width, height, slot, lods):
    """The pressed edge of a slot in sheet steel."""
    outer, inner = rounded(width + .0016, height + .0016, width / 2. + .0008, 3, at), rounded(width, height, width / 2., 3, at)
    Body().rings([[plane(u, v, .0005) for u, v in inner], [plane(u, v, .0001) for u, v in outer]]).made(kit, "louvre lip", slot, lods, wear=False)


def drives(kit, face, form, lv, lods, x, big, small, B, G, K):
    lot = own("drive " + form, 3)
    # 5.25 inch: a blank cover, or a drive with its slot and lever.
    if lv == 1 and form != "B":
        block(kit, "bay cover", B, face, (.1478, .0410, .0008), .0008, .0005, 1, lods, (x, big), 0., number=lot)
    elif form != "B":
        block(kit, "bay cover", B, face, (.1478, .0410, .0110), .0008, .0008, lv, lods, (x, big), -.0128, number=lot)
        Body().fill(rounded(.0240, .0038, .0018, 3, (x, big - .0135)), [], face, -.0016).made(kit, "bay notch", K, lods, wear=False)
    else:
        block(kit, "drive face", G, face, (.1478, .0410, .0124 if lv == 0 else .0010), .0008, .0008, lv, lods, (x, big), -.0120 if lv == 0 else 0., number=lot)
        Body().fill(rounded(.1340, .0036, .0008, 2, (x, big + .0015)), [], face, .0012).made(kit, "drive slot", K, lods, wear=False)
        block(kit, "drive lever", K, face, (.0300, .0110, .0040), .0015, .0010, lv, lods, (x + .0060, big + .0035), .0006, kind=TOUCHED)
        if lv == 0: Body().fill(rounded(.0056, .0026, .0005, 1, (x - .0620, big - .0130)), [], face, .0007).made(kit, "drive lamp", K, lods, wear=False)
    # 3.5 inch.
    t = .0098 if lv == 0 else .0010
    block(kit, "small drive", B, face, (.1018, .0250, t), .0006, .0006, lv, lods, (x, small), -.0092 if lv == 0 else 0., number=own("small drive " + form, 1))
    Body().fill(rounded(.0930, .0044, .0006, 1, (x, small + .0040)), [], face, .0009 if lv == 0 else .0013).made(kit, "small slot", K, lods, wear=False)
    if lv == 0:
        block(kit, "slot door", G, face, (.0916, .0032, .0004), .0004, .0002, 0, lods, (x, small + .0040), .0009)
        block(kit, "eject button", B, face, (.0118, .0062, .0026), .0006, .0006, 0, lods, (x + .0360, small - .0058), .0004, kind=TOUCHED)
        Body().fill(rounded(.0050, .0022, .0004, 1, (x - .0420, small - .0058)), [], face, .0009).made(kit, "small lamp", K, lods, wear=False)


# ---------------------------------------------------------------- the keyboard
WORDS = ("Esc", "F1", "F2", "F3", "F4", "F5", "F6", "F7", "F8", "F9", "F10", "F11", "F12", "`", "1", "2", "3", "4", "5", "6", "7", "8", "9", "0", "-", "=", "Bksp", "Tab", "Q", "W", "E", "R", "T", "Y", "U",
         "I", "O", "P", "[", "]", "\\", "Caps", "A", "S", "D", "F", "G", "H", "J", "K", "L", ";", "'", "Enter", "Shift", "Z", "X", "C", "V", "B", "N", "M", ",", ".", "/", "Shift", "Ctrl", "Alt", "", "Alt", "Ctrl",
         "Num", "/", "*", "-", "7", "8", "9", "4", "5", "6", "1", "2", "3", "+", "Ent", "0", ".",
         "Print", "Insert", "Delete", "Left", "Scroll", "Home", "End", "Down", "Pause", "PgUp", "PgDn", "Right", "Up")
# Two lots of plastic: the keys one writes with are pearl white, the others grey.
GREY_KEYS = {0, 5, 6, 7, 8, 26, 27, 41, 53, 54, 65, 66, 67, 69, 70, 71, 72, 73, 74, 84, 85} | set(range(88, 101))


def keyboard(form):
    def build(kit):
        import keyboard as unity
        B, G, K, P = finishes()
        rects = unity._key_rects()
        assert len(rects) == len(WORDS) == 101, (len(rects), len(WORDS))
        deck = lambda u, v, w=0.: Vector(unity._deck(u, v, w))
        keys = [((x0 + x1) / 2. * unity.SX - unity.PLATE_W / 2., unity.PLATE_D / 2. - (y0 + y1) / 2. * unity.SY, (x1 - x0) * unity.SX, (y1 - y0) * unity.SY, row) for x0, x1, y0, y1, row, _ in rects]
        missing = {"B": 11}.get(form)               # somebody took F11 with them
        depth = unity.D / math.cos(unity.TILT)
        for lv in (0, 1):
            lods, n = str(lv), (5, 2)[lv]
            outline = lambda inset: rounded(unity.W - 2. * inset, depth - 2. * inset, .0100 - inset, n)
            body = Body()
            low = lambda inset, z: [(lambda p: Vector((p.x, p.y, z)))(deck(u, v)) for u, v in outline(inset)]
            skin = s.bevel(deck, outline, .0035, (3, 1)[lv])
            skin.append([deck(u, v, -.0095) for u, v in outline(0.)])
            if lv == 0: skin += [[deck(u, v, -.0095) for u, v in outline(.0012)], [deck(u, v, -.0108) for u, v in outline(.0012)], [deck(u, v, -.0108) for u, v in outline(.0002)]]
            skin += [low(.0008, .0026), low(.0034, .0006)]
            body.rings(skin, close=True)
            # Wells round the groups of keys, sunk so deep that only the caps look out.
            groups = [range(0, 71), [88, 89, 90, 92, 93, 94, 96, 97, 98], [91, 95, 99, 100], range(71, 88)]
            wells = []
            for k, group in enumerate(groups):
                x0, x1 = min(keys[i][0] - keys[i][2] / 2. for i in group) - .0012, max(keys[i][0] + keys[i][2] / 2. for i in group) + .0012
                y0, y1 = min(keys[i][1] - keys[i][3] / 2. for i in group) - .0012, max(keys[i][1] + keys[i][3] / 2. for i in group) + .0012
                well = hole(x1 - x0, y1 - y0, .0016, 2, ((x0 + x1) / 2., (y0 + y1) / 2.))
                wells.append(opening(kit, "key well", body, deck, well, unity.WELL_DEPTH, lv, .0006, K, lods))
            lx = (keys[71][0] + keys[74][0]) / 2.
            ly = .0790
            window, badge = hole(.0600, .0125, .0012, 1, (lx, ly - .006)), hole(.0420, .0085, .0008, 1, (-.1880, ly - .002))
            if lv == 0: wells += [opening(kit, "lamp window", body, deck, window, .0005, lv, .0003, G, lods), opening(kit, "badge well", body, deck, badge, .0004, lv, .0003, worn("Prop_SteelPutty"), lods)]
            body.fill(lambda d: outline(.0035 + d), wells, deck)
            body.made(kit, "key case", B, lods)
            if lv == 0:
                for k, words in enumerate(("Num\nLock", "Caps\nLock", "Scroll\nLock")):
                    x = lx - .0200 + .0200 * k
                    s.letters(kit, "lamp words", words, .0022, deck, P, lods, at=(x + .0022, ly - .0060), out=-.0003, align="LEFT")
                    Body().fill(rounded(.0036, .0018, .0004, 1, (x - .0022, ly - .0060)), [], deck, -.0003).made(kit, "lamp", K, lods, wear=False)
            for i, (x, y, w, d, row) in enumerate(keys):
                if i == missing:
                    if lv == 0: block(kit, "key stem", K, deck, (.0062, .0062, .0032), .0008, .0004, 1, lods, (x, y), -unity.WELL_DEPTH)
                    continue
                cap(kit, deck, x, y, w, d, row, i, P, lods, lv, -unity.WELL_DEPTH, form)
            cord(kit, unity, form, lv, lods, K)
        finish(kit, "Kit_Keyboard")
    return build


def cap(kit, deck, x, y, w, d, row, index, slot, lods, lv, ground, form):
    """A key: wide below, a smaller top set back a little, hollow for the finger. Rows lean towards the hand as on a real board."""
    dice = random.Random(f"{form} key {index}")
    w, d = w - .0005, d - .0005
    height = .0118 + (.0009, .0007, .0003, 0., .0002, .0005)[row]
    tilt = math.radians((7., 6., 3., 0., -4., -5.)[row] + dice.gauss(0., .35))
    roll, sink = math.radians(dice.gauss(0., .5)), (.0011 if dice.random() < .03 else 0.) + dice.uniform(0., .00022)
    tw, td = w - .0042, d - .0046
    cy = .0007                                       # the top sits back

    def at(u, v, t):
        # t: 0 at the foot, 1 at the top; the top leans.
        z = ground + .0008 + (height - .0008 - sink) * t
        lean = (v - cy) * math.tan(tilt) * t + u * math.tan(roll) * t
        return deck(x + u, y + v, z + lean)

    body = Body()
    uv = body.mesh.loops.layers.uv.new("UVMap")
    n = 1 if lv == 0 else 1
    r0, r1, e = .0010, .0024, .0010
    flat = lambda ww, dd, r, c, t: [(c_[0], c_[1] + c, t) for c_ in rounded(ww, dd, r, n)]
    if lv == 0:
        rings = [flat(w, d, r0, 0., 0.), flat(tw + e * .5, td + e * .5, r1, cy, .935), flat(tw - e * .2, td - e * .2, r1, cy, .985), flat(tw - e * 1.5, td - e * 1.5, r1, cy, 1.)]
    else: rings = [[(-w / 2., -d / 2., 0.), (w / 2., -d / 2., 0.), (w / 2., d / 2., 0.), (-w / 2., d / 2., 0.)], [(-tw / 2., -td / 2. + cy, 1.), (tw / 2., -td / 2. + cy, 1.), (tw / 2., td / 2. + cy, 1.), (-tw / 2., td / 2. + cy, 1.)]]
    rows = [[(body.mesh.verts.new(at(*p)), p) for p in ring] for ring in rings]
    count = len(rows[0])

    def face(points):
        made = body.mesh.faces.new([p for p, _ in points])
        # Metres from the cap's upper left corner, as its legend is measured; Unreal turns the second one round.
        for loop, (_, (u, v, _t)) in zip(made.loops, points): loop[uv].uv = (u + w / 2., 1. - (d / 2. - v))
    for a, b in zip(rows, rows[1:]):
        for i in range(count):
            j = (i + 1) % count
            face((a[i], a[j], b[j], b[i]))
    if lv == 0:
        # A trough from front to back; the space bar is a ridge instead.
        hollow = -.00055 if w > .09 else .00062
        last = rows[-1]
        half = tw / 2. - e * .75
        columns = (-.55, 0., .55) if w < .03 else (-.8, -.4, 0., .4, .8)
        front_, rear = -td / 2. + e * .75 + cy, td / 2. - e * .75 + cy
        inner = []
        for c in columns:
            z = 1. - hollow * (1. - c * c) / (height - .0008)
            inner.append([(body.mesh.verts.new(at(*p)), p) for p in ((c * half, front_ + .0012, z), (c * half, rear - .0012, z))])
        for a, b in zip(inner, inner[1:]): face((a[0], b[0], b[1], a[1]))
        # From the rim to the trough: to the front, the back and both sides.
        low, high = [p for p in last if p[1][1] < cy], [p for p in last if p[1][1] >= cy]
        low.sort(key=lambda p: p[1][0])
        high.sort(key=lambda p: p[1][0])
        zip_up(face, low, [c[0] for c in inner], True)
        zip_up(face, high, [c[1] for c in inner], False)
        face((low[0], inner[0][0], inner[0][1], high[0]))
        face((inner[-1][0], low[-1], high[-1], inner[-1][1]))
    else: face(rows[-1])
    obj = kit._new_object("key cap", body.mesh, slot, "keep", "xz")
    tell(obj, lods, GREY_KEY if index in GREY_KEYS else KEY, (index + .5) / 128.)


def zip_up(face, outer, inner, forward):
    """Triangles between two rows of points that run the same way."""
    a = b = 0
    while a < len(outer) - 1 or b < len(inner) - 1:
        go = b == len(inner) - 1 or (a < len(outer) - 1 and outer[a + 1][1][0] <= inner[b + 1][1][0])
        tri = (outer[a], outer[a + 1], inner[b]) if go else (outer[a], inner[b + 1], inner[b])
        face(tri if forward else tri[::-1])
        if go: a += 1
        else: b += 1


def cord(kit, unity, form, lv, lods, K):
    """Out of the back: plain, or coiled as the older boards had it. It ends where Unity's ends."""
    if form == "B":
        base = s.curve([(.060, .0945, .0140), (.061, .1040, .0120), (.066, .1180, .0075), (.082, .1420, .0062), (.108, .1600, .0062), (.140, .1690, .0062), (.170, .1740, .0062)], (24, 6)[lv])
        turns, r = 24., .0042
        points = []
        for i, p in enumerate(base):
            t = i / (len(base) - 1)
            ahead = (base[min(i + 1, len(base) - 1)] - base[max(0, i - 1)]).normalized()
            side = ahead.cross(Vector((0., 0., 1.))).normalized()
            k = min(1., max(0., (t - .10) / .06)) * min(1., max(0., (.94 - t) / .05))
            a = 2. * math.pi * turns * t
            points.append(p + (side * math.cos(a) + Vector((0., 0., 1.)) * math.sin(a)) * r * k)
        s.cable(kit, "keyboard cable", K, points, .0017, (6, 4)[lv], lods)
        end = points[-1]
    else:
        points = s.curve([(.0600, .0940, .0135), (.0605, .1040, .0120), (.0620, .1150, .0060), (.0660, .1300, .0026), (.0780, .1500, .0025), (.0980, .1640, .0025), (.1230, .1690, .0025), (.1430, .1700, .0055)], (5, 2)[lv])
        s.cable(kit, "keyboard cable", K, points, .0024, (8, 4)[lv], lods)
        end = points[-1]
    s.cable(kit, "strain relief", K, [Vector((.0600, .0935, .0138)), Vector((.0603, .0990, .0131)), Vector((.0606, .1040, .0122))], lambda t: .0040 - .0012 * t, (10, 5)[lv], lods)
    s.cable(kit, "plug", K, [end, end + Vector((.0030, .0002, .0004)), end + Vector((.0032, .0002, .0004)), end + Vector((.0190, .0008, .0008))], lambda t: .0030 if t < .4 else .0056, (14, 6)[lv], lods)


# ---------------------------------------------------------------- the mouse
def mouse(form):
    def build(kit):
        import mouse as unity
        B, G, K, P = finishes()
        lods = "0"
        turn, place = math.radians(unity.MOUSE_YAW), unity.MOUSE_POS
        pad_t = unity.PAD_T
        # The pad: foam with a cloth on it. One corner has curled up over the years.
        curl = {"A": (1, -1, .0058), "B": (-1, 1, .0075)}[form]

        def cloth(u, v, w=0.):
            d = max(0., 1. - (abs(u - curl[0] * unity.PAD_W / 2.) + abs(v - curl[1] * unity.PAD_D / 2.)) / .075)
            return Vector((u, v, w + curl[2] * d ** 1.6))
        pad = Body()
        outline = lambda inset: rounded(unity.PAD_W - 2. * inset, unity.PAD_D - 2. * inset, .0140 - inset, 6)
        rings = [[cloth(u, v, pad_t - .0005 + .0005 * math.sin(a)) for u, v in outline(.0005 * (1. - math.cos(a)))] for a in (math.pi / 2., math.pi / 4., 0.)]
        rings.append([cloth(u, v, .0002) for u, v in outline(0.)])
        pad.rings(rings)
        # A grid on top, so that it can bend.
        inner = outline(.0005)
        nu, nv = 12, 10
        for i in range(nu):
            for j in range(nv):
                pass
        pad.fill(inner, [], lambda u, v, w=0.: Vector((u, v, w)), pad_t)
        import bmesh
        bmesh.ops.remove_doubles(pad.mesh, verts=pad.mesh.verts[:], dist=1e-6)
        for k in range(1, 9):
            # Cut across the corner that bends, then bend it.
            reach = .075 * k / 9.
            normal = Vector((curl[0], curl[1], 0.)).normalized()
            corner = Vector((curl[0] * unity.PAD_W / 2., curl[1] * unity.PAD_D / 2., 0.)) - normal * (reach / math.sqrt(2.))
            bmesh.ops.bisect_plane(pad.mesh, geom=pad.mesh.verts[:] + pad.mesh.edges[:] + pad.mesh.faces[:], dist=1e-6, plane_co=corner, plane_no=normal)
        for v in pad.mesh.verts:
            if v.co.z > pad_t - .0001 and abs(v.co.z - pad_t) < 1e-5:
                v.co = cloth(v.co.x, v.co.y, pad_t)
        bmesh.ops.triangulate(pad.mesh, faces=[f for f in pad.mesh.faces if len(f.verts) > 4])
        tell(kit._new_object("mouse pad", pad.mesh, unity.CLOTH, "metres", "xz"), lods, wear=False)

        # The shell: Unity's bar of soap with a finer skin, and real gaps round the buttons.
        import bmesh as bm_
        shell = bm_.new()
        sides, profile = 56, [(.945, 0.), (.972, .05), (.986, .16), (.995, .33), (.985, .46), (.955, .60), (.905, .72), (.83, .82), (.72, .90), (.56, .955), (.36, .985), (.16, .998), (0., 1.)]

        def skin(r, a, h):
            cx, cy = unity._squircle(a, .56)
            yn = r * cy
            return Vector((r * cx * unity._half_width(yn), r * cy * unity.HALF_L, pad_t + h * unity.SHELL_H * unity._height(yn)))
        rows = [[shell.verts.new(skin(r, 2. * math.pi * k / sides, h)) for k in range(sides)] for r, h in profile[:-1]]
        pole = shell.verts.new(skin(0., 0., 1.))
        for a, b in zip(rows, rows[1:]):
            for i in range(sides): shell.faces.new((a[i], a[(i + 1) % sides], b[(i + 1) % sides], b[i]))
        for i in range(sides): shell.faces.new((rows[-1][i], rows[-1][(i + 1) % sides], pole))
        geom = lambda: shell.verts[:] + shell.edges[:] + shell.faces[:]
        cut, half = unity.SPLIT_Y, .00042
        for co, no in (((0., cut - half, 0.), (0., 1., 0.)), ((0., cut + half, 0.), (0., 1., 0.)), ((-half, 0., 0.), (1., 0., 0.)), ((half, 0., 0.), (1., 0., 0.)), ((0., 0., pad_t + .0102), (0., 0., 1.)), ((0., 0., pad_t + .0110), (0., 0., 1.))):
            bm_.ops.bisect_plane(shell, geom=geom(), dist=1e-7, plane_co=co, plane_no=no)
        shell.faces.ensure_lookup_table()
        sunk = []
        for f in shell.faces:
            c = f.calc_center_median()
            across = abs(c.y - cut) < half and c.z > pad_t + .0102
            along = abs(c.x) < half and c.y > cut - half and c.z > pad_t + .0102
            round_ = pad_t + .0102 < c.z < pad_t + .0110 and c.y > cut - half
            if across or along or round_: sunk.append(f)
        made = bm_.ops.extrude_face_region(shell, geom=sunk)
        shell.normal_update()
        moved = [v for v in made["geom"] if isinstance(v, bm_.types.BMVert)]
        for v in moved: v.co -= v.normal * .0011
        bm_.ops.delete(shell, geom=sunk, context="FACES")
        spin = Matrix.Translation((place[0], place[1], 0.)) @ Matrix.Rotation(turn, 4, "Z")
        shell.transform(spin)
        bm_.ops.recalc_face_normals(shell, faces=shell.faces)
        tell(kit._new_object("mouse shell", shell, B, "metres", "xz"), lods, TOUCHED, wear=False)
        to_pad = lambda p: spin @ Vector(p)
        nose = pad_t + .0085
        line = [to_pad(p) for p in ((0., unity.HALF_L - .004, nose), (0., unity.HALF_L + .005, nose - .0007), (.0004, unity.HALF_L + .0115, nose - .0040), (.001, unity.HALF_L + .018, pad_t + .0024))]
        r = .0018
        line += [Vector(p) for p in ((.0330, .0860, pad_t + r), (.0334, .0935, pad_t + r - .0006), (.0310, .1030, r + .0003), (.0190, .1220, r), (-.0010, .1380, .0042), (-.0100, .1460, .0060))]
        s.cable(kit, "mouse cable", K, s.curve(line, 5), r, 8, lods)
        s.cable(kit, "strain relief", K, [line[0], (line[0] + line[1]) / 2., line[1]], lambda t: .0031 - .0009 * t, 10, lods)
        plug(kit, line[-1], line[-2], K, lods)
        finish(kit, "Kit_Mouse")
    return build


def plug(kit, end, before, slot, lods):
    """A nine-pin plug that lies on the desk: a hood with a grip, two thumbscrews and the metal shell."""
    ahead = Vector((end.x - before.x, end.y - before.y, 0.)).normalized()
    side = Vector((-ahead.y, ahead.x, 0.))
    base = Vector((end.x, end.y, .0064))
    plane = lambda u, v, w=0.: base + side * u + Vector((0., 0., v)) + ahead * w
    sec = lambda w, h, r, out: [plane(u, v, out) for u, v in rounded(w, h, r, 3)]
    body = Body().rings([sec(.0290, .0108, .0016, .0236), sec(.0310, .0122, .0018, .0228), sec(.0310, .0122, .0018, .0130), sec(.0170, .0108, .0030, .0030), sec(.0130, .0090, .0030, .0)])
    body.fill(rounded(.0290, .0108, .0016, 3), [], plane, .0236)
    body.made(kit, "plug hood", slot, lods, wear=False)
    Body().rings([sec(.0166, .0074, .0016, .0290), sec(.0172, .0080, .0016, .0236)]).fill(rounded(.0166, .0074, .0016, 3), [], plane, .0290).made(kit, "plug shell", "Prop_Chrome", lods, wear=False)
    for x in (-.0118, .0118): s.cable(kit, "thumbscrew", slot, [plane(x, 0., -.0010), plane(x, 0., .0080), plane(x, 0., .0270)], .0024, 10, lods)


# ---------------------------------------------------------------- forms
FORMS = {"Kit_CRTMonitor": (monitor, "ABC", ("Prop_PlasticBeige_Worn", "Prop_PlasticBlack_Worn", "Prop_ScreenCRT", "Prop_PlasticGrey_Worn")),
         "Kit_PCDesktop": (case, "ABC", ("Prop_PlasticBlack_Worn", "Prop_SteelPutty_Worn", "Prop_PlasticBeige_Worn")),
         "Kit_Keyboard": (keyboard, "AB", ("Prop_PlasticWhite_Worn", "Prop_PlasticBeige_Worn", "Prop_PlasticGrey_Worn", "Prop_PlasticBlack_Worn")),
         "Kit_Mouse": (mouse, "AB", ("Prop_FabricChair", "Prop_PlasticBeige_Worn", "Prop_PlasticBlack_Worn"))}
for _kit, (_make, _forms, _slots) in FORMS.items():
    for _form in _forms:
        _name = _kit if _form == "A" else f"{_kit}__{_form}"
        # The lamps of a keyboard are not drawn from afar.
        SLOTS[_name] = (_slots,) if _kit == "Kit_Mouse" else (_slots, tuple(slot for slot in _slots if _kit != "Kit_Keyboard" or "Grey" not in slot))

        def _build(kit, make=_make, form=_form):
            finishes()
            use(kit)
            make(form)(kit)
        globals()["build" + _name[3:]] = _build
