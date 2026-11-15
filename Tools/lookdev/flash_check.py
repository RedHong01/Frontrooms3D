#!/usr/bin/env python3
"""Flash check (游戏视觉): the project's own photosensitivity count; since 2026-11-12 a flash counts when it covers a quarter of the whole screen.

  python3 Tools/lookdev/flash_check.py <capture.bin> [--json <capture.json>] [--rule screen|window]
  python3 Tools/lookdev/flash_check.py <film.mp4> [--blocks 30x18] [--rule screen|window]

  capture.bin   a T9 capture from a clone harness (FrontRoomsRunRedHarness): float32 little-endian, frames x by x bx x 3 block
                means of LINEAR displayed R, G, B (the camera's final 8-bit image through an exact sRGB decode); its .json beside it
                (or --json) gives frames, fps, bx, by
  film.mp4      any film of the displayed game (ffmpeg on PATH); decoded to sRGB, linearised per pixel, then averaged in blocks

Per block of the frame (a block stands for a point of the screen):
  general transition  a change of at least 0.1 in relative luminance from the last extreme, the darker side under 0.8 (WCAG 2.x)
  red transition      WCAG 2.2: a change of more than 0.2 in CIE 1976 u'v' to or from a saturated red (R / (R + G + B) >= 0.8);
                      also the older metric Harding FPA and Xbox AG 118 apply: (R - G - B) x 320 changing by more than 20 with a
                      saturated red on either side
  flash               a pair of opposing transitions; the most flashes in any 1 s

THE RULE (--rule screen, the default): a quarter of the WHOLE screen. A frame is a concurrent event when a block transitions on it
and at least 25 % of ALL the blocks of the frame transition within ONE FRAME of it (screen_onsets, screen_events). Event frames on
consecutive frames are one event, and any gap of a frame or more starts a new event, whatever the direction. This is the strict
side: a front whose event frames have gaps counts once per run of frames (2026-11-11, 关卡设计: f411 / f413 / f415 of one front
count as three), and no wider merge is made because one would glue a fast flicker into one event. Flashes = events / 2; PASS when
the most flashes in any 1 s is 3 or fewer, for general and for red flashes. Exit 0 on PASS, 1 on FAIL, by this reading.
  Red's words: 2026-11-12 09:54:12 PST, 游戏视觉's chat (plain user turn), "全部按推荐", the button answer to
  '两件待定的事都按推荐做吗？'. The first of the two was this criterion, put to Red as A: count a flash only when it covers a quarter
  of the WHOLE screen's area (the broadcast rule); the per-lamp tests and Reduce Flashing stay as they are; the window reading
  stays, as a warning.
  Sources: the broadcast rule of ITU-R BT.1702 ("Guidance for the reduction of photosensitive epileptic seizures caused by
  television", BT.1702-3, 11/2023) and of Ofcom's guidance on flashing images, the rule Harding FPA applies: a sequence of more
  than 3 flashes in any 1 s is harmful when the flashes occurring together cover more than a quarter of the displayed screen.
  EA's open-source IRIS (BSD-3-Clause) takes the same luminance steps with FlashDetection.AreaProportion 0.25 by default
  (config/appsettings.json, read 2026-11-12: RelativeLuminanceFlashThreshold 0.1, RelativeDarkLuminanceThreshold 0.8). Those
  texts say more than a quarter; this count starts at exactly a quarter. IRIS's extended failure (2-3 flashes a second for 4 s
  of any 5 s) and its pattern check are not counted here.
THE WARNING (--rule window makes it the rule again): WCAG 2.3.1 "Three Flashes or Below Threshold", this check's rule from
2026-11-04 (Red, 游戏视觉's chat, 20:0x, plain user turn: "用我们自己的检查", for the Run! alarm pulse;
research/room_visuals/run_b_production/60_production_66.md C3.10) to 2026-11-12. The same steps over every window a third of the
frame each way (a 10 degree field at a normal viewing distance), 25 % of the window within one frame (area_events). It is printed
beside the rule and marked WARNING when over 3; it does not fail a capture. The per-block count (no area allowance) is printed
beside both, stricter.
Harding FPA (commercial, Windows), PEAT (Windows) and IRIS (not downloaded) do not run here: this is the project's own count, not
their verdict.

For importers (关卡设计's count.py, the W tools): every older name keeps its arguments, defaults and result. check(a, fps) still
returns {metric: (window reading, per block)} and area_events the window reading. The rule is screen_onsets / screen_events;
readings(a, fps) returns every reading of every metric.
"""
import argparse, json, os, subprocess, sys
import numpy as np

LIMIT = 3.0
RULES = ('screen', 'window')            # the rule since 2026-11-12, then the warning (the rule 2026-11-04 to 11-12)


def Y(rgb):
    return 0.2126 * rgb[..., 0] + 0.7152 * rgb[..., 1] + 0.0722 * rgb[..., 2]


def lin(srgb8):
    c = srgb8.astype(np.float64) / 255.0
    return np.where(c <= 0.04045, c / 12.92, ((c + 0.055) / 1.055) ** 2.4)


def transitions_general(y, t, co=0.1):
    out, ext, d = [], y[0], 0
    for i in range(1, len(y)):
        v = y[i]
        if d >= 0:
            if v > ext:
                ext = v
            elif ext - v >= co and v < 0.8:
                out.append(t[i]); d = -1; ext = v
        else:
            if v < ext:
                ext = v
            elif v - ext >= co and ext < 0.8:
                out.append(t[i]); d = 1; ext = v
    return out


def transitions_red_old(rgb, t):
    r, g, b = rgb[:, 0], rgb[:, 1], rgb[:, 2]
    v = np.clip(r - g - b, 0, None) * 320.0
    s = r / np.maximum(r + g + b, 1e-9)
    out, ext, exs, d = [], v[0], s[0], 0
    for i in range(1, len(v)):
        if d >= 0:
            if v[i] > ext:
                ext, exs = v[i], s[i]
            elif ext - v[i] > 20 and (exs >= 0.8 or s[i] >= 0.8):
                out.append(t[i]); d = -1; ext, exs = v[i], s[i]
        else:
            if v[i] < ext:
                ext, exs = v[i], s[i]
            elif v[i] - ext > 20 and (exs >= 0.8 or s[i] >= 0.8):
                out.append(t[i]); d = 1; ext, exs = v[i], s[i]
    return out


def uv(rgb):
    m = np.array([[0.4124, 0.3576, 0.1805], [0.2126, 0.7152, 0.0722], [0.0193, 0.1192, 0.9505]])
    X, Yy, Z = np.einsum('ij,nj->in', m, rgb)
    den = np.maximum(X + 15 * Yy + 3 * Z, 1e-9)
    return np.stack([4 * X / den, 9 * Yy / den], 1)


def transitions_red_wcag22(rgb, t):
    r, g, b = rgb[:, 0], rgb[:, 1], rgb[:, 2]
    s = r / np.maximum(r + g + b, 1e-9)
    c = uv(rgb)
    lum = Y(rgb)
    out, ref = [], 0
    for i in range(1, len(s)):
        if lum[i] < 1e-4 and lum[ref] < 1e-4:
            continue
        sat = s[i] >= 0.8 or s[ref] >= 0.8
        if sat and np.hypot(*(c[i] - c[ref])) > 0.2:
            out.append(t[i]); ref = i
        elif not sat:
            ref = i
    return out


def max_per_second(times):
    times = sorted(times)
    best, j = 0, 0
    for i in range(len(times)):
        while times[i] - times[j] >= 1.0:
            j += 1
        best = max(best, i - j + 1)
    return best


def area_events(tr, n, fps, frac=0.25):
    # Concurrent = within one frame of each other. An event sits on a frame where a transition happens and enough of the window
    # transitions within a frame of it; events a frame apart are one (a front crossing the window). Dilating the transitions
    # before finding events would glue a fast flicker into one event, so the two steps stay apart.
    gh, gw = len(tr), len(tr[0])
    fw, fh = max(1, round(gw / 3)), max(1, round(gh / 3))
    need = frac * fw * fh
    raw = np.zeros((gh, gw, n), dtype=np.int32)
    for yy in range(gh):
        for xx in range(gw):
            for tt in tr[yy][xx]:
                raw[yy, xx, min(n - 1, int(round(tt * fps)))] = 1
    near = raw.copy()
    near[:, :, 1:] |= raw[:, :, :-1]
    near[:, :, :-1] |= raw[:, :, 1:]
    worst = 0
    for y0 in range(0, gh - fh + 1):
        for x0 in range(0, gw - fw + 1):
            win_raw = raw[y0:y0 + fh, x0:x0 + fw, :].sum(axis=(0, 1))
            win_near = near[y0:y0 + fh, x0:x0 + fw, :].sum(axis=(0, 1))
            frames = np.nonzero((win_raw > 0) & (win_near >= need))[0]
            starts = [int(f) for i, f in enumerate(frames) if i == 0 or f - frames[i - 1] > 1]
            worst = max(worst, max_per_second([f / fps for f in starts]))
    return worst


# ---------------------------------------------------------------- the rule since 2026-11-12: a quarter of the whole screen

def screen_counts(tr, n, fps):
    """Per frame of a capture of n frames, over the WHOLE frame: how many blocks transition on that frame, how many transition
    within one frame of it (area_events' raw and near, summed over every block), and the number of blocks."""
    gh, gw = len(tr), len(tr[0])
    raw = np.zeros((gh, gw, n), dtype=np.int32)
    for yy in range(gh):
        for xx in range(gw):
            for tt in tr[yy][xx]:
                raw[yy, xx, min(n - 1, int(round(tt * fps)))] = 1
    near = raw.copy()
    near[:, :, 1:] |= raw[:, :, :-1]
    near[:, :, :-1] |= raw[:, :, 1:]
    return raw.sum(axis=(0, 1)), near.sum(axis=(0, 1)), gw * gh


def screen_onsets(tr, n, fps, frac=0.25):
    """The rule's events, as frames (sorted): a frame where a block transitions and at least frac of ALL the blocks transition
    within one frame of it; event frames on consecutive frames are one event, which starts on its first frame. area_events' own
    steps with the window grown to the whole frame."""
    s_raw, s_near, total = screen_counts(tr, n, fps)
    frames = np.nonzero((s_raw > 0) & (s_near >= frac * total))[0]
    return [int(f) for i, f in enumerate(frames) if i == 0 or f - frames[i - 1] > 1]


def screen_events(tr, n, fps, frac=0.25):
    """The rule: the most whole-screen events in any 1 s (flashes = events / 2), counted as max_per_second counts."""
    return max_per_second([f / fps for f in screen_onsets(tr, n, fps, frac)])


def screen_peak(tr, n, fps):
    """How much of the frame changes together at most: the largest share of all the blocks that transition within one frame of
    a frame on which one of them transitions, and that frame (0.0 and None when nothing transitions). An event needs 0.25."""
    s_raw, s_near, total = screen_counts(tr, n, fps)
    live = np.nonzero(s_raw > 0)[0]
    if not len(live):
        return 0.0, None
    k = int(live[np.argmax(s_near[live])])
    return s_near[k] / float(total), k


def readings(a, fps):
    """Every reading of every metric on block means a (frames x by x bx x 3, linear): {metric: {'screen': flashes in the worst
    second by the rule, 'window': by the warning (check's area), 'block': per block, 'peak': the largest share of the frame
    changing together, 'peakAt': its time in s (None when nothing changes)}}."""
    n, by, bx, _ = a.shape
    t = np.arange(n) / fps
    res = {}
    for key, fn in (('general', lambda s: transitions_general(Y(s), t)), ('red WCAG 2.2', lambda s: transitions_red_wcag22(s, t)),
                    ('red (R-G-B)x320', lambda s: transitions_red_old(s, t))):
        tr = [[fn(a[:, yy, xx]) for xx in range(bx)] for yy in range(by)]
        block = max(max_per_second(tr[yy][xx]) for yy in range(by) for xx in range(bx)) / 2.0
        share, at = screen_peak(tr, n, fps)
        res[key] = {'screen': screen_events(tr, n, fps) / 2.0, 'window': area_events(tr, n, fps) / 2.0, 'block': block,
                    'peak': share, 'peakAt': None if at is None else at / fps}
    return res


def load_bin(path, meta_path):
    meta = json.load(open(meta_path or os.path.splitext(path)[0] + '.json'))
    n, bx, by = meta['frames'], meta['bx'], meta['by']
    a = np.fromfile(path, dtype='<f4').reshape(n, by, bx, 3).astype(np.float64)
    return a, float(meta['fps'])


def load_film(path, bx, by):
    probe = subprocess.run(['ffprobe', '-v', 'error', '-select_streams', 'v:0', '-show_entries', 'stream=width,height,r_frame_rate',
                            '-of', 'csv=p=0', path], capture_output=True, text=True, check=True).stdout.strip().split(',')
    w, h = int(probe[0]), int(probe[1])
    num, den = probe[2].split('/')
    fps = float(num) / float(den)
    raw = subprocess.run(['ffmpeg', '-v', 'error', '-i', path, '-an', '-f', 'rawvideo', '-pix_fmt', 'rgb24', '-'],
                         capture_output=True, check=True).stdout
    frames = np.frombuffer(raw, dtype=np.uint8).reshape(-1, h, w, 3)
    hc, wc = h - h % by, w - w % bx
    out = np.empty((len(frames), by, bx, 3))
    for i, f in enumerate(frames):
        out[i] = lin(f[:hc, :wc]).reshape(by, hc // by, bx, wc // bx, 3).mean(axis=(1, 3))
    return out, fps


def check(a, fps):
    n, by, bx, _ = a.shape
    t = np.arange(n) / fps
    res = {}
    for key, fn in (('general', lambda s: transitions_general(Y(s), t)), ('red WCAG 2.2', lambda s: transitions_red_wcag22(s, t)),
                    ('red (R-G-B)x320', lambda s: transitions_red_old(s, t))):
        tr = [[fn(a[:, yy, xx]) for xx in range(bx)] for yy in range(by)]
        block = max(max_per_second(tr[yy][xx]) for yy in range(by) for xx in range(bx)) / 2.0
        area = area_events(tr, n, fps) / 2.0
        res[key] = (area, block)
    return res


def main():
    ap = argparse.ArgumentParser(description=__doc__.split('\n')[0])
    ap.add_argument('capture')
    ap.add_argument('--json')
    ap.add_argument('--blocks', default='30x18')
    ap.add_argument('--rule', choices=RULES, default='screen',
                    help='screen (the default, the rule since 2026-11-12: 25 %% of the whole frame) or window (WCAG 2.3.1\'s 10 degree '
                         'field, the rule until then; printed as a warning otherwise)')
    a = ap.parse_args()
    if a.capture.endswith('.bin'):
        data, fps = load_bin(a.capture, a.json)
    else:
        bx, by = (int(v) for v in a.blocks.lower().split('x'))
        data, fps = load_film(a.capture, bx, by)
    res = readings(data, fps)
    rule = a.rule
    other = 'window' if rule == 'screen' else 'screen'
    ok = all(r[rule] <= LIMIT for r in res.values())
    print('%s: %d frames at %g fps (%.1f s), %d x %d blocks' % (a.capture, data.shape[0], fps, data.shape[0] / fps, data.shape[2], data.shape[1]))
    if rule == 'screen':
        print('  screen rule: an event when 25 % of the WHOLE frame changes within one frame (Red, 2026-11-12); window = 25 % of a third'
              ' of the frame each way (WCAG 2.3.1\'s 10 degree field), a warning only')
    else:
        print('  window rule: an event when 25 % of a third of the frame each way changes within one frame (WCAG 2.3.1\'s 10 degree field,'
              ' the rule until 2026-11-12); screen = 25 % of the whole frame (the rule since 2026-11-12)')
    for key, r in res.items():
        warn = ' WARNING' if other == 'window' and r['window'] > LIMIT else ''
        print('  %-16s %.1f flashes in the worst second (%s rule; limit %g) %s; %s %.1f%s; per block %.1f' % (
            key, r[rule], rule, LIMIT, 'ok' if r[rule] <= LIMIT else 'OVER', other, r[other], warn, r['block']))
    g = res['general']
    print('  most of the frame changing together (general, within one frame): %.1f %%%s; a screen event needs 25 %%' % (
        100.0 * g['peak'], '' if g['peakAt'] is None else ' at %.3f s' % g['peakAt']))
    if rule == 'screen':
        over = [(k, r['window']) for k, r in res.items() if r['window'] > LIMIT]
        if over:
            print('WARNING: the window reading is over %g (%s): WCAG 2.3.1\'s 10 degree field counts this capture over; a warning, the'
                  ' verdict is the screen rule\'s' % (LIMIT, ', '.join('%s %.1f' % (k, v) for k, v in over)))
    print('PASS' if ok else 'FAIL', '(%s rule: %s; the project\'s own check, not a Harding FPA, PEAT or IRIS verdict)' % (
        rule, '25 % of the whole frame, Red\'s pick 2026-11-12' if rule == 'screen' else 'WCAG 2.3.1\'s 10 degree field, the rule until 2026-11-12'))
    sys.exit(0 if ok else 1)


if __name__ == '__main__':
    main()
