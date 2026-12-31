#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "../../../UnrealCore/FrontRoomsSP1Flume.hpp"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP1;

    class FPlaySlide final : public IAutomationLatentCommand
    {
    public:
        explicit FPlaySlide(FAutomationTestBase& InTest)
            : Test(InTest), Timeout(FPlatformTime::Seconds() + 70.) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Player ? Cast<AFrontRoomsStructuresSP1Walker>(Player->GetPawn()) : nullptr;
            if (FPlatformTime::Seconds() > Timeout)
            {
                Test.AddError(FString::Printf(TEXT("SP1 timed out in step %d at spline distance %.3f and splash %.3f."), Step,
                    Pawn ? Pawn->Slide().Distance() : -1.f, Pawn ? Pawn->Slide().Splash() : -1.f));
                return true;
            }
            if (!Pawn || !Mode || !Viewport->Viewport || GFrameCounter <= ObserveAfter) return false;

            const auto Send = [&](const FKey& Key, EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0), Key, Event, FPlatformTime::Cycles64()));
            };
            const auto Press = [&](const FKey& Key)
            {
                Send(Key, IE_Pressed);
                Send(Key, IE_Released);
                ObserveAfter = GFrameCounter + 2;
            };
            const auto HasCapsule = [&]() { return Pawn->GetCapsuleComponent()->GetCollisionEnabled() != ECollisionEnabled::NoCollision; };

            switch (Step)
            {
            case 0:
            {
                if (!Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;
                Test.TestTrue(TEXT("The playable map spawns at the original west arrival"),
                    FVector::Dist2D(Pawn->GetSlideFeet(), ToWorld(Source::Stops()[0].floor)) < 1.);
                const auto& Scene = Mode->GetScene();
                FLinearColor Red, Green;
                Test.TestTrue(TEXT("Arrival has a driven red lens"), Scene.ReadSignal(Red, Green) && Red.R > 2.f && Green.G < .05f);
                Test.TestEqual(TEXT("Twelve original shell LOD groups are registered"), Scene.Shell().Num(), 12);
                Test.TestEqual(TEXT("Four separate authored low-run colliders are registered"), Scene.LowPrisms().Num(), 4);
                for (const auto& Box : Scene.LowPrisms())
                    Test.TestTrue(TEXT("The low run retains actual pawn collision"), Box.IsValid() &&
                        Box->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block);
                for (const auto& Cluster : Scene.Shell())
                    for (const auto& Mesh : Cluster.Lods)
                    {
                        const auto* Primitive = Mesh.Get();
                        Test.TestTrue(TEXT("The laminate draw has no collider and nine original roles"),
                            Primitive && Primitive->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                                Primitive->GetNumMaterials() == static_cast<int32>(Source::FlumeMaterialNames.size()));
                        if (Primitive)
                        {
                            int32 Id = 0;
                            for (const auto Name : Source::FlumeMaterialNames)
                            {
                                auto* Material = Primitive->GetMaterial(Id++);
                                const FString Expected = FString(TEXT("M_")) + UTF8_TO_TCHAR(Name.data());
                                Test.TestTrue(TEXT("SP1 slot points to its authored surface package"), Material && Material->GetName() == Expected);
                                Test.TestEqual(TEXT("Light comes through the milky sections alone"),
                                    Material && Material->GetShadingModels().HasShadingModel(MSM_TwoSidedFoliage), Name.starts_with("Prop_Gelcoat_SLA_"));
                            }
                        }
                    }
                Press(EKeys::E);
                ++Step;
                return false;
            }
            case 1:
                Test.TestFalse(TEXT("E on the arrival deck cannot begin the ride"), Pawn->Slide().IsRiding());
                Press(EKeys::RightBracket);
                ++Step;
                return false;
            case 2:
            {
                if (Pawn->GetStop() != 1 || !Pawn->GetCharacterMovement()->IsMovingOnGround()) return false;
                Test.TestTrue(TEXT("Next stop uses the real, grounded tub footprint"),
                    Source::InTub(ToLocal(Pawn->GetSlideFeet())));
                if (Pawn->Slide().IsRed()) return false;
                FLinearColor Red, Green;
                Test.TestTrue(TEXT("After the authored delay at the tub the real signal changes to green"),
                    Mode->GetScene().ReadSignal(Red, Green) && Red.R < .05f && Green.G > 1.f);
                Press(EKeys::C);
                ++Step;
                return false;
            }
            case 3:
                if (!Pawn->IsRelay()) return false;
                Press(EKeys::E);
                ++Step;
                return false;
            case 4:
                Test.TestFalse(TEXT("E cannot start the ride in the Relay body"), Pawn->Slide().IsRiding());
                Press(EKeys::C);
                ++Step;
                return false;
            case 5:
                if (Pawn->IsRelay()) return false;
                Pawn->GoToStop(1);
                Press(EKeys::E);
                ++Step;
                return false;
            case 6:
                if (!Pawn->Slide().IsRiding()) return false;
                Test.TestTrue(TEXT("E owns motion and disables the standing capsule during the slide"),
                    !HasCapsule() && Pawn->GetCharacterMovement()->MovementMode == MOVE_None);
                ObserveAfter = GFrameCounter + 2;
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::MouseX, 120.f, .016f, 1, FPlatformTime::Cycles64()));
                ++Step;
                return false;
            case 7:
            {
                const float Limit = FMath::Abs(FMath::FindDeltaAngleDegrees(
                    Mode->GetPath().Heading(Mode->GetPath().SampleAt(Pawn->Slide().Distance())), Pawn->Slide().Yaw()));
                Test.TestTrue(FString::Printf(TEXT("Live mouse input clamps view-relative aim at 70 degrees (measured %.3f, controller %.3f)"),
                    Limit, Player->GetControlRotation().Yaw), FMath::IsNearlyEqual(Limit, 70.f, 1e-3f));
                Press(EKeys::R);
                ++Step;
                return false;
            }
            case 8:
                if (Pawn->Slide().IsRiding()) return false;
                Test.TestTrue(TEXT("R re-enters the indexed tub and restores standing collision"),
                    HasCapsule() && Pawn->GetStop() == 1 && Source::InTub(ToLocal(Pawn->GetSlideFeet())) &&
                    FMath::IsNearlyZero(Player->GetControlRotation().Pitch, .01));
                Press(EKeys::E);
                ++Step;
                return false;
            case 9:
                if (!Pawn->Slide().IsRiding()) return false;
                ++Step;
                return false;
            default:
                if (Pawn->Slide().IsRiding())
                {
                    const float Splash = Pawn->Slide().Splash();
                    if (Splash >= 0.f)
                    {
                        Test.TestTrue(TEXT("The eased splash does not restore standing collision early"),
                            Splash < 1.f && !HasCapsule());
                        if (LastSplash < 0.f) SplashStart = World->GetTimeSeconds() - Splash * .6;
                        LastSplash = Splash;
                    }
                    return false;
                }
                Test.TestTrue(TEXT("Landing occurs once the 0.6-second source splash passes its one-time boundary"),
                    LastSplash >= 0.f && LastSplash < 1.f && Pawn->Slide().Splash() >= 1.f && HasCapsule() &&
                    World->GetTimeSeconds() - SplashStart >= .599 &&
                    World->GetTimeSeconds() - SplashStart <= .601 + 2. * World->GetDeltaSeconds());
                Test.TestTrue(TEXT("The restored standing pawn is inside the source landing pool facing east"),
                    FVector::Dist(Pawn->GetSlideFeet(), ToWorld(Source::RideEnd) + FVector(0., 0., 2.)) < 4. &&
                    FMath::IsNearlyEqual(Player->GetControlRotation().Yaw, 90., .1) &&
                    FMath::IsNearlyZero(Player->GetControlRotation().Pitch, .01) && Pawn->GetStop() == 1);
                FHitResult PoolBed;
                const FVector Slab = ToWorld(Source::RideEnd);
                const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP1PoolBed), false, Pawn);
                Test.TestTrue(TEXT("A physics ray finds the actual landing pool bed at minus 95 cm"),
                    World->LineTraceSingleByChannel(PoolBed, Slab + FVector(0., 0., 30.), Slab - FVector(0., 0., 10.),
                        ECC_Visibility, Query) && FMath::IsNearlyEqual(PoolBed.ImpactPoint.Z, -95., .15));
                FHitResult Ramp;
                const FVector Egress = ToWorld({6.f, -.95f + 3.5f * .158f, 12.75f});
                Test.TestTrue(TEXT("The original six-riser egress uses a continuous rising collision ramp"),
                    World->LineTraceSingleByChannel(Ramp, Egress + FVector(0., 0., 20.), Egress - FVector(0., 0., 20.),
                        ECC_Visibility, Query) && FVector::Dist(Ramp.ImpactPoint, Egress) < .2 &&
                    Ramp.ImpactNormal.Z > .8 && Ramp.ImpactNormal.Z < .99);
                return true;
            }
        }

    private:
        FAutomationTestBase& Test;
        double Timeout;
        uint64 ObserveAfter = 0;
        int32 Step = 0;
        float LastSplash = -1.f;
        double SplashStart = 0.;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1SlidePlayTest, "FrontRooms.Structures.SP1.Slide.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP1SlidePlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPlaySlide(*this));
    return true;
}

#endif
