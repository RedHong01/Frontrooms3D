#if UNITY_IOS
using System.IO;
using UnityEditor;
using UnityEditor.Callbacks;
using UnityEditor.iOS.Xcode;

/// <summary>
/// iPhone and iPad builds share the game's Documents folder (Application.persistentDataPath on iOS), where
/// FrontRooms3DGame.SaveEvents writes each run's events-*.csv (floors, keys, the Relay, the wall arrows, the lost watch's
/// stages). Red, 2026-12-09 (the interaction line's chat): open the logs, so that a playtest's logs can be copied off the device.
/// - UIFileSharingEnabled: the folder shows in Finder on a Mac the device is connected to (the device's Files tab).
/// - LSSupportsOpeningDocumentsInPlace: it shows in the Files app on the device (On My iPhone / On My iPad, FRONTROOMSSS),
///   from where a file can be shared or AirDropped.
/// An update keeps the app's container, so the logs an earlier build wrote show up too once a build with these keys is
/// installed over it (so long as the app was not deleted). Every iOS build carries them: TestFlight and the store are one
/// binary. The folder holds only run logs (and a development player's ShaderPrewarm traces); settings live in PlayerPrefs.
/// Runs after FrontRoomsLaunchScreen's step (50), which also edits Info.plist. ASCII; no tuples.
/// </summary>
public static class FrontRoomsIOSFileSharing
{
    [PostProcessBuild(60)]
    public static void OnPostprocessBuild(BuildTarget target, string pathToBuiltProject)
    {
        if (target != BuildTarget.iOS) return;
        var plistPath = Path.Combine(pathToBuiltProject, "Info.plist");
        var plist = new PlistDocument();
        plist.ReadFromFile(plistPath);
        plist.root.SetBoolean("UIFileSharingEnabled", true);
        plist.root.SetBoolean("LSSupportsOpeningDocumentsInPlace", true);
        plist.WriteToFile(plistPath);
    }
}
#endif
