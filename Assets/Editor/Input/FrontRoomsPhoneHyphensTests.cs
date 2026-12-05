// FrontRoomsPhoneHyphensTests: the phone-only soft hyphens (D21 build, 2026-12-04; PHONE_SCREEN_SPEC 3.4 "Long words", the
// interaction line's HYPHENS_SPEC section 5). Resources/Phone/PhoneHyphens.txt, 97 section 3.5's block, parses into 5
// languages, 87 words and 114 marks, LF only; in a token longer than its line the view marks the words the list holds
// (SCHLUESSELAUSGABE, with U+00DC, takes U+00AD after SCHLUESSEL in German), and a word the list lacks, a token that fits its
// line, an English screen and a CJK screen stay unmarked. EditMode, no scene. Batch: -executeMethod
// FrontRoomsPhoneHyphensTests.RunBatch -quit. Leaves the list unread afterwards (ForgetHyphens), as a run starts.
// ASCII, no tuples (editor-script rule).
using System;
using System.Collections.Generic;
using UnityEditor;
using UnityEngine;

public static class FrontRoomsPhoneHyphensTests
{
    const char Shy = (char)0x00AD, Mark = (char)0x00B7, UUmlaut = (char)0x00DC;
    // a Notes or Documents line in double type: 119 dots, 10 columns (the reference's (w + t) // 6t)
    const int NotesWidth = 119;
    static readonly List<string> lines = new List<string>();
    static int failed;

    public static void RunBatch()
    {
        var ok = Run();
        EditorApplication.Exit(ok ? 0 : 1);
    }

    [MenuItem("FrontRooms/Tests/Phone Hyphens")]
    public static void RunFromMenu() => Run();

    public static bool Run()
    {
        lines.Clear();
        failed = 0;
        try
        {
            var asset = Resources.Load<TextAsset>("Phone/PhoneHyphens");
            Check(asset != null, "Resources/Phone/PhoneHyphens.txt loads");
            if (asset != null)
            {
                var text = asset.text;
                var langs = new Dictionary<string, int>();
                int words = 0, marks = 0;
                foreach (var ln in text.Split('\n'))
                {
                    var p = ln.Split(new[] { ' ', '\t' }, StringSplitOptions.RemoveEmptyEntries);
                    if (p.Length == 0 || ln.StartsWith("#", StringComparison.Ordinal)) continue;
                    int had;
                    langs.TryGetValue(p[0], out had);
                    langs[p[0]] = had + p.Length - 1;
                    words += p.Length - 1;
                    for (var k = 1; k < p.Length; k++)
                        foreach (var ch in p[k])
                            if (ch == Mark) marks++;
                }
                Check(langs.Count == 5 && words == 87 && marks == 114,
                    "5 languages, 87 words, 114 marks (read " + langs.Count + ", " + words + ", " + marks + ")");
                Check(text.IndexOf('\r') < 0, "LF only");
                FrontRoomsPhoneCanvas.LoadHyphens(text);
            }
            var word = "SCHL" + UUmlaut + "SSELAUSGABE";
            var c = new FrontRoomsPhoneCanvas();
            c.Reset(1, "de", 2);
            var got = c.Wrap(word, NotesWidth);
            Check(c.Broken.Count == 1 && c.Broken[0] == word.Substring(0, 9) + Shy + word.Substring(9),
                "de, double type: the word takes U+00AD after its 9th letter (Broken " + Show(c.Broken) + ")");
            Check(got.Count == 2 && got[0] == word.Substring(0, 9) + "-" && got[1] == word.Substring(9),
                "de, double type: it breaks there, the hyphen drawn (" + Show(got) + ")");
            c.Reset(1, "de", 2);
            c.Wrap("ABCDEFGHIJKLMNOPQ", NotesWidth);
            Check(c.Broken.Count == 1 && c.Broken[0].IndexOf(Shy) < 0, "de: a word the list lacks takes no mark");
            c.Reset(1, "de", 2);
            c.Wrap(word.Substring(0, 9), NotesWidth);
            Check(c.Broken.Count == 0, "de: a word that fits its line is not broken");
            c.Reset(1, "en", 2);
            c.Wrap(word, NotesWidth);
            Check(c.Broken.Count == 1 && c.Broken[0].IndexOf(Shy) < 0, "en: no list, no mark");
            c.Reset(2, "ja", 2);
            c.Wrap(word, NotesWidth);
            var cjkMarked = false;
            foreach (var b in c.Broken) if (b.IndexOf(Shy) >= 0) cjkMarked = true;
            Check(!cjkMarked, "ja: a CJK screen never marks");
        }
        catch (Exception e)
        {
            Check(false, "threw " + e.GetType().Name + ": " + e.Message);
        }
        finally
        {
            FrontRoomsPhoneCanvas.ForgetHyphens();
        }
        var ok = failed == 0;
        Debug.Log("[FrontRoomsPhoneHyphensTests] " + (ok ? "PASS" : "FAIL " + failed) + "\n" + string.Join("\n", lines));
        return ok;
    }

    static void Check(bool ok, string what)
    {
        if (!ok) failed++;
        lines.Add((ok ? "ok    " : "FAIL  ") + what);
    }

    static string Show(List<string> a) => "[" + string.Join(" | ", a).Replace(Shy, '~') + "]";
}
