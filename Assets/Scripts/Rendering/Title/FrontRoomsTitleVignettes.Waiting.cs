using System.Collections.Generic;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The title stream's night post (line game visual, stage WAITING-PORT, 2026-11-13). Red, 2026-11-12 about 18:2x in this
/// line's chat (a plain user turn, the end of the stream-pool turn; verbatim in Documentation/TITLE_SEQUENCE.md): the pool's
/// lamps were not really integrated, and many of the infinite stream's rooms still used old models and assets. This room (the
/// Tour's third stop, Descent's NIGHT POST, a Drift family) was one of them: a Level 0 room with the station's furniture in it,
/// under the slot's Level 0 lay-in and its twelve L03 at Level 0's full output, with no lamp of its own. It is now a B-floor
/// night post in the station's own language (research/station: station-look-v1 and BS4 / BS5, which Red approved), never a new
/// design of it:
///   - the ceiling (research/station/61_for_red_first_room.md section 5, approved 2026-10-22: the same 2 x 4 mineral tile and
///     fixtures as Level 0, the same building, plus a 0.30 m gypsum band over each opening): the slot's lay-in print stays
///     (Level 0's L0_Ceiling, as the game's station has it), and over both door lines the station's band (Station_CeilingBand,
///     #D9D6CC, 0.06 m deep, centred on the wall line along the opening's 3 m cell edge: here the room's own side of it, since the
///     stream's door wall is 0.04 m thick and the slot beyond is another room that the door culling draws apart);
///   - the lamps (the station's lamp plan, 61 section 4.4 / section 7: the cells beside the way in Steady, the axis cell Off, the
///     rest Dim; zone lamps 30_for_red section 2.8: the station keeps L03): the room's own L03 troffers (FrontRoomsTrofferKit) on
///     the map's 3 m cell rhythm across the room (x 0 and +-3.0: the axis on a cell's centre line, as the station's door cell)
///     and the stream's four print rows (z 1.8, 4.2, 7.8, 10.2), in the station's set modes (WaitingLampPlan): Steady beside the
///     entrance (the warm lamp just inside the way in), Dim elsewhere (FrontRoomsMapWorld's Dim: 0.42 of the lamp's light and of
///     its lens), and the axis cell before the far door switched off at the wall (its troffer dark, no light: the next room's
///     light reads through the far door as the lit EXIT reads through the station's E1). No lamp is dealt dead or failing (the
///     station's lamps are set, never Auto; its G3: nothing flickers in view); each strikes with at most one flick
///     (TitleRooms.StrikeCapped, as before). Without the troffer kit the room rides the slot's L03 as it did.
///   - the walls 2 Post Room finish (Red 2026-10-22 15:44 on station walls 2, approved): Station_Wall and Station_Floor on the
///     slot's shell, and FrontRoomsStationTrim's own profiles round all four sides (its public constants): the 6 in crash rail
///     (0.78-0.93 m, 28 mm proud, 10 mm bevels), the 4 in black base (6 mm proud, its top eased), the 0.305 m dark VCT border
///     course 4 mm up; the long sides run corner to corner, the end sides from their fronts to the zone door's casing (S-2's
///     dark-bronze frame and its stainless guards are the door's own);
///   - the post, as the station's counter meets its way in (Floor 1's front desk, plan FD-b, every kit and offset as there):
///     the counter (grey laminate fascia, the oak visitor ledge at 1.07 m) across the far right of the room facing the entrance,
///     its 1.44 m staff strip behind it, open at both ends; on the ledge the register and the tent card; on the work surface the
///     post orders binder, the daily activity report, the blotter with the cold cup on it, the glass ashtray, the corded key
///     phone and the empty radio charger; the guard's chair pushed back and turned toward the strip's open end, its back and his
///     jacket over it to the counter (seen over the ledge as the way in comes up to the post);
///     on the post side behind it the key board (the one-hook switch plate, its hook empty) wired by conduit from below to the
///     beige annunciator whose green POWER jewel stays lit (it is its own light: it never dims with the lamps); on the strip's
///     side the putty key cabinet, the sign-out sheet on its nail and the empty watchclock hook; the notice board on the staff
///     side; an outlet by the charger;
///   - the waiting side as it was (the T-B slate tandem rows facing across the lane, the beam table), the magazine rack, the
///     coat stand, the bin and the water cooler; the smoking stand moved under its NO SMOKING plate (the station's ashtray under
///     the sign); the clock on the far side left of the far door, where the way in faces it (the station's clock, never over an
///     opening).
/// Kept: the room's place in every programme, its family and door zone (S-2 on both faces, D-1), its doors and their sweeps
/// (nothing within 1.35 m of the axis less than 1.3 m from either door line), the walk line on the axis, StrikeCapped, Level 0's
/// reflection zone (the game keeps it for the station: its Dim and Off lamps are the room's design, not dead lamps), no TV
/// (Red 2026-11-12 18:19:31). Every kit is a landed kit used as it is. After the handoff every floor piece is solid (its kit's
/// colliders, a box of its footprint where it has none, a low one stood to WaitingLowSolidHeight). Room space as the other
/// families': x across (the side faces at +-5.62), z from the entrance door line (the far door line at 12), y up from the
/// floor. Object names avoid floor, carpet, ceiling, wall, seal and partition; ASCII only.
/// </summary>
public static partial class FrontRoomsTitleVignettes
{
    // ---------------------------------------------------------------------------------------------------------- the plan
    /// <summary>The troffers: the map's 3 m cell rhythm across the room (the axis on a cell's centre line) on the stream's print
    /// rows (cell centres x 0.6 k, z 0.6 + 1.2 k: the troffers sit in their 2 x 4 ft cells).</summary>
    public static readonly float[] WaitingLampX = { -3.0f, 0f, 3.0f };
    public static readonly float[] WaitingLampZ = { 1.8f, 4.2f, 7.8f, 10.2f };
    /// <summary>The station's set modes per cell, rows from the entrance, columns from the left: S Steady, D Dim, O switched off
    /// at the wall (the troffer there, no light).</summary>
    public const string WaitingLampPlan = "SDS" + "DDD" + "DDD" + "DOD";
    /// <summary>The L03's light as the stream's Level 0 rooms throw it (5.2, range 10, 162 x 96 deg, warm white).</summary>
    public const float WaitingLampIntensity = 5.2f, WaitingLampRange = 10f;
    /// <summary>The map's Dim (FrontRoomsMapWorld.Level, mode Dim: 0.42 of the lamp's level).</summary>
    public const float WaitingDimLevel = .42f;
    static readonly Color WaitingLampColour = new Color(1f, .96f, .88f);

    /// <summary>The counter: its centre line (z) and its run from the west end to the east end (x): Run120 then Run075, the
    /// station's FD-b order, 1.95 m; the staff strip from its back (centre + 0.30) to the far side's face, 1.44 m.</summary>
    public const float WaitingCounterZ = 10.24f, WaitingCounterX0 = 2.10f;
    /// <summary>The post side (the far side's face) and the key board on it: the switch plate (its hook empty), the conduit from
    /// below and the annunciator 1.0 m along (the conduit kit's own run); the strip's side cabinet group (z).</summary>
    public const float WaitingKeyPlateX = 4.85f, WaitingAnnunciatorX = 3.85f;
    public const float WaitingCabinetZ = 10.62f, WaitingSignOutZ = 11.15f, WaitingHookZ = 11.45f;
    /// <summary>The guard's chair: turned 30 deg off the post side toward the strip's east end (its back and the jacket to the counter).</summary>
    const float WaitingChairYaw = 30f;
    /// <summary>The waiting rows (today's: T-B slate, front edges 1.55 m off the axis) and the gypsum band's run along each door
    /// line (the opening's 3 m cell edge, centred on the axis).</summary>
    const float WaitingRowX = 1.85f, WaitingBandHalf = 1.5f;
    /// <summary>Colliders: a floor piece lower than the player's step offset gets a box this tall instead of its own height.</summary>
    const float WaitingLowSolid = .35f, WaitingLowSolidHeight = .9f;

    // ---------------------------------------------------------------------------------------------------------- the room
    static FrontRoomsTitleVignette Waiting(Transform bank)
    {
        var v = Begin(FrontRoomsRoomStream.TitleFamily.Waiting, bank, "Waiting night post");
        var t = v.root.transform;
        // Walls 2 Post Room on the shell (eggshell walls, VCT); the ceiling stays the slot's (Level 0's 2 x 4 tile, as the station's).
        v.wall = FrontRoomsSurfaces.TryGet("Station_Wall");
        v.floor = FrontRoomsSurfaces.TryGet("Station_Floor");
        v.ceiling = null;
        v.hideBaseboards = true;
        v.reflectionZone = "Level0";
        // Without its own lamps (no troffer kit) the room rides the slot's L03 as before (Level 0's odds of the night post).
        v.slotIntensity = 5.2f;
        v.deadChance = .04f;
        v.unstableChance = .10f;
        WaitingTrim(t);
        WaitingBands(t);
        var dress = new GameObject("night post dress").transform;
        dress.SetParent(t, false);
        WaitingSeats(dress);
        WaitingPost(dress);
        WaitingSides(dress);
        v.occluders = Occluders(t, dress);
        if (WaitingLamps(v, t))
            // Row 4: the lamps over the rows and the post cast, tight; the rest light unshadowed at the L03's own cone and range.
            PickOwnShadows(v, 162f, v.second.Length > 0 && v.second[0] != null ? FrontRooms.Map.ModuleUnits.SquareLightInner : 96f, WaitingLampRange);
        return v;
    }

    // ---------------------------------------------------------------------------------------------------------- the lamps
    /// <summary>The room's own L03 in the station's set modes (WaitingLampPlan): a channel per lit troffer (rows from the entrance,
    /// columns from the left), each with the stream's L03 light under it at its mode's share, its lens peak at the same share (the
    /// stream drives it lerp(0.02, peak, level) as the map drives a Dim lens); the switched-off troffer gets no light and its
    /// lens stays at the stream's unlit level. False (nothing built) without the troffer kit.</summary>
    static bool WaitingLamps(FrontRoomsTitleVignette v, Transform t)
    {
        if (!FrontRoomsTrofferKit.Available) return false;
        v.ownLamps = true;
        v.keepSlotFixtures = false;
        // Q2 (A111, FrontRoomsLampKit.SquareLamps): each troffer a pair of L11 on its column, centred SquareFromTroffer from the L03's
        // centre (the light with it), the second lens in the channel's second slot, driven as the first (SecondDrive.LensBlock)
        var square = FrontRoomsLampKit.SquareLamps;
        v.secondDrive = square ? FrontRoomsTitleVignette.SecondDrive.LensBlock : FrontRoomsTitleVignette.SecondDrive.None;
        v.lampColor = WaitingLampColour;
        v.lensColor = WaitingLampColour;
        v.lensPeak = FrontRoomsTrofferKit.LensPeak;
        // The station's lamps are set (no Auto): none dealt dead or failing.
        v.deadChance = 0f;
        v.unstableChance = 0f;
        var lit = 0;
        for (var k = 0; k < WaitingLampPlan.Length; k++) if (WaitingLampPlan[k] != 'O') lit++;
        Alloc(v, lit, square, false);
        var shift = square ? FrontRoomsLampKit.SquareFromTroffer : 0f;
        v.lensPeaks = new float[lit];
        var dimPeak = Mathf.Lerp(.02f, FrontRoomsTrofferKit.LensPeak, WaitingDimLevel);
        var lamps = new GameObject("night post troffers").transform;
        lamps.SetParent(t, false);
        var i = 0;
        for (var r = 0; r < WaitingLampZ.Length; r++)
            for (var c = 0; c < WaitingLampX.Length; c++)
            {
                var mode = WaitingLampPlan[r * WaitingLampX.Length + c];
                var frame = new GameObject("night post troffer " + r + "-" + c).transform;
                frame.SetParent(lamps, false);
                frame.localPosition = new Vector3(WaitingLampX[c], H, WaitingLampZ[r] + shift);
                if (mode == 'O')
                {
                    MeshRenderer offA = null, offB = null;
                    if (square)
                        offA = FrontRoomsLampKit.BuildSquarePair(frame, Vector3.zero, "night post troffer lens off " + r + "-" + c,
                            "night post troffer lens off " + r + "-" + c + " b", out offB);
                    if (square && offA != null && offB != null)
                    {
                        WaitingLensOff(offA);
                        WaitingLensOff(offB);
                        continue;
                    }
                    if (square)
                    {
                        // no whole pair (part of L11's kit missing): L03 on its 2 x 4 ft cell, as before Q2
                        for (var k = frame.childCount - 1; k >= 0; k--) UnityEngine.Object.Destroy(frame.GetChild(k).gameObject);
                        frame.localPosition -= new Vector3(0f, 0f, shift);
                    }
                    WaitingLensOff(FrontRoomsTrofferKit.Build(frame, Vector3.zero, Quaternion.identity, "night post troffer lens off " + r + "-" + c));
                    continue;
                }
                var share = mode == 'S' ? 1f : WaitingDimLevel;
                if (square)
                {
                    v.lens[i] = FrontRoomsLampKit.BuildSquarePair(frame, Vector3.zero, "night post troffer lens " + i, "night post troffer lens " + i + " b", out var second);
                    v.second[i] = second;
                    // no whole pair (part of L11's kit missing): this troffer stays L03, its frame back on its 2 x 4 ft cell
                    if (v.lens[i] == null || v.second[i] == null)
                    {
                        for (var k = frame.childCount - 1; k >= 0; k--) UnityEngine.Object.Destroy(frame.GetChild(k).gameObject);
                        v.second[i] = null;
                        frame.localPosition -= new Vector3(0f, 0f, shift);
                        v.lens[i] = FrontRoomsTrofferKit.Build(frame, Vector3.zero, Quaternion.identity, "night post troffer lens " + i);
                    }
                }
                else v.lens[i] = FrontRoomsTrofferKit.Build(frame, Vector3.zero, Quaternion.identity, "night post troffer lens " + i);
                // "fluorescent light N": the sound line's fixture hum finds the lamp by name (a T12 troffer)
                v.lights[i] = DownLight(frame, "fluorescent light " + i, .05f, 162f, square && v.second[i] != null ? FrontRooms.Map.ModuleUnits.SquareLightInner : 96f, WaitingLampColour, WaitingLampIntensity * share, WaitingLampRange, false);
                v.baseIntensity[i] = WaitingLampIntensity * share;
                v.lensPeaks[i] = mode == 'S' ? FrontRoomsTrofferKit.LensPeak : dimPeak;
                i++;
            }
        return true;
    }

    static MaterialPropertyBlock waitingOffBlock;

    /// <summary>A troffer switched off at the wall: its lens as the stream shows an unlit L03 (the lamp colour x 0.02).</summary>
    static void WaitingLensOff(Renderer lens)
    {
        if (lens == null) return;
        if (waitingOffBlock == null) waitingOffBlock = new MaterialPropertyBlock();
        lens.GetPropertyBlock(waitingOffBlock);
        waitingOffBlock.SetColor("_EmissionColor", WaitingLampColour * .02f);
        lens.SetPropertyBlock(waitingOffBlock);
    }

    // ---------------------------------------------------------------------------------------------------------- the finish
    /// <summary>The station's room-side trim on all four sides, with FrontRoomsStationTrim's profiles: the crash rail and the base
    /// along the long sides corner to corner and along the end sides from the long runs' fronts to the zone door's casing; the
    /// border course along the long sides full length and along the end sides between them, stopping at the casing.</summary>
    static void WaitingTrim(Transform t)
    {
        var rail = FrontRoomsSurfaces.TryGet("Station_CrashRail");
        var bse = FrontRoomsSurfaces.TryGet("Station_Base") ?? FrontRoomsSurfaces.CoveBase;
        var border = FrontRoomsSurfaces.TryGet("Station_FloorBorder");
        var stop = DoorCasingHalf + .001f;
        if (rail != null) WaitingRuns(t, "night post crash rail", rail, WaitingRailProfile, FrontRoomsStationTrim.RailProud, stop, ShadowCastingMode.On);
        if (bse != null) WaitingRuns(t, "night post base", bse, WaitingBaseProfile, FrontRoomsStationTrim.BaseProud, stop, ShadowCastingMode.Off);
        if (border == null) return;
        var a = FrontRoomsStationTrim.BorderWidth;
        var y = FrontRoomsStationTrim.BorderLift;
        var z0 = EndFace;
        var z1 = L - EndFace;
        var m = new WaitingMesh();
        m.Floor(-SideFace, z0, -SideFace + a, z1, y);
        m.Floor(SideFace - a, z0, SideFace, z1, y);
        m.Floor(-SideFace + a, z0, -stop, z0 + a, y);
        m.Floor(stop, z0, SideFace - a, z0 + a, y);
        m.Floor(-SideFace + a, z1 - a, -stop, z1, y);
        m.Floor(stop, z1 - a, SideFace - a, z1, y);
        WaitingEmit(t, "night post vct border", m, border, ShadowCastingMode.Off);
    }

    // The station's profiles (FrontRoomsStationTrim.RailProfile / BaseProfile from its public constants): out from the face, up.
    static readonly Vector2[] WaitingRailProfile =
    {
        new Vector2(0f, FrontRoomsStationTrim.RailBottom),
        new Vector2(FrontRoomsStationTrim.RailProud - FrontRoomsStationTrim.RailBevel, FrontRoomsStationTrim.RailBottom),
        new Vector2(FrontRoomsStationTrim.RailProud, FrontRoomsStationTrim.RailBottom + FrontRoomsStationTrim.RailBevel),
        new Vector2(FrontRoomsStationTrim.RailProud, FrontRoomsStationTrim.RailTop - FrontRoomsStationTrim.RailBevel),
        new Vector2(FrontRoomsStationTrim.RailProud - FrontRoomsStationTrim.RailBevel, FrontRoomsStationTrim.RailTop),
        new Vector2(0f, FrontRoomsStationTrim.RailTop),
    };
    static readonly Vector2[] WaitingBaseProfile =
    {
        new Vector2(0f, 0f),
        new Vector2(FrontRoomsStationTrim.BaseProud, 0f),
        new Vector2(FrontRoomsStationTrim.BaseProud, FrontRoomsStationTrim.BaseHeight - .003f),
        new Vector2(FrontRoomsStationTrim.BaseProud - .003f, FrontRoomsStationTrim.BaseHeight),
        new Vector2(0f, FrontRoomsStationTrim.BaseHeight),
    };

    /// <summary>One profile round the room: the two long sides corner to corner (the inside corner's run), the four end-side spans
    /// from the long runs' fronts to the door's casing.</summary>
    static void WaitingRuns(Transform t, string name, Material material, Vector2[] profile, float proud, float stop, ShadowCastingMode shadows)
    {
        var m = new WaitingMesh();
        var z0 = EndFace;
        var z1 = L - EndFace;
        m.Run(new Vector3(-SideFace, 0f, z0), Vector3.forward, Vector3.right, z1 - z0, profile);
        m.Run(new Vector3(SideFace, 0f, z0), Vector3.forward, Vector3.left, z1 - z0, profile);
        var x0 = SideFace - proud;
        m.Run(new Vector3(-x0, 0f, z0), Vector3.right, Vector3.forward, x0 - stop, profile);
        m.Run(new Vector3(stop, 0f, z0), Vector3.right, Vector3.forward, x0 - stop, profile);
        m.Run(new Vector3(-x0, 0f, z1), Vector3.right, Vector3.back, x0 - stop, profile);
        m.Run(new Vector3(stop, 0f, z1), Vector3.right, Vector3.back, x0 - stop, profile);
        WaitingEmit(t, name, m, material, shadows);
    }

    /// <summary>The station's gypsum band over each opening (FrontRoomsStationTrim.BandWidth on the wall line, BandDepth under the
    /// ceiling plane, the opening's 3 m cell edge): the room's own side of it at both door lines.</summary>
    static void WaitingBands(Transform t)
    {
        var band = FrontRoomsSurfaces.TryGet("Station_CeilingBand");
        if (band == null) return;
        var half = FrontRoomsStationTrim.BandWidth * .5f;
        var y0 = H - FrontRoomsStationTrim.BandDepth;
        var y1 = H - .001f;
        var m = new WaitingMesh();
        m.Box(new Vector3(-WaitingBandHalf, y0, EndFace), new Vector3(WaitingBandHalf, y1, half), 16);
        m.Box(new Vector3(-WaitingBandHalf, y0, L - half), new Vector3(WaitingBandHalf, y1, L - EndFace), 32);
        WaitingEmit(t, "night post gypsum band", m, band, ShadowCastingMode.Off);
    }

    static void WaitingEmit(Transform t, string name, WaitingMesh m, Material material, ShadowCastingMode shadows)
    {
        if (m.Triangles == 0) return;
        var go = new GameObject(name);
        go.transform.SetParent(t, false);
        go.AddComponent<MeshFilter>().sharedMesh = m.Build("Title night post / " + name);
        var r = go.AddComponent<MeshRenderer>();
        r.sharedMaterial = material;
        r.shadowCastingMode = shadows;
        r.receiveShadows = true;
    }

    /// <summary>FrontRoomsStationTrim's mesh builder, the same faces and planar metre UVs (the station's trim is world-projected by
    /// FrontRooms/Surface; the UVs and tangents serve its normal maps).</summary>
    sealed class WaitingMesh
    {
        readonly List<Vector3> v = new List<Vector3>();
        readonly List<Vector3> n = new List<Vector3>();
        readonly List<Vector2> uv = new List<Vector2>();
        readonly List<int> tri = new List<int>();
        public int Triangles => tri.Count / 3;

        static Vector2 Planar(Vector3 p, Vector3 normal)
        {
            var a = new Vector3(Mathf.Abs(normal.x), Mathf.Abs(normal.y), Mathf.Abs(normal.z));
            if (a.y >= a.x && a.y >= a.z) return new Vector2(p.x, p.z);
            if (a.x >= a.z) return new Vector2(p.z * Mathf.Sign(normal.x), p.y);
            return new Vector2(-p.x * Mathf.Sign(normal.z), p.y);
        }

        public void Quad(Vector3 a, Vector3 b, Vector3 c, Vector3 d)
        {
            var normal = FrontRoomsSurfaces.FaceNormal(Vector3.Cross(b - a, c - a), Vector3.up);
            var i = v.Count;
            v.Add(a); v.Add(b); v.Add(c); v.Add(d);
            for (var k = 0; k < 4; k++) n.Add(normal);
            uv.Add(Planar(a, normal)); uv.Add(Planar(b, normal)); uv.Add(Planar(c, normal)); uv.Add(Planar(d, normal));
            tri.Add(i); tri.Add(i + 1); tri.Add(i + 2);
            tri.Add(i); tri.Add(i + 2); tri.Add(i + 3);
        }

        void QuadFacing(Vector3 a, Vector3 b, Vector3 c, Vector3 d, Vector3 want)
        {
            if (Vector3.Dot(Vector3.Cross(b - a, c - a), want) < 0f) { Quad(d, c, b, a); return; }
            Quad(a, b, c, d);
        }

        /// <summary>A floor rectangle facing up at height y.</summary>
        public void Floor(float x0, float z0, float x1, float z1, float y)
        {
            if (x1 - x0 < .001f || z1 - z0 < .001f) return;
            Quad(new Vector3(x0, y, z0), new Vector3(x0, y, z1), new Vector3(x1, y, z1), new Vector3(x1, y, z0));
        }

        /// <summary>An axis box; faces in <paramref name="skipMask"/> (1 -x, 2 +x, 4 -y, 8 +y, 16 -z, 32 +z) are left out.</summary>
        public void Box(Vector3 lo, Vector3 hi, int skipMask)
        {
            var p000 = new Vector3(lo.x, lo.y, lo.z); var p100 = new Vector3(hi.x, lo.y, lo.z);
            var p010 = new Vector3(lo.x, hi.y, lo.z); var p110 = new Vector3(hi.x, hi.y, lo.z);
            var p001 = new Vector3(lo.x, lo.y, hi.z); var p101 = new Vector3(hi.x, lo.y, hi.z);
            var p011 = new Vector3(lo.x, hi.y, hi.z); var p111 = new Vector3(hi.x, hi.y, hi.z);
            if ((skipMask & 1) == 0) Quad(p001, p011, p010, p000);
            if ((skipMask & 2) == 0) Quad(p100, p110, p111, p101);
            if ((skipMask & 4) == 0) Quad(p000, p100, p101, p001);
            if ((skipMask & 8) == 0) Quad(p010, p011, p111, p110);
            if ((skipMask & 16) == 0) Quad(p000, p010, p110, p100);
            if ((skipMask & 32) == 0) Quad(p101, p111, p011, p001);
        }

        /// <summary>A profile (out from the face, up) swept from <paramref name="start"/> along <paramref name="along"/> for
        /// <paramref name="length"/>, standing out along <paramref name="outward"/>; both ends capped (convex profiles).</summary>
        public void Run(Vector3 start, Vector3 along, Vector3 outward, float length, Vector2[] profile)
        {
            if (length < .01f) return;
            var end = start + along * length;
            for (var k = 0; k < profile.Length - 1; k++)
            {
                var p0 = profile[k];
                var p1 = profile[k + 1];
                var a0 = start + outward * p0.x + Vector3.up * p0.y;
                var a1 = start + outward * p1.x + Vector3.up * p1.y;
                var b0 = end + outward * p0.x + Vector3.up * p0.y;
                var b1 = end + outward * p1.x + Vector3.up * p1.y;
                var d2 = p1 - p0;
                QuadFacing(a0, a1, b1, b0, outward * d2.y - Vector3.up * d2.x);
            }
            for (var k = 1; k < profile.Length - 1; k++)
            {
                Cap(start, profile[0], profile[k], profile[k + 1], outward, -along);
                Cap(end, profile[0], profile[k], profile[k + 1], outward, along);
            }
        }

        void Cap(Vector3 at, Vector2 a, Vector2 b, Vector2 c, Vector3 outward, Vector3 facing)
        {
            var pa = at + outward * a.x + Vector3.up * a.y;
            var pb = at + outward * b.x + Vector3.up * b.y;
            var pc = at + outward * c.x + Vector3.up * c.y;
            if (Vector3.Dot(Vector3.Cross(pb - pa, pc - pa), facing) < 0f) { var tmp = pb; pb = pc; pc = tmp; }
            var i = v.Count;
            var f = facing.normalized;
            v.Add(pa); v.Add(pb); v.Add(pc);
            n.Add(f); n.Add(f); n.Add(f);
            uv.Add(Planar(pa, f)); uv.Add(Planar(pb, f)); uv.Add(Planar(pc, f));
            tri.Add(i); tri.Add(i + 1); tri.Add(i + 2);
        }

        public Mesh Build(string name)
        {
            var m = new Mesh { name = name, hideFlags = HideFlags.DontSave };
            m.SetVertices(v);
            m.SetNormals(n);
            m.SetUVs(0, uv);
            m.SetTriangles(tri, 0);
            m.RecalculateBounds();
            m.RecalculateTangents();
            return m;
        }
    }

    // ---------------------------------------------------------------------------------------------------------- the waiting side
    /// <summary>Today's rows: two T-B slate tandem runs a side facing across the lane (the beam table on the right), their front
    /// edges 1.55 m off the axis; the bin at the left rows' near end.</summary>
    static void WaitingSeats(Transform parent)
    {
        WaitingFloor(parent, "Kit_TandemBeam3", new Vector3(-WaitingRowX, 0f, 4.05f), 90f, "night post tandem left a");
        WaitingFloor(parent, "Kit_TandemBeam3", new Vector3(-WaitingRowX, 0f, 6.12f), 90f, "night post tandem left b");
        WaitingFloor(parent, "Kit_TandemBeam3", new Vector3(WaitingRowX, 0f, 4.05f), 270f, "night post tandem right a");
        WaitingFloor(parent, "Kit_TandemBeam2Table", new Vector3(WaitingRowX, 0f, 6.12f), 270f, "night post tandem right b");
        WaitingFloor(parent, "Kit_TrashBin", new Vector3(-(WaitingRowX + .10f), 0f, 2.65f), 0f, "night post bin");
    }

    /// <summary>The post: the counter facing the entrance (Floor 1's front desk, FD-b: the visitor side and its ledge toward the
    /// way in, the staff strip behind), what lies on it as the station lays it (every item at the station's offset from the counter,
    /// station metres x -6.80, z +2.74), the guard's chair and jacket, the key board and the annunciator on the post side, the
    /// key cabinet group on the strip's side, an outlet by the charger.</summary>
    static void WaitingPost(Transform parent)
    {
        var z = WaitingCounterZ;
        var x0 = WaitingCounterX0;
        // Run120 west, Run075 east, the finished ends 12.5 mm inside the run's ends (the station's counters).
        WaitingFloor(parent, "Kit_StationCounter_End", new Vector3(x0 + .0125f, 0f, z), 180f, "night post counter end west");
        WaitingFloor(parent, "Kit_StationCounter_Run120", new Vector3(x0 + .60f, 0f, z), 180f, "night post counter run a");
        WaitingFloor(parent, "Kit_StationCounter_Run075", new Vector3(x0 + 1.575f, 0f, z), 180f, "night post counter run b");
        WaitingFloor(parent, "Kit_StationCounter_End", new Vector3(x0 + 1.9375f, 0f, z), 180f, "night post counter end east");
        // The visitor ledge (1.07 m, 0.15 toward the visitor) and the work surface (0.74 m, behind the ledge).
        WaitingTop(parent, "Kit_RegisterBook", new Vector3(x0 + .65f, 1.07f, z - .15f), 180f, "night post register");
        WaitingTop(parent, "Kit_TentCard", new Vector3(x0 + 1.30f, 1.07f, z - .15f), 180f, "night post tent card");
        WaitingTop(parent, "Kit_BinderPostOrders", new Vector3(x0 + .12f, .74f, z + .12f), 90f, "night post post orders");
        WaitingTop(parent, "Kit_Clipboard", new Vector3(x0 + .35f, .74f, z + .05f), 0f, "night post activity report");
        WaitingTop(parent, "Kit_DeskBlotter", new Vector3(x0 + .90f, .74f, z + .02f), 0f, "night post blotter");
        WaitingTop(parent, "Kit_CoffeeCup", new Vector3(x0 + 1.10f, .7505f, z + .18f), 0f, "night post coffee cup");
        WaitingTop(parent, "Kit_Ashtray", new Vector3(x0 + 1.32f, .74f, z + .16f), 0f, "night post ashtray");
        WaitingTop(parent, "Kit_DeskPhone_Corded", new Vector3(x0 + 1.58f, .74f, z + .10f), 20f, "night post desk phone");
        WaitingTop(parent, "Kit_RadioCharger", new Vector3(x0 + 1.84f, .74f, z + .12f), 0f, "night post radio");
        // The guard's chair pushed back from the work surface and turned toward the strip's open east end (he left on his round),
        // its back with his jacket over it to the counter, as the station's chair turns its back to the visitors.
        var chair = new Vector3(x0 + 1.10f, 0f, z + .81f);
        WaitingFloor(parent, "Kit_TaskChair_Charcoal", chair, WaitingChairYaw, "night post guard chair");
        WaitingTop(parent, "Kit_JacketDraped", chair, WaitingChairYaw, "night post guard jacket");
        // The post side (the far face, facing the way in): the key board on its plate, the conduit from below, the annunciator.
        var post = L - EndFace;
        WaitingSide(parent, "Kit_KeySwitchPlate", new Vector3(WaitingKeyPlateX, 0f, post), Vector3.back, "night post key board");
        WaitingSide(parent, "Kit_ConduitRun_StationKey", new Vector3(WaitingKeyPlateX, 0f, post), Vector3.back, "night post key conduit");
        WaitingSide(parent, "Kit_FireAnnunciator", new Vector3(WaitingAnnunciatorX, 0f, post), Vector3.back, "night post annunciator");
        WaitingSide(parent, "Kit_OutletDuplex", new Vector3(x0 + 2.30f, .30f, post), Vector3.back, "night post outlet");
        // The strip's side (the right face): the key cabinet, the sign-out sheet on its nail, the empty watchclock hook.
        WaitingSide(parent, "Kit_KeyCabinet_Putty", new Vector3(SideFace, 0f, WaitingCabinetZ), Vector3.left, "night post key cabinet");
        WaitingSide(parent, "Kit_Clipboard_Wall", new Vector3(SideFace, 0f, WaitingSignOutZ), Vector3.left, "night post sign-out sheet");
        WaitingSide(parent, "Kit_HookHeavy", new Vector3(SideFace, 0f, WaitingHookZ), Vector3.left, "night post watchclock hook");
    }

    /// <summary>The sides: the coat stand by the way in, the magazine rack, the smoking stand under its NO SMOKING plate and the water
    /// cooler on the left; the notice board on the staff side; the clock on the far side left of the far door.</summary>
    static void WaitingSides(Transform parent)
    {
        WaitingFloor(parent, "Kit_HatStand", new Vector3(-(SideFace - .45f), 0f, 1.05f), 0f, "night post coat stand");
        WaitingSide(parent, "Kit_MagazineRack", new Vector3(-SideFace, 0f, 2.45f), Vector3.right, "night post magazine rack");
        WaitingSide(parent, "Kit_SignNoSmoking", new Vector3(-SideFace, 0f, 6.60f), Vector3.right, "night post no smoking plate");
        WaitingFloor(parent, "Kit_SmokingStand", new Vector3(-(SideFace - .34f), 0f, 6.60f), 0f, "night post smoking stand");
        WaitingFloor(parent, "Kit_WaterCooler", new Vector3(-(SideFace - .215f), 0f, 9.4f), 90f, "night post water cooler");
        WaitingSide(parent, "Kit_NoticeBoard", new Vector3(SideFace, 0f, 8.60f), Vector3.left, "night post notice board");
        WaitingSide(parent, "Kit_WallClock", new Vector3(-3.0f, 2.2f, L - EndFace), Vector3.back, "night post clock");
    }

    // ---------------------------------------------------------------------------------------------------------- the kits
    /// <summary>A floor piece: the kit's colliders, a box of its footprint when it has none (a low one stood to WaitingLowSolidHeight
    /// so the 0.3 m step offset never climbs it).</summary>
    static GameObject WaitingFloor(Transform parent, string kit, Vector3 at, float yaw, string label)
    {
        var go = FrontRoomsKitLibrary.Spawn(kit, parent, at, yaw, null, true, label, false);
        if (go == null || go.GetComponentInChildren<Collider>(true) != null) return go;
        var info = FrontRoomsKitLibrary.GetInfo(kit);
        if (info == null) return go;
        var fp = info.Footprint;
        var y0 = Mathf.Max(0f, info.Min.y);
        var h = info.Max.y - y0;
        if (h <= .02f || fp.width <= .01f || fp.height <= .01f) return go;
        if (h < WaitingLowSolid) h = WaitingLowSolidHeight;
        var box = go.AddComponent<BoxCollider>();
        box.center = new Vector3(fp.center.x, y0 + h * .5f, fp.center.y);
        box.size = new Vector3(fp.width, h, fp.height);
        return go;
    }

    /// <summary>A piece on a top (the counter's ledge or work surface, the chair's back): no collider, the top's keeps the player off.</summary>
    static GameObject WaitingTop(Transform parent, string kit, Vector3 at, float yaw, string label)
    {
        return FrontRoomsKitLibrary.Spawn(kit, parent, at, yaw, null, false, label, false);
    }

    /// <summary>A piece on a side face, flush (no collider: the shell stops the player 0.3 m off it).</summary>
    static GameObject WaitingSide(Transform parent, string kit, Vector3 point, Vector3 normal, string label)
    {
        return WallKit(parent, kit, point, normal, label);
    }
}
