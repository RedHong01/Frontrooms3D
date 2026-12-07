#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP2Mode.h"
#include "../../../UnrealCore/FrontRoomsStructuresWellSpiral.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresWellStops.hpp"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Well = frontrooms::migration::structures_well;
    namespace Spiral = Well::spiral;
    namespace Source = Well::view;

    FVector At(double East, double Up, double North)
    {
        return FVector(Source::Site.north + North, Source::Site.east + East, Source::Site.up + Up) * 100.;
    }

    FVector At(Well::Point Point)
    {
        return At(Point.east, Point.up, Point.north);
    }

    TArray<FVector> MakeRoute()
    {
        TArray<FVector> Route{At(18.60, 0., .38)};
        Spiral::EmitDrySpiral([&](const auto& Record)
        {
            if constexpr (std::is_same_v<std::decay_t<decltype(Record)>, Spiral::Quad>)
            {
                if (Route.Num() == 1) Route.Add((At(Record.points[0]) + At(Record.points[3])) * .5);
                Route.Add((At(Record.points[1]) + At(Record.points[2])) * .5);
            }
        });
        Route.Add(At(17.56, Source::Gallery, 8.22));
        return Route;
    }

    class FSpiralTraversal final : public IAutomationLatentCommand
    {
        enum class EPhase
        {
            WaitForWorld, SettleWalk, Ascend, TurnAtTop, Descend, SettleRelay, SelectRelay, BlockRelay,
            RestorePlayer
        };

        FAutomationTestBase& Test;
        const TArray<FVector> Route = MakeRoute();
        const double Deadline = FPlatformTime::Seconds() + 90.;
        EPhase Phase = EPhase::WaitForWorld;
        double PhaseTime = 0.;
        int32 Waypoint = 1;
        int32 SpiralContacts = 0;
        bool bFlatLanding = false;
        int32 GateIndex = 0;
        FVector ApproachStart = FVector::ZeroVector;

        static FVector Feet(const AFrontRoomsSP2Walker& Walker)
        {
            return Walker.GetActorLocation() - FVector(0., 0., Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight());
        }

        static void Aim(APlayerController& Player, const FVector& Start, const FVector& Target)
        {
            FVector Difference = Target - Start;
            Difference.Z = 0.;
            if (!Difference.IsNearlyZero()) Player.SetControlRotation(Difference.Rotation());
        }

        static void Place(AFrontRoomsSP2Walker& Walker, const FVector& Location)
        {
            Walker.ConsumeMovementInputVector();
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
            Walker.SetActorLocation(Location + FVector(0., 0., Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.),
                false, nullptr, ETeleportType::TeleportPhysics);
        }

        void ValidateContact(const AFrontRoomsStructuresSP2Mode& Mode, const AFrontRoomsSP2Walker& Walker)
        {
            const auto& Floor = Walker.GetCharacterMovement()->CurrentFloor;
            if (!Floor.bWalkableFloor || Floor.HitResult.GetComponent() != Mode.GetCollision().SpiralWalk.Get()) return;
            ++SpiralContacts;
            bFlatLanding |= FMath::IsNearlyEqual(Floor.HitResult.ImpactPoint.Z, (Spiral::Landing + 1) * Spiral::Rise * 100., 1.5) &&
                Floor.HitResult.ImpactNormal.Z > .998;
        }

        void ReportRun(bool bUp, const FVector& Actual)
        {
            const FVector End = bUp ? Route.Last() : Route[0];
            Test.TestTrue(FString::Printf(TEXT("Normal player continuously %s B4-L and reaches its original landing (feet %s, %d spiral contacts, flat middle landing %d)"),
                    bUp ? TEXT("climbs") : TEXT("descends"), *Actual.ToString(), SpiralContacts, bFlatLanding),
                FMath::Abs(Actual.Z - End.Z) <= 5. && SpiralContacts >= 25 && bFlatLanding);
        }

    public:
        explicit FSpiralTraversal(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>() : nullptr;
            auto* Walker = Player ? Cast<AFrontRoomsSP2Walker>(Player->GetPawn()) : nullptr;
            const auto Send = [&](const FKey& Key, EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    Key, Event, FPlatformTime::Cycles64()));
            };
            const auto TapBody = [&]
            {
                Send(EKeys::C, IE_Pressed);
                Send(EKeys::C, IE_Released);
            };
            if (FPlatformTime::Seconds() > Deadline)
            {
                if (Player && Viewport->Viewport) Send(EKeys::W, IE_Released);
                Test.AddError(FString::Printf(TEXT("SP2 B4-L traversal timed out at phase %d, waypoint %d of %d, feet %s."),
                    static_cast<int32>(Phase), Waypoint, Route.Num(), Walker ? *Feet(*Walker).ToString() : TEXT("unavailable")));
                return true;
            }
            if (!Walker || !Mode || !Viewport->Viewport) return false;

            const auto* Move = Walker->GetCharacterMovement();
            const auto* Capsule = Walker->GetCapsuleComponent();
            const double Now = World->GetTimeSeconds();
            const FVector Current = Feet(*Walker);
            const auto Enter = [&](EPhase Next)
            {
                Phase = Next;
                PhaseTime = Now;
            };

            switch (Phase)
            {
                case EPhase::WaitForWorld:
                    if (!Move->IsMovingOnGround()) return false;
                    if (!Test.TestEqual(TEXT("The live ramp yields 34 centreline samples and two supported approaches"), Route.Num(), 36) ||
                        !Test.TestEqual(TEXT("Original physical entrance gates exist"), Mode->GetCollision().SpiralRelayBlockers.Num(), 2)) return true;
                    if (Walker->IsRelayBody())
                    {
                        TapBody();
                        return false;
                    }
                    Place(*Walker, Route[0]);
                    Enter(EPhase::SettleWalk);
                    break;
                case EPhase::SettleWalk:
                    if (Now - PhaseTime < .2 || !Move->IsMovingOnGround()) return false;
                    Aim(*Player, Current, Route[Waypoint]);
                    Send(EKeys::W, IE_Pressed);
                    Enter(EPhase::Ascend);
                    break;
                case EPhase::Ascend:
                case EPhase::Descend:
                {
                    const bool bUp = Phase == EPhase::Ascend;
                    if (FVector::Dist2D(Current, Route[Waypoint]) > 14.)
                    {
                        Aim(*Player, Current, Route[Waypoint]);
                        return false;
                    }

                    ValidateContact(*Mode, *Walker);
                    const bool bAtEnd = Waypoint == (bUp ? Route.Num() - 1 : 0);
                    if (!bAtEnd)
                    {
                        Waypoint += bUp ? 1 : -1;
                        Aim(*Player, Current, Route[Waypoint]);
                        return false;
                    }

                    Send(EKeys::W, IE_Released);
                    ReportRun(bUp, Current);
                    if (bUp)
                    {
                        SpiralContacts = 0;
                        bFlatLanding = false;
                        Waypoint = Route.Num() - 2;
                        Enter(EPhase::TurnAtTop);
                        break;
                    }
                    Enter(EPhase::SettleRelay);
                    break;
                }
                case EPhase::TurnAtTop:
                    if (Now - PhaseTime < .2 || !Move->IsMovingOnGround()) return false;
                    Aim(*Player, Current, Route[Waypoint]);
                    Send(EKeys::W, IE_Pressed);
                    Enter(EPhase::Descend);
                    break;
                case EPhase::SettleRelay:
                    if (Now - PhaseTime < .2) return false;
                    Place(*Walker, GateIndex == 0 ? At(17.30, 0., .9) : At(17.56, Source::Gallery, 8.22));
                    Enter(EPhase::SelectRelay);
                    break;
                case EPhase::SelectRelay:
                    if (Now - PhaseTime < .2 || !Move->IsMovingOnGround()) return false;
                    TapBody();
                    ApproachStart = Current;
                    Aim(*Player, Current, Current + FVector(0., 100., 0.));
                    Send(EKeys::W, IE_Pressed);
                    Enter(EPhase::BlockRelay);
                    break;
                case EPhase::BlockRelay:
                {
                    if (Now - PhaseTime < .9) return false;
                    Send(EKeys::W, IE_Released);
                    const double Radius = Capsule->GetScaledCapsuleRadius();
                    const double GateWest = At(Spiral::RelayOnly[GateIndex].min.east, 0., 0.).Y;
                    const FVector CapsuleCentre = Walker->GetActorLocation();
                    FHitResult Hit;
                    const bool bHit = World->SweepSingleByProfile(Hit, CapsuleCentre, CapsuleCentre + FVector(0., 40., 0.), FQuat::Identity,
                        Capsule->GetCollisionProfileName(), FCollisionShape::MakeCapsule(Radius, Capsule->GetScaledCapsuleHalfHeight()),
                        FCollisionQueryParams(SCENE_QUERY_STAT(SP2OriginalRelaySpiral), false, Walker));
                    Test.TestTrue(FString::Printf(TEXT("Real C plus W stops the Relay capsule at the authored %s gate (feet %s, travel %.2f cm, hit %s)"),
                            GateIndex == 0 ? TEXT("deck") : TEXT("gallery"), *Current.ToString(), Current.Y - ApproachStart.Y,
                            *GetNameSafe(Hit.GetComponent())),
                        Walker->IsRelayBody() && Current.Y - ApproachStart.Y > 10. &&
                        FMath::IsNearlyEqual(Current.Y + Radius, GateWest, 5.) && bHit && !Hit.bStartPenetrating &&
                        Hit.GetComponent() == Mode->GetCollision().SpiralRelayBlockers[GateIndex].Get());
                    TapBody();
                    Enter(EPhase::RestorePlayer);
                    break;
                }
                case EPhase::RestorePlayer:
                    if (Now - PhaseTime < .2) return false;
                    if (!Test.TestFalse(TEXT("The real C key restores the normal player for unrestricted traversal"), Walker->IsRelayBody())) return true;
                    if (++GateIndex == 2) return true;
                    Enter(EPhase::SettleRelay);
                    break;
            }
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2SpiralTraversal, "FrontRooms.Structures.SP2.SpiralTraversal.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP2SpiralTraversal::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSpiralTraversal(*this));
    return true;
}

#endif
