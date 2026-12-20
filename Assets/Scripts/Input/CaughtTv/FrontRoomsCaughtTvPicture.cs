using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;
using UnityEngine.UI;

/// <summary>
/// What the player was seeing, kept, and the quad that shows it (a part of <see cref="FrontRoomsCaughtTv"/>). The game camera's frame is copied as
/// URP hands it over, after post and grain, before the overlay canvases: the very picture that stood there. (A render of the world by another
/// camera or into a texture misses the air, the phone and the held key.) First the exact copy; then, under it, one wider frame of the same camera,
/// because the pane in the set is larger than the screen at first. The quad covers the whole screen: the copy, pixel for pixel, then the
/// stage's picture.
/// </summary>
internal sealed class FrontRoomsCaughtTvPicture
{
    const string ShaderName = "Hidden/FrontRooms/CaughtTvScreen";
    // The pane shows the wide frame's middle smaller than the screen: more lines than this would not be seen.
    const int WideLines = 1440;
    static readonly int CopyId = Shader.PropertyToID("_Copy"), StageId = Shader.PropertyToID("_Stage"), MixId = Shader.PropertyToID("_Mix"),
        TickId = Shader.PropertyToID("_Tick"), ColourId = Shader.PropertyToID("_Colour");

    Camera view;
    UniversalAdditionalCameraData data;
    readonly Material mat;
    readonly GameObject canvasObject;
    readonly RawImage quad;
    RenderTexture copy, wide, into;
    bool asking, widened, covered, post;
    float fov;
    int mask;

    /// <summary>The game camera drew the frame that was asked for last.</summary>
    internal bool Taken { get; private set; }

    /// <summary>The wide frame: sRGB, the frame's own aspect, mips.</summary>
    internal Texture Wide => wide;

    /// <summary>The quad, unseen, and the two pictures' targets. Null, with one warning, when the shader or a target is missing.</summary>
    internal static FrontRoomsCaughtTvPicture Build(Transform parent, Camera view, Vector2Int frame)
    {
        var shader = Shader.Find(ShaderName);
        if (view == null || shader == null || !shader.isSupported)
        {
            Debug.LogWarning("[caught tv] " + (view == null ? "no game camera" : "no shader " + ShaderName) + ": today's card stays");
            return null;
        }
        var p = new FrontRoomsCaughtTvPicture(parent, view, shader);
        var part = Mathf.Min(1f, WideLines / (float)frame.y);
        p.copy = Target("Caught TV copy", frame.x, frame.y, false);
        p.wide = Target("Caught TV wide frame", Mathf.RoundToInt(frame.x * part), Mathf.RoundToInt(frame.y * part), true);
        if (p.copy != null && p.wide != null) return p;
        p.Dispose();
        Debug.LogWarning("[caught tv] no target for a " + frame.x + " x " + frame.y + " frame: today's card stays");
        return null;
    }

    FrontRoomsCaughtTvPicture(Transform parent, Camera view, Shader shader)
    {
        this.view = view;
        view.TryGetComponent(out data);
        mat = new Material(shader) { name = "Caught TV screen" };
        canvasObject = new GameObject("Caught TV picture");
        canvasObject.transform.SetParent(parent, false);
        var canvas = canvasObject.AddComponent<Canvas>();
        canvas.renderMode = RenderMode.ScreenSpaceOverlay;
        canvas.sortingOrder = FrontRoomsCaughtTv.ScreenOrder;
        quad = new GameObject("Picture").AddComponent<RawImage>();
        quad.transform.SetParent(canvasObject.transform, false);
        quad.material = mat;
        quad.raycastTarget = false;
        var rect = quad.rectTransform;
        rect.anchorMin = Vector2.zero;
        rect.anchorMax = Vector2.one;
        rect.offsetMin = rect.offsetMax = Vector2.zero;
        quad.enabled = false;
    }

    static RenderTexture Target(string name, int width, int height, bool mips)
    {
        var t = new RenderTexture(Mathf.Max(1, width), Mathf.Max(1, height), 0, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB)
        {
            name = name, useMipMap = mips, autoGenerateMips = false, wrapMode = TextureWrapMode.Clamp,
            filterMode = mips ? FilterMode.Trilinear : FilterMode.Bilinear, anisoLevel = mips ? 8 : 1,
        };
        if (t.Create()) return t;
        Kill(t);
        return null;
    }

    /// <summary>The frame the game camera draws next, as it is.</summary>
    internal void TakeCopy() => Ask(copy);

    /// <summary>The quad stands with the copy from this frame on, and under it the game camera draws one frame at <paramref name="wideFov"/>.</summary>
    internal void TakeWide(float wideFov)
    {
        mat.SetTexture(CopyId, copy);
        quad.enabled = true;
        fov = view.fieldOfView;
        widened = true;
        view.fieldOfView = wideFov;
        Ask(wide);
    }

    void Ask(RenderTexture target)
    {
        into = target;
        Taken = false;
        if (!asking) CameraCaptureBridge.AddCaptureAction(view, OnDrawn);
        asking = true;
    }

    // Recorded with the game camera's frame.
    void OnDrawn(RenderTargetIdentifier drawn, CommandBuffer cmd)
    {
        cmd.Blit(drawn, into);
        if (into.useMipMap) cmd.GenerateMips(into);
        Taken = true;
    }

    /// <summary>The game camera's own field of view again, and nothing more is taken. (The table of capture actions is static: one left in it
    /// would keep us alive.)</summary>
    internal void LetGo()
    {
        if (asking) CameraCaptureBridge.RemoveCaptureAction(view, OnDrawn);
        if (widened && view != null) view.fieldOfView = fov;
        asking = widened = false;
    }

    // ---- the way back (FrontRoomsCaughtTvReturn)

    /// <summary>The scene reloaded under the quad: this is the game camera now. It draws its world; the quad stays over it.</summary>
    internal void Rebind(Camera camera)
    {
        LetGo();
        covered = false;
        view = camera;
        view.TryGetComponent(out data);
    }

    /// <summary>In every frame: the game camera draws at <paramref name="wideFov"/>, and <see cref="Wide"/> is its last frame, live.</summary>
    internal void Feed(float wideFov)
    {
        fov = view.fieldOfView;
        widened = true;
        view.fieldOfView = wideFov;
        if (!asking || into != wide) Ask(wide);
    }

    /// <summary>The wide frame is being fed; with <see cref="Taken"/>, at least one has come.</summary>
    internal bool Feeding => asking && into == wide;

    /// <summary>Before the game's next Update: its own field of view.</summary>
    internal void Unfeed()
    {
        if (widened && view != null) view.fieldOfView = fov;
        widened = false;
    }

    /// <summary>In every frame: the game's own frame into the copy, live. False when there is no target for it.</summary>
    internal bool TakeLive(Vector2Int frame)
    {
        if (copy == null) copy = Target("Caught TV copy", frame.x, frame.y, false);
        if (copy == null) return false;
        if (!asking || into != copy) Ask(copy);
        return true;
    }

    /// <summary>The quad on the way back: <paramref name="mix"/> 1 the stage's picture .. 0 the copy; <paramref name="colour"/> how much of its colour the
    /// stage's picture shows.</summary>
    internal void ShowBack(Texture stage, float mix, float colour, float since)
    {
        mat.SetTexture(StageId, stage);
        if (copy != null) mat.SetTexture(CopyId, copy);
        mat.SetFloat(MixId, mix);
        mat.SetFloat(ColourId, colour);
        mat.SetFloat(TickId, Mathf.Floor(since * 30f));
    }

    /// <summary>The quad: <paramref name="mix"/> 0 the copy .. 1 the stage's picture. The game camera draws no world from here on.</summary>
    internal void Show(Texture stage, float mix, float since)
    {
        mat.SetTexture(StageId, stage);
        mat.SetFloat(MixId, mix);
        mat.SetFloat(TickId, Mathf.Floor(since * 30f));
        if (!covered) Cover();
        if (mix < 1f || copy == null) return;
        mat.SetTexture(CopyId, null);
        Free(ref copy);
    }

    // Both pictures are taken and the quad hides every pixel of the game camera: it would draw the frozen world for nothing. It stays on, as URP
    // draws the overlay canvases with it and half the game asks for Camera.main.
    void Cover()
    {
        covered = true;
        mask = view.cullingMask;
        view.cullingMask = 0;
        if (data == null) return;
        post = data.renderPostProcessing;
        data.renderPostProcessing = false;
    }

    /// <summary>The game camera as it was; the quad and the pictures gone, in this very frame.</summary>
    internal void Dispose()
    {
        LetGo();
        if (covered && view != null) view.cullingMask = mask;
        if (covered && data != null) data.renderPostProcessing = post;
        covered = false;
        if (canvasObject != null) canvasObject.SetActive(false);
        Kill(canvasObject);
        Kill(mat);
        Free(ref copy);
        Free(ref wide);
    }

    static void Free(ref RenderTexture t)
    {
        if (t != null) t.Release();
        Kill(t);
        t = null;
    }

    static void Kill(Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) Object.Destroy(o);
        else Object.DestroyImmediate(o);
    }
}
