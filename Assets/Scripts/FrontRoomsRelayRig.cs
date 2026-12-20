using System;
using UnityEngine;

/// <summary>
/// Editable prototype rig for The Relay. The mesh is deliberately assembled
/// from a small number of primitives so the creature remains cheap in WebGL,
/// while the hierarchy exposes real bone transforms for authoring and later
/// replacement with a skinned FBX.
/// Hunter B "Night Shift" (research/hunter/production_b): when Resources/Creatures/Relay_NightShift exists,
/// <see cref="FrontRoomsRelayBody"/> is that skinned body. This API is unchanged; the primitives stay in the
/// scene (hidden, never destroyed) and come back if the asset is missing or useProductionBody is off.
/// </summary>
[ExecuteAlways]
public sealed class FrontRoomsRelayRig : MonoBehaviour
{
    public enum MotionState
    {
        IdleListen,
        Walk,
        Run,
        BreakDoor,
        Stagger,
        /// <summary>Stationary sweep after losing the player (latched head turns toward ListenTarget).</summary>
        Search
    }

    // ------------------------------------------------------------------ hooks
    // The contract with the map's Relay (FrontRoomsMapHunter / FrontRooms3DGame).
    // All optional: a caller that never uses them gets today's behaviour.

    /// <summary>A foot planted: (0 = left, 1 = right, world position of the foot). Raised
    /// from the gait phase while moving, so footstep audio matches the animation.</summary>
    public event Action<int, Vector3> Step;

    /// <summary>True: this rig raises <see cref="Step"/>; timer-driven step Foley can stop.</summary>
    public bool RaisesSteps => true;

    /// <summary>World point the head turns toward in Listen and Search (the last noise); null clears.</summary>
    public void SetListenTarget(Vector3? worldPoint) => listenTarget = worldPoint;
#if FRONTROOMS_RELAY_V2

    /// <summary>What the map's Relay is standing for (RELAY 8, C37): nothing, the "almost" stop, or the lock-on's committed hold.</summary>
    public enum HoldKind { None, Almost, LockOn }

    /// <summary>Tools and tests: forces the hold. Null (the game): <see cref="HoldNow"/> reads the map's Relay.</summary>
    public HoldKind? HoldOverride { get; set; }

    /// <summary>
    /// UpdateRelayRig feeds the hold and the "almost" stop as IdleListen and LookPoint; which of the three it is comes from
    /// the hunter (LockingOn, AlmostStopped). Picture only: nothing in the hunter reads the rig.
    /// </summary>
    public HoldKind HoldNow
    {
        get
        {
            if (HoldOverride.HasValue) return HoldOverride.Value;
            if (mapRelay == null || !mapRelay.Released) return HoldKind.None;
            return mapRelay.LockingOn ? HoldKind.LockOn : mapRelay.AlmostStopped ? HoldKind.Almost : HoldKind.None;
        }
    }

    // The hunter, from the game's run events by a static hook, no game-file edit (as FrontRoomsWayCueDriver): the rig's object
    // stays inactive until the Relay is released, so OnEnable comes too late. A floor change keeps the same hunter.
    static FrontRoomsMapHunter mapRelay;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookMapRun()
    {
        FrontRooms3DGame.MapRunStarted -= OnMapRunStarted;
        FrontRooms3DGame.MapRunStarted += OnMapRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnMapRunEnded;
        FrontRooms3DGame.MapRunEnded += OnMapRunEnded;
        mapRelay = null;
    }

    static void OnMapRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        if (mapRelay != null) mapRelay.HideCheckBegan -= OnHideCheckBegan;
        mapRelay = relay;
        checkSpot = null;
        if (relay != null) relay.HideCheckBegan += OnHideCheckBegan;
    }

    static void OnMapRunEnded()
    {
        if (mapRelay != null) mapRelay.HideCheckBegan -= OnHideCheckBegan;
        mapRelay = null;
        checkSpot = null;
    }

    // The caster chairs (Red 12-19 19:38:16, the Relay-body clip chat): when a look into a hiding spot begins, a caster chair standing
    // in the corridor from the Relay to the spot is swept aside by its boot on the lane's side, inside the 1.4 s look (the hunter is
    // unchanged).
    static FrontRoomsHideSpot checkSpot;
    static void OnHideCheckBegan(FrontRoomsHideSpot spot) => checkSpot = spot;

    void ShoveBlockingChair(Vector3 spotPoint)
    {
        if (productionBody == null) return;
        var from = transform.position;
        // the first one ahead of its feet (a chair at its heels is not in its way), near enough for the boot (the body checks the reach)
        var chair = FrontRoomsCasterChair.Blocking(from, spotPoint, ShoveCorridor, .10f);
        if (chair == null) return;
        var d = chair.transform.position - from;
        d.y = 0f;
        if (d.magnitude <= ShoveReachMax) productionBody.ShoveChair(chair, spotPoint);
    }
#endif

    /// <summary>The closet whose door it is about to pull open, or is pulling open (null: none): the body holds back from the door's swing
    /// (FrontRoomsRelayBody.SetDoorSwing). In Play the hunter's check sets it; tools and tests set it themselves.</summary>
    public FrontRoomsHideCloset DoorAhead { get; set; }
#if FRONTROOMS_RELAY_V2
    FrontRoomsHideCloset doorLookedIn;
#endif

    /// <summary>The closet whose door is in the way of a body standing at <paramref name="at"/> (null: none): the one it walks up to or
    /// looks into (<paramref name="check"/>) until its door is open; then, found empty, the same one (<paramref name="lookedIn"/>, kept by
    /// the caller) until its door is back ajar: it swung shut through the hood (review 12-20).</summary>
    public static FrontRoomsHideCloset SwingAhead(ref FrontRoomsHideCloset lookedIn, FrontRoomsHideSpot check, bool pulling, Vector3 at)
    {
        var closet = check != null ? check.Closet : null;
        if (closet != null && closet.Open01 >= .98f) { lookedIn = closet; return null; }
        if (lookedIn != null && !pulling && lookedIn.Hinge != null && lookedIn.Open01 > FrontRoomsHideCloset.DefaultOpen + .01f && InReach(lookedIn.transform.position, at)) return lookedIn;
        lookedIn = null;
        return closet != null && closet.Hinge != null && InReach(check.StandPoint, at) ? closet : null;
    }

    static bool InReach(Vector3 p, Vector3 at)
    {
        p -= at;
        p.y = 0f;
        return p.sqrMagnitude < 9f;
    }

    // A closet's door as it swings: how far its colliders reach from the hinge, and their top (world y). Read once a closet.
    static FrontRoomsHideCloset swingOf;
    static float swingReach, swingTop;
    static readonly System.Collections.Generic.List<BoxCollider> swingBoxes = new System.Collections.Generic.List<BoxCollider>(8);

    static void MeasureSwing(FrontRoomsHideCloset closet)
    {
        swingOf = closet;
        swingReach = 0f;
        swingTop = float.MinValue;
        closet.Hinge.GetComponentsInChildren(true, swingBoxes);
        for (var i = 0; i < swingBoxes.Count; i++)
        {
            var b = swingBoxes[i];
            for (var k = 0; k < 8; k++)
            {
                var w = b.transform.TransformPoint(b.center + .5f * Vector3.Scale(b.size, new Vector3((k & 1) == 0 ? -1f : 1f, (k & 2) == 0 ? -1f : 1f, (k & 4) == 0 ? -1f : 1f)));
                var l = closet.Hinge.InverseTransformPoint(w);
                swingReach = Mathf.Max(swingReach, Mathf.Sqrt(l.x * l.x + l.z * l.z));
                swingTop = Mathf.Max(swingTop, w.y);
            }
        }
        swingBoxes.Clear();
    }

    /// <summary>The chairs (Red 12-19 19:38:16): the corridor's half width (m) a chair must come within to be in the Relay's way at a
    /// look, and the farthest its pivot may stand from the Relay's feet to be shoved (the body checks the boot's reach itself).</summary>
    public const float ShoveCorridor = .45f, ShoveReachMax = 1.7f;

    // ------------------------------------------------------------------ A97 item 7: the lens's standby in its own shed
    // The shed look (structures_assets/lamp_territory/shed_look/design.md 6): in a shed lamp circuit the production body's lens
    // stands by at FrontRoomsRelayLens.ShedStandbyLevel. The run's map from the game's run events by a static hook (no game-file
    // edit), always kept (as the frame step's, without its flag); TickAnimation reads only the Relay's own cell (IsShed: one
    // dictionary lookup, no allocation). Without a run (edit mode, the tests' rigs) nothing is shed.
    static FrontRoomsMapWorld shedMap;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookShedStandby()
    {
        FrontRooms3DGame.MapRunStarted -= OnShedRunStarted;
        FrontRooms3DGame.MapRunStarted += OnShedRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnShedRunEnded;
        FrontRooms3DGame.MapRunEnded += OnShedRunEnded;
        shedMap = null;
    }

    static void OnShedRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay) => shedMap = map;
    static void OnShedRunEnded() => shedMap = null;

    // ------------------------------------------------------------------ V6 (C12): the frame step over a window sill
    // The hunter's frame step (FrontRoomsMapHunter.WindowStepping / WindowStepProgress / WindowStepped: RELAY 5, C12) drives the
    // body over the sill. Read from the run's hunter by a static hook on the game's run events (no game-file edit), and kept only
    // when the run's map has the sashPry flag on (FrontRoomsMapWorld.SashPry; the hunter takes no frame step without it). With
    // the flag off (FrontRoomsLevel0.asset: sashPry 0) the hook keeps nothing and TickAnimation reads one null.
    static FrontRoomsMapWorld stepMap;
    static FrontRoomsMapHunter stepRelay;
    static Vector3 stepCrossing;
    static bool stepCrossingKnown;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void HookWindowStep()
    {
        FrontRooms3DGame.MapRunStarted -= OnStepRunStarted;
        FrontRooms3DGame.MapRunStarted += OnStepRunStarted;
        FrontRooms3DGame.MapRunEnded -= OnStepRunEnded;
        FrontRooms3DGame.MapRunEnded += OnStepRunEnded;
        stepMap = null;
        stepRelay = null;
        stepCrossingKnown = false;
    }

    static void OnStepRunStarted(FrontRoomsMapWorld map, FrontRoomsMapHunter relay)
    {
        OnStepRunEnded();
        if (map == null || relay == null || !map.SashPry) return;
        stepMap = map;
        stepRelay = relay;
        relay.WindowStepped += OnWindowStepped;
    }

    static void OnStepRunEnded()
    {
        if (stepRelay != null) stepRelay.WindowStepped -= OnWindowStepped;
        stepMap = null;
        stepRelay = null;
        stepCrossingKnown = false;
    }

    static void OnWindowStepped(Vector3 crossing)
    {
        stepCrossing = crossing;
        stepCrossingKnown = true;
        stepNormalKnown = false;
    }

    /// <summary>
    /// V6: the run's frame step as the body takes it: progress 0-1 and the opening's crossing point and normal (world). The map's
    /// walls run on its grid axes and the crossing is on the edge of the cell the step starts from, so the normal is the grid axis
    /// nearest the way from that cell's centre to the crossing (half a cell along the normal, at most an off-centre opening's
    /// offset across it). False outside a step, without the flag, or before the step's WindowStepped was heard.
    /// </summary>
    bool WindowStepNow(out float progress, out Vector3 crossing, out Vector3 normal)
    {
        progress = -1f;
        crossing = stepCrossing;
        normal = stepNormal;
        if (stepRelay == null || stepMap == null || !stepMap.SashPry || !stepRelay.WindowStepping || !stepCrossingKnown) return false;
        progress = stepRelay.WindowStepProgress;
        if (!stepNormalKnown)
        {
            var grid = stepMap.transform.rotation;
            var d = Quaternion.Inverse(grid) * (crossing - stepMap.CellCenter(stepMap.CellOf(transform.position)));
            stepNormal = normal = grid * (Mathf.Abs(d.x) >= Mathf.Abs(d.z) ? new Vector3(Mathf.Sign(d.x), 0f, 0f) : new Vector3(0f, 0f, Mathf.Sign(d.z)));
            stepNormalKnown = true;
        }
        return true;
    }

    // The step's normal, worked out once on its first frame (the body has not left its cell yet); a new WindowStepped clears it.
    static Vector3 stepNormal;
    static bool stepNormalKnown;

    // The last step this rig drew (so a step that ends is let go of once).
    bool stepShown;

    /// <summary>Call at the impact moment of each door blow (0-based); the last one is the break-through.</summary>
    public void DoorBlow(int blow, int blowCount)
    {
        blowImpulse = 1f;
        finalBlow = blow >= blowCount - 1;
        if (productionBody != null) productionBody.DoorBlow(blow, blowCount, FrontRoomsSettings.ReduceFlashing);
    }

    /// <summary>Ceiling height of the room the Relay is in (2.4 / 2.9 / 5.4 m). The squeezed-giant
    /// rig blends its low / std / tall poses from it; the prototype rig ignores it.</summary>
    public float CeilingHeight { get; set; } = 2.9f;

    /// <summary>0..1 while crossing a 1.0 x 2.1 m doorway (0 outside). The squeezed-giant rig
    /// blends into its door-squeeze pose; the prototype rig ignores it.</summary>
    public float DoorSqueeze { get; set; }

    /// <summary>12-19 (game visual): the pull-out of a hidden player, 0..1 through the hiding line's tail
    /// (FrontRoomsMapHunter.HidePullSpot / HidePullLeft over HidePullOutSeconds), -1 none. The squeezed-giant rig
    /// reaches in, grabs and hauls back (FrontRoomsRelayBody.SetPull); the prototype rig ignores it.</summary>
    public float PullOut { get; set; } = -1f;

    /// <summary>12-19: the pull-out is from under a desk (it crouches and reaches under), else a closet or a storage corner.</summary>
    public bool PullLow { get; set; }

    /// <summary>12-19: world point the hands reach for in the pull-out (the hidden player's chest).</summary>
    public Vector3 PullTarget { get; set; }

    /// <summary>The back / hood / load scraping the ceiling: world contact point, at most
    /// ~2 per second while moving pressed under it. Raised only when <see cref="PressesCeiling"/>.</summary>
    public event Action<Vector3> CeilingBrush;

    /// <summary>Forcing through a door frame: (contact point, DoorSqueeze 0..1). Raised when the
    /// squeeze starts and again each time it gets 0.3 harder.</summary>
    public event Action<Vector3, float> Squeeze;

    /// <summary>Set by a rig whose body is pinned under the ceiling (the squeezed giant). The
    /// prototype rig leaves it false, so it never raises <see cref="CeilingBrush"/>.</summary>
    public bool PressesCeiling { get; set; }

    float brushCooldown;
    float squeezeLevel;

    Vector3? listenTarget;
    float blowImpulse;
    bool finalBlow;
    float lastGait;

    [Header("Materials")]
    [SerializeField] Material bodyMaterial;
    [SerializeField] Material headMaterial;
    [SerializeField] Material detailMaterial;

    [Header("Authoring bones")]
    [SerializeField] Transform rootBone;
    [SerializeField] Transform pelvis;
    [SerializeField] Transform spine;
    [SerializeField] Transform chest;
    [SerializeField] Transform neck;
    [SerializeField] Transform head;
    [SerializeField] Transform armL;
    [SerializeField] Transform forearmL;
    [SerializeField] Transform handL;
    [SerializeField] Transform armR;
    [SerializeField] Transform forearmR;
    [SerializeField] Transform handR;
    [SerializeField] Transform thighL;
    [SerializeField] Transform shinL;
    [SerializeField] Transform footL;
    [SerializeField] Transform thighR;
    [SerializeField] Transform shinR;
    [SerializeField] Transform footR;

    [Header("Production body (Night Shift)")]
    [Tooltip("Resources/Creatures/Relay_NightShift when it exists. Off: the primitive rig.")]
    [SerializeField] bool useProductionBody = true;
    [Tooltip("Red's open neck call: 0 = the long craned neck (default), 1 = the face about 0.3 m higher.")]
    [SerializeField, Range(0f, 1f)] float faceLift;
    FrontRoomsRelayBody productionBody;
    bool legacyHidden;

    [Header("Motion")]
    [SerializeField] MotionState previewState = MotionState.IdleListen;
    [SerializeField, Range(.4f, 2.5f)] float previewSpeed = 1f;
    [SerializeField, Range(.1f, 1f)] float bodyScale = 1f;

    float animationTime;
    MotionState currentState;
    bool generated;

    public Transform Body => chest;
    public Transform Head => head;
    public Transform ArmLeft => armL;
    public Transform ArmRight => armR;
    public Transform LegLeft => thighL;
    public Transform LegRight => thighR;
    public MotionState State => currentState;

    void OnEnable()
    {
        EnsureRig();
        if (productionBody != null) productionBody.Rearm();
        if (!Application.isPlaying) TickAnimation(0f, previewState, true, previewSpeed);
    }

    void Update()
    {
        if (!Application.isPlaying)
        {
            EnsureRig();
            TickAnimation(Time.deltaTime, previewState, true, previewSpeed);
        }
    }

    /// <summary>Assign materials from the authored FrontRooms palette.</summary>
    public void Configure(Material body, Material headMaterialOverride, Material detail)
    {
        bodyMaterial = body;
        headMaterial = headMaterialOverride;
        detailMaterial = detail;
        EnsureRig();
        ApplyMaterials();
    }

    public void EnsureRig()
    {
        if (useProductionBody && productionBody != null && legacyHidden) return;
        if (rootBone != null && rootBone.IsChildOf(transform))
        {
            generated = true;
            ApplyMaterials();
        }
        else BuildRig();
        EnsureProductionBody();
    }

    void EnsureProductionBody()
    {
        if (useProductionBody && productionBody == null)
        {
            // a stale preview (edit mode, after a domain reload) is replaced, never doubled
            for (var i = transform.childCount - 1; i >= 0; i--)
            {
                var child = transform.GetChild(i);
                if (child.name != FrontRoomsRelayBody.ChildName) continue;
                if (Application.isPlaying) Destroy(child.gameObject); else DestroyImmediate(child.gameObject);
            }
            productionBody = FrontRoomsRelayBody.Create(transform, !Application.isPlaying);
            if (productionBody != null) productionBody.SetCallbacks(RaiseStep, RaiseBrush, RaiseSqueeze);
        }
        else if (!useProductionBody && productionBody != null)
        {
            if (Application.isPlaying) Destroy(productionBody.gameObject); else DestroyImmediate(productionBody.gameObject);
            productionBody = null;
        }
        var hide = productionBody != null;
        if (hide == legacyHidden || rootBone == null) return;
        legacyHidden = hide;
        // the primitives stay in the scene (forceRenderingOff is not serialised): the scene file never changes
        foreach (var r in rootBone.GetComponentsInChildren<Renderer>(true)) if (r != null) r.forceRenderingOff = hide;
    }

    void RaiseStep(int foot, Vector3 at) => Step?.Invoke(foot, at);
    void RaiseBrush(Vector3 at) => CeilingBrush?.Invoke(at);
    void RaiseSqueeze(Vector3 at, float squeeze) => Squeeze?.Invoke(at, squeeze);

    /// <summary>
    /// Drives the rig from the encounter state machine. No Animator component
    /// or per-frame allocations are required; replacing the visual children
    /// with a skinned mesh later does not change the state contract.
    /// </summary>
    public void TickAnimation(float deltaTime, MotionState state, bool moving, float speedScale)
    {
        EnsureRig();
        currentState = state;
        animationTime += Mathf.Max(0f, deltaTime) * Mathf.Max(.1f, speedScale);
        // the pool family's water rings (research/bathroom_rooms/70_look_build.md 6.10): the Relay leaves footsteps and a
        // wake in registered water; away from water (no FrontRoomsWaterSurface) it only notes the position
        if (Application.isPlaying) FrontRoomsWaterRings.ReportBody(FrontRoomsWaterRings.Body.Relay, transform.position, .3f);
        if (productionBody != null)
        {
#if FRONTROOMS_RELAY_V2
            productionBody.SetHold(HoldNow);
#endif
            // V6 (C12): the frame step over a window sill (stepRelay is null unless the run's sashPry flag is on)
            if (stepRelay != null || stepShown)
            {
                stepShown = WindowStepNow(out var stepProgress, out var stepAt, out var stepAxis);
                productionBody.SetWindowStep(stepShown ? stepProgress : -1f, stepAt, stepAxis);
            }
            // A97 item 7: the lens's standby in its own shed circuit (its own cell only)
            // (and in the dark the black and white round it makes: FrontRoomsWarnLook, A106)
            var dark = false;
            if (shedMap != null && shedMap.Cache != null)
            {
                var under = shedMap.CellOf(transform.position);
                dark = shedMap.IsShed(under) || shedMap.LookDark(under);
            }
            productionBody.Lens.InShed = dark;
            // cadence from the body's measured ground speed (speedScale is not used); hooks raised by the body
            productionBody.SetPull(PullOut, PullLow, PullTarget);   // 12-19: the pull-out's arms (-1 none)
#if FRONTROOMS_RELAY_V2
            if (checkSpot != null && Application.isPlaying)
            {
                var spot = checkSpot;
                checkSpot = null;
                ShoveBlockingChair(spot.HidePoint);   // the chairs: a chair in the way is shoved aside first
            }
            if (Application.isPlaying) DoorAhead = mapRelay != null ? SwingAhead(ref doorLookedIn, mapRelay.HideCheckSpot, mapRelay.HidePullSpot != null, transform.position) : null;
#endif
            if (DoorAhead != null && DoorAhead != swingOf) MeasureSwing(DoorAhead);
            productionBody.SetDoorSwing(DoorAhead != null ? DoorAhead.Hinge.position : Vector3.zero, DoorAhead != null ? swingReach : 0f, swingTop);
            productionBody.Tick(deltaTime, state, moving, CeilingHeight, DoorSqueeze, listenTarget, faceLift, FrontRoomsSettings.ReduceFlashing);
            PressesCeiling = productionBody.PressesCeiling;
            if (Application.isPlaying) productionBody.EnsureGlassMirror();
            return;
        }
        var gaitRate = state == MotionState.Run ? 11.5f : state == MotionState.Walk ? 7.2f : 2.1f;
        var gait = moving ? Mathf.Sin(animationTime * gaitRate) : Mathf.Sin(animationTime * 2.1f) * .08f;
        var opposite = moving ? Mathf.Sin(animationTime * gaitRate + Mathf.PI) : -gait;
        var stride = state == MotionState.Run ? 34f : state == MotionState.Walk ? 22f : 6f;
        var armSwing = state == MotionState.Run ? 30f : state == MotionState.Walk ? 20f : 5f;
        var crouch = state == MotionState.Run ? .08f : state == MotionState.BreakDoor ? .13f : 0f;
        // V6 (C12): the prototype body crouches through a window's frame (stepRelay is null unless sashPry is on)
        if (stepRelay != null && WindowStepNow(out var primitiveStep, out _, out _)) crouch += .30f * Mathf.Sin(Mathf.PI * primitiveStep);

        if (pelvis != null)
        {
            pelvis.localPosition = new Vector3(0f, .92f - crouch + Mathf.Abs(gait) * (moving ? .025f : .01f), 0f);
            pelvis.localRotation = Quaternion.Euler(0f, 0f, gait * (moving ? 2.5f : 1.2f));
        }
        if (spine != null) spine.localRotation = Quaternion.Euler(-9f - crouch * 22f, 0f, gait * 1.8f);
        if (chest != null) chest.localRotation = Quaternion.Euler(-4f - crouch * 18f, 0f, -gait * 1.5f);
        var listening = state == MotionState.IdleListen || state == MotionState.Search;
        var targetYaw = 0f;
        if (listening && listenTarget.HasValue)
        {
            // Latched turn toward the noise: quantised to 15 deg steps (held poses, snapped turns).
            var local = transform.InverseTransformPoint(listenTarget.Value);
            targetYaw = Mathf.Clamp(Mathf.Atan2(local.x, local.z) * Mathf.Rad2Deg, -70f, 70f);
            targetYaw = Mathf.Round(targetYaw / 15f) * 15f;
        }
        var sway = listening && !listenTarget.HasValue ? 1f : .3f;
        if (neck != null) neck.localRotation = Quaternion.Euler(0f, targetYaw * .4f + Mathf.Sin(animationTime * 1.8f) * (state == MotionState.IdleListen ? 7f : 2.5f) * sway, 0f);
        if (head != null) head.localRotation = Quaternion.Euler(state == MotionState.BreakDoor ? -8f : 0f, targetYaw * .6f + Mathf.Sin(animationTime * 1.65f) * (state == MotionState.IdleListen ? 9f : 3f) * sway, 0f);
        // Door blow: a forward chest snap that decays; the final blow carries through further.
        if (blowImpulse > 0f)
        {
            if (chest != null) chest.localRotation *= Quaternion.Euler(blowImpulse * (finalBlow ? 22f : 14f), 0f, 0f);
            blowImpulse = Mathf.Max(0f, blowImpulse - deltaTime * (finalBlow ? 2.2f : 4f));
        }
        // Foot plants from the gait phase: a zero crossing of the stride sine.
        if (moving && deltaTime > 0f && Step != null && Mathf.Sign(gait) != Mathf.Sign(lastGait) && lastGait != 0f)
        {
            var foot = gait > 0f ? 1 : 0;
            var footBone = foot == 0 ? footL : footR;
            Step(foot, footBone != null ? footBone.position : transform.position);
        }
        lastGait = moving ? gait : 0f;

        // Body-contact events for the sound chat.
        brushCooldown -= deltaTime;
        if (PressesCeiling && moving && brushCooldown <= 0f && CeilingBrush != null)
        {
            brushCooldown = .5f;
            var top = transform.position + Vector3.up * (CeilingHeight - .02f);
            CeilingBrush(top + transform.forward * .1f);
        }
        if (DoorSqueeze <= .01f) squeezeLevel = 0f;
        else if (Squeeze != null && (squeezeLevel == 0f || DoorSqueeze >= squeezeLevel + .3f))
        {
            squeezeLevel = Mathf.Max(DoorSqueeze, .01f);
            Squeeze(transform.position + Vector3.up * 1.5f, DoorSqueeze);
        }

        if (armL != null) armL.localRotation = Quaternion.Euler(gait * armSwing, 0f, -7f);
        if (armR != null) armR.localRotation = Quaternion.Euler(opposite * armSwing, 0f, 7f);
        if (forearmL != null) forearmL.localRotation = Quaternion.Euler(state == MotionState.BreakDoor ? -42f : 12f + opposite * 8f, 0f, 0f);
        if (forearmR != null) forearmR.localRotation = Quaternion.Euler(state == MotionState.BreakDoor ? -42f : 12f + gait * 8f, 0f, 0f);
        if (handL != null) handL.localRotation = Quaternion.Euler(state == MotionState.BreakDoor ? -12f : 0f, 0f, 0f);
        if (handR != null) handR.localRotation = Quaternion.Euler(state == MotionState.BreakDoor ? -12f : 0f, 0f, 0f);

        if (thighL != null) thighL.localRotation = Quaternion.Euler(opposite * stride, 0f, 0f);
        if (thighR != null) thighR.localRotation = Quaternion.Euler(gait * stride, 0f, 0f);
        if (shinL != null) shinL.localRotation = Quaternion.Euler(Mathf.Max(0f, -opposite) * stride * .7f, 0f, 0f);
        if (shinR != null) shinR.localRotation = Quaternion.Euler(Mathf.Max(0f, -gait) * stride * .7f, 0f, 0f);
        if (footL != null) footL.localRotation = Quaternion.Euler(-Mathf.Max(0f, opposite) * 10f, 0f, 0f);
        if (footR != null) footR.localRotation = Quaternion.Euler(-Mathf.Max(0f, gait) * 10f, 0f, 0f);

        if (state == MotionState.Stagger && rootBone != null)
            rootBone.localRotation = Quaternion.Euler(0f, Mathf.Sin(animationTime * 16f) * 4f, Mathf.Sin(animationTime * 13f) * 3f);
        else if (rootBone != null)
            rootBone.localRotation = Quaternion.identity;
    }

    void BuildRig()
    {
        var rigRoot = new GameObject("RELAY RIG / bones").transform;
        rigRoot.SetParent(transform, false);
        rigRoot.localPosition = Vector3.zero;
        rootBone = rigRoot;

        pelvis = Bone("pelvis", rootBone, new Vector3(0f, .92f, 0f));
        spine = Bone("spine", pelvis, new Vector3(0f, .55f, 0f));
        chest = Bone("chest", spine, new Vector3(0f, .42f, 0f));
        neck = Bone("neck", chest, new Vector3(0f, .62f, 0f));
        head = Bone("head", neck, new Vector3(0f, .22f, .02f));

        armL = Bone("upper arm L", chest, new Vector3(-.40f, .35f, 0f));
        forearmL = Bone("forearm L", armL, new Vector3(-.38f, -.04f, .02f));
        handL = Bone("hand L", forearmL, new Vector3(-.34f, -.04f, .04f));
        armR = Bone("upper arm R", chest, new Vector3(.40f, .35f, 0f));
        forearmR = Bone("forearm R", armR, new Vector3(.38f, -.04f, .02f));
        handR = Bone("hand R", forearmR, new Vector3(.34f, -.04f, .04f));

        thighL = Bone("thigh L", pelvis, new Vector3(-.19f, -.55f, 0f));
        shinL = Bone("shin L", thighL, new Vector3(0f, -.60f, .02f));
        footL = Bone("foot L", shinL, new Vector3(0f, -.56f, .12f));
        thighR = Bone("thigh R", pelvis, new Vector3(.19f, -.55f, 0f));
        shinR = Bone("shin R", thighR, new Vector3(0f, -.60f, .02f));
        footR = Bone("foot R", shinR, new Vector3(0f, -.56f, .12f));

        Visual(PrimitiveType.Capsule, "body / hunched", chest, Vector3.zero, new Vector3(.68f, .78f, .53f), bodyMaterial);
        Visual(PrimitiveType.Cube, "shoulder asymmetry", chest, new Vector3(-.08f, .27f, -.03f), new Vector3(1.02f, .16f, .52f), bodyMaterial);
        Visual(PrimitiveType.Sphere, "blank head", head, Vector3.zero, new Vector3(.58f, .70f, .52f), headMaterial);
        Visual(PrimitiveType.Cube, "face void", head, new Vector3(0f, .02f, .255f), new Vector3(.37f, .08f, .018f), detailMaterial);
        Visual(PrimitiveType.Capsule, "arm upper L", armL, new Vector3(-.18f, -.12f, 0f), new Vector3(.20f, .46f, .20f), bodyMaterial);
        Visual(PrimitiveType.Capsule, "arm fore L", forearmL, new Vector3(-.15f, -.13f, .02f), new Vector3(.16f, .42f, .16f), bodyMaterial);
        Visual(PrimitiveType.Cube, "hand L", handL, new Vector3(-.06f, -.10f, .05f), new Vector3(.22f, .18f, .18f), detailMaterial);
        Visual(PrimitiveType.Capsule, "arm upper R", armR, new Vector3(.18f, -.12f, 0f), new Vector3(.20f, .46f, .20f), bodyMaterial);
        Visual(PrimitiveType.Capsule, "arm fore R", forearmR, new Vector3(.15f, -.13f, .02f), new Vector3(.16f, .42f, .16f), bodyMaterial);
        Visual(PrimitiveType.Cube, "hand R", handR, new Vector3(.06f, -.10f, .05f), new Vector3(.22f, .18f, .18f), detailMaterial);
        Visual(PrimitiveType.Capsule, "thigh L", thighL, new Vector3(0f, -.30f, 0f), new Vector3(.25f, .54f, .25f), bodyMaterial);
        Visual(PrimitiveType.Capsule, "shin L", shinL, new Vector3(0f, -.29f, .03f), new Vector3(.18f, .54f, .18f), bodyMaterial);
        Visual(PrimitiveType.Cube, "foot L", footL, new Vector3(0f, -.08f, .12f), new Vector3(.22f, .15f, .42f), detailMaterial);
        Visual(PrimitiveType.Capsule, "thigh R", thighR, new Vector3(0f, -.30f, 0f), new Vector3(.25f, .54f, .25f), bodyMaterial);
        Visual(PrimitiveType.Capsule, "shin R", shinR, new Vector3(0f, -.29f, .03f), new Vector3(.18f, .54f, .18f), bodyMaterial);
        Visual(PrimitiveType.Cube, "foot R", footR, new Vector3(0f, -.08f, .12f), new Vector3(.22f, .15f, .42f), detailMaterial);
        generated = true;
        ApplyMaterials();
    }

    Transform Bone(string name, Transform parent, Vector3 position)
    {
        var bone = new GameObject(name).transform;
        bone.SetParent(parent, false);
        bone.localPosition = position * bodyScale;
        return bone;
    }

    Transform Visual(PrimitiveType type, string name, Transform parent, Vector3 position, Vector3 scale, Material material)
    {
        var visual = GameObject.CreatePrimitive(type);
        visual.name = name;
        visual.transform.SetParent(parent, false);
        visual.transform.localPosition = position * bodyScale;
        visual.transform.localScale = scale * bodyScale;
        var renderer = visual.GetComponent<Renderer>();
        if (renderer != null) renderer.sharedMaterial = material;
        var collider = visual.GetComponent<Collider>();
        if (collider != null)
        {
            if (Application.isPlaying) Destroy(collider);
            else DestroyImmediate(collider);
        }
        return visual.transform;
    }

    void ApplyMaterials()
    {
        if (!generated) return;
        foreach (var renderer in (rootBone != null ? rootBone : transform).GetComponentsInChildren<Renderer>(true))
        {
            if (renderer == null) continue;
            var name = renderer.gameObject.name;
            if (name.Contains("head") || name.Contains("blank")) renderer.sharedMaterial = headMaterial ?? bodyMaterial;
            else if (name.Contains("face") || name.Contains("hand") || name.Contains("foot")) renderer.sharedMaterial = detailMaterial ?? bodyMaterial;
            else renderer.sharedMaterial = bodyMaterial;
        }
    }
}
