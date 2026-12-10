"""Phone charger card prints: the STAND-IN art of the phone charging set's card, plate and label (game visual, 2026-12-04).

STAND-IN. The card's final print, the cradle's plate and the transformer's rating label are the graphic line's (ask:
FrontRoomsVisualWork/structures_assets/kits/player_phone/research/closeup/closeup_brief.md sections 2.3-2.5, 11). This file
fills the slots until that art lands, typeset in faces the world type already uses (WORLD_TYPE.md sections 2-3): TeX Gyre
Heros (Helvetica's design) for Latin, PT Sans for Cyrillic, Noto Sans SC / TC / JP / KR for the CJK scripts, with HALVERSON,
VISITOR, numbers and units kept in Heros at the slot's cap. The face carries no stand-in mark (it is read in a paused
close-up); the back carries it. The final art replaces the PNGs in place (same paths, same .meta GUIDs, any size of the
same aspect).

Words: the five lines of "paper_charger_card" in Assets/Scripts/Rendering/Inspect/FrontRoomsInspectCatalog.cs (the
narrative line's signed card, byte for byte ChargerCard's), and each translation from Assets/Resources/Language/<code>.txt
by its exact English key, as FrontRoomsLanguage.T matches it. So the print, the TEXT panel and the phone's DOCS show the
same words. The run stops on a missing key, any U+00AD, a glyph its face lacks, or a face that overflows (the remedies, in
order: the condensed face, then a tighter pitch, WORLD_TYPE.md section 3; never a cut).

Typesetting: kerning from each font's own GPOS 'kern' pairs (read here: Pillow's basic layout does not kern these faces),
glyphs placed one by one at exact positions on a 4x canvas and box-reduced; optical left margins; optimal line breaks
(fewest lines first, then even lines, phrase marks preferred, no short word at a line end, no lone last word); typographic
apostrophes; capitals letterspaced; the title's middle dot raised to the capitals' middle; CJK set solid with a quarter em
to Latin, kinsoku, and full-width punctuation pairs closed up. Ink sRGB (30, 29, 28) at 97 % on the stock, a faint 0.5 px
spread, composited in linear light; no dirt, no noise.

Pillow only, deterministic, no downloads. Run from the project root:
  python Tools/lookdev/gen_phone_card_print.py [out_root] [--fit FILE] [--only CODE,CODE]
      out_root (default Assets/Resources) receives:
      Print/PhoneCard/phone_card_print.png      the face in English: sRGB RGB, 1524 x 916 (127.0 x 76.2 mm at 12 px/mm);
                                                u to the reader's right, v to the title edge
      WorldText/<code>/Print/PhoneCard/phone_card_print.png   the face in de es fr ja ko pt-BR ru zh-Hans zh-Hant
      Print/PhoneCard/phone_card_back.png       the back, 512 x 308: the stand-in mark, upright when the card is turned
                                                over about its vertical axis (the title edge stays on top)
      Print/PhoneCard/phone_cradle_plate.png    the cradle's plate, 640 x 112 (40 x 7 mm at 16 px/mm)
      Print/PhoneCard/phone_xf_label.png        the transformer's rating label, 480 x 416 (30 x 26 mm at 16 px/mm)
      Print/PhoneCard/phone_card_grain_n.png    the face's grain: 256 x 256 linear tangent-space normal (OpenGL +Y) over
                                                the face's own UV (FrontRooms/Surface samples _BumpMap at _BaseMap's uv),
                                                isotropic in mm on the card and periodic
  --fit FILE   also write the fit report (per language: lines, height used, smallest cap), ending "ALL LANGUAGES FIT"
  --only LIST  faces of these codes only (en for the base); the back, plate, label and grain are written with en
Faces outside the project (SIL OFL 1.1; baked as pixels, which the OFL allows): PT Sans in
~/FrontRoomsVisualWork/iconography/fonts_world/ptsans, Noto Sans SC in ~/Library/Fonts, Noto Sans TC / JP / KR in
~/FrontRoomsInteractionWork/settings/localization/fonts/src.
"""

import math
import os
import random
import re
import struct
import sys
from bisect import bisect_right

from PIL import Image, ImageDraw, ImageFilter, ImageFont

# ------------------------------------------------------------------------------------------------------------ sources
CATALOG = os.path.join("Assets", "Scripts", "Rendering", "Inspect", "FrontRoomsInspectCatalog.cs")
LANG_DIR = os.path.join("Assets", "Resources", "Language")
CARD_ID = "paper_charger_card"
CODES = ("de", "es", "fr", "ja", "ko", "pt-BR", "ru", "zh-Hans", "zh-Hant")

TG = os.path.join("Assets", "Fonts", "Period1990", "TeXGyre")
HEROS_B = os.path.join(TG, "texgyreheros-bold.otf")
HEROS_R = os.path.join(TG, "texgyreheros-regular.otf")
HEROS_CN_B = os.path.join(TG, "texgyreheroscn-bold.otf")
HEROS_CN_R = os.path.join(TG, "texgyreheroscn-regular.otf")
PT_DIR = os.path.expanduser("~/FrontRoomsVisualWork/iconography/fonts_world/ptsans")
PT_B = os.path.join(PT_DIR, "PT_Sans-Web-Bold.ttf")
PT_R = os.path.join(PT_DIR, "PT_Sans-Web-Regular.ttf")
NOTO_SC = os.path.expanduser("~/Library/Fonts/NotoSansSC-VariableFont_wght.ttf")
CJK_SRC = os.path.expanduser("~/FrontRoomsInteractionWork/settings/localization/fonts/src")
CJK_REGION = {"zh-Hans": "SC", "zh-Hant": "TC", "ja": "JP", "ko": "KR"}

# ------------------------------------------------------------------------------------------------------------- layout
SS = 4                                  # supersampling of every canvas
FACE_MM = (127.0, 76.2)                 # 5 x 3 in index card, landscape
FACE_PX = (1524, 916)                   # 12 px/mm; 916 not 914.4: DXT1 needs both sides a multiple of 4 (Unity imports
                                        # a 915 px texture uncompressed); layout is in mm, x and y scaled apart
MARGIN_L, MARGIN_R, MARGIN_T, MARGIN_B = 6.0, 6.0, 5.5, 5.0
MEASURE = FACE_MM[0] - MARGIN_L - MARGIN_R          # 115.0
TITLE_CAP = 3.4
TITLE_TRACK = 0.04                      # em, the title's capitals (CJK is set solid)
RULE_W = 0.35
RULE_GAP = 2.2                          # title baseline to the rule's top edge
RULE_TO_ITEMS = 3.0                     # rule's bottom edge to the first item's capital top (CJK: its 0.80 em)
NUM_COL = 4.8                           # the hanging numbers' column
BODY_CAP = 2.5                          # 9.7 pt Heros
PITCH = 4.53                            # 1.32 em of Heros at 2.5 mm caps
ITEM_GAP = 1.6
# Each language is its own print run, so each fills its card: the body, its pitch, the item gap and the number column
# take the largest scale k in [1, FILL_MAX] (steps of FILL_STEP) at which the text still ends above the bottom margin.
# 2.5 mm caps (k = 1) is the legibility floor the close-up is framed for (brief 2.2); a short language reads larger.
# FILL_MAX 1.16 = 2.9 mm caps (11.2 pt Heros), the top of a 1990 reference card's body sizes. The title scales with k
# while it fits the measure (never below 3.4 mm).
FILL_MAX = 1.16
FILL_STEP = 0.02
# The close-up frames the card for this body cap (FrontRoomsPhoneSetShot.CapMm, mm): on an iPhone the card's share of the
# frame comes from it, so a language set smaller would read under the 18.6 arcmin rule there. A language that no longer
# fits at this cap stops the run: lower CapMm in FrontRoomsPhoneSetShot.cs first, then this, then regenerate.
CLOSEUP_CAP = 2.90
CAPS_TRACK = 0.04                       # em, runs of two or more capitals in the body
CJK_EM_OF_CAP = 1.0 / 0.70              # WORLD_TYPE section 3: CJK body = Latin cap / 0.70
CJK_PITCH_K = 1.18                      # CJK pitch = Latin pitch x 1.18
CJK_TOP = 0.80                          # an ideograph's top, in em above the baseline, for the gap under the rule

STOCK = (238, 235, 226)                 # the face's coated stock
BACK_STOCK = (229, 226, 216)            # the uncoated back
INK = (30, 29, 28)                      # black offset ink
INK_DENSITY = 0.97                      # solid ink over the stock (sRGB mix)
SPREAD = True                           # the faint ~0.5 px ink spread (1 px dilation + 1 px blur on the 4x canvas)

BACK_PX = (512, 308)
BACK_CAP = 2.4
BACK_INK = (124, 121, 114)              # the stand-in mark's grey
BACK_TEXT = ("STAND-IN PRINT \u00b7 GAME VISUAL", "UNTIL GRAPHIC DESIGN DELIVERS")

PLATE_MM, PLATE_PX = (40.0, 7.0), (640, 112)
PLATE_GREY = (94, 94, 90)               # Prop_PlasticGrey (the mark box's slot): its _BaseMap's mean, _BaseColor white
PLATE_INK = (206, 203, 194)             # a light grey screen print: on the dark plate black ink would read at 2.6 : 1
PLATE_CAP_MAX = 3.2
PLATE_SIDE = 2.0                        # least side margin on the plate
PLATE_TEXT = "HALVERSON VISITOR"

LABEL_MM, LABEL_PX = (30.0, 26.0), (480, 416)
LABEL_STOCK = (228, 224, 211)           # an off-white paper label, a little under the card's stock
LABEL_CAP = 1.4
LABEL_LINES = ("HALVERSON", "CLASS 2", "TRANSFORMER", "120V AC 60Hz")   # 97 sec. 2's words, its dots as line ends
LABEL_FRAME_IN, LABEL_FRAME_W = 1.3, 0.22
LABEL_RULE_W = 0.15                     # the hairline under the maker's name

GRAIN_PX = 256
GRAIN_TILT = 3.5                        # degrees, RMS, before the material's _BumpScale

# ------------------------------------------------------------------------------------------------------ character sets
NBSP, SHY, MIDDOT, RSQUO = "\u00a0", "\u00ad", "\u00b7", "\u2019"
CJK_NO_START = set("\u3001\u3002\uff0c\uff0e\uff1a\uff1b\uff1f\uff01\uff09\u300d\u300f\u3011\u3015\u3009\u300b\u30fc"
                   "\u30fb\u3041\u3043\u3045\u3047\u3049\u3063\u3083\u3085\u3087\u308e\u30a1\u30a3\u30a5\u30a7\u30a9"
                   "\u30c3\u30e3\u30e5\u30e7\u30ee\u30f5\u30f6\u3005)]},.:;!?")
CJK_NO_END = set("\uff08\u300c\u300e\u3010\u3014\u3008\u300a([{")
CJK_PHRASE = set("\u3002\uff0c\u3001\uff1a\uff1b")
CJK_CLOSE = set("\uff09\u300d\u300f\u3011\u3015\u3009\u300b")
CJK_OPEN = set("\uff08\u300c\u300e\u3010\u3014\u3008\u300a")
CJK_PUNCT = CJK_PHRASE | CJK_CLOSE | CJK_OPEN | set("\uff0e\uff1f\uff01\u30fb")
LATIN_PHRASE = set(".,;:")
# Break preferences, in mm^2 of slack: a sentence's end, a clause mark (WORLD_TYPE section 3: breaks at phrase marks).
LATIN_SENTENCE, LATIN_CLAUSE = 3000.0, 400.0
CJK_SENTENCE, CJK_CLAUSE = 4000.0, 1500.0
NO_BREAK_BEFORE = set(":;!?\u2014")     # UAX #14 LB13 (and a Russian dash never starts a line)

# Short words that must not end a line (WORLD_TYPE section 3: articles, prepositions; in Korean one syllable).
SHORT = {
    "en": "a an the to at in on of by and or it is as",
    "de": "der die das den dem des ein eine einer einem einen an am im in zu zum zur bis und oder auf aus bei mit von vom",
    "es": "el la los las un una unos unas a al de del en y o con por que se no",
    "fr": "le la les un une des du de d\u2019 l\u2019 \u00e0 au aux en et ou sur par ne il se",
    "pt-BR": "o a os as um uma de do da dos das em no na e ou ao \u00e0 com por que se",
    "ru": "\u0432 \u0432\u043e \u043d\u0430 \u0438 \u0430 \u043a \u043a\u043e \u0441 \u0441\u043e \u0443 \u043e \u043e\u0431 "
          "\u043e\u0442 \u0434\u043e \u043f\u043e \u0437\u0430 \u0438\u0437 \u043d\u0435 \u0438\u043c",
}
SHORT = {k: set(v.split()) for k, v in SHORT.items()}

# Optical left margin: how far a line's first glyph pokes past the column, in em (ink-aligned first).
PROTRUDE = {}
for _c in "CGOQScdeoqga0369\u0421\u041e\u042d\u0404\u0417\u0424\u0441\u043e\u0435\u0451\u044d\u0437\u0444\u0430":
    PROTRUDE[_c] = 0.015                # round
for _c in "AVWXY7\u0410\u0414\u0416\u041b\u0423\u0425":
    PROTRUDE[_c] = 0.090                # a capital's diagonal recedes from its corner
for _c in "vwxy\u0434\u0436\u043b\u0443\u0445":
    PROTRUDE[_c] = 0.060
for _c in "T\u0422\u0427":
    PROTRUDE[_c] = 0.030                # the bar's end, the stem far in
PROTRUDE["J"] = 0.020
PROTRUDE["("] = 0.070
PROTRUDE["1"] = 0.020


def fail(msg):
    sys.exit("gen_phone_card_print: " + msg)


def is_cjk(ch):
    o = ord(ch)
    return (0x1100 <= o <= 0x11FF or 0x2E80 <= o <= 0x9FFF or 0xA960 <= o <= 0xA97F or 0xAC00 <= o <= 0xD7FF
            or 0xF900 <= o <= 0xFAFF or 0xFE30 <= o <= 0xFE4F or 0xFF00 <= o <= 0xFFEF)


# --------------------------------------------------------------------------------------------------------------- words
def _cs_literal(src, i):
    """A C# regular string literal starting at src[i] == '"'; returns (text, index after it)."""
    simple = {"'": "'", '"': '"', "\\": "\\", "0": "\0", "a": "\a", "b": "\b", "f": "\f", "n": "\n", "r": "\r",
              "t": "\t", "v": "\v"}
    out, i = [], i + 1
    while True:
        if i >= len(src) or src[i] == "\n":
            fail("unterminated string literal in " + CATALOG)
        c = src[i]
        if c == '"':
            return "".join(out), i + 1
        if c != "\\":
            out.append(c)
            i += 1
            continue
        e = src[i + 1]
        if e in simple:
            out.append(simple[e])
            i += 2
        elif e == "u":
            out.append(chr(int(src[i + 2:i + 6], 16)))
            i += 6
        elif e == "U":
            out.append(chr(int(src[i + 2:i + 10], 16)))
            i += 10
        elif e == "x":
            m = re.match(r"[0-9A-Fa-f]{1,4}", src[i + 2:])
            out.append(chr(int(m.group(0), 16)))
            i += 2 + len(m.group(0))
        else:
            fail("unknown escape \\" + e + " in " + CATALOG)


def card_lines():
    """The catalog entry's lines, parsed from its C# literals (\\u00a0 escapes become U+00A0)."""
    with open(CATALOG, encoding="utf-8") as f:
        src = f.read()
    m = list(re.finditer(r'"' + CARD_ID + r'"\s*,\s*new\s*\[\s*\]\s*\{', src))
    if len(m) != 1:
        fail("%d entries %s in %s (one expected)" % (len(m), CARD_ID, CATALOG))
    i, lines = m[0].end(), []
    while True:
        while src[i] in " \t\r\n,":
            i += 1
        if src.startswith("//", i):
            i = src.index("\n", i)
            continue
        if src[i] == "}":
            break
        if src[i] != '"':
            fail("unexpected %r in %s's lines" % (src[i:i + 20], CARD_ID))
        text, i = _cs_literal(src, i)
        lines.append(text)
    if len(lines) != 5:
        fail("%s has %d lines (five expected: the title and items 1-4)" % (CARD_ID, len(lines)))
    return lines


def language_rows(code):
    """FrontRoomsLanguage.Parse, line for line: English, tab, translation, an optional note; '#' lines are notes."""
    path = os.path.join(LANG_DIR, code + ".txt")
    with open(path, encoding="utf-8", newline="") as f:
        text = f.read()
    rows = {}
    for line in text.split("\n"):
        if len(line) == 0 or line[0] == "#":
            continue
        first = line.find("\t")
        if first <= 0:
            continue
        second = line.find("\t", first + 1)
        translated = line[first + 1:] if second < 0 else line[first + 1:second]
        if len(translated) > 0:
            rows[line[:first].replace("\\n", "\n")] = translated.replace("\\n", "\n")
    return rows


def card_words(code, english):
    if code == "en":
        lines = list(english)
    else:
        rows = language_rows(code)
        lines = []
        for key in english:
            if key not in rows:
                fail("%s.txt has no row for %r (the catalog line is its key)" % (code, key))
            lines.append(rows[key])
    for k, line in enumerate(lines):
        if SHY in line:
            fail("%s line %d carries U+00AD" % (code, k))
        if "\n" in line:
            fail("%s line %d carries a line break" % (code, k))
    return lines


def typographic(text):
    """Typesetting, not wording: an apostrophe between letters is set as U+2019."""
    return re.sub(r"(?<=\w)'(?=\w)", RSQUO, text)


# --------------------------------------------------------------------------------------------------------------- fonts
def _u16(d, o):
    return struct.unpack_from(">H", d, o)[0]


def _s16(d, o):
    return struct.unpack_from(">h", d, o)[0]


def _u32(d, o):
    return struct.unpack_from(">I", d, o)[0]


class Face:
    """One font file: advances, cmap and GPOS kerning read from its tables (exact at any size); Pillow draws the glyphs."""

    def __init__(self, path, wght=None):
        if not os.path.isfile(path):
            fail("missing face " + path)
        self.path, self.wght = path, wght
        with open(path, "rb") as f:
            self.d = d = f.read()
        if d[:4] == b"ttcf":
            fail("a collection is not supported: " + path)
        self.t = {}
        for i in range(_u16(d, 4)):
            o = 12 + 16 * i
            self.t[d[o:o + 4].decode("latin-1")] = _u32(d, o + 8)
        self.upm = _u16(d, self.t["head"] + 18)
        nhm = _u16(d, self.t["hhea"] + 34)
        ng = _u16(d, self.t["maxp"] + 4)
        hm = self.t["hmtx"]
        self.adv = [_u16(d, hm + 4 * i) for i in range(nhm)]
        self.adv += [self.adv[-1]] * (ng - nhm)
        self._cmap_init()
        self._kern_init()
        self.kcache, self.pil = {}, {}
        probe = self.font(1000.0)
        box = probe.getbbox("H", anchor="ls") if self.gid("H") else probe.getbbox("\u56fd", anchor="ls")
        self.cap = -box[1] / 1000.0                 # cap height in em (for the Latin and Cyrillic faces)

    # cmap: format 12 if present, else format 4
    def _cmap_init(self):
        d, base = self.d, self.t["cmap"]
        found = {}
        for i in range(_u16(d, base + 2)):
            pid, eid, off = _u16(d, base + 4 + 8 * i), _u16(d, base + 6 + 8 * i), _u32(d, base + 8 + 8 * i)
            fmt = _u16(d, base + off)
            if fmt in (4, 12) and (pid == 0 or (pid == 3 and eid in (1, 10))):
                found.setdefault(fmt, base + off)
        if 12 in found:
            o = found[12]
            n = _u32(d, o + 12)
            self.cm = [(_u32(d, o + 16 + 12 * k), _u32(d, o + 20 + 12 * k), _u32(d, o + 24 + 12 * k)) for k in range(n)]
            self.cm_fmt = 12
        elif 4 in found:
            o = found[4]
            seg = _u16(d, o + 6) // 2
            ends = [_u16(d, o + 14 + 2 * k) for k in range(seg)]
            starts = [_u16(d, o + 16 + 2 * seg + 2 * k) for k in range(seg)]
            deltas = [_s16(d, o + 16 + 4 * seg + 2 * k) for k in range(seg)]
            roff = o + 16 + 6 * seg
            self.cm = [(starts[k], ends[k], deltas[k], roff + 2 * k, _u16(d, roff + 2 * k)) for k in range(seg)]
            self.cm_fmt = 4
        else:
            fail("no usable cmap in " + self.path)
        self.cm_starts = [g[0] for g in self.cm]

    def gid(self, ch):
        c = ord(ch)
        k = bisect_right(self.cm_starts, c) - 1
        if k < 0:
            return 0
        g = self.cm[k]
        if c > g[1]:
            return 0
        if self.cm_fmt == 12:
            return g[2] + c - g[0]
        start, _, delta, ro_pos, ro = g
        if ro == 0:
            return (c + delta) & 0xFFFF
        gi = _u16(self.d, ro_pos + ro + 2 * (c - start))
        return (gi + delta) & 0xFFFF if gi else 0

    # GPOS: the lookups of every 'kern' feature (pair adjustment, type 2, also behind extensions)
    def _kern_init(self):
        self.kern_lookups = []
        if "GPOS" not in self.t:
            return
        d, g = self.d, self.t["GPOS"]
        fl, ll = g + _u16(d, g + 6), g + _u16(d, g + 8)
        idx = set()
        for i in range(_u16(d, fl)):
            if d[fl + 2 + 6 * i:fl + 6 + 6 * i] == b"kern":
                fo = fl + _u16(d, fl + 6 + 6 * i)
                for k in range(_u16(d, fo + 2)):
                    idx.add(_u16(d, fo + 4 + 2 * k))
        for li in sorted(idx):
            lo = ll + _u16(d, ll + 2 + 2 * li)
            ltype, subs = _u16(d, lo), []
            for s in range(_u16(d, lo + 4)):
                so, t = lo + _u16(d, lo + 6 + 2 * s), ltype
                if t == 9:
                    t, so = _u16(d, so + 2), so + _u32(d, so + 4)
                if t == 2:
                    subs.append(so)
            if subs:
                self.kern_lookups.append(subs)

    def _coverage(self, o, g):
        d = self.d
        fmt = _u16(d, o)
        if fmt == 1:
            n = _u16(d, o + 2)
            lo, hi = 0, n - 1
            while lo <= hi:
                mid = (lo + hi) // 2
                v = _u16(d, o + 4 + 2 * mid)
                if v == g:
                    return mid
                if v < g:
                    lo = mid + 1
                else:
                    hi = mid - 1
            return -1
        n = _u16(d, o + 2)
        for k in range(n):
            r = o + 4 + 6 * k
            s, e = _u16(d, r), _u16(d, r + 2)
            if s <= g <= e:
                return _u16(d, r + 4) + g - s
            if s > g:
                break
        return -1

    def _class(self, o, g):
        d = self.d
        fmt = _u16(d, o)
        if fmt == 1:
            start, n = _u16(d, o + 2), _u16(d, o + 4)
            return _u16(d, o + 6 + 2 * (g - start)) if start <= g < start + n else 0
        for k in range(_u16(d, o + 2)):
            r = o + 4 + 6 * k
            s, e = _u16(d, r), _u16(d, r + 2)
            if s <= g <= e:
                return _u16(d, r + 4)
            if s > g:
                break
        return 0

    @staticmethod
    def _vr_size(fmt):
        return 2 * bin(fmt & 0xFF).count("1")

    @staticmethod
    def _xadv(d, o, fmt):
        if not fmt & 0x0004:
            return 0
        return _s16(d, o + 2 * bin(fmt & 0x0003).count("1"))

    def _pair(self, so, g1, g2):
        d = self.d
        fmt = _u16(d, so)
        ci = self._coverage(so + _u16(d, so + 2), g1)
        if ci < 0:
            return None
        vf1, vf2 = _u16(d, so + 4), _u16(d, so + 6)
        s1, s2 = self._vr_size(vf1), self._vr_size(vf2)
        if fmt == 1:
            ps = so + _u16(d, so + 10 + 2 * ci)
            n, rec = _u16(d, ps), 2 + s1 + s2
            lo, hi = 0, n - 1
            while lo <= hi:
                mid = (lo + hi) // 2
                r = ps + 2 + rec * mid
                v = _u16(d, r)
                if v == g2:
                    return self._xadv(d, r + 2, vf1)
                if v < g2:
                    lo = mid + 1
                else:
                    hi = mid - 1
            return None
        if fmt == 2:
            c1 = self._class(so + _u16(d, so + 8), g1)
            c2 = self._class(so + _u16(d, so + 10), g2)
            n1, n2 = _u16(d, so + 12), _u16(d, so + 14)
            if c1 >= n1 or c2 >= n2:
                return None
            r = so + 16 + (c1 * n2 + c2) * (s1 + s2)
            return self._xadv(d, r, vf1)
        return None

    def kern(self, a, b):
        """Kerning between two characters, in font units (the sum over the 'kern' lookups)."""
        key = (a, b)
        if key not in self.kcache:
            g1, g2, total = self.gid(a), self.gid(b), 0
            if g1 and g2:
                for subs in self.kern_lookups:
                    for so in subs:
                        v = self._pair(so, g1, g2)
                        if v is not None:
                            total += v
                            break
            self.kcache[key] = total
        return self.kcache[key]

    def advance(self, ch):
        g = self.gid(ch)
        if not g:
            fail("%s has no glyph for U+%04X %r" % (os.path.basename(self.path), ord(ch), ch))
        return self.adv[g]

    def font(self, size_px):
        key = round(size_px, 4)
        if key not in self.pil:
            f = ImageFont.truetype(self.path, size_px, layout_engine=ImageFont.Layout.BASIC)
            if self.wght is not None:
                f.set_variation_by_axes([self.wght])
            self.pil[key] = f
        return self.pil[key]


FACES = {}


def face(path, wght=None):
    key = (path, wght)
    if key not in FACES:
        FACES[key] = Face(path, wght)
    return FACES[key]


class Style:
    """A face at one size: em in mm; a Latin style is sized by its capitals, a CJK style by its em."""

    def __init__(self, f, cap_mm=None, em_mm=None, track=0.0, cjk=False):
        self.f, self.cjk, self.track = f, cjk, track
        self.em = em_mm if em_mm is not None else cap_mm / f.cap
        self.cap = cap_mm if cap_mm is not None else self.em * f.cap

    def adv(self, ch):
        return self.f.advance(ch) * self.em / self.f.upm

    def kern(self, a, b):
        return 0.0 if self.cjk else self.f.kern(a, b) * self.em / self.f.upm

    def ink(self, ch, px_mm):
        """(left, top, right, bottom) of the glyph's ink in mm from its origin on the baseline (y down)."""
        b = glyph_ink(self.f.font(self.em * px_mm * SS), ch)
        k = 1.0 / (px_mm * SS)
        return b[0] * k, b[1] * k, b[2] * k, b[3] * k


INK_CACHE = {}


def glyph_ink(font, ch):
    """The glyph's real ink box in px from its origin on the baseline, measured on a rendering (Pillow's getbbox
    spans the pen's origin and advance, not the ink)."""
    key = (id(font), ch)
    if key not in INK_CACHE:
        pad = int(font.size * 1.5) + 4
        img = Image.new("L", (3 * pad, 3 * pad), 0)
        ImageDraw.Draw(img).text((pad, 2 * pad), ch, font=font, fill=255, anchor="ls")
        bb = img.getbbox()
        INK_CACHE[key] = (0, 0, 0, 0) if bb is None else (bb[0] - pad, bb[1] - 2 * pad, bb[2] - pad, bb[3] - 2 * pad)
    return INK_CACHE[key]


# ----------------------------------------------------------------------------------------------------------- set text
class G:
    """A placed glyph: x and baseline in mm on the canvas, dy raises it."""
    __slots__ = ("ch", "st", "x", "base", "dy")

    def __init__(self, ch, st, x, base=0.0, dy=0.0):
        self.ch, self.st, self.x, self.base, self.dy = ch, st, x, base, dy


class Box:
    """An unbreakable piece of a line: its glyphs from x = 0, its advance width, what may hang at its ends."""

    def __init__(self, glyphs, width, text, lead=0.0, trim=0.0, cjk=False):
        self.glyphs, self.w, self.text, self.lead, self.trim, self.cjk = glyphs, width, text, lead, trim, cjk
        self.short = False
        self.bonus = 0.0                       # taken off a line that breaks after this box (a phrase mark)


class Join:
    def __init__(self, glue, breakable, penalty=0.0):
        self.glue, self.breakable, self.penalty = glue, breakable, penalty


def caps_run(text):
    letters = [c for c in text if c.isalpha()]
    return len(letters) >= 2 and all(c.isupper() for c in letters)


def set_run(pieces, track_caps=True):
    """pieces: [(char, Style)]. Glyph positions with kerning inside a style and letterspaced capitals; returns
    (glyphs, width)."""
    glyphs, x = [], 0.0
    text = "".join(c for c, _ in pieces)
    caps = track_caps and caps_run(text)
    for k, (c, st) in enumerate(pieces):
        glyphs.append(G(c, st, x))
        x += st.adv(c)
        if k + 1 < len(pieces):
            nc, nst = pieces[k + 1]
            if nst is st:
                x += st.kern(c, nc)
                if (caps or st.track) and not st.cjk:
                    x += (st.track + (CAPS_TRACK if caps else 0.0)) * st.em
    return glyphs, x


def lead_of(glyph0, px_mm):
    """How far left of its origin the line starts so its first ink sits on the column (optical margin)."""
    st, c = glyph0.st, glyph0.ch
    if st.cjk:
        if c in CJK_OPEN:
            return st.ink(c, px_mm)[0]          # a line-start bracket loses its blank half
        return 0.0                              # CJK aligns its em boxes
    return st.ink(c, px_mm)[0] + PROTRUDE.get(c, 0.0) * st.em    # ink lands p em left of the column


def trim_of(glyph, px_mm):
    st, c = glyph.st, glyph.ch
    if st.cjk and c not in CJK_PUNCT:
        return 0.0
    return st.adv(c) - st.ink(c, px_mm)[2]


def make_box(pieces, text, px_mm, cjk=False):
    glyphs, w = set_run(pieces)
    b = Box(glyphs, w, text, lead_of(glyphs[0], px_mm), trim_of(glyphs[-1], px_mm), cjk)
    return b


def latin_paragraph(text, st, lang, px_mm):
    """Words split at spaces (U+00A0 binds), a break also after a hyphen inside a word."""
    words = text.split(" ")
    boxes, joins = [], []
    space = st.adv(" ")
    short = SHORT.get(lang, set())
    for wi, word in enumerate(words):
        if not word:
            fail("empty word in %r" % text)
        parts = re.split(r"(?<=\w-)(?=\w)", word)
        for pi, part in enumerate(parts):
            pieces = [(c if c != NBSP else NBSP, st) for c in part]
            b = make_box(pieces, part, px_mm)
            core = part.strip(".,;:!?()\u00ab\u00bb\"").lower()
            b.short = pi == len(parts) - 1 and core in short and not part.endswith((".", ",", ":", ";"))
            if pi == len(parts) - 1:
                b.bonus = LATIN_SENTENCE if part[-1] in ".!?" else (LATIN_CLAUSE if part[-1] in ",;:" else 0.0)
            boxes.append(b)
            if pi + 1 < len(parts):
                joins.append(Join(0.0, True, 300.0))
            elif wi + 1 < len(words):
                nxt = words[wi + 1]
                glue = space
                if caps_run(word) and caps_run(nxt):
                    glue += CAPS_TRACK * st.em
                joins.append(Join(glue, nxt[0] not in NO_BREAK_BEFORE, 300.0 if nxt[0] == "(" else 0.0))
    return boxes, joins


def cjk_paragraph(text, st_cjk, st_lat, lang, px_mm):
    """zh / ja: one box per character, Latin runs whole; solid, a quarter em between CJK and Latin."""
    toks = []
    i = 0
    while i < len(text):
        c = text[i]
        if c == " ":
            toks.append(("sp", c))
            i += 1
        elif is_cjk(c):
            toks.append(("cjk", c))
            i += 1
        else:
            j = i
            while j < len(text) and text[j] != " " and not is_cjk(text[j]):
                j += 1
            toks.append(("lat", text[i:j]))
            i = j
    items = []                                  # (kind, text, space_before)
    sp = False
    for kind, s in toks:
        if kind == "sp":
            sp = True
            continue
        items.append((kind, s, sp))
        sp = False
    quarter = st_cjk.em / 4.0
    boxes, joins = [], []
    for k, (kind, s, _) in enumerate(items):
        if kind == "cjk":
            b = make_box([(s, st_cjk)], s, px_mm, cjk=True)
            nxt = items[k + 1][1] if k + 1 < len(items) else ""
            if s in CJK_CLOSE and nxt[:1] in CJK_PHRASE | CJK_CLOSE:
                b.w -= st_cjk.em / 2.0          # close up a pair of full-width marks
                b.trim = max(0.0, b.trim - st_cjk.em / 2.0)
            b.bonus = CJK_SENTENCE if s == "\u3002" else (CJK_CLAUSE if s in CJK_PHRASE else 0.0)
        else:
            b = make_box([(c, st_lat) for c in s], s, px_mm)
        boxes.append(b)
    for k in range(len(items) - 1):
        (ka, sa, _), (kb, sb, spb) = items[k], items[k + 1]
        a_end, b_start = sa[-1], sb[0]
        a_p = ka == "cjk" and a_end in CJK_PUNCT
        b_p = kb == "cjk" and b_start in CJK_PUNCT
        breakable = b_start not in CJK_NO_START and a_end not in CJK_NO_END
        if ka != kb and not a_p and not b_p:
            glue = quarter                      # CJK beside Latin (a table space becomes this quarter em)
        elif ka == "lat" and kb == "lat":
            glue = st_lat.adv(" ") if spb else 0.0
        else:
            glue = 0.0
        if ka == "lat" and b_start in CJK_OPEN:
            breakable = False                   # 3m (10ft) stays together
        joins.append(Join(glue, breakable, cjk_break_penalty(lang, ka, a_end, kb, b_start)))
    return boxes, joins


def _jclass(kind, c):
    if kind == "lat":
        return "D" if c.isdigit() else "L"
    if c in CJK_PUNCT:
        return "P"
    o = ord(c)
    if 0x3041 <= o <= 0x309F:
        return "H"
    if 0x30A1 <= o <= 0x30FA or o == 0x30FC:
        return "K"
    return "C"


def cjk_break_penalty(lang, ka, a, kb, b):
    """What a break between a and b costs beyond the slack. A number keeps its prefix and counter (yaku 3m, 4 fen);
    Japanese breaks freely only where a hiragana run meets kanji, katakana or Latin (a phrase's end), and a particle
    never leaves its word."""
    x, y = _jclass(ka, a), _jclass(kb, b)
    if x == "P" or y == "P":
        return 0.0
    if (x == "D" and y in "CHK") or (y == "D" and x in "CHK"):
        return 1500.0
    if lang != "ja":
        return 0.0
    if x == "H" and y in "KCLD":
        return 0.0
    if x in "LD" and y == "H":
        return 1500.0
    if x in "LD" or y in "LD":
        return 300.0
    return 600.0


def korean_paragraph(text, st_cjk, st_lat, px_mm):
    """ko: words split at spaces (the table's spacing kept), Hangul and marks in Noto Sans KR, Latin and digits in Heros."""
    words = text.split(" ")
    boxes, joins = [], []
    space = st_cjk.em / 4.0
    for wi, word in enumerate(words):
        pieces = [(c, st_lat if (c.isascii() and c.isalnum()) else st_cjk) for c in word]
        b = make_box(pieces, word, px_mm)
        hangul = [c for c in word if 0xAC00 <= ord(c) <= 0xD7A3]
        b.short = len(hangul) == 1 and len(word) == 1
        b.bonus = CJK_SENTENCE if word[-1] in ".!?" else (CJK_CLAUSE if word[-1] in ",;:" else 0.0)
        boxes.append(b)
        if wi + 1 < len(words):
            joins.append(Join(space, True))
    return boxes, joins


def break_lines(boxes, joins, measure, cjk):
    """Optimal breaks: fewest lines, then the sum of squared slack (mm) of every line but the last, plus penalties."""
    n = len(boxes)
    inf = float("inf")
    best, prev = [inf] * (n + 1), [-1] * (n + 1)
    best[0] = 0.0
    em = max(b.glyphs[0].st.em for b in boxes)
    for j in range(1, n + 1):
        if j < n and not joins[j - 1].breakable:
            continue
        w = 0.0
        for i in range(j - 1, -1, -1):
            w += boxes[i].w + (joins[i].glue if i < j - 1 else 0.0)
            if best[i] == inf:
                continue
            width = w - boxes[i].lead - boxes[j - 1].trim
            if width > measure + 1e-6:
                if j - i == 1:
                    fail("%r alone is wider than the measure (%.1f > %.1f mm)" % (boxes[i].text, width, measure))
                break
            cost = 1.0e6
            last = j == n
            if not last:
                slack = measure - width
                cost += slack * slack + joins[j - 1].penalty
                if boxes[j - 1].short:
                    cost += 2500.0
                cost -= boxes[j - 1].bonus
            elif i > 0:
                if cjk and width < 4.0 * em:
                    cost += 3000.0          # a CJK paragraph never ends on a scrap
                if not cjk and j - i == 1:
                    cost += 2500.0 if width < 12.0 else 900.0
                if not cjk and width < 0.25 * measure:
                    cost += 1200.0          # nor on a scrap of two short words
            total = best[i] + cost
            if total < best[j]:
                best[j], prev[j] = total, i
    if best[n] == inf:
        fail("no way to break %r" % "".join(b.text for b in boxes))
    lines, j = [], n
    while j > 0:
        lines.append((prev[j], j))
        j = prev[j]
    return lines[::-1]


def emit_line(boxes, joins, i, j, x_col, base):
    out = []
    x = x_col - boxes[i].lead
    for k in range(i, j):
        for g in boxes[k].glyphs:
            out.append(G(g.ch, g.st, x + g.x, base, g.dy))
        x += boxes[k].w
        if k < j - 1:
            x += joins[k].glue
    return out


def line_ink_bottom(glyphs, px_mm):
    return max(g.base + g.st.ink(g.ch, px_mm)[3] for g in glyphs)


# ------------------------------------------------------------------------------------------------------------- faces
def styles(code, k=1.0, kt=1.0):
    """The roles of one language: title, number, text (and the Latin styles beside CJK), the body at k, the title at kt."""
    hb, hr = face(HEROS_B), face(HEROS_R)
    BODY, TITLE = BODY_CAP * k, TITLE_CAP * kt
    s = {"kind": "latin"}
    if code == "ru":
        pb, pr = face(PT_B), face(PT_R)
        s.update(title=Style(pb, TITLE, track=TITLE_TRACK), num=Style(pb, BODY), text=Style(pr, BODY),
                 face_names="PT Sans Bold / Regular")
    elif code in CJK_REGION:
        reg = CJK_REGION[code]
        if reg == "SC":
            cb, cr = face(NOTO_SC, 700), face(NOTO_SC, 400)
        else:
            cb = face(os.path.join(CJK_SRC, "NotoSans%s-Bold.otf" % reg))
            cr = face(os.path.join(CJK_SRC, "NotoSans%s-Regular.otf" % reg))
        s.update(kind="ko" if code == "ko" else "cjk",
                 title=Style(hb, TITLE, track=TITLE_TRACK), num=Style(hb, BODY), text=Style(hr, BODY),
                 title_cjk=Style(cb, em_mm=TITLE * CJK_EM_OF_CAP, cjk=True),
                 text_cjk=Style(cr, em_mm=BODY * CJK_EM_OF_CAP, cjk=True),
                 face_names="Noto Sans %s 700 / 400 with Heros" % reg)
    else:
        s.update(title=Style(hb, TITLE, track=TITLE_TRACK), num=Style(hb, BODY), text=Style(hr, BODY),
                 face_names="TeX Gyre Heros Bold / Regular")
    return s


def set_title(text, s, px_mm):
    """The title on one line: Latin capitals letterspaced, the middle dot raised to the capitals' middle, CJK solid."""
    pieces = []
    for c in text:
        if s["kind"] != "latin" and is_cjk(c):
            pieces.append((c, s["title_cjk"]))
        else:
            pieces.append((c, s["title"]))
    glyphs, x = [], 0.0
    quarter = s["title_cjk"].em / 4.0 if s["kind"] != "latin" else 0.0
    for k, (c, st) in enumerate(pieces):
        if c == " " and k + 1 < len(pieces) and pieces[k + 1][1].cjk:
            x += quarter                         # the Latin-to-CJK gap: a quarter em
            continue
        dy = 0.0
        if c == MIDDOT:
            ink = st.ink(c, px_mm)
            dy = st.cap / 2.0 + (ink[1] + ink[3]) / 2.0
        glyphs.append(G(c, st, x, 0.0, dy))
        x += st.adv(c)
        if k + 1 < len(pieces):
            nc, nst = pieces[k + 1]
            if nst is st and not st.cjk:
                x += st.kern(c, nc) + st.track * st.em
    x -= 0.0
    return glyphs, x


def layout_face(code, lines, px_mm, ks=1.0, soft=False):
    """Positions of every glyph and rule of the face, in mm, with the body at scale ks; and the fit numbers. soft: an
    overflow returns None instead of stopping the run (the fill search)."""
    s = styles(code, ks, 1.0)
    title = lines[0]
    items = []
    for k, line in enumerate(lines[1:], 1):
        m = re.match(r"^(\d+) (.+)$", line)
        if not m or int(m.group(1)) != k:
            fail("%s item %d does not start with its number and a space: %r" % (code, k, line))
        items.append((m.group(1), typographic(m.group(2))))
    glyphs = []
    # title: at ks while it fits the measure, never below TITLE_CAP
    tg1, tw1 = set_title(title, s, px_mm)
    kt = max(1.0, min(ks, MEASURE / max(tw1, 1e-6) * 0.995))
    if kt != 1.0:
        s = styles(code, ks, kt)
    tg, tw = set_title(title, s, px_mm)
    tlead = tg[0].st.ink(tg[0].ch, px_mm)[0]
    t_base = MARGIN_T + TITLE_CAP * kt
    title_w = tw - tlead - trim_of(tg[-1], px_mm)
    if title_w > MEASURE + 1e-6:
        fail("%s title is %.2f mm on a %.1f mm measure" % (code, title_w, MEASURE))
    for g in tg:
        glyphs.append(G(g.ch, g.st, MARGIN_L - tlead + g.x, t_base, g.dy))
    rule_top = t_base + RULE_GAP * kt
    rules = [(MARGIN_L, rule_top, MARGIN_L + MEASURE, rule_top + RULE_W)]
    # items
    cjk = s["kind"] != "latin"
    pitch = PITCH * ks * (CJK_PITCH_K if cjk else 1.0)
    top_ink = (CJK_TOP * s["text_cjk"].em) if cjk else BODY_CAP * ks
    base = rule_top + RULE_W + RULE_TO_ITEMS + top_ink
    x_col = MARGIN_L + NUM_COL * ks
    measure = MEASURE - NUM_COL * ks
    per_item = []
    smallest = (s["text"].cap, s["text"])
    for num, text in items:
        if s["kind"] == "latin":
            boxes, joins = latin_paragraph(text, s["text"], code, px_mm)
        elif s["kind"] == "ko":
            boxes, joins = korean_paragraph(text, s["text_cjk"], s["text"], px_mm)
        else:
            boxes, joins = cjk_paragraph(text, s["text_cjk"], s["text"], code, px_mm)
        brk = break_lines(boxes, joins, measure, cjk)
        nst = s["num"]
        ng, _ = set_run([(c, nst) for c in num])
        nlead = lead_of(ng[0], px_mm)
        for g in ng:
            glyphs.append(G(g.ch, g.st, MARGIN_L - nlead + g.x, base, 0.0))
        texts = []
        for li, (i, j) in enumerate(brk):
            out = emit_line(boxes, joins, i, j, x_col, base)
            glyphs.extend(out)
            texts.append("".join(b.text + (" " if k < j - 1 and joins[k].glue > 0 else "") for k, b in
                                 enumerate(boxes[i:j], i)))
            last_glyphs = out
            if li + 1 < len(brk):
                base += pitch
        per_item.append(texts)
        base += pitch + ITEM_GAP * ks
    bottom = line_ink_bottom(last_glyphs, px_mm)
    limit = FACE_MM[1] - MARGIN_B
    if bottom > limit + 1e-6:
        if soft:
            return None
        fail("%s overflows the face: its text reaches %.2f mm, the limit is %.2f mm (remedies: the condensed face, then "
             "a tighter pitch; never a cut)" % (code, bottom, limit))
    fit = {"code": code, "lines": [len(t) for t in per_item], "texts": per_item, "bottom": bottom, "limit": limit,
           "title_w": title_w, "smallest_cap": s["text"].cap, "title_cap": TITLE_CAP * kt, "k": ks,
           "faces": s["face_names"]}
    return glyphs, rules, fit


# ------------------------------------------------------------------------------------------------------------ render
def _s2l(c):
    c /= 255.0
    return c / 12.92 if c <= 0.04045 else ((c + 0.055) / 1.055) ** 2.4


def _l2s(v):
    v = min(max(v, 0.0), 1.0)
    return 255.0 * (v * 12.92 if v <= 0.0031308 else 1.055 * v ** (1.0 / 2.4) - 0.055)


def ink_luts(stock, ink, density):
    """Coverage 0..255 to sRGB per channel: the solid is ink at `density` over the stock (an sRGB mix, the brief's
    colours), edges mixed in linear light (the area the ink covers)."""
    luts = []
    for ch in range(3):
        p = stock[ch]
        solid = p + density * (ink[ch] - p)
        pl, sl = _s2l(p), _s2l(solid)
        luts.append([int(round(_l2s(pl + (sl - pl) * (c / 255.0)))) for c in range(256)])
    return luts


def fill_rect(mask, x0, y0, x1, y1):
    """An axis-aligned rectangle (canvas px, floats) with exact edge coverage."""
    d = ImageDraw.Draw(mask)
    ix0, iy0, ix1, iy1 = int(math.floor(x0)), int(math.floor(y0)), int(math.ceil(x1)), int(math.ceil(y1))
    for yy in range(iy0, iy1):
        cy = min(y1, yy + 1) - max(y0, yy)
        if cy <= 0:
            continue
        if ix1 - ix0 <= 2:
            for xx in range(ix0, ix1):
                cx = min(x1, xx + 1) - max(x0, xx)
                if cx > 0:
                    d.point((xx, yy), fill=int(round(255 * cx * cy)))
            continue
        cl = min(x1, ix0 + 1) - max(x0, ix0)
        cr = min(x1, ix1) - max(x0, ix1 - 1)
        d.point((ix0, yy), fill=int(round(255 * cl * cy)))
        d.point((ix1 - 1, yy), fill=int(round(255 * cr * cy)))
        d.line([(ix0 + 1, yy), (ix1 - 2, yy)], fill=int(round(255 * cy)))


def render(size_px, px_mm, glyphs, rules, stock, ink, density=INK_DENSITY, spread=SPREAD):
    """Draw glyphs and rules (mm) as ink coverage on a 4x canvas, spread the ink a hair, reduce, colour."""
    w, h = size_px
    pxx, pxy = px_mm
    mask = Image.new("L", (w * SS, h * SS), 0)
    d = ImageDraw.Draw(mask)
    for g in glyphs:
        if g.ch in (" ", NBSP):
            continue
        f = g.st.f.font(g.st.em * pxx * SS)
        d.text((g.x * pxx * SS, (g.base - g.dy) * pxy * SS), g.ch, font=f, fill=255, anchor="ls")
    for (x0, y0, x1, y1) in rules:
        fill_rect(mask, x0 * pxx * SS, y0 * pxy * SS, x1 * pxx * SS, y1 * pxy * SS)
    if spread:
        mask = mask.filter(ImageFilter.MaxFilter(3)).filter(ImageFilter.GaussianBlur(1.0))
    cov = mask.reduce(SS)
    luts = ink_luts(stock, ink, density)
    return Image.merge("RGB", [cov.point(l) for l in luts])


# ------------------------------------------------------------------------------------------------------- small prints
def centred_line(text, st, px_mm, track, width_mm):
    """A line set with kerning and `track` em, the middle dot raised; returns (glyphs at x from the ink's left, ink width)."""
    glyphs, x = [], 0.0
    for k, c in enumerate(text):
        dy = 0.0
        if c == MIDDOT:
            ink = st.ink(c, px_mm)
            dy = st.cap / 2.0 + (ink[1] + ink[3]) / 2.0
        glyphs.append(G(c, st, x, 0.0, dy))
        x += st.adv(c)
        if k + 1 < len(text):
            x += st.kern(c, text[k + 1]) + track * st.em
    left = st.ink(text[0], px_mm)[0]
    right = x - st.adv(text[-1]) + st.ink(text[-1], px_mm)[2]
    return glyphs, left, right


def place_centred(lines, px_mm, size_mm, pitch, track):
    """lines: [(text, Style)] centred on the canvas, the block centred by its capitals."""
    out = []
    cap0 = lines[0][1].cap
    block = cap0 + pitch * (len(lines) - 1)
    base = (size_mm[1] - block) / 2.0 + cap0
    for text, st in lines:
        g, left, right = centred_line(text, st, px_mm, track, size_mm[0])
        x0 = (size_mm[0] - (right - left)) / 2.0 - left
        for q in g:
            out.append(G(q.ch, q.st, x0 + q.x, base, q.dy))
        base += pitch
    return out


def make_back():
    px_mm = (BACK_PX[0] / FACE_MM[0], BACK_PX[1] / FACE_MM[1])
    st = Style(face(HEROS_B), BACK_CAP)
    glyphs = place_centred([(t, st) for t in BACK_TEXT], px_mm[0], FACE_MM, BACK_CAP * 1.9, 0.06)
    return render(BACK_PX, px_mm, glyphs, [], BACK_STOCK, BACK_INK, density=1.0)


def make_plate():
    px_mm = (PLATE_PX[0] / PLATE_MM[0], PLATE_PX[1] / PLATE_MM[1])
    f = face(HEROS_CN_B)
    track = 0.05
    cap = PLATE_CAP_MAX
    while True:
        st = Style(f, cap)
        _, left, right = centred_line(PLATE_TEXT, st, px_mm[0], track, PLATE_MM[0])
        if right - left <= PLATE_MM[0] - 2 * PLATE_SIDE or cap < 1.0:
            break
        cap = round(cap - 0.05, 2)
    glyphs = place_centred([(PLATE_TEXT, st)], px_mm[0], PLATE_MM, 0.0, track)
    return render(PLATE_PX, px_mm, glyphs, [], PLATE_GREY, PLATE_INK, density=1.0), cap, right - left


def make_label():
    """A 1990 rating label: the maker's name letterspaced over a hairline, the rating under it, all inside a thin frame;
    1.4 mm condensed capitals (Heros Cn), Hz as the unit is written."""
    px_mm = (LABEL_PX[0] / LABEL_MM[0], LABEL_PX[1] / LABEL_MM[1])
    b = Style(face(HEROS_CN_B), LABEL_CAP)
    r = Style(face(HEROS_CN_R), LABEL_CAP)
    W, H = LABEL_MM
    fi, fw = LABEL_FRAME_IN, LABEL_FRAME_W
    top, bottom = fi + fw, H - fi - fw                        # inside the frame
    rule_y = top + (bottom - top) * 0.30                      # the hairline's top edge
    glyphs = []
    head = place_centred([(LABEL_LINES[0], b)], px_mm[0], (W, rule_y - top), 0.0, 0.28)
    for g in head:
        glyphs.append(G(g.ch, g.st, g.x, g.base + top, g.dy))
    body_top = rule_y + LABEL_RULE_W
    body = [(LABEL_LINES[1], b), (LABEL_LINES[2], b), (LABEL_LINES[3], r)]
    for g in place_centred(body, px_mm[0], (W, bottom - body_top), LABEL_CAP * 2.1, 0.08):
        glyphs.append(G(g.ch, g.st, g.x, g.base + body_top, g.dy))
    pad = 2.2
    rules = [(fi, fi, W - fi, fi + fw), (fi, H - fi - fw, W - fi, H - fi),
             (fi, fi, fi + fw, H - fi), (W - fi - fw, fi, W - fi, H - fi),
             (fi + fw + pad, rule_y, W - fi - fw - pad, rule_y + LABEL_RULE_W)]
    return render(LABEL_PX, px_mm, glyphs, rules, LABEL_STOCK, INK)


# ------------------------------------------------------------------------------------------------------------- grain
def make_grain():
    """The coated board's formation as a height field: overlapping soft flocs 0.9-2.4 mm across (Gaussian, 1.25 x longer
    along the card, the machine direction) over a faint cockle of 4-9 mm, periodic over the face (u 127 mm, v 76.2 mm),
    turned to a tangent-space normal over the face's UV. RMS tilt 3.5 degrees in the map; the material scales it
    (_BumpScale 0.35). Seeded, pure Python: the same bytes on every run."""
    n = GRAIN_PX
    wu, wv = FACE_MM
    du, dv = wu / n, wv / n                                   # mm per texel along u and down the rows
    rnd = random.Random(20261204)
    hf = [[0.0] * n for _ in range(n)]
    for count, rmin, rmax, amp in ((2600, 0.9, 2.4, 1.0), (120, 4.0, 9.0, 0.12)):
        for _ in range(count):
            cx, cy = rnd.random() * wu, rnd.random() * wv
            r = rmin * (rmax / rmin) ** rnd.random()
            a = (rnd.random() * 2.0 - 1.0) * amp * r
            ru = r * 1.25
            iu, iv = int(math.ceil(2.6 * ru / du)), int(math.ceil(2.6 * r / dv))
            x0, y0 = int(math.floor(cx / du - 0.5)), int(math.floor(cy / dv - 0.5))
            for jy in range(y0 - iv, y0 + iv + 2):
                ey = ((jy + 0.5) * dv - cy) / r
                ey2 = ey * ey
                if ey2 > 6.76:
                    continue
                row = hf[jy % n]
                for jx in range(x0 - iu, x0 + iu + 2):
                    ex = ((jx + 0.5) * du - cx) / ru
                    q = ex * ex + ey2
                    if q < 6.76:
                        row[jx % n] += a * math.exp(-0.5 * q)
    gx = [[(hf[y][(x + 1) % n] - hf[y][(x - 1) % n]) / (2 * du) for x in range(n)] for y in range(n)]
    gy = [[(hf[(y - 1) % n][x] - hf[(y + 1) % n][x]) / (2 * dv) for x in range(n)] for y in range(n)]   # +v is up
    rms = math.sqrt(sum(gx[y][x] ** 2 + gy[y][x] ** 2 for y in range(n) for x in range(n)) / (n * n))
    k = math.tan(math.radians(GRAIN_TILT)) / rms
    img = Image.new("RGB", (n, n))
    px = img.load()
    for y in range(n):
        for x in range(n):
            sx, sy = -gx[y][x] * k, -gy[y][x] * k
            inv = 1.0 / math.sqrt(sx * sx + sy * sy + 1.0)
            px[x, y] = (int(round((sx * inv * 0.5 + 0.5) * 255)), int(round((sy * inv * 0.5 + 0.5) * 255)),
                        int(round((inv * 0.5 + 0.5) * 255)))
    return img


# -------------------------------------------------------------------------------------------------------------- main
def fit_report(fits):
    out = ["# phone_card_print fit (gen_phone_card_print.py): face 127.0 x 76.2 mm, measure %.1f mm (items %.1f), "
           "text limit %.1f mm from the top" % (MEASURE, MEASURE - NUM_COL, FACE_MM[1] - MARGIN_B),
           "# code     lines (title + items)        height used of 76.2 mm   smallest cap        faces",
           "# (the line lists below show each item as broken; ~ marks a no-break space)"]
    for f in fits:
        cap_px = f["smallest_cap"] * FACE_PX[0] / FACE_MM[0]
        out.append("%-8s 1 + %-26s %5.1f mm (limit %.1f)    %4.1f px = %.2f mm    %s" % (
            f["code"], "%d = %s" % (sum(f["lines"]), "/".join(str(n) for n in f["lines"])), f["bottom"], f["limit"],
            cap_px, f["smallest_cap"], f["faces"]))
    out.append("")
    for f in fits:
        out.append("[%s] k %.2f: body caps %.2f mm, title caps %.2f mm; title %.1f of %.1f mm" % (
            f["code"], f["k"], f["smallest_cap"], f["title_cap"], f["title_w"], MEASURE))
        for k, texts in enumerate(f["texts"], 1):
            for li, t in enumerate(texts):
                out.append("  %s %s" % (str(k) if li == 0 else " ", t.replace(NBSP, "~")))
    out.append("")
    out.append("ALL LANGUAGES FIT")
    return "\n".join(out) + "\n"


def save_png(img, path):
    os.makedirs(os.path.dirname(path), exist_ok=True)
    img.save(path, optimize=True)
    print("wrote", path, img.size)


def main(argv):
    out_root, fit_path, only = os.path.join("Assets", "Resources"), None, None
    args = list(argv)
    while args:
        a = args.pop(0)
        if a == "--fit":
            fit_path = args.pop(0)
        elif a == "--only":
            only = set(args.pop(0).split(","))
        else:
            out_root = a
    if not os.path.isfile(CATALOG):
        fail("missing " + CATALOG + " (run from the project root)")
    english = card_lines()
    px_mm = FACE_PX[0] / FACE_MM[0]
    px_xy = (px_mm, FACE_PX[1] / FACE_MM[1])
    fits = []
    for code in ("en",) + CODES:
        if only and code not in only:
            continue
        lines = card_words(code, english)
        got = None
        n = int(round((FILL_MAX - 1.0) / FILL_STEP))
        for i in range(n, -1, -1):
            got = layout_face(code, lines, px_mm, 1.0 + i * FILL_STEP, soft=True)
            if got is not None:
                break
        glyphs, rules, fit = got if got is not None else layout_face(code, lines, px_mm)
        if fit["smallest_cap"] < CLOSEUP_CAP - 1e-6:
            fail("%s is set at %.2f mm caps, under the %.2f mm the close-up frames for (FrontRoomsPhoneSetShot.CapMm): lower "
                 "CapMm there first, then CLOSEUP_CAP here" % (code, fit["smallest_cap"], CLOSEUP_CAP))
        fits.append(fit)
        img = render(FACE_PX, px_xy, glyphs, rules, STOCK, INK)
        rel = os.path.join("Print", "PhoneCard", "phone_card_print.png")
        path = os.path.join(out_root, rel) if code == "en" else os.path.join(out_root, "WorldText", code, rel)
        save_png(img, path)
    if not only or "en" in only:
        # The card's back is 平面视觉's art since 2026-12-09 (Red 17:15, 平面视觉's chat: "下载日韩手写体，然后按照推荐A"; VL570:
        # W/iconography/localization/phone_card/phone_card_back.png); make_back() is the old stand-in and is no longer written.
        plate, cap, width = make_plate()
        print("plate: HALVERSON VISITOR at %.2f mm caps, %.2f mm wide" % (cap, width))
        save_png(plate, os.path.join(out_root, "Print", "PhoneCard", "phone_cradle_plate.png"))
        save_png(make_label(), os.path.join(out_root, "Print", "PhoneCard", "phone_xf_label.png"))
        save_png(make_grain(), os.path.join(out_root, "Print", "PhoneCard", "phone_card_grain_n.png"))
    report = fit_report(fits)
    sys.stdout.write(report)
    if fit_path:
        with open(fit_path, "w", encoding="utf-8", newline="\n") as f:
            f.write(report)
        print("wrote", fit_path)


if __name__ == "__main__":
    main(sys.argv[1:])
