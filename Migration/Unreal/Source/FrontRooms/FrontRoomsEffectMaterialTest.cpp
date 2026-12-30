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
        const FString Domain = Asset.GetTagValueRef<FString>(GET_MEMBER_NAME_CHECKED(UMaterial, MaterialDomain));
        if (Domain == TEXT("MD_Surface")) continue;
        auto* Material = Cast<UMaterial>(Asset.GetAsset());
        if (!Material || Material->MaterialDomain == MD_Surface) continue;
        Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        Effects.Add(Material);
    }
    TestTrue(TEXT("The project has light masks and post effects"), Effects.Num() > 1);
    for (const UMaterial* Material : Effects)
    {
        const FMaterialResource* Resource = Material->GetMaterialResource(GMaxRHIShaderPlatform);
        if (!TestNotNull(FString::Printf(TEXT("Shaders of %s"), *Material->GetName()), Resource)) continue;
        TestEqual(FString::Printf(TEXT("Shader errors of %s"), *Material->GetName()),
            FString::Join(Resource->GetCompileErrors(), TEXT(" | ")), FString());
        TestNotNull(FString::Printf(TEXT("Shader map of %s"), *Material->GetName()), Resource->GetGameThreadShaderMap());
    }
    AddInfo(FString::Printf(TEXT("%d effect materials compile."), Effects.Num()));
    return true;
}

#endif
