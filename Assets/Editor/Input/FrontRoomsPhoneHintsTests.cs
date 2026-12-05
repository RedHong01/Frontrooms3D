// FrontRoomsPhoneHintsTests: the phone's key hints (N30, 2026-12-04). The learned flags behind the tutorial's rules and the
// PHONE HINTS row (FrontRoomsPhoneHints' static half: OFF retires every keyboard and pad hint, ON gives them all back, a key's
// use sets its own bit on its own device only, the bits in the tutorial's order), every table keeping the words lines' dot,
// and the prompt bar's Role.Paths glyphs the hint lines draw (a keycap a key, a key given twice drawn once, an empty path
// nothing, PageUp as PG UP, d-pad arms in a row as one plus, arrays compared by reference, PixelDensity leaving the layout).
// EditMode, no scene. Batch: -executeMethod FrontRoomsPhoneHintsTests.RunBatch -quit. Reads the player's two learned-flag keys
// first and puts them back exactly as found (absent stays absent), then saves, so no profile's flags change. Pins English
// while it runs. A check this machine cannot make (no font to measure) is skipped with a note, never passed. ASCII, no tuples
// (editor-script rule). It refuses to run in Play mode, where it would restart the live hints' 60 s clocks.
using System;
using System.Collections.Generic;
using UnityEditor;
using UnityEngine;
using Hint = FrontRoomsPhoneHints.Hint;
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
        try
        {
            FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.All[0]);  // English
            Order();
            Flags();
            Words();
            Bars();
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

        FrontRoomsPhoneHints.SetPhoneHintsTaught(false);
        Check(Keys() == 0 && Pad() == 0, "ON gives every hint back (" + Keys() + ", " + Pad() + ")");
        Check(FrontRoomsPhoneHints.PhoneHintsOn, "ON reads ON");

        FrontRoomsPhoneHints.Used(Hint.Stamp, false);
        Check(Keys() == 1 << (int)Hint.Stamp && Pad() == 0, "a key's use sets its own bit, the keyboard's only (" + Keys() + ", " + Pad() + ")");
        Check(FrontRoomsPhoneHints.Taught(Hint.Stamp, false) && !FrontRoomsPhoneHints.Taught(Hint.Stamp, true), "keyboard and pad are learned apart");
        FrontRoomsPhoneHints.Used(Hint.Stamp, false);
        FrontRoomsPhoneHints.Used(Hint.Back, true);
        Check(Keys() == 1 << (int)Hint.Stamp && Pad() == 1 << (int)Hint.Back,
            "a second use changes nothing; a pad's use sets the pad's bit (" + Keys() + ", " + Pad() + ")");
        FrontRoomsPhoneHints.SetTaught(Hint.Stamp, false, false);
        Check(Keys() == 0 && Pad() == 1 << (int)Hint.Back, "SetTaught gives one hint back, on one device (" + Keys() + ", " + Pad() + ")");

        // The pad's POINTER bit (no pad key) never holds the row ON, whichever device is in hand.
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.KeysPref, all);
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.PadPref, all & ~(1 << (int)Hint.Pointer));
        Check(!FrontRoomsPhoneHints.PhoneHintsOn, "the pad's POINTER bit alone reads OFF");
        // One keyboard hint left: ON with the keyboard in hand, OFF with a pad in hand.
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.KeysPref, all & ~(1 << (int)Hint.Back));
        PlayerPrefs.SetInt(FrontRoomsPhoneHints.PadPref, all);
        Check(FrontRoomsPhoneHints.PhoneHintsOn == !FrontRoomsInput.PadInUse,
            "one keyboard hint left reads ON with the keyboard in hand (pad in use: " + FrontRoomsInput.PadInUse + ")");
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
