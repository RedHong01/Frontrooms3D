#include "FrontRoomsStructuresSP2Mode.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "UObject/ObjectKey.h"

namespace
{
    namespace Gallery = FrontRoomsStructuresGallery;

    class FSP2SpiralAssetsTravel final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 120.;
        uint64 Ready = 0;
        int32 Step = 0;
        FObjectKey InitialWorld, InitialPawn, InitialDraw, InitialRamp, InitialFootGate, InitialTopGate;
        FVector RetainedFeet = FVector::ZeroVector;
        const FRotator RetainedView = FRotator(-18., 102., 0.);

        static FVector Feet(const AFrontRoomsSP2Walker& Walker)
        {
            return Walker.GetActorLocation() - FVector::UpVector * Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
        }

        bool CheckVariant(const AFrontRoomsStructuresSP2Mode& Mode, bool bToday)
        {
            const auto& Art = Mode.GetSpiralArt();
            const auto* Draw = Art.Draw.Get();
            const auto* Nose = Draw ? Draw->GetMaterial(1) : nullptr;
            const auto* Mesh = Draw ? Draw->GetMesh() : nullptr;
            return Test.TestTrue(TEXT("The actual SP2 art, native nosing material and gallery preference agree"),
                Art.bToday == bToday && Gallery::AssetsToday(*Mode.GetWorld()) == bToday &&
                Draw && Draw->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                Nose && Nose->GetFName() == (bToday ? TEXT("M_RoutePoolNosing") : TEXT("M_Prop_PoolTile_Nosing")) &&
                Mesh && Mesh->TriangleCount() == (bToday ? 1232 : 6228));
        }

    public:
        explicit FSP2SpiralAssetsTravel(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn = Player ? Player->GetPawn<APawn>() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>() : nullptr;
            auto* Walker = Cast<AFrontRoomsSP2Walker>(Pawn);
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP2 asset travel stopped at step %d in %s (stop %d)."),
                    Step, *GetNameSafe(World), Mode ? Mode->GetStop() : INDEX_NONE));
                return true;
            }
            if (!Pawn || !Viewport->Viewport || Player->GetViewTarget() != Pawn || GFrameCounter < Ready) return false;
            const bool bHub = UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) == Gallery::HubPath;
            const bool bExpectHub = Step == 0 || Step == 6 || Step == 9;
            if (bExpectHub ? !bHub : (!Mode || !Walker)) return false;

            const auto Send = [&](std::initializer_list<FKey> Keys)
            {
                for (const auto Event : {IE_Pressed, IE_Released})
                    for (const auto& Key : Keys)
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                            Key, Event, FPlatformTime::Cycles64()));
                Ready = GFrameCounter + 8;
            };

            switch (Step++)
            {
                case 0:
                    if (!Test.TestFalse(TEXT("Gallery test starts with explicit NEW"), Gallery::AssetsToday(*World))) return true;
                    Send({EKeys::Two});
                    break;
                case 1:
                {
                    if (!CheckVariant(*Mode, false)) return true;
                    const auto& Collision = Mode->GetCollision();
                    if (!Test.TestTrue(TEXT("The real ramp and both body controls are installed"),
                        IsValid(Collision.SpiralWalk.Get()) && Collision.SpiralRelayBlockers.Num() == 2 &&
                        Collision.SpiralRelayBlockers[0].IsValid() && Collision.SpiralRelayBlockers[1].IsValid())) return true;
                    InitialWorld = FObjectKey(World);
                    InitialPawn = FObjectKey(Pawn);
                    InitialDraw = FObjectKey(Mode->GetSpiralArt().Draw.Get());
                    InitialRamp = FObjectKey(Collision.SpiralWalk.Get());
                    InitialFootGate = FObjectKey(Collision.SpiralRelayBlockers[0].Get());
                    InitialTopGate = FObjectKey(Collision.SpiralRelayBlockers[1].Get());
                    Send({EKeys::RightBracket});
                    break;
                }
                case 2:
                    if (!Test.TestEqual(TEXT("A real bracket selects the upper standing position"), Mode->GetStop(), 1)) return true;
                    Send({EKeys::Semicolon, EKeys::R});
                    break;
                case 3:
                    if (!CheckVariant(*Mode, false) ||
                        !Test.TestEqual(TEXT("The same-frame R recall wins over semicolon"), Mode->GetStop(), 1)) return true;
                    Player->SetControlRotation(RetainedView);
                    RetainedFeet = Feet(*Walker);
                    Send({EKeys::Semicolon, EKeys::C});
                    break;
                case 4:
                {
                    if (!CheckVariant(*Mode, true)) return true;
                    const auto& Collision = Mode->GetCollision();
                    if (!Test.TestTrue(TEXT("C and semicolon coexist while TODAY keeps the standing position, aim and source collision objects"),
                        InitialWorld == FObjectKey(World) && InitialPawn == FObjectKey(Pawn) &&
                        InitialDraw == FObjectKey(Mode->GetSpiralArt().Draw.Get()) && InitialRamp == FObjectKey(Collision.SpiralWalk.Get()) &&
                        Collision.SpiralRelayBlockers.Num() == 2 && Collision.SpiralRelayBlockers[0].IsValid() &&
                        Collision.SpiralRelayBlockers[1].IsValid() && InitialFootGate == FObjectKey(Collision.SpiralRelayBlockers[0].Get()) &&
                        InitialTopGate == FObjectKey(Collision.SpiralRelayBlockers[1].Get()) &&
                        Collision.SpiralRelayBlockers[0]->GetCollisionEnabled() != ECollisionEnabled::NoCollision &&
                        Collision.SpiralRelayBlockers[1]->GetCollisionEnabled() != ECollisionEnabled::NoCollision &&
                        Walker->IsRelayBody() && Mode->GetStop() == 1 && Feet(*Walker).Equals(RetainedFeet, 2.) &&
                        Player->GetControlRotation().Equals(RetainedView, .04))) return true;
                    Send({EKeys::Semicolon, EKeys::NumPadTwo});
                    break;
                }
                case 5:
                    if (!CheckVariant(*Mode, true) ||
                        !Test.TestTrue(TEXT("Same-frame NumPad2 takes priority, recalls the entrance and keeps TODAY"),
                            Mode->GetStop() == 0 && Walker->IsRelayBody() && InitialWorld == FObjectKey(World))) return true;
                    Send({EKeys::Zero});
                    break;
                case 6:
                    if (!Test.TestTrue(TEXT("Hub receives SP2's TODAY preference"), Gallery::AssetsToday(*World))) return true;
                    Send({EKeys::NumPadTwo});
                    break;
                case 7:
                    if (!CheckVariant(*Mode, true) ||
                        !Test.TestTrue(TEXT("An entirely new SP2 world builds TODAY initially and carries the Relay body"),
                            InitialWorld != FObjectKey(World) && InitialPawn != FObjectKey(Pawn) &&
                            Mode->GetStop() == 0 && Walker->IsRelayBody())) return true;
                    Send({EKeys::Semicolon});
                    break;
                case 8:
                    if (!CheckVariant(*Mode, false)) return true;
                    Send({EKeys::NumPadZero});
                    break;
                default:
                    Test.TestFalse(TEXT("Hub receives the restored NEW preference from SP2"), Gallery::AssetsToday(*World));
                    return true;
            }
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2SpiralAssetsTravel, "FrontRooms.Structures.Hub.SP2SpiralAssetsTravel",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP2SpiralAssetsTravel::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP2SpiralAssetsTravel(*this));
    return true;
}

#endif
