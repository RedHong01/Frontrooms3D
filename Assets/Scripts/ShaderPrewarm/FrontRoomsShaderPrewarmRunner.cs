using UnityEngine;

/// <summary>
/// The per-frame tick and the pause/quit hooks of FrontRoomsShaderPrewarm: one hidden object made at boot, kept across
/// scene loads. It draws nothing and owns nothing else.
/// </summary>
[AddComponentMenu("")]
public sealed class FrontRoomsShaderPrewarmRunner : MonoBehaviour
{
    static FrontRoomsShaderPrewarmRunner instance;

    internal static void Ensure()
    {
        if (instance != null) return;
        var go = new GameObject("FrontRooms shader prewarm");
        go.hideFlags = HideFlags.HideInHierarchy | HideFlags.NotEditable;
        DontDestroyOnLoad(go);
        instance = go.AddComponent<FrontRoomsShaderPrewarmRunner>();
    }

    void LateUpdate()
    {
        FrontRoomsShaderPrewarm.Tick();
    }

    void OnApplicationPause(bool paused)
    {
        if (paused) FrontRoomsShaderPrewarm.OnPause();
    }

    void OnApplicationQuit()
    {
        FrontRoomsShaderPrewarm.OnQuit();
    }

    void OnDestroy()
    {
        if (instance == this) instance = null;
    }
}
