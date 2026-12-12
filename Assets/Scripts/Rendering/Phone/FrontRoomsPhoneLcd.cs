using System;
using System.Globalization;
using UnityEngine;
using UnityEngine.Experimental.Rendering;

/// <summary>
/// The phone's screen (Frontrooms3D/Documentation/system_design/player_phone.md, sections 1 and 5; the game-visual
/// line's): drives FrontRooms/PhoneLCD on the kit's Prop_PhoneLCD slot, for the phone in hand (FrontRoomsPhoneBody) and
/// for the phone in its cradle (FrontRoomsPhoneCharger). The look is the information-design line's spec
/// (Frontrooms3D/Documentation/research/info_type/PHONE_SCREEN_SPEC.md: looks A and B in 2.1, the grid in 3, the states
/// and timings in 8). It shows what it is given and keeps no state of its own about the battery or the room: the body
/// passes the interaction line's core state (CONTRACT.md) through SetPower, Wake, Warn and SetLook. Nothing here senses
/// or varies with the Relay (rule 11).
/// - Backlight (spec 8): Wake (the core's RaiseStarted) ramps it 0 to 50 % at 0.08 s and to 100 % at 0.15 s, one rise
///   in both modes; a wake called while the light is going out turns it back from where it stands, on the same curve.
///   Off (A79 and Red's 12-04 23:43 "先关上再收起来（屏幕熄灭，整个手机再缩回去）": the screen goes dark before the phone is
///   put away) takes the light from where it stands to 0 in 0.10 s, as (1 - k)^2 (it starts at once and lands softly, about
///   even to the eye), and holds it at 0 until the next wake; ForceDark holds it at 0 at once (the phone not drawn, so each
///   appearance starts dark and wakes by the body's rule). Warn (the core's LowWarning): 35 % for two frames and 33 ms at the least (unscaled time, so a fast
///   frame rate never shortens it), then back; steady (WarningSteady): 0.3 s down to 60 %, 0.6 s held, 0.3 s back.
///   Power.Low changes nothing on the panel (LOW BATTERY is content). Power.Dead: nothing driven, no backlight at once;
///   the window shows the unlit panel in the room's light.
/// - Look (spec 2.2): SetLook, 0 A .. 1 B; the body applies the swap rules.
/// - Content: ShowField (the held phone under the interaction line's layer, which draws the dots at native resolution
///   through FrontRooms/PhoneDots; with tint, the panel adds the matrix's off-dot tint itself, for a view that does not
///   draw through PhoneDots, whose look-A copy of its mask, clear but for its ink, then lies over the panel) or SetContent
///   (a mask, 0 off .. 1 on, one texel per dot, Unity's orientation, mipmapped
///   for distance, and the strip's lit and ghost): the docked phone and lookdev. No content in mask mode shows a neutral
///   test pattern (a frame, steps, a checker, a circle, a diagonal; no words: the screen's graphics are the
///   information-design line's). ShowRaised (A78, 20_design D15): the held phone while its glass turns away and the
///   view's layer is hidden, the whole screen from the view's raised screen (a <see cref="MaskCopy"/> of it) and the
///   strip, shaded as the layer shades them (FrontRooms/PhoneLCD mode 3), so the hand-over to the layer at the raise's
///   end shows the same picture.
/// - The panel's response (PHONE_SCREEN_SPEC.md 2.4; Red 2026-12-09 16:37:17 in 平面视觉's chat, "选择这个", with the STN
///   side of phone_boot_panel_response.mp4, and 16:43:35 "整个手机屏幕": every screen the LCD shows, the boot and the held
///   view included): each frame every dot's shown ink moves toward the content's ink, a = 1 - exp(-dt / tau) of the way,
///   tau 46.7 ms for a dot that inks and 84.0 ms for one that clears (0.30 and 0.18 a 60 Hz frame), on unscaled time, never
///   past its target (<see cref="Response"/>). The content's codes are ink first: any texel that is not 0 is a dot to ink
///   (the view's mask holds 1 or 2). The panel keeps one picture of it, a float texture at the mask's size, and both
///   readers take the shown ink as it stands: this panel (SetContent's and ShowRaised's mask) and the interaction line's
///   layer through <see cref="HeldScreen"/> (FrontRooms/PhoneDots). It acts on the ink under the look's colours, so the
///   A/B swap stays one frame; the backlight and every timer are untouched. The strip's lit segments ease at the same
///   rates (the whole glass, spec 2.4's strip criteria; <see cref="StripResponse"/>), settle only: a strip that changed
///   is stepped each frame until it lands (about 0.65 s), then the strip itself is bound again, so nothing runs at rest;
///   its ghosts never ease. The layer takes it through <see cref="HeldStrip"/>, the raised panel and the dock through
///   ShowRaised and SetContent, the held ones from one picture. REDUCE SCREEN EFFECTS turns both off (spec 9): the mask
///   and the strip themselves are bound, every dot and segment switching in one frame, today's pixels exactly; REDUCE
///   FLASHING alone keeps them.
/// - ReduceEffects (REDUCE SCREEN EFFECTS, FrontRoomsPhoneSettings.EffectsOff): no glare while the screen is lit (the
///   window's reflection and the front polarizer's sheen of the room's lamps), so it reads as the spec's colours alone;
///   and no panel response.
/// - Driven: the panel's own material is marked driven (_Driven 1) as it is made, before the first draw, so everything above
///   shows as before. A handset no screen drives keeps the kit's shared Prop_PhoneLCD, whose _Driven is the shader's 0: its
///   backlight is off, the glass showing the look's unlit colour and the room's glare, as the held glass before a wake (the
///   last guard's phone on the guard's desk until the take: 平面视觉's finding of 2026-12-09, its glass lit a flat
///   cyan-green in every capture; 教程设计's RT3, the handset reads by its silhouette and its glass is dark until the take).
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsPhoneLcd : MonoBehaviour
{
    public enum Power { On, Low, Dead }
    public enum Content { Field = 0, FieldAndTint = 1, Mask = 2, Raised = 3 }

    public const string LcdSlot = "Prop_PhoneLCD";
    public const string ShaderName = "FrontRooms/PhoneLCD";

    /// <summary>Spec 8: the wake's two steps (seconds, backlight).</summary>
    public const float WakeHalfSeconds = .08f, WakeFullSeconds = .15f;
    /// <summary>A79: a lower's screen goes dark in this long (the interaction line's FrontRoomsPhone.ScreenOffSeconds,
    /// 系统设计's ruling of 12-04: dark at the press over 0.10 s, then the move).</summary>
    public const float OffSeconds = .10f;
    /// <summary>Spec 8: the low warning's flicker holds at least this long (and at least two frames), unscaled.</summary>
    public const float FlickerSeconds = 1f / 30f;

    public Vector2Int Dots { get; private set; } = new Vector2Int(144, 192);
    public Power State { get; private set; } = Power.On;
    public Content Mode { get; private set; } = Content.Mask;
    /// <summary>The backlight on the panel this frame (0..1; the wake and the warning included, 0 dead).</summary>
    public float ShownBacklight { get; private set; } = 1f;
    /// <summary>A wake (<see cref="Wake"/>) is still ramping the backlight.</summary>
    public bool Waking => wakeTime >= 0f;
    /// <summary>The light is going out (<see cref="Off"/>) or out, until the next wake.</summary>
    public bool Darkened => offTime >= 0f || dark;
    /// <summary>The look shown (0 A .. 1 B).</summary>
    public float Look { get; private set; }
    /// <summary>REDUCE SCREEN EFFECTS (the settings line's switch, through the body).</summary>
    public bool ReduceEffects;
    /// <summary>The panel's material instance (lookdev reads and tunes it).</summary>
    public Material Material => material;

    Renderer lcdRenderer;
    Material material;
    Texture content, strip;
    Texture2D placeholder;
    // the panel's response (spec 2.4): this panel's shown ink, and its eased strip, each made at its first use
    Response response;
    StripResponse stripResponse;
    float wakeTime = -1f, warnTime = -1f, warnAt = -10f, offTime = -1f, offFrom = 1f, level = 1f;
    int warnFrames = -1;
    bool dark;

    static readonly int ContentId = Shader.PropertyToID("_ContentTex");
    static readonly int StripId = Shader.PropertyToID("_StripTex");
    static readonly int ModeId = Shader.PropertyToID("_ContentMode");
    static readonly int DotsId = Shader.PropertyToID("_Dots");
    static readonly int ActiveRectId = Shader.PropertyToID("_ActiveRect");
    static readonly int WindowId = Shader.PropertyToID("_WindowMM");
    static readonly int BacklightId = Shader.PropertyToID("_Backlight");
    static readonly int LookId = Shader.PropertyToID("_Look");
    static readonly int DeadId = Shader.PropertyToID("_Dead");
    static readonly int DrivenId = Shader.PropertyToID("_Driven");
    static readonly int ReduceId = Shader.PropertyToID("_Reduce");
    static readonly int RaisedTurnId = Shader.PropertyToID("_RaisedTurn");
    static readonly int RaisedWeightId = Shader.PropertyToID("_RaisedWeight");

    /// <summary>
    /// Finds the kit's Prop_PhoneLCD slot under <paramref name="phone"/>, gives it its own material and sizes the panel
    /// from the kit's anchors: "lcd" (the active area's centre on the panel), "lcd_active_tr" (its top-right corner),
    /// "lcd_window_tr" (the window opening's top-right corner, on the face: its depth over the panel is the recess).
    /// </summary>
    public static FrontRoomsPhoneLcd Attach(GameObject phone, FrontRoomsKitLibrary.Info info)
    {
        if (phone == null) return null;
        var screen = phone.GetComponent<FrontRoomsPhoneLcd>();
        if (screen == null) screen = phone.AddComponent<FrontRoomsPhoneLcd>();
        screen.Bind(info);
        return screen;
    }

    void Bind(FrontRoomsKitLibrary.Info info)
    {
        foreach (var r in GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            for (var i = 0; i < mats.Length; i++)
            {
                if (mats[i] == null || !mats[i].name.StartsWith(LcdSlot)) continue;
                if (material == null)
                {
                    var source = mats[i].shader != null && mats[i].shader.name == ShaderName ? mats[i] : null;
                    if (source != null) material = new Material(source);
                    else
                    {
                        var shader = Shader.Find(ShaderName);
                        if (shader == null) return;
                        material = new Material(shader);
                    }
                    material.name = LcdSlot + " (screen)";
                    // this panel is driven from here on (the shader's _Driven; the shared material's 0 keeps an undriven
                    // handset's backlight off): set before the material reaches a renderer, so no frame draws it undriven
                    material.SetFloat(DrivenId, 1f);
                }
                mats[i] = material;
                r.sharedMaterials = mats;
                lcdRenderer = r;
            }
        }
        if (material == null) return;

        // the panel's size from the kit (metres); defaults: the REC handset (144 x 192 dots on 42 x 56 mm in a 46 x 60 mm
        // window)
        var active = new Vector2(.042f, .056f);
        var window = new Vector2(.046f, .060f);
        var recess = .0014f;
        if (info != null && info.TryAnchor("lcd", out var c))
        {
            if (info.TryAnchor("lcd_active_tr", out var a)) active = new Vector2(Mathf.Abs(a.x - c.x) * 2f, Mathf.Abs(a.y - c.y) * 2f);
            if (info.TryAnchor("lcd_window_tr", out var w))
            {
                window = new Vector2(Mathf.Abs(w.x - c.x) * 2f, Mathf.Abs(w.y - c.y) * 2f);
                recess = Mathf.Max(.0003f, Mathf.Abs(w.z - c.z));
            }
        }
        var dots = Dots;
        if (info != null && info.tags != null)
            foreach (var tag in info.tags) TryParseDots(tag, ref dots);
        Configure(dots, active, window, recess);
        SetContent(null);
        Push();
    }

    /// <summary>The kit's dot count, from its tag lcd_dots_WxH (Tools/Blender phone kits, _phone_common.lcd_block).</summary>
    static void TryParseDots(string tag, ref Vector2Int dots)
    {
        const string Prefix = "lcd_dots_";
        if (string.IsNullOrEmpty(tag) || !tag.StartsWith(Prefix, StringComparison.Ordinal)) return;
        var parts = tag.Substring(Prefix.Length).Split('x');
        int w, h;
        if (parts.Length == 2 && int.TryParse(parts[0], NumberStyles.Integer, CultureInfo.InvariantCulture, out w)
            && int.TryParse(parts[1], NumberStyles.Integer, CultureInfo.InvariantCulture, out h) && w >= 8 && h >= 8)
            dots = new Vector2Int(w, h);
    }

    /// <summary>The panel's dots and sizes (metres): the active area, the window opening, the recess under the face.</summary>
    public void Configure(Vector2Int dots, Vector2 activeSize, Vector2 windowSize, float recess)
    {
        if (material == null) return;
        Dots = new Vector2Int(Mathf.Max(8, dots.x), Mathf.Max(8, dots.y));
        material.SetVector(DotsId, new Vector4(Dots.x, Dots.y, 1f / Dots.x, 1f / Dots.y));
        var ax = Mathf.Clamp01(activeSize.x / Mathf.Max(windowSize.x, 1e-4f));
        var ay = Mathf.Clamp01(activeSize.y / Mathf.Max(windowSize.y, 1e-4f));
        material.SetVector(ActiveRectId, new Vector4(.5f - ax * .5f, .5f - ay * .5f, .5f + ax * .5f, .5f + ay * .5f));
        material.SetVector(WindowId, new Vector4(windowSize.x * 1000f, windowSize.y * 1000f, recess * 1000f, 0f));
        if (placeholder != null && (placeholder.width != Dots.x || placeholder.height != Dots.y))
        {
            Destroy(placeholder);
            placeholder = null;
        }
        if (Mode == Content.Mask) BindMaskNow();
    }

    /// <summary>The held phone under the interaction line's layer: the field (with <paramref name="tint"/>, the
    /// matrix's off-dot tint too).</summary>
    public void ShowField(bool tint)
    {
        Mode = tint ? Content.FieldAndTint : Content.Field;
        if (material == null) return;
        material.SetFloat(ModeId, (float)Mode);
    }

    /// <summary>The whole screen from a mask (0 off, any other value on, one texel per dot, Unity's orientation; null = the
    /// test pattern) and the strip's lit (R) and ghost (G), or none. Through the panel's response (both stepped in Tick: the
    /// mask every frame, the strip while a change of it settles).</summary>
    public void SetContent(Texture mask, Texture stripTexture = null)
    {
        content = mask;
        strip = stripTexture;
        Mode = Content.Mask;
        if (material == null) return;
        material.SetFloat(ModeId, (float)Mode);
        BindMaskNow();
        BindStripNow();
    }

    /// <summary>
    /// The held phone while its glass turns away (A78, FrontRoomsPhoneBody; 20_design D15): the whole screen from
    /// <paramref name="mask"/> (the panel's copy of the view's raised screen: 0 off, else on, one texel per dot or half-dot,
    /// Unity's orientation, mipmapped) and <paramref name="stripTexture"/> (R lit, G ghost; none = black), shaded as the
    /// layer shades them (FrontRooms/PhoneLCD mode 3: the layer's dot gap, grain, strip filter and glare).
    /// <paramref name="turned"/>, 0 square to the view .. 1 turned, blends the gap's steps (the layer's, right at
    /// registration) into the smooth rule a turned glass needs. <paramref name="weight"/>, 0 .. 1: the panel's own dots
    /// against the bare field, for the hand-over with the layer while the held phone sways (the layer draws at 1 -
    /// weight; three frames each way, FrontRoomsPhoneBody.RegisteredWeight); 1 while the glass turns aside (the layer is
    /// hidden). Material values only: nothing is allocated. ShowField goes back to the field. The mask goes through the
    /// panel's response, the same picture the layer shades (<see cref="HeldScreen"/>): one step a frame, by whichever of the
    /// two draws first; so does the strip, the same eased strip the layer shades (<see cref="HeldStrip"/>).
    /// </summary>
    public void ShowRaised(Texture mask, Texture stripTexture, float turned, float weight = 1f)
    {
        Mode = Content.Raised;
        if (material == null) return;
        material.SetFloat(ModeId, (float)Mode);
        SetContentTex(Shown(mask != null ? mask : Source()));
        SetStripTex(stripTexture != null ? ShownStrip(stripTexture) : Texture2D.blackTexture);
        material.SetFloat(RaisedTurnId, Mathf.Clamp01(turned));
        material.SetFloat(RaisedWeightId, Mathf.Clamp01(weight));
    }

    /// <summary>The battery's state as the screen shows it. Power from dead: the undriven panel was clear, so its response
    /// starts the first driven frame from no ink, and the strip's from no lit (its ghosts as they are).</summary>
    public void SetPower(Power power)
    {
        if (power == State) return;
        var fromDead = State == Power.Dead;
        State = power;
        if (power == Power.Dead) { warnTime = -1f; warnFrames = -1; wakeTime = -1f; offTime = -1f; }
        else if (fromDead)
        {
            if (response != null) response.Reset(true);
            if (stripResponse != null) stripResponse.Reset(true);
        }
    }

    /// <summary>The raise's wake (the core's RaiseStarted): the backlight from 0, 50 % at 0.08 s, 100 % at 0.15 s. Called
    /// while the light goes out (<see cref="Off"/>), it turns back from where it stands, on the same curve.</summary>
    public void Wake()
    {
        if (State == Power.Dead) return;
        wakeTime = offTime >= 0f ? WakeTimeAt(level) : 0f;
        offTime = -1f;
        dark = false;
    }

    /// <summary>A79: the light from where it stands to 0 in <see cref="OffSeconds"/>, held there until the next wake; once
    /// per leave (a second call while it goes out or is out does nothing).</summary>
    public void Off()
    {
        if (State == Power.Dead || offTime >= 0f || dark) return;
        offFrom = level;
        offTime = 0f;
        wakeTime = -1f;
    }

    /// <summary>The light at 0 at once and held (the phone not drawn): every appearance starts dark.</summary>
    public void ForceDark()
    {
        offTime = -1f;
        wakeTime = -1f;
        dark = true;
        level = 0f;
    }

    /// <summary>The low-charge warning (the core's LowWarning): 35 % for two frames and 33 ms at the least, or with
    /// <paramref name="steady"/> (WarningSteady) one smooth dim.</summary>
    public void Warn(bool steady)
    {
        if (State == Power.Dead) return;
        if (steady) { warnTime = 0f; warnFrames = -1; }
        else { warnFrames = 0; warnTime = -1f; }
    }

    /// <summary>The look: 0 A (lit room) .. 1 B (dark room); between only during a REDUCE SCREEN EFFECTS crossfade.</summary>
    public void SetLook(float mix)
    {
        Look = Mathf.Clamp01(mix);
        if (material != null) material.SetFloat(LookId, Look);
    }

    Texture Source()
    {
        if (content != null) return content;
        if (placeholder == null) placeholder = MakePlaceholder(Dots.x, Dots.y);
        return placeholder;
    }

    /// <summary>
    /// The held phone's screen as the interaction line's layer draws it (FrontRoomsPhoneView, through FrontRooms/PhoneDots;
    /// PHONE_SCREEN_SPEC.md 2.4): its dot mask through the held panel's response, so the layer and the panel (ShowRaised,
    /// mode 3) show one picture, stepped once a frame by whichever draws first. Returns the texture to bind as the layer's
    /// _MainTex: the response's shown ink (float, the mask's size: R the ink as it stands, G 1, which tells PhoneDots
    /// to take R as a fraction), or <paramref name="mask"/> itself wherever the response is off: <paramref name="effectsOff"/>
    /// (REDUCE SCREEN EFFECTS, FrontRoomsPhoneSettings.EffectsOff), no phone body framing the glass with the core (the
    /// placeholder, the settings preview, lookdev), Response.PanelResponse false, no float target it can filter. Call it once a
    /// frame while the layer draws, with the mask it would bind (blank or not); the texture it returns keeps its identity
    /// from frame to frame. Nothing is allocated once the response's textures are made (at its first call, and again only
    /// when the mask's size changes).
    /// </summary>
    public static Texture HeldScreen(Texture mask, bool effectsOff)
    {
        if (mask == null || effectsOff || !FrontRoomsPhoneBody.CoreDriven) return mask;
        var body = FrontRoomsPhoneBody.Current;
        var lcd = body != null ? body.Lcd : null;
        return lcd != null ? lcd.Shown(mask) : mask;
    }

    /// <summary>
    /// The held phone's strip as the interaction line's layer draws it (FrontRoomsPhoneView.Bind's _StripTex, through
    /// FrontRooms/PhoneDots; PHONE_SCREEN_SPEC.md 2.4, the whole glass): while a change of <paramref name="strip"/> settles,
    /// the held panel's eased strip (float, the strip's size and eleven mips: R the lit as it stands, G the ghost as
    /// composed), the same picture the raised panel shows (ShowRaised), stepped once a frame by whichever draws first; at
    /// rest, and wherever the response is off (<paramref name="effectsOff"/>, REDUCE SCREEN EFFECTS; no body framing the glass
    /// with the core; Response.PanelResponse false; a device with no float target it can filter), the strip itself.
    /// Call it once a frame while the layer draws, with the strip it would bind; bind what it returns the way the strip is
    /// bound (it changes identity twice a settle: the eased strip at a change, the strip again once it has landed). Nothing
    /// is allocated per frame; at rest it reads the strip's update count and runs nothing.
    /// </summary>
    public static Texture HeldStrip(Texture strip, bool effectsOff)
    {
        if (strip == null || effectsOff || !FrontRoomsPhoneBody.CoreDriven) return strip;
        var body = FrontRoomsPhoneBody.Current;
        var lcd = body != null ? body.Lcd : null;
        return lcd != null ? lcd.ShownStrip(strip) : strip;
    }

    // What this panel shows of source this frame: the response's shown ink, stepped at most once a frame on the response's
    // clock, or source itself where the response is off (today's picture, exactly).
    Texture Shown(Texture source)
    {
        if (source == null || !Response.Active(ReduceEffects)) return source;
        if (response == null) response = new Response("FR Phone screen");
        return response.StepFrame(source, Response.FrameStep());
    }

    // What this panel shows of the strip this frame: its eased strip while a change settles (stepped at most once a frame on
    // the response's clock), else the strip itself (at rest, the response off). Dead: the strip itself, not stepped (the
    // dead panel and layer draw no strip, at once; the frames without a step make the next one a hard cut, and power from
    // dead starts it from no lit).
    Texture ShownStrip(Texture source)
    {
        if (source == null || State == Power.Dead || !StripResponse.Active(ReduceEffects)) return source;
        if (stripResponse == null) stripResponse = new StripResponse("FR Phone strip");
        return stripResponse.StepFrame(source, Response.FrameStep());
    }

    // Mask mode outside Tick (SetContent, Configure): the picture shown so far while the response has one of the content's
    // size (Tick steps it toward the new content before the frame draws), else the content itself.
    void BindMaskNow()
    {
        var source = Source();
        var kept = response != null && Response.Active(ReduceEffects) ? response.ShownFor(source) : null;
        SetContentTex(kept != null ? kept : source);
    }

    // Mask mode outside Tick (SetContent): the strip shown so far while a change of it settles or waits for Tick's step (the
    // eased strip), else the strip itself; black for none.
    void BindStripNow()
    {
        var kept = strip != null && stripResponse != null && StripResponse.Active(ReduceEffects) ? stripResponse.ShownFor(strip) : null;
        SetStripTex(kept != null ? kept : strip != null ? strip : Texture2D.blackTexture);
    }

    // _ContentTex, set only when it changes (a stepped response keeps one texture).
    void SetContentTex(Texture tex)
    {
        if (material == null || material.GetTexture(ContentId) == tex) return;
        material.SetTexture(ContentId, tex);
    }

    // _StripTex, set only when it changes (an eased strip keeps one texture while it settles).
    void SetStripTex(Texture tex)
    {
        if (material == null || material.GetTexture(StripId) == tex) return;
        material.SetTexture(StripId, tex);
    }

    /// <summary>Called each frame by the presenter (or the charger).</summary>
    public void Tick(float dt, bool visible)
    {
        if (material == null) return;
        var dead = State == Power.Dead;
        var light = 1f;
        if (offTime >= 0f)
        {
            var k = Mathf.Clamp01(offTime / OffSeconds);
            light = offFrom * (1f - k) * (1f - k);
            offTime += dt;
            if (k >= 1f) { offTime = -1f; dark = true; light = 0f; }
        }
        else if (dark) light = 0f;
        else if (wakeTime >= 0f)
        {
            light = WakeCurve(wakeTime);
            wakeTime += dt;
            if (wakeTime > WakeFullSeconds) wakeTime = -1f;
        }
        // the light before the warning's dip, where an Off or a turned-back wake starts from
        level = light;
        if (warnFrames >= 0)
        {
            // 35 % for two frames and 33 ms at the least from its first frame, then back (a single flash, far under
            // three a second): two frames alone are 17 ms at 120 fps and a few ms uncapped, too short to see
            if (warnFrames == 0) warnAt = Time.unscaledTime;
            if (warnFrames < 2 || Time.unscaledTime - warnAt < FlickerSeconds)
            {
                light *= .35f;
                warnFrames++;
            }
            else warnFrames = -1;
        }
        else if (warnTime >= 0f)
        {
            light *= SteadyCurve(warnTime);
            warnTime += dt;
            if (warnTime >= 1.2f) warnTime = -1f;
        }
        ShownBacklight = dead ? 0f : light;
        Push();
        // the panel's response on SetContent's mask (the docked phone, lookdev): once a frame while the panel is seen and
        // driven (a frame without a step is a hard cut for the next), and on its strip while a change settles (the dock's
        // strip is composed before any default-order Update: FrontRoomsPhoneHost, order -480). The held phone's (ShowRaised,
        // HeldScreen, HeldStrip) is stepped where its content is picked. Only with a mask of SetContent's own: the held
        // panel has none (it starts each run in Mask mode, content null, until its first PickScreen), and Source() would
        // then step the one response the layer shares toward the test pattern, which the first raise of a run showed for
        // ~0.3 s (12-10, found in the reception's raised plates).
        if (Mode == Content.Mask && content != null && visible && !dead)
        {
            SetContentTex(Shown(Source()));
            if (strip != null) SetStripTex(ShownStrip(strip));
        }
    }

    // Spec 8's wake: 0 to 50 % in 0.08 s, to 100 % at 0.15 s (straight segments: one rise).
    static float WakeCurve(float t)
    {
        if (t < WakeHalfSeconds) return Mathf.Lerp(0f, .5f, t / WakeHalfSeconds);
        return Mathf.Lerp(.5f, 1f, Mathf.Clamp01((t - WakeHalfSeconds) / (WakeFullSeconds - WakeHalfSeconds)));
    }

    // Where on the wake's curve a light already stands (its inverse), so a wake turned back from an Off goes on from there.
    static float WakeTimeAt(float light)
    {
        light = Mathf.Clamp01(light);
        if (light <= .5f) return light / .5f * WakeHalfSeconds;
        return WakeHalfSeconds + (light - .5f) / .5f * (WakeFullSeconds - WakeHalfSeconds);
    }

    // The steady warning: 0.3 s down to 60 %, held 0.6 s, 0.3 s back, eased.
    static float SteadyCurve(float t)
    {
        if (t < .3f) return Mathf.Lerp(1f, .6f, Smooth(t / .3f));
        if (t < .9f) return .6f;
        return Mathf.Lerp(.6f, 1f, Smooth(Mathf.Clamp01((t - .9f) / .3f)));
    }

    static float Smooth(float k) => k * k * (3f - 2f * k);

    void Push()
    {
        if (material == null) return;
        material.SetFloat(BacklightId, ShownBacklight);
        material.SetFloat(DeadId, State == Power.Dead ? 1f : 0f);
        material.SetFloat(LookId, Look);
        material.SetFloat(ReduceId, ReduceEffects ? 1f : 0f);
    }

    void OnDestroy()
    {
        if (response != null) response.Release();
        response = null;
        if (stripResponse != null) stripResponse.Release();
        stripResponse = null;
        if (placeholder != null) Destroy(placeholder);
        if (material != null) Destroy(material);
    }

    // Each play session starts with the response on and on the frame's own clock (a tool's switches do not outlive it).
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetResponseSwitches()
    {
        Response.PanelResponse = true;
        Response.StepOverride = -1f;
        Response.FrameOverride = -1;
    }

    /// <summary>The neutral test pattern: a frame, four grey steps, a checker, a circle and a diagonal. No words.</summary>
    public static Texture2D MakePlaceholder(int w, int h)
    {
        var px = new byte[w * h];
        void Set(int x, int y, float v)
        {
            if (x >= 0 && y >= 0 && x < w && y < h) px[y * w + x] = (byte)Mathf.RoundToInt(Mathf.Clamp01(v) * 255f);
        }
        for (var x = 1; x < w - 1; x++) { Set(x, 1, 1f); Set(x, h - 2, 1f); }
        for (var y = 1; y < h - 1; y++) { Set(1, y, 1f); Set(w - 2, y, 1f); }
        // a bar under the top edge, as a status line would sit (2 dots tall, dashed)
        for (var x = 4; x < w - 4; x++)
            if ((x / 4) % 2 == 0) { Set(x, h - 6, 1f); Set(x, h - 7, 1f); }
        // four grey steps, bottom left
        for (var s = 0; s < 4; s++)
            for (var x = 0; x < 10; x++)
                for (var y = 0; y < 8; y++) Set(5 + s * 11 + x, 5 + y, (s + 1) / 4f);
        // a checker of single dots, bottom right
        for (var x = 0; x < 24; x++)
            for (var y = 0; y < 16; y++)
                if (((x + y) & 1) == 0) Set(w - 29 + x, 5 + y, 1f);
        // a circle (stair-stepped, as a dot matrix draws it), upper middle
        var cx = w * .5f; var cy = h * .58f; var r = h * .25f;
        for (var a = 0; a < 720; a++)
        {
            var t = a * Mathf.PI / 360f;
            Set(Mathf.RoundToInt(cx + Mathf.Cos(t) * r), Mathf.RoundToInt(cy + Mathf.Sin(t) * r), 1f);
        }
        // a diagonal through it
        for (var i = 0; i < h - 24; i++) Set(Mathf.RoundToInt(cx - r + i * (2f * r / (h - 24))), 18 + i, 1f);
        var tex = new Texture2D(w, h, TextureFormat.R8, true, true)
        {
            name = "FR Phone test pattern",
            filterMode = FilterMode.Point,
            wrapMode = TextureWrapMode.Clamp,
        };
        tex.SetPixelData(px, 0);
        tex.Apply(true, true);
        return tex;
    }

    /// <summary>
    /// The panel's response (PHONE_SCREEN_SPEC.md 2.4, 6.8 and 8; 信息设计's model, W/info_type/phone/power_on.py respond(),
    /// its rates final at Red's pick of 2026-12-09 16:37): an STN panel takes about 200 ms, so each frame every dot's shown
    /// ink moves a = 1 - exp(-dt / tau) of the way to the content's ink, tau <see cref="InkSeconds"/> for a dot that inks
    /// and <see cref="ClearSeconds"/> for one that clears: 0.30 and 0.18 a frame at 60 Hz, 0.51 and 0.33 at 30 Hz, 0.16 and
    /// 0.09 at 120 Hz, one curve at every frame rate. It never passes its target.
    /// - The step: Hidden/FrontRooms/PhoneLCDResponse. Graphics.Blit(content, step texture, pass 0) with _FR_LCDPrev the
    ///   picture shown so far and _FR_LCDRate = (a inking, a clearing, <see cref="LandDistance"/>), then a copy back into
    ///   the shown texture (pass 1) and its mips made again, so the shown texture keeps one identity for its readers (a
    ///   RawImage's texture is set once, not every frame). Both at the content's size, point filtered.
    /// - Ink first: the target is 1 for any texel that is not 0 (the view's mask holds 1 or 2, the panel's copies 255), else 0.
    /// - Fractions kept: a float target, R the ink as it stands and G 1, which tells FrontRooms/PhoneLCD and
    ///   FrontRooms/PhoneDots to read R as it is where a mask's G is 0 (R8, Alpha8, black). RGFloat, else RGHalf, ARGBHalf
    ///   or ARGBFloat, the first the device renders to and filters linearly: the panel's far coverage samples it trilinear
    ///   and its mips are made again each step (RenderTexture.GenerateMips: Metal's blit encoder and GLES and WebGL 2's
    ///   glGenerateMipmap want a format both colour-renderable and filterable, Vulkan's linear blit a filterable one).
    ///   32-bit first since the clone run of 12-10: Apple's GPU (the clone's M3 Max, Metal) stores a half by truncation, so
    ///   every step drops up to a half's step and at 120 Hz, twice the steps, the curves ran up to 1.6/1023 under (inking
    ///   late, clearing early); a 32-bit store keeps the float maths' value, within 0.0002/1023 of the curve at 30-120 Hz,
    ///   for twice RGHalf's memory and traffic (0.5 MB a panel at 144 x 192 with the step target, 2 MB at 288 x 384). Per
    ///   Apple's Metal tables 32-bit floats filter on Apple9 GPUs and later (A17 Pro, A18, M3, M4; A14-A16 iPhones keep
    ///   RGHalf, whose store there is untested); WebGL 2 needs OES_texture_float_linear; half floats filter on Metal
    ///   always. At 8 bits a clearing dot would stick at 2/255, so a device with no float target it can filter (Metal and
    ///   D3D11 have them; WebGL 2 with EXT_color_buffer_float or _half_float) keeps the response off and the panel crisp, as
    ///   before. A dot lands on its target within LandDistance of it, or when its move toward ink would be under that (a
    ///   half float's own step near 1, where an inking dot on a 16-bit target would stop short; on a 32-bit one nothing
    ///   sticks and the rule lands it as before): a still screen is exactly its content again within about 0.4 s of inking
    ///   and 0.7 s of clearing, in every format.
    /// - Hard cuts (the content as it is, no trail): a response's first step (a phone made); a step after a frame that was
    ///   not stepped (the screen shown after it was hidden: the phone down, docked, set aside, under the pause sheet, the
    ///   response off); a step longer than <see cref="SnapSeconds"/> or of no finite length; <see cref="Reset"/>. Power
    ///   from dead (Reset(true)): the undriven panel was clear, so the first driven frame inks in from no ink. A look swap is
    ///   none: the ink carries through it and the look's colours change in one frame (spec 2.2).
    /// - The strip is stepped apart, and only while a change of it settles (<see cref="StripResponse"/>, the game-visual
    ///   lead's call of 12-09 on cost): its texture is a 1728 x 144 coverage composite with eleven mips that changes a few
    ///   times a minute, so stepping it every frame as this does the matrix would cost about nine times the matrix's.
    /// - Clock: unscaled (the reader's hold stops the world, not the glass); <see cref="StepOverride"/>, else
    ///   FrontRoomsPhoneBody.ClockStepOverride, for tools. Nothing is allocated per frame once the targets are made.
    /// </summary>
    public sealed class Response
    {
        public const string ShaderName = "Hidden/FrontRooms/PhoneLCDResponse";
        /// <summary>Spec 2.4's time constants, seconds: a dot that inks, a dot that clears.</summary>
        public const float InkSeconds = .0467f, ClearSeconds = .0840f;
        /// <summary>A step longer than this lands every dot at once (past it a clearing dot is within 0.3 % of its target,
        /// under a level in both looks).</summary>
        public const float SnapSeconds = .5f;
        /// <summary>A dot this close to its target lands on it, and so does an inking dot whose move would be under it
        /// (2^-11, about an eighth of a display level).</summary>
        public const float LandDistance = 1f / 2048f;

        /// <summary>Tools and harnesses (crisp against response): false binds every mask as it is, as REDUCE SCREEN
        /// EFFECTS does. On again at each play session's start.</summary>
        public static bool PanelResponse = true;
        /// <summary>Tools: the response's step, seconds a frame, in place of the frame's own; below 0 = none.</summary>
        public static float StepOverride = -1f;
        /// <summary>Tools (an edit-mode harness, where Time.frameCount stands still): the frame number the once-a-frame
        /// steps (StepFrame, the panel's and the strip's) go by, in place of Time.frameCount; below 0 = none.</summary>
        public static int FrameOverride = -1;

        static readonly int PrevId = Shader.PropertyToID("_FR_LCDPrev");
        static readonly int RateId = Shader.PropertyToID("_FR_LCDRate");
        static readonly RenderTextureFormat[] Formats =
        {
            RenderTextureFormat.RGFloat, RenderTextureFormat.RGHalf, RenderTextureFormat.ARGBHalf, RenderTextureFormat.ARGBFloat,
        };
        static Material stepMaterial;
        static bool looked, usable;
        static RenderTextureFormat format = RenderTextureFormat.RGHalf;

        readonly string label;
        RenderTexture shown, work;
        int steppedFrame = -10;
        bool snap = true, fromClear, failed;

        public Response(string label)
        {
            this.label = string.IsNullOrEmpty(label) ? "FR Phone screen" : label;
        }

        /// <summary>The picture shown so far (R ink, G 1; null before the first step).</summary>
        public RenderTexture Shown => shown;
        /// <summary>The shader is there and the device renders to, and filters, a float target.</summary>
        public static bool Supported => Setup();
        /// <summary>The target's format on this device (RGFloat where it renders to it and filters it, else RGHalf).</summary>
        public static RenderTextureFormat Format
        {
            get
            {
                Setup();
                return format;
            }
        }

        /// <summary>The response runs: PanelResponse, not REDUCE SCREEN EFFECTS, Supported.</summary>
        public static bool Active(bool effectsOff) => PanelResponse && !effectsOff && Setup();

        /// <summary>This frame's step, seconds: a tool's, else the unscaled frame step.</summary>
        public static float FrameStep()
        {
            if (StepOverride >= 0f) return StepOverride;
            if (FrontRoomsPhoneBody.ClockStepOverride >= 0f) return FrontRoomsPhoneBody.ClockStepOverride;
            return Time.unscaledDeltaTime;
        }

        // The frame the once-a-frame steps go by: a tool's, else Time.frameCount.
        internal static int Frame() => FrameOverride >= 0 ? FrameOverride : Time.frameCount;

        /// <summary>The share of the way a dot moves in a step of <paramref name="dt"/> seconds: x inking, y clearing
        /// (spec 2.4); 1 for a step past SnapSeconds or of no finite length, 0 for none.</summary>
        public static Vector2 Rates(float dt)
        {
            if (float.IsNaN(dt) || float.IsInfinity(dt) || dt > SnapSeconds) return Vector2.one;
            if (dt <= 0f) return Vector2.zero;
            return new Vector2(1f - Mathf.Exp(-dt / InkSeconds), 1f - Mathf.Exp(-dt / ClearSeconds));
        }

        /// <summary>The next step is a hard cut (the content as it is); with <paramref name="clear"/>, it starts from no ink
        /// instead (power from dead: the undriven panel was clear).</summary>
        public void Reset(bool clear = false)
        {
            snap = true;
            fromClear = clear;
        }

        /// <summary>The picture shown so far when it is <paramref name="source"/>'s size, else null.</summary>
        public RenderTexture ShownFor(Texture source)
        {
            if (shown == null || source == null || shown.width != source.width || shown.height != source.height) return null;
            return shown;
        }

        /// <summary>One step a frame: the first call in a frame steps <paramref name="source"/> by <paramref name="dt"/>,
        /// a later one in the same frame returns the same picture (the layer and the panel share it). A frame not stepped
        /// makes the next step a hard cut. Returns the shown texture, or <paramref name="source"/> where the response
        /// cannot run.</summary>
        public Texture StepFrame(Texture source, float dt)
        {
            var frame = Frame();
            if (frame == steppedFrame)
            {
                var same = ShownFor(source);
                return same != null ? (Texture)same : source;
            }
            if (frame != steppedFrame + 1) snap = true;
            steppedFrame = frame;
            return Step(source, dt);
        }

        /// <summary>One step of <paramref name="dt"/> seconds toward <paramref name="source"/>'s ink, whatever the frame
        /// (tools step several in one). Returns the shown texture, or <paramref name="source"/> where the response cannot
        /// run (no shader, no float target, a target that could not be made).</summary>
        public Texture Step(Texture source, float dt)
        {
            if (source == null || failed || !Setup()) return source;
            if (!Ensure(source.width, source.height)) return source;
            var a = snap && !fromClear ? Vector2.one : Rates(dt);
            var keep = RenderTexture.active;
            stepMaterial.SetTexture(PrevId, fromClear ? (Texture)Texture2D.blackTexture : shown);
            stepMaterial.SetVector(RateId, new Vector4(a.x, a.y, LandDistance, 0f));
            Graphics.Blit(source, work, stepMaterial, 0);
            Graphics.Blit(work, shown, stepMaterial, 1);
            shown.GenerateMips();
            RenderTexture.active = keep;
            snap = false;
            fromClear = false;
            return shown;
        }

        /// <summary>Gives the targets back (the panel's OnDestroy); the next step makes them again, as a hard cut.</summary>
        public void Release()
        {
            Discard(shown);
            Discard(work);
            shown = null;
            work = null;
            snap = true;
        }

        bool Ensure(int w, int h)
        {
            if (w <= 0 || h <= 0) return false;
            if (shown != null && work != null && shown.width == w && shown.height == h && shown.IsCreated() && work.IsCreated())
                return true;
            Release();
            shown = Target(w, h, true, label + " (shown)");
            work = shown != null ? Target(w, h, false, label + " (step)") : null;
            if (work == null)
            {
                Release();
                failed = true;
                Debug.LogWarning("[FrontRoomsPhoneLcd] the panel's response could not make its " + format + " targets (" + w + " x " + h
                    + "): this panel shows its content crisp.");
                return false;
            }
            snap = true;
            return true;
        }

        static RenderTexture Target(int w, int h, bool mips, string name)
        {
            var rt = new RenderTexture(w, h, 0, format, RenderTextureReadWrite.Linear)
            {
                name = name,
                hideFlags = HideFlags.HideAndDontSave,
                filterMode = FilterMode.Point,
                wrapMode = TextureWrapMode.Clamp,
                anisoLevel = 0,
                useMipMap = mips,
                autoGenerateMips = false,
            };
            if (rt.Create()) return rt;
            Discard(rt);
            return null;
        }

        internal static void Discard(RenderTexture rt)
        {
            if (rt == null) return;
            rt.Release();
            if (Application.isPlaying) UnityEngine.Object.Destroy(rt);
            else UnityEngine.Object.DestroyImmediate(rt);
        }

        // The step's material (passes 0 and 1 here, 2 and 1 for the strip), once Setup has found the shader.
        internal static Material StepMaterial => stepMaterial;

        internal static bool Setup()
        {
            if (looked && (!usable || stepMaterial != null)) return usable;
            looked = true;
            usable = false;
            var shader = Shader.Find(ShaderName);
            var found = false;
            // the first the device renders to and filters linearly, as the strip's (the shown ink is sampled trilinear and
            // its mips are made by GenerateMips): a 32-bit float that renders but does not filter is passed over
            for (var i = 0; i < Formats.Length && !found; i++)
            {
                if (!SystemInfo.SupportsRenderTextureFormat(Formats[i])) continue;
                if (!SystemInfo.IsFormatSupported(GraphicsFormatUtility.GetGraphicsFormat(Formats[i], RenderTextureReadWrite.Linear),
                    GraphicsFormatUsage.Linear)) continue;
                format = Formats[i];
                found = true;
            }
            if (shader == null || !shader.isSupported || !found)
            {
                Debug.LogWarning("[FrontRoomsPhoneLcd] the panel's response is off on this device (" + (shader == null ? ShaderName + " missing"
                    : !shader.isSupported ? ShaderName + " not supported" : "no float target it can filter") + "): the screen switches each dot at once.");
                return false;
            }
            stepMaterial = new Material(shader) { name = "FR Phone panel response", hideFlags = HideFlags.HideAndDontSave };
            usable = true;
            return true;
        }
    }

    /// <summary>
    /// The strip's response (PHONE_SCREEN_SPEC.md 2.4: Red's 16:43 "整个手机屏幕", the whole glass, the strip's segments too;
    /// 信息设计's strip and history criteria there; the game-visual lead's call of 12-09: settle only, on cost). The strip is
    /// the interaction line's FrontRoomsPhoneStrip texture: 1728 x 144 (12 px a dot), R the lit coverage and G the ghost
    /// coverage, RG16 (else RGBA32), linear, eleven mips, trilinear, composed on the CPU when something it shows changes (a
    /// few times a minute) and shared by the held layer, the raised panel and the cradle.
    /// - At rest the strip itself is bound: nothing runs (a reference and an update count compared a frame) and the glass
    ///   shows exactly what it showed without the response.
    /// - A change (another texture, or its Texture.updateCount moved: Compose applies only on a change) starts a settle: each
    ///   frame one step (Hidden/FrontRooms/PhoneLCDResponse pass 2 into a pooled step texture, the copy pass into the shown
    ///   strip, its mips made again: below) moves R, the lit, toward the strip's R at the dots' rates (Response.Rates: tau 46.7 ms
    ///   inking, 84.0 ms clearing, unscaled), never past it; G, the ghost, is copied as it is and never eases. The mips are
    ///   made from the eased top level after every step, so the layer's 4 x 4 box (at the mip whose texels are a quarter of
    ///   a pixel) and the docked panel's far coverage read the eased value at every size: near and far agree. The shown
    ///   strip is bound in the strip's place until every texel has landed (the most any R can still be off, followed here:
    ///   1 at a change, times 1 - the clearing share each step, under 2^-11, where the step lands each texel exactly: about
    ///   0.64 s after the last change at any frame rate), or <see cref="SettleSeconds"/> at most; then the strip itself.
    /// - So a part going from ghost to lit shows 30 % on its first 60 Hz frame and never less than its ghost (the step holds
    ///   an inking texel at what the glass showed); one going from lit to ghost fades from full to its 7.5 % ghost (R eases
    ///   out over G, which is there at once: lit + 0.075 x ghost x (1 - lit), FrontRoomsPhoneDots.hlsl).
    /// - Hard cuts, as the matrix's (<see cref="Response"/>): the first ask lands (a new panel: each dock's new set); after a
    ///   frame the strip was not asked for (the layer hidden; the phone down, docked, set aside, paused, dead; REDUCE on) the
    ///   next ask lands a change made meanwhile, or a settle the gap cut, at once; a step over 0.5 s or of no finite length
    ///   lands; power from dead (<see cref="Reset"/>(true)) starts R from no lit, G as it is. A look swap is none.
    /// - One picture: the held layer (<see cref="HeldStrip"/>) and the raised panel (ShowRaised) ask the held panel's one
    ///   stepper, stepped once a frame by whichever asks first; a later ask in that frame gets the same picture.
    /// - Format: RGFloat, else RGHalf or ARGBHalf, the first the device renders to and filters linearly (the readers'
    ///   trilinear and the mip chain need both: Metal's blit encoder and GLES and WebGL 2's glGenerateMipmap want a format
    ///   both colour-renderable and filterable, Vulkan's linear blit a filterable one; half floats on Metal always, on
    ///   WebGL 2 with EXT_color_buffer_float, filtering in core; 32-bit floats where the device filters them, as the
    ///   matrix's: <see cref="Response"/>); none: the strip switches at once, as before. 32-bit first for the matrix's reason
    ///   (the clone run of 12-10: Apple's GPU stores a half by truncation, and the eased lit ran up to 1.6/1023 under its
    ///   curve at 120 Hz; a 32-bit store keeps the float maths' value).
    /// - The mips (<see cref="Mips"/>, the far strip fix of 12-11): each level of the shown strip is the strip's own level (its
    ///   CPU mips, Texture2D.Apply) plus the eased strip's difference from the strip at that level, the difference made by
    ///   GenerateMips from two top levels made alike, the step's and a copy of the strip's (made at a change, borrowed until
    ///   the settle ends): 0 at every level wherever the texels have landed. So what does not change reads as the strip itself
    ///   at every distance through the settle, and the settled strip is the strip's own mips bit for bit (to a half's
    ///   precision at RGHalf): the hand-back changes nothing. From the first level made from an odd side (54 x 4 from
    ///   108 x 9) the difference is made by the strip's own rule (pass 4), its mips below by GenerateMips. Before, the mips
    ///   were GenerateMips' alone: one 2 x 2 box on every even side, as the strip's, but at an odd height the strip's CPU
    ///   mips weight the centre tap's two texels the other way round (the 12-11 run: its crisp far views fit that rule within
    ///   a level, the eased ones GenerateMips' centre tap; across, 27 to 13, both take the centre tap), so from 54 x 4 on,
    ///   which the docked panel's one trilinear tap reads from 1.33 dots a pixel (a glass under 108 px wide: 0.30 m on a
    ///   1080p desktop), the eased strip read heavier through the settle (the battery up to 40 levels of coverage, 27 to 49
    ///   display levels on the glass at 0.45 to 1.10 m; the date and the legend too) and stepped back at the hand-back.
    /// - Cost: the shown strip, 2.5 MB with its mips at RGFloat (the clone run's 1.27 MB at RGHalf, doubled), per panel whose
    ///   strip has changed (the held one, the cradle), made at its first ask and kept; from the temporary pool, the step
    ///   texture with its mips (2.7 MB at RGFloat, 1.3 MB at RGHalf) for each step and the strip's copy with its mips (the
    ///   same) for a settle. A step moves about 14 MB at RGFloat (7 MB at RGHalf: two passes over 249k texels, the step
    ///   texture's mip chain, and the shown strip's levels from the strip's, the step's and the copy's, 83k texels in 11
    ///   small draws); a change adds the copy and its mips once (about 6 MB); a settle is about 39 steps at 60 Hz, a few
    ///   times a minute. The harness measures the GPU's time a step and that nothing runs at rest.
    /// </summary>
    public sealed class StripResponse
    {
        /// <summary>A settle runs at most this long after the strip's last change, seconds (every texel lands within 2^-11
        /// at the clearing rate in 0.64 s).</summary>
        public const float SettleSeconds = .7f;

        /// <summary>Steps run by every strip so far (tools: the cost a step; nothing runs at rest).</summary>
        public static int StepsRun { get; private set; }

        const int StepPass = 2, CopyPass = 1, LevelPass = 3, OddPass = 4, OddLevelPass = 5;
        static readonly int PrevId = Shader.PropertyToID("_FR_LCDPrev");
        static readonly int RateId = Shader.PropertyToID("_FR_LCDRate");
        static readonly int MainTexId = Shader.PropertyToID("_MainTex");
        static readonly int DeltaId = Shader.PropertyToID("_FR_LCDDelta");
        static readonly int BaseId = Shader.PropertyToID("_FR_LCDBase");
        static readonly int LevelId = Shader.PropertyToID("_FR_LCDLevel");
        static readonly RenderTextureFormat[] Formats =
        {
            RenderTextureFormat.RGFloat, RenderTextureFormat.RGHalf, RenderTextureFormat.ARGBHalf,
        };
        static bool looked, usable;
        static RenderTextureFormat format = RenderTextureFormat.RGHalf;

        readonly string label;
        RenderTexture shown;
        Texture target, showing;
        uint targetCount;
        // the strip's copy with its GenerateMips chain (Mips), of the strip as at stripChainCount; borrowed from the pool while
        // a settle runs
        RenderTexture stripChain;
        Texture stripChainOf;
        uint stripChainCount;
        float bound, settling;
        int askedFrame = -10;
        bool valid, snap = true, fromClear, failed;

        public StripResponse(string label)
        {
            this.label = string.IsNullOrEmpty(label) ? "FR Phone strip" : label;
        }

        /// <summary>The eased strip (R the lit as it stands, G the ghost; the strip's size, with mips); null before the first
        /// step.</summary>
        public RenderTexture Shown => shown;
        /// <summary>A change is settling: the eased strip is the picture, not the strip itself.</summary>
        public bool Settling => bound > 0f;
        /// <summary>The most any texel's lit can still be off the strip's (followed on the CPU; 0 at rest).</summary>
        public float Bound => bound;
        /// <summary>The shader is there and the device renders to, and filters, a float target.</summary>
        public static bool Supported => Setup();
        /// <summary>The shown strip's format on this device (RGFloat where it renders to it and filters it, else RGHalf).</summary>
        public static RenderTextureFormat Format
        {
            get
            {
                Setup();
                return format;
            }
        }

        /// <summary>The strip's response runs: Response.PanelResponse, not REDUCE SCREEN EFFECTS, Supported.</summary>
        public static bool Active(bool effectsOff) => Response.PanelResponse && !effectsOff && Setup();

        /// <summary>The next ask is a hard cut (the strip as it is); with <paramref name="clear"/>, it starts from no lit
        /// instead (power from dead: the undriven panel showed none), the ghosts as they are.</summary>
        public void Reset(bool clear = false)
        {
            snap = true;
            fromClear = clear;
        }

        /// <summary>The picture shown so far, for a reader that binds before this frame's step (the dock's SetContent): the
        /// eased strip while a change of <paramref name="source"/> settles, or has come since its last step (the next step
        /// eases from it); else null, the strip itself being the picture.</summary>
        public RenderTexture ShownFor(Texture source)
        {
            if (shown == null || !valid || source == null || source != target || !shown.IsCreated()) return null;
            return bound > 0f || source.updateCount != targetCount ? shown : null;
        }

        /// <summary>One ask a frame (Response.FrameOverride, else Time.frameCount): the first in a frame steps toward
        /// <paramref name="source"/> by <paramref name="dt"/> while a change settles; a later one gets the same picture. A
        /// frame without an ask makes the next one a hard cut. Returns the eased strip while it settles, else
        /// <paramref name="source"/>.</summary>
        public Texture StepFrame(Texture source, float dt) => StepAt(source, dt, Response.Frame());

        /// <summary>StepFrame at an explicit frame number (tools).</summary>
        public Texture StepAt(Texture source, float dt, int frame)
        {
            if (source == null) return null;
            if (frame == askedFrame)
            {
                // a second reader this frame (the layer and the raised panel): the same picture, stepped once; a strip that
                // changed since this frame's step shows the picture so far, and the next frame's step eases it
                if (source == target && source.updateCount == targetCount) return showing != null ? showing : source;
                var kept = ShownFor(source);
                return kept != null ? (Texture)kept : source;
            }
            if (frame != askedFrame + 1) snap = true;
            askedFrame = frame;
            showing = Step(source, dt);
            return showing;
        }

        /// <summary>One step of <paramref name="dt"/> seconds toward <paramref name="source"/>, whatever the frame (tools step
        /// several in one): none at rest; a change starts a settle, or lands after a hard cut. Returns the eased strip while
        /// it settles, else <paramref name="source"/> (also where the response cannot run).</summary>
        public Texture Step(Texture source, float dt)
        {
            if (source == null || failed || !Setup()) return source;
            var count = source.updateCount;
            var changed = source != target || count != targetCount;
            target = source;
            targetCount = count;
            if (!changed && !snap && !fromClear && bound <= 0f) return source;
            if (!Ensure(source.width, source.height)) return source;
            Vector2 a;
            if (fromClear)
            {
                // power from dead: from no lit, at the rates
                a = Response.Rates(dt);
                bound = 1f;
                settling = 0f;
            }
            else if (snap || !valid)
            {
                // a hard cut: the strip as it is; the shown strip takes it only where it is not that already
                snap = false;
                if (valid && !changed && bound <= 0f) return source;
                a = Vector2.one;
            }
            else
            {
                if (changed)
                {
                    bound = 1f;
                    settling = 0f;
                }
                a = Response.Rates(dt);
            }
            Run(source, a);
            bound = a.y >= 1f ? 0f : bound * (1f - a.y);
            if (dt > 0f && dt <= Response.SnapSeconds) settling += dt;
            if (bound <= Response.LandDistance || settling >= SettleSeconds) bound = 0f;
            // the strip's copy back to the pool once nothing settles (the next change makes it again)
            if (bound <= 0f) ReleaseStripChain();
            return bound > 0f ? (Texture)shown : source;
        }

        /// <summary>Gives the shown strip back (the panel's OnDestroy); the next ask makes it again, as a hard cut.</summary>
        public void Release()
        {
            Response.Discard(shown);
            ReleaseStripChain();
            shown = null;
            showing = null;
            target = null;
            valid = false;
            bound = 0f;
            snap = true;
        }

        // One step: the lit toward the strip's at the shares a (x inking, y clearing; 1 lands), the ghost copied, into a pooled
        // step texture, then copied into the shown strip's top level and its mips made (Mips; from the top level alone, by
        // GenerateMips as before, for a strip without its full chain of mips).
        void Run(Texture source, Vector2 a)
        {
            var mat = Response.StepMaterial;
            var keep = RenderTexture.active;
            var own = shown.mipmapCount > 1 && source.mipmapCount >= shown.mipmapCount;
            var work = Temp(shown.width, shown.height, own);
            mat.SetTexture(PrevId, fromClear ? (Texture)Texture2D.blackTexture : shown);
            mat.SetVector(RateId, new Vector4(a.x, a.y, Response.LandDistance, 0f));
            Graphics.Blit(source, work, mat, StepPass);
            Graphics.Blit(work, shown, mat, CopyPass);
            // the mips once the shown strip is no longer the render target
            RenderTexture.active = keep;
            if (own) Mips(source, work, keep);
            else shown.GenerateMips();
            RenderTexture.ReleaseTemporary(work);
            fromClear = false;
            snap = false;
            valid = true;
            StepsRun++;
        }

        /// <summary>
        /// The shown strip's levels 1 and down (the far strip fix of 12-11): the strip's own level (its CPU mips) plus the eased
        /// strip's difference from the strip at that level, so a texel that has landed adds nothing at any level and the
        /// settled strip is the strip's own mips exactly. The difference: GenerateMips on <paramref name="work"/> (the step's
        /// top level) less GenerateMips on a copy of the strip (stripChain, made when the strip changes), one rule from top
        /// levels made alike, to the level above the first odd side (pass 3); there pass 4 takes it one level down by the
        /// strip's own rule into a small pooled texture, whose GenerateMips gives the rest (pass 5; every later step of the
        /// strip's sides is even, or odd across, where both rules take the centre tap). Each level is one quad (DrawLevel),
        /// every texel read by its place.
        /// </summary>
        void Mips(Texture source, RenderTexture work, RenderTexture keep)
        {
            var mat = Response.StepMaterial;
            int w = shown.width, h = shown.height, levels = shown.mipmapCount;
            work.GenerateMips();
            if (stripChain == null || stripChainOf != source || stripChainCount != source.updateCount || !stripChain.IsCreated()
                || stripChain.width != w || stripChain.height != h)
            {
                ReleaseStripChain();
                stripChain = Temp(w, h, true);
                Graphics.Blit(source, stripChain, mat, CopyPass);
                RenderTexture.active = keep;
                stripChain.GenerateMips();
                stripChainOf = source;
                stripChainCount = source.updateCount;
            }
            var odd = FirstOddLevel(w, h, levels);
            mat.SetTexture(MainTexId, source);
            mat.SetTexture(DeltaId, work);
            mat.SetTexture(BaseId, stripChain);
            for (var k = 1; k < odd; k++) DrawLevel(mat, shown, k, LevelPass, new Vector4(k, k, 0f, 0f));
            if (odd < levels)
            {
                var below = Temp(Mathf.Max(1, w >> odd), Mathf.Max(1, h >> odd), levels - odd > 1);
                DrawLevel(mat, below, 0, OddPass, new Vector4(0f, odd - 1, Mathf.Max(1, w >> (odd - 1)), Mathf.Max(1, h >> (odd - 1))));
                RenderTexture.active = keep;
                if (levels - odd > 1) below.GenerateMips();
                mat.SetTexture(DeltaId, below);
                for (var k = odd; k < levels; k++) DrawLevel(mat, shown, k, OddLevelPass, new Vector4(k, k - odd, 0f, 0f));
                RenderTexture.ReleaseTemporary(below);
            }
            RenderTexture.active = keep;
            mat.SetTexture(DeltaId, null);
            mat.SetTexture(BaseId, null);
        }

        // A pooled float target of the shown strip's format, linear, with mips (made by GenerateMips) or without.
        static RenderTexture Temp(int w, int h, bool mips)
        {
            var desc = new RenderTextureDescriptor(w, h, format, 0)
            {
                sRGB = false,
                useMipMap = mips,
                autoGenerateMips = false,
                msaaSamples = 1,
            };
            return RenderTexture.GetTemporary(desc);
        }

        // One level of dst through pass: a quad over the whole viewport, its corners in clip space (the pass's vertex stage takes
        // them as they are), with the material as set and _FR_LCDLevel = level.
        static void DrawLevel(Material mat, RenderTexture dst, int mip, int pass, Vector4 level)
        {
            mat.SetVector(LevelId, level);
            Graphics.SetRenderTarget(dst, mip);
            mat.SetPass(pass);
            GL.Begin(GL.QUADS);
            GL.Vertex3(-1f, -1f, 0f);
            GL.Vertex3(-1f, 1f, 0f);
            GL.Vertex3(1f, 1f, 0f);
            GL.Vertex3(1f, -1f, 0f);
            GL.End();
        }

        // The first level made from a level with an odd side over 1 (the strip's 1728 x 144: level 5, 54 x 4 from 108 x 9); the
        // level count where there is none.
        static int FirstOddLevel(int w, int h, int levels)
        {
            for (var k = 1; k < levels; k++)
            {
                int pw = Mathf.Max(1, w >> (k - 1)), ph = Mathf.Max(1, h >> (k - 1));
                if ((pw > 1 && (pw & 1) == 1) || (ph > 1 && (ph & 1) == 1)) return k;
            }
            return levels;
        }

        void ReleaseStripChain()
        {
            if (stripChain != null) RenderTexture.ReleaseTemporary(stripChain);
            stripChain = null;
            stripChainOf = null;
        }

        bool Ensure(int w, int h)
        {
            if (w <= 0 || h <= 0) return false;
            if (shown != null && shown.width == w && shown.height == h && shown.IsCreated()) return true;
            Response.Discard(shown);
            valid = false;
            // as the strip: FrontRooms/PhoneDots samples _StripTex with the texture's own sampler (tex2Dlod at a mip), the
            // panel with its own trilinear clamp
            shown = new RenderTexture(w, h, 0, format, RenderTextureReadWrite.Linear)
            {
                name = label + " (shown)",
                hideFlags = HideFlags.HideAndDontSave,
                filterMode = FilterMode.Trilinear,
                wrapMode = TextureWrapMode.Clamp,
                anisoLevel = 0,
                useMipMap = true,
                autoGenerateMips = false,
            };
            if (shown.Create()) return true;
            Response.Discard(shown);
            shown = null;
            failed = true;
            Debug.LogWarning("[FrontRoomsPhoneLcd] the strip's response could not make its " + format + " target (" + w + " x " + h
                + "): this strip's segments switch at once.");
            return false;
        }

        static bool Setup()
        {
            if (!Response.Setup()) return false;
            if (looked) return usable;
            looked = true;
            for (var i = 0; i < Formats.Length && !usable; i++)
            {
                if (!SystemInfo.SupportsRenderTextureFormat(Formats[i])) continue;
                if (!SystemInfo.IsFormatSupported(GraphicsFormatUtility.GetGraphicsFormat(Formats[i], RenderTextureReadWrite.Linear),
                    GraphicsFormatUsage.Linear)) continue;
                format = Formats[i];
                usable = true;
            }
            if (!usable)
                Debug.LogWarning("[FrontRoomsPhoneLcd] the strip's response is off on this device (no float target it can filter): "
                    + "the strip's segments switch at once.");
            return usable;
        }
    }

    /// <summary>
    /// A screen's mask as the panel reads it (20_design D15; the A78 code study,
    /// W/structures_assets/kits/player_phone/research/aside/code_study.md, b.2): the view's R8 or Alpha8 mask
    /// of 144 x 192 dots (288 x 384 half-dots) copied into the panel's own R8 texture as 0 or 255 a dot, with mips, so the
    /// panel's far coverage (past one and a half dots a pixel) reads it right (the view's mask stores 1 or 2 and has no
    /// mips). It copies again only when the source changes (Texture.updateCount), into a reused buffer, so nothing is
    /// allocated per frame. The held phone's raised screen uses it (FrontRoomsPhoneBody); the cradle keeps its own copy of
    /// the docked screen by the same rule (FrontRoomsPhoneCharger.CopyMask).
    /// </summary>
    public sealed class MaskCopy
    {
        Texture2D copy, copiedFrom;
        uint copiedCount;
        byte[] pixels;

        /// <summary>The panel's copy (R8, point, clamp, mipmapped), or null before the first copy.</summary>
        public Texture2D Texture => copy;

        /// <summary>Copies <paramref name="source"/> if it changed since the last call. False when there is none to copy
        /// (no texture, not readable, not R8 or Alpha8, not the grid's size).</summary>
        public bool Take(Texture source)
        {
            var tex = source as Texture2D;
            if (tex == null || !tex.isReadable) return false;
            if (tex.format != TextureFormat.R8 && tex.format != TextureFormat.Alpha8) return false;
            int w = tex.width, h = tex.height;
            var density = w / 144;
            if (density < 1 || density > 2 || w != 144 * density || h != 192 * density) return false;
            if (tex == copiedFrom && tex.updateCount == copiedCount && copy != null) return true;
            var src = tex.GetPixelData<byte>(0);
            if (src.Length < w * h) return false;
            if (pixels == null || pixels.Length != w * h) pixels = new byte[w * h];
            for (var i = 0; i < w * h; i++) pixels[i] = src[i] != 0 ? (byte)255 : (byte)0;
            if (copy == null || copy.width != w || copy.height != h)
            {
                if (copy != null) UnityEngine.Object.Destroy(copy);
                copy = new Texture2D(w, h, TextureFormat.R8, true, true)
                {
                    name = "FR Phone raised screen",
                    filterMode = FilterMode.Point,
                    wrapMode = TextureWrapMode.Clamp,
                };
            }
            copy.SetPixelData(pixels, 0);
            copy.Apply(true, false);
            copiedFrom = tex;
            copiedCount = tex.updateCount;
            return true;
        }

        /// <summary>Destroys the copy (the owner's OnDestroy).</summary>
        public void Release()
        {
            if (copy != null) UnityEngine.Object.Destroy(copy);
            copy = null;
            copiedFrom = null;
        }
    }
}
