using System.Collections.Generic;
using UnityEngine;

/// <summary>
/// Hide-spot dressing (the 12-17 round, for 躲藏: the hiding logic is theirs, the look of the spots is ours). Closet: the office closet
/// at a planned spot (FrontRoomsHideCloset).
/// DeskKnee: a Kit_OfficeDesk's knee space made clear to hide in: the chair rolled out of it and turned aside, anything standing in
/// it (a bin, a carton) moved out to the desk's open end, and (by default) the desk's one solid collider replaced by its real parts
/// (the top, the pedestal, the modesty panel, the four legs, the front apron), so a crouched player fits under it. The knee space of
/// the kit (Tools/Blender/frontrooms_kit/assets/office_desk.py: the 30" x 60" steel-frame desk, its pedestal at the user's right,
/// the modesty panel at the back) is 0.99 m wide, 0.66 m deep and 0.666 m clear under the apron; <see cref="OfficeDeskKnee"/> is
/// it in the desk's local frame (front = +Z), returned for the hiding session's camera and trigger. Nothing here moves while it is
/// seen: call it when the spot is built (a room's dressing), not in view. Works outside Play too (a chunk built for a capture).
/// </summary>
public static class FrontRoomsHideDress
{
    public const string OfficeDeskKit = "Kit_OfficeDesk";
    /// <summary>Kit_OfficeDesk's knee space, desk-local (x across, y up, z to the user's side).</summary>
    public static readonly Bounds OfficeDeskKnee = new Bounds(new Vector3(.197f, .333f, .0255f), new Vector3(.99f, .666f, .711f));
    /// <summary>Where a chair in front of the knee rolls to: this much further out (m) and turned (degrees).</summary>
    public const float ChairOut = .55f, ChairTurn = 35f;

    // the desk's parts as colliders, desk-local (Blender X -> -x, Y -> -z, Z -> y; office_desk.py's numbers)
    static readonly Vector3[] PartCentres =
    {
        new Vector3(0f, .725f, 0f),            // top slab
        new Vector3(-.492f, .355f, .071f),     // pedestal
        new Vector3(0f, .496f, -.333f),        // modesty panel
        new Vector3(.712f, .363f, .331f), new Vector3(-.712f, .363f, .331f),
        new Vector3(.712f, .363f, -.331f), new Vector3(-.712f, .363f, -.331f),   // legs
        new Vector3(.197f, .688f, .327f),      // front apron over the knee
    };
    static readonly Vector3[] PartSizes =
    {
        new Vector3(1.524f, .03f, .762f),
        new Vector3(.38f, .71f, .56f),
        new Vector3(1.42f, .33f, .02f),
        new Vector3(.04f, .71f, .04f), new Vector3(.04f, .71f, .04f), new Vector3(.04f, .71f, .04f), new Vector3(.04f, .71f, .04f),
        new Vector3(.99f, .045f, .025f),
    };

    /// <summary>
    /// Clear <paramref name="officeDesk"/>'s knee space (chairs out and turned, things standing in it moved to the desk's open end) and,
    /// with <paramref name="openCollider"/>, give the desk its real parts as colliders. Returns the knee space, desk-local (the kit's
    /// own frame: transform.TransformPoint maps it to world). Safe to call again: a dressed desk (FrontRoomsHideKnee) is left as it is.
    /// </summary>
    public static Bounds DeskKnee(GameObject officeDesk, bool openCollider = true)
    {
        if (officeDesk == null) return OfficeDeskKnee;
        // dressed already (a chunk read again): nothing moves twice
        if (officeDesk.TryGetComponent<FrontRoomsHideKnee>(out var done)) return done.Knee;
        var desk = officeDesk.transform;
        var knee = OfficeDeskKnee;
        // the knee and the space in front of it (where a chair stands), world, as a desk-oriented box
        var front = new Bounds(knee.center + new Vector3(0f, 0f, .5f), knee.size + new Vector3(.2f, .5f, .6f));
        var parent = desk.parent;
        var moved = new List<Transform>();
        if (parent != null)
        {
            for (var i = 0; i < parent.childCount; i++)
            {
                var t = parent.GetChild(i);
                if (t == desk || !t.gameObject.activeInHierarchy) continue;
                var local = desk.InverseTransformPoint(t.position);
                var isChair = t.name.Contains("Chair") || t.name.Contains("Stool");
                if (isChair && front.Contains(new Vector3(local.x, front.center.y, local.z)))
                {
                    // roll it out and turn it, as someone pushed back from the desk and left
                    var outDir = desk.TransformDirection(Vector3.forward);
                    t.position += outDir * ChairOut;
                    t.rotation = Quaternion.AngleAxis(ChairTurn, Vector3.up) * t.rotation;
                    moved.Add(t);
                    continue;
                }
                if (!isChair && knee.Contains(new Vector3(local.x, knee.center.y, local.z)) && Height(t) < .7f)
                {
                    // out to the open end (the user's left, +x) beside the desk
                    var to = new Vector3(knee.max.x + .22f, local.y, Mathf.Clamp(local.z, knee.min.z + .1f, knee.max.z - .1f));
                    t.position = desk.TransformPoint(to);
                    moved.Add(t);
                }
            }
        }
        if (openCollider) OpenColliders(officeDesk);
        Physics.SyncTransforms();
        officeDesk.AddComponent<FrontRoomsHideKnee>().Knee = knee;
        return knee;
    }

    /// <summary>The knee space of a desk DeskKnee has dressed (desk-local), or null when it is not dressed.</summary>
    public static Bounds? KneeOf(Transform desk) =>
        desk != null && desk.TryGetComponent<FrontRoomsHideKnee>(out var k) ? k.Knee : (Bounds?)null;

    // Destroy is refused outside Play (躲藏's capture rows dress chunks in edit mode): there it goes at once
    static void Kill(Object o)
    {
        if (o == null) return;
        if (Application.isPlaying) Object.Destroy(o);
        else Object.DestroyImmediate(o);
    }

    static float Height(Transform t)
    {
        var rs = t.GetComponentsInChildren<Renderer>();
        if (rs.Length == 0) return 0f;
        var b = rs[0].bounds;
        for (var i = 1; i < rs.Length; i++) b.Encapsulate(rs[i].bounds);
        return b.size.y;
    }

    /// <summary>
    /// The office closet at a planned spot's Doorway (FrontRoomsHideSpot.Doorway: the middle of its front at floor height, facing out):
    /// FrontRoomsHideCloset.Build with FrontRoomsHideSpots' size (1.0 m along the wall, 2.1 m tall, 0.7 m deep). Its door starts ajar.
    /// </summary>
    public static FrontRoomsHideCloset Closet(Transform parent, Pose doorway, float width = 1f, float height = 2.1f, float depth = .7f) =>
        FrontRoomsHideCloset.Build(parent, doorway, width, height, depth);

    /// <summary>The desk's single solid box swapped for its parts (top, pedestal, modesty panel, legs, apron), so the knee is open.</summary>
    public static void OpenColliders(GameObject officeDesk)
    {
        if (officeDesk == null) return;
        foreach (var c in officeDesk.GetComponents<BoxCollider>()) Kill(c);
        var holder = officeDesk.transform.Find("desk parts (colliders)");
        if (holder != null) Kill(holder.gameObject);
        var go = new GameObject("desk parts (colliders)");
        go.layer = officeDesk.layer;
        go.transform.SetParent(officeDesk.transform, false);
        for (var i = 0; i < PartCentres.Length; i++)
        {
            var b = go.AddComponent<BoxCollider>();
            b.center = PartCentres[i];
            b.size = PartSizes[i];
        }
    }
}
