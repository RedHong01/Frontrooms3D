using UnityEngine;

/// <summary>
/// H17, memory hygiene on handhelds (Documentation/research/tech_art/50_handheld.md section 3 row H17 and section 4; the game
/// visual line's part): a CPU copy the GPU already holds is let go. A render mesh our kits build is sealed after its last write
/// (Mesh.UploadMeshData(true): the GPU keeps exactly the bytes it would have had, the CPU copy goes), and the station paper's
/// composed date textures keep no CPU copy (FrontRoomsStationPaper.BuildTextures). Only meshes nothing reads back on the CPU are
/// sealed (the reader audit in the H17 build log); a mesh that is written again later (the window foil's leads, the EXIT cut's
/// live chain) never is.
/// On: iOS and Android players, and in the Editor only under a harness's FrontRoomsHandheld.Force (HH=1). The Editor's
/// interactive touch preview is an EditorPref that holds FrontRoomsHandheld.Active true in Edit Mode too, where tools and tests
/// read kit meshes, so it keeps today's readable meshes. Desktop and WebGL players: never (Active is false), nothing changes there.
/// </summary>
public static class FrontRoomsMemoryRelease
{
    /// <summary>CPU copies are released (see the class).</summary>
    public static bool On
    {
        get
        {
#if UNITY_EDITOR
            return FrontRoomsHandheld.Forced && FrontRoomsHandheld.Active;
#else
            return FrontRoomsHandheld.Active;
#endif
        }
    }

    /// <summary>After a render mesh's last write: while <see cref="On"/>, its CPU copy goes (the GPU copy is the same bytes);
    /// otherwise nothing happens. Returns the mesh.</summary>
    public static Mesh Seal(Mesh mesh)
    {
        if (mesh != null && On) mesh.UploadMeshData(true);
        return mesh;
    }

    /// <summary>A shared cached mesh still serves: alive and, in the Editor, readable unless <see cref="On"/>. A cache a forced
    /// harness filled with sealed meshes refills for the desktop path that follows it in the same Editor (those meshes outlive
    /// Play Mode). In players this is the cache's own null test: a sealed mesh exists there only while On, which never changes.</summary>
    public static bool Usable(Mesh cached)
    {
#if UNITY_EDITOR
        return cached != null && (On || cached.isReadable);
#else
        return cached != null;
#endif
    }
}
