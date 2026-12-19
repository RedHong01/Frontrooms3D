using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

/// <summary>
/// The player's gait, quietest to loudest after Still (Red, 2026-10-08: "跑步-声音最大，正常行进-中等声音，
/// 慢慢走-几乎没有声音"). The touch stick makes all three (TOUCH_CONTROLS.md §2); desktop has walk and run.
/// </summary>
public enum FrontRoomsGait { Still, Slow, Walk, Run }

// The handheld (iOS / Android) glue, kept in its own partial so the desktop
// HUD and gameplay stay readable. Everything here runs only while
// FrontRoomsHandheld.Active: desktop, WebGL and normal Editor Play Mode never
// build the touch layer (Documentation/TOUCH_CONTROLS.md).
public sealed partial class FrontRooms3DGame : IFrontRoomsTouchHost
{
    FrontRoomsTouchControls mobileTouch;
    FrontRoomsMobileBackBridge mobileBackBridge;
    bool mobileTouchEventsBound;
    float mobileLastGlassBeat;
    // C12: the sash pry's last beat (its progress), as mobileLastGlassBeat is the glass hold's.
    float mobileLastPryBeat;
    bool mobileWasWinded;
    Image mobilePromptGlyph;
    FrontRoomsMapWorld mobileHapticMap;
    FrontRoomsMapHunter mobileHapticRelay;
    HunterState mobileRelayState;
    // The broken door USE names (BROKEN), or null.
    Collider mobileBrokenAimed;
    // X2: this run's Relay has left Dormant (sticky), and this frame's creep counts (sampled after the body moved).
    bool mobileRelayEverReleased, mobileCreepCounts, mobileCreepFromSet;
    Vector3 mobileCreepFrom;

    // ------------------------------------------------------------- gaits

    /// <summary>
    /// A walk step's noise radius, on every platform since Red's 2026-10-30 parity ("三端保持一致": the desktop got the slow
    /// gait, SLOW on Shift, and its walk is heard like a phone's). With hearing ×1.4 that is 12.6 m of walking path at
    /// tier 1, so a shut door between you (+9 m) all but hides it. The run keeps the sprint's radius; the slow gait makes none.
    /// The phone hint SLOW · UNHEARD (X2, signed by 叙事设计) depends on the slow gait staying silent: if the creep ever
    /// gets a noise radius, the string must be reworded.
    /// </summary>
    const float WalkNoiseRadius = 9f;

    /// <summary>The player's gait this frame, for the sound layer's footsteps (AUDIO_CONTRACT), the same on every platform.</summary>
    public static FrontRoomsGait PlayerGait { get; private set; }

#if UNITY_EDITOR
    /// <summary>Each walk noise (its radius), for the touch playtest.</summary>
    internal static event System.Action<float> WalkNoiseEmitted;
#endif

    /// <summary>
    /// The gait from the sprint rule and the move's size, on every platform (Red, 2026-10-30). The player's move arrives at
    /// one size per gait (slow 0.45, walk 1: the touch stick's own, GaitMove's for keys and pads), so a move under 0.7 is
    /// the slow creep. The editor bots' steer is not sized, so a small steer of theirs creeps too.
    /// </summary>
    static FrontRoomsGait GaitOf(bool sprinting, float wishSqrMagnitude)
    {
        if (wishSqrMagnitude <= .01f) return FrontRoomsGait.Still;
        if (sprinting) return FrontRoomsGait.Run;
        return wishSqrMagnitude < .49f ? FrontRoomsGait.Slow : FrontRoomsGait.Walk;
    }

    /// <summary>A walk footstep reaches the Relay's ears, on every platform since 2026-10-30; the slow gait is silent everywhere.</summary>
    void WalkStepNoise()
    {
        if (PlayerGait != FrontRoomsGait.Walk || relay == null || playerRoot == null) return;
#if UNITY_EDITOR
        // Through the bots' wrapper, like door, glass and sprint, so a baseline run can name the hunt it starts
        // (关卡设计调研, 2026-10-08). Outside a baseline it is relay.Noise.
        AutopilotNoise(AutoCauseOther, playerRoot.position, WalkNoiseRadius);
        WalkNoiseEmitted?.Invoke(WalkNoiseRadius);
#else
        relay.Noise(playerRoot.position, WalkNoiseRadius);
#endif
    }

    /// <summary>
    /// The prompt line under the dot. On a handheld played by touch the key drops out ("E · OPEN DOOR"
    /// becomes "OPEN DOOR", "HOLD E" becomes "HOLD") and a glyph of the USE button
    /// stands in front of it (Figma Touch / Prompt). A keyboard names its keys as bound; a pad in use names
    /// its buttons as bound, on every platform since 2026-10-31 (<see cref="PadPrompt"/>).
    /// </summary>
    string DisplayPrompt(string text)
    {
        if (string.IsNullOrEmpty(text)) return text;
        // A pad in use names its own buttons as the player bound them on CONTROLS / CONTROLLER: on a handheld while this
        // scene's touch layer is in pad mode (Red 2026-10-29), and since 2026-10-31 on Mac, Windows and WebGL
        // (FrontRoomsInput.PadInUse: the last device used).
        var mode = mobileTouch != null ? mobileTouch.Mode : FrontRoomsTouchControls.InputMode.Touch;
        if (FrontRoomsHandheld.Active ? mode == FrontRoomsTouchControls.InputMode.Gamepad : FrontRoomsInput.PadInUse) return PadPrompt(text);
        // Desktop: the USE key as the player bound it (CONTROLS / KEYBOARD & MOUSE): "E  ·  OPEN DOOR" → "F  ·  OPEN DOOR".
        if (!FrontRoomsHandheld.Active) return LeadWords(FrontRoomsInput.WithKeyNames(PromptWords(text)));
        // A keyboard on a phone or an iPad names its key as bound (E unless remapped); touch drops it (USE and the stick carry it).
        if (mode == FrontRoomsTouchControls.InputMode.Keyboard) return LeadWords(FrontRoomsInput.WithKeyNames(PromptWords(text)));
        var words = PromptWords(text);
        // H16: ordinal prefix tests (the culture-aware default compares through the current culture each call).
        if (words.StartsWith("E  ·  ", System.StringComparison.Ordinal)) return words.Substring(6);
        if (words.StartsWith("HOLD E  ·  ", System.StringComparison.Ordinal)) return FrontRoomsLanguage.T("HOLD") + "  ·  " + words.Substring(11);
        if (words.StartsWith("TAP E  ·  ", System.StringComparison.Ordinal)) return FrontRoomsLanguage.T("TAP") + "  ·  " + words.Substring(10);
        return words;
    }

    /// <summary>A prompt with a pad's buttons (Red 2026-10-29; the desktop since 2026-10-31): a close-up's BACK is the step back
    /// as bound (B), its CLOSER the zoom (RT), its TURN the right stick; USE as bound, HOLD and TAP through the tables.</summary>
    static string PadPrompt(string text)
    {
        if (IsHint(text, FrontRoomsInspectCatalog.HintBack)) return FrontRoomsInput.ControlName(FrontRoomsInput.Bind.PadBack) + "  ·  " + FrontRoomsLanguage.T("BACK");
        if (IsHint(text, FrontRoomsInspectCatalog.HintCloserTouch) || IsHint(text, FrontRoomsInspectCatalog.HintCloser)) return FrontRoomsInput.ControlName(FrontRoomsInput.Bind.PadZoom) + "  ·  " + FrontRoomsLanguage.T("CLOSER");
        if (IsHint(text, FrontRoomsInspectCatalog.HintTurnTouch) || IsHint(text, FrontRoomsInspectCatalog.HintTurn)) return FrontRoomsLanguage.T("RIGHT STICK  ·  TURN");
        return FrontRoomsInput.WithPadNames(PromptWords(text));
    }

    // A close-up hint as the catalog writes it, or as its table row: FrontRoomsInspect keeps a hint English only for a handheld's
    // pad, so on a Mac or a PC in another language a pad's hint arrives translated (2026-10-31). The lookup allocates nothing.
    static bool IsHint(string text, string hint) => text == hint || text == FrontRoomsLanguage.T(hint);

    /// <summary>Keyboard prompts: "HOLD E  ·  …" / "TAP E  ·  …", after WithKeyNames has put the bound key in, take their lead
    /// word and the key in the language's own order from the tables' "HOLD {0}" / "TAP {0}" (按住 E, E長押し, E HALTEN; the
    /// pad's WithPadNames does the same), so the key HUD reads them as it reads a pad's (FrontRoomsKeyHud.ParseUse). A key
    /// ends at the two spaces before the middle dot ("LEFT CLICK"). A table with no such row keeps the old order (its HOLD /
    /// TAP word, then the key). In English nothing changes. (Localization's N9, 12-11.)</summary>
    static string LeadWords(string text)
    {
        if (FrontRoomsLanguage.IsEnglish || string.IsNullOrEmpty(text)) return text;
        var hold = text.StartsWith("HOLD ", System.StringComparison.Ordinal);
        if (!hold && !text.StartsWith("TAP ", System.StringComparison.Ordinal)) return text;
        var word = hold ? "HOLD" : "TAP";
        var format = hold ? "HOLD {0}" : "TAP {0}";
        var start = word.Length + 1;
        var end = text.IndexOf("  ", start, System.StringComparison.Ordinal);
        if (end < 0) end = text.Length;
        if (end <= start) return text;
        var row = FrontRoomsLanguage.T(format);
        if (row == format || row.IndexOf("{0}", System.StringComparison.Ordinal) < 0) return FrontRoomsLanguage.T(word) + text.Substring(word.Length);
        return row.Replace("{0}", text.Substring(start, end - start)) + text.Substring(end);
    }

    /// <summary>"E  ·  OPEN DOOR": the words after the control go through the table, and the control before them stays for the
    /// lines above to read; a word in its place (LOCKED) is translated too. In English nothing changes.</summary>
    static string PromptWords(string text)
    {
        if (FrontRoomsLanguage.IsEnglish) return text;
        var dot = text.IndexOf("  ·  ", System.StringComparison.Ordinal);
        if (dot < 0) return FrontRoomsLanguage.T(text);
        var head = text.Substring(0, dot);
        if (head != "E" && head != "HOLD E" && head != "TAP E") head = FrontRoomsLanguage.T(head);
        return head + "  ·  " + FrontRoomsLanguage.T(text.Substring(dot + 5));
    }

    void EnsureMobileTouchLayer()
    {
        if (!FrontRoomsHandheld.Active || mobileTouch != null) return;
        doorLessonProfile = levelProfile; // DL2: the legend's door-lesson gate (BuildDesktopMenu does it on desktop)
        mobileTouch = GetComponent<FrontRoomsTouchControls>();
        if (mobileTouch == null) mobileTouch = gameObject.AddComponent<FrontRoomsTouchControls>();
        if (GetComponent<FrontRoomsTouchControlsView>() == null) gameObject.AddComponent<FrontRoomsTouchControlsView>();
        mobileBackBridge = GetComponent<FrontRoomsMobileBackBridge>();
        if (mobileBackBridge == null) mobileBackBridge = gameObject.AddComponent<FrontRoomsMobileBackBridge>();
        mobileTouch.Host = this;
        if (!mobileTouchEventsBound)
        {
            mobileTouch.SettingsRowRequested += HandleMobileSettingsRow;
            mobileTouch.ReturnTitleRequested += ReturnToTitle;
            mobileTouch.LookTapped += HandleMobileLookTap;
            mobileTouch.TranscriptToggled += HandleMobileTranscriptToggled;
            FrontRoomsMobileBackBridge.BackPressed += HandleMobileBack;
            MapRunStarted += OnMobileMapRunStarted;
            FrontRoomsInspect.Opened += OnMobileInspectOpened;
            mobileTouchEventsBound = true;
        }
        UpdateMobileTouchMenu();
    }

    // ------------------------------------------------------------ host data

    public int GameSettingCount => SettingsRows().Length;
    public string GameSettingSection(int index) => SettingsRows()[index].section;
    public string GameSettingLabel(int index) => SettingsRows()[index].label;

    public string GameSettingValue(int index)
    {
        var value = SettingsRows()[index].value();
        // The desktop names the key; on touch it is the USE button.
        if (value == "HOLD E") return FrontRoomsLanguage.T("HOLD USE");
        if (value == "TAP E") return FrontRoomsLanguage.T("TAP USE");
        return value;
    }

    public bool GameSettingStepped(int index) => SettingsRows()[index].label == "CAMERA MOTION";

    public void StepGameSetting(int index, int direction)
    {
        var rows = SettingsRows();
        if (index < 0 || index >= rows.Length) return;
        rows[index].step(direction);
        UpdateDisplaySettingsText();
    }

    // C04 (Red, 2026-10-22, "全部按推荐"): no TIER where the player reads the run; the tier still runs and is logged.
    public string PauseMeta =>
        MobileZoneName() + "     ·     " + FrontRoomsLanguage.F("{0} S", Mathf.RoundToInt(elapsed).ToString());

    public Camera BackdropCamera => cam;

    public bool RelayEverReleased => mobileRelayEverReleased;

    public bool CreepCounts => mobileCreepCounts;

    /// <summary>Where the touch top band may start, in HUD units (one is a point, as the touch layer's): 12 pt right of pause's
    /// 44 pt hit while pause stands left of the view's middle (A91, Red 2026-12-06 20:28:21, 交互设计's chat: "可以，A + 方案 1": the
    /// key panel gave way to it sideways, as to a camera, in UpdateMobileGiveWay). Since 2026-12-11 pause stands at the right bleed
    /// again (Red, 交互设计's chat: "同时把这个给我移动到右边就像是之前一样"), far from the key panel at the top left, so this asks for
    /// no give-way: negative infinity, which the caller's Mathf.Max drops for the camera's and the zone's. Pause's place reads only
    /// the view, its safe area and its shape, so a fresh layout gives it whatever the order of updates.</summary>
    float MobilePauseClearX()
    {
        var l = new FrontRoomsTouchLayout(FrontRoomsHandheld.ScreenPoints, FrontRoomsHandheld.Shape.BleedSafe, 1f, false, FrontRoomsHandheld.IsTablet, 0f);
        if (l.PauseCenter.x > l.Frame.x * .5f) return float.NegativeInfinity;
        return l.PauseCenter.x + l.PauseHitSize * .5f + MobilePauseKeyGap;
    }

    /// <summary>The key panel's gap right of pause's hit, points (A91).</summary>
    const float MobilePauseKeyGap = 12f;

    /// <summary>The HUD's top band and captions in touch points. The key panel's place counts whether or not it shows:
    /// it can appear mid-touch, when a zone is entered with its key.</summary>
    public void HudKeepOut(System.Collections.Generic.List<Rect> into)
    {
        // A88 (Red 2026-12-05 19:37:53): the top-left room label is out of play, so its place no longer keeps touches out.
        AddHudRect(keyPanel, into);
        AddHudRect(threatPanel, into);
        // The caption card keeps its place while CAPTIONS is on, shown or not: a caption can appear mid-touch, and a wide one
        // over the creep word is a clash (平面视觉, 2026-10-29). With captions off it never shows, so it holds nothing.
        if (FrontRoomsSettings.Captions) AddHudRect(captionPanel, into);
    }

    // A HUD element's screen rect through the HUD canvas's own scale (it matches the touch points only on the iPhone).
    void AddHudRect(GameObject panel, System.Collections.Generic.List<Rect> into)
    {
        if (panel == null || hudCanvas == null || !(panel.transform is RectTransform rt)) return;
        var corners = new Vector3[4];
        rt.GetWorldCorners(corners);
        var camera = hudCanvas.renderMode == RenderMode.ScreenSpaceOverlay ? null : hudCanvas.worldCamera;
        var a = RectTransformUtility.WorldToScreenPoint(camera, corners[0]);
        var b = RectTransformUtility.WorldToScreenPoint(camera, corners[2]);
        var k = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        into.Add(Rect.MinMaxRect(Mathf.Min(a.x, b.x) / k, Mathf.Min(a.y, b.y) / k, Mathf.Max(a.x, b.x) / k, Mathf.Max(a.y, b.y) / k));
    }

    public FrontRoomsTouchCaught CaughtStats => new FrontRoomsTouchCaught
    {
        Seconds = Mathf.RoundToInt(elapsed),
        Zones = zonesVisited.Count,
        Tier = tier,
        Keys = keysTaken,
        DoorsBroken = relay == null ? 0 : relay.DoorsBroken,
        // The case rule below is English's: elsewhere the zone name is already the table's, capitals and all.
        Where = FrontRoomsLanguage.IsEnglish ? SentenceCase(MobileZoneName()) : MobileZoneName(),
        // TR5: the alarm log as both cards draw it (FrontRoomsCaughtCause.AlignedLines: Lines() with the colons in one column while
        // the log's face, Plex Mono's role, is monospaced; a new array each call; the touch card reads CaughtStats once, as it opens).
        // TR15: with the RULE line before NEXT when the catch names a rule (FrontRoomsCodexLines.CaughtLog).
        Alarm = caughtCause != null ? FrontRoomsCodexLines.CaughtLog(caughtCause) : null
    };

    string MobileZoneName()
    {
        // A26: floor 1's station reads as the front rooms too, as the desktop HUD does (InFrontRooms).
        if (map == null || playerRoot == null || InFrontRooms) return FloorLabel(1) + " / " + FrontRoomsLanguage.T("FRONT ROOMS");
        return ZoneName(map.ZoneOf(map.CellOf(playerRoot.position)));
    }

    // "LEVEL 0 / THE MAZE" → "Level 0 / The maze" for the caught card's sentence. A floor token keeps its capitals
    // ("Level B1", never "Level b1") and the start rooms keep their name ("Front Rooms") (叙事设计 40 §6, 关卡设计's C22 review).
    static string SentenceCase(string upper)
    {
        if (string.IsNullOrEmpty(upper)) return upper;
        var chars = upper.ToLowerInvariant().ToCharArray();
        var start = true;
        for (var i = 0; i < chars.Length; i++)
        {
            if (start && char.IsLetter(chars[i])) { chars[i] = char.ToUpperInvariant(chars[i]); start = false; }
            if (chars[i] == '/') start = true;
        }
        var words = new string(chars).Split(' ');
        var printed = upper.Split(' ');
        for (var w = 0; w < words.Length && w < printed.Length; w++)
            if (HasDigit(printed[w])) words[w] = printed[w];
        return string.Join(" ", words).Replace("Front rooms", "Front Rooms");
    }

    static bool HasDigit(string word)
    {
        foreach (var c in word)
            if (char.IsDigit(c)) return true;
        return false;
    }

    // ------------------------------------------------------------- menus

    void HandleMobileBack()
    {
        if (this == null) return;
        // Every screen has a way back. The title is the root: Back leaves the game (Android's convention).
        if (phase == Phase.Title)
        {
            FrontRoomsMobileBackBridge.LeaveApp();
            return;
        }
        // Caught: Back is TRY AGAIN, after the chip's own 0.6 s guard.
        if (phase == Phase.Caught)
        {
            if (mobileTouch == null || !mobileTouch.TryAgainReady) return;
            FrontRoomsMobileInteractionEvents.MenuConfirmed();
            restart = true;
            SceneManager.LoadScene(SceneManager.GetActiveScene().buildIndex);
            return;
        }
        // The settings sheet is the pause (Red, 2026-10-24): Back from it resumes.
        if (displaySettingsOpen) { CloseSettings(); return; }
        // C15: Back leaves a close-up; from Paused it resumes where the pause came from (never a raw SetPhase(Playing)).
        // On a terminal Back is CANCEL: one step back, and it leaves from MAIN (TT1′, computer_ui 41 §5.4).
        if (phase == Phase.Inspect)
        {
            if (FrontRoomsInspectTerminal.Back()) return;
            if (FrontRoomsInspect.FullView) { FrontRoomsInspect.ToggleFullView(); return; }
            if (FrontRoomsInspect.Age >= FrontRoomsShotTimings.Inspect.CancelAfter) EndInspect(false);
            return;
        }
        if (phase == Phase.Playing) SetPhase(Phase.Paused);
        else if (phase == Phase.Paused) ResumeFromPause();
    }

    /// <summary>
    /// END RUN: back to the authored title corridor at once, on every platform (Red, 2026-10-30, "在回退标题前不用确认一下" and
    /// "三端保持一致"): the touch sheet's END RUN chip, R in the pause on a keyboard, the desktop page's END RUN. The 10-24 question
    /// (END THIS RUN? CANCEL · RESTART / QUIT TO TITLE) is gone; the caught card's TRY AGAIN is still the retry.
    /// </summary>
    void ReturnToTitle()
    {
        if (phase != Phase.Paused) return;
        // A title return is a fresh scene, rather than a run restart: leave the
        // static restart latch clear so Awake builds the normal title corridor.
        restart = false;
        SceneManager.LoadScene(SceneManager.GetActiveScene().buildIndex);
    }

    void HandleMobileSettingsRow(int id, int direction)
    {
        // The touch sheet applies its rows itself (FrontRoomsSettingsMenu, 2026-10-24); the game only redraws.
        if (phase != Phase.Paused || !displaySettingsOpen) return;
        UpdateDisplaySettingsText();
    }

    /// <summary>
    /// A quick tap on the look side uses what is under the finger, a door or a key: Apple HIG's direct touch.
    /// A key (C14 on phones, 交互设计 2026-10-22) needs no exact hit: when the finger's own ray finds nothing
    /// to use, a key within KeyTapRadiusPoints of the tap is taken. A broken door answers a tap as it answers
    /// USE: it won't shut.
    /// </summary>
    void HandleMobileLookTap(Vector2 viewport)
    {
        if (phase != Phase.Playing || map == null || cam == null || playerRoot == null) return;
        // 交互设计 · 躲藏: in a hide spot a tap uses nothing in the world; USE says LEAVE (FrontRooms3DGame.Hide.cs).
        if (Hiding) return;
        // C15: no taps through a shot camera (it may sit 0.36 m from a leaf); a tap on a close-up target opens it through the gate.
        if (rig != null && rig.InShot) return;
        var ray = cam.ViewportPointToRay(new Vector3(viewport.x, viewport.y, 0f));
        if (FrontRoomsInspect.Find(ray, Reach, out var tapTarget) && CanShowInspect(tapTarget))
        {
            if (CanPressInspect()) pendingInspect = tapTarget;
            return;
        }
        // A10: the finger's ray never stops on the player's own body (looking down at a key on the floor).
        var key = TapKey(ray);
        var hitAny = AimCast(ray, out var hit);
        string description = null;
        var hold = false;
        if (key == null && hitAny) description = map.Describe(hit.collider, out hold);
        var usable = key != null || (!hold && !string.IsNullOrEmpty(description));
        // A broken door has no prompt, but a tap on it is the won't-shut try; a key near the finger comes first.
        if (!usable && (key = TapKeyNear(viewport)) == null
            && (!hitAny || map.Kind(hit.collider, playerRoot.position, out _, out _) != FrontRoomsMapWorld.AimKind.Broken)) return;
        FrontRoomsMobileInteractionEvents.UsePressed();
        // The same road as E (UpdateAim): a shot that takes USE swallows the tap, a key turn starts the unlock shot, a key is taken.
        if (rig == null || !rig.Consume(ShotInput.Use)) UseDoor(key != null ? key : hit.collider);
    }

    // A key's finger target (Apple HIG: 44 pt): a tap this close to one takes it when nothing usable is under the finger.
    const float KeyTapRadiusPoints = 22f;

    // A key under the finger: its trigger on the ray, nearer than anything solid (KeyOnRay), while keys are taken on purpose (C14).
    Collider TapKey(Ray ray) => map.KeyPickupNeedsE ? map.KeyOnRay(ray, Reach, playerRoot) : null;

    // Two rings of rays round the tap, at half and the whole of KeyTapRadiusPoints, the nearer ring first.
    Collider TapKeyNear(Vector2 viewport)
    {
        if (!map.KeyPickupNeedsE) return null;
        var points = FrontRoomsHandheld.ScreenPoints;
        for (var ring = 1; ring <= 2; ring++)
        for (var k = 0; k < 8; k++)
        {
            var a = k * Mathf.PI * .25f;
            var r = KeyTapRadiusPoints * ring * .5f;
            var v = viewport + new Vector2(Mathf.Cos(a) * r / Mathf.Max(1f, points.x), Mathf.Sin(a) * r / Mathf.Max(1f, points.y));
            var key = TapKey(cam.ViewportPointToRay(new Vector3(v.x, v.y, 0f)));
            if (key != null) return key;
        }
        return null;
    }

    // EXAMINE T6 (平面视觉 G10): the TEXT chip turns the transcript on for this close-up only.
    bool mobileTranscriptByChip, mobileWasInspect;

    void HandleMobileTranscriptToggled()
    {
        if (this == null || phase != Phase.Inspect || !FrontRoomsInspect.Active || FrontRoomsInspect.Closing) return;
        FrontRoomsInspect.ShowTranscript = !FrontRoomsInspect.ShowTranscript;
        mobileTranscriptByChip = FrontRoomsInspect.ShowTranscript;
    }

    void UpdateMobileTouchMenu()
    {
        // Leaving a close-up undoes what its TEXT chip turned on; the desktop's own transcript setting (C24) is not ours.
        var inspecting = phase == Phase.Inspect;
        if (mobileWasInspect && !inspecting && mobileTranscriptByChip)
        {
            FrontRoomsInspect.ShowTranscript = false;
            mobileTranscriptByChip = false;
        }
        mobileWasInspect = inspecting;
        if (mobileTouch == null) return;
        var state = phase == Phase.Title ? FrontRoomsTouchControls.MenuState.Title
            : phase == Phase.Playing ? FrontRoomsTouchControls.MenuState.Playing
            : phase == Phase.Inspect ? FrontRoomsTouchControls.MenuState.Inspect
            : phase == Phase.Paused ? (displaySettingsOpen ? FrontRoomsTouchControls.MenuState.Settings : FrontRoomsTouchControls.MenuState.Paused)
            : FrontRoomsTouchControls.MenuState.Caught;
        if (inspecting) mobileTouch.CloseUpRunsLive = inspectLive;
        mobileTouch.SetMenuState(state);
        mobileTouch.SetWinded(winded);
        // The touch layer draws the pause and caught cards (with their motion); the HUD's text copies stay hidden.
        if (mobilePauseTitle != null) mobilePauseTitle.gameObject.SetActive(false);
        if (mobilePauseRows != null) mobilePauseRows.gameObject.SetActive(false);
        if (mobileCaughtTitle != null) mobileCaughtTitle.gameObject.SetActive(false);
        if (mobileCaughtStats != null) mobileCaughtStats.gameObject.SetActive(false);
    }

    // ------------------------------------------------------------ the prompt

    void EmitMobileGlassBeat(float progress)
    {
        progress = Mathf.Clamp01(progress);
        if (progress <= 0f || progress - mobileLastGlassBeat < .2f) return;
        mobileLastGlassBeat = progress;
        FrontRoomsMobileInteractionEvents.GlassBeat(progress);
    }

    /// <summary>
    /// USE mirrors what the crosshair is on, its verb keyed on the map's AimKind (H4, 30_crosshair_grammar §6), never
    /// on the prompt's words. A broken door has no prompt, so E's aim (UpdateAim) passes it by: USE finds it on the
    /// same ray and says BROKEN, and a press is the won't-shut try (Red, 2026-10-22, 交互设计).
    /// </summary>
    void UpdateMobileTouchPrompt()
    {
        if (mobileTouch == null) return;
        // X2: a creep counts while playing, slow, not winded and moving ≥ 0.5 m/s (into a wall it doesn't), on the
        // game's own clock (pause and EXAMINE never count). Sampled here, after the body moved this frame.
        var feet = playerRoot != null ? playerRoot.position : Vector3.zero;
        var moved = mobileCreepFromSet ? new Vector2(feet.x - mobileCreepFrom.x, feet.z - mobileCreepFrom.z).magnitude : 0f;
        mobileCreepCounts = phase == Phase.Playing && playerRoot != null && PlayerGait == FrontRoomsGait.Slow && !winded
            && Time.deltaTime > 0f && moved / Time.deltaTime >= .5f;
        mobileCreepFrom = feet;
        mobileCreepFromSet = playerRoot != null;
        var playing = phase == Phase.Playing && map != null && playerRoot != null;
        var target = playing ? aimed : null;
        // Nothing usable aimed and no close-up target: the base eye's ray, cast as UpdateAim casts it.
        if (playing && target == null && inspectAimed == null && cam != null)
        {
            var eye = rig != null ? rig.BaseEye : new Pose(cam.transform.position, cam.transform.rotation);
            if (AimCast(new Ray(eye.position, eye.rotation * Vector3.forward), out var hit)) target = hit.collider;
        }
        var aimKind = target != null ? map.Kind(target, playerRoot.position, out _, out _) : FrontRoomsMapWorld.AimKind.None;
        // Past E's aim only a broken door counts: anything else there has no prompt for a reason (glass beyond 1.2 m).
        if (aimed == null && aimKind != FrontRoomsMapWorld.AimKind.Broken) aimKind = FrontRoomsMapWorld.AimKind.None;
        mobileBrokenAimed = aimKind == FrontRoomsMapWorld.AimKind.Broken ? target : null;
        var kind = UseKindOf(aimKind);
        if (map.BodyDoors && (aimKind == FrontRoomsMapWorld.AimKind.Open || aimKind == FrontRoomsMapWorld.AimKind.Shut || aimKind == FrontRoomsMapWorld.AimKind.AlarmDoor || (target != null && map.DoorOf(target) != null && this.aimKind == FrontRoomsMapWorld.AimKind.None))) kind = FrontRoomsTouchControls.UseKind.Hidden;
        // A close-up target aimed: USE takes its verb from the target's kind; its press is E's (EXAMINE C14 / G10).
        if (playing && kind == FrontRoomsTouchControls.UseKind.Hidden && inspectAimed != null) kind = CloseUpUseKind(inspectAimed);
        // 交互设计 · 躲藏: HIDE on a hide spot, LEAVE inside one, keyed on the hide (FrontRooms3DGame.Hide.cs); a broken door behind it is not tried.
        var hideKind = HideTouchKind(kind);
        if (hideKind != kind)
        {
            kind = hideKind;
            mobileBrokenAimed = null;
        }
        // A close-up: USE is BACK (EXAMINE, contract T2), until the close-up starts closing.
        // The full view shows the content and nothing else (Red 2026-10-30): one more tap, or Back, returns to BACK's close-up.
        if (phase == Phase.Inspect) kind = FrontRoomsInspect.Closing || FrontRoomsInspect.FullView ? FrontRoomsTouchControls.UseKind.Hidden : FrontRoomsTouchControls.UseKind.Back;
        var visible = kind != FrontRoomsTouchControls.UseKind.Hidden;
        var refused = kind == FrontRoomsTouchControls.UseKind.Locked || kind == FrontRoomsTouchControls.UseKind.Broken;
        mobileTouch.SetUsePrompt(new FrontRoomsTouchControls.UsePrompt
        {
            Visible = visible,
            // A locked door still takes the press: it rattles, as E does on desktop. A broken one won't shut.
            Interactable = visible,
            Hold = visible && aimedHold,
            Locked = kind == FrontRoomsTouchControls.UseKind.Locked,
            TapMode = FrontRoomsSettings.TapToBreak,
            Label = prompt ?? string.Empty,
            Progress = holdProgress,
            Kind = kind
        });
        // USE on a broken door: E's road (UpdateAim) had nothing aimed, so the try is made here, as a tap makes it. A
        // shot running took the press there; a broken door that E's road aims at itself is tried there.
        if (mobileBrokenAimed != null && aimed == null && FrontRoomsInput.UseDown && (rig == null || !rig.InShot)) UseDoor(mobileBrokenAimed);
        if (winded && !mobileWasWinded) FrontRoomsMobileInteractionEvents.Winded();
        mobileWasWinded = winded;
        mobileTouch.SetWinded(winded);
        // A shot fades the HUD (ApplyGameplayHudAlpha); USE follows, so it never shows a verb a press wouldn't do.
        // In a close-up BACK stays: the close-up is a shot, but BACK is how you leave it.
        mobileTouch.SetTakeover(phase == Phase.Inspect || rig == null ? 0f : rig.HudFade);
        UpdateMobilePromptGlyph(visible, refused);
    }

    /// <summary>USE's verb for a close-up target, by its kind, never its words (HUD key B touch contract T-2): EXAMINE on an
    /// object (the key), WATCH on the playing station TV (A44, Red 2026-10-30: "改成 WATCH TV"; it runs live) and READ on any
    /// other face (a plan, a sign, a terminal).</summary>
    static FrontRoomsTouchControls.UseKind CloseUpUseKind(FrontRoomsInspectable target)
    {
        if (target.Kind == InspectKind.Object) return FrontRoomsTouchControls.UseKind.Examine;
        if (target.Kind == InspectKind.Peek) return FrontRoomsTouchControls.UseKind.Peek;   // door vision: the glass within 1.0 m of a shut leaf
        return target.Kit == FrontRoomsInspectCatalog.StationTvKit ? FrontRoomsTouchControls.UseKind.Watch : FrontRoomsTouchControls.UseKind.Read;
    }

    /// <summary>USE's verb for the map's kind (H4). A locked door you hold the key for says UNLOCK (DECISIONS #29, contract
    /// T-1): its press is the key turn, so it keeps the "go" look, not a refusal's. A sash latch is a hold, as glass is
    /// (C12, V7a; 交互设计 2026-11-01): its ring and progress follow aimedHold and holdProgress, tap mode its TAP prompt.</summary>
    static FrontRoomsTouchControls.UseKind UseKindOf(FrontRoomsMapWorld.AimKind kind)
    {
        switch (kind)
        {
            case FrontRoomsMapWorld.AimKind.Open: return FrontRoomsTouchControls.UseKind.Open;
            case FrontRoomsMapWorld.AimKind.LockedHaveKey: return FrontRoomsTouchControls.UseKind.Unlock;
            case FrontRoomsMapWorld.AimKind.Read: return FrontRoomsTouchControls.UseKind.Read;
            case FrontRoomsMapWorld.AimKind.Examine: return FrontRoomsTouchControls.UseKind.Examine;
            case FrontRoomsMapWorld.AimKind.Shut: return FrontRoomsTouchControls.UseKind.Shut;
            case FrontRoomsMapWorld.AimKind.TakeKey: return FrontRoomsTouchControls.UseKind.Take;
            case FrontRoomsMapWorld.AimKind.Locked:
            case FrontRoomsMapWorld.AimKind.AlarmDoor: return FrontRoomsTouchControls.UseKind.Locked;
            case FrontRoomsMapWorld.AimKind.Broken: return FrontRoomsTouchControls.UseKind.Broken;
            case FrontRoomsMapWorld.AimKind.Glass:
            case FrontRoomsMapWorld.AimKind.GlassTap:
            // The profile's sashPry is 0 on Level 0 today: inert until 关卡设计 flips it (their V6 ping, 10-31).
            case FrontRoomsMapWorld.AimKind.Pry:
            case FrontRoomsMapWorld.AimKind.PryAlarmed: return FrontRoomsTouchControls.UseKind.Hold;
            default: return FrontRoomsTouchControls.UseKind.Hidden;
        }
    }

    /// <summary>The mini USE glyph (or the hold ring glyph) in front of the prompt under the dot; none for a refusal.</summary>
    void UpdateMobilePromptGlyph(bool visible, bool refused)
    {
        if (promptText == null) return;
        if (mobilePromptGlyph == null)
        {
            var go = new GameObject("Touch prompt glyph", typeof(RectTransform), typeof(Image));
            go.transform.SetParent(promptText.transform.parent, false);
            mobilePromptGlyph = go.GetComponent<Image>();
            mobilePromptGlyph.raycastTarget = false;
            var rt = mobilePromptGlyph.rectTransform;
            rt.anchorMin = rt.anchorMax = new Vector2(.5f, .5f);
            rt.sizeDelta = new Vector2(18f, 18f);
        }
        // The USE glyph stands for the touch button: with a pad or a keyboard the prompt names its own button instead.
        var show = !(map != null && map.BodyDoors && aimKind == FrontRoomsMapWorld.AimKind.None) && visible && !refused && !string.IsNullOrEmpty(promptText.text) && (mobileTouch == null || !mobileTouch.ExternalInput);
        mobilePromptGlyph.enabled = show;
        if (!show) return;
        mobilePromptGlyph.sprite = FrontRoomsTouchSprites.GlyphSprite(aimedHold ? FrontRoomsTouchSprites.Glyph.Hold : FrontRoomsTouchSprites.Glyph.Use);
        mobilePromptGlyph.color = promptText.color;
        var p = promptText.rectTransform.anchoredPosition;
        mobilePromptGlyph.rectTransform.anchoredPosition = new Vector2(p.x - promptText.preferredWidth * .5f - 15f, p.y);
    }

    // ------------------------------------------------------------- haptics

    // Haptics come from the game's own events (never audio callbacks, AUDIO_CONTRACT), only near the player.
    void OnMobileMapRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter hunter)
    {
        if (this == null) { MapRunStarted -= OnMobileMapRunStarted; return; }
        DetachMobileHaptics();
        mobileHapticMap = world;
        mobileHapticRelay = hunter;
        // Each run makes its own Relay (Dormant until its release).
        mobileRelayEverReleased = false;
        mobileCreepFromSet = false;
        if (world != null)
        {
            world.DoorLatched += OnMobileDoorLatched;
            world.DoorLocked += OnMobileDoorLocked;
            world.DoorBrokenTried += OnMobileDoorBrokenTried;
            world.GlassCracked += OnMobileGlassCracked;
            world.SashPryProgress += OnMobileSashPryProgress;
            world.SashPried += OnMobileSashPried;
            world.DoorSwingStarted += OnMobileDoorSwing;
        }
        if (hunter != null)
        {
            mobileRelayState = hunter.State;
            hunter.StateChanged += OnMobileRelayState;
#if FRONTROOMS_RELAY_V2
            // V4b: the lock-on is the meter's fill, before the hold (0.35-1.7 s); its cue plays from TargetAcquired, so the
            // phone feels it there too, not at the later StateChanged(Chase) (交互设计 2026-11-01).
            hunter.TargetAcquired += OnMobileRelayLockOn;
#endif
        }
    }

    void DetachMobileHaptics()
    {
        if (mobileHapticMap != null)
        {
            mobileHapticMap.DoorLatched -= OnMobileDoorLatched;
            mobileHapticMap.DoorLocked -= OnMobileDoorLocked;
            mobileHapticMap.DoorBrokenTried -= OnMobileDoorBrokenTried;
            mobileHapticMap.GlassCracked -= OnMobileGlassCracked;
            mobileHapticMap.SashPryProgress -= OnMobileSashPryProgress;
            mobileHapticMap.SashPried -= OnMobileSashPried;
            mobileHapticMap.DoorSwingStarted -= OnMobileDoorSwing;
        }
        if (mobileHapticRelay != null)
        {
            mobileHapticRelay.StateChanged -= OnMobileRelayState;
#if FRONTROOMS_RELAY_V2
            mobileHapticRelay.TargetAcquired -= OnMobileRelayLockOn;
#endif
        }
        mobileHapticMap = null;
        mobileHapticRelay = null;
    }

    bool NearPlayer(Vector3 p) => playerRoot != null && Flat(p - playerRoot.position).sqrMagnitude <= DoorJoltRange * DoorJoltRange;

    // A body door's fast swing near the player (V5): a barge thumps once with the leaf's kick, a slam hits harder. An ease is felt
    // at its latch (OnMobileDoorLatched); the Relay's barges, the key turn and the world's swings are not the player's.
    void OnMobileDoorSwing(FrontRoomsMapWorld.Door door, FrontRoomsMapWorld.DoorSwingKind kind)
    {
        if (this == null || door == null || !NearPlayer(door.position)) return;
        if (kind == FrontRoomsMapWorld.DoorSwingKind.Barge) FrontRoomsMobileInteractionEvents.DoorBarged();
        else if (kind == FrontRoomsMapWorld.DoorSwingKind.Slam) FrontRoomsMobileInteractionEvents.DoorSlammed();
    }

    void OnMobileDoorLatched(FrontRoomsMapWorld.Door door, Vector3 p)
    {
        if (this != null && NearPlayer(p)) FrontRoomsMobileInteractionEvents.DoorLatched();
    }

    void OnMobileDoorLocked(Vector3 p)
    {
        // Two firm ticks on the camera's two rattle jolts.
        if (this != null && NearPlayer(p)) FrontRoomsMobileInteractionEvents.DoorRattled(FrontRoomsShotTimings.Rattle.Jolt1, FrontRoomsShotTimings.Rattle.Jolt2);
    }

    void OnMobileDoorBrokenTried(FrontRoomsMapWorld.Door door, Vector3 p)
    {
        if (this == null || !NearPlayer(p)) return;
        // One soft knock as the swing meets the frame (the map's guard already dropped a repeat inside 0.55 s).
        FrontRoomsMobileInteractionEvents.DoorBrokenTried(FrontRoomsTouchControls.BrokenKnockSeconds);
        // USE swings only for the door it names: a tap may try another broken door.
        if (mobileTouch != null && mobileBrokenAimed != null && mobileHapticMap.DoorOf(mobileBrokenAimed) == door) mobileTouch.NoteBrokenTried();
    }

    void OnMobileGlassCracked(FrontRoomsMapWorld.Window window, int stage)
    {
        if (this != null && window != null && NearPlayer(window.position)) FrontRoomsMobileInteractionEvents.GlassCracked(stage);
    }

    // C12 (V7a, 交互设计 2026-11-01): the pry is felt as the glass hold is, a beat each 0.2 of the latch's progress. The map
    // keeps a latch's progress when E lets go, so a resumed pry beats on from there; another latch, pried less, starts over.
    void OnMobileSashPryProgress(FrontRoomsMapWorld.Window window, float progress)
    {
        if (this == null) return;
        progress = Mathf.Clamp01(progress);
        if (progress < mobileLastPryBeat) mobileLastPryBeat = 0f;
        if (progress <= 0f || progress - mobileLastPryBeat < .2f) return;
        mobileLastPryBeat = progress;
        FrontRoomsMobileInteractionEvents.SashPryBeat(progress);
    }

    // The sash gave: one firm give (FrontRoomsMobileHaptics.SashPried), a quiet pry's, softer than a crack.
    void OnMobileSashPried(FrontRoomsMapWorld.Window window)
    {
        if (this == null) return;
        mobileLastPryBeat = 0f;
        FrontRoomsMobileInteractionEvents.SashPried();
    }

#if FRONTROOMS_RELAY_V2
    void OnMobileRelayLockOn(Vector3 feet)
    {
        if (this != null) FrontRoomsMobileInteractionEvents.LockOn();
    }
#endif

    void OnMobileRelayState(HunterState next)
    {
        if (this == null) return;
#if !FRONTROOMS_RELAY_V2
        // The lock-on: the Relay starts the chase (v1; Relay v2 feels it at TargetAcquired, OnMobileRelayLockOn).
        if (next == HunterState.Chase && mobileRelayState != HunterState.Chase) FrontRoomsMobileInteractionEvents.LockOn();
#endif
        // X2: the first step out of Dormant is the release; SLOW · UNHEARD retires only after it.
        if (mobileRelayState == HunterState.Dormant && next != HunterState.Dormant) mobileRelayEverReleased = true;
        mobileRelayState = next;
    }

    void OnDestroyMobile()
    {
        DetachMobileHaptics();
        MapRunStarted -= OnMobileMapRunStarted;
        FrontRoomsInspect.Opened -= OnMobileInspectOpened;
    }

    // A close-up opening is felt, like a door latch (EXAMINE, contract T5).
    void OnMobileInspectOpened(FrontRoomsInspectable target)
    {
        if (this == null) { FrontRoomsInspect.Opened -= OnMobileInspectOpened; return; }
        if (FrontRoomsHandheld.Active) FrontRoomsMobileInteractionEvents.InspectOpened();
    }
}
