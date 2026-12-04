using System;
using System.Globalization;
using UnityEngine;

/// <summary>
/// The phone's screen (Frontrooms3D/Documentation/system_design/player_phone.md, sections 1 and 5; the game-visual
/// line's): drives FrontRooms/PhoneLCD on the kit's Prop_PhoneLCD slot, for the phone in hand (FrontRoomsPhoneBody) and
/// for the phone in its cradle (FrontRoomsPhoneCharger). It shows what it is given and keeps no state of its own about the
/// battery: the body passes the interaction line's core state (CONTRACT.md) through SetPower and Warn. Nothing here
/// senses or varies with the Relay (rule 11).
/// - Power.On: lit. Power.Low (the last segment, 12.5 % and under): the backlight a little weaker (LowLight, a tired
///   pack), steady. Power.Dead: the LEDs go out at once and the liquid crystal relaxes (time constant 0.15 s), so the last
///   picture fades out of the panel in about 0.4 s.
/// - Warn (the core's LowWarning, the interaction line's numbers, 20_design D8): one backlight flicker, two frames down to
///   35 %; steady (their SteadyWarning or the game's reduce flashing): one smooth dim, 0.3 s down to 60 %, 0.6 s held,
///   0.3 s back.
/// - Content: R = ink, one texel per dot (Dots, 120 x 160 on the REC handset), bottom-left origin. In the game the
///   interaction line's screen-space layer draws the ink over this panel and the body binds a blank (black) texture;
///   null shows a neutral test pattern (a frame, grey steps, a checker, a circle, a diagonal): no words, since the
///   screen's graphics belong to the information-design line.
/// - The panel's response (R1: STN takes about 200 ms): each frame the shown picture moves toward the content, darkening
///   with a time constant of 45 ms and clearing with 75 ms, so moving content smears a little, as on the period's panels.
///   Reduce screen effects turns it off (the content is shown as it comes) and halves the dot grid and drops the window's
///   glare in the shader.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsPhoneLcd : MonoBehaviour
{
    public enum Power { On, Low, Dead }

    public const string LcdSlot = "Prop_PhoneLCD";
    public const string ShaderName = "FrontRooms/PhoneLCD";
    public const string ResponseShaderName = "Hidden/FrontRooms/PhoneLCDResponse";

    /// <summary>Tools and captures may turn the panel's response off.</summary>
    public static bool Response = true;
    public const float InkOnSeconds = .045f;
    public const float InkOffSeconds = .075f;
    /// <summary>The backlight in the last segment.</summary>
    public const float LowLight = .82f;

    public Vector2Int Dots { get; private set; } = new Vector2Int(120, 160);
    public Power State { get; private set; } = Power.On;
    /// <summary>The reduce-screen-effects setting (the settings line binds it).</summary>
    public bool ReduceEffects;
    /// <summary>The panel's material instance (lookdev reads and tunes it).</summary>
    public Material Material => material;

    Renderer lcdRenderer;
    Material material;
    Texture content;
    Texture2D placeholder;
    RenderTexture[] shown;
    Material response;
    int current;
    bool shownValid;
    float backlight = 1f, drive = 1f, warnTime = -1f;
    int warnFrames = -1;

    static readonly int ContentId = Shader.PropertyToID("_ContentTex");
    static readonly int DotsId = Shader.PropertyToID("_Dots");
    static readonly int ActiveRectId = Shader.PropertyToID("_ActiveRect");
    static readonly int WindowId = Shader.PropertyToID("_WindowMM");
    static readonly int BacklightId = Shader.PropertyToID("_Backlight");
    static readonly int DriveId = Shader.PropertyToID("_Drive");
    static readonly int ReduceId = Shader.PropertyToID("_Reduce");
    static readonly int PrevId = Shader.PropertyToID("_FR_LCDPrev");
    static readonly int RateId = Shader.PropertyToID("_FR_LCDRate");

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
                }
                mats[i] = material;
                r.sharedMaterials = mats;
                lcdRenderer = r;
            }
        }
        if (material == null) return;

        // the panel's size from the kit (metres); defaults: the REC handset (120 x 160 dots at 0.35 mm in a 46 x 60 mm window)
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
        material.SetVector(WindowId, new Vector4(windowSize.x * 1000f, windowSize.y * 1000f, recess * 1000f, .55f));
        if (placeholder != null && (placeholder.width != Dots.x || placeholder.height != Dots.y))
        {
            Destroy(placeholder);
            placeholder = null;
        }
        ReleaseShown();
    }

    /// <summary>The screen's picture (R = ink, one texel per dot); null shows the neutral test pattern.</summary>
    public void SetContent(Texture texture)
    {
        content = texture;
        shownValid = false;
        if (material == null) return;
        if (!UseResponse) material.SetTexture(ContentId, Source());
    }

    /// <summary>The battery's state as the screen shows it.</summary>
    public void SetPower(Power power)
    {
        if (power == State) return;
        State = power;
        if (power == Power.Dead) { warnTime = -1f; warnFrames = -1; }
    }

    /// <summary>The low-charge warning (the core's LowWarning): one flicker, or with <paramref name="steady"/> one smooth
    /// dim (reduce flashing, the phone's steady-warning setting).</summary>
    public void Warn(bool steady)
    {
        if (State == Power.Dead) return;
        if (steady || FrontRoomsSettings.ReduceFlashing) { warnTime = 0f; warnFrames = -1; }
        else { warnFrames = 0; warnTime = -1f; }
    }

    bool UseResponse => Response && !ReduceEffects && ResponseMaterial() != null && SystemInfo.SupportsRenderTextureFormat(RenderTextureFormat.R8);

    Texture Source()
    {
        if (content != null) return content;
        if (placeholder == null) placeholder = MakePlaceholder(Dots.x, Dots.y);
        return placeholder;
    }

    Material ResponseMaterial()
    {
        if (response != null) return response;
        var shader = Shader.Find(ResponseShaderName);
        if (shader == null) return null;
        response = new Material(shader) { hideFlags = HideFlags.HideAndDontSave };
        return response;
    }

    /// <summary>Called each frame by the presenter (or the charger) with whether the screen can be seen.</summary>
    public void Tick(float dt, bool visible)
    {
        if (material == null) return;
        var dead = State == Power.Dead;
        var target = dead ? 0f : (State == Power.Low ? LowLight : 1f);
        backlight = dead ? 0f : Mathf.MoveTowards(backlight, target, dt / .3f);
        var shownLight = backlight;
        if (warnFrames >= 0)
        {
            // two frames at 35 %, then back (a single flash, far under three a second)
            if (warnFrames < 2) shownLight *= .35f;
            warnFrames++;
            if (warnFrames > 2) warnFrames = -1;
        }
        else if (warnTime >= 0f)
        {
            warnTime += dt;
            shownLight *= SteadyCurve(warnTime);
            if (warnTime >= 1.2f) warnTime = -1f;
        }
        var driveTarget = dead ? 0f : 1f;
        drive = Mathf.Lerp(drive, driveTarget, 1f - Mathf.Exp(-dt / (dead ? .15f : .05f)));
        if (Mathf.Abs(drive - driveTarget) < .002f) drive = driveTarget;
        material.SetFloat(BacklightId, shownLight);
        material.SetFloat(DriveId, drive);
        material.SetFloat(ReduceId, ReduceEffects ? 1f : 0f);
        if (!visible)
        {
            shownValid = false;
            return;
        }
        if (UseResponse) StepResponse(dt);
        else material.SetTexture(ContentId, Source());
    }

    // The steady warning: 0.3 s down to 60 %, held 0.6 s, 0.3 s back, eased.
    static float SteadyCurve(float t)
    {
        if (t < .3f) return Mathf.Lerp(1f, .6f, Smooth(t / .3f));
        if (t < .9f) return .6f;
        return Mathf.Lerp(.6f, 1f, Smooth(Mathf.Clamp01((t - .9f) / .3f)));
    }

    static float Smooth(float k) => k * k * (3f - 2f * k);

    void StepResponse(float dt)
    {
        if (shown == null)
        {
            shown = new RenderTexture[2];
            for (var i = 0; i < 2; i++)
            {
                shown[i] = new RenderTexture(Dots.x, Dots.y, 0, RenderTextureFormat.R8, RenderTextureReadWrite.Linear)
                {
                    name = "FR Phone screen " + i,
                    filterMode = FilterMode.Bilinear,
                    wrapMode = TextureWrapMode.Clamp,
                    useMipMap = false,
                };
                shown[i].Create();
            }
            shownValid = false;
        }
        var src = Source();
        var on = shownValid ? 1f - Mathf.Exp(-dt / InkOnSeconds) : 1f;
        var off = shownValid ? 1f - Mathf.Exp(-dt / InkOffSeconds) : 1f;
        var next = 1 - current;
        response.SetTexture(PrevId, shown[current]);
        response.SetVector(RateId, new Vector4(on, off, 0f, 0f));
        Graphics.Blit(src, shown[next], response, 0);
        current = next;
        shownValid = true;
        material.SetTexture(ContentId, shown[current]);
    }

    void Push()
    {
        if (material == null) return;
        material.SetFloat(BacklightId, backlight);
        material.SetFloat(DriveId, drive);
        material.SetFloat(ReduceId, ReduceEffects ? 1f : 0f);
    }

    void ReleaseShown()
    {
        if (shown == null) return;
        foreach (var rt in shown)
            if (rt != null)
            {
                rt.Release();
                Destroy(rt);
            }
        shown = null;
        shownValid = false;
    }

    void OnDestroy()
    {
        ReleaseShown();
        if (placeholder != null) Destroy(placeholder);
        if (response != null) Destroy(response);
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
        var tex = new Texture2D(w, h, TextureFormat.R8, false, true)
        {
            name = "FR Phone test pattern",
            filterMode = FilterMode.Bilinear,
            wrapMode = TextureWrapMode.Clamp,
        };
        tex.SetPixelData(px, 0);
        tex.Apply(false, true);
        return tex;
    }
}
