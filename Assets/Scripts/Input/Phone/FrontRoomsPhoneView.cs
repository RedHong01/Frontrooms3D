using System;
using System.Collections;
using System.Collections.Generic;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.InputSystem;
using UnityEngine.UI;

/// <summary>
/// The raised phone on screen (交互设计, 2026-12-04; research/interaction/phone/20_design.md D6-D8): a screen-space layer, on a
/// handheld at the safe area's right edge (A78, option A: Red 2026-12-04 20:35 "肯定是手机要在右侧，因为移动虚拟摇杆一直在左侧") and
/// on a desktop at the right too (Red 2026-12-05 08:07:22 "右边 + D2": 游戏视觉's place, the body's right edge h / 16 from the
/// frame's right edge and a third of the body below the glass in view; DesktopFitDot), drawn at the display's native
/// resolution after upscaling, never shrinking with field of view. It is set aside to the right edge and brought back on a
/// second axis of Lift (A78, the aside axis: GESTURE_SPEC section 5; D2, the desktop's keys too, since that same answer),
/// where 游戏视觉's body shows the screen this view hands it (RaisedScreen) while the phone moves, and this layer stands only
/// at Lift 1. Its
/// screen is 平面视觉 · 信息设计's fixed dot grid (PHONE_SCREEN_SPEC.md sections 3-7): 144 x 192 dots on every platform,
/// one dot P screen pixels, PHONE TEXT SIZE scaling P and never the count (section 3.2). On a change the reference
/// renderer's screens (FrontRoomsPhoneScreens) draw into a dot mask (FrontRoomsPhoneCanvas), uploaded as an R8 texture and
/// shown by one RawImage over the glass through 游戏视觉's FrontRooms/PhoneDots, which shades the dots, lays the annunciator
/// strip (FrontRoomsPhoneStrip: the battery's 8 bars, the 1990 date MM-DD-90, the printed NO SVC) over rows 0-11 and gives
/// looks A and B (section 10.2). Under 游戏视觉's 3D body (DrawBezel false) its panel draws the field, the backlight, the
/// dead glass and the look under the layer; with no body a flat placeholder handset and field stand in (DrawBezel true).
/// The docked phone's screen is drawn the same way for their cradle (DockedScreen, StripTexture). The content: Map, Notes,
/// Documents, the reader; soft keys MAP · NOTES · DOCS at the bottom.
///
/// Above the HUD (sorting order 50), under the touch controls (490) and every menu (100 and up); hidden under the pause
/// sheet and in a close-up. Nothing here reads, shows or varies with the Relay (rule 11).
/// </summary>
[AddComponentMenu("")]
public sealed class FrontRoomsPhoneView : MonoBehaviour
{
    // =================================================================== the contract's statics
    // [Preserve] on each one 游戏视觉's body binds by name (FrontRoomsPhoneBody.CoreLink: DrawBezel, which it writes, DockedScreen,
    // LooksAB, StripTexture, RaisedScreen and AsideBodyReady): iOS strips managed code at Low, and a member only reflection reads
    // may go (FrontRoomsMapWorld.KeepClearAtStart's convention).

    /// <summary>The placeholder handset and its flat field around the screen. 游戏视觉 sets it false once its 3D body frames
    /// ScreenRect: the layer then draws the dots and the strip alone, over their panel (decision 3).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool DrawBezel = true;
    /// <summary>True while this layer draws through FrontRooms/PhoneDots (the shader was found): the dots in looks A and B
    /// over 游戏视觉's panel, which then follows FrontRoomsPhone.ScreenDark and leaves the matrix's off-dot tint to the layer
    /// (PHONE_SCREEN_SPEC 2 and 10.2; their ask C1, 12-03 23:40). False without the shader: the layer shows a look-A copy
    /// of its mask, opaque on the ink and clear elsewhere, and their panel stays in look A, its field, off-dot tint, dim,
    /// vignette and glare showing between the ink (their ask, 12-04 13:53).</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool LooksAB => live != null && live.dotsMaterial != null;
    /// <summary>Reserved for an in-world screen (游戏视觉's choice, spec section 14): not drawn into yet.</summary>
    public static RenderTexture Target;
    /// <summary>The canvas order: above the HUD, under the touch controls and the menus.</summary>
    public const int SortingOrder = 50;
    /// <summary>The readings of A78's cap on the raised glass (HandheldGlassCap), each with the glass's right edge on the
    /// safe area's right edge: None, no cap; BodyHalf, 信息设计's reading (a), the body's box (BodyRect) keeps to the
    /// picture's right half; GlassHalf, reading (d), the glass alone keeps to it and the body may cross the middle.</summary>
    public enum GlassCapReading { None, BodyHalf, GlassHalf }
    /// <summary>A78's cap on the raised glass (Red 12-04 14:58: on a handheld the phone stands at the picture's far right and
    /// leaves at least half of it clear; 20:44 "其余按推荐"): BodyHalf, 信息设计's reading (a), the body's box keeps to the
    /// picture's right half, with D21's 1.5 px margin (GlassCapDot). On every handheld but a narrow iPad window (GlassCapApplies:
    /// a large view, the Duo's two displays, every phone), Measure holds P_fit to the reading's dot, so the double-type rule,
    /// TextSteps and DoubleTypeStep follow by themselves; desktops and a narrower iPad window (Slide Over, a narrow Split View)
    /// never read it. The held glass measures again on a change. A91 (2026-12-06): where the body's right edge places the glass
    /// (BodyEdgeGap), the whole body, its right reach too, keeps to the right half: it then binds on the SE, the Duo and the
    /// small iPads.</summary>
    public static GlassCapReading HandheldGlassCap = GlassCapReading.BodyHalf;

    // =================================================================== A78: the aside axis's screen (GESTURE_SPEC 5.4, 5.5)

    /// <summary>Written by 游戏视觉's body (GESTURE_SPEC 5.5, motion_iface.md section 1): true once it maps the aside axis and shows
    /// RaisedScreen, false in its OnDestroy. While false the core keeps FrontRoomsPhone.LiftAxis Vertical: a stroke drives nothing
    /// and its commit plays the vertical raise or drop (GESTURE_SPEC 5.7), so nothing changes on screen before their landing.</summary>
    [UnityEngine.Scripting.Preserve]
    public static bool AsideBodyReady;

    /// <summary>
    /// The held screen's mask for 游戏视觉's panel while it draws the screen itself (the docked route, MS 7.2; GESTURE_SPEC 5.5):
    /// exactly as the layer's _MainTex, R8, 144 x 192 (288 x 384 half-dots on a CJK screen; their body refuses any other size),
    /// 0 off, 1 ink, 2 the walked rooms' pattern; point, clamp, readable, Unity's orientation, the double type as on the layer.
    /// Non-null exactly while FrontRoomsPhone.LiftAside and 0 &lt; Lift &lt; 1, or (γ, the held sway's hand-over: HELD_MOTION_SPEC
    /// sections 2-3, their asks 1 and 3 of 12-05 01:36) while their body holds the phone in hand off its registered pose or mid
    /// hand-over (BodyHandsOver: FrontRoomsPhoneBody.ScreenRegistered false or RegisteredWeight below 1, the sway and the three
    /// frames each way of its crossfade with this layer, also right after an aside ends), dead or alive (their panel draws the
    /// dead state); null in every other frame, so at rest and registered their panel never draws dots under this layer (review
    /// F1, F5), which shows at LayerAlpha meanwhile (hidden while the phone moves aside).
    /// The content rule (GESTURE_SPEC 5.4, review C1, F2), on the aside path (MovingAside) or under a thumb (LiftHeld): the
    /// raised screen's mask while the rules say raised (FrontRoomsPhone.ScreenAwake), all 0 while they say away, so a phone held
    /// half in by a thumb, or set aside, carries nothing to read whatever the backlight does (the bring-back "in, then on"). γ:
    /// in hand otherwise, while their body hands over, it carries what this layer draws there, the raised screen's mask, also
    /// through the 0.10 s dark beat after a lower and the vertical drop, dimmed by their off ramp as the layer is (check F1,
    /// 12-05). All 0 while the phone is dead. Rasterised every frame it is non-null, by the view's LateUpdate (their body reads
    /// it at beginCameraRendering), uploaded on a change only.
    /// </summary>
    [UnityEngine.Scripting.Preserve]
    public static Texture2D RaisedScreen => live != null && Handing ? live.raisedTex : null;

    // The phone moves on the aside axis: the layer is hidden, RaisedScreen stands in (MS 7.2), no new finger lands on it.
    static bool MovingAside => FrontRoomsPhone.LiftAside && FrontRoomsPhone.Lift > 0f && FrontRoomsPhone.Lift < 1f;

    // The content rule (GESTURE_SPEC 5.4, review C1, F2; check F1, 12-05), one expression for both screens: the content while the
    // rules say raised (FrontRoomsPhone.ScreenAwake), or off the aside path with no thumb driving Lift; else nothing to read (half
    // in under a thumb, set aside, or a bring-back thumb past its travel, which holds Lift at exactly 1.0 with the rules away
    // until its release commits: FrontRoomsPhoneGesture.DriveLift). DrawRaisedScreen's, and since O6 (land_held's check, Fixes
    // O6) DrawFrame's too: the layer shows at Lift 1.0, so it had drawn the content there whatever the rules said.
    static bool ContentAwake => FrontRoomsPhone.ScreenAwake || (!MovingAside && !FrontRoomsPhone.LiftHeld);

    // γ (HELD_MOTION_SPEC sections 2-3; 游戏视觉's asks of 12-05 01:36): their body in hand frames this screen (DrawBezel false and
    // FrontRoomsPhoneBody.Current set). Its statics (ScreenLight, ScreenRegistered, RegisteredWeight, Current, TryGetScreenCorners)
    // are written in its Update, before this view's LateUpdate, and read here directly: compiled in, kept by their [Preserve].
    static bool BodyFrames => !DrawBezel && FrontRoomsPhoneBody.Current != null;

    // γ: the phone in hand (Lift above 0: not down, not docked) in a live run, with their body off its registered pose (the held
    // sway) or the layer and their panel mid-crossfade (their ask 1: RaisedScreen also while RegisteredWeight is below 1). Never
    // while the phone is down or docked, where their statics may still say unregistered from its last drawn frame (composing the
    // held strip there would blank the cradle's: StripTexture is the one texture both share), nor under the pause sheet or in a
    // close-up (not Live), where this layer hides its content too.
    static bool BodyHandsOver => BodyFrames && FrontRoomsPhone.Live && FrontRoomsPhone.Lift > 0f && !FrontRoomsPhone.Docked
        && (!FrontRoomsPhoneBody.ScreenRegistered || FrontRoomsPhoneBody.RegisteredWeight < 1f);

    // RaisedScreen is handed this frame, and LateUpdate composes it.
    static bool Handing => MovingAside || BodyHandsOver;

    /// <summary>γ: this layer's alpha: their RegisteredWeight while their body frames the screen (their panel's own dots draw at
    /// 1 - it, so no frame shows neither screen or both at full; the weight steps 1/3 a frame each way and climbs back from 0
    /// as an aside ends, their ask 3), else 1. Reduce Motion and CAMERA MOTION 0 %: their body stays registered, 1 at rest.</summary>
    internal static float LayerAlpha => BodyFrames ? Mathf.Clamp01(FrontRoomsPhoneBody.RegisteredWeight) : 1f;

    static FrontRoomsPhoneView live;
    static FrontRoomsPhoneView preview;

    // =================================================================== N30: what the key hints read (FrontRoomsPhoneHints)

    /// <summary>The run's view (never the settings preview), or null between runs.</summary>
    internal static FrontRoomsPhoneView RunView => live;
    /// <summary>The key the phone's action <paramref name="k"/> (KeyPage1 ... PadPagePrev) is on now, lower case; "" when the
    /// bindings left it none on its device; its own key before the first resolve.</summary>
    internal static string ShortcutPathOf(int k) => shortcutPath[k] ?? ShortcutHome[k];
    internal int StampArmed => stampArmed;
    internal int MapFloorShown => mapFloor;
    internal bool MapDrawn => screens.MapDrawn;
    internal int ItemCount { get { BuildItems(); return items.Count; } }
    internal bool ListOverflows => screens.ListOverflows;
    internal float ReaderMaxScroll => screens.ReaderMaxScroll;
    internal float ReaderScrollDrawn => screens.ScrollDrawn;
    /// <summary>A78 (BUILD_BRIEF B10): the desktop's phone stands right of the view's middle, so N30 stands on its inner side, as
    /// on a handheld: at every size since Red's 2026-12-05 08:07:22 "右边 + D2" (the place at the right replaced B15's slide from
    /// the centre, which set it only at a large text size). The name is the slide's, kept for FrontRoomsPhoneHints.</summary>
    internal bool PhoneSlid => metricsValid && m.slid;

    // =================================================================== colours (the placeholder's; the dots' are the shader's)

    // The looks' fields (PHONE_SCREEN_SPEC 2.1; FrontRoomsPhoneDots.hlsl's looks): the flat field under the layer where no 3D
    // panel is (decision 3), and look A's ink for the copy shown when the shader is missing.
    static readonly Color32 FieldA = new Color32(126, 206, 190, 255);
    static readonly Color32 FieldB = new Color32(6, 16, 15, 255);
    static readonly Color32 InkA = new Color32(11, 36, 40, 255);
    // The copy's field without the shader: clear, so what lies under the layer shows (CopyLookA).
    static readonly Color32 CopyClear = new Color32(0, 0, 0, 0);
    // The glass with nothing driven (lcd_render render_dead's base: look A (24, 29, 28), look B (8, 11, 11)).
    static readonly Color32 DeadA = new Color32(24, 29, 28, 255);
    static readonly Color32 DeadB = new Color32(8, 11, 11, 255);
    // Where the backlight's dim takes the field (FrontRoomsPhoneDots.hlsl's L.dimTo): the flat field dims by the same lerp
    // as the shader's FRPD_Panel, so the dots compose over it as they do over 游戏视觉's panel.
    static readonly Color32 DimToA = new Color32(20, 25, 24, 255);
    static readonly Color32 DimToB = new Color32(5, 8, 8, 255);
    static readonly Color BodyColor = new Color32(27, 28, 27, 255);
    static readonly Color BodyRim = new Color32(66, 68, 65, 255);
    static readonly Color WellColor = new Color32(7, 8, 8, 255);
    static readonly Color SlotColor = new Color32(11, 12, 11, 255);

    /// <summary>The map's zoom: dots a 3 m cell (spec 7.1, decision 11; 8 at first). PHONE TEXT SIZE never zooms it.</summary>
    static readonly int[] ZoomSteps = { 5, 8, 12 };
    const float StandStillSeconds = 1.5f;
    /// <summary>A text line in dots in single type (the reference's lp, 14); a line drawn is LineDots x TypeScale.</summary>
    const int LineDots = FrontRoomsPhoneCanvas.LinePitch1;
    /// <summary>The type scale drawn (D21, option C; PHONE_SCREEN_SPEC 3.4): Measure's T, 2 where a PHONE TEXT SIZE step above
    /// 100 % asks for more than the glass gives, else 1. The docked screen keeps 1 (UpdateDockedScreen).</summary>
    int TypeScale => m.T == 2 ? 2 : 1;
    static readonly int ScreenOverrideId = Shader.PropertyToID("_FR_ScreenOverride");
    static readonly int ScreenValueId = Shader.PropertyToID("_FR_ScreenValue");
    static readonly int StripId = Shader.PropertyToID("_StripTex");
    static bool shaderWarned;

    // =================================================================== metrics (decision 2; spec 3.2, REQUIREMENTS A10-A39)

    struct Metrics
    {
        /// <summary>One dot in screen px, and the two it is the least of (kept apart, A32: text size against the fit).</summary>
        public float P, PText, PFit;
        /// <summary>The type scale (D21, option C): 2 past the fit, where P is P_fit and the letters double; else 1.</summary>
        public int T;
        /// <summary>The glass (144P x 192P, whole px) and the placeholder's body and antenna: screen px, bottom-left origin.</summary>
        public Rect screen, body, antenna;
        public float side, top;
        public Vector2 view;
        /// <summary>The desktop's glass stands right of the view's middle (N30 then takes the body's inner side): every desktop
        /// measure since Red's 12-05 08:07:22 "右边" (B15's slide set it only from its trigger).</summary>
        public bool slid;
    }

    static float PointsPerInch()
    {
#if UNITY_ANDROID && !UNITY_EDITOR
        return 160f;
#else
#if UNITY_IOS && !UNITY_EDITOR
        // The player's own panel (contract section 4, review 12-03): Screen.dpi is its native pixels per inch and the
        // display scale its native pixels per point, so an iPad mini (326 ppi at 2x: 163 pt per inch) and a 326-ppi iPhone get
        // XAG 101's height too, not a full-size iPad's or a Pro's.
        var dpi = Screen.dpi;
        var scale = FrontRoomsHandheld.DisplayScale;
        if (dpi > 0f && scale > 0f) return dpi / scale;
#endif
        // Editor profiles, or a panel Unity cannot name: iPhone 460 ppi at 3x (153 pt per inch); iPad 264 ppi at 2x (132).
        // D7: 27.6 pt and 24 pt at 100 %.
        return FrontRoomsHandheld.IsTablet ? 132f : 153f;
#endif
    }

    /// <summary>100 % text in pixels: XAG 101's body height, 18 px at 1080 on desktop (with the height), 0.18 in on a handheld.</summary>
    static float BaseTextPixels(Vector2 view)
    {
        if (FrontRoomsHandheld.Active) return .18f * PointsPerInch() * Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        return 18f * view.y / 1080f;
    }

    static Metrics Measure(Vector2 view, Rect safe, bool cjk) => Measure(view, safe, FrontRoomsPhoneSettings.TextPercent, cjk);

    /// <summary>Decision 2: the dot P = max(1, min(P_text, P_fit)) and the glass of 144 x 192 dots: on a handheld at the bottom of
    /// the safe area, its right edge on the safe area's right edge, lifted out of a rounded bottom-right corner or over a camera
    /// below the middle (A78, option A: BUILD_BRIEF B1; HandheldLift); on a desktop at the right too (Red 2026-12-05 08:07:22
    /// "右边 + D2"; 游戏视觉's place, our inbox 2026-12-05 08:1x): the body's right edge DeskEdgeOfHeight x h from the frame's
    /// right edge (24 px at h = 384) and a third of the body's reach below the glass in view (the glass's bottom round(2.104 h / 3)
    /// over the frame's bottom), every term scaled with the glass's height h, so 1080p at 100 % is (1526, 269, 288 x 384), the
    /// glass's size as before. P_text: XAG 101's body (BaseTextPixels)
    /// is 9 dots, cap 7 and descender 2, scaled by PHONE TEXT SIZE (A12, A16). P_fit: the largest dot whose glass takes at most
    /// 85 % of the view's height, the safe height over the gap under the glass, and 92 % of the safe width (A17; the share is
    /// N13's); on a desktop also its place's own (DesktopFitDot: the glass's top under the frame's top less that gap, the
    /// body's box 20 u right of the view's middle). The glass is whole px: its size and origin rounded (N22; the shader takes P
    /// from it). Rounding: Python's round, halves to even
    /// (FrontRoomsPhoneCanvas.PyRound). The placeholder handset keeps today's rule around the fixed glass (lcd_render
    /// phone_on_frame: side 5 % of the glass's width, 4 to 48 px; top 1.9 sides; an antenna in what the safe area leaves).
    /// N21 (信息设计 12-04): a CJK screen on a desktop takes at least min(2, P_fit), so a half-dot is never under 1 px where
    /// the glass fits (P_text is 1.33 at 720p and 100 %). A handheld keeps the rule as it is: its P is over 2 already (an
    /// iPhone SE: P_text 6.5, P_fit 3.3; an iPad 11: P_text 5.3). D21 (option C, PHONE_SCREEN_SPEC 3.4): T, the type scale,
    /// is 2 where a step above 100 % asks for over 2 % more than P_fit (DoubleTypePast); P is then P_fit, so the glass keeps
    /// its size and the letters double. 100 % never doubles. A78's cap (HandheldGlassCap, BodyHalf) holds P_fit lower where it
    /// binds (the Duo, the iPads); the rule then runs on the lower fit.</summary>
    static Metrics Measure(Vector2 view, Rect safe, int textPercent, bool cjk)
    {
        var m = new Metrics();
        m.view = view;
        m.PText = BaseTextPixels(view) * textPercent / 100f / 9f;
        var bottomGap = FrontRoomsPhoneCanvas.PyRound(.026 * view.y);
        m.PFit = Mathf.Min(.85f * view.y / FrontRoomsPhoneCanvas.H,
            Mathf.Min((safe.height - bottomGap) / FrontRoomsPhoneCanvas.H, .92f * safe.width / FrontRoomsPhoneCanvas.W));
        // A78's cap on every handheld but a narrow iPad window (HandheldGlassCap, BodyHalf): the glass held smaller still,
        // before the double-type rule reads P_fit
        if (HandheldGlassCap != GlassCapReading.None && GlassCapApplies())
            m.PFit = Mathf.Min(m.PFit, GlassCapDot(view, safe));
        // A91: on every handheld the whole body fits on the display (it binds only where the cap does not: a narrow iPad window)
        if (FrontRoomsHandheld.Active) m.PFit = Mathf.Min(m.PFit, BodyFitDot(view, safe));
        // The desktop at the right (Red 12-05 08:07:22 "右边 + D2"): the glass grows only while its place holds (DesktopFitDot);
        // past it the type doubles at that dot, as D21 does wherever the glass stops growing
        if (!FrontRoomsHandheld.Active) m.PFit = Mathf.Min(m.PFit, DesktopFitDot(view, safe, bottomGap));
        // D21, option C (系统设计 12-04 14:19): a step above 100 % that asks for over 2 % more than the fit draws double type
        // at the fit's dot. P_text is then above P_fit, so the line below gives P_fit; the CJK floor leaves it as it is.
        m.T = textPercent > 100 && m.PText > DoubleTypePast * m.PFit ? 2 : 1;
        m.P = Mathf.Max(1f, Mathf.Min(m.PText, m.PFit));
        if (cjk && !FrontRoomsHandheld.Active) m.P = Mathf.Max(m.P, Mathf.Min(2f, m.PFit));
        var w = FrontRoomsPhoneCanvas.PyRound(FrontRoomsPhoneCanvas.W * (double)m.P);
        var h = FrontRoomsPhoneCanvas.PyRound(FrontRoomsPhoneCanvas.H * (double)m.P);
        float x, y = FrontRoomsPhoneCanvas.PyRound(safe.yMin + bottomGap);
        if (FrontRoomsHandheld.Active)
        {
            // A78, option A (Red 2026-12-04 20:35, 20:39; BUILD_BRIEF B1): the glass's right edge on the safe area's right edge,
            // then lifted out of the bottom-right corner or over a camera below the middle. A91 (Red 2026-12-06 13:41:23, 系统设计's
            // chat: "保证能够让玩家看到一整个完整的手机，而不是把手机的右边边框给出画"): no further right than keeps the body's right
            // edge BodyEdgeGap inside the view's (on the SE, the Duo and the iPads, whose glass stood on the screen's edge, and by a
            // few points on Face ID iPhones, whose side inset held most of the body's reach).
            var right = Mathf.Min(safe.xMax, FrameRight(view) - BodyEdgeGap * Mathf.Max(.01f, FrontRoomsHandheld.PointScale) - BodyReachRight(w, h, view.y));
            x = FrontRoomsPhoneCanvas.PyRound(right - w);
            y = HandheldLift(x, y, w, h);
        }
        else
        {
            // Red 2026-12-05 08:07:22, in 游戏视觉's chat, the button answer to "电脑端放右边（推荐的 A1）、收起用和手机端一样的 D2 吗？":
            // "右边 + D2". 游戏视觉's place (our inbox, 2026-12-05 08:1x): the body's right edge DeskEdgeOfHeight x h (24 px at h =
            // 384) from the frame's right edge, glass centre x = W - 24 - 0.589 h, the reach to the right their body's own
            // (BodyRightOfHeight x the panel's height and stretch, as BodyBox takes it); a third of the body below the glass in view,
            // glass bottom y = round(2.104 h / 3), which shows the two soft-key rows and the 1 2 3 row; every term scaled with h, so
            // the place keeps its look at every PHONE TEXT SIZE step (1080p at 100 %: (1526, 269, 288 x 384), the glass's size as
            // before). It replaces B15's slide from the bottom centre at 125 % (Red 12-04 20:44) and the bottom centre itself; the
            // glass stands there with or without their body (DrawBezel), as it does on a handheld. WebGL takes the same place.
            // The frame's right edge is the 16:9 frame's on a wider view (DeskRight; Red 12-11 22:29, VL591: "留在16:9框内").
            float panelH, stretch;
            BodyPanel(new Rect(0f, 0f, w, h), view.y, out panelH, out stretch);
            x = FrontRoomsPhoneCanvas.PyRound(DeskRight(view, safe) - DeskEdgeOfHeight * h - BodyRightOfHeight * panelH * stretch - w * .5);
            y = FrontRoomsPhoneCanvas.PyRound(safe.yMin + BodyBelowOfHeight * h / 3.0);
            m.slid = true;
        }
        m.screen = new Rect(x, y, w, h);
        m.side = Mathf.Clamp(FrontRoomsPhoneCanvas.PyRound(w * .05), 4, 48);
        m.top = FrontRoomsPhoneCanvas.PyRound(m.side * 1.9);
        m.body = Rect.MinMaxRect(m.screen.xMin - m.side, -m.side * 4f, m.screen.xMax + m.side, m.screen.yMax + m.top);
        var aw = Mathf.Max(4, FrontRoomsPhoneCanvas.PyRound(w * .075));
        // The placeholder's antenna rises only as far as the safe area leaves above the body (on an iPhone the body reaches it).
        var ah = Mathf.Min(FrontRoomsPhoneCanvas.PyRound(h * .13), Mathf.Max(0, FrontRoomsPhoneCanvas.PyRound(safe.yMax - m.body.yMax - 2f)));
        m.antenna = new Rect(m.body.xMax - m.side - FrontRoomsPhoneCanvas.PyRound(w * .12) - aw, m.body.yMax - m.side, aw, ah + m.side);
        return m;
    }

    /// <summary>Where A78's cap applies (HandheldGlassCap; BUILD_BRIEF B2): every handheld but a narrow iPad window: a large view
    /// (an iPad, the Duo's inner display: FrontRoomsHandheld.IsTablet, its shortest side 600 pt or more), the Duo's outer display,
    /// and every view that is not on an iPad (FrontRoomsHandheld.TabletClassDisplay, the one hardware exception, for the cap
    /// only), so the half is a rule and not a fact of today's phones (a 16:9 Android phone would cross the middle by about 13 dp).
    /// Never a desktop, nor an iPad window narrower than 600 pt (Slide Over, a narrow Split View: Red keeps them uncapped for now).</summary>
    static bool GlassCapApplies() =>
        FrontRoomsHandheld.Active && (FrontRoomsHandheld.IsTablet || FrontRoomsHandheld.DuoDisplay != FrontRoomsHandheld.DuoNone
            || !FrontRoomsHandheld.TabletClassDisplay);

    /// <summary>The largest dot HandheldGlassCap allows, 信息设计's closed form floored (12-04): with the glass's right edge on
    /// the safe area's right edge, the px from the picture's middle to that edge, less D21's 1.5 px margin (without it the floored
    /// form crosses the middle on 738 of 2,201 view widths, by up to 1.5 px; HP 2.1), over the dots that must fit there (the
    /// glass's half and the body's left reach, W / 2 + H x BodyLeftOfHeight, about 188.9, for BodyHalf; the glass's width,
    /// W, for GlassHalf), the glass's height then floored to whole px, since Measure rounds the glass to whole px. A91: where
    /// the body's right edge places the glass (BodyEdgeGap in from the view's edge, Measure), the room runs from the middle to
    /// that edge and the dots take the body's right reach past the glass too (H x BodyRightOfHeight - W / 2, about 41.1), the
    /// lesser of the two dots holding. Before A91 the Duo outer measured 344.0 pt in both turns (sim/final_numbers.out F5). The
    /// middle is the middle of the frame the safe area belongs to (FrameRight: the screen's on a device).</summary>
    static float GlassCapDot(Vector2 view, Rect safe)
    {
        var middle = FrameRight(view) * .5f;
        var room = safe.xMax - middle - 1.5f;
        var dots = HandheldGlassCap == GlassCapReading.BodyHalf
            ? FrontRoomsPhoneCanvas.W * .5f + FrontRoomsPhoneCanvas.H * BodyLeftOfHeight
            : FrontRoomsPhoneCanvas.W;
        var edgeRoom = middle - BodyEdgeGap * Mathf.Max(.01f, FrontRoomsHandheld.PointScale) - 1.5f;
        var edgeDots = dots + FrontRoomsPhoneCanvas.H * BodyRightOfHeight - FrontRoomsPhoneCanvas.W * .5f;
        return Mathf.Floor(FrontRoomsPhoneCanvas.H * Mathf.Min(room / dots, edgeRoom / edgeDots)) / FrontRoomsPhoneCanvas.H;
    }

    /// <summary>A91: the raised body's right edge stays this far in from the view's right edge on a handheld, points (the 8 pt
    /// USE's BACK keeps from the raised phone, FrontRoomsTouchLayout.RaisedGlassMargin).</summary>
    const float BodyEdgeGap = 8f;

    /// <summary>A91: the right edge, px, of the frame the safe area belongs to: on a device the screen's (Screen.width, the view's
    /// own <paramref name="view"/>); in the Editor under a forced profile (FrontRoomsHandheld.Force: the touch playtest, the
    /// tests) that profile's, so the body's place and fit agree with the safe area and with the touch layer's points (a batch
    /// run keeps Screen at 640 x 480, where view.x had put the phone left of the touch layer's middle).</summary>
    static float FrameRight(Vector2 view) => FrontRoomsHandheld.Active ? FrontRoomsHandheld.ScreenPixels.x : view.x;

    /// <summary>A91: how far the raised body reaches right of a glass <paramref name="w"/> x <paramref name="h"/> px, px: 游戏视觉's
    /// body (BodyRightOfHeight x its panel's height and stretch, less the glass's half: about 0.214 glass heights), as BodyBox draws
    /// it, whether or not it is drawn yet (DrawBezel flips when their body arrives and the glass is not measured again for it; the
    /// placeholder's side, 5 % of the width, is less).</summary>
    static float BodyReachRight(float w, float h, float viewH)
    {
        float panelH, stretch;
        BodyPanel(new Rect(0f, 0f, w, h), viewH, out panelH, out stretch);
        return Mathf.Max(0f, BodyRightOfHeight * panelH * stretch - w * .5f);
    }

    /// <summary>A91: the largest dot whose whole body (游戏视觉's: H x (BodyLeftOfHeight + BodyRightOfHeight), about 230 dots
    /// across) fits between the safe area's left edge and BodyEdgeGap inside the view's right edge, and whose body left of the
    /// glass's right edge fits the safe width; floored as GlassCapDot is. Every handheld; it binds only where the cap does not
    /// (a narrow iPad window: Slide Over, a narrow Split View).</summary>
    static float BodyFitDot(Vector2 view, Rect safe)
    {
        var across = FrontRoomsPhoneCanvas.H * (BodyLeftOfHeight + BodyRightOfHeight);
        var room = FrameRight(view) - BodyEdgeGap * Mathf.Max(.01f, FrontRoomsHandheld.PointScale) - Mathf.Max(0f, safe.xMin);
        var leftOfRight = FrontRoomsPhoneCanvas.W * .5f + FrontRoomsPhoneCanvas.H * BodyLeftOfHeight;
        return Mathf.Floor(FrontRoomsPhoneCanvas.H * Mathf.Min(room / across, safe.width / leftOfRight)) / FrontRoomsPhoneCanvas.H;
    }

    /// <summary>A78 (BUILD_BRIEF B1.3; HP 2.3), the glass at the right edge, px: its bottom <paramref name="y"/>, or higher out of a
    /// rounded bottom-right corner (FrontRoomsHandheld.ClearRect's test: the glass's bottom-right corner inside the corner's
    /// square and farther than r - 16 from the arc's centre; then out of the square, y = r: the Duo inner's 55 pt) or over a
    /// cutout iOS reports, grown by 12 pt, that reaches its column and lies wholly below the view's middle (the Duo outer's camera
    /// in turn 4: 78.3 pt; a side island straddles the middle and is left alone). The shape is in points
    /// (FrontRoomsHandheld.Shape). Face ID iPhones keep their glass clear by the side inset and iPads by their height.</summary>
    static float HandheldLift(float x, float y, float w, float h)
    {
        var s = FrontRoomsHandheld.Shape;
        var scale = Mathf.Max(.01f, FrontRoomsHandheld.PointScale);
        float gx0 = x / scale, gy0 = y / scale, gx1 = (x + w) / scale;
        var lift = 0f;
        var r = s.Corners.y;
        if (r > FrontRoomsHandheld.HudCornerGap)
        {
            var dx = gx1 - (s.Frame.x - r);
            var dy = r - gy0;
            var room = r - FrontRoomsHandheld.HudCornerGap;
            if (dx > 0f && dy > 0f && dx * dx + dy * dy > room * room) lift = r;
        }
        if (s.Cutouts != null)
            foreach (var c in s.Cutouts)
            {
                var grown = Rect.MinMaxRect(c.xMin - CutoutGap, c.yMin - CutoutGap, c.xMax + CutoutGap, c.yMax + CutoutGap);
                if (grown.xMax > gx0 && grown.xMin < gx1 && grown.yMax <= s.Frame.y * .5f) lift = Mathf.Max(lift, grown.yMax);
            }
        return lift > 0f ? Mathf.Max(y, Mathf.Ceil(lift * scale)) : y;
    }

    /// <summary>The HUD's gap round a camera (FrontRoomsHandheld.ClearCircle's 12 pt).</summary>
    const float CutoutGap = 12f;
    /// <summary>The desktop's place (Red 12-05 08:07:22 "右边 + D2"; 游戏视觉's spec, our inbox 2026-12-05 08:1x), in glass heights: the
    /// body's right edge from the frame's right edge (24 px at 1080p and 100 %, where the glass is 384 px tall), and the body's reach
    /// below the glass's bottom, measured on their kit 12-05 (knob 0.430 above, 2.104 below, 0.609 left, 0.589 right), of which a
    /// third stands in view.</summary>
    const float DeskEdgeOfHeight = 24f / 384f, BodyBelowOfHeight = 2.104f;
    /// <summary>DesktopFitDot's allowance for the whole-pixel rounding of the glass's size and place and of BodyBox's edges (at most
    /// about 2.4 px together), so the bounds it keeps hold in whole pixels.</summary>
    const float DeskRoundingPx = 3f;

    /// <summary>The desktop's largest dot at its place (Red 12-05 08:07:22 "右边 + D2"): the glass grows with PHONE TEXT SIZE only
    /// while the place holds, the glass with a third of the body's reach below it (BodyBelowOfHeight) under the frame's top less
    /// <paramref name="gap"/> (the 2.6 % of the view's height that stood under the glass at the bottom centre), and the body's box,
    /// glass centre to the right edge DeskEdgeOfHeight x h away plus BodyLeftOfHeight to the left, 20 u right of the view's middle,
    /// the margin round the crosshair's 32 u box that B15's slide kept (u the HUD's unit). Past it the type doubles at this dot
    /// (D21, Red's C of 12-04): at 16:9 from 175 % (100, 125 and 150 % keep their own dot, so 1080p's glass is 288, 360 and 432 px
    /// wide there, as before); the crosshair's bound takes over on a window narrower than about 3 : 2 (4 : 3, 5 : 4, an upright
    /// monitor). Both terms are linear in the dot, h being 192 of them.</summary>
    static float DesktopFitDot(Vector2 view, Rect safe, float gap)
    {
        var tall = (safe.height - gap - DeskRoundingPx) / (FrontRoomsPhoneCanvas.H * (1f + BodyBelowOfHeight / 3f));
        var u = Mathf.Sqrt(view.x / 1920f * (view.y / 1080f));
        var room = DeskRight(view, safe) - Mathf.Ceil(view.x * .5f + 20f * u) - DeskRoundingPx;
        var wide = room / (FrontRoomsPhoneCanvas.H * (DeskEdgeOfHeight + BodyRightOfHeight + BodyLeftOfHeight));
        return Mathf.Min(tall, wide);
    }

    /// <summary>The desktop place's right edge (Red 12-11 22:29 in 信息设计's chat, his answer to VL591's question of where the
    /// raised phone goes on 21:9 and 32:9: "留在16:9框内"): the safe area's right edge, but on a view wider than 16:9 the right
    /// edge of the centred 16:9 frame of the view's height, half its width (8 / 9 of the height) right of the middle, floored. The
    /// glass then stands as near the crosshair as at 16:9 (at 32:9 the view's own edge put it 1.55 view heights out, against 0.66
    /// at 16:9). 16:9 and 16:10 come out unchanged; handhelds keep A78. PHONE_SCREEN_SPEC §0, §3.3 (Wide displays). Summed over
    /// 18 so whole-pixel views stay exact (x / 2 + 8 y / 9 = (9 x + 16 y) / 18): 8f / 9f times the height could floor a 16:9 view
    /// one pixel short.</summary>
    static float DeskRight(Vector2 view, Rect safe) => Mathf.Min(safe.xMax, Mathf.Floor((9f * view.x + 16f * view.y) / 18f));

    // =================================================================== state

    sealed class Finger
    {
        public int id;
        public Vector2 start, last;
        // γ: where the finger itself came down, in screen px (start is on the glass as drawn, GlassPx): the origin of its slop
        // (Drag) and of its travel added to start for the tap (Up)
        public Vector2 rawStart;
        public float startTime;
        public int target;
        public int index;
        public bool moved;
        // Part of a two-finger pinch: its lift is never a tap, even when this finger stayed still (review 12-03).
        public bool gesture;
        public float scrollStart;
        public Vector2 centreStart;
        // A78: what a push takes back (TouchStolen): the follow, the selection's highlight and the page it scrolled on.
        public bool followStart, navStart;
        public FrontRoomsPhonePage pageStart;
    }

    // Touch and pointer targets: FrontRoomsPhoneScreens records them in dots while it draws (decision 9).
    const int TNone = FrontRoomsPhoneScreens.TNone, TBezel = FrontRoomsPhoneScreens.TBezel, TSoft = FrontRoomsPhoneScreens.TSoft,
        TFloorLeft = FrontRoomsPhoneScreens.TFloorLeft, TFloorRight = FrontRoomsPhoneScreens.TFloorRight,
        TFloorLabel = FrontRoomsPhoneScreens.TFloorLabel, TZoomMinus = FrontRoomsPhoneScreens.TZoomMinus,
        TZoomPlus = FrontRoomsPhoneScreens.TZoomPlus, TStamp = FrontRoomsPhoneScreens.TStamp, TMap = FrontRoomsPhoneScreens.TMap,
        TList = FrontRoomsPhoneScreens.TList, TReader = FrontRoomsPhoneScreens.TReader;
    const int PointerId = -100;

    bool isPreview;
    FrontRoomsPhoneRecords records;
    RectTransform root, phone, screen;
    Canvas canvas;
    // the placeholder handset (DrawBezel, the preview)
    Image shadow, rim, body, slot, antennaRim, antennaBody, well;
    // the field under the dots where no 3D panel is: flat on the placeholder, with the glass's vignette in the preview
    RawImage field;
    // the dot layer: one RawImage over the glass (decision 3)
    RawImage dots;
    // PhoneDots under 游戏视觉's body (their global _FR_PhoneScreen drives it), and with no panel under it (its own look)
    Material dotsMaterial, ownMaterial;
    bool ownLookSet, ownLookDark;
    float ownLookLight = 1f;
    Texture stripBound, maskBound;
    FrontRoomsPhoneCanvas dotCanvas;
    readonly FrontRoomsPhoneScreens screens = new FrontRoomsPhoneScreens();
    readonly FrontRoomsPhoneScreens.State drawState = new FrontRoomsPhoneScreens.State();
    Texture2D maskTex, copyTex;
    Color32[] copyPixels;
    FrontRoomsPhoneStrip previewStrip;
    DrawKey drawnKey;
    bool drawnValid;
    // PhoneDots warmed at the run's first frame with the phone down (WarmDots): 1 due, 2 drawn this frame (EndWarm next)
    int warmStep;
    bool warmCull;
    // the settings preview's field with the glass's vignette, one per look (PreviewField)
    Texture2D previewFieldA, previewFieldB;
    // A78: RaisedScreen's texture (R8 at the language's density), what it holds (0 stale, 1 blank, 2 the mask of maskVersion),
    // and the mask's version (Rasterise counts it)
    Texture2D raisedTex;
    int raisedHolds, raisedVersion, maskVersion;
    static byte[] blankMask;
    // O6: the layer's blank glass while the content rule says nothing to read (BlankLayerMask: R8 0s at the language's density)
    Texture2D blankTex;

    Metrics m;
    bool metricsValid;
    Vector2 lastView;
    Rect lastSafe;
    int lastSettings = -1, lastDensity;
    // HandheldGlassCap as last measured (A78 may set it at run time)
    GlassCapReading lastGlassCap;
    // A78 (BUILD_BRIEF B3): the display's turn as last measured; on the Duo outer the bleed safe area is the same in both turns,
    // but the camera, and with it the glass's lift, changes sides
    int lastTurn;
    bool laidBezel = true;
    // P-A (游戏视觉 2026-12-04 21:15 §4; one phone at a time, Red 12-05 07:54 "开着设置"): the settings preview stands exactly where
    // the game draws the phone while play's own handset, 游戏视觉's body, is raised there (a phone up at the pause): its placeholder
    // plastic is not laid, its glass lands on that handset's panel (OverRaisedBody; Layout)
    bool overBody;
    FrontRoomsPhonePage page = FrontRoomsPhonePage.Map;
    int mapFloor = 1;
    bool follow = true;
    Vector2 centre;
    int zoom = 1;
    int stampArmed = -1;
    int selNotes, selDocs;
    // The lists' and the reader's scroll: dots of content above the list's or the memo's top. A drag moves it by dots; the
    // screens draw from the nearest line (Notes, the reader) or item (Documents) and clamp it (spec 6.3-6.5, E17).
    float scrollNotes, scrollDocs;
    bool navKeys;
    FrontRoomsPhoneDocument readerDoc;
    float readerScroll;
    float toastUntil = -10f;
    string toastText = string.Empty;
    float drawLift;
    int liftFrame = -1;
    float lowerStartLift, lowerStartAt = -10f;
    bool wasRaised;
    // A79: the drawn lift was held for the screen's off beat on the last frame (TickLift), and where a raise in that hold
    // starts from.
    bool liftHeld;
    float raiseFromLift;
    // A78: the aside axis (TickLift; GESTURE_SPEC 5): whether the current or last motion runs on it, whether the last tick ended
    // at rest (nothing driving or running, Lift at the rules' rest: the axis is chosen again only then), the motion between
    // frames (the completion running, FrontRoomsPhoneGesture.Tick), the last tick's time.
    bool asideAxis, settled = true;
    FrontRoomsPhoneGesture.Motion motion;
    float liftTickAt = -1f;
    /// <summary>A78: how often TickLift found Lift off the rules' rest with nothing driving or running and moved it there
    /// (GESTURE_SPEC 4.5's invariant: never in a correct build; the EditMode tests read it). Counts across runs.</summary>
    internal static int InvariantRepairs;
    readonly List<FrontRoomsPhoneDocument> items = new List<FrontRoomsPhoneDocument>();
    FrontRoomsPhoneRecords itemsRecords;
    int itemsVersion = -1, itemsPage = -1, itemsCodex = -1;
    readonly List<int> floorsShown = new List<int>();
    readonly Dictionary<int, Finger> fingers = new Dictionary<int, Finger>();
    float pinchSpread;
    // the desktop pointer (hold the right mouse button)
    bool pointerOn;
    Vector2 pointerPos;
    float rmbDownAt;
    float rmbTravel;
    bool pointerNoted;   // N30: this hold has told the key hints (FrontRoomsPhoneHints.Used)
    bool lmbDown;
    // wheel and d-pad stepping
    bool wheelArmed = true;
    float wheelAt = -10f;
    int padHeldDir;
    float padRepeatAt;
    // the low warning and phone events
    static float warnAt = -10f;
    static int warnFrame = -10;
    const float FlickerSeconds = 1f / 30f;
    static bool pendingEvent;
    static FrontRoomsPhoneEvent pendingKind;
    static float pendingSeconds, pendingAt;
    static string pendingText;
    bool eventOn;
    FrontRoomsPhoneEvent eventKind;
    float eventUntil;
    string eventText;
    string wrongDateFor, wrongDate8;
    // the floor switcher's LEVEL row (FrontRooms3DGame.FloorLabel builds a string: kept until the floor or language changes),
    // and the floor alone (B10), its stand-in where the row would crowd the triangles (spec 6.2)
    string floorLabel, floorAlone;
    int floorLabelFloor = int.MinValue;
    string floorLabelLang;
    // the preview (设置菜单's picture column)
    RectTransform previewParent;
    Rect previewRect;
    float previewStarted;
    int previewPage = -1;
    FrontRoomsLanguage.Language sampleLanguage;

    // =================================================================== lifetime (the host)

    internal void Begin()
    {
        live = this;
        isPreview = false;
        records = FrontRoomsPhone.Records;
        var go = new GameObject("Phone view", typeof(RectTransform));
        go.transform.SetParent(transform, false);
        canvas = go.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = SortingOrder;
        var scaler = go.AddComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ConstantPixelSize;
        scaler.scaleFactor = 1f;
        scaler.referencePixelsPerUnit = 100f;
        root = (RectTransform)go.transform;
        Build();
        mapFloor = records.CurrentFloor;
        canvas.enabled = false;
        // Warm what the first raise or the first dock draws with in the run's start frame (already a heavy one, behind the
        // level load), not in the first frame of the 0.35 s raise: the strip's bake (two Read/Write atlases read and cut)
        // and its texture, the language's faces, this run's mask. The bake and the faces are static, so later runs pay
        // nothing; the first DrawFrame composes the strip through the same call, so it returns at once. Only a run with
        // the phone gets here (FrontRoomsPhoneHost), once. Since 关卡设计's ask (2026-12-05 13:0x) WarmStatics may have done the
        // static part during the title (the faces, the bake, the held strip's first compose): these calls then find it done
        // and return at once, and do what is left when it did not run, or not to the end, as before.
        try
        {
            var code = LanguageCode();
            FrontRoomsPhoneAssets.EnsureLanguage(code);
            ComposeHeldStrip(FrontRoomsPhone.Dead);
            EnsureMaskTexture(FrontRoomsPhoneCanvas.DensityFor(code));
            // A78: RaisedScreen's texture exists before the first aside motion (游戏视觉's body may read it in its Update)
            EnsureRaisedTexture(FrontRoomsPhoneCanvas.DensityFor(code));
        }
        catch (Exception e)
        {
            // A warm that fails must not stop the run from starting: the first raise loads again and says why.
            Debug.LogException(e);
        }
        // PhoneDots' shader variant and pipeline state too, at the first frame the phone is down (WarmDots).
        warmStep = ownMaterial != null ? 1 : 0;
        // 4 · 重新发牌: a document filed while its list shows deals its card in (SPEC section 9.1, PC.Filed)
        FrontRoomsPhone.Filed -= DealFiled;
        FrontRoomsPhone.Filed += DealFiled;
        // the RULES page: rules released at a landing (TR15: never at the moment they are learned) lift it over the pages filed
        // so far, dealt in as a filing
        FrontRoomsCodex.Released -= RulesReleased;
        FrontRoomsCodex.Released += RulesReleased;
    }

    internal void Finish()
    {
        if (live == this) live = null;
        FrontRoomsPhone.Filed -= DealFiled;
        FrontRoomsCodex.Released -= RulesReleased;
        dealOn = false;
        fingers.Clear();
        if (canvas != null) Destroy(canvas.gameObject);
        canvas = null;
        Release();
    }

    void OnDestroy()
    {
        if (live == this) live = null;
        if (preview == this) preview = null;
        FrontRoomsPhone.Filed -= DealFiled;
        FrontRoomsCodex.Released -= RulesReleased;
        Release();
    }

    // The layer's own GPU objects: its materials, its mask (and the look-A copy), RaisedScreen's texture (A78), its blank glass
    // (O6), the preview's strip and its field's vignette. The held strip and the docked screen are statics: they outlive a run,
    // as the cradle reads them.
    void Release()
    {
        Discard(dotsMaterial);
        Discard(ownMaterial);
        Discard(maskTex);
        Discard(copyTex);
        Discard(raisedTex);
        Discard(blankTex);
        Discard(previewFieldA);
        Discard(previewFieldB);
        dotsMaterial = ownMaterial = null;
        maskTex = copyTex = raisedTex = blankTex = null;
        raisedHolds = 0;
        previewFieldA = previewFieldB = null;
        stripBound = maskBound = null;
        ownLookSet = false;
        drawnValid = false;
        if (previewStrip != null) previewStrip.Release();
        previewStrip = null;
    }

    static void Discard(UnityEngine.Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) Destroy(o);
        else DestroyImmediate(o);
    }

    internal void FloorChanged(int floor)
    {
        mapFloor = floor;
        follow = true;
        stampArmed = -1;
    }

    /// <summary>A raise begins (FrontRoomsPhone.Raise): the map opens on the floor the player is on (spec: "The map opens on
    /// the current floor"; review 12-03: it reopened on the last floor browsed), centred on the player: a pan lasts until the
    /// phone goes down (Red 2026-12-09, all as recommended, after the 12-06 playtest's "这个手机你打开，我不知道我在哪"; until then
    /// the pan stayed while the floor did). RaiseOnMap's own floor follows in the same call and wins.</summary>
    internal static void RaiseBegins()
    {
        var v = live;
        if (v == null || v.records == null) return;
        v.mapFloor = v.records.CurrentFloor;
        v.follow = true;
        v.stampArmed = -1;
    }

    // =================================================================== the title's warm (关卡设计, 2026-12-05 13:0x)

    /// <summary>
    /// The phone's once-a-launch work, done during the title instead of in the Space frame (关卡设计's ask, their L2 session,
    /// 2026-12-05 13:0x: the phone's first-run warm-up was one of the last costs there; Red 2026-12-05 10:29 / 10:30, the curtain
    /// covers only the title's first Level 0 room and the rest loads behind the running title, and 03:28 / 03:29, the player is
    /// not held while it loads). What Begin's warm and the run's first Layout would read and make at Space and keep for every
    /// later run: FrontRooms/PhoneDots looked up (Build keeps it) and the plain sprite; the current language's faces (VISITOR,
    /// the icons, and the 16-dot face of ja, ko, zh-Hans or zh-Hant); the soft hyphens; the strip's bake; the placeholder's
    /// rounded plates for the view of now; the held strip's texture and first compose, as the next run's Begin composes it.
    /// Begin and Build then find it done; without it, or after part of it, they do what is left at Space, as before, with the
    /// same results.
    /// The contract (land_warmstatics' CHANGES.md, section 3): call it on the title once the slot is built; one MoveNext a frame,
    /// main thread only. It yields only null (FrontRoomsWarmPass' convention), and each MoveNext is one bounded step (under 3 ms
    /// on an A14 / A15-class iPhone by the estimates, CHANGES 1.2; the legends' pixels and the held strip's compose come nearest).
    /// Its first step asks for the files it will read with Resources.LoadAsync (only those not read yet: the files the title's
    /// run preloads ask for), and it yields until they are in (at most FilesCapSeconds), so no step reads from disk on the main
    /// thread. Idempotent: a step that finds its work done goes on to the next in the same MoveNext, so a second run, or Begin
    /// after it, redoes nothing; a run started while a run's view is up (Begin has run) does nothing, and a run under way ends
    /// when Begin comes. A language changed before its last step (the compose) has its own faces read too, its files asked for
    /// first (three languages at the most). Safe to stop anywhere (Dispose, or no more MoveNext): a face and the bake are set in
    /// one go with their last step, so a part read sets nothing, and Begin finishes it rather than read its files again. It
    /// never throws (an exception is logged and ends it). Nothing here shows, sounds or touches the run.
    /// </summary>
    public static IEnumerator WarmStatics()
    {
        var warm = new StaticsWarm();
        while (warm.Next()) yield return null;
    }

    /// <summary>The longest WarmStatics waits for the files it asked for (the title's own preloads wait as long:
    /// FrontRooms3DGame.PreloadWaitCapSeconds); past it the steps load what is left as Begin would, once logged.</summary>
    const float FilesCapSeconds = 20f;

    /// <summary>WarmStatics' state: the stage reached, the files asked for, the language and the bake being read, the plates.</summary>
    sealed class StaticsWarm
    {
        int stage, languages, plate = -1;
        float filesFrom;
        bool capLogged;
        string filesFor, languageFor;
        Metrics plateMetrics;
        FrontRoomsPhoneAssets.LanguageRead language;
        FrontRoomsPhoneStrip.BakeRead bake;
        readonly List<ResourceRequest> files = new List<ResourceRequest>(12);

        /// <summary>One bounded step; false when nothing is left (all done, a run's view up, the phone off, or an exception).</summary>
        public bool Next()
        {
            // A run's view is up: Begin has read and composed what was left, and the held strip is that view's from now on. A
            // launch without the phone (FrontRoomsPhone.Enabled false: 关卡设计's binding sets it before the scene) warms nothing.
            if (live != null || !FrontRoomsPhone.Enabled) return false;
            try
            {
                return Step();
            }
            catch (Exception e)
            {
                // As Begin's warm: a failure stops nothing else, and Begin reads what is left at Space and says why.
                Debug.LogException(e);
                return false;
            }
        }

        // The stages in order: each does one bounded step and returns, or finds its work done and goes on at once.
        bool Step()
        {
            if (stage == 0)
            {
                // Every file the steps will read, asked for at once (those not read yet), so their loads run together.
                stage = 1;
                filesFor = LanguageCode();
                FrontRoomsPhoneAssets.RequestFiles(filesFor, files);
                FrontRoomsPhoneStrip.RequestFiles(files);
                filesFrom = Time.realtimeSinceStartup;
                if (files.Count > 0) return true;
            }
            if (stage == 1)
            {
                if (FilesPending()) return true;
                stage = 2;
            }
            if (stage == 2)
            {
                // The dots' shader, looked up once a launch (Build keeps it), and the plain sprite Build's plates take.
                stage = 3;
                if (dotsShader == null)
                {
                    DotsShader();
                    _ = FrontRoomsPhoneSprites.Solid;
                    return true;
                }
            }
            if (stage == 3)
            {
                if (LanguageStep()) return true;
                stage = 4;
            }
            if (stage == 4)
            {
                stage = 5;
                if (!FrontRoomsPhoneCanvas.HyphensRead)
                {
                    FrontRoomsPhoneCanvas.EnsureHyphens();
                    return true;
                }
            }
            if (stage == 5)
            {
                if (bake == null) bake = FrontRoomsPhoneStrip.BakeSteps();   // null: read already
                if (bake != null && bake.Next()) return true;
                bake = null;
                stage = 6;
            }
            if (stage == 6)
            {
                if (PlateStep()) return true;
                stage = 7;
            }
            if (stage == 7)
            {
                // A language chosen since the faces' stage: its faces too (its files asked for first), then the compose.
                if (LanguageStep()) return true;
                stage = 8;
                if (ComposeStartStrip()) return true;
            }
            return false;
        }

        // One step of the current language's faces; false once they are the loaded ones (or after the third language). A
        // language chosen meanwhile drops the read under way (it has set nothing) and has its own files asked for first, and
        // waited for.
        bool LanguageStep()
        {
            while (true)
            {
                var code = LanguageCode();
                if (language != null)
                {
                    if (code == languageFor && language.Step()) return true;
                    language = null;
                }
                if (FrontRoomsPhoneAssets.LoadedLanguage == code || languages >= 3) return false;
                if (code != filesFor)
                {
                    filesFor = code;
                    FrontRoomsPhoneAssets.RequestFiles(code, files);
                    filesFrom = Time.realtimeSinceStartup;
                }
                if (FilesPending()) return true;
                languages++;
                languageFor = code;
                language = new FrontRoomsPhoneAssets.LanguageRead(code);
            }
        }

        // True while a file asked for is still loading, up to FilesCapSeconds from the last ask (one null a frame meanwhile).
        // The files then stay in memory until a step reads them: nothing unloads them meanwhile (a request holds only its path
        // and type, so the list pins nothing; land_warmstatics' check, 2026-12-05).
        bool FilesPending()
        {
            var pending = false;
            for (var i = 0; i < files.Count && !pending; i++)
                pending = files[i] != null && !files[i].isDone;
            if (!pending || Time.realtimeSinceStartup - filesFrom < FilesCapSeconds) return pending;
            if (!capLogged)
            {
                capLogged = true;
                Debug.Log("[FrontRoomsPhoneView] WarmStatics: its files were still loading after " + FilesCapSeconds.ToString("0")
                    + " s; the steps go on and load what is left, as Begin would.");
            }
            return false;
        }

        // The placeholder's rounded plates (Layout's Round; FrontRoomsPhoneSprites.Rounded keeps one sprite a radius) for the view,
        // safe area, PHONE TEXT SIZE and language of now, as the run's first Layout measures them (Measure), four a step. A view
        // or a setting changed by Space has Layout make the others it asks for then, as before.
        bool PlateStep()
        {
            if (plate < 0)
            {
                Vector2 view;
                Rect safe;
                bool cjk;
                StepScreen(out view, out safe, out cjk);
                plateMetrics = Measure(view, safe, cjk);
                plate = 0;
            }
            if (plate >= Plates) return false;
            for (var end = Mathf.Min(Plates, plate + 4); plate < end; plate++)
                FrontRoomsPhoneSprites.Rounded(PlateTexels(PlateRadius(plateMetrics, plate)));
            return true;
        }
    }

    /// <summary>WarmStatics' last step: the held strip as the next run's Begin composes it, ComposeHeldStrip(FrontRoomsPhone.Dead)
    /// right after FrontRoomsPhone.BeginRun (the charge StartCharge01, so dead only at 0, and the segments it lights; not raised,
    /// so no RECHARGE; today's date, no event yet), so Begin's compose and the first frame's find it composed: its texture made,
    /// its texels filled, its mips built and uploaded here. True when it composed (Compose's own test: a strip already showing
    /// that returns at once). A start charge or a day that changes by Space composes again in Begin, as before.</summary>
    static bool ComposeStartStrip()
    {
        var start = Mathf.Clamp01(FrontRoomsPhone.StartCharge01);
        return HeldStrip().Compose(LanguageCode(), start > 0f, FrontRoomsPhone.SegmentsOf(start), Today8());
    }

    // FrontRooms/PhoneDots, looked up once a launch (WarmStatics during the title, or the first Build) and kept for every Build
    // after it (关卡设计 12-05 13:0x: the lookup was one of the Space frame's costs); looked up again while it is missing (the
    // warning stays once) and in the next play (ReleaseStatics).
    const string DotsShaderName = "FrontRooms/PhoneDots";
    static Shader dotsShader;

    static Shader DotsShader()
    {
        if (dotsShader == null) dotsShader = Shader.Find(DotsShaderName);
        return dotsShader;
    }

    // =================================================================== the preview (设置菜单, CONTRACT section 4)

    /// <summary>设置菜单's preview (IA section 8): the raised phone at the current settings on a fixed sample screen (a stored
    /// plan on the Map with the facing arrow, a long note, the documents), reading and changing nothing of the run: no drain,
    /// no events, no input, no sound. <paramref name="rect"/>, in <paramref name="parent"/>'s local space, stands for the
    /// player's whole screen: the screen is scaled into it and stands at its bottom centre, the phone on it where Measure puts it
    /// in the game (at the right, on a handheld (A78) and on a desktop (Red 12-05 08:07:22 "右边")), so it keeps its in-game share
    /// and place and PHONE TEXT SIZE shows; with the whole screen as rect the phone sits exactly where the game draws it. There,
    /// with play's own handset raised behind it (游戏视觉's body, a phone up at the pause), it lays no plastic of its own and its
    /// glass covers that handset's panel (P-A, 游戏视觉 12-04 21:15 §4: one phone; OverRaisedBody): the desktop's peek and the touch
    /// sheet's both pass the whole screen. Elsewhere (a picture column) play's handset is not under it: the game camera's picture
    /// leaves the held phone out (their body draws for no camera with a target texture), and the sheet covers the rest. It never
    /// ticks a lift and never takes the aside axis (Lift 1, no offset). Nothing
    /// opaque is drawn behind it. The three screens take turns every 2.6 s (the Map only with reduced motion). A second call
    /// replaces the first; <c>Preview(null, default)</c> removes it.</summary>
    public static void Preview(RectTransform parent, Rect rect) => PreviewOn(parent, rect, -1);

    /// <summary>The preview holding one screen: Notes (the long note) suits PHONE TEXT SIZE, the Map the other rows.</summary>
    public static void Preview(RectTransform parent, Rect rect, FrontRoomsPhonePage screen) => PreviewOn(parent, rect, (int)screen);

    static void PreviewOn(RectTransform parent, Rect rect, int screenIndex)
    {
        if (parent == null)
        {
            DropPreview();
            return;
        }
        if (preview == null || preview.previewParent != parent)
        {
            DropPreview();
            var go = new GameObject("Phone preview", typeof(RectTransform));
            var rt = (RectTransform)go.transform;
            rt.SetParent(parent, false);
            rt.anchorMin = rt.anchorMax = new Vector2(.5f, .5f);
            rt.pivot = Vector2.zero;
            go.AddComponent<RectMask2D>();
            preview = go.AddComponent<FrontRoomsPhoneView>();
            preview.isPreview = true;
            preview.previewParent = parent;
            preview.root = rt;
            preview.records = SampleRecords();
            preview.sampleLanguage = FrontRoomsLanguage.Current;
            preview.mapFloor = 1;
            preview.previewStarted = Time.unscaledTime;
            preview.Build();
        }
        preview.previewRect = rect;
        preview.previewPage = screenIndex;
        // Placed now, not at the next LateUpdate: a call made after this frame's LateUpdate (or a moving picture column)
        // would otherwise show one frame of the unplaced build (review 12-03). LateUpdate draws it again, harmlessly.
        preview.DrawPreview();
    }

    /// <summary>Takes the preview down and frees its GPU objects now. Unity calls OnDestroy only on a GameObject that was once
    /// active: a preview built under a hidden parent may never have been, or its parent is gone already while the C# object
    /// still holds the material and the textures.</summary>
    static void DropPreview()
    {
        var p = preview;
        preview = null;
        if ((object)p == null) return;
        if (p != null) p.enabled = false;   // no LateUpdate (DrawPreview) rebuilding the strip or mask before the deferred Destroy
        p.Release();                        // only managed fields and Discard; idempotent, so a later OnDestroy repeats it harmlessly
        if (p != null) Destroy(p.gameObject);
    }

    static FrontRoomsPhoneRecords SampleRecords()
    {
        var r = new FrontRoomsPhoneRecords();
        var plan = new FrontRoomsPhonePlan { floor = 1, source = "preview" };
        var cells = new List<FrontRoomsPhoneCell>();
        // Three rooms and a corridor, as a read plan shows them.
        AddRoom(cells, 0, 0, 4, 3, new GridCoord(0, 0));
        AddRoom(cells, 4, 1, 5, 1, new GridCoord(1, 0));
        AddRoom(cells, 9, 0, 3, 4, new GridCoord(2, 0));
        AddRoom(cells, 0, 3, 4, 3, new GridCoord(3, 0));
        Door(cells, new GridCoord(3, 1), 0);
        Door(cells, new GridCoord(8, 1), 0);
        Door(cells, new GridCoord(1, 2), 1);
        Window(cells, new GridCoord(10, 3), 1);
        plan.cells = cells.ToArray();
        plan.route = new[] { new GridCoord(1, 4), new GridCoord(1, 3), new GridCoord(1, 2), new GridCoord(2, 1), new GridCoord(3, 1),
            new GridCoord(4, 1), new GridCoord(6, 1), new GridCoord(8, 1), new GridCoord(9, 1), new GridCoord(10, 2) };
        plan.exits = new[] { new GridCoord(11, 3) };
        plan.hasYouAreHere = true;
        plan.youAreHere = new GridCoord(1, 4);
        r.StorePlan(plan);
        r.EnterRoom(1, new GridCoord(3, 0), "ROOM", null);
        r.EnterRoom(1, new GridCoord(0, 0), "OFFICE", null);
        r.ToggleStamp(1, new GridCoord(2, 0), FrontRoomsPhoneStamp.Key);
        // Two real sheets, every word from the language tables (review 12-03), their notes copied as 97 section 4.1 copies
        // a plan's: the LEVEL, then item 4. The B1 sheet's is the long note PHONE TEXT SIZE reflows.
        r.FileDocument(new FrontRoomsPhoneDocument
        {
            id = "preview:plan0", kind = FrontRoomsPhoneDocKind.Plan, title = FrontRoomsLanguage.T("EVACUATION PLAN · LEVEL 0"),
            floor = 1, roomName = "STAIR A", note = PlanNote(1, "4 EXIT BY STAIR, ONE FLOOR DOWN.")
        });
        r.FileDocument(new FrontRoomsPhoneDocument
        {
            id = "preview:plan1", kind = FrontRoomsPhoneDocKind.Plan, title = FrontRoomsLanguage.T("EVACUATION PLAN · LEVEL B1"),
            floor = 2, roomName = "LANDING", note = PlanNote(2, "4 STAIR DOORS ARE LOCKED. KEY AT SECURITY DESK.")
        });
        return r;
    }

    /// <summary>A plan's note as 97 section 4.1 copies it: its LEVEL, " · ", then its item 4 without the "4 ".</summary>
    static string PlanNote(int floor, string itemRow)
    {
        var item = FrontRoomsLanguage.T(itemRow);
        if (item.StartsWith("4 ", StringComparison.Ordinal)) item = item.Substring(2);
        return FrontRooms3DGame.FloorLabel(floor) + " · " + item;
    }

    static void AddRoom(List<FrontRoomsPhoneCell> cells, int x0, int y0, int w, int h, GridCoord room)
    {
        for (var y = y0; y < y0 + h; y++)
            for (var x = x0; x < x0 + w; x++)
                cells.Add(new FrontRoomsPhoneCell(new GridCoord(x, y), room,
                    x == x0 + w - 1 ? EdgeKind.Wall : EdgeKind.Open, y == y0 + h - 1 ? EdgeKind.Wall : EdgeKind.Open,
                    x == x0 ? EdgeKind.Wall : EdgeKind.Open, y == y0 ? EdgeKind.Wall : EdgeKind.Open));
    }

    static void Door(List<FrontRoomsPhoneCell> cells, GridCoord at, int side) => SetEdge(cells, at, side, EdgeKind.Door);

    static void Window(List<FrontRoomsPhoneCell> cells, GridCoord at, int side) => SetEdge(cells, at, side, EdgeKind.Window);

    static void SetEdge(List<FrontRoomsPhoneCell> cells, GridCoord at, int side, EdgeKind kind)
    {
        for (var i = 0; i < cells.Count; i++)
        {
            var c = cells[i];
            if (c.cell != at) continue;
            if (side == 0) c.east = kind; else if (side == 1) c.north = kind; else if (side == 2) c.west = kind; else c.south = kind;
            cells[i] = c;
        }
    }

    // =================================================================== build

    static RectTransform Node(string name, Transform parent)
    {
        var go = new GameObject(name, typeof(RectTransform));
        var rt = (RectTransform)go.transform;
        rt.SetParent(parent, false);
        rt.anchorMin = rt.anchorMax = Vector2.zero;
        rt.pivot = Vector2.zero;
        return rt;
    }

    static RectTransform Stretch(string name, Transform parent)
    {
        var rt = Node(name, parent);
        rt.anchorMin = Vector2.zero;
        rt.anchorMax = Vector2.one;
        rt.pivot = new Vector2(.5f, .5f);
        rt.offsetMin = rt.offsetMax = Vector2.zero;
        return rt;
    }

    static Image Img(string name, Transform parent, Color color, Sprite sprite = null)
    {
        var rt = Node(name, parent);
        var img = rt.gameObject.AddComponent<Image>();
        img.sprite = sprite != null ? sprite : FrontRoomsPhoneSprites.Solid;
        img.color = color;
        img.raycastTarget = false;
        return img;
    }

    static void Place(RectTransform rt, float x, float y, float w, float h)
    {
        rt.anchoredPosition = new Vector2(Mathf.Round(x), Mathf.Round(y));
        rt.sizeDelta = new Vector2(Mathf.Max(0f, Mathf.Round(w)), Mathf.Max(0f, Mathf.Round(h)));
    }

    static void Place(Graphic g, float x, float y, float w, float h) => Place(g.rectTransform, x, y, w, h);

    static void Place(RectTransform rt, Rect r) => Place(rt, r.x, r.y, r.width, r.height);

    static void Place(Graphic g, Rect r) => Place(g.rectTransform, r);

    /// <summary>The placeholder's rounded plates, in Layout's order: shadow, body rim, body, antenna rim, antenna, earpiece,
    /// screen well. PlateRadius gives the corner each takes in px, the one place for those numbers, so WarmStatics makes the
    /// sprites Layout will ask for (关卡设计's ask, 2026-12-05 13:0x: a sprite made is one fewer at Space).</summary>
    const int Plates = 7;

    static float PlateRadius(Metrics mm, int plate)
    {
        var radius = mm.side * 1.35f;
        var edge = Mathf.Max(1f, Mathf.Round(mm.side * .12f));
        switch (plate)
        {
            case 0: return radius + Mathf.Round(mm.side * .7f);
            case 1: return radius;
            case 2: return Mathf.Max(1f, radius - edge);
            case 3: return mm.antenna.width * .5f;
            case 4: return Mathf.Max(1f, mm.antenna.width * .5f - edge);
            case 5: return Mathf.Max(2f, Mathf.Round(mm.side * .32f)) * .5f;
            default: return Mathf.Max(2f, mm.side * .45f);
        }
    }

    /// <summary>A plate's sprite corner in texels (FrontRoomsPhoneSprites.Rounded's radius) for a corner of radiusPx px.</summary>
    static int PlateTexels(float radiusPx) => Mathf.Clamp(Mathf.RoundToInt(Mathf.Max(2f, radiusPx)), 2, 32);

    static void Round(Image img, float radiusPx)
    {
        var tex = PlateTexels(radiusPx);
        img.sprite = FrontRoomsPhoneSprites.Rounded(tex);
        img.type = Image.Type.Sliced;
        img.pixelsPerUnitMultiplier = tex / Mathf.Max(.5f, radiusPx);
    }

    void Build()
    {
        phone = Node("Phone", root);
        shadow = Img("shadow", phone, new Color(0f, 0f, 0f, .42f));
        antennaRim = Img("antenna rim", phone, BodyRim);
        antennaBody = Img("antenna", phone, BodyColor);
        rim = Img("body rim", phone, BodyRim);
        body = Img("body", phone, BodyColor);
        slot = Img("earpiece", phone, SlotColor);
        well = Img("screen well", phone, WellColor);

        screen = Node("Screen", phone);
        screen.gameObject.AddComponent<RectMask2D>();
        // The field in the resolved look where no 3D panel is under the dots (the placeholder, the preview: decision 3):
        // a flat colour, and in the preview the look's field with the glass's vignette (PreviewField). Square, as the
        // reference renders the glass.
        field = Node("field", screen).gameObject.AddComponent<RawImage>();
        field.raycastTarget = false;
        field.color = FieldA;
        // The dots: one RawImage over the whole glass, the mask its texture, nothing it catches (decision 3).
        dots = Stretch("dots", screen).gameObject.AddComponent<RawImage>();
        dots.raycastTarget = false;
        dots.uvRect = new Rect(0f, 0f, 1f, 1f);
        dots.color = Color.white;
        var shader = DotsShader();
        if (shader != null)
        {
            // Under 游戏视觉's body the layer reads their global _FR_PhoneScreen (backlight, look, dead), which nothing here
            // writes; with no panel under it a second material carries its own look (SetOwnLook). The preview never sits
            // under the body.
            if (!isPreview) dotsMaterial = NewDotsMaterial(shader, "Phone dots");
            ownMaterial = NewDotsMaterial(shader, isPreview ? "Phone preview dots" : "Phone dots (own look)");
        }
        else if (!shaderWarned)
        {
            shaderWarned = true;
            Debug.LogWarning("[FrontRoomsPhoneView] The shader FrontRooms/PhoneDots is missing: the phone shows its dot mask " +
                "in look A, without the strip, and 游戏视觉's panel stays in look A (LooksAB false).");
        }
        if (dotCanvas == null) dotCanvas = new FrontRoomsPhoneCanvas();
        stripBound = maskBound = null;
        ownLookSet = false;
        drawnValid = false;
        metricsValid = false;
    }

    static Material NewDotsMaterial(Shader shader, string name) =>
        new Material(shader) { name = name, hideFlags = HideFlags.HideAndDontSave };

    /// <summary>The one place a layer with no panel under it sets its look (decision 13): PhoneDots' _FR_ScreenOverride and
    /// _FR_ScreenValue on its own material (游戏视觉 12-04: both are in the shader's Properties, so the material's value
    /// stands over their global _FR_PhoneScreen on every API; a value for the global's own name is promised on none): the
    /// backlight (x = 1 - light: the low warning's dim, as their panel takes it), look A or B by FrontRoomsPhone.ScreenDark
    /// (y), alive (z 0; a dead placeholder hides the dots). The layer's other material never sets the override, so it
    /// follows the global.</summary>
    static void SetOwnLook(Material mat, bool dark, float light)
    {
        mat.SetFloat(ScreenOverrideId, 1f);
        mat.SetVector(ScreenValueId, new Vector4(1f - light, dark ? 1f : 0f, 0f, 0f));
    }

    // =================================================================== layout

    void Layout(Metrics mm)
    {
        m = mm;
        Place(phone, 0f, 0f, m.view.x, m.view.y);
        // The settings preview shows the placeholder handset: 游戏视觉's 3D body is not in the settings page. With the
        // body in, its 3D panel is the glass (系统设计 21:26: the body, the panel and the backlight in 3D): the layer draws
        // the dots and the strip alone (DrawFrame). P-A: nor does the preview over play's raised handset (overBody), whose
        // panel its glass then covers, so one phone shows (游戏视觉 12-04 21:15: "Two outlines read as a fault").
        var drawBody = DrawBezel || (isPreview && !overBody);
        laidBezel = DrawBezel;
        shadow.enabled = rim.enabled = body.enabled = slot.enabled = antennaRim.enabled = antennaBody.enabled = well.enabled = drawBody;
        // The plates' corners are PlateRadius's (the same numbers as before, kept in one place for WarmStatics).
        var shadowGrow = Mathf.Round(m.side * .7f);
        Place(shadow, m.body.x - shadowGrow + m.side * .25f, m.body.y - shadowGrow - m.side * .35f, m.body.width + 2f * shadowGrow, m.body.height + 2f * shadowGrow);
        Round(shadow, PlateRadius(m, 0));
        Place(rim, m.body);
        Round(rim, PlateRadius(m, 1));
        var edge = Mathf.Max(1f, Mathf.Round(m.side * .12f));
        Place(body, m.body.x + edge, m.body.y, m.body.width - 2f * edge, m.body.height - edge);
        Round(body, PlateRadius(m, 2));
        Place(antennaRim, m.antenna);
        Round(antennaRim, PlateRadius(m, 3));
        Place(antennaBody, m.antenna.x + edge, m.antenna.y, m.antenna.width - 2f * edge, m.antenna.height - edge);
        Round(antennaBody, PlateRadius(m, 4));
        var slotW = Mathf.Round(m.screen.width * .22f);
        var slotH = Mathf.Max(2f, Mathf.Round(m.side * .32f));
        Place(slot, m.screen.center.x - slotW * .5f, m.screen.yMax + (m.top - slotH) * .5f, slotW, slotH);
        Round(slot, PlateRadius(m, 5));
        var wellGrow = Mathf.Max(2f, Mathf.Round(m.side * .28f));
        Place(well, m.screen.x - wellGrow, m.screen.y - wellGrow, m.screen.width + 2f * wellGrow, m.screen.height + 2f * wellGrow);
        Round(well, PlateRadius(m, 6));

        // The glass: 144 P x 192 P whole px (Measure); the dots stretch over it, the field under them.
        Place(screen, m.screen);
        Place(field, 0f, 0f, m.screen.width, m.screen.height);
    }

    // =================================================================== per frame: input (the host calls it before the game)

    internal void TickInput(FrontRoomsInput.FrameSnapshot raw, bool liveNow)
    {
        if (isPreview) return;
        var usable = liveNow && FrontRoomsPhone.Raised && !FrontRoomsPhone.Dead && FrontRoomsPhone.RaiseProgress >= FrontRoomsPhone.ReadableLift && metricsValid;
        if (!usable)
        {
            PointerOff();
            if (!FrontRoomsPhone.Raised) { stampArmed = -1; fingers.Clear(); }
            FrontRoomsPhone.BackOffered = FrontRoomsPhone.Raised && (FrontRoomsPhone.ReaderOpen || stampArmed >= 0);
            return;
        }
        var kb = Keyboard.current;
        var mouse = Mouse.current;
        var pad = Gamepad.current;
        var touchMode = FrontRoomsHandheld.Active && FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Touch;
        if (!touchMode) TickPointer(mouse);
        var padInUse = FrontRoomsInput.PadInUse;
        var padDir = PadStep(pad);

        if (FrontRoomsPhone.ReaderOpen)
        {
            // The reader: E, S (or the pad's B) or a right click go back; the wheel and the d-pad scroll. The pause input (Esc,
            // Start) goes back too while the host's reading pause holds the world: the game hands it to the page then, as a
            // close-up's Esc exits (关卡设计, C6). Without that hold the game's own pause takes it and the page waits under it.
            if (raw.UseDown || raw.ShotBackDown || (raw.PauseDown && FrontRoomsPhone.HostHoldsWorld))
            {
                // N30: BACK's named keys retire its hint: the keys' E or S, a pad's BACK (FrontRoomsPhoneHints); never the touch
                // stick's pull-back, which arrives as ShotBackDown too (a finger is no key).
                if (!touchMode && !padInUse && (raw.UseDown || raw.ShotBackDown)) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Back, false);
                if (padInUse && raw.ShotBackDown) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Back, true);
                Back();
            }
            else
            {
                // In proportion to the wheel: about 3 lines a notch (the Input System gives about 1 a notch), a trackpad's
                // small steps stay small (review 12-03: a floor of half a line a frame raced through a memo).
                var wheel = mouse != null && !touchMode ? mouse.scroll.y.ReadValue() : 0f;
                if (Mathf.Abs(wheel) > .001f) readerScroll -= Mathf.Clamp(wheel * 3f, -6f, 6f) * LineDots * TypeScale;
                // N30: PAGE's keys retire its hint when the text could move that way (the scroll as last drawn).
                var drawn = screens.ScrollDrawn;
                var room = screens.ReaderMaxScroll;
                var half = LineDots * TypeScale * .5f;   // half a line: the reader draws the nearest whole line (Screens PyRound)
                if (padDir != 0)
                {
                    readerScroll -= padDir * LineDots * TypeScale * 3f;
                    if (padDir > 0 ? drawn > half : drawn < room - half) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Page, true);
                }
                if (kb != null && kb.pageDownKey.wasPressedThisFrame)
                {
                    readerScroll = ReaderPaged(1);
                    if (drawn < room - half) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Page, false);
                }
                if (kb != null && kb.pageUpKey.wasPressedThisFrame)
                {
                    readerScroll = ReaderPaged(-1);
                    if (drawn > half) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Page, false);
                }
            }
            FrontRoomsPhone.BackOffered = true;
            return;
        }

        // Screens: 1 2 3 on a keyboard, LB (the one before) and RB (the next) on a pad; each of the phone's keys, or the key it
        // moved to (Shortcuts).
        // N30: each key line below tells the key hints when it did something (FrontRoomsPhoneHints.Used), keys and pad apart,
        // after the line's own check that it acted; the pointer and a finger never do (they reach the actions elsewhere).
        EnsureShortcuts(kb, pad);
        var pageWas = page;
        if (Pressed(KeyPage1)) Show(FrontRoomsPhonePage.Map);
        else if (Pressed(KeyPage2)) Show(FrontRoomsPhonePage.Notes);
        else if (Pressed(KeyPage3)) Show(FrontRoomsPhonePage.Documents);
        if (page != pageWas) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Screens, false);
        pageWas = page;
        // The pad's shoulders, as in the menus' tabs and a terminal's pages: RB always deals from the right, Documents to Map too, and LB
        // from the left, Map to Documents too (SPEC section 6: the key decides, read before the wrap). Both in one frame are no page.
        var turn = (Pressed(PadPage) ? 1 : 0) - (Pressed(PadPagePrev) ? 1 : 0);
        if (turn != 0) Show(PageAfter(page, turn), turn);
        if (page != pageWas) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Screens, true);

        var wheelStep = WheelStep(mouse, touchMode);
        var padBack = padInUse && raw.ShotBackDown;
        if (page == FrontRoomsPhonePage.Map)
        {
            var zoomWas = zoom;
            if (wheelStep != 0) Zoom(wheelStep);
            if (zoom != zoomWas && screens.MapDrawn) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Zoom, false);
            zoomWas = zoom;
            if (padDir != 0) Zoom(padDir);
            if (zoom != zoomWas && screens.MapDrawn) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Zoom, true);
            var floorStep = 0;
            var floorKey = Pressed(KeyFloorDown) || Pressed(KeyFloorUp);
            var floorPad = Pressed(PadFloorDown) || Pressed(PadFloorUp);
            if (Pressed(KeyFloorDown) || Pressed(PadFloorDown)) floorStep = -1;
            if (Pressed(KeyFloorUp) || Pressed(PadFloorUp)) floorStep = 1;
            var floorWas = mapFloor;
            if (floorStep != 0) StepFloor(floorStep);
            if (mapFloor != floorWas)
            {
                if (floorKey) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Floor, false);
                if (floorPad) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Floor, true);
            }
            var cycleKey = Pressed(KeyCycle);
            var cyclePad = Pressed(PadCycle);
            var cycle = cycleKey || cyclePad;
            if (cycle) stampArmed = stampArmed >= 3 ? -1 : stampArmed + 1;
            if (cycleKey) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Stamp, false);
            if (cyclePad) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Stamp, true);
            if (raw.UseDown && stampArmed >= 0 && PlaceStampOnCurrent()) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Place, padInUse);
            if (padBack && stampArmed >= 0) stampArmed = -1;
        }
        else
        {
            var step = wheelStep != 0 ? -wheelStep : -padDir;
            var selWas = page == FrontRoomsPhonePage.Notes ? selNotes : selDocs;
            if (step != 0) MoveSelection(step);
            if ((page == FrontRoomsPhonePage.Notes ? selNotes : selDocs) != selWas) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.List, wheelStep == 0);
            if (raw.UseDown && OpenSelected()) FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Open, padInUse);
        }
        FrontRoomsPhone.BackOffered = stampArmed >= 0;
    }

    int WheelStep(Mouse mouse, bool touchMode)
    {
        if (mouse == null || touchMode) return 0;
        var y = mouse.scroll.y.ReadValue();
        var now = Time.unscaledTime;
        if (Mathf.Abs(y) <= .01f)
        {
            if (now - wheelAt > .2f) wheelArmed = true;
            return 0;
        }
        wheelAt = now;
        if (!wheelArmed) return 0;
        wheelArmed = false;
        navKeys = true;
        return y > 0f ? 1 : -1;
    }

    /// <summary>The d-pad's up (+1) and down (-1), again after 0.35 s held, then every 0.12 s.</summary>
    int PadStep(Gamepad pad)
    {
        if (pad == null) { padHeldDir = 0; return 0; }
        var dir = pad.dpad.up.isPressed ? 1 : pad.dpad.down.isPressed ? -1 : 0;
        var now = Time.unscaledTime;
        if (dir == 0) { padHeldDir = 0; return 0; }
        navKeys = true;
        if (dir != padHeldDir) { padHeldDir = dir; padRepeatAt = now + .35f; return dir; }
        if (now >= padRepeatAt) { padRepeatAt = now + .12f; return dir; }
        return 0;
    }

    /// <summary>PageDown (+1) or PageUp (-1) in the reader: from the line drawn (the reader draws the nearest whole line),
    /// the lines in view less one, one at the least, so each press moves the same whole lines and keeps one in view. Single
    /// type: the first press moves what 0.85 of the room gave (8 of 9 lines under a one-line title), with no drift after
    /// it. Double type (D21), where the head scrolls with the memo: 4 of 5 lines, 3 of 4 with the warn bar, where 0.85 of
    /// the room moved 4, 5, 4 ... of 5 and 4 of 4. The reader clamps the result (ScrollDrawn).</summary>
    float ReaderPaged(int dir)
    {
        var lp = LineDots * TypeScale;
        var room = screens.ReaderRoom;
        var inView = room >= lp - 2 * TypeScale ? (room - lp + 2 * TypeScale) / lp + 1 : 0;
        return FrontRoomsPhoneCanvas.PyRound(readerScroll / lp) * lp + dir * Mathf.Max(1, inView - 1) * lp;
    }

    // ------------------------------------------------------------------ the phone's own keys (review 12-03)

    // The phone's fixed keys: 1 2 3, Q, [ and ] on a keyboard; a pad's LB and RB, X (west) and the d-pad's left and right.
    // The key map leaves them free, so a binding the world still reads with the phone up can sit on one: the walk, END RUN,
    // SPRINT (its press puts the phone away, A79), and USE and BACK, which the phone takes. One press then did two things (USE
    // on X armed a stamp and placed it at once).
    // Such a key stays the binding's, and the phone's action moves to the key that binding left, following the chain when
    // that key is taken too: USE on X, so X places and A cycles the stamps. With no key left on the device the action stays
    // on the pointer and the touch screen; so too a pad's page key whose chain ends on a stick's press (2026-12-20: SPRINT's default, left by
    // a SPRINT moved onto LB): the thumb that walks clicks it, and RB alone still reaches every screen. The stamps and the levels have no
    // second key, so they take it: SPRINT on X, and LS cycles the stamps.
    internal const int KeyPage1 = 0, KeyPage2 = 1, KeyPage3 = 2, KeyCycle = 3, KeyFloorDown = 4, KeyFloorUp = 5, PadPage = 6, PadCycle = 7,
        PadFloorDown = 8, PadFloorUp = 9, PadPagePrev = 10, ShortcutCount = 11;
    // In the constants' order: every index from PadPage up is the pad's.
    static readonly string[] ShortcutHome = { "<keyboard>/1", "<keyboard>/2", "<keyboard>/3", "<keyboard>/q", "<keyboard>/leftbracket",
        "<keyboard>/rightbracket", "<gamepad>/rightshoulder", "<gamepad>/buttonwest", "<gamepad>/dpad/left", "<gamepad>/dpad/right",
        "<gamepad>/leftshoulder" };
    // A90 (2026-12-06): the pad's next screen is RB (was Y, which now raises and lowers the phone). LB is the one before since 2026-12-20
    // (Red's yes to the new default pad layout): until then it was SPRINT's, so reaching for "back" put the phone away and ran.
    // What the world reads with the phone up (FrontRoomsInput.PhoneLocked passes the walk and END RUN; the phone reads USE
    // and BACK raw; the host reads SPRINT's press, the set-aside, A79). SLOW and ZOOM are zeroed or held while it is up, so a
    // phone key on one of them does one thing.
    // PHONE itself since it became rebindable (12-11): with the phone up its key lowers it, so a phone key it takes moves on.
    static readonly FrontRoomsInput.Bind[] LiveKeyBinds = { FrontRoomsInput.Bind.Forward, FrontRoomsInput.Bind.Back,
        FrontRoomsInput.Bind.Left, FrontRoomsInput.Bind.Right, FrontRoomsInput.Bind.Use, FrontRoomsInput.Bind.Restart,
        FrontRoomsInput.Bind.Sprint, FrontRoomsInput.Bind.Phone };
    static readonly FrontRoomsInput.Bind[] LivePadBinds = { FrontRoomsInput.Bind.PadUse, FrontRoomsInput.Bind.PadBack,
        FrontRoomsInput.Bind.PadSprint, FrontRoomsInput.Bind.PadPhone };
    static readonly string[] shortcutPath = new string[ShortcutCount];
    static readonly UnityEngine.InputSystem.Controls.ButtonControl[] shortcutControl =
        new UnityEngine.InputSystem.Controls.ButtonControl[ShortcutCount];
    static readonly string[] boundSeen = new string[LiveKeyBinds.Length + LivePadBinds.Length];
    static bool shortcutsResolved;
    static Keyboard shortcutKb;
    static Gamepad shortcutPad;

    static bool Pressed(int k)
    {
        var c = shortcutControl[k];
        return c != null && c.wasPressedThisFrame;
    }

    /// <summary>Follows the bindings (compared by reference, so an unchanged frame costs nothing) and the devices in hand.</summary>
    static void EnsureShortcuts(Keyboard kb, Gamepad pad)
    {
        var changed = !shortcutsResolved;
        for (var i = 0; i < LiveKeyBinds.Length + LivePadBinds.Length; i++)
        {
            var b = i < LiveKeyBinds.Length ? LiveKeyBinds[i] : LivePadBinds[i - LiveKeyBinds.Length];
            var path = FrontRoomsInput.PathOf(b);
            if ((object)path == (object)boundSeen[i]) continue;
            boundSeen[i] = path;
            changed = true;
        }
        if (changed)
        {
            for (var k = 0; k < ShortcutCount; k++) shortcutPath[k] = ResolveShortcut(k);
            shortcutsResolved = true;
        }
        if (!changed && kb == shortcutKb && pad == shortcutPad) return;
        shortcutKb = kb;
        shortcutPad = pad;
        for (var k = 0; k < ShortcutCount; k++)
        {
            InputDevice device = k >= PadPage ? (InputDevice)pad : kb;
            var path = shortcutPath[k];
            shortcutControl[k] = device != null && path.Length > 0
                ? InputControlPath.TryFindControl<UnityEngine.InputSystem.Controls.ButtonControl>(device, path) : null;
        }
    }

    /// <summary>The key the phone's action <paramref name="k"/> is on: its own, or the one the binding that took it left
    /// (lower case; empty when the chain leaves the device or runs in a circle, and for a page key that ends on a stick's press).</summary>
    static string ResolveShortcut(int k)
    {
        var binds = k >= PadPage ? LivePadBinds : LiveKeyBinds;
        var device = k >= PadPage ? "<gamepad>/" : "<keyboard>/";
        var path = ShortcutHome[k];
        for (var hop = 0; hop <= binds.Length; hop++)
        {
            var taker = -1;
            for (var b = 0; b < binds.Length && taker < 0; b++)
                if (FrontRoomsInput.Normalise(FrontRoomsInput.PathOf(binds[b])) == path) taker = b;
            if (taker < 0) return path.StartsWith(device, StringComparison.Ordinal) && !((k == PadPage || k == PadPagePrev) && FrontRoomsInput.IsStickPress(path)) ? path : string.Empty;
            path = FrontRoomsInput.Normalise(FrontRoomsInput.DefaultPathOf(binds[taker]));
        }
        return string.Empty;
    }

    void TickPointer(Mouse mouse)
    {
        if (mouse == null) { PointerOff(); return; }
        var held = mouse.rightButton.isPressed;
        if (held && !pointerOn)
        {
            pointerOn = true;
            rmbDownAt = Time.unscaledTime;
            rmbTravel = 0f;
            pointerNoted = false;
            pointerPos = ScreenOrigin() + new Vector2(m.screen.width * .5f, m.screen.height * .55f);
        }
        if (!pointerOn) return;
        FrontRoomsPhone.PointerActive = true;
        if (held)
        {
            var d = mouse.delta.ReadValue() * Mathf.Max(.5f, m.view.y / 1080f);
            rmbTravel += d.magnitude;
            var o = ScreenOrigin();
            // The tip stays on rows 14-191 (DotOf's row = 191 - floor(y / Ph)): rows 0-13 are the strip's, where the screens
            // draw no pointer, and the switcher's targets reach up to row 0, so a tip there would step floors unseen. The
            // bound sits half a px below row 13's lowest px, clear of float rounding.
            var top = o.y + (FrontRoomsPhoneCanvas.H - FrontRoomsPhoneCanvas.MatrixTop) * DotPy() - .5f;
            pointerPos = new Vector2(Mathf.Clamp(pointerPos.x + d.x, o.x, o.x + m.screen.width - 1f), Mathf.Clamp(pointerPos.y + d.y, o.y, top));
            if (mouse.leftButton.wasPressedThisFrame) { lmbDown = true; Down(PointerId, pointerPos); }
            else if (lmbDown && mouse.leftButton.isPressed) Drag(PointerId, pointerPos);
            if (lmbDown && mouse.leftButton.wasReleasedThisFrame) { lmbDown = false; Up(PointerId, pointerPos, false); }
            // N30: the pointer was used, not a quick BACK click: held .25 s, 6 px of travel, or a click while held.
            if (!pointerNoted && (Time.unscaledTime - rmbDownAt >= .25f || rmbTravel >= 6f || lmbDown))
            {
                pointerNoted = true;
                FrontRoomsPhoneHints.Used(FrontRoomsPhoneHints.Hint.Pointer, false);
            }
            return;
        }
        // Released: a quick right click with no travel is BACK.
        var quick = Time.unscaledTime - rmbDownAt < .25f && rmbTravel < 6f;
        PointerOff();
        if (quick) Back();
    }

    void PointerOff()
    {
        if (lmbDown) Up(PointerId, pointerPos, true);
        lmbDown = false;
        pointerOn = false;
        FrontRoomsPhone.PointerActive = false;
    }

    Vector2 ScreenOrigin() => new Vector2(m.screen.x, m.screen.y + LiftOffset());

    float LiftOffset()
    {
        if (isPreview) return 0f;
        // A78: on the aside axis the layer is not drawn while the phone moves (RaisedScreen stands in), and at Lift 1.0 it stands
        // at its place, so no offset there (motion_iface.md section 5; review F5).
        if (FrontRoomsPhone.LiftAside) return 0f;
        // (1 - Lift) x the travel below its place: the same for the layer and 游戏视觉's body.
        var e = FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.OutCubic, Mathf.Clamp01(drawLift));
        return -(1f - e) * LiftTravel(m);
    }

    // 游戏视觉's body A around the screen (12-03, Kit_Phone_Handset): around a 3 : 4 screen 56 mm tall it reaches 34.1 mm left
    // of the screen's centre (its volume rocker) and 33.0 mm right (the shell), 0.60893 and 0.58929 x the screen's height
    // (the model's own bounds, turned to face the eye), and its antenna knob stands 24.1 mm, 0.43036 x the height, above the
    // screen's top; it runs off the bottom of the frame. Each ratio is the kit's to five places, rounded up, and BodyBox
    // rounds its edges outward, so the box holds the drawn body and their shell never narrows to fit it; the slide keeps to
    // the body's within 0.01 px (their ask, 12-04 13:53: 0.589 and 0.430 fell short of the kit).
    const float BodyKnobAbove = .43036f, BodyLeftOfHeight = .60893f, BodyRightOfHeight = .58929f;
    // The shell's own top, 14.5 mm above the screen's (0.25893 x its height, rounded up as above): between it and the knob's top
    // only the antenna knob stands, so the box's corners there are the world (OverBody).
    const float BodyShellAbove = .25893f;
    // How that body meets a screen off 3 : 4 (FrontRoomsPhoneBody.ScreenAspect and MaxStretch, and its Pose): it stretches
    // across by at most 1.12, then grows whole until its panel covers the screen, up to 1.6 view heights (the Pose's own cap;
    // past it the screen's ink runs onto the plastic). The grid's glass is 3 : 4 on every device, so it neither stretches nor
    // grows past whole-pixel rounding; the box and the raise's travel below follow it all the same (12-03: when 19 columns
    // widened an iPhone's screen the drawn body passed BodyRect by about 31 pt a side).
    const float BodyScreenAspect = .75f, BodyMaxStretch = 1.12f, BodyPanelMinOfView = .05f, BodyPanelMaxOfView = 1.6f;

    /// <summary>游戏视觉's panel around <paramref name="screen"/>: its height (the screen's, or more where the screen is wider
    /// than the stretch reaches, held to 0.05 to 1.6 view heights as the body holds it) and how much it is stretched across.
    /// Centred on the screen.</summary>
    static void BodyPanel(Rect screen, float viewH, out float panelH, out float stretch)
    {
        var ratio = screen.width / Mathf.Max(1f, screen.height) / BodyScreenAspect;
        stretch = Mathf.Clamp(ratio, 1f / BodyMaxStretch, BodyMaxStretch);
        panelH = Mathf.Max(screen.height, screen.width / (BodyScreenAspect * stretch));
        var vh = Mathf.Max(1f, viewH);
        panelH = Mathf.Clamp(panelH, BodyPanelMinOfView * vh, BodyPanelMaxOfView * vh);
    }

    /// <summary>The top of 游戏视觉's body (its antenna knob) at Lift 1, pixels from the bottom.</summary>
    static float BodyTop(Rect screen, float viewH)
    {
        float panelH, stretch;
        BodyPanel(screen, viewH, out panelH, out stretch);
        return screen.center.y + (.5f + BodyKnobAbove) * panelH;
    }

    /// <summary>The top of 游戏视觉's shell (below its antenna knob) at Lift 1, pixels from the bottom.</summary>
    static float ShellTop(Rect screen, float viewH)
    {
        float panelH, stretch;
        BodyPanel(screen, viewH, out panelH, out stretch);
        return screen.center.y + (.5f + BodyShellAbove) * panelH;
    }

    /// <summary>How far below its place the raise starts: until the phone's top has left the frame. With 游戏视觉's body
    /// (DrawBezel false) its top is the antenna knob, and the layer slides by that same amount, so screen and body stay in
    /// register.</summary>
    static float LiftTravel(Metrics mm) =>
        DrawBezel ? mm.body.yMax + mm.antenna.height + 8f : BodyTop(mm.screen, mm.view.y);

    /// <summary>The raised phone's whole body, screen pixels, bottom-left origin, at Lift 1: the placeholder's, or with
    /// 游戏视觉's body its box (0.60893 x its panel's height left of the centre and 0.58929 right, times the stretch; the
    /// frame bottom to the knob's top), each edge rounded outward to a whole pixel, so it always holds the drawn body.</summary>
    static Rect BodyBox(Metrics mm)
    {
        if (DrawBezel) return Rect.MinMaxRect(mm.body.xMin, Mathf.Max(0f, mm.body.yMin), mm.body.xMax, mm.body.yMax);
        float panelH, stretch;
        BodyPanel(mm.screen, mm.view.y, out panelH, out stretch);
        var cx = mm.screen.center.x;
        return Rect.MinMaxRect(Mathf.Floor(cx - BodyLeftOfHeight * panelH * stretch), 0f, Mathf.Ceil(cx + BodyRightOfHeight * panelH * stretch),
            Mathf.Ceil(BodyTop(mm.screen, mm.view.y)));
    }

    /// <summary>The glass the player sees, with the screen's bottom-left at <paramref name="origin"/>: the screen, and with
    /// 游戏视觉's body its lit panel where that reaches further. With the grid's 3 : 4 glass the panel is the screen itself
    /// (its stretch takes up the whole-pixel rounding) on every device, so no blank lit glass lies round the ink.</summary>
    Rect GlassAt(Vector2 origin)
    {
        var r = new Rect(origin, m.screen.size);
        if (DrawBezel || isPreview) return r;
        float panelH, stretch;
        BodyPanel(m.screen, m.view.y, out panelH, out stretch);
        var halfW = .5f * BodyScreenAspect * stretch * panelH;
        var c = r.center;
        return Rect.MinMaxRect(Mathf.Min(r.xMin, c.x - halfW), Mathf.Min(r.yMin, c.y - .5f * panelH), Mathf.Max(r.xMax, c.x + halfW), Mathf.Max(r.yMax, c.y + .5f * panelH));
    }

    // =================================================================== actions

    // A key or a soft key: the deal's side is the key's place against the page shown (SPEC section 9.1: sign(new - old)).
    void Show(FrontRoomsPhonePage s) => Show(s, Math.Sign((int)s - (int)page));

    static readonly int PageCount = Enum.GetValues(typeof(FrontRoomsPhonePage)).Length;

    /// <summary>The page <paramref name="step"/> after <paramref name="from"/> in the phone's order, or before it with a minus, wrapping at
    /// both ends: a pad's RB (+1) and LB (-1). Pure, for the tests.</summary>
    public static FrontRoomsPhonePage PageAfter(FrontRoomsPhonePage from, int step) =>
        (FrontRoomsPhonePage)((((int)from + step) % PageCount + PageCount) % PageCount);

    /// <summary>The page <paramref name="s"/>; a change deals the new page in from <paramref name="side"/> (+1 the right, -1
    /// the left: 4 · 重新发牌, option B, DealBegin), or cuts to it with 0 (RaiseOnMap's, in the dark raise).</summary>
    void Show(FrontRoomsPhonePage s, int side)
    {
        if (s != FrontRoomsPhonePage.Map) stampArmed = -1;
        if (page == s) return;
        page = s;
        if (side != 0) DealBegin(side, DealPage);
        else if (dealOn) EndDeal();
        if (!isPreview) FrontRoomsPhone.SetShowing(s);
    }

    void Zoom(int step)
    {
        zoom = Mathf.Clamp(zoom + step, 0, ZoomSteps.Length - 1);
    }

    void StepFloor(int step)
    {
        records.FloorsShown(floorsShown);
        var i = floorsShown.IndexOf(mapFloor);
        if (i < 0) i = 0;
        var j = Mathf.Clamp(i + step, 0, floorsShown.Count - 1);
        if (j == i) return;
        mapFloor = floorsShown[j];
        follow = true;
        stampArmed = -1;
        // the map deals from the triangle's side, the floor word cut (SPEC section 6, A3; section 8)
        DealBegin(Math.Sign(step), DealFloor);
    }

    // True when a stamp went on (or came off) the player's room: what PLACE's key hint counts (N30).
    bool PlaceStampOnCurrent()
    {
        var f = records.Floor(mapFloor);
        var placed = f != null && f.HasCurrent && mapFloor == records.CurrentFloor;
        if (placed) records.ToggleStamp(mapFloor, f.CurrentRoom, (FrontRoomsPhoneStamp)stampArmed);
        stampArmed = -1;
        return placed;
    }

    void MoveSelection(int step)
    {
        navKeys = true;
        BuildItems();
        if (items.Count == 0) return;
        if (page == FrontRoomsPhonePage.Notes) selNotes = Mathf.Clamp(selNotes + step, 0, items.Count - 1);
        else selDocs = Mathf.Clamp(selDocs + step, 0, items.Count - 1);
    }

    // True when OPEN's key did something (N30): a plan shown, the reader opened, or its refusal said.
    bool OpenSelected()
    {
        BuildItems();
        var i = page == FrontRoomsPhonePage.Notes ? selNotes : selDocs;
        return i >= 0 && i < items.Count && Open(items[i]);
    }

    bool Open(FrontRoomsPhoneDocument d)
    {
        if (d == null || isPreview) return false;
        if (d.kind == FrontRoomsPhoneDocKind.Plan)
        {
            // A stored plan never pauses (A67): it shows on the map, at its floor.
            records.MarkOpened(d);
            mapFloor = d.floor;
            follow = true;
            // one deal from the left (Map is the leftmost key), the floor change folded in (SPEC section 6, A4)
            Show(FrontRoomsPhonePage.Map, -1);
            return true;
        }
        if (!ReaderMayOpenNow(FrontRoomsInput.RawFrame()))
        {
            toastText = FrontRoomsLanguage.T("STAND STILL TO READ");
            toastUntil = Time.unscaledTime + StandStillSeconds;
            return FrontRoomsPhoneHints.RefusalCountsAsOpen;
        }
        if (d.id == RulesId) FrontRoomsCodex.MarkRead();
        records.MarkOpened(d);
        readerDoc = d;
        readerScroll = 0f;
        // the reader deals in from the right (SPEC section 6, A2); its pause does not stop the deal (unscaled time)
        DealBegin(1, DealPage);
        FrontRoomsPhone.SetReader(true);
        return true;
    }

    /// <summary>关卡设计's gate when it is set (FrontRoomsPhone.ReaderMayOpen), else the phone's own: no move input, under
    /// 0.35 m/s.</summary>
    static bool ReaderMayOpenNow(FrontRoomsInput.FrameSnapshot raw)
    {
        var gate = FrontRoomsPhone.ReaderMayOpen;
        if (gate != null)
        {
            try { return gate(); }
            catch (Exception e) { Debug.LogException(e); }
        }
        return raw.Move.sqrMagnitude < .01f && FrontRoomsPhoneHost.PlayerSpeed < .35f;
    }

    /// <summary>FrontRoomsPhone.RaiseOnMap: the Map at <paramref name="floor"/>, following the player there.</summary>
    internal static void ShowMapFloor(int floor)
    {
        if (live == null) return;
        live.mapFloor = floor;
        live.follow = true;
        live.stampArmed = -1;
        // a cut: it comes in the dark raise, where nothing is readable (SPEC sections 6 and 9.1)
        live.Show(FrontRoomsPhonePage.Map, 0);
    }

    /// <summary>BACK (the touch button in USE's place, the pad's B, E or S in the reader, a right click): closes the reader,
    /// or puts a picked stamp back.</summary>
    public static void Back()
    {
        if (live != null) live.BackHere();
    }

    void BackHere()
    {
        if (FrontRoomsPhone.ReaderOpen)
        {
            // BACK: the list deals in from the left, its selection and scroll as they were (SPEC section 6, A2)
            DealBegin(-1, DealPage);
            FrontRoomsPhone.SetReader(false);
            readerDoc = null;
            return;
        }
        stampArmed = -1;
    }

    // =================================================================== touch and the pointer (the touch layer forwards fingers)

    /// <summary>A finger at <paramref name="px"/> (screen pixels, bottom-left) is on the raised phone: the touch layer gives it here.
    /// The glass and 8 pt around it, not the whole body (设置菜单's option A, IA section 8.6, 12-03): the body's plastic runs
    /// over the stick's rest on an iPhone, and over the whole width from 150 % text on an SE, where a finger must still walk
    /// and look with the phone up (A72). The glass is the one drawn (GlassAt: the screen, with the grid's 3 : 4 glass). A
    /// finger off the ink acts on the ink's nearest point (LocalOf). A78: false while the phone moves on the aside axis (no new
    /// finger on the moving phone; Lift is exactly 1.0 at rest there, MS 7.3), but for L4's nudge (TouchRefusedMoving). γ: on the
    /// glass as 游戏视觉's body draws it, swayed or turned (GlassPx).</summary>
    public static bool TouchesPhone(Vector2 px)
    {
        if (live == null || !live.metricsValid || !FrontRoomsPhone.Raised || !FrontRoomsPhone.Live) return false;
        if (TouchRefusedMoving) return false;
        var o = live.ScreenOrigin();
        if (o.y >= live.m.view.y) return false;
        var g = live.GlassAt(o);
        var e = TouchMargin;
        px = live.GlassPx(px);
        return px.x >= g.xMin - e && px.x <= g.xMax + e && px.y >= g.yMin - e && px.y <= g.yMax + e;
    }

    /// <summary>A finger at <paramref name="px"/> is on the raised phone's glass itself (TouchesPhone without the 8 pt margin).
    /// The touch layer tests it first, then the margin, then the plastic (GESTURE_SPEC 4.2). A78: false while the phone moves on
    /// the aside axis. γ: the glass as drawn (GlassPx).</summary>
    public static bool TouchesGlass(Vector2 px)
    {
        if (live == null || !live.metricsValid || !FrontRoomsPhone.Raised || !FrontRoomsPhone.Live) return false;
        if (TouchRefusedMoving) return false;
        var o = live.ScreenOrigin();
        if (o.y >= live.m.view.y) return false;
        var g = live.GlassAt(o);
        px = live.GlassPx(px);
        return px.x >= g.xMin && px.x <= g.xMax && px.y >= g.yMin && px.y <= g.yMax;
    }

    /// <summary>A finger at <paramref name="px"/> is over the raised phone, glass or plastic (BodyRect where the phone stands
    /// now): A78's trigger area (Red 2026-12-04 20:39), the plastic's push and look, and with a pad or keyboard in hand a finger
    /// there keeps that mode and a HOLD phone up (the touch layer, review 12-04). False while the phone moves on the aside axis.
    /// γ: the body as drawn, swayed with its glass (GlassPx). With 游戏视觉's body, up to its shell's top (ShellTop), not the knob's:
    /// BodyBox reaches the antenna knob's top across the body's whole width, and the corners beside the knob are the world, where
    /// a quick look to the right had set the phone aside (land_deskright's report, 12-05: Red's "手机覆盖的区域作为trigger area", 12-04
    /// 20:39, is the area the phone covers; the band is on screen on the iPads but the mini and on the Duo's inner display, 0.171
    /// of the glass's height tall, about 87 pt on an 11- or 13-inch iPad at 100 %, beside the narrow knob).</summary>
    public static bool OverBody(Vector2 px)
    {
        if (TouchesPhone(px)) return true;
        if (live == null || !live.metricsValid || !FrontRoomsPhone.Raised || !FrontRoomsPhone.Live) return false;
        if (TouchRefusedMoving) return false;
        px = live.GlassPx(px);
        var b = BodyBox(live.m);
        var dy = live.LiftOffset();
        // 游戏视觉's body runs off the bottom of the frame; the placeholder's has a bottom of its own.
        var bottom = DrawBezel ? b.yMin + dy : float.NegativeInfinity;
        // ... and above its shell only the knob: no trigger there (the placeholder's body has no knob in its box)
        var top = DrawBezel ? b.yMax : Mathf.Min(b.yMax, Mathf.Ceil(ShellTop(live.m.screen, live.m.view.y)));
        return px.x >= b.xMin && px.x <= b.xMax && px.y >= bottom && px.y <= top + dy;
    }

    /// <summary>A78 (review m4): a finger at <paramref name="px"/> lands on the body as it leaves after a set-aside's commit (the
    /// rules away, 0 &lt; Lift &lt; 1 on the aside axis): BodyBox shifted right by (1 - Lift) x AsideTravelPx, the flat slide (游戏视觉's
    /// turn from a = 0.12 stays inside it near enough). The touch layer drops such a look finger's tap, which would otherwise reach
    /// a door behind the phone (LocksWorld is already false).</summary>
    public static bool OnDepartingBody(Vector2 px)
    {
        if (live == null || !live.metricsValid || FrontRoomsPhone.Raised || !FrontRoomsPhone.Live) return false;
        if (!FrontRoomsPhone.LiftAside || FrontRoomsPhone.Lift <= 0f || FrontRoomsPhone.Lift >= 1f) return false;
        var b = BodyBox(live.m);
        var shift = (1f - FrontRoomsPhone.Lift) * FrontRoomsPhone.AsideTravelPx;
        var bottom = DrawBezel ? b.yMin : float.NegativeInfinity;
        return px.x >= b.xMin + shift && px.x <= b.xMax + shift && px.y >= bottom && px.y <= b.yMax;
    }

    /// <summary>The finger's margin around the glass: 8 pt, in screen pixels.</summary>
    static float TouchMargin => 8f * Mathf.Max(.01f, FrontRoomsHandheld.PointScale);

    // A78: no new finger on the phone while it moves on the aside axis (GESTURE_SPEC 5.4; Lift is exactly 1.0 at rest there, MS 7.3),
    // except while its only motion is L4's 6 pt nudge on a plastic tap or the settle that follows it (FrontRoomsPhone.NudgeMotion):
    // that is no move aside, and a key or the glass tapped just after the plastic must still take the tap (check D3, 12-05).
    static bool TouchRefusedMoving => FrontRoomsPhone.LiftAside && FrontRoomsPhone.Lift < 1f && !FrontRoomsPhone.NudgeMotion;

    /// <summary>A point on the screen, from its bottom-left: a finger off the ink (in TouchesPhone's 8 pt margin) acts on the
    /// ink's nearest point (a thumb that lands just below a soft key presses it); the desktop pointer stays where it is.</summary>
    Vector2 LocalOf(int id, Vector2 px)
    {
        var local = px - ScreenOrigin();
        if (id == PointerId) return local;
        return new Vector2(Mathf.Clamp(local.x, 0f, Mathf.Max(0f, m.screen.width - .5f)), Mathf.Clamp(local.y, 0f, Mathf.Max(0f, m.screen.height - .5f)));
    }

    // γ: each finger on the glass as drawn (GlassPx), its own screen point kept for the slop (Drag) and the tap (Up)
    public static void TouchBegan(int id, Vector2 px) { if (live != null) live.Down(id, live.GlassPx(px), px); }

    public static void TouchMoved(int id, Vector2 px) { if (live != null) live.Drag(id, live.GlassPx(px), px); }

    // γ: the finger's own point; Up reads the tap where it came down on the glass as drawn plus its own travel (check F2, 12-05)
    public static void TouchEnded(int id, Vector2 px, bool cancelled) { if (live != null) live.Up(id, px, cancelled); }

    // γ, the held sway's taps (HELD_MOTION_SPEC 3.5; 游戏视觉's asks of 12-05 01:36): while their body hands over (BodyHandsOver:
    // off its registered pose, or mid-crossfade) a touch is mapped through the four corners of the glass as it drew it last
    // (FrontRoomsPhoneBody.TryGetScreenCorners: bl, br, tr, tl, its camera's pixels) into the glass's own coordinates, a projective
    // quad, and given back as the screen point it would be on the glass at its registered place (GlassAt round ScreenOrigin),
    // so the rows, the map's pan and A78's trigger areas (TouchesGlass, TouchesPhone, OverBody) take it as today. Registered, or
    // with no body or no corners, the point as it is: today's rects, so Reduce Motion and CAMERA MOTION 0 %, where their body
    // stays registered, change nothing. The corners are read once a frame: the pose last drawn, which the finger saw.
    static readonly Vector2[] heldCorners = new Vector2[4];
    static int heldCornersFrame = -1;
    static bool heldCornersOk;
    static Camera[] cameraBuffer = new Camera[8];

    Vector2 GlassPx(Vector2 px)
    {
        if (!metricsValid || !BodyHandsOver) return px;
        if (heldCornersFrame != Time.frameCount)
        {
            heldCornersFrame = Time.frameCount;
            heldCornersOk = HeldCorners(heldCorners);
        }
        Vector2 uv;
        if (!heldCornersOk || !QuadToSquare(heldCorners, px, out uv)) return px;
        var g = GlassAt(ScreenOrigin());
        return new Vector2(g.xMin + uv.x * g.width, g.yMin + uv.y * g.height);
    }

    // Their glass's corners in Screen pixels: their camera's pixels scaled onto the screen, as their GetFrame scales ScreenRect.
    static bool HeldCorners(Vector2[] corners)
    {
        var body = FrontRoomsPhoneBody.Current;
        var cam = BodyCamera();
        if (body == null || cam == null || !body.TryGetScreenCorners(cam, corners)) return false;
        var r = cam.pixelRect;
        if (r.width < 1f || r.height < 1f) return false;
        float sx = Screen.width / r.width, sy = Screen.height / r.height;
        for (var i = 0; i < 4; i++) corners[i] = new Vector2((corners[i].x - r.x) * sx, (corners[i].y - r.y) * sy);
        return true;
    }

    // The camera their body poses for (FrontRoomsPhoneBody's ViewCamera rule): its CameraOverride when active, else the deepest
    // active game camera with no target texture that draws the world (layer 0).
    static Camera BodyCamera()
    {
        var over = FrontRoomsPhoneBody.CameraOverride;
        if (over != null && over.isActiveAndEnabled) return over;
        Camera best = null;
        var depth = float.NegativeInfinity;
        var n = Camera.allCamerasCount;
        if (cameraBuffer.Length < n) cameraBuffer = new Camera[Mathf.Max(n, cameraBuffer.Length * 2)];
        n = Camera.GetAllCameras(cameraBuffer);
        for (var i = 0; i < n; i++)
        {
            var c = cameraBuffer[i];
            if (c == null || !c.isActiveAndEnabled || c.targetTexture != null || c.cameraType != CameraType.Game) continue;
            if ((c.cullingMask & 1) == 0) continue;
            if (c.depth > depth) { depth = c.depth; best = c; }
        }
        return best;
    }

    /// <summary>γ: where <paramref name="p"/> lies in the quad <paramref name="q"/> (bl, br, tr, tl) as (u, v) on the unit square,
    /// 0..1 on it and beyond it outside: the inverse, by its adjugate, of the projective map that takes the square onto the quad
    /// (Heckbert's square-to-quad), so a glass seen turned or in perspective maps exactly. False for a degenerate quad or a point
    /// on its vanishing line. Pure, for the EditMode tests.</summary>
    internal static bool QuadToSquare(Vector2[] q, Vector2 p, out Vector2 uv)
    {
        uv = default(Vector2);
        double x0 = q[0].x, y0 = q[0].y, x1 = q[1].x, y1 = q[1].y, x2 = q[2].x, y2 = q[2].y, x3 = q[3].x, y3 = q[3].y;
        // the square onto the quad: x = (a u + b v + c) / (g u + h v + 1), y = (d u + e v + f) / (g u + h v + 1)
        double sx = x0 - x1 + x2 - x3, sy = y0 - y1 + y2 - y3;
        double dx1 = x1 - x2, dx2 = x3 - x2, dy1 = y1 - y2, dy2 = y3 - y2;
        var den = dx1 * dy2 - dx2 * dy1;
        if (Math.Abs(den) < 1e-9) return false;
        double g = (sx * dy2 - dx2 * sy) / den, h = (dx1 * sy - sx * dy1) / den;
        double a = x1 - x0 + g * x1, b = x3 - x0 + h * x3, c = x0;
        double d = y1 - y0 + g * y1, e = y3 - y0 + h * y3, f = y0;
        // the quad back onto the square (the adjugate: its scale cancels in the division)
        double px = p.x, py = p.y;
        var w = (d * h - e * g) * px + (b * g - a * h) * py + (a * e - b * d);
        if (Math.Abs(w) < 1e-12) return false;
        uv = new Vector2((float)(((e - f * h) * px + (c * h - b) * py + (b * f - c * e)) / w),
            (float)(((f * g - d) * px + (a - c * g) * py + (c * d - a * f)) / w));
        return true;
    }

    public static void TouchCancelAll() { if (live != null) live.fingers.Clear(); }

    /// <summary>A78 (GESTURE_SPEC 4.2): the touch layer took finger <paramref name="id"/> for a push. It is dropped with no tap,
    /// and what it moved goes back to where it came down: the plan's pan and follow, the list's or the reader's scroll (on the
    /// page it scrolled), the selection's highlight. A pending finger has had no move forwarded, so usually nothing moved.</summary>
    public static void TouchStolen(int id) { if (live != null) live.Steal(id); }

    /// <summary>A78: the view's slop (Slop: a drag, not a tap, past it) in points: the glass's and its margin's push slop (8.2 pt on
    /// an SE to 14.8 on an iPad mini, GESTURE_SPEC 4.1); 8 with no layout yet.</summary>
    public static float TouchSlopPoints =>
        live != null && live.metricsValid ? live.Slop / Mathf.Max(.01f, FrontRoomsHandheld.PointScale) : 8f;

    /// <summary>A78 (review C3): finger <paramref name="id"/>, given here by TouchBegan, is on the map's plan, LocalOf's clamp
    /// included, so a thumb that lands in the 8 pt margin beside the plan pans it as today. False with a dead battery (Down takes
    /// no finger then, so every glass and margin finger is judged).</summary>
    public static bool TouchOnPlan(int id)
    {
        Finger f;
        return live != null && live.fingers.TryGetValue(id, out f) && f.target == TMap;
    }

    /// <summary>A78: what finger <paramref name="id"/> came down on (FrontRoomsPhoneScreens' targets: TList and TReader take the
    /// +/-30 degree cone, FrontRoomsPhoneGesture.ListConeDeg); FrontRoomsPhoneScreens.TNone for a finger the view does not hold.</summary>
    public static int TargetOf(int id)
    {
        Finger f;
        return live != null && live.fingers.TryGetValue(id, out f) ? f.target : TNone;
    }

    /// <summary>A78: TargetOf is a list or the reader (the cone of FrontRoomsPhoneGesture.ListConeDeg).</summary>
    public static bool TouchOnScroller(int id)
    {
        var t = TargetOf(id);
        return t == TList || t == TReader;
    }

    void Steal(int id)
    {
        Finger f;
        if (!fingers.TryGetValue(id, out f)) return;
        fingers.Remove(id);
        navKeys = f.navStart;
        if (f.target == TMap)
        {
            centre = f.centreStart;
            follow = f.followStart;
        }
        else if (f.target == TList && page == f.pageStart)
        {
            if (page == FrontRoomsPhonePage.Notes) scrollNotes = f.scrollStart;
            else scrollDocs = f.scrollStart;
        }
        else if (f.target == TReader) readerScroll = f.scrollStart;
    }

    // A finger that moves this far is a drag, not a tap: 0.55 of the 9-dot body line, 8 px at the least (decision 9).
    float Slop => Mathf.Max(8f, .55f * 9f * m.P);
    // A78 (BUILD_BRIEF B9; HP 3.5): a touch still on the glass this long is a rest: its lift is no tap (a start value).
    const float RestSeconds = .5f;

    void Down(int id, Vector2 px) => Down(id, px, px);

    // γ: px on the glass as drawn (GlassPx), raw the finger's own screen point (the same unless their body hands over)
    void Down(int id, Vector2 px, Vector2 raw)
    {
        if (!metricsValid || !FrontRoomsPhone.Raised || FrontRoomsPhone.Dead) return;
        var f = new Finger { id = id, start = px, last = px, rawStart = raw, startTime = Time.unscaledTime };
        var local = LocalOf(id, px);
        f.target = TargetAt(local, out f.index);
        f.navStart = navKeys;
        // A finger lets the list go where it drags; the desktop pointer too once it takes the list (review 12-03: keeping
        // the wheel's selection in view stopped a pointer drag at the viewport's edge).
        if (id != PointerId || f.target == TList) navKeys = false;
        if (f.target == TList) f.scrollStart = page == FrontRoomsPhonePage.Notes ? scrollNotes : scrollDocs;
        if (f.target == TReader) f.scrollStart = readerScroll;
        f.centreStart = centre;
        f.followStart = follow;
        f.pageStart = page;
        fingers[id] = f;
        // A second finger on the plan: a pinch steps the zoom, and neither finger's lift is a tap (a resting thumb would
        // otherwise place the armed stamp, or take one off, at the new zoom).
        if (f.target == TMap)
        {
            Finger other = null;
            foreach (var pair in fingers) if (pair.Key != id && pair.Value.target == TMap) other = pair.Value;
            if (other != null)
            {
                pinchSpread = (other.last - px).magnitude;
                other.gesture = true;
                f.gesture = true;
            }
        }
    }

    void Drag(int id, Vector2 px) => Drag(id, px, px);

    void Drag(int id, Vector2 px, Vector2 raw)
    {
        Finger f;
        if (!fingers.TryGetValue(id, out f)) return;
        var delta = px - f.last;
        f.last = px;
        // γ: the slop on the finger's own travel, so the glass swaying under a still finger makes no drag of a tap; once it
        // drags, the pan and the scroll follow it on the glass as drawn (px). Registered, raw is px: today's test.
        if (!f.moved && (raw - f.rawStart).magnitude > Slop) f.moved = true;
        if (!f.moved) return;
        switch (f.target)
        {
            case TMap:
            {
                Finger other = null;
                foreach (var pair in fingers) if (pair.Key != id && pair.Value.target == TMap) other = pair.Value;
                if (other != null)
                {
                    var spread = (other.last - px).magnitude;
                    if (pinchSpread > 1f && spread / pinchSpread > 1.35f) { Zoom(1); pinchSpread = spread; }
                    else if (pinchSpread > 1f && spread / pinchSpread < .74f) { Zoom(-1); pinchSpread = spread; }
                    break;
                }
                // The plan goes with the finger: delta px / (Cell x P) cells (decision 9), x east, y north (up the glass,
                // as screen px run). It goes on from the centre the last draw settled (FrontRoomsPhoneMapDots: clamped).
                var cell = CellDots();
                float cx = cell * DotPx(), cy = cell * DotPy();
                if (cx > .5f && cy > .5f)
                {
                    centre -= new Vector2(delta.x / cx, delta.y / cy);
                    follow = false;
                }
                break;
            }
            case TList:
            {
                // In dots: a finger moving up the glass brings up what is further down (the list draws its nearest line or item).
                var s = f.scrollStart + (px.y - f.start.y) / DotPy();
                if (page == FrontRoomsPhonePage.Notes) scrollNotes = s;
                else scrollDocs = s;
                break;
            }
            case TReader:
                readerScroll = f.scrollStart + (px.y - f.start.y) / DotPy();
                break;
        }
    }

    void Up(int id, Vector2 px, bool cancelled)
    {
        Finger f;
        if (!fingers.TryGetValue(id, out f)) return;
        fingers.Remove(id);
        // A screen that died under the finger takes no tap (it would open a page behind the dead glass and hold the world).
        if (cancelled || f.moved || f.gesture || !metricsValid || !FrontRoomsPhone.Raised || FrontRoomsPhone.Dead) return;
        // A78 (BUILD_BRIEF B9, the rest guard): a thumb resting on the glass (inside the slop for 0.5 s) lifts with no tap; a
        // slow deliberate press past 0.5 s fails silently (HP 3.5, row 6b). The desktop pointer is never a rest.
        if (id != PointerId && !f.moved && Time.unscaledTime - f.startTime >= RestSeconds) return;
        // γ: a tap is where the finger came down on the glass as drawn (start, through the corners) plus its own travel under the
        // slop, not where the glass has swayed under a still finger since (their walk's bob: up to about 28 px within a tap on a
        // 16 Pro), which dropped taps at a target's edge (the check below) and moved a stamp (check F2, 12-05). Registered, and
        // for the desktop pointer, start is rawStart, so this is px exactly.
        var local = LocalOf(id, px + (f.start - f.rawStart));
        int index;
        var target = TargetAt(local, out index);
        if (target != f.target || index != f.index) return;
        switch (target)
        {
            case TSoft:
                if (FrontRoomsPhone.ReaderOpen) BackHere();
                else Show((FrontRoomsPhonePage)index);
                break;
            case TFloorLeft: StepFloor(-1); break;
            case TFloorRight: StepFloor(1); break;
            case TFloorLabel:
                follow = true;
                break;
            case TZoomMinus: Zoom(-1); break;
            case TZoomPlus: Zoom(1); break;
            case TStamp: stampArmed = stampArmed == index ? -1 : index; break;
            case TMap: TapMap(local); break;
            case TList:
                // An item opens (its index in the list the screen drew); the ForeignNote line and the room round the items
                // (FrontRoomsPhoneScreens.ForeignLine, ListRoom) do nothing.
                if (index >= 0 && index < items.Count)
                {
                    if (page == FrontRoomsPhonePage.Notes) selNotes = index;
                    else selDocs = index;
                    Open(items[index]);
                }
                break;
        }
    }

    /// <summary>What the finger or the pointer at <paramref name="local"/> (px from the glass's bottom-left) is on: off the
    /// glass the bezel; on it the target the screens recorded at its dot while they drew the mask shown (decision 9:
    /// FrontRoomsPhoneScreens.Targets, then its Areas).</summary>
    int TargetAt(Vector2 local, out int index)
    {
        index = -1;
        if (local.x < 0f || local.y < 0f || local.x >= m.screen.width || local.y >= m.screen.height) return TBezel;
        int col, row;
        DotOf(local, out col, out row);
        return screens.TargetAt(col, row, out index);
    }

    /// <summary>px from the glass's bottom-left to its dot (decision 9): column = clamp(floor(x / Pw), 0, 143), row = 191 -
    /// clamp(floor(y / Ph), 0, 191), with Pw = w / 144 and Ph = h / 192 of the glass as laid (whole px). The desktop pointer
    /// is clamped the same way (O4.6) and kept to rows 14-191 (TickPointer).</summary>
    void DotOf(Vector2 local, out int col, out int row)
    {
        col = Mathf.Clamp(Mathf.FloorToInt(local.x / DotPx()), 0, FrontRoomsPhoneCanvas.W - 1);
        row = FrontRoomsPhoneCanvas.H - 1 - Mathf.Clamp(Mathf.FloorToInt(local.y / DotPy()), 0, FrontRoomsPhoneCanvas.H - 1);
    }

    float DotPx() => Mathf.Max(.001f, m.screen.width / FrontRoomsPhoneCanvas.W);

    float DotPy() => Mathf.Max(.001f, m.screen.height / FrontRoomsPhoneCanvas.H);

    /// <summary>The map's cell in dots: 5, 8 or 12 a 3 m cell by the zoom (spec 7.1, decision 11).</summary>
    int CellDots() => ZoomSteps[Mathf.Clamp(zoom, 0, ZoomSteps.Length - 1)];

    /// <summary>A tap on the plan, on the map as drawn: a placed stamp under it (its tile and a dot round it) comes off when
    /// none is armed or the armed one is its kind; else an armed stamp goes on the room of the cell under the finger
    /// (FrontRoomsPhoneMapDots.CellAt).</summary>
    void TapMap(Vector2 local)
    {
        var f = records.Floor(mapFloor);
        if (f == null || !screens.MapDrawn) return;
        int col, row;
        DotOf(local, out col, out row);
        var tags = screens.Map.Tags;
        for (var i = 0; i < tags.Count; i++)
        {
            var t = tags[i];
            if (col < t.X - 1 || col > t.X + t.W || row < t.Y - 1 || row > t.Y + t.H) continue;
            if (stampArmed < 0 || stampArmed == (int)t.Stamp)
            {
                records.ToggleStamp(mapFloor, t.Room, t.Stamp);
                stampArmed = -1;
                return;
            }
        }
        if (stampArmed < 0) return;
        var cell = FrontRoomsPhoneMapDots.CellAt(screens.Map, col, row);
        FrontRoomsPhoneCell known;
        if (!f.Cells.TryGetValue(cell, out known)) return;
        records.ToggleStamp(mapFloor, known.room, (FrontRoomsPhoneStamp)stampArmed);
        stampArmed = -1;
    }

    // =================================================================== phone events (A73) and the low warning

    internal static void QueueEvent(FrontRoomsPhoneEvent e, float seconds, string text)
    {
        pendingEvent = true;
        pendingKind = e;
        pendingSeconds = seconds;
        pendingText = text;
        pendingAt = Time.unscaledTime;
    }

    /// <summary>A run's start and end drop a queued event and the last warning: neither carries into the next run (statics
    /// outlive the scene reload of TRY AGAIN).</summary>
    internal static void ClearEvents()
    {
        pendingEvent = false;
        pendingText = null;
        warnAt = -10f;
        warnFrame = -10;
    }

    internal static void NoteLowWarning()
    {
        warnAt = Time.unscaledTime;
        warnFrame = Time.frameCount;
    }

    // 叙事设计 97 section 6: DateWrong when the phone is up, PlanGarbled when the Map shows, ForeignNote when Notes shows; the
    // phone never turns a page for an event. Never with a document open or the screen dead; lowering ends one.
    bool EventPageShown(FrontRoomsPhoneEvent e) =>
        e == FrontRoomsPhoneEvent.PlanGarbled ? page == FrontRoomsPhonePage.Map :
        e == FrontRoomsPhoneEvent.ForeignNote ? page == FrontRoomsPhonePage.Notes : true;

    void TickEvents()
    {
        var now = Time.unscaledTime;
        if (pendingEvent && now - pendingAt > FrontRoomsPhone.EventWaitSeconds) pendingEvent = false;
        var up = FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up && FrontRoomsPhone.Live && !FrontRoomsPhone.Dead && !FrontRoomsPhone.ReaderOpen;
        if (pendingEvent && up && EventPageShown(pendingKind))
        {
            pendingEvent = false;
            eventOn = true;
            eventKind = pendingKind;
            eventText = pendingText;
            eventUntil = pendingSeconds > 0f ? now + pendingSeconds : float.PositiveInfinity;
            // PlanGarbled: one still wrong picture, then right (two changes, never a loop; the same with REDUCE SCREEN EFFECTS):
            // the draw key's garble flag draws the map once as the event begins and once as it ends (GarbleNow).
            if (eventKind == FrontRoomsPhoneEvent.ForeignNote) { selNotes = 0; scrollNotes = 0f; }
        }
        if (eventOn && (now >= eventUntil || !FrontRoomsPhone.Raised || FrontRoomsPhone.Dead || FrontRoomsPhone.ReaderOpen || !EventPageShown(eventKind)))
        {
            eventOn = false;
        }
    }

    float Backlight()
    {
        if (isPreview) return 1f;
        if (FrontRoomsPhoneSettings.WarningSteady)
        {
            // One smooth dim: 0.3 s down to 60 %, 0.6 s, 0.3 s back.
            var t = Time.unscaledTime - warnAt;
            if (t < 0f || t > 1.2f) return 1f;
            if (t < .3f) return Mathf.Lerp(1f, .6f, t / .3f);
            if (t < .9f) return .6f;
            return Mathf.Lerp(.6f, 1f, (t - .9f) / .3f);
        }
        // One flicker down to 35 %: 33 ms (信息设计 spec section 8), and two frames at the least. Two frames alone lasted 17 ms at
        // 120 fps and less uncapped (教程设计 12-03: it nearly vanished).
        var frames = Time.frameCount - warnFrame;
        var since = Time.unscaledTime - warnAt;
        return frames >= 0 && (frames < 2 || since < FlickerSeconds) ? .35f : 1f;
    }

    // =================================================================== W7: the interference (交互设计, 2026-12-17)
    // Red, 12-17 00:1x in 总控's chat: "重新打开 W7：敌人靠近时，办公室的 CRT 和你的手机屏出现干扰。" (then "就这么改"). The
    // shared level the office CRTs read (FrontRoomsInterference.Level, 游戏视觉's) tears the raised glass in short bursts
    // (FrontRoomsPhoneNoise): near and nearer, never where (rule 11). It goes over the mask at upload, so the page, the deal and
    // the hit tests stay as drawn, and through 游戏视觉's panel response, which smears it as it smears every change.
    readonly FrontRoomsPhoneNoise noise = new FrontRoomsPhoneNoise();
    // the noise's picture: bumped when it changes; what the mask and RaisedScreen last went up with
    int noiseStamp, maskNoise = -1, raisedNoise = -1;

    /// <summary>The interference's state for this frame, before anything is drawn: the shared level and tears, the still variant
    /// under the signal's Soft (REDUCE FLASHING) or REDUCE SCREEN EFFECTS. A band starts only while the phone is up and the
    /// world runs (not under the reader's hold or a pause); one running ends on time.</summary>
    void TickNoise()
    {
        // the reader holds the world (STAND STILL TO READ): its page stays clean, the still scatter too
        var level = FrontRoomsPhone.Live && !FrontRoomsPhone.Dead && !FrontRoomsPhone.Docked && !FrontRoomsPhone.ReaderOpen
            ? FrontRoomsInterference.Level : 0f;
        var steady = FrontRoomsInterference.Soft || FrontRoomsPhoneSettings.EffectsOff;
        var mayStart = FrontRoomsPhone.Raised && !FrontRoomsPhone.ReaderOpen && Time.timeScale > 0f;
        // stage 2 (or a lock-on): the shared tears come, and the phone's bands are theirs alone
        var tearStage = FrontRoomsInterference.Stage >= 2;
        if (noise.Tick(Time.unscaledTime, level, FrontRoomsInterference.TearCount, tearStage, steady, mayStart)) noiseStamp++;
    }

    /// <summary>The mask up to its texture with the interference over it (or, without the shader, the look-A copy).</summary>
    void UploadMask()
    {
        if (maskTex == null)
        {
            CopyLookA();
            return;
        }
        dotCanvas.Upload(maskTex, noise);
        maskNoise = noiseStamp;
    }

    // =================================================================== per frame: drawing

    void LateUpdate()
    {
        if (root == null) return;
        if (isPreview) { DrawPreview(); return; }
        TickEvents();
        TickLift();
        TickNoise();

        // Hidden under the pause sheet and in a close-up; in the cradle the phone is not in hand. A78: never while the phone moves
        // on the aside axis, where 游戏视觉's body shows RaisedScreen instead: one condition, so no frame shows both dot layers or
        // neither (MS 1.7; review F5). γ: nor at LayerAlpha 0, their body's sway with their panel's own dots at full; between 0 and
        // 1 the layer shows at that alpha over their panel at 1 - it (DrawFrame). O6: shown at Lift 1.0 under a bring-back thumb
        // that has not committed (the rules away), it shows the glass blank there, by the content rule (DrawFrame, ContentAwake).
        var shown = drawLift > .001f && FrontRoomsPhone.Live && !FrontRoomsPhone.Docked
            && !(FrontRoomsPhone.LiftAside && FrontRoomsPhone.Lift < 1f) && LayerAlpha > 0f;
        // TR17: the map's legend keeps its views and its time on the glass (FrontRoomsPhoneLegend), before this frame's draw. A view
        // runs from the raise to the lower, the aside axis's motion included (游戏视觉's body shows the same mask there,
        // DrawRaisedScreen), so the map never resizes as the phone settles.
        FrontRoomsPhoneLegend.Tick(FrontRoomsPhone.Raised && FrontRoomsPhone.Live && !FrontRoomsPhone.Docked && !FrontRoomsPhone.Dead
            && ContentAwake && page == FrontRoomsPhonePage.Map && ReaderShown() == null, screens.LegendDrawn, Time.unscaledDeltaTime);
        if (warmStep == 2) EndWarm();
        if (canvas != null && canvas.enabled != shown) canvas.enabled = shown;
        EnsureMetrics();
        PublishRects();
        // 4 · 重新发牌: a deal ends at once, the settled page uploaded, when the phone leaves the state it runs in (SPEC 7.13),
        // drawn or not this frame
        if (dealOn && !DealMayRun()) EndDeal();
        // A78, the docked route (MS 7.2): while the phone moves on the aside axis the held strip and RaisedScreen are composed every
        // frame with the canvas off, before 游戏视觉's body reads them at beginCameraRendering. No gate in DrawFrame, which the
        // settings preview shares (review F11): the preview returned above and never takes the axis. γ: also while their body
        // hands over (BodyHandsOver), the canvas off or fading.
        if (Handing) DrawRaisedScreen();
        if (!shown)
        {
            if (warmStep == 1) WarmDots();
            return;
        }
        warmStep = 0;
        DrawFrame();
    }

    /// <summary>PhoneDots' first use, made before any raise needs it (游戏视觉's ask f, 12-04 13:53): at the run's first frame
    /// with the phone down the canvas draws the dots once as a raise draws them (the same RawImage, material, mask, strip,
    /// clip rect and canvas pass: the same shader variant and, on Metal, the same pipeline state), with the vertex alpha at
    /// 0, by which PhoneDots multiplies its premultiplied output, so nothing reaches the screen. The plastic and the field
    /// stay off, and the glass stands at its raised place: below the frame the screen's RectMask2D culls the dots, as it does
    /// in a raise's first frames. The mask is drawn and uploaded as the first raise would (DrawMask). EndWarm puts it all
    /// back the next frame. Once a run, in its start frame, which is a heavy one already.</summary>
    void WarmDots()
    {
        warmStep = 0;
        if (canvas == null || ownMaterial == null || !metricsValid) return;
        shadow.enabled = rim.enabled = body.enabled = slot.enabled = antennaRim.enabled = antennaBody.enabled = well.enabled = false;
        field.enabled = false;
        phone.anchoredPosition = Vector2.zero;
        DrawMask();
        Bind(ComposeHeldStrip(FrontRoomsPhone.Dead).Texture, DrawBezel, FrontRoomsPhone.ScreenDark, 1f, 0f);
        warmCull = dots.canvasRenderer.cullTransparentMesh;
        dots.canvasRenderer.cullTransparentMesh = false;   // else a mesh whose alpha is all 0 is culled, not drawn
        dots.enabled = true;
        canvas.enabled = true;
        warmStep = 2;
    }

    /// <summary>The frame after WarmDots: the dots' alpha and culling back. Layout then gives the plastic back as DrawBezel
    /// has it, and DrawFrame the lift, the field and the dots.</summary>
    void EndWarm()
    {
        warmStep = 0;
        dots.color = Color.white;
        dots.canvasRenderer.cullTransparentMesh = warmCull;
        metricsValid = false;
    }

    // A79: 游戏视觉's body runs the screen's off curve on LowerStarted while it frames the screen (DrawBezel false). γ: its static
    // FrontRoomsPhoneBody.ScreenLight, the mirror this waited for, is in main since 12-05 02:29 and compiled in with this view, so
    // the by-name lookup that guarded either landing order is gone (on iOS a by-name read could lose a member nothing calls).
    static bool BodyDarkensScreen => !DrawBezel;

    /// <summary>The drawn pose for this frame, once. The phone host calls it in its Update (order -480), right after the pose and
    /// the raise input (which acts on the touch layer's commits, written at -500), so 游戏视觉's body (its Update reads Lift) and
    /// this layer (LateUpdate) stand at the same Lift in the same frame; the body had read the frame before's (review 12-04: 58 pt
    /// apart in the raise's fourth frame on an iPhone 16 Pro, and a blank body one frame after the drop). LateUpdate calls it
    /// when the host has not (no run).
    /// A78 (GESTURE_SPEC 5; BUILD_BRIEF 3.5; sim/lifecycle_sim.py is its model): the axis is chosen as a motion starts and kept
    /// until it ends (FrontRoomsPhone.LiftAxis: Aside wherever 游戏视觉's body maps it, AsideBodyReady, the desktop too since D2,
    /// Red 2026-12-05 08:07:22 "右边 + D2"; else Vertical). Aside on a desktop is a handheld's keys' path exactly: Tab, a pad's RB
    /// (Y since A90) or View, RUN, a raise from code and the cradle's raise; a mouse has no stroke (the strokes are the touch layer's).
    /// Vertical (the fallback while AsideBodyReady is false: before their body attaches, or a build where it never sets it; a
    /// stroke drives nothing, its commit plays this path verbatim):
    /// up over the raise's 0.35 s, down in FrontRoomsPhone.LowerDrawSeconds (0.30 s since 12-05 08:09; control is the player's
    /// at once), OutCubic; A79: while their body darkens the
    /// screen (BodyDarkensScreen) the drop waits FrontRoomsPhone.ScreenOffSeconds of unscaled time from the press
    /// (FrontRoomsPhone.LowerStartedAt, also for the catch's lower, which comes after this call in its frame), and a raise in that
    /// hold rises from where the phone stands. Aside: Lift raw (TickAside): the thumb's drive, then 游戏视觉's completions, exactly
    /// 0.0 or 1.0 at rest. Either axis: Docked ends any motion (Lift 0; review F14). Then Lift, LiftAxis, AsideTravelPx, LiftHeld,
    /// LiftVelocity and ScreenAwake are published.</summary>
    internal void TickLift()
    {
        if (isPreview || liftFrame == Time.frameCount) return;
        liftFrame = Time.frameCount;
        var raised = FrontRoomsPhone.Raised;
        var now = Time.unscaledTime;
        var before = FrontRoomsPhone.Lift;
        var dt = liftTickAt >= 0f ? now - liftTickAt : 0f;
        liftTickAt = now;
        // 1. The axis, chosen again only at rest (a lower, a raise or a stroke's drive starts a motion on it). D2 (Red 12-05 08:07:22
        // "右边 + D2"; 游戏视觉's inbox entry of 08:1x: "Enable LiftAxis Aside on the desktop when our body sets AsideBodyReady"):
        // Aside wherever their body maps the axis, the desktop as a handheld; the vertical drop only while it does not.
        if (settled) asideAxis = AsideBodyReady;
        if (asideAxis) TickAside(raised, now);
        else TickVertical(raised, now);
        // A set-aside stroke that ended with the rules still raised springs back: 游戏视觉's body wakes the screen as it settles
        // (AsideDragCancelled; posted only for a stroke that posted AsideDragStarted). Not when a new drive started in the same
        // frame (the nudge ended by a push that began on it): the flag is that push's own, and it has not sprung back (check D3).
        if (raised && FrontRoomsPhone.DriveEndedThisFrame && !FrontRoomsPhone.DriveActive) FrontRoomsPhone.PostAsideDragCancelled();
        wasRaised = raised;
        // 7. Published once a frame, before their body reads them in its Update.
        FrontRoomsPhone.LiftAxis = asideAxis ? FrontRoomsPhone.Axis.Aside : FrontRoomsPhone.Axis.Vertical;
        FrontRoomsPhone.LiftVelocity = dt > 0f ? (FrontRoomsPhone.Lift - before) / dt : 0f;
        FrontRoomsPhone.ScreenAwake = raised;
        PublishTravel();
    }

    // The vertical axis: today's path (A72, A79), verbatim but for the dock. Since D2 (Red 12-05 08:07:22 "右边 + D2") only the
    // fallback, on a desktop as on a handheld, while 游戏视觉's body has not set AsideBodyReady.
    void TickVertical(bool raised, float now)
    {
        // A stroke drives nothing here (GESTURE_SPEC 5.7); a drive left on ends all the same.
        if (FrontRoomsPhone.DriveActive && !FrontRoomsPhone.DrivenThisFrame) FrontRoomsPhone.DriveLapsed();
        motion.Completion = default(FrontRoomsPhoneGesture.Completion);
        if (FrontRoomsPhone.Docked)
        {
            // 2. Docked: the hand's phone is gone at the dock, no drop left running (review F14; FrontRoomsPhone.Dock set Lift 0)
            drawLift = lowerStartLift = 0f;
            liftHeld = false;
        }
        else if (raised)
        {
            if (!wasRaised) raiseFromLift = liftHeld ? drawLift : 0f;
            drawLift = Mathf.Max(FrontRoomsPhone.RaiseProgress, raiseFromLift);
            liftHeld = false;
        }
        else
        {
            var darkens = BodyDarkensScreen;
            if (wasRaised) { lowerStartLift = drawLift; lowerStartAt = darkens ? FrontRoomsPhone.LowerStartedAt : now; }
            var held = darkens ? FrontRoomsPhone.ScreenOffSeconds : 0f;
            var since = now - lowerStartAt;
            liftHeld = since < held;
            var k = Mathf.Clamp01((since - held) / FrontRoomsPhone.LowerDrawSeconds);
            drawLift = lowerStartLift * (1f - FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.InCubic, k));
            if (k >= 1f) drawLift = 0f;
        }
        // Reduce Motion cuts the rise and the drop; the screen's off beat is not motion, so the hold stays, then the cut.
        if (FrontRoomsHandheld.ReduceMotion) drawLift = raised ? (drawLift > 0f ? 1f : 0f) : liftHeld ? drawLift : 0f;
        // Lift is the eased pose the layer stands at (CONTRACT section 2): 游戏视觉's body uses it as it is.
        FrontRoomsPhone.Lift = FrontRoomsTouchMotion.Evaluate(FrontRoomsTouchMotion.Ease.OutCubic, Mathf.Clamp01(drawLift));
        FrontRoomsPhone.LiftHeld = false;
        settled = !FrontRoomsPhone.DriveActive && (raised
            ? FrontRoomsPhone.Current == FrontRoomsPhone.Pose.Up && drawLift >= 1f
            : drawLift <= 0f && !liftHeld);
    }

    // The aside axis (GESTURE_SPEC 5.2-5.8; motion_iface.md section 3): Lift raw, under the thumb, then 游戏视觉's completions toward
    // the rules' rest (系统设计: a stroke that has not committed keeps the state it started in; the rules switch at the commit, a
    // key's press, RUN's press). The frame's logic and numbers are FrontRoomsPhoneGesture.Tick's, so the EditMode tests run the
    // same code with their own clock.
    void TickAside(bool raised, float now)
    {
        // A drive with no Drive this frame ends with no decision: the touch layer ends every drive itself; this keeps the invariant
        // should one be left on.
        if (FrontRoomsPhone.DriveActive && !FrontRoomsPhone.DrivenThisFrame) FrontRoomsPhone.DriveLapsed();
        var input = new FrontRoomsPhoneGesture.MotionInput
        {
            Now = now,
            Raised = raised,
            Docked = FrontRoomsPhone.Docked,
            Live = FrontRoomsPhone.Live,
            Lift = FrontRoomsPhone.Lift,
            LiftVelocity = FrontRoomsPhone.LiftVelocity,
            Driven = FrontRoomsPhone.DrivenThisFrame,
            DriveHeld = FrontRoomsPhone.DriveHeld,
            DriveValue = FrontRoomsPhone.DriveValue,
            DriveEnded = FrontRoomsPhone.DriveEndedThisFrame,
            DriveEndVelocity = FrontRoomsPhone.DriveEndVelocity,
            Reduce = FrontRoomsHandheld.ReduceMotion,
            // A key's, a pad's or RUN's aside from rest keeps A79's hold (delta e; 系统设计 23:53, Red 23:43 "先关上再收起来"): Lift
            // stays 1.0 for ScreenOffSeconds from the press while 游戏视觉's body darkens the screen, then the 0.30 s move. Under
            // the thumb there is no hold.
            KeyAsideAt = BodyDarkensScreen ? FrontRoomsPhone.LowerStartedAt + FrontRoomsPhone.ScreenOffSeconds : now,
        };
        // The vertical path's rules state is the one both axes keep (the axis changes only at rest).
        motion.WasRaised = wasRaised;
        var repairs = motion.Repairs;
        bool held, atRest;
        var lift = FrontRoomsPhoneGesture.Tick(ref motion, input, out held, out atRest);
        InvariantRepairs += motion.Repairs - repairs;
        // 6. A raise ends at exactly 1.0, nothing driving and nothing running: Raising becomes Up.
        if (raised && atRest) FrontRoomsPhone.SettleUp();
        FrontRoomsPhone.Lift = lift;
        FrontRoomsPhone.LiftHeld = held;
        // 7. drawLift follows the published Lift here, so its readers stay defined (review F5); the vertical state starts clean.
        drawLift = lift;
        liftHeld = false;
        lowerStartLift = 0f;
        settled = atRest;
    }

    // A78: AsideTravelPx from the rects as published, in ScreenRect's space: the view's right edge - BodyRect.xMin + 3 % of its
    // width (motion_iface.md section 1); 0 while they are not valid.
    void PublishTravel()
    {
        var screenRect = FrontRoomsPhone.ScreenRect;
        var bodyRect = FrontRoomsPhone.BodyRect;
        FrontRoomsPhone.AsideTravelPx = metricsValid && screenRect.width > 0f && bodyRect.width > 0f
            ? Mathf.Max(0f, m.view.x - bodyRect.xMin + FrontRoomsPhoneGesture.TravelMargin * bodyRect.width)
            : 0f;
    }

    // =================================================================== per frame: the glass

    /// <summary>A handheld's safe area as the HUD and the touch layout keep to it: iOS's, less a camera band iOS folded in
    /// (FrontRoomsHandheld.BleedSafeAreaPixels; only the Duo's displays differ from iOS's own). The glass stands at its right
    /// edge (A78), so it stands where the touch layout leaves room for it (设置菜单 12-04 08:51: laid in iOS's own area, which
    /// folds the camera's 84 pt band in, the glass had run under the old PHONE key on a settled Duo outer screen). Read once a
    /// frame by the HUD already, so it costs nothing here.</summary>
    static Rect HandheldSafe()
    {
        var area = FrontRoomsHandheld.BleedSafeAreaPixels;
        return area.width > 0f && area.height > 0f ? area : FrontRoomsHandheld.SafeAreaPixels;
    }

    /// <summary>Tools only (a capture in a batch Editor, which has no Game view to size Screen): the view to lay the glass out
    /// against, in pixels; zero (the default) reads Screen.</summary>
    public static Vector2 ViewForTools;

    void EnsureMetrics()
    {
        var view = ViewForTools.x > 0f && ViewForTools.y > 0f ? ViewForTools : new Vector2(Screen.width, Screen.height);
        var safe = FrontRoomsHandheld.Active ? HandheldSafe() : new Rect(0f, 0f, view.x, view.y);
        // 游戏视觉's body takes the placeholder's place, or gives it back, at any moment (DrawBezel).
        if (laidBezel != DrawBezel) metricsValid = false;
        // A78's cap, set at run time
        if (lastGlassCap != HandheldGlassCap) metricsValid = false;
        // The language's density too: a desktop's CJK screen keeps P 2 where it fits (N21), and a language switch leaves
        // the settings' Version as it was.
        var density = FrontRoomsPhoneCanvas.DensityFor(LanguageCode());
        // A78 (BUILD_BRIEF B3): the display's turn too; the Duo outer's bleed safe area is the same in both, its camera is not.
        var turn = FrontRoomsHandheld.Active ? FrontRoomsHandheld.InterfaceOrientation : 0;
        if (metricsValid && view == lastView && safe == lastSafe && lastSettings == FrontRoomsPhoneSettings.Version
            && lastDensity == density && lastTurn == turn) return;
        // The glass is the same 144 x 192 dots in every state (the reader no longer takes a taller screen): only the view,
        // the safe area, the turn, PHONE TEXT SIZE and (on a desktop) the language move it.
        lastView = view;
        lastSafe = safe;
        lastSettings = FrontRoomsPhoneSettings.Version;
        lastDensity = density;
        lastTurn = turn;
        lastGlassCap = HandheldGlassCap;
        var wasType = TypeScale;
        Layout(Measure(view, safe, density == 2));
        // 4 · 重新发牌: a new layout ends a deal (SPEC 7.13: a view, safe-area, PHONE TEXT SIZE, type or density change)
        metricsStamp++;
        // D21: a new type scale wraps every page anew (11 columns or 22, at twice the pitch or half), so a scroll in dots
        // would land on another line: the lists and the reader start from their tops (the selection stays; a key brings it
        // into view). A new view can flip it with the settings unchanged (a window, Split View, the Duo's other display).
        if (TypeScale != wasType) readerScroll = scrollNotes = scrollDocs = 0f;
        metricsValid = true;
    }

    void PublishRects()
    {
        if (isPreview || !metricsValid) return;
        FrontRoomsPhone.ScreenRect = m.screen;
        FrontRoomsPhone.BodyRect = BodyBox(m);
        // A78: the travel follows the layout as ScreenRect does
        PublishTravel();
    }

    /// <summary>A78 (GESTURE_SPEC 5.4, 5.5; MS 7.2): one frame of what 游戏视觉's body shows while the phone moves on the aside
    /// axis: the held strip, with nothing lit while the rules say away (the content rule), and RaisedScreen, the raised screen's
    /// mask while they say raised (DrawMask, rasterised on a change only; uploaded when it differs from what the texture holds) or
    /// all 0 while they say away or the phone is dead (their panel draws the dead state). γ: also while their body hands over in
    /// hand (BodyHandsOver); off the aside path it is then what this layer draws there, the lit strip and the mask, whatever the
    /// rules say, unless a thumb drives Lift.</summary>
    void DrawRaisedScreen()
    {
        // The content rule (GESTURE_SPEC 5.4) is the aside path's and the thumb's: half in under a thumb, or set aside, the phone
        // carries nothing to read. γ: in hand off that path (here BodyHandsOver, as Handing is MovingAside or it) their panel
        // stands in for this layer, so it gets what the layer draws: the content and the lit strip through the 0.10 s dark beat
        // after a lower and the vertical drop, dimmed by their off ramp as the layer is standing (HELD_MOTION_SPEC 2: "the screen
        // goes dark over 0.10 s"; check F1, 12-05). Not while a thumb drives Lift (LiftHeld): a bring-back held past its travel
        // stands at exactly 1.0 with the rules away (FrontRoomsPhoneGesture.DriveLift) and stays blank here, and on the layer
        // (O6: DrawFrame keeps the same rule, ContentAwake). Dead stays blank.
        var awake = ContentAwake;
        var dead = FrontRoomsPhone.Dead;
        ComposeHeldStrip(dead, awake);
        if (awake && !dead)
        {
            DrawMask();
            EnsureRaisedTexture(dotCanvas.Density);
            if (raisedHolds == 2 && raisedVersion == maskVersion && raisedNoise == noiseStamp) return;
            if (dotCanvas.Upload(raisedTex, noise))
            {
                raisedHolds = 2;
                raisedVersion = maskVersion;
                raisedNoise = noiseStamp;
            }
            return;
        }
        EnsureRaisedTexture(FrontRoomsPhoneCanvas.DensityFor(LanguageCode()));
        if (raisedHolds == 1) return;
        var n = raisedTex.width * raisedTex.height;
        if (blankMask == null || blankMask.Length != n) blankMask = new byte[n];
        raisedTex.SetPixelData(blankMask, 0);
        raisedTex.Apply(false, false);
        raisedHolds = 1;
    }

    /// <summary>RaisedScreen's own R8 texture at <paramref name="density"/> (made like DockedScreen, FrontRoomsPhoneCanvas.NewMaskTexture).</summary>
    void EnsureRaisedTexture(int density)
    {
        var d = density == 2 ? 2 : 1;
        if (raisedTex != null && raisedTex.width == FrontRoomsPhoneCanvas.W * d && raisedTex.height == FrontRoomsPhoneCanvas.H * d) return;
        Discard(raisedTex);
        raisedTex = FrontRoomsPhoneCanvas.NewMaskTexture(d, "Phone raised screen");
        raisedHolds = 0;
    }

    /// <summary>One frame of the glass: the lift; where no 3D panel is, the field, the backlight's dim and the dead glass;
    /// the strip; the dot mask, drawn again only when what it shows changed (decision 4); the material that shades both.
    /// O6: in a run, the content rule as RaisedScreen keeps it (ContentAwake): while it says nothing to read, the glass blank (an
    /// all-0 mask) and the strip unlit; the preview always draws its content.</summary>
    void DrawFrame()
    {
        phone.anchoredPosition = new Vector2(0f, Mathf.Round(LiftOffset()));
        var dead = !isPreview && FrontRoomsPhone.Dead;
        // With no panel under the layer (the placeholder, the preview) the view draws the field in the resolved look and the
        // dead glass, and the low warning's dim (35 % for 33 ms and two frames, or the steady dim) goes through the shader's
        // backlight, the field taking the same lerp toward the look's dimTo: the dots dim as on the body, not fade out. The
        // preview's field has the glass's vignette, as the held panel draws it (PreviewField; 游戏视觉's ask, 12-04 13:53):
        // PhoneDots composes over the field it takes to be under it, so over a flat field the preview's glass was flat.
        // Without the shader the look-A copy is clear but for its ink, so the field shows between the ink: here the flat one
        // in look A with its dim, under 游戏视觉's body their panel (the same ask). Under their body their panel draws the
        // field, the dim and the dead glass and resolves the look (decisions 3 and 8).
        var ownPanel = DrawBezel || isPreview;
        var dark = FrontRoomsPhone.ScreenDark;
        var lookB = dark && ownMaterial != null;
        var light = ownPanel ? Backlight() : 1f;
        if (field.enabled != ownPanel) field.enabled = ownPanel;
        if (ownPanel)
        {
            var vignette = isPreview && !dead ? PreviewField(lookB) : null;
            if (field.texture != vignette) field.texture = vignette;
            field.color = vignette != null ? new Color32(255, 255, 255, 255) : dead ? (dark ? DeadB : DeadA)
                : Color32.Lerp(lookB ? DimToB : DimToA, lookB ? FieldB : FieldA, light);
        }

        // O6 (land_held's check, Fixes O6): the content rule here too. The layer shows at Lift 1.0 (LateUpdate hides it only below
        // 1 on the aside axis), where a bring-back thumb past its travel holds the phone with the rules away until its release
        // commits; standing, it had drawn the content there whatever the rules said (read at full speed, no drain). Now blank, as
        // RaisedScreen is (DrawRaisedScreen), and the strip unlit; registered and raised, and the vertical axis (LiftHeld is never
        // set there: the desktop), as before.
        var awake = isPreview || ContentAwake;

        // The strip over rows 0-11 (decision 5); Compose returns at once when nothing it shows changed.
        FrontRoomsPhoneStrip strip;
        if (isPreview)
        {
            if (previewStrip == null) previewStrip = new FrontRoomsPhoneStrip();
            strip = previewStrip;
            // the sample's battery: three quarters (6 bars, O4.4), today's date
            strip.Compose(LanguageCode(), true, FrontRoomsPhone.SegmentsOf(.75f), Today8());
        }
        else strip = ComposeHeldStrip(dead, awake);

        // A dead phone drives nothing: the dots go (the shader's dead draws nothing either).
        if (dots.enabled == dead) dots.enabled = !dead;
        if (dead) return;
        // O6: blank, the mask is left as it was (DrawMask draws again on the first frame with content, on a change only)
        if (awake) DrawMask();
        // W7: the interference changed and the page did not: the same page goes up again with it
        if (awake && !isPreview && maskTex != null && maskNoise != noiseStamp)
        {
            UploadMask();
            maskVersion++;
        }
        // γ: under their body the layer fades by their RegisteredWeight (LayerAlpha); the preview, and the placeholder, at 1
        Bind(strip.Texture, ownPanel, dark, light, isPreview ? 1f : LayerAlpha, !awake);
    }

    /// <summary>The RawImage's material and texture (decision 3): PhoneDots and the mask, on its own look where no panel is
    /// under it and on 游戏视觉's global under their body; without the shader the look-A copy through the plain UI material,
    /// its ink opaque over the field (DrawFrame) or their panel, which shows between the ink with its own dim. The setters
    /// return at once when nothing changed. γ: <paramref name="alpha"/>, the layer's share of the hand-over with their panel
    /// (LayerAlpha), is the vertex alpha, by which PhoneDots multiplies its premultiplied output (WarmDots' rule) and the plain
    /// UI material its colour. O6: <paramref name="blank"/>, the content rule's nothing to read: PhoneDots gets an all-0 mask
    /// at the mask's density in place of the mask (BlankLayerMask), so the glass shows as RaisedScreen's blank does; the look-A
    /// copy, which is its ink alone, is not drawn.</summary>
    void Bind(Texture stripTex, bool ownPanel, bool dark, float light, float alpha, bool blank = false)
    {
        var tint = new Color(1f, 1f, 1f, alpha);
        var mat = ownPanel ? ownMaterial : dotsMaterial;
        if (mat == null)
        {
            dots.material = null;
            dots.texture = copyTex;
            dots.color = blank ? new Color(1f, 1f, 1f, 0f) : tint;
            return;
        }
        if (ownPanel && (!ownLookSet || ownLookDark != dark || ownLookLight != light))
        {
            SetOwnLook(ownMaterial, dark, light);
            ownLookSet = true;
            ownLookDark = dark;
            ownLookLight = light;
        }
        // 游戏视觉's strip response (spec 2.4, the whole glass): their eased strip while a change settles, the strip itself at rest
        if (mat == dotsMaterial) stripTex = FrontRoomsPhoneLcd.HeldStrip(stripTex, FrontRoomsPhoneSettings.EffectsOff);
        if (stripBound != stripTex)
        {
            stripBound = stripTex;
            if (dotsMaterial != null) dotsMaterial.SetTexture(StripId, stripTex);
            if (ownMaterial != null) ownMaterial.SetTexture(StripId, stripTex);
        }
        Texture mask = blank ? BlankLayerMask() : maskTex;
        // 游戏视觉's panel response (PHONE_SCREEN_SPEC 2.4, Red 2026-12-09 16:37): under their body PhoneDots shades the held
        // panel's shown ink, one texture of the mask's size stepped once a frame, in place of the mask; the mask itself under
        // REDUCE SCREEN EFFECTS, and with no body (FrontRoomsPhoneLcd.HeldScreen)
        if (mat == dotsMaterial) mask = FrontRoomsPhoneLcd.HeldScreen(mask, FrontRoomsPhoneSettings.EffectsOff);
        if (maskBound != mask)
        {
            // The RawImage hands the mask to the shader as _MainTex; the materials hold it too, so its texel size (which
            // tells the shader the density: 144 or 288 across) is there however the canvas binds the texture.
            maskBound = mask;
            if (dotsMaterial != null) dotsMaterial.mainTexture = mask;
            if (ownMaterial != null) ownMaterial.mainTexture = mask;
        }
        dots.material = mat;
        dots.texture = mask;
        dots.color = tint;
    }

    /// <summary>O6: the layer's blank glass, an R8 mask of 0s at the language's density (the mask's own, EnsureMaskTexture), made
    /// like RaisedScreen's texture (FrontRoomsPhoneCanvas.NewMaskTexture) and filled once, as DrawRaisedScreen blanks it; made
    /// again only when the density changes.</summary>
    Texture2D BlankLayerMask()
    {
        var d = FrontRoomsPhoneCanvas.DensityFor(LanguageCode()) == 2 ? 2 : 1;
        if (blankTex != null && blankTex.width == FrontRoomsPhoneCanvas.W * d && blankTex.height == FrontRoomsPhoneCanvas.H * d) return blankTex;
        Discard(blankTex);
        blankTex = FrontRoomsPhoneCanvas.NewMaskTexture(d, "Phone blank glass");
        var n = blankTex.width * blankTex.height;
        if (blankMask == null || blankMask.Length != n) blankMask = new byte[n];
        blankTex.SetPixelData(blankMask, 0);
        blankTex.Apply(false, false);
        return blankTex;
    }

    // ------------------------------------------------------------------ the dot mask, on change (decision 4)

    /// <summary>Everything the mask shows, as of this frame, filled page by page (what another page draws stays at its
    /// default) and compared field by field: a steady frame allocates nothing. P is not in it: the mask is the same dots
    /// at any P, which the shader scales. The type scale is in it: a new view can double the type with the settings
    /// unchanged (D21).</summary>
    struct DrawKey
    {
        public string Lang, Warn, Remedy, Toast, Foreign;
        public FrontRoomsPhoneRecords Records;
        public FrontRoomsPhoneDocument Reader;
        public int Version, Settings, Type, CurrentFloor, Page, MapFloor, Cell, Stamp, Arrow, Selected, PointerCol, PointerRow, Codex;
        public bool Follow, Garble, Touch, ShowSelection, ArrowOff;
        public float CentreX, CentreY, Scroll;
        /// <summary>TR17: the map's legend as FrontRoomsPhoneLegend.RowFor gives it (-1 none). Initialised by MakeKey.</summary>
        public int Legend;

        public bool Same(ref DrawKey o) =>
            string.Equals(Lang, o.Lang, StringComparison.Ordinal) && string.Equals(Warn, o.Warn, StringComparison.Ordinal)
            && string.Equals(Remedy, o.Remedy, StringComparison.Ordinal)
            && string.Equals(Toast, o.Toast, StringComparison.Ordinal) && string.Equals(Foreign, o.Foreign, StringComparison.Ordinal)
            && ReferenceEquals(Records, o.Records) && ReferenceEquals(Reader, o.Reader) && Version == o.Version && Codex == o.Codex
            && Settings == o.Settings && Type == o.Type && CurrentFloor == o.CurrentFloor && Page == o.Page && MapFloor == o.MapFloor
            && Legend == o.Legend
            && Cell == o.Cell && Stamp == o.Stamp && Arrow == o.Arrow && Selected == o.Selected && PointerCol == o.PointerCol
            && PointerRow == o.PointerRow && Follow == o.Follow && Garble == o.Garble && Touch == o.Touch && ArrowOff == o.ArrowOff
            && ShowSelection == o.ShowSelection && CentreX == o.CentreX && CentreY == o.CentreY && Scroll == o.Scroll;
    }

    DrawKey MakeKey()
    {
        var k = new DrawKey();
        k.Lang = LanguageCode();
        k.Records = records;
        // The lists show only the documents: a walked cell or room (which bumps Version) leaves them as they are.
        var lists = page != FrontRoomsPhonePage.Map && ReaderShown() == null;
        k.Version = records == null ? 0 : lists ? records.DocumentsVersion : records.Version;
        // the Map page has no list: its stamp is the DOCS key's dot alone (TR15)
        k.Codex = lists ? RulesStamp : RulesDot ? 1 : 0;
        k.CurrentFloor = records != null ? records.CurrentFloor : 0;
        k.Settings = FrontRoomsPhoneSettings.Version;
        k.Type = TypeScale;
        k.Page = (int)page;
        k.Warn = WarnWord();
        k.Remedy = RemedyWord();
        k.Reader = ReaderShown();
        int col, row;
        if (PointerDot(out col, out row))
        {
            k.PointerCol = col;
            k.PointerRow = row;
        }
        else k.PointerCol = k.PointerRow = -1;
        if (k.Reader != null)
        {
            k.Scroll = readerScroll;
            return k;
        }
        k.Toast = ToastWord();
        if (page == FrontRoomsPhonePage.Map)
        {
            k.MapFloor = mapFloor;
            k.Cell = CellDots();
            k.Stamp = stampArmed;
            k.Arrow = ArrowNow();
            k.ArrowOff = ArrowOffNow();
            k.Legend = LegendNow();
            k.Follow = follow;
            k.Garble = GarbleNow();
            k.Touch = TouchMode();
            // following, the map finds its own centre (the current room's); a pan's is the state's
            if (!follow)
            {
                // Keyed on what Draw draws from: the origin's PyRound(centre x cell) per axis (FrontRoomsPhoneMapDots.Draw). Its
                // clamp is monotonic, so two centres that round alike draw alike; a slow drag no longer redraws identical dots.
                k.CentreX = FrontRoomsPhoneCanvas.PyRound((double)centre.x * k.Cell);
                k.CentreY = FrontRoomsPhoneCanvas.PyRound((double)centre.y * k.Cell);
            }
        }
        else
        {
            var notes = page == FrontRoomsPhonePage.Notes;
            k.Selected = notes ? selNotes : selDocs;
            k.ShowSelection = navKeys;
            k.Scroll = notes ? scrollNotes : scrollDocs;
            k.Foreign = ForeignNow();
        }
        return k;
    }

    void DrawMask()
    {
        var key = MakeKey();
        if (drawnValid && key.Same(ref drawnKey))
        {
            // 4 · 重新发牌: a deal composes once a frame after the key check, never through the key (SPEC 9.4, 9.6)
            if (dealOn) DealCompose(false);
            return;
        }
        Rasterise();
        // What the draw settled (a clamped scroll or pan, a floor no longer offered) is the state now: the key after it.
        drawnKey = MakeKey();
        drawnValid = true;
        // a new destination mid-deal (the press frame's page, a selection step, a records bump): the deal goes on with it
        if (dealOn) DealCompose(true);
    }

    /// <summary>The screen into the dot mask in the reference's order (render: the screen with its warn bar and soft keys,
    /// the toast, then the CJK runs), the desktop pointer over all of it, then the upload. The game's data in the
    /// reference's samples' place: the records, this view's page, selection, scroll and events, the words through
    /// FrontRoomsLanguage.T.</summary>
    void Rasterise()
    {
        var code = LanguageCode();
        FrontRoomsPhoneAssets.EnsureLanguage(code);
        dotCanvas.Reset(FrontRoomsPhoneCanvas.DensityFor(code), code, TypeScale);
        EnsureMaskTexture(dotCanvas.Density);
        var s = drawState;
        s.Records = records;
        s.Page = page;
        s.ReaderDoc = ReaderShown();
        s.Warn = WarnWord();
        s.Remedy = RemedyWord();
        s.Toast = ToastWord();
        s.Items = null;
        s.Foreign = null;
        s.Codex = s.ExtraUnread = 0;
        // TR15: the DOCS key's unread dot, on every page, while a shown rule is unread
        s.RulesDot = RulesDot;
        if (s.ReaderDoc != null) s.ReaderScroll = readerScroll;
        else if (page == FrontRoomsPhonePage.Map)
        {
            // The floor shown is one the switcher offers; one no longer offered falls back to the player's.
            records.FloorsShown(floorsShown);
            if (!floorsShown.Contains(mapFloor)) mapFloor = records.CurrentFloor;
            s.MapFloor = mapFloor;
            s.FloorLabel = FloorLabelOf(mapFloor, out s.FloorAlone);
            s.Here = mapFloor == records.CurrentFloor;
            s.Follow = follow;
            s.Centre = centre;
            s.Cell = CellDots();
            s.Garble = GarbleNow();
            s.Arrow = ArrowNow();
            s.ArrowOff = ArrowOffNow();
            s.Legend = LegendNow();
            s.Touch = TouchMode();
            s.StampArmed = stampArmed;
        }
        else
        {
            var notes = page == FrontRoomsPhonePage.Notes;
            BuildItems();
            var sel = Mathf.Clamp(notes ? selNotes : selDocs, 0, Mathf.Max(0, items.Count - 1));
            if (notes) selNotes = sel;
            else selDocs = sel;
            s.Items = items;
            s.Foreign = ForeignNow();
            s.Codex = RulesStamp;
            s.ExtraUnread = !notes && !isPreview && RulesListed && FrontRoomsCodex.UnreadShown ? 1 : 0;
            s.ShowSelection = navKeys;
            s.Selected = sel;
            s.Scroll = notes ? scrollNotes : scrollDocs;
        }
        screens.Draw(dotCanvas, s);
        dotCanvas.Finish();
        // 4 · 重新发牌: the page as drawn, before the pointer (SPEC 9.4), kept for the deal and its end
        if (!isPreview) DealKeep();
        int col, row;
        if (PointerDot(out col, out row)) FrontRoomsPhoneScreens.Pointer(dotCanvas, col, row);
        // What the screens settled is the state from here: a pan goes on from the clamped centre, a scroll from its clamped
        // value, a list from where key navigation brought the selection into view.
        if (s.ReaderDoc != null) readerScroll = screens.ScrollDrawn;
        else if (page == FrontRoomsPhonePage.Map)
        {
            if (screens.MapDrawn) centre = screens.Map.Centre;
        }
        else if (page == FrontRoomsPhonePage.Notes) scrollNotes = screens.ScrollDrawn;
        else scrollDocs = screens.ScrollDrawn;
        // mid-deal the composite that DrawMask makes next is this frame's one upload (SPEC 9.4 step 9; T24)
        if (dealOn) return;
        UploadMask();
        // A78: RaisedScreen uploads this mask again when it shows it (DrawRaisedScreen)
        maskVersion++;
    }

    // ------------------------------------------------------------------ the page switch: 4 · 重新发牌 on the dot screen, option B
    // 交互设计, 2026-12-05. Red: 12:21:23 "选4redeal" (the settings sheet), 12:23:50 "手机的我也需要你构思相同的motion语言", 16:18:01
    // "B 点阵版": the dot-native deal (phone_motion/final/SPEC.md section 8, section 7 where 8 says nothing, section 9's build
    // notes; the renderer tools/native/deal.py, which drew the clips Red chose, is the ground truth: "deal.py" below). The
    // glass is rewritten band by band, top first: a band not yet written still shows the old screen, so no frame is blank; the
    // old rows let go a beat ahead, one cell then two away from the key; each new card is written two cells out on the key's
    // side and steps home (12, 6, 0 dots: the Latin face's advance, so letters keep their cells and the walked rooms their
    // 3-dot lattice); a landing list item draws its divider for a moment (1 on 1 off, then 1 on 3 off). Only bytes move: the
    // destination is rasterised once, on the press frame, so targets, scroll, pan, the settle-back and the hints are the
    // destination's from that frame (input never waits), and the composite lives in dotCanvas.A, so the mask texture and
    // RaisedScreen take it as they take a still page (游戏视觉's panel shows the same frames). Reduce Motion (CAMERA MOTION 0 %,
    // iOS Reduce Motion) or the phone's MotionOff (REDUCE SCREEN EFFECTS, REDUCE FLASHING): no travel, no tick, the bands
    // rewritten in place top first from the press frame, done within 0.06 s (SPEC 8 Calm).

    /// <summary>信息设计's ask (SPEC 9.8): the landing tick behind one switch, on by default; false takes it out (the deal then
    /// ends as its last card lands).</summary>
    internal static bool DealTick = true;

    // deal.py Deal.kind ('page', the reader too; 'floor'; 'filing') and Deal.mode ('native'; 'calm')
    const int DealPage = 0, DealFloor = 1, DealFiling = 2;
    const int DealNative = 0, DealCalm = 1;
    // SPEC 7.1: the switch clock one frame early, switchAt = now - min(unscaledDeltaTime, 1/60 s): the press frame draws 1/60
    const double DealEarly = 1.0 / 60;
    // deal.py Spec: IN_AT, the first card written 0.04 s after t 0; SPREAD and STEP, step = min(0.014, 0.06 / (slots - 1))
    const double DealInAt = .04, DealSpread = .06, DealStepMax = .014;
    // Spec.IN_STEP and IN_CELLS: a new card 12 dots out on the key's side for 1/30 s, 6 for 1/30 s, then home
    const double DealInStep = 1.0 / 30;
    const int DealInFar = 12, DealInNear = 6;
    // Spec.OUT_STEP and OUT_CELLS: an old row 6 dots away from the key for 1/60 s, then 12, held until its band is written
    const double DealOutStep = 1.0 / 60;
    const int DealOutNear = 6, DealOutFar = 12;
    // Spec.TICK and M: the tick 1 on 1 off for 1/30 s, then 1 on 3 off for 1/30 s, dots x 4 to 139 (to 138, to 136)
    const double DealTickPhase = 1.0 / 30;
    const int DealTickFrom = 4, DealTickTo = FrontRoomsPhoneCanvas.W - 4;
    // the selection block x 0-139 (PS: Rect(0, y - 1, W - 4, ...)) and the scroll column x 141-143 (PS ScrollBar)
    const int DealBlockW = FrontRoomsPhoneCanvas.W - 4, DealBarX = FrontRoomsPhoneCanvas.W - 3;
    // deal.py EPS (1e-6): a step holds (start, end], so a frame on a boundary keeps the earlier state. The game's frame times
    // jitter, so 0.2 ms: the renderer's other boundaries come no nearer a frame than 0.24 ms (8 slots at 120 Hz), so every
    // frame at 30, 60 and 120 Hz draws as the renderer's (1-12 slots, both sides, native, calm, filing: CHANGES.md 2).
    const double DealEps = .0002;
    const int DealUnwritten = int.MinValue;

    bool dealOn;
    int dealKind, dealMode, dealSide;
    double dealAt;
    bool dealTicks;
    int dealBeganFrame = -1, dealComposedFrame = -1;
    // what the deal began under: a change ends it (SPEC 7.13); EnsureMetrics counts its layouts
    int dealDensity, dealType, dealMetrics, metricsStamp;
    string dealLang, dealWarn, dealRemedy;
    FrontRoomsPhoneDocument dealFiled;
    // SPEC 9.7's three buffers, made with the first rasterise and again when the density changes: the destination as drawn
    // (before the pointer), the old hand's plain bytes (its scroll column kept in x 141-143), the content last composed (for
    // a press mid-deal); and the rows that stay, per mask row
    byte[] destBytes, oldBytes, contentBytes;
    bool[] dealStatic;
    int destVersion, dealBeginDest, dealDestSeen = -1;
    // the old hand's cards (rows in dots), each one's slot k' in the destination's wave, whether it is a map
    readonly int[] oldTop = new int[FrontRoomsPhoneScreens.CardMax], oldBot = new int[FrontRoomsPhoneScreens.CardMax],
        oldK = new int[FrontRoomsPhoneScreens.CardMax];
    readonly bool[] oldMap = new bool[FrontRoomsPhoneScreens.CardMax];
    int oldCount, oldBarTop = -1, oldBarEnd = -1;
    // the destination's bands (deal.py bands(): per slot, from its first card's top to the next slot's, tiling the content
    // from its top to the soft keys' rule), the last slot, the wave's step
    readonly int[] bandSlot = new int[FrontRoomsPhoneScreens.CardMax], bandTop = new int[FrontRoomsPhoneScreens.CardMax],
        bandBot = new int[FrontRoomsPhoneScreens.CardMax], slotTop = new int[FrontRoomsPhoneScreens.CardMax];
    int bandCount, dealLast;
    double dealStep;
    // the last composed frame showed the destination's scroll column (band 0 written)
    bool dealBarNew;

    // Rasterise, after Finish and before the pointer (SPEC 9.4): the page as drawn, for the deal and its end.
    void DealKeep()
    {
        var a = dotCanvas.A;
        var n = a.Length;
        if (destBytes == null || destBytes.Length != n)
        {
            destBytes = new byte[n];
            oldBytes = new byte[n];
            contentBytes = new byte[n];
            dealStatic = new bool[dotCanvas.Mh];
            // a deal cannot go on in buffers of another density (its end condition says so too)
            dealOn = false;
        }
        Buffer.BlockCopy(a, 0, destBytes, 0, n);
        destVersion++;
    }

    static double DealClock() => Time.unscaledTimeAsDouble - Math.Min(Time.unscaledDeltaTime, DealEarly);

    // SPEC 7.13: a deal starts only from the phone's own input with the phone live, raised past the readable lift, alive, not
    // docked, its content awake, the metrics valid, the page shown the one last drawn, no toast and no garble showing.
    bool DealMayStart() =>
        !isPreview && FrontRoomsPhone.Live && FrontRoomsPhone.Raised && !FrontRoomsPhone.Dead && !FrontRoomsPhone.Docked
        && FrontRoomsPhone.RaiseProgress >= FrontRoomsPhone.ReadableLift && ContentAwake && metricsValid && drawnValid
        && dotCanvas != null && destBytes != null && destBytes.Length == dotCanvas.A.Length && ToastWord() == null
        && !GarbleNow();

    // SPEC 7.13: it ends at once on a lower (the rules leaving raised), the content rule, death, the dock, a new layout,
    // language or density, the warn bar's word changing, a toast appearing or PlanGarbled starting.
    bool DealMayRun() =>
        FrontRoomsPhone.Live && FrontRoomsPhone.Raised && !FrontRoomsPhone.Dead && !FrontRoomsPhone.Docked && ContentAwake
        && metricsValid && metricsStamp == dealMetrics && dotCanvas != null && destBytes != null
        && destBytes.Length == dotCanvas.A.Length && dotCanvas.Density == dealDensity && dotCanvas.T == dealType
        && string.Equals(LanguageCode(), dealLang, StringComparison.Ordinal)
        && string.Equals(WarnWord(), dealWarn, StringComparison.Ordinal) && string.Equals(RemedyWord(), dealRemedy, StringComparison.Ordinal)
        && ToastWord() == null && !GarbleNow();

    /// <summary>A switch on the press frame, in its action, before LateUpdate rasterises the destination (SPEC 9.3): the old
    /// hand taken from the page shown (or, mid-deal, from the content last composed), the clock started. <paramref name="side"/>
    /// +1: the new cards from the right, the old rows away to the left; -1 the other way.</summary>
    void DealBegin(int side, int kind)
    {
        if (side == 0) return;
        if (!DealMayStart())
        {
            // a press the deal may not take is a cut (SPEC 7.13), and the deal it finds ends with it
            if (dealOn) EndDeal();
            return;
        }
        var frame = Time.frameCount;
        if (dealOn && (dealBeganFrame == frame || dealComposedFrame < dealBeganFrame))
        {
            // a second press before the first drew a frame (1 and Y in one frame, or a frame not drawn): the same old hand,
            // the newest key's side and clock (SPEC 7.11), a page switch over a floor step
            if (dealKind == DealPage) kind = DealPage;
            dealKind = kind;
            dealSide = side;
            if (dealBeganFrame != frame) dealAt = DealClock();
            dealBeganFrame = frame;
            dealDestSeen = -1;
            return;
        }
        if (dealOn)
        {
            // a press mid-deal (SPEC 8 Retarget): the content layer as drawn on the last frame freezes as the old screen, with
            // the scroll column that frame showed; its rows go as the bands of the page that was arriving, each letting go the
            // new key's way in the new deal's wave; running ticks stop (they are not in the content). At most one old hand.
            if (dealBarNew)
            {
                DealCopyBar(destBytes, contentBytes, screens.BarTop, screens.BarEnd);
                oldBarTop = screens.BarTop;
                oldBarEnd = screens.BarEnd;
            }
            else DealCopyBar(oldBytes, contentBytes, oldBarTop, oldBarEnd);
            var b = oldBytes;
            oldBytes = contentBytes;
            contentBytes = b;
            oldCount = bandCount;
            for (var i = 0; i < bandCount; i++)
            {
                oldTop[i] = bandTop[i];
                oldBot[i] = bandBot[i];
                oldMap[i] = false;
            }
        }
        else
        {
            // the page shown as plain content: its focus block XOR'd back to text, so the old focus goes on the press frame
            // (SPEC 8 The old hand); its cards as the screens recorded them while they drew it
            Buffer.BlockCopy(destBytes, 0, oldBytes, 0, destBytes.Length);
            if (screens.BlockTop >= 0) DealInvert(oldBytes, screens.BlockTop, screens.BlockEnd);
            oldCount = screens.CardCount;
            for (var i = 0; i < oldCount; i++)
            {
                oldTop[i] = screens.CardTop[i];
                oldBot[i] = screens.CardBot[i];
                oldMap[i] = screens.CardKind[i] == FrontRoomsPhoneScreens.CardMap;
            }
            oldBarTop = screens.BarTop;
            oldBarEnd = screens.BarEnd;
        }
        dealOn = true;
        dealBeganFrame = frame;
        dealAt = DealClock();
        dealKind = kind;
        dealSide = side;
        dealMode = FrontRoomsHandheld.ReduceMotion || FrontRoomsPhoneSettings.MotionOff ? DealCalm : DealNative;
        dealTicks = DealTick;
        dealBeginDest = destVersion;
        dealDestSeen = -1;
        dealBarNew = false;
        dealDensity = dotCanvas.Density;
        dealType = dotCanvas.T;
        dealLang = LanguageCode();
        dealWarn = WarnWord();
        dealRemedy = RemedyWord();
        dealMetrics = metricsStamp;
        dealFiled = null;
    }

    // PC.Filed (SPEC 6 B9, 8 Filing): a document filed while Notes or Documents shows it at the list's top deals its card alone
    // from the right, on the switch clock; the rows below step down at once, the count cuts. A deal already running goes on
    // with the new list (a records bump, SPEC 7.13); elsewhere (the phone away, a close-up) the list is right next time.
    void DealFiled(string id)
    {
        if (isPreview || dealOn || FrontRoomsPhone.ReaderOpen || page == FrontRoomsPhonePage.Map || ForeignNow() != null) return;
        if (!DealMayStart()) return;
        BuildItems();
        if (items.Count == 0 || items[0].id != id) return;
        // the list stood at its top: its first card was the document now second, or it was empty
        if (items.Count > 1 ? !ReferenceEquals(screens.FirstDoc, items[1]) : screens.FirstDoc != null) return;
        DealBegin(1, DealFiling);
        if (dealOn) dealFiled = items[0];
    }

    // SPEC 9.5: the settled destination, bit for bit today's page, the pointer over it, one upload.
    void EndDeal()
    {
        dealOn = false;
        if (dotCanvas == null || destBytes == null || destBytes.Length != dotCanvas.A.Length) return;
        Buffer.BlockCopy(destBytes, 0, dotCanvas.A, 0, destBytes.Length);
        int col, row;
        if (PointerDot(out col, out row)) FrontRoomsPhoneScreens.Pointer(dotCanvas, col, row);
        UploadMask();
        maskVersion++;
    }

    // deal.py Deal.written_at: when slot's band is written (a filing's slot 0 at 0, the rest at once; calm at step x slot)
    double DealWrittenAt(int slot)
    {
        if (dealKind == DealFiling) return slot == 0 ? 0.0 : -1.0;
        if (dealMode == DealCalm) return dealStep * slot;
        return DealInAt + dealStep * slot;
    }

    static int DealStepIndex(double u, double step) => Math.Max(0, (int)Math.Floor((u - DealEps) / step));

    // deal.py Deal.card_dx: DealUnwritten before its band is written; else its offset in dots, + toward the key's side
    int DealCardDx(int slot, double t)
    {
        var w = DealWrittenAt(slot);
        if (t < w - DealEps) return DealUnwritten;
        if (dealMode != DealNative || (dealKind == DealFiling && slot != 0)) return 0;
        var k = DealStepIndex(Math.Max(t - w, 0.0), DealInStep);
        return dealSide * (k == 0 ? DealInFar : k == 1 ? DealInNear : 0);
    }

    // deal.py Deal.old_dx and out_offset: old card i lets go at step x k', away from the key (6 dots, then 12, held)
    int DealOldDx(int i, double t)
    {
        if (dealMode != DealNative || dealKind == DealFiling) return 0;
        var u = t - dealStep * oldK[i];
        int off;
        if (u <= DealEps) off = u < -DealEps ? 0 : DealOutNear;
        else off = DealStepIndex(u, DealOutStep) == 0 ? DealOutNear : DealOutFar;
        return -dealSide * off;
    }

    // deal.py Deal.end_time: the last card home (written + 2/30 s), and its tick (2/30 s more); calm: the last band written
    double DealEndTime()
    {
        var last = DealWrittenAt(dealKind == DealFiling ? 0 : dealLast);
        if (dealMode == DealCalm) return last;
        return last + 2 * DealInStep + (dealTicks ? 2 * DealTickPhase : 0.0);
    }

    int DealNewLim(int y) => y >= screens.BarTop && y < screens.BarEnd ? DealBarX : FrontRoomsPhoneCanvas.W;

    bool DealInBlock(int y) => y >= screens.BlockTop && y < screens.BlockEnd;

    // The destination as drawn (SPEC 9.2), once per new destination: its bands, the wave's step, each old card's k' (deal.py
    // slot_at: the destination's lowest card whose top is at or above the old card's top, 0 above the first) and the rows that
    // stay (deal.py: rows equal in both pages, outside either page's map card). False: a filing whose document is not the
    // list's first card as drawn after all (the selection kept in view scrolled it): a cut.
    bool DealLayout()
    {
        dealDestSeen = destVersion;
        var sc = screens;
        if (dealKind == DealFiling && (dealFiled == null || !ReferenceEquals(sc.FirstDoc, dealFiled))) return false;
        var max = FrontRoomsPhoneScreens.CardMax;
        for (var s = 0; s < max; s++) slotTop[s] = int.MaxValue;
        var maxSlot = -1;
        for (var i = 0; i < sc.CardCount; i++)
        {
            var s = Mathf.Clamp(sc.CardSlot[i], 0, max - 1);
            if (sc.CardTop[i] < slotTop[s]) slotTop[s] = sc.CardTop[i];
            if (s > maxSlot) maxSlot = s;
        }
        bandCount = 0;
        for (var s = 0; s <= maxSlot; s++)
        {
            if (slotTop[s] == int.MaxValue) continue;
            bandSlot[bandCount] = s;
            bandTop[bandCount] = bandCount == 0 ? sc.ContentTop : slotTop[s];
            bandCount++;
        }
        if (bandCount == 0)
        {
            bandSlot[0] = 0;
            bandTop[0] = sc.ContentTop;
            bandCount = 1;
        }
        for (var b = 0; b < bandCount; b++) bandBot[b] = b + 1 < bandCount ? bandTop[b + 1] : sc.SoftKeysTop;
        dealLast = bandSlot[bandCount - 1];
        dealStep = Math.Min(DealStepMax, DealSpread / Math.Max(1, bandCount - 1));
        for (var i = 0; i < oldCount; i++)
        {
            var k = 0;
            for (var j = 0; j < sc.CardCount; j++)
                if (sc.CardTop[j] <= oldTop[i] && sc.CardSlot[j] > k) k = sc.CardSlot[j];
            oldK[i] = Math.Min(k, dealLast);
        }
        int d = dotCanvas.Density, c0 = sc.ContentTop * d, c1 = Math.Min(sc.SoftKeysTop * d, dealStatic.Length);
        Array.Clear(dealStatic, 0, dealStatic.Length);
        for (var r = c0; r < c1; r++)
        {
            var y = r / d;
            var map = false;
            for (var i = 0; i < oldCount && !map; i++) map = oldMap[i] && y >= oldTop[i] && y < oldBot[i];
            for (var j = 0; j < sc.CardCount && !map; j++)
                map = sc.CardKind[j] == FrontRoomsPhoneScreens.CardMap && y >= sc.CardTop[j] && y < sc.CardBot[j];
            if (!map) dealStatic[r] = DealRowsEqual(r, y);
        }
        return true;
    }

    // Mask row r of the old hand and of the destination, both as plain content (deal.py Page.plain: the scroll column off, the
    // focus block un-inverted), value for value.
    bool DealRowsEqual(int r, int y)
    {
        int d = dotCanvas.Density, mw = dotCanvas.Mw, o = r * mw, bx = DealBarX * d, ix = DealBlockW * d;
        bool oldBar = y >= oldBarTop && y < oldBarEnd, newBar = y >= screens.BarTop && y < screens.BarEnd, inv = DealInBlock(y);
        for (var x = 0; x < mw; x++)
        {
            int a = oldBar && x >= bx ? 0 : oldBytes[o + x];
            int b = newBar && x >= bx ? 0 : destBytes[o + x];
            if (inv && x < ix) b = b > 0 ? 0 : 1;
            if (a != b) return false;
        }
        return true;
    }

    // One mask row r of src into dst moved dx dots right (deal.py shift_rows): dst x 0 to dstLim - 1 (dots) written from src x
    // 0 to srcLim - 1 (past it reads as off: a scroll column never moves), the rest off. invert: the row runs through the
    // destination's focus block, un-inverted on its way (src x 0-139), so its words move and the block stands.
    void DealShiftRow(byte[] src, byte[] dst, int r, int dx, int dstLim, int srcLim, bool invert)
    {
        int d = dotCanvas.Density, o = r * dotCanvas.Mw, s = dx * d, dl = dstLim * d, sl = srcLim * d;
        int x0 = Math.Max(0, s), x1 = Math.Min(dl, sl + s);
        if (x1 <= x0)
        {
            Array.Clear(dst, o, dl);
            return;
        }
        if (x0 > 0) Array.Clear(dst, o, x0);
        Buffer.BlockCopy(src, o + x0 - s, dst, o + x0, x1 - x0);
        if (dl > x1) Array.Clear(dst, o + x1, dl - x1);
        if (!invert) return;
        var i1 = Math.Min(x1, DealBlockW * d + s);
        for (var x = x0; x < i1; x++) dst[o + x] = dst[o + x] > 0 ? (byte)0 : (byte)1;
    }

    // The focus block's rows (dots), x 0-139, inverted in place (deal.py Page.finish and compose).
    void DealInvert(byte[] buf, int top, int end)
    {
        int d = dotCanvas.Density, mw = dotCanvas.Mw, w = DealBlockW * d;
        for (var r = top * d; r < end * d; r++)
        {
            var o = r * mw;
            for (var x = 0; x < w; x++) buf[o + x] = buf[o + x] > 0 ? (byte)0 : (byte)1;
        }
    }

    // A scroll column's box (x 141-143 over its rows) from src into dst, unshifted.
    void DealCopyBar(byte[] src, byte[] dst, int top, int end)
    {
        if (top < 0) return;
        int d = dotCanvas.Density, mw = dotCanvas.Mw, bx = DealBarX * d, w = (FrontRoomsPhoneCanvas.W - DealBarX) * d;
        for (var r = top * d; r < end * d; r++) Buffer.BlockCopy(src, r * mw + bx, dst, r * mw + bx, w);
    }

    // deal.py Deal.ticks: under each landing list item (not headings, the map or reader lines; none under an item the bottom
    // cuts; a filing's new card alone), from its landing (written + 2/30 s): every 2nd dot of x 4-139 for 1/30 s, then every
    // 4th for 1/30 s, each phase holding (start, end]; only on dots the frame leaves off.
    void DealTicks(byte[] a, double t)
    {
        var sc = screens;
        int d = dotCanvas.Density, mw = dotCanvas.Mw;
        for (var i = 0; i < sc.CardCount; i++)
        {
            if (sc.CardKind[i] != FrontRoomsPhoneScreens.CardItem || sc.CardTick[i] < 0) continue;
            if (dealKind == DealFiling && sc.CardSlot[i] != 0) continue;
            var w = DealWrittenAt(sc.CardSlot[i]);
            if (t < w - DealEps) continue;
            var tau = t - w - 2 * DealInStep;
            if (tau <= DealEps) continue;
            var per = tau <= DealTickPhase + DealEps ? 2 : tau <= 2 * DealTickPhase + DealEps ? 4 : 0;
            if (per == 0) continue;
            var r0 = sc.CardTick[i] * d;
            for (var x = DealTickFrom; x < DealTickTo; x += per)
            {
                if (a[r0 * mw + x * d] != 0) continue;
                for (var yy = 0; yy < d; yy++)
                    for (var xx = 0; xx < d; xx++) a[(r0 + yy) * mw + x * d + xx] = 1;
            }
        }
    }

    // deal.py Deal.sel_shown: the focus block stands, whole and still, from the frame the band holding its top row is written,
    // never before (no empty inverse slab over the old screen).
    bool DealBlockShown(double t)
    {
        var y = screens.BlockTop;
        for (var b = 0; b < bandCount; b++)
            if (y >= bandTop[b] && y < bandBot[b]) return DealCardDx(bandSlot[b], t) != DealUnwritten;
        return true;
    }

    /// <summary>One frame of the deal (SPEC 9.4), after DrawMask's key check, once a frame (and again after a rasterise in the
    /// same frame): deal.py Timeline.mask_at and compose into dotCanvas.A, then the upload as Rasterise uploads, so
    /// DrawRaisedScreen hands the same frame to RaisedScreen. Past its end it ends (SPEC 9.5). No allocation.</summary>
    void DealCompose(bool drawn)
    {
        if (!drawn && dealComposedFrame == Time.frameCount) return;
        // a press undone in its own frame (3 then Y on the Map) leaves nothing to deal; and the end conditions (SPEC 7.13)
        if (destVersion == dealBeginDest || !DealMayRun())
        {
            EndDeal();
            return;
        }
        if (dealDestSeen != destVersion && !DealLayout())
        {
            EndDeal();
            return;
        }
        var t = Time.unscaledTimeAsDouble - dealAt;
        if (t > DealEndTime() + DealEps)
        {
            EndDeal();
            return;
        }
        dealComposedFrame = Time.frameCount;
        var sc = screens;
        int d = dotCanvas.Density, mw = dotCanvas.Mw, mh = dotCanvas.Mh, w = FrontRoomsPhoneCanvas.W;
        var a = dotCanvas.A;
        int c0 = sc.ContentTop * d, c1 = Math.Min(sc.SoftKeysTop * d, mh);
        // deal.py bar_new: the destination's scroll column from the frame band 0 is written, the old page's before (D9)
        var barNew = t >= DealWrittenAt(bandSlot[0]) - DealEps;
        Array.Clear(a, 0, a.Length);
        // the old hand (deal.py content): every card's rows where they stand, until the band over them is written
        for (var i = 0; i < oldCount; i++)
        {
            var dx = DealOldDx(i, t);
            int r0 = Math.Max(oldTop[i] * d, c0), r1 = Math.Min(oldBot[i] * d, c1);
            for (var r = r0; r < r1; r++)
            {
                var y = r / d;
                var oldLim = y >= oldBarTop && y < oldBarEnd ? DealBarX : w;
                var dstLim = barNew ? DealNewLim(y) : oldLim;
                // deal.py shift_rows reads the source only as far as it writes: once band 0 is written, as far as the
                // destination's scroll column (x 141), so a Map's ink at x 141-143 does not slide into x 135-137 or 129-131
                // on its way out; the min, as old.plain has its own column off (land_phonedeal's check, 交互设计, 2026-12-05)
                DealShiftRow(oldBytes, a, r, dx, dstLim, Math.Min(oldLim, dstLim), false);
            }
        }
        // the bands written so far, each whole, its card stepping home
        for (var b = 0; b < bandCount; b++)
        {
            var dx = DealCardDx(bandSlot[b], t);
            if (dx == DealUnwritten) continue;
            int r0 = Math.Max(bandTop[b] * d, c0), r1 = Math.Min(bandBot[b] * d, c1);
            for (var r = r0; r < r1; r++)
            {
                var lim = DealNewLim(r / d);
                DealShiftRow(destBytes, a, r, dx, lim, lim, DealInBlock(r / d));
            }
        }
        // rows equal in both pages stand (the shared heading rule)
        for (var r = c0; r < c1; r++)
            if (dealStatic[r]) DealShiftRow(destBytes, a, r, 0, w, DealNewLim(r / d), DealInBlock(r / d));
        // a floor step: the switcher row, the floor word with the triangles, is the new floor's from the press frame
        if (dealKind == DealFloor)
        {
            var r1 = Math.Min((sc.ContentTop + dotCanvas.Lp) * d, c1);
            for (var r = c0; r < r1; r++) DealShiftRow(destBytes, a, r, 0, w, w, false);
        }
        // a filing: all but the new card is the new list at once (the LCD's line insert), its heading too
        if (dealKind == DealFiling)
        {
            for (var b = 0; b < bandCount; b++)
            {
                if (bandSlot[b] == 0) continue;
                for (var r = bandTop[b] * d; r < bandBot[b] * d; r++)
                    DealShiftRow(destBytes, a, r, 0, w, DealNewLim(r / d), DealInBlock(r / d));
            }
            for (var i = 0; i < sc.CardCount; i++)
            {
                if (sc.CardKind[i] != FrontRoomsPhoneScreens.CardHead) continue;
                for (var r = sc.CardTop[i] * d; r < sc.CardBot[i] * d; r++)
                    DealShiftRow(destBytes, a, r, 0, w, DealNewLim(r / d), DealInBlock(r / d));
            }
        }
        // the content as it stands, for a press mid-deal (no focus block, no ticks, no chrome)
        Buffer.BlockCopy(a, 0, contentBytes, 0, a.Length);
        if (sc.BlockTop >= 0 && DealBlockShown(t)) DealInvert(a, sc.BlockTop, sc.BlockEnd);
        if (dealMode == DealNative && dealTicks) DealTicks(a, t);
        // the chrome, the destination's from the press frame (SPEC 8 Chrome): the soft keys (rule, block or BACK, words), the
        // warn bar; the scroll column the old page's until band 0 is written
        var sk = sc.SoftKeysTop * d;
        if (sk < mh) Buffer.BlockCopy(destBytes, sk * mw, a, sk * mw, (mh - sk) * mw);
        if (barNew) DealCopyBar(destBytes, a, sc.BarTop, sc.BarEnd);
        else DealCopyBar(oldBytes, a, oldBarTop, oldBarEnd);
        if (sc.WarnTop >= 0) Buffer.BlockCopy(destBytes, sc.WarnTop * d * mw, a, sc.WarnTop * d * mw, (sc.WarnEnd - sc.WarnTop) * d * mw);
        // last, the desktop pointer: drawn at full strength on every frame, never part of a hand
        int col, row;
        if (PointerDot(out col, out row)) FrontRoomsPhoneScreens.Pointer(dotCanvas, col, row);
        UploadMask();
        maskVersion++;
        dealBarNew = barNew;
    }

    /// <summary>The mask texture at the language's density (R8, 144 x 192, or 288 x 384 half-dots on a CJK screen), or
    /// without the shader the RGBA32 copy that shows it in look A.</summary>
    void EnsureMaskTexture(int density)
    {
        int w = FrontRoomsPhoneCanvas.W * density, h = FrontRoomsPhoneCanvas.H * density;
        if (ownMaterial != null)
        {
            if (maskTex != null && maskTex.width == w && maskTex.height == h) return;
            Discard(maskTex);
            maskTex = FrontRoomsPhoneCanvas.NewMaskTexture(density, isPreview ? "Phone preview mask" : "Phone mask");
            return;
        }
        if (copyTex != null && copyTex.width == w && copyTex.height == h) return;
        Discard(copyTex);
        copyTex = new Texture2D(w, h, TextureFormat.RGBA32, false)
        {
            name = isPreview ? "Phone preview mask (look A)" : "Phone mask (look A)",
            filterMode = FilterMode.Point,
            wrapMode = TextureWrapMode.Clamp,
            hideFlags = HideFlags.HideAndDontSave,
        };
        copyPixels = new Color32[w * h];
    }

    /// <summary>No shader: the mask in look A, anything but 0 the ink (11, 36, 40), opaque, and 0 clear, so what lies under
    /// the layer shows: the flat field, or 游戏视觉's panel with its off-dot tint, dim, vignette and glare (their ask, 12-04
    /// 13:53: an opaque field had covered them). Point filtered (decision 3). Unity's rows: the glass's bottom row first.</summary>
    void CopyLookA()
    {
        if (copyTex == null) return;
        int mw = dotCanvas.Mw, mh = dotCanvas.Mh;
        var a = dotCanvas.A;
        var px = copyPixels;
        for (var y = 0; y < mh; y++)
        {
            int src = y * mw, dst = (mh - 1 - y) * mw;
            for (var x = 0; x < mw; x++) px[dst + x] = a[src + x] != 0 ? InkA : CopyClear;
        }
        copyTex.SetPixels32(px);
        copyTex.Apply(false, false);
    }

    // ------------------------------------------------------------------ what the screens are given

    static string LanguageCode()
    {
        var l = FrontRoomsLanguage.Current;
        return l != null && !string.IsNullOrEmpty(l.Code) ? l.Code : "en";
    }

    FrontRoomsPhoneDocument ReaderShown() => !isPreview && FrontRoomsPhone.ReaderOpen ? readerDoc : null;

    /// <summary>The warn bar's word under the strip (decision 6): RECHARGE while it shows, else LOW BATTERY while it stands;
    /// none in the preview.</summary>
    string WarnWord()
    {
        if (isPreview) return null;
        if (FrontRoomsPhone.RechargeShown) return FrontRoomsLanguage.T("RECHARGE");
        if (FrontRoomsPhone.LowBatteryShown) return FrontRoomsLanguage.T("LOW BATTERY");
        return null;
    }

    /// <summary>TW6: the remedy under the warn bar, CHARGE AT AN OUTLET, while the warn bar shows and the remedy is not learned
    /// (FrontRoomsPhone.RemedyUnlearned); none in the preview.</summary>
    string RemedyWord() => WarnWord() != null && FrontRoomsPhone.RemedyUnlearned ? FrontRoomsLanguage.T("CHARGE AT AN OUTLET") : null;

    /// <summary>STAND STILL TO READ for its 1.5 s (the toast, decision 10), else null.</summary>
    string ToastWord() => !isPreview && Time.unscaledTime < toastUntil && !string.IsNullOrEmpty(toastText) ? toastText : null;

    /// <summary>PlanGarbled's one still wrong frame while the event runs (spec 7.5): the key changes as it begins and as it
    /// ends, so the map is drawn wrong once and right once, never in a loop (the same with REDUCE SCREEN EFFECTS).</summary>
    bool GarbleNow() => !isPreview && eventOn && eventKind == FrontRoomsPhoneEvent.PlanGarbled;

    /// <summary>The ForeignNote line on top of Notes while it runs, else null.</summary>
    string ForeignNow() =>
        !isPreview && page == FrontRoomsPhonePage.Notes && eventOn && eventKind == FrontRoomsPhoneEvent.ForeignNote
        && !string.IsNullOrEmpty(eventText) ? eventText : null;

    /// <summary>The facing arrow's half blink while the player is lost, in seconds (on for one, off for one: 1 Hz).</summary>
    const float LostArrowBlink = .5f;

    /// <summary>The facing arrow's octant (PHONE MAP ARROW, decision 11): on the player's floor with a current room, the yaw
    /// (0 north, clockwise) to the nearest 45 degrees, Python's round (halves to even); -1 for none. The preview faces 30.
    /// While the lost watch says lost (stage 1 and up) it shows whatever the setting (Red 2026-12-09, all as recommended;
    /// QA 12-06: twice "地图我在哪儿呢"), and blinks: ArrowOffNow.</summary>
    int ArrowNow()
    {
        var lost = !isPreview && LostNow();
        if ((!FrontRoomsPhoneSettings.MapArrow && !lost) || records == null) return -1;
        var f = records.Floor(mapFloor);
        if (f == null || !f.HasCurrent) return -1;
        if (!isPreview && (mapFloor != records.CurrentFloor || !FrontRoomsPhoneHost.HasPlayer)) return -1;
        var yaw = isPreview ? 30.0 : (double)FrontRoomsPhoneHost.PlayerYaw;
        return FrontRoomsPhoneCanvas.Mod(FrontRoomsPhoneCanvas.PyRound(yaw / 45.0), 8);
    }

    /// <summary>The lost blink's off half (on and off each LostArrowBlink; steady under REDUCE SCREEN EFFECTS or REDUCE
    /// FLASHING). The arrow keeps its slot in the current room's row and is only not drawn, so nothing else in the row moves
    /// (信息设计's review 12-09, PHONE_SCREEN_SPEC 7.4).</summary>
    bool ArrowOffNow() =>
        !isPreview && LostNow() && !FrontRoomsPhoneSettings.MotionOff && ((int)(Time.unscaledTime / LostArrowBlink) & 1) == 1;

    /// <summary>TR17: the map's legend this frame (FrontRoomsPhoneLegend.RowFor at the view's type scale): -1 none, 3 all three
    /// rows, 0 to 2 the row whose turn it is in double type. Never in the settings preview.</summary>
    int LegendNow() => isPreview ? -1 : FrontRoomsPhoneLegend.RowFor(TypeScale);

    /// <summary>The lost watch's stage is 1 or more on this leg.</summary>
    static bool LostNow()
    {
        var w = FrontRoomsLostWatch.Current;
        return w != null && w.HasGoal && w.Stage >= 1;
    }

    /// <summary>Touch mode: the map's zoom keys show (spec 7.1, E29). The preview on a handheld shows them as touch play does.</summary>
    bool TouchMode() =>
        FrontRoomsHandheld.Active && (isPreview || FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Touch);

    /// <summary>The desktop pointer's dot while it is out (drawn into the mask: decision 11), else false.</summary>
    bool PointerDot(out int col, out int row)
    {
        col = row = -1;
        if (isPreview || !pointerOn || !metricsValid) return false;
        DotOf(pointerPos - ScreenOrigin(), out col, out row);
        return true;
    }

    /// <summary>The switcher's LEVEL row for a floor, and the floor alone, which stands in for the row where it would come
    /// within 2T dots of a triangle (spec 6.2). FrontRooms3DGame.FloorLabel builds a string: both are kept until the floor or
    /// the language changes.</summary>
    string FloorLabelOf(int floor, out string alone)
    {
        var lang = LanguageCode();
        alone = floorAlone;
        if (floorLabel != null && floorLabelFloor == floor && string.Equals(floorLabelLang, lang, StringComparison.Ordinal)) return floorLabel;
        floorLabelFloor = floor;
        floorLabelLang = lang;
        floorLabel = FrontRooms3DGame.FloorLabel(floor) ?? string.Empty;
        // numbered as FrontRooms3DGame.FloorLabel numbers the floors: LEVEL 0, then LEVEL B1, B2 ...
        alone = floorAlone = floor <= 1 ? "0" : "B" + (floor - 1).ToString(System.Globalization.CultureInfo.InvariantCulture);
        return floorLabel;
    }

    static readonly Comparison<FrontRoomsPhoneDocument> NewestFirst = (a, b) =>
    {
        var c = b.FiledOrder.CompareTo(a.FiledOrder);
        if (c != 0) return c;
        // the RULES page takes the number of the page filed before it and stands over that page
        bool ar = a.id == RulesId, br = b.id == RulesId;
        return ar == br ? 0 : ar ? -1 : 1;
    };

    /// <summary>The page's documents, newest first; Notes only those with a note that does not repeat another (the records'
    /// NoteRepeats). Built again only when the records, their version or the page change.</summary>
    void BuildItems()
    {
        var version = records != null ? records.DocumentsVersion : 0;
        var codex = RulesStamp;
        if (ReferenceEquals(itemsRecords, records) && itemsVersion == version && itemsPage == (int)page && itemsCodex == codex) return;
        itemsRecords = records;
        itemsVersion = version;
        itemsPage = (int)page;
        itemsCodex = codex;
        items.Clear();
        if (records == null) return;
        var docs = records.Documents;
        for (var i = docs.Count - 1; i >= 0; i--)
        {
            var d = docs[i];
            if (page == FrontRoomsPhonePage.Notes && (string.IsNullOrEmpty(d.note) || d.NoteRepeats)) continue;
            items.Add(d);
        }
        // the RULES page lists in Documents (it has no note)
        if (page == FrontRoomsPhonePage.Documents && !isPreview && RulesListed) items.Add(RulesDoc());
        items.Sort(NewestFirst);
    }

    // ------------------------------------------------------------------ the RULES page (交互设计, 2026-12-17)
    // Red, 12-17 00:1x in 总控's chat ("加跨局保留的东西。最深纪录、手机里的规则图鉴。一个无尽往下走的游戏需要这个。", then
    // "就这么改"): the rules the player has learned (FrontRoomsCodex) and the deepest record (FrontRoomsRecord), kept across runs,
    // as one page in DOCUMENTS that the reader opens. No fourth soft key: four keys would leave every language's keys with words
    // or icons alone (spec 6.1). The page lists from the first rule learned, or the first record below LEVEL 0. It stands below
    // the run's pages (older than any of them) until a rule learned in this run is released; then it stands over the pages filed
    // so far, its card dealt in as a filing's while Documents shows. Its unread dot stays, run after run, until it is opened. The
    // page is the view's own document, never filed in the records: a filing marks the room it was read in (FrontRoomsPhoneLink.OnFiled).
    // TR15 (12-17, 教程设计's review; rule 11): a rule shows here from its release at the next safe moment (a landing, the caught
    // card, the next run's start: FrontRoomsCodexLines), never at the Relay event that taught it; while a shown rule is unread the
    // DOCS soft key carries the unread dot on every page (RulesDot; FrontRoomsPhoneScreens.SoftKeys).

    /// <summary>The RULES page's id (never a filed document's).</summary>
    public const string RulesId = "codex:rules";
    FrontRoomsPhoneDocument rulesDoc;
    int rulesCodex = -1, rulesRecord = -1, rulesOrder;
    string rulesLang;

    // TR15: the page shows released rules only (FrontRoomsCodex.ShownCount); a rule learned since the last landing is held
    static bool RulesListed => FrontRoomsCodex.ShownCount > 0 || FrontRoomsRecord.Shown;

    /// <summary>TR15: the DOCS soft key shows the unread dot while a shown rule is unread (until the page is opened).</summary>
    bool RulesDot => !isPreview && RulesListed && FrontRoomsCodex.UnreadShown;

    /// <summary>Changes with the page's words, its unread dot and its place in the list.</summary>
    int RulesStamp => !isPreview && RulesListed ? FrontRoomsCodex.Version * 8191 + FrontRoomsRecord.Version * 31 + rulesOrder : 0;

    /// <summary>The RULES page as it stands: a new document whenever its words change (the reader lays out by reference).</summary>
    FrontRoomsPhoneDocument RulesDoc()
    {
        var lang = LanguageCode();
        if (rulesDoc == null || rulesCodex != FrontRoomsCodex.Version || rulesRecord != FrontRoomsRecord.Version
            || !string.Equals(rulesLang, lang, StringComparison.Ordinal))
        {
            rulesCodex = FrontRoomsCodex.Version;
            rulesRecord = FrontRoomsRecord.Version;
            rulesLang = lang;
            var inv = System.Globalization.CultureInfo.InvariantCulture;
            var known = FrontRoomsCodex.ShownCount;
            var body = new System.Text.StringBuilder(256);
            for (var i = 0; i < FrontRoomsCodex.RuleCount; i++)
            {
                if (i > 0) body.Append('\n');
                body.Append((i + 1).ToString(inv)).Append(' ');
                // the rules in the order learned; one not learned yet keeps its place as ? ? ?
                body.Append(i < known ? FrontRoomsCodex.Words(FrontRoomsCodex.LearnedAt(i)) : "? ? ?");
            }
            var place = FrontRoomsLanguage.T("{0} OF {1}").Replace("{0}", known.ToString(inv))
                .Replace("{1}", FrontRoomsCodex.RuleCount.ToString(inv));
            if (FrontRoomsRecord.Shown) place += " \u00B7 " + FrontRoomsRecord.Line(FrontRoomsRecord.Deepest);
            rulesDoc = new FrontRoomsPhoneDocument
            {
                id = RulesId,
                kind = FrontRoomsPhoneDocKind.Memo,
                title = FrontRoomsLanguage.T("RULES"),
                body = body.ToString(),
                floor = 1,
                place = place,
            };
        }
        rulesDoc.FiledOrder = rulesOrder;
        rulesDoc.Opened = !FrontRoomsCodex.UnreadShown;
        return rulesDoc;
    }

    void RulesReleased()
    {
        // over every page filed so far (NewestFirst puts it over the page whose number it shares)
        rulesOrder = records != null ? records.Documents.Count : 0;
        DealFiled(RulesId);
    }

    // ------------------------------------------------------------------ the strip's date (decision 5)

    static string today8 = string.Empty;
    static int todayMonth, todayDay;
    static float todayAt = -10f;

    /// <summary>Today's month and day in 1990, MM-DD-90 (spec 4.1; 叙事设计 97 section 4): the game's clock
    /// (FrontRoomsTerminalContent.Now; a harness may fix it), read every 0.5 s; 29 February reads the 28th, as the
    /// terminals and the station paper do (review 12-03). A new string only when the day changes.</summary>
    static string Today8()
    {
        var now = Time.unscaledTime;
        if (today8.Length > 0 && now >= todayAt && now - todayAt < .5f) return today8;
        todayAt = now;
        var t = FrontRoomsTerminalContent.Now;
        var day = t.Month == 2 && t.Day == 29 ? 28 : t.Day;
        if (today8.Length > 0 && t.Month == todayMonth && day == todayDay) return today8;
        todayMonth = t.Month;
        todayDay = day;
        var inv = System.Globalization.CultureInfo.InvariantCulture;
        today8 = t.Month.ToString("00", inv) + "-" + day.ToString("00", inv) + "-90";
        return today8;
    }

    /// <summary>The held phone's date: a DateWrong event's text while it runs, else today.</summary>
    string Date8()
    {
        if (eventOn && eventKind == FrontRoomsPhoneEvent.DateWrong && !string.IsNullOrEmpty(eventText))
        {
            if (!ReferenceEquals(eventText, wrongDateFor))
            {
                wrongDateFor = eventText;
                wrongDate8 = DatePlaces(eventText);
            }
            return wrongDate8;
        }
        return Today8();
    }

    /// <summary>A text on the strip's 8 date places (decision 5): digits, '-' and spaces kept, anything else a space; a time
    /// after the date has no places and is cut (REQUIREMENTS C38: "12-03-90 2:00 AM" shows 12-03-90).</summary>
    static string DatePlaces(string text)
    {
        var places = new char[8];
        for (var i = 0; i < places.Length; i++)
        {
            var ch = i < text.Length ? text[i] : ' ';
            places[i] = (ch >= '0' && ch <= '9') || ch == '-' ? ch : ' ';
        }
        return new string(places);
    }

    // ------------------------------------------------------------------ the preview

    void DrawPreview()
    {
        if (previewParent == null) { Destroy(gameObject); return; }
        // The samples are words from the language tables: a change of language while the page shows rebuilds them (the
        // draw key sees the new records).
        if (sampleLanguage != FrontRoomsLanguage.Current)
        {
            records = SampleRecords();
            sampleLanguage = FrontRoomsLanguage.Current;
        }
        EnsureMetrics();
        // One screen when asked; else map, notes and documents in turn, slowly, so each setting shows on each.
        var t = Time.unscaledTime - previewStarted;
        if (previewPage >= 0) page = (FrontRoomsPhonePage)Mathf.Clamp(previewPage, 0, PageCount - 1);
        else page = FrontRoomsHandheld.ReduceMotion ? FrontRoomsPhonePage.Map : (FrontRoomsPhonePage)(Mathf.FloorToInt(t / 2.6f) % PageCount);
        drawLift = 1f;
        // rect is the player's whole screen: the screen in pixels, scaled to fit it, stands at its bottom centre. The root is
        // the screen's size in pixels; its mask cuts the body below the bottom edge, as the game's screen does.
        var canvasRoot = previewParent.GetComponentInParent<Canvas>();
        var k = canvasRoot != null ? Mathf.Max(.01f, canvasRoot.rootCanvas.scaleFactor) : 1f;
        var view = m.view;
        var fit = Mathf.Min(previewRect.width * k / Mathf.Max(1f, view.x), previewRect.height * k / Mathf.Max(1f, view.y));
        var s = Mathf.Max(.0001f, fit) / k;
        root.localScale = new Vector3(s, s, 1f);
        root.sizeDelta = view;
        root.localPosition = new Vector3(previewRect.center.x - view.x * s * .5f, previewRect.yMin, 0f);
        // P-A: over play's raised handset the plastic goes (Layout reads overBody), and comes back when the handset is not there
        var over = OverRaisedBody(canvasRoot);
        if (over != overBody)
        {
            overBody = over;
            metricsValid = false;
            EnsureMetrics();
        }
        DrawFrame();
    }

    static readonly Vector3[] previewCorners = new Vector3[4];

    /// <summary>P-A (游戏视觉 2026-12-04 21:15 §4: "One phone: with the preview full screen (fit 1), our body raised (!DrawBezel, Lift
    /// >= .999, not docked), the preview lays no placeholder plastic and its glass sits on our panel"; one phone at a time, Red 12-05 07:54
    /// "开着设置", 20_design D32's lead): this preview stands exactly where the game draws the phone, its root on the whole screen of
    /// a screen-space overlay canvas, so its glass is ScreenRect to the pixel (both are Measure's, of the same view, settings and
    /// language), while 游戏视觉's body holds the phone raised there: it frames the screen (BodyFrames), the run has the phone, Lift
    /// stands at its raised rest, not docked; dead too (their dead panel lies under the preview's lit glass, which covers it). The
    /// desktop's peek (设置菜单's FrontRoomsDesktopSettingsView: peekPhoneNode, stretched) and the touch sheet's peek
    /// (FrontRoomsTouchControlsView: peekPhone, stretched) both pass the whole screen; a picture column never qualifies (its fit is
    /// well under 1), nor a canvas of another kind (its corners are not screen pixels): the plastic stays there, as before.</summary>
    bool OverRaisedBody(Canvas canvasRoot)
    {
        if (!BodyFrames || !FrontRoomsPhone.Active || FrontRoomsPhone.Lift < .999f || FrontRoomsPhone.Docked) return false;
        if (canvasRoot == null || canvasRoot.rootCanvas.renderMode != RenderMode.ScreenSpaceOverlay) return false;
        root.GetWorldCorners(previewCorners);
        return Mathf.Abs(previewCorners[0].x) < 1f && Mathf.Abs(previewCorners[0].y) < 1f
            && Mathf.Abs(previewCorners[2].x - Screen.width) < 1f && Mathf.Abs(previewCorners[2].y - Screen.height) < 1f;
    }

    /// <summary>The preview's field in a look with the glass's own vignette, as 游戏视觉's panel draws it under the held dots
    /// (PHONE_SCREEN_SPEC 2.1; FrontRoomsPhoneDots.hlsl FRPD_Vignette: 1 - vign x 0.5 x (dx^2 + dy^2), d = uv x 2 - 1, vign
    /// 0.07 in look A and 0.10 in B): one texel per dot at the dot's centre, sRGB, bilinear, so it reads the shader's curve
    /// to well under a level. PhoneDots then composes over the field it takes to be under it, as on the held glass. The
    /// preview is lit (Backlight 1), so no dim; made once a look, freed in Release.</summary>
    Texture2D PreviewField(bool lookB)
    {
        var tex = lookB ? previewFieldB : previewFieldA;
        if (tex != null) return tex;
        int w = FrontRoomsPhoneCanvas.W, h = FrontRoomsPhoneCanvas.H;
        var f = lookB ? FieldB : FieldA;
        var vign = lookB ? .10f : .07f;
        var px = new Color32[w * h];
        for (var y = 0; y < h; y++)
        {
            var dy = (y + .5f) / h * 2f - 1f;
            for (var x = 0; x < w; x++)
            {
                var dx = (x + .5f) / w * 2f - 1f;
                var v = 1f - vign * .5f * (dx * dx + dy * dy);
                px[y * w + x] = new Color32((byte)Mathf.RoundToInt(f.r * v), (byte)Mathf.RoundToInt(f.g * v), (byte)Mathf.RoundToInt(f.b * v), 255);
            }
        }
        tex = new Texture2D(w, h, TextureFormat.RGBA32, false, false)
        {
            name = lookB ? "Phone preview field (look B)" : "Phone preview field (look A)",
            filterMode = FilterMode.Bilinear,
            wrapMode = TextureWrapMode.Clamp,
            hideFlags = HideFlags.HideAndDontSave,
        };
        tex.SetPixels32(px);
        tex.Apply(false, true);
        if (lookB) previewFieldB = tex;
        else previewFieldA = tex;
        return tex;
    }

    // =================================================================== PHONE TEXT SIZE's steps (设置菜单, IA section 8)

    static readonly int[] TextPercents = { 100, 125, 150, 175, 200 };
    const float TextStepGrowth = 1.02f;
    /// <summary>D21: a step doubles its type when its P_text is over this times P_fit (the steps' own 2 %).</summary>
    const float DoubleTypePast = TextStepGrowth;

    /// <summary>The PHONE TEXT SIZE steps that draw differently on this screen (decision 12): a step counts when its type's
    /// size E = T x P is at least 2 % above the last step that counted. The single-type steps run up to the fit; past it the
    /// glass stops growing and the type doubles (D21, option C), so DoubleTypeStep, where there is one, is the last listed
    /// and 设置菜单's row ends there (LARGE). Its pixels, safe area and language (a desktop's CJK screen starts at P 2 where
    /// it fits: N21), desktop or handheld; static: it works on the title screen. A new array a call (a settings page asks
    /// it, not a frame).</summary>
    public static int[] TextSteps()
    {
        Vector2 view;
        Rect safe;
        bool cjk;
        StepScreen(out view, out safe, out cjk);
        var steps = new List<int>(TextPercents.Length);
        var last = -1f;
        for (var i = 0; i < TextPercents.Length; i++)
        {
            var mm = Measure(view, safe, TextPercents[i], cjk);
            var e = mm.T * mm.P;
            if (last > 0f && e < last * TextStepGrowth) continue;
            steps.Add(TextPercents[i]);
            last = e;
        }
        return steps.ToArray();
    }

    /// <summary>The PHONE TEXT SIZE step from which the type doubles (T = 2) on this screen: the first of 125-200 % that asks
    /// for over 2 % more than the fit (Measure), or 0 where none does (a desktop held wide). Every step from it on draws the
    /// same, so TextSteps lists it last. Static and measured on each call, as TextSteps.</summary>
    public static int DoubleTypeStep
    {
        get
        {
            Vector2 view;
            Rect safe;
            bool cjk;
            StepScreen(out view, out safe, out cjk);
            for (var i = 0; i < TextPercents.Length; i++)
                if (Measure(view, safe, TextPercents[i], cjk).T == 2) return TextPercents[i];
            return 0;
        }
    }

    /// <summary>What TextSteps and DoubleTypeStep measure: the view, its safe area (the whole view on a desktop) and whether
    /// the language is CJK.</summary>
    static void StepScreen(out Vector2 view, out Rect safe, out bool cjk)
    {
        view = new Vector2(Mathf.Max(1, Screen.width), Mathf.Max(1, Screen.height));
        safe = FrontRoomsHandheld.Active ? HandheldSafe() : new Rect(0f, 0f, view.x, view.y);
        cjk = FrontRoomsPhoneCanvas.IsCjk(LanguageCode());
    }

    /// <summary>PHONE SIZE is gone: the grid fixes the phone's size and PHONE TEXT SIZE scales its dot (decision 2). No step
    /// grows the phone, so this is 80, the first stop: by CONTRACT section 4 and IA section 8.2 a row bound to it greys (IA
    /// section 8.7 drops the row with the grid). Kept so a binding still compiles.</summary>
    public static int LargestSizePercent => 80;

    /// <summary>LargestSizePercent at a given PHONE TEXT SIZE: 80, the first stop (PHONE SIZE is gone).</summary>
    public static int LargestSizePercentFor(int textPercent) => 80;

    // =================================================================== the cradle (decision 7; spec 6.7, E67-E73)

    // The held phone's strip, shared by the docked phone's (the two never show at once): the view composes it while the
    // phone is shown in hand, the cradle's update while it is docked.
    static FrontRoomsPhoneStrip heldStrip;
    static FrontRoomsPhoneCanvas dockedCanvas;
    static Texture2D dockedScreen;
    static int dockedKey = -1;

    static FrontRoomsPhoneStrip HeldStrip()
    {
        if (heldStrip == null) heldStrip = new FrontRoomsPhoneStrip();
        return heldStrip;
    }

    /// <summary>The held strip as the glass in hand shows it now (no battery while dead, no bars while RECHARGE shows; the
    /// held date). DrawFrame and Begin's warm both compose through it, so the warm's arguments are the first frame's.</summary>
    FrontRoomsPhoneStrip ComposeHeldStrip(bool dead) => ComposeHeldStrip(dead, true);

    /// <summary>A78: the held strip, with nothing lit when <paramref name="lit"/> is false (FrontRoomsPhoneStrip's off state: no
    /// battery, no bars, no date, no legend, its ghosts only): the content rule while the rules say away and the phone moves in
    /// hand on the aside axis or a thumb drives it (GESTURE_SPEC 5.4: the battery and the date on a blank screen were the last
    /// things to read).</summary>
    FrontRoomsPhoneStrip ComposeHeldStrip(bool dead, bool lit)
    {
        var strip = HeldStrip();
        strip.Compose(LanguageCode(), !dead, FrontRoomsPhone.RechargeShown ? 0 : FrontRoomsPhone.Segments, Date8(), lit);
        return strip;
    }

    // Both textures are HideAndDontSave (FrontRoomsPhoneStrip asks its owner to Release it): they go when the application
    // quits, which the editor raises as play stops, so an editor that reloads its domain on play keeps no earlier
    // session's textures. A run's end keeps them (the cradle reads them).
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookStaticRelease()
    {
        Application.quitting -= ReleaseStatics;
        Application.quitting += ReleaseStatics;
    }

    static void ReleaseStatics()
    {
        // Freed now, not queued: Application.isPlaying is still true here, so a Destroy would wait for a frame that leaving
        // play mode may not run, and nothing unloads HideAndDontSave objects for us (DestroyImmediate clears them).
        if (heldStrip != null) heldStrip.Release(true);
        heldStrip = null;
        if (dockedScreen != null) DestroyImmediate(dockedScreen);
        dockedScreen = null;
        dockedKey = -1;
        dotsShader = null;   // looked up again in the next play (WarmStatics or the first Build)
    }

    /// <summary>The annunciator strip, RG (R lit, G ghost), 1728 x 144 (12 px a dot), for 游戏视觉's cradle: kept current while
    /// the phone is docked (the stored segments, 8 when full; today's date; the printed NO SVC). Null until first composed.
    /// A78: also their held panel's while the phone moves on the aside axis (with RaisedScreen), composed every such frame, with
    /// nothing lit while the rules say away (GESTURE_SPEC 5.5); γ: and while their body hands over in hand (RaisedScreen's
    /// BodyHandsOver), lit there as the layer's own strip is unless a thumb drives Lift (check F1, 12-05). The cradle composes
    /// its own; the two never show at once.</summary>
    [UnityEngine.Scripting.Preserve]
    public static Texture StripTexture => heldStrip != null ? heldStrip.Texture : null;

    /// <summary>The docked phone's screen for the handset in the cradle (游戏视觉's panel shades it with the strip): the
    /// reference's screen_docked as a mask, R8 144 x 192 dots (density 1 in every language: no words in it; N47), Unity's
    /// orientation, readable. The battery drawn large: the whole segments stored solid (0-7), the next one, the strip's
    /// part-lit one, rising from its bottom in four steps of 0.4 s while charging, or a steady outline with REDUCE SCREEN
    /// EFFECTS or REDUCE FLASHING (MotionOff; N10); all eight solid only when full. One texture for the session, uploaded
    /// only when it changes; FrontRoomsPhoneHost updates it while the phone is docked.</summary>
    [UnityEngine.Scripting.Preserve]
    public static Texture2D DockedScreen
    {
        get
        {
            UpdateDockedScreen();
            return dockedScreen;
        }
    }

    internal static void UpdateDockedScreen()
    {
        if (dockedScreen == null)
        {
            dockedScreen = FrontRoomsPhoneCanvas.NewMaskTexture(1, "Phone docked screen");
            dockedKey = -1;
        }
        var stored = FrontRoomsPhone.Segments;
        var full = FrontRoomsPhone.Charge01 >= 1f;
        var steady = FrontRoomsPhoneSettings.MotionOff;
        if (FrontRoomsPhone.Docked) HeldStrip().Compose(LanguageCode(), true, full ? FrontRoomsPhone.SegmentCount : stored, Today8());
        // The big battery's solid bars are the whole segments stored (spec 6.7, and 游戏视觉's own drawing counts them so):
        // 0-7 until full, 8 at full. The strip's count rounds a part-filled segment up, so the bar that rises here is the
        // strip's part-lit one, and all eight stand solid and still only at full (教程设计 12-04 08:52: with the rounded
        // count a phone from 87.5 % on, the last 30 s of the top-up, looked full).
        var solid = full
            ? FrontRoomsPhone.SegmentCount
            : Mathf.Clamp(Mathf.FloorToInt(FrontRoomsPhone.Charge01 * FrontRoomsPhone.SegmentCount + .0001f), 0, FrontRoomsPhone.SegmentCount - 1);
        // The rising bar's step (game time, as the charge: it stands while the world does), only while one rises.
        var rising = !full && !steady && solid < FrontRoomsPhone.SegmentCount;
        var phase = rising ? (Mathf.FloorToInt(Time.time / .4f) & 3) : 0;
        var key = solid | (phase << 4) | ((steady ? 1 : 0) << 6) | ((full ? 1 : 0) << 7);
        if (key == dockedKey) return;
        dockedKey = key;
        if (dockedCanvas == null) dockedCanvas = new FrontRoomsPhoneCanvas();
        // single type: the cradle's screen has no words (N47) and is not the held glass, so PHONE TEXT SIZE never reaches it
        dockedCanvas.Reset(1, "en", 1);
        FrontRoomsPhoneScreens.Docked(dockedCanvas, solid, phase, full, steady);
        dockedCanvas.Finish();
        dockedCanvas.Upload(dockedScreen);
    }
}
