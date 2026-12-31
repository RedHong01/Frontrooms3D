using UnrealBuildTool;
using System.IO;

public class FrontRooms : ModuleRules
{
    public FrontRooms(ReadOnlyTargetRules Target) : base(Target)
    {
        PCHUsage = PCHUsageMode.UseExplicitOrSharedPCHs;
        // A map seed must give the same floor in the editor and in the game, and the same as in Unity.
        FPSemantics = FPSemanticsMode.Precise;
        PublicDependencyModuleNames.AddRange(new[]
        {
            "Core",
            "CoreUObject",
            "Engine",
            "InputCore",
            "ApplicationCore",
            "EnhancedInput",
            "AIModule",
            "UMG",
            "Slate",
            "SlateCore",
            "Json",
            "JsonUtilities"
        });

        PrivateDependencyModuleNames.AddRange(new[] { "MeshDescription", "StaticMeshDescription", "PhysicsCore", "GeometryCore", "GeometryFramework", "MediaAssets", "ImageCore", "RenderCore", "Renderer", "RHI", "FrontRoomsAirRenderer", "FrontRoomsUICapture" });

        if (Target.bBuildEditor)
        {
            PrivateDependencyModuleNames.AddRange(new[] { "AssetRegistry", "UnrealEd" });
        }

        if (Target.Platform == UnrealTargetPlatform.Android)
        {
            AdditionalPropertiesForReceipt.Add("AndroidPlugin", Path.Combine(ModuleDirectory, "Android", "FrontRoomsTouch_UPL.xml"));
        }

        if (Target.Platform == UnrealTargetPlatform.IOS)
        {
            PublicFrameworks.Add("CoreMotion");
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

        // Words of settings that only this version has, or that the original's tables above do not hold yet.
        string portLanguages = Path.Combine(ModuleDirectory, "../../Language");
        if (Directory.Exists(portLanguages))
        {
            foreach (string table in Directory.GetFiles(portLanguages, "*.txt"))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Language/Port/" + Path.GetFileName(table),
                    table, StagedFileType.NonUFS);
        }

        foreach (string language in new[] { "zh-Hans", "zh-Hant", "ja", "ko" })
        {
            foreach (string extension in new[] { ".json", ".png" })
            {
                string file = language + extension;
                string source = Path.Combine(repositoryRoot, "Assets", "Resources", "Phone", "Faces", file);
                if (File.Exists(source))
                    RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Phone/Faces/" + file,
                        source, StagedFileType.NonUFS);
            }
        }

        foreach (string file in new[] { "VisitorFace.json", "VisitorFace.png", "PhoneHyphens.txt" })
        {
            string source = Path.Combine(repositoryRoot, "Assets", "Resources", "Phone", file);
            if (File.Exists(source))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Phone/" + file,
                    source, StagedFileType.NonUFS);
        }

        string liveSheetAtlas = Path.Combine(repositoryRoot, "Assets", "Resources", "Surfaces", "Textures");
        foreach (string part in new[] { "Layout.json", "Words.png", "Swatch.png" })
        {
            string file = "Prop_EvacPlan_Live_" + part;
            string source = Path.Combine(liveSheetAtlas, file);
            if (File.Exists(source))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/LostPrint/" + file,
                    source, StagedFileType.NonUFS);
        }

        // Keep the three original title SVG layers available to Slate in a cooked build.
        foreach (string file in new[] { "FrontRoomsLogo_Left.svg", "FrontRoomsLogo_S1.svg", "FrontRoomsLogo_S2.svg" })
        {
            string source = Path.Combine(repositoryRoot, "Assets", "Resources", "Brand", file);
            if (File.Exists(source))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Brand/" + file, source, StagedFileType.NonUFS);
        }

        foreach (string font in new[] {
            "Bayon-Regular.ttf", "IBMPlexMono-Regular.ttf", "IBMPlexMono-Bold.otf", "SourceSerif4-Variable.ttf",
            "Oswald-Bold.ttf", "NotoSansSC-Bold.ttf", "NotoSansTC-Bold.otf",
            "NotoSansJP-Bold.otf", "NotoSansKR-Bold.otf",
            "NotoSansSC-Regular.ttf", "NotoSerifSC-Regular.ttf",
            "NotoSansJP-Regular.otf", "NotoSerifJP-Regular.otf",
            "NotoSansKR-Regular.otf", "NotoSerifKR-Regular.otf",
            "NotoSansTC-Regular.otf", "NotoSerifTC-Regular.otf",
            "LanguageName-zh-Hans.ttf", "LanguageName-zh-Hant.otf", "LanguageName-ja.otf", "LanguageName-ko.otf"
        })
        {
            string source = Path.Combine(repositoryRoot, "Assets", "Resources", "Fonts", font);
            if (File.Exists(source))
                RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Fonts/" + font, source, StagedFileType.NonUFS);
        }

        RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Fonts/FrontRoomsKitRowGlyphs-Regular.ttf",
            StagedFileType.NonUFS);
        RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Fonts/FrontRoomsKitRowGlyphs-OFL.txt",
            StagedFileType.NonUFS);

        foreach (string language in new[] { "zh-Hans", "zh-Hant", "ja", "ko", "de", "fr", "es", "pt-BR", "ru" })
        {
            foreach (string set in new[] { "interoffice", "terminal_1", "terminal_2", "terminal_3" })
            {
                string file = set + ".json";
                string source = Path.Combine(repositoryRoot, "Assets", "Resources", "WorldText", language, "Terminal", "Content", file);
                if (File.Exists(source))
                    RuntimeDependencies.Add("$(ProjectDir)/Content/FrontRooms/RuntimeData/Terminal/WorldText/" + language + "/" + file,
                        source, StagedFileType.NonUFS);
            }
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
