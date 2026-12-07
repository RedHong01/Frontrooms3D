using System;
using System.Collections;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.UIElements;

/// <summary>
/// A scene's loading curtain (title-time loading L3; Red, 2026-12-05 03:28 + 03:29 in 交互设计's chat: the yellow wordmark on black
/// while the game cannot show its first real frame, "apply it to every scene, also in the Unity Editor while shaders load").
///
/// The same picture as FrontRooms3D's startup curtain (FrontRooms3DGame.UpdateStartupCurtain): black, with the title's vector wordmark
/// in the brand yellow (#F4DF3B, RULES 9) in the title logo's place and size. Once the scene is ready (its shaders compiled,
/// FrontRoomsShaderPrewarm.SceneShadersReady; the shader warm-up done, FrontRoomsShaderPrewarm.Done; and every condition a scene
/// script added with AddCondition), the black eases out over 0.6 s while the wordmark turns white, and the curtain is gone. While
/// it waits, every camera of the scene draws nothing, so nothing compiles in the foreground.
///
/// Title-first (技术美术's hooks, 12-05 08:23; Red 03:29: play while the rest keeps loading): while it is up, the scene's main camera
/// compiles its draws asynchronously behind the black (FrontRoomsShaderPrewarm.EditorAsyncCamera), the background pump holds the
/// scene's other variants (EditorHoldPump), and every other camera draws nothing; it lifts after a few frames with nothing
/// compiling (and every AddCondition true), and the rest compiles during play.
///
/// Use: put one on any GameObject of a scene (its owner's call). It implements IFrontRoomsShaderCurtain, so the Editor's Play gate
/// enters Play at once for that scene and compiles its shaders in the background (FrontRoomsShaderPrecompile). In players, and in
/// the Editor when the scene's shaders are already compiled, it does nothing. FrontRooms3D keeps its own curtain (the same wait and
/// the same silence). While it is up nothing of the scene sounds (Red, 2026-12-05 10:30:30 in 交互设计's chat: no sound under the
/// black and the yellow wordmark, only once the rooms appear): FrontRoomsCurtainSilence follows its ease, so the sound comes in with
/// the picture. Nothing here makes sound.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsLoadingCurtain : MonoBehaviour, IFrontRoomsShaderCurtain
{
    /// <summary>The brand yellow (RULES 9, #F4DF3B), as on FrontRooms3D's startup curtain.</summary>
    public static readonly Color WordmarkYellow = new Color(244f / 255f, 223f / 255f, 59f / 255f, 1f);

    /// <summary>The ease out, as FrontRooms3D's StartupCurtainSeconds (平面视觉 is paused by Red: today's timing holds).</summary>
    public const float EaseSeconds = .6f;

    /// <summary>The longest the curtain waits for the view's own variants to compile; logged when it does.</summary>
    public const float WaitCapSeconds = 90f;

    readonly List<Func<bool>> conditions = new List<Func<bool>>();
    readonly Dictionary<Camera, int> hiddenCameras = new Dictionary<Camera, int>();
    Camera asyncCamera;
    bool holding;
    GameObject host;
    PanelSettings panelSettings;
    VisualElement black;
    Image wordmark;
    bool lifting;

    /// <summary>True while the curtain is up (waiting or easing out).</summary>
    public bool Showing => host != null;

    /// <summary>One more readiness condition for this scene (true = ready); the curtain lifts only when all of them are true.</summary>
    public void AddCondition(Func<bool> ready)
    {
        if (ready != null) conditions.Add(ready);
    }

    void Awake()
    {
        if (!Application.isPlaying) return;
        if (FrontRoomsShaderPrewarm.SceneShadersReady)
        {
            enabled = false;
            return;
        }
        Build();
        asyncCamera = Camera.main;
        FrontRoomsShaderPrewarm.EditorAsyncCamera = asyncCamera;
        FrontRoomsShaderPrewarm.EditorHoldPump = true;
        holding = true;
        HideCameras();
        StartCoroutine(Run());
    }

    IEnumerator Run()
    {
        var from = Time.realtimeSinceStartup;
        var quiet = 0;
        while (Time.realtimeSinceStartup - from < WaitCapSeconds && (quiet < 3 || !ConditionsMet()))
        {
            HideCameras();
            yield return null;
            quiet = FrontRoomsShaderPrewarm.AnythingCompiling ? 0 : quiet + 1;
        }
        var shadersMs = (Time.realtimeSinceStartup - from) * 1000f;
        Release();
        RestoreCameras();
        Debug.Log("[FrontRooms] LOADING CURTAIN · " + gameObject.scene.name + " · the view's shaders " + shadersMs.ToString("0") + " ms"
            + (quiet >= 3 ? "" : " (cap)") + " · lifting; the rest compiles during play");
        lifting = true;
        var t = 1f;
        while (t > 0f)
        {
            t = Mathf.MoveTowards(t, 0f, Time.unscaledDeltaTime / EaseSeconds);
            Apply(t * t * (3f - 2f * t));
            yield return null;
        }
        TearDown();
    }

    bool ConditionsMet()
    {
        for (var i = 0; i < conditions.Count; i++)
        {
            bool ok;
            try { ok = conditions[i](); }
            catch (Exception e) { Debug.LogException(e); ok = true; }
            if (!ok) return false;
        }
        return true;
    }

    // The black's opacity, the wordmark's yellow and the silence, on one ease (1 = up, yellow, silent; 0 = gone, white, heard).
    void Apply(float eased)
    {
        if (black != null) black.style.opacity = eased;
        if (wordmark != null)
        {
            wordmark.tintColor = Color.Lerp(Color.white, WordmarkYellow, eased);
            wordmark.style.opacity = eased > 0f ? 1f : 0f;
        }
        FrontRoomsCurtainSilence.Set(this, eased);
    }

    // The hold on the Editor's pump and its async camera, let go once (players ignore both).
    void Release()
    {
        if (!holding) return;
        holding = false;
        if (FrontRoomsShaderPrewarm.EditorAsyncCamera == asyncCamera) FrontRoomsShaderPrewarm.EditorAsyncCamera = null;
        FrontRoomsShaderPrewarm.EditorHoldPump = false;
    }

    // While waiting every camera but the main one draws nothing (cameras made later are caught on the next frame); the main one
    // draws the scene with its variants compiling asynchronously behind the black.
    void HideCameras()
    {
        if (lifting) return;
        foreach (var c in Camera.allCameras)
        {
            if (c == null || c == asyncCamera || hiddenCameras.ContainsKey(c)) continue;
            hiddenCameras[c] = c.cullingMask;
            c.cullingMask = 0;
        }
    }

    void RestoreCameras()
    {
        foreach (var pair in hiddenCameras)
            if (pair.Key != null && pair.Key.cullingMask == 0) pair.Key.cullingMask = pair.Value;
        hiddenCameras.Clear();
    }

    // The overlay: its own panel above everything, the title's lockup geometry (FrontRooms3DGame.BuildVectorLogo: a 965 x 192
    // lockup centred, the complete wordmark at (8, 17.6) at its native size; desktop 1920 x 1080 scaled 0.75, handheld points 540 wide).
    void Build()
    {
        host = new GameObject("FrontRooms loading curtain");
        host.transform.SetParent(transform, false);
        var document = host.AddComponent<UIDocument>();
        panelSettings = ScriptableObject.CreateInstance<PanelSettings>();
        panelSettings.themeStyleSheet = ScriptableObject.CreateInstance<ThemeStyleSheet>();
        panelSettings.clearColor = false;
        panelSettings.clearDepthStencil = false;
        var handheld = FrontRoomsHandheld.Active;
        panelSettings.scaleMode = handheld ? PanelScaleMode.ConstantPixelSize : PanelScaleMode.ScaleWithScreenSize;
        if (handheld) panelSettings.scale = FrontRoomsHandheld.PointScale;
        panelSettings.referenceResolution = handheld ? new Vector2Int(874, 402) : new Vector2Int(1920, 1080);
        panelSettings.screenMatchMode = PanelScreenMatchMode.MatchWidthOrHeight;
        panelSettings.match = .5f;
        panelSettings.sortingOrder = 1000;
        document.panelSettings = panelSettings;
        var root = document.rootVisualElement;
        if (root == null) return;
        root.pickingMode = PickingMode.Ignore;
        root.style.position = Position.Absolute;
        root.style.left = 0f;
        root.style.top = 0f;
        root.style.width = Length.Percent(100);
        root.style.height = Length.Percent(100);
        black = new VisualElement { name = "Loading curtain" };
        black.style.position = Position.Absolute;
        black.style.left = 0f;
        black.style.top = 0f;
        black.style.width = Length.Percent(100);
        black.style.height = Length.Percent(100);
        black.style.backgroundColor = Color.black;
        black.pickingMode = PickingMode.Ignore;
        root.Add(black);
        var asset = Resources.Load<VectorImage>("Brand/FrontRoomsLogo_Left");
        if (asset != null)
        {
            var lockup = new VisualElement { name = "Loading curtain lockup" };
            lockup.style.position = Position.Absolute;
            lockup.style.left = Length.Percent(50);
            lockup.style.top = Length.Percent(50);
            lockup.style.width = 965f;
            lockup.style.height = 192f;
            lockup.style.marginLeft = -482.5f;
            lockup.style.marginTop = -96f;
            var scale = handheld ? 540f / 965f : .75f;
            lockup.style.scale = new Scale(new Vector3(scale, scale, 1f));
            lockup.style.overflow = Overflow.Hidden;
            lockup.pickingMode = PickingMode.Ignore;
            wordmark = new Image { name = "Loading curtain wordmark", vectorImage = asset };
            wordmark.scaleMode = ScaleMode.StretchToFill;
            wordmark.style.position = Position.Absolute;
            wordmark.style.left = 8f;
            wordmark.style.top = 17.6f;
            wordmark.style.width = asset.width;
            wordmark.style.height = asset.height;
            wordmark.pickingMode = PickingMode.Ignore;
            lockup.Add(wordmark);
            root.Add(lockup);
        }
        Apply(1f);
    }

    void TearDown()
    {
        Release();
        RestoreCameras();
        FrontRoomsCurtainSilence.Set(this, 0f);
        if (host != null) Destroy(host);
        host = null;
        if (panelSettings != null)
        {
            if (panelSettings.themeStyleSheet != null) Destroy(panelSettings.themeStyleSheet);
            Destroy(panelSettings);
        }
        panelSettings = null;
        black = null;
        wordmark = null;
        enabled = false;
    }

    void OnDisable()
    {
        if (host != null) TearDown();
    }
}
