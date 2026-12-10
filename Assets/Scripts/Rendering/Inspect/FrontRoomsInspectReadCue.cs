using Unity.Profiling;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// RG4, the read cue (Red D1, 2026-11-22 15:00:21 in the coordinator's chat: the evacuation placard's close-up open 5 s in all;
/// research/tutorial/10_proposal.md section 3a items 3, 4, 7-10; 20_requests.md "Reception gate" RG4; research/inspect/10_design.md
/// section 7.7). The map counts the read (FrontRooms3DGame.Reception.cs: the station placard's close-up open 5 s in all, unscaled,
/// in any view, visits added up). This file only shows, inside that close-up, that the read counted, grown from what the close-up
/// already shows: no countdown (the map's progress below 1 is never drawn), no sound, nothing on the world outside the placard.
///
/// It reads the game's two read-outs and nothing else: FrontRooms3DGame.ReceptionReadCounting (the map counted this frame, so the
/// open close-up is the gated placard's; latched per visit) and FrontRooms3DGame.ReceptionReadProgress01 (1 once read; 0 with no
/// gate, -readGateOff or a later run of the launch). The cue starts on the frame the progress rises to 1 while that close-up is
/// open, the frame the door key unlocks, so it never promises what the key then refuses. In the look mode (-readGateLook, or the
/// look fallback under the harness) no close-up is open when the read counts: no cue.
///
/// Options (Red picks; Shown stays None until then, and nothing changes on screen):
///   Done    (A) the exit line turns its verb: E . BACK becomes E . DONE (a pad's B . DONE); the touch BACK disc says DONE.
///   KeyLine (B) a rule in the alarm band's own paper ink draws itself under item 4's second line (KEY AT SECURITY DESK.).
///   Lamp    (C) the exit line's middle dot swells into a lamp in the accent; the touch disc's ring lights the same way.
/// Timing: nothing before the read counts. The cue waits for the camera's arrival (A and C also for the full view to end: the
/// full view shows the content alone, Red 2026-10-30) and grows for GrowSeconds on the inspect clock, frozen under the pause
/// card. Reduce Motion (Camera motion 0 % or the OS switch): A and C cross-fade in ReducedSeconds with no rise or swell; B's rule
/// is there at once, with no draw. A later visit in the same run opens settled; B's rule stays printed for the run. One change,
/// never repeated (the render's flash_check). Allocation-free per frame once built; B adds one 4-vertex quad on the placard's own
/// print material instance (no new material or texture).
/// </summary>
public static partial class FrontRoomsInspectReadCue
{
    /// <summary>The cue options; A, B and C on Red's sheet (research/inspect/sheets/inspect_read_cue_options.jpg).</summary>
    public enum Option { None, Done, KeyLine, Lamp }

    /// <summary>The cue's state (the harness and the drivers read it; it is never drawn).</summary>
    public enum State { None, Waiting, Growing, Settled }

    /// <summary>The cue shown. None until Red picks: nothing changes on screen. Done = A, KeyLine = B, Lamp = C.</summary>
    public static Option Shown = Option.KeyLine;   // Red picked B, the key line, 12-05 08:1x (游戏视觉's chat, "选 B（推荐）")

    /// <summary>How long the cue grows on the inspect clock, and the Reduce Motion cross-fade (the crosshair grammar's 0.15 s cap).</summary>
    public const float GrowSeconds = .6f, ReducedSeconds = .15f;

    // ---------------------------------------------------------------- the read, from the map's two read-outs
    static float lastProgress;
    static bool visitGated;               // the map counted the open close-up on a frame of this visit
    static bool fired;                    // the read counted inside a close-up this run
    static FrontRoomsInspectable target;  // that close-up's target (floor 1's station placard)
    static float grown = -1f;             // inspect seconds grown since the read counted; -1 before
    static bool reduced;                  // the growth runs as Reduce Motion's cross-fade
    static bool tickedThisFrame;

    /// <summary>The read counted inside a close-up this run (the cue's target is set).</summary>
    public static bool Fired => fired;
    /// <summary>The close-up the read counted in (floor 1's station placard); null before.</summary>
    public static FrontRoomsInspectable Target => fired ? target : null;
    /// <summary>Inspect seconds the cue has grown (0 while it waits); -1 before the read counted in a close-up.</summary>
    public static float Age => fired ? grown : -1f;
    /// <summary>Seconds the growth takes now: GrowSeconds, ReducedSeconds (A, C) or 0 (B) under Reduce Motion.</summary>
    public static float Duration => !reduced ? GrowSeconds : Shown == Option.KeyLine ? 0f : ReducedSeconds;
    /// <summary>The growth, 0..1 (linear in time).</summary>
    public static float Grow01 => !fired || grown < 0f ? 0f : Duration <= 0f ? 1f : Mathf.Clamp01(grown / Duration);
    /// <summary>The visit open now is the gated placard's (the map counted it on a frame of this visit) or the cue's target.</summary>
    public static bool VisitIsTarget => OpenNow && (visitGated || (fired && FrontRoomsInspect.Current == target));
    /// <summary>The growth ran under Reduce Motion.</summary>
    public static bool Reduced => reduced;

    /// <summary>The cue's state: None (the read has not counted in a close-up), Waiting (it counted; the camera has not arrived, or
    /// for A and C the full view is up), Growing, Settled.</summary>
    public static State Now
    {
        get
        {
            if (!fired) return State.None;
            var d = Duration;
            if (grown >= d) return State.Settled;
            return grown > 0f ? State.Growing : State.Waiting;
        }
    }

    static bool OpenNow => FrontRoomsInspect.Active && !FrontRoomsInspect.Closing && FrontRoomsInspect.Current != null;

    static bool Arrived
    {
        get
        {
            var s = FrontRoomsInspect.Shot;
            return s != null && s.Weight >= 1f;
        }
    }

    // A and C live on the HUD: they wait while the full view shows the content alone (and while its bands fade).
    static bool HudWaits => Shown != Option.KeyLine && (FrontRoomsInspect.FullView || FrontRoomsInspectFullView.Showing);

    static float Ease(float k) => k <= 0f ? 0f : k >= 1f ? 1f : .5f - .5f * Mathf.Cos(k * Mathf.PI);   // sine in-out

    /// <summary>FrontRoomsInspect.Begin, before Opened: a new visit. A visit of the target after the read opens settled.</summary>
    internal static void OnOpened()
    {
        visitGated = false;
        if (fired && FrontRoomsInspect.Current != null && FrontRoomsInspect.Current == target && grown >= 0f && grown < Duration) grown = Duration;
    }

    /// <summary>FrontRoomsInspect.Tick (Phase.Inspect only, so never under the pause card), right after the close-up's age.</summary>
    internal static void OnTick(float dt)
    {
        tickedThisFrame = true;
        if (!fired || grown < 0f || dt <= 0f || FrontRoomsInspect.Current != target) return;
        var d = Duration;
        if (grown >= d || !Arrived || HudWaits) return;
        grown = Mathf.Min(d, grown + dt);
    }

    /// <summary>FrontRoomsInspect.LateTick, every frame (after the game's Update counted the read): the edge, then the drawing.</summary>
    internal static void OnLateTick(float dt)
    {
        using (Marker.Auto()) LateTickCue(dt);
    }

    // The cue's own CPU per frame for the profiler and the render's COST row (no cost while the profiler is off).
    static readonly ProfilerMarker Marker = new ProfilerMarker("FrontRooms.ReadCue");

    static void LateTickCue(float dt)
    {
        var p = FrontRooms3DGame.ReceptionReadProgress01;
        // A new run (or a tool that sets the read back) takes the map's progress below 1: the cue starts over.
        if (fired && p < 1f) Reset();
        var open = OpenNow;
        if (open && FrontRooms3DGame.ReceptionReadCounting) visitGated = true;
        if (!fired && open && visitGated && lastProgress < 1f && p >= 1f) Fire(FrontRoomsInspect.Current);
        lastProgress = p;
        // B: a rule caught mid-draw by the close-up's end finishes on the inspect clock (it is print now). Under the pause card
        // over a close-up (Active, not ticked) it holds.
        if (fired && grown >= 0f && !tickedThisFrame && !open && Shown == Option.KeyLine && grown < Duration)
            grown = Mathf.Min(Duration, grown + Mathf.Max(0f, dt));
        tickedThisFrame = false;
        DrawKeyLine();
        DrawHud();
    }

    static void Fire(FrontRoomsInspectable at)
    {
        fired = true;
        target = at;
        grown = 0f;
        reduced = FrontRoomsHandheld.ReduceMotion;
    }

    /// <summary>Starts over (a run starts or ends, the statics reset, tests and the harness). B's rule leaves the placard.</summary>
    public static void Reset()
    {
        fired = false;
        target = null;
        grown = -1f;
        reduced = false;
        visitGated = false;
        tickedThisFrame = false;
        lastProgress = FrontRooms3DGame.ReceptionReadProgress01;
        DropKeyLine();
        ResetHud();
    }

    // A and C (FrontRoomsInspectReadCue.Hud.cs): the HUD part; without it they show nothing.
    static partial void DrawHud();
    static partial void ResetHud();
    /// <summary>The cue's HUD part draws the close-up's exit line now (FrontRoomsInspect.HintAlpha hides the game's own line then).</summary>
    public static bool HudOwnsHint { get; private set; }

    // ---------------------------------------------------------------- B: the key line
    // Measured on the shipped station sheets (Tools/lookdev/pack_evac_plan.py: the 2592 x 1674 print at 6 px/mm, one edge row
    // added top and bottom, stretched to 4096 x 2048; the kit's sheet quad maps u 0..1 across the 432 mm and v 1/1676..1675/1676
    // down the 279 mm, so sheet mm (x right, y down from the top-left as read) are u = x / 432, v = (1675 - 6 y) / 1676):
    //   the band's printed rule (tutorial_placard.swift alarmBlock: 0.35 mm, white ink, y 219.4): texture rows 1605-1614, its
    //   centroid y 219.39 mm, plain band red (#C70F2E) from row 1604 up and row 1615 down, the same in every column x 26-282 mm;
    //   item 4's second line (x 156 + 7, baseline 246 + 7.6 = 253.6 mm): ink x 163.49-248.71 mm on sheetA_room (KEY AT SECURITY
    //   DESK.), 163.28-230.04 mm on sheetA_room_phase0 (ONE FLOOR DOWN.), its lowest ink row ending at y 253.79 mm.
    // The station sheet is printed in English for every language (FrontRoomsLanguagePreview), so one rect per sheet. A redraw of
    // the sheet (the print line, graphic design) moves these numbers: the generator should export them (research/inspect/10_design.md section 7.7).
    /// <summary>The rule's weight on the sheet (mm): 0.5, the band's 0.35 mm rule drawn 1.43 times as high (0.35, the band's own, is the print line's alternative).</summary>
    public const float KeyLineWeightMm = .5f;
    const float BandRuleMm = .35f;
    // The band rule's strip the quad copies (sheet mm): rows 1604.9-1614.9, plain red at both ends, centred on the rule.
    const float StripTop = 218.734f, StripBottom = 220.097f;   // centre 219.415, the rule's own centroid 219.39
    // The rule's centre under item 4's second line (sheet mm): the quad's top edge (y 253.876) clears the line's last ink (253.79).
    const float KeyLineCentreMm = 254.85f;
    const float SheetWmm = 432f, SheetHmm = 279f, LiftMm = .2f;   // 0.2 mm off the print, under the lens (1.0 mm)
    const string TranscriptRoom = "placard_station_room", TranscriptPhase0 = "placard_station_room_phase0";

    static GameObject ruleObject;
    static Mesh ruleMesh;
    static MeshRenderer ruleRenderer;
    static FrontRoomsInspectable ruleOn;
    static readonly Vector3[] ruleVerts = new Vector3[4];
    static readonly Vector2[] ruleUv = new Vector2[4];
    static Vector3 ruleLeftTop, ruleLeftBottom, ruleRightTop, ruleRightBottom;
    static float ruleX0, ruleX1, ruleDrawn = -1f;
    static bool ruleRefused;

    /// <summary>B's rule as built (sheet mm, viewer's left to right) and how much of it is drawn, 0..1 (the harness reads them).</summary>
    public static float KeyLineX0 => ruleX0;
    public static float KeyLineX1 => ruleX1;
    public static float KeyLineDrawn => ruleDrawn < 0f ? 0f : ruleDrawn;
    /// <summary>B's rule renderer (null before it is built); the harness counts its draw.</summary>
    public static Renderer KeyLineRenderer => ruleRenderer;

    static float V(float yMm) => (1675f - 6f * yMm) / 1676f;
    static float U(float xMm) => xMm / SheetWmm;

    static void DrawKeyLine()
    {
        if (Shown != Option.KeyLine || !fired || target == null)
        {
            if (ruleRenderer != null && ruleRenderer.enabled) ruleRenderer.enabled = false;
            return;
        }
        if (ruleOn != target) BuildKeyLine(target);
        if (ruleRenderer == null) return;
        var k = reduced ? 1f : Ease(Grow01);
        if (k <= 0f)
        {
            if (ruleRenderer.enabled) ruleRenderer.enabled = false;
            return;
        }
        if (!ruleRenderer.enabled) ruleRenderer.enabled = true;
        if (Mathf.Abs(k - ruleDrawn) < 1e-4f) return;
        ruleDrawn = k;
        // Left to right in reading order: the right end and its texture column move together (the copy is never squeezed).
        var x = Mathf.Lerp(ruleX0, ruleX1, k);
        var w = (x - ruleX0) / Mathf.Max(1e-4f, ruleX1 - ruleX0);
        ruleVerts[0] = ruleLeftTop;
        ruleVerts[1] = Vector3.Lerp(ruleLeftTop, ruleRightTop, w);
        ruleVerts[2] = Vector3.Lerp(ruleLeftBottom, ruleRightBottom, w);
        ruleVerts[3] = ruleLeftBottom;
        var vTop = V(StripTop);
        var vBottom = V(StripBottom);
        ruleUv[0] = new Vector2(U(ruleX0), vTop);
        ruleUv[1] = new Vector2(U(x), vTop);
        ruleUv[2] = new Vector2(U(x), vBottom);
        ruleUv[3] = new Vector2(U(ruleX0), vBottom);
        ruleMesh.vertices = ruleVerts;
        ruleMesh.uv = ruleUv;
    }

    static void BuildKeyLine(FrontRoomsInspectable at)
    {
        DropKeyLine();
        ruleOn = at;
        if (at == null || at.Def == null || ruleRefused) return;
        var id = at.Def.transcript;
        if (id == TranscriptRoom) { ruleX0 = 163.49f; ruleX1 = 248.71f; }
        else if (id == TranscriptPhase0) { ruleX0 = 163.28f; ruleX1 = 230.04f; }
        else return;   // not a station sheet: no measured line 4
        // The placard's own print material instance (FrontRoomsPlacardGlow.Bind: one per placard, the station sheet on it).
        Renderer print = null;
        Material material = null;
        var renderers = at.GetComponentsInChildren<Renderer>(true);
        for (var i = 0; i < renderers.Length && material == null; i++)
        {
            var mats = renderers[i].sharedMaterials;
            for (var j = 0; j < mats.Length; j++)
                if (mats[j] != null && mats[j].name.StartsWith(FrontRoomsPlacardGlow.PrintSlot, System.StringComparison.Ordinal)) { print = renderers[i]; material = mats[j]; break; }
        }
        if (material == null) { ruleRefused = true; Debug.LogWarning("[ReadCue] the placard has no " + FrontRoomsPlacardGlow.PrintSlot + " slot: no key line"); return; }
        var face = at.Face;
        var right = face.rotation * Vector3.right;   // the kit's +X: the viewer's left
        var up = face.rotation * Vector3.up;
        var normal = face.rotation * Vector3.forward;
        var root = at.transform;
        var half = .5f * (StripBottom - StripTop) * (KeyLineWeightMm / BandRuleMm);
        Vector3 P(float xMm, float yMm) => root.InverseTransformPoint(face.position + right * ((SheetWmm * .5f - xMm) * .001f) + up * ((SheetHmm * .5f - yMm) * .001f) + normal * (LiftMm * .001f));
        ruleLeftTop = P(ruleX0, KeyLineCentreMm - half);
        ruleLeftBottom = P(ruleX0, KeyLineCentreMm + half);
        ruleRightTop = P(ruleX1, KeyLineCentreMm - half);
        ruleRightBottom = P(ruleX1, KeyLineCentreMm + half);
        ruleObject = new GameObject("read cue key line");
        ruleObject.layer = print.gameObject.layer;
        ruleObject.transform.SetParent(root, false);
        ruleMesh = new Mesh { name = "read cue key line" };
        ruleMesh.MarkDynamic();
        ruleVerts[0] = ruleVerts[1] = ruleLeftTop;
        ruleVerts[2] = ruleVerts[3] = ruleLeftBottom;
        ruleMesh.vertices = ruleVerts;
        ruleMesh.uv = ruleUv;
        var n = root.InverseTransformDirection(normal).normalized;
        var t = root.InverseTransformDirection(-right).normalized;   // u grows to the viewer's right
        ruleMesh.normals = new[] { n, n, n, n };
        var tangent = new Vector4(t.x, t.y, t.z, -1f);
        ruleMesh.tangents = new[] { tangent, tangent, tangent, tangent };
        ruleMesh.triangles = new[] { 0, 1, 2, 0, 2, 3 };
        var b = new Bounds(ruleLeftTop, Vector3.zero);
        b.Encapsulate(ruleLeftBottom);
        b.Encapsulate(ruleRightTop);
        b.Encapsulate(ruleRightBottom);
        b.Expand(.001f);
        ruleMesh.bounds = b;
        ruleObject.AddComponent<MeshFilter>().sharedMesh = ruleMesh;
        ruleRenderer = ruleObject.AddComponent<MeshRenderer>();
        ruleRenderer.sharedMaterial = material;
        ruleRenderer.shadowCastingMode = ShadowCastingMode.Off;
        ruleRenderer.receiveShadows = print.receiveShadows;
        ruleRenderer.lightProbeUsage = print.lightProbeUsage;
        ruleRenderer.reflectionProbeUsage = print.reflectionProbeUsage;
        ruleRenderer.renderingLayerMask = print.renderingLayerMask & ~FrontRoomsInteractCue.Bits;   // built at the read, while the print is aimed: never the aim cue's bits
        ruleRenderer.motionVectorGenerationMode = print.motionVectorGenerationMode;
        ruleRenderer.enabled = false;
        ruleDrawn = -1f;
    }

    static void DropKeyLine()
    {
        if (ruleObject != null)
        {
            if (Application.isPlaying) Object.Destroy(ruleObject);
            else Object.DestroyImmediate(ruleObject);
        }
        if (ruleMesh != null)
        {
            if (Application.isPlaying) Object.Destroy(ruleMesh);
            else Object.DestroyImmediate(ruleMesh);
        }
        ruleObject = null;
        ruleMesh = null;
        ruleRenderer = null;
        ruleOn = null;
        ruleDrawn = -1f;
        ruleRefused = false;
    }
}
