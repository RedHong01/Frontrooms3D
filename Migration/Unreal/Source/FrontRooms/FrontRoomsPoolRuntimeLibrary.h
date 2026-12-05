#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsPoolEdgeRules.hpp"

struct FFrontRoomsPoolModuleSkin final
{
    frontrooms::migration::pool::Ceiling Ceiling = frontrooms::migration::pool::Ceiling::Tile;
    frontrooms::migration::pool::LampKit LampKit = frontrooms::migration::pool::LampKit::None;
    frontrooms::migration::pool::Upper Upper = frontrooms::migration::pool::Upper::None;
    float WaterY = 0.f;
    float TileTop = 99.f;
    float BandLow = 0.f;
    float BandHigh = 0.f;
    bool bBandOnFloor = false;
};

struct FFrontRoomsPoolRuntimeLibrary final
{
    FString SourceCommit;
    FString UnityVersion;

    // All three arrays preserve the exporter order and share the same module index.
    std::vector<frontrooms::migration::pool::PoolEdgeModule> Modules;
    std::vector<frontrooms::migration::pool::PoolRecipeModule> RecipeModules;
    std::vector<FFrontRoomsPoolModuleSkin> Skins;

    static bool Parse(const FString& Json, FFrontRoomsPoolRuntimeLibrary& Out, FString& Error);
    static bool Load(const FString& Path, FFrontRoomsPoolRuntimeLibrary& Out, FString& Error);
};
