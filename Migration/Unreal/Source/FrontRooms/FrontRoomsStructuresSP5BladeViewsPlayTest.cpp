#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP5Mode.h"
#include "FrontRoomsStructuresSP5SignHardware.h"
#include "FrontRoomsViewportAudit.h"

#include "Components/WidgetComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"

namespace
{
    using namespace FrontRoomsStructuresSP5;

    class FSP5BladeViews final : public IAutomationLatentCommand
    {
    public:
        explicit FSP5BladeViews(FAutomationTestBase& InTest) : Test(InTest) {}

        ~FSP5BladeViews() override
        {
            if (bForwardHeld) SendKey(EKeys::W, IE_Released);
        }

        bool Update() override
        {
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP5Mode>() : nullptr;
            auto* Local = World ? World->GetFirstPlayerController() : nullptr;
            auto* Walker = Local ? Local->GetPawn<AFrontRoomsStructuresSP5Walker>() : nullptr;
            const auto* District = Mode ? Mode->GetScene().GetSceneActor() : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP5 blade capture stalled at step %d with feet %s."),
                    static_cast<int32>(Step), Walker ? *Walker->GetFeet().ToString() : TEXT("none")));
                return true;
            }
            if (!Walker || !Local->IsLocalController() || Local->GetViewTarget() != Walker ||
                !District || !Client->Viewport) return false;
            Viewport = Client;
            Driver = Local;
            if (FirstViewFrame == 0) FirstViewFrame = GFrameCounter;
            if (GFrameCounter < FirstViewFrame + 6) return false;

            const auto Anchors = FrontRoomsStructuresSP5SignHardware::FindAnchors(*District);
            if (!TestAnchors(Anchors)) return true;
            const auto SourceArrival = Source::Stops()[0];
            const FVector Feet = Walker->GetFeet();
            const bool bGrounded = Walker->GetCharacterMovement()->IsMovingOnGround();

            if (Step == EStep::Front)
            {
                if (!bGrounded) return false;
                if (!bCheckedPose)
                {
                    if (!Test.TestTrue(TEXT("The front frame uses the original arrival stop, player position and aim"),
                        Walker->GetStop() == 0 && FVector::Dist2D(Feet, ToWorld(SourceArrival.floor)) < 4. &&
                        Local->GetControlRotation().Equals(View(SourceArrival), .05))) return true;
                    if (!CheckFace(*Anchors.BladeFront, *Local, *Walker, TEXT("front"))) return true;
                    bCheckedPose = true;
                }
                if (!Audit.Ready(Test, *Client, TEXT("sp5-blade-front"), 0, 10)) return false;
                Step = EStep::Walk;
                SendKey(EKeys::W, IE_Pressed);
                bForwardHeld = true;
                return false;
            }

            if (Step == EStep::Walk)
            {
                if (ToLocal(Feet).z < 6.2f) return false;
                SendKey(EKeys::W, IE_Released);
                bForwardHeld = false;
                Step = EStep::AimBack;
                return false;
            }

            if (Step == EStep::AimBack)
            {
                if (!bGrounded || Walker->GetVelocity().Size2D() >= 3.) return false;
                const float Along = ToLocal(Feet).z;
                if (!Test.TestTrue(TEXT("Native forward input walks the centre lane onto the original 1:8 descent"),
                    Along >= 6.18f && Along <= 7.1f && FMath::Abs(Feet.Y) < 9. &&
                    FMath::Abs(Feet.Z - Source::FloorAt(Along) * 100.) < 5. &&
                    Walker->GetStop() == 0)) return true;
                FVector Eye;
                FRotator Aim;
                Local->GetPlayerViewPoint(Eye, Aim);
                BackAim = (FaceCentre(*Anchors.BladeBack) - Eye).Rotation();
                Local->SetControlRotation(BackAim);
                BackAimFrame = GFrameCounter;
                Step = EStep::Back;
                bCheckedPose = false;
                return false;
            }

            if (Step == EStep::Back)
            {
                if (!bGrounded || GFrameCounter < BackAimFrame + 4) return false;
                if (!bCheckedPose)
                {
                    FVector Eye;
                    FRotator Aim;
                    Local->GetPlayerViewPoint(Eye, Aim);
                    if (!Aim.Equals(BackAim, .1)) return false;
                    if (!CheckFace(*Anchors.BladeBack, *Local, *Walker, TEXT("back"))) return true;
                    bCheckedPose = true;
                }
                if (!Audit.Ready(Test, *Client, TEXT("sp5-blade-back"), 0, 12)) return false;
                SendKey(EKeys::R, IE_Pressed);
                SendKey(EKeys::R, IE_Released);
                Step = EStep::Restore;
                return false;
            }

            return bGrounded && FVector::Dist2D(Feet, ToWorld(SourceArrival.floor)) < 4. &&
                Local->GetControlRotation().Equals(View(SourceArrival), .05);
        }

    private:
        enum class EStep : uint8 { Front, Walk, AimBack, Back, Restore };

        bool TestAnchors(const FrontRoomsStructuresSP5SignHardware::FAnchors& Anchors)
        {
            const auto HasInk = [](const USceneComponent* Face)
            {
                return Face && Face->GetAttachChildren().ContainsByPredicate([](const USceneComponent* Child)
                {
                    const auto* Text = Cast<UWidgetComponent>(Child);
                    return Text && Text->ComponentHasTag(TEXT("SP5Sign.BladeInk")) && Text->IsVisible();
                });
            };
            if (HasInk(Anchors.BladeFront) && HasInk(Anchors.BladeBack)) return true;
            Test.AddError(TEXT("Both native blade text components must be mounted before capturing the live viewport."));
            return false;
        }

        static FVector FaceCentre(const USceneComponent& Face)
        {
            return Face.GetComponentTransform().TransformPosition(FVector(-.7, 0., -9.22));
        }

        bool CheckFace(const USceneComponent& Face, APlayerController& Player, const APawn& Walker, const TCHAR* Label)
        {
            FVector Eye;
            FRotator Aim;
            Player.GetPlayerViewPoint(Eye, Aim);
            const FVector Centre = FaceCentre(Face);
            const double SideDistance = FVector::DotProduct(Eye - Centre, -Face.GetForwardVector());
            if (!Test.TestTrue(TEXT("The real player camera stands on the visible side of the intended blade face"), SideDistance > 100.))
                return false;
            FHitResult Hit;
            if (!Test.TestFalse(TEXT("Solid level collision leaves the live blade centre visible"),
                Player.GetWorld()->LineTraceSingleByChannel(Hit, Eye, Centre, ECC_Visibility,
                    FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP5BladeView), false, &Walker))))
                return false;

            FVector2D Min(TNumericLimits<double>::Max()), Max(-TNumericLimits<double>::Max());
            const auto Transform = Face.GetComponentTransform();
            for (const double Y : {-60., 60.})
                for (const double Z : {-18.44, 0.})
                {
                    FVector2D Pixel;
                    if (!Player.ProjectWorldLocationToScreen(Transform.TransformPosition(FVector(-.7, Y, Z)), Pixel))
                    {
                        Test.AddError(TEXT("An authored blade corner could not project through the actual player camera."));
                        return false;
                    }
                    Min.X = FMath::Min(Min.X, Pixel.X);
                    Min.Y = FMath::Min(Min.Y, Pixel.Y);
                    Max.X = FMath::Max(Max.X, Pixel.X);
                    Max.Y = FMath::Max(Max.Y, Pixel.Y);
                }
            const FIntPoint Size = Viewport->Viewport->GetSizeXY();
            if (!Test.TestTrue(TEXT("The entire blade projects inside the live screenshot"),
                Min.X >= 0. && Min.Y >= 0. && Max.X < Size.X && Max.Y < Size.Y &&
                Max.X - Min.X > 100. && Max.Y - Min.Y > 18.)) return false;
            Test.AddInfo(FString::Printf(TEXT("SP5 blade %s: live eye=%s rotation=%s distance=%.1fcm boardROI=(%.1f,%.1f)-(%.1f,%.1f)."),
                Label, *Eye.ToString(), *Aim.ToString(), FVector::Dist(Eye, Centre), Min.X, Min.Y, Max.X, Max.Y));
            return true;
        }

        void SendKey(FKey Key, EInputEvent Event)
        {
            auto* Local = Driver.Get();
            auto* Client = Viewport.Get();
            if (Local && Client && Client->Viewport)
                Local->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    Key, Event, FPlatformTime::Cycles64()));
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline = FPlatformTime::Seconds() + 80.;
        TWeakObjectPtr<UGameViewportClient> Viewport;
        TWeakObjectPtr<APlayerController> Driver;
        FRotator BackAim = FRotator::ZeroRotator;
        EStep Step = EStep::Front;
        uint64 FirstViewFrame = 0;
        uint64 BackAimFrame = 0;
        bool bForwardHeld = false;
        bool bCheckedPose = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP5BladeViewsTest, "FrontRooms.Visual.Play.SP5BladeViews",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP5BladeViewsTest::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddError(TEXT("SP5 blade views require a real DX12 client."));
        return false;
    }
    if (!FrontRoomsViewportAudit::FFrame().IsEnabled())
    {
        AddError(TEXT("Supply -FrontRoomsAuditFrames=<fresh path> for both real viewport captures."));
        return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FSP5BladeViews(*this));
    return true;
}

#endif
