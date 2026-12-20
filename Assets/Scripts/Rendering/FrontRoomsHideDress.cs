using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Hide-spot dressing (the 12-17 round, for 躲藏: the hiding logic is theirs, the look of the spots is ours). Closet: the office closet
/// at a planned spot (FrontRoomsHideCloset).
/// DeskKnee: a Kit_OfficeDesk's knee space made clear to hide in: the chair rolled out of it and turned aside, anything standing in
/// it on the floor (a bin, a carton) moved out of it, and (by default) the desk's one solid collider replaced by its real parts (the
/// top, the pedestal, the modesty panel, the four legs, the front apron, the cross brace under the top), so a crouched player fits
/// under it. The knee space of the kit (Tools/Blender/frontrooms_kit/assets/office_desk.py: the 30" x 60" steel-frame desk, its
/// pedestal at the user's right, the modesty panel at the back) is 0.99 m wide, 0.66 m deep and 0.666 m clear under the apron;
/// <see cref="OfficeDeskKnee"/> is it in the desk's local frame (front = +Z), returned for the hiding session's camera and trigger.
/// Nothing here moves while it is seen: call it when the spot is built (a room's dressing), not in view. Works outside Play too (a
/// chunk built for a capture).
/// Every move is tested first (12-19, the interaction line's clip round; Red 12-19 17:0x: no clipping in any case):
/// Physics.SyncTransforms (it runs outside Play too), then Physics.OverlapBoxNonAlloc of the thing's own box at the target (its
/// renderers' bounds in its own frame, 5 mm in from every side, its bottom 5 mm over the floor; triggers, its own colliders and the
/// desk's own colliders pass), so nothing is put into another desk, a divider panel, a wall or a chair (render-only things, which
/// have no collider, are not seen).
/// - Chairs (pivot in the knee's front zone: the knee and 0.8 m in front of it) go first: ChairOut at +ChairTurn, then at
///   -ChairTurn, then 0.45 m and 0.35 m with both turns. A roll too short to take the pivot out of the front zone is lengthened to
///   0.01 m past its far side, so no chair stays in front of the knee (a workstation's chair standing 0.15-0.26 m from the desk
///   rolls 0.55-0.66 m). The first clear one wins; none clear: the one whose box meets least (by volume), still out of the front
///   zone, and a warning names the desk.
/// - Things standing on the floor in the knee (the pivot over the knee and under the apron: a monitor, a keyboard or a phone on the
///   top is not in it and stays where it is) go to the first clear of (1) beside the open end as before, 0.22 m past the knee, when
///   that clears the open-end legs; (2) tucked against those legs, 5 mm off their outer face; (3) in front of the open-end corner:
///   turned square to the desk with its shallower side out, centred on the corner (further out if its inner side would come within
///   5 mm of the crawl: the knee's middle plus the player's radius), its back 5 mm in front of the desk's front edge and its front
///   inside the strip the nearest stand try leaves (FrontRoomsHideSpots' stand tries begin 0.60 m out, the body 0.30 m round them).
///   In a workstation (1) and (2) meet the divider panel 0.03 m past the legs, so a bin goes to (3). None clear: the thing is hidden
///   (SetActive false), out of view as all dressing is.
/// </summary>
public static class FrontRoomsHideDress
{
    public const string OfficeDeskKit = "Kit_OfficeDesk";
    /// <summary>Kit_OfficeDesk's knee space, desk-local (x across, y up, z to the user's side).</summary>
    public static readonly Bounds OfficeDeskKnee = new Bounds(new Vector3(.197f, .333f, .0255f), new Vector3(.99f, .666f, .711f));
    /// <summary>
    /// The hidden player's eye under Kit_OfficeDesk, desk-local (the frame of <see cref="OfficeDeskKnee"/>): D-B, Red 2026-12-19 18:37
    /// (the desk review's pick). The body lies along the knee's 0.99 m width, the head at the desk's open end (+x, the user's left),
    /// turned to the room; the eye 0.50 m over the floor and 0.27 m inside the front edge (z 0.381). The hiding session reads it for
    /// Kit_OfficeDesk (FrontRoomsHideSpots' desk spot: x and z are the hidden feet; the eye's height stays DeskEyeHeight under the apron).
    /// </summary>
    public static readonly Vector3 OfficeDeskHideEye = new Vector3(.419f, .50f, .110f);
    /// <summary>Where a chair in front of the knee rolls to: this much further out (m) and turned (degrees).</summary>
    public const float ChairOut = .55f, ChairTurn = 35f;

    // the desk's parts as colliders, desk-local (Blender X -> -x, Y -> -z, Z -> y; office_desk.py's numbers)
    static readonly Vector3[] PartCentres =
    {
        new Vector3(0f, .725f, 0f),            // top slab
        new Vector3(-.492f, .355f, .071f),     // pedestal
        new Vector3(0f, .496f, -.333f),        // modesty panel
        new Vector3(.712f, .363f, .331f), new Vector3(-.712f, .363f, .331f),
        new Vector3(.712f, .363f, -.331f), new Vector3(-.712f, .363f, -.331f),   // legs
        new Vector3(.197f, .688f, .327f),      // front apron over the knee
        // the hat-channel cross brace under the top at mid-knee, right over the crawl (12-19; it had no collider): office_desk.py
        // _frame's 30 x 22 mm box at Blender (-0.20, (by0 + by1) / 2, UNDER - 0.011), by0 = -LEG_Y + 0.017 = -0.314,
        // by1 = LEG_Y - 0.0125 = 0.3185, UNDER = 0.7105: desk-local x 0.185..0.215, y 0.6885..0.7105, z -0.3185..0.314
        new Vector3(.2f, .6995f, -.00225f),
    };
    static readonly Vector3[] PartSizes =
    {
        new Vector3(1.524f, .03f, .762f),
        new Vector3(.38f, .71f, .56f),
        new Vector3(1.42f, .33f, .02f),
        new Vector3(.04f, .71f, .04f), new Vector3(.04f, .71f, .04f), new Vector3(.04f, .71f, .04f), new Vector3(.04f, .71f, .04f),
        new Vector3(.99f, .045f, .025f),
        new Vector3(.03f, .022f, .6325f),      // cross brace
    };

    // Kit_OfficeDesk, desk-local (office_desk.py): the open-end legs' outer face (LEG_X + LEG / 2), the top's end (W / 2) and the
    // underside of the top beyond the legs (its backer sheet, TOP - TOP_T - 0.0006).
    const float LegOuterX = .732f, DeskEndX = .762f, TopUnderY = .7094f;
    // A test box lies this far inside the thing's own box on every side, its bottom this far over the floor: touching is not clipping.
    const float Inset = .005f;
    // The nearest of FrontRoomsHideSpots' stand tries out from the desk's front (its DeskStandOut, private there), and how far past
    // the knee's front zone a chair's pivot ends when its roll had to be lengthened.
    const float NearestStandOut = .60f, ChairPast = .01f;
    // A chair's rolls (m), in this order, each at +ChairTurn and then at -ChairTurn.
    static readonly float[] ChairRolls = { ChairOut, .45f, .35f };
    static readonly Collider[] hits = new Collider[64];
    static readonly System.Globalization.CultureInfo Inv = System.Globalization.CultureInfo.InvariantCulture;

    /// <summary>
    /// Clear <paramref name="officeDesk"/>'s knee space (chairs out and turned, things standing in it on the floor moved out of it or
    /// hidden, every target tested first: see the class comment) and, with <paramref name="openCollider"/>, give the desk its real
    /// parts as colliders. Returns the knee space, desk-local (the kit's own frame: transform.TransformPoint maps it to world). Safe
    /// to call again: a dressed desk (FrontRoomsHideKnee) is left as it is.
    /// </summary>
    public static Bounds DeskKnee(GameObject officeDesk, bool openCollider = true)
    {
        if (officeDesk == null) return OfficeDeskKnee;
        // dressed already (a chunk read again): nothing moves twice
        if (officeDesk.TryGetComponent<FrontRoomsHideKnee>(out var done)) return done.Knee;
        var desk = officeDesk.transform;
        var knee = OfficeDeskKnee;
        // the knee and the space in front of it (where a chair stands), world, as a desk-oriented box
        var front = new Bounds(knee.center + new Vector3(0f, 0f, .5f), knee.size + new Vector3(.2f, .5f, .6f));
        var parent = desk.parent;
        if (parent != null)
        {
            // the tests see every collider where it stands now (the project does not sync on its own; outside Play too)
            Physics.SyncTransforms();
            // chairs first, so a thing moved out of the knee is tested against the chair where it was rolled to
            for (var pass = 0; pass < 2; pass++)
            {
                for (var i = 0; i < parent.childCount; i++)
                {
                    var t = parent.GetChild(i);
                    if (t == desk || !t.gameObject.activeInHierarchy) continue;
                    var local = desk.InverseTransformPoint(t.position);
                    var isChair = t.name.Contains("Chair") || t.name.Contains("Stool");
                    if (pass == 0)
                    {
                        if (isChair && front.Contains(new Vector3(local.x, front.center.y, local.z))) RollChair(desk, t, local, front);
                        continue;
                    }
                    // standing on the floor in the knee: the pivot over the knee and under the apron (what stands on the top stays)
                    var inKnee = local.y < knee.max.y && knee.Contains(new Vector3(local.x, knee.center.y, local.z));
                    if (!isChair && inKnee && Height(t) < .7f) MoveOut(desk, t, local, knee);
                }
            }
        }
        if (openCollider) OpenColliders(officeDesk);
        Physics.SyncTransforms();
        officeDesk.AddComponent<FrontRoomsHideKnee>().Knee = knee;
        return knee;
    }

    // A chair in the knee's front zone rolled out along the desk's forward and turned, as someone pushed back from the desk and left:
    // the first clear of ChairRolls x (+ChairTurn, -ChairTurn), each lengthened when it would leave the pivot in the front zone. None
    // clear: the roll whose box meets least, still out of the front zone, and a warning.
    static void RollChair(Transform desk, Transform chair, Vector3 local, Bounds front)
    {
        var outDir = desk.TransformDirection(Vector3.forward);
        // the roll (m) that takes the pivot ChairPast beyond the front zone's far side (desk-local z, so the desk's scale counts)
        var past = (front.max.z + ChairPast - local.z) * Mathf.Abs(desk.lossyScale.z);
        var hasBox = LocalBox(chair, out var box);
        var from = chair.position;
        var turn = chair.rotation;
        var best = float.MaxValue;
        var bestPos = from;
        var bestRot = turn;
        var bestRoll = 0f;
        var bestTurn = 0f;
        var last = -1f;
        for (var r = 0; r < ChairRolls.Length; r++)
        {
            var roll = Mathf.Max(ChairRolls[r], past);
            if (Mathf.Abs(roll - last) < 1e-4f) continue;   // lengthened to a roll already tried
            last = roll;
            for (var s = 0; s < 2; s++)
            {
                var angle = s == 0 ? ChairTurn : -ChairTurn;
                var pos = from + outDir * roll;
                var rot = Quaternion.AngleAxis(angle, Vector3.up) * turn;
                var meets = hasBox ? Blocked(desk, chair, box, pos, rot) : 0f;
                if (meets <= 0f)
                {
                    Place(chair, pos, rot);
                    return;
                }
                if (meets < best)
                {
                    best = meets;
                    bestPos = pos;
                    bestRot = rot;
                    bestRoll = roll;
                    bestTurn = angle;
                }
            }
        }
        Place(chair, bestPos, bestRot);
        Debug.LogWarning("[FrontRoomsHideDress] no clear roll for " + chair.name + " at the desk at " + Metres(desk.position) + ": left "
            + bestRoll.ToString("0.00", Inv) + " m out, turned " + bestTurn.ToString("+0;-0", Inv) + " deg (the roll that meets least, "
            + (best * 1e6f).ToString("0", Inv) + " cm3 of other colliders' bounds), out of the knee's front zone");
    }

    // A thing standing on the floor in the knee moved out of it, to the first clear of (1) beside the open end where it went before,
    // (2) tucked against the open-end legs, (3) in front of the open-end corner, squared to the desk. None clear: hidden.
    static void MoveOut(Transform desk, Transform t, Vector3 local, Bounds knee)
    {
        // (1) the user's left (+x), 0.22 m past the knee, its depth kept inside the knee's
        var z = Mathf.Clamp(local.z, knee.min.z + .1f, knee.max.z - .1f);
        var beside = new Vector3(knee.max.x + .22f, local.y, z);
        if (!LocalBox(t, out var box))
        {
            // nothing drawn or solid that could meet anything: where it went before
            t.position = desk.TransformPoint(beside);
            return;
        }
        var turn = t.rotation;
        var foot = Footprint(desk, t, box, turn);
        // (1) and (2) stand beside the open end, under the top's overhang: only what is lower than its underside
        if (local.y + foot.max.y <= TopUnderY - Inset)
        {
            if (beside.x + foot.min.x >= LegOuterX + Inset && TryPlace(desk, t, box, beside, turn)) return;
            if (TryPlace(desk, t, box, new Vector3(LegOuterX + Inset - foot.min.x, local.y, z), turn)) return;
        }
        // (3) squared to the desk, its shallower side out: centred on the corner, or further out so its inner side stays Inset outside
        // the crawl (the knee's middle plus the player's radius); its back Inset in front of the front edge (so outside the knee) and
        // its front inside the strip the nearest stand try leaves (that try's body reaches NearestStandOut - PlayerRadius out)
        var radius = FrontRooms.Map.ModuleUnits.PlayerRadius;
        var square = Squared(desk, t, box);
        var sq = Footprint(desk, t, box, square);
        var crawl = knee.center.x + radius + Inset;
        var corner = new Vector3(Mathf.Max(DeskEndX - sq.center.x, crawl - sq.min.x), local.y, knee.max.z + Inset - sq.min.z);
        if (sq.size.z <= NearestStandOut - radius - 2f * Inset && TryPlace(desk, t, box, corner, square)) return;
        // nowhere clear: hidden (the spot is dressed out of view)
        t.gameObject.SetActive(false);
    }

    // t put at the desk-local pivot p, turned rot, when its box there is clear: true when it was put.
    static bool TryPlace(Transform desk, Transform t, Bounds box, Vector3 p, Quaternion rot)
    {
        var pos = desk.TransformPoint(p);
        if (Blocked(desk, t, box, pos, rot) > 0f) return false;
        Place(t, pos, rot);
        return true;
    }

    static void Place(Transform t, Vector3 pos, Quaternion rot)
    {
        t.SetPositionAndRotation(pos, rot);
        Physics.SyncTransforms();   // the next test sees it where it now stands
    }

    // How much of t's box at (pos, rot) other colliders fill: 0 when none; else the volume their bounds share with it (m3), plus a
    // little for each, so that touching counts. The box lies Inset in from each side, its bottom Inset over the floor (the desk's
    // base) when it stands upright; triggers, t's own colliders and the desk's own colliders pass. Physics must be in step.
    static float Blocked(Transform desk, Transform t, Bounds box, Vector3 pos, Quaternion rot)
    {
        var s = Abs(t.lossyScale);
        var lo = Vector3.Scale(box.min, s) + Vector3.one * Inset;
        var hi = Vector3.Scale(box.max, s) - Vector3.one * Inset;
        if ((rot * Vector3.up).y > .99f) lo.y = Mathf.Max(lo.y, desk.position.y - pos.y + Inset);
        var half = Vector3.Max(.5f * (hi - lo), Vector3.one * .0005f);
        var centre = pos + rot * (.5f * (lo + hi));
        var n = Physics.OverlapBoxNonAlloc(centre, half, hits, rot, ~0, QueryTriggerInteraction.Ignore);
        var around = WorldBox(centre, half, rot);
        var meets = 0f;
        for (var i = 0; i < n; i++)
        {
            var c = hits[i];
            if (c == null || c.transform.IsChildOf(t) || c.transform.IsChildOf(desk)) continue;
            meets += Shared(around, c.bounds) + 1e-6f;
        }
        return meets;
    }

    // t's box in its own frame: its renderers' local bounds, else its solid colliders' bounds; false when it has neither.
    static bool LocalBox(Transform t, out Bounds box)
    {
        box = new Bounds();
        var found = false;
        var toLocal = t.worldToLocalMatrix;
        foreach (var r in t.GetComponentsInChildren<Renderer>())
        {
            var lb = r.localBounds;
            var m = toLocal * r.transform.localToWorldMatrix;
            for (var k = 0; k < 8; k++) Grow(ref box, ref found, m.MultiplyPoint3x4(Corner(lb, k)));
        }
        if (found) return true;
        foreach (var c in t.GetComponentsInChildren<Collider>())
        {
            if (c.isTrigger) continue;
            var wb = c.bounds;
            for (var k = 0; k < 8; k++) Grow(ref box, ref found, toLocal.MultiplyPoint3x4(Corner(wb, k)));
        }
        return found;
    }

    // t's box turned rot, in the desk's frame round t's pivot (desk-local offsets from the pivot).
    static Bounds Footprint(Transform desk, Transform t, Bounds box, Quaternion rot)
    {
        var s = Abs(t.lossyScale);
        var b = new Bounds();
        var found = false;
        for (var k = 0; k < 8; k++) Grow(ref b, ref found, desk.InverseTransformVector(rot * Vector3.Scale(Corner(box, k), s)));
        return b;
    }

    // t turned square to the desk with its shallower side out (of the two such turns, the nearer to its own); its own turn when it is
    // not upright.
    static Quaternion Squared(Transform desk, Transform t, Bounds box)
    {
        if (Vector3.Dot(t.up, desk.up) < .99f) return t.rotation;
        var s = Abs(t.lossyScale);
        var own = (Quaternion.Inverse(desk.rotation) * t.rotation).eulerAngles.y;
        var yaw = box.size.z * s.z <= box.size.x * s.x ? 0f : 90f;   // its own z out (0 or 180), else its own x (90 or 270)
        if (Mathf.Abs(Mathf.DeltaAngle(own, yaw)) > 90f) yaw += 180f;
        return desk.rotation * Quaternion.Euler(0f, yaw, 0f);
    }

    static void Grow(ref Bounds b, ref bool found, Vector3 p)
    {
        if (found) b.Encapsulate(p);
        else
        {
            b = new Bounds(p, Vector3.zero);
            found = true;
        }
    }

    static Vector3 Corner(Bounds b, int k) =>
        new Vector3((k & 1) == 0 ? b.min.x : b.max.x, (k & 2) == 0 ? b.min.y : b.max.y, (k & 4) == 0 ? b.min.z : b.max.z);

    static Vector3 Abs(Vector3 v) => new Vector3(Mathf.Abs(v.x), Mathf.Abs(v.y), Mathf.Abs(v.z));

    // the world box round an oriented box
    static Bounds WorldBox(Vector3 centre, Vector3 half, Quaternion rot)
    {
        var b = new Bounds(centre, Vector3.zero);
        var own = new Bounds(Vector3.zero, 2f * half);
        for (var k = 0; k < 8; k++) b.Encapsulate(centre + rot * Corner(own, k));
        return b;
    }

    // the volume two world boxes share (m3)
    static float Shared(Bounds a, Bounds b)
    {
        var lo = Vector3.Max(a.min, b.min);
        var hi = Vector3.Min(a.max, b.max);
        return Mathf.Max(0f, hi.x - lo.x) * Mathf.Max(0f, hi.y - lo.y) * Mathf.Max(0f, hi.z - lo.z);
    }

    static string Metres(Vector3 v) =>
        "(" + v.x.ToString("0.00", Inv) + ", " + v.y.ToString("0.00", Inv) + ", " + v.z.ToString("0.00", Inv) + ")";

    /// <summary>The knee space of a desk DeskKnee has dressed (desk-local), or null when it is not dressed.</summary>
    public static Bounds? KneeOf(Transform desk) =>
        desk != null && desk.TryGetComponent<FrontRoomsHideKnee>(out var k) ? k.Knee : (Bounds?)null;

    // Destroy is refused outside Play (躲藏's capture rows dress chunks in edit mode): there it goes at once
    static void Kill(Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) Object.Destroy(o);
        else Object.DestroyImmediate(o);
    }

    static float Height(Transform t)
    {
        var rs = t.GetComponentsInChildren<Renderer>();
        if (rs.Length == 0) return 0f;
        var b = rs[0].bounds;
        for (var i = 1; i < rs.Length; i++) b.Encapsulate(rs[i].bounds);
        return b.size.y;
    }

    /// <summary>
    /// The office closet at a planned spot's Doorway (FrontRoomsHideSpot.Doorway: the middle of its front at floor height, facing out):
    /// FrontRoomsHideCloset.Build with FrontRoomsHideSpots' size (1.0 m along the wall, 2.1 m tall, 0.7 m deep). Its door starts ajar.
    /// </summary>
    public static FrontRoomsHideCloset Closet(Transform parent, Pose doorway, float width = 1f, float height = 2.1f, float depth = .7f) =>
        FrontRoomsHideCloset.Build(parent, doorway, width, height, depth);

    /// <summary>
    /// The desk's single solid box swapped for its parts (top, pedestal, modesty panel, legs, apron, cross brace), so the knee is open.
    /// </summary>
    public static void OpenColliders(GameObject officeDesk)
    {
        if (officeDesk == null) return;
        foreach (var c in officeDesk.GetComponents<BoxCollider>()) Kill(c);
        var holder = officeDesk.transform.Find("desk parts (colliders)");
        if (holder != null) Kill(holder.gameObject);
        var go = new GameObject("desk parts (colliders)");
        go.layer = officeDesk.layer;
        go.transform.SetParent(officeDesk.transform, false);
        for (var i = 0; i < PartCentres.Length; i++)
        {
            var b = go.AddComponent<BoxCollider>();
            b.center = PartCentres[i];
            b.size = PartSizes[i];
        }
    }
}
