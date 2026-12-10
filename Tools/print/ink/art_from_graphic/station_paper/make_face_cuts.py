"""Three small cuts of faces on disk, so Pillow's basic layout can reach glyphs that sit behind an OpenType feature (平面视觉).
  faces/NotoSerifJP-Regular-Halfwidth.otf, faces/NotoSerifKR-Regular-Halfwidth.otf
      A 1990 Japanese or Korean word processor prints kana, kanji and Hangul full width and its one-byte characters (figures, Latin
      initials, the period, the space) half width. Noto Serif JP / KR carry those half-width forms (500 units wide) behind the feature
      hwid; these cuts hold only them, at their ASCII code points.
  faces/TypedCyrillic-PlainZero.ttf
      PT Mono with its plain zero (the glyph zero.alt, behind aalt) at the code point of 0: a typewriter's zero has no slash. Nothing
      else changes. The cut is named without ParaType's reserved font names.
  faces/HeadKerning.json (RT7, 12-09)
      The pair kerning of the four Latin and Cyrillic head faces (TeX Gyre Heros Bold and Cn Bold, PT Sans Bold and Narrow Bold), read
      from their GPOS kern feature for the capitals, figures and the few marks a sign sets: Pillow's basic layout reads no GPOS, so the
      tent card would print AT and ОТМЕТЬТЕСЬ unkerned. Only the tent card uses it; the other cells keep their unkerned setting.
All three cuts are SIL OFL 1.1 as their sources, the kerning is read from faces under the OFL or the GUST Font License, and none of it
is shipped: only pixels baked from them are.
They are written to FACES (W/iconography/station_paper_lang/faces/), outside the repository, wherever this script runs from.
Run with the fontTools Python, isolated (it opens a face from fonts_world):  /usr/local/bin/python3 -I -B make_face_cuts.py
Deterministic: the same sources give the same bytes (head.modified is kept from the source; the kerning is written sorted)."""
import json, os, sys
sys.path.insert(0, "/Users/redwang/FrontRoomsInteractionWork/settings/localization/fonts/wheel/fonttools-4.68.0-py3-none-any.whl")
from fontTools import subset
from fontTools.ttLib import TTFont
from fontTools.ttLib.tables._c_m_a_p import cmap_format_4

HERE = os.path.dirname(os.path.abspath(__file__))
FACES = os.path.expanduser("~/FrontRoomsVisualWork/iconography/station_paper_lang/faces/")   # make_face_cuts.py's cuts and kerning: never in the repository
SRC = os.path.expanduser("~/FrontRoomsInteractionWork/settings/localization/fonts/src/")
FW = os.path.expanduser("~/FrontRoomsVisualWork/iconography/fonts_world/")
P90 = "/Users/redwang/Desktop/ArtCenter/Fall26T7/EGAM-401A-01 Individual Game Project/Frontrooms3D/Assets/Fonts/Period1990/"
ASCII = range(0x20, 0x7F)
# What a sign sets in capitals: A-Z, the Latin-1 and Latin Extended-A capitals, Cyrillic Ѐ-Я, figures and a few marks.
SIGN = ([chr(c) for c in range(0x41, 0x5B)] + [chr(c) for c in range(0xC0, 0xDF) if c != 0xD7]
        + [chr(c) for c in range(0x100, 0x180) if chr(c).isupper()] + ["\u0178", "\u0152"]
        + [chr(c) for c in range(0x400, 0x430)] + [chr(c) for c in range(0x30, 0x3A)] + list("-.,:'\u2019/()"))


def lookups(font, tag):
    gsub = font["GSUB"].table
    idx = sorted({i for fr in gsub.FeatureList.FeatureRecord if fr.FeatureTag == tag for i in fr.Feature.LookupListIndex})
    return [getattr(st, "ExtSubTable", st) for i in idx for st in gsub.LookupList.Lookup[i].SubTable]


def rename(font, family, src):
    for rec in font["name"].names:
        if rec.nameID in (1, 4, 16): rec.string = family
        if rec.nameID == 6: rec.string = family.replace(" ", "")
        if rec.nameID == 3: rec.string = family + " (cut from " + os.path.basename(src) + ")"


def save(font, dst, modified, what):
    font["head"].modified = modified
    font.recalcTimestamp = False
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    font.save(dst)
    print(dst, os.path.getsize(dst), "bytes:", what)


def halfwidth(src, dst, family):
    font = TTFont(src)
    modified = font["head"].modified
    cmap, half = font.getBestCmap(), {}
    for st in lookups(font, "hwid"):
        if hasattr(st, "mapping"): half.update(st.mapping)
    target = {cp: half[cmap[cp]] for cp in ASCII if cp in cmap and cmap[cp] in half}
    missing = [chr(cp) for cp in ASCII if cp not in target]
    assert not missing, missing
    opt = subset.Options()
    opt.layout_features = []; opt.notdef_outline = True; opt.name_IDs = [0, 1, 2, 3, 4, 5, 6, 13, 14]; opt.drop_tables += ["vhea", "vmtx", "VORG", "BASE"]
    sub = subset.Subsetter(opt)
    sub.populate(glyphs=sorted(set(target.values())))
    sub.subset(font)
    widths = {font["hmtx"].metrics[g][0] for g in target.values()}
    assert widths == {500}, widths
    t = cmap_format_4(4); t.platformID, t.platEncID, t.language = 3, 1, 0
    t.cmap = dict(target)
    font["cmap"].tables = [t]
    rename(font, family, src)
    save(font, dst, modified, f"{len(target)} half-width characters at 500 units")


def plain_zero(src, dst, family):
    font = TTFont(src)
    modified = font["head"].modified
    alt = {}
    for st in lookups(font, "aalt"):
        if hasattr(st, "mapping"): alt.update(st.mapping)
        if hasattr(st, "alternates"): alt.update({k: v[0] for k, v in st.alternates.items()})
    assert alt.get("zero") == "zero.alt", alt.get("zero")
    assert font["hmtx"].metrics["zero.alt"][0] == font["hmtx"].metrics["zero"][0]
    n = 0
    for t in font["cmap"].tables:
        if t.cmap.get(0x30) == "zero": t.cmap[0x30] = "zero.alt"; n += 1
    assert n, "no cmap had the zero"
    rename(font, family, src)
    save(font, dst, modified, "0 is zero.alt, the plain zero")


def pair_kerning(font, script):
    """The kern lookups of one script, each a list of its pair subtables made quick to ask: (format, coverage {glyph: index}, pairs
    {left: {right: x advance}} for format 1, or (class 1 {glyph: class}, class 2 {glyph: class}, records) for format 2)."""
    gpos = font["GPOS"].table
    recs = [s for s in gpos.ScriptList.ScriptRecord if s.ScriptTag == script] or [s for s in gpos.ScriptList.ScriptRecord if s.ScriptTag == "DFLT"]
    idx = set()
    for s in recs:
        for fi in s.Script.DefaultLangSys.FeatureIndex:
            fr = gpos.FeatureList.FeatureRecord[fi]
            if fr.FeatureTag == "kern": idx.update(fr.Feature.LookupListIndex)
    adv = lambda v: (getattr(v, "XAdvance", 0) or 0) if v is not None else 0
    tables = []
    for i in sorted(idx):
        subs = []
        for st in gpos.LookupList.Lookup[i].SubTable:
            st = getattr(st, "ExtSubTable", st)
            assert st.LookupType == 2, "not a pair lookup"
            cov = {g: k for k, g in enumerate(st.Coverage.glyphs)}
            if st.Format == 1:
                subs.append((1, cov, {g: {r.SecondGlyph: adv(r.Value1) for r in st.PairSet[k].PairValueRecord} for g, k in cov.items()}))
            else:
                subs.append((2, cov, (st.ClassDef1.classDefs, st.ClassDef2.classDefs,
                                      [[adv(c2.Value1) for c2 in c1.Class2Record] for c1 in st.Class1Record])))
        tables.append(subs)
    return tables


def kern_value(tables, g1, g2):
    """The pair's kerning as a shaper applies it: within a lookup the first subtable that takes the pair decides (format 1: the pair
    is listed; format 2: the left glyph is covered, class 0 included); the lookups add up."""
    total = 0
    for subs in tables:
        for fmt, cov, data in subs:
            if g1 not in cov: continue
            if fmt == 1:
                if g2 not in data[g1]: continue
                total += data[g1][g2]
            else:
                c1, c2, rec = data
                total += rec[c1.get(g1, 0)][c2.get(g2, 0)]
            break
    return total


def kerning(faces, dst):
    out = {"note": "pair kerning (GPOS kern) of the head faces for the capitals a sign sets; units of the face's em (upm). "
                   "make_face_cuts.py writes it; build_atlas_lang.py's tent card reads it.", "faces": {}}
    for path, script in faces:
        font = TTFont(path)
        cmap = font.getBestCmap()
        chars = [c for c in SIGN if ord(c) in cmap]
        tables = pair_kerning(font, script)
        pairs = {}
        for a in chars:
            for b in chars:
                v = kern_value(tables, cmap[ord(a)], cmap[ord(b)])
                if v: pairs[a + b] = v
        out["faces"][os.path.basename(path)] = {"script": script, "upm": font["head"].unitsPerEm, "pairs": dict(sorted(pairs.items()))}
        print(os.path.basename(path), script, len(chars), "characters,", len(pairs), "kerned pairs")
    os.makedirs(os.path.dirname(dst), exist_ok=True)
    with open(dst, "w", encoding="utf-8", newline="\n") as f:
        json.dump(out, f, ensure_ascii=False, indent=0, sort_keys=True)
        f.write("\n")
    print(dst, os.path.getsize(dst), "bytes")


if __name__ == "__main__":
    halfwidth(SRC + "NotoSerifJP-Regular.otf", FACES + "NotoSerifJP-Regular-Halfwidth.otf", "Noto Serif JP Halfwidth")
    halfwidth(SRC + "NotoSerifKR-Regular.otf", FACES + "NotoSerifKR-Regular-Halfwidth.otf", "Noto Serif KR Halfwidth")
    plain_zero(FW + "ptmono/PTM55FT.ttf", FACES + "TypedCyrillic-PlainZero.ttf", "Typed Cyrillic Plain Zero")
    kerning([(P90 + "TeXGyre/texgyreheros-bold.otf", "latn"), (P90 + "TeXGyre/texgyreheroscn-bold.otf", "latn"),
             (FW + "ptsans/PT_Sans-Web-Bold.ttf", "cyrl"), (FW + "ptsans/PT_Sans-Narrow-Web-Bold.ttf", "cyrl")],
            FACES + "HeadKerning.json")
