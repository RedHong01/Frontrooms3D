using System;
using UnityEngine;

/// <summary>
/// The key part of the interactables kit facade (D1.6, 10_design §4.3 and §6; 10_spec §4). Owned by the visual session.
/// Call sites (map contract M3 / M4, d16/data/contract_map_D16.diff): the map's SpawnKey builds an unscaled empty
/// "Key · zone {id}", hangs it from a key host (DressKeyHost) for a module key spot with a host, or lays it on its
/// spot, then calls DressKey; the unlock shot's key is DressShotKey. All parts are FrontRoomsKitLibrary.Spawn(colliders:
/// false, inspectable: false) (a lying key shows E · TAKE KEY, never the EXAMINE eye, DECISIONS #18). The one collider is
/// the look+E trigger, ON THE ROOT, only when the map asks (KeyPickupNeedsE).
/// </summary>
public static partial class FrontRoomsInteractableKit
{
    public enum KeyPlacement { HostHung, Surface, SurfaceOverEdge, Floor }

    public const string KeyHostLabel = "Key host (kit)", KeyPartLabel = "Key", KeyRingLabel = "Key ring", KeyTagLabel = "Key tag";
    public const string KeyKit = "Kit_Key_Zone", KeyRingKit = "Kit_KeyRing";

    /// <summary>TWO-KEYS (option C): the stair key's nickel-silver blank carries the mirror Prop_Aluminium; it is dressed satin
    /// (Prop_ChromeSatin), the building's original against the door key's satin brass.</summary>
    public const string KeyNickelFrom = "Prop_Aluminium", KeyNickelTo = "Prop_ChromeSatin";

    /// <summary>
    /// Door face (门脸; research/ui_key_icon/two_keys/40_door_face.md; Red 2026-12-09 14:00:21 in 关卡设计's chat: "这个可以，并且HUD上可以
    /// 也把staira给做出来，如果太小可以只显示一个白色的横杠，同时前面警卫室的门的锁的钥匙扣可以直接上面写一个Security字样"): a key's fob is a piece of
    /// the door it opens. 3D建模's kits (requested 2026-12-09: W/structures_assets/key_fobs/world/request_3d_fob_kits.txt):
    /// - StairFobKit, the stair key (GO): the putty SQUARE 38 x 38 R 3 in Stair_DoorSteel, a 1.5 mm Stair_DoorFrame edge and a
    ///   24 x 24 window holding the EXIT's own STAIR A plate (FrontRoomsKeyFobPlate on the plate slot, StairFobPlateSlot);
    /// - DoorFobKit, the door key (E1 / E2): the bronze disc (38 mm) in Prop_SteelBrown with a satin chrome edge. Its SECURITY face
    ///   waits for Red (printed on the disc, or a small black plate in a window), so it stays off (DoorFaceDoorFobShipped) even
    ///   when the kit is in the build.
    /// Until its kit is in the build (and on) a key keeps today's tag: Kit_KeyTag_Long_White with STAIR A at DeskFobScale, or
    /// Kit_KeyTag_Round_White with the floor token at DoorFobScale, exactly as before (TagKitFor).
    /// </summary>
    public const string StairFobKit = "Kit_KeyTag_Square_Putty", DoorFobKit = "Kit_KeyTag_Round_Bronze";

    /// <summary>Door face: the stair fob's window slot, the STAIR A plate's own (Stair_Plate; its UVs in the plate's metres).</summary>
    public const string StairFobPlateSlot = FrontRoomsStairKit.PlateName;

    /// <summary>Door face: the stair fob is shipped on (Red's GO, 12-09): it hangs as soon as StairFobKit is in the build. Tools
    /// and captures may turn it off (the stair key's long tag again).</summary>
    public const bool DoorFaceStairFobShipped = true;
    public static bool DoorFaceStairFobOn = DoorFaceStairFobShipped;

    /// <summary>Door face: the door fob is shipped OFF until Red has picked its SECURITY face and it is in DoorFobKit (pending,
    /// 12-09). Tools and the clone-only preview may turn it on.</summary>
    public const bool DoorFaceDoorFobShipped = false;
    public static bool DoorFaceDoorFobOn = DoorFaceDoorFobShipped;

    /// <summary>Door face: a door-face fob's scale at rest (a hook, a surface): 40_door_face Q5 (a), recommended, the stair fob's
    /// today (FrontRoomsKeyIdentity.DeskFobScale); Red's answer is still open. In the hand and in a lock the fob's own size, as
    /// every tag (FrontRoomsKeyAssembly).</summary>
    public const float DoorFaceRestScale = 1.5f;

    /// <summary>
    /// The tag kit DressKey hangs on an identity's key: the door-face fob when its kit is in the build and it is on (StairFobKit
    /// for the stair key's desk fob, DoorFobKit for the door key), else the identity's own tag (FrontRoomsKeyIdentity.TagKit).
    /// The kits are looked for quietly: no missing-model warning while they are not in the build.
    /// </summary>
    public static string TagKitFor(FrontRoomsKeyIdentity id)
    {
        if (id.deskFob && DoorFaceStairFobOn && FrontRoomsKitLibrary.Has(StairFobKit, true)) return StairFobKit;
        if (id.doorFob && DoorFaceDoorFobOn && FrontRoomsKitLibrary.Has(DoorFobKit, true)) return DoorFobKit;
        return id.TagKit;
    }

    /// <summary>Door face: a door-face fob kit (StairFobKit, DoorFobKit): no floor token, DoorFaceRestScale at rest, hung face-on
    /// to the room in front of its key (FrontRoomsKeyAssembly).</summary>
    public static bool IsDoorFaceFob(string tagKit) => tagKit == StairFobKit || tagKit == DoorFobKit;

    // The blank for an identity (FrontRoomsKeyIdentity.KeyKit), or the zone blank when that kit is not in the build.
    static string BlankFor(FrontRoomsKeyIdentity id)
    {
        var kit = id.KeyKit;
        return kit != KeyKit && !FrontRoomsKitLibrary.Has(kit) ? KeyKit : kit;
    }

    /// <summary>Tools and tests: DressKey builds nothing and returns null (the map's cube key).</summary>
    public static bool DisableKeyDressForTools { get; set; }

    /// <summary>The map asks before it builds a key root (SpawnKey): false keeps today's cube key and no extra object.</summary>
    public static bool KeyDressWanted => !DisableKeyDressForTools && DressAllowed && FrontRoomsKitLibrary.Has(KeyKit);

    /// <summary>
    /// Dress a zone key on the map's root (unscaled; a hung key's root is the host's hook pose, a lying key's root is on
    /// the surface, +Z = the support's front). Returns the assembly, or null when a kit is missing.
    /// </summary>
    public static FrontRoomsKeyAssembly DressKey(Transform root, FrontRoomsKeyIdentity id, KeyPlacement placement, bool trigger)
    {
        if (DisableKeyDressForTools || !DressAllowed || root == null) return null;
        var tagKit = TagKitFor(id);
        var keyKit = BlankFor(id);
        if (!FrontRoomsKitLibrary.Has(keyKit) || !FrontRoomsKitLibrary.Has(KeyRingKit) || !FrontRoomsKitLibrary.Has(tagKit)) return null;
        GameObject keyGo = null, ringGo = null, tagGo = null;
        FrontRoomsKeyAssembly assembly = null;
        try
        {
            keyGo = KeyParts.Spawn(keyKit, root, KeyPartLabel);
            ringGo = KeyParts.Spawn(KeyRingKit, root, KeyRingLabel);
            tagGo = KeyParts.Spawn(tagKit, root, KeyTagLabel);
            var doorFace = IsDoorFaceFob(tagKit);
            // Door face (12-09): a door-face fob at DoorFaceRestScale at rest, its own size in the hand and in a lock.
            if (doorFace) tagGo.transform.localScale = Vector3.one * DoorFaceRestScale;
            // The station's desk fob (30L S11): the white long tag at 1.5x at rest; the assembly brings it to its own size in
            // the hand and in a lock (KP-1 swap, unlock shot). Its hole is its origin, so it still hangs from the ring.
            else if (id.deskFob) tagGo.transform.localScale = Vector3.one * FrontRoomsKeyIdentity.DeskFobScale;
            // TWO-KEYS (option C): the door fob, a 76 mm disc at rest, its own size in the hand and in a lock (as the desk fob).
            else if (id.doorFob) tagGo.transform.localScale = Vector3.one * FrontRoomsKeyIdentity.DoorFobScale;
            // Door face: a door-face fob prints no floor token (Q2 a; it has no Prop_KeyTagNo slot); the stair fob's window takes
            // the EXIT's own STAIR A plate.
            if (doorFace) DressDoorFace(tagGo, tagKit);
            else SetTagToken(tagGo, id);
            assembly = root.gameObject.AddComponent<FrontRoomsKeyAssembly>();
            assembly.Init(id, keyGo.transform, ringGo.transform, tagGo.transform, tagKit);
            HookFloorToken();
            var pose = placement == KeyPlacement.HostHung ? KeyPose.Hung : placement == KeyPlacement.SurfaceOverEdge ? KeyPose.OverEdge : KeyPose.Flat;
            assembly.PoseRest(pose, Quaternion.identity);
            if (trigger) assembly.AddTrigger();
            return assembly;
        }
        catch
        {
            if (assembly != null) DoorParts.Kill(assembly);
            DoorParts.Kill(keyGo);
            DoorParts.Kill(ringGo);
            DoorParts.Kill(tagGo);
            throw;
        }
    }

    /// <summary>
    /// A key host for a module key spot (case A, 10_spec §4.3): Kit_KeyHookBoard ("key rack"), Kit_KeyCabinet or Kit_KeyHook,
    /// spawned at the spot (floor level, its back on the wall, its front along the yaw), label "Key host (kit)". keyHook =
    /// the world pose of the host's default hook (sidecar keyHostDefault, else "key_hook"), rotation = the host's (+Z room).
    /// Null when the kit is missing.
    /// </summary>
    public static Transform DressKeyHost(Transform chunkRoot, string hostKit, Vector3 localPos, float yaw, out Pose keyHook)
    {
        keyHook = new Pose(chunkRoot != null ? chunkRoot.TransformPoint(localPos) : localPos, Quaternion.identity);
        if (DisableKeyDressForTools || !DressAllowed || chunkRoot == null || string.IsNullOrEmpty(hostKit) || !FrontRoomsKitLibrary.Has(hostKit)) return null;
        var host = DoorParts.Spawn(hostKit, chunkRoot, localPos, Quaternion.Euler(0f, yaw, 0f), Vector3.one, KeyHostLabel);
        // The rack's and the cabinet's hook labels are printed numbers too (cells 01-24): blank paper while the type is held.
        if (!ShowKitType) DoorParts.SetAtlasCell(host, "Prop_KeyTagNo", "Prop_Paper", 10, 10, FrontRoomsKeyIdentity.BlankCell, true);
        var info = FrontRoomsKitLibrary.GetInfo(hostKit);
        var hook = Vector3.zero;
        if (info != null && !info.TryAnchor("key_hook", out hook)) hook = new Vector3(0f, 1.476f, .018f);
        keyHook = new Pose(host.transform.TransformPoint(hook), host.transform.rotation);
        return host.transform;
    }

    static bool plateSlotWarned;

    // Door face: the stair fob's window takes the EXIT's own STAIR A plate (FrontRoomsKeyFobPlate holds the set and lets it go with
    // the tag). The door fob's face stays as modelled (blank) until Red's SECURITY is in its kit.
    static void DressDoorFace(GameObject tag, string tagKit)
    {
        if (tagKit != StairFobKit) return;
        if (FrontRoomsKeyFobPlate.Attach(tag, StairFobPlateSlot, FrontRoomsStairSigns.Plate.LetterA) != null || plateSlotWarned) return;
        plateSlotWarned = true;
        Debug.LogWarning("[FrontRooms] " + tagKit + ": no STAIR A plate on its window (no " + StairFobPlateSlot + " slot, or the plate set is missing)");
    }

    /// <summary>The unlock shot's key (contract M4): a transient assembly with no trigger, on the Default layer.</summary>
    public static FrontRoomsKeyAssembly DressShotKey(Transform parent, FrontRoomsKeyIdentity id)
    {
        if (DisableKeyDressForTools || !DressAllowed) return null;
        var root = new GameObject("Key (unlock shot)").transform;
        if (parent != null) root.SetParent(parent, false);
        var assembly = DressKey(root, id, KeyPlacement.Surface, false);
        if (assembly == null) DoorParts.Kill(root.gameObject);
        return assembly;
    }

    static class KeyParts
    {
        internal static GameObject Spawn(string kit, Transform root, string label)
        {
            var go = FrontRoomsKitLibrary.Spawn(kit, root, Vector3.zero, Quaternion.identity, Vector3.one, false, label, false);
            if (go == null) throw new InvalidOperationException("key kit missing: " + kit);
            foreach (var c in go.GetComponentsInChildren<Collider>(true)) DoorParts.Kill(c);
            var blank = kit == KeyKit || kit == FrontRoomsKeyIdentity.DoorKeyKit || kit == FrontRoomsKeyIdentity.StairKeyKit;
            DoorParts.Remap(go, false, blank);
            if (kit == FrontRoomsKeyIdentity.StairKeyKit) SatinNickel(go);
            return go;
        }

        // TWO-KEYS: the nickel blank's mirror slot to satin (all LODs); a missing surface leaves it as it is.
        static Material satinNickel;
        static bool nickelLooked;

        static void SatinNickel(GameObject go)
        {
            if (!nickelLooked)
            {
                nickelLooked = true;
                satinNickel = FrontRoomsSurfaces.TryGet(KeyNickelTo);
            }
            if (satinNickel == null) return;
            foreach (var r in go.GetComponentsInChildren<Renderer>(true))
            {
                var mats = r.sharedMaterials;
                var changed = false;
                for (var i = 0; i < mats.Length; i++)
                    if (mats[i] != null && mats[i].name == KeyNickelFrom) { mats[i] = satinNickel; changed = true; }
                if (changed) r.sharedMaterials = mats;
            }
        }
    }
}
