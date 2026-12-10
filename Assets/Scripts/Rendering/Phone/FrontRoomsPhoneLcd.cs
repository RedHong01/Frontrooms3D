using System;
using System.Globalization;
using UnityEngine;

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
/// - ReduceEffects (REDUCE SCREEN EFFECTS, FrontRoomsPhoneSettings.EffectsOff): no glare while the screen is lit (the
///   window's reflection and the front polarizer's sheen of the room's lamps), so it reads as the spec's colours alone.
/// - Driven: the panel's own material is marked driven (_Driven 1) as it is made, before the first draw, so everything above
///   shows as before. A handset no screen drives keeps the kit's shared Prop_PhoneLCD, whose _Driven is the shader's 0: its
///   backlight is off, the glass showing the look's unlit colour and the room's glare, as the held glass before a wake (the
///   last guard's phone on the reception's counter until the take: 平面视觉's finding of 2026-12-09, its glass lit a flat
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
        if (Mode == Content.Mask) material.SetTexture(ContentId, Source());
    }

    /// <summary>The held phone under the interaction line's layer: the field (with <paramref name="tint"/>, the
    /// matrix's off-dot tint too).</summary>
    public void ShowField(bool tint)
    {
        Mode = tint ? Content.FieldAndTint : Content.Field;
        if (material == null) return;
        material.SetFloat(ModeId, (float)Mode);
    }

    /// <summary>The whole screen from a mask (0 off .. 1 on, one texel per dot, Unity's orientation; null = the test
    /// pattern) and the strip's lit (R) and ghost (G), or none.</summary>
    public void SetContent(Texture mask, Texture stripTexture = null)
    {
        content = mask;
        strip = stripTexture;
        Mode = Content.Mask;
        if (material == null) return;
        material.SetFloat(ModeId, (float)Mode);
        material.SetTexture(ContentId, Source());
        material.SetTexture(StripId, strip != null ? strip : Texture2D.blackTexture);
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
    /// hidden). Material values only: nothing is allocated. ShowField goes back to the field.
    /// </summary>
    public void ShowRaised(Texture mask, Texture stripTexture, float turned, float weight = 1f)
    {
        Mode = Content.Raised;
        if (material == null) return;
        material.SetFloat(ModeId, (float)Mode);
        material.SetTexture(ContentId, mask != null ? mask : Source());
        material.SetTexture(StripId, stripTexture != null ? stripTexture : Texture2D.blackTexture);
        material.SetFloat(RaisedTurnId, Mathf.Clamp01(turned));
        material.SetFloat(RaisedWeightId, Mathf.Clamp01(weight));
    }

    /// <summary>The battery's state as the screen shows it.</summary>
    public void SetPower(Power power)
    {
        if (power == State) return;
        State = power;
        if (power == Power.Dead) { warnTime = -1f; warnFrames = -1; wakeTime = -1f; offTime = -1f; }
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
        if (placeholder != null) Destroy(placeholder);
        if (material != null) Destroy(material);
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
