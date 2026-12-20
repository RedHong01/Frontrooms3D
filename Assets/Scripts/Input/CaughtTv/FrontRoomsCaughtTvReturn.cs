using System;
using UnityEngine;
using UnityEngine.InputSystem;
using Object = UnityEngine.Object;

/// <summary>
/// The way back: what TRY AGAIN looks like on the caught TV (Red 2026-12-20: "the set changes channel, then it becomes the endless rooms of the start,
/// the camera goes the other way, back into the TV, and the whole thing in reverse"). The words leave as they came, the last first. The set goes
/// through its channels: 04 an empty office, 61 the furniture sale of the game's own station, a plain cut to that station's ident, a still card by
/// nature: the scene reloads under it. Then 00: the new run's first room, live from the new game camera, drawn wider as at the catch. The camera
/// goes back onto the glass, the tube flattens, the colour comes last, and the game's own frame has the screen.
/// It takes the stage, the words and the quad over from <see cref="FrontRoomsCaughtTv"/> and lives across the reload. The restart stays the game's
/// own: it gets its RESTART press (<see cref="FrontRoomsInput.RetryHold"/>) once the ident stands, and reads no input until the room is the player's.
/// Any press on the way hurries it. A press before the words have come, Reduce Motion, or a part missing: the restart as ever, at once.
/// </summary>
[AddComponentMenu("")]
[DefaultExecutionOrder(2000)]
internal sealed class FrontRoomsCaughtTvReturn : MonoBehaviour
{
    // Seconds since the press: each picture's change begins; a change is four steps of a thirtieth.
    const float OfficeAt = .10f, SaleAt = .70f, IdentAt = 1.35f, Change = 4f / 30f, AskAt = IdentAt + .07f;
    // The ident stands at least this long over the new run, whose first frames are its slowest; then the room rests, then the push, then the hand-over.
    const float Settle = .35f, Rest = .30f, Push = 2.1f, Over = .30f;
    const int SettleFrames = 5;
    // A press on the way: what is left runs this much faster.
    const float Hurry = 3.5f;
    // No new run in this time (the scene did not load), or the room not the player's this long after it came (a frame that never arrives): the way back
    // ends where it is. Nothing may keep the player's input.
    const float Patience = 20f, Longest = 8f;

    // The pictures' levels, evened so that a change of channel is no flash; the set's light on its room follows them slowly.
    enum Shown { Catch, Office, Sale, Ident, Room }
    static readonly float[] Gains = { 1f, 1.35f, .42f, 1.45f, 1f }, Glows = { 1f, .95f, 1.05f, .70f, 1.05f };

    const string Folder = "Input/CaughtTv/Channels/";
    // The knob's clunk and the burst of static (asked of the sound line 2026-12-20); silent while the banks do not have it.
    const string ChangeSound = "event:/Screen/ChannelChange";
    static FrontRoomsCaughtTvReturn current;
    static Texture2D office, sale, ident;
    static readonly Texture2D[] Numbers = new Texture2D[3];

    FrontRoomsCaughtTvPicture picture;
    FrontRoomsCaughtTvStage stage;
    FrontRoomsCaughtTvWords words;
    CanvasGroup card;
    FrontRooms3DGame game;
    Vector2Int frame;
    float held, r, load = -1f, arrivedFor, over, askedAt, glow = 1f, mixFrom = -1f;
    int arrived, beganIn;
    bool asked, hurried, steady;
    Shown heard;

    // ---------------------------------------------------------------- before

    /// <summary>The channels' pictures are there (they are small and in Resources; read once, while the words come). False: the restart as ever.</summary>
    internal static bool Ready()
    {
        if (office == null) office = Resources.Load<Texture2D>(Folder + "office");
        if (ident == null) ident = Resources.Load<Texture2D>(Folder + "ident");
        sale = Resources.Load<Texture2D>(Folder + "sale_" + FrontRoomsLanguage.Current.Code);
        if (sale == null) sale = Resources.Load<Texture2D>(Folder + "sale_en");
        if (office == null || ident == null || sale == null) return false;
        if (Numbers[0] == null) Numbers[0] = Number("04");
        if (Numbers[1] == null) Numbers[1] = Number("61");
        if (Numbers[2] == null) Numbers[2] = Number("00");
        return true;
    }

    /// <summary>TRY AGAIN: everything of the caught screen is ours from here on. held = its clock at the press; card = today's card, unseen.</summary>
    internal static void Begin(Transform from, FrontRoomsCaughtTvPicture picture, FrontRoomsCaughtTvStage stage, FrontRoomsCaughtTvWords words, CanvasGroup card, Vector2Int frame, float held)
    {
        var go = new GameObject("Caught TV way back");
        DontDestroyOnLoad(go);
        while (from.childCount > 0) from.GetChild(0).SetParent(go.transform, true);
        go.AddComponent<Early>();
        var back = go.AddComponent<FrontRoomsCaughtTvReturn>();
        back.picture = picture;
        back.stage = stage;
        back.words = words;
        back.card = card;
        back.frame = frame;
        back.held = held;
        back.steady = stage.Steady;
        back.beganIn = Time.frameCount;
        current = back;
        FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.Still;
        Cursor.visible = false;
    }

    /// <summary>A run has started: the one the way back leads into, when there is one.</summary>
    internal static void NewRun(FrontRooms3DGame owner)
    {
        if (current != null && current.asked) current.game = owner;
    }

    // ---------------------------------------------------------------- the way

    // Before the game's Update: the field of view we widened is the game's again.

    [DefaultExecutionOrder(-950)]
    sealed class Early : MonoBehaviour
    {
        void Update() { if (current != null && current.picture != null) current.picture.Unfeed(); }
    }

    void LateUpdate()
    {
        try { if (Advance()) End(); }
        catch (Exception e)
        {
            Debug.LogException(e);
            End();
        }
    }

    // True once the game has the screen.
    bool Advance()
    {
        if (Time.frameCount == beganIn) return false;
        if (game == null && Cursor.visible) Cursor.visible = false;   // the new run locks it itself
        if (Pressed()) hurried = true;
        r += Mathf.Min(Time.deltaTime, .1f) * (hurried && load >= 0f ? Hurry : 1f);
        if (hurried && !asked) r = Mathf.Max(r, AskAt);

        // The restart, under the ident: the game reads the press in its next Update, then nothing.
        if (!asked && r >= AskAt)
        {
            asked = true;
            askedAt = Time.realtimeSinceStartup;
            FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.Given;
        }
        else if (asked && FrontRoomsInput.RetryHold == FrontRoomsInput.Retry.Given) FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.Still;
        if (asked && game == null && Time.realtimeSinceStartup - askedAt > Patience)
        {
            Debug.LogWarning("[caught tv] no new run " + Patience + " s after TRY AGAIN: the way back ends here");
            return true;
        }

        if (game != null && (over += Mathf.Min(Time.deltaTime, .1f)) > Longest)
        {
            Debug.LogWarning("[caught tv] the way back took over " + Longest + " s: the room is the player's now");
            return true;
        }

        // The new run: its camera, a few frames to settle, then its first room is on.
        if (game != null && load < 0f)
        {
            var view = game.BackdropCamera;
            if (view != null)
            {
                if (arrived++ == 0) picture.Rebind(view);
                arrivedFor += Mathf.Min(Time.deltaTime, .1f);
                if (arrived >= SettleFrames && (arrivedFor >= Settle || hurried) && !FrontRoomsWarmPass.Running)
                {
                    // Its room on the glass from the frame after its camera has drawn it once, wide.
                    if (picture.Feeding && picture.Taken) load = r;
                    else picture.Feed(stage.WideFov(view.fieldOfView));
                }
            }
        }

        var now = load >= 0f ? Shown.Room : r >= IdentAt ? Shown.Ident : r >= SaleAt ? Shown.Sale : r >= OfficeAt ? Shown.Office : Shown.Catch;
        if (now != heard && now != Shown.Ident) Clunk();
        heard = now;
        var pushAt = load + Change + Rest;
        var push = now == Shown.Room ? Mathf.Clamp01((r - pushAt) / Push) : 0f;
        var mix = 1f;
        if (push >= 1f)
        {
            // The same camera at its own field again: that frame and ours are one picture, and the next belongs to the player.
            if (frame != FrontRoomsCaughtTv.Frame || !picture.TakeLive(frame)) return true;
            if (picture.Taken)
            {
                if (mixFrom < 0f) mixFrom = r;
                mix = 1f - Smoother((r - mixFrom) / Over);
                if (mix <= 0f) return true;
            }
        }
        else if (now == Shown.Room) picture.Feed(stage.WideFov(game.BackdropCamera.fieldOfView));

        if (words != null) words.Undeal(r);
        glow = Mathf.Lerp(glow, Glows[(int)now], 1f - Mathf.Exp(-Time.deltaTime / .05f));
        // The camera eases out of whatever move it was in.
        stage.ShootBack(held + .35f * (1f - Mathf.Exp(-r / .35f)), push, r, On(now), glow);
        picture.ShowBack(stage.Out, mix, stage.Colour, r);
        return false;
    }

    // What the set shows now.
    FrontRoomsCaughtTvStage.Channel On(Shown now)
    {
        var from = now == Shown.Room ? load : now == Shown.Ident ? IdentAt : now == Shown.Sale ? SaleAt : OfficeAt;
        var t = r - from;
        // The station goes from its sale to its ident by a plain cut. REDUCE FLASHING, REDUCE SCREEN EFFECTS: every change is one.
        var changes = now != Shown.Ident && now != Shown.Catch && !steady;
        var rolls = 1f - Mathf.Clamp01((t - Change * .5f) / .24f);
        var number = now == Shown.Office ? 0 : now == Shown.Room ? 2 : 1;
        var on = now == Shown.Ident ? r - SaleAt : t;
        return new FrontRoomsCaughtTvStage.Channel
        {
            Now = Picture(now), NowWide = now == Shown.Room || now == Shown.Catch, Gain = Gains[(int)now],
            Old = Picture(now == Shown.Catch ? now : now - 1), OldWide = now <= Shown.Office, OldGain = Gains[Mathf.Max(0, (int)now - 1)],
            OldSunk = now <= Shown.Office,
            Change = changes && t < Change - .001f ? Mathf.Clamp01(t / Change) : -1f,
            Roll = changes && t >= Change * .5f ? .20f * rolls * rolls : 0f,
            Seed = (int)now * 31f + 5f,
            Number = now == Shown.Catch ? null : Numbers[number],
            NumberSeen = on < .10f ? 0f : 1f - Mathf.Clamp01((on - (now == Shown.Room ? .75f : 1.15f)) / .25f),
        };
    }

    Texture Picture(Shown s)
    {
        switch (s)
        {
            case Shown.Office: return office;
            case Shown.Sale: return sale;
            case Shown.Ident: return ident;
            default: return picture.Wide;
        }
    }

    static bool Pressed()
    {
        return FrontRoomsInput.RetryPressed || FrontRoomsInput.PressedKeyPath(Keyboard.current, Mouse.current) != null || FrontRoomsInput.PressedPadPath(Gamepad.current) != null;
    }

    static void Clunk()
    {
        if (!FMODUnity.RuntimeManager.IsInitialized || FMODUnity.RuntimeManager.StudioSystem.getEvent(ChangeSound, out _) != FMOD.RESULT.OK) return;
        FrontRooms.Audio.FrontRoomsFmod.OneShot2D(ChangeSound);
    }

    static float Smoother(float t)
    {
        t = Mathf.Clamp01(t);
        return t * t * t * (t * (t * 6f - 15f) + 10f);
    }

    // The channel's number as an old set draws it: five by seven blocks, at the top right of the glass (the words' sheet, a third of its size).
    static Texture2D Number(string digits)
    {
        const int w = 640, h = 360, block = 4, right = 515, top = 32;
        var ink = new byte[w * h];
        for (var d = 0; d < digits.Length; d++)
        {
            var rows = Shape(digits[d]);
            for (var y = 0; y < 7 * block; y++)
                for (var x = 0; x < 5 * block; x++)
                    if ((rows[y / block] >> (4 - x / block) & 1) != 0) ink[(h - 1 - top - y) * w + right - (digits.Length - d) * 6 * block + block + x] = 235;
        }
        var t = new Texture2D(w, h, TextureFormat.Alpha8, false) { name = "Caught TV channel " + digits, wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.DontSave };
        t.LoadRawTextureData(ink);
        t.Apply(false, true);
        return t;
    }

    static int[] Shape(char c)
    {
        switch (c)
        {
            case '1': return new[] { 4, 12, 4, 4, 4, 4, 14 };
            case '4': return new[] { 2, 6, 10, 18, 31, 2, 2 };
            case '6': return new[] { 6, 8, 16, 30, 17, 17, 14 };
            default: return new[] { 14, 17, 19, 21, 25, 17, 14 };
        }
    }

    // ---------------------------------------------------------------- after

    void End()
    {
        enabled = false;
        // Before the reload came (it failed, or something broke): today's card, so there is a way on.
        if (card != null)
        {
            card.alpha = 1f;
            card.blocksRaycasts = true;
            Cursor.visible = true;
        }
        if (current == this) current = null;
        Destroy(gameObject);
    }

    void OnDestroy()
    {
        if (current == this) current = null;
        FrontRoomsInput.RetryHold = FrontRoomsInput.Retry.None;
        if (picture != null) picture.Dispose();
        if (words != null) words.Dispose();
        if (stage != null) stage.Dispose();
        picture = null;
        words = null;
        stage = null;
    }
}
