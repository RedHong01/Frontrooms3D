using UnityEngine;

/// <summary>
/// Where every touch control sits, in points with the origin at the bottom-left
/// of the screen. The touch state machine hit-tests against it and the view draws
/// from it, so a control is always pressed where it is drawn.
///
/// Gameplay controls hang off the safe area (the Figma phone master at
/// 874 × 402 pt with insets L 62 / R 62 / B 21 puts the stick's rest at
/// (150, 112) bottom-up, USE at (740, 140) and pause at (784, 368)). Menus sit on
/// the frame centre, as in the Figma screen masters. Sizes scale with the
/// controls scale (CONTROLS SIZE × 1.4 on tablets); hit areas never shrink below
/// the Apple minimum of 44 pt. Layout follows the current window's safe area,
/// including a fold/unfold or side-by-side resize, without scaling touch targets.
///
/// The safe area it is given is the bleed safe area (FrontRoomsHandheld.DisplayShape):
/// iOS's, less a camera band iOS folded into it. A control that touches a camera or
/// a rounded corner gives way on its own (Red, 2026-10-24); each such control has a
/// ...Base position (before it gives way) so the view can animate the difference.
/// </summary>
public readonly struct FrontRoomsTouchLayout
{
    public readonly Vector2 Frame;
    public readonly float SafeLeft, SafeRight, SafeBottom, SafeTop;
    public readonly float Scale;
    public readonly bool Tablet;
    /// <summary>Android's back gesture lives on both long edges: a move touch never starts this close to them.</summary>
    public readonly float EdgeGuard;
    /// <summary>The settings sheet's foot kept for the prompt bar while a pad or a keyboard is in use (D3): its band over the home
    /// indicator; 0 with touch alone, where the list runs full bleed to the bottom edge.</summary>
    public readonly float SettingsFooter;
    /// <summary>The raised phone in points while the rules say raised, Rect.zero otherwise: since A91 (2026-12-06) its whole
    /// body's box with the glass (FrontRoomsPhone.BodyRect and ScreenRect over the point scale, at Lift 1; before, the glass
    /// alone). USE's BACK gives way to it with an 8 pt margin (A78: BUILD_BRIEF B8; GESTURE_SPEC section 8). Pause, back at the
    /// right bleed since 2026-12-11, is hidden where the phone's box meets it (PauseMeetsPhone, read by the touch layer from the
    /// phone's box at Lift 1 whatever its pose). The touch layer passes it each frame.</summary>
    public readonly Rect RaisedGlass;
    public Rect SafeRect => Rect.MinMaxRect(SafeLeft, SafeBottom, Frame.x - SafeRight, Frame.y - SafeTop);

    /// <summary><paramref name="leftHanded"/> is ignored: LEFT-HANDED is gone (Red, 2026-12-04 20:45: the stick is always on the
    /// left, the raised phone always at the right). It stays for the layout tests that still pass it. <paramref name="raisedGlass"/>
    /// is <see cref="RaisedGlass"/> (A78); the default, none, keeps every place as it was.</summary>
    public FrontRoomsTouchLayout(Vector2 framePoints, Rect safePoints, float scale, bool leftHanded, bool tablet, float edgeGuard, bool settingsFooter = false,
        Rect raisedGlass = default(Rect))
    {
        Frame = framePoints;
        SafeLeft = Mathf.Max(0f, safePoints.xMin);
        SafeBottom = Mathf.Max(0f, safePoints.yMin);
        SafeRight = Mathf.Max(0f, framePoints.x - safePoints.xMax);
        SafeTop = Mathf.Max(0f, framePoints.y - safePoints.yMax);
        Scale = Mathf.Clamp(scale, .6f, 2.2f);
        Tablet = tablet;
        EdgeGuard = edgeGuard;
        SettingsFooter = settingsFooter ? SafeBottom + SettingsFooterBand : 0f;
        RaisedGlass = raisedGlass.width > 0f && raisedGlass.height > 0f ? raisedGlass : Rect.zero;
    }

    // ------------------------------------------------------------- the stick
    public float StickRadius => 60f * Scale;
    public float ThumbRadius => 26f * Scale;
    public float StickDeadZone => .12f * StickRadius;
    /// <summary>Inside this the stick creeps (the slow gait); beyond it, it walks (Red, 2026-10-08).</summary>
    public float SlowRadius => 36f * Scale;
    /// <summary>The slow/walk edge moves this far either way, so a thumb resting on it never flickers between gaits.</summary>
    public float SlowHysteresis => 2f * Scale;
    /// <summary>The run line, 24 pt past the ring and drawn only ahead: crossing it runs, back inside the ring walks.</summary>
    public float RunLineRadius => 84f * Scale;
    /// <summary>How far the drawn thumb follows the finger ahead (or while running): just over the run line.</summary>
    public float RunThumbReach => 88f * Scale;
    /// <summary>A pull back past this (below the stick's centre) is the desktop S: it cancels a shot and ends a run.</summary>
    public float ShotBackDepth => .55f * StickRadius;

    /// <summary>Where the stick rests before it gives way to a camera or a rounded corner.</summary>
    public Vector2 StickRestBase
    {
        get
        {
            var inset = 28f + StickRadius;
            var x = SafeLeft + inset;
            return KeepInsideSafe(new Vector2(x, SafeBottom + 31f + StickRadius), StickRadius);
        }
    }

    /// <summary>Where the stick rests (the ghost) and where a FIXED stick lives.</summary>
    public Vector2 StickRest => FrontRoomsHandheld.ClearCircle(StickRestBase, StickRadius);

    /// <summary>The optional RUN button (Settings › RUN: BUTTON), above the stick's rest, before it gives way.</summary>
    public Vector2 SprintButtonCenterBase => KeepInsideSafe(StickRestBase + Vector2.up * (104f * Scale), SprintButtonHitRadius);
    /// <summary>The optional RUN button (Settings › RUN: BUTTON): above the stick's rest.</summary>
    public Vector2 SprintButtonCenter => FrontRoomsHandheld.ClearCircle(SprintButtonCenterBase, SprintButtonHitRadius);
    public float SprintButtonRadius => 28f * Scale;
    public float SprintButtonHitRadius => Mathf.Max(22f, 40f * Scale);

    // ------------------------------------------------------------------ USE
    public float UseRadius => 36f * Scale;
    public float UseHitRadius => Mathf.Max(22f, 44f * Scale);
    public float HoldRingRadius => 46f * Scale;

    /// <summary>USE before it gives way to a camera or a rounded corner.</summary>
    public Vector2 UseCenterBase
    {
        get
        {
            var inset = 28f + 44f * Scale;
            var x = Frame.x - SafeRight - inset;
            return KeepInsideSafe(new Vector2(x, SafeBottom + 75f + 44f * Scale), Mathf.Max(UseHitRadius, HoldRingRadius));
        }
    }

    public Vector2 UseCenter => FrontRoomsHandheld.ClearCircle(UseCenterBase, Mathf.Max(UseHitRadius, HoldRingRadius));

    // ------------------------------------------------------------------ the raised phone (A78, 2026-12-05)
    // No PHONE button any more (Red, 2026-12-04 20:39: "按钮不应该是Phone，而是直接在手机覆盖的区域作为trigger area"): the phone
    // is pushed aside from its own body and brought back from the right edge (FrontRoomsPhoneGesture; GESTURE_SPEC section 0).
    // What stays here is what gives way to the raised glass.

    /// <summary>How far USE's BACK keeps from the raised glass (BUILD_BRIEF B8; HP section 3.4), and pause from the phone's box
    /// before it hides (PauseMeetsPhone, 2026-12-11).</summary>
    public const float RaisedGlassMargin = 8f;

    /// <summary>A disc meets the raised glass and its 8 pt (BUILD_BRIEF B8: USE's BACK under the glass is not shown, so its hit is
    /// never reached; true on every device with the glass at the right edge).</summary>
    public bool MeetsRaisedGlass(Vector2 centre, float radius)
    {
        if (RaisedGlass.width <= 0f || RaisedGlass.height <= 0f) return false;
        var keep = Grow(RaisedGlass, RaisedGlassMargin);
        var nearest = new Vector2(Mathf.Clamp(centre.x, keep.xMin, keep.xMax), Mathf.Clamp(centre.y, keep.yMin, keep.yMax));
        return (nearest - centre).sqrMagnitude < radius * radius;
    }

    static Rect Grow(Rect r, float by) => Rect.MinMaxRect(r.xMin - by, r.yMin - by, r.xMax + by, r.yMax + by);

    /// <summary>
    /// USE as BACK in a close-up (EXAMINE, contract T2): moved to the lower right, clear of the transcript panel (y 64–280 pt
    /// from the top) and the framed plan, its hit circle touching the safe area's bottom and outer edges. On the phone that is
    /// (768, 337) from the top-left, its Ø88 hit spanning y 293–381; on the iPad (×1.4) the disc stays 11 pt off the glass.
    /// </summary>
    public Vector2 InspectBackCenterBase
    {
        get
        {
            var u = UseCenterBase;
            return KeepInsideSafe(new Vector2(u.x + 28f * Scale, SafeBottom + 44f * Scale), UseHitRadius);
        }
    }

    public Vector2 InspectBackCenter => FrontRoomsHandheld.ClearCircle(InspectBackCenterBase, UseHitRadius);

    /// <summary>The TEXT chip in a close-up (EXAMINE T6, 平面视觉 G10): the slot pause had when G10 was signed (pause is hidden in
    /// a close-up), over the panel's right end: centre (778, 28) from the top-left on the phone. Its hit is 44 pt square.</summary>
    public Vector2 TextChipCenterBase => new Vector2(Frame.x - SafeRight - 34f, Frame.y - SafeTop - 28f);
    public static readonly Vector2 TextChipSize = new Vector2(48f, 26f);
    /// <summary>Where the chip draws: a block in the corner, it keeps the HUD's 16 pt from a rounded corner and 12 pt from a cutout.</summary>
    public Vector2 TextChipCenter => FrontRoomsHandheld.ClearCornerBlock(new Rect(TextChipCenterBase - TextChipSize * .5f, TextChipSize)).center;
    public float TextChipHitSize => 44f;

    /// <summary>
    /// PH3's PHONE chip in a stored plan's close-up (教程设计 40 beat 1.1, 交互设计 12-03): under the framed plan, at the centre of
    /// the close-up's free rect (left of the transcript panel while it shows), level with BACK. That row is under the plan (a
    /// flat face fills the middle half of the height), above the home indicator, and clear of BACK, the TEXT chip and the panel.
    /// </summary>
    public Vector2 PhoneChipCenter
    {
        get
        {
            var free = FrontRoomsInspect.FreeScreenRect;
            var x = free.width > 0f ? free.center.x * Frame.x : SafeLeft + (Frame.x - SafeLeft - SafeRight) * .5f;
            return new Vector2(x, InspectBackCenter.y);
        }
    }

    /// <summary>
    /// The transcript panel in a close-up (EXAMINE T7, 平面视觉 G9): the right 36 % of the safe area, from 64 pt under the top (and
    /// at least 12 pt under the TEXT chip) down to 13 pt above BACK's hit circle; on the phone x 542–812, y 64–280 from the top.
    /// </summary>
    public Rect TranscriptPanel
    {
        get
        {
            var safeWidth = Frame.x - SafeLeft - SafeRight;
            var top = Mathf.Min(Frame.y - SafeTop - 64f, TextChipCenter.y - TextChipSize.y * .5f - 12f);
            return Rect.MinMaxRect(SafeLeft + safeWidth * .64f, InspectBackCenter.y + UseHitRadius + 13f, Frame.x - SafeRight, top);
        }
    }

    // ---------------------------------------------------------------- pause
    public float PauseSize => 32f;
    public float PauseHitSize => 44f;
    /// <summary>
    /// The pause control sits at the right bleed again since 2026-12-11 (Red, 交互设计's chat: "同时把这个给我移动到右边就像是之前一样，
    /// 现在变成左边了"): 28 pt from the window's right edge whatever the side insets, 34 pt under the top safe inset (on a tablet 44 and
    /// 44, <see cref="PauseBleed"/>), where it stood
    /// from 2026-10-24 to A91 (2026-12-06, the left bleed). It moves only for a camera or a rounded corner (<see cref="PauseCenter"/>),
    /// never for the phone: where the raised phone's box would meet it, it hides instead (<see cref="PauseMeetsPhone"/>).
    /// </summary>
    public Vector2 PauseCenterBase => new Vector2(
        Frame.x - PauseBleed,
        ClampCenter(Frame.y - SafeTop - (Tablet ? PauseBleed : 34f),
            SafeBottom + PauseHitSize * .5f,
            Frame.y - SafeTop - PauseHitSize * .5f));

    /// <summary>Pause's centre in from the right edge: 28 pt on a phone (the bleed); on a tablet 44 pt, and as far under the safe
    /// top, so its 32 pt keycap keeps 28 pt from both edges, as far in as the stick's ring (Red 2026-12-11 23:2x, the safe-area
    /// audit's 3B: on an iPad the keycap had stood 12 pt from the right and 18 from the top).</summary>
    public float PauseBleed => Tablet ? 44f : 28f;

    /// <summary>Where pause draws and takes its press: drawn in toward a rounded corner's centre until its hit circle keeps the
    /// HUD's 16 pt from the curve, out of a camera's 12 pt the shorter way (16 Pro 830.5, 355.3). The same with the phone up or
    /// down: A91's whole phone reaches the top edge on every iPhone, so no step aside clears it (the 12-06 sheet put pause on the
    /// body, past the top edge or near the middle, and Red asked for a fixed place); it hides there instead.</summary>
    public Vector2 PauseCenter => FrontRoomsHandheld.ClearCircle(PauseCenterBase, PauseHitSize * .5f, 12f, FrontRoomsHandheld.HudCornerGap);

    /// <summary>The phone's box in points (its glass and body at Lift 1) and its 8 pt meet pause's 44 pt square: while the phone
    /// is not away (raised, rising, going or under the thumb), pause hides and takes no touch, and comes back once the phone is
    /// gone (FrontRoomsTouchControls.PauseHidden). True on every iPhone, the Duo and the iPad mini 6; false on the 11 and 13 inch
    /// iPads at 100 %, where the body's top stays under the top band.</summary>
    public bool PauseMeetsPhone(Rect phone) =>
        phone.width > 0f && phone.height > 0f && PauseMeets(PauseCenter, Grow(phone, RaisedGlassMargin));

    /// <summary>Pause's 44 pt square overlaps <paramref name="r"/> (touching edges do not count).</summary>
    bool PauseMeets(Vector2 centre, Rect r)
    {
        var half = PauseHitSize * .5f;
        var ox = Mathf.Min(centre.x + half, r.xMax) - Mathf.Max(centre.x - half, r.xMin);
        var oy = Mathf.Min(centre.y + half, r.yMax) - Mathf.Max(centre.y - half, r.yMin);
        return ox > .001f && oy > .001f;
    }

    /// <summary>The read-only top band (zone, key, pause): touches starting above it never move or look.</summary>
    public float TopBandBottom => Frame.y - SafeTop - 64f;

    // ----------------------------------------------------------------- zones
    public bool InMoveZone(Vector2 p)
    {
        if (p.y >= TopBandBottom || p.y < SafeBottom) return false;
        if (p.x < EdgeGuard || p.x > Frame.x - EdgeGuard) return false;
        var mid = Frame.x * .5f;
        return p.x < mid;
    }

    public bool InLookZone(Vector2 p)
    {
        if (p.y >= TopBandBottom) return false;
        var mid = Frame.x * .5f;
        return p.x >= mid;
    }

    /// <summary>A floating stick's centre for a touch at <paramref name="finger"/>: the finger, kept far enough from the screen edges that the ring stays on screen, and clear of a camera or rounded corner.</summary>
    public Vector2 FloatingOrigin(Vector2 finger)
    {
        var r = StickRadius;
        return FrontRoomsHandheld.ClearCircle(KeepInsideSafe(finger, r), r);
    }

    Vector2 KeepInsideSafe(Vector2 point, float radius) => new Vector2(
        ClampCenter(point.x, SafeLeft + radius, Frame.x - SafeRight - radius),
        ClampCenter(point.y, SafeBottom + radius, Frame.y - SafeTop - radius));

    static float ClampCenter(float value, float min, float max) => min <= max ? Mathf.Clamp(value, min, max) : (min + max) * .5f;

    // ----------------------------------------------------------------- menus
    public Vector2 Center => Frame * .5f;

    /// <summary>The phone master's 750 pt column whenever the safe area holds it (the signed Figma 2528:5403); narrower
    /// windows keep 8 pt each side.</summary>
    public float MenuWidth => Mathf.Min(750f, Mathf.Max(1f, SafeRect.width >= 750f ? SafeRect.width : SafeRect.width - 16f));
    public bool CompactMenus => MenuWidth < 700f;
    public float MenuVerticalScale => Mathf.Min(1f, Mathf.Max(.01f, (SafeRect.height - 24f) / (CompactMenus ? 384f : 344f)));
    public Vector2 MenuCenter => new Vector2(Frame.x * .5f,
        ClampCenter(Center.y, SafeBottom + 173f * MenuVerticalScale, Frame.y - SafeTop - 171f * MenuVerticalScale));

    /// <summary>Authored menu spacing in current-window points. Only vertical spacing compresses on short windows;
    /// controls and text keep their point size. Compact views reflow wide content separately.</summary>
    public Vector2 FromMaster(float x, float yFromTop) => MenuCenter + new Vector2(x - 437f, (201f - yFromTop) * MenuVerticalScale);

    // A compact legend can wrap to five lines. Reserve its space above the actions;
    // short wide windows keep both 44 pt button rows above the bottom safe inset: QUIT TO TITLE
    // hangs max(48, 56 × scale) under the row, and its hit area reaches 22 pt below its centre.
    public Vector2 PauseActionsCenter
    {
        get
        {
            var point = FromMaster(437f, CompactMenus ? 326f : 290f);
            point.y = Mathf.Max(point.y, SafeBottom + 22f + Mathf.Max(48f, 56f * MenuVerticalScale));
            return point;
        }
    }

    public const float ChipHeight = 40f;
    public const float ChipHitHeight = 44f;

    // ---------------------------------------------------------- the caught card
    // 平面视觉's FIX_CARD_VL217 §F4 (2026-12-11, VL577) with TR5's alarm log: the card has its own column rule and vertical scale.

    /// <summary>The caught card keeps its four numbers in one row down to a 600 pt column (the iPhone SE's 651, the mini's 696; the
    /// widest label, de SCHLÜSSEL GENOMMEN, is 136 pt in Bayon 17); under it (narrow iPad windows) two rows.</summary>
    public bool CaughtTwoRows => MenuWidth < 600f;
    /// <summary>MenuVerticalScale's rule over the caught card's own span: 344 with one row of numbers (the menus' span), 446 with two.</summary>
    public float CaughtScale => Mathf.Min(1f, Mathf.Max(.01f, (SafeRect.height - 24f) / (CaughtTwoRows ? 446f : 344f)));
    /// <summary>CAUGHT's box top on the master (y from the top).</summary>
    public const float CaughtTitleTop = 40f;
    /// <summary>The log's line pitch (pt). It never squeezes: only the log's place follows the master.</summary>
    public const float CaughtLogPitch = 21f;
    /// <summary>A window too short for §F4's places (none of the phones and tablets it checks) keeps at least these gaps (pt): the
    /// sentence's text to the log's first line box, the log's last line box to TRY AGAIN's chip.</summary>
    public const float CaughtLogGapMin = 2f, CaughtActionGapMin = 8f;
    /// <summary>With a log, TRY AGAIN's touch area keeps at least this far above the safe bottom, and a raised card keeps CAUGHT's
    /// box at least this far under the safe top (pt).</summary>
    public const float CaughtFootClear = 8f, CaughtTopClear = 10f;

    /// <summary>The caught card as laid out for its sentence and its alarm log (Caught).</summary>
    public readonly struct CaughtCard
    {
        /// <summary>The card's centre line, the master's y 201 on screen and the card's vertical scale; the sentence's centre, the
        /// log's top (its first line box) and TRY AGAIN's centre (points from the bottom).</summary>
        public readonly float X, Y, Scale, Sentence, LogTop, Action;

        public CaughtCard(float x, float y, float scale, float sentence, float logTop, float action)
        {
            X = x;
            Y = y;
            Scale = scale;
            Sentence = sentence;
            LogTop = logTop;
            Action = action;
        }

        /// <summary>A master point on this card: FromMaster with the card's own place and scale.</summary>
        public Vector2 At(float x, float yFromTop) => new Vector2(X + x - 437f, Y + (201f - yFromTop) * Scale);
    }

    /// <summary>
    /// The caught card for its sentence as drawn (pt) and TR5's alarm log in rows (CaughtLogPitch apart; 0 for no log), on §F4's
    /// master places. One row of numbers: the rule at 196; with a log the sentence at 222, the log's first line at 251, TRY AGAIN 43
    /// under the last line (336 / 315 / 294 for three / two / one); without one today's sentence 235 and TRY AGAIN 300. Two rows:
    /// the rule at 256, the sentence at 288, the log from 328, TRY AGAIN 43 under the last line (338 without a log). Every place
    /// follows the master through the card's own centre and CaughtScale; the log's pitch does not. A window shorter than §F4 checks
    /// keeps CaughtLogGapMin and CaughtActionGapMin, raises the card so TRY AGAIN's touch area clears the safe bottom by
    /// CaughtFootClear (CAUGHT's box stays CaughtTopClear under the safe top), and presses the scale only if it still does not fit.
    /// </summary>
    public CaughtCard Caught(float sentenceHeight, int logRows)
    {
        var two = CaughtTwoRows;
        var scale = CaughtScale;
        var log = logRows > 0;
        var sentenceAt = two ? 288f : log ? 222f : 235f;
        var firstAt = two ? 328f : 251f;
        var actionAt = log ? firstAt + CaughtLogPitch * (logRows - 1) + 43f : two ? 338f : 300f;
        var logHeight = CaughtLogPitch * Mathf.Max(0, logRows);
        if (log)
        {
            // CAUGHT's box top to TRY AGAIN's touch bottom at the least gaps (pt below the sentence's centre) against the room.
            var least = sentenceHeight * .5f + CaughtLogGapMin + logHeight + CaughtActionGapMin + ChipHeight * .5f + ChipHitHeight * .5f;
            var span = sentenceAt - CaughtTitleTop;
            var room = SafeRect.height - CaughtTopClear - CaughtFootClear;
            if (span * scale + least > room) scale = Mathf.Max(.01f, (room - least) / span);
        }
        var y = ClampCenter(Center.y, SafeBottom + 173f * scale, Frame.y - SafeTop - 171f * scale);
        var sentence = y + (201f - sentenceAt) * scale;
        var action = y + (201f - actionAt) * scale;
        var logTop = y + (201f - firstAt) * scale + CaughtLogPitch * .5f;
        if (log)
        {
            logTop = Mathf.Min(logTop, sentence - sentenceHeight * .5f - CaughtLogGapMin);
            action = Mathf.Min(action, logTop - logHeight - CaughtActionGapMin - ChipHeight * .5f);
            var lowest = action - ChipHitHeight * .5f - CaughtFootClear;
            var top = y + (201f - CaughtTitleTop) * scale;
            var lift = Mathf.Clamp(SafeBottom - lowest, 0f, Mathf.Max(0f, Frame.y - SafeTop - CaughtTopClear - top));
            y += lift;
            sentence += lift;
            logTop += lift;
            action += lift;
        }
        return new CaughtCard(Frame.x * .5f, y, scale, sentence, logTop, action);
    }

    // The settings sheet (Figma: a 742 × 369 card at 66, 10 on the phone master). Red, 2026-10-24: one black frosted
    // sheet whose list runs full bleed to the bottom edge, its last row scrolling clear of the home indicator
    // (SettingsBottomInset); the heading keeps 10 pt under the safe top, as on the master. A tablet's sheet is wider
    // (SETTINGS_MOTION.md, Platforms): the phone's list beside a picture column, as the desktop's columns 1-7 and 9-12.
    // Red 2026-12-11 23:2x, the safe-area audit (交互设计's chat, "按推荐：1B、2、3B"): on a tablet (the iPads, the Duo's inner
    // display) the sheet keeps one frame on every side, 6 % of the view's height (32-64 pt; the heading had stood 18 pt under the top
    // edge with 32-162 pt at the sides), its sides never narrower than the phone's card in a narrow window (1B); on a phone the card
    // never reaches past the safe area, so its words keep 28 pt inside it, as on the 16 Pro (the 742 pt card left the 13 mini's
    // words 9 pt from its safe edge, the 15 Pro's 20) (2). research/interaction/duo/rounded_corners/README.md section 6.
    public Vector2 SettingsCardSize
    {
        get
        {
            if (Tablet)
            {
                var frame = SettingsTabletFrame;
                var width = Mathf.Min(SettingsTabletCardWidth, Mathf.Max(Mathf.Min(742f, Frame.x - 16f), Frame.x - 2f * frame));
                return new Vector2(Mathf.Max(1f, width), Mathf.Max(1f, Frame.y - SafeTop - frame));
            }
            var phone = Mathf.Min(742f, Mathf.Min(Frame.x - 16f, Frame.x - 2f * Mathf.Max(SafeLeft, SafeRight) - 8f));
            return new Vector2(Mathf.Max(1f, phone), Mathf.Max(1f, Frame.y - SafeTop - 10f));
        }
    }
    /// <summary>A tablet sheet's frame on every side (1B, 2026-12-11): 6 % of the view's height, 32 to 64 pt.</summary>
    public float SettingsTabletFrame => Mathf.Clamp(Mathf.Round(Frame.y * .06f), 32f, 64f);
    public const float SettingsTabletCardWidth = 1100f;
    /// <summary>The list's widest: the phone master's whole sheet less its margins (710 pt with the open row's bar, SETTINGS_MOTION.md).</summary>
    public const float SettingsListWidest = 694f;
    public Vector2 SettingsCardCenter => new Vector2(Frame.x * .5f, SettingsCardSize.y * .5f);
    /// <summary>How far above the bottom edge the list's last row can scroll: clear of the home indicator (with the prompt bar's
    /// footer the list already ends above it).</summary>
    public float SettingsBottomInset => SettingsFooter > 0f ? 8f : SafeBottom + 8f;
    /// <summary>The prompt bar's band at the sheet's foot (D3, research/interaction/device_prompts/10_research.md §3): its 20 pt
    /// glyphs with 12 pt above and below.</summary>
    public const float SettingsFooterBand = 44f;
    public bool SettingsSingleColumn => SettingsCardSize.x < 700f;
    public const float SettingsRowHeight = 44f;
    public const float SettingsColumnWidth = 337f;
    /// <summary>The LANGUAGE strip's metrics on this device (平面视觉's keychains, 2026-10-31): 64 pt rows on a phone, 70 on a tablet.</summary>
    public static FrontRoomsLanguageStrip.Metrics LanguageMetrics => FrontRoomsHandheld.IsTablet ? FrontRoomsLanguageStrip.Tablet : FrontRoomsLanguageStrip.Phone;
    /// <summary>A row's height in the sheet: SettingsRowHeight, except LANGUAGE, which is as tall as its strip.</summary>
    public static float SettingsRowHeightOf(FrontRoomsSettingsMenu.Row row) =>
        row != null && row.Kind == FrontRoomsSettingsMenu.Kind.Language ? LanguageMetrics.Row : SettingsRowHeight;

    /// <summary>The sheet's head above its list (Red 12-11, option b of the header sheet: SETTINGS on its own line at Bayon 34, a
    /// keyline, the tabs under it; 52 pt when SETTINGS shared the tab row at Bayon 17).</summary>
    public const float SettingsHeadHeight = 88f;

    public Rect SettingsColumn(int column)
    {
        var card = SettingsCardSize;
        var c = SettingsCardCenter;
        var width = SettingsSingleColumn ? card.x - 48f : (card.x - 68f) * .5f;
        var left = c.x - card.x * .5f + 24f + (SettingsSingleColumn ? 0 : column) * (width + 20f);
        var top = c.y + card.y * .5f - SettingsHeadHeight;
        var bottom = c.y - card.y * .5f + SettingsFooter;
        return new Rect(left, bottom, Mathf.Max(1f, width), Mathf.Max(1f, top - bottom));
    }

    /// <summary>
    /// The tabbed sheet (Red, 2026-10-24; Figma 3688:7842 H1–H6): the list of the open tab, every row of which opens in place
    /// and explains itself (SETTINGS_MOTION.md). The phone's list takes the whole sheet; a tablet's sheet keeps a column on the
    /// right for pictures only (the live game on GRAPHICS), as the desktop does. A sheet under 700 pt (the Duo's outer display)
    /// has the list alone.
    /// </summary>
    public bool SettingsPictures => Tablet && !SettingsSingleColumn;
    /// <summary>The picture column's width: what the sheet has beyond the widest list, at least the old 256 pt column.</summary>
    public float SettingsDetailWidth => SettingsPictures ? Mathf.Max(Mathf.Round((742f - 68f) * .38f), SettingsCardSize.x - 68f - SettingsListWidest) : 0f;

    public Rect SettingsListRect
    {
        get
        {
            var card = SettingsCardSize;
            var c = SettingsCardCenter;
            var left = c.x - card.x * .5f + 24f;
            var width = SettingsPictures ? card.x - 48f - 20f - SettingsDetailWidth : card.x - 48f;
            var top = c.y + card.y * .5f - SettingsHeadHeight;
            var bottom = c.y - card.y * .5f + SettingsFooter;
            return new Rect(left, bottom, Mathf.Max(1f, width), Mathf.Max(1f, top - bottom));
        }
    }

    public Rect SettingsDetailRect
    {
        get
        {
            var list = SettingsListRect;
            return new Rect(list.xMax + 20f, list.y, SettingsDetailWidth, list.height);
        }
    }

    public static bool Contains(Vector2 center, float radius, Vector2 p) => (p - center).sqrMagnitude <= radius * radius;

    public static bool Contains(Vector2 center, Vector2 size, Vector2 p) =>
        Mathf.Abs(p.x - center.x) <= size.x * .5f && Mathf.Abs(p.y - center.y) <= size.y * .5f;
}
