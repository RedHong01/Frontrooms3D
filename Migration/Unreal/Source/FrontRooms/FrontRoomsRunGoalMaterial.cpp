#include "FrontRoomsRunGoalMaterial.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "FrontRoomsTitleDoorMaterials.h"
#include "Materials/Material.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"

bool FrontRoomsRunGoalMaterial::Generate(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    const auto* Source = Profiles.FindByPredicate([](const TSharedPtr<FJsonValue>& Value)
    {
        if (!Value || Value->Type != EJson::Object || !Value->AsObject()) return false;
        FString Name;
        return Value->AsObject()->TryGetStringField(TEXT("name"), Name) && Name == TEXT("Glass_Wired");
    });
    if (!Source)
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms RN-F requires the original Glass_Wired profile."));
        return false;
    }

    const FString Name = FString(TEXT("M_")) + Profile;
    const FString PackageName = TEXT("/Game/FrontRooms/UnityImported/Materials/") + Name;
    const FString ObjectPath = PackageName + TEXT(".") + Name;
    auto* Material = LoadObject<UMaterial>(nullptr, *ObjectPath, nullptr, LOAD_NoWarn | LOAD_Quiet);
    auto* Package = Material ? Material->GetOutermost() : CreatePackage(*PackageName);
    if (!Package) return false;
    const bool bNew = !Material;
    if (!Material) Material = NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone);
    if (!Material) return false;

    Material->PreEditChange(nullptr);
    Material->GetExpressionCollection().Empty();
    Material->MaterialDomain = MD_Surface;
    Material->SetShadingModel(MSM_DefaultLit);
    FrontRoomsTitleDoorMaterials::BuildReceptionWiredGlass(*Material, (*Source)->AsObject());
    Material->PostEditChange();
    Material->MarkPackageDirty();
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    const FString Filename = FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags = RF_Public | RF_Standalone;
    if (!UPackage::SavePackage(Package,Material,*Filename,Args)) return false;
    UE_LOG(LogTemp, Display, TEXT("FrontRooms RN-F retained original Glass_Wired optics with the streamed LiteDark parameter."));
    return true;
}
#endif
