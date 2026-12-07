#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresSP5SignHardware.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "UObject/ObjectKey.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;

    class FSP5AssetsSwitch final : public IAutomationLatentCommand
    {
    public:
        explicit FSP5AssetsSwitch(FAutomationTestBase& InTest) : Test(InTest) {}
        ~FSP5AssetsSwitch() override
        {
            if (bMoving && Local.IsValid() && Viewport.IsValid()) Key(EKeys::W, IE_Released);
        }

        bool Update() override
        {
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker = Player ? Player->GetPawn<AFrontRoomsStructuresSP5Walker>() : nullptr;
            const auto* Owner = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP5 actual semicolon test did not finish stage %d."), int32(Stage)));
                return true;
            }
            if (!Walker || !Owner || Player->GetViewTarget() != Walker || !Player->IsLocalController() || !Client->Viewport)
                return false;
            Local = Player;
            Viewport = Client;
            const bool bGrounded = Walker->GetCharacterMovement()->IsMovingOnGround();
            const bool bToday = FrontRoomsStructuresGallery::AssetsToday(*World);
            switch (Stage)
            {
            case EStage::ChangeStop:
                if (!bGrounded) return false;
                if (!Test.TestTrue(TEXT("Ordinary play starts in the expected NEW dry selection"), !bToday) ||
                    !CheckProps(*World, *Owner, *Walker, false)) return true;
                Tap(EKeys::RightBracket);
                Stage = EStage::MoveOffStop;
                return false;
            case EStage::MoveOffStop:
                if (Walker->GetStop() != 1 || !bGrounded) return false;
                StartFeet = Walker->GetFeet();
                Player->SetControlRotation(FRotator(-11., 8., 0.));
                Key(EKeys::W, IE_Pressed);
                bMoving = true;
                Stage = EStage::StopMoving;
                return false;
            case EStage::StopMoving:
                if (FVector::Dist2D(Walker->GetFeet(), StartFeet) < 35.) return false;
                Key(EKeys::W, IE_Released);
                bMoving = false;
                Stage = EStage::ChangePlayerState;
                return false;
            case EStage::ChangePlayerState:
                if (!bGrounded || Walker->GetVelocity().Size2D() >= 3.) return false;
                Tap(EKeys::C);
                Tap(EKeys::M);
                Tap(EKeys::T);
                Stage = EStage::ReadOriginal;
                return false;
            case EStage::ReadOriginal:
                if (!Walker->IsRelayBody() || !FrontRoomsStructuresGallery::MetricsVisible(*World) ||
                    !Mode->GetScene().GetState().Tripped() || !bGrounded) return false;
                OriginalPawn = Walker;
                OldScene = FObjectKey(Owner);
                Feet = Walker->GetFeet();
                Player->GetPlayerViewPoint(Eye, CameraAim);
                ControlAim = Player->GetControlRotation();
                Tap(EKeys::Semicolon);
                Stage = EStage::CheckToday;
                return false;
            case EStage::CheckToday:
                if (!bToday || !bGrounded) return false;
                if (!CheckHandoff(*World, *Mode, *Owner, *Walker, *Player) || !CheckProps(*World, *Owner, *Walker, true))
                    return true;
                OldScene = FObjectKey(Owner);
                Tap(EKeys::Semicolon);
                Stage = EStage::CheckNewAgain;
                return false;
            case EStage::CheckNewAgain:
                if (bToday || !bGrounded) return false;
                CheckHandoff(*World, *Mode, *Owner, *Walker, *Player);
                CheckProps(*World, *Owner, *Walker, false);
                return true;
            }
            return true;
        }

    private:
        enum class EStage : uint8 { ChangeStop, MoveOffStop, StopMoving, ChangePlayerState, ReadOriginal, CheckToday, CheckNewAgain };

        void Key(FKey Code, EInputEvent Event)
        {
            Local->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                Code, Event, FPlatformTime::Cycles64()));
        }

        void Tap(FKey Code)
        {
            Key(Code, IE_Pressed);
            Key(Code, IE_Released);
        }

        bool CheckHandoff(const UWorld& World, const AFrontRoomsStructuresSP5Mode& Mode, const AActor& Owner,
            const AFrontRoomsStructuresSP5Walker& Walker, APlayerController& Player)
        {
            FVector NowEye;
            FRotator NowAim;
            Player.GetPlayerViewPoint(NowEye, NowAim);
            const auto* Mark = FrontRoomsStructuresSP5SignHardware::FindAnchors(Owner).Marks[0];
            bool Passed = Test.TestTrue(TEXT("Semicolon really replaces the district and keeps the same possessed off-stop walker"),
                OldScene != FObjectKey(&Owner) && OriginalPawn.Get() == &Walker && Walker.GetStop() == 1 &&
                FVector::Dist2D(Walker.GetFeet(), Feet) < .5 && FMath::Abs(Walker.GetFeet().Z - Feet.Z) < 3.);
            Passed &= Test.TestTrue(TEXT("The real camera keeps its location, yaw and pitch through the rebuild"),
                NowEye.Equals(Eye, 3.) && NowAim.Equals(CameraAim, .1) && Player.GetControlRotation().Equals(ControlAim, .05));
            Passed &= Test.TestTrue(TEXT("Relay form and metrics survive; the fresh source district starts with power and shut goal"),
                Walker.IsRelayBody() && FrontRoomsStructuresGallery::MetricsVisible(World) && Mark && Mark->IsVisible() &&
                !Mode.GetScene().GetState().Tripped() && !Mode.GetScene().GetState().DoorOpen());
            return Passed;
        }

        bool CheckProps(UWorld& World, const AActor& Owner, const AFrontRoomsStructuresSP5Walker& Walker, bool bToday)
        {
            const FCollisionQueryParams Trace(SCENE_QUERY_STAT(SP5AssetsSwitch), false, &Walker);
            const auto Blocks = [&](Source::Vec3 Position)
            {
                return World.OverlapBlockingTestByChannel(Owner.GetActorTransform().TransformPosition(ToWorld(Position)),
                    FQuat::Identity, ECC_Pawn, FCollisionShape::MakeSphere(3.), Trace);
            };
            TInlineComponentArray<UStaticMeshComponent*> Static(&Owner);
            const int32 StockKitCount = Static.FilterByPredicate([](const UStaticMeshComponent* Part)
                { return Part->IsRegistered() && Part->GetName().StartsWith(TEXT("SP5TodayDockKit")); }).Num();
            const TCHAR* Mode = bToday ? TEXT("TODAY") : TEXT("NEW");
            const auto CheckBody = [&](const TCHAR* Name, Source::Vec3 At)
            {
                return Test.TestEqual(FString::Printf(TEXT("%s %s source-box overlap"), Mode, Name), Blocks(At), !bToday);
            };
            bool bPassed = CheckBody(TEXT("mop sink"), {-4.115f, .127f, 2.61f});
            bPassed &= CheckBody(TEXT("floor machine"), {-4.14f, .24f, .4f});
            // The source pallet jack's handle body is 0.53 m along its local +Z, rotated toward east by 90 degrees.
            bPassed &= CheckBody(TEXT("pallet jack handle"), {3.13f, Source::Dock + .60f, 27.9f});
            bPassed &= CheckBody(TEXT("fourth bollard"), {2.35f, Source::Bay + .5335f, 34.55f});
            bPassed &= Test.TestTrue(TEXT("Original shared truck hull survives; TODAY mounts its four stock dock kits"),
                Blocks({2.f, Source::Bay + .2f, 36.5f}) && StockKitCount == (bToday ? 4 : 0));
            return bPassed;
        }

        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 55.;
        EStage Stage = EStage::ChangeStop;
        TWeakObjectPtr<APlayerController> Local;
        TWeakObjectPtr<UGameViewportClient> Viewport;
        TWeakObjectPtr<AFrontRoomsStructuresSP5Walker> OriginalPawn;
        FObjectKey OldScene;
        FVector StartFeet, Feet, Eye;
        FRotator CameraAim, ControlAim;
        bool bMoving = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5AssetsSwitchTest, "FrontRooms.Structures.SP5.AssetsSwitch",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5AssetsSwitchTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP5AssetsSwitch(*this));
    return true;
}

#endif
