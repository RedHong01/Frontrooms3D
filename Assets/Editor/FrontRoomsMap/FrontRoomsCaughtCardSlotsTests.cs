using System;
using System.Collections.Generic;
using System.Reflection;
using UnityEngine;
using UnityEngine.UI;

/// <summary>
/// The desktop caught card with every cause line (12-19; Red via the PPT line: with TR15's four cause lines, ALARM, LOCATED, RULE
/// and NEXT, the caught card dealt 2 + 4 = 6 cards into 5 card slots and threw IndexOutOfRange every frame): FrontRooms3DGame's card
/// slots (cardX, cardA, cardX0, cardA0) hold the most cards any card deals, and the caught card dealt with all its cause lines steps
/// through its deal (UpdateDesktopCard, the deal moved back in time each step) and one step of its lift (LiftDesktopCard) with no
/// error. By reflection on a game component that never woke, as FrontRoomsCaughtCardLayoutTests does (no scene, no run, no card on
/// screen, no sound, no save); the lift is stepped once only, as its last step reloads the scene.
/// Batch: -executeMethod FrontRoomsCaughtCardSlotsTests.RunBatch -quit (throws on FAIL). Editor script: ASCII, no tuples.
/// </summary>
public static class FrontRoomsCaughtCardSlotsTests
{
    const BindingFlags Members = BindingFlags.NonPublic | BindingFlags.Instance;

    public static void RunBatch()
    {
        var problems = new List<string>();
        var type = typeof(FrontRooms3DGame);
        var root = new GameObject("CAUGHT CARD SLOTS TEST / game") { hideFlags = HideFlags.HideAndDontSave };
        root.SetActive(false);
        var made = new List<GameObject>();
        var slots = 0;
        var lines = 0;
        var steps = 0;
        try
        {
            var game = root.AddComponent<FrontRooms3DGame>();
            var font = Resources.Load<Font>("Fonts/Bayon-Regular");
            Func<string, Text> text = name =>
            {
                var go = new GameObject(name) { hideFlags = HideFlags.HideAndDontSave };
                go.transform.SetParent(root.transform, false);
                made.Add(go);
                var t = go.AddComponent<Text>();
                if (font != null) t.font = font;
                t.text = name.ToUpperInvariant();
                return t;
            };
            var causes = (Text[])type.GetField("menuCauseLines", Members).GetValue(game);
            lines = causes.Length;
            slots = ((float[])type.GetField("cardX", Members).GetValue(game)).Length;
            foreach (var name in new[] { "cardA", "cardX0", "cardA0" })
                if (((float[])type.GetField(name, Members).GetValue(game)).Length != slots) problems.Add(name + " is not " + slots + " long");
            if (slots < 2 + lines || slots < 3)
                problems.Add(slots + " card slots for " + (2 + lines) + " caught cards (the stats, " + lines + " cause lines, TRY AGAIN) and the pause card's 3");

            // The caught card with every cause line, as SetCaughtCauseLines leaves it for a run that knows them all.
            type.GetField("overlayText", Members).SetValue(game, text("overlay"));
            type.GetField("menuStats", Members).SetValue(game, text("stats"));
            var menuLines = (Text[])type.GetField("menuLines", Members).GetValue(game);
            for (var i = 0; i < menuLines.Length; i++) menuLines[i] = text("line " + (i + 1));
            for (var i = 0; i < lines; i++) causes[i] = text("cause " + (i + 1));
            type.GetField("menuCauseCount", Members).SetValue(game, lines);
            type.GetField("caughtLogWidth", Members).SetValue(game, 348f);
            var phase = type.GetNestedType("Phase", BindingFlags.NonPublic);
            var caught = Enum.Parse(phase, "Caught");
            type.GetField("phase", Members).SetValue(game, caught);
            Call(game, "DealDesktopCard", caught);
            if (!Equals(type.GetField("cardShown", Members).GetValue(game), caught))
                problems.Add("the caught card was not dealt (a handheld Editor?)");
            else
            {
                // Its deal, 2 s of it in 0.05 s steps (every card comes in and lands), then the first step of its lift.
                var cardAt = type.GetField("cardAt", Members);
                var dealt = (float)cardAt.GetValue(game);
                for (var s = 0; s <= 40; s++)
                {
                    cardAt.SetValue(game, dealt - s * .05f);
                    Call(game, "UpdateDesktopCard");
                    steps++;
                }
                Call(game, "LiftDesktopCard");
                steps++;
            }
        }
        catch (Exception e)
        {
            var inner = e is TargetInvocationException && e.InnerException != null ? e.InnerException : e;
            problems.Add(inner.GetType().Name + ": " + inner.Message + " after " + steps + " steps");
        }
        finally
        {
            foreach (var go in made)
                if (go != null) UnityEngine.Object.DestroyImmediate(go);
            UnityEngine.Object.DestroyImmediate(root);
        }
        var verdict = (problems.Count == 0 ? "PASS" : "FAIL") + ": the caught card with " + lines + " cause lines in " + slots + " card slots, "
            + steps + " steps of its deal and lift" + (problems.Count == 0 ? ", no error" : ": " + string.Join("; ", problems.ToArray()));
        var log = "[CaughtCardSlotsTests] " + verdict;
        if (problems.Count == 0) Debug.Log(log);
        else Debug.LogError(log);
        if (problems.Count > 0) throw new Exception(verdict);
    }

    static void Call(FrontRooms3DGame game, string method, params object[] args)
    {
        var info = typeof(FrontRooms3DGame).GetMethod(method, Members);
        if (info == null) throw new MissingMemberException("FrontRooms3DGame", method);
        info.Invoke(game, args.Length == 0 ? null : args);
    }
}
