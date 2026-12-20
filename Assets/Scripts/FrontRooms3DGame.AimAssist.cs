// AIM ASSIST, the game's side (交互设计 2026-12-09; in main since 2026-12-20). UpdateAim aims with AssistedRay instead of
// the bare centre ray and publishes the frame's target (PublishAimAssist), so the dot (aimKind), the prompt, E and the H1 cue
// (FrontRoomsInteractCue.Aim) are all fed by the one aim: research/computer_ui/30_crosshair_grammar.md section 1, one predicate.
// The rules and the numbers: Scripts/Input/FrontRoomsAimAssist.cs.
// Line of sight: every probe stops at the ray's own nearest solid (AimCast, KeyOnRay), and the ray UpdateAim gets is re-probed and
// must find the very same target, so nothing is picked through a wall or past something in front of it.
using UnityEngine;

public partial class FrontRooms3DGame
{
    static readonly Vector3[] assistDirs = new Vector3[FrontRoomsAimAssist.MaxCandidates];

    /// <summary>A small usable thing on this ray (a key, a close-up target other than a door's peek) with its centre and angular
    /// radius: what the rings may aim. The ray's own nearest solid stops it, as in UpdateAim.</summary>
    bool AssistProbe(Ray r, Vector3 eye, out object id, out Vector3 point, out float radius)
    {
        id = null;
        point = default;
        radius = 0f;
        // Look+E keys: a key's trigger nearer than anything solid on the ray (KeyOnRay), as UpdateAim takes them.
        if (map.KeyPickupNeedsE)
        {
            var key = map.KeyOnRay(r, Reach, playerRoot);
            if (key != null)
            {
                id = key;
                point = key.bounds.center;
                radius = FrontRoomsAimAssist.RadiusDegrees(key.bounds, eye);
                return true;
            }
        }
        // EXAMINE's registry: an aim box within 2 cm behind the ray's physics hit, as UpdateAim asks it (each target's own reach and
        // approach angle). A door's peek is a door: never a candidate.
        var hitAny = AimCast(r, out var hit);
        if (FrontRoomsInspect.Find(r, hitAny ? hit.distance + FrontRoomsInspect.SurfaceSlack : Reach, out var t) && CanShowInspect(t) && t.Kind != InspectKind.Peek)
        {
            id = t;
            point = t.BoxCentreWorld;
            radius = FrontRoomsAimAssist.RadiusDegrees(InspectHalfSize(t), point, eye);
            return true;
        }
        return false;
    }

    /// <summary>A close-up target's half-size in metres, as a key's is its trigger's largest half-extent: a face (a plan, a screen) by
    /// its framed rect, an object by its aim box (its half-diagonal). The box's depth never makes a flat face count as big (12-19: by
    /// the box diagonal the reception terminal at 1.4 m measured over 8 degrees and was never assisted).</summary>
    static float InspectHalfSize(FrontRoomsInspectable t)
    {
        if (t.Kind == InspectKind.Object) return t.BoundingRadius;
        var size = t.Size;
        return Mathf.Max(size.x, size.y) * .5f;
    }

    /// <summary>Anything the bare centre ray aims today: then the assist stays out of it. Mirrors UpdateAim's branches: a key, a close-up
    /// target, a door in any state (doors keep the exact centre ray), a pane within its 1.2 m, a latch or anything the map names, a
    /// hide spot, and the desk's and the phone's targets (they have their own tolerance, FrontRoomsPhoneDocks.Better: the guard's phone
    /// lies beside the terminal, so the terminal must never take its aim).</summary>
    bool CentreFindsSomething(Ray centre)
    {
        if (map.KeyPickupNeedsE && map.KeyOnRay(centre, Reach, playerRoot) != null) return true;
        var hitAny = AimCast(centre, out var hit);
        if (FrontRoomsInspect.Find(centre, hitAny ? hit.distance + FrontRoomsInspect.SurfaceSlack : Reach, out var t) && CanShowInspect(t)) return true;
        if (hitAny)
        {
            if (map.DoorOf(hit.collider) != null) return true;
            var said = map.Describe(hit.collider, out var hold);
            if (said != null && !(hold && hit.distance > FrontRoomsShotTimings.GlassBreak.Reach)) return true;
        }
#if FRONTROOMS_RELAY_V2
        if (HideAllowedNow() && HideSpotOnRay(centre) != null) return true;
#endif
        if (receptionOn && map.DeskTargetOnRay(centre, Reach, playerRoot) != null) return true;
        if (map.PhoneTargetOnRay(centre, Reach, playerRoot) != null) return true;
        return false;
    }

    /// <summary>The ray UpdateAim aims with: the centre, or with AIM ASSIST on, toward a small usable thing the centre just missed
    /// (the one held last frame while the centre stays near it; else the nearest found on the rings, inner ring first). The last probe
    /// of the frame is always the returned ray, so EXAMINE's registry keeps its own hysteresis for UpdateAim's Find on it.</summary>
    Ray AssistedRay(Pose eye, out bool assisted)
    {
        assisted = false;
        var centre = new Ray(eye.position, eye.rotation * Vector3.forward);
        if (!FrontRoomsAimAssist.On || FrontRoomsAimAssist.Current == FrontRoomsAimAssist.Device.None) return centre;
        // The game's own harness aims on purpose and checks what it aims: the bare ray, unless a film forces the assist.
        if (HarnessRunning && FrontRoomsAimAssist.Force < 0) return centre;
        // Hidden (only LEAVE is aimed) or the phone raised (nothing is aimed): the assist stays out.
        if (map == null || playerRoot == null || hidePhase != FrontRoomsHidePhase.None || FrontRoomsPhoneLink.Raised) return centre;
        if (CentreFindsSomething(centre)) return centre;
        if (FrontRoomsAimAssist.Sticky(eye, out var stickyId, out var stickyPoint))
        {
            var toward = new Ray(eye.position, (stickyPoint - eye.position).normalized);
            if (AssistProbe(toward, eye.position, out var id, out _, out _) && Equals(id, stickyId))
            {
                assisted = true;
                return toward;
            }
        }
        var n = FrontRoomsAimAssist.Candidates(eye, assistDirs);
        var bestRing = -1;
        var bestAngle = float.PositiveInfinity;
        var best = Vector3.zero;
        var bestDir = Vector3.zero;
        object bestId = null;
        for (var i = 0; i < n; i++)
        {
            var ring = FrontRoomsAimAssist.RingOf(i);
            if (bestRing >= 0 && ring > bestRing) break;
            if (!AssistProbe(new Ray(eye.position, assistDirs[i]), eye.position, out var cid, out var p, out var rad) || rad > FrontRoomsAimAssist.SmallDegrees) continue;
            var angle = Vector3.Angle(centre.direction, p - eye.position);
            if (angle < bestAngle) { bestAngle = angle; best = p; bestDir = assistDirs[i]; bestId = cid; bestRing = ring; }
        }
        // Nothing near: the centre (its own Find already ran with the registry's hysteresis and found nothing).
        if (bestRing < 0) return centre;
        // Toward the target's centre, if that ray sees the very same target; else the ring ray that found it (it does).
        var aim = new Ray(eye.position, (best - eye.position).normalized);
        if (!(AssistProbe(aim, eye.position, out var again, out _, out _) && Equals(again, bestId)))
        {
            aim = new Ray(eye.position, bestDir);
            AssistProbe(aim, eye.position, out _, out _, out _);
        }
        assisted = true;
        return aim;
    }

    /// <summary>After UpdateAim chose: the target for the pad's friction and pull, and the small target stickiness keeps next frame.
    /// A pane or latch held, a hide spot and nothing aimed publish no target.</summary>
    void PublishAimAssist(Pose eye, bool assisted)
    {
        var has = false;
        var point = Vector3.zero;
        var radius = 0f;
        object id = null;
        if (inspectAimed != null)
        {
            point = inspectAimed.BoxCentreWorld;
            radius = FrontRoomsAimAssist.RadiusDegrees(InspectHalfSize(inspectAimed), point, eye.position);
            has = true;
            id = inspectAimed;
        }
        else if (aimed != null && !aimedHold)
        {
            // A desk or phone target's proxy collider is never enabled (its bounds are empty): its own point, a 10 cm thing.
            var b = aimed.enabled ? aimed.bounds : new Bounds(aimed.transform.position, Vector3.one * .1f);
            point = b.center;
            radius = FrontRoomsAimAssist.RadiusDegrees(b, eye.position);
            has = true;
            id = aimed;
        }
        FrontRoomsAimAssist.Publish(eye, has, assisted, point, radius, id);
    }
}
