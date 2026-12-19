using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Line-of-sight tests that see through colliders the game marks (12-17, TR14). The floor-1 set piece's seal stands solid in
/// its pane, so the player cannot pass, but the eye sees through it: a lamp going out in the gallery is a shed in view
/// (FrontRoomsTerritoryLamps.InView), and the far phone ringing can be seen. Everything not marked blocks as Physics.Linecast
/// does (all layers, triggers ignored). Marks are the game's to set and clear; a destroyed collider is dropped by Prune.
/// </summary>
public static class FrontRoomsSightLine
{
    static readonly HashSet<Collider> seeThrough = new HashSet<Collider>();
    static readonly RaycastHit[] hits = new RaycastHit[32];

    /// <summary>Mark or unmark a collider as see-through for these tests.</summary>
    public static void SetSeeThrough(Collider collider, bool on)
    {
        if (collider == null) return;
        if (on) seeThrough.Add(collider);
        else seeThrough.Remove(collider);
    }

    /// <summary>How many colliders are marked (tools and tests).</summary>
    public static int SeeThroughCount => seeThrough.Count;

    /// <summary>Drops marks whose colliders are gone (a new run, a scene reload).</summary>
    public static void Prune() => seeThrough.RemoveWhere(c => c == null);

    /// <summary>True when nothing but marked colliders stands between the two points (Physics.Linecast's test otherwise).</summary>
    public static bool Clear(Vector3 from, Vector3 to)
    {
        if (seeThrough.Count == 0) return !Physics.Linecast(from, to, ~0, QueryTriggerInteraction.Ignore);
        var d = to - from;
        var length = d.magnitude;
        if (length < 1e-5f) return true;
        var n = Physics.RaycastNonAlloc(from, d / length, hits, length, ~0, QueryTriggerInteraction.Ignore);
        if (n >= hits.Length) return false;
        for (var i = 0; i < n; i++)
            if (!seeThrough.Contains(hits[i].collider)) return false;
        return true;
    }
}
