using System.Collections.Generic;
using System.Text;
using UnityEngine;

/// <summary>
/// ONE shared hold on the scene's shadowless directional fill, "Soft ambient direction" (Lighting line;
/// W/lighting/title/T1_title_audit.md 5.4). Red, 2026-12-04 23:19:30 in the Lighting chat: option A, land it (the title follows
/// the maze's lighting standard). Room tone replaces that fill wherever it runs, and two systems run room tone: the map
/// (FrontRoomsMapWorld.WallRows, while the map's room tone is on) and the title stream (FrontRoomsRoomStream.LightGate, while the
/// stream's room tone is on). Each holder calls Hold(owner) on every step it wants the fill off and Release(owner) when it no
/// longer does. The fill is off while anyone holds it and comes back, exactly as it was taken, only when the last holder lets
/// go: the order of the holders never matters (no frame of fill between two holders, and no holder ever gives back a state that
/// another one recorded).
///
/// The first Hold (nobody holding yet) finds the light: the directional light named "Soft ambient direction" (FrontRooms3D.unity,
/// FrontRooms3DGame.ApplySceneLighting), else the first directional light of an active object, else none (tolerated: nothing to
/// hold). It records the light's enabled state once and disables it. Every Hold while held disables it again if anything enabled
/// it. The last Release sets it back to the recorded state (only if it differs). A light destroyed meanwhile is forgotten
/// (nothing to give back); the next first Hold finds one again.
///
/// Play mode only: Hold does nothing in edit mode, and Release never touches a light outside Play mode, so no edit-mode scene
/// light is ever changed (or saved changed). The statics are reset at SubsystemRegistration, so Fast Enter Play Mode (no domain
/// reload) starts every Play session with nobody holding. Owners are compared by reference, so a destroyed Unity object can still
/// release its own hold. Holders release it themselves: the map on every switch write with room tone 0 (not begun, disabled,
/// destroyed, quit); the stream (through FrontRoomsStreamLightDriver) when its room tone goes off, when its lights are destroyed
/// after the start door shuts, when it is destroyed or no longer the live stream, and when the driver goes.
/// Nothing here allocates per call but the first Hold's light search (FindObjectsByType). Nothing makes sound. ASCII only.
/// </summary>
public static class FrontRoomsFillHold
{
    /// <summary>The scene's fill, found by this name first (the map's own rule before the hold was shared).</summary>
    public const string FillName = "Soft ambient direction";

    // Who holds it (compared by reference), the light taken (null: none found, or destroyed and forgotten) and its enabled state
    // when the first holder took it (what the last release gives back).
    static readonly List<object> holders = new List<object>(4);
    static Light fill;
    static bool fillWasEnabled;

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        holders.Clear();
        fill = null;
        fillWasEnabled = false;
    }

    /// <summary>True while anyone holds the fill (it is then off, or there is no fill to hold).</summary>
    public static bool IsHeld => holders.Count > 0;

    /// <summary>True while <paramref name="owner"/> holds the fill (tools and tests).</summary>
    public static bool Holds(object owner) => owner != null && IndexOf(owner) >= 0;

    /// <summary>
    /// <paramref name="owner"/> wants the fill off now. Call it on every step (as the map does): the first holder takes the light
    /// and records its enabled state, and each call disables it again if anything enabled it. Play mode only; a null owner is
    /// ignored.
    /// </summary>
    public static void Hold(object owner)
    {
        if (owner == null || !Application.isPlaying) return;
        if (IndexOf(owner) < 0)
        {
            if (holders.Count == 0)
            {
                fill = FindFill();
                fillWasEnabled = fill != null && fill.enabled;
            }
            holders.Add(owner);
        }
        // Unity's null: none was found, or the light was destroyed since (a scene unload): forgotten, nothing to hold or give back.
        if (fill == null)
        {
            fill = null;
            return;
        }
        if (fill.enabled) fill.enabled = false;
    }

    /// <summary>
    /// <paramref name="owner"/> no longer wants the fill off. Nothing happens if it does not hold it (a boot's or an un-begun map's
    /// 0 never re-enables a fill someone else turned off). The last holder's release gives the light back exactly the enabled
    /// state it was taken with.
    /// </summary>
    public static void Release(object owner)
    {
        if (owner == null) return;
        var i = IndexOf(owner);
        if (i < 0) return;
        holders.RemoveAt(i);
        if (holders.Count > 0) return;
        if (Application.isPlaying && fill != null && fill.enabled != fillWasEnabled) fill.enabled = fillWasEnabled;
        fill = null;
    }

    /// <summary>One line (no leading "fill"): "not held", or "held off (light, taken enabled|disabled) by n: holders", or
    /// "held, no light (none found or destroyed since) by n: holders".</summary>
    public static string Describe()
    {
        if (holders.Count == 0) return "not held";
        var sb = new StringBuilder(160);
        if (fill == null) sb.Append("held, no light (none found or destroyed since)");
        else sb.Append("held off (").Append(fill.name).Append(", taken ").Append(fillWasEnabled ? "enabled" : "disabled").Append(')');
        sb.Append(" by ").Append(holders.Count).Append(": ");
        for (var i = 0; i < holders.Count; i++)
        {
            if (i > 0) sb.Append(", ");
            sb.Append(OwnerName(holders[i]));
        }
        return sb.ToString();
    }

    static int IndexOf(object owner)
    {
        for (var i = 0; i < holders.Count; i++)
            if (object.ReferenceEquals(holders[i], owner)) return i;
        return -1;
    }

    static string OwnerName(object owner)
    {
        var unity = owner as UnityEngine.Object;
        if ((object)unity == null) return owner.ToString();
        return unity != null ? unity.GetType().Name + " '" + unity.name + "'" : "a destroyed " + owner.GetType().Name;
    }

    // The scene's directional light named FillName, else the first directional light, else none. Lights of active objects,
    // enabled or not (the map's former WrFindFill, FrontRoomsMapWorld.WallRows.cs 88d6a6a6 l. 233-243, unchanged).
    static Light FindFill()
    {
        Light first = null;
        var lights = UnityEngine.Object.FindObjectsByType<Light>(FindObjectsInactive.Exclude);
        for (var i = 0; i < lights.Length; i++)
        {
            var l = lights[i];
            if (l == null || l.type != LightType.Directional) continue;
            if (l.name == FillName) return l;
            if (first == null) first = l;
        }
        return first;
    }
}
