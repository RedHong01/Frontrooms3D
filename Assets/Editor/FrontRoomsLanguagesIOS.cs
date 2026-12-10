#if UNITY_IOS
using System.IO;
using UnityEditor;
using UnityEditor.Callbacks;
using UnityEditor.iOS.Xcode;

/// <summary>
/// iPhone and iPad builds declare the game's languages (line localization; Red 2026-12-09, decision L2 in
/// Documentation/research/localization/README.md section 10.7), so the App Store page can list them and iOS Settings offers a
/// language for the app. The list is FrontRoomsLanguage.All in its own order and codes (en, zh-Hans, ru, es, pt-BR, de, fr,
/// ja, ko, zh-Hant); English stays the development region. The game still takes its language from the device at a first
/// launch (FrontRoomsLanguage.FromDevice) and from the LANGUAGE row after. Before this step the Info.plist declared English
/// only (CFBundleDevelopmentRegion en, no CFBundleLocalizations). Runs after FrontRoomsLaunchScreen (50) and
/// FrontRoomsIOSFileSharing (60), which also edit Info.plist. ASCII; no tuples.
/// </summary>
public static class FrontRoomsLanguagesIOS
{
    [PostProcessBuild(70)]
    public static void OnPostprocessBuild(BuildTarget target, string pathToBuiltProject)
    {
        if (target != BuildTarget.iOS) return;
        var plistPath = Path.Combine(pathToBuiltProject, "Info.plist");
        var plist = new PlistDocument();
        plist.ReadFromFile(plistPath);
        plist.root.SetString("CFBundleDevelopmentRegion", "en");
        var languages = plist.root.CreateArray("CFBundleLocalizations");
        foreach (var language in FrontRoomsLanguage.All) languages.AddString(language.Code);
        plist.WriteToFile(plistPath);
    }
}
#endif
