#include "FrontRoomsPlacardPhosphor.h"
#include "FrontRoomsStationPlanArt.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsPlacardPhosphor
{
    using namespace frontrooms::migration;

    bool FState::Bind(UStaticMeshComponent& Frame, FIntPoint InCell)
    {
        if (!Frame.GetStaticMesh()) return false;

        const auto& Slots = Frame.GetStaticMesh()->GetStaticMaterials();
        UMaterialInstanceDynamic* Instance = nullptr;
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            auto* Parent = Frame.GetMaterial(Index);
            const UMaterial* Base = Parent ? Parent->GetBaseMaterial() : nullptr;
            if (!Base || Base->GetFName() != TEXT("M_Prop_EvacPlan")) continue;
            if (!Instance) Instance = UMaterialInstanceDynamic::Create(Parent, &Frame);
            Frame.SetMaterial(Index, Instance);
        }
        if (!Instance) return false;

        BindMaterial(*Instance, InCell);
        return true;
    }

    void FState::BindMaterial(UMaterialInstanceDynamic& Instance, FIntPoint InCell)
    {
        *this = FState{};
        Material = &Instance;
        Cell = InCell;
    }

    void FState::SelectStationSheet(bool bExitLocked)
    {
        if (auto* Instance = Material.Get())
        {
            Instance->SetScalarParameterValue(RoomSheet, 1.f);
            Instance->SetScalarParameterValue(LockedSheet, bExitLocked ? 1.f : 0.f);
        }
    }

    void FState::ShowLanguage(FStringView Language)
    {
        auto* Instance = Material.Get();
        if (!Instance) return;
        using namespace FrontRoomsStationPlanArt;
        for (const bool bExitLocked : {true, false})
        {
            if (auto* Print = Load(Language, bExitLocked, ELayer::Albedo))
                Instance->SetTextureParameterValue(bExitLocked ? RoomPrint : PhaseZeroPrint, Print);
            if (auto* Glow = Load(Language, bExitLocked, ELayer::Emission))
                Instance->SetTextureParameterValue(bExitLocked ? RoomGlow : PhaseZeroGlow, Glow);
        }
    }

    void FState::Tick(TFunctionRef<FSample(FIntPoint)> Query, bool bCalm, bool bCaught, float Seconds)
    {
        bFrozen |= bCaught;
        auto* Instance = Material.Get();
        if (!Instance || bFrozen || !FMath::IsFinite(Seconds) || Seconds < 0.f) return;

        const auto Own = Query(Cell);
        if ((ModeAge -= Seconds) <= 0.f)
        {
            Mode = Own.Mode;
            ModeAge = 1.f;
        }
        if (!Own.bBuilt) return;

        const std::array<float, 4> Neighbors {
            Query(Cell + FIntPoint(1, 0)).LogicalLevel,
            Query(Cell - FIntPoint(1, 0)).LogicalLevel,
            Query(Cell + FIntPoint(0, 1)).LogicalLevel,
            Query(Cell - FIntPoint(0, 1)).LogicalLevel
        };
        const float Power = placard::Peak * Ink.Tick(Own.LogicalLevel, Neighbors, Mode, bCalm, Seconds);
        const FLinearColor Now(placard::Tint[0] * Power, placard::Tint[1] * Power, placard::Tint[2] * Power);
        if (Last.Equals(Now, placard::WriteEpsilon)) return;
        Instance->SetVectorParameterValue(Emission, Now);
        Last = Now;
    }
}
