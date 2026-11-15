using System.IO;
using UnityEditor;
using UnityEditor.Build;
using UnityEditor.Build.Reporting;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Build step of the shader prewarm (line shader_prewarm): every player build says in its log which collection the
/// player will warm at boot, or warns that there is none for this platform and API (that player then builds each
/// pipeline on first use: hitches at the first door, lamp or room). Collections live in Assets/Resources/ShaderPrewarm/
/// as [Platform]_[API].graphicsstate (OSX_Metal, IOS_Metal, ...); Resources ships them, FrontRoomsShaderPrewarm picks
/// the one for the device. A development build of a platform without one traces itself (see FrontRoomsShaderPrewarm).
/// ASCII only, no tuples.
/// </summary>
sealed class FrontRoomsShaderPrewarmBuild : IPreprocessBuildWithReport
{
    public int callbackOrder { get { return 0; } }

    public void OnPreprocessBuild(BuildReport report)
    {
        var target = report.summary.platform;
        var apis = PlayerSettings.GetGraphicsAPIs(target);
        var device = apis != null && apis.Length > 0 ? apis[0] : GraphicsDeviceType.Null;
        var name = FrontRoomsShaderPrewarm.NameFor(PlatformOf(target), device);
        var path = FrontRoomsShaderPrecompile.ProjectFolder + "/" + name + ".graphicsstate";
        var collection = AssetDatabase.LoadAssetAtPath<GraphicsStateCollection>(path);
        if (collection == null)
        {
            Debug.LogWarning("[FrontRooms] SHADERS - build " + target + " (" + device + "): no " + path
                + ". This player builds each shader pipeline on first use (a hitch at the first door, lamp or room). A development build of it traces itself to persistentDataPath/ShaderPrewarm; ship that file under this name.");
            return;
        }
        Debug.Log("[FrontRooms] SHADERS - build " + target + " (" + device + "): the player warms " + path + " at boot: "
            + collection.variantCount + " variants, " + collection.totalGraphicsStateCount + " pipeline states, traced on "
            + collection.runtimePlatform + "/" + collection.graphicsDeviceType + ", file of " + File.GetLastWriteTime(path).ToString("yyyy-MM-dd HH:mm"));
    }

    static RuntimePlatform PlatformOf(BuildTarget target)
    {
        switch (target)
        {
            case BuildTarget.StandaloneOSX: return RuntimePlatform.OSXPlayer;
            case BuildTarget.iOS: return RuntimePlatform.IPhonePlayer;
            case BuildTarget.StandaloneWindows:
            case BuildTarget.StandaloneWindows64: return RuntimePlatform.WindowsPlayer;
            case BuildTarget.StandaloneLinux64: return RuntimePlatform.LinuxPlayer;
            case BuildTarget.Android: return RuntimePlatform.Android;
            case BuildTarget.WebGL: return RuntimePlatform.WebGLPlayer;
            default: return Application.platform;
        }
    }
}
