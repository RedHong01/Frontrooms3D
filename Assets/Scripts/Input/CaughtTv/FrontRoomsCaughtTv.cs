using System;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.Rendering;

/// <summary>
/// The caught screen on desktop (Red 2026-12-19 23:5x: the old TV in place of today's card; 2026-12-20: three sets, by the place). The frame the
/// player was seeing turns out to be the screen of an old TV: the camera backs away from it into a dark room, and the words come row after row.
/// The game knows nothing of it. N is the frame of the catch:
/// - N, inside the game's End (the event bus, Kind.Caught), right after it laid today's card: the card goes unseen ("Menu"'s CanvasGroup) but
///   stays active, so its lift still times TRY AGAIN's reload. The game draws N itself: the held pose, no HUD, no card. Nothing is built here: a
///   hitch would hold N - 1, a frame of the chase.
/// - From N + 1 the live frame stays while a raised phone sinks. Then one frame is copied as the game camera drew it; the next shows that copy over
///   the whole screen while the same camera draws one wider frame under it; from the third on the stage runs, and the copy turns into its picture.
/// - Whatever fails, whenever: today's card is back, whole and at rest, and stays.
/// TRY AGAIN stays the game's own, key and pad, at every moment; a click on our line hands it the same press.
/// Today's card stays on phones, iPads and WebGL, with no graphics device, and for a HUD drawn by a camera (the capture tools').
/// Parts: FrontRoomsCaughtTvPlace (which set), ...Picture (the kept frame and the full-screen quad), ...Stage and ...Plan (the set, its room and the
/// camera's move), ...Words. Made at each run's start and switched off until the catch, so play pays nothing; the reload takes it with the scene.
/// </summary>
[AddComponentMenu("")]
[DefaultExecutionOrder(2000)]   // LateUpdate after every other one (the last is FrontRoomsStairWork's, 1100): the pose and the field of view are final
internal sealed class FrontRoomsCaughtTv : MonoBehaviour
{
    /// <summary>The overlay canvases' orders: the picture, the words.</summary>
    internal const int ScreenOrder = 480, WordsOrder = 481;

    /// <summary>The layer of the stage, its lights and the words' texture (no other user in main).</summary>
    internal const int Layer = 24;

    /// <summary>Tools: true or false forces the TV on or off; null is the game's own rule.</summary>
    internal static bool? ForTools;

    /// <summary>Tools: this set whatever the place.</summary>
    internal static FrontRoomsCaughtTvSet? SetForTools;

    /// <summary>Tools: the frame when the screen is not what is filmed (a batch Editor's screen is 640 x 480).</summary>
    internal static Vector2Int? FrameForTools;

    internal static Vector2Int Frame => FrameForTools ?? new Vector2Int(Screen.width, Screen.height);

    /// <summary>The catch that runs, null outside one; its clock; its parts (null until they stand).</summary>
    internal static FrontRoomsCaughtTv Current { get; private set; }
    /// <summary>The clock of every cue: 0 on the frame the copy covers the screen; a long frame counts for .1 s.</summary>
    internal float Since => since;
    /// <summary>The stage's picture is on the screen.</summary>
    internal bool Stands => step == Step.Stage;
    internal FrontRoomsCaughtTvStage Stage => stage;
    internal FrontRoomsCaughtTvWords Words => words;

    /// <summary>For the warning look when it lands (its line fills them at the catch): how far the screen was already a tube, its seven
    /// snow vectors, and whether the wide frame is being drawn now (its pass stays out of that one).</summary>
    internal static float ApproachTube;
    internal static Vector4[] ApproachSnow;
    internal static bool TakingWide;

    // The phone needs about .4 s to sink. A frame that was asked for and does not come in this time never will (no picture is drawn at all).
    const float PhoneSeconds = .45f, FrameSeconds = 1f;
    // The copy turns into the stage's picture; Reduce Motion goes straight to the end framing.
    const float MixAt = .14f, MixSeconds = .45f, StillMixSeconds = .5f;
    // The mouse asks for its arrow once it has moved this share of the frame's height.
    const float ArrowTravel = .015f;

    // Off: no catch. Live: the game's own frame. Copy: that frame is being copied. Wide: the copy stands, the wide frame is drawn under it.
    // Stage: the stage runs. Left: TRY AGAIN came before the stage; what stands stays until the reload.
    enum Step { Off, Live, Copy, Wide, Stage, Left }

    static FrontRoomsCaughtTv run;

    FrontRooms3DGame game;
    FrontRoomsMapWorld map;
    CanvasGroup card;
    FrontRoomsCaughtTvPicture picture;
    FrontRoomsCaughtTvStage stage;
    FrontRoomsCaughtTvWords words;
    Step step;
    int caughtFrame;
    float caughtAt, waited, since;
    bool still, leaving, pressSent, askedWay;
    Vector2Int frame;
    Vector2 mouseAt;

    // ---------------------------------------------------------------- the run

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Current = run = null;
        ForTools = null;
        SetForTools = null;
        FrameForTools = null;
        FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.None;
        ForgetApproach();
    }

    static void ForgetApproach()
    {
        ApproachTube = 0f;
        ApproachSnow = null;
        TakingWide = false;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Hook()
    {
#if !((UNITY_WEBGL && !UNITY_EDITOR) || FRONTROOMS_WEBGL_PREVIEW)
        if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null) return;
        // Enter Play Mode without a domain reload keeps static handlers: take them off before adding them.
        FrontRooms3DGame.MapRunStarted -= OnRunStarted;
        FrontRooms3DGame.MapRunStarted += OnRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnRunEnded;
        FrontRooms3DGame.MapRunEnded += OnRunEnded;
        if (!FrontRoomsHandheld.Active && Warmer.Dark && FindAnyObjectByType<FrontRooms3DGame>() != null)
            new GameObject("Caught TV warm-up").AddComponent<Warmer>();
#endif
    }

    static void OnRunStarted(FrontRoomsMapWorld world, FrontRoomsMapHunter relay)
    {
        OnRunEnded();
        var owner = world != null ? world.GetComponentInParent<FrontRooms3DGame>() : null;
        if (owner == null) return;
        run = new GameObject("Caught TV").AddComponent<FrontRoomsCaughtTv>();
        run.map = world;
        run.game = owner;
        FrontRoomsCaughtTvReturn.NewRun(owner);
    }

    static void OnRunEnded()
    {
        if (run != null) Destroy(run.gameObject);
        run = null;
    }

    void Awake()
    {
        FrontRoomsMobileInteractionEvents.Raised += OnInteraction;
        enabled = false;   // no LateUpdate in play
    }

    void OnDestroy()
    {
        FrontRoomsMobileInteractionEvents.Raised -= OnInteraction;
        Release();
    }

    // ---------------------------------------------------------------- the catch

    // Inside the game's End, before its saves: nothing heavy here, and nothing that could get out.
    void OnInteraction(FrontRoomsMobileInteractionEvents.Kind kind, bool state, float value)
    {
        if (kind != FrontRoomsMobileInteractionEvents.Kind.Caught || step != Step.Off) return;
        try { Take(); }
        catch (Exception e)
        {
            Debug.LogException(e);
            Fail();
        }
    }

    void Take()
    {
        leaving = false;
        var hud = game != null ? game.HudContentFrame : null;
        var canvas = hud != null ? hud.GetComponentInParent<Canvas>() : null;
        if (canvas == null) return;
        // A HUD drawn by a camera is a capture tool's (FrontRoomsCaughtCardCapture, FrontRoomsHudFrameCapture): today's card is what it is after.
        if (!(ForTools ?? (!FrontRoomsHandheld.Active && canvas.renderMode == RenderMode.ScreenSpaceOverlay))) return;
        var menu = hud.parent != null ? hud.parent.Find("Menu") : null;
        card = menu != null ? menu.GetComponent<CanvasGroup>() : null;
        if (card == null)
        {
            Debug.LogWarning("[caught tv] the HUD has no Menu group to hide: today's card stays");
            return;
        }
        card.alpha = 0f;
        card.blocksRaycasts = false;   // its TRY AGAIN would still take a click
        Cursor.visible = false;
        caughtFrame = Time.frameCount;
        caughtAt = Time.unscaledTime;
        waited = since = 0f;
        step = Step.Live;
        Current = this;
        enabled = true;
    }

    void LateUpdate()
    {
        if (Time.frameCount == caughtFrame) return;
        // "Menu" off: the game left its caught card without the reload.
        if (card == null || !card.gameObject.activeInHierarchy) { GiveBack(); return; }
        try
        {
            Advance();
            Arrow();
        }
        catch (Exception e)
        {
            Debug.LogException(e);
            Fail();
        }
        ForgetPress();
    }

    void Advance()
    {
        if (!leaving && Pressed()) Leave();
        switch (step)
        {
            case Step.Live:
                waited += Mathf.Min(Time.deltaTime, .1f);
                // The phone is in the game camera's own picture: copied now it would stop half way down, and stand too large in the wide frame. (A
                // warm pass moves that camera.)
                if ((FrontRoomsPhone.Lift > 0f || FrontRoomsWarmPass.Running) && waited < PhoneSeconds) return;
                if (!Build()) { Fail(); return; }
                picture.TakeCopy();
                waited = 0f;
                step = Step.Copy;
                break;
            case Step.Copy:
                if (!Came()) return;
                TakingWide = true;
                picture.TakeWide(stage.WideFov(game.BackdropCamera.fieldOfView));
                step = Step.Wide;
                break;
            case Step.Wide:
                if (!Came()) return;
                TakingWide = false;
                picture.LetGo();
                step = Step.Stage;
                Run();   // in the shape the wide frame was taken in, whatever the window does meanwhile
                break;
            case Step.Stage:
                if (frame != Frame && !Reshape()) return;
                Run();
                break;
        }
    }

    // The set, the words and the quad, all unseen: whatever is missing is found here, while today's card can still come back unnoticed.
    // Each part says what it misses.
    bool Build()
    {
        var from = Time.realtimeSinceStartup;
        still = FrontRoomsHandheld.ReduceMotion;
        frame = Frame;
        var plan = FrontRoomsCaughtTvPlan.For(SetForTools ?? FrontRoomsCaughtTvPlace.Of(map));
        picture = FrontRoomsCaughtTvPicture.Build(transform, game.BackdropCamera, frame);
        if (picture == null) return false;
        stage = FrontRoomsCaughtTvStage.Build(transform, plan, frame);
        if (stage == null) return false;
        words = FrontRoomsCaughtTvWords.Build(transform, plan, game.CaughtStats, frame, still);
        if (words == null) return false;
        stage.Still = still;
        stage.Steady = FrontRoomsSettings.PhoneSteadyWarning;   // REDUCE FLASHING or REDUCE SCREEN EFFECTS
        stage.StartTube = ApproachTube;
        stage.StartSnow = ApproachSnow;
        stage.OnGlass = words.OnGlass;
        words.FromGlass = stage.FromGlass;
        words.Clicked += TryAgain;
        Debug.Log("[caught tv] " + plan.Set + ", " + frame.x + " x " + frame.y + ", built in " + ((Time.realtimeSinceStartup - from) * 1000f).ToString("0") + " ms");
        return true;
    }

    // The frame asked for has been drawn; if it does not come at all, today's card.
    bool Came()
    {
        if (picture.Taken) return true;
        waited += Mathf.Min(Time.deltaTime, .1f);
        if (waited <= FrameSeconds) return false;
        Debug.LogWarning("[caught tv] the game camera drew nothing for " + FrameSeconds + " s: today's card stays");
        Fail();
        return false;
    }

    void Run()
    {
        since += Mathf.Min(Time.deltaTime, .1f);
        // From the first word on TRY AGAIN is the way back's (FrontRoomsCaughtTvReturn): the game must not see the press before the set has changed
        // its channels. A press before that, and Reduce Motion, keep the restart as ever, at once.
        if (!still && !askedWay && since >= stage.Plan.WordsAt)
        {
            askedWay = true;
            if (FrontRoomsCaughtTvReturn.Ready()) FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.Taken;
        }
        words.Tick(since);   // first: the desk monitor's words are a texture on the glass
        stage.Shoot(since, picture.Wide);
        picture.Show(stage.Out, still ? Smoother(since / StillMixSeconds) : Smoother((since - MixAt) / MixSeconds), since);
    }

    // The window changed: a target and a framing of the new shape, and the words laid out again.
    bool Reshape()
    {
        frame = Frame;
        if (!stage.Resize(frame))
        {
            Debug.LogWarning("[caught tv] no target for a " + frame.x + " x " + frame.y + " window: today's card stays");
            Fail();
            return false;
        }
        words.Resize(frame);
        return true;
    }

    static float Smoother(float t)
    {
        t = Mathf.Clamp01(t);
        return t * t * t * (t * (t * 6f - 15f) + 10f);
    }

    // The arrow stands in the middle of the picture from the catch on: gone until there is something to click, or the player asks for it. The
    // hand is still turning as the chase ends, so its first moments are no asking.
    void Arrow()
    {
        if (Cursor.visible) return;
        var at = Mouse.current != null ? Mouse.current.position.ReadValue() : Vector2.zero;
        if (Time.unscaledTime - caughtAt < FrontRoomsTouchControls.TryAgainDelay) mouseAt = at;
        Cursor.visible = (words != null && words.Started) || (at - mouseAt).magnitude > Frame.y * ArrowTravel;
    }

    void OnApplicationFocus(bool focused)
    {
        if (!focused && step != Step.Off) Cursor.visible = true;
    }

    // ---------------------------------------------------------------- TRY AGAIN

    // The game's own test (FrontRooms3DGame.Update), read in the same frame after it; both reads are kept for the frame.
    bool Pressed() => FrontRoomsInput.RetryHold == FrontRoomsInput.Retry.Taken ? FrontRoomsInput.RetryPressed : FrontRoomsInput.ReadFrame().RestartDown
        || (Time.unscaledTime - caughtAt >= FrontRoomsTouchControls.TryAgainDelay && FrontRoomsInput.ReadPadMenu().Confirm);

    // The press is the game's: its unseen card lifts and the scene reloads a few frames on. Our words leave with it and the picture stands; before
    // the stage ran nothing more is begun, so the reload does not wait for us.
    void Leave()
    {
        leaving = true;
        if (FrontRoomsInput.RetryHold == FrontRoomsInput.Retry.Taken)
        {
            try
            {
                picture.LetGo();
                FrontRoomsCaughtTvReturn.Begin(transform, picture, stage, words, card, frame, since);
                picture = null;   // all of it is the way back's now
                stage = null;
                words = null;
                step = Step.Left;
                enabled = false;
                return;
            }
            catch (Exception e)
            {
                // It could not begin: TRY AGAIN is the game's own again, the next press restarts as ever.
                Debug.LogException(e);
                FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.None;
                leaving = false;
                return;
            }
        }
        if (words != null) words.Lift();
        if (step == Step.Stage) return;
        if (picture != null) picture.LetGo();
        TakingWide = false;
        step = Step.Left;
    }

    // A click on our line, raised by the EventSystem (it runs first, at -1000): the game reads a RESTART press in this same frame.
    void TryAgain()
    {
        if (leaving) return;
        if (FrontRoomsInput.RetryHold == FrontRoomsInput.Retry.Taken) { Leave(); return; }
        FrontRoomsInput.SetVirtualSnapshot(new FrontRoomsInput.FrameSnapshot(Vector2.zero, Vector2.zero, restartDown: true));
        pressSent = true;
    }

    // One frame only: left on, it would hold every key of the next run.
    void ForgetPress()
    {
        if (!pressSent) return;
        pressSent = false;
        FrontRoomsInput.ClearVirtualSnapshot();
    }

    // ---------------------------------------------------------------- the way back

    // Something is missing or broke: today's card for the rest of this catch. After TRY AGAIN never: what stands holds until the reload.
    void Fail()
    {
        if (leaving) { step = Step.Left; return; }
        GiveBack();
        Cursor.visible = true;
    }

    // Today's card, whole and at rest by now, the game camera as it was, and nothing of ours.
    void GiveBack()
    {
        if (card != null)
        {
            card.alpha = 1f;
            card.blocksRaycasts = true;
        }
        Release();
    }

    void Release()
    {
        step = Step.Off;
        enabled = askedWay = false;
        if (Current == this) Current = null;
        if (FrontRoomsInput.RetryHold == FrontRoomsInput.Retry.Taken) FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.None;
        ForgetPress();
        ForgetApproach();
        // The quad and the camera first: whatever happens below, the game shows again. Then every object under us, also what a part
        // that could not be built left behind.
        if (picture != null) picture.Dispose();
        picture = null;
        foreach (Transform part in transform) Destroy(part.gameObject);
        if (words != null) words.Dispose();
        words = null;
        if (stage != null) stage.Dispose();
        stage = null;
    }

    // ---------------------------------------------------------------- the warm-up

    /// <summary>
    /// A set's first draw builds its pipelines. Once a launch, while the startup curtain is still fully black, each set is built, drawn once, small and
    /// unseen, and thrown away, one a frame: the curtain waits for three quiet frames anyway. If it lifts earlier, or there is none, the rest falls
    /// on the first catch, whose first frames stand still. The title itself never waits for this.
    /// </summary>
    sealed class Warmer : MonoBehaviour
    {
        /// <summary>The curtain's silence follows its black: 1 while nothing of the scene shows.</summary>
        internal static bool Dark => FrontRoomsCurtainSilence.Level >= 1f;

        int next;

        void LateUpdate()
        {
            var set = next++;
            if (set > (int)FrontRoomsCaughtTvSet.Office || !Dark || !FrontRoomsCaughtTvStage.Warm((FrontRoomsCaughtTvSet)set)) Destroy(gameObject);
        }
    }
}
