#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsViewportAudit.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "../../../UnrealCore/FrontRoomsPlayerMovement.hpp"

#include "Components/CapsuleComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using frontrooms::migration::PlayerGait;
    using frontrooms::migration::PlayerMovement;

    constexpr int32 CampaignSeed = 20656951;
    constexpr float FollowSpeed = PlayerMovement::SlowCm * .8f;

    struct FDoorApproach
    {
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        FVector Centre = FVector::ZeroVector;
        FVector Heading = FVector::ZeroVector;
    };

    FDoorApproach FindApproach(UWorld& World, const AFrontRoomsProceduralWorld& Runtime,
        const AFrontRoomsProceduralPreviewCharacter& Pawn)
    {
        const auto* Capsule = Pawn.GetCapsuleComponent();
        const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsSlowDoorFixture), false, &Pawn);
        FDoorApproach Best;
        double BestDistance = FMath::Square(2600.);
        for (TActorIterator<AFrontRoomsStreamedDoor> It(&World); It; ++It)
        {
            auto* Door = *It;
            const double Distance = FVector::DistSquared2D(Door->GetActorLocation(), Pawn.GetActorLocation());
            if (Distance >= BestDistance || Runtime.FindLoadedDoor(Door->GetEdgeKey()) != Door ||
                !Door->RelayMayOpen() || Door->IsBroken() || Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest ||
                Door->GetDoorOpenAngle() > .5f) continue;

            const FTransform Frame = Door->GetActorTransform();
            for (const float Side : {-1.f, 1.f})
            {
                const FVector Heading = Frame.TransformVectorNoScale(FVector(0., -Side, 0.)).GetSafeNormal2D();
                const FVector Start = Frame.TransformPosition(FVector(56., Side * 90., 0.));
                FHitResult Floor;
                if (!World.LineTraceSingleByChannel(Floor, Start + FVector::UpVector * 80.,
                    Start - FVector::UpVector * 30., ECC_Pawn, Query) || Floor.ImpactNormal.Z < .9) continue;

                const FVector Centre(Start.X, Start.Y, Floor.ImpactPoint.Z + HalfHeight + 2.2);
                if (World.OverlapBlockingTestByChannel(Centre, FQuat::Identity, ECC_Pawn, Body, Query) ||
                    World.SweepTestByChannel(Centre, Centre + Heading * 48., FQuat::Identity, ECC_Pawn, Body, Query)) continue;

                FHitResult Leaf;
                if (!World.LineTraceSingleByChannel(Leaf, Centre, Centre + Heading * 125., ECC_Pawn, Query) ||
                    Leaf.GetActor() != Door) continue;

                Best = {Door, Centre, Heading};
                BestDistance = Distance;
                break;
            }
        }
        return Best;
    }

    class FSlowContactRun final : public IAutomationLatentCommand
    {
    public:
        explicit FSlowContactRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.) {}

        ~FSlowContactRun() override
        {
            if (bTitlePressed) Key(EKeys::SpaceBar, IE_Released);
            Release();
        }

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Slow body-door client timed out at stage %u."), static_cast<uint32>(Stage)));
                return true;
            }
            if (!Mode || !Controller || !Viewport->Viewport) return false;
            Player = Controller;
            if (bTitlePressed)
            {
                Key(EKeys::SpaceBar, IE_Released);
                bTitlePressed = false;
            }

            auto* Runtime = Mode->GetRuntimeWorld();
            const auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Controller->GetPawn());
            if (Stage == EStage::Handoff)
            {
                if (!Pawn || !Phone || !PhoneInHand.Ready(*Runtime) || !Phone->IsLiveForPhone())
                {
                    if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextStart)
                    {
                        Key(EKeys::SpaceBar, IE_Pressed);
                        bTitlePressed = true;
                        NextStart = FPlatformTime::Seconds() + .75;
                    }
                    return false;
                }
                if (Controller->IsMoveInputIgnored() || ++HandoffFrames <= 3) return false;
                if (!Runtime->IsStreamSettled()) return false;  // rooms from behind the title get their collision during the next frames
                if (!Test.TestEqual(TEXT("The real campaign handed off the requested fixed seed"), Runtime->Seed, CampaignSeed) ||
                    !Test.TestTrue(TEXT("The real campaign has body doors enabled"), Runtime->bBodyDoors)) return true;

                Approach = FindApproach(*World, *Runtime, *Pawn);
                if (!Test.TestTrue(TEXT("A real streamed leaf has an unobstructed capsule approach and blocking face"),
                    Approach.Door.IsValid())) return true;
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocationAndRotation(Approach.Centre, Approach.Heading.Rotation(), false, nullptr,
                    ETeleportType::TeleportPhysics);
                Controller->SetControlRotation(Approach.Heading.Rotation());
                Test.AddInfo(FString::Printf(TEXT("Seed %d, streamed door %s, clear starting capsule %s."),
                    Runtime->Seed, *Approach.Door->GetEdgeKey().Cell.ToString(), *Approach.Centre.ToCompactString()));
                Stage = EStage::Press;
                return false;
            }

            auto* Door = Approach.Door.Get();
            if (!Test.TestTrue(TEXT("The possessed pawn and selected door stayed in the live campaign"),
                Pawn && Door && Runtime && Runtime->FindLoadedDoor(Door->GetEdgeKey()) == Door)) return true;

            const double Now = World->GetTimeSeconds();
            if (Stage == EStage::Press)
            {
                if (!Audit.Ready(Test, *Viewport, TEXT("campaign-ordinary-shut-door"), Runtime->Seed)) return false;
                Key(EKeys::LeftShift, IE_Pressed);
                Key(EKeys::W, IE_Pressed);
                bMovementPressed = true;
                Started = Now;
                Stage = EStage::Move;
                return false;
            }
            if (Stage == EStage::Move)
            {
                const FVector Centre = Pawn->GetActorLocation();
                const float Speed = Pawn->GetCharacterMovement()->MaxWalkSpeed;
                bSawSlowApproach |= Pawn->GetPlayerGait() == PlayerGait::Slow &&
                    FMath::IsNearlyEqual(Speed, PlayerMovement::SlowCm, .01f) &&
                    FVector::DotProduct(Centre - Approach.Centre, Approach.Heading) > 8.;
                if (Speed == 0.f && Door->GetDoorOpenAngle() == 0.f && Pawn->GetPlayerGait() == PlayerGait::Slow &&
                    Pawn->GetVelocity().SizeSquared2D() < 1.)
                {
                    LeanElapsed += FMath::Min(World->GetDeltaSeconds(), .25f);
                    LeanCentre = Centre;
                    bSawLean = true;
                }
                if (Door->IsFollowingBody() && FMath::IsNearlyEqual(Speed, FollowSpeed, .01f))
                {
                    ScaledSpeed = Speed;
                    ScaledTravel = FVector::DotProduct(Centre - LeanCentre, Approach.Heading);
                    if (bSawLean && ScaledTravel > .25)
                    {
                        ReleasedAngle = Door->GetDoorOpenAngle();
                        Release();
                        Started = Now;
                        Stage = EStage::Settle;
                        return false;
                    }
                }
                if (Now - Started < 4.) return false;

                Test.AddError(FString::Printf(TEXT("Shift+W did not complete the approach/lean/.8 sequence. "
                    "slow=%d lean=%d scale=%.3f cap=%.3f advance=%.2f cm angle=%.4f pose=%s."),
                    bSawSlowApproach, bSawLean, ScaledSpeed, Speed, ScaledTravel, Door->GetDoorOpenAngle(),
                    *Centre.ToCompactString()));
                return true;
            }

            if (Now - Started < .25) return false;
            Test.TestTrue(TEXT("Real Shift+W walked into the leaf in the original Slow gait"), bSawSlowApproach);
            Test.TestTrue(TEXT("The held input braked the capsule during the facing lean"),
                bSawLean && LeanElapsed >= .10);
            Test.TestTrue(TEXT("While following, the capsule moved under exactly .8 of its Slow speed cap"),
                FMath::IsNearlyEqual(ScaledSpeed, FollowSpeed, .01f) && ScaledTravel > .25);
            Test.TestTrue(TEXT("Following opened a partial angle and left it there after both keys were released"),
                ReleasedAngle >= 3.f && ReleasedAngle < AFrontRoomsStreamedDoor::PassableDegrees &&
                FMath::IsNearlyEqual(Door->GetDoorOpenAngle(), ReleasedAngle, .001f) &&
                Door->GetDoorMotion() == EFrontRoomsDoorMotion::Rest && Pawn->GetPlayerGait() == PlayerGait::Still &&
                !Door->IsPassable() && !Door->IsLogicallyOpen());
            Test.AddInfo(FString::Printf(TEXT("Observed lean %.3fs, slow cap %.3f cm/s, advance %.3f cm, held leaf %.4f degrees."),
                LeanElapsed, ScaledSpeed, ScaledTravel, ReleasedAngle));
            return true;
        }

    private:
        enum class EStage : uint8 { Handoff, Press, Move, Settle };

        void Key(FKey InKey, EInputEvent Event) const
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            if (auto* Controller = Player.Get(); Controller && Viewport && Viewport->Viewport)
                Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, InKey,
                    Event, FPlatformTime::Cycles64()));
        }

        void Release()
        {
            if (!bMovementPressed) return;
            Key(EKeys::W, IE_Released);
            Key(EKeys::LeftShift, IE_Released);
            bMovementPressed = false;
        }

        FAutomationTestBase& Test;
        TWeakObjectPtr<APlayerController> Player;
        FDoorApproach Approach;
        EStage Stage = EStage::Handoff;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        FrontRoomsViewportAudit::FFrame Audit;
        double Deadline = 0., NextStart = 0., Started = 0., LeanElapsed = 0.;
        int32 HandoffFrames = 0;
        bool bTitlePressed = false, bMovementPressed = false, bSawSlowApproach = false, bSawLean = false;
        FVector LeanCentre = FVector::ZeroVector;
        float ScaledSpeed = 0.f, ReleasedAngle = 0.f;
        double ScaledTravel = 0.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSlowContactPlayTest, "FrontRooms.Doors.Play.SlowContact",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSlowContactPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FSlowContactRun>(*this));
    return true;
}

#endif
