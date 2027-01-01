#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsLostHelpComponent.h"
#include "FrontRoomsPhoneVisuals.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStreamedDoor.h"
#include "../../../UnrealCore/FrontRoomsTouchWorldTap.hpp"

#include "Components/PrimitiveComponent.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"

namespace
{
    namespace tap = frontrooms::migration::touchWorldTap;

    struct FTouchAimRay
    {
        FVector Start;
        FVector Direction;
        FVector End() const { return Start + Direction * AFrontRoomsStreamedDoor::Reach; }
    };

    TOptional<FTouchAimRay> RayForTouch(APlayerController& Player, tap::Point Viewport, FVector2D Size)
    {
        FVector Start, Direction;
        if (!Player.DeprojectScreenPositionToWorld(Viewport.x * Size.X, (1.f - Viewport.y) * Size.Y, Start, Direction))
            return {};
        return FTouchAimRay{Start, Direction};
    }

    bool TraceTouchTarget(UPrimitiveComponent* Target, const FTouchAimRay& Ray, FHitResult& Hit)
    {
        static const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsTouchTarget), false);
        if (!Target || !Target->IsQueryCollisionEnabled() ||
            !Target->LineTraceComponent(Hit, Ray.Start, Ray.End(), Query) || Hit.bStartPenetrating) return false;
        // Chaos marks component-only traces as overlaps. The named use handlers consume an accepted hit.
        Hit.bBlockingHit = true;
        return true;
    }
}

bool AFrontRoomsProceduralPreviewCharacter::TryTouchWorld(FVector2D Viewport, FVector2D ScreenPoints)
{
    auto* World = GetWorld();
    const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
    auto* Player = Cast<APlayerController>(GetController());
    auto* Runtime = RuntimeForPlayer();
    if (!Mode || Mode->IsCampaignPaused() || !Player || !Runtime || Runtime->IsRelayCaught() ||
        ActiveVault || Runtime->IsVestibuleMovementHeld() || IsReadingCharger() ||
        LostRead.IsValid() || PhoneVisuals->IsReaderOpen()) return false;
    auto* Phone = Runtime->GetPhone();
    auto* Gate = Runtime->GetReception();
    auto* Exit = Runtime->GetExitInteraction();
    if (!Phone || !Phone->IsLiveForTouch() || Phone->IsRaised() ||
        (Gate && (Gate->IsCloseUpOpen() || Gate->IsUnlockInProgress())) ||
        (Exit && Exit->IsUnlockInProgress())) return false;

    const auto* Station = Runtime->GetOpeningStation();
    const auto* ExitEnvironment = Runtime->GetExitEnvironment();
    if (Station && Station->Television.IsValid() && Station->Television->IsWatching()) return false;
    UPrimitiveComponent* StationKey = Station ? Station->KeyTarget.Get() : nullptr;
    UPrimitiveComponent* ExitKey = ExitEnvironment ? ExitEnvironment->StairKeyTarget.Get() : nullptr;
    const std::array<UPrimitiveComponent*, 2> Keys{{StationKey, ExitKey == StationKey ? nullptr : ExitKey}};

    int32 Width = 0, Height = 0;
    Player->GetViewportSize(Width, Height);
    if (Width <= 0 || Height <= 0) return false;
    const FVector2D Pixels(Width, Height);
    const tap::Point Centre{float(Viewport.X), float(Viewport.Y)};
    const auto CentreRay = RayForTouch(*Player, Centre, Pixels);
    if (!CentreRay) return false;
    const FVector Eye = CentreRay->Start, Forward = CentreRay->Direction;

    FCollisionQueryParams SolidQuery(SCENE_QUERY_STAT(FrontRoomsWorldTouchTap), false, this);
    for (auto* Key : Keys)
        if (Key) SolidQuery.AddIgnoredComponent(Key);
    const auto TraceSolid = [&](const FTouchAimRay& Ray)
    {
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit, Ray.Start, Ray.End(), ECC_Visibility, SolidQuery);
        return Hit;
    };
    const auto TraceKey = [&](const FTouchAimRay& Ray, const FHitResult& Solid) -> TOptional<FHitResult>
    {
        std::array<tap::RayHit, 3> Distances;
        std::array<FHitResult, 2> KeyHits;
        for (std::size_t i = 0; i < Keys.size(); ++i)
            if (TraceTouchTarget(Keys[i], Ray, KeyHits[i])) Distances[i] = {tap::Surface::KeyTrigger, KeyHits[i].Distance};
        if (Solid.bBlockingHit)
            Distances.back() = {tap::Surface::Solid, Solid.Distance};
        const auto Selected = tap::VisibleKey(Distances);
        return Selected ? TOptional<FHitResult>(KeyHits[*Selected]) : TOptional<FHitResult>{};
    };
    const auto UseKey = [&](const FTouchAimRay& Ray, const FHitResult& Hit)
    {
        if (Exit && Hit.GetComponent() == ExitKey && Exit->HandleUse(Player, Ray.Start, Hit)) return true;
        return Gate && Gate->HandleUse(Player, Ray.Start, Ray.Direction, Hit);
    };

    if (DoorPeek.Close() || DoorPeek.IsPresenting()) return true;
    const auto Solid = TraceSolid(*CentreRay);
    if (BeginDoorPeek(*Runtime,Eye,Forward,Solid)) return true;
    FHitResult Inspect;
    if (Gate && Gate->IsActive() && Gate->GetPlanTexture() && Station &&
        TraceTouchTarget(Station->PlacardTarget.Get(), *CentreRay, Inspect) &&
        (!Solid.bBlockingHit || Inspect.GetComponent() == Solid.GetComponent() || Inspect.Distance < Solid.Distance))
        return Gate->HandleUse(Player, Eye, Forward, Inspect);
    if (ShowLostSheet(*Runtime, Eye, Forward)) return true;
    if (Runtime->AimOfficeTerminal(*Player, Eye, Forward))
    {
        if (!Runtime->TryReadOfficeTerminal(*Player, Eye, Forward)) return false;
        GetCharacterMovement()->StopMovementImmediately();
        ClearWindowUse();
        return true;
    }
    if (Runtime->AimDeskPhone(Eye, Forward, this)) return Runtime->TakeDeskPhone();
    if (auto* Tv = Station ? Station->Television.Get() : nullptr;
        Tv && !Runtime->RelayInterruptsWatch() && !AimingWindow.IsValid() &&
        Tv->OpenWatchFromRay(*FrontRoomsCamera, *Player, Runtime->GetActorLocation().Z, Eye, Forward))
    {
        GetCharacterMovement()->StopMovementImmediately();
        ClearWindowUse();
        return true;
    }
    if (const auto Hit = TraceKey(*CentreRay, Solid)) return UseKey(*CentreRay, *Hit);
    if (Runtime->TryRunSideDoorUse(Solid.GetComponent())) return true;

    const double Reach = Solid.bBlockingHit ? Solid.Distance : AFrontRoomsStreamedDoor::Reach;
    if (const auto Leaf = Runtime->FindTitleEntranceLeaf(Eye, Forward, Reach))
    {
        Runtime->RattleTitleEntranceLeaf(Leaf.GetValue(), Eye);
        return true;
    }

    auto* Door = Cast<AFrontRoomsStreamedDoor>(Solid.GetActor());
    if (Door && Door->IsBroken())
    {
        Door->ReportBrokenTouchAttempt();
        return true;
    }
    const bool bDoorUse = Door && (Door->IsOpeningLocked() || !Runtime->bBodyDoors);
    const bool bPhoneUse = !Phone->FindAim(this, Eye, Forward).GetPrompt().IsEmpty();
    if (tap::DirectAction({false, false, false, bDoorUse || bPhoneUse, false}) == tap::Action::TryNearbyKey)
    {
        if (StationKey || ExitKey)
        {
            for (const auto Sample : tap::NearbyKeySamples(Centre, {float(ScreenPoints.X), float(ScreenPoints.Y)}))
            {
                const auto Ray = RayForTouch(*Player, Sample, Pixels);
                if (Ray)
                    if (const auto Hit = TraceKey(*Ray, TraceSolid(*Ray))) return UseKey(*Ray, *Hit);
            }
        }
        return false;
    }

    if (bDoorUse)
    {
        if (Door->IsOpeningLocked() &&
            ((Gate && Gate->IsDoorLocked(Door->GetEdgeKey()) && !Gate->HasKey()) ||
             (Exit && Exit->IsDoorLocked(Door->GetEdgeKey()) && !Exit->HasStairKey())))
            Door->ReportLockedAttempt(Eye);
        if (Exit && Exit->HandleUse(Player, Eye, Solid)) return true;
        if (Gate && Gate->HandleUse(Player, Eye, Forward, Solid)) return true;
        return Door->TryLegacyUse(GetActorLocation(), bSprinting || SinceSprint <= .5f);
    }

    Phone->TryPresentCharger.BindUObject(this, &AFrontRoomsProceduralPreviewCharacter::PresentPickedUpCharger);
    return Phone->HandleUse(this, Eye, Forward);
}
