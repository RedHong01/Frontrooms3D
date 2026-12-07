using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// First-draw textures (title_firstdraw, game visual, 2026-12-05): in the Editor, a room's textures read ahead of its first draw,
/// asynchronously, instead of inside the game camera's render.
///
/// The Editor loads a Material without its textures (Resources.Load of a surface, a kit's slot material, a prefab's renderers): a
/// texture is read from its file the first time anything touches the material's properties, which for a room that has never been
/// drawn is its first draw, inside Camera.Render. tech_art's final probe (12-05 16:1x, runs final_1 / final_2, main 16:11) found it
/// at f102: the title Office's first draw (door culling shows the room past room 1's door when the camera is 4.75 m from room 0's
/// far door, at the title's 1.25 m) took 160 / 53 ms in the camera's render, Loading.ReadObject 148 / 42 ms (LoadFileHeaders 115 /
/// 15 ms), texture upload 13 / 12 ms and about 14k GC allocations; the Run! room's first draw at 13.25 m 11 ms. Every probe run
/// since 12-04 23:28 shows it at that place. A player reads a resource's dependencies with it (the build's preload table), so in
/// players this class asks for nothing and costs nothing.
///
/// Add(root) and Add(material): every texture of the asset materials found (the renderers' shared materials under root, inactive
/// ones too) that lives under a Resources folder and was not asked for yet becomes a Resources.LoadAsync request at the priority
/// given (0 by default: after the map line's slot group at 1, in asking order with its run group). The paths come from the asset
/// database (AssetDatabase.GetDependencies of the material's asset): nothing here touches a material's properties, which would read
/// its textures synchronously there and then. A material made at runtime has no asset and is skipped. The requests, and with them
/// the textures, are kept until Release. Nothing is allocated after Add returns; CountDone reads the requests in asking order.
/// </summary>
public sealed class FrontRoomsFirstDrawTextures
{
#if UNITY_EDITOR
    readonly int priority;
    readonly List<ResourceRequest> requests = new List<ResourceRequest>(128);
    readonly HashSet<string> asked = new HashSet<string>();
    readonly HashSet<Material> seen = new HashSet<Material>();
    int doneCursor;
    // Scratch for Add(root), emptied before it returns (the Editor's main thread only).
    static readonly List<Renderer> RendererScratch = new List<Renderer>(256);
    static readonly List<Material> MaterialScratch = new List<Material>(8);
#endif

    /// <param name="priority">The requests' AsyncOperation.priority (0 or more; higher is read first).</param>
    public FrontRoomsFirstDrawTextures(int priority = 0)
    {
#if UNITY_EDITOR
        this.priority = Mathf.Max(0, priority);
#endif
    }

    /// <summary>Textures asked for so far (0 in players).</summary>
    public int Requested
    {
        get
        {
#if UNITY_EDITOR
            return requests.Count;
#else
            return 0;
#endif
        }
    }

    /// <summary>How many of the requests, counted in asking order, are read (stops at the first one still loading).</summary>
    public int CountDone()
    {
#if UNITY_EDITOR
        while (doneCursor < requests.Count && (requests[doneCursor] == null || requests[doneCursor].isDone)) doneCursor++;
        return doneCursor;
#else
        return 0;
#endif
    }

    /// <summary>Asks for the textures of every asset material under <paramref name="root"/> (inactive renderers too) not asked for
    /// yet. Returns how many textures it asked for (0 in players).</summary>
    public int Add(GameObject root)
    {
#if UNITY_EDITOR
        if (root == null) return 0;
        var added = 0;
        root.GetComponentsInChildren(true, RendererScratch);
        for (var r = 0; r < RendererScratch.Count; r++)
        {
            var renderer = RendererScratch[r];
            if (renderer == null) continue;
            renderer.GetSharedMaterials(MaterialScratch);
            for (var m = 0; m < MaterialScratch.Count; m++) added += AddMaterial(MaterialScratch[m]);
        }
        RendererScratch.Clear();
        MaterialScratch.Clear();
        return added;
#else
        return 0;
#endif
    }

    /// <summary>Asks for the textures of one asset material not asked for yet. Returns how many (0 in players).</summary>
    public int Add(Material material)
    {
#if UNITY_EDITOR
        return AddMaterial(material);
#else
        return 0;
#endif
    }

    /// <summary>Drops the requests (the textures stay loaded while a material refers to them) and forgets what was asked.</summary>
    public void Release()
    {
#if UNITY_EDITOR
        requests.Clear();
        asked.Clear();
        seen.Clear();
        doneCursor = 0;
#endif
    }

#if UNITY_EDITOR
    int AddMaterial(Material material)
    {
        if (material == null || !seen.Add(material)) return 0;
        var path = UnityEditor.AssetDatabase.GetAssetPath(material);
        if (string.IsNullOrEmpty(path)) return 0;
        var added = 0;
        var dependencies = UnityEditor.AssetDatabase.GetDependencies(path, false);
        for (var i = 0; i < dependencies.Length; i++)
        {
            var dependency = dependencies[i];
            if (!IsTexture(dependency)) continue;
            var resource = ResourcePath(dependency);
            if (resource == null || !asked.Add(resource)) continue;
            var request = Resources.LoadAsync<Texture>(resource);
            if (request == null) continue;
            request.priority = priority;
            requests.Add(request);
            added++;
        }
        return added;
    }

    // An image file, or a texture asset (arrays, cubemaps) by the type the asset database records; render textures are left out.
    static bool IsTexture(string assetPath)
    {
        var dot = assetPath.LastIndexOf('.');
        if (dot < 0 || dot < assetPath.LastIndexOf('/')) return false;
        switch (assetPath.Substring(dot + 1).ToLowerInvariant())
        {
            case "png": case "jpg": case "jpeg": case "tga": case "psd": case "exr": case "hdr": case "tif": case "tiff":
            case "bmp": case "gif": case "iff": case "pict":
                return true;
            case "asset": case "cubemap":
                var type = UnityEditor.AssetDatabase.GetMainAssetTypeAtPath(assetPath);
                return type != null && typeof(Texture).IsAssignableFrom(type) && !typeof(RenderTexture).IsAssignableFrom(type);
            default:
                return false;
        }
    }

    // "Assets/Resources/Surfaces/Textures/Office_CarpetTile_A.png" -> "Surfaces/Textures/Office_CarpetTile_A" (from the outermost
    // Resources folder, without the extension); null outside every Resources folder.
    static string ResourcePath(string assetPath)
    {
        const string Folder = "/Resources/";
        var at = assetPath.IndexOf(Folder, System.StringComparison.Ordinal);
        if (at < 0) return null;
        var rest = assetPath.Substring(at + Folder.Length);
        var dot = rest.LastIndexOf('.');
        return dot > rest.LastIndexOf('/') ? rest.Substring(0, dot) : rest;
    }
#endif
}
