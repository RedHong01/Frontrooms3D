#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStreamedDoor.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    class FTouchWorldViewportRun final : public IAutomationLatentCommand
    {
    public:
        explicit FTouchWorldViewportRun(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 55.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("World tap timed out at live step %d."), Step));
                return Finish();
            }
            if (!Player || !Mode || !Viewport->Viewport) return false;
            const auto Space = [&](EInputEvent Type)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, INPUTDEVICEID_NONE, EKeys::SpaceBar, Type, FPlatformTime::Cycles64()));
            };
            if (bReleaseTitle)
            {
                Space(IE_Released);
                bReleaseTitle = false;
            }
            auto* Runtime = Mode->GetRuntimeWorld();
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Phone || !Pawn || (Step == 0 && !Phone->IsLiveForPhone()))
            {
                if (FPlatformTime::Seconds() >= NextStart)
                {
                    Space(IE_Pressed);
                    bReleaseTitle = true;
                    NextStart = FPlatformTime::Seconds() + .75;
                }
                return false;
            }
            if (Step == 0 && ++HandoffFrames <= 3) return false;
            auto* Gate = Runtime->GetReception();
            const auto* Station = Runtime->GetOpeningStation();
            auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
            if (!Station || !Gate || !Camera) return false;
            if (!Test.TestTrue(TEXT("The authored world tap targets are present"),
                Station->PlacardTarget.IsValid() && Station->KeyTarget.IsValid())) return Finish();

            const FTouchId Finger(FInputDeviceId::CreateFromInternalId(0), ETouchIndex::Touch1);
            const auto Send = [&](ETouchType::Type Type, FVector2D P)
            {
                return Viewport->InputTouch(Viewport->Viewport, Finger, Type, P,
                    Type == ETouchType::Ended ? 0.f : 1.f, FPlatformTime::Cycles64());
            };
            const auto Tap = [&](FVector2D P)
            {
                const bool bBegan = Send(ETouchType::Began, P);
                const bool bEnded = Send(ETouchType::Ended, P);
                return bBegan && bEnded;
            };

            switch (Step)
            {
            case 0:
            {
                const FVector Target = Station->PlacardTarget->Bounds.Origin;
                FaceOffCentre(*Player, *Pawn, *Camera, Target + Station->PlacardPose.GetRotation().GetForwardVector() * 140., Target);
                break;
            }
            case 1:
            {
                const FVector Target = Station->PlacardTarget->Bounds.Origin;
                if (!Test.TestTrue(TEXT("The screen tap is on the right-hand world target outside the central aim ray"),
                    Project(*Player, Target, TapPixel) &&
                    Hits(*Player, *Station->PlacardTarget.Get(), TapPixel) &&
                    !Hits(*Player, *Station->PlacardTarget.Get(), Middle(*Player)))) return Finish();
                Send(ETouchType::Began, TapPixel);
                Send(ETouchType::Moved, TapPixel + FVector2D(12,0));
                Send(ETouchType::Moved, TapPixel);
                Send(ETouchType::Ended, TapPixel);
                if (!Test.TestFalse(TEXT("A look drag that returns to its origin cannot use the placard"), Gate->IsCloseUpOpen()))
                    return Finish();
                break;
            }
            case 2:
                if (!Test.TestTrue(TEXT("A short touch on the same off-centre screen point opens the real evacuation plan"),
                    Tap(TapPixel) && Gate->IsCloseUpOpen())) return Finish();
                break;
            case 3:
            {
                if (!Gate->HasRead()) return false;
                if (!Test.TestTrue(TEXT("The real reception read completes before its key can be taken"), Gate->HandleEscape()))
                    return Finish();
                const FVector Key = Station->KeyTarget->Bounds.Origin;
                FaceOffCentre(*Player, *Pawn, *Camera, Key + FVector(-190., 0., 68.), Key);
                break;
            }
            case 4:
            {
                if (!Phone->IsLiveForPhone()) return false;
                FVector2D KeyPixel;
                if (!Test.TestTrue(TEXT("The real key projects into the right-hand world view"),
                    Project(*Player, Station->KeyTarget->Bounds.Origin, KeyPixel) &&
                    Hits(*Player, *Station->KeyTarget.Get(), KeyPixel))) return Finish();
                const TArray<FVector2D> Offsets = {{0.,-22.},{0.,22.},{-22.,0.},{22.,0.}};
                const auto* Offset = Offsets.FindByPredicate([&](FVector2D Candidate)
                {
                    return !Hits(*Player, *Station->KeyTarget.Get(), KeyPixel + Candidate);
                });
                if (!Test.TestNotNull(TEXT("An original 22-point ring ray reaches a key outside the centre tap"), Offset))
                    return Finish();
                TapPixel = KeyPixel + *Offset;

                auto* Blocker = World->SpawnActor<AActor>();
                if (!Test.TestNotNull(TEXT("A solid test occluder can be placed between the camera and the authored key"), Blocker))
                    return Finish();
                Occluder = Blocker;
                auto* Box = NewObject<UBoxComponent>(Blocker);
                Blocker->SetRootComponent(Box);
                Box->SetBoxExtent(FVector(30.,55.,55.));
                Box->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
                Box->SetCollisionResponseToAllChannels(ECR_Ignore);
                Box->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
                Box->RegisterComponent();
                Blocker->SetActorLocation((Station->KeyTarget->Bounds.Origin + Camera->GetComponentLocation()) * .5);
                break;
            }
            case 5:
                if (!Test.TestTrue(TEXT("The view accepts the same scene tap with the nearer real solid in place"),
                    Tap(TapPixel))) return Finish();
                if (!Test.TestFalse(TEXT("The nearer real solid blocks nearby-key rays"), Gate->HasKey())) return Finish();
                if (auto* Blocker = Occluder.Get()) Blocker->Destroy();
                Occluder.Reset();
                break;
            default:
                if (!Test.TestTrue(TEXT("After removing the blocker, the same missed-centre touch picks up the real nearby key"),
                    Tap(TapPixel) && Gate->HasKey())) return Finish();
                Test.AddInfo(TEXT("Real viewport deprojection used an off-centre plan and the original occlusion-checked 22-point nearby-key ring."));
                return Finish();
            }
            ++Step;
            return false;
        }

    private:
        static void FaceOffCentre(APlayerController& Player, APawn& Pawn, UCameraComponent& Camera, FVector Eye, FVector Target)
        {
            const FVector CameraOffset = Camera.GetComponentLocation() - Pawn.GetActorLocation();
            Pawn.SetActorLocation(Eye - CameraOffset, false, nullptr, ETeleportType::TeleportPhysics);
            FRotator View = (Target - Eye).Rotation();
            View.Yaw -= 17.;
            Player.SetControlRotation(View);
        }

        static FVector2D Middle(APlayerController& Player)
        {
            int32 W = 0, H = 0;
            Player.GetViewportSize(W, H);
            return FVector2D(W, H) * .5;
        }

        static bool Project(APlayerController& Player, FVector WorldPoint, FVector2D& Pixel)
        {
            const FVector2D Centre = Middle(Player);
            return Player.ProjectWorldLocationToScreen(WorldPoint, Pixel, false) &&
                Pixel.X > Centre.X + 25. && Pixel.X < Centre.X * 2. - 45. && Pixel.Y > 70. && Pixel.Y < Centre.Y * 2. - 25.;
        }

        static bool Hits(APlayerController& Player, UPrimitiveComponent& Component, FVector2D Pixel)
        {
            FVector Start, Direction;
            if (!Player.DeprojectScreenPositionToWorld(Pixel.X, Pixel.Y, Start, Direction)) return false;
            FHitResult Hit;
            return Component.LineTraceComponent(Hit, Start, Start + Direction * AFrontRoomsStreamedDoor::Reach, FCollisionQueryParams{});
        }

        bool Finish()
        {
            if (auto* Actor = Occluder.Get()) Actor->Destroy();
            return true;
        }

        FAutomationTestBase& Test;
        const double Deadline;
        double NextStart = 0.;
        FVector2D TapPixel = FVector2D::ZeroVector;
        TWeakObjectPtr<AActor> Occluder;
        int32 Step = 0, HandoffFrames = 0;
        bool bReleaseTitle = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTouchWorldTapPlayTest, "FrontRooms.Touch.Play.WorldTap",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTouchWorldTapPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FTouchWorldViewportRun>(*this));
    return true;
}

#endif
