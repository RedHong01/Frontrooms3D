// FrontRoomsKeyBindingTests: the desktop key bindings behind CONTROLS / KEYBOARD & MOUSE and CONTROLS / CONTROLLER
// (FrontRoomsInput's Bind API, Red 2026-10-29: players remap their keys on the map page; 2026-10-30: SPRINT on Ctrl, SLOW on
// Shift; 2026-10-31: the pad's buttons, LEFT CLICK kept for ZOOM, the legend lines, the pad's menu buttons, locked keys kept
// out of swaps and resets; 2026-11-01: a pad's family, a pad coming and going, the cached legend, the touch sheet's capture).
// EditMode, no scene. Batch: -executeMethod FrontRoomsKeyBindingTests.RunBatch -quit. Uses its own
// PlayerPrefs key and deletes it, so the player's own bindings are never read or written. Pins Xbox pad names and English
// while it runs (a PlayStation pad paired to the Mac, an Editor left in another language: the same result), and reads the
// legend's letters as the keyboard in use prints them (AZERTY: the same result). A check this machine cannot make (a pad
// paired where none must be, a virtual pad the batch cannot press) is skipped with a note, never passed. ASCII, no tuples
// (editor-script rule). 2026-12-20 (option B, Red 12-20): the maps' states, built off screen (KeyMapStates). The new default
// pad layout (Red's yes, 12-20): SPRINT on a click of the left stick, its run frame by frame (ClickRun), TEXT on SLOW's button.
using System;
using System.Collections;
using System.Collections.Generic;
using System.Reflection;
using UnityEditor;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.InputSystem.LowLevel;
using UnityEngine.UI;
using Bind = FrontRoomsInput.Bind;
using BindCheck = FrontRoomsInput.BindCheck;
using Click = FrontRoomsInput.StickRun;

public static class FrontRoomsKeyBindingTests
{
    const string TestPrefKey = "FrontRooms.KeyBindings.Tests";
    static readonly List<string> lines = new List<string>();
    static int failed, skipped;

    public static void RunBatch()
    {
        var ok = Run();
        EditorApplication.Exit(ok ? 0 : 1);
    }

    [MenuItem("FrontRooms/Tests/Key Bindings")]
    public static void RunFromMenu() => Run();

    static bool Run()
    {
        lines.Clear();
        failed = skipped = 0;
        var playerKey = FrontRoomsInput.BindingsPrefKey;
        var language = FrontRoomsLanguage.Current;
        FrontRoomsInput.BindingsPrefKey = TestPrefKey;
        PlayerPrefs.DeleteKey(TestPrefKey);
        try
        {
            FrontRoomsInput.PlayStationPadOverride = false;     // Xbox names whatever pad is paired (P4, P15)
            FrontRoomsLanguage.PreviewForTest(FrontRoomsLanguage.All[0]);  // English (P15, P31, P32)
            FrontRoomsInput.Shutdown();
            Defaults();
            Names();
            Checks();
            AssignAndPrompts();
            Persistence();
            SwapAndStepBack();
            Resets();
            Suspension();
            Migration();
            Layouts();
            Pads();
            LeftClickAndLegends();
            LockedSwaps();
            DeviceState();
            Gait();
            ClickRun();
            LatchHooks();
            GaitReads();
            TextFollowsSlow();
            LookTuning();
            PadType();
            PhoneKey();
            KeyMapStates();
        }
        catch (Exception e)
        {
            Check(false, "no exception: " + e.GetType().Name + " " + e.Message);
        }
        finally
        {
            FrontRoomsBindCapture.Cancel();
            FrontRoomsInput.AppleKeysOverride = null;
            FrontRoomsInput.PlayStationPadOverride = null;
            FrontRoomsInput.Shutdown();
            FrontRoomsInput.ResetAllBinds();
            FrontRoomsInput.ResetAllPadBinds();
            PlayerPrefs.DeleteKey(TestPrefKey);
            FrontRoomsInput.BindingsPrefKey = playerKey;
            FrontRoomsInput.Shutdown();
            FrontRoomsLanguage.PreviewForTest(language);
        }
        var verdict = (failed == 0 ? "PASS: " : "FAIL: ") + (lines.Count - failed - skipped) + " passed, " + failed + " failed"
            + (skipped > 0 ? ", " + skipped + " skipped" : "");
        var report = "[KeyBindingTests] " + verdict + "\n" + string.Join("\n", lines.ToArray());
        if (failed == 0) Debug.Log(report); else Debug.LogError(report);
        return failed == 0;
    }

    static void Defaults()
    {
        Check(Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/e"), "USE starts on E (" + FrontRoomsInput.PathOf(Bind.Use) + ")");
        Check(Eq(FrontRoomsInput.PathOf(Bind.Forward), "<Keyboard>/w") && Eq(FrontRoomsInput.PathOf(Bind.Back), "<Keyboard>/s")
            && Eq(FrontRoomsInput.PathOf(Bind.Left), "<Keyboard>/a") && Eq(FrontRoomsInput.PathOf(Bind.Right), "<Keyboard>/d"),
            "the walk starts on W A S D");
        Check(Eq(FrontRoomsInput.PathOf(Bind.Sprint), "<Keyboard>/leftCtrl") && Eq(FrontRoomsInput.PathOf(Bind.Slow), "<Keyboard>/leftShift")
            && Eq(FrontRoomsInput.PathOf(Bind.Restart), "<Keyboard>/r") && Eq(FrontRoomsInput.PathOf(Bind.Zoom), "<Mouse>/rightButton"),
            "SPRINT Left Ctrl, SLOW Left Shift, END RUN R, ZOOM the right button");
        Check(Array.IndexOf(FrontRoomsInput.Binds, Bind.Slow) == Array.IndexOf(FrontRoomsInput.Binds, Bind.Sprint) + 1, "SLOW comes after SPRINT in Binds");
        Check(FrontRoomsInput.AllDefault, "all default at first");
        Check(FrontRoomsInput.UseKey == "E" && FrontRoomsInput.WithKeyNames("E  \u00B7  OPEN DOOR") == "E  \u00B7  OPEN DOOR", "prompts unchanged while USE is E");
        Check(Eq(FrontRoomsInput.StepBackPath, "<Keyboard>/s"), "S steps back out of a close-up");
    }

    static void Names()
    {
        string[,] table =
        {
            { "<Keyboard>/leftShift", "SHIFT" }, { "<Keyboard>/rightShift", "SHIFT" }, { "<Keyboard>/leftCtrl", "CTRL" }, { "<Keyboard>/upArrow", "UP" },
            { "<Keyboard>/comma", "COMMA" }, { "<Keyboard>/f5", "F5" }, { "<Keyboard>/numpad4", "NUM 4" }, { "<Keyboard>/space", "SPACE" },
            { "<Keyboard>/1", "1" }, { "<Mouse>/leftButton", "LEFT CLICK" }, { "<Mouse>/rightButton", "RIGHT CLICK" },
            { "<Mouse>/forwardButton", "MOUSE 5" }, { "<Keyboard>/escape", "ESC" }, { "", "UNBOUND" },
        };
        var wrong = new List<string>();
        for (var i = 0; i < table.GetLength(0); i++)
        {
            var got = FrontRoomsInput.KeyName(table[i, 0]);
            if (got != table[i, 1]) wrong.Add(table[i, 0] + " -> " + got);
        }
        Check(wrong.Count == 0, "key names (words where Bayon has no glyph)" + (wrong.Count > 0 ? ": " + string.Join(", ", wrong.ToArray()) : ""));
    }

    static void Checks()
    {
        Bind owner; string locked;
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/escape", out owner, out locked) == BindCheck.Reserved, "Esc is never bound (PAUSE keeps it)");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Mouse>/scroll/y", out owner, out locked) == BindCheck.Reserved, "the wheel is never bound (ZOOM STEP keeps it)");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/upArrow", out owner, out locked) == BindCheck.Locked && locked == "MOVE", "an arrow is MOVE's locked key (" + locked + ")");
        var sprintLock = FrontRoomsInput.SprintLockPath;
        Check(FrontRoomsInput.CheckBind(Bind.Use, sprintLock, out owner, out locked) == BindCheck.Locked && locked == "SPRINT", "Right " + FrontRoomsInput.KeyName(sprintLock) + " is SPRINT's locked key");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/rightShift", out owner, out locked) == BindCheck.Locked && locked == "SLOW", "Right Shift is SLOW's locked key");
        Check(FrontRoomsInput.CheckBind(Bind.Sprint, sprintLock, out owner, out locked) == BindCheck.Ok, "SPRINT may take its own locked key");
        Check(FrontRoomsInput.CheckBind(Bind.Slow, "<Keyboard>/rightShift", out owner, out locked) == BindCheck.Ok, "SLOW may take its own locked key");
        Check(FrontRoomsInput.CheckBind(Bind.Sprint, "<Keyboard>/rightShift", out owner, out locked) == BindCheck.Locked && locked == "SLOW", "SPRINT may not take SLOW's locked key");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/leftShift", out owner, out locked) == BindCheck.Taken && owner == Bind.Slow, "Left Shift is taken by SLOW");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/leftCtrl", out owner, out locked) == BindCheck.Taken && owner == Bind.Sprint, "Left Ctrl is taken by SPRINT");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<keyboard>/E", out owner, out locked) == BindCheck.Same, "E for USE is the same (any spelling)");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/r", out owner, out locked) == BindCheck.Taken && owner == Bind.Restart, "R is taken by RESTART");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/f", out owner, out locked) == BindCheck.Ok, "F is free");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/space", out owner, out locked) == BindCheck.Ok, "Space is free in play (START only reads it on the title)");
        // The player phone (2026-12-03): Tab raises and lowers it; a target of its own since 2026-12-11 (PHONE, rebindable).
        Check(FrontRoomsInput.LockedOwner("<Keyboard>/tab") == null && FrontRoomsInput.DesktopBoundPaths().Contains("<keyboard>/tab"), "Tab is PHONE's key, in use, not locked");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Keyboard>/tab", out owner, out locked) == BindCheck.Taken && owner == Bind.Phone, "Tab is taken by PHONE (" + owner + ")");
    }

    static void AssignAndPrompts()
    {
        var changed = 0;
        Action count = () => changed++;
        FrontRoomsInput.BindingsChanged += count;
        FrontRoomsInput.Assign(Bind.Use, "<Keyboard>/f");
        FrontRoomsInput.BindingsChanged -= count;
        Check(Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/f") && !FrontRoomsInput.IsDefault(Bind.Use) && !FrontRoomsInput.AllDefault, "USE on F");
        Check(changed == 1, "BindingsChanged once (" + changed + ")");
        Check(FrontRoomsInput.UseKey == "F", "USE key reads F");
        Check(FrontRoomsInput.WithKeyNames("E  \u00B7  OPEN DOOR") == "F  \u00B7  OPEN DOOR", "prompt: F  .  OPEN DOOR");
        Check(FrontRoomsInput.WithKeyNames("HOLD E  \u00B7  BREAK GLASS") == "HOLD F  \u00B7  BREAK GLASS", "prompt: HOLD F  .  BREAK GLASS");
        Check(FrontRoomsInput.WithKeyNames("TAP E  \u00B7  BREAK GLASS") == "TAP F  \u00B7  BREAK GLASS", "prompt: TAP F  .  BREAK GLASS");
        Check(FrontRoomsInput.WithKeyNames("E  TURN OFF") == "F  TURN OFF", "screen prompt: F  TURN OFF");
        Check(FrontRoomsInput.WithKeyNames("EXIT") == "EXIT" && FrontRoomsInput.WithKeyNames("LOCKED  \u00B7  NEEDS THIS ZONE'S KEY") == "LOCKED  \u00B7  NEEDS THIS ZONE'S KEY", "other words untouched");
        Check(PlayerPrefs.HasKey(TestPrefKey) && PlayerPrefs.GetString(TestPrefKey) == "Use=<Keyboard>/f", "saved to PlayerPrefs (" + PlayerPrefs.GetString(TestPrefKey) + ")");
    }

    static void Persistence()
    {
        FrontRoomsInput.Shutdown();
        Check(Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/f") && FrontRoomsInput.UseKey == "F", "USE on F after a restart (loaded from PlayerPrefs)");
        Check(Eq(FrontRoomsInput.PathOf(Bind.Restart), "<Keyboard>/r"), "RESTART untouched after the reload");
    }

    static void SwapAndStepBack()
    {
        FrontRoomsInput.SwapInto(Bind.Restart, "<Keyboard>/f");
        Check(Eq(FrontRoomsInput.PathOf(Bind.Restart), "<Keyboard>/f") && Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/r"), "swap: RESTART takes F, USE takes RESTART's R");
        FrontRoomsInput.Assign(Bind.Back, "<Keyboard>/x");
        Check(Eq(FrontRoomsInput.StepBackPath, "<Keyboard>/x"), "the close-up step back follows Back (X)");
        FrontRoomsInput.ResetBind(Bind.Back);
        Check(Eq(FrontRoomsInput.PathOf(Bind.Back), "<Keyboard>/s") && Eq(FrontRoomsInput.StepBackPath, "<Keyboard>/s"), "Back and the step back return to S");
    }

    static void Resets()
    {
        FrontRoomsInput.Assign(Bind.Sprint, "<Keyboard>/e");
        FrontRoomsInput.ResetBind(Bind.Use);
        Check(Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/e") && Eq(FrontRoomsInput.PathOf(Bind.Sprint), "<Keyboard>/r"),
            "USE back to E; SPRINT, which had E, takes USE's R (" + FrontRoomsInput.PathOf(Bind.Sprint) + ")");
        FrontRoomsInput.ResetAllBinds();
        Check(FrontRoomsInput.AllDefault && Eq(FrontRoomsInput.PathOf(Bind.Restart), "<Keyboard>/r") && Eq(FrontRoomsInput.PathOf(Bind.Sprint), "<Keyboard>/leftCtrl")
            && Eq(FrontRoomsInput.PathOf(Bind.Slow), "<Keyboard>/leftShift"), "all defaults again");
        Check(!PlayerPrefs.HasKey(TestPrefKey), "nothing saved while everything is default");
        FrontRoomsInput.Shutdown();
        Check(FrontRoomsInput.AllDefault, "still default after a reload");
    }

    static void Suspension()
    {
        FrontRoomsInput.SuspendGameplay = true;
        FrontRoomsInput.BeginFrame();
        var f = FrontRoomsInput.ReadFrame();
        FrontRoomsInput.SuspendGameplay = false;
        FrontRoomsInput.BeginFrame();
        Check(f.Move == Vector2.zero && !f.UseDown && !f.RestartDown && !f.PauseDown && !f.ShotBackDown && !f.SprintHeld && !f.SlowHeld, "a suspended frame reads nothing");
        var g = new FrontRoomsInput.FrameSnapshot(Vector2.zero, Vector2.zero, textToggleDown: true, slowHeld: true);
        Check(g.SlowHeld && g.TextToggleDown && !FrontRoomsInput.FrameSnapshot.Empty.SlowHeld, "SlowHeld is the snapshot's last parameter, false when empty");
    }

    // Keys saved before 2026-10-30 (SPRINT moved to Ctrl, SLOW took Shift): a saved key a default now uses goes back to its
    // own default; a swap the player made stays; a key that is now locked is ignored.
    static void Migration()
    {
        Check(Reload("Use=<Keyboard>/leftCtrl") && FrontRoomsInput.AllDefault && !PlayerPrefs.HasKey(TestPrefKey),
            "USE saved on Left Ctrl: back to E, SPRINT keeps Ctrl, the stale save is cleared");
        Check(Reload("Sprint=<Keyboard>/e|Use=<Keyboard>/leftShift") && FrontRoomsInput.AllDefault,
            "the old Shift/E swap: all defaults (" + FrontRoomsInput.PathOf(Bind.Use) + ", " + FrontRoomsInput.PathOf(Bind.Sprint) + ")");
        Check(Reload("Use=<Keyboard>/r|Restart=<Keyboard>/e") && Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/r") && Eq(FrontRoomsInput.PathOf(Bind.Restart), "<Keyboard>/e"),
            "a player's E/R swap stays");
        Check(Reload("Sprint=<Keyboard>/f") && Eq(FrontRoomsInput.PathOf(Bind.Sprint), "<Keyboard>/f") && Eq(FrontRoomsInput.PathOf(Bind.Slow), "<Keyboard>/leftShift"),
            "SPRINT saved on F stays; SLOW keeps Shift");
        Check(Reload("Use=" + FrontRoomsInput.SprintLockPath) && FrontRoomsInput.IsDefault(Bind.Use), "USE saved on SPRINT's lock: ignored");
        FrontRoomsInput.ResetAllBinds();
    }

    // SPRINT's locked second key by keyboard (2026-10-30): Right Option on Apple keyboards (no Right Ctrl on a MacBook or a
    // Magic Keyboard; Ctrl + arrows switches Spaces), Right Ctrl elsewhere. Both layouts, whatever machine runs the test.
    static void Layouts()
    {
        foreach (var apple in new[] { true, false })
        {
            FrontRoomsInput.AppleKeysOverride = apple;
            FrontRoomsInput.Shutdown();
            var name = apple ? "Apple: " : "PC: ";
            var lockPath = apple ? "<Keyboard>/rightAlt" : "<Keyboard>/rightCtrl";
            var other = apple ? "<Keyboard>/rightCtrl" : "<Keyboard>/rightAlt";
            Bind owner; string locked;
            Check(Eq(FrontRoomsInput.SprintLockPath, lockPath) && FrontRoomsInput.DesktopBoundPaths().Contains(FrontRoomsInput.Normalise(lockPath))
                && !FrontRoomsInput.DesktopBoundPaths().Contains(FrontRoomsInput.Normalise(other)), name + "SPRINT's second key is " + lockPath);
            Check(FrontRoomsInput.LockedOwner(lockPath) == "SPRINT" && FrontRoomsInput.LockedOwner(other) == null, name + "only that key is locked");
            Check(FrontRoomsInput.CheckBind(Bind.Use, other, out owner, out locked) == BindCheck.Ok, name + other + " is free");
            Check(FrontRoomsInput.KeyName("<Keyboard>/rightAlt") == (apple ? "OPTION" : "ALT") && FrontRoomsInput.KeyName("<Keyboard>/leftMeta") == (apple ? "CMD" : "WIN"),
                name + "names " + FrontRoomsInput.KeyName("<Keyboard>/rightAlt") + ", " + FrontRoomsInput.KeyName("<Keyboard>/leftMeta"));
            Check(Reload("Use=" + lockPath) && FrontRoomsInput.IsDefault(Bind.Use), name + "USE saved on the lock is ignored");
            Check(Reload("Use=" + other) && Eq(FrontRoomsInput.PathOf(Bind.Use), other), name + "USE saved on " + other + " stays");
            FrontRoomsInput.ResetAllBinds();
        }
        FrontRoomsInput.AppleKeysOverride = null;
        FrontRoomsInput.Shutdown();
    }

    // The pad's buttons on CONTROLS / CONTROLLER (2026-10-31): six targets of their own (SLOW and PHONE since 2026-12-11), saved after the
    // keys under their own names; MENU, the right stick and the d-pad's up and down are never bound; SPRINT starts on L3, the left stick
    // pressed (2026-12-20: a button like any other, no longer its locked second one), so LB is free on foot; VIEW is PHONE's locked button
    // (2026-12-03); and a map binds its own device only. Names are an Xbox pad's (Run pins them).
    static void Pads()
    {
        Bind owner; string locked;
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonSouth") && Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/leftStickPress")
            && Eq(FrontRoomsInput.PathOf(Bind.PadBack), "<Gamepad>/buttonEast") && Eq(FrontRoomsInput.PathOf(Bind.PadZoom), "<Gamepad>/rightTrigger")
            && Eq(FrontRoomsInput.PathOf(Bind.PadSlow), "<Gamepad>/leftTrigger") && Eq(FrontRoomsInput.PathOf(Bind.PadPhone), "<Gamepad>/buttonNorth"),
            "the pad starts on A, LS, B, RT, LT and Y");
        var apart = FrontRoomsInput.PadBinds.Length == 6 && FrontRoomsInput.PadAllDefault;
        foreach (var b in FrontRoomsInput.PadBinds) apart = apart && FrontRoomsInput.IsPad(b);
        foreach (var b in FrontRoomsInput.Binds) apart = apart && !FrontRoomsInput.IsPad(b);
        Check(apart, "six pad targets, apart from the keys");
        var bound = FrontRoomsInput.PadBoundPaths();
        var inUse = new[] { "<gamepad>/buttonsouth", "<gamepad>/buttoneast", "<gamepad>/leftstickpress", "<gamepad>/righttrigger",
            "<gamepad>/start", "<gamepad>/leftstick", "<gamepad>/rightstick", "<gamepad>/dpad/down", "<gamepad>/dpad/up",
            "<gamepad>/buttonnorth", "<gamepad>/select", "<gamepad>/lefttrigger" };
        // A90 (2026-12-06): Y is PHONE's; RB is free for a binding (the phone pages on it while up, a home that yields), and LB with
        // it since 2026-12-20. LT is SLOW's since 2026-12-11.
        var free = new[] { "<gamepad>/buttonwest", "<gamepad>/rightshoulder", "<gamepad>/leftshoulder", "<gamepad>/rightstickpress" };
        var wrongUse = new List<string>();
        foreach (var path in inUse) if (!bound.Contains(path)) wrongUse.Add(path + " free");
        foreach (var path in free) if (bound.Contains(path)) wrongUse.Add(path + " in use");
        Check(wrongUse.Count == 0, "the pad's buttons in use on the desktop" + Report(wrongUse));
        string[,] table =
        {
            { "<Gamepad>/buttonSouth", "A" }, { "<Gamepad>/buttonEast", "B" }, { "<Gamepad>/buttonWest", "X" }, { "<Gamepad>/buttonNorth", "Y" },
            { "<Gamepad>/leftShoulder", "LB" }, { "<Gamepad>/rightShoulder", "RB" }, { "<Gamepad>/leftTrigger", "LT" }, { "<Gamepad>/rightTrigger", "RT" },
            { "<Gamepad>/leftStickPress", "LS" }, { "<Gamepad>/rightStickPress", "RS" }, { "<Gamepad>/select", "VIEW" }, { "<Gamepad>/start", "MENU" },
            { "<Gamepad>/dpad/up", "D-PAD UP" }, { "<Gamepad>/dpad/left", "D-PAD LEFT" }, { "<Gamepad>/leftStick", "LEFT STICK" }, { "<Gamepad>/rightStick", "RIGHT STICK" },
        };
        var wrong = Misnamed(table);
        if (FrontRoomsInput.ControlName(Bind.PadUse) != "A") wrong.Add("PadUse -> " + FrontRoomsInput.ControlName(Bind.PadUse));
        Check(wrong.Count == 0, "pad names (Xbox, forced)" + Report(wrong));
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/start", out owner, out locked) == BindCheck.Reserved, "MENU is never bound (PAUSE keeps it)");
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/rightStick", out owner, out locked) == BindCheck.Reserved
            && FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/dpad/up", out owner, out locked) == BindCheck.Reserved
            && FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/dpad/down", out owner, out locked) == BindCheck.Reserved,
            "the right stick and the d-pad's up and down are never bound");
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/leftStickPress", out owner, out locked) == BindCheck.Taken && owner == Bind.PadSprint && locked == null,
            "L3 is SPRINT's, taken and not locked (" + owner + ", " + locked + ")");
        Check(FrontRoomsInput.CheckBind(Bind.PadSprint, "<Gamepad>/leftStickPress", out owner, out locked) == BindCheck.Same, "L3 for SPRINT is the same");
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/buttonNorth", out owner, out locked) == BindCheck.Taken && owner == Bind.PadPhone
            && FrontRoomsInput.CheckBind(Bind.PadSprint, "<Gamepad>/select", out owner, out locked) == BindCheck.Locked && locked == "PHONE"
            && FrontRoomsInput.CheckBind(Bind.PadPhone, "<Gamepad>/select", out owner, out locked) == BindCheck.Ok,
            "Y is PHONE's (taken), VIEW its locked second button, which PHONE may take");
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/leftShoulder", out owner, out locked) == BindCheck.Ok, "LB is free (" + owner + ")");
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/buttonWest", out owner, out locked) == BindCheck.Ok
            && FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/dpad/left", out owner, out locked) == BindCheck.Ok, "X and the d-pad's left are free");
        Check(FrontRoomsInput.CheckBind(Bind.Use, "<Gamepad>/buttonWest", out owner, out locked) == BindCheck.Reserved
            && FrontRoomsInput.CheckBind(Bind.PadUse, "<Keyboard>/f", out owner, out locked) == BindCheck.Reserved, "one device per map: no pad button for a key, no key for a button");
        Check(FrontRoomsInput.CheckBind(Bind.PadUse, "<gamepad>/BUTTONSOUTH", out owner, out locked) == BindCheck.Same, "A for USE is the same (any spelling)");

        FrontRoomsInput.Assign(Bind.PadUse, "<Gamepad>/buttonWest");
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonWest") && !FrontRoomsInput.PadAllDefault && FrontRoomsInput.AllDefault, "USE on X; the keys untouched");
        Check(PlayerPrefs.GetString(TestPrefKey) == "PadUse=<Gamepad>/buttonWest", "saved under the pad's own name (" + PlayerPrefs.GetString(TestPrefKey) + ")");
        Check(FrontRoomsInput.ControlName(Bind.PadUse) == "X" && FrontRoomsInput.WithPadNames("E  \u00B7  OPEN DOOR") == "X  \u00B7  OPEN DOOR"
            && FrontRoomsInput.WithPadNames("HOLD E  \u00B7  BREAK GLASS") == "HOLD X  \u00B7  BREAK GLASS" && FrontRoomsInput.WithKeyNames("E  \u00B7  OPEN DOOR") == "E  \u00B7  OPEN DOOR",
            "pad prompts: X  .  OPEN DOOR, HOLD X  .  BREAK GLASS; the keys' prompt keeps E");
        FrontRoomsInput.Assign(Bind.Use, "<Keyboard>/f");
        Check(PlayerPrefs.GetString(TestPrefKey) == "Use=<Keyboard>/f|PadUse=<Gamepad>/buttonWest", "keys first, then the pad (" + PlayerPrefs.GetString(TestPrefKey) + ")");
        FrontRoomsInput.Shutdown();
        Check(Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/f") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonWest"), "USE on F and the pad's USE on X after a restart");
        FrontRoomsInput.SwapInto(Bind.PadBack, "<Gamepad>/buttonWest");
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadBack), "<Gamepad>/buttonWest") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonEast"),
            "swap: BACK takes X, USE takes BACK's B (" + FrontRoomsInput.PathOf(Bind.PadUse) + ")");
        FrontRoomsInput.ResetBind(Bind.PadUse);
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonSouth") && Eq(FrontRoomsInput.PathOf(Bind.PadBack), "<Gamepad>/buttonWest"), "USE back to A; BACK keeps X");
        FrontRoomsInput.ResetAllPadBinds();
        Check(FrontRoomsInput.PadAllDefault && Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/f"), "the pad's DEFAULTS leaves the keys");
        FrontRoomsInput.Assign(Bind.PadZoom, "<Gamepad>/rightShoulder");
        FrontRoomsInput.ResetAllBinds();
        Check(FrontRoomsInput.AllDefault && Eq(FrontRoomsInput.PathOf(Bind.PadZoom), "<Gamepad>/rightShoulder"), "the keys' DEFAULTS leaves the pad");
        FrontRoomsInput.ResetAllPadBinds();
        Check(FrontRoomsInput.PadAllDefault && !PlayerPrefs.HasKey(TestPrefKey), "nothing saved once the pad is default too");

        Check(Reload("PadUse=<Gamepad>/start") && FrontRoomsInput.PadAllDefault && !PlayerPrefs.HasKey(TestPrefKey), "a saved MENU is ignored; the save is rewritten without it");
        Check(Reload("PadUse=<Keyboard>/f|Use=<Gamepad>/buttonWest|9=<Gamepad>/buttonNorth") && FrontRoomsInput.PadAllDefault && FrontRoomsInput.AllDefault
            && !PlayerPrefs.HasKey(TestPrefKey), "a save on the wrong device, or under a number, is ignored");
        Check(Reload("PadUse=<Gamepad>/leftStickPress") && FrontRoomsInput.PadAllDefault && !PlayerPrefs.HasKey(TestPrefKey),
            "a saved button that SPRINT's default uses goes back; the save is cleared");
        Check(Reload("PadUse=<Gamepad>/buttonEast|PadBack=<Gamepad>/buttonSouth") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonEast")
            && Eq(FrontRoomsInput.PathOf(Bind.PadBack), "<Gamepad>/buttonSouth"), "a player's A/B swap stays");
        // Saves from before SPRINT's default moved from LB to L3 (2026-12-20): the ones a player could have made then.
        Check(Reload("PadSprint=<Gamepad>/leftStickPress") && FrontRoomsInput.PadAllDefault && FrontRoomsInput.IsDefault(Bind.PadSprint),
            "SPRINT saved on L3, its locked button then, is on its default now");
        Check(Reload("PadUse=<Gamepad>/leftShoulder|PadSprint=<Gamepad>/buttonSouth") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/leftShoulder")
            && Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/buttonSouth"), "the old LB/A swap stays: USE on LB, SPRINT on A");
        Check(Reload("PadSlow=<Gamepad>/leftShoulder|PadSprint=<Gamepad>/leftTrigger") && Eq(FrontRoomsInput.PathOf(Bind.PadSlow), "<Gamepad>/leftShoulder")
            && Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/leftTrigger"), "the old LB/LT swap stays: SLOW on LB, SPRINT on LT");
        Check(Reload("PadSprint=<Gamepad>/buttonWest") && Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/buttonWest")
            && FrontRoomsInput.CheckBind(Bind.PadUse, "<Gamepad>/leftStickPress", out owner, out locked) == BindCheck.Ok, "SPRINT saved on X stays, and L3 is free for another");
        var shared = "";
        foreach (var save in new[] { "PadUse=<Gamepad>/leftShoulder|PadSprint=<Gamepad>/leftShoulder|PadBack=<Gamepad>/leftShoulder",
            "PadUse=<Gamepad>/leftStickPress|PadZoom=<Gamepad>/buttonSouth|PadSlow=<Gamepad>/buttonSouth",
            "PadSprint=<Gamepad>/buttonSouth|PadBack=<Gamepad>/leftStickPress", "PadPhone=<Gamepad>/leftStickPress|PadUse=<Gamepad>/buttonNorth" })
        {
            Reload(save);
            foreach (var a in FrontRoomsInput.PadBinds)
                foreach (var b in FrontRoomsInput.PadBinds)
                    if (a < b && Eq(FrontRoomsInput.PathOf(a), FrontRoomsInput.PathOf(b))) shared += save + ": " + a + " and " + b + "  ";
        }
        Check(shared.Length == 0, "whatever a save says, no two pad actions end on one button" + (shared.Length > 0 ? ": " + shared : ""));
        FrontRoomsInput.ResetAllPadBinds();
    }

    // LEFT CLICK is the close-up's full-view tap (2026-10-30 21:38), ZOOM's locked key since 2026-10-31; the legend and the
    // caught card's line follow the bindings; the pad's menu buttons and SuspendRestart start clear; PlayStation names.
    static void LeftClickAndLegends()
    {
        Bind owner; string locked;
        Check(FrontRoomsInput.LockedOwner("<Mouse>/leftButton") == "ZOOM" && FrontRoomsInput.DesktopBoundPaths().Contains("<mouse>/leftbutton"),
            "LEFT CLICK is ZOOM's locked key and shown in use");
        var useRefused = FrontRoomsInput.CheckBind(Bind.Use, "<Mouse>/leftButton", out owner, out locked) == BindCheck.Locked && locked == "ZOOM";
        Check(useRefused && FrontRoomsInput.CheckBind(Bind.Zoom, "<Mouse>/leftButton", out owner, out locked) == BindCheck.Ok, "USE may not take LEFT CLICK; ZOOM may");
        Check(Reload("Use=<Mouse>/leftButton") && FrontRoomsInput.IsDefault(Bind.Use) && !PlayerPrefs.HasKey(TestPrefKey),
            "USE saved on LEFT CLICK before 2026-10-31: back to E, the save rewritten");
        // The letters as the keyboard in use prints them (ZQSD on AZERTY): the menu run has a keyboard, the batch none.
        var walk = Key("w") + Key("a") + Key("s") + Key("d");
        var legend = FrontRoomsInput.ControlsLegend();
        var again = FrontRoomsInput.TryAgainLine();
        Check(legend == walk + "  MOVE    MOUSE  LOOK    CTRL  SPRINT    SHIFT  SLOW    " + Key("e") + "  USE" && again == Key("r") + "  TRY AGAIN",
            "the legend and R  TRY AGAIN with the defaults (" + legend + " / " + again + ")");
        FrontRoomsInput.Assign(Bind.Use, "<Keyboard>/f");
        FrontRoomsInput.Assign(Bind.Sprint, "<Keyboard>/q");
        legend = FrontRoomsInput.ControlsLegend();
        Check(legend == walk + "  MOVE    MOUSE  LOOK    " + Key("q") + "  SPRINT    SHIFT  SLOW    " + Key("f") + "  USE", "the legend follows the bindings (" + legend + ")");
        FrontRoomsInput.ResetAllBinds();
        // On a pad a stick's press says CLICK before its name, a button is its name alone (2026-12-20); a key never says it.
        var onStick = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, true);
        var onKey = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, false);
        FrontRoomsInput.Assign(Bind.PadSprint, "<Gamepad>/rightStickPress");
        var onRight = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, true);
        FrontRoomsInput.Assign(Bind.PadSprint, "<Gamepad>/leftShoulder");
        var onButton = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, true);
        FrontRoomsInput.ResetAllPadBinds();
        Check(onStick == "CLICK LS  SPRINT" && onRight == "CLICK RS  SPRINT" && onButton == "LB  SPRINT" && onKey == "CTRL  SPRINT",
            "the pad's legend: CLICK LS  SPRINT, CLICK RS, and LB alone; the keys' CTRL  SPRINT (" + onStick + ", " + onRight + ", " + onButton + ", " + onKey + ")");
        FrontRoomsInput.Shutdown();
        var menu = FrontRoomsInput.ReadPadMenu();
        Check(menu.Dir == Vector2Int.zero && !menu.Confirm && !menu.Back && !menu.Reset && !menu.Defaults && menu.Tab == 0
            && FrontRoomsInput.DeviceInUse == FrontRoomsInput.Device.Keyboard, "no pad pressed: no menu input; the keyboard after Shutdown");
        FrontRoomsInput.SuspendRestart = true;
        FrontRoomsInput.Shutdown();
        Check(!FrontRoomsInput.SuspendRestart, "Shutdown clears SuspendRestart");
        FrontRoomsInput.PlayStationPadOverride = true;
        string[,] table =
        {
            { "<Gamepad>/buttonSouth", "CROSS" }, { "<Gamepad>/leftShoulder", "L1" }, { "<Gamepad>/start", "OPTIONS" }, { "<Gamepad>/select", "SHARE" },
            { "<Gamepad>/rightTrigger", "R2" }, { "<Gamepad>/leftStickPress", "L3" },
        };
        var wrong = Misnamed(table);
        if (FrontRoomsInput.ControlName(Bind.PadUse) != "CROSS") wrong.Add("PadUse -> " + FrontRoomsInput.ControlName(Bind.PadUse));
        var l3 = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, true);
        if (l3 != "CLICK L3  SPRINT") wrong.Add("the legend's SPRINT -> " + l3);
        FrontRoomsInput.PlayStationPadOverride = false;
        Check(wrong.Count == 0, "PlayStation names (forced)" + Report(wrong));
    }

    // A swap or a one-action reset never hands a locked key or button to an action that may not hold it (2026-10-31): ZOOM's
    // LEFT CLICK and the pad PHONE's VIEW stay theirs, the action that gave way goes back to its own default, and no two
    // actions end on one key. L3 is not locked any more (2026-12-20): the swap that used to undo itself, SPRINT and USE, trades.
    static void LockedSwaps()
    {
        FrontRoomsInput.Assign(Bind.Zoom, "<Mouse>/leftButton");
        FrontRoomsInput.SwapInto(Bind.Zoom, "<Keyboard>/e");
        var swapped = Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/e") && !Eq(FrontRoomsInput.PathOf(Bind.Zoom), "<Keyboard>/e");
        FrontRoomsInput.Assign(Bind.Zoom, "<Mouse>/leftButton");
        FrontRoomsInput.Assign(Bind.Use, "<Mouse>/rightButton");
        FrontRoomsInput.ResetBind(Bind.Zoom);
        var reset = Eq(FrontRoomsInput.PathOf(Bind.Zoom), "<Mouse>/rightButton") && Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/e");
        Check(swapped && reset, "ZOOM's LEFT CLICK never goes to USE in a swap or a reset (USE " + FrontRoomsInput.PathOf(Bind.Use) + ")");
        FrontRoomsInput.ResetAllBinds();
        FrontRoomsInput.Assign(Bind.PadPhone, FrontRoomsInput.PhonePadSecondPath);
        FrontRoomsInput.SwapInto(Bind.PadPhone, "<Gamepad>/buttonSouth");
        var padSwapped = Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonSouth") && !Eq(FrontRoomsInput.PathOf(Bind.PadPhone), "<Gamepad>/buttonSouth");
        FrontRoomsInput.Assign(Bind.PadPhone, FrontRoomsInput.PhonePadSecondPath);
        FrontRoomsInput.Assign(Bind.PadUse, "<Gamepad>/buttonNorth");
        FrontRoomsInput.ResetBind(Bind.PadPhone);
        var padReset = Eq(FrontRoomsInput.PathOf(Bind.PadPhone), "<Gamepad>/buttonNorth") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/buttonSouth");
        Check(padSwapped && padReset, "the pad PHONE's VIEW never goes to USE in a swap or a reset (USE " + FrontRoomsInput.PathOf(Bind.PadUse) + ")");
        FrontRoomsInput.ResetAllPadBinds();
        FrontRoomsInput.SwapInto(Bind.PadSprint, "<Gamepad>/buttonSouth");
        var traded = Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/buttonSouth") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/leftStickPress")
            && PlayerPrefs.GetString(TestPrefKey) == "PadUse=<Gamepad>/leftStickPress|PadSprint=<Gamepad>/buttonSouth";
        FrontRoomsInput.Shutdown();
        var kept = Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/buttonSouth") && Eq(FrontRoomsInput.PathOf(Bind.PadUse), "<Gamepad>/leftStickPress");
        FrontRoomsInput.ResetBind(Bind.PadSprint);
        Check(traded && kept && FrontRoomsInput.PadAllDefault, "swap: SPRINT takes A and USE its L3, also after a restart; SPRINT's own reset trades them back ("
            + traded + ", " + kept + ", USE " + FrontRoomsInput.PathOf(Bind.PadUse) + ")");
        FrontRoomsInput.ResetAllPadBinds();
    }

    // Device state (2026-11-01, Red: a connected pad shows as connected; the scheme in hand comes first on CONTROLS, marked):
    // a pad's family by the names' override; a pad coming and going (a virtual pad: the first look only learns the pads in,
    // and an idle pad going is no loss); the cached legend; the touch sheet's capture (a pad row with no pad does not listen,
    // a key row listens and the game reads nothing meanwhile); the pad in hand going away, where the batch can move a pad.
    // SPRINT and SLOW: HOLD or TOGGLE (2026-12-11, research/interaction/controls_settings/10_research.md section 5 items 7 and 4): the
    // latch's rules, the pad's SLOW target, the two CONTROLS rows and the maps' notes.
    static void Gait()
    {
        bool L(bool on, bool toggle, bool held, bool pressed, bool end, bool refuse) => FrontRoomsInput.GaitLatch(on, toggle, held, pressed, end, refuse);
        Check(L(false, false, true, false, false, false) && !L(true, false, false, true, true, false), "HOLD passes the hold, whatever the latch");
        Check(L(false, true, true, true, false, false) && L(true, true, false, false, false, false), "TOGGLE: a press turns it on and it stays on, let go");
        Check(!L(true, true, true, true, false, false), "TOGGLE: the next press turns it off");
        Check(!L(true, true, false, false, true, false), "TOGGLE: an end (a stop, a winded beat, the phone, SLOW's press) lets go");
        Check(!L(false, true, true, true, false, true) && !L(true, true, true, true, false, true), "TOGGLE: a refused press (winded) starts nothing; it still turns a latch off");
        Check(L(true, true, true, true, true, false), "TOGGLE: a press in an end's frame starts it again (RUN with the phone up, A79)");

        FrontRoomsInput.ResetAllPadBinds();
        Check(FrontRoomsKeyMapView.ActionOf(Bind.PadSlow) == "SLOW" && FrontRoomsInput.ControlName(Bind.PadSlow) == "LT", "the pad's SLOW reads SLOW, on LT");
        FrontRoomsInput.SwapInto(Bind.PadSlow, "<Gamepad>/leftStickPress");
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadSlow), "<Gamepad>/leftStickPress") && Eq(FrontRoomsInput.PathOf(Bind.PadSprint), "<Gamepad>/leftTrigger")
            && Eq(FrontRoomsInput.PathOf(Bind.Slow), "<Keyboard>/leftShift"), "swap: SLOW takes L3, SPRINT takes LT, the key's SLOW stays on Left Shift");
        FrontRoomsInput.ResetAllPadBinds();
        FrontRoomsInput.Assign(Bind.PadSlow, "<Gamepad>/buttonWest");
        Check(PlayerPrefs.GetString(TestPrefKey) == "PadSlow=<Gamepad>/buttonWest", "saved under its own name (" + PlayerPrefs.GetString(TestPrefKey) + ")");
        FrontRoomsInput.Shutdown();
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadSlow), "<Gamepad>/buttonWest"), "the pad's SLOW on X after a restart");
        FrontRoomsInput.ResetAllPadBinds();
        Check(FrontRoomsInput.PadAllDefault && Eq(FrontRoomsInput.PathOf(Bind.PadSlow), "<Gamepad>/leftTrigger"), "DEFAULTS puts SLOW back on LT");

        var sprintWas = FrontRoomsSettings.SprintToggle;
        var slowWas = FrontRoomsSettings.SlowToggle;
        try
        {
            FrontRoomsSettings.SetSprintToggle(false);
            FrontRoomsSettings.SetSlowToggle(false);
            var rows = FrontRoomsSettingsMenu.Rows(FrontRoomsSettingsMenu.Tab.Controls);
            int At(FrontRoomsSettingsMenu.Key k) => rows.FindIndex(r => r.Key == k);
            var sprint = At(FrontRoomsSettingsMenu.Key.SprintMode);
            var slow = At(FrontRoomsSettingsMenu.Key.SlowMode);
            var maps = System.Math.Max(At(FrontRoomsSettingsMenu.Key.KeyMap), At(FrontRoomsSettingsMenu.Key.PadMap));
            var glass = At(FrontRoomsSettingsMenu.Key.BreakGlass);
            var padType = At(FrontRoomsSettingsMenu.Key.PadType);
            Check(padType == maps + 1 && sprint == padType + 1 && slow == sprint + 1 && glass == slow + 1,
                "desktop CONTROLS: CONTROLLER TYPE, then SPRINT and SLOW after the two maps, before BREAK GLASS ("
                + maps + " " + padType + " " + sprint + " " + slow + " " + glass + ")");
            var rs = sprint >= 0 ? rows[sprint] : null;
            var rl = slow >= 0 ? rows[slow] : null;
            Check(rs != null && rl != null && rs.Index == 0 && rs.DefaultIndex == 0 && rl.Index == 0 && rl.DefaultIndex == 0
                && rs.Options.Length == 2 && rs.Options[0] == "HOLD" && rs.Options[1] == "TOGGLE" && rl.Label == "SLOW",
                "both rows start at HOLD, HOLD . TOGGLE");
            Check(rs != null && rs.Explain.Contains("CTRL") && rl != null && rl.Explain.Contains("SHIFT"), "their words name the keys (" + (rs != null ? rs.Explain : "") + ")");
            if (rs != null) FrontRoomsSettingsMenu.Set(rs, 1);
            if (rl != null) FrontRoomsSettingsMenu.Set(rl, 1);
            Check(FrontRoomsSettings.SprintToggle && FrontRoomsSettings.SlowToggle, "TOGGLE sets both");
            Check(FrontRoomsKeyMapView.SprintNote == "TOGGLE \u00B7 FORWARD ONLY" && (FrontRoomsKeyMapView.SlowNote == "TOGGLE \u00B7 UNHEARD" || FrontRoomsKeyMapView.SlowNote == "TOGGLE \u00B7 QUIET STEPS"),
                "the maps' notes say TOGGLE (" + FrontRoomsKeyMapView.SprintNote + ", " + FrontRoomsKeyMapView.SlowNote + ")");
            rows = FrontRoomsSettingsMenu.Rows(FrontRoomsSettingsMenu.Tab.Controls);
            rs = rows.Find(r => r.Key == FrontRoomsSettingsMenu.Key.SprintMode);
            if (rs != null) FrontRoomsSettingsMenu.Set(rs, 0);
            Check(!FrontRoomsSettings.SprintToggle && FrontRoomsKeyMapView.SprintNote == "HOLD \u00B7 FORWARD ONLY", "HOLD again, and the note follows");
        }
        finally
        {
            FrontRoomsSettings.SetSprintToggle(sprintWas);
            FrontRoomsSettings.SetSlowToggle(slowWas);
        }
    }

    // SPRINT on a stick's click (the new default pad layout, 2026-12-20): FrontRoomsInput.StickRunStep and what ends it, frame by frame, with
    // no pad. The rules: a click counts only if the stick points ahead at half tilt or more within 0.25 s and there is breath; then the
    // run is latched until the tilt eases under half, a turn, a stop or an end from the game; a second click does nothing.
    static void ClickRun()
    {
        var none = Vector2.zero;
        var full = new Vector2(0f, 1f);
        var until = 0f;
        Click Step(Click s, bool pressed, Vector2 move, float now, bool end = false, bool refuse = false) => FrontRoomsInput.StickRunStep(s, pressed, refuse, end, move, now, ref until);
        Vector2 Tilt(float size, float degrees) => new Vector2(Mathf.Sin(degrees * Mathf.Deg2Rad), Mathf.Cos(degrees * Mathf.Deg2Rad)) * size;

        // From a stand: clicked at 10 s, pushed at 10.1 and at 10.4.
        var wait = Step(Click.Off, true, none, 10f);
        var still = Step(wait, false, none, 10.05f);
        Check(wait == Click.Armed && still == Click.Armed && Step(still, false, full, 10.1f) == Click.On, "clicked at a stand: it waits, and a push ahead 0.1 s later runs (" + wait + ", " + still + ")");
        wait = Step(Click.Off, true, none, 10f);
        still = Step(wait, false, none, 10.24f);
        var spent = Step(still, false, none, 10.26f);
        Check(still == Click.Armed && spent == Click.Off && Step(spent, false, full, 10.4f) == Click.Off, "a push 0.4 s after the click walks: the wait is 0.25 s (" + still + ", " + spent + ")");
        Check(Step(Click.Off, true, Tilt(.6f, 0f), 10f) == Click.On, "clicked while walking ahead: it runs in that very frame");
        Check(Step(Click.Off, false, full, 10f) == Click.Off, "a push ahead alone is a walk");

        // Where it may start: half tilt, 70 degrees either side of ahead.
        Check(Step(Click.Off, true, Tilt(.5f, 0f), 10f) == Click.On && Step(Click.Off, true, Tilt(.49f, 0f), 10f) == Click.Armed, "it starts at half tilt, not under");
        Check(Step(Click.Off, true, Tilt(1f, 69f), 10f) == Click.On && Step(Click.Off, true, Tilt(1f, -69f), 10f) == Click.On
            && Step(Click.Off, true, Tilt(1f, 71f), 10f) == Click.Armed && Step(Click.Off, true, Tilt(1f, -71f), 10f) == Click.Armed, "it starts within 70 degrees of ahead, either side, not past");
        wait = Step(Click.Off, true, Tilt(.3f, 0f), 10f);
        still = Step(wait, false, Tilt(.3f, 0f), 10.2f);
        Check(still == Click.Armed && Step(still, false, Tilt(.3f, 0f), 10.3f) == Click.Off, "a stray click while creeping comes to nothing");
        Check(Step(Click.Off, true, full, 10f, refuse: true) == Click.Off, "a refused click (winded, in a hide spot) starts nothing");
        wait = Step(Click.Off, true, none, 10f);
        wait = Step(wait, true, none, 10.2f);
        Check(Step(wait, false, none, 10.4f) == Click.Armed && Step(Click.Armed, false, full, 10.4f) == Click.On, "a second click while it waits starts the wait again");

        // While it runs.
        Check(Step(Click.On, true, full, 10f) == Click.On && Step(Click.On, false, Tilt(.51f, 40f), 10f) == Click.On, "a second click while running does nothing, and it runs on down to half tilt");
        until = 0f;     // its click's wait is over
        var eased = Step(Click.On, false, Tilt(.49f, 0f), 10f);
        Check(eased == Click.Off && Step(eased, false, full, 10.1f) == Click.Off, "eased under half tilt it ends, and past half again it walks");
        Check(Step(Click.On, false, full, 10f, end: true) == Click.Off && Step(Click.Armed, false, full, 10f, end: true) == Click.Off, "an end takes a run, and a click still waiting, whatever the stick does");
        Check(Step(Click.On, true, full, 10f, end: true) == Click.On && Step(Click.Off, true, none, 10f, end: true) == Click.Armed,
            "a click in an end's frame starts again: with the phone up it puts it away and runs (A79)");

        // What of the move is an end: a toggled run's, and the click's own once its wait is over.
        bool Ends(Vector2 move, bool stopped) => FrontRoomsInput.MoveEndsRun(move, stopped);
        Check(Ends(none, true) && Ends(Tilt(1f, 90.5f), false) && Ends(Tilt(.1f, 180f), false) && !Ends(Tilt(1f, 85f), false) && !Ends(none, false),
            "a run ends on a stop, sideways and back; not while the move is still ahead");
        // As a thumb does it: the stick, pressed in, dips back and springs up, then goes ahead.
        var run = Step(Click.Off, true, Tilt(.25f, 170f), 10f);
        run = Step(run, false, Tilt(.2f, 180f), 10.02f);
        run = Step(run, false, none, 10.04f);
        run = Step(run, false, Tilt(.4f, 10f), 10.06f);
        var before = run;
        run = Step(run, false, Tilt(.9f, 5f), 10.08f);
        Check(before == Click.Armed && run == Click.On, "a stick that wobbles as it is pressed in still runs on the push (" + before + ", " + run + ")");
        run = Step(run, false, Tilt(1f, 95f), 11f);
        Check(run == Click.Off, "and pulled round past sideways it walks (" + run + ")");
        // The same dip when the click finds the stick already pushed: it does not cost the run the click began.
        run = Step(Click.Off, true, Tilt(.7f, 0f), 12f);
        var first = run;
        run = Step(run, false, Tilt(.4f, 175f), 12.02f);
        run = Step(run, false, none, 12.04f);
        before = run;
        run = Step(run, false, full, 12.06f);
        Check(first == Click.On && before == Click.Armed && run == Click.On, "clicked while walking, the click's own dip does not cost its run (" + first + ", " + before + ", " + run + ")");
        // Nor a second click's, in a panic; past the wait the ease under half ends it at once.
        run = Step(run, true, full, 13f);
        run = Step(run, false, Tilt(.45f, 0f), 13.02f);
        before = run;
        run = Step(run, false, full, 13.04f);
        Check(before == Click.Armed && run == Click.On && Step(run, false, Tilt(.45f, 0f), 13.5f) == Click.Off, "nor a second click's; 0.5 s on, an ease under half ends it (" + before + ", " + run + ")");
        // Backing off or strafing, clicked, the thumb round to ahead inside the wait: it runs; still back when the wait is over: it does not.
        run = Step(Click.Off, true, Tilt(1f, 180f), 14f);
        run = Step(run, false, Tilt(1f, 180f), 14.05f);
        run = Step(run, false, Tilt(1f, 92f), 14.1f);
        before = run;
        run = Step(run, false, full, 14.15f);
        Check(before == Click.Armed && run == Click.On && Step(Step(Click.Armed, false, Tilt(1f, 180f), 14.3f), false, full, 14.4f) == Click.Off,
            "clicked while backing off, a push ahead inside the wait runs, one after it walks (" + before + ", " + run + ")");

        // TOGGLE begun on a pad's button eases off the same way, once it has been pushed; a key's does not.
        var pushed = false;
        bool Holds(bool onPad, Vector2 move) => FrontRoomsInput.PadToggleHolds(onPad, move, ref pushed);
        var creep = Holds(true, Tilt(.3f, 0f));
        var ran = Holds(true, full);
        var rest = Holds(true, none);
        var half = Holds(true, Tilt(.5f, 0f));
        Check(creep && ran && rest && half && !Holds(true, Tilt(.4f, 0f)), "TOGGLE on a pad's button: a creep before the first push keeps it; after it, under half tilt ends it");
        pushed = false;
        Check(Holds(false, full) && Holds(false, Tilt(.4f, 0f)), "TOGGLE on a key: the tilt is nothing to it");
        pushed = false;
        Check(Holds(true, Tilt(1f, 90f)) && Holds(true, Tilt(.4f, 0f)), "TOGGLE on a pad's button: a push sideways is not the run's push");
    }

    // The game's moments (FrontRoomsInput.HookGait): going into a hide spot, coming out of one, a new run and a run torn down each end every
    // latched run, a stick's click and TOGGLE's; between the way in and the way out nothing may latch one. The events are the game's own
    // to raise, so the input's own listeners on them are found and called, no others.
    static void LatchHooks()
    {
        FrontRoomsInput.PathOf(Bind.PadSprint);     // builds the action map, which hooks the events
        try
        {
            var wrong = new List<string>();
            Latch(true);
            Hear("HideEntering", new object[] { null }, wrong);
            if (Latched() || !Hidden()) wrong.Add("HideEntering left " + State());
            Latch(true);
            Hear("HideLeaving", new object[] { null }, wrong);
            if (Latched() || Hidden()) wrong.Add("HideLeaving left " + State());
            Hear("HideEntering", new object[] { null }, wrong);
            Latch(true);
            Hear("MapRunStarted", new object[] { null, null }, wrong);
            if (Latched() || Hidden()) wrong.Add("MapRunStarted (caught in the spot, then a new run) left " + State());
            Hear("HideEntering", new object[] { null }, wrong);
            Latch(true);
            Hear("MapRunEnded", new object[0], wrong);
            if (Latched() || Hidden()) wrong.Add("MapRunEnded left " + State());
            Check(wrong.Count == 0, "a hide spot, in and out, a new run and a run's end let go of every latched run" + Report(wrong));
        }
        finally { Latch(false); }
    }

    // What ReadGait does round those steps, its own state set and read by name: a click's run goes on while the stick is ahead; the phone up, no
    // breath and a close-up end it, a pause only a click still waiting for its push. SPRINT's key is the same in both its actions wherever it is
    // moved: ReadSprint reads the second while a pad is in. Then the click itself on a virtual pad, skipped where the batch cannot press one.
    static void GaitReads()
    {
        FrontRoomsInput.ResetAllBinds();
        FrontRoomsInput.ResetAllPadBinds();
        var type = typeof(FrontRoomsInput);
        var read = type.GetMethod("ReadGait", Statics);
        var ahead = new Vector2(0f, 1f);
        void Put(string name, object value) => type.GetField(name, Statics).SetValue(null, value);
        bool Runs(Click from, Vector2 move, bool paused = false)
        {
            Put("stickRun", from);
            Put("stickRunUntil", Time.unscaledTime + (from == Click.Armed ? 1f : -1f));
            Put("gaitMoved", true);
            Put("gaitPaused", paused);
            var args = new object[] { move, false, false };
            read.Invoke(null, args);
            return (bool)args[1];
        }
        bool While(Type owner, string property, object on, object off, Func<bool> ask)
        {
            var p = owner.GetProperty(property, Statics);
            p.GetSetMethod(true).Invoke(null, new[] { on });
            try { return ask(); }
            finally { p.GetSetMethod(true).Invoke(null, new[] { off }); }
        }
        Gamepad pad = null;
        try
        {
            Check(Runs(Click.On, ahead) && Runs(Click.Armed, ahead) && !Runs(Click.Off, ahead), "a click's run goes on while the stick is ahead; no click, no run");
            var up = While(typeof(FrontRoomsPhone), "Current", FrontRoomsPhone.Pose.Up, FrontRoomsPhone.Pose.Away, () => Runs(Click.On, ahead));
            var winded = While(typeof(FrontRooms3DGame), "PlayerWinded", true, false, () => Runs(Click.On, ahead));
            var close = While(typeof(FrontRooms3DGame), "InspectingNow", true, false, () => Runs(Click.On, ahead));
            Check(!up && !winded && !close, "the phone up, no breath and a close-up end it (" + up + ", " + winded + ", " + close + ")");
            Check(Runs(Click.On, ahead, true) && !Runs(Click.Armed, ahead, true), "a pause leaves a run whose stick is held, and drops a click still waiting");

            var twin = (InputAction)type.GetField("sprintKeysAction", Statics).GetValue(null);
            FrontRoomsInput.Assign(Bind.Sprint, "<Keyboard>/q");
            var moved = Eq(twin.bindings[0].effectivePath, "<Keyboard>/q");
            FrontRoomsInput.ResetAllBinds();
            Check(moved && Eq(twin.bindings[0].effectivePath, "<Keyboard>/leftCtrl") && Eq(twin.bindings[1].effectivePath, FrontRoomsInput.SprintLockPath),
                "SPRINT's key moves in both its actions, so it still runs with a pad in (" + twin.bindings[0].effectivePath + ")");

            pad = InputSystem.AddDevice<Gamepad>("KeyBindingTests click pad");
            InputSystem.QueueStateEvent(pad, new GamepadState(GamepadButton.LeftStick) { leftStick = ahead });
            InputSystem.Update();
            if (!pad.leftStickButton.wasPressedThisFrame) { Skip("the click on a pad: the batch could not press a virtual one; the combined test has it"); return; }
            var press = Runs(Click.Off, Vector2.zero);
            var refused = While(typeof(FrontRooms3DGame), "PlayerWinded", true, false, () => Runs(Click.Off, ahead) && (Click)type.GetField("stickRun", Statics).GetValue(null) == Click.Off);
            Check(press && refused && !Runs(Click.Off, ahead, true), "a click is RUN's press for its frame, winded too (then with no run), and nothing under the pause (" + press + ", " + refused + ")");
            FrontRoomsInput.Assign(Bind.PadSprint, "<Gamepad>/rightStickPress");
            InputSystem.QueueStateEvent(pad, new GamepadState());
            InputSystem.Update();
            InputSystem.QueueStateEvent(pad, new GamepadState(GamepadButton.RightStick) { leftStick = ahead });
            InputSystem.Update();
            Check(Runs(Click.Off, ahead) && (Click)type.GetField("stickRun", Statics).GetValue(null) == Click.On, "SPRINT moved to RS is a click's run as well");
        }
        finally
        {
            if (pad != null) InputSystem.RemoveDevice(pad);
            Latch(false);
            Put("gaitPaused", false);
            FrontRoomsInput.ResetAllBinds();
            FrontRoomsInput.ResetAllPadBinds();
        }
    }

    const BindingFlags Statics = BindingFlags.Static | BindingFlags.NonPublic | BindingFlags.Public;

    static void Latch(bool on)
    {
        typeof(FrontRoomsInput).GetField("sprintLatched", Statics).SetValue(null, on);
        typeof(FrontRoomsInput).GetField("stickRun", Statics).SetValue(null, on ? Click.On : Click.Off);
    }

    static bool Latched() => (bool)typeof(FrontRoomsInput).GetField("sprintLatched", Statics).GetValue(null)
        || (Click)typeof(FrontRoomsInput).GetField("stickRun", Statics).GetValue(null) != Click.Off;

    static bool Hidden() => (bool)typeof(FrontRoomsInput).GetProperty("InHideSpot", Statics).GetValue(null, null);

    static string State() => "latched " + Latched() + ", in a hide spot " + Hidden();

    // Calls the input's own listeners on one of the game's static events.
    static void Hear(string name, object[] args, List<string> wrong)
    {
        var field = typeof(FrontRooms3DGame).GetField(name, Statics);
        var heard = field != null ? field.GetValue(null) as Delegate : null;
        var mine = 0;
        if (heard != null)
            foreach (var one in heard.GetInvocationList())
            {
                var type = one.Method.DeclaringType;
                if (type != typeof(FrontRoomsInput) && (type == null || type.DeclaringType != typeof(FrontRoomsInput))) continue;
                one.DynamicInvoke(args);
                mine++;
            }
        if (mine != 1) wrong.Add(name + " has " + mine + " of the input's listeners");
    }

    // TEXT in a handheld's close-up is on the pad's SLOW button (2026-12-20) and goes wherever SLOW goes, however it goes there; a
    // terminal's own buttons, where a press of it is dropped (FrontRoomsTouchControls.TerminalReads); T stays the keyboard's.
    static void TextFollowsSlow()
    {
        FrontRoomsInput.ResetAllPadBinds();
        var wrong = new List<string>();
        Follows("by default", "<Gamepad>/leftTrigger", wrong);
        FrontRoomsInput.Assign(Bind.PadSlow, "<Gamepad>/buttonWest");
        Follows("SLOW picked X", "<Gamepad>/buttonWest", wrong);
        FrontRoomsInput.Shutdown();
        Follows("after a restart", "<Gamepad>/buttonWest", wrong);
        FrontRoomsInput.SwapInto(Bind.PadUse, "<Gamepad>/buttonWest");
        Follows("USE took X, SLOW A", "<Gamepad>/buttonSouth", wrong);
        FrontRoomsInput.ResetBind(Bind.PadSlow);
        Follows("SLOW's own reset", "<Gamepad>/leftTrigger", wrong);
        FrontRoomsInput.Assign(Bind.PadSlow, "<Gamepad>/leftShoulder");
        FrontRoomsInput.ResetAllPadBinds();
        Follows("the pad's DEFAULTS", "<Gamepad>/leftTrigger", wrong);
        Reload("PadSlow=<Gamepad>/buttonEast");
        Follows("a save that clashes, SLOW sent back", "<Gamepad>/leftTrigger", wrong);
        FrontRoomsInput.ResetAllPadBinds();
        Check(wrong.Count == 0, "TEXT follows the pad's SLOW through a pick, a restart, a swap, the resets and a bad save; T stays" + Report(wrong));
        var read = "";
        foreach (var control in new[] { "leftTrigger", "rightTrigger", "buttonNorth", "leftStickPress", "rightStickPress" })
            if (FrontRoomsTouchControls.TerminalReads("<Gamepad>/" + control)) read += control + " ";
        var unread = "";
        foreach (var control in new[] { "buttonSouth", "buttonEast", "buttonWest", "leftShoulder", "rightShoulder", "start", "dpad/left", "dpad/right" })
            if (!FrontRoomsTouchControls.TerminalReads("<Gamepad>/" + control)) unread += control + " ";
        Check(read.Length == 0 && unread.Length == 0, "a terminal reads A, B, X, LB, RB, MENU and the d-pad, never LT, RT, Y or a stick's press (" + read + "/ " + unread + ")");
    }

    static void Follows(string when, string path, List<string> wrong)
    {
        var text = (InputAction)typeof(FrontRoomsInput).GetField("textToggleAction", Statics).GetValue(null);
        var slow = FrontRoomsInput.PathOf(Bind.PadSlow);
        if (!Eq(slow, path) || !Eq(text.bindings[0].effectivePath, path) || !Eq(text.bindings[1].effectivePath, "<Keyboard>/t"))
            wrong.Add(when + ": SLOW " + slow + ", TEXT " + text.bindings[0].effectivePath + " and " + text.bindings[1].effectivePath);
    }

    // The look's fine tuning (2026-12-11, research section 5 items 8, 9 and 16): the response curves, the dead zone's reach into the
    // Input System, and the rows at the game's own feel by default.
    static void LookTuning()
    {
        var half = new Vector2(.5f, 0f);
        Check(Mathf.Approximately(FrontRoomsInput.Respond(half, 0).x, .5f) && Mathf.Approximately(FrontRoomsInput.Respond(half, 1).x, .25f)
            && Mathf.Approximately(FrontRoomsInput.Respond(half, 2).x, .125f), "CONTROLLER RESPONSE: half a push turns at 1/2, 1/4 (CURVED, as before), 1/8 of full speed");
        var full = new Vector2(.6f, .8f);
        Check(Mathf.Approximately(FrontRoomsInput.Respond(full, 2).magnitude, 1f) && Mathf.Approximately(FrontRoomsInput.Respond(full, 0).magnitude, 1f),
            "CONTROLLER RESPONSE: a full push turns at full speed whatever the curve");
        var dzWas = InputSystem.settings.defaultDeadzoneMin;
        var zoneWas = FrontRoomsSettings.PadDeadZonePercent;
        var responseWas = FrontRoomsSettings.PadResponse;
        var verticalWas = FrontRoomsSettings.VerticalLookPercent;
        var gyroWas = FrontRoomsSettings.TouchGyroSpeedPercent;
        try
        {
            FrontRoomsInput.ApplyDeadZone(20);
            Check(Mathf.Approximately(InputSystem.settings.defaultDeadzoneMin, .2f), "CONTROLLER DEAD ZONE 20 % sets the sticks' inner dead zone to 0.2");
            FrontRoomsSettings.SetPadDeadZone(12);
            FrontRoomsSettings.SetPadResponse(1);
            FrontRoomsSettings.SetVerticalLook(100);
            FrontRoomsSettings.SetTouchGyroSpeed(100);
            var rows = FrontRoomsSettingsMenu.Rows(FrontRoomsSettingsMenu.Tab.Controls);
            FrontRoomsSettingsMenu.Row Find(FrontRoomsSettingsMenu.Key k) => rows.Find(r => r.Key == k);
            var zone = Find(FrontRoomsSettingsMenu.Key.PadDeadZone);
            var response = Find(FrontRoomsSettingsMenu.Key.PadResponse);
            var vertical = Find(FrontRoomsSettingsMenu.Key.VerticalLook);
            Check(zone != null && response != null && vertical != null && Find(FrontRoomsSettingsMenu.Key.GyroSpeed) == null,
                "desktop LOOK: CONTROLLER RESPONSE, CONTROLLER DEAD ZONE and VERTICAL LOOK; no GYRO SPEED");
            Check(zone != null && zone.Index == zone.DefaultIndex && response != null && response.Index == 1 && response.DefaultIndex == 1
                && vertical != null && vertical.Index == vertical.DefaultIndex, "each starts at the game's own feel (12 %, CURVED, 100 %)");
            var afterVertical = vertical != null ? rows.IndexOf(vertical) + 1 : -1;
            Check(vertical != null && (afterVertical == rows.Count || rows[afterVertical].Kind == FrontRoomsSettingsMenu.Kind.Header),
                "VERTICAL LOOK closes the LOOK group");
            var rumble = Find(FrontRoomsSettingsMenu.Key.PadRumble);
            var strength = Find(FrontRoomsSettingsMenu.Key.PadRumbleStrength);
            Check(rumble != null && rumble.DefaultIndex == 1 && strength != null && strength.Options[strength.DefaultIndex] == "100%"
                && rows.IndexOf(strength) == rows.IndexOf(rumble) + 1, "HAPTICS: CONTROLLER VIBRATION on by default, VIBRATION STRENGTH 100 % under it");
            if (zone != null) FrontRoomsSettingsMenu.Set(zone, zone.Options.Length - 1);
            if (response != null) FrontRoomsSettingsMenu.Set(response, 2);
            if (vertical != null) FrontRoomsSettingsMenu.Set(vertical, 0);
            Check(FrontRoomsSettings.PadDeadZonePercent == 25 && FrontRoomsSettings.PadResponse == 2 && FrontRoomsSettings.VerticalLookPercent == 50,
                "the rows set 25 %, PRECISE and 50 %");
        }
        finally
        {
            FrontRoomsSettings.SetPadDeadZone(zoneWas);
            FrontRoomsSettings.SetPadResponse(responseWas);
            FrontRoomsSettings.SetVerticalLook(verticalWas);
            FrontRoomsSettings.SetTouchGyroSpeed(gyroWas);
            InputSystem.settings.defaultDeadzoneMin = dzWas;
        }
    }

    // CONTROLLER TYPE (2026-12-11, research section 5 item 17): a pick names the pad's buttons as that family prints them and, for
    // NINTENDO, moves the menus' confirm and back; AUTO leaves the pad's own report; the tests' overrides beat a pick.
    static void PadType()
    {
        var pickWas = FrontRoomsSettings.PadFamilyPick;
        var psWas = FrontRoomsInput.PlayStationPadOverride;
        var nintendoWas = FrontRoomsInput.NintendoPadOverride;
        try
        {
            FrontRoomsInput.PlayStationPadOverride = null;
            FrontRoomsInput.NintendoPadOverride = null;
            FrontRoomsSettings.SetPadFamilyPick(2);
            Check(FrontRoomsInput.PlayStationPad && !FrontRoomsInput.NintendoPad && FrontRoomsInput.PadNames == 1, "PLAYSTATION: shape names (PadNames " + FrontRoomsInput.PadNames + ")");
            FrontRoomsSettings.SetPadFamilyPick(3);
            Check(FrontRoomsInput.NintendoPad && !FrontRoomsInput.PlayStationPad && FrontRoomsInput.ConfirmButton == FrontRoomsInput.PadButton.East
                && FrontRoomsInput.BackButton == FrontRoomsInput.PadButton.South, "NINTENDO: A confirms on the right, B goes back at the bottom");
            FrontRoomsSettings.SetPadFamilyPick(1);
            Check(!FrontRoomsInput.PlayStationPad && !FrontRoomsInput.NintendoPad && FrontRoomsInput.ConfirmButton == FrontRoomsInput.PadButton.South, "XBOX: A B X Y, A confirms at the bottom");
            FrontRoomsInput.PlayStationPadOverride = false;
            FrontRoomsSettings.SetPadFamilyPick(2);
            Check(!FrontRoomsInput.PlayStationPad, "a test's override beats the pick");
            var rows = FrontRoomsSettingsMenu.Rows(FrontRoomsSettingsMenu.Tab.Controls);
            var row = rows.Find(r => r.Key == FrontRoomsSettingsMenu.Key.PadType);
            Check(row != null && row.Options.Length == 4 && row.Options[0] == "AUTO" && row.DefaultIndex == 0, "the CONTROLLER TYPE row: AUTO . XBOX . PLAYSTATION . NINTENDO, AUTO by default");
            if (row != null) FrontRoomsSettingsMenu.Set(row, 0);
            Check(FrontRoomsSettings.PadFamilyPick == 0, "AUTO again from the row");
        }
        finally
        {
            FrontRoomsSettings.SetPadFamilyPick(pickWas);
            FrontRoomsInput.PlayStationPadOverride = psWas;
            FrontRoomsInput.NintendoPadOverride = nintendoWas;
        }
    }

    // PHONE rebindable (2026-12-11, research section 5 item 14): Tab and Y are targets, the phone's own names and its key hint
    // follow them, and a swap trades keys as for any action.
    static void PhoneKey()
    {
        FrontRoomsInput.ResetAllBinds();
        FrontRoomsInput.ResetAllPadBinds();
        Check(FrontRoomsKeyMapView.ActionOf(Bind.Phone) == "PHONE" && !FrontRoomsInput.IsPad(Bind.Phone) && FrontRoomsInput.IsPad(Bind.PadPhone)
            && Array.IndexOf(FrontRoomsInput.Binds, Bind.Phone) >= 0, "PHONE: a key target and a pad target, named PHONE");
        FrontRoomsInput.Assign(Bind.Phone, "<Keyboard>/p");
        Check(Eq(FrontRoomsInput.PathOf(Bind.Phone), "<Keyboard>/p") && FrontRoomsPhone.KeyName == "P" && PlayerPrefs.GetString(TestPrefKey) == "Phone=<Keyboard>/p",
            "PHONE on P: the phone's own name says P, saved under its name (" + PlayerPrefs.GetString(TestPrefKey) + ")");
        FrontRoomsInput.SwapInto(Bind.Use, "<Keyboard>/p");
        Check(Eq(FrontRoomsInput.PathOf(Bind.Use), "<Keyboard>/p") && Eq(FrontRoomsInput.PathOf(Bind.Phone), "<Keyboard>/e"), "swap: USE takes P, PHONE takes E");
        FrontRoomsInput.ResetAllBinds();
        Check(Eq(FrontRoomsInput.PathOf(Bind.Phone), "<Keyboard>/tab") && FrontRoomsPhone.KeyName == "TAB" && FrontRoomsInput.AllDefault, "DEFAULTS puts PHONE back on Tab");
        FrontRoomsInput.Assign(Bind.PadPhone, "<Gamepad>/buttonWest");
        Check(Eq(FrontRoomsInput.PathOf(Bind.PadPhone), "<Gamepad>/buttonWest") && FrontRoomsPhone.PadName == "X", "the pad's PHONE on X, and the phone says X");
        FrontRoomsInput.ResetAllPadBinds();
        Check(FrontRoomsInput.PadAllDefault && FrontRoomsPhone.PadName == "Y", "the pad's DEFAULTS puts PHONE back on Y");
    }

    static void DeviceState()
    {
        var pad = InputSystem.AddDevice<Gamepad>("KeyBindingTests Gamepad");
        try
        {
            FrontRoomsInput.PlayStationPadOverride = true;
            var ps = FrontRoomsInput.FamilyOf(pad);
            FrontRoomsInput.PlayStationPadOverride = false;
            var xbox = FrontRoomsInput.FamilyOf(pad);
            FrontRoomsInput.PlayStationPadOverride = null;
            var plain = FrontRoomsInput.FamilyOf(pad);
            Check(ps == FrontRoomsInput.PadFamily.PlayStation && xbox == FrontRoomsInput.PadFamily.Xbox && plain == FrontRoomsInput.PadFamily.Generic
                && FrontRoomsInput.FamilyOf(null) == FrontRoomsInput.PadFamily.None, "pad family: forced PlayStation and Xbox, a plain pad Generic (" + ps + ", " + xbox + ", " + plain + ")");
        }
        finally { FrontRoomsInput.PlayStationPadOverride = false; InputSystem.RemoveDevice(pad); }
        Check(FrontRoomsInput.FamilyName(FrontRoomsInput.PadFamily.Xbox) == "XBOX CONTROLLER" && FrontRoomsInput.FamilyName(FrontRoomsInput.PadFamily.PlayStation) == "PLAYSTATION CONTROLLER"
            && FrontRoomsInput.FamilyName(FrontRoomsInput.PadFamily.Generic) == "CONTROLLER", "family names: XBOX CONTROLLER, PLAYSTATION CONTROLLER, CONTROLLER");

        // No override while a pad comes and goes, so the virtual pad reads CONTROLLER whatever pad is paired to the machine.
        FrontRoomsInput.PlayStationPadOverride = null;
        FrontRoomsInput.Shutdown();
        FrontRoomsInput.TrackAgainForTests();
        var learned = FrontRoomsInput.ChangeThisFrame;
        pad = InputSystem.AddDevice<Gamepad>("KeyBindingTests Gamepad");
        var gone = false;
        try
        {
            FrontRoomsInput.TrackAgainForTests();
            var came = FrontRoomsInput.ChangeThisFrame;
            var cameLine = FrontRoomsInput.ChangeLine();
            var shown = FrontRoomsInput.NoticeLive && FrontRoomsInput.PadConnected;
            InputSystem.RemoveDevice(pad);
            gone = true;
            FrontRoomsInput.TrackAgainForTests();
            var went = FrontRoomsInput.ChangeThisFrame;
            Check(learned == FrontRoomsInput.DeviceChange.None, "the first look learns the pads in: no news (" + learned + ")");
            Check(came == FrontRoomsInput.DeviceChange.PadConnected && cameLine == "CONTROLLER CONNECTED" && shown, "a pad comes: " + came + ", " + cameLine + (shown ? ", its notice live" : ", no notice"));
            Check(went == FrontRoomsInput.DeviceChange.PadDisconnected && FrontRoomsInput.ChangeLine() == "CONTROLLER DISCONNECTED" && FrontRoomsInput.DeviceInUse == FrontRoomsInput.Device.Keyboard,
                "an idle pad goes: " + went + ", " + FrontRoomsInput.ChangeLine() + ", the device in use stays " + FrontRoomsInput.DeviceInUse);
        }
        finally { if (!gone) InputSystem.RemoveDevice(pad); FrontRoomsInput.PlayStationPadOverride = false; }

        // The legend is its five pairs, made once and kept until what it names changes (here a binding).
        var pairs = FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Move, false) + "    " + FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Look, false)
            + "    " + FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Sprint, false) + "    " + FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Slow, false)
            + "    " + FrontRoomsInput.LegendPair(FrontRoomsInput.LegendPart.Use, false);
        var legend = FrontRoomsInput.ControlsLegend();
        var cached = ReferenceEquals(legend, FrontRoomsInput.ControlsLegend());
        FrontRoomsInput.Assign(Bind.Use, "<Keyboard>/f");
        var moved = FrontRoomsInput.ControlsLegend();
        FrontRoomsInput.ResetAllBinds();
        Check(legend == pairs && cached && moved != legend && moved.EndsWith(Key("f") + "  USE"), "the legend: its five pairs, made once, made again after a binding changes (" + moved + ")");

        // The touch sheet's capture: a pad row with no pad in does not listen and says why.
        if (Gamepad.current == null && Gamepad.all.Count == 0)
        {
            var begun = FrontRoomsBindCapture.Begin(Bind.PadUse);
            Check(!begun && !FrontRoomsBindCapture.Busy && FrontRoomsBindCapture.CellText(Bind.PadUse) == "CONNECT A CONTROLLER",
                "a pad row with no pad does not listen and reads CONNECT A CONTROLLER (" + FrontRoomsBindCapture.CellText(Bind.PadUse) + ")");
        }
        else Skip("a pad row with no pad: this machine has a pad in");
        // A key row listens (on a virtual keyboard where the batch has none), and the game reads nothing meanwhile.
        var board = Keyboard.current == null ? InputSystem.AddDevice<Keyboard>("KeyBindingTests Keyboard") : null;
        try
        {
            var listens = FrontRoomsBindCapture.Begin(Bind.Use);
            var busy = FrontRoomsBindCapture.Busy && FrontRoomsInput.SuspendGameplay && FrontRoomsBindCapture.CellText(Bind.Use) == "PRESS A KEY";
            FrontRoomsBindCapture.Cancel();
            Check(listens && busy && !FrontRoomsBindCapture.Busy && !FrontRoomsInput.SuspendGameplay && FrontRoomsBindCapture.CellText(Bind.Use) == Key("e"),
                "a key row listens (PRESS A KEY, the game suspended); Cancel ends both (" + FrontRoomsBindCapture.CellText(Bind.Use) + ")");
        }
        finally { FrontRoomsBindCapture.Cancel(); if (board != null) InputSystem.RemoveDevice(board); }

        // The pad in hand going away is a loss (the game pauses for it) and the keys are the device again. ExternalActivity reads
        // the pad's own update, so this needs the batch to move a virtual pad's stick; where it cannot, it is skipped.
        pad = InputSystem.AddDevice<Gamepad>("KeyBindingTests Gamepad");
        gone = false;
        try
        {
            FrontRoomsInput.TrackAgainForTests();
            var arrived = FrontRoomsInput.ChangeThisFrame;
            InputSystem.QueueStateEvent(pad, new GamepadState { leftStick = new Vector2(0f, 1f) });
            InputSystem.Update();
            FrontRoomsInput.TrackAgainForTests();
            var inHand = FrontRoomsInput.ChangeThisFrame == FrontRoomsInput.DeviceChange.None && FrontRoomsInput.DeviceInUse == FrontRoomsInput.Device.Gamepad;
            if (inHand)
            {
                InputSystem.RemoveDevice(pad);
                gone = true;
                FrontRoomsInput.TrackAgainForTests();
                var lost = FrontRoomsInput.ChangeThisFrame;
                Check(lost == FrontRoomsInput.DeviceChange.InUseLost && FrontRoomsInput.DeviceInUse == FrontRoomsInput.Device.Keyboard
                    && FrontRoomsInput.LastChange == FrontRoomsInput.DeviceChange.PadDisconnected, "the pad in hand goes: " + lost + ", the keys again (" + FrontRoomsInput.DeviceInUse + ")");
            }
            else Skip("the pad in hand going away: the batch could not move a virtual pad (" + arrived + ", " + FrontRoomsInput.DeviceInUse + "); the combined test has it");
        }
        catch (Exception e) { Skip("the pad in hand going away: " + e.GetType().Name + " " + e.Message); }
        finally { if (!gone) InputSystem.RemoveDevice(pad); }
        FrontRoomsInput.PlayStationPadOverride = false;
        FrontRoomsInput.Shutdown();
    }

    // ---------------------------------------------------------------- the maps' states (option B, Red 12-20)

    // spec_b.txt 6.1, on both maps built off screen (no sheet, no Play): a fixed action is never a stop for Step or the pointer
    // and never the first choice, and opening starts on the first action a player can change; the drawing's Bounds, which the
    // hosts centre the map on every frame, read the same place in Idle, Listening and Asking for every action; asking frames the
    // owner and asks under the socket, and no key turns yellow meanwhile; no countdown ever ends a capture. The CONTROLLER page
    // listens only with a pad: a virtual one is added for it (removed after), or its checks are skipped.
    static void KeyMapStates()
    {
        FrontRoomsInput.ResetAllBinds();
        FrontRoomsInput.ResetAllPadBinds();
        var holder = new GameObject("KeyBindingTests maps", typeof(RectTransform));
        holder.AddComponent<Canvas>();
        var parent = (RectTransform)holder.transform;
        var bayon = Resources.Load<Font>("Fonts/Bayon-Regular");
        var plex = Resources.Load<Font>("Fonts/IBMPlexMono-Regular");
        var paper = new Color(.957f, .945f, .91f, 1f);
        var ink = new Color(.055f, .055f, .051f, 1f);
        var accent = new Color(.957f, .875f, .231f, 1f);
        clock = 100f;
        FrontRoomsTouchMotion.EditorClock = () => clock;
        // The desktop sheet's dim round a listening map draws only with a CanvasRenderer of its own (12-24: Unity's first captures had none).
        var dimType = typeof(FrontRoomsKeyMapView).Assembly.GetType("FrontRoomsDesktopSettingsView")?.GetNestedType("SheetDim", BindingFlags.NonPublic);
        if (dimType == null) Skip("the sheet's dim: no FrontRoomsDesktopSettingsView.SheetDim here");
        else
        {
            var layer = new GameObject("sheet dim", typeof(RectTransform));
            layer.AddComponent(dimType);
            Check(layer.GetComponents<CanvasRenderer>().Length == 1, "the sheet's dim brings its CanvasRenderer");
            UnityEngine.Object.DestroyImmediate(layer);
        }
        Gamepad pad = null;
        try
        {
            var keys = FrontRoomsKeyMapView.Create(parent, bayon, plex, paper, ink, accent);
            keys.SetActive(true);
            keys.SetScale(1.45f);
            keys.PlayOpen();
            Stops(keys, "KEYBOARD & MOUSE", "MOVE");
            Still(keys, "KEYBOARD & MOUSE");
            StillAfter(keys, "KEYBOARD & MOUSE", "PHONE", Bind.Phone, "<Keyboard>/backspace", false);
            StillAfter(keys, "KEYBOARD & MOUSE", "USE", Bind.Use, "<Keyboard>/leftCtrl", true);
            // USE's note, the page's longest, into PHONE's place at the left edge: the labels' extent changes, the drawing stays.
            StillAfter(keys, "KEYBOARD & MOUSE", "PHONE", Bind.Phone, "<Keyboard>/e", true);
            Restored(keys, "KEYBOARD & MOUSE");
            Asking(keys, "KEYBOARD & MOUSE", "USE", Bind.Restart, "<Keyboard>/r", "R IS END RUN'S", "SWAP WITH END RUN?", "END RUN");
            Answers(keys, "KEYBOARD & MOUSE", "USE", Bind.Restart, "<Keyboard>/r", Bind.Use);
            NoCountdown(keys);
            keys.SetActive(false);
            pad = InputSystem.AddDevice<Gamepad>("KeyBindingTests map pad");
            pad.MakeCurrent();
            var map = FrontRoomsKeyMapView.CreatePad(parent, bayon, plex, paper, ink, accent);
            map.SetActive(true);
            map.SetScale(1.45f);
            map.PlayOpen();
            Stops(map, "CONTROLLER", "USE");
            SprintOnTheStick(map);
            if (Gamepad.current == null) Skip("CONTROLLER's states: the batch has no current pad to listen with");
            else
            {
                Still(map, "CONTROLLER");
                StillAfter(map, "CONTROLLER", "USE", Bind.PadUse, "<Gamepad>/leftStickPress", true);
                StillAfter(map, "CONTROLLER", "PHONE", Bind.PadPhone, "<Gamepad>/select", false);
                Asking(map, "CONTROLLER", "USE", Bind.PadBack, "<Gamepad>/buttonEast", "B IS BACK'S", "SWAP WITH BACK?", "BACK");
                Answers(map, "CONTROLLER", "USE", Bind.PadBack, "<Gamepad>/buttonEast", Bind.PadUse);
                ChangeShown(map);
                Seen(map);
                Restored(map, "CONTROLLER");
                var place = HostPlace(map.Bounds);
                Check(Mathf.Abs(place.x + 588f * map.Scale - 888f) <= 1f, "CONTROLLER: the pad stands in the page's middle (" + (place.x + 588f * map.Scale).ToString("0.0") + " of 1776)");
                // Touch holds no Bounds: the labels at rest alone keep the drawing still from state to state.
                var small = FrontRoomsKeyMapView.CreatePad(parent, bayon, plex, paper, ink, accent, 17f / 22f);
                small.SetActive(true);
                small.SetScale(.69f);
                small.PlayOpen();
                Still(small, "CONTROLLER on touch");
                small.SetActive(false);
                FreeLine(map);
            }
            map.SetActive(false);
            Pages(parent, bayon, plex, paper, ink, accent);
        }
        catch (Exception e)
        {
            Check(false, "the maps' states: no exception (" + e.GetType().Name + " " + e.Message + ")");
        }
        finally
        {
            FrontRoomsTouchMotion.EditorClock = null;
            FrontRoomsInput.SuspendGameplay = false;
            if (pad != null) InputSystem.RemoveDevice(pad);
            UnityEngine.Object.DestroyImmediate(holder);
            FrontRoomsInput.ResetAllBinds();
            FrontRoomsInput.ResetAllPadBinds();
        }
    }

    // The test's own clock for the maps (FrontRoomsTouchMotion.EditorClock): moved by hand, so a countdown, were there one,
    // would run out.
    static float clock;

    // Fixed actions are skipped: the first choice is the page's first action a player can change; Step both ways from there
    // stops on every such action and on no fixed one; a fixed label chooses nothing (ActionAt, FocusAt, Choose); opening the page
    // again starts on the first.
    static void Stops(FrontRoomsKeyMapView map, string page, string first)
    {
        var callouts = (IList)Get(map, "callouts");
        Check(Act(callouts[map.Focus]) == first && !Fixed(callouts[map.Focus]), page + ": the first choice is " + first + " (" + Act(callouts[map.Focus]) + ")");
        var seen = new HashSet<int> { map.Focus };
        var fixedStops = "";
        for (var dir = -1; dir <= 1; dir += 2)
            for (var n = 0; n < callouts.Count + 2; n++)
            {
                var was = map.Focus;
                map.Step(dir);
                if (map.Focus == was) break;
                seen.Add(map.Focus);
                if (Fixed(callouts[map.Focus])) fixedStops += Act(callouts[map.Focus]) + " ";
            }
        var changeable = 0;
        string aFixed = null;
        foreach (var c in callouts) if (!Fixed(c)) changeable++; else if (aFixed == null) aFixed = Act(c);
        Check(fixedStops.Length == 0 && seen.Count == changeable, page + ": Step stops on all " + changeable + " actions a player can change and on no fixed one ("
            + seen.Count + (fixedStops.Length > 0 ? "; stopped on " + fixedStops : "") + ")");
        var stays = true;
        foreach (var c in callouts)
        {
            if (!Fixed(c)) continue;
            var hit = (Rect)Get(c, "Hit");
            var before = map.Focus;
            if (map.ActionAt(hit.center) != -1 || map.FocusAt(hit.center) || map.Focus != before) stays = false;
        }
        var chose = aFixed != null && map.Choose(aFixed) && Fixed(callouts[map.Focus]);
        Check(stays && !chose, page + ": a fixed action's label chooses nothing (ActionAt -1; FocusAt and Choose(" + aFixed + ") keep the choice)");
        map.Step(1);
        map.PlayOpen();
        Check(Act(callouts[map.Focus]) == first, page + ": opening the page again starts on " + first + " (" + Act(callouts[map.Focus]) + ")");
    }

    // The drawing holds still (spec 1.2): for every action a player can change, the hosts' placement from Bounds (the desktop
    // sheet's AnimateFold: centred across 1776 px, 8 px under the row) is the same in Idle, Listening and Asking.
    static void Still(FrontRoomsKeyMapView map, string page)
    {
        var callouts = (IList)Get(map, "callouts");
        var moved = "";
        var tried = 0;
        for (var i = 0; i < callouts.Count; i++)
        {
            if (Fixed(callouts[i])) continue;
            Call(map, "SetFocus", i, true);
            var idle = HostPlace(map.Bounds);
            if (!map.BeginCapture()) { moved += Act(callouts[i]) + " (did not listen)  "; continue; }
            var listening = HostPlace(map.Bounds);
            var owner = OtherBind(callouts, i);
            Ask(map, owner, FrontRoomsInput.PathOf(owner));
            var asking = HostPlace(map.Bounds);
            map.CancelCapture();
            tried++;
            if (idle != listening || idle != asking) moved += Act(callouts[i]) + " " + idle + " / " + listening + " / " + asking + "  ";
        }
        Check(tried > 0 && moved.Length == 0, page + ": the drawing holds still between Idle, Listening and Asking (" + tried + " actions)" + (moved.Length > 0 ? ": " + moved : ""));
    }

    static Vector2 HostPlace(Rect b) => new Vector2(Mathf.Round(Mathf.Max(0f, (1776f - b.width) * .5f) - b.x), Mathf.Round(8f - b.y));

    // A change, too, leaves the drawing where it is: a longer key's name, or a swap that sends the longer label to the other column
    // (12-24: the pad jumped 31 px as USE and SPRINT traded places). The desktop sheet's place, before and after the commit.
    static void StillAfter(FrontRoomsKeyMapView map, string page, string action, Bind bind, string path, bool swap)
    {
        map.Choose(action);
        var before = HostPlace(map.Bounds);
        if (!map.BeginCapture()) { Check(false, page + ": " + action + " listens"); return; }
        Set(map, "askPath", path);
        if (swap)
        {
            var owner = bind;
            foreach (var other in FrontRoomsInput.IsPad(bind) ? FrontRoomsInput.PadBinds : FrontRoomsInput.Binds)
                if (other != bind && Eq(FrontRoomsInput.PathOf(other), path)) owner = other;
            Ask(map, owner, path);
        }
        Call(map, "Commit", swap);
        var after = HostPlace(map.Bounds);
        var took = Eq(FrontRoomsInput.PathOf(bind), path);
        map.ResetAll();
        Check(took && before == after, page + ": " + action + " on " + path + (swap ? ", swapped," : "") + " leaves the drawing where it was (" + before + " / " + after + ")");
    }

    // However a capture ends the game hears its keys again: a commit, a cancel, the page folding or going away under it.
    static void Restored(FrontRoomsKeyMapView map, string page)
    {
        var held = "";
        var path = map.IsPad ? "<Gamepad>/buttonWest" : "<Keyboard>/f";
        for (var end = 0; end < 4; end++)
        {
            map.SetActive(true);
            map.PlayOpen();
            map.Choose("USE");
            map.BeginCapture();
            if (!FrontRoomsInput.SuspendGameplay) held += "not held while it listens  ";
            if (end == 0) { Set(map, "askPath", path); Call(map, "Commit", false); }
            else if (end == 1) map.CancelCapture();
            else if (end == 2) map.PlayClose();
            else map.SetActive(false);
            if (FrontRoomsInput.SuspendGameplay || map.State != FrontRoomsKeyMapView.CaptureState.Idle) held += "end " + end + "  ";
            FrontRoomsInput.SuspendGameplay = false;
        }
        map.SetActive(true);
        map.PlayOpen();
        map.ResetAll();
        Check(held.Length == 0, page + ": a commit, a cancel, a fold and a close all give the game its input back" + (held.Length > 0 ? " (" + held + ")" : ""));
    }

    // SPRINT is the left stick's click (Red 12-20): its own label, on the stick with MOVE's; its note says how the click runs, and
    // with SPRINT on a button HOLD or TOGGLE again; the stick's drawing chooses it (MOVE, its tilt, is fixed); its glyph is a
    // round cap, never a shoulder's pill.
    static void SprintOnTheStick(FrontRoomsKeyMapView map)
    {
        object sprint = null, move = null;
        foreach (var c in (IList)Get(map, "callouts")) { if (Act(c) == "SPRINT") sprint = c; if (Act(c) == "MOVE") move = c; }
        var note = ((Text)Get(sprint, "NoteText")).text;
        var apart = ((Rect)Get(move, "Hit")).yMin - ((Rect)Get(sprint, "Hit")).yMax;
        var leaders = ((IList)Get(sprint, "SegRects")).Count == 1 && ((IList)Get(move, "SegRects")).Count == 1;
        Check(note == "CLICK \u00B7 RUNS TILL YOU EASE OFF" && leaders && apart > 0f,
            "CONTROLLER: SPRINT's note is the click's (" + note + "), its label over MOVE's, " + apart.ToString("0.0") + " units clear, each on one straight leader");
        map.Choose("USE");
        var stick = map.ActionAt(new Vector2(473.5f, 307.5f));
        Check(stick >= 0 && Act(((IList)Get(map, "callouts"))[stick]) == "SPRINT", "CONTROLLER: the left stick's drawing chooses SPRINT");
        var glyph = typeof(FrontRoomsKeyMapView).GetMethod("GlyphWidth", Members);
        var press = (float)glyph.Invoke(map, new object[] { "<Gamepad>/leftStickPress", 22f, false });
        var shoulder = (float)glyph.Invoke(map, new object[] { "<Gamepad>/leftShoulder", 22f, false });
        Check(Mathf.Approximately(press, 22f) && shoulder > 22f, "CONTROLLER: a stick's press is a round cap (" + press + "), a shoulder a pill (" + shoulder + ")");
        FrontRoomsInput.Assign(Bind.PadSprint, "<Gamepad>/leftShoulder");
        map.Refresh();
        note = ((Text)Get(sprint, "NoteText")).text;
        Check(note == FrontRoomsKeyMapView.SprintNote && note.IndexOf("CLICK", StringComparison.Ordinal) < 0, "CONTROLLER: SPRINT on LB reads HOLD or TOGGLE again (" + note + ")");
        map.ResetAll();
    }

    // The answers drawn under the socket are what a click or a tap gets (12-24: any click used to swap, CANCEL's too): CANCEL and
    // the CANCEL line cancel, SWAP swaps, anywhere else nothing; and the host sees the map busy to the end of that frame.
    static void Answers(FrontRoomsKeyMapView map, string page, string action, Bind owner, string pressed, Bind mine)
    {
        var was = FrontRoomsInput.PathOf(mine);
        map.Choose(action);
        map.BeginCapture();
        var beside = !map.PointerAnswer(new Vector2(-50f, -50f)) && map.State == FrontRoomsKeyMapView.CaptureState.Listening;
        var line = map.PointerAnswer(Middle(map, "cancelAt")) && map.State == FrontRoomsKeyMapView.CaptureState.Idle && map.Capturing;
        map.BeginCapture();
        Ask(map, owner, pressed);
        var nothing = !map.PointerAnswer(new Vector2(-50f, -50f)) && map.State == FrontRoomsKeyMapView.CaptureState.Asking;
        // The question's box beside its answers takes the click and does nothing with it.
        var asked = (Rect)Get(map, "questionAt");
        nothing &= map.PointerAnswer(new Vector2(asked.x + 4f, asked.y + 4f) / map.Scale) && map.State == FrontRoomsKeyMapView.CaptureState.Asking;
        var cancel = map.PointerAnswer(Middle(map, "cancelAt")) && map.State == FrontRoomsKeyMapView.CaptureState.Idle && Eq(FrontRoomsInput.PathOf(mine), was);
        map.BeginCapture();
        Ask(map, owner, pressed);
        var swap = map.PointerAnswer(Middle(map, "swapAt")) && Eq(FrontRoomsInput.PathOf(mine), pressed) && Eq(FrontRoomsInput.PathOf(owner), was);
        map.CancelCapture();
        map.ResetAll();
        Check(beside && line && nothing && cancel && swap, page + ": a click on SWAP swaps, on CANCEL or its line cancels, elsewhere does nothing ("
            + beside + ", " + line + ", " + nothing + ", " + cancel + ", " + swap + ")");
    }

    static Vector2 Middle(FrontRoomsKeyMapView map, string rect) => ((Rect)Get(map, rect)).center / map.Scale;

    // A change's [old] -> [new] (spec 4.2) stands for 2 s, gives way to a flash, and goes with a reset of what it says.
    static void ChangeShown(FrontRoomsKeyMapView map)
    {
        map.Choose("USE");
        map.BeginCapture();
        Set(map, "askPath", "<Gamepad>/buttonWest");
        Call(map, "Commit", false);
        var callouts = (IList)Get(map, "callouts");
        var use = callouts[map.Focus];
        var showing = typeof(FrontRoomsKeyMapView).GetMethod("ChangeShowing", Members);
        var shown = (bool)showing.Invoke(map, new[] { use });
        Call(map, "Flash", "A FLASH");
        var flashes = !(bool)showing.Invoke(map, new[] { use }) && map.ChosenNote == "A FLASH";
        clock += 1.5f;
        map.Animate();
        var back = (bool)showing.Invoke(map, new[] { use });
        map.ResetChosen();
        var gone = !(bool)showing.Invoke(map, new[] { use });
        map.ResetAll();
        Check(shown && flashes && back && gone, "CONTROLLER: a change shows, a flash speaks first, a reset ends it (" + shown + ", " + flashes + ", " + back + ", " + gone + ")");
    }

    // What a state shows besides its frames: the hint on the cursor's bar (1.4); while SPRINT listens the dim (2.5), and MOVE, whose words
    // its line stands on, gone whole; after a swap both labels' changes (4.2), which end with the next capture; and a change whose control
    // the action no longer has, as after the touch sheet's DEFAULTS, which sets the bindings itself.
    static void Seen(FrontRoomsKeyMapView map)
    {
        var callouts = (IList)Get(map, "callouts");
        object Of(string action) { foreach (var c in callouts) if (Act(c) == action) return c; return null; }
        var showing = typeof(FrontRoomsKeyMapView).GetMethod("ChangeShowing", Members);
        bool Shows(string action) => (bool)showing.Invoke(map, new[] { Of(action) });
        map.Choose("SPRINT");
        clock += 1f;
        map.Animate();
        var hinted = false;
        foreach (var h in (IList)Get(map, "hints"))
            hinted |= ReferenceEquals(Get(h, "Of"), Of("SPRINT")) && ((Text)Get(h, "Word")).enabled && ((Text)Get(h, "Word")).color.a > .9f;
        map.BeginCapture();
        clock += 1f;
        map.Animate();
        var dims = ((Image)Get(map, "dim")).color.a > .8f;
        var whole = ((FrontRoomsTouchMotion.Value)Get(Of("MOVE"), "Covered")).Current > .99f;
        map.CancelCapture();
        Check(hinted && dims && whole, "CONTROLLER: the cursor's bar says what A does, listening dims the map and takes a label its line stands on away whole ("
            + hinted + ", " + dims + ", " + whole + ")");
        map.Choose("USE");
        map.BeginCapture();
        Ask(map, Bind.PadBack, "<Gamepad>/buttonEast");
        Call(map, "Commit", true);
        var both = Shows("USE") && Shows("BACK");
        map.BeginCapture();
        map.CancelCapture();
        var ended = !Shows("USE") && !Shows("BACK");
        map.ResetAll();
        map.BeginCapture();
        Set(map, "askPath", "<Gamepad>/buttonWest");
        Call(map, "Commit", false);
        FrontRoomsInput.ResetAllPadBinds();
        map.Refresh(true);
        var stale = Shows("USE");
        map.ResetAll();
        Check(both && ended && !stale, "CONTROLLER: a swap shows both labels' changes, the next capture ends them, and DEFAULTS leaves none (" + both + ", " + ended + ", " + !stale + ")");
    }

    // Every state of every action keeps inside the page and hides nothing it asks about, on the desktop's page widths (16:9, 16:10,
    // 4:3, 5:4 on the HUD's canvas, less the margins) and an iPad's, an iPhone Duo's and an iPhone's list, in every language: the
    // drawing is fitted to its labels at rest, so the bars a state makes wider have only the room beside them. Each map stands in its
    // clip as its host sets it, 8 px under the clip's top.
    static void Pages(RectTransform parent, Font bayon, Font plex, Color paper, Color ink, Color accent)
    {
        var language = FrontRoomsLanguage.Current;
        // The notes the running game shows (its doors are body doors): QUIET STEPS, wider than UNHEARD.
        var doors = typeof(FrontRooms3DGame).GetProperty("BodyDoorsActive").GetSetMethod(true);
        var bodyDoors = FrontRooms3DGame.BodyDoorsActive;
        doors.Invoke(null, new object[] { true });
        try
        {
            var wide = new[] { 1776f, 1677f, 1519f, 1466f };
            var high = new[] { 1080f, 1138f, 1247f, 1288f };
            for (var pad = 0; pad < 2; pad++)
            {
                if (pad == 1 && Gamepad.current == null) { Skip("CONTROLLER's pages: no current pad"); break; }
                var page = pad == 1 ? "CONTROLLER" : "KEYBOARD & MOUSE";
                for (var size = 0; size < wide.Length; size++)
                {
                    var clip = Clip(parent, wide[size] + 24f);
                    var map = pad == 1 ? FrontRoomsKeyMapView.CreatePad(clip, bayon, plex, paper, ink, accent) : FrontRoomsKeyMapView.Create(clip, bayon, plex, paper, ink, accent);
                    map.SetActive(true);
                    var wrong = new List<string>();
                    var tried = 0;
                    foreach (var lang in FrontRoomsLanguage.All)
                    {
                        // Every language on the common page; English on the others.
                        if (size > 0 && lang != FrontRoomsLanguage.All[0]) continue;
                        FrontRoomsLanguage.PreviewForTest(lang);
                        map.Refresh(true);
                        // The list under its row, as the desktop sheet fits the map (FitMap).
                        var room = high[size] - 256f - 96f - FrontRoomsSettingsMenu.Desktop.Row - 16f;
                        var k = Mathf.Min(1.45f, room / map.UnitsTall);
                        map.SetScale(k);
                        for (var pass = 0; pass < 4; pass++)
                        {
                            var fit = Mathf.Min(room / map.Bounds.height, wide[size] / map.Bounds.width);
                            if (fit >= .995f) break;
                            k *= Mathf.Min(1f, fit);
                            map.SetScale(k);
                        }
                        var b = map.Bounds;
                        clip.sizeDelta = new Vector2(wide[size] + 24f, Mathf.Ceil(b.height + 16f));
                        map.PlaceAt(Mathf.Round(Mathf.Max(0f, (wide[size] - b.width) * .5f) - b.x), Mathf.Round(8f - b.y));
                        tried += States(map, lang.Code + " ", clip, wrong);
                        // A key it refuses is answered in the socket's note (2.2), on the narrowest page too.
                        map.Choose("PHONE");
                        map.BeginCapture();
                        Call(map, "Flash", "LEFT CLICK IS ZOOM'S");
                        var note = (Text)Get(Get(map, "socket"), "Note");
                        if (!note.enabled || note.text != "LEFT CLICK IS ZOOM'S") wrong.Add(lang.Code + " PHONE listening: the answer to a refused key is not drawn");
                        map.CancelCapture();
                    }
                    Check(tried > 0 && wrong.Count == 0, page + " on a page " + wide[size] + " wide: " + tried + " states stand inside it and hide no control, arrow or frame they ask about" + Report(wrong));
                    UnityEngine.Object.DestroyImmediate(clip.gameObject);
                }
            }
            if (Gamepad.current == null) return;
            // The touch sheet's CONTROLLER (FitPadMap): the largest scale at which the labels at rest fit the list; its clip shows 16 pt
            // past it on both sides. The controller is no smaller than with SPRINT on LB (.65 and .39 of the drawing in English). An
            // iPhone's fits the height too, its labels with no note and the chosen one's in a caption under the drawing (20 pt): with
            // a pad connected (195 pt), and with one in hand, when the prompt band takes the foot (151 pt: it stands at its least, .3).
            var lists = new[] { 694f, 547f, 694f, 694f };
            var talls = new[] { 4000f, 4000f, 195f, 151f };
            var least = new[] { .63f, .37f, .34f, .3f };
            for (var i = 0; i < lists.Length; i++)
            {
                var notes = talls[i] > 1000f;
                // The phone's list ends over the prompt band, and the row runs on under it: what shows is the list's mask.
                var list = Clip(parent, lists[i] + 32f);
                if (!notes) list.sizeDelta = new Vector2(lists[i] + 32f, talls[i] + 36f);
                var clip = Clip(list, lists[i] + 32f);
                var map = FrontRoomsKeyMapView.CreatePad(clip, bayon, plex, paper, ink, accent, 17f / 22f);
                map.ShowNotes = notes;
                map.SetActive(true);
                var wrong = new List<string>();
                var tried = 0;
                var english = 0f;
                foreach (var lang in FrontRoomsLanguage.All)
                {
                    FrontRoomsLanguage.PreviewForTest(lang);
                    map.Refresh(true);
                    float low = .3f, over = 1.45f;
                    for (var n = 0; n < 12; n++)
                    {
                        var mid = (low + over) * .5f;
                        map.SetScale(mid);
                        if (map.Bounds.width <= lists[i] && map.Bounds.height <= talls[i]) low = mid; else over = mid;
                    }
                    map.SetScale(low);
                    if (lang == FrontRoomsLanguage.All[0]) english = low;
                    var b = map.Bounds;
                    clip.sizeDelta = new Vector2(lists[i] + 32f, notes ? Mathf.Ceil(b.height + 16f) : Mathf.Max(Mathf.Ceil(b.height + 36f), talls[i] + 36f));
                    map.PlaceAt(Mathf.Round(16f + (lists[i] - b.width) * .5f - b.x), Mathf.Round(8f - b.y));
                    tried += States(map, lang.Code + " ", notes ? clip : list, wrong);
                }
                Check(tried > 0 && wrong.Count == 0 && english >= least[i], "CONTROLLER in a touch list " + lists[i] + " pt wide" + (notes ? "" : ", " + talls[i] + " tall, no notes")
                    + ": drawn at " + english.ToString("0.000") + " in English, " + tried + " states inside it, nothing asked about hidden" + Report(wrong));
                UnityEngine.Object.DestroyImmediate(list.gameObject);
            }
        }
        finally
        {
            doors.Invoke(null, new object[] { bodyDoors });
            FrontRoomsLanguage.PreviewForTest(language);
        }
    }

    // A host's clip: a masked rect w wide, its children placed from its top-left corner.
    static RectTransform Clip(RectTransform parent, float w)
    {
        var rt = new GameObject("clip", typeof(RectTransform)).GetComponent<RectTransform>();
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = rt.pivot = new Vector2(0f, 1f);
        rt.sizeDelta = new Vector2(w, 4000f);
        rt.gameObject.AddComponent<RectMask2D>();
        return rt;
    }

    // Every action a player can change, resting, listening and asking about every other target of its page; what leaves the page (what
    // the clip shows of the map) or covers what it asks about goes to wrong. Returns how many states it looked at.
    static int States(FrontRoomsKeyMapView map, string at, RectTransform clip, List<string> wrong)
    {
        var place = map.Root.anchoredPosition;
        var page = new Rect(-place.x, place.y, clip.sizeDelta.x, clip.sizeDelta.y);
        var tried = 0;
        var callouts = (IList)Get(map, "callouts");
        for (var i = 0; i < callouts.Count; i++)
        {
            var c = callouts[i];
            if (Fixed(c)) continue;
            Call(map, "SetFocus", i, true);
            tried++;
            Inside((Rect)Get(c, "Shown"), at + Act(c), page, wrong);
            // The bar at rest fits (but for a list too narrow at the least scale), so the cursor does not move a label's words.
            if (map.Scale > .301f && Mathf.Abs((float)Get(c, "Slide")) > 4f) wrong.Add(at + Act(c) + ": the cursor moves its words " + ((float)Get(c, "Slide")).ToString("0") + " px");
            if (!map.BeginCapture()) { wrong.Add(at + Act(c) + " did not listen"); continue; }
            tried++;
            var mine = (Bind[])Get(c, "Binds");
            var key = FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(mine[0]));
            Inside((Rect)Get(c, "Shown"), at + Act(c) + " listening", page, wrong);
            Inside(Placed((Image)Get(map, "cancelBack")), at + Act(c) + " CANCEL line", page, wrong);
            Clear((Rect)Get(c, "Shown"), (Rect)Get(Get(map, "nowLift"), "Around"), at + Act(c) + " listening: the socket over " + key, wrong);
            Clear(Placed((Image)Get(map, "cancelBack")), (Rect)Get(Get(map, "nowLift"), "Around"), at + Act(c) + " listening: the CANCEL line over " + key, wrong);
            foreach (var o in callouts)
            {
                if (o == c || Fixed(o)) continue;
                var owner = ((Bind[])Get(o, "Binds"))[0];
                Ask(map, owner, FrontRoomsInput.PathOf(owner));
                tried++;
                var name = at + Act(c) + " asks " + Act(o);
                var box = Placed((Image)Get(map, "askFill"));
                var pressed = FrontRoomsInput.KeyName(FrontRoomsInput.PathOf(owner));
                var now = (Rect)Get(Get(map, "nowLift"), "Around");
                var press = (Rect)Get(Get(map, "pressedLift"), "Around");
                var arrow = (List<Rect>)Get(map, "swapParts");
                if (arrow.Count == 0) wrong.Add(name + " draws no arrow");
                Inside((Rect)Get(c, "Shown"), name, page, wrong);
                Inside((Rect)Get(o, "Shown"), name + " (owner)", page, wrong);
                Inside(box, name + " (question)", page, wrong);
                Clear(box, (Rect)Get(c, "Shown"), name + ": the question over the socket", wrong);
                Clear(box, (Rect)Get(o, "Shown"), name + ": the question over the owner", wrong);
                Clear((Rect)Get(c, "Shown"), (Rect)Get(o, "Shown"), name + ": the socket over the owner", wrong);
                Clear(box, now, name + ": the question over " + key, wrong);
                Clear(box, press, name + ": the question over " + pressed, wrong);
                foreach (var part in arrow) Clear(box, part, name + ": the question over the arrow", wrong);
                foreach (var frame in new[] { c, o })
                {
                    var who = name + (frame == c ? ": the socket over " : ": the owner's frame over ");
                    Clear((Rect)Get(frame, "Shown"), now, who + key, wrong);
                    Clear((Rect)Get(frame, "Shown"), press, who + pressed, wrong);
                    foreach (var part in arrow) Clear((Rect)Get(frame, "Shown"), part, who + "the arrow", wrong);
                }
            }
            map.CancelCapture();
        }
        return tried;
    }

    static Rect Placed(Image i)
    {
        var rt = i.rectTransform;
        return new Rect(rt.anchoredPosition.x, -rt.anchoredPosition.y, rt.sizeDelta.x, rt.sizeDelta.y);
    }

    static void Inside(Rect r, string what, Rect page, List<string> wrong)
    {
        if (r.xMin < page.xMin - .51f || r.xMax > page.xMax + .51f || r.yMin < page.yMin - .51f || r.yMax > page.yMax + .51f)
            wrong.Add(what + " leaves the page (" + r.xMin.ToString("0") + " to " + r.xMax.ToString("0") + ", " + r.yMin.ToString("0") + " to " + r.yMax.ToString("0")
                + " of " + page.xMin.ToString("0") + " to " + page.xMax.ToString("0") + ", " + page.yMin.ToString("0") + " to " + page.yMax.ToString("0") + ")");
    }

    static void Clear(Rect a, Rect b, string what, List<string> wrong)
    {
        var w = Mathf.Min(a.xMax, b.xMax) - Mathf.Max(a.xMin, b.xMin);
        var h = Mathf.Min(a.yMax, b.yMax) - Mathf.Max(a.yMin, b.yMin);
        if (w > .5f && h > .5f) wrong.Add(what + " (" + w.ToString("0") + " x " + h.ToString("0") + ")");
    }

    // Asking (spec 3.1-3.3): the socket says whose control it is, the owner's own label is framed, the question box asks under
    // the socket, and while it asks no key or button is yellow (the chosen one refilled yellow before).
    static void Asking(FrontRoomsKeyMapView map, string page, string action, Bind owner, string pressed, string note, string question, string framed)
    {
        Check(map.Choose(action), page + ": " + action + " can be chosen");
        if (!map.BeginCapture()) { Check(false, page + ": " + action + " listens"); return; }
        Ask(map, owner, pressed);
        var asked = Get(map, "AskedOwner");
        var socket = Get(map, "socket");
        var frame = Get(map, "ownerFrame");
        var socketNote = ((Text)Get(socket, "Note")).text;
        var frameTitle = ((Text)Get(frame, "Title")).text;
        var box = (Text)Get(map, "askTitle");
        var fill = (Image)Get(map, "askFill");
        var shown = (Rect)Get(asked, "Shown");
        var frameFill = ((Image)Get(frame, "Fill")).rectTransform;
        var framedAt = new Rect(frameFill.anchoredPosition.x, -frameFill.anchoredPosition.y, frameFill.sizeDelta.x, frameFill.sizeDelta.y);
        Check(asked != null && Act(asked) == framed && frameTitle == framed && framedAt == shown,
            page + ": asking frames the owner, " + framed + " (" + (asked != null ? Act(asked) : "none") + ", " + frameTitle + ")");
        Check(socketNote == note && box.text == question && box.enabled && fill.enabled,
            page + ": the socket reads " + note + " and the box under it " + question + " (" + socketNote + " / " + box.text + ")");
        var yellow = 0;
        foreach (var v in (IList)Get(map, "keys")) if (((FrontRoomsTouchMotion.Value)Get(v, "Chosen")).Target > 0f) yellow++;
        foreach (var part in (IList)Get(map, "padParts")) if (((FrontRoomsTouchMotion.Value)Get(part, "Chosen")).Target > 0f) yellow++;
        Check(yellow == 0, page + ": no key or button turns yellow while it asks (" + yellow + ")");
        map.CancelCapture();
        Check(map.State == FrontRoomsKeyMapView.CaptureState.Idle && Get(map, "AskedOwner") == null, page + ": cancelling the question ends the capture");
    }

    // No countdown (spec 2.4): ten minutes of frames, listening and then asking, end nothing; only a press or a cancel does.
    static void NoCountdown(FrontRoomsKeyMapView map)
    {
        map.Choose("USE");
        map.BeginCapture();
        for (var i = 0; i < 6; i++) { clock += 100f; map.UpdateCapture(); map.Animate(); }
        var listening = map.State == FrontRoomsKeyMapView.CaptureState.Listening;
        Ask(map, Bind.Restart, "<Keyboard>/r");
        for (var i = 0; i < 6; i++) { clock += 100f; map.UpdateCapture(); map.Animate(); }
        var asking = map.State == FrontRoomsKeyMapView.CaptureState.Asking;
        map.CancelCapture();
        Check(listening && asking && map.State == FrontRoomsKeyMapView.CaptureState.Idle && !FrontRoomsInput.SuspendGameplay,
            "no countdown: ten minutes listening and ten asking end nothing; CANCEL ends it (" + listening + ", " + asking + ")");
    }

    // The FREE line under the socket (spec 2.4): the pad's controls no action holds, computed: X, LB, RB, the right stick's press,
    // the d-pad's left and right on the defaults (LB since 2026-12-20).
    static void FreeLine(FrontRoomsKeyMapView map)
    {
        map.Choose("USE");
        map.BeginCapture();
        var words = ((Text)Get(map, "freeWords")).text;
        map.CancelCapture();
        var expected = "FREE  X  LB  RB  " + FrontRoomsInput.KeyName("<Gamepad>/rightStickPress") + "  \u2190 \u2192";
        Check(words == expected, "CONTROLLER: listening, FREE names the free controls (" + words + ")");
    }

    // The asking state as a press of a taken control leaves it (askOwner, askPath, State; the capture harness sets the same).
    static void Ask(FrontRoomsKeyMapView map, Bind owner, string path)
    {
        Set(map, "askOwner", owner);
        Set(map, "askPath", path);
        Set(map, "message", null);
        typeof(FrontRoomsKeyMapView).GetProperty("State").GetSetMethod(true).Invoke(map, new object[] { FrontRoomsKeyMapView.CaptureState.Asking });
        map.Refresh();
    }

    // A bind of another action a player can change than callout i's (an owner for the asking state).
    static Bind OtherBind(IList callouts, int i)
    {
        for (var j = 0; j < callouts.Count; j++)
        {
            if (j == i || Fixed(callouts[j])) continue;
            return ((Bind[])Get(callouts[j], "Binds"))[0];
        }
        return Bind.Use;
    }

    const BindingFlags Members = BindingFlags.Instance | BindingFlags.NonPublic | BindingFlags.Public;

    static object Get(object owner, string name)
    {
        var t = owner.GetType();
        var f = t.GetField(name, Members);
        if (f != null) return f.GetValue(owner);
        var p = t.GetProperty(name, Members);
        if (p != null) return p.GetValue(owner, null);
        throw new MissingMemberException(t.Name, name);
    }

    static void Set(object owner, string name, object value)
    {
        var f = owner.GetType().GetField(name, Members);
        if (f == null) throw new MissingMemberException(owner.GetType().Name, name);
        f.SetValue(owner, value);
    }

    static void Call(object owner, string name, params object[] args)
    {
        var m = owner.GetType().GetMethod(name, Members);
        if (m == null) throw new MissingMemberException(owner.GetType().Name, name);
        m.Invoke(owner, args);
    }

    static string Act(object callout) => (string)Get(callout, "Action");

    static bool Fixed(object callout) => (bool)Get(callout, "IsFixed");

    // A key's name as the keyboard in use prints it ("<Keyboard>/" + its control name).
    static string Key(string control) => FrontRoomsInput.KeyName("<Keyboard>/" + control);

    // The rows of a { path, name } table that KeyName names otherwise, as "path -> name".
    static List<string> Misnamed(string[,] table)
    {
        var wrong = new List<string>();
        for (var i = 0; i < table.GetLength(0); i++)
        {
            var got = FrontRoomsInput.KeyName(table[i, 0]);
            if (got != table[i, 1]) wrong.Add(table[i, 0] + " -> " + got);
        }
        return wrong;
    }

    static string Report(List<string> wrong) => wrong.Count > 0 ? ": " + string.Join(", ", wrong.ToArray()) : "";

    static bool Reload(string saved)
    {
        PlayerPrefs.SetString(TestPrefKey, saved);
        FrontRoomsInput.Shutdown();
        FrontRoomsInput.BeginFrame();
        return true;
    }

    static bool Eq(string a, string b) => FrontRoomsInput.Normalise(a) == FrontRoomsInput.Normalise(b);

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
