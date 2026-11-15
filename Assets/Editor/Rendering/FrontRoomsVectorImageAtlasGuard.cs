using System;
using System.Collections.Generic;
using System.Reflection;
using System.Text;
using UnityEditor;
using UnityEditor.Build;
using UnityEditor.Build.Reporting;
using UnityEngine;
using UnityEngine.Rendering;
using UnityEngine.UIElements;

/// <summary>
/// The title logo's relay S (Resources/Brand/FrontRoomsLogo_S1.svg and _S2.svg; also the White lockup) are SVGs imported
/// as UI Toolkit VectorImages with a linear gradient: S1 fades from clear (a stop at 0.15) to the full ink, S2 to 25 %
/// (AD_TYPE_SYSTEM.md section 6, the relay S rule). Unity's SVG importer rasterises each gradient into a small atlas
/// texture (128 x 128 here), uploads it and drops the CPU copy (Texture2D.Apply(false, true) in VectorUtils.GenerateAtlas),
/// so the pixels the artifact saves come back from the graphics device. An import that runs without one (a -nographics
/// batch run, as a clone's tests run) saves memory nothing wrote: every texel 0xCD (205, 205, 205, 205). UI Toolkit then
/// draws each S as one flat, half-white shape with no ramp, and the two S double where they overlap. The main project's
/// Library held such artifacts (found 2026-11-12: its only S1 and S2 artifacts, written after the 10-28 Unity 6000.6
/// re-import), so the Editor showed the fault at every Play while the 11-08 snapshot player, whose atlases hold the real
/// ramp, did not (Red, 2026-11-12).
/// This guard checks the gradient atlas of every VectorImage under Assets once after each domain reload, again before Play
/// and before a build, and re-imports, in process and synchronously, any SVG whose atlas was never written, when this
/// process has a graphics device; the import then saves the real ramp, byte for byte the player's. Each SVG is re-imported
/// at most once per domain, so a failing import cannot loop; nothing is written while every atlas is good. Editor only:
/// players, the SVG files and their import settings are untouched.
/// </summary>
[InitializeOnLoad]
public static class FrontRoomsVectorImageAtlasGuard
{
    const string Prefix = "[FrontRoomsVectorImageAtlasGuard] ";
    const BindingFlags InstanceFields = BindingFlags.Instance | BindingFlags.Public | BindingFlags.NonPublic;
    // VectorImage keeps its gradient atlas in a serialized field the API does not expose.
    static readonly FieldInfo AtlasField = typeof(VectorImage).GetField("atlas", InstanceFields);
    static readonly string[] SearchFolders = { "Assets" };
    static readonly HashSet<string> reimported = new HashSet<string>();
    static bool toldNoField, toldNoDevice;

    static FrontRoomsVectorImageAtlasGuard()
    {
        if (AssetDatabase.IsAssetImportWorkerProcess()) return;
        EditorApplication.playModeStateChanged += OnPlayModeChanged;
        EditorApplication.delayCall += OnLoaded;
    }

    static void OnLoaded()
    {
        if (EditorApplication.isPlayingOrWillChangePlaymode) return;
        HealNow("editor load");
    }

    static void OnPlayModeChanged(PlayModeStateChange change)
    {
        if (change == PlayModeStateChange.ExitingEditMode) HealNow("before play");
    }

    /// <summary>
    /// Re-imports every SVG whose VectorImage gradient atlas was never written; returns a one-line summary
    /// ("ok" when every atlas is good).
    /// </summary>
    public static string HealNow(string reason)
    {
        if (AtlasField == null)
        {
            if (!toldNoField) { toldNoField = true; Debug.LogWarning(Prefix + "VectorImage has no 'atlas' field in this Unity; atlases not checked."); }
            return "no atlas field";
        }
        var broken = FindUnwritten();
        if (broken.Count == 0) return "ok";
        if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null)
        {
            if (!toldNoDevice)
            {
                toldNoDevice = true;
                Debug.Log(Prefix + Names(broken) + ": gradient atlas never written (every texel 0xCD); not re-imported here: this process has no graphics device.");
            }
            return "unwritten " + broken.Count + ", no graphics device";
        }
        var todo = new List<string>();
        foreach (var path in broken) if (reimported.Add(path)) todo.Add(path);
        if (todo.Count == 0) return "unwritten " + broken.Count + ", already re-imported in this domain";
        foreach (var path in todo) AssetDatabase.ImportAsset(path, ImportAssetOptions.ForceUpdate | ImportAssetOptions.ForceSynchronousImport);
        var still = FindUnwritten();
        var left = new List<string>();
        foreach (var path in todo) if (still.Contains(path)) left.Add(path);
        if (left.Count == 0)
            Debug.Log(Prefix + reason + ": " + Names(todo) + ": gradient atlas was never written (every texel 0xCD), so the gradient drew as one flat colour (the title logo's relay S); re-imported with the graphics device: ramp restored.");
        else
            Debug.LogWarning(Prefix + reason + ": re-imported " + Names(todo) + "; still unwritten: " + Names(left) + ".");
        return "re-imported " + todo.Count + ", restored " + (todo.Count - left.Count) + ", still unwritten " + left.Count;
    }

    static List<string> FindUnwritten()
    {
        var list = new List<string>();
        foreach (var guid in AssetDatabase.FindAssets("t:VectorImage", SearchFolders))
        {
            var path = AssetDatabase.GUIDToAssetPath(guid);
            if (string.IsNullOrEmpty(path) || !path.EndsWith(".svg", StringComparison.OrdinalIgnoreCase)) continue;
            var image = AssetDatabase.LoadAssetAtPath<VectorImage>(path);
            if (image != null && Unwritten(AtlasField.GetValue(image) as Texture2D)) list.Add(path);
        }
        return list;
    }

    // Every texel 0xCD (205, 205, 205, 205): the fill of memory nothing wrote. A real atlas holds the ramp and white.
    static bool Unwritten(Texture2D atlas)
    {
        if (atlas == null) return false;
        Color32[] texels = null;
        try { if (atlas.isReadable) texels = atlas.GetPixels32(); }
        catch (Exception) { texels = null; }
        if (texels == null)
        {
            if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null) return false;
            var request = AsyncGPUReadback.Request(atlas, 0, TextureFormat.RGBA32);
            request.WaitForCompletion();
            if (request.hasError) return false;
            texels = request.GetData<Color32>().ToArray();
        }
        if (texels.Length == 0) return false;
        for (var i = 0; i < texels.Length; i++)
        {
            var c = texels[i];
            if (c.r != 205 || c.g != 205 || c.b != 205 || c.a != 205) return false;
        }
        return true;
    }

    static string Names(List<string> paths)
    {
        var sb = new StringBuilder();
        for (var i = 0; i < paths.Count; i++)
        {
            if (i > 0) sb.Append(", ");
            var slash = paths[i].LastIndexOf('/');
            sb.Append(slash >= 0 ? paths[i].Substring(slash + 1) : paths[i]);
        }
        return sb.ToString();
    }
}

/// <summary>A build re-imports any unwritten VectorImage atlas first, so a player never ships the flat relay S.</summary>
public sealed class FrontRoomsVectorImageAtlasBuildCheck : IPreprocessBuildWithReport
{
    public int callbackOrder { get { return -1000; } }

    public void OnPreprocessBuild(BuildReport report)
    {
        FrontRoomsVectorImageAtlasGuard.HealNow("before build");
    }
}
