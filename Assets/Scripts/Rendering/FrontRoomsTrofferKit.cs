using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// The ceiling troffer (visual line, lamp options; Red 2026-10-31 picked L03 with the lens at 1.8): an air-handling 2'x4'
/// lay-in troffer, a matte black return channel along each long side, a 20 mm lit return wall and a prismatic lens over four
/// tubes. Kit: Resources/Props/Troffer (Troffer_L03.fbx, its lens and trim sheets; built by Tools/lookdev/troffer).
///
/// L11 (BuildSquare; Red 2026-12-19 10:54 PST in the lighting-zones chat, transcript 6f2f12a2: the new small square lamp's
/// model, made by changing the existing model's structure, at the long lamp's precision): L03's 2'x2' sibling, one 0.6 m
/// ceiling tile (SquareModule). The same kit from the same generator (build_lamps.py / gen_lamp_textures.py, option L11):
/// L03's T-bar, door frame, 20 mm lit return wall, dark return channel on the two X sides, hinges, latches and soil, on a
/// 600 x 600 module; under the prismatic lens two U-bent T12 lamps (legs 152 mm apart, sockets at the kit's +Z end, bends at
/// -Z: the generator's -Y / +Y, as the export turns them) and the ballast cover between them, painted with L03's dark bands at
/// L03's pixels per millimetre. Its own files
/// (Troffer_L11*; the shared trim sheet), the same parts, tiers and triangle counts (lens 10, housing 396 / 216 / 44, phone 66,
/// soil 8), the same hang (lens face 1 mm under the plane) and the same drive (LensPeak). Loaded only where a caller builds
/// one (BuildSquare, FrontRoomsLampKit.MapLamp.Square): a run that never builds one never loads its assets.
/// L11's depth lens (desktop; Red 2026-12-19 16:1x in the lamp_square chat: make the lens shader, the tubes must read in
/// depth): its desktop prefab's Lens renderer lists two materials, and the desktop lens takes both (LoadDesktop): slot 0 the
/// shared Troffer_L11_Lens.mat (FrontRooms/Surface, the phone tier's alone), slot 1 Troffer_L11_LensDepth.mat
/// (FrontRooms/TrofferLensDepth), which swaps the plate's flat light for the light of the fixture behind it at its real depths
/// (Tools/lookdev/troffer/build_square_full.py models the whole fixture), so the tube images slide against the frame as the
/// player walks. Still one renderer, one mesh: the property block reaches both slots, and every reader of sharedMaterial sees
/// slot 0 as before. SquareDepthLens false (tools, A/B films) builds the lens with slot 0 alone.
///
/// No ceiling hole: the fixture is lowered by Hang so the lens face sits 1 mm below the ceiling plane and the T-bar's outer
/// skirt is the outer wall (the render stage's no-hole route, as Red saw it). Under the fixture root, on the ceiling plane:
///   Lens     the ONE renderer the lamp logic drives (MapWorld.TickFixtures / RoomStream.ApplyFixtureVisual): lens, lit
///            return walls and tubes are all on it, masked by its emission map, so flicker, dim, dead and the warning
///            bursts reach all of it through the same property block as today. One mesh, no LOD (a LOD copy would never
///            get the lamp's level). Shadows off. No collider. (L11 on desktop: two material slots on it, see above.)
///   Housing  desktop only: the unlit exterior (T-bar, door frame, return channels, hinges, latches) on the shared trim
///            sheet; no glow, shadows off, no collider; LODGroup 396 / 216 / 44 tris, its levels set as it is built
///            (SetHousingLevels: LOD0 to 16 m at lodBias 1, LOD1 beyond, LOD2 and the cull never; the prefab's own
///            4 m / 12 m / 46 m showed the swap).
///   Soil     desktop only: the air-handling stain on the tile beside the lamp (URP Unlit multiply, never hung, culled
///            past 12 m at lodBias 1: at most 9/255 anywhere, so the cull is not seen). Transparent, so GlassRT never traces it.
/// Phones (PhoneTier: FrontRoomsHandheld.Active, or the lab's DebugForcePhoneTier; WebGL players always): the lens is the
/// one phone mesh (66 tris; the frame sits in emission-free swatches of the lens atlas), no housing, no soil: 0 extra draws.
/// The behaviour is the same on every platform; only the mesh differs.
///
/// Brightness: LensPeak (1.8) is the lens as seen, as a material colour is passed (gamma), in the start room, the title
/// corridor and the map alike. The stream's lens tops out at it (RoomStream: lerp(.02, LensPeak, level) x the profile
/// colour); the map drives LensDrive(zone lens) = the zone lens colour scaled so the shared Troffer_Lens (2.2, 2.1, 1.8)
/// reads LensPeak (Level 0's lens is that colour x MapWorld.Level0LensEmissionScale, 1 once the map contract lands).
/// The Relay's lens (FrontRoomsRelayLens.FullEmission, 0.80 / 0.76 / 0.65 as passed) is NOT changed: it was set on screen
/// (band peaks near white, gaps and face-shadow darker) and must stay under the troffers' p99; at 1.8 the troffer is 2.25x
/// the Relay as passed (it ties near 0.8), same tint, so the "cut strip of the same lens" kinship holds.
///
/// Names (GlassRT, tests, tools): the map's lens is "Lens", a direct child of "Fixture (x, y)" beside its "Light" (GlassRT
/// pairs them); the stream's keeps "fluorescent diffuser N" (CacheRoomLightVisuals parses it). Nothing here is named
/// "Light", nothing starts with "Key", "Lock ", "Door " or "fluorescent light", and no name holds floor, carpet, ceiling,
/// wall, seal or partition (RoomStream.RefreshRoomMaterials reassigns those).
/// ASCII only.
/// </summary>
public static class FrontRoomsTrofferKit
{
    /// <summary>The lens as seen (the band peak's drive, gamma as passed), everywhere. Red 2026-10-31.</summary>
    public const float LensPeak = 1.8f;
    /// <summary>Troffer_Lens.mat's authored peak, the reference LensDrive scales from when the asset cannot be read.</summary>
    public const float SharedLensPeak = 2.2f;
    /// <summary>
    /// Scene 4's pool grid only (SP1's floating lay-in ceiling, FrontRoomsStructuresSlide.BuildFloatingCeiling, NEW): its L03
    /// lenses at this share of the map's lens drive, so LensDrive x 0.4 = a band peak of 0.72 as passed against LensPeak 1.8.
    /// Their lights, tint, bands and lamp logic (modes, Scale, dead lamps) are unchanged; no other troffer moves. Red
    /// 2026-11-10 12:23 picked plan A for the scene-4 pool flashes (in the game visual line's chat): dim only these lenses.
    /// Why 0.4 (zone lamps line, research/zone_lamps/20_design.md section 3.5): LW0's check (flash_check.py, area rule, worst
    /// second, 76 deg/s) at SP1 s02 eye level read 6.0 with the lenses at 1.8 (structures_assets 60_build.md G2rd.3). The
    /// first step, 0.2, rendered darker than predicted (the lens at 10 % of its displayed light over the hidden state, as
    /// cream as the grid) and counted 4.0 in the G2-d films; on that film every share from 0 to 15 % counts 4.0, while 28-38 %
    /// counts 2.5 (the count is not monotonic in the lens level; 45-50 % is 3.5 again). 0.4 puts the lens at about 30-38 %:
    /// a lit lens, about 1.6 x the grid's displayed light. The court, s00, s01, s03 and s04 do not move with the lens. A tool
    /// may set PoolGridLensLevel after Play starts and before SP1 builds (the structure assets key rebuilds it); ResetStatics
    /// restores the default.
    /// </summary>
    public const float PoolGridLensDefault = .4f;
    public static float PoolGridLensLevel = PoolGridLensDefault;
    public const string LensName = "Lens", HousingName = "Housing", SoilName = "Soil";
    public const string ResourceRoot = "Props/Troffer/";
    public const string Model = "Models/Troffer_L03";
    public const string DesktopPrefab = "Prefabs/Troffer_L03", PhonePrefab = "Prefabs/Troffer_L03_Phone", SoilPrefab = "Prefabs/Troffer_L03_Soil";
    /// <summary>L11, L03's 2'x2' sibling (BuildSquare; the header).</summary>
    public const string SquareModel = "Models/Troffer_L11";
    public const string SquareDesktopPrefab = "Prefabs/Troffer_L11", SquarePhonePrefab = "Prefabs/Troffer_L11_Phone", SquareSoilPrefab = "Prefabs/Troffer_L11_Soil";
    /// <summary>
    /// The ceiling module L11 fills: one 0.6 m tile (FrontRoomsModuleUnits.Fine). Its kit is centred on the opening: centre it
    /// on a tile's centre (a cell's local 0.3 + 0.6 i on both axes) and its T-bar ring lies on the tile's joints. Its lens is
    /// 510 x 524 mm (L03's 510 x 1124), its T-bar ring 624 mm across the outer skirt (L03's 624 x 1224).
    /// </summary>
    public const float SquareModule = .6f;

    /// <summary>Tools: build the phone tier on desktop too.</summary>
    public static bool DebugForcePhoneTier;
    /// <summary>
    /// L11's depth lens on desktop (the header): true, its lens takes its desktop prefab's two materials; false (tools, A/B
    /// films), the one shared Surface material, as the phone has it. Read at each BuildSquare; ResetStatics sets it back to true.
    /// </summary>
    public static bool SquareDepthLens = true;
    public static bool PhoneTierOnHandheld = true;
    public static bool PhoneTier
    {
        get
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return true;
#else
            return DebugForcePhoneTier || (PhoneTierOnHandheld && FrontRoomsHandheld.Active);
#endif
        }
    }

    static readonly int EmissionColorId = Shader.PropertyToID("_EmissionColor");

    /// <summary>One troffer's assets (L03 for Build, L11 for BuildSquare), each loaded on its own first use as L03's always were.</summary>
    sealed class Kit
    {
        public readonly string model, desktopPrefab, phonePrefab, soilPrefab;
        public bool loaded, ok, desktopLoaded, desktopOk, warned;
        public Mesh lensMesh, phoneMesh;
        public Material lensMaterial;
        public Material[] desktopLensMaterials;
        public GameObject housingSource, soilSource;
        public float hang;

        public Kit(string model, string desktopPrefab, string phonePrefab, string soilPrefab)
        {
            this.model = model;
            this.desktopPrefab = desktopPrefab;
            this.phonePrefab = phonePrefab;
            this.soilPrefab = soilPrefab;
        }

        public void Reset()
        {
            loaded = ok = desktopLoaded = desktopOk = warned = false;
            lensMesh = phoneMesh = null;
            lensMaterial = null;
            desktopLensMaterials = null;
            housingSource = soilSource = null;
            hang = 0f;
        }
    }

    static readonly Kit l03 = new Kit(Model, DesktopPrefab, PhonePrefab, SoilPrefab);
    static readonly Kit l11 = new Kit(SquareModel, SquareDesktopPrefab, SquarePhonePrefab, SquareSoilPrefab);

    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        l03.Reset();
        l11.Reset();
        SquareDepthLens = true;
        PoolGridLensLevel = PoolGridLensDefault;
        live.Clear();
        pending.Clear();
        pendingFrom.Clear();
        spareLists.Clear();
        liveCount = 0;
        queryStamp = 0;
    }

    /// <summary>The kit's assets are in the build (Resources/Props/Troffer). False: callers build what they built before.</summary>
    public static bool Available => Load(l03);
    /// <summary>The lens material (FrontRooms/Surface, _EMISSION, the L03 lens atlas); null when the kit is missing.</summary>
    public static Material LensMaterial => Load(l03) ? l03.lensMaterial : null;
    /// <summary>How far the fixture is lowered below the ceiling plane: the lens face 1 mm under the tile (0.0215 m).</summary>
    public static float Hang => Load(l03) ? l03.hang : 0f;

    /// <summary>L11's assets are in the build (Resources/Props/Troffer, *_L11). Loads them (every tier's share) on the first call.</summary>
    public static bool SquareAvailable => Load(l11);
    /// <summary>L11's lens material (FrontRooms/Surface, _EMISSION, the L11 lens atlas); null when its kit is missing.</summary>
    public static Material SquareLensMaterial => Load(l11) ? l11.lensMaterial : null;
    /// <summary>L11's hang, as L03's: the lens face 1 mm under the tile (0.0215 m).</summary>
    public static float SquareHang => Load(l11) ? l11.hang : 0f;

    // Every tier: the lens material and its maps (through the phone prefab, which holds nothing else) and the model's meshes
    // (the FBX imports no material). The desktop prefab and the soil prefab, which pull in the trim sheet and the stain, are
    // loaded only by the first desktop Build, so a phone never holds their textures.
    static bool Load(Kit k)
    {
        if (k.loaded) return k.ok;
        k.loaded = true;
        var phone = Resources.Load<GameObject>(ResourceRoot + k.phonePrefab);
        var phoneLens = phone != null ? phone.transform.Find(LensName) : null;
        var phoneRenderer = phoneLens != null ? phoneLens.GetComponent<MeshRenderer>() : null;
        var phoneFilter = phoneLens != null ? phoneLens.GetComponent<MeshFilter>() : null;
        k.lensMaterial = phoneRenderer != null ? phoneRenderer.sharedMaterial : null;
        k.phoneMesh = phoneFilter != null ? phoneFilter.sharedMesh : null;
        foreach (var m in Resources.LoadAll<Mesh>(ResourceRoot + k.model))
            if (m != null && m.name == LensName) { k.lensMesh = m; break; }
        k.ok = k.lensMesh != null && k.phoneMesh != null && k.lensMaterial != null;
        // The render stage's no-hole hang: the deepest part of the lens (its face, kit +Y = up into the ceiling) 1 mm below
        // the ceiling plane, so it never z-fights the tile. The phone mesh hangs by the same amount.
        if (k.ok) k.hang = k.lensMesh.bounds.max.y + .001f;
        else Warn(k, k.phonePrefab + ", " + k.model);
        return k.ok;
    }

    static bool LoadDesktop(Kit k)
    {
        if (k.desktopLoaded) return k.desktopOk;
        k.desktopLoaded = true;
        var desktop = Resources.Load<GameObject>(ResourceRoot + k.desktopPrefab);
        var housing = desktop != null ? desktop.transform.Find(HousingName) : null;
        k.housingSource = housing != null ? housing.gameObject : null;
        var desktopLens = desktop != null ? desktop.transform.Find(LensName) : null;
        k.desktopLensMaterials = DesktopLensMaterials(k, desktopLens != null ? desktopLens.GetComponent<MeshRenderer>() : null);
        k.soilSource = Resources.Load<GameObject>(ResourceRoot + k.soilPrefab);
        k.desktopOk = k.housingSource != null && k.soilSource != null;
        if (!k.desktopOk) Warn(k, k.desktopPrefab + ", " + k.soilPrefab);
        return k.desktopOk;
    }

    // The desktop lens's materials when its prefab lists more than the shared lens material (L11's depth lens: slot 0 the shared
    // Surface material, then FrontRooms/TrofferLensDepth); null otherwise (L03's one material, or anything unexpected), and the
    // lens then keeps the one shared material.
    static Material[] DesktopLensMaterials(Kit k, MeshRenderer r)
    {
        if (r == null) return null;
        var mats = r.sharedMaterials;
        if (mats == null || mats.Length < 2 || mats[0] != k.lensMaterial) return null;
        for (var i = 1; i < mats.Length; i++)
            if (mats[i] == null) return null;
        return mats;
    }

    static void Warn(Kit k, string what)
    {
        if (k.warned) return;
        k.warned = true;
        Debug.LogWarning("[FrontRoomsTrofferKit] Resources/" + ResourceRoot + " is incomplete (" + what + "): the lamps keep the flat lens.");
    }

    /// <summary>The map's lamp: the kit centred on the fixture root, which sits on the ceiling plane (MapWorld.BuildFixture).
    /// Returns the lens renderer named "Lens", or null (nothing built) when the kit is missing.</summary>
    public static MeshRenderer Build(Transform fixtureRoot)
    {
        return Build(fixtureRoot, Vector3.zero, Quaternion.identity, LensName);
    }

    /// <summary>
    /// Builds the troffer under <paramref name="fixtureRoot"/>: the lens (returned, named <paramref name="lensName"/>), and on
    /// desktop the housing and the soil stain. <paramref name="ceilingCentre"/> is the opening's centre ON the ceiling plane,
    /// in the root's space; <paramref name="rotation"/> turns the kit about it (identity: the long side along the root's Z).
    /// The tier is PhoneTier at the call. Nothing is lit here: the caller drives the lens's _EmissionColor (property block)
    /// exactly as it drove its old lens. Returns null and builds nothing when the kit is missing.
    /// </summary>
    public static MeshRenderer Build(Transform fixtureRoot, Vector3 ceilingCentre, Quaternion rotation, string lensName)
    {
        return Build(l03, fixtureRoot, ceilingCentre, rotation, lensName);
    }

    /// <summary>L11, L03's 2'x2' sibling, centred on the fixture root on the ceiling plane: as Build(fixtureRoot) (the lens named
    /// "Lens"; null and nothing built when L11's kit is missing). Its centre goes on a tile's centre (SquareModule).</summary>
    public static MeshRenderer BuildSquare(Transform fixtureRoot)
    {
        return BuildSquare(fixtureRoot, Vector3.zero, Quaternion.identity, LensName);
    }

    /// <summary>
    /// L11 under <paramref name="fixtureRoot"/>, as Build: the lens (returned), and on desktop the housing and the soil, with the
    /// same tiers, hang, levels, lamp registration and lens drive. <paramref name="rotation"/> identity: the return channels on
    /// the root's +-X sides, the lamps' sockets toward +Z and their bends toward -Z (a quarter turn about Y swaps the sides).
    /// </summary>
    public static MeshRenderer BuildSquare(Transform fixtureRoot, Vector3 ceilingCentre, Quaternion rotation, string lensName)
    {
        return Build(l11, fixtureRoot, ceilingCentre, rotation, lensName);
    }

    static MeshRenderer Build(Kit k, Transform fixtureRoot, Vector3 ceilingCentre, Quaternion rotation, string lensName)
    {
        if (fixtureRoot == null || !Load(k)) return null;
        var phone = PhoneTier;
        if (!phone && !LoadDesktop(k)) return null;
        var hung = ceilingCentre + rotation * new Vector3(0f, -k.hang, 0f);

        var lensGo = new GameObject(string.IsNullOrEmpty(lensName) ? LensName : lensName);
        var lt = lensGo.transform;
        lt.SetParent(fixtureRoot, false);
        lt.localPosition = hung;
        lt.localRotation = rotation;
        lensGo.AddComponent<MeshFilter>().sharedMesh = phone ? k.phoneMesh : k.lensMesh;
        var lens = lensGo.AddComponent<MeshRenderer>();
        // desktop L11: the shared Surface material, then the depth lens (the header); everything else: the shared material alone
        if (!phone && k.desktopLensMaterials != null && (k != l11 || SquareDepthLens))
            lens.sharedMaterials = k.desktopLensMaterials;
        else
            lens.sharedMaterial = k.lensMaterial;
        lens.shadowCastingMode = ShadowCastingMode.Off;
        lens.receiveShadows = false;
        var plane = fixtureRoot.TransformPoint(ceilingCentre).y;
        // the Relay's body reads the lamps it presses under (40_ceiling_lamps.md); the phone mesh carries the frame
        if (phone) { RegisterLamp(lens, plane, LampShape.Troffer, null, fixtureRoot); return lens; }

        var housing = Object.Instantiate(k.housingSource, fixtureRoot, false);
        housing.name = HousingName;
        housing.transform.localPosition = hung;
        housing.transform.localRotation = rotation;
        housing.transform.localScale = Vector3.one;
        SetHousingLevels(housing.GetComponent<LODGroup>(), HousingLod0Metres);

        var soil = Object.Instantiate(k.soilSource, fixtureRoot, false);
        soil.name = SoilName;
        soil.transform.localPosition = ceilingCentre;
        soil.transform.localRotation = rotation;
        soil.transform.localScale = Vector3.one;
        RegisterLamp(lens, plane, LampShape.Troffer, housing.GetComponentsInChildren<Renderer>(true), fixtureRoot);
        return lens;
    }

    // ------------------------------------------------------------------ the housings' levels (LAMP-LOD, 2026-11-13)
    /// <summary>
    /// Red, 2026-11-13 00:31:47 (Documentation/TITLE_SEQUENCE.md, "No pop-in in the stream" and "The lamp housings' levels"):
    /// nothing a player already sees from afar may be swapped for a lower model as the camera comes near. A lamp's lens is one
    /// renderer with no level and is never culled; its housing kept the lamp kits' prefab levels (4 m and 12 m, culled at 46 m,
    /// at lodBias 1, the Editor's High; 8 / 24 / 92 m at desktop Ultra's 2). Measured in the map's own
    /// frames (two Level 0 halls and the Office, 1920 x 1080; a level differs where it moves 6 px and 1 % of the group's screen
    /// box by more than 16/255 against LOD0): the troffer's LOD1 differs up to 8 m and reads as LOD0 past 10 m (12 px at most, 2
    /// past 16 m); its LOD2 (no door walls, flat channels) changes the lens's lit edge up to 28 m and more (990 px at most, 84 at
    /// 24-28 m); its cull leaves the lens floating at every distance measured (to 30 m). The pendant's LOD1 reads as LOD0 past
    /// 14 m (18 px at most, none past 20 m), its LOD2 (canopies, cables) differs up to 20 m, its cull everywhere. So the
    /// troffer's and the pendant's housings keep LOD0 to HousingLod0Metres at lodBias 1 (32 m on Ultra) and LOD1 beyond, and
    /// never reach LOD2 or the cull; FrontRoomsLampKit's other families (not in the map's measured rooms) keep LOD0 at any
    /// distance. The soil stain keeps its prefab's level (culled past 12 m at lodBias 1): it moves no pixel by more than 9/255
    /// at any distance, so its cull is not seen.
    /// </summary>
    public const float HousingLod0Metres = 16f;
    /// <summary>A transition height no group reaches (a relative screen height of 1e-6: a 1.2 m housing at 780 km).</summary>
    public const float NeverHeight = 1e-6f;
    /// <summary>The game camera's vertical field of view (FrontRooms3DGame, 76 degrees), the one a level's metres are read with.</summary>
    public const float LevelFov = 76f;

    /// <summary>
    /// Sets a lamp housing's levels as it is built, before anything holds it (RoomStream.HoldDetail keeps these as the group's
    /// own and gives them back at its release): LOD0 down to the group's relative screen height at <paramref name="lod0Metres"/>
    /// with lodBias 1 and the game's field of view (float.PositiveInfinity: at any distance), LOD1 from there on, every lower
    /// level never reached and nothing culled. The group's renderers, fade mode and animation are kept; FrontRoomsLodFade's widths.
    /// </summary>
    public static void SetHousingLevels(LODGroup group, float lod0Metres)
    {
        if (group == null) return;
        var lods = group.GetLODs();
        var n = lods.Length;
        if (n == 0) return;
        for (var i = 0; i < n; i++) lods[i].screenRelativeTransitionHeight = (n - 1 - i) * NeverHeight;
        if (n > 1 && lod0Metres > 0f && !float.IsInfinity(lod0Metres))
            lods[0].screenRelativeTransitionHeight = Mathf.Max(group.size / (2f * lod0Metres * Mathf.Tan(LevelFov * .5f * Mathf.Deg2Rad)), n * NeverHeight);
        FrontRoomsLodFade.SetWidths(lods);
        group.SetLODs(lods);
    }

    // ------------------------------------------------------------------ the live lamps (research/hunter/production_b/40_ceiling_lamps.md)
    /// <summary>What a lamp is to a body pressed under the ceiling (FrontRoomsRelayBody): recessed (L03: its frame 24 mm under
    /// the plane, the lens up inside it), a surface wrap (its lens is its underside) or a pendant (its body 0.60 m down).</summary>
    public enum LampShape : byte { Troffer, Wrap, Pendant }

    /// <summary>
    /// A lamp a kit built, as the Relay's body reads it (read only; the lamp logic never sees this): its lens and the whole
    /// fixture as world XZ rectangles, the world height of the ceiling plane it hangs from and of its lowest point, its shape,
    /// and its Light (the map's "Light" beside the lens, or the one its builder handed over, SetLampLight: the Run! rig's strips; null
    /// where the builder has none, as in the stream rooms).
    /// </summary>
    public struct LiveLamp
    {
        public Rect lens, outer;
        public float ceiling, bottom;
        public LampShape shape;
        public Light light;
    }

    sealed class LiveEntry
    {
        public Renderer lens;
        public Transform root;
        public Renderer[] parts;
        public Vector3 at;
        public float plane;
        public LiveLamp lamp;
        public bool lightSought, retired;
        /// <summary>The builder handed the Light over (SetLampLight): it is not sought by name, and a moved lamp keeps it.</summary>
        public bool lightGiven;
        public int stamp;
    }

    /// <summary>The live lamps' hash cell (the map's 3 m cell).</summary>
    public const float LiveCell = 3f;
    static readonly System.Collections.Generic.Dictionary<long, System.Collections.Generic.List<LiveEntry>> live =
        new System.Collections.Generic.Dictionary<long, System.Collections.Generic.List<LiveEntry>>();
    static int liveCount, queryStamp;
    // the lamps a query found moved, with the outer rectangle each was listed under (re-hashed after the walk), and the cell lists
    // a moved lamp's old cells gave up (used again before a new one is made)
    static readonly System.Collections.Generic.List<LiveEntry> pending = new System.Collections.Generic.List<LiveEntry>(32);
    static readonly System.Collections.Generic.List<Rect> pendingFrom = new System.Collections.Generic.List<Rect>(32);
    static readonly System.Collections.Generic.Stack<System.Collections.Generic.List<LiveEntry>> spareLists = new System.Collections.Generic.Stack<System.Collections.Generic.List<LiveEntry>>(64);

    /// <summary>Lamps registered and not yet seen gone (tools, tests).</summary>
    public static int LiveCount => liveCount;

    static long CellKey(int x, int z) => ((long)x << 32) ^ (uint)z;

    /// <summary>
    /// Registers a lamp a kit built (every tier): its lens renderer, the ceiling plane it hangs from (world y), its shape and the
    /// renderers that hang (the lens counts; never a glow, a stain or a light). Kits call it from Build; a lamp leaves when the
    /// hash meets it destroyed (in a query, or where a lamp is added); SubsystemRegistration clears it all.
    /// </summary>
    public static void RegisterLamp(Renderer lens, float plane, LampShape shape, Renderer[] parts, Transform fixtureRoot)
    {
        if (lens == null) return;
        var e = new LiveEntry { lens = lens, root = fixtureRoot, parts = parts, plane = plane - lens.transform.position.y };
        e.lamp.shape = shape;
        Measure(e);
        Insert(e);
        liveCount++;
    }

    /// <summary>
    /// The Light of a lamp whose builder does not name it "Light" beside the lens (the game visual line's Run! rig, card 3, 2026-11-04: its strip
    /// Light keeps the name the sound line reads, "run b wrap light k"), handed over after the kit registered the lens: the body's contact
    /// reads it as it reads the map's Light (white armed, red under the alarm's A and B, nothing while it is dark). Every other lamp is
    /// found by name as before. True when the lamp was registered.
    /// </summary>
    public static bool SetLampLight(Renderer lens, Light light)
    {
        if (lens == null) return false;
        var found = false;
        foreach (var list in live.Values)
            for (var i = 0; i < list.Count; i++)
            {
                var e = list[i];
                if (e.lens != lens || e.retired) continue;
                e.lamp.light = light;
                e.lightSought = true;
                e.lightGiven = true;
                found = true;
            }
        return found;
    }

    static void Insert(LiveEntry e)
    {
        int x0 = Mathf.FloorToInt(e.lamp.outer.xMin / LiveCell), x1 = Mathf.FloorToInt(e.lamp.outer.xMax / LiveCell);
        int z0 = Mathf.FloorToInt(e.lamp.outer.yMin / LiveCell), z1 = Mathf.FloorToInt(e.lamp.outer.yMax / LiveCell);
        for (var x = x0; x <= x1; x++)
        for (var z = z0; z <= z1; z++)
        {
            var key = CellKey(x, z);
            if (!live.TryGetValue(key, out var list))
            {
                list = spareLists.Count > 0 ? spareLists.Pop() : new System.Collections.Generic.List<LiveEntry>(2);
                live[key] = list;
            }
            Purge(list);
            list.Add(e);
        }
    }

    // A moved lamp out of the lists of the cells its old outer rectangle covered (Insert listed it in each of them); a list it leaves
    // empty leaves the hash and is kept for the next cell that needs one.
    static void Unlist(LiveEntry e, Rect was)
    {
        int x0 = Mathf.FloorToInt(was.xMin / LiveCell), x1 = Mathf.FloorToInt(was.xMax / LiveCell);
        int z0 = Mathf.FloorToInt(was.yMin / LiveCell), z1 = Mathf.FloorToInt(was.yMax / LiveCell);
        for (var x = x0; x <= x1; x++)
        for (var z = z0; z <= z1; z++)
        {
            var key = CellKey(x, z);
            if (!live.TryGetValue(key, out var list)) continue;
            // by reference, as List.Remove finds it (no equality comparer made for the first one)
            for (var i = 0; i < list.Count; i++)
            {
                if (!ReferenceEquals(list[i], e)) continue;
                list.RemoveAt(i);
                break;
            }
            if (list.Count > 0) continue;
            live.Remove(key);
            spareLists.Push(list);
        }
    }

    static void Purge(System.Collections.Generic.List<LiveEntry> list)
    {
        for (var i = list.Count - 1; i >= 0; i--)
        {
            var e = list[i];
            if (e.retired) { list.RemoveAt(i); continue; }
            if (e.lens != null) continue;
            if (e.stamp != -1) { e.stamp = -1; liveCount--; }
            list.RemoveAt(i);
        }
    }

    // The lens rectangle is the lens mesh's footprint, the outer one and the bottom every hanging part's, all in world space (any
    // turn); the plane is kept as an offset from the lens, so a moved lamp keeps it.
    static void Measure(LiveEntry e)
    {
        var t = e.lens.transform;
        e.at = t.position;
        e.lamp.ceiling = t.position.y + e.plane;
        float bottom;
        e.lamp.lens = Footprint(e.lens, out bottom);
        var outer = e.lamp.lens;
        var low = bottom;
        if (e.parts != null)
            for (var i = 0; i < e.parts.Length; i++)
            {
                var p = e.parts[i];
                if (p == null || p == e.lens) continue;
                float b;
                var r = Footprint(p, out b);
                if (r.width <= 0f) continue;
                outer = Rect.MinMaxRect(Mathf.Min(outer.xMin, r.xMin), Mathf.Min(outer.yMin, r.yMin), Mathf.Max(outer.xMax, r.xMax), Mathf.Max(outer.yMax, r.yMax));
                low = Mathf.Min(low, b);
            }
        e.lamp.outer = outer;
        e.lamp.bottom = low;
    }

    static Rect Footprint(Renderer r, out float bottom)
    {
        bottom = float.MaxValue;
        var mf = r.GetComponent<MeshFilter>();
        var m = mf != null ? mf.sharedMesh : null;
        if (m == null) { bottom = r.transform.position.y; return Rect.MinMaxRect(r.transform.position.x, r.transform.position.z, r.transform.position.x, r.transform.position.z); }
        var b = m.bounds;
        var t = r.transform;
        float x0 = float.MaxValue, x1 = float.MinValue, z0 = float.MaxValue, z1 = float.MinValue;
        for (var i = 0; i < 8; i++)
        {
            var p = t.TransformPoint(new Vector3((i & 1) == 0 ? b.min.x : b.max.x, (i & 2) == 0 ? b.min.y : b.max.y, (i & 4) == 0 ? b.min.z : b.max.z));
            x0 = Mathf.Min(x0, p.x); x1 = Mathf.Max(x1, p.x);
            z0 = Mathf.Min(z0, p.z); z1 = Mathf.Max(z1, p.z);
            bottom = Mathf.Min(bottom, p.y);
        }
        return Rect.MinMaxRect(x0, z0, x1, z1);
    }

    /// <summary>
    /// The live lamps whose fixture comes within <paramref name="radius"/> of <paramref name="world"/> (XZ), written into
    /// <paramref name="into"/>; returns how many. No allocation, but where a moved lamp lands in a hash cell no lamp holds: that
    /// cell's list (one a moved lamp's old cell gave up is used again first). A lamp its builder switched off (inactive) is skipped, a
    /// destroyed one leaves the hash, a moved one is measured again and re-hashed where it is.
    /// The shed look's settle step (12-11, capture run 5: 88 bytes a lamp a call, in the plans' slices): the distance test's two
    /// three-argument Mathf.Max calls bound to Max(params float[]), a new float[3] each, and are written out (the same result, bit
    /// for bit, NaN included); a moved lamp keeps its entry (no new one, nor a new pending list) and leaves its old cells' lists for
    /// the end of its new cells' lists, as the fresh entry that took its place did: every query returns the same lamps in the same
    /// order as before.
    /// </summary>
    public static int LampsNear(Vector3 world, float radius, LiveLamp[] into)
    {
        if (into == null || into.Length == 0 || liveCount <= 0) return 0;
        queryStamp = queryStamp == int.MaxValue ? 1 : queryStamp + 1;
        var n = 0;
        int x0 = Mathf.FloorToInt((world.x - radius) / LiveCell), x1 = Mathf.FloorToInt((world.x + radius) / LiveCell);
        int z0 = Mathf.FloorToInt((world.z - radius) / LiveCell), z1 = Mathf.FloorToInt((world.z + radius) / LiveCell);
        for (var x = x0; x <= x1; x++)
        for (var z = z0; z <= z1; z++)
        {
            if (!live.TryGetValue(CellKey(x, z), out var list)) continue;
            Purge(list);
            for (var i = 0; i < list.Count; i++)
            {
                var e = list[i];
                if (e.stamp == queryStamp || e.retired) continue;
                e.stamp = queryStamp;
                if (!e.lens.gameObject.activeInHierarchy) continue;
                if ((e.lens.transform.position - e.at).sqrMagnitude > 1e-4f)
                {
                    // moved (a chunk rebuilt or shifted, the map root's move): measured again where it is now, its Light sought
                    // again unless its builder handed it over, and re-hashed after the walk (the lists are being read)
                    pendingFrom.Add(e.lamp.outer);
                    if (!e.lightGiven)
                    {
                        e.lightSought = false;
                        e.lamp.light = null;
                    }
                    Measure(e);
                    pending.Add(e);
                }
                // max(a, 0, b) as Mathf.Max(params) takes it (the first, then each later one only if greater): no array
                var dx = e.lamp.outer.xMin - world.x;
                if (0f > dx) dx = 0f;
                var dxFar = world.x - e.lamp.outer.xMax;
                if (dxFar > dx) dx = dxFar;
                var dz = e.lamp.outer.yMin - world.z;
                if (0f > dz) dz = 0f;
                var dzFar = world.z - e.lamp.outer.yMax;
                if (dzFar > dz) dz = dzFar;
                if (dx * dx + dz * dz > radius * radius) continue;
                if (!e.lightSought)
                {
                    e.lightSought = true;
                    var lt = e.root != null ? e.root.Find("Light") : null;
                    e.lamp.light = lt != null ? lt.GetComponent<Light>() : null;
                }
                into[n++] = e.lamp;
                if (n >= into.Length) { FlushPending(); return n; }
            }
        }
        FlushPending();
        return n;
    }

    // The moved lamps re-hashed: each leaves the lists it was in and joins its new cells' lists at their end (Insert purges them first).
    static void FlushPending()
    {
        for (var i = 0; i < pending.Count; i++)
        {
            Unlist(pending[i], pendingFrom[i]);
            Insert(pending[i]);
        }
        pending.Clear();
        pendingFrom.Clear();
    }

    /// <summary>True for a renderer that carries the kit's lens or phone mesh (a lens this kit built). Unchanged by L11: L03's only,
    /// so its readers keep today's answer (the stream's diffusers, LampLens.ShareOf, FrontRoomsAir's troffer-only dust shafts). An
    /// L11 lens answers IsSquareLens only, and has no dust shaft for now: the shafts are built at L03's fixed lens half sizes
    /// (FrontRoomsDustShaft.TrofferLensHalfX / Z, 0.27 x 0.56 m), which would overhang L11's 0.510 x 0.524 m lens by about 0.3 m
    /// at each end, until FrontRoomsDustShaft is built at each lens's own size (FrontRoomsAir's info.rect already holds it).</summary>
    public static bool IsKitLens(Renderer r)
    {
        if (r == null || !Load(l03)) return false;
        var mf = r.GetComponent<MeshFilter>();
        if (mf == null) return false;
        var m = mf.sharedMesh;
        return m != null && (m == l03.lensMesh || m == l03.phoneMesh);
    }

    /// <summary>True for a renderer that carries L11's lens or phone mesh (a lens BuildSquare built). Loads nothing.</summary>
    public static bool IsSquareLens(Renderer r)
    {
        var mf = r != null ? r.GetComponent<MeshFilter>() : null;
        return mf != null && IsSquareMesh(mf.sharedMesh);
    }

    static bool IsSquareMesh(Mesh m)
    {
        return m != null && l11.loaded && l11.ok && (m == l11.lensMesh || m == l11.phoneMesh);
    }

    /// <summary>
    /// The map's lens drive for a zone lens material (Fixture.emission): its _EmissionColor scaled by LensPeak over the shared
    /// Troffer_Lens's peak, so the shared lens's colour reads exactly LensPeak and every zone keeps its own tint and its
    /// authored ratio to it (Level 0: x Level0LensEmissionScale; the Office's cool lens: 2.21 / 2.2, 1.81).
    /// </summary>
    public static Color LensDrive(Material zoneLens)
    {
        var shared = FrontRoomsSurfaces.TrofferLens;
        var reference = shared != null && shared.HasProperty(EmissionColorId) ? shared.GetColor(EmissionColorId).maxColorComponent : SharedLensPeak;
        if (reference <= 1e-4f) reference = SharedLensPeak;
        Color c;
        if (zoneLens != null && zoneLens.HasProperty(EmissionColorId)) c = zoneLens.GetColor(EmissionColorId);
        else if (shared != null && shared.HasProperty(EmissionColorId)) c = shared.GetColor(EmissionColorId);
        else c = new Color(2.2f, 2.1f, 1.8f, 1f);
        var k = LensPeak / reference;
        return new Color(c.r * k, c.g * k, c.b * k, 1f);
    }
}
