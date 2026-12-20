using System;
using System.Collections.Generic;
using Unity.Collections;
using UnityEngine;
using UnityEngine.Rendering;

// THE AIR, lamps and cells (see FrontRoomsAir.cs). ASCII only.
//
// Lamps. Each frame, from URP's visible lights of the camera (the lights the surfaces are lit by, already culled to the view,
// with URP's own final colour = colour x intensity, so flicker, dimming, the handheld budget and death follow by themselves):
// the map lamps only, the lights FrontRooms/Surface puts through a wall row (a spot pointing straight down that hangs within
// 0.15 m of its cell's centre) and that hang under a map fixture ("Fixture (x, y)", FrontRoomsMapWorld.BuildFixture), so a
// moving light (the Relay's lens, a held light, a door-break breach) never lights the air from a lamp's row. Each lamp keeps
// its slot of the lamp table while it stays visible; its lens rectangle (the fixture's "Lens" renderer, world box: troffers
// 0.51 x 1.12 m, Office pendants 0.27 x 2.43 m, long side along world z) is read once. Q2 (A111): a lamp that hangs a pair of
// L11 under its one Light (two "Lens", or "fluorescent diffuser N" and "... N b") gives the box round both and its two lenses'
// own area, and a dust shaft under each lens at that lens's size.
//
// The title (Red 2026-12-05 08:13: the air belongs in the title's stream rooms too; his words in 30_air.md 11.7): while the
// stream gate is on (FrontRoomsStreamLight, D-T1 = A), the kept stream rooms' own Lights join the table (their stream's
// LightGateLampsForAir), each marked as a stream lamp (lampRect.w 1) for the shader's gate test; their troffers' lenses ("fluorescent
// diffuser N", the stream's L03 kit) give the lens rectangle and the dust's place as the map's "Lens" does. Stream rooms move along
// z when the stream recycles a slot: a lamp that moved rebuilds the cells.
//
// Cells. A window of 24 x 24 world cells round the camera's cell; per cell the 16 lamps that light it most (URP's falloff at
// six points of the cell, the lens rectangle in), rebuilt only when the camera changes cell or a lamp enters or leaves the
// table. The wall test is not made here: the shader makes it per sample with the lamp's own wall row.
public static partial class FrontRoomsAir
{
    /// <summary>Lamps in the table (the shader's AIR_MAX_LAMPS): 96, and 32 in WebGL players (GLES3's uniform budget; URP caps a
    /// WebGL2 camera at 32 visible lights anyway). The arrays keep 96 entries; slots past the limit stay empty.</summary>
#if UNITY_WEBGL && !UNITY_EDITOR
    public const int MaxLamps = 32;
#else
    public const int MaxLamps = 96;
#endif
    const int LampArraySize = 96;
    const int Window = 24, SlotsPerCell = 16, TexelsPerCell = SlotsPerCell / 4;
    const float CellReachExtra = 2.2f, LampCentreTolerance = .15f, MaxLensHalf = 1.6f, ProbeLow = 1.2f, ProbeHigh = 2.3f, ProbeSide = .9f;
    const int CandidateCap = 256, InfoCap = 4096, NoiseSize = 32, NoiseSalt = 1201;

    struct LampInfo
    {
        public bool map, troffer, lens;
        public Vector4 rect;
        public Vector3 dustLocal;       // the dust shaft's place in the Light's parent (just under the lens face)
        // Q2: the second lens of a pair (its shaft's place) and the shafts' half sizes (L03's lens, or L11's)
        public bool second;
        public Vector3 dustLocal2;
        public Vector2 dustHalf;
    }

    static readonly Dictionary<Light, LampInfo> lampInfo = new Dictionary<Light, LampInfo>(512);
    static readonly Dictionary<Light, int> slotOf = new Dictionary<Light, int>(MaxLamps);
    static readonly Light[] slotLight = new Light[MaxLamps];
    static readonly int[] slotSeen = new int[MaxLamps];
    static readonly Vector4[] lampPos = new Vector4[LampArraySize];
    static readonly Vector4[] lampDir = new Vector4[LampArraySize];
    static readonly Vector4[] lampCol = new Vector4[LampArraySize];
    static readonly Vector4[] lampAtt = new Vector4[LampArraySize];
    static readonly Vector4[] lampRect = new Vector4[LampArraySize];
    static readonly bool[] lampTroffer = new bool[MaxLamps];
    static readonly Vector3[] lampDustLocal = new Vector3[MaxLamps];
    static readonly bool[] lampSecond = new bool[MaxLamps];
    static readonly Vector3[] lampDustLocal2 = new Vector3[MaxLamps];
    static readonly Vector2[] lampDustHalf = new Vector2[MaxLamps];
    static readonly Vector3[] slotPos = new Vector3[MaxLamps];
    static readonly HashSet<Light> streamLamps = new HashSet<Light>();
    static int slotsUsed, prepStamp;

    static readonly float[] candDist = new float[CandidateCap];
    static readonly int[] candOrder = new int[CandidateCap];
    static readonly int[] candVisible = new int[CandidateCap];
    static readonly Light[] candLight = new Light[CandidateCap];
    static readonly Vector4[] candRect = new Vector4[CandidateCap];
    static readonly int[] candNew = new int[CandidateCap];
    static readonly bool[] candTroffer = new bool[CandidateCap];
    static readonly Vector3[] candDustLocal = new Vector3[CandidateCap];
    static readonly bool[] candSecond = new bool[CandidateCap];
    static readonly Vector3[] candDustLocal2 = new Vector3[CandidateCap];
    static readonly Vector2[] candDustHalf = new Vector2[CandidateCap];

    static readonly int[] cellCount = new int[Window * Window];
    static readonly int[] cellSlot = new int[Window * Window * SlotsPerCell];
    static readonly float[] cellScore = new float[Window * Window * SlotsPerCell];
    static float[] cellPixels;
    static Texture2D cellTex;
    static Texture3D noiseTex;
    static int gridMinX = int.MinValue, gridMinZ = int.MinValue;
    static float gridCellSize = 3f;
    static Camera gridCamera;

    static FrontRoomsMapWorld map;
    static float mapSearchTime = -100f;

    static readonly Vector3[] shDirs = { Vector3.right, Vector3.left, Vector3.up, Vector3.down, Vector3.forward, Vector3.back };
    static readonly Color[] shOut = new Color[6];
    static readonly float[] probeDX = { 0f, ProbeSide, -ProbeSide, 0f, 0f, 0f };
    static readonly float[] probeDZ = { 0f, 0f, 0f, ProbeSide, -ProbeSide, 0f };
    static readonly float[] probeY = { ProbeLow, ProbeLow, ProbeLow, ProbeLow, ProbeLow, ProbeHigh };

    static readonly int IdLampPos = Shader.PropertyToID("_AirLampPos");
    static readonly int IdLampDir = Shader.PropertyToID("_AirLampDir");
    static readonly int IdLampCol = Shader.PropertyToID("_AirLampCol");
    static readonly int IdLampAtt = Shader.PropertyToID("_AirLampAtt");
    static readonly int IdLampRect = Shader.PropertyToID("_AirLampRect");
    static readonly int IdGrid = Shader.PropertyToID("_AirGrid");
    static readonly int IdGridInfo = Shader.PropertyToID("_AirGridInfo");
    static readonly int IdMedium0 = Shader.PropertyToID("_AirMedium0");
    static readonly int IdMedium1 = Shader.PropertyToID("_AirMedium1");
    static readonly int IdMedium2 = Shader.PropertyToID("_AirMedium2");
    static readonly int IdMedium3 = Shader.PropertyToID("_AirMedium3");
    static readonly int IdWind = Shader.PropertyToID("_AirWind");
    static readonly int IdAmbient = Shader.PropertyToID("_AirAmbient");
    static readonly int IdMote0 = Shader.PropertyToID("_AirMote0");
    static readonly int IdMote1 = Shader.PropertyToID("_AirMote1");
    static readonly int IdMote2 = Shader.PropertyToID("_AirMote2");
    static readonly int IdCellLamps = Shader.PropertyToID("_AirCellLamps");
    static readonly int IdNoise = Shader.PropertyToID("_AirNoise");
    static readonly int RowParamsId = Shader.PropertyToID("_FR_WallRowParams");
    static readonly int GateOnId = Shader.PropertyToID("_FR_StreamGateOn");

    static void ResetLamps()
    {
        lampInfo.Clear();
        slotOf.Clear();
        for (var s = 0; s < MaxLamps; s++) FreeSlot(s);
        slotsUsed = 0;
        prepStamp = 0;
        gridMinX = int.MinValue;
        gridMinZ = int.MinValue;
        gridCamera = null;
        map = null;
        mapSearchTime = -100f;
    }

    static void ReleaseLampResources()
    {
        if (cellTex != null) { if (Application.isPlaying) UnityEngine.Object.Destroy(cellTex); else UnityEngine.Object.DestroyImmediate(cellTex); }
        if (noiseTex != null) { if (Application.isPlaying) UnityEngine.Object.Destroy(noiseTex); else UnityEngine.Object.DestroyImmediate(noiseTex); }
        cellTex = null;
        noiseTex = null;
        cellPixels = null;
        gridMinX = int.MinValue;
    }

    // ================================================================================================ per camera, per frame

    /// <summary>Lamps, cells and every per-frame value of the material for one camera's frame (main thread, while its render
    /// graph records; URP records and executes one camera before the next, so one material serves every camera).</summary>
    static void PrepareFrame(Material mat, Camera cam, Vector3 camPos, NativeArray<VisibleLight> visible, FrontRoomsAirMethod method)
    {
        EnsureLampResources();
        prepStamp++;
        var changed = cam != gridCamera;
        var rowsOn = Shader.GetGlobalFloat(RowsOnId) > .5f;
        var gateOn = Shader.GetGlobalFloat(GateOnId) > .5f;
        streamLamps.Clear();
        if (gateOn)
        {
            var stream = FrontRoomsRoomStream.LightGateLive;
            if (stream != null) stream.LightGateLampsForAir(streamLamps);
        }

        // the map lamps among the visible lights, nearest first
        var n = 0;
        var dropped = 0;
        for (var i = 0; i < visible.Length; i++)
        {
            var vl = visible[i];
            if (vl.lightType != LightType.Spot) continue;
            var l = vl.light;
            if (l == null) continue;
            var m = vl.localToWorldMatrix;
            var p = (Vector3)m.GetColumn(3);
            var info = Info(l, p, (Vector3)m.GetColumn(2));
            var isStream = gateOn && streamLamps.Contains(l);
            if (!(info.map && rowsOn) && !isStream) continue;
            if (n >= CandidateCap) { dropped++; continue; }
            var d = p - camPos;
            candDist[n] = d.sqrMagnitude;
            candOrder[n] = n;
            candVisible[n] = i;
            candLight[n] = l;
            candRect[n] = new Vector4(info.rect.x, info.rect.y, info.rect.z, isStream ? 1f : 0f);   // w: 1 = a stream lamp (the gate test)
            candTroffer[n] = info.troffer;
            candDustLocal[n] = info.dustLocal;
            candSecond[n] = info.second;
            candDustLocal2[n] = info.dustLocal2;
            candDustHalf[n] = info.dustHalf;
            n++;
        }
        if (n > MaxLamps) Array.Sort(candDist, candOrder, 0, n);
        var take = Mathf.Min(n, MaxLamps);
        dropped += n - take;

        // 1. lamps that keep their slot; 2. slots whose lamp left (the view, switched off, destroyed) are freed and never light
        // the air with stale values; 3. the new lamps take free slots (so a full table never makes a new lamp wait a frame)
        var fresh = 0;
        for (var k = 0; k < take; k++)
        {
            var c = candOrder[k];
            int s;
            if (slotOf.TryGetValue(candLight[c], out s))
            {
                slotSeen[s] = prepStamp;
                WriteLamp(s, visible[candVisible[c]], candLight[c], candRect[c]);
                lampTroffer[s] = candTroffer[c];
                lampDustLocal[s] = candDustLocal[c];
                lampSecond[s] = candSecond[c];
                lampDustLocal2[s] = candDustLocal2[c];
                lampDustHalf[s] = candDustHalf[c];
                var lp = lampPos[s];
                var moved = new Vector3(lp.x - slotPos[s].x, lp.y - slotPos[s].y, lp.z - slotPos[s].z);
                if (moved.sqrMagnitude > .01f) { slotPos[s] = new Vector3(lp.x, lp.y, lp.z); changed = true; }   // a recycled stream room
            }
            else candNew[fresh++] = c;
        }
        for (var s = 0; s < MaxLamps; s++)
        {
            if (ReferenceEquals(slotLight[s], null) && slotSeen[s] == 0) continue;
            if (slotSeen[s] == prepStamp) continue;
            var gone = slotLight[s];
            if (!ReferenceEquals(gone, null)) slotOf.Remove(gone);
            FreeSlot(s);
            changed = true;
        }
        for (var k = 0; k < fresh; k++)
        {
            var c = candNew[k];
            var s = FirstFreeSlot();
            if (s < 0) { dropped++; continue; }
            slotOf[candLight[c]] = s;
            slotLight[s] = candLight[c];
            slotSeen[s] = prepStamp;
            WriteLamp(s, visible[candVisible[c]], candLight[c], candRect[c]);
            lampTroffer[s] = candTroffer[c];
            lampDustLocal[s] = candDustLocal[c];
            lampSecond[s] = candSecond[c];
            lampDustLocal2[s] = candDustLocal2[c];
            lampDustHalf[s] = candDustHalf[c];
            slotPos[s] = new Vector3(lampPos[s].x, lampPos[s].y, lampPos[s].z);
            changed = true;
        }
        for (var k = 0; k < n; k++) candLight[k] = null;
        LampsDropped = dropped;
        var used = 0;
        for (var s = 0; s < MaxLamps; s++) if (slotSeen[s] == prepStamp) used = s + 1;
        slotsUsed = used;
        LampsUploaded = slotOf.Count;

        // the cell window round the camera
        var rp = Shader.GetGlobalVector(RowParamsId);
        var cs = rp.x > 0f ? rp.x : 3f;
        var cx = Mathf.FloorToInt(camPos.x / cs);
        var cz = Mathf.FloorToInt(camPos.z / cs);
        var minX = cx - Window / 2;
        var minZ = cz - Window / 2;
        var floorY = FloorY();
        if (changed || minX != gridMinX || minZ != gridMinZ || cs != gridCellSize)
        {
            RebuildCells(minX, minZ, cs, floorY);
            gridMinX = minX;
            gridMinZ = minZ;
            gridCellSize = cs;
            gridCamera = cam;
            CellRebuilds++;
        }

        // the material
        var analytic = method == FrontRoomsAirMethod.Analytic;
        var sigma = DensityForTools > 0f ? DensityForTools : Density;
        var time = ToolTime >= 0f ? ToolTime : Time.time;
        mat.SetVectorArray(IdLampPos, lampPos);
        mat.SetVectorArray(IdLampDir, lampDir);
        mat.SetVectorArray(IdLampCol, lampCol);
        mat.SetVectorArray(IdLampAtt, lampAtt);
        mat.SetVectorArray(IdLampRect, lampRect);
        mat.SetTexture(IdCellLamps, cellTex);
        mat.SetTexture(IdNoise, noiseTex);
        mat.SetVector(IdGrid, new Vector4(minX * cs, minZ * cs, Window, cs));
        mat.SetVector(IdGridInfo, new Vector4(TexelsPerCell, slotsUsed, floorY, 0f));
        mat.SetVector(IdMedium0, new Vector4(sigma, Albedo, MaxDistance, Mathf.PI * (analytic ? AnalyticLampGain : 1f)));
        mat.SetVector(IdMedium1, new Vector4(analytic ? 0f : NoiseAmount, NoiseScale, time, MarchSteps));
        mat.SetVector(IdMedium2, new Vector4(G1, G2, LobeMix, analytic ? 1f : 0f));
        mat.SetVector(IdMedium3, new Vector4(AmbientScale, 0f, 0f, 0f));
        mat.SetVector(IdWind, new Vector4(Wind.x, Wind.y, Wind.z, 0f));
        mat.SetVector(IdAmbient, AmbientMean());
        mat.SetVector(IdMote0, new Vector4(MoteCount, MoteSize, MoteGain, MoteG));
        mat.SetVector(IdMote1, new Vector4(MoteMinPixels, MoteNearFade, MoteFarFade, MoteTile));
        mat.SetVector(IdMote2, new Vector4(GlintWanted ? GlintShare : 0f, GlintGain, GlintPower, GlintSpin));
    }

    // ================================================================================================ lamps

    // Whether a light is a map lamp and its lens, read once per Light (fixtures never move).
    static LampInfo Info(Light l, Vector3 p, Vector3 forward)
    {
        LampInfo info;
        if (lampInfo.TryGetValue(l, out info)) return info;
        if (lampInfo.Count >= InfoCap) lampInfo.Clear();
        info = new LampInfo();
        var parent = l.transform.parent;
        var cs = 3f;
        var rp = Shader.GetGlobalVector(RowParamsId);
        if (rp.x > 0f) cs = rp.x;
        var ox = p.x - (Mathf.Floor(p.x / cs) + .5f) * cs;
        var oz = p.z - (Mathf.Floor(p.z / cs) + .5f) * cs;
        info.map = parent != null && parent.name.StartsWith("Fixture ", StringComparison.Ordinal)
            && forward.y <= -.99f && ox * ox + oz * oz <= LampCentreTolerance * LampCentreTolerance;
        // the lens: a map fixture's "Lens", a stream room's "fluorescent diffuser N" (the same troffer kits), beside the Light; Q2's
        // pair (A111): a second "Lens", or "fluorescent diffuser N b", the other L11 under the same Light
        Renderer r = null, r2 = null;
        if (parent != null && forward.y <= -.99f)
        {
            for (var c = 0; r2 == null && c < parent.childCount; c++)
            {
                var child = parent.GetChild(c);
                if (child.name != "Lens" && !child.name.StartsWith("fluorescent diffuser", StringComparison.Ordinal)) continue;
                Renderer found;
                if (!child.TryGetComponent(out found)) continue;
                if (r == null) r = found; else r2 = found;
            }
        }
        if (r != null)
        {
            // the lens's world box (fixtures turn about y by 0 or 90 degrees only): half sizes along world x and z; a pair's box
            // holds both lenses, its area theirs (the tile between them gives no light)
            var b = r.bounds;
            var area = 4f * b.extents.x * b.extents.z;
            if (r2 != null)
            {
                var b2 = r2.bounds;
                area += 4f * b2.extents.x * b2.extents.z;
                b.Encapsulate(b2);
            }
            var hx = Mathf.Clamp(b.extents.x, 0f, MaxLensHalf);
            var hz = Mathf.Clamp(b.extents.z, 0f, MaxLensHalf);
            info.lens = true;
            info.rect = new Vector4(hx, hz, area / Mathf.PI, 0f);   // z: R^2 of a disc of the lens's area
            var square = FrontRoomsTrofferKit.IsSquareLens(r);
            info.troffer = square || FrontRoomsTrofferKit.IsKitLens(r);    // option D's dust shafts: troffers only (L03, L11)
            info.dustHalf = square ? new Vector2(FrontRoomsDustShaft.SquareLensHalfX, FrontRoomsDustShaft.SquareLensHalfZ)
                : new Vector2(FrontRoomsDustShaft.TrofferLensHalfX, FrontRoomsDustShaft.TrofferLensHalfZ);
            // the shaft's top: under the lens's centre, 3 cm under the ceiling plane (the Light hangs 5-6 cm under it)
            var c1 = r.bounds.center;
            info.dustLocal = parent.InverseTransformPoint(new Vector3(c1.x, l.transform.position.y + .03f, c1.z));
            if (r2 != null && square)
            {
                var c2 = r2.bounds.center;
                info.second = true;
                info.dustLocal2 = parent.InverseTransformPoint(new Vector3(c2.x, l.transform.position.y + .03f, c2.z));
            }
        }
        lampInfo[l] = info;
        return info;
    }

    static int FirstFreeSlot()
    {
        for (var s = 0; s < MaxLamps; s++) if (ReferenceEquals(slotLight[s], null) && slotSeen[s] == 0) return s;
        return -1;
    }

    static void FreeSlot(int s)
    {
        slotLight[s] = null;
        slotSeen[s] = 0;
        lampPos[s] = new Vector4(0f, -10000f, 0f, 0f);    // range 0: the shader's range test drops it before any fetch
        lampDir[s] = new Vector4(0f, -1f, 0f, 1f);
        lampCol[s] = Vector4.zero;
        lampAtt[s] = new Vector4(1f, 0f, 0f, 1f);
        lampRect[s] = Vector4.zero;
        lampTroffer[s] = false;
        lampDustLocal[s] = Vector3.zero;
        lampSecond[s] = false;
        lampDustLocal2[s] = Vector3.zero;
        lampDustHalf[s] = Vector2.zero;
        slotPos[s] = new Vector3(0f, -10000f, 0f);
    }

    static void WriteLamp(int s, VisibleLight vl, Light l, Vector4 rect)
    {
        var m = vl.localToWorldMatrix;
        var p = m.GetColumn(3);
        var f = m.GetColumn(2);
        lampPos[s] = new Vector4(p.x, p.y, p.z, vl.range);
        lampDir[s] = new Vector4(f.x, f.y, f.z, 1f);
        var c = vl.finalColor;
        lampCol[s] = new Vector4(c.r, c.g, c.b, 0f);
        lampAtt[s] = SpotAttenuation(vl.range, vl.spotAngle, l.innerSpotAngle);
        lampRect[s] = rect;
    }

    // URP's own parameters (UniversalRenderPipelineCore: GetPunctualLightDistanceAttenuation, GetSpotAngleAttenuation).
    static Vector4 SpotAttenuation(float range, float spotAngle, float innerSpotAngle)
    {
        var invR2 = 1f / Mathf.Max(1e-4f, range * range);
        if (spotAngle < 2.6f) { spotAngle = 2.6f; innerSpotAngle = Mathf.Min(innerSpotAngle, 2.6f); }
        var cosOuter = Mathf.Cos(Mathf.Deg2Rad * spotAngle * .5f);
        var cosInner = Mathf.Cos(Mathf.Deg2Rad * innerSpotAngle * .5f);
        var invRange = 1f / Mathf.Max(.001f, cosInner - cosOuter);
        return new Vector4(invR2, 0f, invRange, -cosOuter * invRange);
    }

    // The shader's AirLampShape / d2 with URP's own spot (the cells rank lamps by it).
    static float AttenAt(int s, float px, float py, float pz)
    {
        var lp = lampPos[s];
        var rc = lampRect[s];
        var lcx = px - lp.x;
        var lcy = py - lp.y;
        var lcz = pz - lp.z;
        var range2 = lp.w * lp.w;
        var dl2 = lcx * lcx + lcy * lcy + lcz * lcz;
        if (dl2 >= range2) return 0f;
        var qx = lp.x + Mathf.Clamp(lcx, -rc.x, rc.x);
        var qz = lp.z + Mathf.Clamp(lcz, -rc.y, rc.y);
        var lx = px - qx;
        var ly = py - lp.y;
        var lz = pz - qz;
        var r2 = lx * lx + ly * ly + lz * lz;
        var inv = 1f / Mathf.Sqrt(Mathf.Max(r2, 1e-8f));
        var d2 = Mathf.Max(r2 + rc.z, .04f);
        var la = lampAtt[s];
        var f = Mathf.Max(dl2, .04f) * la.x;
        var sm = Mathf.Clamp01(1f - f * f);
        var ld = lampDir[s];
        var a = Mathf.Clamp01((ld.x * lx + ld.y * ly + ld.z * lz) * inv * la.z + la.w);
        return sm * sm * a * a / d2;
    }

    // ================================================================================================ cells

    static void RebuildCells(int minX, int minZ, float cs, float floorY)
    {
        Array.Clear(cellCount, 0, cellCount.Length);
        for (var s = 0; s < MaxLamps; s++)
        {
            if (slotSeen[s] != prepStamp) continue;
            var lp = lampPos[s];
            var reach = lp.w + CellReachExtra;
            var x0 = Mathf.Max(0, Mathf.FloorToInt((lp.x - reach) / cs) - minX);
            var x1 = Mathf.Min(Window - 1, Mathf.FloorToInt((lp.x + reach) / cs) - minX);
            var z0 = Mathf.Max(0, Mathf.FloorToInt((lp.z - reach) / cs) - minZ);
            var z1 = Mathf.Min(Window - 1, Mathf.FloorToInt((lp.z + reach) / cs) - minZ);
            for (var iz = z0; iz <= z1; iz++)
            for (var ix = x0; ix <= x1; ix++)
            {
                var wx = (minX + ix + .5f) * cs;
                var wz = (minZ + iz + .5f) * cs;
                var dx = lp.x - wx;
                var dz = lp.z - wz;
                if (dx * dx + dz * dz > reach * reach) continue;
                var score = 0f;
                for (var q = 0; q < 6; q++)
                {
                    var a = AttenAt(s, wx + probeDX[q], floorY + probeY[q], wz + probeDZ[q]);
                    if (a > score) score = a;
                }
                if (score <= 0f) continue;
                Insert(iz * Window + ix, s, score);
            }
        }
        var width = Window * TexelsPerCell;
        for (var iz = 0; iz < Window; iz++)
        for (var ix = 0; ix < Window; ix++)
        {
            var c = iz * Window + ix;
            var b = c * SlotsPerCell;
            var count = cellCount[c];
            for (var t = 0; t < TexelsPerCell; t++)
            {
                var px = (iz * width + ix * TexelsPerCell + t) * 4;
                for (var ch = 0; ch < 4; ch++)
                {
                    var k = t * 4 + ch;
                    cellPixels[px + ch] = k < count ? cellSlot[b + k] : -1f;
                }
            }
        }
        cellTex.SetPixelData(cellPixels, 0);
        cellTex.Apply(false, false);
    }

    // Keeps the cell's SlotsPerCell strongest lamps, strongest first.
    static void Insert(int c, int s, float score)
    {
        var b = c * SlotsPerCell;
        var n = cellCount[c];
        if (n == SlotsPerCell && score <= cellScore[b + n - 1]) return;
        var k = n < SlotsPerCell ? n : SlotsPerCell - 1;
        while (k > 0 && cellScore[b + k - 1] < score)
        {
            cellScore[b + k] = cellScore[b + k - 1];
            cellSlot[b + k] = cellSlot[b + k - 1];
            k--;
        }
        cellScore[b + k] = score;
        cellSlot[b + k] = s;
        if (n < SlotsPerCell) cellCount[c] = n + 1;
    }

    // ================================================================================================ helpers

    static void EnsureLampResources()
    {
        if (cellTex == null)
        {
            cellTex = new Texture2D(Window * TexelsPerCell, Window, TextureFormat.RGBAFloat, false, true)
            { name = "FrontRooms air cell lamps", filterMode = FilterMode.Point, wrapMode = TextureWrapMode.Clamp, hideFlags = HideFlags.HideAndDontSave };
            cellPixels = new float[Window * TexelsPerCell * Window * 4];
            gridMinX = int.MinValue;
        }
        if (noiseTex == null) noiseTex = BuildNoise(NoiseSalt);
    }

    // The map's floor (its root's height); the motes' band and the cells' probes stand on it.
    static float FloorY()
    {
        if (map == null && Time.unscaledTime - mapSearchTime > 2f)
        {
            mapSearchTime = Time.unscaledTime;
            map = UnityEngine.Object.FindAnyObjectByType<FrontRoomsMapWorld>();
        }
        return map != null ? map.transform.position.y : 0f;
    }

    /// <summary>The isotropic ambient: RenderSettings.ambientProbe at +-X, +-Y, +-Z, averaged.</summary>
    static Vector4 AmbientMean()
    {
        RenderSettings.ambientProbe.Evaluate(shDirs, shOut);
        var s = Color.black;
        for (var i = 0; i < 6; i++) s += shOut[i];
        s /= 6f;
        return new Vector4(Mathf.Max(0f, s.r), Mathf.Max(0f, s.g), Mathf.Max(0f, s.b), 0f);
    }

    // Two-octave tiling value noise, 32^3 R8, repeat (as the prototype's and FrontRoomsDustShaft's).
    static Texture3D BuildNoise(int salt)
    {
        var n = NoiseSize;
        var data = new byte[n * n * n];
        for (var z = 0; z < n; z++)
        for (var y = 0; y < n; y++)
        for (var x = 0; x < n; x++)
        {
            var v = .62f * Octave(x, y, z, 8, 17 + salt) + .38f * Octave(x, y, z, 4, 101 + salt);
            data[(z * n + y) * n + x] = (byte)Mathf.RoundToInt(Mathf.Clamp01(v) * 255f);
        }
        var tex = new Texture3D(n, n, n, TextureFormat.R8, false)
        {
            name = "FrontRooms air noise",
            wrapMode = TextureWrapMode.Repeat,
            filterMode = FilterMode.Bilinear,
            anisoLevel = 0,
            hideFlags = HideFlags.HideAndDontSave
        };
        tex.SetPixelData(data, 0);
        tex.Apply(false, true);
        return tex;
    }

    static float Octave(int x, int y, int z, int period, int salt)
    {
        var cells = NoiseSize / period;
        int ix = x / period, iy = y / period, iz = z / period;
        float fx = (x % period) / (float)period, fy = (y % period) / (float)period, fz = (z % period) / (float)period;
        fx = fx * fx * (3f - 2f * fx);
        fy = fy * fy * (3f - 2f * fy);
        fz = fz * fz * (3f - 2f * fz);
        int x1 = (ix + 1) % cells, y1 = (iy + 1) % cells, z1 = (iz + 1) % cells;
        var a = Mathf.Lerp(Mathf.Lerp(Lattice(ix, iy, iz, salt), Lattice(x1, iy, iz, salt), fx), Mathf.Lerp(Lattice(ix, y1, iz, salt), Lattice(x1, y1, iz, salt), fx), fy);
        var b = Mathf.Lerp(Mathf.Lerp(Lattice(ix, iy, z1, salt), Lattice(x1, iy, z1, salt), fx), Mathf.Lerp(Lattice(ix, y1, z1, salt), Lattice(x1, y1, z1, salt), fx), fy);
        return Mathf.Lerp(a, b, fz);
    }

    static float Lattice(int x, int y, int z, int salt)
    {
        unchecked
        {
            var h = (uint)(x * 73856093) ^ (uint)(y * 19349663) ^ (uint)(z * 83492791) ^ (uint)(salt * 668265263);
            h ^= h >> 13;
            h *= 0x5bd1e995u;
            h ^= h >> 15;
            return (h & 0xffffu) / 65535f;
        }
    }
}
