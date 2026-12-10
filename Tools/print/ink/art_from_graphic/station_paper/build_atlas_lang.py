#!/usr/bin/python3
"""FrontRooms station paper: Prop_StationPaper atlas + the STAIR KEY plate (平面视觉, 2026-10-30, BS7).
Cells and sizes come from Tools/Blender/frontrooms_kit/assets/_station_common.py and the kits; strings from
research/station/01_research.md §6. Each cell is drawn at its physical size, then stretched into its square atlas cell,
because the kits map the whole cell onto the quad. Paper is white here: Prop_StationPaper's _BaseColor tints it to #DCD8CC.
Usage: build_atlas.py <out dir> [lang] [fit log]
Languages (Red 11-03, 叙事设计 chat: world text follows the language; research/narrative/95 §5.3 words, WORLD_TYPE.md faces):
the same cells, rules, hands and slots; only the words change (words95.py reads 95 §5.3 and the tables). A word too long for its
place is set in the condensed cut, then narrower (to 85 %), then smaller: never cut. lang=en is byte-identical to the English atlas.
zh-Hans (11-10, the faces Red let us download): heads 黑体 Noto Sans SC 700 (R1/R3), typed lines 仿宋 Zhuque Fangsong on a
typewriter's full-width grid (R2: one cell a character, digits and initials too; its stem laid on to Courier Prime's, the ribbon's
spread), the visitors' and key columns in Long Cang (R4, the same blue ballpoint line as Rock Salt's); CJK em = cap / 0.70, no
tracking (WORLD_TYPE.md §2-3).
ru, zh-Hant, ja, ko (12-09, Red: the art still to draw per language starts). Every stem and pen is measured (measure_faces.py) and
laid on at 8x; README.md has the numbers. Run isolated, python -I -B, because faces of fonts_world are opened:
  ru       heads PT Sans Bold, Narrow Bold when a word is long (R1/R3). Typed: PT Mono with its plain zero (make_face_cuts.py) at the
           English cap, its stem (0.119 cap) laid on to Courier Prime's (0.126), the date's field left in PT Mono's own cells (R2).
           Hand: Caveat 400, whose pen is Rock Salt's, with the same ballpoint stroke laid on (R4).
  zh-Hant  heads 黑體 Noto Sans TC Bold. Typed: 明體 Noto Serif TC on the lead-type typewriter's grid as zh-Hans, its stem (0.068 em) laid
           on to Courier Prime's. Hand: LXGW WenKai Mono TC Light for the characters, its pen laid on to the ballpoint line; its Latin
           and figures are a monospaced machine's (slashed zero), so the initials, times and numbers are written in Caveat.
  ja, ko   heads Noto Sans JP / KR Bold. Typed: 明朝 / 명조 Noto Serif JP / KR as a word processor prints it: kana, kanji and Hangul one
           cell, the one-byte characters (figures, initials, the period, the space) half a cell in the face's own half-width forms
           (make_face_cuts.py), so two spaces are one empty cell and nothing the tables write goes; stems laid on to Courier Prime's.
           Hands (final 12-09; interim before in LXGW WenKai Mono TC and Noto Sans KR): Yomogi and Nanum Pen Script, each writing its
           own initials and figures (one writer's hand a line), their pens laid on to the ballpoint line. Yomogi's period is closed up
           from its half-width cell (HAND_CLOSE); Nanum Pen Script draws its Hangul small and high in its em, so it is drawn larger
           (HAND_EM: its Hangul stand as Yomogi's kana and kanji) and set down onto its baseline (HAND_DROP); Korean word spaces are
           half an em (HAND_SPACE, WORLD_TYPE §3).
  All four: the ditto mark at the size and place of the English one; no English key plate is written (the languages' plates are
  plate_lang.py's).
RT7 (12-09, all ten languages, English included): the tent card points behind the desk (tent_card(): the tables' row TENT, its head
and instruction, a constructed arrow, WORLD_TYPE §3's fitting; README "RT7"), and the zh-Hans hand takes the 12-09 ballpoint line.
The optional third argument names a file for the fit log (every word, the face it took, its width and its room)."""
import hashlib, itertools, json, math, os, site, sys
if sys.flags.isolated: sys.path.append(site.getusersitepackages())   # -I drops the user site, where Pillow lives
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from words95 import words, TENT
from PIL import Image, ImageDraw, ImageFont

ROOT = "/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D"
F = ROOT + "/Assets/Fonts/Period1990/"
HB, HR, HC = F + "TeXGyre/texgyreheros-bold.otf", F + "TeXGyre/texgyreheros-regular.otf", F + "TeXGyre/texgyreheroscn-bold.otf"
TYPED = F + "CourierPrime/CourierPrime-Regular.ttf"
HAND = os.path.expanduser("~/Library/Fonts/RockSalt.ttf")
FW = os.path.expanduser("~/FrontRoomsVisualWork/iconography/fonts_world/")
SRC = os.path.expanduser("~/FrontRoomsInteractionWork/settings/localization/fonts/src/")
LIB = os.path.expanduser("~/Library/Fonts/")
HERE = os.path.dirname(os.path.abspath(__file__))
FACES = os.path.expanduser("~/FrontRoomsVisualWork/iconography/station_paper_lang/faces/")   # make_face_cuts.py's cuts and kerning: never in the repository
CJK = {"zh-Hans", "zh-Hant", "ja", "ko"}
HALF = {"ja", "ko"}                      # typed on a word processor: a one-byte character takes half a cell
NEW = {"ru", "zh-Hant", "ja", "ko"}      # the languages of 12-09: measured faces, drawn at 8x
K, RULE, BLUE, PAPER = (26, 26, 26), (120, 120, 118), (31, 42, 92), (255, 255, 255)
PX = 12                                    # px per mm while drawing
CELL, N = 1024, 4


LANG = sys.argv[2] if len(sys.argv) > 2 else "en"
W = words(LANG) if LANG != "en" else {}
if LANG == "zh-Hans":   # the roles' faces for zh-Hans; a path may carry "#<wght>" for the variable Noto Sans SC
    SC = os.path.expanduser("~/Library/Fonts/NotoSansSC-VariableFont_wght.ttf")
    HB = HC = SC + "#700"; HR = SC + "#400"
    TYPED = FW + "zhuque/x/ZhuqueFangsong-Regular.ttf"
    HAND = FW + "longcang/LongCang-Regular.ttf"
# 12-09. Each face with its measure from measure_faces.py: STEM the typed face's upright stem, PEN the hand's pen (the median width of
# its strokes), as a fraction of the cap (a Latin or Cyrillic face) or of the em (a CJK face).
# The hand: HAND writes the kanji, kana and Hangul, HAND_ABC the Latin initials, the Cyrillic and the figures (None: HAND writes them
# too). INTERIM, while a language waits for its hand, is (the final face, why the stand-in is not it); None once HAND is final.
STEM = PEN = 0.0; TYPED_HALF = HAND_ABC = INTERIM = None
HAND_EM = 1.0             # the hand face drawn at this x the line's em (cap / 0.70): 1 but for a face that draws its script small in its em
HAND_DROP = 0.0           # the hand face set down by this x its own em: a face whose figures and capitals stand above its baseline
HAND_SPACE = None         # a word space of the hand in the line's em (ko: 0.5, WORLD_TYPE §3); None: the face's own space
HAND_CLOSE = ""           # characters a face sets in a wider cell than a hand writes them: each closed up to its ink, its left bearing either side
COURIER_STEM = 0.126      # Courier Prime Regular's stem / cap: what every typed stem is laid on to (11-10; measured again 0.1264)
BALLPOINT = 0.0723        # Rock Salt's pen / cap, measured as PEN is; the English hand draws it with a 1 px stroke laid on (2 / PX mm)
LONGCANG_PEN = 0.0448     # Long Cang's pen / em, measured as PEN is (measure_faces.py): the zh-Hans hand, laid on to BALLPOINT since RT7
CAVEAT, PEN_ABC = FW + "caveat/Caveat[wght].ttf#400", 0.0758
if LANG == "ru":
    HB, HR, HC = FW + "ptsans/PT_Sans-Web-Bold.ttf", FW + "ptsans/PT_Sans-Web-Regular.ttf", FW + "ptsans/PT_Sans-Narrow-Web-Bold.ttf"
    TYPED, STEM = FACES + "TypedCyrillic-PlainZero.ttf", 0.1190        # PT Mono, its plain zero (make_face_cuts.py)
    HAND, PEN, HAND_ABC, INTERIM = CAVEAT, PEN_ABC, CAVEAT, None
if LANG == "zh-Hant":
    HB = HC = SRC + "NotoSansTC-Bold.otf"; HR = SRC + "NotoSansTC-Regular.otf"
    TYPED, STEM = SRC + "NotoSerifTC-Regular.otf", 0.0683
    HAND, PEN, HAND_ABC, INTERIM = LIB + "LXGWWenKaiMonoTC-Light.ttf", 0.0450, CAVEAT, None
if LANG == "ja":
    HB = HC = SRC + "NotoSansJP-Bold.otf"; HR = SRC + "NotoSansJP-Regular.otf"
    TYPED, STEM, TYPED_HALF = SRC + "NotoSerifJP-Regular.otf", 0.0667, FACES + "NotoSerifJP-Regular-Halfwidth.otf"
    HAND, PEN, HAND_ABC, INTERIM = FW + "yomogi/Yomogi-Regular.ttf", 0.0417, None, None   # Yomogi writes its own initials and figures (12-09)
    HAND_CLOSE = "."                       # its period stands in a half-width cell (T. R.); a hand writes the dot after its letter
if LANG == "ko":
    HB = HC = SRC + "NotoSansKR-Bold.otf"; HR = SRC + "NotoSansKR-Regular.otf"
    TYPED, STEM, TYPED_HALF = SRC + "NotoSerifKR-Regular.otf", 0.0700, FACES + "NotoSerifKR-Regular-Halfwidth.otf"
    HAND, PEN, HAND_ABC, INTERIM = FW + "nanumpen/NanumPenScript-Regular.ttf", 0.0617, None, None   # Nanum Pen Script writes its own initials and figures (12-09)
    HAND_EM, HAND_DROP, HAND_SPACE = 1.38, 0.124, 0.5   # its Hangul stand 0.614 of its em: drawn at 1.38 x the line's em they stand 0.85, as Yomogi's
    #   kana and kanji (the middle of the other hands: Long Cang 0.77, LXGW WenKai 0.89); its figures and capitals stand 0.124 em over its
    #   baseline: set down onto it; a Korean word space is half an em (WORLD_TYPE §3)
for cut in (TYPED, TYPED_HALF):           # the cuts in faces/ are built from the faces on disk, once
    if LANG in NEW and cut and cut.startswith(FACES) and not os.path.exists(cut):
        sys.exit(os.path.basename(cut) + " is not in faces/: run /usr/local/bin/python3 -I -B make_face_cuts.py first")
Q = 8 if LANG in NEW else 4               # the scale a laid-on run is drawn at before it is brought down to PX
LOG = []                                  # the fit log: (place, word, face, cap mm, natural mm, room mm, set width)


def note(s, path, cap, w, maxw, sx=1.0, what="fit"):
    LOG.append((what, s, os.path.basename(path), cap, w, maxw, sx))


def font(path, cap):
    if LANG in CJK:   # CJK em = the Latin cap / 0.70
        path, _, wght = path.partition("#")
        f = ImageFont.truetype(path, max(1, round(cap / 0.70 * PX)))
        if wght: f.set_variation_by_axes([float(wght)])
        return f
    return abc_font(path, cap)


def abc_font(path, cap):
    """A Latin or Cyrillic face with its H (the whole glyph) cap mm high; "#<wght>" picks the weight of the variable Caveat."""
    path, _, wght = path.partition("#")   # no path of the earlier languages carries one
    probe = ImageFont.truetype(path, 1000)
    if wght: probe.set_variation_by_axes([float(wght)])
    b = probe.getbbox("H")
    f = ImageFont.truetype(path, round(cap * PX * 1000 / (b[3] - b[1])))
    if wght: f.set_variation_by_axes([float(wght)])
    return f


def grow_mm(path, cap):
    """Stem laid on as a stroke (mm), CJK only. Typed: Zhuque's stem (0.056 em) up to Courier Prime Regular's (0.126 cap),
    the ribbon's spread. Hand: Long Cang's pen up to Rock Salt's line at that cap plus its 1 px ballpoint stroke. Since RT7 (the line
    holder's call of 12-09) that line is BALLPOINT (0.072 cap) and Long Cang's pen LONGCANG_PEN (0.0448 em), both measured over the
    strokes as the 12-09 hands' are, so the two Chinese hands weigh the same (11-10: 0.087 cap from Rock Salt's l alone, 0.043 em).
    12-09 languages: the typed target from the face's own measure (STEM; ru on its cap); their hands are Page.pen's."""
    em = cap / 0.70
    if LANG in NEW:
        if path in (TYPED, TYPED_HALF): return max(0.0, COURIER_STEM * cap - STEM * (cap if LANG == "ru" else em))
        return 0.0
    if path == TYPED: return 0.126 * cap - 0.056 * em
    if path == HAND: return BALLPOINT * cap + 2 / PX - LONGCANG_PEN * em
    return 0.0


def grid(s):
    """A typed CJK line on the typewriter's grid: a word space next to a hanzi goes, a double space is one empty cell."""
    out, i = [], 0
    while i < len(s):
        if s[i] == " ":
            j = i
            while j < len(s) and s[j] == " ": j += 1
            n = j - i; prev = s[i - 1] if i else ""; nxt = s[j] if j < len(s) else ""
            cjk = lambda c: c and ord(c) > 0x2E7F
            if i == 0: out += [" "] * n
            elif n >= 2: out.append(" ")
            elif not (cjk(prev) or cjk(nxt)): out.append(" ")
            i = j
        else:
            out.append(s[i]); i += 1
    return out


def cells(s):
    """A typed ja or ko line on the word processor's grid, as (character, cells wide): a kana, kanji or Hangul one cell, a one-byte
    character (a figure, an initial, the period, the space) half a cell. Nothing goes: two spaces are one empty cell."""
    return [(c, 1.0 if ord(c) > 0x2E7F else 0.5) for c in s]


def tr(s):
    """The word in LANG: 95 §5.3 and the tables; TOUR 2 follows TOUR 1 with its number changed."""
    if LANG == "en": return s
    if s in W: return W[s]
    if s == "TOUR 2 COMPLETE  ALL SECURE": return W["TOUR 1 COMPLETE  ALL SECURE"].replace("1", "2", 1)
    raise KeyError((LANG, s))


class Page:
    def __init__(self, w, h):
        self.im = Image.new("RGB", (round(w * PX), round(h * PX)), PAPER)
        self.d = ImageDraw.Draw(self.im)
        self.w, self.h = w, h

    def fit(self, s, x, y, paths, cap, maxw, fill=K, track=0.0, align="l", stroke=0):
        """text() in the first face that fits maxw mm; else the last face set narrower (to 85 %), else smaller."""
        if LANG in CJK:
            w = self.cjk_width(s, paths[0], cap)
            if w <= maxw: note(s, paths[0], cap, w, maxw); return self.cjk(s, x, y, paths[0], cap, fill, align)
            if w * 0.85 <= maxw: note(s, paths[0], cap, w, maxw, maxw / w); return self.cjk(s, x, y, paths[0], cap, fill, align, sx=maxw / w)
            return self.fit(s, x, y, paths, cap * 0.95, maxw, fill, track, align, stroke)
        for path in paths:
            f = font(path, cap)
            w = (sum(f.getlength(c) + track * PX for c in s) - track * PX if track else f.getlength(s)) / PX
            if w <= maxw: note(s, path, cap, w, maxw); return self.text(s, x, y, path, cap, fill, track, align, stroke)
        sx = maxw / w
        if sx >= 0.85:
            note(s, paths[-1], cap, w, maxw, sx)
            lay = Page(w + 2, cap * 3); lay.im = Image.new("L", lay.im.size, 0); lay.d = ImageDraw.Draw(lay.im)
            lay.text(s, 1, cap * 2, paths[-1], cap, 255, track, "l", stroke)
            im = lay.im.resize((max(1, round(lay.im.width * sx)), lay.im.height), Image.LANCZOS)
            px = x * PX - (im.width if align == "r" else im.width / 2 if align == "c" else 0) - PX * sx
            self.im.paste(Image.new("RGB", im.size, fill if isinstance(fill, tuple) else (fill, fill, fill)), (round(px), round((y - cap * 2) * PX)), im)
            return
        return self.fit(s, x, y, paths, cap * 0.95, maxw, fill, track, align, stroke)

    def cjk_width(self, s, path, cap):
        if path == TYPED and LANG in HALF: return sum(k for _, k in cells(s)) * cap / 0.70
        if path == TYPED: return len(grid(s)) * cap / 0.70
        return font(path, cap).getlength(s) / PX + grow_mm(path, cap)

    def cjk(self, s, x, y, path, cap, fill=K, align="l", sx=1.0):
        """CJK text, drawn at 4x so the laid-on stem keeps its fraction of a pixel; typed lines one em cell a character,
        a half-width glyph centred in its cell; sx narrows the run (长体, never under 0.85).
        12-09: drawn at Q (8x); ja and ko typed lines on the word processor's grid (cells())."""
        q = Q
        em = cap / 0.70 * PX * q
        f = font(path, cap * q)
        st = max(0, round(grow_mm(path, cap) / 2 * PX * q))
        run = cells(s) if path == TYPED and LANG in HALF else None      # ja, ko: the word processor's grid
        grd = grid(s) if path == TYPED and not run else None            # zh: the typewriter's
        w = sum(k for _, k in run) * em if run else len(grd) * em if grd else f.getlength(s)
        asc, desc = f.getmetrics()
        pad = 2 * st + 8
        m = Image.new("L", (int(w) + 2 * pad, asc + desc + 2 * pad), 0)
        d = ImageDraw.Draw(m)
        if run:
            fh, at = font(TYPED_HALF, cap * q), 0.0
            for c, k in run:
                if c != " ": d.text((pad + at * em + k * em / 2, pad + asc), c, font=f if k == 1.0 else fh, fill=255, anchor="ms", stroke_width=st, stroke_fill=255)
                at += k
        elif grd:
            for i, c in enumerate(grd):
                if c != " ": d.text((pad + i * em + em / 2, pad + asc), c, font=f, fill=255, anchor="ms", stroke_width=st, stroke_fill=255)
        else:
            d.text((pad, pad + asc), s, font=f, fill=255, anchor="ls", stroke_width=st, stroke_fill=255)
        m = m.resize((max(1, round(m.width * sx / q)), max(1, round(m.height / q))), Image.LANCZOS)
        ww = w * sx / q
        px = x * PX - (ww if align == "r" else ww / 2 if align == "c" else 0) - pad * sx / q
        self.im.paste(Image.new("RGB", m.size, fill if isinstance(fill, tuple) else (fill, fill, fill)), (round(px), round(y * PX - (pad + asc) / q)), m)

    def text(self, s, x, y, path, cap, fill=K, track=0.0, align="l", stroke=0):
        """x, y in mm; y is the baseline."""
        if LANG in CJK: return self.cjk(s, x, y, path, cap, fill, align)
        if LANG == "ru" and path == TYPED: return self.laid(s, x, y, path, cap, fill, align)
        f = font(path, cap)
        w = sum(f.getlength(c) + track * PX for c in s) - track * PX if track else f.getlength(s)
        px = x * PX - (w if align == "r" else w / 2 if align == "c" else 0)
        if track:
            for c in s:
                self.d.text((px, y * PX), c, font=f, fill=fill, anchor="ls")
                px += f.getlength(c) + track * PX
        else:
            self.d.text((px, y * PX), s, font=f, fill=fill, anchor="ls", stroke_width=stroke, stroke_fill=fill)

    def laid(self, s, x, y, path, cap, fill=K, align="l"):
        """ru: a typed run with its stem laid on (grow_mm), drawn at Q so the stroke keeps its fraction of a pixel."""
        q = Q
        f = font(path, cap * q)
        st = max(0, round(grow_mm(path, cap) / 2 * PX * q))
        w = f.getlength(s)
        asc, desc = f.getmetrics()
        pad = q * ((st + int(0.3 * f.size)) // q + 3)
        m = Image.new("L", (q * (int(w) // q + 1) + 2 * pad, q * ((asc + desc) // q + 1) + 2 * pad), 0)
        ImageDraw.Draw(m).text((pad, pad + asc), s, font=f, fill=255, anchor="ls", stroke_width=st, stroke_fill=255)
        m = m.resize((m.width // q, m.height // q), Image.LANCZOS)
        ww = w / q
        px = x * PX - (ww if align == "r" else ww / 2 if align == "c" else 0) - pad / q
        self.im.paste(Image.new(self.im.mode, m.size, fill), (round(px), round(y * PX - (pad + asc) / q)), m)

    def width(self, s, path, cap, track=0.0):
        """What fit() measures: the run's width in mm, with the slot's tracking where the script takes one."""
        if LANG in CJK: return self.cjk_width(s, path, cap)
        f = font(path, cap)
        return (sum(f.getlength(c) + track * PX for c in s) - track * PX if track else f.getlength(s)) / PX

    def pen(self, s, x, y, cap, fill=BLUE, draw=True, scale=1.0, lift=0.0):
        """The 12-09 hands, one ballpoint for every run: BALLPOINT * cap + 2 / PX mm, Rock Salt's line with the stroke the English hand
        lays on. A run takes its own face and what its pen lacks: hanzi, kana and Hangul in HAND at em = cap / 0.70; Latin and Cyrillic
        in HAND_ABC with its H cap high; figures in HAND_ABC at the capitals' height (Caveat's stand lower: an all-capitals hand writes
        them cap high). Beside a hanzi a Latin or figure run stands with its ink midway in its own advance (Caveat leans out of it, so
        第3倉庫 would read 第 3倉庫). Returns the width in mm; draw=False only measures. scale and lift are the ditto mark's.
        The final ja and ko hands (12-09): HAND drawn at HAND_EM x the em and set down by HAND_DROP of its own em; a word space of
        HAND_SPACE em (ko: half an em); a HAND_CLOSE character (Yomogi's period) closed up to its ink. None of it moves another language."""
        q, runs = Q, []
        line = BALLPOINT * cap + 2 / PX
        for c in s:
            kind = ("sp" if c == " " and HAND_SPACE else "cl" if c in HAND_CLOSE else
                    "cjk" if ord(c) > 0x2E7F or not HAND_ABC else "fig" if c.isdigit() else "abc")
            if runs and runs[-1][0] == kind and kind != "cl": runs[-1][1] += c
            else: runs.append([kind, c])
        parts, w = [], 0.0
        for kind, t in runs:
            if kind == "sp":                                        # a word space of HAND_SPACE em (the line's em): nothing drawn
                parts.append([t, None, 0, w, 0]); w += len(t) * HAND_SPACE * cap * scale / 0.70 * PX * q
                continue
            if kind in ("cjk", "cl"):
                path, _, wght = HAND.partition("#")
                f = ImageFont.truetype(path, max(1, round(cap * scale * HAND_EM / 0.70 * PX * q)))
                if wght: f.set_variation_by_axes([float(wght)])
                mine = PEN * cap * scale * HAND_EM / 0.70
            else:
                k = scale * (figure_rise() if kind == "fig" else 1.0)
                f = abc_font(HAND_ABC, cap * k * q); mine = PEN_ABC * cap * k
            parts.append([t, f, max(0, round((line - mine) / 2 * PX * q)), w, HAND_DROP * f.size if kind in ("cjk", "cl") else 0])
            if kind == "cl":                                        # closed up: the glyph's ink with its own left bearing either side
                m, off = f.getmask2(t, mode="L", anchor="ls"); box = m.getbbox()
                w += 2 * (box[0] + off[0]) + (box[2] - box[0])
            else: w += f.getlength(t)
        if not draw: return w / q / PX
        for i, (kind, t) in enumerate(runs):
            if kind in ("abc", "fig") and "cjk" in [r[0] for r in runs[max(0, i - 1):i + 2]]:
                f = parts[i][1]
                m, off = f.getmask2(t, mode="L", stroke_width=parts[i][2], anchor="ls")
                box = m.getbbox()
                parts[i][3] += ((f.getlength(t) - (box[2] + off[0])) - (box[0] + off[0])) / 2
        parts = [p for p in parts if p[1] is not None]
        asc = max(f.getmetrics()[0] for _, f, _, _, _ in parts); desc = max(f.getmetrics()[1] for _, f, _, _, _ in parts)
        pad = q * ((max(st for _, _, st, _, _ in parts) + int(0.6 * max(f.size for _, f, _, _, _ in parts))) // q + 3)   # a hand overhangs its advance
        m = Image.new("L", (q * (int(w) // q + 1) + 2 * pad, q * ((asc + desc) // q + 1) + 2 * pad), 0)
        d = ImageDraw.Draw(m)
        for t, f, st, at, dy in parts:
            d.text((pad + at, pad + asc + dy if dy else pad + asc), t, font=f, fill=255, anchor="ls", stroke_width=st, stroke_fill=255)
        m = m.resize((m.width // q, m.height // q), Image.LANCZOS)
        self.im.paste(Image.new("RGB", m.size, fill), (round(x * PX - pad / q), round((y - lift) * PX - (pad + asc) / q)), m)
        return w / q / PX

    def ditto(self, x, y, cap, fill=BLUE):
        """The ditto of the DATE column: the hand's own mark at the size and the place of the English one (Rock Salt's, which stands
        1.7 mm high at cap 3.6: the hands' own marks are half that and close up under the ballpoint). Only measures Rock Salt."""
        def ink(f, stroke=0):   # the mark's inked box, px at Q from the pen's origin on the baseline, y down
            m, off = f.getmask2('"', mode="L", stroke_width=stroke, anchor="ls")
            box = m.getbbox()
            return box[0] + off[0], box[1] + off[1], box[2] + off[0], box[3] + off[1]
        l, t, r, b = ink(abc_font(os.path.expanduser("~/Library/Fonts/RockSalt.ttf"), cap * Q), Q)
        face = HAND_ABC or HAND
        mark = abc_font(face, cap * Q) if HAND_ABC else font(face, cap * Q * HAND_EM)
        ol, ot, orr, ob = ink(mark)
        if not HAND_ABC and HAND_DROP: ot += HAND_DROP * mark.size; ob += HAND_DROP * mark.size        # as pen() sets the face down
        line = (BALLPOINT * cap + 2 / PX) * PX * Q
        mine = (PEN_ABC * cap if HAND_ABC else PEN * cap * HAND_EM / 0.70) * PX * Q
        k = (b - t) / (ob - ot)                                                           # the mark as high as the English one
        if mine * k < line: k = ((b - t) - line) / ((ob - ot) - mine)                     # ... counting what the ballpoint lays on
        dx = (l + r) / 2 - k * (ol + orr) / 2; dy = (t + b) / 2 - k * (ot + ob) / 2       # centre on centre
        self.pen('"', x + dx / Q / PX, y, cap, fill, scale=k, lift=-dy / Q / PX)

    def line(self, x0, y0, x1, y1, w=0.25, fill=RULE):
        self.d.line([(x0 * PX, y0 * PX), (x1 * PX, y1 * PX)], fill=fill, width=max(1, round(w * PX)))

    def box(self, x0, y0, x1, y1, w=0.4, fill=K):
        self.d.rectangle([x0 * PX, y0 * PX, x1 * PX, y1 * PX], outline=fill, width=max(1, round(w * PX)))

    def bar(self, x0, y0, x1, y1, fill=(150, 150, 148)):
        self.d.rectangle([x0 * PX, y0 * PX, x1 * PX, y1 * PX], fill=fill)


def form(p, heads, widths, x0, top, pitch, rows):
    """A printed ruled form: header band, column rules, row rules."""
    x = x0
    total = sum(widths)
    p.box(x0, top, x0 + total, top + 8 + rows * pitch, 0.4)
    p.line(x0, top + 8, x0 + total, top + 8, 0.4, K)
    for h, w in zip(heads, widths):
        if LANG == "en": p.text(h, x + 1.2, top + 5.4, HB, 2.1, track=0.1)
        else: p.fit(tr(h), x + 1.2, top + 5.4, [HB, HC], 2.1, w - 2.4, track=0.1)
        if x > x0:
            p.line(x, top, x, top + 8 + rows * pitch, 0.25, K)
        x += w
    for r in range(1, rows):
        y = top + 8 + r * pitch
        p.line(x0, y, x0 + total, y)


def figure_rise(memo=[]):
    """How much larger the hand's figures are written so they stand as high as its capitals (Caveat: its 0 reaches 0.76 of its H)."""
    if not memo:
        f = abc_font(HAND_ABC, 80)
        memo.append(f.getbbox("H", anchor="ls")[1] / f.getbbox("0", anchor="ls")[1])
    return memo[0]


def hand(p, s, x, y, cap=3.6, fill=BLUE, maxw=None):
    if LANG in NEW:
        if s == '"': return p.ditto(x, y, cap, fill)
        if LANG == "ko": pass                                       # Hangul is written with its word spaces (half an em): 계단 A, 복사기 수리
        elif LANG in CJK: s = "".join(grid(s))                      # a hanzi or kanji hand writes 樓梯A, 214室, 階段A
        else: s = s.replace(" ", "  ")                              # Caveat's word space is as tight as Rock Salt's
        c0 = cap
        while maxw and cap > 2.0 and p.pen(s, x, y, cap, draw=False) > maxw: cap -= 0.1      # a longer word is written smaller
        w = p.pen(s, x, y, cap, fill)
        return note(s, HAND, cap, w, maxw or 0.0, cap / c0, "hand")
    s = "".join(grid(s)) if LANG in CJK else s.replace(" ", "  ")   # Rock Salt's word space is too tight; a CJK hand writes 楼梯A, 214室
    if LANG != "en" and maxw:   # a longer word is written smaller, as a hand does when the box runs out
        f = font(HAND, cap)
        while cap > 2.0 and f.getlength(s) / PX > maxw: cap -= 0.1; f = font(HAND, cap)
    p.text(s, x, y, HAND, cap, fill, stroke=1)   # a ballpoint line


REG_HEADS = ["DATE", "NAME", "COMPANY", "VISITING", "TIME IN", "TIME OUT"]
REG_W = [19, 28, 46, 40, 24, 24]
VISITORS = [("T.R.", "COURIER", "MAILROOM", "0915", "0922"), ("L.H.", "COPIER SVC", "RM 214", "1010", "1135"),
            ("B.O.", "HVAC SVC", "BLDG SVCS", "1040", "1310"), ("M.C.", "WATER SVC", "FRONT OFFICE", "1125", "1140"),
            ("J.P.", "COURIER", "MAILROOM", "1330", "1336"), ("S.V.", "OFFICE SUPPLY", "STOCK RM 3", "1405", "1450"),
            ("R.A.", "PEST CONTROL", "BLDG SVCS", "1520", "1640"), ("D.N.", "VENDING", "RM 118", "1630", "1745"),
            ("T.R.", "COURIER", "MAILROOM", "1705", "1711")]


def register_left():
    p = Page(205, 285)
    form(p, REG_HEADS, REG_W, 12, 14, 9, 28)
    x = [12 + sum(REG_W[:i]) for i in range(6)]
    for r, v in enumerate(VISITORS):
        y = 14 + 8 + r * 9 + 6.8
        if r:                                # the date itself is live (01 §6): row 1 stays open, then ditto
            hand(p, '"', x[0] + 7, y)
        for c, s in zip(range(1, 6), v):
            hand(p, tr(s) if c in (2, 3) else s, x[c] + 1.4, y, 3.0 if c in (2, 3) else 3.3, maxw=REG_W[c] - 2.8)
    return p


def register_right():
    p = Page(205, 285)
    form(p, REG_HEADS, REG_W, 4, 14, 9, 28)
    return p


# ---------------------------------------------------------------- the tent card (RT7, 12-09)
# 教程设计 re-planned the reception's first beat after Red moved the reception terminal behind the counter: the card points the visitor
# behind the desk. The words are the tables' row TENT, read live (words95); English is its key. It is set in two parts split at " · ":
# the head (AFTER HOURS) a smaller line above, the instruction larger, ending in an arrow to the visitor's right (the counter's open
# east end). The " · " is not printed: the split is the layout. Every language goes through the same rules (WORLD_TYPE §3):
#   one face for the card (Bold while every line fits, else the condensed cut), one width (narrowed to 85 % at most) and, last, one
#   smaller size for all its lines; lines break only where TENT_BREAKS allows (between phrases: no article, preposition or a word that
#   belongs to the next, and no single Korean syllable, at a line's end), as few lines as hold the row at full width, then the most
#   even break; the arrow ends the last line and never stands alone. Frame and margins are English's of 11-03 (the frame 6 mm in from
#   the card's edge, the 176 mm measure 6 mm inside it); the block keeps the same 6 mm from the frame top and bottom (TENT_BOX) and is
#   centred in it. English's own lines leave air: its longest, BEHIND THE DESK →, is 163.7 of the 176 mm.
TENT_HEAD = (8.2, 0.8)          # English: the head's cap and tracking, mm (at 1 m its CJK em, 11.7 mm, still reads: README)
TENT_BODY = (11.0, 0.5)         # English: the instruction's cap and tracking, mm
TENT_PITCH = 1.5                # instruction baseline to baseline, x its cap; CJK x 1.18 (WORLD_TYPE §3, line pitch)
TENT_LEAD = 1.75                # head baseline to the first instruction baseline, x the instruction's cap; CJK x 1.18
TENT_BOX = (12.0, 12.0, 188.0, 78.0)
TENT_LINES = 3                  # English's lines; no language takes more
# Where a row may break: (the first 8 hex of the sha1 of the row as the tables write it, the break offsets: words for a spaced script,
# characters for zh and ja). A row that changes stops the build until its breaks are marked again (README, RT7).
TENT_BREAKS = {"en": ("b77926d9", (2, 5)), "de": ("53e08fa6", (2, 5)), "fr": ("b4cda5ea", (1, 3)), "es": ("a12f2363", (1, 4)), "pt-BR": ("16f4e7a4", (1, 3)),
               "ru": ("936a7c7a", (1, 3)), "zh-Hans": ("47a3cb55", (2, 7)), "zh-Hant": ("fbca9a61", (2, 7)), "ja": ("a64e19e0", (7, 10)), "ko": ("e1c34252", (3, 5))}
# The arrow is constructed: no head face has a bold one (measure_faces.py arrows: Heros Bold's and Cn Bold's U+2192 are math arrows,
# their shafts 67 and 70 % of the stem, on the math axis at 0.34 cap; Noto Sans CJK's 79-81 %; PT Sans has none), and one arrow serves
# all ten cards. A shaft and an open 90-degree head at the line's own upright stem, every end square to its stroke, centred on the
# capitals (CJK: on the line's ink band). Its length and its head's height, x the line's letter height (the cap; CJK the ink band).
ARROW = (1.20, 0.86)
HEAD_STEM = {"texgyreheros-bold.otf": 0.2059, "texgyreheroscn-bold.otf": 0.1717, "PT_Sans-Web-Bold.ttf": 0.1952,
             "PT_Sans-Narrow-Web-Bold.ttf": 0.1810,      # upright stem / cap; CJK / em (measure_faces.py arrows; KR: its Hangul)
             "NotoSansSC-VariableFont_wght.ttf": 0.1267, "NotoSansTC-Bold.otf": 0.1250, "NotoSansJP-Bold.otf": 0.1250, "NotoSansKR-Bold.otf": 0.1317}
KERN = {}


def kerning(path):
    """The head face's GPOS pair kerning (faces/HeadKerning.json, make_face_cuts.py), or None for a CJK face."""
    if LANG in CJK: return None
    if not KERN:
        k = FACES + "HeadKerning.json"
        if not os.path.exists(k): sys.exit("faces/HeadKerning.json is missing: run /usr/local/bin/python3 -I -B make_face_cuts.py first")
        KERN.update(json.load(open(k, encoding="utf-8"))["faces"])
    return KERN[os.path.basename(path.partition("#")[0])]


def tent_row():
    """The head and the instruction (without its arrow) and where the instruction may break, checked against the row's sha1."""
    row = tr(TENT)
    assert row.count(" · ") == 1 and row.endswith(" →"), (LANG, row)
    head, ins = row[:-2].split(" · ")
    sig, cuts = TENT_BREAKS[LANG]
    if hashlib.sha1(row.encode("utf-8")).hexdigest()[:8] != sig:
        sys.exit(f"{LANG}: the tent card's row changed ({row}); mark where it may break in TENT_BREAKS (README, RT7)")
    units = ins.split(" ") if " " in ins else list(ins)
    return head, units, cuts, (" " if " " in ins else "")


class Run:
    """One line of the card laid out at q x PX: its glyphs, the arrow, its advance width (mm at scale 1) and its ink band."""

    def __init__(self, s, path, cap, track, arrow, q=8):
        self.s, self.path, self.cap, self.track, self.q = s, path, cap, track, q
        f = self.f = font(path, cap * q)
        k, t = kerning(path), track * PX * q
        self.glyphs, x = [], 0.0
        if LANG in CJK:                                             # as the face sets it: no tracking, no kerning (as the other heads)
            self.glyphs.append((s, 0.0)); x = f.getlength(s)
        else:
            for i, c in enumerate(s):
                self.glyphs.append((c, x))
                x += f.getlength(c) + t
                if k and i + 1 < len(s): x += k["pairs"].get(c + s[i + 1], 0) / k["upm"] * f.size
            x -= t
        l, top, r, bot = f.getbbox(s, anchor="ls")
        self.top, self.bot = top, bot                               # ink above (negative) and below the baseline, px at q
        self.arrow = None
        if arrow:
            if LANG in CJK:
                hgt, axis, stem = bot - top, (top + bot) / 2, HEAD_STEM[os.path.basename(path.partition("#")[0])] * f.size
                x += f.getlength(" ")
            else:
                hgt = cap * PX * q; axis = -hgt / 2; stem = HEAD_STEM[os.path.basename(path.partition("#")[0])] * hgt
                x += t + f.getlength(" ") + t
            self.arrow = (x, axis, hgt, stem)
            x += ARROW[0] * hgt
            self.top, self.bot = min(self.top, axis - ARROW[1] * hgt / 2), max(self.bot, axis + ARROW[1] * hgt / 2)
        self.adv = x                                                # px at q

    def width(self): return self.adv / self.q / PX

    def draw_arrow(self, d, ox, oy):
        """A shaft and an open head, 90 degrees between the arms, all at the stem, every end cut square to its stroke."""
        x0, axis, hgt, s = self.arrow
        x0 += ox; axis += oy
        tip, e, r2 = x0 + ARROW[0] * hgt, ARROW[1] * hgt / math.sqrt(2), math.sqrt(2)
        for sg in (-1, 1):                                          # the upper and the lower arm
            dx, dy, nx, ny = -1 / r2, sg / r2, -1 / r2, -sg / r2     # along the outer edge from the tip; inward, toward the shaft
            p2 = (tip + e * dx, axis + e * dy)
            d.polygon([(tip, axis), p2, (p2[0] + s * nx, p2[1] + s * ny), (tip - s * r2, axis)], fill=255)
        d.rectangle([x0, axis - s / 2, tip - s, axis + s / 2], fill=255)

    def mask(self, sx=1.0):
        """The run brought down to PX (narrowed to sx), and its baseline's row in it; the run starts at column pad / q."""
        q = self.q
        asc, desc = self.f.getmetrics()
        pad = q * 4
        top = q * (int(max(asc, -self.top)) // q + 1) + pad
        w = q * (int(self.adv) // q + 1) + 2 * pad
        h = top + q * (int(max(desc, self.bot)) // q + 1) + pad
        m = Image.new("L", (w, h), 0)
        d = ImageDraw.Draw(m)
        for c, x in self.glyphs:
            d.text((pad + x, top), c, font=self.f, fill=255, anchor="ls")
        if self.arrow: self.draw_arrow(d, pad, top)
        return m.resize((max(1, round(w * sx / q)), h // q), Image.LANCZOS), top // q


def tent_fit(scale=1.0):
    """The card's set: (face, sx, scale, head Run, [instruction Runs], baselines) by WORLD_TYPE §3, or None when nothing holds."""
    head, units, cuts, sep = tent_row()
    hc, ht = TENT_HEAD; bc, bt = TENT_BODY
    k = 1.18 if LANG in CJK else 1.0
    x0, y0, x1, y1 = TENT_BOX
    room = x1 - x0

    def breaks(n):
        for pick in itertools.combinations(cuts, n - 1):
            edges = (0,) + pick + (len(units),)
            yield [sep.join(units[a:b]) for a, b in zip(edges, edges[1:])]

    def lay(path, lines):
        h = Run(head, path, hc * scale, ht * scale, False)
        body = [Run(t, path, bc * scale, bt * scale, i == len(lines) - 1) for i, t in enumerate(lines)]
        ys = [0.0] + [k * bc * scale * (TENT_LEAD + i * TENT_PITCH) for i in range(len(body))]
        q = PX * h.q
        top = min(y + r.top / q for y, r in zip(ys, [h] + body)); bot = max(y + r.bot / q for y, r in zip(ys, [h] + body))
        if bot - top > y1 - y0: return None
        shift = (y0 + y1) / 2 - (top + bot) / 2
        return h, body, [y + shift for y in ys]

    def best(path, n, narrow):
        """The most even break into n lines that fits (narrow: allowing 85 %), as (sx, longest, lines); None if none does."""
        found = []
        for lines in breaks(n):
            ws = [Run(t, path, bc * scale, bt * scale, i == len(lines) - 1).width() for i, t in enumerate(lines)]
            wh = Run(head, path, hc * scale, ht * scale, False).width()
            longest = max(ws + [wh])
            sx = min(1.0, room / longest)
            if sx < (0.85 if narrow else 1.0): continue
            found.append((-sx, longest, sum(w * w for w in ws), lines))
        return min(found)[0:4:3] if found else None

    faces = [HB] if HC == HB else [HB, HC]
    for path in faces:                                              # full width: the first face, then the condensed; fewest lines
        for n in range(1, TENT_LINES + 1):
            got = best(path, n, False)
            laid = got and lay(path, got[1])
            if laid: return path, 1.0, scale, laid[0], laid[1], laid[2]
    sets = []                                                       # narrower, in the last face: the least narrowing, then fewer lines
    for n in range(1, TENT_LINES + 1):
        got = best(faces[-1], n, True)
        laid = got and lay(faces[-1], got[1])
        if laid: sets.append((got[0], n, laid))
    if not sets: return None
    sx, n, laid = min(sets, key=lambda t: (t[0], t[1]))
    return faces[-1], -sx, scale, laid[0], laid[1], laid[2]


def tent_card():
    """The card: the frame of 11-03, then the head and the instruction as tent_fit() sets them, each line's ink centred on the card."""
    p = Page(200, 90)
    p.box(6, 6, 194, 84, 0.8)
    got = tent_fit()
    if not got:                                                     # the last step: the largest scale (to 0.001) at which a set holds
        lo, hi = 0.5, 1.0
        while hi - lo > 0.001:
            mid = (lo + hi) / 2
            lo, hi = (mid, hi) if tent_fit(mid) else (lo, mid)
        got = tent_fit(lo)
    path, sx, scale, head, body, ys = got
    for r, y in zip([head] + body, ys):
        m, base = r.mask(sx)
        box = m.point(lambda v: 255 if v > 8 else 0).getbbox()      # the line's ink (not its resampling's faint fringe), centred
        x = 100 * PX - (box[0] + box[2]) / 2
        p.im.paste(Image.new("RGB", m.size, K), (round(x), round(y * PX) - base), m)
        what = "tent head" if r is head else "tent line"
        note(r.s + (" →" if r.arrow else ""), path, r.cap, r.width(), TENT_BOX[2] - TENT_BOX[0], sx, what)
    return p


def date_field():
    """The blank before NIGHT DESK: the live date's field (date_slots.json dar_date). The game writes MM-DD-90 there in Courier Prime,
    so the field is ten of Courier Prime's cells at the page's cap (the date and two spaces). A machine with another pitch leaves that
    width in its own cells: PT Mono's (ru), half cells (ja, ko). zh keeps ten full cells, as zh-Hans was typed on 11-10."""
    if LANG not in NEW or LANG == "zh-Hant": return "          "
    courier = F + "CourierPrime/CourierPrime-Regular.ttf"
    probe = ImageFont.truetype(courier, 1000); b = probe.getbbox("H")
    en = ImageFont.truetype(courier, round(2.7 * PX * 1000 / (b[3] - b[1])))                  # the English page's typed face, as font() sizes it
    field = en.getlength("          ") / PX                                                   # mm
    cell = 2.7 / 0.70 / (2 if LANG in HALF else 1) if LANG in CJK else font(TYPED, 2.7 * Q).getlength("0") / Q / PX   # mm
    return " " * round(field / cell)


def dar():
    p = Page(216, 279)
    lines = ["          NIGHT  DESK", "2300  ON DUTY  D.K.", "0000  TOUR 1 COMPLETE  ALL SECURE", "0100  TOUR 2 COMPLETE  ALL SECURE",
             "0112  BLDG SVCS CALLED  LAMPS OUT STOCK RM 3", "0200  TOUR 3"]
    for r in range(24):
        p.line(14, 40 + r * 9.5, 202, 40 + r * 9.5)
    if LANG != "en":   # the same typed lines: the leading blank (the live date's slot), the times, the words in LANG
        lines = [date_field() + tr("NIGHT DESK"), "2300  " + tr("ON DUTY D.K."), "0000  " + tr("TOUR 1 COMPLETE  ALL SECURE"),
                 "0100  " + tr("TOUR 2 COMPLETE  ALL SECURE"), "0112  " + tr("BLDG SVCS CALLED  LAMPS OUT STOCK RM 3"), "0200  " + tr("TOUR 3")]
    for i, s in enumerate(lines):
        if LANG == "en": p.text(s, 16, 38.4 + i * 9.5, TYPED, 2.7)
        else: p.fit(s, 16, 38.4 + i * 9.5, [TYPED], 2.7, 184)
    return p


def sign_out():
    p = Page(216, 279)
    heads = ["DATE", "KEY NO.", "NAME", "OUT", "IN", "INIT."]
    w = [26, 40, 46, 30, 30, 20]
    form(p, heads, w, 12, 16, 11, 21)
    x = [12 + sum(w[:i]) for i in range(6)]
    rows = [("14", "A.W.", "0810", "0925", "AW"), ("07", "R.M.", "0940", "1015", "RM"), ("22", "G.S.", "1120", "1305", "GS"),
            ("03", "R.M.", "1330", "1415", "RM"), ("14", "N.F.", "1500", "1620", "NF"), ("STAIR A", "", "", "", "")]
    for r, row in enumerate(rows):
        y = 16 + 8 + r * 11 + 8
        if 0 < r < 5:
            hand(p, '"', x[0] + 10, y)
        for c, s in zip(range(1, 6), row):
            if s:
                hand(p, tr(s) if s == "STAIR A" else s, x[c] + 2, y, 3.6, maxw=w[c] - 3.5)
    return p


def key_control():
    p = Page(200, 70)
    if LANG == "en":
        p.text("KEY CONTROL", 100, 36, HB, 15, align="c", track=0.4)
        p.text("ALL KEYS MUST BE SIGNED OUT", 100, 54, HB, 6, align="c", track=0.25)
    else:
        p.fit(tr("KEY CONTROL"), 100, 36, [HB, HC], 15, 180, align="c", track=0.4)
        p.fit(tr("ALL KEYS MUST BE SIGNED OUT"), 100, 54, [HB, HC], 6, 180, align="c", track=0.25)
    return p


def phone_list():
    p = Page(140, 200)
    if LANG == "en": p.text("PHONE LIST", 70, 24, HB, 5.5, align="c", track=0.4)
    else: p.fit(tr("PHONE LIST"), 70, 24, [HB, HC], 5.5, 112, align="c", track=0.4)
    p.line(14, 30, 126, 30, 0.4, K)
    for i, (a, b) in enumerate([("FIRE", "911"), ("POLICE", "911"), ("SECURITY DESK", "200"), ("FRONT OFFICE", "101"), ("MAILROOM", "118"),
                                ("BLDG SVCS", "210"), ("BOILER RM", "214"), ("CONTROL RM", "299")]):
        y = 46 + i * 16
        if LANG == "en": p.text(a, 16, y, TYPED, 4.2)
        else: p.fit(tr(a), 16, y, [TYPED], 4.2, 92)
        p.text(b, 124, y, TYPED, 4.2, align="r")
    return p


def greek(p, x0, y0, x1, pitch, rows, cap, seed=0):
    """Text blocks with no readable text: the notices are blank by the plan."""
    w = x1 - x0
    for r in range(rows):
        k = [.97, .92, 1.0, .88, .95, .7][(r + seed) % 6]
        p.bar(x0, y0 + r * pitch, x0 + w * k, y0 + r * pitch + cap)


def notice(w, h, title, rows, seed):
    p = Page(w, h)
    p.bar(w * .1, h * .1, w * title, h * .1 + h * .045, (70, 70, 68))
    greek(p, w * .1, h * .22, w * .9, h * .07, rows, h * .022, seed)
    return p


def spine():
    p = Page(200, 34)
    if LANG == "en": p.text("POST ORDERS", 100, 24, HB, 14, align="c", track=0.8)
    else: p.fit(tr("POST ORDERS"), 100, 24, [HB, HC], 14, 184, align="c", track=0.8)
    return p


def plate():
    """The engraved two-ply plate, 0.30 x 0.10: a light core showing through a dark cap (Prop_StationKeyPlate #2B2925)."""
    cap, core = (43, 41, 37), (226, 221, 207)
    p = Page(300, 100)
    p.im.paste(cap, (0, 0, p.im.width, p.im.height))
    p.text("STAIR KEY", 150, 47, HB, 26, core, track=1.2, align="c")
    p.text("SILENT ALARM: REMOVAL SIGNALS PANEL", 150, 78, HC, 11, core, track=0.15, align="c")
    return p


CELLS = [("register_left", register_left), ("register_right", register_right), ("tent_card", tent_card), ("dar", dar), ("sign_out", sign_out),
         ("key_control", key_control), ("phone_list", phone_list), ("notice_a", lambda: notice(151, 195, .62, 11, 0)), ("notice_b", lambda: notice(140, 100, .7, 7, 2)),
         ("notice_c", lambda: notice(100, 140, .8, 8, 3)), ("notice_d", lambda: notice(120, 80, .75, 6, 1)), ("post_orders_spine", spine), ("sheet_blank", lambda: Page(216, 279))]


def main(out):
    os.makedirs(out, exist_ok=True)
    atlas = Image.new("RGB", (CELL * N, CELL * N), PAPER)
    for i, (name, fn) in enumerate(CELLS):
        im = fn().im.resize((CELL, CELL), Image.LANCZOS)
        atlas.paste(im, ((i % N) * CELL, (i // N) * CELL))
        print(name, i)
    atlas.save(os.path.join(out, "Prop_StationPaper_A.png"), optimize=True)
    if LANG not in NEW | CJK:   # the plate here is the English one (en and the four Latin languages); the languages' plates are plate_lang.py's
        plate().im.resize((2048, 1024), Image.LANCZOS).save(os.path.join(out, "Prop_StationKeyPlate_A.png"), optimize=True)
    slots = {"note": "runtime date slots, in atlas UV (origin top-left): empty on the art so a live MM-DD-90 can sit there; a blank slot reads as unfilled",
             "dar_date": {"cell": "dar", "x_mm": 16, "baseline_mm": 38.4, "w_mm": 34, "cap_mm": 2.7, "face": "Courier Prime"},
             "register_date": {"cell": "register_left", "x_mm": 13, "baseline_mm": 28.8, "w_mm": 17, "cap_mm": 2.5, "face": "Rock Salt, blue"},
             "sign_out_date": {"cell": "sign_out", "x_mm": 13, "baseline_mm": 32, "w_mm": 24, "cap_mm": 2.8, "face": "Rock Salt, blue", "same_date_as": "register_date"}}
    with open(os.path.join(out, "date_slots.json"), "w", newline="\n") as f:
        json.dump(slots, f, indent=1, ensure_ascii=False)
        f.write("\n")
    flag = os.path.join(out, "INTERIM_HAND.txt")
    if INTERIM:
        with open(flag, "w", encoding="utf-8", newline="\n") as f:
            f.write(f"{LANG}: the hand layer of this atlas is INTERIM (the blue entries of the visitor register and of the key sign-out sheet).\n"
                    f"It is set in {os.path.basename(HAND)} ({INTERIM[1]})" + (f", its Latin initials and figures in {os.path.basename(HAND_ABC.partition('#')[0])}" if HAND_ABC else "") + ".\n"
                    f"The final hand is {INTERIM[0]} (SIL OFL). It is not on disk and waits on Red's download OK.\n"
                    "When it is here: measure its pen (python -I -B measure_faces.py pen <face> <text>), change this language's one line\n"
                    "HAND, PEN, HAND_ABC, INTERIM in build_atlas_lang.py (HAND_ABC = None when the face writes its own Latin and figures,\n"
                    "INTERIM = None), rebuild, and this file goes. The heads and the typed lines of this atlas are final.\n")
    elif os.path.exists(flag): os.remove(flag)
    if len(sys.argv) > 3:
        with open(sys.argv[3], "w", encoding="utf-8", newline="\n") as f:
            f.write("kind\tword\tface\tcap mm\tnatural mm\troom mm\tset\n")
            for what, s, face, cap, w, maxw, sx in LOG:
                f.write(f"{what}\t{s}\t{face}\t{cap:.2f}\t{w:.1f}\t{maxw:.1f}\t{'as is' if sx == 1.0 else f'{sx * 100:.1f} %'}\n")


main(sys.argv[1])
