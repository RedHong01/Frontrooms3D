#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresSP3Materials.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SphereComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;

    bool CheckWitnesses(FAutomationTestBase& Test, const AActor& Owner, const AActor& Pawn)
    {
        TInlineComponentArray<UCapsuleComponent*> Capsules;
        TInlineComponentArray<USphereComponent*> Spheres;
        TInlineComponentArray<UDynamicMeshComponent*> Meshes;
        Owner.GetComponents(Capsules);
        Owner.GetComponents(Spheres);
        Owner.GetComponents(Meshes);
        Meshes.RemoveAll([](const auto* Draw)
        {
            const auto* Material = Draw->GetMaterial(0);
            return !Material || Material->GetPathName() != FrontRoomsStructuresSP3Materials::WitnessMaterial;
        });
        if (!Test.TestTrue(TEXT("The live Run district mounts two original meshes and four independent witness shapes"),
            Meshes.Num() == 2 && Capsules.Num() == 2 && Spheres.Num() == 2)) return false;

        const FVector CapturedFeet(1050., 1629.998779296875, 900.);
        const FVector CapturedForward(-1.1920929e-7, -1.00000012, 0.);
        const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsSP5Witness), false, &Pawn);
        bool bOk = true;
        for (const auto& SourcePose : Source::RelayWitnesses)
        {
            const FVector Feet = ToWorld(SourcePose.feet);
            const FVector Facing = (ToWorld(SourcePose.facing) - Feet).GetSafeNormal2D();
            const FVector BodyCentre = Feet + FVector(0., 0., 87.5);
            const FVector HeadCentre = Feet + FVector(0., 0., 190.);
            const auto* Body = Capsules.FindByPredicate([&](const auto* C)
            {
                return C->GetComponentLocation().Equals(BodyCentre, .01);
            });
            const auto* Head = Spheres.FindByPredicate([&](const auto* C)
            {
                return C->GetComponentLocation().Equals(HeadCentre, .01);
            });
            const auto* Match = Meshes.FindByPredicate([&](const auto* Draw)
            {
                const auto Transform = Draw->GetComponentTransform();
                return Transform.TransformPosition(CapturedFeet).Equals(Feet, .01) &&
                    Transform.TransformVectorNoScale(CapturedForward).GetSafeNormal().Equals(Facing, .00001);
            });
            if (!Test.TestTrue(TEXT("Each capsule, sphere and stock draw use one source floor and facing"), Body && Head && Match))
                return false;
            const auto* Draw = *Match;
            const auto* Mesh = Draw->GetMesh();
            bOk &= Test.TestTrue(TEXT("Each imported witness keeps the stock mesh and its separate collision"),
                Mesh && Mesh->VertexCount() == 1065 && Mesh->TriangleCount() == 1600 &&
                Draw->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
            bOk &= Test.TestTrue(TEXT("The stand-in has a pawn-blocking 30 cm radius capsule and a separate 15 cm radius head"),
                (*Body)->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block &&
                (*Head)->GetCollisionResponseToChannel(ECC_Pawn) == ECR_Block &&
                FMath::IsNearlyEqual((*Body)->GetUnscaledCapsuleRadius(), 30.f) &&
                FMath::IsNearlyEqual((*Body)->GetUnscaledCapsuleHalfHeight(), 87.5f) &&
                FMath::IsNearlyEqual((*Head)->GetUnscaledSphereRadius(), 15.f));
            FHitResult Hit;
            bOk &= Test.TestTrue(TEXT("An actual body line trace encounters the authored capsule"),
                (*Body)->LineTraceComponent(Hit, BodyCentre + FVector(70., 0., 0.), BodyCentre, Query) &&
                FMath::IsNearlyEqual(Hit.Distance, 40.f, .15f));
            Hit = FHitResult();
            bOk &= Test.TestTrue(TEXT("An actual head line trace encounters the authored sphere"),
                (*Head)->LineTraceComponent(Hit, HeadCentre + FVector(50., 0., 0.), HeadCentre, Query) &&
                FMath::IsNearlyEqual(Hit.Distance, 35.f, .15f));
            const FVector Beside = Feet + FVector(0., 45., 0.);
            Hit = FHitResult();
            bOk &= Test.TestTrue(TEXT("Dry plate collision supports each witness at the original local floor height"),
                Owner.GetWorld()->LineTraceSingleByChannel(Hit, Beside + FVector(0., 0., 6.),
                    Beside - FVector(0., 0., 6.), ECC_Pawn, Query) && FMath::Abs(Hit.ImpactPoint.Z - Feet.Z) < 3.5);
            Test.AddInfo(FString::Printf(TEXT("SP5 Relay witness feet=%s, facing=%s, source floor %.4fm."),
                *Feet.ToString(), *Facing.ToString(), SourcePose.feet.y));
        }
        FHitResult Cage;
        bOk &= Test.TestTrue(TEXT("The original closed cage barrier still blocks a physical approach before its stand-in"),
            Owner.GetWorld()->LineTraceSingleByChannel(Cage, ToWorld({.2f, .875f, 1.f}), ToWorld({2.6f, .875f, 1.f}),
                ECC_Pawn, Query) && FMath::IsNearlyEqual(Cage.ImpactPoint.Y, 147.5, .2));
        return bOk;
    }

    class FSP5WitnessViews final : public IAutomationLatentCommand
    {
    public:
        explicit FSP5WitnessViews(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(TEXT("The real SP5 walker did not reach both source Relay observation stops."));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker = Player ? Cast<AFrontRoomsStructuresSP5Walker>(Player->GetPawn()) : nullptr;
            const auto* District = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
            if (!District || !Walker || !Client->Viewport || GFrameCounter <= NextFrame ||
                !Walker->GetCharacterMovement()->IsMovingOnGround())
                return false;

            if (!bChecked)
            {
                if (!CheckWitnesses(Test, *District, *Walker)) return true;
                bChecked = true;
            }

            constexpr int32 Stops[] = {5, 2};
            const int32 Target = Stops[ViewIndex];
            if (Walker->GetStop() != Target)
            {
                const FKey Key = Walker->GetStop() == 0 && Target == 5 ? EKeys::LeftBracket : EKeys::RightBracket;
                const auto Device = FInputDeviceId::CreateFromInternalId(0);
                Player->InputKey(FInputKeyEventArgs(Client->Viewport, Device, Key, IE_Pressed, FPlatformTime::Cycles64()));
                Player->InputKey(FInputKeyEventArgs(Client->Viewport, Device, Key, IE_Released, FPlatformTime::Cycles64()));
                NextFrame = GFrameCounter + 2;
                return false;
            }
            const auto SourceStop = Source::Stops()[Target];
            if (!Test.TestTrue(TEXT("The real walker reaches the authored stop and uses its original camera aim"),
                FVector::Dist2D(Walker->GetFeet(), ToWorld(SourceStop.floor)) < 2. &&
                Player->GetControlRotation().Equals(View(SourceStop), .05)))
                return true;
            const TCHAR* Tag = Target == 5 ? TEXT("sp5-relay-witness-cage") : TEXT("sp5-relay-witness-ramp");
            if (!Audit.Ready(Test, *Client, Tag, 0, 6)) return false;
            return ++ViewIndex == UE_ARRAY_COUNT(Stops);
        }

    private:
        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline = FPlatformTime::Seconds() + 60.;
        uint64 NextFrame = 0;
        int32 ViewIndex = 0;
        bool bChecked = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5WitnessPlay, "FrontRooms.Structures.SP5.RelayWitness.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5WitnessPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP5WitnessViews(*this));
    return true;
}

#endif
