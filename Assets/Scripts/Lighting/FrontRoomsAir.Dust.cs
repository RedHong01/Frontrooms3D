using System.Collections.Generic;
using UnityEngine;

// THE AIR, option D's dust in the lamps' light (see FrontRoomsAir.cs). ASCII only.
//
// Under every troffer of the lamp table (the map lamps and, in the title, the stream rooms' lamps the camera sees,
// FrontRoomsAir.Lamps.cs; the shaft under the lens's centre, 3 cm under the ceiling plane) one of the visual line's dust
// shafts (FrontRoomsDustShaft: a box under the lens that marches its own few steps, brightest just under the lens, gone well above
// the floor, drifting dust squashed into thin layers, forward scattering) is built as a child of the lamp's fixture, as the
// prototype's option D built them (FrontRoomsAirProto.BuildShafts: the lens centre 3 cm under the fixture root, the L03 lens's half
// sizes, 1.7 m long). It follows its lamp every frame: the lamp's colour, and its level = its live intensity / 5 (the Level 0
// lamp's base: steady lamps near 1, dim ones 0.42, a dead or switched-off lamp 0), so flicker and death reach the dust as they reach
// the floor. Pendants, wraps and fixtures without a kit lens get none (as D). A shaft is switched off the frame its lamp leaves the
// table and destroyed after 2 s away; the map destroys it with its fixture when a chunk goes. WebGL players build none
// (FrontRoomsDustShaft.Supported). The shafts sit inside their own lamp's cell, under the lens, so no wall test is needed.
// Q2 (A111): a lamp that hangs a pair of L11 under its one Light gets a shaft under each lens, at L11's lens size, both following
// the one Light (the lamp table's dustHalf and second place).
public static partial class FrontRoomsAir
{
    /// <summary>Most dust shafts alive at once (shaft renderers: a Q2 pair's lamp holds two, so twice the lamp table: at 96 a third of
    /// the near lamps went without their dust, and some got it as a far lamp left, 12-20).</summary>
    public const int DustShaftMax = 2 * MaxLamps;
    /// <summary>A lamp's intensity that drives its dust at full level (the Level 0 lamp's base intensity).</summary>
    public const float DustLevelIntensity = 5f;
    /// <summary>The dust's strength on top of the lamp's level (option D as rendered: 1).</summary>
    public const float DustAmount = 1f;
    const float DustKeepSeconds = 2f;

    sealed class DustShaft
    {
        public MeshRenderer renderer, renderer2;
        public int seed;
        public int renderers;   // how many it counted against DustShaftMax when built (1, or 2 for a Q2 pair)
        public float lastSeen;
        public bool lit;
    }

    static readonly Dictionary<Light, DustShaft> dustShafts = new Dictionary<Light, DustShaft>(DustShaftMax);
    static readonly List<Light> dustDrop = new List<Light>(DustShaftMax);
    static bool dustUnsupportedLogged;
    static int dustRenderers;

    /// <summary>Dust shafts alive now (renderers: a Q2 pair's lamp counts two).</summary>
    public static int DustShaftCount => dustRenderers;

    static void ResetDust()
    {
        dustShafts.Clear();
        dustDrop.Clear();
        dustUnsupportedLogged = false;
        dustRenderers = 0;
    }

    // Builds, drives and drops the shafts from the lamp table the last frame left (one frame behind the lamps: the table is
    // made while the camera's render graph records, after culling; the shafts must exist before the next culling).
    static void UpdateDust()
    {
        if (!FrontRoomsDustShaft.Supported)
        {
            if (!dustUnsupportedLogged) { dustUnsupportedLogged = true; LastProblem = "dust shafts unsupported on this device"; }
            return;
        }
        var now = Time.unscaledTime;
        for (var s = 0; s < MaxLamps; s++)
        {
            var l = slotLight[s];
            if (ReferenceEquals(l, null) || l == null || !lampTroffer[s]) continue;
            DustShaft d;
            if (!dustShafts.TryGetValue(l, out d) || d.renderer == null)
            {
                if (d == null && dustRenderers + (lampSecond[s] ? 2 : 1) > DustShaftMax) continue;
                var root = l.transform.parent;
                if (root == null) continue;
                var half = lampDustHalf[s];
                if (half.x <= 0f) half = new Vector2(FrontRoomsDustShaft.TrofferLensHalfX, FrontRoomsDustShaft.TrofferLensHalfZ);
                var r = FrontRoomsDustShaft.Build(root, lampDustLocal[s], half.x, half.y, FrontRoomsDustShaft.TrofferShaftLength, "FrontRooms air dust");
                if (r == null) return;      // no shader: nothing to build
                var p = l.transform.position;
                d = new DustShaft { renderer = r, seed = (Mathf.FloorToInt(p.x * 7.31f) * 31 + Mathf.FloorToInt(p.z * 5.17f) * 17) & 255 };
                // Q2: the pair's second L11, its own shaft
                if (lampSecond[s])
                    d.renderer2 = FrontRoomsDustShaft.Build(root, lampDustLocal2[s], half.x, half.y, FrontRoomsDustShaft.TrofferShaftLength, "FrontRooms air dust b");
                d.renderers = d.renderer2 != null ? 2 : 1;
                dustRenderers += d.renderers;
                dustShafts[l] = d;
            }
            var level = l.isActiveAndEnabled ? Mathf.Clamp01(l.intensity / DustLevelIntensity) * DustAmount : 0f;
            FrontRoomsDustShaft.Drive(d.renderer, FrontRoomsDustShaft.Pack(l.color, level, d.seed));
            if (d.renderer2 != null) FrontRoomsDustShaft.Drive(d.renderer2, FrontRoomsDustShaft.Pack(l.color, level, (d.seed + 97) & 255));
            d.lit = level > 0f;
            d.lastSeen = now;
        }
        dustDrop.Clear();
        foreach (var e in dustShafts)
        {
            var d = e.Value;
            var gone = ReferenceEquals(e.Key, null) || e.Key == null || d.renderer == null;
            if (!gone && now - d.lastSeen <= 0f) continue;
            if (!gone && now - d.lastSeen <= DustKeepSeconds)
            {
                if (d.lit)
                {
                    FrontRoomsDustShaft.Drive(d.renderer, 0u);
                    if (d.renderer2 != null) FrontRoomsDustShaft.Drive(d.renderer2, 0u);
                    d.lit = false;
                }
                continue;
            }
            dustDrop.Add(e.Key);
        }
        foreach (var l in dustDrop)
        {
            DustShaft d;
            if (dustShafts.TryGetValue(l, out d))
            {
                if (d.renderer != null) Object.Destroy(d.renderer.gameObject);
                if (d.renderer2 != null) Object.Destroy(d.renderer2.gameObject);
                dustRenderers -= d.renderers;
            }
            dustShafts.Remove(l);
        }
    }

    // Every shaft dark now (dust switched off, the title, a capture of another option).
    static void HideDust()
    {
        if (dustShafts.Count == 0) return;
        foreach (var e in dustShafts)
        {
            var d = e.Value;
            if (d.lit && d.renderer != null) FrontRoomsDustShaft.Drive(d.renderer, 0u);
            if (d.lit && d.renderer2 != null) FrontRoomsDustShaft.Drive(d.renderer2, 0u);
            d.lit = false;
        }
    }

    static void ReleaseDust()
    {
        foreach (var e in dustShafts)
        {
            if (e.Value.renderer != null)
            {
                if (Application.isPlaying) Object.Destroy(e.Value.renderer.gameObject); else Object.DestroyImmediate(e.Value.renderer.gameObject);
            }
            if (e.Value.renderer2 != null)
            {
                if (Application.isPlaying) Object.Destroy(e.Value.renderer2.gameObject); else Object.DestroyImmediate(e.Value.renderer2.gameObject);
            }
        }
        dustShafts.Clear();
        dustRenderers = 0;
    }
}
