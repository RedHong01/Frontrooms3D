#include "FrontRoomsDoorBreakLodMaterials.h"

#if WITH_EDITOR
#include "Engine/StaticMesh.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsRunGoalMaterial.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsDoorBreakLodMaterials
{
    namespace
    {
        UStaticMesh* ReadPart(const TCHAR* Family, const FString& Part, int32 Tier)
        {
            const FString Name = FString::Printf(TEXT("%s_%s_L%d"), Family, *Part, Tier);
            return LoadObject<UStaticMesh>(nullptr, *FString::Printf(
                TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Family, *Name, *Name), nullptr, LOAD_NoWarn);
        }

        UMaterialInterface* ReadSurface(const TCHAR* Name)
        {
            return LoadObject<UMaterialInterface>(nullptr, *FString::Printf(
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name), nullptr, LOAD_NoWarn);
        }

        struct FInventory
        {
            int32 Meshes = 0;
            int32 Errors = 0;
            TSet<UMaterialInterface*> Surfaces;

            void AddSurface(UMaterialInterface* Surface, const FString& Name)
            {
                if (Surface)
                {
                    Surfaces.Add(Surface);
                    return;
                }
                ++Errors;
                UE_LOG(LogTemp, Error, TEXT("Door leaf LOD bake is missing stock surface %s."), *Name);
            }

            void AddTiers(const TCHAR* Family, const FString& Part, int32 FirstTier, int32 EndTier)
            {
                for (int32 Tier = FirstTier; Tier < EndTier; ++Tier)
                {
                    auto* Mesh = ReadPart(Family, Part, Tier);
                    if (!Mesh || Mesh->GetStaticMaterials().IsEmpty())
                    {
                        ++Errors;
                        UE_LOG(LogTemp, Error, TEXT("Door leaf LOD bake is missing authored mesh/slots %s/%s_L%d."),
                            Family, *Part, Tier);
                        continue;
                    }
                    ++Meshes;
                    for (const auto& Slot : Mesh->GetStaticMaterials())
                        AddSurface(Slot.MaterialInterface.Get(), Mesh->GetName() + TEXT(".") + Slot.MaterialSlotName.ToString());
                }
            }
        };
    }

    bool Generate()
    {
        FInventory Inventory;
        constexpr const TCHAR* Bodies[] = {
            TEXT("Kit_DoorLeafBreak_Veneer_DA"),
            TEXT("Kit_DoorLeafBreak_SteelLouvre_DA"),
            TEXT("Kit_DoorLeafBreak_Ward_DA"),
            TEXT("Kit_DoorLeafBreak_ReceptionTall_DA"),
            TEXT("Kit_DoorLeafBreak_ReceptionTallP_DA"),
        };
        constexpr const TCHAR* Stages[] = {TEXT("M"), TEXT("D1"), TEXT("D2"), TEXT("TORN")};
        for (const auto* Family : Bodies) Inventory.AddTiers(Family, TEXT("body"), 0, 3);
        Inventory.AddTiers(TEXT("Kit_DoorLeafBreak_Ward_DA"), TEXT("armor_win"), 2, 3);

        // The two original motif banks serve all streamed breakable rows.
        // Only Ward shows the veneer plates; those have L0 and L1.
        for (const auto* Metal : {TEXT("Veneer"), TEXT("Steel")})
        {
            for (int32 Motif = 0; Motif < 3; ++Motif)
            {
                const FString Family = FString::Printf(TEXT("Kit_DoorLeafBreak_%s_DA_M%d"), Metal, Motif);
                for (const auto* Stage : Stages)
                {
                    Inventory.AddTiers(*Family, FString::Printf(TEXT("cas_%s"), Stage), 0, 3);
                    if (FCString::Strcmp(Metal, TEXT("Veneer")) == 0)
                        Inventory.AddTiers(*Family, FString::Printf(TEXT("armor_%s"), Stage), 0, 2);
                }
            }
        }

        // The stage components override face/hardware slots over those FBX bindings.
        constexpr const TCHAR* StagedFaces[] = {TEXT("Door_Veneer"), TEXT("Door_Veneer_OfficeMap"),
            TEXT("Door_BackOfHouse_Map"), TEXT("Prop_WoodLaminate"), TEXT("Prop_SteelBrown")};
        for (const auto* Face : StagedFaces)
        {
            Inventory.AddSurface(ReadSurface(Face), Face);
            for (const auto* Stage : Stages)
            {
                const FString Profile = FString::Printf(TEXT("%s_Damage_%s"), Face, Stage);
                Inventory.AddSurface(ReadSurface(*Profile), Profile);
            }
        }
        constexpr const TCHAR* Overrides[] = {TEXT("Prop_ChromeSatin"),
            TEXT("Prop_StainlessSatin"), TEXT("Glass_WiredBalanced"), TEXT("Glass_Wired"), TEXT("Glass_WiredDark")};
        for (const auto* Surface : Overrides) Inventory.AddSurface(ReadSurface(Surface), Surface);

        // Leak opacity and live bulb color remain on the synthetic stock graph.
        Inventory.AddSurface(LoadObject<UMaterialInterface>(nullptr, FrontRoomsDoorLeakMaterial::ObjectPath,
            nullptr, LOAD_NoWarn), FrontRoomsDoorLeakMaterial::ObjectPath);
        if (auto* WardGlass = ReadSurface(FrontRoomsRunGoalMaterial::Profile)) Inventory.Surfaces.Add(WardGlass);
        else UE_LOG(LogTemp, Display, TEXT("Door leaf LOD bake includes the two static Ward glass fallbacks."));

        UE_LOG(LogTemp, Display, TEXT("Door leaf LOD bake: %d authored sibling meshes, %d stock surfaces, %d unresolved slots."),
            Inventory.Meshes, Inventory.Surfaces.Num(), Inventory.Errors);
        return Inventory.Errors == 0 && FrontRoomsOfficeKitLod::BakeMaterialInterfaces(Inventory.Surfaces.Array());
    }
}
#endif
