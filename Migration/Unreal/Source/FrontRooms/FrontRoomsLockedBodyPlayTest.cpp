#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsReception.h"
#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
using frontrooms::migration::PlayerGait;

class FLockedBodyContactRun final : public IAutomationLatentCommand
{
public:
    explicit FLockedBodyContactRun(FAutomationTestBase& InTest)
        : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.) {}

    ~FLockedBodyContactRun() override
    {
        for (const FKey& Input : {EKeys::SpaceBar, EKeys::LeftShift, EKeys::LeftControl, EKeys::W, EKeys::S})
            Key(Input, IE_Released);
        UnwatchDoor();
    }

    bool Update() override
    {
        auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
        auto* World = Viewport ? Viewport->GetWorld() : nullptr;
        auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        if (FPlatformTime::Seconds() > Deadline)
        {
            Test.AddError(FString::Printf(TEXT("Locked body-contact client timed out at stage %d."), int32(Stage)));
            return true;
        }
        auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
        if (!Mode || !Controller || !Viewport->Viewport) return false;
        Player = Controller;
        if (bSpaceHeld)
        {
            Key(EKeys::SpaceBar, IE_Released);
            bSpaceHeld = false;
        }

        auto* Runtime = Mode->GetRuntimeWorld();
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Controller->GetPawn());
        const bool bPlayable = Pawn && Runtime && PhoneInHand.Ready(*Runtime) && Runtime->GetPhone()->IsLiveForPhone() &&
            !Controller->IsMoveInputIgnored() && !Mode->IsAtTitle();
        if (!bPlayable)
        {
            if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextStart)
            {
                Key(EKeys::SpaceBar, IE_Pressed);
                bSpaceHeld = true;
                NextStart = FPlatformTime::Seconds() + .75;
            }
            return false;
        }

        const double Now = World->GetTimeSeconds();
        switch (Stage)
        {
        case EStage::Handoff:
            if (++HandoffFrames <= 3) return false;
            if (!Test.TestEqual(TEXT("Actual campaign handoff uses seed 20656951"), Runtime->Seed, 20656951) ||
                !Test.TestTrue(TEXT("Both actual lock keys remain uncollected"),
                    Runtime->bBodyDoors && !Runtime->GetReception()->HasKey() && !Runtime->GetExitInteraction()->HasStairKey()))
                return true;
            if (!SetApproach(*Runtime, *Pawn, false)) return true;
            Key(EKeys::LeftShift, IE_Pressed);
            Key(EKeys::W, IE_Pressed);
            Started = Now;
            Stage = EStage::Slow;
            return false;
        case EStage::Slow:
            if (!WaitForContact(*Pawn, PlayerGait::Slow) && Now - Started < 1.75) return false;
            if (!CheckContact(*Runtime, *Pawn, PlayerGait::Slow, 0)) return true;
            Key(EKeys::LeftShift, IE_Released);
            Started = Now;
            Stage = EStage::StillNear;
            return false;
        case EStage::StillNear:
            if (Now - Started < .65) return false;
            if (!CheckContact(*Runtime, *Pawn, PlayerGait::Walk, 0)) return true;
            Key(EKeys::W, IE_Released);
            Key(EKeys::S, IE_Pressed);
            Started = Now;
            OutsideSince.Reset();
            Stage = EStage::Backoff;
            return false;
        case EStage::Backoff:
            if (GapToLeaf(*Pawn) > 57.)
            {
                if (!OutsideSince) OutsideSince = Now;
                if (GapToLeaf(*Pawn) >= 95.) Key(EKeys::S, IE_Released);
                if (Now - OutsideSince.GetValue() > .60)
                {
                    Key(EKeys::S, IE_Released);
                    Key(EKeys::W, IE_Pressed);
                    Started = Now;
                    Stage = EStage::Walk;
                }
            }
            if (Stage == EStage::Backoff && Now - Started > 2.)
            {
                Test.AddError(TEXT("Actual reverse movement did not clear the E1 approach and wait out its .50s expiry."));
                return true;
            }
            return false;
        case EStage::Walk:
            if (Now - Started < .85 || (!WaitForContact(*Pawn, PlayerGait::Walk) && Now - Started < 1.75)) return false;
            if (!CheckContact(*Runtime, *Pawn, PlayerGait::Walk, 1)) return true;
            Key(EKeys::W, IE_Released);
            UnwatchDoor();
            if (!SetApproach(*Runtime, *Pawn, true)) return true;
            Key(EKeys::LeftControl, IE_Pressed);
            Key(EKeys::W, IE_Pressed);
            Started = Now;
            Stage = EStage::Fast;
            return false;
        case EStage::Fast:
            if (Now - Started < .85 || (!WaitForContact(*Pawn, PlayerGait::Run) && Now - Started < 1.75)) return false;
            CheckContact(*Runtime, *Pawn, PlayerGait::Run, 1);
            Test.TestTrue(TEXT("Actual body rattle never gives either key or releases either lock"),
                !Runtime->GetReception()->HasKey() && !Runtime->GetExitInteraction()->HasStairKey() &&
                Runtime->GetReception()->IsDoorLocked(Runtime->GetReceptionEdge(0)) &&
                Runtime->GetExitInteraction()->IsDoorLocked(Runtime->GetExitDoorEdge()));
            return true;
        }
        return true;
    }

private:
    enum class EStage { Handoff, Slow, StillNear, Backoff, Walk, Fast };

    void Key(const FKey& Input, EInputEvent Event)
    {
        auto* Controller = Player.Get();
        auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
        if (Controller && Viewport && Viewport->Viewport)
            Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                Input, Event, FPlatformTime::Cycles64()));
    }

    void UnwatchDoor()
    {
        if (auto* Door = DoorWatch.Get(); Door && Listener.IsValid()) Door->OnDoorCue.Remove(Listener);
        Listener.Reset();
    }

    bool SetApproach(AFrontRoomsProceduralWorld& Runtime, AFrontRoomsProceduralPreviewCharacter& Pawn, bool bExit)
    {
        const auto Edge = bExit ? Runtime.GetExitDoorEdge() : Runtime.GetReceptionEdge(0);
        const FIntPoint Across = Edge.bNorth ? FIntPoint(0, 1) : FIntPoint(1, 0);
        constexpr double Tile = frontrooms::migration::MapConstants::CellSizeMeters * 100.;
        const FVector Local((Edge.Cell.Y + .5 + Across.Y * .5) * Tile, (Edge.Cell.X + .5 + Across.X * .5) * Tile, 0.);
        const auto MapTransform = Runtime.GetActorTransform();
        const auto Centre = MapTransform.TransformPosition(Local);
        Runtime.RefreshAtWorldLocation(Centre + FVector::UpVector * 90.);
        auto* Door = Runtime.FindLoadedDoor(Edge);
        if (!Test.TestTrue(TEXT("Actual E1 or active EXIT starts shut and locked"),
            Door && Door->IsOpeningLocked() && Door->GetDoorOpenAngle() <= .5f)) return false;

        auto* Capsule = Pawn.GetCapsuleComponent();
        const double HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsLockedBodyFixture), false, &Pawn);
        const FTransform Frame = Door->GetActorTransform();
        for (const float Side : {-1.f, 1.f})
        {
            const FVector Start = Frame.TransformPosition(FVector(55., Side * 94., 0.));
            const FVector Heading = Frame.TransformVectorNoScale(FVector(0., -Side, 0.)).GetSafeNormal2D();
            FHitResult Floor;
            if (!Pawn.GetWorld()->LineTraceSingleByChannel(Floor, Start + FVector::UpVector * 78.,
                Start - FVector::UpVector * 38., ECC_Pawn, Query) || Floor.ImpactNormal.Z < .9f) continue;
            const FVector Stand(Start.X, Start.Y, Floor.ImpactPoint.Z + HalfHeight + 2.15);
            UWorld* World = Pawn.GetWorld();
            if (World->OverlapBlockingTestByChannel(Stand, FQuat::Identity, ECC_Pawn, Body, Query) ||
                World->SweepTestByChannel(Stand, Stand + Heading * 40., FQuat::Identity, ECC_Pawn, Body, Query)) continue;
            FHitResult Hit;
            if (!World->LineTraceSingleByChannel(Hit, Stand, Stand + Heading * 115., ECC_Pawn, Query) ||
                Hit.GetActor() != Door) continue;

            Pawn.GetCharacterMovement()->StopMovementImmediately();
            Pawn.SetActorLocationAndRotation(Stand, Heading.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
            Player->SetControlRotation(Heading.Rotation());
            DoorWatch = Door;
            const FVector Normal = MapTransform.TransformVectorNoScale(FVector(Across.Y, Across.X, 0.));
            ExpectedCell = FVector::DotProduct(Stand - Centre, Normal) < 0. ? Edge.Cell : Edge.Cell + Across;
            Cues = 0;
            CuePosition = FVector::ZeroVector;
            Listener = Door->OnDoorCue.AddLambda([this](const AFrontRoomsStreamedDoor&, const FFrontRoomsDoorCue& Cue)
            {
                if (Cue.Kind != EFrontRoomsDoorCue::Locked || !Cue.bPlayerAction) return;
                ++Cues;
                CuePosition = Cue.Position;
            });
            return true;
        }
        Test.AddError(FString::Printf(TEXT("No clear capsule approach to actual locked edge %s."), *Edge.Cell.ToString()));
        return false;
    }

    double GapToLeaf(const AFrontRoomsProceduralPreviewCharacter& Pawn) const
    {
        const auto* Door = DoorWatch.Get();
        return Door ? FMath::Abs(Door->GetActorTransform().InverseTransformPosition(Pawn.GetActorLocation()).Y) : 0.;
    }

    bool WaitForContact(const AFrontRoomsProceduralPreviewCharacter& Pawn, PlayerGait Gait) const
    {
        const double Gap = GapToLeaf(Pawn);
        return Gap >= 28. && Gap <= 49. && Pawn.GetPlayerGait() == Gait &&
            Pawn.GetCharacterMovement()->MaxWalkSpeed == 0.f && Pawn.GetVelocity().SizeSquared2D() < 1.;
    }

    bool CheckContact(AFrontRoomsProceduralWorld& Runtime, const AFrontRoomsProceduralPreviewCharacter& Pawn,
        PlayerGait Gait, int32 ExpectedCues) const
    {
        const auto* Door = DoorWatch.Get();
        const auto* Floor = Runtime.GetPhone()->GetRecords().Floor(Runtime.GetOpeningFloor());
        const FString Case = FString::Printf(TEXT("stage %d, gap %.2fcm, gait %d, max speed %.2f"), int32(Stage),
            GapToLeaf(Pawn), int32(Pawn.GetPlayerGait()), Pawn.GetCharacterMovement()->MaxWalkSpeed);
        const bool bBody = Test.TestTrue(TEXT("Actual keyboard movement stops at the locked leaf: ") + Case,
            Door && Door->IsOpeningLocked() && Door->GetDoorOpenAngle() <= .5f && WaitForContact(Pawn, Gait));
        const bool bCues = Test.TestEqual(TEXT("At most one accepted rattle for this approach: ") + Case, Cues, ExpectedCues);
        const bool bMark = Test.TestTrue(TEXT("The actual floor's phone mark agrees with that cue: ") + Case,
            Floor && (Floor->Marks.Contains(FFrontRoomsPhoneMapMark{EFrontRoomsPhoneMapMark::LockedDoor, ExpectedCell}) == (ExpectedCues == 1)));
        const bool bAtLock = Test.TestTrue(TEXT("Existing audio and Relay cue retained a physical door-hardware position: ") + Case,
            ExpectedCues == 0 || (Door && FVector::DistSquared2D(CuePosition, Door->GetActorLocation()) <= FMath::Square(110.)));
        return bBody && bCues && bMark && bAtLock;
    }

    FAutomationTestBase& Test;
    FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
    const double Deadline;
    TWeakObjectPtr<APlayerController> Player;
    TWeakObjectPtr<AFrontRoomsStreamedDoor> DoorWatch;
    FDelegateHandle Listener;
    TOptional<double> OutsideSince;
    FIntPoint ExpectedCell = FIntPoint::ZeroValue;
    FVector CuePosition = FVector::ZeroVector;
    EStage Stage = EStage::Handoff;
    double Started = 0.;
    double NextStart = 0.;
    bool bSpaceHeld = false;
    int32 HandoffFrames = 0;
    int32 Cues = 0;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLockedBodyContactPlayTest, "FrontRooms.Doors.Play.LockedBodyContact",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLockedBodyContactPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLockedBodyContactRun(*this));
    return true;
}

#endif
