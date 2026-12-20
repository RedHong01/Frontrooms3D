using System;
using System.Collections.Generic;
using System.Reflection;
using System.Text.RegularExpressions;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;
using UnityEngine.UI;

/// <summary>
/// EditMode tests for TR5's layout on the desktop caught card (the graphic line's Documentation/research/desktop_ui/
/// FIX_CARD_VL217.md section F: F2 the type, F3 the desktop card): FrontRoomsCaughtCause.AlignedLines (the colon column both
/// cards draw) and the card's slot math and deal order in FrontRooms3DGame, by reflection on a game component that never woke
/// (no scene, no run, no card on screen, no sound, no save). Deterministic: no clock, no randomness; the last checks read the
/// game's own font (Resources Fonts/Bayon-Regular) through Unity's own text layout.
/// Covered: AlignedLines for 3, 2, 1 and 0 lines (and null), a line with no colon, the fullwidth colon (alone and mixed, the
/// first colon of either form ending the label), a proportional (CJK) face, a long translation, a label counted in text
/// elements (a decomposed accent), the instance helper against the static one and MonospacedLogFace against the languages'
/// faces; the caught card's overlayText for n = 0 to 3 log lines exactly as F3 writes it, the slot of every line (the stats on
/// 3, the log on 5 to 4 + n, TRY AGAIN on 5 or 6 + n), the graphic line's line model over that text (every row at its own size:
/// subtitle to stats 92, stats to the log 34, pitch 30.7, the log or the stats to TRY AGAIN 58, the block 12.8 px above the
/// screen centre for every n), ESC 2's deal (the stats, the log lines, then TRY AGAIN with the marker and the chip; the pause
/// card unchanged), and overlayText's own size: the caught card lays its text at CaughtTextSize, its smallest row, and every
/// other card's text puts the dressed size back (SetCaughtCardText, SetOverlayText).
/// The HUD's centred content frame (FrontRooms3DGame.HudContentFrame; Red 2026-12-11 22:5x, a "Centered Content Container" on
/// very wide views), on a stand-in canvas (RectTransforms only, no Canvas, its world space in screen px as an overlay canvas's):
/// HudFramePixels for 14 views against the info design line's numbers and the raised phone's own edge (FrontRoomsPhoneView.
/// DeskRight, by reflection); the frame and its twin in 'Menu' as the game lays them (NewHudFrame, FitHudFrame) on the pixels to
/// 0.01 px, exactly the canvas at 16:9 and narrower and 1920 units wide on a 1080-unit canvas wider; every moved piece of the HUD
/// (BuildHud's desktop anchors, offsets and sizes) on the same screen rect as on the canvas itself at 1920 x 1080, 1920 x 1200,
/// 1280 x 720 and 1280 x 1024, and wider (2560 x 1080, 3840 x 1080, 3440 x 1440, 5120 x 1440) inside the frame as a 16:9 view of
/// the frame's size lays it, where the edge-anchored ones stood outside it on the canvas; full-screen layers still cover the view.
/// Then Unity's own layout (a TextGenerator on Bayon with overlayText's settings, read as FrontRooms3DGame.MenuLineSlots reads
/// it): a control showing Unity's rule (a row under the Text's own size is laid as tall as the Text's own size: the pause
/// card's 13-size legend slot at 20, 36 tall in the s16 capture), every row of the caught text laid at its own size at
/// CaughtTextSize, and the gaps and the block from Unity's slots within the capture's tolerances of the model's numbers.
/// Batch: -executeMethod FrontRoomsCaughtCardLayoutTests.RunBatch -quit (throws on FAIL). Unity's layout needs the font laid
/// out: an Editor that lays no text (-nographics may lay none) FAILs those checks and says so; then run them with graphics
/// (fr test map FrontRoomsCaughtCardLayoutTests --graphics). Editor script: ASCII, no tuples.
/// </summary>
public static class FrontRoomsCaughtCardLayoutTests
{
    const BindingFlags Statics = BindingFlags.NonPublic | BindingFlags.Static;
    const BindingFlags Members = BindingFlags.NonPublic | BindingFlags.Instance;
    const string Dot = "\u00B7";

    // The graphic line's line model (FIX_CARD_VL217 section F3; their mock tool caught_log.py): a line of size s is
    // s x (ascent - descent) / upm tall, a one-line Text laid on a slot is centred in it, its baseline at its box's top + ascent.
    // Bayon 2500 / -1200 / 2048, caps 1425; IBM Plex Mono 1025 / -275 / 1000, caps 698.
    const float BayonLine = 3700f / 2048f, BayonAscent = 2500f / 2048f, BayonCaps = 1425f / 2048f;
    const float PlexLine = 1.3f, PlexAscent = 1.025f, PlexCaps = .698f;
    // The 1080 canvas, y down: overlayText (MiddleCenter) is centred 30 above the screen centre (FIX_CARD section E3).
    const float ScreenCentre = 540f, CardCentre = 510f;
    // overlayText on desktop (FrontRooms3DGame.BuildHud): its rect, and its own size as built (English; the caught card lowers it).
    const float OverlayWidth = 1440f, OverlayHeight = 760f;
    const int OverlaySize = 20;
    // The pause card's overlayText with no door lesson (FrontRooms3DGame.PauseText): its line 2, the legend's 13-size slot, was
    // laid 36 tall at overlayText's 20 in the s16 capture (~/FrontRoomsMapWork/logs/s16/capture/capture_report.txt).
    const string PauseCard = "<size=88>PAUSED</size>\n\n<size=13> </size>\n\n<size=20> </size>\n<size=20> </size>\n<size=20> </size>";
    // The capture's tolerances (FrontRoomsCaughtCardCapture), for numbers read from Unity's whole-pixel line boxes.
    const float GapTolerance = 2f, PitchTolerance = 1f, BlockTolerance = 2f;
    // What the first Unity layout check failing may mean.
    const string NoLayout = " (no font, or no text layout in this Editor, -nographics?: run with graphics, fr test map FrontRoomsCaughtCardLayoutTests --graphics)";

    static int checks;

    [MenuItem("FrontRooms/Map/Test caught card layout (TR5)")]
    public static void Run() => Execute();

    public static void RunBatch() => Execute();

    static void Execute()
    {
        checks = 0;
        var glass = new[] { "ALARM: GLASS BROKEN", "LOCATED: BY SIGHT", "NEXT: LEVEL 0 " + Dot + " NEW BUILDING" };

        Check("three lines: the colons in one column, led with spaces up to LOCATED: (\"  ALARM: \", \"LOCATED: \", \"   NEXT: \"), the words unchanged", () =>
        {
            var a = FrontRoomsCaughtCause.AlignedLines(glass, true);
            return a.Length == 3 && a[0] == "  ALARM: GLASS BROKEN" && a[1] == "LOCATED: BY SIGHT" && a[2] == "   NEXT: LEVEL 0 " + Dot + " NEW BUILDING"
                && OneColumn(a, 7) && SameWords(glass, a);
        });

        Check("two lines: ROUTINE PATROL and BY CONTACT align on LOCATED:; ALARM and NEXT alone align on ALARM:", () =>
        {
            var two = FrontRoomsCaughtCause.AlignedLines(new[] { "ALARM: ROUTINE PATROL", "LOCATED: BY CONTACT" }, true);
            var noHow = FrontRoomsCaughtCause.AlignedLines(new[] { "ALARM: GLASS BROKEN", "NEXT: LEVEL 0 " + Dot + " NEW BUILDING" }, true);
            return two.Length == 2 && two[0] == "  ALARM: ROUTINE PATROL" && two[1] == "LOCATED: BY CONTACT" && OneColumn(two, 7)
                && noHow.Length == 2 && noHow[0] == "ALARM: GLASS BROKEN" && noHow[1] == " NEXT: LEVEL 0 " + Dot + " NEW BUILDING" && OneColumn(noHow, 5);
        });

        Check("one line stays as it is (no spaces); no line gives none, null an empty array; the result is always a new array", () =>
        {
            var one = new[] { "ALARM: WINDOW ALARM TRIPPED" };
            var a = FrontRoomsCaughtCause.AlignedLines(one, true);
            var none = FrontRoomsCaughtCause.AlignedLines(new string[0], true);
            var nothing = FrontRoomsCaughtCause.AlignedLines(null, true);
            var copy = FrontRoomsCaughtCause.AlignedLines(glass, false);
            return a.Length == 1 && a[0] == one[0] && !ReferenceEquals(a, one) && none.Length == 0 && nothing != null && nothing.Length == 0
                && !ReferenceEquals(copy, glass) && glass[0] == "ALARM: GLASS BROKEN";
        });

        Check("a line with no colon: every line stays as it is", () =>
        {
            var lines = new[] { "ALARM: GLASS BROKEN", "BY SIGHT", "NEXT: LEVEL 0 " + Dot + " NEW BUILDING" };
            return Same(FrontRoomsCaughtCause.AlignedLines(lines, true), lines);
        });

        Check("the fullwidth colon (U+FF1A) ends a label as ':' does, alone or mixed, the first colon of either form; text elements count", () =>
        {
            // A CJK-script table drawn in a monospaced face (the rule itself; a CJK face is not monospaced, the next check).
            var cjk = new[] { "\u8B66\u62A5\uFF1A\u73BB\u7483\u7834\u788E", "\u5B9A\u4F4D\uFF1A\u76EE\u89C6", "\u4E0B\u4E00\u6B65\uFF1A\u65B0\u5927\u697C" };
            var a = FrontRoomsCaughtCause.AlignedLines(cjk, true);
            var aligned = a[0] == " " + cjk[0] && a[1] == " " + cjk[1] && a[2] == cjk[2];
            var mixed = FrontRoomsCaughtCause.AlignedLines(new[] { "ALARM\uFF1AGLASS", "LOCATED: SIGHT" }, true);
            var mixedOk = mixed[0] == "  ALARM\uFF1AGLASS" && mixed[1] == "LOCATED: SIGHT";
            // The first colon of either form ends the label: "A\uFF1AB:" has a 2-element label.
            var first = FrontRoomsCaughtCause.AlignedLines(new[] { "A\uFF1AB: C", "ABCD: E" }, true);
            var firstOk = first[0] == "   A\uFF1AB: C" && first[1] == "ABCD: E";
            return aligned && mixedOk && firstOk;
        });

        Check("a proportional face (a CJK language's own gothic): the lines stay as they are, English or CJK", () =>
        {
            var cjk = new[] { "\u8B66\u62A5\uFF1A\u73BB\u7483\u7834\u788E", "\u5B9A\u4F4D\uFF1A\u76EE\u89C6" };
            return Same(FrontRoomsCaughtCause.AlignedLines(glass, false), glass) && Same(FrontRoomsCaughtCause.AlignedLines(cjk, false), cjk);
        });

        Check("a long translation: the longest label leads, the others take its column, the words unchanged; a decomposed accent is one element", () =>
        {
            var de = new[] { "ALARM: FENSTERALARM AUSGEL\u00D6ST", "STANDORT ERMITTELT: DURCH SICHTKONTAKT", "WEITER: EBENE 0 " + Dot + " NEUES GEB\u00C4UDE" };
            var a = FrontRoomsCaughtCause.AlignedLines(de, true);
            var longOk = a[0] == new string(' ', 13) + de[0] && a[1] == de[1] && a[2] == new string(' ', 12) + de[2] && OneColumn(a, 18) && SameWords(de, a);
            // "E" + U+0301 is one text element: "ETAPE:" with its accent and "SUITE:" are both 6 wide, so neither is led.
            var fr = new[] { "E\u0301TAPE: UN", "SUITE: DEUX" };
            return longOk && Same(FrontRoomsCaughtCause.AlignedLines(fr, true), fr);
        });

        Check("the instance helper is the static rule over Lines(): a glass visit caught by sight with NEXT, monospaced or not", () =>
        {
            var r = new FrontRoomsCaughtCause();
            r.BeginVisit(new FrontRoomsRelayCall(new Vector3(30f, 0f, 12f), 0, FrontRoomsRelayCallCause.Device, true, false, 20f, null, FrontRoomsCaughtCause.GlassDeviceId));
            r.Catch(FrontRoomsCaughtHow.Sight, true);
            var lines = r.Lines();
            return lines.Length == 3 && Same(r.AlignedLines(true), FrontRoomsCaughtCause.AlignedLines(lines, true)) && Same(r.AlignedLines(false), lines)
                && new FrontRoomsCaughtCause().AlignedLines(true).Length == 0;
        });

        Check("MonospacedLogFace follows the language's face: true while IBM Plex Mono keeps its role (no MetaFace), false for the CJK four", () =>
        {
            var ok = FrontRoomsCaughtCause.MonospacedLogFace == (FrontRoomsLanguage.Current.MetaFace == null);
            var cjk = new HashSet<string> { "zh-Hans", "zh-Hant", "ja", "ko" };
            foreach (var language in FrontRoomsLanguage.All) ok &= (language.MetaFace != null) == cjk.Contains(language.Code);
            return ok;
        });

        Check("the caught card's overlayText for n = 0 to 3 log lines, exactly as F3 writes it", () =>
        {
            const string head = "<size=88>CAUGHT</size>\n<size=28> </size>\n<size=8> </size>\n<size=24> </size>\n";
            const string log = "<size=17> </size>\n";
            var expected = new[]
            {
                head + "<size=18> </size>\n<size=20> </size>",
                head + "<size=6> </size>\n" + log + "<size=22> </size>\n<size=20> </size>",
                head + "<size=6> </size>\n" + log + log + "<size=22> </size>\n<size=20> </size>",
                head + "<size=6> </size>\n" + log + log + log + "<size=22> </size>\n<size=20> </size>",
            };
            var ok = true;
            for (var n = 0; n < expected.Length; n++) ok &= CaughtText(n) == expected[n];
            return ok;
        });

        Check("the slots: the stats on 3, the log on 5 to 4 + n, TRY AGAIN on 5 (no line) or 6 + n, the text's last line", () =>
        {
            var ok = GameConst("CaughtStatsLine") == 3 && GameConst("CaughtLogFirstLine") == 5;
            for (var n = 0; n <= 3; n++)
            {
                var lines = CaughtText(n).Split('\n');
                var action = ActionLine(n);
                ok &= action == (n == 0 ? 5 : 6 + n) && lines.Length == action + 1 && lines[3] == "<size=24> </size>" && lines[action] == "<size=20> </size>";
                for (var i = 0; i < n; i++) ok &= lines[5 + i] == "<size=17> </size>";
                ok &= lines[4] == (n == 0 ? "<size=18> </size>" : "<size=6> </size>");
                if (n > 0) ok &= lines[5 + n] == "<size=22> </size>";
            }
            return ok;
        });

        Check("the graphic line's line model over that text, every row at its own size (caps foot to caps top): subtitle to stats 92, stats to the log 34, pitch 30.7, the log to TRY AGAIN 58 (the stats 57.2 with none), the block 12.8 above the screen centre for every n", () =>
        {
            var gap = GameConstFloat("CaughtSubtitleGap");
            var ok = Mathf.Abs(gap - 20f) < .001f;
            for (var n = 0; n <= 3; n++)
            {
                float[] tops, heights;
                LineModelRows(CaughtText(n), out tops, out heights);
                var m = Gaps(tops, heights, ActionLine(n), n, gap);
                ok &= Mathf.Abs(m.SubtitleToStats - 92f) < .5f && Mathf.Abs(m.BlockAbove - 12.8f) < .1f;
                if (n == 0) ok &= Mathf.Abs(m.LastToTryAgain - 57.2f) < .05f;
                else ok &= Mathf.Abs(m.StatsToLog - 34f) < .5f && Mathf.Abs(m.LastToTryAgain - 58f) < .5f;
                if (n >= 2) ok &= Mathf.Abs(m.Pitch - 30.7f) < .05f;
                Debug.Log("[CaughtCardLayoutTests] model n=" + n + ": " + Describe(m, n));
            }
            return ok;
        });

        Check("ESC 2 on the caught card deals top to bottom: the stats (0), the log lines (1 to n), TRY AGAIN last (n + 1) with the marker and the chip; the pause card is unchanged", () =>
        {
            var type = typeof(FrontRooms3DGame);
            var root = new GameObject("CAUGHT CARD LAYOUT TEST / game") { hideFlags = HideFlags.HideAndDontSave };
            root.SetActive(false);
            var made = new List<GameObject>();
            try
            {
                var game = root.AddComponent<FrontRooms3DGame>();
                Func<string, Text> text = name =>
                {
                    var go = new GameObject(name) { hideFlags = HideFlags.HideAndDontSave };
                    go.transform.SetParent(root.transform, false);
                    made.Add(go);
                    return go.AddComponent<Text>();
                };
                var stats = text("stats");
                var tryAgain = text("try again");
                var causes = new[] { text("cause 1"), text("cause 2"), text("cause 3") };
                type.GetField("menuStats", Members).SetValue(game, stats);
                var menuLines = (Text[])type.GetField("menuLines", Members).GetValue(game);
                var menuCauseLines = (Text[])type.GetField("menuCauseLines", Members).GetValue(game);
                menuLines[0] = tryAgain;
                menuLines[1] = text("line 2");
                menuLines[2] = text("line 3");
                for (var i = 0; i < 3; i++) menuCauseLines[i] = causes[i];
                var phase = type.GetNestedType("Phase", BindingFlags.NonPublic);
                var cardShown = type.GetField("cardShown", Members);
                var count = type.GetField("menuCauseCount", Members);
                type.GetField("caughtLogWidth", Members).SetValue(game, 348f);
                var ok = true;
                cardShown.SetValue(game, Enum.Parse(phase, "Caught"));
                for (var n = 0; n <= 3; n++)
                {
                    count.SetValue(game, n);
                    ok &= (int)Get(game, "CardCount") == n + 2 && (int)Get(game, "MarkedCard") == n + 1 && (int)Get(game, "CaughtRetryCard") == n + 1;
                    ok &= CardText(game, 0) == stats && CardText(game, n + 1) == tryAgain && CardText(game, n + 2) == null;
                    for (var k = 1; k <= n; k++)
                        ok &= CardText(game, k) == causes[k - 1] && Mathf.Abs(CardWidth(game, k, causes[k - 1]) - 348f) < .001f;
                }
                // The pause card: its three action lines, the marker on the first with no mouse.
                cardShown.SetValue(game, Enum.Parse(phase, "Paused"));
                count.SetValue(game, 3);
                ok &= (int)Get(game, "CardCount") == 3 && (int)Get(game, "MarkedCard") == 0;
                for (var k = 0; k < 3; k++) ok &= CardText(game, k) == menuLines[k];
                return ok;
            }
            finally
            {
                foreach (var go in made) UnityEngine.Object.DestroyImmediate(go);
                UnityEngine.Object.DestroyImmediate(root);
            }
        });

        Check("the caught card lays its text at its own size CaughtTextSize, no larger than any of its rows (each row carries its size), n = 0 to 3", () =>
        {
            var own = GameConst("CaughtTextSize");
            var ok = own > 0;
            for (var n = 0; n <= 3; n++)
                foreach (var size in RowSizes(CaughtText(n))) ok &= size >= own;
            return ok;
        });

        Check("overlayText's own size: the caught text lowers it to CaughtTextSize (laid again, still), every other card's text puts back the size it was dressed to, and a language's re-dress meanwhile is kept", () =>
        {
            var type = typeof(FrontRooms3DGame);
            var root = new GameObject("CAUGHT CARD SIZE TEST / game") { hideFlags = HideFlags.HideAndDontSave };
            root.SetActive(false);
            try
            {
                var game = root.AddComponent<FrontRooms3DGame>();
                var holder = new GameObject("overlay text", typeof(RectTransform)) { hideFlags = HideFlags.HideAndDontSave };
                holder.transform.SetParent(root.transform, false);
                var overlay = holder.AddComponent<Text>();
                overlay.fontSize = OverlaySize;
                type.GetField("overlayText", Members).SetValue(game, overlay);
                var own = GameConst("CaughtTextSize");
                var caught = CaughtTextTitled(FrontRoomsLanguage.T("CAUGHT"), 0);
                Call(game, "SetCaughtCardText");
                var ok = overlay.fontSize == own && overlay.text == caught;
                Call(game, "SetCaughtCardText");
                ok &= overlay.fontSize == own;
                Call(game, "SetOverlayText", PauseCard);
                ok &= overlay.fontSize == OverlaySize && overlay.text == PauseCard;
                Call(game, "SetOverlayText", "");
                ok &= overlay.fontSize == OverlaySize;
                // A language dressed overlayText again while the caught card showed (Oswald's 17): that size is kept, also through
                // the next caught text.
                Call(game, "SetCaughtCardText");
                overlay.fontSize = 17;
                Call(game, "SetCaughtCardText");
                ok &= overlay.fontSize == own;
                Call(game, "SetOverlayText", PauseCard);
                ok &= overlay.fontSize == 17;
                // Dressed again (a CJK face's 18) while the caught card showed and nothing laid it since: the 18 stays, not the 20 kept.
                overlay.fontSize = OverlaySize;
                Call(game, "SetCaughtCardText");
                overlay.fontSize = 18;
                Call(game, "SetOverlayText", "");
                ok &= overlay.fontSize == 18;
                return ok;
            }
            finally
            {
                UnityEngine.Object.DestroyImmediate(root);
            }
        });

        // The HUD's centred content frame (FrontRooms3DGame.HudContentFrame), on a stand-in canvas: no scene, no game, no Canvas.
        Check("the HUD content frame (HudFramePixels): the whole view at 16:9 and narrower, the centred 16:9 of the view's height wider, its right edge the raised phone's (FrontRoomsPhoneView.DeskRight), its middle the screen's, for 14 views", () =>
        {
            var deskRight = typeof(FrontRoomsPhoneView).GetMethod("DeskRight", Statics);
            if (deskRight == null) return false;
            var ok = true;
            foreach (var c in FrameCases)
            {
                var f = FrontRooms3DGame.HudFramePixels(c[0], c[1]);
                var phone = (float)deskRight.Invoke(null, new object[] { new Vector2(c[0], c[1]), new Rect(0f, 0f, c[0], c[1]) });
                var good = f.xMin == c[2] && f.xMax == c[3] && f.yMin == 0 && f.height == c[1] && f.xMin + f.xMax == c[0] && phone == f.xMax;
                if (!good)
                    Debug.LogError("[CaughtCardLayoutTests] frame " + c[0] + " x " + c[1] + ": " + f.xMin + " to " + f.xMax + " (height " + f.height
                        + "), the phone's edge " + phone + "; expected " + c[2] + " to " + c[3]);
                ok &= good;
            }
            return ok;
        });

        Check("the frame and its twin in 'Menu', made and laid as the game does (NewHudFrame, FitHudFrame), stand on those pixels to 0.01 px: exactly the canvas at 16:9 and narrower (anchors 0 to 1, no offsets), 1920 units wide on the 1080-unit canvas of every wider view", () =>
        {
            var ok = true;
            foreach (var view in FrameViews)
            {
                var canvas = StandInCanvas(view);
                try
                {
                    var frame = StandInFrame(canvas, view);
                    var menu = StandInLayer(canvas, "Menu", new Vector2(.5f, .5f));
                    var menuFrame = StandInFrame(menu, view);
                    var px = FrontRooms3DGame.HudFramePixels(view.x, view.y);
                    var r = ScreenRect(frame);
                    var good = Near(r.xMin, px.xMin, .01f) && Near(r.xMax, px.xMax, .01f) && Near(r.yMin, 0f, .01f) && Near(r.yMax, view.y, .01f)
                        && SameRect(ScreenRect(menuFrame), r, .01f);
                    if (px.xMin == 0)
                        good &= frame.anchorMin == Vector2.zero && frame.anchorMax == Vector2.one && frame.offsetMin == Vector2.zero && frame.offsetMax == Vector2.zero
                            && SameRect(frame.rect, canvas.rect, .0001f);
                    else
                        good &= Mathf.Abs(frame.rect.width - 1920f) < (px.width * 9 == px.height * 16 ? .01f : 2f) && Near(frame.rect.height, 1080f, .01f);
                    if (!good)
                        Debug.LogError("[CaughtCardLayoutTests] frame on a " + view.x + " x " + view.y + " canvas: " + Px(r) + " px, " + frame.rect.width.ToString("0.###")
                            + " x " + frame.rect.height.ToString("0.###") + " units; the rule's " + px.xMin + " to " + px.xMax);
                    ok &= good;
                }
                finally
                {
                    UnityEngine.Object.DestroyImmediate(canvas.gameObject);
                }
            }
            return ok;
        });

        Check("every moved piece of the HUD keeps its screen rect to 0.001 px at 1920 x 1080, 1920 x 1200, 1280 x 720 and 1280 x 1024, and wider stands inside the frame where a 16:9 view of the frame's size puts it (to 0.01 px), while the edge-anchored ones stood outside it on the canvas", () =>
        {
            var ok = true;
            foreach (var view in FrameViews)
            {
                var px = FrontRooms3DGame.HudFramePixels(view.x, view.y);
                var wide = px.xMin > 0;
                // Wider than 16:9 with a whole 16:9 frame: the frame's own size as a view, laid on the canvas as before (the frame shows it).
                var exact = wide && px.width * 9 == px.height * 16;
                var canvas = StandInCanvas(view);
                var frameView = exact ? StandInCanvas(new Vector2Int(px.width, px.height)) : null;
                try
                {
                    var frame = StandInFrame(canvas, view);
                    var menu = StandInLayer(canvas, "Menu", new Vector2(.5f, .5f));
                    var menuFrame = StandInFrame(menu, view);
                    var frameViewMenu = exact ? StandInLayer(frameView, "Menu", new Vector2(.5f, .5f)) : null;
                    var frameRect = ScreenRect(frame);
                    var outside = 0;
                    foreach (var p in MovedPieces)
                    {
                        var before = ScreenRect(p.Place(p.Menu ? menu : canvas));
                        var after = ScreenRect(p.Place(p.Menu ? menuFrame : frame));
                        bool good;
                        if (!wide) good = SameRect(after, before, .001f);
                        else
                        {
                            good = Inside(after, frameRect, .01f);
                            if (exact)
                            {
                                var asView = ScreenRect(p.Place(p.Menu ? frameViewMenu : frameView));
                                good &= SameRect(after, new Rect(asView.x + px.xMin, asView.y, asView.width, asView.height), .01f);
                            }
                            if (p.EdgeAnchored && !Inside(before, frameRect, .01f)) outside++;
                        }
                        if (!good)
                            Debug.LogError("[CaughtCardLayoutTests] " + p.Name + " on " + view.x + " x " + view.y + ": " + Px(after) + " in the frame "
                                + Px(frameRect) + ", " + Px(before) + " on the canvas");
                        ok &= good;
                    }
                    // The control: on a wider view the canvas's own edges put the edge-anchored pieces (the room, the threat, the key panel) outside the frame.
                    if (wide && outside != EdgeAnchoredCount)
                    {
                        Debug.LogError("[CaughtCardLayoutTests] " + view.x + " x " + view.y + ": " + outside + " of " + EdgeAnchoredCount + " edge-anchored pieces stood outside the frame on the canvas");
                        ok = false;
                    }
                }
                finally
                {
                    UnityEngine.Object.DestroyImmediate(canvas.gameObject);
                    if (frameView != null) UnityEngine.Object.DestroyImmediate(frameView.gameObject);
                }
            }
            return ok;
        });

        Check("the full-screen layers stay on the canvas and cover the view to 0.01 px at every size: 'Menu' (the paper wash) and a full-canvas layer pivoted at its corner (the key HUD's panel root)", () =>
        {
            var ok = true;
            foreach (var view in FrameViews)
            {
                var canvas = StandInCanvas(view);
                try
                {
                    var whole = new Rect(0f, 0f, view.x, view.y);
                    var good = SameRect(ScreenRect(StandInLayer(canvas, "Menu", new Vector2(.5f, .5f))), whole, .01f)
                        && SameRect(ScreenRect(StandInLayer(canvas, "KeyHud / Panel", Vector2.zero)), whole, .01f);
                    if (!good) Debug.LogError("[CaughtCardLayoutTests] a full-screen layer does not cover " + view.x + " x " + view.y);
                    ok &= good;
                }
                finally
                {
                    UnityEngine.Object.DestroyImmediate(canvas.gameObject);
                }
            }
            return ok;
        });

        // Unity's own layout of the card's text, on the game's own font.
        var bayon = Resources.Load<Font>("Fonts/Bayon-Regular");

        Check("Unity lays text in this Editor: the game's Bayon (Resources Fonts/Bayon-Regular) loads, dynamic, and a 20 row is one line 36 +- 2 tall (1.807 x 20)", () =>
        {
            if (bayon == null || !bayon.dynamic) return false;
            float[] tops, heights;
            return UnityRows(bayon, "<size=20> </size>", 20, out tops, out heights) && heights.Length == 1 && Mathf.Abs(heights[0] - 20f * BayonLine) <= 2f;
        }, NoLayout);

        Check("the control, Unity's rule: at overlayText's own size 20, a row under it is laid as tall as a 20 row though alone it is shorter (the pause card's 13-size legend slot, 36 tall in the s16 capture; the caught text's 8-size blank)", () =>
        {
            var h20 = AloneHeight(bayon, 20);
            float[] tops, heights;
            var ok = h20 > 0f && UnityRows(bayon, PauseCard, OverlaySize, out tops, out heights) && heights.Length == 7 && Mathf.Abs(heights[2] - h20) < .5f
                && AloneHeight(bayon, 13) < h20 - 5f;
            ok &= UnityRows(bayon, CaughtText(3), OverlaySize, out tops, out heights) && heights.Length == 10 && Mathf.Abs(heights[2] - h20) < .5f
                && AloneHeight(bayon, 8) < h20 - 5f;
            return ok;
        });

        Check("Unity lays the caught text at CaughtTextSize with every row as tall as its size alone (88, 28, 8, 24, then 6, 17 x n, 22 or 18, then 20), so F3's line model holds, n = 0 to 3", () =>
        {
            var own = GameConst("CaughtTextSize");
            for (var n = 0; n <= 3; n++)
            {
                var text = CaughtText(n);
                var sizes = RowSizes(text);
                float[] tops, heights;
                if (!UnityRows(bayon, text, own, out tops, out heights) || heights.Length != sizes.Length) return false;
                for (var i = 0; i < sizes.Length; i++)
                {
                    var alone = AloneHeight(bayon, sizes[i]);
                    if (alone <= 0f || Mathf.Abs(heights[i] - alone) >= .5f)
                    {
                        Debug.LogError("[CaughtCardLayoutTests] n=" + n + " row " + i + " (size " + sizes[i] + "): " + heights[i] + " tall in the card, " + alone + " alone");
                        return false;
                    }
                }
            }
            return true;
        });

        Check("the gaps from Unity's slots (as MenuLineSlots reads them) and the graphic line's caps at CaughtTextSize: subtitle to stats 92, stats to the log 34, the log to TRY AGAIN 58 (the stats 57.2 with none) within 2 px, pitch 30.7 within 1 px, the block 12.8 above the screen centre within 2 px, n = 0 to 3", () =>
        {
            var own = GameConst("CaughtTextSize");
            var gap = GameConstFloat("CaughtSubtitleGap");
            var ok = true;
            for (var n = 0; n <= 3; n++)
            {
                var text = CaughtText(n);
                var action = ActionLine(n);
                float[] tops, heights;
                if (!UnityRows(bayon, text, own, out tops, out heights) || heights.Length != action + 1) return false;
                var m = Gaps(tops, heights, action, n, gap);
                ok &= Near(m.SubtitleToStats, 92f, GapTolerance) && Near(m.LastToTryAgain, n == 0 ? 57.2f : 58f, GapTolerance) && Near(m.BlockAbove, 12.8f, BlockTolerance);
                if (n > 0) ok &= Near(m.StatsToLog, 34f, GapTolerance);
                if (n >= 2) ok &= Near(m.Pitch, 30.7f, PitchTolerance);
                // For the record: the same text at overlayText's own size 20 (Unity's rule puts today's gaps back).
                var at20 = UnityRows(bayon, text, OverlaySize, out tops, out heights) && heights.Length == action + 1 ? "; at own size 20 it would read " + Describe(Gaps(tops, heights, action, n, gap), n) : "";
                Debug.Log("[CaughtCardLayoutTests] Unity n=" + n + " at own size " + own + ": " + Describe(m, n) + at20);
            }
            return ok;
        });

        Debug.Log("[CaughtCardLayoutTests] PASS: " + checks + " checks");
    }

    /// <summary>The caught card for one overlayText (FIX_CARD_VL217 section F3), in px on the 1080 canvas.</summary>
    sealed class CardModel
    {
        public float SubtitleToStats, StatsToLog, Pitch, LastToTryAgain, BlockAbove;
    }

    // The graphic line's line model of a card's text: every row at its own size (its biggest <size=N>, else overlayText's 20),
    // stacked MiddleCenter on CardCentre. Each row's top (y down) and height. Unity agrees only while no row is under the Text's
    // own size (the card lays its text at CaughtTextSize: the Unity checks).
    static void LineModelRows(string text, out float[] tops, out float[] heights)
    {
        var size = new Regex("<size=(\\d+)>");
        var lines = text.Split('\n');
        tops = new float[lines.Length];
        heights = new float[lines.Length];
        var total = 0f;
        for (var i = 0; i < lines.Length; i++)
        {
            var biggest = 0;
            foreach (Match mt in size.Matches(lines[i])) biggest = Mathf.Max(biggest, int.Parse(mt.Groups[1].Value));
            heights[i] = (biggest > 0 ? biggest : OverlaySize) * BayonLine;
            total += heights[i];
        }
        var y = CardCentre - total * .5f;
        for (var i = 0; i < lines.Length; i++)
        {
            tops[i] = y;
            y += heights[i];
        }
    }

    // Unity's own layout of a card's text: a TextGenerator on the game's font with overlayText's settings (FrontRooms3DGame.Text
    // and BuildHud: 1440 x 760, the pivot in the middle, MiddleCenter, rich text, line spacing 1, wrap, vertical overflow; as
    // Text.GetGenerationSettings gives them) at <paramref name="ownSize"/> on a 1080 canvas (scale 1), read as
    // FrontRooms3DGame.MenuLineSlots reads it: each line's top (y down, overlayText centred on CardCentre) and its height.
    // False when Unity laid no line.
    static bool UnityRows(Font font, string text, int ownSize, out float[] tops, out float[] heights)
    {
        tops = new float[0];
        heights = new float[0];
        if (font == null) return false;
        var settings = new TextGenerationSettings();
        settings.font = font;
        settings.fontSize = ownSize;
        settings.fontStyle = FontStyle.Normal;
        settings.lineSpacing = 1f;
        settings.richText = true;
        settings.scaleFactor = 1f;
        settings.textAnchor = TextAnchor.MiddleCenter;
        settings.alignByGeometry = false;
        settings.resizeTextForBestFit = false;
        settings.resizeTextMinSize = 10;
        settings.resizeTextMaxSize = 40;
        settings.updateBounds = false;
        settings.horizontalOverflow = HorizontalWrapMode.Wrap;
        settings.verticalOverflow = VerticalWrapMode.Overflow;
        settings.generationExtents = new Vector2(OverlayWidth, OverlayHeight);
        settings.pivot = new Vector2(.5f, .5f);
        settings.color = Color.black;
        var generator = new TextGenerator();
        generator.Populate(text, settings);
        var lines = generator.lines;
        if (lines == null || lines.Count == 0) return false;
        tops = new float[lines.Count];
        heights = new float[lines.Count];
        for (var i = 0; i < lines.Count; i++)
        {
            tops[i] = CardCentre - lines[i].topY;
            heights[i] = lines[i].height;
        }
        return true;
    }

    // A row of <paramref name="size"/> laid alone at that own size (so no larger own size raises it): its height in Unity; -1 if none.
    static float AloneHeight(Font font, int size)
    {
        float[] tops, heights;
        return size > 0 && UnityRows(font, "<size=" + size + "> </size>", size, out tops, out heights) && heights.Length == 1 ? heights[0] : -1f;
    }

    // The size each row of a card's text carries (its <size=N> tag around the whole row), -1 for a row without one.
    static int[] RowSizes(string text)
    {
        var tag = new Regex("^<size=(\\d+)>.*</size>$");
        var rows = text.Split('\n');
        var sizes = new int[rows.Length];
        for (var i = 0; i < rows.Length; i++)
        {
            var m = tag.Match(rows[i]);
            sizes[i] = m.Success ? int.Parse(m.Groups[1].Value) : -1;
        }
        return sizes;
    }

    // The card's lines on those rows: CAUGHT in the text, the subtitle by section E1 (caps top <paramref name="subtitleGap"/> under
    // CAUGHT's caps foot, by glyph quads), the stats and the log in Plex Mono 20 on slots 3 and 5 on, TRY AGAIN in Bayon 20 on
    // <paramref name="action"/>; each one-line Text centred on its slot (the slot's middle: its top plus half its height).
    static CardModel Gaps(float[] tops, float[] heights, int action, int logLines, float subtitleGap)
    {
        var caughtFoot = tops[0] + 88f * BayonAscent;
        var caughtTop = caughtFoot - 88f * BayonCaps;
        var subtitleFoot = caughtFoot + subtitleGap + 28f * BayonCaps;
        var statsFoot = PlexBaseline(tops[3], heights[3]);
        var tryAgainFoot = tops[action] + heights[action] * .5f - 20f * BayonLine * .5f + 20f * BayonAscent;
        var m = new CardModel();
        m.SubtitleToStats = statsFoot - 20f * PlexCaps - subtitleFoot;
        var lastFoot = statsFoot;
        if (logLines > 0)
        {
            var first = PlexBaseline(tops[5], heights[5]);
            m.StatsToLog = first - 20f * PlexCaps - statsFoot;
            if (logLines > 1) m.Pitch = PlexBaseline(tops[6], heights[6]) - first;
            lastFoot = PlexBaseline(tops[4 + logLines], heights[4 + logLines]);
        }
        m.LastToTryAgain = tryAgainFoot - 20f * BayonCaps - lastFoot;
        m.BlockAbove = ScreenCentre - (caughtTop + tryAgainFoot) * .5f;
        return m;
    }

    // A one-line Plex Mono 20 Text centred on a slot: its baseline (y down).
    static float PlexBaseline(float top, float height) => top + height * .5f - 20f * PlexLine * .5f + 20f * PlexAscent;

    static string Describe(CardModel m, int logLines) => "subtitle->stats " + m.SubtitleToStats.ToString("0.0") + ", stats->log "
        + (logLines > 0 ? m.StatsToLog.ToString("0.0") : "-") + ", pitch " + (logLines >= 2 ? m.Pitch.ToString("0.00") : "-") + ", last->TRY AGAIN "
        + m.LastToTryAgain.ToString("0.0") + ", block " + m.BlockAbove.ToString("0.00") + " above the centre";

    static bool Near(float value, float target, float tolerance) => Mathf.Abs(value - target) <= tolerance;

    static string CaughtText(int logSlots) => CaughtTextTitled("CAUGHT", logSlots);

    static string CaughtTextTitled(string title, int logSlots) => (string)typeof(FrontRooms3DGame).GetMethod("CaughtText", Statics).Invoke(null, new object[] { title, logSlots });

    static int ActionLine(int logSlots) => (int)typeof(FrontRooms3DGame).GetMethod("CaughtActionLineFor", Statics).Invoke(null, new object[] { logSlots });

    static int GameConst(string name) => (int)typeof(FrontRooms3DGame).GetField(name, Statics).GetRawConstantValue();

    static float GameConstFloat(string name) => (float)typeof(FrontRooms3DGame).GetField(name, Statics).GetRawConstantValue();

    static object Get(FrontRooms3DGame game, string property) => typeof(FrontRooms3DGame).GetProperty(property, Members).GetValue(game, null);

    static void Call(FrontRooms3DGame game, string method, params object[] args)
    {
        var info = typeof(FrontRooms3DGame).GetMethod(method, Members);
        if (info == null) throw new MissingMemberException("FrontRooms3DGame", method);
        info.Invoke(game, args.Length == 0 ? null : args);
    }

    static Text CardText(FrontRooms3DGame game, int k) => (Text)typeof(FrontRooms3DGame).GetMethod("CardText", Members).Invoke(game, new object[] { k });

    static float CardWidth(FrontRooms3DGame game, int k, Text text) => (float)typeof(FrontRooms3DGame).GetMethod("CardWidth", Members).Invoke(game, new object[] { k, text });

    // Every line's first colon (either form) at the same index.
    static bool OneColumn(string[] lines, int column)
    {
        foreach (var line in lines)
            if (line.IndexOfAny(new[] { ':', '\uFF1A' }) != column) return false;
        return true;
    }

    // The aligned lines are the given ones led with spaces only.
    static bool SameWords(string[] given, string[] aligned)
    {
        if (given.Length != aligned.Length) return false;
        for (var i = 0; i < given.Length; i++)
            if (aligned[i].TrimStart(' ') != given[i] || !aligned[i].EndsWith(given[i], StringComparison.Ordinal)) return false;
        return true;
    }

    static bool Same(string[] a, string[] b)
    {
        if (a == null || b == null || a.Length != b.Length) return false;
        for (var i = 0; i < a.Length; i++)
            if (a[i] != b[i]) return false;
        return true;
    }

    // One check: logged when it holds, else the run stops with its name (and <paramref name="hint"/>, what a failure may mean).
    static void Check(string name, Func<bool> test, string hint = "")
    {
        checks++;
        bool ok;
        try { ok = test(); }
        catch (Exception e) { throw new Exception("[CaughtCardLayoutTests] FAIL: " + name + hint + " (" + e.GetType().Name + ": " + e.Message + ")\n" + e.StackTrace); }
        if (!ok) throw new Exception("[CaughtCardLayoutTests] FAIL: " + name + hint);
        Debug.Log("[CaughtCardLayoutTests] ok: " + name);
    }

    // ---------- the HUD content frame on a stand-in canvas ----------

    // View w, view h, then the frame's left and right edges in px (the info design line's PHONE_SCREEN_SPEC section 3.3: the
    // phone's right edge, floor((9 w + 16 h) / 18) on a view wider than 16:9): 16:9, 16:10, 5:4 and an upright tablet stay whole;
    // 21:9, 32:9 and their odd neighbours (a pixel short or over) take the centred 16:9 of the view's height.
    static readonly int[][] FrameCases =
    {
        new[] { 1920, 1080, 0, 1920 }, new[] { 1920, 1200, 0, 1920 }, new[] { 1280, 720, 0, 1280 }, new[] { 2560, 1440, 0, 2560 },
        new[] { 3840, 2160, 0, 3840 }, new[] { 1280, 1024, 0, 1280 }, new[] { 1024, 1366, 0, 1024 }, new[] { 2560, 1080, 320, 2240 },
        new[] { 3440, 1440, 440, 3000 }, new[] { 3840, 1080, 960, 2880 }, new[] { 5120, 1440, 1280, 3840 }, new[] { 2560, 1079, 321, 2239 },
        new[] { 2561, 1080, 321, 2240 }, new[] { 1920, 1079, 1, 1919 },
    };

    // The views the layout rows lay: four that keep the whole canvas, four wider ones whose frame is a whole 16:9, and an odd one.
    static readonly Vector2Int[] FrameViews =
    {
        new Vector2Int(1920, 1080), new Vector2Int(1920, 1200), new Vector2Int(1280, 720), new Vector2Int(1280, 1024),
        new Vector2Int(2560, 1080), new Vector2Int(3840, 1080), new Vector2Int(3440, 1440), new Vector2Int(5120, 1440),
        new Vector2Int(2560, 1079),
    };

    // A moved piece of the desktop HUD as BuildHud lays it: per level, outermost first, its anchor (its pivot too, as
    // TypographyGroup, Panel and Text set both), its position and its size, in threes. Menu: it stands in 'Menu''s content frame;
    // EdgeAnchored: it hangs from a side of the screen (the room and threat typography, the key panel), the rest from the middle.
    sealed class Piece
    {
        public string Name;
        public bool Menu, EdgeAnchored;
        public Vector2[] Levels;

        // The piece built under <paramref name="parent"/>, each level as BuildHud sets it; the innermost level back.
        public RectTransform Place(RectTransform parent)
        {
            var at = parent;
            for (var i = 0; i + 2 < Levels.Length; i += 3)
            {
                var go = new GameObject("HUD FRAME TEST / " + Name, typeof(RectTransform)) { hideFlags = HideFlags.HideAndDontSave };
                var rt = (RectTransform)go.transform;
                rt.SetParent(at, false);
                rt.anchorMin = Levels[i];
                rt.anchorMax = Levels[i];
                rt.pivot = Levels[i];
                rt.anchoredPosition = Levels[i + 1];
                rt.sizeDelta = Levels[i + 2];
                at = rt;
            }
            return at;
        }
    }

    static Piece Hud(string name, bool edge, params Vector2[] levels) => new Piece { Name = name, EdgeAnchored = edge, Levels = levels };

    static Piece Card(string name, params Vector2[] levels) => new Piece { Name = name, Menu = true, Levels = levels };

    static Vector2 V(float x, float y) => new Vector2(x, y);

    // BuildHud's desktop numbers (FrontRooms3DGame.BuildHud, BuildDesktopMenu), the pieces and one child of each.
    static readonly Piece[] MovedPieces =
    {
        Hud("Room typography", true, V(0f, 1f), V(72f, -72f), V(505f, 144f)),
        Hud("Room typography / Room", true, V(0f, 1f), V(72f, -72f), V(505f, 144f), V(0f, 1f), V(24f, -44f), V(505f, 72f)),
        Hud("Threat typography", true, V(1f, 1f), V(-72f, -72f), V(720f, 144f)),
        Hud("Threat typography / Threat state", true, V(1f, 1f), V(-72f, -72f), V(720f, 144f), V(1f, 1f), V(-24f, -18f), V(660f, 40f)),
        Hud("Context panel (the flash line)", false, V(.5f, 0f), V(0f, 72f), V(920f, 120f)),
        Hud("Context panel / Context", false, V(.5f, 0f), V(0f, 72f), V(920f, 120f), V(.5f, .5f), V(10f, 0f), V(820f, 72f)),
        Hud("HUD / Captions", false, V(.5f, 0f), V(0f, 208f), V(920f, 50f)),
        Hud("HUD / Crosshair", false, V(.5f, .5f), V(0f, 0f), V(32f, 32f)),
        Hud("HUD / Crosshair / Key prompt", false, V(.5f, .5f), V(0f, 0f), V(32f, 32f), V(.5f, .5f), V(0f, -45f), V(720f, 26f)),
        Hud("HUD / Key", true, V(0f, 0f), V(72f, 118f), V(147f, 22f)),
        Hud("HUD / Key / Key label", true, V(0f, 0f), V(72f, 118f), V(147f, 22f), V(0f, 0f), V(54f, 0f), V(110f, 22f)),
        Hud("Title legend", false, V(.5f, .5f), V(0f, -168f), V(1440f, 24f)),
        Card("Menu text (the pause and caught cards)", V(.5f, .5f), V(0f, 30f), V(1440f, 760f)),
        Card("Menu stats (a card line on its slot)", V(.5f, .5f), V(0f, 30f + 60f), V(1440f, 36f)),
        Card("Display settings (the old settings card)", V(.5f, .5f), V(0f, 0f), V(920f, 720f)),
        Card("FrontRooms brand logo", V(.5f, .5f), V(0f, 0f), V(965f, 192f)),
    };

    static int EdgeAnchoredCount
    {
        get
        {
            var n = 0;
            foreach (var p in MovedPieces)
                if (p.EdgeAnchored) n++;
            return n;
        }
    }

    // CanvasScaler's ScaleWithScreenSize factor for the view (reference 1920 x 1080; match 1 above 16:9, else 0.5, as
    // FrontRooms3DGame.UpdateHudMatch sets it): 2 ^ lerp(log2(w / 1920), log2(h / 1080), match).
    static float HudScale(Vector2Int view)
    {
        var match = (long)view.x * 9 > (long)view.y * 16 ? 1f : .5f;
        return Mathf.Pow(2f, Mathf.Lerp(Mathf.Log(view.x / 1920f, 2f), Mathf.Log(view.y / 1080f, 2f), match));
    }

    // The HUD canvas of a view as an overlay canvas lays it, without a Canvas: its rect the view over the scale factor, scaled by
    // it, centred on the view, so its world space is the view's px (y up from the bottom-left corner).
    static RectTransform StandInCanvas(Vector2Int view)
    {
        var go = new GameObject("HUD FRAME TEST / canvas " + view.x + " x " + view.y, typeof(RectTransform)) { hideFlags = HideFlags.HideAndDontSave };
        var rt = (RectTransform)go.transform;
        var s = HudScale(view);
        rt.anchorMin = new Vector2(.5f, .5f);
        rt.anchorMax = new Vector2(.5f, .5f);
        rt.pivot = new Vector2(.5f, .5f);
        rt.sizeDelta = new Vector2(view.x / s, view.y / s);
        rt.localScale = new Vector3(s, s, 1f);
        rt.position = new Vector3(view.x * .5f, view.y * .5f, 0f);
        return rt;
    }

    // A content frame made and laid by the game's own code (FrontRooms3DGame.NewHudFrame, FitHudFrame) for the view.
    static RectTransform StandInFrame(RectTransform parent, Vector2Int view)
    {
        var make = typeof(FrontRooms3DGame).GetMethod("NewHudFrame", Statics);
        var fit = typeof(FrontRooms3DGame).GetMethod("FitHudFrame", Statics);
        if (make == null) throw new MissingMemberException("FrontRooms3DGame", "NewHudFrame");
        if (fit == null) throw new MissingMemberException("FrontRooms3DGame", "FitHudFrame");
        var frame = (RectTransform)make.Invoke(null, new object[] { parent, "HUD FRAME TEST / frame" });
        frame.gameObject.hideFlags = HideFlags.HideAndDontSave;
        fit.Invoke(null, new object[] { frame, view.x, view.y });
        return frame;
    }

    // A full-screen layer on <paramref name="parent"/>: anchors 0 to 1, no offsets, pivoted at <paramref name="pivot"/> ('Menu' in
    // the middle, the key HUD's panel root at its corner).
    static RectTransform StandInLayer(RectTransform parent, string name, Vector2 pivot)
    {
        var go = new GameObject("HUD FRAME TEST / " + name, typeof(RectTransform)) { hideFlags = HideFlags.HideAndDontSave };
        var rt = (RectTransform)go.transform;
        rt.SetParent(parent, false);
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.pivot = pivot;
        rt.offsetMin = Vector2.zero;
        rt.offsetMax = Vector2.zero;
        return rt;
    }

    static readonly Vector3[] frameCorners = new Vector3[4];

    // A RectTransform's rect in the stand-in's world space: the view's px, y up.
    static Rect ScreenRect(RectTransform rt)
    {
        rt.GetWorldCorners(frameCorners);
        return Rect.MinMaxRect(frameCorners[0].x, frameCorners[0].y, frameCorners[2].x, frameCorners[2].y);
    }

    static bool SameRect(Rect a, Rect b, float tolerance) =>
        Near(a.xMin, b.xMin, tolerance) && Near(a.xMax, b.xMax, tolerance) && Near(a.yMin, b.yMin, tolerance) && Near(a.yMax, b.yMax, tolerance);

    static bool Inside(Rect a, Rect outer, float tolerance) =>
        a.xMin >= outer.xMin - tolerance && a.xMax <= outer.xMax + tolerance && a.yMin >= outer.yMin - tolerance && a.yMax <= outer.yMax + tolerance;

    static string Px(Rect r) => r.xMin.ToString("0.###") + "-" + r.xMax.ToString("0.###") + " x " + r.yMin.ToString("0.###") + "-" + r.yMax.ToString("0.###");
}
