"""Every number of the black and white round the Relay (Scripts/Rendering/WarnLook) that may be tuned, once. Red 2026-12-20 01:4x: 「给我留好对应的参数和接口直接到时候让别的ai assign对应的parametrs即可。同时我也希望你能够直接做一个参调台」.
This table makes three things: Assets/Scripts/Rendering/WarnLook/FrontRoomsWarnTuning.cs (the game's side: fields with these names, ranges and defaults), params.json beside this file (for any tool or
AI) and, where the tuning console lies (--console <its params.js>), its sliders. One set of values is a flat JSON object {"squareSeconds": 1.9, ...}; a name left out keeps its default. A set goes into
the game by FrontRoomsWarnTuning.Active.Apply(json), or for good as Assets/Resources/Rendering/WarnLook/WarnTuning.json.
Usage: python3 Tools/warn_look/params.py [--console <params.js>]"""
import json, os, sys
H = os.path.dirname(os.path.abspath(__file__))
GAME = os.path.join(H, '../../Assets/Scripts/Rendering/WarnLook/FrontRoomsWarnTuning.cs')
# id, group, 中文名, unit, min, max, step, default, shown first (1) or under "more" (0), live in the console (1) or only in the game (0), what it does
P = [
 ('squareSeconds', 'spread', '一面墙翻完要多久', '秒', .4, 6, .05, 1.9, 1, 1, 'how long one 3 m square takes from colour to black and white, its pixels one after another'),
 ('spreadSpeed', 'spread', '往外蔓延的速度', '米/秒', 1.5, 30, .1, 8.4, 1, 1, 'how fast the turning runs on from square to square'),
 ('settleSeconds', 'spread', '门边那圈长出来要多久', '秒', .1, 8, .05, 1.6, 1, 1, 'how long the strip takes to run out of an opening, pixel by pixel, and come to rest there; leaving, it draws back first, as long'),
 ('leaveSeconds', 'spread', '颜色回来要多久', '秒', .4, 6, .05, 1.9, 1, 1, 'how long a square takes back to colour once the hunter has gone'),
 ('roomStep', 'spread', '怪物走多远才换一次', '米', 1, 12, .5, 3, 0, 0, 'the hunter must have gone this far before any square changes'),
 ('holdSeconds', 'spread', '来回晃时先停住', '秒', 0, 12, .5, 4, 0, 0, 'a square stays grey this long after it was last reached'),
 ('reach', 'spread', '黑白铺多远', '米', 6, 27, .1, 15.6, 0, 0, 'metres of walking from the hunter that are grey'),
 ('stripWidth', 'strip', '过渡带多宽', '米', .12, 3, .02, 1.04, 1, 1, 'the three zones together, at rest'),
 ('wander', 'strip', '边缘有多不规则', '米', 0, 1.2, .01, .32, 1, 1, 'how far the edges of the resting strip wander'),
 ('turnWander', 'strip', '铺开时有多不规则', '米', 0, 2.2, .01, 1.05, 1, 1, 'the same while a whole square turns (its own time, in metres of the strip)'),
 ('coastSize', 'strip', '不规则的花纹大小', '米', .2, 4, .05, 1.15, 0, 1, 'the largest bays of the edge; two finer sizes follow it'),
 ('ownShare', 'strip', '本色像素占多少', '', .02, .9, .01, .34, 1, 1, 'the part of the strip in the place\'s own colours (nearest the real place)'),
 ('colourShare', 'strip', '彩色像素占多少', '', .02, .9, .01, .33, 1, 1, 'the part in red, green and blue; what is left is black and white'),
 ('redraw', 'strip', '边上像素翻动的快慢', '倍', 0, 4, .05, 1, 0, 1, 'how often a pixel at an edge draws anew (1: every 1.3 to 3 s; 0: never)'),
 ('pixelSize', 'pixel', '一颗像素多大', '毫米', 20, 100, 1, 40, 1, 1, 'one fixed size on every surface; 20, 25, 30, 40, 50, 60, 75 and 100 fit the 3 m squares exactly'),
 ('printContrast', 'pixel', '墙上花纹显多少', '倍', 0, 5, .05, 2, 1, 1, 'how strongly the wall\'s print is read in the pixels'),
 ('bwContrast', 'pixel', '黑白两色差多少', '', 0, 1, .01, .68, 1, 1, 'how far apart the white and the black pixels are'),
 ('grille', 'pixel', '黑格栅多黑', '倍', 0, 2.5, .05, 1, 0, 1, 'the step from a lamp to the black between the lamps'),
 ('relief', 'pixel', '灯条有多凸', '', 0, .5, .01, .2, 0, 1, 'how far the glass stands out (seen from near)'),
 ('shine', 'pixel', '玻璃反光', '倍', 0, 4, .05, 1, 0, 1, 'the glints on the glass'),
 ('glow', 'pixel', '暗处自己发多少光', '', 0, .1, .002, .02, 0, 1, 'the lamps\' own light, so that the strip reads in the dark'),
 ('breath', 'pixel', '灯条呼吸的强弱', '倍', 0, 4, .05, 1, 0, 1, 'the small unrest of every lamp and the soft bar of light that climbs'),
 ('ageDelay', 'screen', '进去多久后屏幕开始变', '秒', 0, 3, .05, .4, 0, 1, 'a moment of rest after the grey has gone over the player'),
 ('ageClimb', 'screen', '从底部爬到顶部', '秒', 0, 8, .05, 2, 1, 1, 'how much later the top of the screen begins than the bottom'),
 ('ageLife', 'screen', '一颗像素变完', '秒', .3, 8, .05, 2.2, 1, 1, 'one pixel of the screen, from the picture through the three steps to the tube'),
 ('ageWander', 'screen', '屏幕上的边有多不规则', '秒', 0, 1.2, .01, .28, 1, 1, 'how far the climbing edge wanders'),
 ('agePixel', 'screen', '屏幕像素多大', '像素', 5, 30, .5, 11, 1, 1, 'a triad\'s width on a picture of 1080 rows'),
 ('ageStrength', 'screen', '灯条有多明显', '', 0, 1, .01, 1, 0, 1, 'how deep the grille is on the screen'),
 ('ageColour', 'screen', '彩色那一步多鲜', '', 0, 1, .01, .95, 0, 1, 'the strength of red, green and blue'),
 ('ageRelief', 'screen', '屏幕灯条多凸', '', 0, 1.5, .05, .9, 0, 1, 'the glass of the screen\'s lamps'),
 ('ageOne', 'screen', '每颗只亮一种光', '', 0, 1, .05, .9, 0, 1, '1: a pixel shows one light; 0: the picture runs through it'),
 ('ageBw', 'screen', '屏幕黑白差多少', '', 0, 1, .01, .42, 0, 1, 'how far apart the white and the black pixels of the screen are'),
 ('ageGrille', 'screen', '亮处的格栅', '', .01, .5, .01, .15, 0, 1, 'the greatest step from a lamp to the grille (linear light)'),
 ('ageRest', 'screen', '停下来后的横线', '', 0, .2, .005, .045, 1, 1, 'the lines of the tube at rest'),
 ('ageLine', 'screen', '横线的间隔', '像素', 2, 8, 1, 3, 0, 1, 'their period on a picture of 1080 rows'),
 ('ageDead', 'screen', '坏点', '', 0, .05, .001, .001, 0, 1, 'the share of pixels that stay dark'),
 ('ageKeep', 'screen', '门外的颜色留多少', '', 0, 1, .05, 0, 1, 1, 'how much colour seen beyond the grey stays on the old screen'),
 ('ageBack', 'screen', '退回去快几倍', '倍', .25, 6, .05, 2, 0, 1, 'the screen turns new again this much faster'),
 ('snow', 'grey', '黑白里的雪花', '', 0, .2, .005, .05, 1, 1, 'the set\'s snow on the black and white surfaces'),
 ('bareBlack', 'grey', '墙纸掉了的地方有多黑', '', 0, 1, .01, 1, 0, 0, 'where the wallpaper has come off, in the black and white: 1 pure black, 0 the bare board in grey; never the print or an arrow'),
 ('lines', 'grey', '黑白里的竖线', '', 0, .05, .001, .01, 0, 1, 'the faint upright lines there'),
 ('bulgeMax', 'bulge', '屏幕最多鼓多少', '', 0, 1, .02, .8, 1, 1, 'the bulge with the hunter at bulgeNear; 1 is the caught television itself'),
 ('bulgeFar', 'bulge', '多远开始鼓', '米', 6, 30, .5, 18, 0, 1, 'metres of walking'),
 ('bulgeNear', 'bulge', '多近鼓到头', '米', 1, 10, .5, 3, 0, 1, 'metres of walking'),
]
K = ('id', 'group', 'zh', 'unit', 'min', 'max', 'step', 'def', 'first', 'live', 'note')
GROUPS = [('spread', '蔓延'), ('strip', '过渡带'), ('pixel', '像素'), ('screen', '屏幕变老'), ('grey', '黑白画面'), ('bulge', '怪物走近')]
PRESETS = {
 'spread': [('slow', '慢', dict(squareSeconds=3.4, spreadSpeed=4.5, settleSeconds=2.8, leaveSeconds=3.4)), ('mid', '中', dict(squareSeconds=1.9, spreadSpeed=8.4, settleSeconds=1.6, leaveSeconds=1.9)), ('fast', '快', dict(squareSeconds=1, spreadSpeed=16, settleSeconds=.8, leaveSeconds=1))],
 'screen': [('a', '激进', dict(agePixel=14, ageClimb=2.5, ageLife=2.7, ageWander=.38, ageStrength=1, ageColour=1, ageRelief=1, ageDead=.003, ageRest=.07, ageKeep=0, ageGrille=.2, ageLine=4, ageOne=1, ageBw=.6)),
            ('b', '平衡', dict(agePixel=11, ageClimb=2, ageLife=2.2, ageWander=.28, ageStrength=1, ageColour=.95, ageRelief=.9, ageDead=.001, ageRest=.045, ageKeep=0, ageGrille=.15, ageLine=3, ageOne=.9, ageBw=.42)),
            ('c', '保守', dict(agePixel=8, ageClimb=1.6, ageLife=1.7, ageWander=.22, ageStrength=.75, ageColour=.65, ageRelief=.5, ageDead=0, ageRest=.025, ageKeep=1, ageGrille=.08, ageLine=3, ageOne=.6, ageBw=.22))],
}


def f(v): s = ('%g' % v); return s + 'f'


def main():
    rows = [dict(zip(K, p)) for p in P]; ids = [r['id'] for r in rows]; assert len(set(ids)) == len(ids)
    for g in PRESETS.values():
        for k, _, v in g: assert set(v) <= set(ids), k
    doc = dict(schema='frontrooms.warn_tuning/1', params=rows, groups=GROUPS, presets=PRESETS)
    open(os.path.join(H, 'params.json'), 'w', encoding='utf-8').write(json.dumps(doc, ensure_ascii=False, indent=1) + '\n')
    if '--console' in sys.argv: open(sys.argv[sys.argv.index('--console') + 1], 'w', encoding='utf-8').write('window.TUNING = ' + json.dumps(doc, ensure_ascii=False, separators=(',', ':')) + ';\n')
    o = ['''// Every number of the black and white round the Relay (FrontRoomsWarnLook) that may be tuned. MADE BY Tools/warn_look/params.py FROM ITS TABLE: change the table, not this file.
// Red 2026-12-20 01:4x: leave the matching parameters and interfaces, so that later another AI only has to assign them. Three ways to do that:
//   1. one value, at any moment:     FrontRoomsWarnTuning.Active.squareSeconds = 3.4f;
//   2. a whole set from JSON:        FrontRoomsWarnTuning.Active.Apply("{\\"squareSeconds\\":3.4,\\"spreadSpeed\\":4.5}");   names left out stay as they are
//   3. for good, in the build:       Assets/Resources/Rendering/WarnLook/WarnTuning.json holding such a set (in the Editor also SS_TUNING=<path to a .json>, for films and tests)
// The tuning console (a page with a timeline over four places of the game; Red has the link, the line lighting_zones' state file too) copies a set out as exactly this JSON and keeps the saved ones.
// Everything reads Active each frame: a change shows at once. Reset() goes back to the defaults.
using System;
using UnityEngine;

[Serializable]
public sealed class FrontRoomsWarnTuning
{''']
    g0 = None; names = dict(GROUPS)
    eng = dict(spread='the spreading', strip='the strip between the real place and the black and white one', pixel='the pixels on the surfaces', screen='the screen growing old', grey='the black and white picture', bulge='the hunter coming near')
    for r in rows:
        if r['group'] != g0: g0 = r['group']; o.append('    [Header("%s")]' % eng[g0])
        unit = {'秒': 's', '米': 'm', '米/秒': 'm/s', '毫米': 'mm', '像素': 'px at 1080 rows', '倍': 'times', '': ''}[r['unit']]
        o.append('    [Range(%s, %s), Tooltip("%s%s")] public float %s = %s;' % (f(r['min']), f(r['max']), r['note'].replace('"', "'"), ' (%s)' % unit if unit else '', r['id'], f(r['def'])))
    o.append('''
    static FrontRoomsWarnTuning active;
    /// <summary>The values the game goes by now.</summary>
    public static FrontRoomsWarnTuning Active { get => active ??= FromStart(); set => active = value; }
    public void Apply(string json) { if (!string.IsNullOrEmpty(json)) JsonUtility.FromJsonOverwrite(json, this); }
    public string ToJson() => JsonUtility.ToJson(this, true);
    public static void Reset() { active = null; }

    /// <summary>named parts of a set, as JSON for Apply: PRESETNAMES</summary>
    public static string Preset(string name)
    {
        switch (name)
        {
PRESETCASES            default: return null;
        }
    }

    static FrontRoomsWarnTuning FromStart()
    {
        var t = new FrontRoomsWarnTuning();
        try
        {
            var asset = Resources.Load<TextAsset>("Rendering/WarnLook/WarnTuning");
            if (asset != null) t.Apply(asset.text);
#if UNITY_EDITOR
            var path = Environment.GetEnvironmentVariable("SS_TUNING");
            if (!string.IsNullOrEmpty(path) && System.IO.File.Exists(path)) t.Apply(System.IO.File.ReadAllText(path));
#endif
        }
        catch (Exception e) { Debug.LogWarning("[FrontRoomsWarnTuning] " + e.Message); }
        return t;
    }
}
''')
    cases = [(g + '.' + k, json.dumps(v)) for g, L in PRESETS.items() for k, _, v in L]
    src = '\n'.join(o).replace('PRESETNAMES', ', '.join(n for n, _ in cases)).replace('PRESETCASES', ''.join('            case "%s": return "%s";\n' % (n, v.replace('"', '\\"')) for n, v in cases))
    open(GAME, 'w', encoding='utf-8').write(src)
    print(len(rows), 'parameters,', sum(r['live'] for r in rows), 'live in the console')


main()
