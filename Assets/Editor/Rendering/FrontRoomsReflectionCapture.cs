using System;
using System.Collections;
using System.Collections.Generic;
using System.Globalization;
using System.IO;
using System.Reflection;
using System.Security.Cryptography;
using System.Text;
using FrontRooms.Map;
using UnityEditor;
using UnityEditor.SceneManagement;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// G6: one HDR reflection cube per zone type, captured in the real map.
///
/// Builds the shipped level profile's map in a throwaway scene (the same edit-mode
/// build the map's own captures use, FrontRoomsMapWorld.BuildForCapture), picks one
/// representative cell per zone type, lights the lamps exactly as the game does with
/// the player standing there (the map's own fixture tick: temperaments, the 16 m
/// light radius, the nearest-lamps shadow pick), and bakes a 256 px HDR cube at eye height with
/// a Custom ReflectionProbe that also renders dynamic objects (Lightmapping.BakeReflectionProbe;
/// URP renders the faces, Unity writes an EXR and convolves its mips for roughness).
///   Refl_Level0   a lit Level 0 room (standard ceiling, steady lamp, lit neighbours): Q2's L11 pairs (A111; L03 before)
///   Refl_Office   a lit Office room of standard height: the pendants it hangs since O-C (zone lamps, 2026-10-31)
///   Refl_Tall     a lit tall hall: L03 troffers
///   Refl_DeadLamp a Level 0 cell whose own lamp is dead, with lit lamps around it: Q2's L11 pairs (L03 before)
/// The pool family's three (Refl_Pool, Refl_PoolDead, Refl_PoolLevel) come from the pool family's own rooms and tool and
/// are never touched here (not baked, importers left alone).
///
/// The capture holds the room as a player standing at the pick sees it on desktop, iPhone and iPad (WR-2, 2026-12-05):
///  - the chunk window round the pick is built as the game builds it round a player there (PrebuildWindow), so a pick near
///    the edge of the spawn window shows rooms, not the clear colour;
///  - its lamps come on fresh (one dark tick, no lamp time passing), so every lamp's shadow share is the settled one at once;
///  - the map's wall rows and room tone are on (WallRowsRebuildForTools after the lamps are lit: walls stop lamp light, each
///    cell's ambient follows its lamps), as in play on those three; WebGL players run neither and share these cubes;
///  - no directional fill (the capture scene has no light of its own; in play the map holds the scene's fill off), no air
///    (FrontRoomsAir draws for game cameras only), no post (URP renders none into a probe);
///  - the lenses lit, as the game drives them: the light plan keeps lamps in the capture until LW7's rectangle light lands
///    (research/light_design/10_research.md, LW4).
/// Afterwards the wall rows and room tone switches are written back to 0, so nothing rendered after the tool sees the
/// capture map's rows (edit mode never calls the map's OnDestroy).
///
/// Output: Assets/Resources/Rendering/Reflections/Refl_*.exr, capture_manifest.txt (what the
/// cubes were captured from: per cube its cell, the lamps and lenses lit round it and the light state) and a pick log in
/// Verification/glass. Reflections inside the capture are off (first bounce only); the RT glass input is forced off; every
/// built window pane is drawn as the game will draw it (Glass_Window, 6 mm, no shadow) instead of the map's placeholder
/// TransparentGlass. Nothing is saved to any scene.
/// RECAPTURE after: any change WarnIfStale reports (FrontRoomsSurface.shader, the ambient, the fog, the level profile, the
/// wallpaper print, the room tone constants, the wall rows / room tone switches); a lens drive change (LW3); the Office
/// pendant's light (S8, research/light_design/20_light_leaks.md); the map switching lamp families.
/// WarnIfStale() (called by FrontRoomsGlassSetup) compares the manifest with the project; since A111 (Q2, the square lamps) it
/// also sees the lamps: the family each capture zone hangs (FrontRoomsLampKit.ForCell: a family switch) and each of those
/// families' lens materials with everything they load (maps, shaders) and the troffer's LensPeak (a lens change, or the
/// troffer drive's peak; a zone lens tint is not covered). A zone this run could not pick or bake is written NOT CAPTURED, so
/// the check keeps flagging its old cube. Q2 (A111): a Square cell keeps no ambient Dead (the map reads it Dim), so when no
/// Level 0 cell has a dead lamp the DeadLamp cube's cell is a lit one whose own lamp is put out for its bake (SetLampMode Dead,
/// its mode given back after).
/// Menu: FrontRooms > Rendering > Capture zone reflection cubemaps
/// Batch: -executeMethod FrontRoomsReflectionCapture.RunBatch
/// ASCII only.
/// </summary>
public static class FrontRoomsReflectionCapture
{
    public const string OutDir = "Assets/Resources/Rendering/Reflections";
    public const string ManifestPath = OutDir + "/capture_manifest.txt";
    const float PaneThickness = .006f;
    public const int Resolution = 256;
    public const int WebResolution = 128;
    /// <summary>The map's light radius (the level profile's lightRadius): lamps past it are dark.</summary>
    const float LampReach = 16f;
    const string LightingKey = "lighting", LampFamiliesKey = "lamp families";
    const BindingFlags Private = BindingFlags.Instance | BindingFlags.NonPublic;
    const BindingFlags Public = BindingFlags.Instance | BindingFlags.Public;
    static readonly CultureInfo Inv = CultureInfo.InvariantCulture;

    public struct Lamp { public Light light; public int mode; public Renderer panel; public Renderer glow; }

    /// <summary>The built map, its lamps by cell and the chunks that have geometry.</summary>
    public sealed class MapCapture
    {
        public FrontRoomsMapWorld world;
        public readonly Dictionary<GridCoord, Lamp> lamps = new Dictionary<GridCoord, Lamp>();
        public readonly HashSet<GridCoord> builtChunks = new HashSet<GridCoord>();
        public bool IsBuilt(GridCoord cell) => builtChunks.Contains(MapGrid.ChunkOf(cell));
    }

    public struct Pick
    {
        public FrontRoomsLook.ReflectionZone zone;
        public GridCoord cell;
        public Vector3 point;
        public string note;
        public bool found;
        /// <summary>DeadLamp under Q2: the cell's own lit lamp is put out for the bake (modeWas: its mode, given back after).</summary>
        public bool forceDead;
        public int modeWas;
    }

    [MenuItem("FrontRooms/Rendering/Capture zone reflection cubemaps")]
    public static void Capture() => Run();

    public static void RunBatch() => Run();

    /// <summary>Re-apply the importer settings to the existing cubes without re-capturing.</summary>
    public static void RunImportersBatch()
    {
        var log = new StringBuilder();
        foreach (var name in FrontRoomsZoneReflection.CubeNames) ConfigureImporter(OutDir + "/" + name + ".exr", log);
        Debug.Log("[ReflectionCapture] importers\n" + log);
    }

    static void Run()
    {
        Directory.CreateDirectory(OutDir);
        var log = new StringBuilder();
        var previous = EditorSceneManager.GetActiveScene();
        var scene = EditorSceneManager.NewScene(NewSceneSetup.EmptyScene, Application.isBatchMode ? NewSceneMode.Single : NewSceneMode.Additive);
        EditorSceneManager.SetActiveScene(scene);
        var rowsToolsWas = FrontRoomsMapWorld.WallRowsForTools;
        var toneToolsWas = FrontRoomsMapWorld.RoomToneForTools;
        FrontRoomsMapWorld world = null;
        paneCopy = null;
        panesSwapped = 0;
        try
        {
            var map = BuildMap();
            world = map.world;
            log.AppendLine("seed " + world.Profile.generation.seed + ", built chunks " + world.BuiltChunkCount + ", lamps " + map.lamps.Count);
            var panes = SwapPanes(world, log);
            // First bounce only: no default sky cube inside the capture, no RT glass input.
            RenderSettings.defaultReflectionMode = DefaultReflectionMode.Custom;
            RenderSettings.customReflectionTexture = null;
            RenderSettings.reflectionIntensity = 0f;
            rtWeightWas = Shader.GetGlobalFloat(RTWeightId);
            Shader.SetGlobalFloat(RTWeightId, 0f);
            Shader.SetGlobalFloat(NominalId, 0f);
            // Every pick first, on the spawn window as built (a later window round one pick never moves another's choice).
            var picks = new List<Pick>();
            var notCaptured = new List<string>();
            foreach (FrontRoomsLook.ReflectionZone zone in Enum.GetValues(typeof(FrontRoomsLook.ReflectionZone)))
            {
                // the pool family's cubes come from its own rooms (the pool look tool), never from a Level 0 cell
                if (zone >= FrontRoomsLook.ReflectionZone.Pool)
                {
                    log.AppendLine(zone + ": kept (baked from the pool family's rooms, not from the map)");
                    continue;
                }
                var pick = PickCell(map, zone, false);
                if (!pick.found && zone == FrontRoomsLook.ReflectionZone.DeadLamp)
                {
                    // Q2 (A111): no Level 0 cell keeps an ambient Dead (a Square cell reads it Dim): a lit cell, its lamp put out
                    pick = PickCell(map, zone, true);
                    if (pick.found) log.AppendLine(zone + ": no dead lamp in Level 0 (Q2 reads it Dim); its own lamp is put out for the bake");
                }
                log.AppendLine(zone + ": " + (pick.found ? "cell " + pick.cell + " at " + pick.point.ToString("F2") + " - " + pick.note : "NO CELL FOUND"));
                if (pick.found) picks.Add(pick);
                else notCaptured.Add(zone.ToString());
            }
            var bakes = new List<string>();
            var baked = new List<string>();
            var states = new List<string>();
            foreach (var pick in picks)
            {
                var extra = BuildWindowAround(map, pick.cell);
                if (extra > 0) panes = SwapPanes(world, log);
                if (pick.forceDead) world.SetLampMode(pick.cell, ModuleLamp.Dead);
                LightLampsFor(world, pick.point);
                var state = LightAsInPlay(world);
                states.Add(state.text);
                var path = OutDir + "/" + FrontRoomsZoneReflection.CubeNames[(int)pick.zone] + ".exr";
                var ok = Bake(pick.point, world.SightDistance, path);
                log.AppendLine("  " + pick.zone + " bake " + (ok ? "ok " : "FAILED ") + path + LampSummary(map.lamps, pick.point)
                    + "; chunks built round the pick " + extra + "; " + state.detail);
                bakes.Add("bake." + pick.zone + " = " + (ok ? "" : "FAILED; ") + OwnLamp(map, pick.cell) + (pick.forceDead ? " (put out for the bake, mode " + pick.modeWas + " before)" : "")
                    + "; " + state.detail + "; chunks built round the pick " + extra);
                bakes.Add("lens." + pick.zone + " = " + LensNote(map, pick.point));
                if (pick.forceDead) world.SetLampMode(pick.cell, (ModuleLamp)(pick.modeWas + 1));
                if (ok) baked.Add(FrontRoomsZoneReflection.CubeNames[(int)pick.zone]);
                else notCaptured.Add(pick.zone.ToString());
            }
            WriteManifest(world, picks, bakes, panes, Common(states), notCaptured, log);
            AssetDatabase.Refresh();
            foreach (var name in baked) ConfigureImporter(OutDir + "/" + name + ".exr", log);
            Shader.SetGlobalFloat(RTWeightId, rtWeightWas);
        }
        catch (Exception e)
        {
            log.AppendLine("ERROR " + e);
            Debug.LogException(e);
        }
        finally
        {
            RowsOff(world, rowsToolsWas, toneToolsWas, log);
            if (paneCopy != null) UnityEngine.Object.DestroyImmediate(paneCopy);
            paneCopy = null;
            var report = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Verification", "glass");
            Directory.CreateDirectory(report);
            File.WriteAllText(Path.Combine(report, "reflection_capture.txt"), log.ToString());
            Debug.Log("[ReflectionCapture]\n" + log);
            if (!Application.isBatchMode)
            {
                EditorSceneManager.CloseScene(scene, true);
                if (previous.IsValid()) EditorSceneManager.SetActiveScene(previous);
            }
        }
    }

    static readonly int RTWeightId = Shader.PropertyToID("_FR_GlassRTWeight");
    static readonly int NominalId = Shader.PropertyToID("_FR_ZoneReflNominal");
    static readonly int RowsOnId = Shader.PropertyToID("_FR_WallRowsOn");
    static readonly int ToneOnId = Shader.PropertyToID("_FR_RoomToneOn");
    static float rtWeightWas;
    static Material paneCopy;
    static int panesSwapped;

    /// <summary>
    /// Draw every built window pane as the game will (map contract): Glass_Window, 6 mm, no shadow.
    /// A temporary copy without the reflection floor (the capture has no environment to reflect).
    /// Panes already drawn so are left as they are (a window built round a later pick adds its own).
    /// Returns "material name, count" for the manifest.
    /// </summary>
    static string SwapPanes(FrontRoomsMapWorld world, StringBuilder log)
    {
        var src = AssetDatabase.LoadAssetAtPath<Material>(FrontRoomsGlassSetup.SurfaceDir + "/Glass_Window.mat");
        var built = typeof(FrontRoomsMapWorld).GetField("built", Private)?.GetValue(world) as IDictionary;
        if (src == null || built == null) { log.AppendLine("panes: NOT swapped (" + (src == null ? "Glass_Window missing" : "map.built not found") + ")"); return "map default (not swapped)"; }
        if (paneCopy == null)
        {
            paneCopy = new Material(src) { name = "Glass_Window (capture copy)", hideFlags = HideFlags.DontSave };
            paneCopy.SetFloat("_ReflectionMin", 0f);
        }
        var n = 0;
        foreach (DictionaryEntry e in built)
        {
            var windows = e.Value.GetType().GetField("windows", Public)?.GetValue(e.Value) as IEnumerable;
            if (windows == null) continue;
            foreach (var w in windows)
            {
                var pane = w.GetType().GetField("pane", Public)?.GetValue(w) as GameObject;
                var r = pane != null ? pane.GetComponent<Renderer>() : null;
                if (r == null || r.sharedMaterial == paneCopy) continue;
                r.sharedMaterial = paneCopy;
                r.shadowCastingMode = ShadowCastingMode.Off;
                var sc = pane.transform.localScale;
                var a = new Vector3(Mathf.Abs(sc.x), Mathf.Abs(sc.y), Mathf.Abs(sc.z));
                var thin = a.x <= a.y && a.x <= a.z ? 0 : (a.y <= a.z ? 1 : 2);
                sc[thin] = Mathf.Sign(sc[thin]) * PaneThickness;
                pane.transform.localScale = sc;
                n++;
            }
        }
        panesSwapped += n;
        log.AppendLine("panes: " + n + " built panes drawn with Glass_Window (6 mm, shadows off), " + panesSwapped + " in all");
        return "Glass_Window x" + panesSwapped;
    }

    // ---------------- the light as in play ----------------
    struct LightState { public string text, detail; }

    static string RowsToneText(bool rows, bool tone) => "wall rows " + (rows ? "on" : "off") + ", room tone " + (tone ? "on" : "off");

    /// <summary>
    /// The map's wall rows and room tone for the lamps as lit now (the game's switches: on in the editor, as on desktop, iPhone
    /// and iPad, unless a tool set WallRowsForTools / RoomToneForTools), read back from the globals the shader uses.
    /// </summary>
    static LightState LightAsInPlay(FrontRoomsMapWorld world)
    {
        var ms = world.WallRowsRebuildForTools();
        var rows = Shader.GetGlobalFloat(RowsOnId) > .5f;
        var tone = Shader.GetGlobalFloat(ToneOnId) > .5f;
        var s = new LightState { text = RowsToneText(rows, tone) };
        s.detail = s.text + (ms < 0f ? " (the map is not begun: no rows were made)" : " (" + world.WallRowCount + " lamp rows, " + ms.ToString("0.0", Inv) + " ms)");
        return s;
    }

    static string Common(List<string> states)
    {
        if (states.Count == 0) return "none baked";
        for (var i = 1; i < states.Count; i++) if (states[i] != states[0]) return "mixed: " + string.Join(" | ", states.ToArray());
        return states[0];
    }

    /// <summary>
    /// The map's own release of its rows, which edit mode never runs (no OnDisable / OnDestroy there): the rows' job memory
    /// freed, both switches 0 and the cell table cleared, so nothing rendered after the tool sees the capture map's rows; then
    /// its meshes and materials (FrontRoomsMapWorld.Release, the edit-mode contract). Without the release method (map code
    /// changed) the switches still go to 0 through the tools' path. The tools' values end as the caller left them.
    /// </summary>
    static void RowsOff(FrontRoomsMapWorld world, int rowsWas, int toneWas, StringBuilder log)
    {
        if (world == null) return;
        try
        {
            var release = typeof(FrontRoomsMapWorld).GetMethod("WallRowsRelease", Private);
            if (release != null) release.Invoke(world, null);
            else
            {
                FrontRoomsMapWorld.WallRowsForTools = 0;
                FrontRoomsMapWorld.RoomToneForTools = 0;
                world.WallRowsRebuildForTools();
                log.AppendLine("wall rows off through the tools' path (FrontRoomsMapWorld.WallRowsRelease not found)");
            }
        }
        catch (Exception e) { log.AppendLine("wall rows off: " + e.Message); }
        finally
        {
            FrontRoomsMapWorld.WallRowsForTools = rowsWas;
            FrontRoomsMapWorld.RoomToneForTools = toneWas;
        }
        log.AppendLine("after the bakes: _FR_WallRowsOn " + Shader.GetGlobalFloat(RowsOnId).ToString("0", Inv) + ", _FR_RoomToneOn " + Shader.GetGlobalFloat(ToneOnId).ToString("0", Inv));
        try { world.Release(); }
        catch (Exception e) { log.AppendLine("map release: " + e.Message); }
    }

    // ---------------- manifest: what the cubes hold ----------------
    static string Md5(string assetPath)
    {
        var full = Path.Combine(Directory.GetParent(Application.dataPath).FullName, assetPath);
        if (!File.Exists(full)) return "missing";
        using (var md5 = MD5.Create()) return BitConverter.ToString(md5.ComputeHash(File.ReadAllBytes(full))).Replace("-", "").ToLowerInvariant().Substring(0, 12);
    }

    static string F(float v) => v.ToString("0.###", Inv);

    static string C(Color c) => F(c.r) + "/" + F(c.g) + "/" + F(c.b);

    static string RoomToneText()
    {
        var t0 = FrontRoomsMapWorld.RoomToneTint0;
        var t1 = FrontRoomsMapWorld.RoomToneTint1;
        return "floor " + F(FrontRoomsMapWorld.RoomToneFloor) + "; Level 0 x " + F(t0.x) + "/" + F(t0.y) + "/" + F(t0.z) + "; Office x " + F(t1.x) + "/" + F(t1.y) + "/" + F(t1.z);
    }

    /// <summary>The inputs a recapture depends on, as key = value lines (the same keys WarnIfStale checks).
    /// "lighting" is the game's choice now; the manifest stores the state the bakes actually ran with.</summary>
    public static Dictionary<string, string> CurrentInputs()
    {
        return new Dictionary<string, string>
        {
            { "ambient", C(FrontRoomsLook.AmbientSky) + " " + C(FrontRoomsLook.AmbientEquator) + " " + C(FrontRoomsLook.AmbientGround) },
            { "fog", C(FrontRoomsLook.FogColor) + " " + FrontRoomsLook.FogDensity.ToString(Inv) },
            { "FrontRoomsSurface.shader", Md5("Assets/Resources/Rendering/FrontRoomsSurface.shader") },
            // what it includes for the lamps' light: the square pair's two lenses, the wall rows and the room tone (12-20)
            { "FrontRoomsPairLight.hlsl", Md5("Assets/Resources/Rendering/FrontRoomsPairLight.hlsl") },
            { "FrontRoomsLightVis.hlsl", Md5("Assets/Resources/Lighting/FrontRoomsLightVis.hlsl") },
            { "level profile", FrontRoomsLevelProfiles.Resolve() != null ? FrontRoomsLevelProfiles.Resolve().name : "none" },
            { LightingKey, RowsToneText(FrontRoomsMapWorld.WallRowsWanted, FrontRoomsMapWorld.RoomToneWanted) },
            { "room tone", RoomToneText() },
            { LampFamiliesKey, LampFamiliesText() },
            { "lamp lenses", LampLensesText() },
        };
    }

    // The lamp each capture zone's cells hang now (FrontRoomsLampKit.ForCell, the map's own choice; a back-of-house Low module's wrap
    // is never a capture pick): a switch of family (Q2's L11 pairs for L03, A111) makes every cube that shows it stale.
    static FrontRoomsLampKit.MapLamp[] LampFamilies()
    {
        return new[]
        {
            FrontRoomsLampKit.ForCell(ZoneTheme.Level0, ZoneHeight.Standard, ModuleUnits.StandardCeiling, false),
            FrontRoomsLampKit.ForCell(ZoneTheme.Office, ZoneHeight.Standard, ModuleUnits.StandardCeiling, false),
            FrontRoomsLampKit.ForCell(ZoneTheme.Level0, ZoneHeight.Tall, ModuleUnits.TallCeiling, false),
        };
    }

    static string LampFamiliesText()
    {
        var f = LampFamilies();
        return "Level0 " + f[0] + ", Office " + f[1] + ", Tall " + f[2] + ", DeadLamp " + f[0];
    }

    // Each family the cubes show: its lens material(s) and everything they load (maps, shaders), hashed together; and the drive.
    static string LampLensesText()
    {
        var parts = new SortedSet<string>();
        foreach (var family in LampFamilies())
        {
            string[] mats;
            switch (family)
            {
                case FrontRoomsLampKit.MapLamp.Square:
                    mats = new[] { TrofferMaterials + "Troffer_L11_Lens.mat", TrofferMaterials + "Troffer_L11_LensDepth.mat" };
                    break;
                case FrontRoomsLampKit.MapLamp.Pendant:
                    mats = new[] { "Assets/Resources/" + FrontRoomsLampKit.ResourceRoot + "Pendant/Materials/ZL_PEND_Lens.mat",
                        "Assets/Resources/" + FrontRoomsLampKit.ResourceRoot + "Pendant/Materials/ZL_PEND_Glow.mat" };
                    break;
                case FrontRoomsLampKit.MapLamp.Wrap:
                    mats = new[] { "Assets/Resources/" + FrontRoomsLampKit.ResourceRoot + "Wrap/Materials/ZL_WrapLens_R1.mat" };
                    break;
                default:
                    mats = new[] { TrofferMaterials + "Troffer_L03_Lens.mat" };
                    break;
            }
            parts.Add(family + " " + DependencyMd5(mats));
        }
        return string.Join("; ", parts) + "; peak " + F(FrontRoomsTrofferKit.LensPeak);
    }

    const string TrofferMaterials = "Assets/Resources/" + FrontRoomsTrofferKit.ResourceRoot + "Materials/";

    // One md5 over the files and every asset they depend on (sorted paths, then contents): "missing" for a path not in the project.
    static string DependencyMd5(string[] paths)
    {
        var files = new SortedSet<string>(StringComparer.Ordinal);
        foreach (var p in paths)
        {
            if (string.IsNullOrEmpty(AssetDatabase.AssetPathToGUID(p))) { files.Add(p + " missing"); continue; }
            foreach (var d in AssetDatabase.GetDependencies(p, true)) files.Add(d);
        }
        var root = Directory.GetParent(Application.dataPath).FullName;
        using (var md5 = MD5.Create())
        {
            var sb = new StringBuilder();
            foreach (var f in files)
            {
                sb.Append(f).Append('\n');
                var full = Path.Combine(root, f);
                if (File.Exists(full)) sb.Append(BitConverter.ToString(md5.ComputeHash(File.ReadAllBytes(full))));
                sb.Append('\n');
            }
            return BitConverter.ToString(md5.ComputeHash(Encoding.UTF8.GetBytes(sb.ToString()))).Replace("-", "").ToLowerInvariant().Substring(0, 12);
        }
    }

    /// <summary>The asset path of a script by its file name (a partial's too: "FrontRoomsMapWorld.WallRows").</summary>
    static string FindScript(string fileName)
    {
        var dot = fileName.IndexOf('.');
        var search = dot > 0 ? fileName.Substring(0, dot) : fileName;
        foreach (var guid in AssetDatabase.FindAssets(search + " t:MonoScript"))
        {
            var path = AssetDatabase.GUIDToAssetPath(guid);
            if (Path.GetFileNameWithoutExtension(path) == fileName) return path;
        }
        return "missing";
    }

    static void WriteManifest(FrontRoomsMapWorld world, List<Pick> picks, List<string> bakes, string panes, string lighting, List<string> notCaptured, StringBuilder log)
    {
        var sb = new StringBuilder();
        sb.AppendLine("# Zone reflection cubes: what they were captured from (FrontRoomsReflectionCapture). Recapture when any line below changes.");
        sb.AppendLine("captured = " + DateTime.Now.ToString("yyyy-MM-dd HH:mm", Inv));
        sb.AppendLine("seed = " + world.Profile.generation.seed + "; chunks " + world.BuiltChunkCount);
        foreach (var p in picks) sb.AppendLine("cell." + p.zone + " = " + p.cell + " (" + p.note + ")");
        foreach (var b in bakes) sb.AppendLine(b);
        sb.AppendLine("kept = Refl_Pool, Refl_PoolDead, Refl_PoolLevel (the pool family's own rooms and tool; not captured here)");
        sb.AppendLine("panes = " + panes);
        sb.AppendLine("lens materials = " + LensMaterials(world));
        sb.AppendLine("wallpaper print = " + PrintVersion());
        // a zone this run did not capture keeps its old cube: its "lamp families" line never matches, so WarnIfStale keeps flagging it
        var missing = notCaptured != null && notCaptured.Count > 0 ? "; NOT CAPTURED: " + string.Join(", ", notCaptured.ToArray()) : "";
        foreach (var kv in CurrentInputs())
            sb.AppendLine(kv.Key + " = " + (kv.Key == LightingKey ? lighting : kv.Key == LampFamiliesKey ? kv.Value + missing : kv.Value));
        sb.AppendLine("not in the cubes = directional fill (the map holds it off), the air (game cameras only), post (none in a probe), reflections (first bounce)");
        // Information only (the map script changes daily; WarnIfStale does not compare it).
        sb.AppendLine("info.FrontRoomsMapWorld.cs = " + Md5(FindScript("FrontRoomsMapWorld")));
        sb.AppendLine("info.FrontRoomsMapWorld.WallRows.cs = " + Md5(FindScript("FrontRoomsMapWorld.WallRows")));
        sb.AppendLine("info.FrontRoomsLampKit.cs = " + Md5(FindScript("FrontRoomsLampKit")));
        sb.AppendLine("info.ZL_PEND_Lens.mat = " + Md5("Assets/Resources/" + FrontRoomsLampKit.ResourceRoot + "Pendant/Materials/ZL_PEND_Lens.mat"));
        sb.AppendLine("info.FrontRoomsGlass.shader = " + Md5("Assets/Resources/Rendering/FrontRoomsGlass.shader"));
        sb.AppendLine("info.Glass_Window.mat = " + Md5(FrontRoomsGlassSetup.SurfaceDir + "/Glass_Window.mat"));
        File.WriteAllText(Path.Combine(Directory.GetParent(Application.dataPath).FullName, ManifestPath), sb.ToString().Replace("\r\n", "\n"));
        log.AppendLine("manifest written: " + ManifestPath);
    }

    static string LensMaterials(FrontRoomsMapWorld world)
    {
        var names = new SortedSet<string>();
        foreach (var r in world.GetComponentsInChildren<Renderer>(true))
            if (r.sharedMaterial != null && r.sharedMaterial.name.IndexOf("lens", StringComparison.OrdinalIgnoreCase) >= 0) names.Add(r.sharedMaterial.name);
        return names.Count > 0 ? string.Join(", ", names) : "none found by name";
    }

    /// <summary>The lenses of the lamps lit round a capture point, by material (the lens, + its ceiling glow where it has one): every
    /// lens a lamp hangs (Q2's pair of L11 counts as two, A111).</summary>
    static string LensNote(MapCapture map, Vector3 point)
    {
        var counts = new SortedDictionary<string, int>();
        int near = 0, on = 0;
        foreach (var l in map.lamps.Values)
        {
            if (l.light == null) continue;
            var lp = l.light.transform.position;
            if (new Vector2(lp.x - point.x, lp.z - point.z).magnitude > LampReach) continue;
            near++;
            if (!l.light.enabled) continue;
            on++;
            var glow = l.glow != null && l.glow.sharedMaterial != null ? " + " + l.glow.sharedMaterial.name : "";
            var lenses = 0;
            // the lenses hang directly under the lamp's "Fixture (x, y)" root (a pool lamp's Light may hang under its chunk instead)
            var root = l.light.transform.parent;
            if (root != null && root.name.StartsWith("Fixture (", StringComparison.Ordinal))
                for (var ci = 0; ci < root.childCount; ci++)
                {
                    var child = root.GetChild(ci);
                    if (child.name != FrontRoomsLampKit.LensName) continue;
                    var r = child.GetComponent<Renderer>();
                    if (r == null || r.sharedMaterial == null) continue;
                    lenses++;
                    var lensKey = r.sharedMaterial.name + glow;
                    int lc;
                    counts[lensKey] = counts.TryGetValue(lensKey, out lc) ? lc + 1 : 1;
                }
            if (lenses > 0) continue;
            var key = (l.panel != null && l.panel.sharedMaterial != null ? l.panel.sharedMaterial.name : "no lens") + glow;
            int c;
            counts[key] = counts.TryGetValue(key, out c) ? c + 1 : 1;
        }
        var parts = new List<string>();
        foreach (var kv in counts) parts.Add(kv.Key + " x" + kv.Value);
        return (parts.Count > 0 ? string.Join(", ", parts.ToArray()) : "no lamp lit") + " (lit lamps within " + F(LampReach) + " m: " + on + " of " + near + ")";
    }

    static string OwnLamp(MapCapture map, GridCoord cell)
    {
        Lamp own;
        if (!map.lamps.TryGetValue(cell, out own) || own.light == null) return "own lamp: none";
        return "own lamp mode " + own.mode + ", at the bake " + (own.light.enabled ? "lit " + F(own.light.intensity) : "dark");
    }

    static string PrintVersion()
    {
        var shader = Path.Combine(Directory.GetParent(Application.dataPath).FullName, "Assets/Resources/Rendering/FrontRoomsSurface.shader");
        var hasPrint = File.Exists(shader) && File.ReadAllText(shader).Contains("_FR_PRINT");
        return hasPrint ? "_FR_PRINT layer present (surface shader " + Md5("Assets/Resources/Rendering/FrontRoomsSurface.shader") + ")" : "static paper (no _FR_PRINT in the surface shader)";
    }

    /// <summary>Log a warning when the project no longer matches what the cubes were captured from.</summary>
    [MenuItem("FrontRooms/Rendering/Check zone reflection cubes are current")]
    public static void WarnIfStale()
    {
        var full = Path.Combine(Directory.GetParent(Application.dataPath).FullName, ManifestPath);
        if (!File.Exists(full)) { Debug.LogWarning("[ReflectionCapture] No " + ManifestPath + ": the zone cubes' inputs are unknown. Recapture (FrontRooms > Rendering > Capture zone reflection cubemaps)."); return; }
        var stored = new Dictionary<string, string>();
        foreach (var line in File.ReadAllLines(full))
        {
            var i = line.IndexOf(" = ", StringComparison.Ordinal);
            if (i > 0 && !line.StartsWith("#")) stored[line.Substring(0, i)] = line.Substring(i + 3);
        }
        var stale = new List<string>();
        foreach (var kv in CurrentInputs())
            if (!stored.TryGetValue(kv.Key, out var v) || v != kv.Value) stale.Add(kv.Key + ": captured " + (v ?? "?") + ", now " + kv.Value);
        var print = PrintVersion();
        if (stored.TryGetValue("wallpaper print", out var pv) && pv != print) stale.Add("wallpaper print: captured " + pv + ", now " + print);
        if (stale.Count == 0) Debug.Log("[ReflectionCapture] Zone cubes are current (" + ManifestPath + ").");
        else Debug.LogWarning("[ReflectionCapture] Zone cubes may be STALE; recapture (FrontRooms > Rendering > Capture zone reflection cubemaps). Changed: " + string.Join("; ", stale));
    }

    /// <summary>Edit-mode build of the shipped map around its spawn, plus every lamp by cell.</summary>
    public static MapCapture BuildMap()
    {
        var root = new GameObject("GLASS CAPTURE / map");
        var world = root.AddComponent<FrontRoomsMapWorld>();
        world.Profile = FrontRoomsLevelProfiles.Resolve();
        world.BuildForCapture();
        Physics.SyncTransforms();
        var map = new MapCapture { world = world };
        CollectLamps(map);
        return map;
    }

    /// <summary>The built chunks and every lamp by cell, read again (after a window was built round a pick).</summary>
    static void CollectLamps(MapCapture map)
    {
        var world = map.world;
        var lamps = map.lamps;
        lamps.Clear();
        map.builtChunks.Clear();
        var built = typeof(FrontRoomsMapWorld).GetField("built", Private)?.GetValue(world) as IDictionary;
        if (built == null) { Debug.LogError("[ReflectionCapture] FrontRoomsMapWorld.built not found (map code changed?)"); return; }
        foreach (DictionaryEntry entry in built)
        {
            if (entry.Key is GridCoord chunkCoord) map.builtChunks.Add(chunkCoord);
            var fixtures = entry.Value.GetType().GetField("fixtures", Public)?.GetValue(entry.Value) as IList;
            if (fixtures == null) continue;
            foreach (var f in fixtures)
            {
                var t = f.GetType();
                var light = t.GetField("light", Public)?.GetValue(f) as Light;
                if (light == null) continue;
                var mode = (int)t.GetField("mode", Public).GetValue(f);
                var panel = t.GetField("panel", Public)?.GetValue(f) as Renderer;
                var glow = t.GetField("glow", Public)?.GetValue(f) as Renderer;
                lamps[world.CellOf(light.transform.position)] = new Lamp { light = light, mode = mode, panel = panel, glow = glow };
            }
        }
    }

    /// <summary>Every chunk within the build radius of the pick's chunk, built and furnished now (as the game builds round a
    /// player standing there). Returns how many chunks that added.</summary>
    static int BuildWindowAround(MapCapture map, GridCoord cell)
    {
        var made = map.world.PrebuildWindow(new[] { MapGrid.ChunkOf(cell) });
        if (made > 0)
        {
            Physics.SyncTransforms();
            CollectLamps(map);
        }
        return made;
    }

    /// <summary>Light the map's lamps as the game does with the player standing at <paramref name="eye"/>.</summary>
    public static void LightLampsFor(FrontRoomsMapWorld world, Vector3 eye)
    {
        var player = world.Player;
        if (player != null)
        {
            // Every lamp dark first (the player far off, no lamp time passing): the lamps round the eye then come on fresh in
            // the next tick and take their settled shadow share at once (the map's nearest-lamps pick fades a share over 0.5 s
            // only for a lamp that stays lit), as for a player who has stood there; no lamp clock moves, so no stutter starts.
            player.position = new Vector3(eye.x + 100000f, world.transform.position.y, eye.z + 100000f);
            world.TickFixturesForTools(0f);
            player.position = new Vector3(eye.x, world.transform.position.y, eye.z);
        }
        for (var i = 0; i < 3; i++) world.TickFixturesForTools(.02f);
    }

    static bool Lit(int mode) => mode == 0;
    const int DeadMode = 3;

    /// <summary>The best cell for a zone type: its own lamp in the wanted state, most lit neighbours in the same zone, nothing in the way at eye height.</summary>
    public static Pick PickCell(MapCapture map, FrontRoomsLook.ReflectionZone kind) => PickCell(map, kind, false);

    /// <summary>As PickCell; <paramref name="forceDead"/> (DeadLamp only): a cell whose own lamp is lit, marked to be put out for its bake.</summary>
    public static Pick PickCell(MapCapture map, FrontRoomsLook.ReflectionZone kind, bool forceDead)
    {
        var world = map.world;
        var lamps = map.lamps;
        var best = new Pick { zone = kind };
        var bestScore = float.MinValue;
        var centre = world.SpawnWorldPosition;
        foreach (var chunk in world.Cache.Built)
        {
            for (var j = 0; j < MapGrid.ChunkCells; j++)
            for (var i = 0; i < MapGrid.ChunkCells; i++)
            {
                var cell = chunk.Cell(i, j);
                if (!map.IsBuilt(cell)) continue;
                var zone = world.ZoneOf(cell);
                if (!Matches(kind, zone)) continue;
                if (!lamps.TryGetValue(cell, out var own)) continue;
                var wantDead = kind == FrontRoomsLook.ReflectionZone.DeadLamp && !forceDead;
                if (wantDead ? own.mode != DeadMode : !Lit(own.mode)) continue;
                var lit = 0;
                var same = 0;
                for (var dy = -1; dy <= 1; dy++)
                for (var dx = -1; dx <= 1; dx++)
                {
                    if (dx == 0 && dy == 0) continue;
                    var n = new GridCoord(cell.x + dx, cell.y + dy);
                    if (!map.IsBuilt(n) || !world.ZoneOf(n).id.Equals(zone.id)) continue;
                    same++;
                    if (lamps.TryGetValue(n, out var l) && Lit(l.mode)) lit++;
                }
                var point = world.transform.TransformPoint(new Vector3((cell.x + .5f) * MapGrid.CellSize, ModuleUnits.PlayerEye, (cell.y + .5f) * MapGrid.CellSize));
                if (Blocked(point)) continue;
                var score = lit * 2f + same - Vector3.Distance(point, centre) * .02f;
                if (score <= bestScore) continue;
                bestScore = score;
                var forced = forceDead && kind == FrontRoomsLook.ReflectionZone.DeadLamp;
                best = new Pick { zone = kind, cell = cell, point = point, found = true, forceDead = forced, modeWas = own.mode,
                    note = zone.theme + "/" + zone.height + ", own lamp mode " + own.mode + (forced ? " (put out for the bake)" : "") + ", same-zone neighbours " + same + ", lit " + lit };
            }
        }
        return best;
    }

    static bool Matches(FrontRoomsLook.ReflectionZone kind, ZoneInfo zone)
    {
        switch (kind)
        {
            case FrontRoomsLook.ReflectionZone.Level0: return zone.theme == ZoneTheme.Level0 && zone.height == ZoneHeight.Standard;
            // Standard height: the rooms that hang O-C's pendant (FrontRoomsLampKit.ForCell), most of the Office.
            case FrontRoomsLook.ReflectionZone.Office: return zone.theme == ZoneTheme.Office && zone.height == ZoneHeight.Standard;
            case FrontRoomsLook.ReflectionZone.Tall: return zone.height == ZoneHeight.Tall;
            default: return zone.theme == ZoneTheme.Level0 && zone.height == ZoneHeight.Standard;
        }
    }

    /// <summary>Something (a prop, a column) within 0.45 m of the point.</summary>
    public static bool Blocked(Vector3 point)
    {
        if (Physics.CheckSphere(point, .45f, ~0, QueryTriggerInteraction.Ignore)) return true;
        foreach (var r in UnityEngine.Object.FindObjectsByType<Renderer>(FindObjectsSortMode.None))
        {
            var b = r.bounds;
            if (b.size.x > 4f || b.size.z > 4f) continue; // merged shell blocks
            b.Expand(.5f);
            if (b.Contains(point)) return true;
        }
        return false;
    }

    static string LampSummary(Dictionary<GridCoord, Lamp> lamps, Vector3 point)
    {
        int on = 0, shadowed = 0;
        foreach (var l in lamps.Values)
        {
            if (l.light == null || !l.light.enabled) continue;
            if (Vector3.Distance(l.light.transform.position, point) > LampReach) continue;
            on++;
            if (l.light.shadows != LightShadows.None) shadowed++;
        }
        return " (lamps on within 16 m: " + on + ", shadowed: " + shadowed + ")";
    }

    static bool Bake(Vector3 point, float far, string path)
    {
        var go = new GameObject("GLASS CAPTURE / probe");
        go.transform.position = point;
        var probe = go.AddComponent<ReflectionProbe>();
        probe.mode = ReflectionProbeMode.Custom;
        probe.renderDynamicObjects = true;
        probe.resolution = Resolution;
        probe.hdr = true;
        probe.clearFlags = ReflectionProbeClearFlags.SolidColor;
        probe.backgroundColor = FrontRoomsLook.FogColor;
        probe.nearClipPlane = .05f;
        probe.farClipPlane = Mathf.Max(20f, far);
        probe.shadowDistance = 40f;
        probe.cullingMask = ~0;
        probe.boxProjection = false;
        probe.size = new Vector3(3f, 3f, 3f);
        bool ok;
        try { ok = Lightmapping.BakeReflectionProbe(probe, path); }
        finally { UnityEngine.Object.DestroyImmediate(go); }
        return ok;
    }

    static void ConfigureImporter(string path, StringBuilder log)
    {
        var importer = AssetImporter.GetAtPath(path) as TextureImporter;
        if (importer == null) { log.AppendLine("  (no importer for " + path + ")"); return; }
        importer.textureShape = TextureImporterShape.TextureCube;
        var settings = new TextureImporterSettings();
        importer.ReadTextureSettings(settings);
        settings.cubemapConvolution = TextureImporterCubemapConvolution.Specular;
        importer.SetTextureSettings(settings);
        importer.mipmapEnabled = true;
        importer.sRGBTexture = false;
        importer.filterMode = FilterMode.Trilinear;
        importer.wrapMode = TextureWrapMode.Clamp;
        importer.maxTextureSize = Resolution;
        importer.textureCompression = TextureImporterCompression.CompressedHQ;
        var web = importer.GetPlatformTextureSettings("WebGL");
        web.overridden = true;
        web.maxTextureSize = WebResolution;
        // WebGL's automatic choice for an HDR cube is DXT1 (LDR: lamp highlights clip at 1).
        // RGB9e5 keeps HDR at 4 bytes per pixel and is supported by desktop and mobile
        // browsers (Unity 6.3 manual, GPU texture formats reference); BC6H would be
        // decompressed to RGBA Half on macOS browsers.
        web.format = TextureImporterFormat.RGB9E5;
        importer.SetPlatformTextureSettings(web);
        importer.SaveAndReimport();
        var cube = AssetDatabase.LoadAssetAtPath<Cubemap>(path);
        log.AppendLine("  " + Path.GetFileName(path) + ": " + (cube != null ? cube.width + " px, " + cube.format + ", mips " + cube.mipmapCount : "not a Cubemap")
            + "; WebGL override " + importer.GetPlatformTextureSettings("WebGL").format + " at " + WebResolution + " px; Standalone automatic " + importer.GetAutomaticFormat("Standalone"));
    }
}
