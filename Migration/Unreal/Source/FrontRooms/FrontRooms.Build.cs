using UnrealBuildTool;
using System.IO;

public class FrontRooms : ModuleRules
{
    public FrontRooms(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "EnhancedInput",
            "AIModule",
            "UMG",
            "Slate",
            "SlateCore",
            "Json",
            "JsonUtilities"
        });

        PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription", "PhysicsCore", "GeometryCore", "GeometryFramework", "MediaAssets", "RenderCore", "RHI", "FrontRoomsAirRenderer" });

        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "AssetRegistry", "UnrealEd" });
        }

        // The Win64 FMOD DLL is staged from the Unity FMOD package so the
        // migrated runtime can use the same bank format. The native bridge
        // is optional at editor load time; missing DLLs are reported by the
        // audio smoke gate and the SoundWave fallback remains available.
        string repositoryRoot = Path.GetFullPath(Path.Combine(ModuleDirectory, "../../../../"));
        string fmodDll = Path.Combine(repositoryRoot, "Assets", "Plugins", "FMOD", "platforms", "win", "lib", "x86_64", "fmodstudio.dll");
        if (File.Exists(fmodDll))
        {
            RuntimeDependencies.Add("$(BinaryOutputDir)/fmodstudio.dll", fmodDll);
        }

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            string banks = Path.Combine(repositoryRoot, "Assets", "StreamingAssets", "FMOD");
            foreach (string bank in new[] { "Master.bank", "Master.strings.bank", "Ambience.bank", "Music.bank", "SFX.bank" })
            {
                string source = Path.Combine(banks, bank);
                if (File.Exists(source))
                    RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/Audio/FMOD/Banks/" + bank,
                        source, StagedFileType.NonUFS);
            }
        }

        string languages = Path.Combine(repositoryRoot, "Assets", "Resources", "Language");
        if (Directory.Exists(languages))
        {
            foreach (string table in Directory.GetFiles(languages, "*.txt"))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Language/" + Path.GetFileName(table),
                    table, StagedFileType.NonUFS);
        }

        foreach (string font in new[] { "Bayon-Regular.ttf", "IBMPlexMono-Regular.ttf" })
        {
            string source = Path.Combine(repositoryRoot, "Assets", "Resources", "Fonts", font);
            if (File.Exists(source))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Fonts/" + font, source, StagedFileType.NonUFS);
        }

        string video = Path.Combine(repositoryRoot, "Assets", "StreamingAssets", "FrontRooms_Ad_01.mp4");
        string lightTrack = Path.Combine(repositoryRoot, "Assets", "Resources", "Rendering", "StationTvLightTrack.json");
        if (File.Exists(video))
        {
            RuntimeDependencies.Add("$(ProjectDir)/Content/Movies/FrontRooms_Ad_01.mp4", video, StagedFileType.NonUFS);
        }
        if (File.Exists(lightTrack))
        {
            RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/StationTvLightTrack.json", lightTrack, StagedFileType.NonUFS);
        }

        foreach (string family in new[] { "Blocks", "Strips" })
        {
            foreach (string clip in new[] { "flinch", "step" })
            {
                string file = "Kit_RunRestack_" + family + "_" + clip + ".json";
                string source = Path.Combine(repositoryRoot, "Assets", "Resources", "Props", "Models", file);
                if (File.Exists(source))
                    RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/RunRestack/" + file,
                        source, StagedFileType.NonUFS);
            }
        }

        // Furniture layout reads the original footprint and support geometry instead of render bounds.
        foreach (string officeKit in new[] { "Kit_OfficeDesk", "Kit_PCDesktop", "Kit_CubiclePanelShort", "Kit_InteriorWindow",
            "Kit_VendingMachine", "Kit_WaterCooler", "Kit_Copier", "Kit_FilingCabinet",
            "Kit_LateralFile_2", "Kit_LateralFile_4", "Kit_LateralFile_4_Open", "Kit_LateralFile_5",
            "Kit_OpenShelfFile", "Kit_OpenShelfFile_Gappy", "Kit_RecordsCarton", "Kit_RecordsCarton_LidOff",
            "Kit_RecordsCarton_Stack3", "Kit_RecordsCarton_Stack5", "Kit_RecordsCarton_Sagging", "Kit_StackChair_Stack6",
            "Kit_StackChair_Stack6_Charcoal", "Kit_StackChair_Stack6_Teal", "Kit_PanelFreestanding_1350",
            "Kit_PanelFreestanding_1650" })
        {
            string sidecar = Path.Combine(repositoryRoot, "Assets", "Resources", "Props", "Models", officeKit + ".json");
            if (File.Exists(sidecar))
            {
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Office/" + officeKit + ".json",
                    sidecar, StagedFileType.NonUFS);
            }
        }

        if (Target.Platform == UnrealTargetPlatform.Win64)
        {
            string wallRows = Path.Combine(repositoryRoot, "Migration", "Unreal", "Saved", "WallRowsNative", "win-x64", "FrontRoomsWallRowsNative.dll");
            if (File.Exists(wallRows))
            {
                RuntimeDependencies.Add("$(BinaryOutputDir)/FrontRoomsWallRowsNative.dll", wallRows);
            }

            string glassOutput = Path.Combine(repositoryRoot, "Migration", "Unreal", "Saved", "GlassNative", "win-x64");
            string glassDll = Path.Combine(glassOutput, "FrontRoomsGlassNative.dll");
            string glassSources = Path.Combine(glassOutput, "source-sha256.json");
            if (File.Exists(glassDll) && File.Exists(glassSources))
            {
                RuntimeDependencies.Add("$(BinaryOutputDir)/FrontRoomsGlassNative.dll", glassDll);
                RuntimeDependencies.Add("$(BinaryOutputDir)/FrontRoomsGlassNative.sources.json", glassSources);
            }
        }
    }
}
