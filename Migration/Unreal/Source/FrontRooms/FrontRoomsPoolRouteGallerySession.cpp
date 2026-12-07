#include "FrontRoomsPoolRouteGallerySession.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Engine/GameInstance.h"
#include "Engine/World.h"
#include "UObject/UObjectGlobals.h"

UFrontRoomsPoolRouteGallerySession* UFrontRoomsPoolRouteGallerySession::For(UWorld* World)
{
    if (!World || !World->IsGameWorld() || !World->URL.HasOption(TEXT("StructuresGallery"))) return nullptr;
    auto* Game = World->GetGameInstance();
    return Game ? Game->GetSubsystem<UFrontRoomsPoolRouteGallerySession>() : nullptr;
}

void UFrontRoomsPoolRouteGallerySession::Initialize(FSubsystemCollectionBase& Collection)
{
    Super::Initialize(Collection);
    MapLoadedHandle = FCoreUObjectDelegates::PostLoadMapWithWorld.AddUObject(this, &UFrontRoomsPoolRouteGallerySession::MapLoaded);
}

void UFrontRoomsPoolRouteGallerySession::Deinitialize()
{
    FCoreUObjectDelegates::PostLoadMapWithWorld.Remove(MapLoadedHandle);
    Selection.Reset();
    Super::Deinitialize();
}

void UFrontRoomsPoolRouteGallerySession::MapLoaded(UWorld* World)
{
    if (!World || World->GetGameInstance() != GetGameInstance()) return;
    if (World->URL.HasOption(TEXT("StructuresGallery")) ||
        UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == FrontRoomsStructuresGallery::HubPath) return;
    Selection.Reset();
}
