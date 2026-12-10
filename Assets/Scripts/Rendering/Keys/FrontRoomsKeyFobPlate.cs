using UnityEngine;

/// <summary>
/// Door face (门脸; research/ui_key_icon/two_keys/40_door_face.md, pair 2; Red 2026-12-09 14:00:21 in 关卡设计's chat: "这个可以，并且
/// HUD上可以也把staira给做出来，如果太小可以只显示一个白色的横杠，同时前面警卫室的门的锁的钥匙扣可以直接上面写一个Security字样"; GO in the visual
/// brief, 12-09 14:3x): the stair key's fob (FrontRoomsInteractableKit.StairFobKit) has a 24 x 24 mm window that holds the EXIT's
/// own STAIR A plate (FrontRoomsStairSigns.Plate.LetterA), the 6 x 6 in plate the EXIT's maze face hangs at 1.524 m.
/// - The fob takes a reference on that same plate set and its window draws the set's own material, so it is that plate: the same
///   art, re-baked into the same material when the language changes (FrontRoomsStairSigns.Relocalize: 楼梯 A, ...), its textures
///   following when a bake behind the title ends, as the door's plate's do.
/// - The kit's insert carries the plate's slot (FrontRoomsStairKit.PlateName, Stair_Plate) with its UVs in the plate's metres
///   (0..0.1524 over the visible window; 3D建模's kit spec, W/structures_assets/key_fobs/world/request_3d_fob_kits.txt), so the
///   set's _TileSize (the plate's size) maps the whole plate onto the window, 1:1 at the plate's aspect. Every LOD's slot is set.
/// - The reference goes with the tag (OnDestroy, in edit mode too: tools dress keys there). A set that cannot be had (its art
///   missing: FrontRoomsStairSigns logs it) or a kit without the slot leaves the kit's own Stair_Plate and keeps no reference.
/// </summary>
[ExecuteAlways]
[DisallowMultipleComponent]
public sealed class FrontRoomsKeyFobPlate : MonoBehaviour
{
    FrontRoomsStairSigns.PlateSet set;

    /// <summary>The plate set the window shows (null: none bound).</summary>
    public FrontRoomsStairSigns.PlateSet Set => set;

    /// <summary>How many renderer slots show the plate (the insert on every LOD).</summary>
    public int Slots { get; private set; }

    /// <summary>
    /// Put a plate on every renderer slot named <paramref name="slot"/> under <paramref name="tag"/> (all LODs) and keep its
    /// reference until the tag goes. Returns the holder, or null (nothing changed, no reference kept) when the tag has no such
    /// slot or the set cannot be had.
    /// </summary>
    public static FrontRoomsKeyFobPlate Attach(GameObject tag, string slot, FrontRoomsStairSigns.Plate plate)
    {
        if (tag == null || string.IsNullOrEmpty(slot) || CountSlots(tag, slot) == 0) return null;
        var s = FrontRoomsStairSigns.Acquire(plate, 0);
        if (s == null) return null;
        if (s.material == null)
        {
            FrontRoomsStairSigns.Release(s);
            return null;
        }
        var holder = tag.GetComponent<FrontRoomsKeyFobPlate>();
        if (holder == null) holder = tag.AddComponent<FrontRoomsKeyFobPlate>();
        holder.Bind(s, slot);
        return holder;
    }

    // Each Acquire is one reference: a holder bound again lets its earlier one go first (the same set or another).
    void Bind(FrontRoomsStairSigns.PlateSet s, string slot)
    {
        if (set != null) FrontRoomsStairSigns.Release(set);
        set = s;
        var n = 0;
        foreach (var r in GetComponentsInChildren<Renderer>(true))
        {
            var mats = r.sharedMaterials;
            var changed = false;
            for (var i = 0; i < mats.Length; i++)
                if (mats[i] != null && mats[i].name == slot) { mats[i] = s.material; changed = true; n++; }
            if (changed) r.sharedMaterials = mats;
        }
        Slots = n;
    }

    static int CountSlots(GameObject tag, string slot)
    {
        var n = 0;
        foreach (var r in tag.GetComponentsInChildren<Renderer>(true))
            foreach (var m in r.sharedMaterials)
                if (m != null && m.name == slot) n++;
        return n;
    }

    void OnDestroy()
    {
        if (set != null) FrontRoomsStairSigns.Release(set);
        set = null;
    }
}
