using UnityEngine;

/// <summary>
/// The run log's frame hook and app-state listener (FrontRoomsRunLog, line telemetry). Made by the log itself at boot
/// on a hidden object that survives scene loads; never placed in a scene. Runs after the game's own Update.
/// </summary>
[AddComponentMenu("")]
[DisallowMultipleComponent]
[DefaultExecutionOrder(1000)]
public sealed class FrontRoomsRunLogHost : MonoBehaviour
{
    void Update() => FrontRoomsRunLog.Tick();
    void OnApplicationPause(bool paused) => FrontRoomsRunLog.AppPaused(paused);
    void OnApplicationQuit() => FrontRoomsRunLog.AppQuitting();
}
