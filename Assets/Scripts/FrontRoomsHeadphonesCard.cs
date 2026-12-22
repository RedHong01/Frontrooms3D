using System.Collections;
using FrontRooms.Audio;
using UnityEngine;
using UnityEngine.SceneManagement;
using UnityEngine.UI;

/// <summary>
/// The headphones card (graphic line, side row graphic_headphones, 2026-12-20; design, films and Red's words in
/// ~/FrontRoomsVisualWork/iconography/headphones/README.md, rounds 1-3). Once per launch, as the boot curtain lifts and over
/// the title: a Walkman-era headphone draws itself (the band left to right, then each part in place), the left foam lights
/// with two Relay steps on the left, the right foam with two on the right, whole copies of the cup appear outward in place
/// (never overlapping, in space or in motion), then both cups, a far door in the centre, PLAY WITH HEADPHONES and its line
/// deal in row after row, and the card fades to the title. Labels are L and R only, in every language.
/// It posts existing events only (the audio contract), waits for the curtain's silence to end (FrontRoomsCurtainSilence),
/// takes no input, and blocks clicks on the title while it shows.
/// Off: batch mode, -noHeadphonesCard, any scene but FrontRooms3D, and the Editor unless started with -headphonesCard.
/// </summary>
public sealed class FrontRoomsHeadphonesCard : MonoBehaviour
{
    // Timing in seconds from the start of the check, as the films.
    const float HitL0 = 0.75f, HitL1 = 1.25f, HitR0 = 2.05f, HitR1 = 2.55f, HitC = 3.30f, TOut = 5.70f, TEnd = 6.40f, TReveal = 0.5f;

    // Geometry in mark units (mark height = 0.30 of the screen height), as tools/hp3.py WK.
    const float R = 0.40f, Tb = 0.035f, BandY = -0.05f, LegH = 0.06f, Sw = 0.07f, Sh = 0.12f, Sr = 0.02f, SY = -0.02f,
        Hw = 0.05f, Hh = 0.22f, Hr = 0.015f, HY = 0.12f, Gap = 0.008f, Fw = 0.13f, Fh = 0.30f, FY = 0.08f, EchoGap = 0.035f;
    const float CupW = Hw + Gap + Fw;
    const float RefH = 1080f, MarkH = 0.30f * RefH, MarkCy = 0.40f * RefH;
    const float Px = 2f * MarkH;   // texture pixels per mark unit (twice the reference)

    static readonly Color Ink = new Color32(14, 14, 13, 255);
    static readonly Color Paper = new Color32(244, 241, 232, 255);
    static readonly Color Accent = new Color32(244, 223, 59, 255);

    static bool shown;
    static FrontRoomsHeadphonesCard active;

    // Includes the handoff from the startup curtain and the card's final fade.
    public static bool BlocksStartupWork => active != null && active.isActiveAndEnabled;

    internal static bool EnabledForLaunch
    {
        get
        {
            if (Application.isBatchMode) return false;
            var force = false;
            foreach (var arg in System.Environment.GetCommandLineArgs())
            {
                if (arg == "-noHeadphonesCard") return false;
                if (arg == "-headphonesCard") force = true;
            }
            return !Application.isEditor || force;
        }
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        shown = false;
        active = null;
    }

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.AfterSceneLoad)]
    static void Boot()
    {
        if (shown || !EnabledForLaunch || SceneManager.GetActiveScene().name != "FrontRooms3D") return;
        shown = true;
        var go = new GameObject("FrontRoomsHeadphonesCard");
        DontDestroyOnLoad(go);
        active = go.AddComponent<FrontRoomsHeadphonesCard>();
    }

    CanvasGroup group, content;
    Image band;
    readonly Image[] legs = new Image[2], sliders = new Image[2], housings = new Image[2], foams = new Image[2];
    readonly Image[] echoes = new Image[4];
    readonly Text[] labels = new Text[2];
    Text head, line;
    float headY;

    void Start()
    {
        try { Build(); }
        catch (System.Exception e)
        {
            Debug.LogWarning("[HeadphonesCard] off: " + e.Message);
            Destroy(gameObject);
            return;
        }
        StartCoroutine(Run());
    }

    // ------------------------------------------------------------------ build
    void Build()
    {
        var canvas = gameObject.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = 32000;
        var scaler = gameObject.AddComponent<CanvasScaler>();
        scaler.uiScaleMode = CanvasScaler.ScaleMode.ScaleWithScreenSize;
        scaler.referenceResolution = new Vector2(1920f, RefH);
        scaler.matchWidthOrHeight = 1f;
        gameObject.AddComponent<GraphicRaycaster>();
        group = gameObject.AddComponent<CanvasGroup>();
        group.alpha = 0f;

        var ink = NewImage("Ink", transform, null);
        var irt = ink.rectTransform;
        irt.anchorMin = Vector2.zero;
        irt.anchorMax = Vector2.one;
        irt.offsetMin = irt.offsetMax = Vector2.zero;
        ink.color = Ink;
        ink.raycastTarget = true;

        var contentGo = new GameObject("Content", typeof(RectTransform));
        contentGo.transform.SetParent(transform, false);
        var crt = (RectTransform)contentGo.transform;
        crt.anchorMin = Vector2.zero;
        crt.anchorMax = Vector2.one;
        crt.offsetMin = crt.offsetMax = Vector2.zero;
        content = contentGo.AddComponent<CanvasGroup>();

        var markGo = new GameObject("Mark", typeof(RectTransform));
        markGo.transform.SetParent(contentGo.transform, false);
        var mark = (RectTransform)markGo.transform;
        mark.anchorMin = mark.anchorMax = new Vector2(0.5f, 1f);
        mark.anchoredPosition = new Vector2(0f, -MarkCy);
        mark.sizeDelta = Vector2.zero;

        // echoes (whole cups, drawn for the left side: housing outside, foam on the head side; the right is mirrored)
        int cw = Mathf.CeilToInt(CupW * Px), ch = Mathf.CeilToInt(Fh * Px);
        var echoRamp = MakeSprite(cw, ch, CupSdf, u => 0.78f * Mathf.Pow(1f - u, 1.3f));
        var echoFlat = MakeSprite(cw, ch, CupSdf, u => 0.30f);
        for (int side = 0; side < 2; side++)
        {
            float s = side == 0 ? -1f : 1f;
            for (int j = 0; j < 2; j++)
            {
                var e = NewImage("Echo", mark, j == 0 ? echoRamp : echoFlat);
                Place(e.rectTransform, s * (R - CupW / 2f + (j + 1) * (CupW + EchoGap)), FY + Fh / 2f, CupW, Fh, s);
                e.color = WithA(Accent, 0f);
                echoes[side * 2 + j] = e;
            }
        }

        var house = MakeSprite(Mathf.CeilToInt(Hw * Px), Mathf.CeilToInt(Hh * Px),
            (x, y) => RRect(x, y, Hw / 2f, Hh / 2f, Hw / 2f, Hh / 2f, Hr), null);
        var foam = MakeSprite(Mathf.CeilToInt(Fw * Px), Mathf.CeilToInt(Fh * Px),
            (x, y) => RRect(x, y, Fw / 2f, Fh / 2f, Fw / 2f, Fh / 2f, Fw / 2f), null);
        var slider = MakeSprite(Mathf.CeilToInt(Sw * Px), Mathf.CeilToInt(Sh * Px),
            (x, y) => RRect(x, y, Sw / 2f, Sh / 2f, Sw / 2f, Sh / 2f, Sr), null);
        for (int side = 0; side < 2; side++)
        {
            float s = side == 0 ? -1f : 1f;
            housings[side] = NewImage("Housing", mark, house);
            Place(housings[side].rectTransform, s * (R - Hw / 2f), HY + Hh / 2f, Hw, Hh, 1f);
            foams[side] = NewImage("Foam", mark, foam);
            Place(foams[side].rectTransform, s * (R - Hw - Gap - Fw / 2f), FY + Fh / 2f, Fw, Fh, 1f);
            legs[side] = NewImage("Leg", mark, null);
            Place(legs[side].rectTransform, s * R, BandY + LegH / 2f, Tb, LegH, 1f);
            sliders[side] = NewImage("Slider", mark, slider);
            Place(sliders[side].rectTransform, s * R, SY + Sh / 2f, Sw, Sh, 1f);
        }

        // the steel band: the top half of a ring, revealed left to right
        float bw = 2f * R + Tb, bh = R + Tb / 2f;
        var ring = MakeSprite(Mathf.CeilToInt(bw * Px), Mathf.CeilToInt(bh * Px), (x, y) =>
        {
            float dx = x - bw / 2f, dy = y;
            return Mathf.Abs(Mathf.Sqrt(dx * dx + dy * dy) - R) - Tb / 2f;
        }, null);
        band = NewImage("Band", mark, ring);
        Place(band.rectTransform, 0f, BandY - bh / 2f, bw, bh, 1f);
        band.type = Image.Type.Filled;
        band.fillMethod = Image.FillMethod.Radial180;
        band.fillOrigin = (int)Image.Origin180.Bottom;
        band.fillClockwise = true;
        band.fillAmount = 0f;

        // type: L / R in Plex Mono everywhere; the headline in Bayon's role, its line in Source Serif's (the language's faces)
        var mono = Resources.Load<Font>("Fonts/IBMPlexMono-Medium");
        var bayon = Resources.Load<Font>("Fonts/Bayon-Regular");
        var serif = Resources.Load<Font>("Fonts/SourceSerif4-Variable");
        var lang = FrontRoomsLanguage.Current;
        var headFont = bayon;
        var headScale = 1f;
        if (lang != null && lang.LabelFace != null)
        {
            var f = Resources.Load<Font>(lang.LabelFace);
            if (f != null) { headFont = f; headScale = lang.LabelScale; }
        }
        var lineFont = FrontRoomsLanguage.TextFaceOf(lang, serif);
        for (int side = 0; side < 2; side++)
        {
            float s = side == 0 ? -1f : 1f;
            var t = NewText(side == 0 ? "L" : "R", mark, mono, Mathf.RoundToInt(0.028f * RefH), TextAnchor.MiddleCenter);
            t.text = side == 0 ? "L" : "R";
            var rt = t.rectTransform;
            rt.anchorMin = rt.anchorMax = rt.pivot = new Vector2(0.5f, 0.5f);
            rt.anchoredPosition = new Vector2(s * (R - CupW / 2f) * MarkH, -(FY + Fh + 0.09f) * MarkH);
            labels[side] = t;
        }
        int headSize = Mathf.RoundToInt(0.058f * RefH / 0.70f * headScale);
        headY = MarkCy + 0.60f * MarkH + 0.06f * RefH - 0.012f * RefH;
        head = NewText("Head", contentGo.transform, headFont, headSize, TextAnchor.UpperCenter);
        head.text = FrontRoomsLanguage.T("PLAY WITH HEADPHONES");
        line = NewText("Line", contentGo.transform, lineFont, Mathf.RoundToInt(0.032f * RefH), TextAnchor.UpperCenter);
        line.text = FrontRoomsLanguage.T("Best experienced with headphones.");
        line.rectTransform.anchoredPosition = new Vector2(0f, -(headY + headSize * 1.06f + 0.012f * RefH));
        Pose(0f);
    }

    static Image NewImage(string name, Transform parent, Sprite sprite)
    {
        var go = new GameObject(name, typeof(RectTransform));
        go.transform.SetParent(parent, false);
        var image = go.AddComponent<Image>();
        image.sprite = sprite;
        image.raycastTarget = false;
        image.color = Paper;
        return image;
    }

    static Text NewText(string name, Transform parent, Font font, int size, TextAnchor align)
    {
        var go = new GameObject(name, typeof(RectTransform));
        go.transform.SetParent(parent, false);
        var t = go.AddComponent<Text>();
        t.font = font != null ? font : Resources.GetBuiltinResource<Font>("LegacyRuntime.ttf");
        t.fontSize = size;
        t.alignment = align;
        t.horizontalOverflow = HorizontalWrapMode.Overflow;
        t.verticalOverflow = VerticalWrapMode.Overflow;
        t.supportRichText = false;
        t.raycastTarget = false;
        t.color = WithA(Paper, 0f);
        var rt = t.rectTransform;
        rt.anchorMin = rt.anchorMax = new Vector2(0.5f, 1f);
        rt.pivot = new Vector2(0.5f, 1f);
        rt.sizeDelta = new Vector2(1800f, size * 1.5f);
        return t;
    }

    // centre (x, y) and size in mark units, y downward as in the design; scaleX -1 mirrors a left-side sprite
    static void Place(RectTransform rt, float x, float y, float w, float h, float scaleX)
    {
        rt.anchorMin = rt.anchorMax = rt.pivot = new Vector2(0.5f, 0.5f);
        rt.anchoredPosition = new Vector2(x * MarkH, -y * MarkH);
        rt.sizeDelta = new Vector2(w * MarkH, h * MarkH);
        rt.localScale = new Vector3(scaleX, 1f, 1f);
    }

    // the left cup in texture units (y up): housing on the outside, a hairline, then the foam pad
    static float CupSdf(float x, float y)
    {
        var housing = RRect(x, y, Hw / 2f, Fh / 2f, Hw / 2f, Hh / 2f, Hr);
        var pad = RRect(x, y, Hw + Gap + Fw / 2f, Fh / 2f, Fw / 2f, Fh / 2f, Fw / 2f);
        return Mathf.Min(housing, pad);
    }

    static float RRect(float px, float py, float cx, float cy, float hw, float hh, float r)
    {
        float qx = Mathf.Abs(px - cx) - (hw - r), qy = Mathf.Abs(py - cy) - (hh - r);
        float ox = Mathf.Max(qx, 0f), oy = Mathf.Max(qy, 0f);
        return Mathf.Sqrt(ox * ox + oy * oy) + Mathf.Min(Mathf.Max(qx, qy), 0f) - r;
    }

    // a white sprite from a distance field in mark units, antialiased over one texture pixel; ramp(u) scales alpha across x
    static Sprite MakeSprite(int w, int h, System.Func<float, float, float> sdf, System.Func<float, float> ramp)
    {
        w = Mathf.Max(2, w);
        h = Mathf.Max(2, h);
        var tex = new Texture2D(w, h, TextureFormat.RGBA32, false) { wrapMode = TextureWrapMode.Clamp, filterMode = FilterMode.Bilinear };
        var px = new Color32[w * h];
        for (int y = 0; y < h; y++)
        {
            for (int x = 0; x < w; x++)
            {
                float d = sdf((x + 0.5f) / Px, (y + 0.5f) / Px) * Px;
                float a = Mathf.Clamp01(0.5f - d);
                if (ramp != null) a *= ramp((x + 0.5f) / w);
                px[y * w + x] = new Color32(255, 255, 255, (byte)Mathf.RoundToInt(a * 255f));
            }
        }
        tex.SetPixels32(px);
        tex.Apply(false, true);
        return Sprite.Create(tex, new Rect(0f, 0f, w, h), new Vector2(0.5f, 0.5f), 100f);
    }

    // ------------------------------------------------------------------ run
    IEnumerator Run()
    {
        // the ink comes up as the boot curtain starts to lift (nothing sounds under the curtain)
        float from = Time.unscaledTime;
        var sawHeld = false;
        while (Time.unscaledTime - from < 90f)
        {
            if (FrontRoomsCurtainSilence.Held)
            {
                sawHeld = true;
                if (FrontRoomsCurtainSilence.Level < 0.99f) break;
            }
            else if (sawHeld || Time.unscaledTime - from > 4f) break;
            yield return null;
        }
        for (float a = 0f; a < 1f; a += Time.unscaledDeltaTime / 0.25f)
        {
            group.alpha = a;
            yield return null;
        }
        group.alpha = 1f;
        // the check starts once the sound is all the way in
        from = Time.unscaledTime;
        while (FrontRoomsCurtainSilence.Held && Time.unscaledTime - from < 3f) yield return null;

        float t0 = Time.unscaledTime;
        var hits = new[] { HitL0, HitL1, HitR0, HitR1, HitC };
        int fired = 0;
        while (true)
        {
            float t = Time.unscaledTime - t0;
            while (fired < hits.Length && t >= hits[fired]) Sound(fired++);
            Pose(t);
            if (t >= TEnd) break;
            yield return null;
        }
        for (float a = 1f; a > 0f; a -= Time.unscaledDeltaTime / TReveal)
        {
            group.alpha = a;
            yield return null;
        }
        group.alpha = 0f;
        yield return null;
        Destroy(gameObject);
    }

    // existing events only: the Relay's steps 2.5 m to the listener's left, then right; a far door in the centre
    static void Sound(int i)
    {
        try
        {
            if (i == 4)
            {
                FrontRoomsFmod.OneShot2D(SoundIds.FarDoorSlam);
                return;
            }
            var game = FindAnyObjectByType<FrontRooms3DGame>();
            var cam = game != null ? game.GetComponentInChildren<Camera>(true) : Camera.main;
            if (cam == null) return;
            float side = i < 2 ? -1f : 1f;
            var at = cam.transform.position + cam.transform.right * (2.5f * side);
            FrontRoomsFmod.OneShot(SoundIds.RelayFootstep, at,
                SoundIds.Param.RelayGait, (float)SoundIds.RelayGait.Walk, SoundIds.Param.Occlusion, 0f,
                SoundIds.Param.Dampness, 0.4f, 0f, SoundIds.Param.PathGain, 1f, SoundIds.Param.Behind, 0f);
        }
        catch (System.Exception e) { Debug.LogWarning("[HeadphonesCard] sound: " + e.Message); }
    }

    void Pose(float t)
    {
        content.alpha = Master(t);
        band.fillAmount = EaseIo((t - 0.05f) / 0.40f);
        for (int side = 0; side < 2; side++)
        {
            float ts = side == 0 ? 0.05f : 0.45f;
            float tp = side == 0 ? 0.10f : 0.45f;
            float part = Part(t, ts);
            legs[side].color = WithA(Paper, part);
            sliders[side].color = WithA(Paper, part);
            housings[side].color = WithA(Paper, Part(t, tp + 0.06f));
            float lit = Lit(t, side);
            foams[side].color = WithA(Color.Lerp(Paper, Accent, lit), Part(t, tp + 0.12f));
            for (int j = 0; j < 2; j++) echoes[side * 2 + j].color = WithA(Accent, EchoAlpha(t, side, j) * lit);
            float la = (0.30f + 0.70f * lit) * EaseOut((t - 0.35f) / 0.4f) * (1f - Final(t));
            labels[side].color = WithA(Paper, la);
        }
        float x = EaseOut((t - HitC - 0.05f) / 0.22f);
        head.color = WithA(Paper, x);
        head.rectTransform.anchoredPosition = new Vector2(0f, -(headY + (1f - x) * 0.018f * RefH));
        line.color = WithA(Paper, 0.78f * EaseOut((t - HitC - 0.25f) / 0.22f));
    }

    // ------------------------------------------------------------------ timing
    static float Clamp01(float x) => Mathf.Clamp01(x);
    static float EaseOut(float x) { x = Clamp01(x); return 1f - (1f - x) * (1f - x) * (1f - x); }
    static float EaseIo(float x) { x = Clamp01(x); return x * x * (3f - 2f * x); }
    static float Part(float t, float t0) => Clamp01((t - t0) / 0.08f);
    static float Final(float t) => EaseIo((t - HitC) / 0.10f);
    static float Master(float t) => 1f - EaseIo((t - TOut) / (TEnd - TOut));

    static float Window(float t, float a, float b)
    {
        const float fin = 0.06f, fout = 0.25f;
        if (t < a || t > b + fout) return 0f;
        if (t < a + fin) return (t - a) / fin;
        if (t <= b) return 1f;
        return 1f - (t - b) / fout;
    }

    static float Lit(float t, int side)
    {
        float h0 = side == 0 ? HitL0 : HitR0, h1 = side == 0 ? HitL1 : HitR1;
        return Mathf.Max(Window(t, h0, h1 + 0.30f), Final(t));
    }

    // echo j (0 nearest the cup) appears in place j steps after each hit, then decays; both stay at the end
    static float EchoAlpha(float t, int side, int j)
    {
        float d = 0.06f * (j + 1);
        if (t >= HitC) return EaseIo((t - HitC - d) / 0.07f);
        float h0 = side == 0 ? HitL0 : HitR0, h1 = side == 0 ? HitL1 : HitR1, best = 0f;
        for (int k = 0; k < 2; k++)
        {
            float x = t - (k == 0 ? h0 : h1) - d;
            if (x >= 0f) best = Mathf.Max(best, Clamp01(x / 0.07f) * Mathf.Exp(-Mathf.Max(0f, x - 0.07f) / 0.45f));
        }
        return best;
    }

    static Color WithA(Color c, float a)
    {
        c.a = a;
        return c;
    }
}
