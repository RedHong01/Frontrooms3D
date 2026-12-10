"""Every character the station paper sets must be in the face that sets it (平面视觉): reads each face's cmap with fontTools and lists
what is missing per language and role. Run isolated with the fontTools Python:  /usr/local/bin/python3 -I -B check_coverage.py
(writes nothing; prints the table that README.md quotes).
RT7 (12-09): all ten languages, English included, and the tent card's row (TENT: its head and instruction; the " · " is not printed
and the arrow is constructed, so neither needs a glyph).
Final hands (12-09): ja Yomogi and ko Nanum Pen Script write their own initials and figures, so each is checked for every character of
its hand; and a character must map to a glyph with ink (a TrueType glyph with contours), not to an empty one: Nanum Pen Script names its
Hangul .notdef.NNNN, so the name alone proves nothing. A missing or empty glyph is reported, never drawn from another face."""
import os, sys
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
sys.path.insert(0, "/Users/redwang/FrontRoomsInteractionWork/settings/localization/fonts/wheel/fonttools-4.68.0-py3-none-any.whl")
from fontTools.ttLib import TTFont
from words95 import words, TENT

ROOT = "/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D"
P90 = ROOT + "/Assets/Fonts/Period1990/"
FW = os.path.expanduser("~/FrontRoomsVisualWork/iconography/fonts_world/")
SRC = os.path.expanduser("~/FrontRoomsInteractionWork/settings/localization/fonts/src/")
LIB = os.path.expanduser("~/Library/Fonts/")
HERE = os.path.dirname(os.path.abspath(__file__))
CUTS = os.path.expanduser("~/FrontRoomsVisualWork/iconography/station_paper_lang/faces/")    # make_face_cuts.py's cuts: never in the repository
CAVEAT = FW + "caveat/Caveat[wght].ttf"
HEROS = [P90 + "TeXGyre/texgyreheros-bold.otf", P90 + "TeXGyre/texgyreheroscn-bold.otf"]
LATIN = {"head": HEROS, "typed": [P90 + "CourierPrime/CourierPrime-Regular.ttf"], "hand": [LIB + "RockSalt.ttf"]}
# per role the faces that set it, as build_atlas_lang.py has them; "abc" faces set a role's one-byte characters (and Cyrillic)
FACES = {
    "en": LATIN, "de": LATIN, "fr": LATIN, "es": LATIN, "pt-BR": LATIN,
    "zh-Hans": {"head": [LIB + "NotoSansSC-VariableFont_wght.ttf"], "typed": [FW + "zhuque/x/ZhuqueFangsong-Regular.ttf"], "hand": [FW + "longcang/LongCang-Regular.ttf"]},
    "ru": {"head": [FW + "ptsans/PT_Sans-Web-Bold.ttf", FW + "ptsans/PT_Sans-Narrow-Web-Bold.ttf"], "typed": [CUTS + "TypedCyrillic-PlainZero.ttf"], "hand": [CAVEAT]},
    "zh-Hant": {"head": [SRC + "NotoSansTC-Bold.otf"], "typed": [SRC + "NotoSerifTC-Regular.otf"], "hand": [LIB + "LXGWWenKaiMonoTC-Light.ttf"], "hand abc": [CAVEAT]},
    "ja": {"head": [SRC + "NotoSansJP-Bold.otf"], "typed": [SRC + "NotoSerifJP-Regular.otf"], "typed abc": [CUTS + "NotoSerifJP-Regular-Halfwidth.otf"],
           "hand": [FW + "yomogi/Yomogi-Regular.ttf"]},
    "ko": {"head": [SRC + "NotoSansKR-Bold.otf"], "typed": [SRC + "NotoSerifKR-Regular.otf"], "typed abc": [CUTS + "NotoSerifKR-Regular-Halfwidth.otf"],
           "hand": [FW + "nanumpen/NanumPenScript-Regular.ttf"]},
}
HEAD = ["DATE", "NAME", "COMPANY", "VISITING", "TIME IN", "TIME OUT", "KEY NO.", "OUT", "IN", "INIT.", TENT, "KEY CONTROL", "ALL KEYS MUST BE SIGNED OUT",
        "PHONE LIST", "POST ORDERS"]
NOT_SET = {" ", "\u00b7", "\u2192"}                         # the tent card's split and its constructed arrow print no glyph
TYPED = ["NIGHT DESK", "ON DUTY D.K.", "TOUR 1 COMPLETE  ALL SECURE", "BLDG SVCS CALLED  LAMPS OUT STOCK RM 3", "TOUR 3", "FIRE", "POLICE", "SECURITY DESK",
         "FRONT OFFICE", "MAILROOM", "BLDG SVCS", "BOILER RM", "CONTROL RM"]
HAND = ["COURIER", "COPIER SVC", "HVAC SVC", "WATER SVC", "OFFICE SUPPLY", "PEST CONTROL", "VENDING", "MAILROOM", "RM 214", "BLDG SVCS", "FRONT OFFICE",
        "STOCK RM 3", "RM 118", "STAIR A"]
FIXED = {"typed": "0123456789 .DK", "hand": "0123456789 .\"TRLHBOMCJPSVADNWGF", "head": ""}

if __name__ == "__main__":
    bad = 0
    for lang, roles in FACES.items():
        w = words(lang) if lang != "en" else {k: k for k in HEAD + TYPED + HAND}
        for role, keys in (("head", HEAD), ("typed", TYPED), ("hand", HAND)):
            miss = [k for k in keys if k not in w]
            if miss: print(lang, role, "NO WORD FOR", miss); bad += 1
            chars = (set("".join(w[k] for k in keys if k in w)) | set(FIXED[role])) - NOT_SET
            abc = {c for c in chars if ord(c) < 0x2E80} if role + " abc" in roles else set()
            for part, some in ((role, chars - abc), (role + " abc", abc)):
                for path in roles.get(part, []):
                    font = TTFont(path, lazy=True); cmap = font.getBestCmap()
                    gone = sorted(c for c in some if ord(c) not in cmap)
                    glyf = font["glyf"] if "glyf" in font else None          # TrueType outlines: a mapped glyph must carry ink
                    empty = sorted(c for c in some if glyf is not None and ord(c) in cmap and glyf[cmap[ord(c)]].numberOfContours == 0)
                    print(f"{lang:8} {part:9} {os.path.basename(path):36} {len(some):3} characters, missing: {''.join(gone) or 'none'}"
                          + (f", EMPTY: {''.join(empty)}" if empty else ""))
                    bad += bool(gone) + bool(empty)
    print("ALL COVERED" if not bad else f"{bad} PROBLEMS")
