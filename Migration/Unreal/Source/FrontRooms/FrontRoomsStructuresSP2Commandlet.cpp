#include "FrontRoomsStructuresSP2Commandlet.h"

#if WITH_EDITOR
#include "FrontRoomsStructuresSP2Mode.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"
#endif

UFrontRoomsStructuresSP2Commandlet::UFrontRoomsStructuresSP2Commandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UFrontRoomsStructuresSP2Commandlet::Main(const FString&)
{
#if WITH_EDITOR
    const FString Map(FrontRoomsStructuresSP2::DryMapPath);
    if(FPackageName::DoesPackageExist(Map))
    {
        auto* World=LoadObject<UWorld>(nullptr,*(Map+TEXT(".")+FPackageName::GetShortName(Map)));
        if(World && World->GetWorldSettings()->DefaultGameMode==AFrontRoomsStructuresSP2Mode::StaticClass())return 0;
        UE_LOG(LogTemp,Error,TEXT("SP2 dry map collides with an existing package: %s"),*Map);
        return 1;
    }
    auto* World=UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if(!World)return 1;
    World->GetWorldSettings()->DefaultGameMode=AFrontRoomsStructuresSP2Mode::StaticClass();
    if(!UEditorLoadingAndSavingUtils::SaveMap(World,Map))return 1;
    UE_LOG(LogTemp,Display,TEXT("Saved the parameterized SP2 dry Well map at %s"),*Map);
    return 0;
#else
    return 1;
#endif
}
