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
/// Every move is tested first (12-19, the interaction line's clip round; Red 12-19 17:0x: no clipping in any case), and what has no
/// clear place is hidden (SetActive false), never left meeting something. The test: Physics.SyncTransforms (it runs outside Play
/// too), then Physics.OverlapBoxNonAlloc of the thing's own box at the target (its renderers' bounds in its own frame, 5 mm in from
/// every side, its bottom 5 mm over the floor). Only colliders of the desk's own chunk count (under its chunk root: the desk's
/// ancestor right under the FrontRoomsMapWorld; every collider for a desk in no map); triggers, character controllers, anything with
/// a body (attachedRigidbody), the thing's own colliders and the desk's own pass. So where a thing goes depends on the seed alone,
/// not on the player, a neighbour chunk's build or the order chunks are dressed in (a door leaf of the chunk counts as it stands).
/// Render-only things have no collider; the ones DeskKnee itself put down are met by their drawn bounds, so two desks' bins never
/// share a corner.
/// - Chairs (pivot in the knee's front zone: the knee and 0.8 m in front of it) go first, beside the pedestal: slid there at its own
///   distance from the desk (its box no nearer than the front edge), turned +ChairTurn or -ChairTurn, the lane in front of the hidden
///   eye clear to StandLane, then to RelayLane, each side (12-19, the pull-out's clip round: a chair rolled straight out stood on the
///   player's first stand tries at 48 of 225 and, at 94 % of the desks with a chair, where the Relay must stand for its arms to reach
///   in without meeting the desk: 1.00 m out on that line, FrontRoomsHideSpots.RelayAnchor). Where it does not fit there: rolled out
///   along the desk's forward ChairOut, 0.45 m and 0.35 m, each at +ChairTurn and then at -ChairTurn. A roll too short to take the
///   pivot out of the front zone is lengthened to 0.01 m past its far side (a workstation's chair standing 0.15-0.26 m from the desk
///   rolls 0.55-0.66 m), and one that comes out as a roll already tried goes 0.1 m beyond the longest so far, so the three rolls are
///   three places. None clear: slid beside the pedestal, then past the open end, only the crawl kept clear (5 mm). None clear: hidden,
///   and a warning names the desk.
/// - Things standing on the floor in the knee (the pivot over the knee and under the apron: a monitor, a keyboard or a phone on the
///   top is not in it and stays where it is) are moved or hidden only when they are render-only clutter: nothing in them but
///   transforms, mesh filters, renderers and LOD groups (no collider, trigger or solid, and no behaviour). Anything else stays where
///   it stands, with a warning; so does a thing that draws nothing. Clutter goes to the first clear of (1) beside the open end as
///   before, 0.22 m past the knee, when that clears the open-end legs; (2) tucked against those legs, 5 mm off their outer face;
///   (3) in front of the pedestal-side corner, then (4) in front of the open-end corner: turned square to the desk with its
///   shallower side out, centred on the corner (further out if its inner side would come within 5 mm of the crawl), its back 5 mm
///   in front of the desk's front edge and its front inside the strip the nearest stand try leaves (FrontRoomsHideSpots' stand
///   tries begin 0.60 m out, the body 0.30 m round them). In a workstation (1) and (2) meet the divider panel 0.03 m past the legs,
///   so a bin goes to (3), the hidden feet's end, out of the view the hidden player has at rest (at (4) a bin fills the lower right
///   of it: the 12-19 peek stills). None clear: hidden, out of view as all dressing is.
/// - The crawl: the hidden player's way in and out under the front edge, OfficeDeskHideEye.x plus and minus the player's radius.
/// OpenColliders turns the replaced colliders off before it destroys them (Destroy waits for the end of the frame in Play), so the
/// next desk's tests meet the same colliders in Play as in edit mode.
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
    /// <summary>
    /// What a chair put beside the pedestal leaves clear in front of the knee (m, each side of the hidden eye's line): the player's walk
    /// in and first stand tries; at least the Relay's corridor to the spot (FrontRoomsRelayRig.ShoveCorridor).
    /// </summary>
    public const float StandLane = .55f, RelayLane = .45f;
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
    // The nearest of FrontRoomsHideSpots' stand tries out from the desk's front (its DeskStandOut, private there); how far past the
    // knee's front zone a chair's pivot ends when its roll had to be lengthened or it is slid; how much further than the longest roll
    // so far a roll goes that came out as one already tried.
    const float NearestStandOut = .60f, ChairPast = .01f, ChairStep = .10f;
    // A chair's rolls (m), in this order, each at +ChairTurn and then at -ChairTurn; and the rolls of the chair at hand.
    static readonly float[] ChairRolls = { ChairOut, .45f, .35f };
    static readonly float[] rolls = new float[ChairRolls.Length];
    static readonly Collider[] hits = new Collider[64];
    // One desk's siblings to clear (each read once), and the lists the box, height and render-only reads fill (no array per call).
    static readonly List<Transform> chairs = new List<Transform>(), things = new List<Transform>();
    static readonly List<Renderer> renderers = new List<Renderer>();
    static readonly List<Collider> colliders = new List<Collider>();
    static readonly List<Component> components = new List<Component>();
    // Render-only things DeskKnee has put down: no collider shows them to the physics query, so every later target is tested against
    // their drawn bounds too. Destroyed ones drop out as they are met.
    static readonly List<Transform> putDown = new List<Transform>();
    static readonly System.Globalization.CultureInfo Inv = System.Globalization.CultureInfo.InvariantCulture;

    /// <summary>
    /// Clear <paramref name="officeDesk"/>'s knee space (chairs out and turned, render-only things standing in it on the floor moved
    /// out of it, what has no clear place hidden, every target tested first: see the class comment) and, with
    /// <paramref name="openCollider"/>, give the desk its real parts as colliders. Returns the knee space, desk-local (the kit's own
    /// frame: transform.TransformPoint maps it to world). Safe to call again: a dressed desk (FrontRoomsHideKnee) is left as it is.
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
            var scope = ChunkRootOf(desk);
            chairs.Clear();
            things.Clear();
            // each sibling read once: where its pivot stands first, its name only when that is in the front zone or the knee
            for (var i = 0; i < parent.childCount; i++)
            {
                var t = parent.GetChild(i);
                if (t == desk || !t.gameObject.activeInHierarchy) continue;
                var local = desk.InverseTransformPoint(t.position);
                var inFront = front.Contains(new Vector3(local.x, front.center.y, local.z));
                // standing on the floor in the knee: the pivot over the knee and under the apron (what stands on the top stays)
                var inKnee = local.y < knee.max.y && knee.Contains(new Vector3(local.x, knee.center.y, local.z));
                if (!inFront && !inKnee) continue;
                var name = t.name;
                if (name.Contains("Chair") || name.Contains("Stool"))
                {
                    if (inFront) chairs.Add(t);
                }
                else if (inKnee) things.Add(t);
            }
            // chairs first, so a thing moved out of the knee is tested against the chair where it was put
            for (var i = 0; i < chairs.Count; i++) RollChair(desk, chairs[i], front, scope);
            for (var i = 0; i < things.Count; i++)
                if (Height(things[i]) < .7f) MoveOut(desk, things[i], knee, scope);
            chairs.Clear();
            things.Clear();
        }
        if (openCollider) OpenColliders(officeDesk);
        Physics.SyncTransforms();
        officeDesk.AddComponent<FrontRoomsHideKnee>().Knee = knee;
        return knee;
    }

    // A chair in the knee's front zone rolled out along the desk's forward and turned, as someone pushed back from the desk and left:
    // beside the pedestal with the lane clear when it fits; else the first clear of the three rolls x (+ChairTurn, -ChairTurn), then of
    // the two slides that clear the crawl alone. None clear: hidden, with a warning (once a chair: a desk is dressed once).
    static void RollChair(Transform desk, Transform chair, Bounds front, Transform scope)
    {
        var local = desk.InverseTransformPoint(chair.position);
        var outDir = desk.TransformDirection(Vector3.forward);
        // the roll (m) that takes the pivot ChairPast beyond the front zone's far side (desk-local z, so the desk's scale counts)
        var past = (front.max.z + ChairPast - local.z) * Mathf.Abs(desk.lossyScale.z);
        // three rolls, three places: each lengthened to past where it is shorter; one that comes out as a roll already tried goes
        // ChairStep beyond the longest so far instead
        var longest = 0f;
        for (var r = 0; r < ChairRolls.Length; r++)
        {
            var roll = Mathf.Max(ChairRolls[r], past);
            for (var k = 0; k < r; k++)
            {
                if (Mathf.Abs(roll - rolls[k]) >= .001f) continue;
                roll = longest + ChairStep;
                break;
            }
            rolls[r] = roll;
            longest = Mathf.Max(longest, roll);
        }
        var hasBox = LocalBox(chair, out var box);
        var from = chair.position;
        var turn = chair.rotation;
        // beside the pedestal first, the lane in front of the knee clear
        if (hasBox && (SlideChair(desk, chair, box, turn, local, front, scope, StandLane, true) || SlideChair(desk, chair, box, turn, local, front, scope, RelayLane, true))) return;
        for (var r = 0; r < rolls.Length; r++)
        {
            for (var s = 0; s < 2; s++)
            {
                var pos = from + outDir * rolls[r];
                var rot = Quaternion.AngleAxis(s == 0 ? ChairTurn : -ChairTurn, Vector3.up) * turn;
                // nothing drawn or solid that could meet anything: the first roll
                if (hasBox && !IsClear(desk, chair, box, pos, rot, scope)) continue;
                Place(chair, pos, rot);
                return;
            }
        }
        // only the crawl kept clear: the pedestal end, then the open end
        var radius = FrontRooms.Map.ModuleUnits.PlayerRadius;
        if (hasBox && (SlideChair(desk, chair, box, turn, local, front, scope, radius, true) || SlideChair(desk, chair, box, turn, local, front, scope, radius, false))) return;
        // nowhere clear: hidden rather than left meeting something (the spot is dressed out of view)
        chair.gameObject.SetActive(false);
        Debug.LogWarning("[FrontRoomsHideDress] no clear place for " + chair.name + " at the desk at " + Metres(desk.position)
            + " (three rolls and two slides, each turned " + ChairTurn.ToString("0", Inv) + " deg either way): hidden");
    }

    // A chair slid sideways along the desk, to the pedestal end or the open end: its pivot just past the front zone's end, or further
    // out where its box would come within Inset of the lane (m each side of the hidden eye's line), at its own distance from the desk,
    // its box no nearer than the front edge; at +ChairTurn, then -ChairTurn. True when it was put.
    static bool SlideChair(Transform desk, Transform chair, Bounds box, Quaternion turn, Vector3 local, Bounds front, Transform scope, float lane, bool pedestalEnd)
    {
        for (var s = 0; s < 2; s++)
        {
            var rot = Quaternion.AngleAxis(s == 0 ? ChairTurn : -ChairTurn, Vector3.up) * turn;
            var foot = Footprint(desk, chair, box, rot);
            var x = pedestalEnd
                ? Mathf.Min(front.min.x - ChairPast, OfficeDeskHideEye.x - lane - Inset - foot.max.x)
                : Mathf.Max(front.max.x + ChairPast, OfficeDeskHideEye.x + lane + Inset - foot.min.x);
            var z = Mathf.Max(local.z, OfficeDeskKnee.max.z + Inset - foot.min.z);
            var pos = desk.TransformPoint(new Vector3(x, local.y, z));
            if (!IsClear(desk, chair, box, pos, rot, scope)) continue;
            Place(chair, pos, rot);
            return true;
        }
        return false;
    }

    // A thing standing on the floor in the knee, render-only clutter, moved out of it to the first clear of (1) beside the open end
    // where it went before, (2) tucked against the open-end legs, (3) in front of the pedestal-side corner and (4) in front of the
    // open-end corner, squared to the desk. None clear: hidden. A thing that is not render-only stays where it stands, with a warning.
    static void MoveOut(Transform desk, Transform t, Bounds knee, Transform scope)
    {
        if (!RenderOnly(t, out var what))
        {
            Debug.LogWarning("[FrontRoomsHideDress] " + t.name + " stands in the knee of the desk at " + Metres(desk.position)
                + " but is not render-only (it has a " + what + "): left where it stands, neither moved nor hidden");
            return;
        }
        // nothing drawn (and, render-only, nothing solid): nothing to clear
        if (!LocalBox(t, out var box)) return;
        var local = desk.InverseTransformPoint(t.position);
        // (1) the user's left (+x), 0.22 m past the knee, its depth kept inside the knee's
        var z = Mathf.Clamp(local.z, knee.min.z + .1f, knee.max.z - .1f);
        var beside = new Vector3(knee.max.x + .22f, local.y, z);
        var turn = t.rotation;
        var foot = Footprint(desk, t, box, turn);
        // (1) and (2) stand beside the open end, under the top's overhang: only what is lower than its underside
        if (local.y + foot.max.y <= TopUnderY - Inset)
        {
            if (beside.x + foot.min.x >= LegOuterX + Inset && TryPlace(desk, t, box, beside, turn, scope)) return;
            if (TryPlace(desk, t, box, new Vector3(LegOuterX + Inset - foot.min.x, local.y, z), turn, scope)) return;
        }
        // (3) and (4) squared to the desk, its shallower side out: centred on the corner, or further out so its inner side stays Inset
        // outside the crawl; its back Inset in front of the front edge (so outside the knee) and its front inside the strip the
        // nearest stand try leaves (that try's body reaches NearestStandOut - PlayerRadius out)
        var radius = FrontRooms.Map.ModuleUnits.PlayerRadius;
        var square = Squared(desk, t, box);
        var sq = Footprint(desk, t, box, square);
        if (sq.size.z <= NearestStandOut - radius - 2f * Inset)
        {
            var depth = knee.max.z + Inset - sq.min.z;
            var pedestal = Mathf.Min(-DeskEndX - sq.center.x, OfficeDeskHideEye.x - radius - Inset - sq.max.x);
            if (TryPlace(desk, t, box, new Vector3(pedestal, local.y, depth), square, scope)) return;
            var open = Mathf.Max(DeskEndX - sq.center.x, OfficeDeskHideEye.x + radius + Inset - sq.min.x);
            if (TryPlace(desk, t, box, new Vector3(open, local.y, depth), square, scope)) return;
        }
        // nowhere clear: hidden (the spot is dressed out of view)
        t.gameObject.SetActive(false);
    }

    // t put at the desk-local pivot p, turned rot, when its box there is clear: true when it was put (and noted as put down).
    static bool TryPlace(Transform desk, Transform t, Bounds box, Vector3 p, Quaternion rot, Transform scope)
    {
        var pos = desk.TransformPoint(p);
        if (!IsClear(desk, t, box, pos, rot, scope)) return false;
        Place(t, pos, rot);
        putDown.Add(t);
        return true;
    }

    static void Place(Transform t, Vector3 pos, Quaternion rot)
    {
        t.SetPositionAndRotation(pos, rot);
        Physics.SyncTransforms();   // the next test sees it where it now stands
    }

    // True when t's box at (pos, rot) meets nothing: no collider under scope (any collider when it is null) but triggers, character
    // controllers, anything with a body, t's own and the desk's own, and no render-only thing put down before under scope (by its
    // drawn bounds). The box lies Inset in from each side, its bottom Inset over the floor (the desk's base) when it stands upright.
    // Physics must be in step.
    static bool IsClear(Transform desk, Transform t, Bounds box, Vector3 pos, Quaternion rot, Transform scope)
    {
        var s = Abs(t.lossyScale);
        var lo = Vector3.Scale(box.min, s) + Vector3.one * Inset;
        var hi = Vector3.Scale(box.max, s) - Vector3.one * Inset;
        if ((rot * Vector3.up).y > .99f) lo.y = Mathf.Max(lo.y, desk.position.y - pos.y + Inset);
        var half = Vector3.Max(.5f * (hi - lo), Vector3.one * .0005f);
        var centre = pos + rot * (.5f * (lo + hi));
        var n = Physics.OverlapBoxNonAlloc(centre, half, hits, rot, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < n; i++)
        {
            var c = hits[i];
            if (c == null || c is CharacterController || c.attachedRigidbody != null) continue;
            var ct = c.transform;
            if (ct.IsChildOf(t) || ct.IsChildOf(desk) || (scope != null && !ct.IsChildOf(scope))) continue;
            return false;
        }
        if (putDown.Count == 0) return true;
        var around = WorldBox(centre, half, rot);
        for (var i = putDown.Count - 1; i >= 0; i--)
        {
            var p = putDown[i];
            if (p == null)
            {
                putDown.RemoveAt(i);
                continue;
            }
            if (p == t || !p.gameObject.activeInHierarchy || (scope != null && !p.IsChildOf(scope))) continue;
            if (DrawnBounds(p, out var drawn) && drawn.Intersects(around)) return false;
        }
        return true;
    }

    // The desk's chunk root: its ancestor right under the map (FrontRoomsMapWorld builds each chunk under a root of its own), so only
    // the chunk's own colliders count; null for a desk in no map (a capture or tool scene: every collider counts).
    static Transform ChunkRootOf(Transform desk)
    {
        for (var p = desk.parent; p != null; p = p.parent)
        {
            var up = p.parent;
            if (up != null && up.TryGetComponent<FrontRoomsMapWorld>(out _)) return p;
        }
        return null;
    }

    // Render-only clutter: nothing in t (its inactive parts too) but transforms, mesh filters, renderers and LOD groups, so moving or
    // hiding it changes the picture only. what: the first thing in it that is not (its type), else null.
    static bool RenderOnly(Transform t, out string what)
    {
        what = null;
        t.GetComponentsInChildren(true, components);
        for (var i = 0; i < components.Count; i++)
        {
            var c = components[i];
            if (c is Transform || c is MeshFilter || c is Renderer || c is LODGroup) continue;
            what = c != null ? c.GetType().Name : "missing script";
            break;
        }
        components.Clear();
        return what == null;
    }

    // t's box in its own frame: its renderers' local bounds, else its solid colliders' bounds; false when it has neither.
    static bool LocalBox(Transform t, out Bounds box)
    {
        box = new Bounds();
        var found = false;
        var toLocal = t.worldToLocalMatrix;
        t.GetComponentsInChildren(renderers);
        for (var i = 0; i < renderers.Count; i++)
        {
            var r = renderers[i];
            var lb = r.localBounds;
            var m = toLocal * r.transform.localToWorldMatrix;
            for (var k = 0; k < 8; k++) Grow(ref box, ref found, m.MultiplyPoint3x4(Corner(lb, k)));
        }
        renderers.Clear();
        if (found) return true;
        t.GetComponentsInChildren(colliders);
        for (var i = 0; i < colliders.Count; i++)
        {
            var c = colliders[i];
            if (c.isTrigger) continue;
            var wb = c.bounds;
            for (var k = 0; k < 8; k++) Grow(ref box, ref found, toLocal.MultiplyPoint3x4(Corner(wb, k)));
        }
        colliders.Clear();
        return found;
    }

    // The world box round t's renderers; false when it draws nothing.
    static bool DrawnBounds(Transform t, out Bounds drawn)
    {
        drawn = new Bounds();
        t.GetComponentsInChildren(renderers);
        var found = renderers.Count > 0;
        if (found)
        {
            drawn = renderers[0].bounds;
            for (var i = 1; i < renderers.Count; i++) drawn.Encapsulate(renderers[i].bounds);
        }
        renderers.Clear();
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

    static float Height(Transform t) => DrawnBounds(t, out var drawn) ? drawn.size.y : 0f;

    /// <summary>
    /// The office closet at a planned spot's Doorway (FrontRoomsHideSpot.Doorway: the middle of its front at floor height, facing out):
    /// FrontRoomsHideCloset.Build with FrontRoomsHideSpots' size (1.0 m along the wall, 2.1 m tall, 0.7 m deep). Its door starts ajar.
    /// </summary>
    public static FrontRoomsHideCloset Closet(Transform parent, Pose doorway, float width = 1f, float height = 2.1f, float depth = .7f) =>
        FrontRoomsHideCloset.Build(parent, doorway, width, height, depth);

    /// <summary>
    /// The desk's single solid box swapped for its parts (top, pedestal, modesty panel, legs, apron, cross brace), so the knee is open.
    /// The old colliders are turned off before they are destroyed, so they leave the physics scene at once, in Play too.
    /// </summary>
    public static void OpenColliders(GameObject officeDesk)
    {
        if (officeDesk == null) return;
        // off first: Destroy waits for the end of the frame in Play, and the next desk's tests must not meet them meanwhile
        foreach (var c in officeDesk.GetComponents<BoxCollider>())
        {
            c.enabled = false;
            Kill(c);
        }
        var holder = officeDesk.transform.Find("desk parts (colliders)");
        if (holder != null)
        {
            holder.gameObject.SetActive(false);
            Kill(holder.gameObject);
        }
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
