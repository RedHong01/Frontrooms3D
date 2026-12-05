#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsMapGenerator.hpp"

struct FFrontRoomsModulePropKit
{
    FBox2D Footprint = FBox2D(ForceInit);
    float Height = 1.f; // Older catalogs omitted the height from KitFootprint.
    FSoftObjectPath Mesh;
};

struct FFrontRoomsModuleCatalog
{
    FString SourceCommit;
    FString UnityVersion;
    FString ProfileGuid;
    frontrooms::migration::MapSettings Generation;
    std::vector<frontrooms::migration::RoomModuleData> Modules;
    TMap<FString, FFrontRoomsModulePropKit> PropKits;

    static FString DefaultPath();
    static bool Load(const FString& Path, FFrontRoomsModuleCatalog& Catalog, FString& Error,
        bool bVerifyUnityRotations = false);
    static bool Parse(const FString& Json, FFrontRoomsModuleCatalog& Catalog, FString& Error,
        bool bVerifyUnityRotations = false, const FString& Label = TEXT("embedded module catalog"));
    frontrooms::migration::MapSettings Settings(int32 Seed) const;
};
