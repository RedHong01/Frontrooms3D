// AIM ASSIST (交互设计, 2026-12-09; in main since 2026-12-20). Design, numbers and Red's words:
// Documentation/research/interaction/controls_settings/20_design.md.
// Red, in 交互设计's chat, 12-09, from QA's 12-06 playtest (subject 1, iPad with a pad, spent long aiming at small things: the key,
// the TV): small usable things should catch the crosshair when a pad's stick or a fast mouse brings it near, as an ASSIST row that
// is on by default. Red again, 12-19 (side chat 交互式小电脑的游戏时机): 「目前从交互设计来说，似乎玩家需要对准一个内容才能够与其交互，
// 但是是否可以做成有tolerance的吸附？」
//
// Three parts, all off with the setting:
//   1. Target forgiveness (pad and mouse): when the centre ray finds nothing usable, rings of rays around it (pad 1.5, 3, 4.5
//      degrees; mouse 1, 2) look for a SMALL usable thing (a key, a close-up target: the terminal, a plan, a screen); the nearest
//      to the centre is aimed as if the crosshair were on it. Doors, glass, latches, hide spots and the desk's and the phone's own
//      targets (they have their own tolerance) keep the exact centre ray; a door's peek is never a candidate.
//   2. Stickiness: a small target the crosshair held stays aimed while the centre stays within 1.5 x the outer ring of it, so the
//      prompt does not flicker as the player settles.
//   3. Pad only: friction (the stick turns at 0.5 x speed while the centre is on or near a small target) and a pull (while
//      the stick is turning, up to 0.4 x of the turn, at most 30 deg/s, bends toward an assisted target's centre; never while
//      the stick rests, never against a stick pointing away). The mouse keeps 1:1 motion: it gets 1 and 2 only.
// Touch keeps its own tap rings (none of this). A handheld played with a keyboard and mouse (the touch layer's Keyboard mode) aims
// as the desktop's mouse.
// The game (FrontRooms3DGame.AimAssist.cs) asks Candidates() for the ring directions, runs its own target test on each, aims with
// the result in UpdateAim (so the dot, the prompt, E and the cue read one aim) and publishes the frame's target with Publish();
// FrontRoomsInput's physical look goes through ShapeStickLook().
using UnityEngine;

public static class FrontRoomsAimAssist
{
    // ------------------------------------------------------------------ the setting (ASSIST > AIM ASSIST, FrontRoomsSettings.AimAssist)
    /// <summary>-1 follows the setting; 0 / 1 force it (films and tests).</summary>
    public static int Force = -1;
    /// <summary>ON by default (Red 12-09: "默认打开").</summary>
    public static bool On => Force >= 0 ? Force != 0 : FrontRoomsSettings.AimAssist;

    public enum Device { None, Pointer, Pad }

    /// <summary>A pad in use; else a mouse (the desktop, or a handheld in its keyboard mode); touch has its own tap rings.</summary>
    public static Device Current
    {
        get
        {
            if (FrontRoomsInput.PadInUse) return Device.Pad;
            if (!FrontRoomsHandheld.Active) return Device.Pointer;
            return FrontRoomsTouchControls.CurrentMode == FrontRoomsTouchControls.InputMode.Keyboard ? Device.Pointer : Device.None;
        }
    }

    // ------------------------------------------------------------------ the numbers (the 12-09 values, strength NOW of the 12-19 films)
    // Not const: the strength films set them. WEAK and STRONG, should Red want them, are in the design file's table.
    public static readonly float[] PadRings = { 1.5f, 3f, 4.5f };
    public static readonly float[] PointerRings = { 1f, 2f };
    public const int RaysPerRing = 8;
    public const int MaxCandidates = 32;
    public static float StickyFactor = 1.5f;
    public static float Friction = .5f;
    public static float Pull = .4f;
    public static float PullMaxDegreesPerSecond = 30f;
    /// <summary>A target counts as small (the rings, friction and the pull apply) below this angular radius.</summary>
    public static float SmallDegrees = 8f;

    public static float OuterRing
    {
        get
        {
            var d = Current;
            return d == Device.Pad ? PadRings[PadRings.Length - 1] : d == Device.Pointer ? PointerRings[PointerRings.Length - 1] : 0f;
        }
    }

    /// <summary>The ring directions round <paramref name="eye"/>'s forward, inner ring first, RaysPerRing a ring (each ring turned half
    /// a step against the one inside it). Returns the count written (0 when the assist is off or this device gets none).</summary>
    public static int Candidates(Pose eye, Vector3[] into)
    {
        if (!On) return 0;
        var d = Current;
        var rings = d == Device.Pad ? PadRings : d == Device.Pointer ? PointerRings : null;
        if (rings == null) return 0;
        var n = 0;
        for (var ri = 0; ri < rings.Length; ri++)
        {
            var r = rings[ri];
            for (var k = 0; k < RaysPerRing && n < into.Length; k++)
            {
                var a = (k + (ri % 2 == 0 ? 0f : .5f)) * (360f / RaysPerRing);
                var yaw = Mathf.Cos(a * Mathf.Deg2Rad) * r;
                var pitch = Mathf.Sin(a * Mathf.Deg2Rad) * r;
                into[n++] = eye.rotation * (Quaternion.Euler(-pitch, yaw, 0f) * Vector3.forward);
            }
        }
        return n;
    }

    /// <summary>The ring index (0 inner) of candidate <paramref name="i"/>.</summary>
    public static int RingOf(int i) => i / RaysPerRing;

    // ------------------------------------------------------------------ the frame's target (published by the game after its aim)
    public static bool HasTarget { get; private set; }
    /// <summary>The centre ray missed it: the rings or stickiness aimed it.</summary>
    public static bool Assisted { get; private set; }
    public static Vector3 TargetPoint { get; private set; }
    public static float TargetRadiusDegrees { get; private set; }
    public static Pose Eye { get; private set; }
    static object stickyId;
    static Vector3 stickyPoint;
    static int publishedFrame = -10;

    /// <summary>The target is this frame's or the last frame's aim. UpdateAim runs only while playing, so a pause, a close-up or a
    /// caught card publishes nothing and nothing shapes the stick there (a close-up's look is never slowed by a stale target).</summary>
    public static bool Live => Time.frameCount - publishedFrame <= 1;

    public static void Publish(Pose eye, bool has, bool assisted, Vector3 point, float radiusDegrees, object id)
    {
        publishedFrame = Time.frameCount;
        Eye = eye;
        HasTarget = has;
        Assisted = has && assisted;
        TargetPoint = point;
        TargetRadiusDegrees = radiusDegrees;
        // Any small target the crosshair held this frame (on the centre or by the rings) is the one stickiness keeps next frame.
        if (has && id != null && radiusDegrees <= SmallDegrees) { stickyId = id; stickyPoint = point; }
        else stickyId = null;
    }

    /// <summary>The last small target held, while the centre is still within StickyFactor x the outer ring of its point.</summary>
    public static bool Sticky(Pose eye, out object id, out Vector3 point)
    {
        id = stickyId;
        point = stickyPoint;
        if (!On || stickyId == null || !Live) return false;
        // A target destroyed since (a new run, a floor change) is gone.
        if (stickyId is Object o && o == null) { stickyId = null; id = null; return false; }
        var to = point - eye.position;
        if (to.sqrMagnitude < 1e-6f) return false;
        return Vector3.Angle(eye.rotation * Vector3.forward, to) <= OuterRing * StickyFactor;
    }

    public static void Reset()
    {
        HasTarget = false;
        Assisted = false;
        stickyId = null;
        publishedFrame = -10;
    }

    /// <summary>Angular radius of a box seen from <paramref name="from"/>, degrees (0.75 of its largest half-extent).</summary>
    public static float RadiusDegrees(Bounds b, Vector3 from) => RadiusDegrees(Mathf.Max(b.extents.x, Mathf.Max(b.extents.y, b.extents.z)), b.center, from);

    /// <summary>Angular radius of a thing of half-size <paramref name="halfSize"/> metres at <paramref name="centre"/>, degrees.</summary>
    public static float RadiusDegrees(float halfSize, Vector3 centre, Vector3 from)
    {
        var dist = Mathf.Max(.05f, Vector3.Distance(from, centre));
        return Mathf.Atan2(halfSize * .75f, dist) * Mathf.Rad2Deg;
    }

    /// <summary>Degrees from the view's centre to <paramref name="worldPoint"/>: x to the right, y up (the game's look: yaw += x,
    /// pitch -= y).</summary>
    public static Vector2 OffsetDegrees(Pose eye, Vector3 worldPoint)
    {
        var local = Quaternion.Inverse(eye.rotation) * (worldPoint - eye.position);
        var yaw = Mathf.Atan2(local.x, Mathf.Max(1e-4f, local.z)) * Mathf.Rad2Deg;
        var pitch = Mathf.Atan2(local.y, Mathf.Max(1e-4f, new Vector2(local.x, local.z).magnitude)) * Mathf.Rad2Deg;
        return new Vector2(yaw, pitch);
    }

    // ------------------------------------------------------------------ the pad's look (FrontRoomsInput.ReadPhysicalFrame)
    /// <summary>The stick's look this frame (degrees: x yaw right, y pitch up, its LOOK rows applied) with friction and the pull.</summary>
    public static Vector2 ShapeStickLook(Vector2 stickLook, Vector2 stick, float dt)
    {
        if (!On || !HasTarget || !Live || Current != Device.Pad || TargetRadiusDegrees > SmallDegrees) return stickLook;
        var off = OffsetDegrees(Eye, TargetPoint);
        if (off.magnitude <= TargetRadiusDegrees + OuterRing) stickLook *= Friction;
        if (Assisted && stick.magnitude > .15f && off.magnitude > .2f)
        {
            var turn = stickLook.magnitude;
            if (turn > 1e-5f && Vector2.Dot(stickLook / turn, off.normalized) > -.3f)
            {
                var pull = Mathf.Min(off.magnitude, Mathf.Min(Pull * turn, PullMaxDegreesPerSecond * dt));
                stickLook += off.normalized * pull;
            }
        }
        return stickLook;
    }
}
