using System;
using System.Collections.Generic;
using System.Globalization;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;

/// <summary>
/// The map line's half of handheld rows H5 and H17 (Documentation/research/tech_art/50_handheld.md), two cheap checks in edit
/// mode: no Play Mode, no device, nothing in the game calls them.
/// Lens range (H5 f): on handhelds a lens's level rides in its renderer's user value as the factor Max(0.04, level x group hold),
/// which carries 0 .. 1.99994 (FrontRoomsUserValue.Lens). Every lamp built round a Level 0 spawn is put to each mode (Steady,
/// Stutter, Failing, Dead, Dim, Off), Reduce flashing off and on, 10 s at 60 fps, with an override dip (0.4) on every lamp and,
/// on Stutter and Failing, a look hold (Steady) on every other lamp, each taken and let go in the run: LampLevel stays in 0 .. 1
/// on every lamp-frame (the group holds, StartLampsNorth, StartLampsSouth and ExitLamps, are 0 .. 1 by their writers), so the
/// factor stays in 0.04 .. 1.
/// Seal gate (H17 item 3): on the desktop path every chunk block mesh (AddRenderer's, under a "Block " object) and every chunk
/// collision mesh stays readable; under a forced handheld (FrontRoomsHandheld.Force, so FrontRoomsMemoryRelease.On) every block
/// mesh is sealed (no CPU copy) and every collision mesh still readable.
/// Headless: -executeMethod FrontRoomsHandheldMapChecks.RunBatch -quit (throws on FAIL).
/// </summary>
public static class FrontRoomsHandheldMapChecks
{
    const float Dt = 1f / 60f;
    const int RunFrames = 600;
    static readonly ModuleLamp[] Modes = { ModuleLamp.Steady, ModuleLamp.Stutter, ModuleLamp.Failing, ModuleLamp.Dead, ModuleLamp.Dim, ModuleLamp.Off };

    static int passed, failed;
    static readonly List<string> lines = new List<string>();

    static void Check(bool ok, string what)
    {
        if (ok) passed++; else failed++;
        lines.Add((ok ? "ok   " : "FAIL ") + what);
    }

    [MenuItem("FrontRooms/Map/Test handheld lens range and mesh seal (H5, H17)")]
    public static void Run() => Execute(false);

    public static void RunBatch() => Execute(true);

    static void Execute(bool throwOnFail)
    {
        passed = failed = 0;
        lines.Clear();
        // BuildForCapture applies the map's render settings: the scene's are put back after.
        var ambientMode = RenderSettings.ambientMode;
        var sky = RenderSettings.ambientSkyColor;
        var equator = RenderSettings.ambientEquatorColor;
        var ground = RenderSettings.ambientGroundColor;
        var reflection = RenderSettings.reflectionIntensity;
        var fog = RenderSettings.fog;
        var fogMode = RenderSettings.fogMode;
        var fogColor = RenderSettings.fogColor;
        var fogDensity = RenderSettings.fogDensity;
        var skybox = RenderSettings.skybox;
        var nearOnly = FrontRoomsMapWorld.TickFixturesNearOnly;
        var everyLens = FrontRoomsMapWorld.TickFixturesEveryLens;
        var flashing = FrontRoomsSettings.ReduceFlashing;
        var roots = new List<GameObject>();
        try
        {
            FrontRoomsMapWorld.TickFixturesNearOnly = false;
            FrontRoomsMapWorld.TickFixturesEveryLens = false;
            LensRange(roots);
            SealGate(roots);
        }
        catch (Exception e)
        {
            Check(false, "exception: " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace);
        }
        finally
        {
            FrontRoomsMapWorld.TickFixturesNearOnly = nearOnly;
            FrontRoomsMapWorld.TickFixturesEveryLens = everyLens;
            if (FrontRoomsSettings.ReduceFlashing != flashing) FrontRoomsSettings.SetReduceFlashing(flashing);
            foreach (var r in roots)
            {
                if (r == null) continue;
                var w = r.GetComponent<FrontRoomsMapWorld>();
                if (w != null) w.Release();
                UnityEngine.Object.DestroyImmediate(r);
            }
            RenderSettings.ambientMode = ambientMode;
            RenderSettings.ambientSkyColor = sky;
            RenderSettings.ambientEquatorColor = equator;
            RenderSettings.ambientGroundColor = ground;
            RenderSettings.reflectionIntensity = reflection;
            RenderSettings.fog = fog;
            RenderSettings.fogMode = fogMode;
            RenderSettings.fogColor = fogColor;
            RenderSettings.fogDensity = fogDensity;
            RenderSettings.skybox = skybox;
            DynamicGI.UpdateEnvironment();
        }
        var pass = failed == 0 && passed > 0;
        var text = "[HandheldMapChecks] " + (pass ? "PASS" : "FAIL") + ": " + passed + " passed, " + failed + " failed\n" + string.Join("\n", lines);
        if (pass) Debug.Log(text); else Debug.LogError(text);
        if (throwOnFail && !pass) throw new Exception("[HandheldMapChecks] FAIL: " + failed + " failed");
    }

    // A Level 0 map built round its spawn in edit mode, far from the open scene on whole world periods (as the lamp tick tests do).
    static FrontRoomsMapWorld Build(List<GameObject> roots, float period, string label)
    {
        var root = new GameObject("HANDHELD MAP CHECK / " + label) { hideFlags = HideFlags.DontSave };
        roots.Add(root);
        root.transform.position = new Vector3(period * ModuleUnits.WorldPeriod, 0f, -29f * ModuleUnits.WorldPeriod);
        var world = root.AddComponent<FrontRoomsMapWorld>();
        world.Profile = FrontRoomsLevelProfiles.Resolve();
        world.BuildForCapture();
        return world;
    }

    static void LensRange(List<GameObject> roots)
    {
        var world = Build(roots, -61f, "lens range");
        var cells = new List<GridCoord>();
        var mid = world.CellOf(world.SpawnWorldPosition);
        for (var y = mid.y - 32; y <= mid.y + 32; y++)
        for (var x = mid.x - 32; x <= mid.x + 32; x++)
        {
            var c = new GridCoord(x, y);
            if (world.LampLevel(c) != FrontRoomsMapWorld.NoLamp && world.LampModeOf(c) != ModuleLamp.Off) cells.Add(c);
        }
        Check(cells.Count >= 100, "lens range: " + cells.Count + " lamps built round the spawn");
        if (cells.Count == 0) return;
        var handles = new List<int>();
        var lowest = float.MaxValue;
        var highest = float.MinValue;
        foreach (var reduced in new[] { false, true })
        foreach (var mode in Modes)
        {
            if (FrontRoomsSettings.ReduceFlashing != reduced) FrontRoomsSettings.SetReduceFlashing(reduced);
            foreach (var c in cells) world.SetLampMode(c, mode);
            var holds = mode == ModuleLamp.Stutter || mode == ModuleLamp.Failing;
            float min = float.MaxValue, max = float.MinValue;
            var bad = 0;
            for (var f = 0; f < RunFrames; f++)
            {
                if (f == RunFrames / 6)
                    foreach (var c in cells) handles.Add(world.SetLampOverride(c, FrontRoomsMapWorld.LampFx.Dip, .4f, 2f));
                if (holds && f == RunFrames / 3)
                    for (var i = 0; i < cells.Count; i += 2) world.SetLampHold(cells[i], ModuleLamp.Steady, .3f);
                if (holds && f == RunFrames * 2 / 3)
                    for (var i = 0; i < cells.Count; i += 2) world.ReleaseLampHold(cells[i], 0f, 1f);
                if (f == RunFrames * 5 / 6)
                {
                    foreach (var h in handles) world.RemoveLampOverride(h);
                    handles.Clear();
                }
                world.TickFixturesForTools(Dt);
                foreach (var c in cells)
                {
                    var v = world.LampLevel(c);
                    if (float.IsNaN(v) || v < 0f || v > 1f) bad++;
                    if (v < min) min = v;
                    if (v > max) max = v;
                }
            }
            lowest = Mathf.Min(lowest, min);
            highest = Mathf.Max(highest, max);
            Check(bad == 0, "lens range - " + mode + (reduced ? ", Reduce flashing" : "") + ": LampLevel " + min.ToString("0.0000", CultureInfo.InvariantCulture) + " .. " + max.ToString("0.0000", CultureInfo.InvariantCulture)
                + " over " + cells.Count + " lamps x " + RunFrames + " frames (0 .. 1; " + bad + " lamp-frames outside)");
        }
        Check(highest <= 1f && lowest >= 0f, "lens range: the factor Max(0.04, level x hold) reaches at most " + Mathf.Max(.04f, highest).ToString("0.0000", CultureInfo.InvariantCulture)
            + ", inside the lens value's 0 .. " + (32767f / FrontRoomsUserValue.FactorScale).ToString("0.00000", CultureInfo.InvariantCulture));
        foreach (var c in cells) world.SetLampMode(c, ModuleLamp.Auto);
    }

    static void SealGate(List<GameObject> roots)
    {
        var desktop = Build(roots, -63f, "seal gate, desktop");
        Count(desktop, out var blocks, out var readable, out var collisions, out var collisionsReadable);
        Check(!FrontRoomsMemoryRelease.On && blocks > 0 && readable == blocks && collisions > 0 && collisionsReadable == collisions,
            "seal gate - desktop path: " + readable + " of " + blocks + " block meshes and " + collisionsReadable + " of " + collisions
            + " collision meshes readable (all)");
        var wasForced = FrontRoomsHandheld.Forced;
        var previous = FrontRoomsHandheld.ForcedProfile;
        try
        {
            FrontRoomsHandheld.Force(FrontRoomsHandheld.IPhonePro);
            var on = FrontRoomsMemoryRelease.On;
            var handheld = Build(roots, -65f, "seal gate, forced handheld");
            Count(handheld, out blocks, out readable, out collisions, out collisionsReadable);
            Check(on && blocks > 0 && readable == 0 && collisions > 0 && collisionsReadable == collisions,
                "seal gate - forced handheld (FrontRoomsMemoryRelease.On " + on + "): " + (blocks - readable) + " of " + blocks
                + " block meshes sealed (all), " + collisionsReadable + " of " + collisions + " collision meshes readable (all)");
        }
        catch (Exception e)
        {
            Check(false, "seal gate - forced handheld: the build threw " + e.GetType().Name + " " + e.Message + "\n" + e.StackTrace);
        }
        finally
        {
            if (wasForced) FrontRoomsHandheld.Force(previous);
            else FrontRoomsHandheld.ClearForce();
        }
    }

    // The chunk renderers the map's own builder made (AddRenderer, under a "Block " object) and the chunk collision meshes.
    static void Count(FrontRoomsMapWorld world, out int blocks, out int readable, out int collisions, out int collisionsReadable)
    {
        blocks = readable = collisions = collisionsReadable = 0;
        foreach (var mf in world.GetComponentsInChildren<MeshFilter>(true))
        {
            var parent = mf.transform.parent;
            if (parent == null || mf.sharedMesh == null || !parent.name.StartsWith("Block ", StringComparison.Ordinal)) continue;
            blocks++;
            if (mf.sharedMesh.isReadable) readable++;
        }
        foreach (var mc in world.GetComponentsInChildren<MeshCollider>(true))
        {
            if (mc.sharedMesh == null || mc.gameObject.name != "Collision") continue;
            collisions++;
            if (mc.sharedMesh.isReadable) collisionsReadable++;
        }
    }
}
