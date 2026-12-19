using UnityEngine;

/// <summary>
/// Marks a Kit_OfficeDesk whose knee space FrontRoomsHideDress.DeskKnee has dressed for hiding (the 12-17 round, 躲藏): the knee
/// space in the desk's local frame. FrontRoomsHideDress.KneeOf reads it; a second DeskKnee on the same desk moves nothing.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsHideKnee : MonoBehaviour
{
    /// <summary>The knee space, desk-local (x across, y up, z to the user's side; the opening at +Z).</summary>
    public Bounds Knee;
}
