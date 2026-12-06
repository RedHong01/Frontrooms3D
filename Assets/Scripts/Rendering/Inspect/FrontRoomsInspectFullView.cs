using UnityEngine;
using UnityEngine.UI;

/// <summary>
/// The full view's mask (Red 2026-10-30: "如果再点一次，用户可以直接看到full bleed的只有显示内容的版本，而不是带有四周环境"): four plain
/// bands around the content, so a second tap on a close-up shows what is displayed and none of the room around it. The
/// camera does the framing (FrontRoomsInspect.ToggleFullView); the bands follow the content's rect on screen every frame, on a
/// screen-space canvas under every HUD canvas, so BACK stays on top. Nothing is built until the first full view.
///
/// ESC 2 (Red 2026-12-05 18:43:46; settings_motion/esc/design/DESIGN.md section 11 rules 1 and 4, the inspect row's "its dim"): the
/// bands are the close-up's backdrop, timed as the glass of 设置菜单's desktop sheet (FrontRoomsDesktopSettingsView f7013a46,
/// GlassAt, GlassS .32). In: from where they stand to whole, alpha OutCubic(t / 0.32), the clock a frame early (t = 1/60 s at
/// most on the press frame), so the press already answers. Out (BACK, the second tap, the close-up closing): held on the press
/// frame, then a0 (1 - u / 0.32)^2.5, clear at 0.32 s, inside the camera's 0.40 s return. A press mid-fade turns them round
/// from where they stand. The same under Reduce Motion (nothing here moves; the camera's framing is the close-up's own). Their
/// places, colour and order are as before; they still hug the content's rect while the camera travels.
/// </summary>
public static class FrontRoomsInspectFullView
{
    const float BackdropSeconds = .32f;
    static readonly Color32 BandColour = new Color32(10, 10, 10, 255);

    static Canvas canvas;
    static readonly RectTransform[] bands = new RectTransform[4];
    static readonly Image[] images = new Image[4];
    static float alpha;
    // The backdrop's fade: rising or lifting, from alpha `from`, `since` seconds on the inspect clock; -1 at rest.
    static bool rising;
    static float from, since = -1f;

    /// <summary>The mask shows (the harness reads it).</summary>
    public static bool Showing => canvas != null && canvas.enabled;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void Reset()
    {
        canvas = null;
        alpha = 0f;
        rising = false;
        from = 0f;
        since = -1f;
    }

    /// <summary>Once per frame, after the cameras moved (FrontRoomsInspect.LateTick, the inspect clock).</summary>
    public static void Tick(float dt)
    {
        if (!FrontRoomsInspect.Active)
        {
            // No close-up, no content rect: nothing to mask (the canvas went off here before too), and none fades on unseen.
            rising = false;
            alpha = 0f;
            since = -1f;
        }
        else
        {
            var want = FrontRoomsInspect.FullView;
            if (want != rising)
            {
                rising = want;
                from = alpha;
                since = want ? Mathf.Min(dt, 1f / 60f) : 0f;
            }
            else if (since >= 0f) since += dt;
            if (since >= 0f)
            {
                var t = since / BackdropSeconds;
                if (t >= 1f) { alpha = rising ? 1f : 0f; since = -1f; }
                else if (rising) { var u = 1f - t; alpha = from + (1f - from) * (1f - u * u * u); }
                else alpha = from * Mathf.Pow(1f - t, 2.5f);
            }
        }
        var r = alpha > 0f ? FrontRoomsInspect.ContentViewportRect : default;
        if (alpha <= 0f || r.width <= 0f)
        {
            if (canvas != null && canvas.enabled) canvas.enabled = false;
            return;
        }
        Ensure();
        Place(0, Vector2.zero, new Vector2(Mathf.Clamp01(r.xMin), 1f));
        Place(1, new Vector2(Mathf.Clamp01(r.xMax), 0f), Vector2.one);
        Place(2, new Vector2(Mathf.Clamp01(r.xMin), 0f), new Vector2(Mathf.Clamp01(r.xMax), Mathf.Clamp01(r.yMin)));
        Place(3, new Vector2(Mathf.Clamp01(r.xMin), Mathf.Clamp01(r.yMax)), new Vector2(Mathf.Clamp01(r.xMax), 1f));
        Color c = BandColour;
        c.a = alpha;
        foreach (var image in images) image.color = c;
        if (!canvas.enabled) canvas.enabled = true;
    }

    static void Place(int i, Vector2 min, Vector2 max)
    {
        bands[i].anchorMin = min;
        bands[i].anchorMax = max;
    }

    static void Ensure()
    {
        if (canvas != null) return;
        var go = new GameObject("FrontRooms close-up full view");
        Object.DontDestroyOnLoad(go);
        canvas = go.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = FrontRoomsInspectTerminal.SurroundSortingOrder;
        for (var i = 0; i < 4; i++)
        {
            var band = new GameObject("band", typeof(RectTransform), typeof(Image));
            band.transform.SetParent(go.transform, false);
            bands[i] = (RectTransform)band.transform;
            bands[i].offsetMin = bands[i].offsetMax = Vector2.zero;
            images[i] = band.GetComponent<Image>();
            images[i].raycastTarget = false;
        }
    }
}
