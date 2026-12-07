#include "FrontRoomsStructuresSP1Commandlet.h"

#if WITH_EDITOR
#include "FrontRoomsStructuresSP1Mode.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "UObject/SavePackage.h"

namespace
{
    bool BakeSignal(const TCHAR* Aspect)
    {
        using namespace FrontRoomsStructuresSP1;
        const FString SourceName = FString(TEXT("M_Prop_SlideLens")) + Aspect;
        const FString Original = TEXT("/Game/FrontRooms/UnityImported/Materials/") + SourceName + TEXT(".") + SourceName;
        auto* Source = LoadObject<UMaterial>(nullptr, *Original);
        if (!Source) return false;
        const FString Name = SourceName + TEXT("_SP1Signal");
        const FString PackageName = SignalFolder + Name;
        if (auto* Existing = LoadObject<UMaterial>(nullptr, *(PackageName + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet))
        {
            FLinearColor Value;
            return Existing->GetVectorParameterValue(FMaterialParameterInfo(SignalEmission), Value);
        }

        const auto* SourceMultiply = Cast<UMaterialExpressionMultiply>(Source->GetEditorOnlyData()->EmissiveColor.Expression);
        if (!SourceMultiply || !SourceMultiply->A.Expression || !SourceMultiply->B.Expression)
        {
            UE_LOG(LogTemp, Error, TEXT("SP1 expected the authored masked emission graph on %s."), *Original);
            return false;
        }
        auto* Package = CreatePackage(*PackageName);
        auto* Copy = DuplicateObject<UMaterial>(Source, Package, FName(*Name));
        if (!Copy) return false;
        Copy->SetFlags(RF_Public | RF_Standalone);
        auto* Multiply = CastChecked<UMaterialExpressionMultiply>(Copy->GetEditorOnlyData()->EmissiveColor.Expression);
        auto* Drive = NewObject<UMaterialExpressionVectorParameter>(Copy);
        Drive->Material = Copy;
        Drive->ParameterName = SignalEmission;
        Drive->DefaultValue = FLinearColor::Black;
        Copy->GetExpressionCollection().AddExpression(Drive);
        Multiply->B.Connect(0, Drive);
        Copy->PostEditChange();
        FAssetRegistryModule::AssetCreated(Copy);
        Package->MarkPackageDirty();
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Save;
        Save.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, Copy, *Filename, Save);
    }
}
#endif

UFrontRoomsStructuresSP1Commandlet::UFrontRoomsStructuresSP1Commandlet()
{
    IsClient = false;
    IsServer = false;
    IsEditor = true;
    LogToConsole = true;
}

int32 UFrontRoomsStructuresSP1Commandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    FString Level(FrontRoomsStructuresSP1::MapPackage);
    FParse::Value(*Params, TEXT("Level="), Level);
    if (!FPackageName::IsValidLongPackageName(Level) ||
        !Level.StartsWith(TEXT("/Game/FrontRooms/UnityMapped/Structures_SP1")))
    {
        UE_LOG(LogTemp, Error, TEXT("SP1 requires its own named gallery map under /Game/FrontRooms/UnityMapped."));
        return 1;
    }

    if (!BakeSignal(TEXT("Red")) || !BakeSignal(TEXT("Green"))) return 1;
    if (FParse::Param(*Params, TEXT("SignalOnly"))) return 0;

    UWorld* World = UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode = AFrontRoomsStructuresSP1Mode::StaticClass();
    if (!UEditorLoadingAndSavingUtils::SaveMap(World, Level)) return 1;
    UE_LOG(LogTemp, Display, TEXT("Saved the opt-in SP1 authored slide gallery map at %s."), *Level);
    return 0;
#else
    return 1;
#endif
}
