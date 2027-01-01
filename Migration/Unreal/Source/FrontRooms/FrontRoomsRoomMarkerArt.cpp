#include "FrontRoomsRoomMarkerArt.h"
#include "FrontRoomsPropUse.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsRoomMarkerArt
{
    namespace
    {
        const TCHAR* const Slots[] = { TEXT("Prop_PlasticPutty"), TEXT("Prop_GlassCRT"),
            TEXT("Prop_LEDGreen"), TEXT("Prop_Rubber") };
        constexpr float Distances[] = { 0.f, 300.f, 800.f, 2500.f };

        UStaticMesh* FindMarker(int32 Lod)
        {
            const FString Name = FString::Printf(TEXT("Kit_CeilingSensor_Kit_CeilingSensor_LOD%d"), Lod);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CeilingSensor/%s.%s"), *Name, *Name);
            return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
        }

        void BindStairMaterials(UStaticMeshComponent& Component, const UStaticMesh& Mesh)
        {
            for (const TCHAR* Slot : Slots)
            {
                const FName Name(Slot);
                const FName Used(FString(Slot) + FrontRoomsPropUse::Suffix);
                const int32 Index = Mesh.GetStaticMaterials().IndexOfByPredicate([Name, Used](const FStaticMaterial& Material)
                {
                    return Material.MaterialSlotName == Name || Material.ImportedMaterialSlotName == Name ||
                        Material.MaterialSlotName == Used || Material.ImportedMaterialSlotName == Used;
                });
                if (Index == INDEX_NONE) continue;
                const FString Twin = FString::Printf(TEXT("M_%s_StairInside"), Slot);
                const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), *Twin, *Twin);
                if (auto* Material = LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn))
                    Component.SetMaterial(Index, Material);
            }
        }
    }

    bool Spawn(AActor& Owner, USceneComponent& Parent, FVector LocalCeiling, float Yaw,
        bool bStair, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        UStaticMesh* Lods[] = { FindMarker(0), FindMarker(1), FindMarker(2) };
        if (!Lods[0]) return false;
        const bool bCompleteLods = Lods[1] && Lods[2];
        for (int32 Lod = 0; Lod < (bCompleteLods ? 3 : 1); ++Lod)
        {
            auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Parent);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetStaticMesh(Lods[Lod]);
            Part->SetRelativeLocationAndRotation(LocalCeiling, FRotator(0.f, Yaw, 0.f));
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->bNeverDistanceCull = false;
            Part->MinDrawDistance = Distances[Lod];
            Part->SetCullDistance(Distances[bCompleteLods ? Lod + 1 : 3]);
            Part->ComponentTags.Add(TEXT("FrontRooms.RoomMarker"));
            if (Lod == 0) Part->ComponentTags.Add(TEXT("FrontRooms.RoomMarkerLOD0"));
            if (bStair)
            {
                Part->SetLightingChannels(false, true, false);
                Part->ComponentTags.Add(TEXT("FrontRooms.StairRoomMarker"));
                BindStairMaterials(*Part, *Lods[Lod]);
            }
            Part->RegisterComponent();
            Parts.Add(Part);
        }
        return true;
    }
}
