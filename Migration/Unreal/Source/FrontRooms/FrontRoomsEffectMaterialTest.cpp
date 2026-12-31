#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "AssetRegistry/AssetRegistryModule.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "RHIGlobals.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsEffectMaterials, "FrontRooms.Materials.EffectsCompile",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// A light mask or a post effect that does not compile is replaced by the engine's plain one, and only the log says so.
bool FFrontRoomsEffectMaterials::RunTest(const FString&)
{
    auto& Registry = FModuleManager::LoadModuleChecked<FAssetRegistryModule>(TEXT("AssetRegistry")).Get();
    Registry.SearchAllAssets(true);
    TArray<FAssetData> Assets;
    FARFilter Filter;
    Filter.ClassPaths.Add(UMaterial::StaticClass()->GetClassPathName());
    Filter.PackagePaths.Add(TEXT("/Game/FrontRooms"));
    Filter.bRecursivePaths = true;
    Registry.GetAssets(Filter, Assets);

    TArray<UMaterial*> Effects;
    for (const FAssetData& Asset : Assets)
    {
        // So is a surface with shader code of its own.
        const FString Folder = Asset.PackagePath.ToString(), Name = Asset.AssetName.ToString();
        const bool bOwnCode = Folder == TEXT("/Game/FrontRooms/BreakDust") || Folder == TEXT("/Game/FrontRooms/PlayerBody") ||
            Name.StartsWith(TEXT("M_Glass_")) || Name.StartsWith(TEXT("M_RouteWater"));
        const FString Domain = Asset.GetTagValueRef<FString>(GET_MEMBER_NAME_CHECKED(UMaterial, MaterialDomain));
        if (Domain == TEXT("MD_Surface") && !bOwnCode) continue;
        auto* Material = Cast<UMaterial>(Asset.GetAsset());
        if (!Material || (Material->MaterialDomain == MD_Surface && !bOwnCode)) continue;
        // In the background, all of them at once: see FrontRoomsSurfaceBinding::PrepareForDraw.
        Material->CacheShaders(EMaterialShaderPrecompileMode::Default);
        Effects.Add(Material);
    }
    TestTrue(TEXT("The project has light masks and post effects"), Effects.Num() > 1);
    for (UMaterial* Material : Effects)
    {
        FMaterialResource* Resource = Material->GetMaterialResource(GMaxRHIShaderPlatform);
        if (!TestNotNull(FString::Printf(TEXT("Shaders of %s"), *Material->GetName()), Resource)) continue;
        Resource->SubmitCompileJobs_GameThread(EShaderCompileJobPriority::High);
        Resource->FinishCompilation();
        TestEqual(FString::Printf(TEXT("Shader errors of %s"), *Material->GetName()),
            FString::Join(Resource->GetCompileErrors(), TEXT(" | ")), FString());
        TestTrue(FString::Printf(TEXT("Shader map of %s"), *Material->GetName()), Resource->IsGameThreadShaderMapComplete());
    }
    AddInfo(FString::Printf(TEXT("%d effect materials compile."), Effects.Num()));
    return true;
}

#endif
