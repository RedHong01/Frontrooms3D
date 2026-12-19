using System;
using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.Rendering.Universal;

/// <summary>
/// Where the back feed's camera stands. Follow: behind the player's eye (flat), above it and to its right, lagging like a camera
/// on someone's shoulder. Fixed: a set place and aim (a security camera in a corner); with <see cref="servo"/> it turns slowly to
/// keep the player's head in frame (at most <see cref="FrontRoomsBackFeed.ServoDegreesPerSecond"/>), never faster.
/// </summary>
public struct BackFeedPose
{
    public bool follow;
    /// <summary>Follow: metres behind the eye (flat), above it, and to its right.</summary>
    public float back, up, side;
    /// <summary>Fixed: the camera's world position and its rest aim.</summary>
    public Vector3 position;
    public Quaternion rotation;
    /// <summary>Fixed: turn toward the player's head (true), or hold the rest aim.</summary>
    public bool servo;

    public static BackFeedPose Follow(float back = 1.9f, float up = .6f, float side = .25f) =>
        new BackFeedPose { follow = true, back = back, up = up, side = side };

    public static BackFeedPose Fixed(Vector3 position, Quaternion rotation, bool servo = true) =>
        new BackFeedPose { follow = false, position = position, rotation = rotation, servo = servo };
}

/// <summary>
/// The CRT "your own back" (the 12-17 round, 一楼遭遇's floor-1 set piece; 总控's brief: "a CRT showing a live, low-res camera feed
/// of the player from behind (era scanlines, low rate on handhelds). The 一楼遭遇 session places and triggers it"). One feed at a
/// time: <see cref="Begin"/> puts a live camera picture of the player, from behind, on a set's own tube; <see cref="End"/> gives
/// the set back (its ad, its still, its power as before). Nothing here decides where or when: the encounter does.
///
/// The picture is a 1990 black-and-white CCTV camera's: 320 x 240, 15 frames a second on the desktop and 10 on handhelds (each
/// frame held until the next, as a slow-scan recorder would), shown in grey on the tube with the broadcast's 480 lines
/// (FrontRoomsScreenVideo.ShowFeed: the tube's lines, grille, barrel and halation over it, and W7's interference when the Relay
/// is near: the feed breaks up with the other desk sets). No timestamp or caption (no words to translate). The camera sees
/// the world as the game draws it (no post effects, no glass tracing, shadows on the desktop only) and the player's body: the
/// glass reflections' 1990 office worker (FrontRoomsGlassRTBodyProxyMesh, Red's D2 (b) 2026-10-22) standing on the player's feet
/// and turned with the player's look, drawn for this camera alone (forceRenderingOff for every other camera, so the player
/// never sees their own body). The set in its own view shows its previous frame (video feedback; the tube never raises a
/// level, so the tunnel fades). Sound: none here (FeedChanged tells the sound layer when a feed starts and ends).
/// Cost: one extra camera at 320 x 240 every 1/15 s (desktop) or 1/10 s (handheld), the world's draw calls at that size; one
/// two 320 x 240 ARGB32 pictures (0.6 MB; the camera draws one while the set shows the other). WebGL: no feed (Begin returns
/// null; the set keeps its own picture).
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsBackFeed : MonoBehaviour
{
    public const int Width = 320, Height = 240;
    public const float DesktopFramesPerSecond = 15f, HandheldFramesPerSecond = 10f;
    /// <summary>A 1990 CCTV lens on a 1/2-inch tube: about 50 degrees across, 38 up.</summary>
    public const float VerticalFov = 40f;
    /// <summary>Follow's lag (SmoothDamp, seconds) and Fixed's servo speed.</summary>
    public const float FollowSmooth = .35f, ServoDegreesPerSecond = 22f;

    /// <summary>The feed now (null when none).</summary>
    public static FrontRoomsBackFeed Current { get; private set; }
    /// <summary>A feed began (true) or ended (false), with its set: the sound layer may hum the set; nothing plays here.</summary>
    public static event Action<FrontRoomsScreenVideo, bool> FeedChanged;

    /// <summary>The set the feed is on.</summary>
    public FrontRoomsScreenVideo Screen { get; private set; }
    /// <summary>The camera's last whole picture (320 x 240), the one the set shows.</summary>
    public RenderTexture Picture => targets[front];
    /// <summary>Where the camera stands; may change while the feed runs.</summary>
    public BackFeedPose Pose { get; set; }
    /// <summary>The feed's camera (for an encounter that wants to know what it sees).</summary>
    public Camera FeedCamera => feedCamera;
    /// <summary>Frames rendered since Begin.</summary>
    public int FramesRendered { get; private set; }

    Camera feedCamera, gameCamera;
    // two pictures: the camera draws one while the set shows the other (the set may be in the camera's own view), swapped
    // as each frame ends
    readonly RenderTexture[] targets = new RenderTexture[2];
    int front;
    bool drawing;
    static readonly Camera[] cameraBuffer = new Camera[32];
    GameObject bodyObject;
    MeshRenderer bodyRenderer;
    static Mesh bodyMesh;
    static Material[] bodyMaterials;
    float nextFrameAt;
    Vector3 followVelocity;
    bool placed;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        Current = null;
        FeedChanged = null;
    }

    /// <summary>
    /// Start the feed on <paramref name="monitor"/> (a set with FrontRoomsScreenVideo: a desk CRT from AttachDesk, or a TV from
    /// Attach); ends any feed already running. Null where there is no feed (WebGL) or the set has no screen.
    /// </summary>
    public static FrontRoomsBackFeed Begin(GameObject monitor, BackFeedPose pose)
    {
#if UNITY_WEBGL && !UNITY_EDITOR
        return null;
#else
        if (monitor == null || !Application.isPlaying) return null;
        var screen = monitor.GetComponent<FrontRoomsScreenVideo>();
        if (screen == null)
        {
            Debug.LogWarning("[FrontRoomsBackFeed] " + monitor.name + " has no FrontRoomsScreenVideo: no feed.");
            return null;
        }
        End();
        var go = new GameObject("FrontRooms back feed");
        var feed = go.AddComponent<FrontRoomsBackFeed>();
        feed.Pose = pose;
        if (!feed.Make(screen)) { Destroy(go); return null; }
        Current = feed;
        RaiseChanged(screen, true);
        return feed;
#endif
    }

    /// <summary>Stop the feed (if any): the set shows what it showed before.</summary>
    public static void End()
    {
        var feed = Current;
        Current = null;
        if (feed == null) return;
        var screen = feed.Screen;
        Destroy(feed.gameObject);
        RaiseChanged(screen, false);
    }

    static void RaiseChanged(FrontRoomsScreenVideo screen, bool on)
    {
        var e = FeedChanged;
        if (e == null) return;
        try { e(screen, on); }
        catch (Exception ex) { Debug.LogException(ex); }
    }

    static float FramesPerSecond => FrontRoomsHandheld.Active ? HandheldFramesPerSecond : DesktopFramesPerSecond;

    bool Make(FrontRoomsScreenVideo screen)
    {
        Screen = screen;
        for (var i = 0; i < 2; i++)
        {
            targets[i] = new RenderTexture(Width, Height, 24, RenderTextureFormat.ARGB32, RenderTextureReadWrite.sRGB)
            {
                name = "FrontRooms back feed " + i, filterMode = FilterMode.Bilinear, wrapMode = TextureWrapMode.Clamp, useMipMap = true,
                autoGenerateMips = true, antiAliasing = 1,
            };
            if (!targets[i].Create()) { Debug.LogWarning("[FrontRoomsBackFeed] no render target: no feed."); return false; }
        }
        // the first picture before the first frame: black, as a camera warming up
        var active = RenderTexture.active;
        for (var i = 0; i < 2; i++) { RenderTexture.active = targets[i]; GL.Clear(true, true, Color.black); }
        RenderTexture.active = active;
        front = 0;
        feedCamera = gameObject.AddComponent<Camera>();
        feedCamera.enabled = false;
        feedCamera.targetTexture = targets[1];
        feedCamera.fieldOfView = VerticalFov;
        feedCamera.nearClipPlane = .05f;
        feedCamera.farClipPlane = 60f;
        feedCamera.clearFlags = CameraClearFlags.SolidColor;
        feedCamera.backgroundColor = Color.black;
        feedCamera.allowHDR = false;
        feedCamera.allowMSAA = false;
        feedCamera.useOcclusionCulling = true;
        var data = feedCamera.GetUniversalAdditionalCameraData();
        if (data != null)
        {
            data.renderPostProcessing = false;
            data.antialiasing = AntialiasingMode.None;
            data.renderShadows = !FrontRoomsHandheld.Active;
            data.requiresColorOption = CameraOverrideOption.Off;
            data.requiresDepthOption = CameraOverrideOption.Off;
            data.stopNaN = false;
            data.dithering = false;
        }
        MakeBody();
        RenderPipelineManager.beginCameraRendering += OnBeginCamera;
        RenderPipelineManager.endCameraRendering += OnEndCamera;
        screen.ShowFeed(targets[front]);
        nextFrameAt = 0f;
        placed = false;
        return true;
    }

    void OnDestroy()
    {
        RenderPipelineManager.beginCameraRendering -= OnBeginCamera;
        RenderPipelineManager.endCameraRendering -= OnEndCamera;
        if (Screen != null) Screen.ClearFeed();
        if (bodyObject != null) Destroy(bodyObject);
        if (feedCamera != null) feedCamera.targetTexture = null;
        for (var i = 0; i < 2; i++)
        {
            if (targets[i] == null) continue;
            targets[i].Release();
            Destroy(targets[i]);
            targets[i] = null;
        }
        if (Current == this) Current = null;
    }

    // ---------- the body: drawn for this camera only ----------

    void MakeBody()
    {
        if (bodyMesh == null)
        {
#if !(UNITY_WEBGL && !UNITY_EDITOR)
            bodyMesh = FrontRoomsGlassRTBodyProxyMesh.Build();
#endif
        }
        if (bodyMesh == null) return;
        if (bodyMaterials == null)
        {
            // submesh order: suit (jacket, sleeves, trousers), dark (shoes, hair, tie), skin, shirt; the game's own fabric and
            // plastic surfaces (FrontRooms/Surface, kept in every build by Resources), the URP Lit colours of the glass body as
            // the fallback
            bodyMaterials = new[]
            {
                Surface("Prop_FabricCharcoal", new Color32(0x2B, 0x2E, 0x36, 0xFF)),
                Surface("Prop_PlasticBlack", new Color32(0x17, 0x15, 0x16, 0xFF)),
                Surface("Prop_FabricBeige", new Color32(0x3A, 0x2F, 0x29, 0xFF)),
                Surface("Prop_FabricUniform", new Color32(0x4A, 0x4C, 0x50, 0xFF)),
            };
        }
        // a root of its own (never under the camera, which moves after the body is placed)
        bodyObject = new GameObject("FrontRooms back feed body (feed camera only)");
        bodyObject.AddComponent<MeshFilter>().sharedMesh = bodyMesh;
        bodyRenderer = bodyObject.AddComponent<MeshRenderer>();
        bodyRenderer.sharedMaterials = bodyMaterials;
        bodyRenderer.shadowCastingMode = ShadowCastingMode.Off;
        bodyRenderer.receiveShadows = false;
        bodyRenderer.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        bodyRenderer.allowOcclusionWhenDynamic = false;
        bodyRenderer.forceRenderingOff = true;
    }

    static Material Surface(string name, Color fallback)
    {
        var m = FrontRoomsSurfaces.TryGet(name);
        if (m != null) return m;
        var shader = Shader.Find("Universal Render Pipeline/Lit");
        if (shader == null) return null;
        var made = new Material(shader) { name = "Back feed body / " + name };
        made.SetColor("_BaseColor", fallback);
        made.SetFloat("_Smoothness", .2f);
        return made;
    }

    void OnBeginCamera(ScriptableRenderContext context, Camera camera)
    {
        if (bodyRenderer != null) bodyRenderer.forceRenderingOff = camera != feedCamera;
    }

    void OnEndCamera(ScriptableRenderContext context, Camera camera)
    {
        if (camera != feedCamera) return;
        if (bodyRenderer != null) bodyRenderer.forceRenderingOff = true;
        if (!drawing) return;
        // the frame is whole: the set shows it from now, the camera draws the next into the other picture
        drawing = false;
        front = 1 - front;
        feedCamera.targetTexture = targets[1 - front];
        if (Screen != null) Screen.ShowFeed(targets[front]);
    }

    // ---------- each frame: the body on the player, the camera on its pose, a frame when due ----------

    // The player's camera: the game camera that rides the player's CharacterController (FrontRoomsCameraRig: Camera -> Eye -> Player),
    // never a UI-only camera; else the deepest world-drawing game camera (the phone body's rule). Kept while it stays valid; a camera
    // drawing into a texture for a moment (a capture) is still the player's.
    Camera GameCamera()
    {
        if (gameCamera != null && gameCamera.isActiveAndEnabled) return gameCamera;
        gameCamera = null;
        Camera rider = null, deepest = null;
        var n = Camera.GetAllCameras(cameraBuffer);
        for (var i = 0; i < n; i++)
        {
            var c = cameraBuffer[i];
            if (c == null || c == feedCamera || c.cameraType != CameraType.Game || (c.cullingMask & 1) == 0) continue;
            if (c.GetComponentInParent<CharacterController>() != null) { if (rider == null || c.depth > rider.depth) rider = c; }
            else if (c.targetTexture == null && (deepest == null || c.depth > deepest.depth)) deepest = c;
        }
        System.Array.Clear(cameraBuffer, 0, n);
        return gameCamera = rider != null ? rider : deepest;
    }

    static readonly RaycastHit[] hits = new RaycastHit[16];

    // Follow's camera kept out of walls: a sphere cast from just behind the head toward the wanted place, the camera 0.12 m short
    // of the first thing it meets (the player's own collider and the feed's set ignored).
    Vector3 ClearOf(Vector3 head, Vector3 want, CharacterController cc)
    {
        var to = want - head;
        var len = to.magnitude;
        if (len < 1e-3f) return want;
        var dir = to / len;
        var n = Physics.SphereCastNonAlloc(head, .12f, dir, hits, len, ~0, QueryTriggerInteraction.Ignore);
        var best = len;
        for (var i = 0; i < n; i++)
        {
            var c = hits[i].collider;
            if (c == null || (cc != null && c == cc) || (Screen != null && c.transform.IsChildOf(Screen.transform))) continue;
            if (hits[i].distance <= 0f) continue;
            if (hits[i].distance < best) best = hits[i].distance;
        }
        return head + dir * Mathf.Max(.25f, best - .12f);
    }

    void LateUpdate()
    {
        if (Screen == null || !Screen.isActiveAndEnabled) { End(); return; }
        var game = GameCamera();
        if (game == null || feedCamera == null) return;
        var eye = game.transform.position;
        var look = game.transform.forward;
        var flat = new Vector3(look.x, 0f, look.z);
        if (flat.sqrMagnitude < 1e-6f) flat = game.transform.up;
        flat.y = 0f;
        flat.Normalize();
        PlaceBody(game, eye, flat);
        var pose = Pose;
        var dt = Mathf.Max(Time.deltaTime, 0f);
        var head = eye + Vector3.up * -.05f;
        if (pose.follow)
        {
            var right = Vector3.Cross(Vector3.up, flat);
            var want = eye - flat * pose.back + Vector3.up * pose.up + right * pose.side;
            want = ClearOf(eye + Vector3.up * .1f, want, game.GetComponentInParent<CharacterController>());
            var p = placed && dt > 0f ? Vector3.SmoothDamp(transform.position, want, ref followVelocity, FollowSmooth, Mathf.Infinity, dt) : want;
            transform.position = p;
            // aimed past the player's head, a little down: the back and shoulders fill the lower half
            var aimAt = head + flat * 2.2f - Vector3.up * .35f;
            var rot = Quaternion.LookRotation(aimAt - p, Vector3.up);
            transform.rotation = placed && dt > 0f ? Quaternion.Slerp(transform.rotation, rot, 1f - Mathf.Exp(-dt / FollowSmooth)) : rot;
        }
        else
        {
            transform.position = pose.position;
            if (!placed) transform.rotation = pose.rotation;
            var rest = pose.rotation;
            var rot = rest;
            if (pose.servo)
            {
                var to = head - pose.position;
                if (to.sqrMagnitude > 1e-4f) rot = Quaternion.LookRotation(to, Vector3.up);
            }
            transform.rotation = dt > 0f ? Quaternion.RotateTowards(transform.rotation, rot, ServoDegreesPerSecond * dt) : rot;
        }
        placed = true;
        // a frame when due (the world's clock: a paused world holds the picture); the frame rate's own cadence, never faster
        var now = Time.time;
        var period = 1f / FramesPerSecond;
        var due = now >= nextFrameAt;
        feedCamera.enabled = due;
        drawing = due;
        if (due)
        {
            nextFrameAt = Mathf.Max(nextFrameAt + period, now + period * .5f);
            FramesRendered++;
        }
    }

    // The glass body's placement (FrontRoomsGlassRTBodyProxy): feet on the CharacterController's bottom, on its axis, the eye on
    // the eye (scaled vertically by eye / 1.62), turned with the player's look.
    void PlaceBody(Camera game, Vector3 eye, Vector3 flat)
    {
        if (bodyObject == null) return;
        var cc = game.GetComponentInParent<CharacterController>();
        Vector3 feet;
        if (cc != null)
        {
            var t = cc.transform;
            feet = t.TransformPoint(cc.center) - Vector3.up * (cc.height * .5f * t.lossyScale.y);
            feet.x = t.position.x;
            feet.z = t.position.z;
        }
        else feet = eye - Vector3.up * 1.62f;
        var eyeAbove = Mathf.Clamp(eye.y - feet.y, 1.2f, 1.9f);
        bodyObject.transform.SetPositionAndRotation(feet, Quaternion.LookRotation(flat, Vector3.up));
        bodyObject.transform.localScale = new Vector3(1f, eyeAbove / 1.62f, 1f);
    }
}
