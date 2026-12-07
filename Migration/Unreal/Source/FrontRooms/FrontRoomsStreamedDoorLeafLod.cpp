#include "FrontRoomsStreamedDoor.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsDoorBreakLodScene.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Scalability.h"

namespace LeafLod = FrontRoomsDoorBreakLod;

struct AFrontRoomsStreamedDoor::FLeafBreakLod
{
    LeafLod::FScene Scene;
    FDelegateHandle ViewTick;

    ~FLeafBreakLod()
    {
        if (ViewTick.IsValid()) FWorldDelegates::OnWorldPostActorTick.Remove(ViewTick);
    }
};

void AFrontRoomsStreamedDoor::FDeleteLeafBreakLod::operator()(FLeafBreakLod* State) const
{
    delete State;
}

void AFrontRoomsStreamedDoor::InstallLeafBreakLod(const TCHAR* Family, const FString& Motif, const TCHAR* Stage)
{
    auto* World = GetWorld();
    auto* Intact = LeafMesh->GetStaticMesh().Get();
    if (!World || !World->IsGameWorld() || !FApp::CanEverRender() || !Intact) return;
    const auto Profile = LeafLod::FindIntactLeafGroup(*Intact);
    if (!Profile || (BrokenDoorLeak->GetStaticMesh() && !BrokenDoorLeakMaterial)) return;

    const bool bWard = IsRunGoal();
    // The static wired fallbacks swap graph identities. Keep their original path
    // until the real Ward MID and all of its clip variants are available.
    if (bWard && (!RunGoalGlassMaterial || !RunWardArmor || !RunWardArmor->GetStaticMesh() ||
        !BrokenArmor->GetStaticMesh())) return;

    const LeafLod::FLeafParts Parts{Family, Motif, Stage, BrokenBody.Get(), BrokenCassette.Get(),
        bWard ? BrokenArmor.Get() : nullptr, bWard ? RunWardArmor.Get() : nullptr,
        BrokenDoorLeakMaterial && BrokenDoorLeak->GetStaticMesh() ? BrokenDoorLeak.Get() : nullptr,
        bWard, PLATFORM_ANDROID || PLATFORM_IOS};

    TUniquePtr<FLeafBreakLod, FDeleteLeafBreakLod> Candidate(new FLeafBreakLod);
    if (!Candidate->Scene.BindLeaf(*LeafMesh, *Profile, Parts, LeafLod::ResolvePreparedMaterial)) return;

    LeafBreakLod = MoveTemp(Candidate);
    LeafBreakLod->ViewTick = FWorldDelegates::OnWorldPostActorTick.AddWeakLambda(this,
        [this](UWorld* TickWorld, ELevelTick, float Dt)
        {
            if (TickWorld == GetWorld()) UpdateLeafBreakLod(Dt);
        });
    UpdateLeafBreakLod(0.f);
}

void AFrontRoomsStreamedDoor::UpdateLeafBreakLod(float GameSeconds)
{
    if (!LeafBreakLod || !GetWorld()) return;
    constexpr float Bias[] = {.4f, .7f, 1.f, 2.f};
    const auto Quality = FMath::Clamp(Scalability::GetQualityLevels().ViewDistanceQuality, 0, 3);
    LeafLod::FCameraView View;
    if (!LeafLod::ReadPlayerView(*GetWorld(), Bias[Quality], View)) return;

    LeafBreakLod->Scene.Tick(View, GameSeconds, [this](UMaterialInterface& Stock, UMaterialInstanceDynamic& Fade)
    {
        if (&Stock == RunGoalGlassMaterial.Get())
        {
            constexpr TCHAR LiteDark[] = TEXT("LiteDark");
            float Dark = 0.f;
            if (Stock.GetScalarParameterValue(FMaterialParameterInfo(LiteDark), Dark))
                Fade.SetScalarParameterValue(LiteDark, Dark);
        }
        if (&Stock == BrokenDoorLeakMaterial.Get())
        {
            const FName Field(FrontRoomsDoorLeakMaterial::ColorParameter);
            FLinearColor Color;
            if (Stock.GetVectorParameterValue(FMaterialParameterInfo(Field), Color))
                Fade.SetVectorParameterValue(Field, Color);
        }
    });
}

bool AFrontRoomsStreamedDoor::HasRelayLeakVisual() const
{
    return RelayDamage >= 1 && BrokenDoorLeakMaterial && BrokenDoorLeak->GetStaticMesh() &&
        (BrokenDoorLeak->IsVisible() || LeafBreakLod.IsValid());
}

bool AFrontRoomsStreamedDoor::WasBreakLeafRecentlyRendered() const
{
    return LeafBreakLod && LeafBreakLod->Scene.WasBodyRecentlyRendered();
}
