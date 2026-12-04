using System.Collections.Generic;
using UnityEngine;
using F = FrontRoomsWallFixtures;

/// <summary>
/// Outlets as phone docks (A75; research/outlets/10_spec.md sec. 10.2-10.3; CONTRACT sec. 4). Every receptacle the wall
/// planner drew docks (the duplexes, worn or not, the bare device, the handy box, the floor boxes; never a blank plate, a
/// switch, a jack, one a wall unit hides, or an office pod's floor feed), and every receptacle drawn outside the planner that
/// its owner registers here: the station modules' outlet props (the map, FrontRoomsMapWorld.PlaceProp) and the stairwell's
/// (游戏视觉, once drawn). Find picks the one the player aims at: within the USE reach of the eye, on the eye's side of its
/// wall, at most FrontRoomsPhoneLink.DockRayOff off the look ray, in clear line of sight; the nearest to the ray wins. It
/// hands back FacePoint (the dock point: a plate's centre 8 mm out from its origin, between its two receptacles; a handy box
/// HandyProud out; a floor box 10 cm up and 6 cm out) and the normal out of the wall, as FrontRoomsPhone.Dock takes them.
/// Nothing here makes an object.
/// </summary>
public static class FrontRoomsPhoneDocks
{
    /// <summary>Where a kit's receptacle face lies from its origin.</summary>
    public enum Kind : byte { Plate, Handy, Floor }

    struct Extra
    {
        public Transform origin;
        public Kind kind;
    }

    static readonly List<Extra> extras = new List<Extra>(8);
    static readonly RaycastHit[] hits = new RaycastHit[16];

    /// <summary>
    /// A receptacle drawn outside the planner: its kit origin (the plate's back centre on the wall face, +Z its front, as every
    /// outlet kit). It docks while the object lives; a destroyed one drops out by itself.
    /// </summary>
    public static void Register(Transform kitOrigin, Kind kind = Kind.Plate)
    {
        if (kitOrigin == null) return;
        Prune();
        for (var i = 0; i < extras.Count; i++)
            if (extras[i].origin == kitOrigin) return;
        extras.Add(new Extra { origin = kitOrigin, kind = kind });
    }

    public static void Unregister(Transform kitOrigin)
    {
        for (var i = extras.Count - 1; i >= 0; i--)
            if (extras[i].origin == null || extras[i].origin == kitOrigin) extras.RemoveAt(i);
    }

    /// <summary>Registered receptacles still standing (tools).</summary>
    public static int RegisteredCount
    {
        get { Prune(); return extras.Count; }
    }

    static void Prune()
    {
        for (var i = extras.Count - 1; i >= 0; i--)
            if (extras[i].origin == null) extras.RemoveAt(i);
    }

    /// <summary>The dock kind of a kit asset name (a module prop), or false for anything that is not a receptacle.</summary>
    public static bool KindOfKit(string kit, out Kind kind)
    {
        kind = Kind.Plate;
        if (string.IsNullOrEmpty(kit)) return false;
        for (var k = 1; k < F.KitNames.Length; k++)
        {
            if (F.KitNames[k] != kit) continue;
            return Docks((F.FixtureKit)k, out kind);
        }
        return false;
    }

    /// <summary>The planner kits that dock, and where their face lies.</summary>
    public static bool Docks(F.FixtureKit k, out Kind kind)
    {
        switch (k)
        {
            case F.FixtureKit.Duplex:
            case F.FixtureKit.DuplexSteel:
            case F.FixtureKit.Duplex20:
            case F.FixtureKit.DuplexCracked:
            case F.FixtureKit.DuplexJumbo:
            case F.FixtureKit.DuplexScorched:
            case F.FixtureKit.Bare:
                kind = Kind.Plate;
                return true;
            case F.FixtureKit.HandyBox:
                kind = Kind.Handy;
                return true;
            case F.FixtureKit.FloorBox:
            case F.FixtureKit.FloorBox2:
                kind = Kind.Floor;
                return true;
            default:
                kind = Kind.Plate;
                return false;
        }
    }

    /// <summary>The receptacle's face centre and the normal out of its wall, from its kit origin and front.</summary>
    public static void FacePoint(Vector3 origin, Vector3 front, Kind kind, out Vector3 point, out Vector3 normal)
    {
        front.y = kind == Kind.Floor ? 0f : front.y;
        normal = front.sqrMagnitude > 1e-6f ? front.normalized : Vector3.forward;
        switch (kind)
        {
            case Kind.Handy: point = origin + normal * F.HandyProud; break;
            case Kind.Floor: point = origin + Vector3.up * .10f + normal * .06f; break;
            default: point = origin + normal * .008f; break;
        }
    }

    /// <summary>
    /// The receptacle under the look: see the class summary. <paramref name="self"/> (the player's body) never blocks the
    /// line of sight. False when none qualifies.
    /// </summary>
    public static bool Find(Ray ray, float reach, Transform self, out Vector3 point, out Vector3 normal)
    {
        point = normal = Vector3.zero;
        var eye = ray.origin;
        var dir = ray.direction.sqrMagnitude > 1e-8f ? ray.direction.normalized : Vector3.forward;
        var best = FrontRoomsPhoneLink.DockRayOff;
        var found = false;
        var near = (reach + .5f) * (reach + .5f);
        var sets = FrontRoomsWallFixtureSet.Registry;
        for (var s = 0; s < sets.Count; s++)
        {
            var set = sets[s];
            if (set == null || !set.isActiveAndEnabled) continue;
            var t = set.transform;
            var local = t.InverseTransformPoint(eye);
            var fixtures = set.fixtures;
            // An office pod's floor feed (the Office kit's AddPodFeeds) is the pod's own power, 5 cm from its end post: it never
            // docks (10_spec.md sec. 10.2). It is the only floor box added after the plan, and those extras sit at the list's
            // end (FrontRoomsWallFixtureSet.extraCount). Behind a one-row pod an aim can reach it, and the set would then stand
            // inside the pod (游戏视觉, 12-04).
            var firstExtra = fixtures.Count - set.extraCount;
            for (var i = 0; i < fixtures.Count; i++)
            {
                var x = fixtures[i];
                if (!Docks(x.kit, out var kind) || (kind == Kind.Floor && i >= firstExtra)) continue;
                if ((x.position - local).sqrMagnitude > near) continue;
                FacePoint(t.TransformPoint(x.position), t.TransformDirection(x.normal), kind, out var p, out var n);
                if (!Better(eye, dir, reach, p, n, best, out var off)) continue;
                if (set.Occluded(i) || !Clear(eye, p + n * .03f, self)) continue;
                best = off;
                point = p;
                normal = n;
                found = true;
            }
        }
        Prune();
        for (var i = 0; i < extras.Count; i++)
        {
            var e = extras[i];
            if (!e.origin.gameObject.activeInHierarchy) continue;
            FacePoint(e.origin.position, e.origin.forward, e.kind, out var p, out var n);
            if (!Better(eye, dir, reach, p, n, best, out var off)) continue;
            if (!Clear(eye, p + n * .03f, self)) continue;
            best = off;
            point = p;
            normal = n;
            found = true;
        }
        return found;
    }

    /// <summary>
    /// A point the player aims at: within reach, ahead of the eye, under <paramref name="best"/> metres off the ray, and (for a
    /// face with a normal) on the eye's side of it.
    /// </summary>
    public static bool Better(Vector3 eye, Vector3 dir, float reach, Vector3 p, Vector3 n, float best, out float off)
    {
        off = float.PositiveInfinity;
        var to = p - eye;
        if (to.sqrMagnitude > reach * reach) return false;
        if (n.sqrMagnitude > 1e-6f && Vector3.Dot(eye - p, n) <= .05f) return false;
        var along = Vector3.Dot(to, dir);
        if (along <= 0f) return false;
        off = (to - dir * along).magnitude;
        return off <= best;
    }

    /// <summary>Nothing solid between the eye and <paramref name="to"/> (triggers and the player's own body aside).</summary>
    public static bool Clear(Vector3 from, Vector3 to, Transform self)
    {
        var d = to - from;
        var length = d.magnitude;
        if (length < 1e-4f) return true;
        var count = Physics.RaycastNonAlloc(from, d / length, hits, length, ~0, QueryTriggerInteraction.Ignore);
        for (var i = 0; i < count; i++)
        {
            var c = hits[i].collider;
            if (c == null || (self != null && c.transform.IsChildOf(self))) continue;
            return false;
        }
        return true;
    }
}
