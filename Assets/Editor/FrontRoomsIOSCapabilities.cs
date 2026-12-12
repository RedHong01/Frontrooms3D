#if UNITY_IOS
using System;
using System.IO;
using UnityEditor;
using UnityEditor.Callbacks;
using UnityEditor.iOS.Xcode;

/// <summary>
/// Apple build metadata for iPhone and iPad (rows H18 and H28 of Documentation/research/tech_art/50_handheld.md, on
/// Red's decision of 2026-12-10 16:00, all as recommended).
/// - Info.plist, every iOS build: LSApplicationCategoryType = public.app-category.games, LSSupportsGameMode = YES
///   (iOS 18.6 and later) and GCSupportsGameMode = YES (iOS 18.0 to 18.5), so the system runs the game in Game Mode.
/// - Entitlements, only when the build names them in FRONTROOMS_IOS_ENTITLEMENTS (a list of "memory", "sustained" or
///   "all"): com.apple.developer.kernel.increased-memory-limit (H18) and com.apple.developer.sustained-execution (H28).
///   Each needs its capability turned on for the App ID in Red's developer account first. The archive runs with
///   -allowProvisioningUpdates, so an entitlement the App ID lacks would fail signing or make Xcode change the App ID,
///   and that step is Red's: the variable stays unset until he has done it.
/// Runs after the launch screen (50), file sharing (60) and languages (70), which also edit Info.plist. ASCII; no tuples.
/// </summary>
public static class FrontRoomsIOSCapabilities
{
    const string EntitlementsVariable = "FRONTROOMS_IOS_ENTITLEMENTS";
    const string DefaultEntitlementsFile = "Unity-iPhone/FrontRooms.entitlements";

    [PostProcessBuild(80)]
    public static void OnPostprocessBuild(BuildTarget target, string pathToBuiltProject)
    {
        if (target != BuildTarget.iOS) return;

        var plistPath = Path.Combine(pathToBuiltProject, "Info.plist");
        var plist = new PlistDocument();
        plist.ReadFromFile(plistPath);
        plist.root.SetString("LSApplicationCategoryType", "public.app-category.games");
        plist.root.SetBoolean("LSSupportsGameMode", true);
        plist.root.SetBoolean("GCSupportsGameMode", true);
        plist.WriteToFile(plistPath);

        var wanted = (Environment.GetEnvironmentVariable(EntitlementsVariable) ?? "").ToLowerInvariant();
        bool all = wanted.Contains("all");
        bool memory = all || wanted.Contains("memory");
        bool sustained = all || wanted.Contains("sustained");
        if (!memory && !sustained) return;

        var projPath = PBXProject.GetPBXProjectPath(pathToBuiltProject);
        var proj = new PBXProject();
        proj.ReadFromFile(projPath);
        var mainTarget = proj.GetUnityMainTargetGuid();
        var entitlementsFile = proj.GetBuildPropertyForAnyConfig(mainTarget, "CODE_SIGN_ENTITLEMENTS");
        if (string.IsNullOrEmpty(entitlementsFile)) entitlementsFile = DefaultEntitlementsFile;
        var capabilities = new ProjectCapabilityManager(projPath, entitlementsFile, null, mainTarget);
        if (memory) capabilities.AddIncreasedMemoryLimit();
        if (sustained) capabilities.AddSustainedExecution();
        capabilities.WriteToFile();
        UnityEngine.Debug.Log("[FrontRoomsIOSCapabilities] entitlements in " + entitlementsFile + ":"
            + (memory ? " increased-memory-limit" : "") + (sustained ? " sustained-execution" : ""));
    }
}
#endif
