// FrontRoomsPhoneHintsTests: the phone's key hints (N30, 2026-12-04). The learned flags behind the tutorial's rules and the
// PHONE HINTS row (FrontRoomsPhoneHints' static half: OFF retires every keyboard and pad hint, ON gives them all back, a key's
// use sets its own bit on its own device only, the bits in the tutorial's order), every table keeping the words lines' dot,
// and the prompt bar's Role.Paths glyphs the hint lines draw (a keycap a key, a key given twice drawn once, an empty path
// nothing, PageUp as PG UP, d-pad arms in a row as one plus, arrays compared by reference, PixelDensity leaving the layout),
// the pad's two page keys, LB and RB (2026-12-20: the screens wrapping both ways, the SCREENS hint's pair, what is left of it when
// SPRINT or USE sits on a shoulder; under a bindings key of its own, the player's never read or written),
// and the column's place by side and view (A78, BUILD_BRIEF 2.6: on the raised phone's inner side on a handheld and, since Red's
// answer of 2026-12-05 08:07:22 put the desktop's phone at the right too, on every desktop, three lines kept under the
// stamina dashes under the crosshair). EditMode, no scene. Batch: -executeMethod FrontRoomsPhoneHintsTests.RunBatch
// -quit. Reads the player's learned-flag keys first (N30's two, and A78's two first-time touch cues, which PHONE HINTS also
// retires and gives back: GESTURE_SPEC 16 L7) and puts them back exactly as found (absent stays absent), then saves, so no
// profile's flags change. Pins English while it runs. A check this machine cannot make (no font to measure) is skipped with a
// note, never passed. ASCII, no tuples (editor-script rule). It refuses to run in Play mode, where it would restart the live
// hints' 60 s clocks.
using System;
using System.Collections.Generic;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using Bind = FrontRoomsInput.Bind;
using Hint = FrontRoomsPhoneHints.Hint;
using Page = FrontRoomsPhonePage;
using Prompt = FrontRoomsPromptBar.Prompt;

public static class FrontRoomsPhoneHintsTests
{
    static readonly List<string> lines = new List<string>();
    static int failed, skipped;

    public static void RunBatch()
    {
        var ok = Run();
        EditorApplication.Exit(ok ? 0 : 1);
    }

    [MenuItem("FrontRooms/Tests/Phone Hints")]
    public static void RunFromMenu() => Run();

    static bool Run()
    {
        // Flags() gives every hint back, which zeroes the hints' 60 s clocks: in Play mode those are the live run's.
        if (EditorApplication.isPlaying)
        {
            Debug.LogWarning("[PhoneHintsTests] not run: stop Play mode first (the checks would restart the live phone hints' 60 s clocks)");
            return false;
        }
        lines.Clear();
        failed = skipped = 0;
        var language = FrontRoomsLanguage.Current;
        var hadKeys = PlayerPrefs.HasKey(FrontRoomsPhoneHints.KeysPref);
        var hadPad = PlayerPrefs.HasKey(FrontRoomsPhoneHints.PadPref);
        var keys = PlayerPrefs.GetInt(FrontRoomsPhoneHints.KeysPref, 0);
        var pad = PlayerPrefs.GetInt(FrontRoomsPhoneHints.PadPref, 0);
        // A78 (L7): the edge mark's and PUT AWAY's flags, the touch layer's, written by SetPhoneHintsTaught too.
        var hadEdge = PlayerPrefs.HasKey(FrontRoomsTouchControls.TaughtPhoneEdgeKey);
        var hadAside = PlayerPrefs.HasKey(FrontRoomsTouchControls.TaughtPhoneAsideKey);
        var edge = PlayerPrefs.GetInt(FrontRoomsTouchControls.TaughtPhoneEdgeKey, 0);
        var aside = PlayerPrefs.GetInt(FrontRoomsTouchControls.TaughtPhoneAsideKey, 0);
        // TR17: the map legend's time on the glass, written by SetPhoneHintsTaught too.
        var hadLegend = PlayerPrefs.HasKey(FrontRoomsPhoneLegend.Pref);
        var legend = PlayerPrefs.GetFloat(FrontRoomsPhoneLegend.Pref, 0f);
        // TW3: the way back's raise counts, written by SetPhoneHintsTaught too.
        var hadBackKeys = PlayerPrefs.HasKey(FrontRoomsPhoneHints.BackKeysPref);
        var hadBackPad = PlayerPrefs.HasKey(FrontRoomsPhoneHints.BackPadPref);
        var backKeys = PlayerPrefs.GetInt(FrontRoomsPhoneHints.BackKeysPref, 0);
        var backPad = PlayerPrefs.GetInt(FrontRoomsPhoneHints.BackPadPref, 0);
        // TW6: the warn bar's remedy flag, written by SetPhoneHintsTaught too.
        var hadRemedy = PlayerPrefs.HasKey(FrontRoomsPhone.RemedyPref);
        var remedy = PlayerPrefs.GetInt(FrontRoomsPhone.RemedyPref, 0);
        try
        {
            FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.All[0]);  // English
            Order();
            Flags();
            Words();
            Bars();
            Pages();
            Placement();
        }
        catch (Exception e)
        {
            Check(false, "no exception: " + e.GetType().Name + " " + e.Message);
        }
        finally
        {
            if (hadKeys) PlayerPrefs.SetInt(FrontRoomsPhoneHints.KeysPref, keys);
            else PlayerPrefs.DeleteKey(FrontRoomsPhoneHints.KeysPref);
            if (hadPad) PlayerPrefs.SetInt(FrontRoomsPhoneHints.PadPref, pad);
            else PlayerPrefs.DeleteKey(FrontRoomsPhoneHints.PadPref);
            if (hadEdge) PlayerPrefs.SetInt(FrontRoomsTouchControls.TaughtPhoneEdgeKey, edge);
            else PlayerPrefs.DeleteKey(FrontRoomsTouchControls.TaughtPhoneEdgeKey);
            if (hadAside) PlayerPrefs.SetInt(FrontRoomsTouchControls.TaughtPhoneAsideKey, aside);
            else PlayerPrefs.DeleteKey(FrontRoomsTouchControls.TaughtPhoneAsideKey);
            if (hadLegend) PlayerPrefs.SetFloat(FrontRoomsPhoneLegend.Pref, legend);
            else PlayerPrefs.DeleteKey(FrontRoomsPhoneLegend.Pref);
            if (hadBackKeys) PlayerPrefs.SetInt(FrontRoomsPhoneHints.BackKeysPref, backKeys);
            else PlayerPrefs.DeleteKey(FrontRoomsPhoneHints.BackKeysPref);
            if (hadBackPad) PlayerPrefs.SetInt(FrontRoomsPhoneHints.BackPadPref, backPad);
            else PlayerPrefs.DeleteKey(FrontRoomsPhoneHints.BackPadPref);
            if (hadRemedy) PlayerPrefs.SetInt(FrontRoomsPhone.RemedyPref, remedy);
            else PlayerPrefs.DeleteKey(FrontRoomsPhone.RemedyPref);
            PlayerPrefs.Save();   // SetPhoneHintsTaught saved the test's values: the disk gets the player's back
            FrontRoomsLanguage.PreviewForTest(language);
        }
        var verdict = (failed == 0 ? "PASS: " : "FAIL: ") + (lines.Count - failed - skipped) + " passed, " + failed + " failed"
            + (skipped > 0 ? ", " + skipped + " skipped" : "");
        var report = "[PhoneHintsTests] " + verdict + "\n" + string.Join("\n", lines.ToArray());
        if (failed == 0) Debug.Log(report); else Debug.LogError(report);
        return failed == 0;
    }

    // The saved masks hold a bit a hint in the tutorial's order (08:52): append only, never reorder.
    static void Order()
    {
        var names = Enum.GetNames(typeof(Hint));
        Check(names.Length == FrontRoomsPhoneHints.Count, "Count matches the Hint enum (" + names.Length + ")");
        var order = string.Join(" ", names);
        Check(order == "Phone Screens Floor Zoom Stamp Place Pointer Open List Back Page", "the bits in the tutorial's order (" + order + ")");
        Check(FrontRoomsPhoneHints.KeysPref == "FrontRooms.Touch.Taught.PhoneKeys" && FrontRoomsPhoneHints.PadPref == "FrontRooms.Touch.Taught.PhonePad",
            "the two keys under the touch hints' prefix");
    }

    static void Flags()
    {
        var all = (1 << FrontRoomsPhoneHints.Count) - 1;
        PlayerPrefs.DeleteKey(FrontRoomsPhoneHints.KeysPref);
        PlayerPrefs.DeleteKey(FrontRoomsPhoneHints.PadPref);
        var none = true;
        for (var i = 0; i < FrontRoomsPhoneHints.Count; i++)
            none &= !FrontRoomsPhoneHints.Taught((Hint)i, false) && !FrontRoomsPhoneHints.Taught((Hint)i, true);
        Check(none, "a fresh profile has learned nothing");
        Check(FrontRoomsPhoneHints.PhoneHintsOn, "a fresh profile reads PHONE HINTS ON");

        FrontRoomsPhoneHints.SetPhoneHintsTaught(true);
        Check(Keys() == all && Pad() == all, "OFF retires every keyboard and pad hint (" + Keys() + ", " + Pad() + ")");
        Check(!FrontRoomsPhoneHints.PhoneHintsOn, "OFF reads OFF");
        Check(FrontRoomsTouchControls.TaughtPhoneEdge && FrontRoomsTouchControls.TaughtPhoneAside,
            "OFF retires A78's two touch cues, the edge mark and PUT AWAY (L7)");
        Check(!FrontRoomsPhoneLegend.On, "OFF retires the map's legend (TR17)");
        Check(FrontRoomsPhoneHints.BackTaught(false) && FrontRoomsPhoneHints.BackTaught(true), "OFF retires the way back's line on keys and pads (TW3)");
        Check(!FrontRoomsPhone.RemedyUnlearned, "OFF retires the warn bar's remedy line (TW6)");

        FrontRoomsPhoneHints.SetPhoneHintsTaught(false);
        Check(Keys() == 0 && Pad() == 0, "ON gives every hint back (" + Keys() + ", " + Pad() + ")");
        Check(FrontRoomsPhoneHints.PhoneHintsOn, "ON reads ON");
        Check(!FrontRoomsTouchControls.TaughtPhoneEdge && !FrontRoomsTouchControls.TaughtPhoneAside
            && FrontRoomsTouchControls.EdgeReturns == 0 && FrontRoomsTouchControls.AsideCueShownFor == 0f,
            "ON gives both touch cues back and restarts their counts (L7)");
        Check(FrontRoomsPhoneLegend.On && FrontRoomsPhoneLegend.Seconds == 0f, "ON gives the map's legend back with its whole time (TR17)");
        Check(FrontRoomsPhoneHints.BackRaisesDone(false) == 0 && FrontRoomsPhoneHints.BackRaisesDone(true) == 0,
            "ON gives the way back's line back, its raises counted from 0 (TW3)");
        FrontRoomsPhoneHints.RaisedByOwnInput(false);
        Check(FrontRoomsPhoneHints.BackRaisesDone(false) == 1 && !FrontRoomsPhoneHints.BackTaught(false), "one raise by a key: 1 of 2, still shown (TW3)");
        FrontRoomsPhoneHints.RaisedByOwnInput(false);
        FrontRoomsPhoneHints.RaisedByOwnInput(false);
        Check(FrontRoomsPhoneHints.BackRaisesDone(false) == FrontRoomsPhoneHints.BackRaises && FrontRoomsPhoneHints.BackTaught(false)
            && !FrontRoomsPhoneHints.BackTaught(true), "two raises by a key: learned on the keyboard only; a third counts no further (TW3)");
        FrontRoomsPhoneHints.SetPhoneHintsTaught(false);
        Check(FrontRoomsPhone.RemedyUnlearned, "ON gives the warn bar's remedy line back (TW6)");

        FrontRoomsPhoneHints.Used(Hint.Stamp, false);
        Check(Keys() == 1 << (int)Hint.Stamp && Pad() == 0, "a key's use sets its own bit, the keyboard's only (" + Keys() + ", " + Pad() + ")");
        Check(FrontRoomsPhoneHints.Taught(Hint.Stamp, false) && !FrontRoomsPhoneHints.Taught(Hint.Stamp, true), "keyboard and pad are learned apart");
        FrontRoomsPhoneHints.Used(Hint.Stamp, false);
        FrontRoomsPhoneHints.Used(Hint.Back, true);
        Check(Keys() == 1 << (int)Hint.Stamp && Pad() == 1 << (int)Hint.Back,
            "a second use changes nothing; a pad's use sets the pad's bit (" + Keys() + ", " + Pad() + ")");
        FrontRoomsPhoneHints.SetTaught(Hint.Stamp, false, false);
        Check(Keys() == 0 && Pad() == 1 << (int)Hint.Back, "SetTaught gives one hint back, on one device (" + Keys() + ", " + Pad() + ")");

        // The touch cues retired, so the next two read the keyboard's and the pad's bits alone, whichever input is in hand (with
        // touch in hand an unlearned cue holds the row ON: the last check).
        FrontRoomsTouchControls.SetPhoneCuesTaught(true);
        // The pad's POINTER bit (no pad key) never holds the row ON, whichever device is in hand.
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.KeysPref, all);
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.PadPref, all & ~(1 << (int)Hint.Pointer));
        Check(!FrontRoomsPhoneHints.PhoneHintsOn, "the pad's POINTER bit alone reads OFF");
        // One keyboard hint left: ON with the keyboard in hand, OFF with a pad in hand.
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.KeysPref, all & ~(1 << (int)Hint.Back));
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.PadPref, all);
        Check(FrontRoomsPhoneHints.PhoneHintsOn == !FrontRoomsInput.PadInUse,
            "one keyboard hint left reads ON with the keyboard in hand (pad in use: " + FrontRoomsInput.PadInUse + ")");
        // A78 (L7): every key and pad hint learned, the edge mark not: ON with touch in hand, OFF with a keyboard or a pad.
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.KeysPref, all);
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.PadPref, all);
        FrontRoomsTouchControls.SetPhoneTaught(true, false);
        var touch = FrontRoomsHandheld.Active && FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Touch;
        Check(FrontRoomsPhoneHints.PhoneHintsOn == (touch && FrontRoomsTouchControls.PhoneCues),
            "an unlearned touch cue holds the row ON with touch in hand only (touch in hand: " + touch + ")");
    }

    // Every table keeps the words lines' dot (a short column wraps the line there) and {0} in the rows whose verb follows the
    // glyph (the hint's verb is the text after {0}). A table without the row gives the English, which passes.
    static void Words()
    {
        var bad = new List<string>();
        var dotted = new[] { "SCROLL  \u00B7  ZOOM", "SCROLL  \u00B7  CHOOSE", "HOLD RIGHT CLICK  \u00B7  POINTER" };
        var placed = new[] { "{0}  OPEN", "{0}  CHOOSE" };
        foreach (var lang in FrontRoomsLanguage.All)
        {
            foreach (var key in dotted)
                if (FrontRoomsLanguage.TIn(lang, key).IndexOf('\u00B7') < 0) bad.Add(lang.Code + " " + key);
            foreach (var key in placed)
                if (FrontRoomsLanguage.TIn(lang, key).IndexOf("{0}", StringComparison.Ordinal) < 0) bad.Add(lang.Code + " " + key);
        }
        Check(bad.Count == 0, "every table keeps the words lines' dot and the verbs' {0}" + (bad.Count > 0 ? ": " + string.Join(", ", bad.ToArray()) : ""));
    }

    // The hint lines' glyphs at scale 1, drawn as the lines draw them (Hud, Keyline): a digit's keycap 24 units (the band),
    // 4 between two glyphs, PG UP and PG DN 55 or 56 (five Plex Mono advances of 7.8, or 8 where the face rounds them, plus
    // 8 a side). The same array for the keys and the pad, so the device in hand changes nothing.
    static void Bars()
    {
        var mono = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        if (mono == null) { Skip("the bar's widths: Fonts/IBMPlexMono-Regular not found"); return; }
        var go = new GameObject("phone hints test", typeof(RectTransform)) { hideFlags = HideFlags.HideAndDontSave };
        try
        {
            var bar = FrontRoomsPromptBar.Create((RectTransform)go.transform, mono, Color.white, Color.black, 1f);
            bar.Keyline = true;
            bar.Hud = true;
            var digits = new[] { "<Keyboard>/1", "<Keyboard>/2", "<Keyboard>/3" };
            var a = Prompt.Paths(digits, digits, null);
            Check(a.Same(Prompt.Paths(digits, digits, null)), "the same arrays: the same chip, nothing redrawn");
            Check(!a.Same(Prompt.Paths((string[])digits.Clone(), digits, null)), "a new array (a rebind): a new chip");
            Check(Near(Width(bar, digits), 80f), "1 2 3: three keycaps, 80 units (" + bar.Width + ")");
            Check(Near(Width(bar, new[] { "<Keyboard>/1", "<Keyboard>/1" }), 24f), "a key given twice is drawn once (" + bar.Width + ")");
            Check(Near(Width(bar, new[] { null, "", "<Keyboard>/1" }), 24f), "an empty path draws nothing (" + bar.Width + ")");
            // The pad's SCREENS pair (2026-12-20): no wider than the keyboard's three digits, so it stands wherever they fit (an iPhone SE).
            var pair = Width(bar, new[] { "<gamepad>/leftshoulder", "<gamepad>/rightshoulder" });
            var alone = Width(bar, new[] { "", "<gamepad>/rightshoulder" });
            Check(pair <= 80.01f && pair > alone && Near(pair, 2f * alone + 4f), "LB RB: two pills of one width, no wider than 1 2 3 (" + pair + "); one alone " + alone);
            Check(Near(Width(bar, new[] { "<Gamepad>/dpad/up", "<Gamepad>/dpad/down" }), 24f), "two d-pad arms in a row: one plus (" + bar.Width + ")");
            Check(Near(Width(bar, new[] { "<Gamepad>/dpad/left", "<Gamepad>/buttonNorth", "<Gamepad>/dpad/right" }), 80f),
                "d-pad arms apart stay apart (" + bar.Width + ")");
            // A legend measured as nothing leaves a keycap at the band's 24: no text was measured here.
            var pageUp = Width(bar, new[] { "<Keyboard>/pageUp" });
            if (Near(pageUp, 24f)) { Skip("PG UP's width: no text measured on this machine"); return; }
            Check(pageUp >= 54.99f && pageUp <= 56.01f, "PageUp as PG UP, 55 or 56 units, not PAGE UP's 71 (" + pageUp + ")");
            Width(bar, digits);
            var moved = Width(bar, new[] { "<Keyboard>/1", "<Keyboard>/2", "<Keyboard>/pageDown" });
            Check(moved >= 110.99f && moved <= 112.01f, "a new array redraws: 1 2 PG DN (" + moved + ")");

            bar.PixelDensity = .6667f;
            bar.Tick();
            Check(Near(bar.Width, moved), "PixelDensity under 1 px a unit leaves the layout as it was (" + bar.Width + ")");
            bar.PixelDensity = 0f;
            bar.Tick();
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(go);
        }
    }

    // The pad turns the phone's screens with its shoulders (the new default pad layout, Red's yes 2026-12-20): LB the one before, RB the
    // next, wrapping at both ends. The SCREENS hint shows the two of them, or the one the bindings leave, and counts while there is one. A
    // binding on a shoulder sends the page key to the button that binding left, but never to a stick's press: SPRINT's own is clicked by
    // the thumb that walks, so with SPRINT on LB there is no key for the screen before, and RB still goes round.
    static void Pages()
    {
        var wrong = new List<string>();
        if (FrontRoomsPhoneView.PageAfter(Page.Map, 1) != Page.Notes || FrontRoomsPhoneView.PageAfter(Page.Notes, 1) != Page.Documents) wrong.Add("RB is not the next");
        if (FrontRoomsPhoneView.PageAfter(Page.Documents, -1) != Page.Notes || FrontRoomsPhoneView.PageAfter(Page.Notes, -1) != Page.Map) wrong.Add("LB is not the one before");
        if (FrontRoomsPhoneView.PageAfter(Page.Documents, 1) != Page.Map) wrong.Add("RB does not wrap (" + FrontRoomsPhoneView.PageAfter(Page.Documents, 1) + ")");
        if (FrontRoomsPhoneView.PageAfter(Page.Map, -1) != Page.Documents) wrong.Add("LB does not wrap (" + FrontRoomsPhoneView.PageAfter(Page.Map, -1) + ")");
        Check(wrong.Count == 0, "LB and RB turn the screens, wrapping both ways" + (wrong.Count > 0 ? ": " + string.Join(", ", wrong.ToArray()) : ""));

        const string TestPrefKey = "FrontRooms.KeyBindings.PhoneHintsTests";
        const string LB = "<gamepad>/leftshoulder", RB = "<gamepad>/rightshoulder";
        var playerKey = FrontRoomsInput.BindingsPrefKey;
        var go = new GameObject("phone hints test keys") { hideFlags = HideFlags.HideAndDontSave };
        FrontRoomsInput.BindingsPrefKey = TestPrefKey;
        PlayerPrefs.DeleteKey(TestPrefKey);
        FrontRoomsInput.Shutdown();
        try
        {
            // Never woken (Edit mode): only its keys are asked for.
            var hints = go.AddComponent<FrontRoomsPhoneHints>();
            Check(ScreenKeys(hints) == LB + " " + RB && Counts(), "the pad's SCREENS hint is the pair LB RB, the one before first (" + ScreenKeys(hints) + ")");
            FrontRoomsInput.Assign(Bind.PadSprint, LB);
            Check(ScreenKeys(hints) == " " + RB && Counts(), "SPRINT on LB: no key for the screen before, not L3; RB alone is shown (" + ScreenKeys(hints) + ")");
            FrontRoomsInput.ResetAllPadBinds();
            FrontRoomsInput.Assign(Bind.PadSprint, RB);
            Check(ScreenKeys(hints) == LB + " " && Counts(), "SPRINT on RB: LB alone is shown (" + ScreenKeys(hints) + ")");
            FrontRoomsInput.ResetAllPadBinds();
            FrontRoomsInput.Assign(Bind.PadUse, LB);
            Check(ScreenKeys(hints) == "<gamepad>/buttonsouth " + RB, "USE on LB: the screen before moves to the A it left (" + ScreenKeys(hints) + ")");
            FrontRoomsInput.SwapInto(Bind.PadSprint, "<Gamepad>/buttonSouth");
            Check(ScreenKeys(hints) == " " + RB, "USE on LB and SPRINT on A: the chain ends on L3, so no key (" + ScreenKeys(hints) + ")");
            // The stamps have one key and no other way round: they follow SPRINT off X to the click it left (a save from before 2026-12-20 too).
            FrontRoomsInput.ResetAllPadBinds();
            FrontRoomsInput.Assign(Bind.PadSprint, "<Gamepad>/buttonWest");
            Resolve();
            var stamp = ((string[])ViewField("shortcutPath"))[(int)ViewField("PadCycle")];
            Check(stamp == "<gamepad>/leftstickpress" && ScreenKeys(hints) == LB + " " + RB, "SPRINT on X: LS cycles the stamps (" + stamp + ")");
            FrontRoomsInput.ResetAllPadBinds();
            Check(ScreenKeys(hints) == LB + " " + RB, "DEFAULTS brings the pair back (" + ScreenKeys(hints) + ")");
            // The keys in the constants' order: from PadPage up a pad's, under it a keyboard's (each is looked for on its own device).
            var homes = (string[])ViewField("ShortcutHome");
            int next = (int)ViewField("PadPage"), before = (int)ViewField("PadPagePrev");
            var strays = "";
            for (var k = 0; k < homes.Length; k++) if (!homes[k].StartsWith(k >= next ? "<gamepad>/" : "<keyboard>/", StringComparison.Ordinal)) strays += k + " " + homes[k] + " ";
            Check(homes.Length == (int)ViewField("ShortcutCount") && strays.Length == 0 && homes[next] == RB && homes[before] == LB,
                "the phone's keys stand in the constants' order, the pad's from PadPage up (" + homes.Length + (strays.Length > 0 ? ", strays " + strays : "") + ")");
            // The hint counts for PHONE HINTS while either of the two has a key.
            var paths = (string[])ViewField("shortcutPath");
            paths[next] = "";
            var one = Counts();
            paths[before] = "";
            var none = Counts();
            paths[next] = RB;
            var other = Counts();
            Check(one && other && !none, "SCREENS counts with either shoulder's key, not with none (" + one + ", " + other + ", " + none + ")");
        }
        finally
        {
            UnityEngine.Object.DestroyImmediate(go);
            PlayerPrefs.DeleteKey(TestPrefKey);
            FrontRoomsInput.BindingsPrefKey = playerKey;
            FrontRoomsInput.Shutdown();
            // The phone's keys as the player's own bindings have them again.
            Array.Clear((string[])ViewField("boundSeen"), 0, ((string[])ViewField("boundSeen")).Length);
            Resolve();
        }
    }

    const BindingFlags Any = BindingFlags.Static | BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public;

    static object ViewField(string name)
    {
        var f = typeof(FrontRoomsPhoneView).GetField(name, Any);
        if (f == null) throw new MissingFieldException("FrontRoomsPhoneView", name);
        return f.GetValue(null);
    }

    static object Ask(Type type, string name, object on, params object[] args)
    {
        var m = type.GetMethod(name, Any);
        if (m == null) throw new MissingMethodException(type.Name, name);
        return m.Invoke(on, args);
    }

    // The phone's keys worked out from the bindings as they are now, as its own frame does, with no device in.
    static void Resolve() => Ask(typeof(FrontRoomsPhoneView), "EnsureShortcuts", null, null, null);

    static string ScreenKeys(FrontRoomsPhoneHints hints)
    {
        Resolve();
        return string.Join(" ", (string[])Ask(typeof(FrontRoomsPhoneHints), "Paths", hints, Hint.Screens, true));
    }

    static bool Counts() => ((int)Ask(typeof(FrontRoomsPhoneHints), "Showable", null, true) & (1 << (int)Hint.Screens)) != 0;

    // A78 (BUILD_BRIEF 2.6 and 3.11, build_now B10; check G1, 12-05): the column's place by side and view, through the placement
    // Layout runs (FrontRoomsPhoneHints.PlaceColumn, ColumnEdge, ColumnBox), on each view's raised glass and body at Lift 1 and the
    // safe area the column keeps to, in points or the desktop's units. The handhelds' glass and body are the design's
    // (runs/a78/final/sim/final_numbers.out F1; the glass's rows as FrontRoomsPhoneGestureTests' devices have them), the
    // desktop's what the view's Measure and BodyBox give at 1080p with the aside body, at the right since Red's answer of
    // 2026-12-05 08:07:22 (the body's right edge h / 16 from the frame's, the glass's bottom round(2.104 h / 3) up: 100 %, 125 %,
    // 150 % and LARGE, which 175 % and 200 % both draw at the place's own fit, DesktopFitDot). Phones: every line ends 12 pt
    // left of the body and of G's flash slot, whichever is further left, the far limit the bleed left edge + 16, the foot
    // max(glass bottom, safe bottom + 16) (room: SE 100.5 pt, build_now B10). Large views: 12 pt left of the body, the foot at the
    // slot's top + 12 = safe bottom + 72. A desktop: its inner side, 12 u left of the body, the foot the glass's bottom unless
    // three lines from there would reach the stamina dashes under the crosshair (their bottom 95 u under the view's middle) less
    // 4 u (150 %: 404 down to 345; LARGE: 433 down to 345). Each handheld box, five lines as wide as the room allows up to
    // 160 pt, is unchanged by ClearCornerBlock or moved by it to a place it leaves as is.
    static void Placement()
    {
        // iPhone 16 Pro: 874 x 402 pt, insets L 62, R 62, B 21, corners 62. Flash 232-642: the lines end at 220, room 142.
        Column("iPhone 16 Pro", new Vector2(874f, 402f), Rect.MinMaxRect(62f, 21f, 812f, 402f), 62f,
            Rect.MinMaxRect(555.667f, 31.333f, 812f, 373f), Rect.MinMaxRect(475.7f, 0f, 874f, 402f), true, false, false,
            true, 220f, 78f, 37f);
        // iPhone SE: 667 x 375 pt, no insets, square corners. Flash 128.5-538.5: the lines end at 116.5, room 100.5.
        Column("iPhone SE", new Vector2(667f, 375f), Rect.MinMaxRect(0f, 0f, 667f, 375f), 0f,
            Rect.MinMaxRect(428f, 10f, 667f, 329f), Rect.MinMaxRect(353f, 0f, 667f, 375f), true, false, false,
            true, 116.5f, 16f, 16f);
        // iPhone Duo inner, turn 4: 951.1 x 669 pt, home 34, corners 55; a large view. The lines end at 528, the foot at 106.
        Column("iPhone Duo inner", new Vector2(951.1f, 669f), Rect.MinMaxRect(0f, 34f, 951.1f, 669f), 55f,
            Rect.MinMaxRect(638f, 55.216f, 951.1f, 472.361f), Rect.MinMaxRect(540f, 0f, 951.1f, 669f), true, true, false,
            true, 528f, 16f, 106f);
        // iPad mini 6: 1133 x 744 pt, home 20, corners 21.5; a large view. The lines end at 555.5, the foot at 92.
        Column("iPad mini 6", new Vector2(1133f, 744f), Rect.MinMaxRect(0f, 20f, 1133f, 744f), 21.5f,
            Rect.MinMaxRect(702f, 39.5f, 1133f, 614f), Rect.MinMaxRect(567.5f, 0f, 1133f, 744f), true, true, false,
            true, 555.5f, 16f, 92f);
        // A desktop at 1080p, 100 %: the glass 1526-1814 x 269-653 (the visual line's (1526, 269, 288 x 384)), the body's box
        // 1436-1897 up to 819; the lines end at 1424, the foot on the glass's bottom.
        Column("desktop 1080p at 100 %", new Vector2(1920f, 1080f), Rect.MinMaxRect(0f, 0f, 1920f, 1080f), 0f,
            Rect.MinMaxRect(1526f, 269f, 1814f, 653f), Rect.MinMaxRect(1436f, 0f, 1897f, 819f), false, false, true,
            true, 1424f, 72f, 269f);
        // The same at 125 %: the glass 1427-1787 x 337-817, the body's box 1314-1890 up to 1024; the lines end at 1302.
        Column("desktop 1080p at 125 %", new Vector2(1920f, 1080f), Rect.MinMaxRect(0f, 0f, 1920f, 1080f), 0f,
            Rect.MinMaxRect(1427f, 337f, 1787f, 817f), Rect.MinMaxRect(1314f, 0f, 1890f, 1024f), false, false, true,
            true, 1302f, 72f, 337f);
        // At 150 %: the glass 1329-1761 x 404-980, the body's box 1194-1885 up to 1228; the lines end at 1182, the foot under the
        // glass's bottom at 540 - 95 - 4 - 96 = 345, under the stamina dashes (888-1032 x 445-451 u).
        Column("desktop 1080p at 150 %", new Vector2(1920f, 1080f), Rect.MinMaxRect(0f, 0f, 1920f, 1080f), 0f,
            Rect.MinMaxRect(1329f, 404f, 1761f, 980f), Rect.MinMaxRect(1194f, 0f, 1885f, 1228f), false, false, true,
            true, 1182f, 72f, 345f);
        // At LARGE (175 % and 200 %, double type at the place's fit, P 3.2113): the glass 1287-1749 x 433-1050, the body's box
        // 1142-1882 up to 1316; the lines end at 1130, the foot under the glass's bottom at 540 - 95 - 4 - 96 = 345, under the
        // stamina dashes.
        Column("desktop 1080p at LARGE", new Vector2(1920f, 1080f), Rect.MinMaxRect(0f, 0f, 1920f, 1080f), 0f,
            Rect.MinMaxRect(1287f, 433f, 1749f, 1050f), Rect.MinMaxRect(1142f, 0f, 1882f, 1316f), false, false, true,
            true, 1130f, 72f, 345f);
    }

    // One view: the side, the near edge at the ladder's first gap (12), the far limit and the foot against the design's numbers, the
    // rule behind them, and on a handheld the corners last.
    static void Column(string name, Vector2 frame, Rect safe, float corner, Rect glass, Rect body, bool handheld, bool tablet, bool slid,
        bool wantInner, float wantEdge, float wantLimit, float wantFoot)
    {
        var c = FrontRoomsPhoneHints.PlaceColumn(glass, safe, frame.x, handheld, tablet, slid);
        float room;
        var edge = FrontRoomsPhoneHints.ColumnEdge(c, body, 12f, out room);
        var at = name + ": ";
        Check(c.Inner == wantInner, at + (wantInner ? "the column stands on the body's inner side, its lines right-aligned"
            : "the column stands right of the body, as landed"));
        Check(Near(edge, wantEdge) && Near(c.Limit, wantLimit) && Near(c.Foot, wantFoot),
            at + "the lines " + (wantInner ? "end" : "start") + " at x " + wantEdge + ", the far limit " + wantLimit + ", the foot " + wantFoot
            + " (" + edge + ", " + c.Limit + ", " + c.Foot + "; room " + room + ")");
        if (!wantInner)
            Check(Near(edge, body.xMax + 12f) && Near(c.Limit, safe.xMax - 72f), at + "12 u right of the body, 72 u from the far edge");
        else if (!handheld)
        {
            Check(Near(edge, body.xMin - 12f) && Near(c.Limit, safe.xMin + 72f), at + "12 u left of the body, 72 u from the near edge");
            // three lines (36 u apart, 24 tall) from the foot keep 4 u under the stamina dashes, their bottom 95 u under the view's
            // middle (the crosshair's; FrontRooms3DGame.BuildHud's five 24 x 6 u segments at -92 u)
            Check(c.Foot + 3f * 36f - 12f <= safe.center.y - 95f - 4f + .01f && c.Foot >= c.Flash.yMax + 12f - .01f,
                at + "three lines stay under the stamina dashes less 4 u, over the flash slot's top + 12 (foot " + c.Foot + ")");
        }
        else if (tablet)
            Check(Near(edge, body.xMin - 12f) && Near(c.Foot, c.Flash.yMax + 12f) && Near(c.Foot, safe.yMin + 72f),
                at + "12 pt left of the body, the foot 12 pt over the flash slot (safe bottom + 72)");
        else
            Check(Near(edge, Mathf.Min(body.xMin, c.Flash.xMin) - 12f) && Near(c.Limit, safe.xMin + 16f)
                && Near(c.Foot, Mathf.Max(glass.yMin, safe.yMin + 16f)) && Near(c.Flash.center.x, frame.x * .5f),
                at + "12 pt left of the body and of the frame-centred flash slot, whichever is further left; limit bleed left + 16");
        if (!handheld) return;
        var chip = FrontRoomsKeyHud.ChipScaleHandheld;
        var box = FrontRoomsPhoneHints.ColumnBox(c, edge, c.Foot, Mathf.Min(room, 160f), (5f * 36f - 12f) * chip);
        var shape = new FrontRoomsHandheld.DisplayShape
        {
            Frame = frame,
            Corners = new Vector4(corner, corner, corner, corner),
            BleedSafe = safe,
            Cutouts = new Rect[0],
        };
        var moved = FrontRoomsHandheld.ClearCornerBlock(shape, box, FrontRoomsHandheld.HudCornerGap, 12f);
        var again = FrontRoomsHandheld.ClearCornerBlock(shape, moved, FrontRoomsHandheld.HudCornerGap, 12f);
        var same = SameRect(moved, box);
        Check(same || SameRect(again, moved), at + "the column's box " + (same ? "is left as it is by" : "is moved clear by") + " ClearCornerBlock ("
            + box.xMin + "-" + box.xMax + " x " + box.yMin + "-" + box.yMax + ")");
        Check(box.xMax <= body.xMin - 12f + .01f && box.xMin >= c.Limit - .01f && box.xMin >= safe.xMin,
            at + "the box lies between the far limit and the body");
    }

    static bool SameRect(Rect a, Rect b) => Near(a.xMin, b.xMin) && Near(a.yMin, b.yMin) && Near(a.width, b.width) && Near(a.height, b.height);

    static float Width(FrontRoomsPromptBar bar, string[] paths)
    {
        bar.Set(new[] { Prompt.Paths(paths, paths, null) });
        bar.Tick();
        return bar.Width;
    }

    static bool Near(float a, float b) => Mathf.Abs(a - b) < .01f;

    static int Keys() => PlayerPrefs.GetInt(FrontRoomsPhoneHints.KeysPref, 0);

    static int Pad() => PlayerPrefs.GetInt(FrontRoomsPhoneHints.PadPref, 0);

    static void Check(bool ok, string what)
    {
        lines.Add((ok ? "ok   " : "FAIL ") + what);
        if (!ok) failed++;
    }

    // A check this machine cannot make: listed, counted apart, neither passed nor failed.
    static void Skip(string what)
    {
        lines.Add("skip " + what);
        skipped++;
    }
}
