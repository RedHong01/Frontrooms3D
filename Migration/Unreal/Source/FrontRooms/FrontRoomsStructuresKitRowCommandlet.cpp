#include "FrontRoomsStructuresKitRowCommandlet.h"

#if WITH_EDITOR
#include "FrontRoomsStructuresKitRowMode.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"
#endif

UFrontRoomsStructuresKitRowCommandlet::UFrontRoomsStructuresKitRowCommandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UFrontRoomsStructuresKitRowCommandlet::Main(const FString&)
{
#if WITH_EDITOR
    const FString Map(FrontRoomsStructuresKitRow::MapPackage);
    if(!FrontRoomsStructuresKitRow::ValidateSourceMaterials() || !FrontRoomsStructuresKitLights::BakePrimitiveLenses() ||
        !FrontRoomsStructuresKitPresentation::BakeUnitFinishes())
    {
        UE_LOG(LogTemp,Error,TEXT("The KIT row is missing an original surface package."));
        return 1;
    }
    if(FPackageName::DoesPackageExist(Map))
    {
        auto* World=LoadObject<UWorld>(nullptr,*(Map+TEXT(".")+FPackageName::GetShortName(Map)));
        return World && World->GetWorldSettings()->DefaultGameMode==AFrontRoomsStructuresKitRowMode::StaticClass()?0:1;
    }
    auto* World=UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if(!World)return 1;
    World->GetWorldSettings()->DefaultGameMode=AFrontRoomsStructuresKitRowMode::StaticClass();
    if(!UEditorLoadingAndSavingUtils::SaveMap(World,Map))return 1;
    UE_LOG(LogTemp,Display,TEXT("Saved the original KIT dry hall map at %s"),*Map);
    return 0;
#else
    return 1;
#endif
}
