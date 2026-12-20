using UnityEngine;

/// <summary>
/// A picture-only layer the camera rig asks once per Tick, after the shots and before the offsets, kicks and shake, that may hold a
/// pose for as long as it likes (the hide camera, FrontRoomsHideCamera; research/hide_animation/10_aaa_reference.md 3.2-3.4). It adds
/// to the composed pose and FOV, may hold the look (never at Camera motion Off) and may move the world clamp's origin to where the
/// camera was last frame. Gameplay still reads BaseEye only. The rig holds at most one (FrontRoomsCameraRig.HeldLayer).
/// </summary>
public interface IFrontRoomsHeldLayer
{
    /// <summary>Add this frame's layer to the composed pose (world) and FOV (degrees). clampFrom comes in as BaseEye's position.
    /// True: the layer acted this frame (its clamp origin, ignores and look hold apply).</summary>
    bool Apply(float dt, float motion, Pose baseEye, bool inShot, ref Vector3 position, ref Quaternion rotation, ref float fov,
        ref Vector3 clampFrom, ref bool lockLook);
    /// <summary>Asked only inside the rig's own clamp while the layer acted: a collider the clamp passes by.</summary>
    bool ClampIgnores(Collider collider);
    /// <summary>Where the camera went this frame (after the clamp) and whether the layer acted.</summary>
    void Rendered(bool applied, Vector3 position);
    /// <summary>Drop everything at once (the rig's ResetLayers).</summary>
    void Reset();
}
