using System;
using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// A door that a player cannot open by default (game visual, stream_feedback 2026-11-12). Red, 18:18:31 in the game visual chat:
/// the doors a player cannot enter should, with the interaction design line, "shake but not open, the same as trying the basement door without its key";
/// and 18:46:29 in the interaction design line's chat (plain user turn, read from their transcript by the parent): the plan is agreed with the interaction design line,
/// exactly the keyless basement door's reaction, "and these should not be called fake doors but any door that does not open by
/// default". So this is not a prop rule: any non-map door object that never opens carries it (the map's own locked doors rattle
/// through FrontRoomsMapWorld as before).
///
/// This component is the render side (game visual) of the map's registered locked door (the level design line's API, landed 2026-11-12 20:20:
/// FrontRoomsMapWorld.ILockedDoor, RegisterLockedDoor): the collider that both the game's USE ray (FrontRooms3DGame.AimCast: every
/// layer, triggers ignored) and the player's capsule meet, registered with the map when the door is made (unregistered when it goes);
/// the lock point the noise and the camera jolt come from; and the leaf's own rattle, the map's locked rattle on a leaf that cannot
/// swing (two jolts on FrontRoomsShotTimings.Rattle's beats, 2 mm and 0.3 deg about its hinge, the knob's 40 degree turn and its
/// return). The reaction is the map's: USE, or the body walking into it (one rattle per approach), reaches its RattleLockedDoor,
/// which raises what a keyless locked door raises (the camera's two jolts, the sound design line's locked rattle, the Relay's noise
/// at the lock, the phone's two ticks, the HUD's LOCKED) and then calls Rattle. It never opens.
///
/// Render-only but its collider; no allocation once a door is built; ASCII, no tuples.
/// </summary>
[AddComponentMenu("")]
[DisallowMultipleComponent]
public sealed class FrontRoomsLockedDoor : MonoBehaviour, FrontRoomsMapWorld.ILockedDoor
{
    /// <summary>The words a locked door with no key shows (the map's prompt for a registered locked door).</summary>
    public const string Prompt = FrontRoomsMapWorld.LockedDoorPrompt;

    static readonly List<FrontRoomsLockedDoor> all = new List<FrontRoomsLockedDoor>();

    /// <summary>Every locked door standing now (built and not destroyed; its object may be inactive).</summary>
    public static IReadOnlyList<FrontRoomsLockedDoor> All => all;

    /// <summary>Raised by Rattle (after the leaf starts): the door and its lock point. For tools and the sound line's checks; the
    /// game's reaction does not need it (its entry point calls Rattle).</summary>
    public static event Action<FrontRoomsLockedDoor, Vector3> Rattled;

    // Play Mode without a domain reload keeps statics: start each session empty.
    [RuntimeInitializeOnLoadMethod(RuntimeInitializeLoadType.SubsystemRegistration)]
    static void ResetStatics()
    {
        all.Clear();
        Rattled = null;
    }

    /// <summary>What the door is (the side doors' faces: electrical, staff, stencil; free text, for logs).</summary>
    public string Kind { get; private set; } = "";

    Transform leaf, knob, lockAnchor;
    BoxCollider box;
    Vector3 leafHome;
    Quaternion leafHomeRot, knobHome;
    // The door's frame (+X the face toward the player, +Y up, Z along the leaf, the hinge axis on the origin) in the leaf
    // transform's space: identity for the RN-K kits, a quarter turn about Y for a FrontRoomsDoubleDoorKit leaf (AttachPairLeaf).
    Quaternion frame = Quaternion.identity, frameInv = Quaternion.identity;
    // The hinge axis's point in the leaf transform's space (the turn's centre): its origin for the RN-K kits and the pair's
    // carriers, the kit's "hinge" anchor for AttachKit.
    Vector3 hingeLocal;
    float clock = -1f, pushSign = 1f, latchSign = 1f;
    // The leaf's face toward the player and the leaf's extent along the door's frame (z along the leaf), for the lock point.
    float faceX, z0, z1;

    /// <summary>
    /// Makes <paramref name="leafKit"/> (a door leaf kit spawned shut, its root on the hinge axis, +Z from the hinge to the latch,
    /// +X its S face, toward the player) a locked door: a box collider over the leaf (<paramref name="leafMin"/> /
    /// <paramref name="leafMax"/> in the leaf's space, the kit's bounds), the knob that turns when it is tried (may be null), the lock
    /// point (the escutcheon on the player's face; may be null: then the knob, else the leaf's centre at 1 m). Returns the component.
    /// </summary>
    public static FrontRoomsLockedDoor Attach(GameObject leafKit, Vector3 leafMin, Vector3 leafMax, Transform knob, Transform lockAnchor, string kind)
    {
        return Attach(leafKit, Quaternion.identity, leafMin, leafMax, knob, lockAnchor, kind, .001f);
    }

    /// <summary>
    /// The same for any leaf: <paramref name="frame"/> turns the door's frame (+X the face toward the player, +Y up, Z along the
    /// leaf, the hinge axis on the origin; a turn about Y only) into <paramref name="leafKit"/>'s own space;
    /// <paramref name="leafMin"/> / <paramref name="leafMax"/> are the leaf's bounds in the door's frame; the box stands
    /// <paramref name="proud"/> in front of the face (at least 1 mm: enough to stand before any hardware collider the ray could
    /// meet first). A second call on the same leaf keeps the first door.
    /// </summary>
    public static FrontRoomsLockedDoor Attach(GameObject leafKit, Quaternion frame, Vector3 leafMin, Vector3 leafMax, Transform knob, Transform lockAnchor, string kind, float proud)
    {
        if (leafKit == null) return null;
        var door = leafKit.GetComponent<FrontRoomsLockedDoor>();
        if (door != null && door.box != null) return door;
        if (door == null) door = leafKit.AddComponent<FrontRoomsLockedDoor>();
        door.Kind = kind ?? "";
        door.leaf = leafKit.transform;
        door.knob = knob;
        door.lockAnchor = lockAnchor != null ? lockAnchor : knob;
        door.frame = frame;
        door.frameInv = Quaternion.Inverse(frame);
        door.faceX = leafMax.x;
        door.z0 = Mathf.Min(leafMin.z, leafMax.z);
        door.z1 = Mathf.Max(leafMin.z, leafMax.z);
        // The latch edge is the end of the leaf away from the hinge axis (z 0): its side gives the turn's sign (Update).
        door.latchSign = door.z0 + door.z1 >= 0f ? 1f : -1f;
        // The box on its own child, so the leaf kit's LOD renderers and its other parts keep their layers and colliders.
        var holder = new GameObject("locked door collider");
        holder.transform.SetParent(door.leaf, false);
        holder.transform.localRotation = frame;
        holder.layer = leafKit.layer;
        door.box = holder.AddComponent<BoxCollider>();
        // Proud of the leaf's face, so the USE ray meets the door before the wall it stands in.
        var min = new Vector3(leafMin.x, Mathf.Max(0f, leafMin.y), door.z0);
        var max = new Vector3(leafMax.x + Mathf.Max(.001f, proud), leafMax.y, door.z1);
        door.box.center = (min + max) * .5f;
        door.box.size = max - min;
        door.Register();
        door.enabled = false;
        return door;
    }

    /// <summary>
    /// A shut leaf of a FrontRoomsDoubleDoorKit pair made a locked door (Red 2026-11-12 18:46:29: any door that does not open by
    /// default): <paramref name="carrier"/> is the pair's Carrier(<paramref name="hand"/>) (origin on the hinge edge and the leaf's
    /// centre plane; the leaf runs along -hand x; its +Z face toward the player: the stream's start door seen from the map once it
    /// is shut for good, the station's static entrance seen from the room). No knob (push plates): the lock point is the push
    /// plate's centre by the meeting stile; the box stands 56 mm proud, before the pulls' 45 mm colliders (6 mm off the face).
    /// </summary>
    public static FrontRoomsLockedDoor AttachPairLeaf(Transform carrier, int hand, string kind)
    {
        if (carrier == null) return null;
        hand = hand < 0 ? -1 : 1;
        const float t = FrontRoomsDoubleDoorKit.LeafThickness;
        const float w = FrontRoomsDoubleDoorKit.LeafWidth;
        // The door's +X is the carrier's +Z and its +Z the carrier's -X (a quarter turn about Y): door z = -carrier x, so the
        // leaf (carrier x 0 .. -hand w) runs over door z 0 .. hand w.
        var frame = Quaternion.Euler(0f, -90f, 0f);
        var min = new Vector3(-t * .5f, FrontRoomsDoubleDoorKit.LeafBottom, Mathf.Min(0f, hand * w));
        var max = new Vector3(t * .5f, FrontRoomsDoubleDoorKit.LeafBottom + FrontRoomsDoubleDoorKit.LeafHeight, Mathf.Max(0f, hand * w));
        var existing = carrier.GetComponent<FrontRoomsLockedDoor>();
        if (existing != null && existing.box != null) return existing;
        var anchor = new GameObject("locked door lock point").transform;
        anchor.SetParent(carrier, false);
        var plate = w - FrontRoomsDoubleDoorKit.PushPlateEdge - FrontRoomsDoubleDoorKit.PushPlateWidth * .5f;
        anchor.localPosition = new Vector3(-hand * plate, FrontRoomsDoubleDoorKit.PushPlateCentreY, t * .5f);
        return Attach(carrier.gameObject, frame, min, max, null, anchor, kind, .056f);
    }

    /// <summary>
    /// Any door kit spawned shut, from its sidecar (FrontRoomsKitLibrary.GetInfo(<paramref name="kitName"/>): the bounds, the
    /// "hinge" anchor as the turn's centre, the lock point from the first of "hasp", "escutcheon_s", "lock", "latch" it has, else
    /// the face's middle at 1 m): <paramref name="towardPlayer"/> (world) picks the kit's face the player meets (its nearest
    /// horizontal axis). One call on a decorative door that never opens (set dressing, the structures scenes, the museum).
    /// </summary>
    public static FrontRoomsLockedDoor AttachKit(GameObject leafKit, string kitName, Vector3 towardPlayer, Transform knob, string kind)
    {
        if (leafKit == null) return null;
        var existing = leafKit.GetComponent<FrontRoomsLockedDoor>();
        if (existing != null && existing.box != null) return existing;
        var info = FrontRoomsKitLibrary.GetInfo(kitName);
        if (info == null) return null;
        var t = leafKit.transform;
        var local = t.InverseTransformDirection(towardPlayer);
        local.y = 0f;
        Vector3 n;
        if (Mathf.Abs(local.x) >= Mathf.Abs(local.z)) n = local.x >= 0f ? Vector3.right : Vector3.left;
        else n = local.z >= 0f ? Vector3.forward : Vector3.back;
        // The door's frame: +X the face toward the player, +Y up, +Z = X cross Y (a turn about Y).
        var frame = Quaternion.LookRotation(Vector3.Cross(n, Vector3.up), Vector3.up);
        var inv = Quaternion.Inverse(frame);
        var lo = new Vector3(float.MaxValue, float.MaxValue, float.MaxValue);
        var hi = new Vector3(float.MinValue, float.MinValue, float.MinValue);
        for (var i = 0; i < 8; i++)
        {
            var c = new Vector3((i & 1) == 0 ? info.Min.x : info.Max.x, (i & 2) == 0 ? info.Min.y : info.Max.y, (i & 4) == 0 ? info.Min.z : info.Max.z);
            var d = inv * c;
            lo = Vector3.Min(lo, d);
            hi = Vector3.Max(hi, d);
        }
        Transform anchor = null;
        string[] lockNames = { "hasp", "escutcheon_s", "lock", "latch" };
        for (var i = 0; i < lockNames.Length && anchor == null; i++)
        {
            if (!info.TryAnchor(lockNames[i], out var at)) continue;
            anchor = new GameObject("locked door lock point").transform;
            anchor.SetParent(t, false);
            anchor.localPosition = at;
        }
        var door = Attach(leafKit, frame, lo, hi, knob, anchor, kind, .001f);
        if (door != null && info.TryAnchor("hinge", out var hinge))
        {
            door.hingeLocal = hinge;
            var h = inv * hinge;
            door.latchSign = (door.z0 + door.z1) * .5f - h.z >= 0f ? 1f : -1f;
        }
        return door;
    }

    /// <summary>The leaf is no locked door any more (a stream door the Relay broke): its box, lock point and the component go.</summary>
    public static void Detach(Transform leafKit)
    {
        var door = leafKit != null ? leafKit.GetComponent<FrontRoomsLockedDoor>() : null;
        if (door == null) return;
        door.Settle();
        door.Unregister();
        var parts = new List<GameObject>(2);
        if (door.box != null) parts.Add(door.box.gameObject);
        if (door.lockAnchor != null && door.lockAnchor.name == "locked door lock point") parts.Add(door.lockAnchor.gameObject);
        door.box = null;
        for (var i = 0; i < parts.Count; i++)
        {
            parts[i].SetActive(false);
            if (Application.isPlaying) Destroy(parts[i]);
            else DestroyImmediate(parts[i]);
        }
        if (Application.isPlaying) Destroy(door);
        else DestroyImmediate(door);
    }

    /// <summary>Where the try is heard and felt: the lock on the player's face (world).</summary>
    public Vector3 LockWorld
    {
        get
        {
            if (lockAnchor != null) return lockAnchor.position;
            return leaf != null ? leaf.TransformPoint(frame * new Vector3(faceX, 1f, (z0 + z1) * .5f)) : transform.position;
        }
    }

    /// <summary>FrontRoomsMapWorld.ILockedDoor: the lock on the trier's face (the leaves that never open stand in a wall: one face).</summary>
    public Vector3 LockPoint(Vector3 from) { return LockWorld; }

    /// <summary>The leaf's face normal toward the player (world).</summary>
    public Vector3 Normal => leaf != null ? leaf.TransformDirection(frame * Vector3.right) : transform.right;

    /// <summary>True while the leaf is still rattling from the last try.</summary>
    public bool Rattling => clock >= 0f;

    /// <summary>The collider the USE ray and the body meet.</summary>
    public Collider Collider => box;

    /// <summary>The leaf rattles (render only): pulled toward <paramref name="from"/>'s side against the lock twice and let go,
    /// the knob turned 40 degrees and back. A try during a rattle starts it again.</summary>
    public void Rattle(Vector3 from)
    {
        if (leaf == null) return;
        // The pose it returns to is the one it has now (a stream leaf's carrier may have been re-placed since it was attached);
        // a try during a rattle keeps the first pose.
        if (clock < 0f)
        {
            leafHome = leaf.localPosition;
            leafHomeRot = leaf.localRotation;
            if (knob != null) knobHome = knob.localRotation;
        }
        // The leaf comes toward the trier: a leaf standing in a wall cannot go the other way, and a double-acting leaf does both.
        pushSign = 1f;
        clock = 0f;
        enabled = true;
        Rattled?.Invoke(this, LockWorld);
    }

    /// <summary>The same without a trier's position.</summary>
    public void Rattle() { Rattle(LockWorld + Normal); }

    void Update()
    {
        if (clock < 0f) { enabled = false; return; }
        clock += Time.deltaTime;
        var k = 0f;
        k = Mathf.Max(k, JoltShape((clock - FrontRoomsShotTimings.Rattle.Jolt1) / FrontRoomsShotTimings.Rattle.JoltSpring));
        k = Mathf.Max(k, JoltShape((clock - FrontRoomsShotTimings.Rattle.Jolt2) / FrontRoomsShotTimings.Rattle.JoltSpring));
        // The leaf turns on its hinge (its root's Y axis), its latch edge away from the trier, and comes out, as the map's JoltLeaf
        // moves a leaf (0.3 deg, 2 mm).
        var turn = Quaternion.AngleAxis(-latchSign * pushSign * FrontRoomsShotTimings.Rattle.JoltDeg * k, Vector3.up);
        leaf.localRotation = leafHomeRot * turn;
        // About the hinge axis (hingeLocal stays where it was), then the 2 mm out along the face's normal.
        leaf.localPosition = leafHome + leafHomeRot * (hingeLocal - turn * hingeLocal)
            + leafHomeRot * (frame * (Vector3.right * (pushSign * FrontRoomsShotTimings.Rattle.JoltMetres * k)));
        if (knob != null)
        {
            // FrontRoomsDoorRig's rattle: 0 -> KnobDeg in 0.05 s, held to 0.20 s, home by 0.40 s (smoothstep), about the part's +Z.
            var t = clock;
            var u = t < KnobDown ? t / KnobDown : t < KnobHoldEnd ? 1f : t < KnobBackEnd ? 1f - (t - KnobHoldEnd) / (KnobBackEnd - KnobHoldEnd) : 0f;
            u = u * u * (3f - 2f * u);
            knob.localRotation = knobHome * Quaternion.AngleAxis(FrontRoomsShotTimings.Rattle.KnobDeg * u, Vector3.forward);
        }
        if (clock < Mathf.Max(FrontRoomsShotTimings.Rattle.Jolt2 + FrontRoomsShotTimings.Rattle.JoltSpring, KnobBackEnd)) return;
        Settle();
    }

    // Home: the pose the last rattle started from.
    void Settle()
    {
        if (clock >= 0f && leaf != null)
        {
            leaf.localRotation = leafHomeRot;
            leaf.localPosition = leafHome;
            if (knob != null) knob.localRotation = knobHome;
        }
        clock = -1f;
        enabled = false;
    }

    const float KnobDown = .05f, KnobHoldEnd = .20f, KnobBackEnd = .40f;

    // A jolt's size through its spring (0 to 1): out in the first fifth, then eased home (the map's JoltShape).
    static float JoltShape(float s)
    {
        if (s <= 0f || s >= 1f) return 0f;
        if (s < .2f) return s / .2f;
        var back = 1f - (s - .2f) / .8f;
        return back * back;
    }

    // The map's registry (the level design line's, landed 2026-11-12 20:20): from here USE, the body, the prompt, the HUD's kind and the guard are
    // the map's, its RattleLockedDoor calls Rattle.
    void Register()
    {
        if (!all.Contains(this)) all.Add(this);
        if (box != null) FrontRoomsMapWorld.RegisterLockedDoor(box, this);
    }

    void Unregister()
    {
        all.Remove(this);
        if (!ReferenceEquals(box, null)) FrontRoomsMapWorld.UnregisterLockedDoor(box);
    }

    void OnDestroy() { Unregister(); }
}
