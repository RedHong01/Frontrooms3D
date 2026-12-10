"""Terminal faces for zh-Hans, zh-Hant, ja and ko (W18): the full-width 16 x 16 glyphs and the big type (平面视觉).

Red, 2026-11-03 (叙事设计 chat): "...也就是所有的diegetic narratives 需要adapt 语言的变化。" The office terminal is VGA text
mode, 80 x 25 cells of 9 x 16 dots, drawn from C20 (face_c20.py). A 1990 CJK DOS kept that grid, drew Latin half-width at
8 x 16 and an ideograph, a kana or a Hangul syllable full-width at 16 x 16 across two cells
(research/localization/WORLD_TYPE.md 3b). This file cuts one face per language to the characters its terminal files use
and writes it in the layout FrontRoomsTerminalFace.cs reads (its summary, AddLanguage):

  <code>.png   128 px wide, white ink on black: slot k (8 x 16) at x = (k % 16) * 8, y = (k // 16) * 16; a full-width
               glyph takes an even slot pair, so the atlas reads as a grid of 16 x 16 glyphs, eight a row; the big-type
               bands sit below the slots
  <code>.json  {"half": "", "wide": "<the full-width characters in slot order>", "big": [{"role", "mode": "halfblock",
               "chars", "w", "h", "top", "perRow"}]}

ASCII and the box glyphs stay C20's (slots 0-255); nothing here redraws them.

The characters (read live from the project, so a changed content set is one re-run):
  - every string of Assets/Resources/WorldText/<code>/Terminal/Content/*.json except "_about";
  - what the tokens become: the weekday and month words FrontRoomsTerminalContent.cs fills in for the language (read
    from that file's arrays and switches), digits, the US date and clock;
  - nothing else: row 25's key names are ASCII and CP437 arrows.

The faces (SIL OFL 1.1 or public domain; only pixels are shipped):
  zh-Hans, zh-Hant  GNU Unifont 16 x 16 (the WenQuanYi bitmap Song, close to HZK16)
  ja                Shinonome 16 gothic (東雲, public domain), read from its .bit source; its half-width katakana
                    (JIS X 0201) if a string ever uses them
  ko                Neo둥근모 16 (from the 1990s DOS 둥근모꼴 bitmap)
  anything a face lacks comes from Unifont, so no box ever shows (the run lists each one).
Outline fonts are read with fontTools and sampled at each pixel's centre: a hinting rasteriser is not trusted with them
(Pillow's FreeType closed the gaps of 31 Neo둥근모 syllables).

The 15-row body (fit15): the terminal's line is 16 dots with no leading, and two thirds of Unifont's and half of
Shinonome's glyphs print in all 16 rows (they were drawn for lines with leading), so every line would touch the next.
A face for a 16-dot line keeps a row free: here a glyph that prints in row 15 gives up one row where its strokes only
pass through, or moves up a row when it is a low mark; a glyph too dense for that keeps its 16 rows (the run lists
them). The glyphs then stand in rows 0-14, two rows over and two under C20's capitals. Neo둥근모's syllables already
stand in rows 1-13. (Recalled, not read for this work: ETen's Big5 screen face was 15 dots tall.)

zh-Hant sets 、 。 ， ； ： in the middle of the body, as Taiwan sets them (Unifont draws them low and left, the GB way).

Big type (MAIN's headline and second line; WORLD_TYPE.md 3b): a pixel glyph drawn with half blocks, a column a pixel and
two pixel rows a cell. Headline Fusion Pixel 12 px (12 columns x 6 rows, at most 6 characters), second line Fusion Pixel
10 px (10 x 5, at most 7), the language's own file of each. A band holds the characters of main.headline, main.second
and main.secondNone of every content set, with the ten digits for {UNREAD}. A digit or a Latin letter in such a line
stands in the full-width cell as the face's full-width form; the space is an empty cell.

Run: /usr/local/bin/python3 -I face_cjk.py [out_dir] [--main <Frontrooms3D>] [--fonts <dir>] [--fusion <dir>]
                                            [--fonttools <wheel or folder>] [--dump <file>] [--as-drawn]
  out_dir      default ~/FrontRoomsVisualWork/iconography/terminal_faces/out_cjk (outside the project)
  --main       the Unity project; default: two folders above this file when it sits in Tools/terminal_face
  --fonts      the world faces' folder, default ~/FrontRoomsVisualWork/iconography/fonts_world
  --fusion     Fusion Pixel's folder, default ~/Library/Fonts/Fusion-Pixel-Font
  --fonttools  where fontTools is when Python does not have it (it needs Python 3.11 or later); default the
               localization line's wheel, ~/FrontRoomsInteractionWork/settings/localization/fonts/wheel/
  --dump       also write every glyph as text rows (verify_cjk.py and fit_look.py in the work folder read it)
  --as-drawn   the faces' own 16-row glyphs, without the 15-row body (for the comparison sheet only; do not ship;
               it needs its own out_dir)
-I keeps Python away from the font folders (they hold downloads). No Pillow: the PNG is written here.
Then copy <out_dir>/<code>.png and <code>.json to Assets/Resources/Terminal/Faces/ (the PNG's .meta as de.png.meta:
readable, point, uncompressed, no mips, no power-of-two scaling). The run ends with "problems: 0" or lists each one and
exits 1: a word too long for its line, a character with no glyph, a half-width character C20 does not draw.
"""
import glob
import json
import os
import re
import struct
import sys
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
CODES = ['zh-Hans', 'zh-Hant', 'ja', 'ko']
ATLAS_W, CELL_W, CELL_H = 128, 8, 16
ATLAS_MAX_H = 2048                     # the importer's size cap (de.png.meta): a taller atlas would be scaled down
BODY = 15                              # rows of the body: the ink stands in rows 0-14, row 15 is the line's leading
HEAD_PX, SECOND_PX = 12, 10            # Fusion Pixel sizes: 12 columns x 6 rows, 10 columns x 5 rows
HEAD_MAX, SECOND_MAX = 6, 7            # characters a line holds on 80 columns (12 n + n - 1, 10 n + n - 1)
JA_FACE = 'gothic'                     # Shinonome 16: 'gothic' (kanjic) or 'mincho' (kanjic under the mincho diff)
FIT_15 = True                          # the 15-row body (fit15); --as-drawn turns it off
CENTRED_MARKS = {'zh-Hant': '、。，；：'}   # set in the middle of the body (Big5 faces); the others keep the face's place
FUSION_NAME = {'zh-Hans': 'zh_hans', 'zh-Hant': 'zh_hant', 'ja': 'ja', 'ko': 'ko'}
FONTTOOLS = '~/FrontRoomsInteractionWork/settings/localization/fonts/wheel/fonttools-4.68.0-py3-none-any.whl'

# the 16 layout glyphs FrontRoomsTerminalFace.ToCode maps to CP437 (with printable ASCII they are C20's)
CP437_LAYOUT = '─│┌┐└┘├┤█▀▄↑↓→←■'

TTFont = BasePen = None   # fontTools, loaded by run() (the path may come from the command line)


# ------------------------------------------------------------------ the engine's rules, as FrontRoomsTerminalFace.cs has them
def cells(ch):
    """FrontRoomsTerminalFace.Cells: 2 for East Asian Wide and Fullwidth, else 1."""
    c = ord(ch)
    if c < 0x1100:
        return 1
    for lo, hi in ((0x1100, 0x115F), (0x2E80, 0x303E), (0x3041, 0x33FF), (0x3400, 0x4DBF), (0x4E00, 0x9FFF),
                   (0xA000, 0xA4CF), (0xAC00, 0xD7A3), (0xF900, 0xFAFF), (0xFE10, 0xFE19), (0xFE30, 0xFE6F),
                   (0xFF00, 0xFF60), (0xFFE0, 0xFFE6)):
        if lo <= c <= hi:
            return 2
    return 1


def is_c20(ch):
    """FrontRoomsTerminalFace.ToCode >= 0: printable ASCII and the layout glyphs."""
    return 0x20 <= ord(ch) <= 0x7E or ch in CP437_LAYOUT


# ------------------------------------------------------------------ the words: content sets and the drill's words
def strings(node):
    """Every string of a content set except "_about"."""
    if isinstance(node, str):
        yield node
    elif isinstance(node, list):
        for v in node:
            yield from strings(v)
    elif isinstance(node, dict):
        for k, v in node.items():
            if k != '_about':
                yield from strings(v)


def content_sets(main, code):
    """[(name, parsed json)] for the language, by file name."""
    folder = os.path.join(main, 'Assets', 'Resources', 'WorldText', code, 'Terminal', 'Content')
    sets = []
    for path in sorted(glob.glob(os.path.join(folder, '*.json'))):
        with open(path, encoding='utf-8') as f:
            sets.append((os.path.splitext(os.path.basename(path))[0], json.load(f)))
    return sets


def cs_unescape(s):
    return re.sub(r'\\u([0-9A-Fa-f]{4})', lambda m: chr(int(m.group(1), 16)), s).replace('\\"', '"').replace('\\\\', '\\')


def drill_words(main):
    """The weekday and month words per language code, read from FrontRoomsTerminalContent.cs: its string arrays and the
    switches of Weekday() and Month(). A language that takes a number (CJK months) has no words.
    -> {code: {'Weekday': [words], 'Month': [words]}}"""
    path = os.path.join(main, 'Assets', 'Scripts', 'Rendering', 'Screens', 'FrontRoomsTerminalContent.cs')
    with open(path, encoding='utf-8') as f:
        src = f.read()
    arrays = {}
    for name, body in re.findall(r'static readonly string\[\]\s+(\w+)\s*=\s*\{(.*?)\};', src, re.S):
        arrays[name] = [cs_unescape(s) for s in re.findall(r'"((?:[^"\\]|\\.)*)"', body)]
    words = {}
    for method in ('Weekday', 'Month'):
        m = re.search(r'public static string %s\(DateTime d, string code\)\s*\{(.*?)\n    \}' % method, src, re.S)
        if not m:
            raise SystemExit('face_cjk: %s() not found in %s' % (method, path))
        pending = []
        for line in m.group(1).splitlines():
            pending += re.findall(r'case "([^"]+)":', line)
            if 'return' not in line:
                continue
            r = re.search(r'return (\w+)\[i\]', line)
            if r and r.group(1) not in arrays:
                raise SystemExit('face_cjk: %s() returns %s, which is not a string array in %s' % (method, r.group(1), path))
            for code in pending:
                words.setdefault(code, {})[method] = list(arrays[r.group(1)]) if r else []
            pending = []
    return words


def token_text(token, code, program, drill):
    """Every character a token can become on the screen (FrontRoomsTerminalContent.Expand), as one string."""
    upper = token.endswith(':U')
    if upper:
        token = token[:-2]
    digits = '0123456789'
    if token in ('UNREAD', 'N', 'M', 'DRILL_DAY'):
        text = digits
    elif token in ('DATE_NOW', 'DATE_BACK4', 'MONTH_NOW', 'MONTH_BACK4'):
        text = digits + '/'
    elif token == 'CLOCK':
        text = digits + ': APM'
    elif token == 'PROGRAM':
        text = program
    elif token == 'DRILL_WEEKDAY':
        text = ''.join(drill[code]['Weekday'])
    elif token == 'DRILL_MONTH':
        text = ''.join(drill[code].get('Month', [])) or digits
    else:
        return '{' + token + '}'   # unknown: left as written
    return text.upper() if upper else text


def expand(s, code, program, drill):
    """A string with each token replaced by everything it can become (for character sets, not for reading)."""
    return re.sub(r'\{([^{}]*)\}', lambda m: token_text(m.group(1), code, program, drill), s)


# ------------------------------------------------------------------ outline pixel fonts (Unifont, Neo둥근모, Fusion Pixel)
def load_fonttools(where):
    global TTFont, BasePen
    try:
        import fontTools   # noqa: F401
    except ImportError:
        where = os.path.expanduser(where or FONTTOOLS)
        if not os.path.exists(where):
            raise SystemExit('face_cjk: fontTools is not installed and %s is missing (give --fonttools)' % where)
        sys.path.insert(0, where)
    try:
        from fontTools.pens.basePen import BasePen as pen
        from fontTools.ttLib import TTFont as font
    except ImportError as e:
        raise SystemExit('face_cjk: fontTools does not load here (%s); run with Python 3.11 or later' % e)
    TTFont, BasePen = font, pen


class PixelFont:
    """An outline font whose outlines are whole pixels at `px`: a glyph as rows of '#' and '.', the em box as its cell,
    each pixel in or out by the outline's winding at its centre."""

    def __init__(self, path, px):
        if not os.path.isfile(path):
            raise SystemExit('face_cjk: font missing: ' + path)
        self.path, self.px = path, px
        font = TTFont(path, lazy=True)
        upm = font['head'].unitsPerEm
        self.unit = upm // px
        ascent, descent = font['hhea'].ascent, -font['hhea'].descent
        if upm % px or ascent % self.unit or descent % self.unit or ascent + descent != upm:
            raise SystemExit('face_cjk: %s is not a %d px pixel font (em %d, ascent %d, descent %d)' % (path, px, upm, ascent, descent))
        self.top = ascent // self.unit   # pixel rows above the baseline
        self.cmap = font.getBestCmap()
        self.glyphs = font.getGlyphSet()
        self.hmtx = font['hmtx']
        self.drawn = {}                  # (character, cell width) -> rows, for the dump
        self._outline = {}

    def has(self, ch):
        return ord(ch) in self.cmap

    def advance(self, ch):
        """The advance in pixels (a fraction when the font is off the grid: the caller then refuses it)."""
        adv = self.hmtx[self.cmap[ord(ch)]][0]
        return adv // self.unit if adv % self.unit == 0 else adv / self.unit

    def outline(self, ch):
        """-> (closed contours as point lists in font units, curve segments met)"""
        if ch not in self._outline:
            font = self

            class Pen(BasePen):
                def __init__(self):
                    BasePen.__init__(self, font.glyphs)
                    self.contours, self.curves, self.cur = [], 0, None

                def _moveTo(self, pt):
                    self.cur = [pt]

                def _lineTo(self, pt):
                    self.cur.append(pt)

                def _curveToOne(self, a, b, pt):
                    self.curves += 1
                    self.cur.append(pt)

                def _qCurveToOne(self, a, pt):
                    self.curves += 1
                    self.cur.append(pt)

                def _closePath(self):
                    if self.cur:
                        self.contours.append(self.cur)
                    self.cur = None

                _endPath = _closePath

            pen = Pen()
            self.glyphs[self.cmap[ord(ch)]].draw(pen)
            self._outline[ch] = (pen.contours, pen.curves)
        return self._outline[ch]

    def off_grid(self, ch):
        """The glyph is not a pixel drawing: a curve, or a corner off the pixel grid."""
        contours, curves = self.outline(ch)
        return curves > 0 or any(x % self.unit or y % self.unit for pts in contours for x, y in pts)

    def glyph(self, ch, width):
        """The glyph in a `width` x px cell from the pen's origin."""
        contours, _ = self.outline(ch)
        rows = []
        for y in range(self.px):
            fy = (self.top - y - 0.5) * self.unit
            crossings = []
            for pts in contours:
                n = len(pts)
                for i in range(n):
                    (x0, y0), (x1, y1) = pts[i], pts[(i + 1) % n]
                    if y0 <= fy < y1 or y1 <= fy < y0:
                        crossings.append((x0 + (fy - y0) / (y1 - y0) * (x1 - x0), 1 if y1 > y0 else -1))
            crossings.sort()
            row, wind, k = [], 0, 0
            for x in range(width):
                centre = (x + 0.5) * self.unit
                while k < len(crossings) and crossings[k][0] < centre:
                    wind += crossings[k][1]
                    k += 1
                row.append('#' if wind else '.')
            rows.append(''.join(row))
        self.drawn[(ch, width)] = rows
        return rows

    def spills(self, ch, width):
        """Ink outside the `width` x px cell (a glyph wider or taller than its cell)."""
        contours, _ = self.outline(ch)
        pts = [p for c in contours for p in c]
        if not pts:
            return False
        u = self.unit
        return (min(x for x, _ in pts) < 0 or max(x for x, _ in pts) > width * u
                or max(y for _, y in pts) > self.top * u or min(y for _, y in pts) < (self.top - self.px) * u)


# ------------------------------------------------------------------ Shinonome 16 (its .bit source: BDF with '.' '@' rows)
def read_bit(path):
    """{code (JIS X 0208, or JIS X 0201 for the half-width file): rows} from a Shinonome .bit file. ENDCHAR carries a
    comment, so lines are matched by their start (an exact match reads nothing, and the face would silently be Unifont)."""
    glyphs, code, rows, in_bitmap = {}, None, None, False
    with open(path, 'rb') as f:
        for raw in f:
            line = raw.decode('ascii', 'replace').rstrip('\r\n')
            if line.startswith('ENCODING'):
                code = int(line.split()[1])
            elif line.startswith('BITMAP'):
                rows, in_bitmap = [], True
            elif line.startswith('ENDCHAR'):
                if code is not None and rows is not None:
                    glyphs[code] = rows
                code, rows, in_bitmap = None, None, False
            elif in_bitmap:
                rows.append(line.strip().replace('@', '#'))
    return glyphs


class Shinonome:
    def __init__(self, folder, face):
        src = os.path.join(folder, 'shinonome', 'x', 'shinonome-0.9.11-src', '16')
        base = os.path.join(src, 'kanjic', 'font_src.bit')
        if not os.path.isfile(base):
            raise SystemExit('face_cjk: font missing: ' + base)
        self.glyphs = read_bit(base)
        if face == 'mincho':
            self.glyphs.update(read_bit(os.path.join(src, 'mincho', 'font_src_diff.bit')))
        if len(self.glyphs) < 6000:
            raise SystemExit('face_cjk: Shinonome 16 read %d glyphs from %s (it holds 6879)' % (len(self.glyphs), base))
        half = os.path.join(src, 'hankaku', 'font_src_diff.bit')   # JIS X 0201, 8 x 16: the half-width katakana
        self.hankaku = read_bit(half) if os.path.isfile(half) else {}

    @staticmethod
    def jis(ch):
        """The JIS X 0208 code (row and cell, 0x2121-0x7E7E) or None."""
        try:
            b = ch.encode('euc_jp')
        except UnicodeEncodeError:
            return None
        if len(b) != 2 or b[0] < 0xA1 or b[1] < 0xA1:
            return None
        return ((b[0] - 0x80) << 8) | (b[1] - 0x80)

    def has(self, ch):
        return self.jis(ch) in self.glyphs

    def glyph(self, ch):
        rows = self.glyphs[self.jis(ch)]
        if len(rows) != 16 or any(len(r) != 16 or set(r) - set('#.') for r in rows):
            raise SystemExit('face_cjk: Shinonome glyph %r is not 16 x 16 of dots' % ch)
        return list(rows)

    def half(self, ch):
        """A half-width katakana or mark (U+FF61-FF9F = JIS X 0201 0xA1-0xDF) as 16 rows of 8, or None."""
        if not 0xFF61 <= ord(ch) <= 0xFF9F:
            return None
        rows = self.hankaku.get(ord(ch) - 0xFF61 + 0xA1)
        if rows is None or len(rows) != 16 or any(len(r) != 8 or set(r) - set('#.') for r in rows):
            return None
        return list(rows)


# ------------------------------------------------------------------ glyph helpers
def ink_box(rows):
    """(left, top, right, bottom) of the ink, inclusive, or None."""
    ys = [y for y, r in enumerate(rows) if '#' in r]
    if not ys:
        return None
    xs = [x for r in rows for x, v in enumerate(r) if v == '#']
    return min(xs), ys[0], max(xs), ys[-1]


def centred(rows):
    """The ink moved to the middle of the cell's width and of the body's rows (an odd dot goes right and down)."""
    box = ink_box(rows)
    if box is None:
        return rows
    w, h = len(rows[0]), len(rows)
    dx = (w - (box[2] - box[0] + 1) + 1) // 2 - box[0]
    dy = (BODY - (box[3] - box[1] + 1) + 1) // 2 - box[1]
    out = [['.'] * w for _ in range(h)]
    for y, r in enumerate(rows):
        for x, v in enumerate(r):
            if v == '#':
                out[y + dy][x + dx] = '#'
    return [''.join(r) for r in out]


# ------------------------------------------------------------------ the 15-row body (a 16-dot line with no leading)
def _counts(rows):
    """(ink pieces joined by side or corner, ground pieces joined by side; the ground has a clear frame around it)."""
    h, w = len(rows), len(rows[0])
    grid = ['.' * (w + 2)] + ['.' + r + '.' for r in rows] + ['.' * (w + 2)]
    seen = [[False] * (w + 2) for _ in range(h + 2)]
    out = {'#': 0, '.': 0}
    for y0 in range(h + 2):
        for x0 in range(w + 2):
            if seen[y0][x0]:
                continue
            v = grid[y0][x0]
            out[v] += 1
            seen[y0][x0] = True
            stack = [(x0, y0)]
            steps = ((1, 0), (-1, 0), (0, 1), (0, -1)) + (((1, 1), (1, -1), (-1, 1), (-1, -1)) if v == '#' else ())
            while stack:
                x, y = stack.pop()
                for dx, dy in steps:
                    nx, ny = x + dx, y + dy
                    if 0 <= nx < w + 2 and 0 <= ny < h + 2 and not seen[ny][nx] and grid[ny][nx] == v:
                        seen[ny][nx] = True
                        stack.append((nx, ny))
    return out['#'], out['.']


def _row_can_go(rows, b):
    """Row b may leave the glyph: each of its dots is the middle of an upright stroke, or the free end of one that
    stays at least two dots long and does not stand on a level stroke (a one-dot foot or tip is a feature); no dots of
    the rows around it come to touch that did not join through it; the glyph keeps its pieces and its counters."""
    h, w = len(rows), len(rows[0])
    ink = lambda x, y: 0 <= x < w and 0 <= y < h and rows[y][x] == '#'
    for x in range(w):
        if not ink(x, b):
            continue
        up, down = ink(x, b - 1), ink(x, b + 1)
        if up and down:
            continue
        if not up and not down:
            return False                                              # a stroke of its own lives in this row
        side = b - 1 if up else b + 1
        far = b - 2 if up else b + 2
        if ink(x - 1, side) or ink(x + 1, side) or not ink(x, far):
            return False
    for x in range(w):
        if not ink(x, b - 1):
            continue
        for x2 in (x - 1, x, x + 1):
            if ink(x2, b + 1) and not (ink(x, b) or ink(x2, b)):
                return False                                          # two strokes would meet
    after = rows[:b] + rows[b + 1:] + ['.' * w]
    return _counts(after) == _counts(rows)


def fit15(rows):
    """A 16 x 16 glyph for the terminal's 16-dot line: its ink in rows 0-14, so a line does not touch the next.
    A glyph that prints in row 15 moves up a row when its top is free (a low mark, a small kana), else it gives up one
    row where its strokes only pass through (_row_can_go). The row comes from a run of three or more equal rows if
    there is one, else from two equal rows, else it is the free end of upright strokes (the lowest: a tail gets
    shorter and nothing else moves). Among runs: the one whose loss is nearest to scaling the glyph evenly (the rows
    above it stay, the rows below move up one), then the longer. A glyph with no such row keeps its 16 rows.
    -> (rows, 'fits' | 'up' | 'row <b>' | 'kept')"""
    box = ink_box(rows)
    if box is None or box[3] < BODY:
        return rows, 'fits'
    w = len(rows[0])
    if box[1] >= 2:
        return rows[1:] + ['.' * w], 'up'
    best = None
    for b in range(box[1], 16):
        if not _row_can_go(rows, b):
            continue
        i = j = b
        while i - 1 >= box[1] and rows[i - 1] == rows[b]:
            i -= 1
        while j + 1 <= 15 and rows[j + 1] == rows[b]:
            j += 1
        run = j - i + 1
        tier = 0 if run >= 3 else 1 if run == 2 else 2
        if tier == 2:
            off = -b
        else:
            off = sum(y / 15.0 for y in range(box[1], i)) + sum(1 - y / 15.0 for y in range(j + 1, 16))
        key = (tier, off, -run, j)
        if best is None or key < best[0]:
            best = (key, j)
    if best is None:
        return rows, 'kept'
    b = best[1]
    return rows[:b] + rows[b + 1:] + ['.' * w], 'row %d' % b


# ------------------------------------------------------------------ one language's face
class Sources:
    def __init__(self, fonts, fusion):
        self.fonts, self.fusion = fonts, fusion
        self.unifont = PixelFont(os.path.join(fonts, 'unifont', 'unifont-17.0.03.otf'), 16)
        self._neodgm = self._shinonome = None
        self._fusion = {}

    @property
    def neodgm(self):
        if self._neodgm is None:
            self._neodgm = PixelFont(os.path.join(self.fonts, 'neodgm', 'neodgm.ttf'), 16)
        return self._neodgm

    @property
    def shinonome(self):
        if self._shinonome is None:
            self._shinonome = Shinonome(self.fonts, JA_FACE)
        return self._shinonome

    def fusion_font(self, code, px):
        key = (code, px)
        if key not in self._fusion:
            name = 'fusion-pixel-%dpx-monospaced-%s.otf' % (px, FUSION_NAME[code])
            self._fusion[key] = PixelFont(os.path.join(self.fusion, name), px)
        return self._fusion[key]

    def pixel_fonts(self):
        return [f for f in [self.unifont, self._neodgm] + [self._fusion[k] for k in sorted(self._fusion)] if f is not None]


def outline_glyph(font, name, ch, code, width, problems):
    """A glyph from an outline pixel font, refused when it is not a clean `width` px drawing."""
    label = '%s U+%04X %s' % (code, ord(ch), ch)
    if font.advance(ch) != width:
        problems.append('%s: %s draws it %s px wide, not %d' % (label, name, font.advance(ch), width))
    if font.off_grid(ch):
        problems.append('%s: %s draws it off the pixel grid' % (label, name))
    if font.spills(ch, width):
        problems.append('%s: %s ink outside its %d x %d cell' % (label, name, width, font.px))
    return font.glyph(ch, width)


def wide_glyph(ch, code, src, notes, problems):
    """A full-width character's 16 x 16 rows as its face draws them: the language's face, else Unifont."""
    rows = None
    if code == 'ja' and src.shinonome.has(ch):
        rows = src.shinonome.glyph(ch)
    elif code == 'ko' and src.neodgm.has(ch) and src.neodgm.advance(ch) == 16:
        rows = outline_glyph(src.neodgm, 'Neo둥근모', ch, code, 16, problems)
    if rows is None:
        if code in ('ja', 'ko'):
            notes.append('U+%04X %s from Unifont (not in the language\'s face)' % (ord(ch), ch))
        if not src.unifont.has(ch):
            problems.append('%s U+%04X %s: no glyph in Unifont either' % (code, ord(ch), ch))
            return ['.' * 16] * 16
        rows = outline_glyph(src.unifont, 'Unifont', ch, code, 16, problems)
    if ch in CENTRED_MARKS.get(code, ''):
        rows = centred(rows)
    if not any('#' in r for r in rows) and ch != '　':
        problems.append('%s U+%04X %s: empty glyph' % (code, ord(ch), ch))
    return rows


def half_glyph(ch, code, src, notes, problems):
    """A half-width character outside C20 (none today). Japanese half-width katakana are Shinonome 16's own (JIS X 0201,
    as the PC-9801 had them). Anything else is Unifont's 8 x 16 and flagged, since it is not in C20's hand."""
    if code == 'ja' and src.shinonome.half(ch) is not None:
        notes.append('U+%04X %s half-width, from Shinonome 16 hankaku' % (ord(ch), ch))
        return src.shinonome.half(ch)
    if not src.unifont.has(ch) or src.unifont.advance(ch) != 8:
        problems.append('%s U+%04X %s: a half-width character with no 8 x 16 glyph (C20 lacks it; Unifont draws it %s)'
                        % (code, ord(ch), ch, '%s px wide' % src.unifont.advance(ch) if src.unifont.has(ch) else 'not at all'))
        return ['.' * 8] * 16
    problems.append('%s U+%04X %s: half-width and not in C20: drawn from Unifont, wants a C20 drawing' % (code, ord(ch), ch))
    return src.unifont.glyph(ch, 8)


def big_glyph(ch, code, px, src, problems):
    """A big-type character's px x px rows from Fusion Pixel. A full-width character as drawn. A half-width one (a digit,
    a Latin letter) stands in the full-width cell as its full-width form (U+FF01-FF5E, the face's own drawing for that
    cell), else its half-width glyph in the middle of the cell; the space is an empty cell."""
    font = src.fusion_font(code, px)
    name = 'Fusion Pixel %d px' % px
    blank = ['.' * px] * px
    if ch == ' ':
        return blank
    full = chr(ord(ch) + 0xFEE0) if 0x21 <= ord(ch) <= 0x7E else ch
    drawn = full if full != ch and font.has(full) and font.advance(full) == px else ch
    if not font.has(drawn):
        problems.append('%s U+%04X %s: not in %s (big type)' % (code, ord(ch), ch, name))
        return blank
    if font.advance(drawn) == px:
        rows = outline_glyph(font, name, drawn, code, px, problems)
    elif font.advance(drawn) * 2 == px:
        half = outline_glyph(font, name, drawn, code, px // 2, problems)
        box = ink_box(half)
        if box is None:
            return blank
        ink_w = box[2] - box[0] + 1
        left = (px - ink_w) // 2
        rows = ['.' * left + r[box[0]:box[2] + 1] + '.' * (px - left - ink_w) for r in half]
    else:
        problems.append('%s U+%04X %s: %s advances %s px' % (code, ord(ch), ch, name, font.advance(drawn)))
        return blank
    if not any('#' in r for r in rows):
        problems.append('%s U+%04X %s: empty in %s' % (code, ord(ch), ch, name))
    return rows


def order(chars):
    """Slot order: by code point (punctuation, kana, ideographs, Hangul, full-width forms), so a re-run is stable."""
    return ''.join(sorted(set(chars), key=ord))


def build(code, main, src, drill):
    """-> (atlas rows of '#' and '.', json dict, report dict)"""
    notes, problems = [], []
    sets = content_sets(main, code)
    if not sets:
        raise SystemExit('face_cjk: no content sets for %s under %s' % (code, main))
    if code not in drill or not drill[code].get('Weekday'):
        raise SystemExit('face_cjk: FrontRoomsTerminalContent.cs names no weekdays for ' + code)
    from_files, from_tokens, big_lines = set(), set(), {'headline': [], 'second': []}
    for name, data in sets:
        program = data.get('program', '')
        for s in strings(data):
            from_files |= set(re.sub(r'\{[^{}]*\}', '', s))
            from_tokens |= set(expand(s, code, program, drill))
        page = data.get('main', {})
        for role, keys in (('headline', ('headline',)), ('second', ('second', 'secondNone'))):
            for key in keys:
                line = page.get(key, '')
                if line:
                    big_lines[role].append((name, key, line, expand(line, code, program, drill)))
    from_tokens -= from_files
    every = from_files | from_tokens
    for c in sorted(c for c in every if ord(c) > 0xFFFF):
        problems.append('%s U+%X: outside the BMP (the face json holds one UTF-16 unit a glyph)' % (code, ord(c)))
    for c in sorted(c for c in every if ord(c) < 0x20 or ord(c) == 0x7F):
        problems.append('%s U+%04X: a control character in a terminal string' % (code, ord(c)))
    every = {c for c in every if 0x20 <= ord(c) <= 0xFFFF and ord(c) != 0x7F}
    wide = order(c for c in every if cells(c) == 2)
    half = order(c for c in every if cells(c) == 1 and not is_c20(c))

    first_wide = len(half) + (len(half) & 1)
    slot_rows = (first_wide + 2 * len(wide) + 15) // 16
    glyphs, source_rows, fitted = {}, {}, {}
    for k, ch in enumerate(half):
        glyphs[k], _ = fit15(half_glyph(ch, code, src, notes, problems)) if FIT_15 else (half_glyph(ch, code, src, notes, problems), 'fits')
    for i, ch in enumerate(wide):
        source_rows[ch] = wide_glyph(ch, code, src, notes, problems)
        rows, fitted[ch] = fit15(source_rows[ch]) if FIT_15 else (source_rows[ch], 'fits')
        k = first_wide + 2 * i
        glyphs[k] = [r[:8] for r in rows]
        glyphs[k + 1] = [r[8:] for r in rows]

    # big type: one band a role, the characters every content set's lines need
    bands, y = [], slot_rows * CELL_H
    for role, px, most in (('headline', HEAD_PX, HEAD_MAX), ('second', SECOND_PX, SECOND_MAX)):
        chars = set()
        for name, key, line, expanded in big_lines[role]:
            chars |= set(expanded)
            shown = re.sub(r'\{[^{}]*\}', '0', line)   # a token shows one digit (a set holds a few memos)
            if len(shown) > most or len(shown) * px + len(shown) - 1 > 80:
                problems.append('%s %s main.%s "%s": %d characters, the line holds %d' % (code, name, key, line, len(shown), most))
        chars = ''.join(sorted(chars, key=lambda c: (c != ' ', cells(c), ord(c))))
        if not chars:
            continue
        per = ATLAS_W // px
        art = {ch: big_glyph(ch, code, px, src, problems) for ch in chars}
        bands.append({'role': role, 'mode': 'halfblock', 'chars': chars, 'w': px, 'h': px, 'top': y, 'perRow': per, 'art': art})
        y += ((len(chars) + per - 1) // per) * px
    if y > ATLAS_MAX_H:
        problems.append('%s: the atlas is %d px tall, the importer holds %d' % (code, y, ATLAS_MAX_H))

    atlas = [['.'] * ATLAS_W for _ in range(y)]
    for k, rows in glyphs.items():
        cx, cy = (k % 16) * CELL_W, (k // 16) * CELL_H
        for yy, row in enumerate(rows):
            atlas[cy + yy][cx:cx + CELL_W] = row
    for b in bands:
        for i, ch in enumerate(b['chars']):
            gx, gy = (i % b['perRow']) * b['w'], b['top'] + (i // b['perRow']) * b['h']
            for yy, row in enumerate(b['art'][ch]):
                atlas[gy + yy][gx:gx + b['w']] = row
    meta = {'half': half, 'wide': wide, 'big': [{k: b[k] for k in ('role', 'mode', 'chars', 'w', 'h', 'top', 'perRow')} for b in bands]}
    wide_rows = {ch: [glyphs[first_wide + 2 * i][r] + glyphs[first_wide + 2 * i + 1][r] for r in range(16)] for i, ch in enumerate(wide)}
    report = {'sets': [n for n, _ in sets], 'from_files': len([c for c in wide if c in from_files]),
              'from_tokens': ''.join(c for c in wide if c in from_tokens), 'notes': notes, 'problems': problems,
              'wide_rows': wide_rows, 'source_rows': source_rows, 'fitted': fitted, 'bands': bands}
    return [''.join(r) for r in atlas], meta, report


def extents(wide_rows):
    """The ink's reach over a face and how many glyphs print in each edge row or column of the cell."""
    boxes = [b for b in (ink_box(r) for r in wide_rows.values()) if b]
    if not boxes:
        return None
    return {'left': min(b[0] for b in boxes), 'top': min(b[1] for b in boxes), 'right': max(b[2] for b in boxes),
            'bottom': max(b[3] for b in boxes),
            'at_left': sum(b[0] == 0 for b in boxes), 'at_top': sum(b[1] == 0 for b in boxes),
            'at_right': sum(b[2] == 15 for b in boxes), 'at_bottom': sum(b[3] == 15 for b in boxes), 'n': len(boxes)}


def write_png(path, rows):
    """8-bit RGB, white ink on black, as the other faces are."""
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data) & 0xFFFFFFFF)

    raw = b''.join(b'\x00' + b''.join(b'\xff\xff\xff' if v == '#' else b'\x00\x00\x00' for v in row) for row in rows)
    with open(path, 'wb') as f:
        f.write(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', struct.pack('>IIBBBBB', len(rows[0]), len(rows), 8, 2, 0, 0, 0))
                + chunk(b'IDAT', zlib.compress(raw, 9)) + chunk(b'IEND', b''))


def main_root(arg):
    if arg:
        return arg
    up = os.path.dirname(os.path.dirname(HERE))
    if os.path.basename(HERE) == 'terminal_face' and os.path.isdir(os.path.join(up, 'Assets')):
        return up
    raise SystemExit('face_cjk: give --main <Frontrooms3D> (this file is not in the project\'s Tools/terminal_face)')


def parse_args(argv):
    opts = {'out': os.path.expanduser('~/FrontRoomsVisualWork/iconography/terminal_faces/out_cjk'), 'main': None,
            'fonts': os.path.expanduser('~/FrontRoomsVisualWork/iconography/fonts_world'),
            'fusion': os.path.expanduser('~/Library/Fonts/Fusion-Pixel-Font'), 'fonttools': None, 'dump': None,
            'as_drawn': False, 'out_given': False}
    i = 0
    while i < len(argv):
        a = argv[i]
        if a in ('--main', '--fonts', '--fusion', '--fonttools', '--dump'):
            if i + 1 >= len(argv):
                raise SystemExit('face_cjk: %s needs a value' % a)
            opts[a[2:]] = argv[i + 1]
            i += 2
        elif a == '--as-drawn':
            opts['as_drawn'] = True
            i += 1
        elif a.startswith('--'):
            raise SystemExit('face_cjk: unknown option ' + a)
        else:
            opts['out'], opts['out_given'] = a, True
            i += 1
    if opts['as_drawn'] and not opts['out_given']:
        raise SystemExit('face_cjk: --as-drawn needs its own out_dir (it must not overwrite the faces that ship)')
    return opts


def run(argv):
    global FIT_15
    opts = parse_args(argv)
    if opts['as_drawn']:
        FIT_15 = False
    load_fonttools(opts['fonttools'])
    main = main_root(opts['main'])
    src = Sources(opts['fonts'], opts['fusion'])
    drill = drill_words(main)
    os.makedirs(opts['out'], exist_ok=True)
    dump, total = [], 0
    for code in CODES:
        atlas, meta, rep = build(code, main, src, drill)
        write_png(os.path.join(opts['out'], code + '.png'), atlas)
        with open(os.path.join(opts['out'], code + '.json'), 'w', encoding='utf-8', newline='\n') as f:
            json.dump(meta, f, ensure_ascii=False, indent=1)
            f.write('\n')
        e = extents(rep['wide_rows'])
        print('%s  %d x %d  wide %d (%d in the files + %d from tokens: %s)  half %d  sets %s' % (
            code, len(atlas[0]), len(atlas), len(meta['wide']), rep['from_files'], len(rep['from_tokens']),
            rep['from_tokens'] or '-', len(meta['half']), ', '.join(rep['sets'])))
        if e:
            print('   ink columns %d-%d rows %d-%d; glyphs at the cell edge: left %d, top %d, right %d, bottom %d of %d' % (
                e['left'], e['right'], e['top'], e['bottom'], e['at_left'], e['at_top'], e['at_right'], e['at_bottom'], e['n']))
        how = rep['fitted']
        kept = [c for c in how if how[c] == 'kept']
        print('   15-row body: %d fit as drawn, %d moved up a row, %d gave up a row, %d keep 16 rows%s' % (
            sum(v == 'fits' for v in how.values()), sum(v == 'up' for v in how.values()),
            sum(v.startswith('row') for v in how.values()), len(kept), ': ' + ''.join(kept) if kept else ''))
        for b in meta['big']:
            print('   %s %d x %d x%d at y %d: "%s"' % (b['role'], b['w'], b['h'], len(b['chars']), b['top'], b['chars']))
        for n in rep['notes']:
            print('   note:', n)
        for p in rep['problems']:
            print('   PROBLEM:', p)
        total += len(rep['problems'])
        if opts['dump']:
            for ch, rows in rep['wide_rows'].items():
                dump.append('%s wide U+%04X\n%s\n' % (code, ord(ch), '\n'.join(rows)))
                if how[ch] != 'fits':
                    dump.append('%s source U+%04X %s\n%s\n' % (code, ord(ch), how[ch].replace(' ', '_'), '\n'.join(rep['source_rows'][ch])))
            for b in rep['bands']:
                for ch in b['chars']:
                    dump.append('%s %s U+%04X\n%s\n' % (code, b['role'], ord(ch), '\n'.join(b['art'][ch])))
    if opts['dump']:
        for font in src.pixel_fonts():   # every glyph taken from an outline font, as sampled: verify_cjk.py checks them
            for (ch, width), rows in sorted(font.drawn.items()):
                dump.append('outline %d U+%04X %d %s\n%s\n' % (font.px, ord(ch), width, font.path, '\n'.join(rows)))
        os.makedirs(os.path.dirname(os.path.abspath(opts['dump'])), exist_ok=True)
        with open(opts['dump'], 'w', encoding='utf-8', newline='\n') as f:
            f.write('\n'.join(dump))
    print('problems:', total)
    return 1 if total else 0


if __name__ == '__main__':
    sys.exit(run(sys.argv[1:]))
