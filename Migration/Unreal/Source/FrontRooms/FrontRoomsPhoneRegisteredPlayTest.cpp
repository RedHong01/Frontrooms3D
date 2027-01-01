#include "FrontRoomsPhoneRegisteredLayer.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsCampaign.h"
#include "Camera/CameraComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/GameModeBase.h"
#include "HAL/FileManager.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "UnrealClient.h"

namespace
{
    class FNormalPhoneViewport final : public IAutomationLatentCommand
    {
    public:
        explicit FNormalPhoneViewport(FAutomationTestBase& InTest)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 45.0)
        {
            if (!FParse::Value(FCommandLine::Get(), TEXT("PhoneOpticsScreenshots="), Screenshots))
                Screenshots = FPaths::AutomationTransientDir() / FGuid::NewGuid().ToString(EGuidFormats::Digits);
            IFileManager::Get().MakeDirectory(*Screenshots, true);
        }

        bool Update() override
        {
            auto* ViewportClient = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = ViewportClient ? ViewportClient->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const auto* Mode = World ? Cast<AFrontRoomsCampaignMode>(World->GetAuthGameMode()) : nullptr;
            auto* Runtime = Mode ? Mode->GetRuntimeWorld() : nullptr;
            auto* Phone = Runtime ? Runtime->GetPhone() : nullptr;
            APawn* Pawn = Player ? Player->GetPawn<APawn>() : nullptr;
            auto* Camera = Pawn ? Pawn->FindComponentByClass<UCameraComponent>() : nullptr;
            auto* Layer = Camera ? Registered(*Camera) : nullptr;
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Normal phone viewport timed out on step %d. Pawn=%s Active=%d Raised=%d Lift=%.5f Panel=%d Grade=%d."),
                    Step, *GetNameSafe(Pawn), Phone && Phone->IsActive(), Phone && Phone->IsRaised(),
                    Phone ? Phone->GetLift() : 0.f, Layer != nullptr, Layer && Layer->HasLiveGrade()));
                return true;
            }
            if (!Player || !Mode) return false;
            if (Release.IsValid())
            {
                Input(*Player, Release, IE_Released);
                Release = FKey();
            }
            int32 Width = 0, Height = 0;
            Player->GetViewportSize(Width, Height);
            if (Width < 1 || Height < 1) return false;
            if (Step == 0)
            {
                // Do not send TAB to the title or a prebuilt run with an active but unpossessed handset.
                if (!Phone || !PhoneInHand.Ready(*Runtime) || !Phone->IsActive() || !Camera)
                {
                    ReadyAt = 0;
                    if (Mode->IsAtTitle() && FPlatformTime::Seconds() >= NextPress)
                    {
                        Press(*Player, EKeys::SpaceBar);
                        NextPress = FPlatformTime::Seconds() + .75;
                    }
                    return false;
                }
                if (ReadyAt == 0) ReadyAt = GFrameCounter + 4;
                if (GFrameCounter < ReadyAt) return false;
                if (!bRequestedWorldFrame)
                {
                    Shot(TEXT("world-before-handset"));
                    bRequestedWorldFrame = true;
                    return false;
                }
                if (!IFileManager::Get().FileExists(*ShotPath(TEXT("world-before-handset")))) return false;
                Press(*Player, EKeys::Tab);
                Step = 1;
                return false;
            }

            if (!Pawn || !Phone || !Phone->IsActive() || !Camera) return false;
            if (Step == 1)
            {
                if (!Phone->IsRaised() || Phone->GetLift() < 1.f || !Layer || !Layer->HasLiveGrade()) return false;
                if (RestAt == 0)
                {
                    RestAt = GFrameCounter + 3;
                    return false;
                }
                if (GFrameCounter < RestAt) return false;
                if (!Test.TestTrue(TEXT("Normal TAB uses a live registered optical layer and a bare physical lens"),
                    ReadPanelWeight(*Pawn) == 0.f && Layer->Surface != nullptr))
                    return true;
                Layer->Surface->GetVectorParameterValue(FMaterialParameterInfo(TEXT("PhoneLayerRect")), OriginalRect);
                if (!Test.TestTrue(TEXT("The real phone occupies a defined viewport pixel rectangle"),
                    OriginalRect.R > 0.f && OriginalRect.G > 0.f && OriginalRect.B > 0.f && OriginalRect.A > 0.f))
                    return true;
                Shot(TEXT("held"));
                Player->SetControlRotation(Player->GetControlRotation() + FRotator(0, 13, 0));
                RestAt = GFrameCounter + 3;
                Step = 2;
                return false;
            }
            if (Step == 2)
            {
                if (GFrameCounter < RestAt) return false;
                FLinearColor Rest = FLinearColor::Transparent;
                Test.TestTrue(TEXT("After the camera turn, the pinned registered layer stays aligned on the same pixels"),
                    Layer && Layer->Surface->GetVectorParameterValue(FMaterialParameterInfo(TEXT("PhoneLayerRect")), Rest) &&
                    Rest.Equals(OriginalRect) && ReadPanelWeight(*Pawn) == 0.f);
                if (!Layer) return true;
                Shot(TEXT("turn-rest"));
                Step = 3;
                return false;
            }
            if (Step == 3)
            {
                GradeOn = MeanPanelGreen(TEXT("turn-rest"));
                if (!GradeOn.IsSet()) return false;
                if (!Layer) return true;
                Layer->SetToneEnabled(false);
                RestAt = GFrameCounter + 6;
                Step = 4;
                return false;
            }
            if (Step == 4)
            {
                if (GFrameCounter < RestAt) return false;
                if (!Test.TestTrue(TEXT("The held display's own HDR switch drops the view LUT"), Layer && !Layer->HasLiveGrade()))
                    return true;
                Shot(TEXT("tone-disabled"));
                Step = 5;
                return false;
            }
            if (Step == 5)
            {
                const auto GradeOff = MeanPanelGreen(TEXT("tone-disabled"));
                if (!GradeOff.IsSet()) return false;
                Test.TestTrue(TEXT("The actual handset pixels respond to its local inverse tonemap"),
                    FMath::Abs(GradeOn.GetValue() - GradeOff.GetValue()) >= 1.0);
                Test.AddInfo(FString::Printf(TEXT("Viewport held field green byte: live LUT %.3f, inverse disabled %.3f"),
                    GradeOn.GetValue(), GradeOff.GetValue()));
                if (!Layer) return true;
                Layer->SetToneEnabled(true);
                RestAt = GFrameCounter + 6;
                Step = 6;
                return false;
            }
            if (Step == 6)
            {
                if (GFrameCounter < RestAt) return false;
                if (!Test.TestTrue(TEXT("Re-enabling the held solve reacquires the original live view LUT"),
                    Layer && Layer->HasLiveGrade()))
                    return true;
                const auto* Handset = FindHandset(*Pawn);
                if (!Test.TestNotNull(TEXT("Normal TAB owns the imported held handset"), Handset)) return true;
                OriginalHandset = GlassPose(*Handset, *Camera);
                Press(*Player, EKeys::Tab);
                Step = 7;
                return false;
            }
            if (Step == 7)
            {
                const float Lift = Phone->GetLift();
                if (Phone->IsRaised() || Lift >= .70f) return false;
                const auto* Handset = FindHandset(*Pawn);
                if (!Test.TestTrue(TEXT("The normal desktop TAB stows on the handset's Aside axis"),
                    Lift > 0.f && Phone->UsesAsideLift() && Handset)) return true;
                const auto Pose = GlassPose(*Handset, *Camera);
                Test.AddInfo(FString::Printf(TEXT("A78 native TAB at Lift %.5f: glass %.3f cm right, %.3f cm farther."),
                    Lift, Pose.GetLocation().Y - OriginalHandset.GetLocation().Y,
                    Pose.GetLocation().X - OriginalHandset.GetLocation().X));
                Test.TestTrue(TEXT("The actual handset moves right, retreats and turns before it leaves the viewport"),
                    Pose.GetLocation().Y > OriginalHandset.GetLocation().Y &&
                    Pose.GetLocation().X > OriginalHandset.GetLocation().X &&
                    !Pose.GetRotation().Equals(OriginalHandset.GetRotation(), .002));
                float OpticalShare = -1.f;
                Test.TestTrue(TEXT("During the swing the physical glass carries all of the dots and keeps its view grade"),
                    Layer && Layer->HasLiveGrade() && Layer->Surface &&
                    Layer->Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneLayerOpacity")), OpticalShare) &&
                    OpticalShare == 0.f && ReadPanelWeight(*Pawn) == 1.f);
                ReversalLift = Lift;
                Press(*Player, EKeys::Tab);
                Step = 8;
                return false;
            }
            if (Step == 8)
            {
                if (!Phone->IsRaised()) return false;
                Test.TestTrue(TEXT("A second TAB mid-swing brings the phone back from its current position"),
                    Phone->UsesAsideLift() && Phone->GetLift() >= ReversalLift - .06f);
                Step = 9;
            }
            if (Step == 9)
            {
                if (Phone->GetLift() < 1.f || !Layer || !Layer->Surface) return false;
                const float PhysicalShare = ReadPanelWeight(*Pawn);
                float RegisteredShare = -1.f;
                if (!Test.TestTrue(TEXT("The registered pass and physical dots hand off their complementary shares"),
                    Layer->Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneLayerOpacity")), RegisteredShare) &&
                    FMath::IsNearlyEqual(RegisteredShare + PhysicalShare, 1.f, 1e-5f))) return true;
                if (PhysicalShare > 0.f)
                {
                    Test.TestTrue(TEXT("The intermediate registered alpha uses one of the two one-third steps"),
                        FMath::IsNearlyEqual(RegisteredShare, 1.f / 3.f, 1e-5f) ||
                        FMath::IsNearlyEqual(RegisteredShare, 2.f / 3.f, 1e-5f));
                    bSawPartialHandoff = true;
                    return false;
                }
                Test.TestTrue(TEXT("The recalled handset visibly ran a partial registered handoff"), bSawPartialHandoff);
                FLinearColor Returned;
                Test.TestTrue(TEXT("The recalled handset gives the LCD back to the original pixel rectangle"),
                    Layer->Surface->GetVectorParameterValue(FMaterialParameterInfo(TEXT("PhoneLayerRect")), Returned) &&
                    Returned.Equals(OriginalRect));
                Press(*Player, EKeys::Tab);
                Step = 10;
                return false;
            }
            if (Phone->GetLift() > 0.f || Phone->IsRaised()) return false;
            if (!bRequestedLoweredFrame)
            {
                Test.TestNull(TEXT("After lowering, no registered optical pass remains on the active camera"), Layer);
                Shot(TEXT("world-after-handset"));
                bRequestedLoweredFrame = true;
                return false;
            }
            return IFileManager::Get().FileExists(*ShotPath(TEXT("world-after-handset")));
        }

    private:
        void Press(APlayerController& Player, FKey Key)
        {
            Input(Player, Key, IE_Pressed);
            Release = Key;
        }

        static void Input(APlayerController& Player, const FKey& Key, EInputEvent Edge)
        {
            Player.InputKey(FInputKeyEventArgs(GEngine->GameViewport->Viewport, INPUTDEVICEID_NONE,
                Key, Edge, FPlatformTime::Cycles64()));
        }

        static UFrontRoomsPhoneRegisteredLayer* Registered(const UCameraComponent& Camera)
        {
            for (const FWeightedBlendable& Blendable : Camera.PostProcessSettings.WeightedBlendables.Array)
                if (auto* Layer = Cast<UFrontRoomsPhoneRegisteredLayer>(Blendable.Object))
                    return Layer;
            return nullptr;
        }

        static FTransform GlassPose(const UStaticMeshComponent& Handset, const UCameraComponent& Camera)
        {
            return Handset.GetSocketTransform(TEXT("lcd")).GetRelativeTransform(Camera.GetComponentTransform());
        }

        static const UStaticMeshComponent* FindHandset(APawn& Pawn)
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(&Pawn);
            for (const auto* Part : Parts)
                if (Part->DoesSocketExist(TEXT("lcd_active_tr")) && Part->IsVisible()) return Part;
            return nullptr;
        }

        static float ReadPanelWeight(APawn& Pawn)
        {
            TInlineComponentArray<UStaticMeshComponent*> Parts(&Pawn);
            for (const auto* Part : Parts)
                for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
                {
                    const auto* Surface = Cast<UMaterialInstanceDynamic>(Part->GetMaterial(Slot));
                    float Raised = 0.f, Weight = -1.f;
                    if (Surface && Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneRaisedOptics")), Raised)
                        && Raised == 1.f
                        && Surface->GetScalarParameterValue(FMaterialParameterInfo(TEXT("PhoneRaisedWeight")), Weight))
                        return Weight;
                }
            return -1.f;
        }

        FString ShotPath(const TCHAR* Stage) const { return Screenshots / (FString(Stage) + TEXT(".png")); }

        TOptional<double> MeanPanelGreen(const TCHAR* Stage) const
        {
            const FString Path = ShotPath(Stage);
            if (!IFileManager::Get().FileExists(*Path)) return {};
            FImage Image;
            if (!FImageUtils::LoadImage(*Path, Image)) return {};
            if (Image.Format != ERawImageFormat::BGRA8) return {};
            const auto Pixels = Image.AsBGRA8();
            const auto& Rect = OriginalRect;
            const FIntRect Patch(FMath::FloorToInt((Rect.R + Rect.B * .18f) * Image.SizeX),
                FMath::FloorToInt((Rect.G + Rect.A * .20f) * Image.SizeY),
                FMath::CeilToInt((Rect.R + Rect.B * .46f) * Image.SizeX),
                FMath::CeilToInt((Rect.G + Rect.A * .52f) * Image.SizeY));
            if (Patch.Area() <= 0 || Patch.Min.X < 0 || Patch.Min.Y < 0 ||
                Patch.Max.X > Image.SizeX || Patch.Max.Y > Image.SizeY) return {};
            double Sum = 0.0;
            for (int32 Y = Patch.Min.Y; Y < Patch.Max.Y; ++Y)
                for (int32 X = Patch.Min.X; X < Patch.Max.X; ++X)
                    Sum += Pixels[Y * Image.SizeX + X].G;
            return Sum / Patch.Area();
        }

        void Shot(const TCHAR* Stage) const
        {
            FScreenshotRequest::RequestScreenshot(ShotPath(Stage), false, false);
        }

        FAutomationTestBase& Test;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        double Deadline, NextPress = 0.0;
        uint64 RestAt = 0;
        uint64 ReadyAt = 0;
        int32 Step = 0;
        TOptional<double> GradeOn;
        FString Screenshots;
        FKey Release;
        FLinearColor OriginalRect = FLinearColor::Transparent;
        FTransform OriginalHandset = FTransform::Identity;
        float ReversalLift = 0.f;
        bool bSawPartialHandoff = false;
        bool bRequestedWorldFrame = false, bRequestedLoweredFrame = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneRegisteredPlayTest, "FrontRooms.Phone.Play.RegisteredDefault",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneRegisteredPlayTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FNormalPhoneViewport>(*this));
    return true;
}
#endif
