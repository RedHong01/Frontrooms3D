#include "FrontRoomsStructuresSP4Commandlet.h"

#if WITH_EDITOR
#include "FrontRoomsStructuresSP4Mode.h"
#include "Engine/World.h"
#include "FileHelpers.h"
#include "GameFramework/WorldSettings.h"
#include "Misc/PackageName.h"
#endif

UFrontRoomsStructuresSP4Commandlet::UFrontRoomsStructuresSP4Commandlet()
{
    IsClient=false;
    IsServer=false;
    IsEditor=true;
    LogToConsole=true;
}

int32 UFrontRoomsStructuresSP4Commandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    const FString PackagePath(FrontRoomsStructuresSP4::DryMapPath);
    if (FPackageName::DoesPackageExist(PackagePath))
    {
        auto* Existing=LoadObject<UWorld>(nullptr,*(PackagePath+TEXT(".")+FPackageName::GetShortName(PackagePath)));
        if (Existing && Existing->GetWorldSettings()->DefaultGameMode==AFrontRoomsStructuresSP4Mode::StaticClass())
        {
            UE_LOG(LogTemp,Display,TEXT("SP4 dry map already uses the authored Office mode: %s"),*PackagePath);
            return 0;
        }
        UE_LOG(LogTemp,Error,TEXT("SP4 dry map path is already occupied by an incompatible package: %s"),*PackagePath);
        return 1;
    }
    auto* World=UEditorLoadingAndSavingUtils::NewBlankMap(false);
    if (!World) return 1;
    World->GetWorldSettings()->DefaultGameMode=AFrontRoomsStructuresSP4Mode::StaticClass();
    if (!UEditorLoadingAndSavingUtils::SaveMap(World,PackagePath)) return 1;
    UE_LOG(LogTemp,Display,TEXT("Saved the opt-in parameterized SP4 dry Office map: %s"),*PackagePath);
    return 0;
#else
    return 1;
#endif
}
