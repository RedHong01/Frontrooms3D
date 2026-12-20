using System;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The office closet of the hiding spots (躲藏 plans it: 1.0 m along a plain wall, 2.1 m tall, 0.7 m out of it, at the spot's Doorway
/// pose; Red 2026-12-17 via 总控: "用办公室现成的地方，比如桌底和储物间"): a steel two-door wardrobe of about 1990, 36 x 24 x 78 in
/// (0.914 x 0.610 x 1.981 m), putty baked enamel (research/hide_cabinet, H-A; Red 2026-12-19: 「我也需要你以最高规格，给能够藏下一个人的
/// 柜子进行模型翻新，并且调研那个年代的柜子到底是什么形态的，给我几个选择。」, the pick the same day, 18:37: 「全部按推荐」).
/// It stands back against the wall; its own back is finished, so it can stand free.
/// The right-hand door as seen from the room moves: it carries the handle, hangs on the right jamb (closet-local -x) and opens out
/// (+z). The left-hand door stays shut. Both doors are louvred at a hiding person's eyes (HiddenDegrees). Inside are a hat shelf and
/// a rod with two coats and two bare hangers, pushed to the shut door's side; the floor is clear for the hidden body.
/// The moving door rests ajar (DefaultOpen), so the cabinet reads as one a person can get into. <see cref="SetOpen"/> moves it (game
/// time, eased): the hiding session drives it, and its 0 is the hidden view (HiddenDegrees). <see cref="Nudge"/> is the lesson's.
/// Models: Kit_SteelWardrobe_Body, _LeafR (the moving door) and _LeafL, Kit_CoatHung_Charcoal and _Camel, Kit_WireHanger. Where the
/// body's or a door's model is not in the build, that part is drawn as its plain boxes in the same putty steel.
/// Colliders, all ordinary (they stop sight, hands and bodies): the sides, back, top, base, jambs, head and shelf; both doors, the
/// moving one with its hinge; and, while hidden, a thin one across what the doors leave open between their edges. The louvres have
/// none: the game's sight lines pass them as the eye does, so what a hiding player sees the game counts as seen.
/// Built once, where nobody sees it. Outside Play (a chunk built for a capture) it builds the same, and SetOpen goes at once.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsHideCloset : MonoBehaviour
{
    /// <summary>The cabinet outside (wide, tall, deep), its floor over the room's, and its door opening (wide, and the head's height).</summary>
    public const float BodyW = .914f, BodyH = 1.981f, BodyD = .610f, Kick = .102f, OpeningW = .85f, OpeningTop = 1.943f;
    /// <summary>The gap behind its back, where the wall's cove base stands.</summary>
    public const float BackGap = .015f;
    /// <summary>The moving door's rest as a share of its full swing (16 degrees: it reads as ajar from 3 m), and that swing.</summary>
    public const float DefaultOpen = .16f, OpenDegrees = 100f;

    /// <summary>
    /// The hidden view: both doors shut, and the room seen through the louvres in the moving one. Each door carries 24 of them, 0.73 to
    /// 1.39 m over the room's floor, so that an ordinary man or woman can see out sitting, squatting or kneeling (Red 2026-12-19 22:55:
    /// 「这个孔洞是不是应该适当调高一点点，或者让整体孔洞上下多来几排，来fit 正常男性+女性都能看到的位置」; the pick, 23:1x: 「就用这个」).
    /// The moving door's degrees while hidden, and the hidden eye's place across the cabinet, behind that door's louvres (closet-local x).
    /// </summary>
    public const float HiddenDegrees = 0f, HideEyeX = -LouvreX;
    /// <summary>The louvres: each door's bank stands this far from the cabinet's middle, half this wide, and this high over the floor.</summary>
    public const float LouvreX = .25f, LouvreHalf = .127f, LouvreLow = .7285f, LouvreHigh = 1.3915f;
    /// <summary>
    /// The hidden eye over the hidden feet: crouched, and just over the lower edge of a gap between two blades. Through one gap it sees
    /// 5 degrees of height (the next blade hides as much again), so a figure far down a hall stands in that gap from its shins to its
    /// head, 0.45 to 2.7 m up at 25 m. 5 mm lower a blade would cut it at the chest; 5 mm higher it would lose the top of its head.
    /// </summary>
    public const float HideEye = .955f;
    /// <summary>The hidden feet, and the eye over them, stand this far behind the door plane (HideLocal).</summary>
    public const float HideBack = .125f;
    /// <summary>The nudge's degrees and seconds, and the same with Reduce Motion.</summary>
    public const float NudgeDegrees = 10f, NudgeSeconds = .6f, NudgeDegreesReduced = 5f, NudgeSecondsReduced = 1f;

    // The moving door as its model has it: the hinge axis (closet-local x, and how far in front of the door plane), the free edge and
    // the jamb either side of that axis, the door's thickness. The shut door is its mirror.
    const float HingeX = -.42275f, HingeOut = .005f, LeafEdge = .42125f, JambGap = .00225f;
    /// <summary>A door's thickness: from the door plane back.</summary>
    public const float LeafD = .01905f;
    // A door, hinge-local: from the jamb to its free edge and from the sill to the head, the 3 to 4.5 mm gaps round it taken in, so
    // that nothing slips past a shut door.
    static readonly Vector3 LeafSize = new Vector3(JambGap + LeafEdge, OpeningTop - Kick, LeafD);
    static readonly Vector3 LeafMiddle = new Vector3((LeafEdge - JambGap) * .5f, (Kick + OpeningTop) * .5f, -HingeOut - LeafD * .5f);
    // The middle of its free edge.
    static readonly Vector3 FreeEdge = new Vector3(LeafEdge, LeafMiddle.y, LeafMiddle.z);
    // The door stands under its rest (hidden, shut) when Open01 is this much under DefaultOpen.
    const float RestSlack = .005f;

    /// <summary>The hinge (its local Y is the hinge axis); the moving door turns about it.</summary>
    public Transform Hinge { get; private set; }
    /// <summary>The moving door.</summary>
    public Transform Leaf { get; private set; }
    /// <summary>0 hidden (the door at HiddenDegrees), DefaultOpen at rest, 1 open (OpenDegrees out into the room).</summary>
    public float Open01 { get; private set; }
    /// <summary>The inside (closet-local: x across, y up, z out toward the room; the planned box's front at z = 0).</summary>
    public Bounds Inner { get; private set; }
    /// <summary>The hidden feet (closet-local, on the room's floor): HideBack behind the door plane, HideEyeX across.</summary>
    public Vector3 HideLocal => new Vector3(HideEyeX, 0f, doorZ - HideBack);
    /// <summary>The middle of the moving door at the crouched eye's height (world): where its sounds are made.</summary>
    public Vector3 PeekPoint => Leaf != null ? Leaf.TransformPoint(new Vector3(LeafMiddle.x, FrontRoomsHideSpots.ClosetEyeHeight, LeafMiddle.z)) : transform.position;
    /// <summary>The middle of the way in across the cabinet (closet-local x): the moving door's half of the opening.</summary>
    public float OpeningCentreX => -OpeningW * .25f;

    /// <summary>
    /// A nudge begins (for the creak and its caption): the closet, the middle of the moving door's free edge where it starts (world),
    /// the degrees it turns and the seconds it takes. Raised once, before the swing; never when Nudge refuses.
    /// </summary>
    public static event Action<FrontRoomsHideCloset, Vector3, float, float> Nudged;

    // The door plane (closet-local z), and the swing: from and to, both as Open01 and in degrees (they part under the rest).
    float doorZ, degrees, openFrom, openTo, degreesFrom, degreesTo, t, seconds;
    bool moving;
    BoxCollider hiddenGap;
    static readonly Collider[] nudgeHits = new Collider[16];

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics() => Nudged = null;

    /// <summary>
    /// Build the closet at <paramref name="doorway"/> (the middle of the planned box's front at floor height, facing out into the room),
    /// under <paramref name="parent"/> (a chunk root: it goes with the chunk). The cabinet has one size: <paramref name="width"/> and
    /// <paramref name="height"/> are the planned box's, and <paramref name="depth"/> is how far behind the doorway the wall is.
    /// </summary>
    public static FrontRoomsHideCloset Build(Transform parent, Pose doorway, float width = 1f, float height = 2.1f, float depth = .7f)
    {
        var go = new GameObject("hide closet (office)");
        if (parent != null) go.transform.SetParent(parent, true);
        go.transform.SetPositionAndRotation(doorway.position, doorway.rotation);
        var c = go.AddComponent<FrontRoomsHideCloset>();
        c.Make(Mathf.Max(BodyD + BackGap, depth));
        return c;
    }

    /// <summary>
    /// Open the moving door (1), rest it (DefaultOpen) or take it to the hidden view (0), from wherever it stands, over this many
    /// seconds (0, or outside Play: at once). Game time.
    /// </summary>
    public void SetOpen(float open01, float overSeconds = .6f)
    {
        open01 = Mathf.Clamp01(open01);
        moving = overSeconds > 0f && Application.isPlaying;
        if (!moving)
        {
            Turn(open01, DegreesAt(open01));
            return;
        }
        openFrom = Open01;
        openTo = open01;
        degreesFrom = degrees;
        degreesTo = DegreesAt(open01);
        t = 0f;
        seconds = overSeconds;
    }

    /// <summary>
    /// The moving door's opening (world): its middle on the floor in the door plane, the way out of it, half its width, and the heights
    /// (world y) of its sill and its head. For what passes through it. False before the closet is built.
    /// </summary>
    public bool OpeningWorld(out Vector3 centre, out Vector3 outward, out float halfWidth, out float bottom, out float top)
    {
        centre = transform.TransformPoint(new Vector3(OpeningCentreX, 0f, doorZ));
        outward = transform.forward;
        halfWidth = OpeningW * .25f;
        bottom = transform.position.y + Kick;
        top = transform.position.y + OpeningTop;
        return Leaf != null;
    }

    /// <summary>
    /// The lesson's nudge (教程设计, research/tutorial/20_requests.md OP5): the moving door eases NudgeDegrees further open by itself and
    /// stays there; with Reduce Motion half as far and slower. False, and nothing happens, while it moves, while it stands under its
    /// rest (hidden, shut), outside Play, or where it would touch the player or anything else solid. Cheap enough to ask every frame:
    /// a refusal allocates and logs nothing. Picture only; Nudged tells the sound.
    /// </summary>
    public bool Nudge()
    {
        if (moving || Open01 < DefaultOpen - RestSlack || !Application.isPlaying) return false;
        var reduced = FrontRoomsHandheld.ReduceMotion;
        var by = reduced ? NudgeDegreesReduced : NudgeDegrees;
        var to = degrees + by;
        if (to > OpenDegrees) return false;
        var turn = transform.rotation * Quaternion.Euler(0f, -to, 0f);
        var n = Physics.OverlapBoxNonAlloc(Hinge.position + turn * LeafMiddle, LeafSize * .5f, nudgeHits, turn, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
            if (!nudgeHits[i].transform.IsChildOf(transform)) return false;
        var over = reduced ? NudgeSecondsReduced : NudgeSeconds;
        Nudged?.Invoke(this, Leaf.TransformPoint(FreeEdge), by, over);
        SetOpen(to / OpenDegrees, over);
        return true;
    }

    // The moving door's degrees at an Open01: its share of the swing, and never shut past the hidden view.
    static float DegreesAt(float open01) => Mathf.Max(HiddenDegrees, OpenDegrees * open01);

    void Update()
    {
        if (!moving) return;
        var dt = Time.deltaTime;
        if (dt <= 0f) return;
        t += dt;
        var k = Mathf.Clamp01(t / seconds);
        k = k * k * (3f - 2f * k);
        Turn(Mathf.Lerp(openFrom, openTo, k), Mathf.Lerp(degreesFrom, degreesTo, k));
        if (t >= seconds) moving = false;
    }

    void Turn(float open01, float to)
    {
        Open01 = open01;
        degrees = to;
        Hinge.localRotation = Quaternion.Euler(0f, -to, 0f);
        hiddenGap.enabled = open01 < DefaultOpen - RestSlack;
    }

    // ---------- building

    void Make(float depth)
    {
        doorZ = BodyD + BackGap - depth;
        // the models' origin: the middle of the cabinet's footprint, on the floor
        var o = new Vector3(0f, 0f, doorZ - BodyD * .5f);
        Inner = new Bounds(new Vector3(0f, 1.041f, doorZ - .317f), new Vector3(.912f, 1.878f, .584f));

        // the body: the sides and the jambs, then the back, the top, the base, the head and the hat shelf. The steel is 0.76 mm; its
        // sheets are 16 mm here, so that no query slips through one
        var plain = !Kit("Kit_SteelWardrobe_Body", transform, o);
        const float sheet = .016f, jamb = (BodyW - OpeningW) * .5f;
        for (var side = -1; side <= 1; side += 2)
        {
            Solid(transform, o + new Vector3(side * (BodyW - sheet) * .5f, BodyH * .5f, 0f), new Vector3(sheet, BodyH, BodyD), plain);
            Solid(transform, new Vector3(side * (OpeningW + jamb) * .5f, LeafMiddle.y, doorZ - .0127f), new Vector3(jamb, OpeningTop - Kick, .0254f), plain);
        }
        Solid(transform, o + new Vector3(0f, BodyH * .5f, (sheet - BodyD) * .5f), new Vector3(BodyW, BodyH, sheet), plain);
        Solid(transform, o + new Vector3(0f, BodyH - sheet * .5f, 0f), new Vector3(BodyW, sheet, BodyD), plain);
        Solid(transform, o + new Vector3(0f, Kick * .5f, 0f), new Vector3(BodyW, Kick, BodyD), plain);
        Solid(transform, new Vector3(0f, (OpeningTop + BodyH) * .5f, doorZ - .019f), new Vector3(OpeningW, BodyH - OpeningTop, .038f), plain);
        Solid(transform, o + new Vector3(0f, 1.610f, -.0175f), new Vector3(.909f, .032f, .569f), plain);

        // the shut door, then the moving one on its hinge
        var shut = Part("leaf fixed", transform, new Vector3(-HingeX, 0f, doorZ + HingeOut));
        Door(shut, -1f, "Kit_SteelWardrobe_LeafL");
        Hinge = Part("door hinge", transform, new Vector3(HingeX, 0f, doorZ + HingeOut));
        Leaf = Part("door leaf", Hinge, Vector3.zero);
        Door(Leaf, 1f, "Kit_SteelWardrobe_LeafR");

        // while hidden, what the doors leave open from edge to edge: the crack, or the 3 mm between them when both are shut
        var shutEdge = shut.localPosition + new Vector3(-FreeEdge.x, FreeEdge.y, FreeEdge.z);
        var across = Hinge.localPosition + Quaternion.Euler(0f, -HiddenDegrees, 0f) * FreeEdge - shutEdge;
        var gap = Part("hidden gap", transform, shutEdge + across * .5f);
        gap.localRotation = Quaternion.LookRotation(across, Vector3.up);
        hiddenGap = Solid(gap, Vector3.zero, new Vector3(.006f, LeafSize.y, across.magnitude + LeafD));

        // on the rod, across it as a hanger stands: the coats with their fronts to the free side
        const float rod = 1.560f;
        Kit("Kit_CoatHung_Charcoal", transform, o + new Vector3(.262f, rod, 0f), -104f);
        Kit("Kit_CoatHung_Camel", transform, o + new Vector3(.092f, rod, 0f), -79f);
        Kit("Kit_WireHanger", transform, o + new Vector3(-.032f, rod, 0f), -99f);
        Kit("Kit_WireHanger", transform, o + new Vector3(-.078f, rod, 0f), -74f);

        Turn(DefaultOpen, DegreesAt(DefaultOpen));
    }

    // A door on its hinge (side 1: the moving one; -1: the shut one, its mirror): its model, and its solids: what stands under, over and
    // either side of its louvres. Its shadow is a plain slab's: the lamps' shadow maps are too coarse for the blades and the lever,
    // which came out as a row of ghosts down the door.
    static void Door(Transform on, float side, string kit)
    {
        var model = FrontRoomsKitLibrary.Spawn(kit, on, Vector3.zero, 0f, null, false, null, false);
        var plain = model == null;
        if (!plain)
        {
            foreach (var r in model.GetComponentsInChildren<MeshRenderer>(true)) r.shadowCastingMode = ShadowCastingMode.Off;
            var size = new Vector3(LeafEdge, OpeningTop - Kick - .008f, LeafD - .004f);
            Box(on, "door shadow", new Vector3(side * LeafEdge * .5f, LeafMiddle.y, LeafMiddle.z - .002f), size).shadowCastingMode = ShadowCastingMode.ShadowsOnly;
        }
        const float jambEnd = -JambGap, louvre = -LouvreX - HingeX, near = louvre - LouvreHalf, far = louvre + LouvreHalf;
        Slab(on, side, jambEnd, LeafEdge, Kick, LouvreLow, plain);
        Slab(on, side, jambEnd, LeafEdge, LouvreHigh, OpeningTop, plain);
        Slab(on, side, jambEnd, near, LouvreLow, LouvreHigh, plain);
        Slab(on, side, far, LeafEdge, LouvreLow, LouvreHigh, plain);
    }

    static void Slab(Transform on, float side, float x0, float x1, float y0, float y1, bool plain) =>
        Solid(on, new Vector3(side * (x0 + x1) * .5f, (y0 + y1) * .5f, LeafMiddle.z), new Vector3(x1 - x0, y1 - y0, LeafD), plain);

    // A model of the cabinet, its colliders ours. False when it is not in the build (the kit library says so once).
    static bool Kit(string kit, Transform parent, Vector3 local, float yaw = 0f) =>
        FrontRoomsKitLibrary.Spawn(kit, parent, local, yaw, null, false, null, false) != null;

    static Transform Part(string name, Transform parent, Vector3 local)
    {
        var part = new GameObject(name).transform;
        part.SetParent(parent, false);
        part.localPosition = local;
        return part;
    }

    // One solid of the cabinet: a box collider on its part and, where the part's model is missing, the plain putty box itself.
    static BoxCollider Solid(Transform on, Vector3 centre, Vector3 size, bool plain = false)
    {
        var solid = on.gameObject.AddComponent<BoxCollider>();
        solid.center = centre;
        solid.size = size;
        if (plain) Box(on, "plain box", centre, size);
        return solid;
    }

    static MeshRenderer Box(Transform on, string name, Vector3 centre, Vector3 size)
    {
        var box = Part(name, on, centre);
        box.localScale = size;
        box.gameObject.AddComponent<MeshFilter>().sharedMesh = Resources.GetBuiltinResource<Mesh>("Cube.fbx");
        var drawn = box.gameObject.AddComponent<MeshRenderer>();
        drawn.sharedMaterial = FrontRoomsSurfaces.Get("Prop_SteelPutty");
        return drawn;
    }
}
