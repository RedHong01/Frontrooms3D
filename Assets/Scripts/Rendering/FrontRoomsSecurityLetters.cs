using UnityEngine;

/// <summary>
/// The reception counter's cut-out SECURITY letters follow the language (world text W11, research/narrative/
/// 95_world_text_localization.md §3, its words in §5: 保安, 警衛, 警備, 경비, SICHERHEITSDIENST, SÉCURITÉ, SEGURIDAD, SEGURANÇA,
/// ОХРАНА). The localization audit of 2026-12-09 found them English in all nine languages: Kit_SecurityLetters is geometry
/// and nothing took a language's copy of it (research/localization/README.md §10.2 row 3, routed to this line in §10.6;
/// Red, 2026-12-09 in the localization chat: "全部按推荐", §10.7 L1, then "三条美术线都开工").
///
/// 信息设计 drew the word in each language (research/info_type/FIRST_ROOM_SIGNS_README.md, "W11 desk letters in nine
/// languages"; sheet VL562): Latin and Cyrillic at SECURITY's 4 in cap, CJK and Hangul at em = cap / 0.70, every word inside
/// 70 % of the 1.90 m fascia. A language's copy of the kit is built by the same kit module from that language's SVG
/// (Tools/Blender/frontrooms_kit/assets/security_letters.py with FR_SECURITY_SVG, under the contract that reads the baseline and
/// the studs from its layout.json), so it has the kit's LOD children, its one slot (Prop_Aluminium) and its origin (the fascia
/// face at the baseline, centred on the word); it sits at Resources/WorldText/&lt;code&gt;/Props/Models/Kit_SecurityLetters,
/// FrontRoomsWorldText's "model" kind, listed in the manifest on import.
///
/// This follows FrontRoomsWorldText.Applied as an EXIT sign's legend does (FrontRoomsExitSign.FollowLanguage, without the
/// letter shares: the letters have no lamps). While a language with a copy is on screen each MeshFilter takes the copy's mesh
/// of the LOD child with its name, and its own mesh back on English or in a language with no copy. The word changes in place,
/// centred where SECURITY is (Station_FrontDesk_4x4: x 9.875, baseline 0.75 m on the counter's fascia), and nothing else of
/// the counter changes. The kit library adds this component when it spawns the kit in Play Mode (FrontRoomsKitLibrary.Spawn),
/// so letters built while a language is on screen are born in it. English, and every language while no copy is listed: nothing
/// changes (FrontRoomsWorldText.Model returns null; the letters keep their own meshes). WebGL is English only (95 §6, decision
/// 5): the library never adds it there, and FrontRoomsWorldText never starts there.
/// Kept as the English kit has them: the LODGroup's size and switch distances (so every word changes level where SECURITY
/// does), the colliders (none: the kit and the module prop are noCollider), the shadow mode and the station's keep-clear rules
/// (both from the English sidecar). The ray-traced glass keeps the meshes it registered: letters already built when the
/// language changed reflect their old word in glass until their chunk is rebuilt, as an EXIT sign's legend does.
/// No per-frame work (no Update): one swap when Applied is raised, nothing at all in English.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsSecurityLetters : MonoBehaviour
{
    /// <summary>The kit's asset name (FrontRoomsKitLibrary); its language copies sit at
    /// Resources/WorldText/&lt;code&gt;/Props/Models/Kit_SecurityLetters.</summary>
    public const string Kit = "Kit_SecurityLetters";

    // The kit's own meshes per MeshFilter (its LOD children), and the language last followed.
    MeshFilter[] filters;
    Mesh[] ownMeshes;
    string followed = FrontRoomsWorldText.English;

    /// <summary>The language whose copy the letters show now; FrontRoomsWorldText.English while they show the kit's own
    /// SECURITY (English, or a language with no copy). For tools and the clone's checks.</summary>
    public string ShownCode { get; private set; } = FrontRoomsWorldText.English;

    void Awake()
    {
#if !UNITY_WEBGL || UNITY_EDITOR
        FrontRoomsWorldText.Applied += FollowLanguage;
        FollowLanguage();
#endif
    }

    void OnDestroy()
    {
#if !UNITY_WEBGL || UNITY_EDITOR
        FrontRoomsWorldText.Applied -= FollowLanguage;
#endif
    }

    /// <summary>
    /// World text: the language on screen changed, or the letters were just built. Take the language's copy of the kit's
    /// meshes (FrontRoomsWorldText.Model), matched by the LOD children's names, or the kit's own on English or when the
    /// language has no copy. A LOD child the copy lacks keeps its own mesh, with one warning (that level would read English).
    /// </summary>
    void FollowLanguage()
    {
        var code = FrontRoomsWorldText.AppliedCode;
        if (code == followed) return;
        followed = code;
        if (filters == null)
        {
            filters = GetComponentsInChildren<MeshFilter>(true);
            ownMeshes = new Mesh[filters.Length];
            for (var i = 0; i < filters.Length; i++) ownMeshes[i] = filters[i].sharedMesh;
        }
        var model = FrontRoomsWorldText.Model(FrontRoomsKitLibrary.ModelFolder + Kit);
        string missing = null;
        for (var i = 0; i < filters.Length; i++)
        {
            var filter = filters[i];
            if (filter == null) continue;
            var want = ownMeshes[i];
            if (model != null)
            {
                var child = FindChild(model.transform, filter.gameObject.name);
                var copy = child != null ? child.GetComponent<MeshFilter>() : null;
                if (copy != null && copy.sharedMesh != null) want = copy.sharedMesh;
                else missing = missing == null ? filter.gameObject.name : missing + ", " + filter.gameObject.name;
            }
            if (filter.sharedMesh != want) filter.sharedMesh = want;
        }
        ShownCode = model != null ? code : FrontRoomsWorldText.English;
        if (missing != null)
            Debug.LogWarning("[FrontRoomsSecurityLetters] the " + code + " copy of " + Kit + " has no mesh for " + missing + ": English stays there");
    }

    static Transform FindChild(Transform root, string name)
    {
        for (var i = 0; i < root.childCount; i++)
        {
            var c = root.GetChild(i);
            if (c.name == name) return c;
            var deeper = FindChild(c, name);
            if (deeper != null) return deeper;
        }
        return null;
    }
}
