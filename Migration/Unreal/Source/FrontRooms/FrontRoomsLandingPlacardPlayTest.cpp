#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCampaignFloorTestAccess.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsLandingReadCamera.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsPhoneHintOverlaySubsystem.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStoredPlanPresenter.h"
#include "FrontRoomsTouchDisplay.h"
#include "HAL/IConsoleManager.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsTouchHud.h"
#include "Components/CapsuleComponent.h"
#include "FrontRoomsViewportAudit.h"

#include "Camera/CameraComponent.h"
#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "InputKeyEventArgs.h"
#include "Materials/Material.h"
#include "ImageCore.h"
#include "ImageUtils.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "UnrealClient.h"

struct FFrontRoomsLandingLightTestAccess
{
    struct FArrival
    {
        const TCHAR* Route;
        int32 Phase;
        bool bExitOpen;
        float ShellGain;
        float NorthGain;
    };

    static TOptional<FArrival> Arrival(const AFrontRoomsProceduralWorld& Map)
    {
        using namespace frontrooms::migration;
        const auto* Opening = Map.Opening.Get();
        if (!Opening || Opening->Floor != 2) return {};
        if (const auto& Incoming = Opening->IncomingVestibule)
        {
            const auto Phase = Incoming->Transition.Phase();
            return FArrival{TEXT("C22"), int32(Phase),
                Phase >= VestibulePhase::ExitOpen && Phase <= VestibulePhase::ExitSealed,
                Incoming->Transition.ArrivalLampGain(), Opening->StartLampsNorth};
        }
        if (const auto& Incoming = Opening->Incoming)
        {
            const auto Phase = Incoming->Transition.Phase();
            return FArrival{TEXT("walkable"), int32(Phase),
                Phase >= StairPhase::FarDoorOpen && Phase <= StairPhase::FarDoorShut,
                1.f, Opening->StartLampsNorth};
        }
        return {};
    }
};

namespace
{
    bool CheckActualLens(FAutomationTestBase& Test, const AFrontRoomsProceduralWorld& Map)
    {
        const TInlineComponentArray<UStaticMeshComponent*> Parts(&Map);
        const auto Found = Parts.FindByPredicate([](const auto* Mesh)
        {
            return Mesh && Mesh->IsVisible() && Mesh->ComponentHasTag(TEXT("FrontRooms.StairLanding.Lens"));
        });
        if (!Test.TestTrue(TEXT("The actual B1 window has its original visible lens mesh"), Found != nullptr)) return false;
        const auto* Material = (*Found)->GetMaterial(0);
        const auto* Base = Material ? Material->GetMaterial() : nullptr;
        float Alpha = 0.f;
        return Test.TestTrue(TEXT("The live B1 lens uses its native premultiplied alpha .04 with depth testing"),
            Base && Base->GetFName() == TEXT("M_Prop_LensNonGlare") && Material->GetBlendMode() == BLEND_AlphaComposite &&
            !Base->bDisableDepthTest && !Material->IsTwoSided() &&
            Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FrontRoomsPlacardLensOpacity")), Alpha) &&
            FMath::IsNearlyEqual(Alpha, .04f));
    }

    class FLandingExposureView final : public FSceneViewExtensionBase
    {
    public:
        FLandingExposureView(const FAutoRegister& Register, const FRenderTarget* InTarget, bool bInLogProbe)
            : FSceneViewExtensionBase(Register), Target(InTarget), bLogProbe(bInLogProbe) {}

        void SetupViewFamily(FSceneViewFamily&) override {}
        void BeginRenderViewFamily(FSceneViewFamily&) override {}

        void Mark(const TCHAR* NextPhase)
        {
            Phase = NextPhase;
            PhaseFrame = GFrameCounter;
        }

        void EnableStableMeter()
        {
            bMeterEnabled = true;
        }

        bool IsMeterSettled() const
        {
            return LastFrame <= GFrameCounter && GFrameCounter - LastFrame <= 1 && StableSeconds >= .20f;
        }

        float MeterExposure = 0.f;
        float MeterLuminance = 0.f;
        float MeterErrorEV = 0.f;
        float StableSeconds = 0.f;

        void SetupView(FSceneViewFamily& Family, FSceneView& View) override
        {
            if (Family.RenderTarget != Target || View.bIsSceneCapture || !View.IsPrimarySceneView() ||
                LastFrame == GFrameCounter) return;
            LastFrame = GFrameCounter;
            if (bMeterEnabled) SampleStableMeter(View, Family);
            if (!bLogProbe) return;
            const auto& Post = View.FinalPostProcessSettings;
            const auto& Proj = View.ViewMatrices.GetViewToClip();
            if (Proj.M[0][0] <= 0.) return;
            const auto& Console = IConsoleManager::Get();
            const auto* Quality = Console.FindConsoleVariable(TEXT("r.EyeAdaptationQuality"));
            const auto* Override = Console.FindConsoleVariable(TEXT("r.EyeAdaptation.PreExposureOverride"));
            UE_LOG(LogTemp, Display,
                TEXT("B1 ExposureView phase=%s frame=%llu phaseFrame=%llu worldT=%.5f realT=%.5f deltaWorld=%.5f pausedHistory=%d cameraCut=%d eye=%s rot=%s hFov=%.3f bias=%.4f method=%d min=%.4f max=%.4f lastExposure=%.7f lastSceneLuminance=%.7f eyeQuality=%d preExposureOverride=%.3f"),
                Phase, GFrameCounter, GFrameCounter - PhaseFrame, Family.Time.GetWorldTimeSeconds(),
                Family.Time.GetRealTimeSeconds(), Family.Time.GetDeltaWorldTimeSeconds(),
                int32(Family.bWorldIsPaused), int32(View.bCameraCut),
                *View.ViewMatrices.GetViewOrigin().ToCompactString(), *View.ViewRotation.ToCompactString(),
                FMath::RadiansToDegrees(2. * FMath::Atan(1. / Proj.M[0][0])),
                Post.AutoExposureBias, int32(Post.AutoExposureMethod), Post.AutoExposureMinBrightness,
                Post.AutoExposureMaxBrightness, View.GetLastEyeAdaptationExposure(), View.GetLastAverageSceneLuminance(),
                Quality ? Quality->GetInt() : -1, Override ? Override->GetFloat() : -1.f);
        }

    private:
        void SampleStableMeter(const FSceneView& View, const FSceneViewFamily& Family)
        {
            MeterExposure = View.GetLastEyeAdaptationExposure();
            MeterLuminance = View.GetLastAverageSceneLuminance();
            if (!FMath::IsFinite(MeterExposure) || !FMath::IsFinite(MeterLuminance) ||
                MeterExposure <= 0.f || MeterLuminance <= 0.f)
            {
                StableSeconds = 0.f;
                return;
            }

            // The zone looks fix the exposure, so only the light can still move. A meter that is left on has to reach middle gray first.
            const auto& Post = View.FinalPostProcessSettings;
            if (Post.AutoExposureMethod == AEM_Manual)
            {
                StableSeconds += Family.Time.GetDeltaWorldTimeSeconds();
                return;
            }
            const float Reference = .18f * FMath::Exp2(Post.AutoExposureBias);
            MeterErrorEV = FMath::Log2(MeterExposure * MeterLuminance / Reference);
            if (Post.AutoExposureMethod != AEM_Histogram || FMath::Abs(MeterErrorEV) > .25f)
            {
                StableSeconds = 0.f;
                return;
            }
            const float LuminanceEV = FMath::Log2(MeterLuminance);
            if (StableSeconds <= 0.f || FMath::Abs(LuminanceEV - StableLuminanceEV) > .15f)
            {
                StableSeconds = 0.f;
                StableLuminanceEV = LuminanceEV;
            }
            StableSeconds += Family.Time.GetDeltaWorldTimeSeconds();
        }

        const FRenderTarget* Target;
        const bool bLogProbe;
        bool bMeterEnabled = false;
        float StableLuminanceEV = 0.f;
        const TCHAR* Phase = TEXT("mounted");
        uint64 PhaseFrame = GFrameCounter;
        uint64 LastFrame = TNumericLimits<uint64>::Max();
    };

    namespace PH3 = frontrooms::migration::stored_plan_prompt;
    enum class EPromptProof { None, Tab, RightShoulder, Touch };

    class FLandingRead final : public IAutomationLatentCommand
    {
    public:
        explicit FLandingRead(FAutomationTestBase& InTest, bool bInThreatFixture = false,
            EPromptProof InPromptProof = EPromptProof::None)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + (InPromptProof == EPromptProof::None ? 65. : 115.)),
              bThreatFixture(bInThreatFixture), PromptProof(InPromptProof)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), Frames);
            bExposureDiagnostic = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestLandingExposure"));
        }

        ~FLandingRead()
        {
            if (TouchPreview) TouchPreview->Set(PreviousPreview, ECVF_SetByCode);
        }

        bool Update() override
        {
            auto* View = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = View ? View->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            const double Now = FPlatformTime::Seconds();
            if (Now > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The live landing operation timed out in stage %d (arrival %d, PH3 %d)."),
                    int32(Stage), int32(Arrival.GetPhase()), int32(PromptStep)));
                const auto* Map = Mode ? Mode->GetRuntimeWorld() : nullptr;
                if (Map && IsStablePromptProof() && Stage == EStage::Open)
                    if (const auto Lights = FFrontRoomsLandingLightTestAccess::Arrival(*Map))
                        Test.AddInfo(FString::Printf(
                            TEXT("PH3 readiness at timeout route %s phase %d open %d gains %.3f/%.3f exposure %.5f luminance %.5f error %.3f EV"),
                            Lights->Route, Lights->Phase, int32(Lights->bExitOpen), Lights->ShellGain, Lights->NorthGain,
                            ExposureView ? ExposureView->MeterExposure : 0.f, ExposureView ? ExposureView->MeterLuminance : 0.f,
                            ExposureView ? ExposureView->MeterErrorEV : 0.f));
                return true;
            }
            if (!Mode || !Player || !View || !View->Viewport) return false;
            if (Pending.IsValid())
            {
                Key(*View, *Player, Pending, IE_Released);
                Pending = FKey();
            }

            if (bReleaseEarlyMouse)
            {
                Key(*View, *Player, EKeys::RightMouseButton, IE_Released);
                bReleaseEarlyMouse = false;
            }

            auto* Map = Mode->GetRuntimeWorld();
            auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (Mode->IsAtTitle() || !Map || !Pawn || !PhoneInHand.Ready(*Map) || !Map->GetPhone()->IsActive())
            {
                if (Mode->IsAtTitle() && Now >= NextStart)
                {
                    Press(*View, *Player, EKeys::SpaceBar);
                    NextStart = Now + .75;
                }
                return false;
            }
            auto& Phone = *Map->GetPhone();
            if (Stage == EStage::Descend)
            {
                using FrontRoomsCampaignFloorTestAccess::EProgress;
                const auto Status = Arrival.Update(Test, *Map, *Pawn, *Player, *View);
                if (Status == EProgress::Waiting) return false;
                if (Status == EProgress::Failed) return true;
                Stage = EStage::Locate;
            }

            const int32 Floor = Map->GetOpeningFloor();
            const FString Id = FString::Printf(TEXT("plan:%d:landing"), Floor);
            const auto* Plan = Phone.GetRecords().Floor(Floor);
            const auto* Document = Phone.GetRecords().FindDocument(Id);
            const bool bStored = Plan && Plan->bHasPlan;
            if (Stage == EStage::Reopen && !World->IsPaused() &&
                !Test.TestTrue(TEXT("Closing the B1 reader restores the world's original paused-camera policy"),
                    World->bIsCameraMoveableWhenPaused == bOriginalPausedCameraPolicy)) return true;
            switch (Stage)
            {
            case EStage::Locate:
                if (!Locate(*Map, *Pawn, *Player, LandingMount)) return false;
                if (!CheckActualLens(Test, *Map)) return true;
                if (!Test.TestEqual(TEXT("Walkable stair or C22 reached the actual first basement"), Floor, 2) ||
                    !Test.TestTrue(TEXT("The diagram is absent from the phone before the first actual E"), !Document && !bStored))
                    return true;
                Stage = EStage::Open;
                return false;
            case EStage::Open:
                if (bThreatFixture)
                {
                    if (!RejectThreatReads(*Map, *Pawn, *Player, *View)) return true;
                    if (!Test.TestTrue(TEXT("The normal world tap opens the same plan once the Relay is gone"),
                        Pawn->TryTouchWorld(FVector2D(.5, .5), FVector2D(View->Viewport->GetSizeXY())))) return true;
                    Stage = EStage::ThreatRead;
                    return false;
                }
                if ((bExposureDiagnostic || IsStablePromptProof()) && !ExposureView)
                    ExposureView = FSceneViewExtensions::NewExtension<FLandingExposureView>(View->Viewport, bExposureDiagnostic);
                if (IsStablePromptProof())
                {
                    const auto Lights = FFrontRoomsLandingLightTestAccess::Arrival(*Map);
                    if (!Lights)
                        return FailPrompt(TEXT("No active C22 or walkable arrival exists for the stable played-lighting proof"));
                    if (World->IsPaused() || !Lights->bExitOpen || Lights->ShellGain < .999f || Lights->NorthGain < .999f)
                        return false;
                    ExposureView->EnableStableMeter();
                    if (!ExposureView->IsMeterSettled()) return false;
                }
                if (World->IsPaused() ||
                    !Capture.Ready(Test, *View, TEXT("landing-b1-mounted-print"), Map->Seed)) return false;
                ReportExposureCapture(TEXT("landing-b1-mounted-print"));
                if (IsStablePromptProof())
                {
                    const auto Lights = FFrontRoomsLandingLightTestAccess::Arrival(*Map);
                    Test.AddInfo(FString::Printf(
                        TEXT("PH3 stable B1 %s phase %d shell %.3f north %.3f exposure %.5f luminance %.5f error %.3f EV for %.3fs"),
                        Lights->Route, Lights->Phase, Lights->ShellGain, Lights->NorthGain, ExposureView->MeterExposure,
                        ExposureView->MeterLuminance, ExposureView->MeterErrorEV, ExposureView->StableSeconds));
                }
                if (!Frames.IsEmpty() && !Test.TestTrue(TEXT("The mounted world print has a visible paper region"),
                    ShowsPaper(TEXT("landing-b1-mounted-print.png"), false))) return true;
                bOriginalPausedCameraPolicy = World->bIsCameraMoveableWhenPaused;
                Pawn->CalcCamera(0.f, HomeView);
                MarkExposure(TEXT("first-framed"));
                Key(*View, *Player, EKeys::E, IE_Pressed);
                Pending = EKeys::E;
                Key(*View, *Player, EKeys::RightMouseButton, IE_Pressed);
                bReleaseEarlyMouse = true;
                Stage = EStage::Frame;
                return false;
            case EStage::ThreatRead:
                if (!World->IsPaused() || !Pawn->QueryTouchHudUse().bInspect) return false;
                Age += FApp::GetDeltaTime();
                if (Age < .35) return false;
                Press(*View, *Player, EKeys::E);
                Stage = EStage::ThreatFinish;
                return false;
            case EStage::ThreatFinish:
                if (World->IsPaused()) return false;
                Test.TestTrue(TEXT("Closing the normal reader via E restores play after the threat is gone"),
                    !Pawn->QueryTouchHudUse().bInspect && !Document && !bStored);
                return true;
            case EStage::Frame:
                if (!World->IsPaused()) return false;
                Age += FApp::GetDeltaTime();
                if (!Test.TestTrue(TEXT("The first physical E enters the mounted reader and early right-click cannot show Full View"),
                    Pawn->HasLandingRead() && !Pawn->IsLandingFullView() && !Document && !bStored)) return true;
                if (Age < .58) return false;
                Pawn->CalcCamera(0.f, FramedView);
                if (!Test.TestTrue(TEXT("The physical camera moves toward the real placard and narrows its lens"),
                    FVector::Distance(FramedView.Location, HomeView.Location) > 25. && FramedView.FOV < HomeView.FOV - 5.))
                    return true;
                if (!Test.TestTrue(TEXT("B1 freezes world gameplay but keeps temporal render history live for the camera"),
                    World->IsPaused() && World->IsCameraMoveable())) return true;
                if (!Capture.Ready(Test, *View, TEXT("landing-b1-framed-world"), Map->Seed, 8)) return false;
                if (!Test.TestTrue(TEXT("The paused player's rendered camera uses the physical frame"),
                    Player->PlayerCameraManager &&
                    FVector::Distance(Player->PlayerCameraManager->GetCameraLocation(), FramedView.Location) < .25))
                    return true;
                ReportExposureCapture(TEXT("landing-b1-framed-world"));
                MarkExposure(TEXT("first-full"));
                Press(*View, *Player, EKeys::RightMouseButton);
                Stage = EStage::FirstRead;
                return false;
            case EStage::FirstRead:
                if (!World->IsPaused()) return false;
                Age += FApp::GetDeltaTime();
                if (!Test.TestTrue(TEXT("The original desktop right-click switches the same mounted sheet to Full View"),
                    Pawn->HasLandingRead() && Pawn->IsLandingFullView())) return true;
                if (!Capture.Ready(Test, *View, TEXT("landing-b1-open-replica"), Map->Seed) || Age < 1.35) return false;
                if (!Frames.IsEmpty() && !Test.TestTrue(TEXT("The read view shows sharp printed rules over a dim backdrop"),
                    ShowsPaper(TEXT("landing-b1-open-replica.png"), true))) return true;
                if (!Test.TestTrue(TEXT("A short first inspection has neither elapsed the plan timer nor filed early"),
                    !Document && !bStored)) return true;
                ReportExposureCapture(TEXT("landing-b1-open-replica"));
                MarkExposure(TEXT("first-framed-resume"));
                Press(*View, *Player, EKeys::LeftMouseButton);
                ReturnedAt = Age;
                Stage = EStage::ReturnToFrame;
                return false;
            case EStage::ReturnToFrame:
            {
                Age += FApp::GetDeltaTime();
                if (!Test.TestTrue(TEXT("The original second tap returns to physical reading without filing or resuming"),
                    World->IsPaused() && Pawn->HasLandingRead() && !Pawn->IsLandingFullView() && !Document && !bStored)) return true;
                if (Age - ReturnedAt < .65) return false;
                FMinimalViewInfo Returned;
                Pawn->CalcCamera(0.f, Returned);
                if (!Test.TestTrue(TEXT("Leaving Full View settles at the identical real framed pose"),
                    FVector::Distance(Returned.Location, FramedView.Location) < .25 &&
                    Returned.Rotation.Equals(FramedView.Rotation, .25) &&
                    FMath::IsNearlyEqual(Returned.FOV, FramedView.FOV, .25f))) return true;
                if (PromptProof != EPromptProof::None)
                {
                    const auto* Sample = PromptSample(*Player);
                    if (!Sample || !Test.TestTrue(TEXT("An original inspect hint is visible before physical close"),
                        Sample->bReading && Sample->bPresented && !Sample->Pose.retained &&
                        (Sample->Pose.line == PH3::Line::Back || Sample->Pose.line == PH3::Line::Closer)))
                        return FailPrompt(TEXT("Missing live framed hint before the retention proof"));
                    BeforeClose = *Sample;
                }
                MarkExposure(TEXT("live-return"));
                Press(*View, *Player, EKeys::E);
                FirstReadSeconds = Age;
                WorldSecondsAtClose = World->GetTimeSeconds();
                Stage = EStage::Reopen;
                return false;
            }
            case EStage::Reopen:
            {
                if (World->IsPaused()) return false;
                if (PromptProof != EPromptProof::None)
                {
                    const auto* Sample = PromptSample(*Player);
                    if (!Sample || Sample->bReading || Sample->FrameNumber <= BeforeClose.FrameNumber) return false;
                    if (!Test.TestTrue(TEXT("Physical E preserves the outgoing inspect words and reduces their native alpha"),
                        Sample->bPresented && Sample->Pose.retained && Sample->Pose.line == BeforeClose.Pose.line &&
                        Sample->PaintedWords == BeforeClose.PaintedWords && Sample->Pose.alpha > 0.f &&
                        Sample->Pose.alpha < BeforeClose.Pose.alpha))
                        return true;
                }
                const auto First = SampleReturn(*Pawn);
                if (!First) return true;
                if (!Test.TestTrue(TEXT("Closing after one second files the authored locked B1 note without exposing plan cells"),
                    Document && Document->bPlan && Document->NoteUse == FFrontRoomsPhoneRecords::StairKeyCondition(Floor) &&
                    !bStored && Document->Title.Contains(TEXT("B1")) && !Document->Body.IsEmpty()))
                    return true;
                if (!Test.TestFalse(TEXT("Final close releases the B1 read owner as it files the note"), Pawn->HasLandingRead()))
                    return true;
                if (!Test.TestTrue(FString::Printf(
                    TEXT("The first unpaused frame allows a real USE attempt inside the original .30s cooldown (age=%.4fs dt=%.4fs)."),
                    First->WorldAge, First->AppDelta), First->WorldAge < FrontRoomsLandingReadCamera::Cooldown)) return true;
                Press(*View, *Player, EKeys::Gamepad_FaceButton_Bottom);
                Stage = EStage::ReopenCooldown;
                return false;
            }
            case EStage::ReopenCooldown:
            {
                if (!Test.TestTrue(TEXT("A fresh physical USE during the original cooldown does not reopen B1"),
                    !World->IsPaused() && !Pawn->HasLandingRead() && Document && !bStored)) return true;
                const auto Seen = SampleReturn(*Pawn);
                if (!Seen) return true;
                if (PromptProof != EPromptProof::None && Seen->WorldAge >= PH3::ExitCap)
                {
                    const auto* Sample = PromptSample(*Player);
                    if (!Sample || !Test.TestTrue(TEXT("The native close-up row is clear by the .10 s retention cap"),
                        !Sample->bPresented && !Sample->Pose.retained))
                        return FailPrompt(TEXT("Outgoing close-up row still published after its cap"));
                }
                if (Seen->WorldAge < FMath::Max(Seen->Duration, FrontRoomsLandingReadCamera::Cooldown) + .08) return false;
                const auto Evidence = FString::Printf(
                    TEXT("first=%.4fs final=%.4fs duration=%.3fs frames=%d maxDt=%.4fs witness=%s offset=%.4fcm yawPitch=%.4fdeg preReadEyeShift=%.4fcm FOV=%.4f/%.4f actual=%s eye=%s"),
                    FirstUnpausedAge, Seen->WorldAge, Seen->Duration, ReturnSamples, LargestReturnDelta, *ReturnWitness,
                    Seen->Offset, Seen->RotationOffset, FVector::Distance(Seen->Eye.Location, HomeView.Location),
                    Seen->Pose.FOV, Seen->Eye.FOV, *Seen->Pose.Location.ToCompactString(), *Seen->Eye.Location.ToCompactString());
                const bool bAdvanced = Test.TestTrue(
                    FString(TEXT("World time advances with a sampled intermediate position, rotation or lens during the live return. ")) + Evidence,
                    Seen->Duration == 0. || !ReturnWitness.IsEmpty());
                const bool bAtEye = Test.TestTrue(
                    FString(TEXT("The camera settles at the current gameplay eye and lens. ")) + Evidence,
                    Seen->Offset < .25 && FMath::IsNearlyEqual(Seen->Pose.FOV, Seen->Eye.FOV, .25f));
                if (!bAdvanced || !bAtEye) return true;
                MarkExposure(TEXT("second-framed"));
                Press(*View, *Player, PromptProof == EPromptProof::RightShoulder ? EKeys::Gamepad_FaceButton_Bottom : EKeys::E);
                Age = 0.;
                Stage = EStage::NextRead;
                return false;
            }
            case EStage::NextRead:
                if (PromptProof != EPromptProof::None)
                    return CheckPrompt(*View, *World, *Map, *Pawn, *Player, Phone, bStored && Document);
                if (!World->IsPaused()) return false;
                Age += FApp::GetDeltaTime();
                if (!bStored) return false;
                if (!Test.TestTrue(TEXT("Reopening resumes the original five-second timer, keeping a schematic with a real arrival stair"),
                    FirstReadSeconds + Age > 4.80 && FirstReadSeconds + Age < 5.25 && Age < 5.0 && Plan->PlanCells.IsEmpty() && Plan->YouAreHere.IsSet() && Plan->Stairs.Num() == 1 &&
                    !Plan->Marks.ContainsByPredicate([](const auto& Mark)
                    {
                        return Mark.Kind == EFrontRoomsPhoneMapMark::DocumentSource || Mark.Kind == EFrontRoomsPhoneMapMark::Station;
                    }))) return true;
                Press(*View, *Player, EKeys::RightMouseButton);
                Stage = EStage::FullClose;
                return false;
            case EStage::FullClose:
                if (!Test.TestTrue(TEXT("Reading the stored real B1 sheet enters Full View before the normal phone close"),
                    World->IsPaused() && Pawn->IsLandingFullView() && Document && bStored)) return true;
                Press(*View, *Player, EKeys::Tab);
                Stage = EStage::Finish;
                return false;
            case EStage::Finish:
                if (World->IsPaused()) return false;
                if (!Phone.IsRaised()) return false;
                Test.TestTrue(TEXT("Closing Full View immediately resumes play on the phone's stored B1 map"),
                    !Pawn->HasLandingRead() && bStored && Document);
                return true;
            default:
                return true;
            }
        }

    private:
        enum class EStage { Descend, Locate, Open, Frame, FirstRead, ReturnToFrame, Reopen, ReopenCooldown, NextRead, FullClose, Finish, ThreatRead, ThreatFinish };
        enum class EPromptStep { Back, Full, Resume, Closer, Quiet, PhoneOrTouch, Close };
        FAutomationTestBase& Test;
        const double Deadline;
        const bool bThreatFixture;
        const EPromptProof PromptProof;
        EPromptStep PromptStep = EPromptStep::Back;
        FFrontRoomsStoredPlanPromptSample BeforeClose;
        double PausedWorldTime = -1., FullTime = 0.;
        uint64 FirstPromptReadFrame = 0;
        bool bSawQuiet = false;
        uint32 MapRevisionBeforeRecall = 0;
        IConsoleVariable* TouchPreview = nullptr;
        int32 PreviousPreview = 0;
        FString Frames;
        FKey Pending;
        EStage Stage = EStage::Descend;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        FrontRoomsCampaignFloorTestAccess::FFirstLowerFloor Arrival;
        double NextStart = 0.;
        double Age = 0., ReturnedAt = 0., FirstReadSeconds = 0., WorldSecondsAtClose = 0.;
        bool bReleaseEarlyMouse = false;
        int32 ReturnSamples = 0;
        double FirstUnpausedAge = -1., LargestReturnDelta = 0.;
        FString ReturnWitness;
        bool bOriginalPausedCameraPolicy = false;
        FMinimalViewInfo HomeView, FramedView;
        FTransform LandingMount;
        FrontRoomsViewportAudit::FFrame Capture;
        TSharedPtr<FLandingExposureView, ESPMode::ThreadSafe> ExposureView;
        bool bExposureDiagnostic = false;

        bool IsStablePromptProof() const
        {
            return PromptProof != EPromptProof::None && !bExposureDiagnostic;
        }

        bool AtPhysicalFrame(const APlayerController& Player) const
        {
            const auto* Camera = Player.PlayerCameraManager.Get();
            return Camera && FVector::Distance(Camera->GetCameraLocation(), FramedView.Location) < .25 &&
                Camera->GetCameraRotation().Equals(FramedView.Rotation, .25) &&
                FMath::IsNearlyEqual(Camera->GetFOVAngle(), FramedView.FOV, .25f);
        }

        bool ReadablePromptPaper(const APlayerController& Player, const TCHAR* Label)
        {
            if (!IsStablePromptProof() || Frames.IsEmpty()) return true;
            FImage Image;
            if (!FImageUtils::LoadImage(*(Frames / (FString(Label) + TEXT(".png"))), Image) ||
                Image.SizeX != 1920 || Image.SizeY != 1080)
                return Test.TestTrue(FString::Printf(TEXT("PH3 %s loads the actual gameplay screenshot"), Label), false);

            // The projected Kit_EvacPlacard content covers 41.6 x 26.3 cm on the mounted face.
            FBox2D Bounds(ForceInit);
            for (const double Right : {-20.8, 20.8})
                for (const double Up : {-13.15, 13.15})
                {
                    FVector2D Pixel;
                    if (!Player.ProjectWorldLocationToScreen(
                        LandingMount.TransformPosition(FVector(.455, Right, Up)), Pixel))
                        return Test.TestTrue(FString::Printf(TEXT("PH3 %s projects the real mounted paper"), Label), false);
                    Bounds += Pixel;
                }

            const FVector2D Extent = Bounds.GetSize();
            if (Extent.GetMin() < 330. || Bounds.Min.GetMin() < 0. ||
                Bounds.Max.X >= Image.SizeX || Bounds.Max.Y >= Image.SizeY)
                return Test.TestTrue(FString::Printf(TEXT("PH3 %s frames the real mounted paper"), Label), false);

            constexpr int32 Columns = 64;
            constexpr int32 Rows = 32;
            TArray<float, TInlineAllocator<Columns * Rows>> Luma;
            int32 Clips = 0;
            for (int32 Row = 0; Row < Rows; ++Row)
                for (int32 Column = 0; Column < Columns; ++Column)
                {
                    const double X = Bounds.Min.X + Extent.X * (.035 + .93 * (Column + .5) / Columns);
                    const double Y = Bounds.Min.Y + Extent.Y * (.035 + .93 * (Row + .5) / Rows);
                    const auto Pixel = Image.GetOnePixelLinear(FMath::TruncToInt(X), FMath::TruncToInt(Y));
                    const auto Encoded = Pixel.ToFColorSRGB();
                    Clips += Encoded.R >= 250 && Encoded.G >= 250 && Encoded.B >= 250;
                    Luma.Add(Pixel.GetLuminance());
                }

            Luma.Sort();
            const float Ink = Luma[Luma.Num() * 5 / 100];
            const float Paper = Luma[Luma.Num() / 2];
            const float Clip = float(Clips) / Luma.Num();
            return Test.TestTrue(FString::Printf(
                TEXT("PH3 %s shows readable world ink and paper (linear P05 %.3f, P50 %.3f, clipped %.2f%%)"),
                Label, Ink, Paper, Clip * 100.f),
                Paper >= .16f && Ink <= Paper * .55f && Paper - Ink >= .14f && Clip <= .05f);
        }

        void MarkExposure(const TCHAR* Phase) const
        {
            if (ExposureView) ExposureView->Mark(Phase);
        }

        void ReportExposureCapture(const TCHAR* StageName)
        {
            if (!ExposureView || Frames.IsEmpty()) return;
            FImage Image;
            if (!FImageUtils::LoadImage(*(Frames / (FString(StageName) + TEXT(".png"))), Image) ||
                Image.SizeX != 1920 || Image.SizeY != 1080)
            {
                Test.AddError(FString::Printf(TEXT("B1 exposure diagnostic could not inspect %s."), StageName));
                return;
            }
            int32 White = 0, Count = 0;
            double Luma = 0.;
            for (int32 Y = 4; Y < Image.SizeY; Y += 8)
                for (int32 X = 4; X < Image.SizeX; X += 8)
                {
                    const FColor Pixel = Image.GetOnePixelLinear(X, Y).ToFColorSRGB();
                    White += Pixel.R == 255 && Pixel.G == 255 && Pixel.B == 255;
                    Luma += .2126 * Pixel.R + .7152 * Pixel.G + .0722 * Pixel.B;
                    ++Count;
                }
            Test.AddInfo(FString::Printf(
                TEXT("B1 ExposureImage %s sampleCount=%d exactWhite=%.2f%% encodedLuma=%.2f"),
                StageName, Count, White * 100. / Count, Luma / Count));
        }

        static const FFrontRoomsStoredPlanPromptSample* PromptSample(const APlayerController& Player)
        {
            const auto* Local = Player.GetLocalPlayer();
            const auto* Owner = Local ? Local->GetSubsystem<UFrontRoomsPhoneHintOverlaySubsystem>() : nullptr;
            return Owner ? Owner->StoredPlanPromptForTest() : nullptr;
        }

        bool FailPrompt(const TCHAR* Why)
        {
            Test.AddError(FString::Printf(TEXT("PH3 step %d: %s"), int32(PromptStep), Why));
            return true;
        }

        bool SwitchToTouch(UGameViewportClient& View, APlayerController& Player)
        {
            TouchPreview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
            if (!TouchPreview) return false;
            PreviousPreview = TouchPreview->GetInt();
            TouchPreview->Set(1, ECVF_SetByCode);
            const auto Size = FVector2D(View.Viewport->GetSizeXY());
            const FTouchId Finger(FInputDeviceId::CreateFromInternalId(0), ETouchIndex::Touch1);
            const FVector2D Start(Size.X * .22, Size.Y * .70), End(Size.X * .32, Start.Y);
            const auto Send = [&](ETouchType::Type Phase, FVector2D Point, float Force)
            {
                return View.InputTouch(View.Viewport, Finger, Phase, Point, Force, FPlatformTime::Cycles64());
            };
            // A left contact switches devices. Moving far past tap slop keeps the original full-view tap inactive.
            const bool Began = Send(ETouchType::Began, Start, 1.f);
            const bool Moved = Send(ETouchType::Moved, End, 1.f);
            const bool Ended = Send(ETouchType::Ended, End, 0.f);
            const auto* Campaign = Cast<AFrontRoomsCampaignController>(&Player);
            return Began && Moved && Ended && Campaign && Campaign->UsesHandsetTouchLayout();
        }

        bool CheckPrompt(UGameViewportClient& View, UWorld& World, const AFrontRoomsProceduralWorld& Map,
            AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player,
            const UFrontRoomsPlayerPhoneComponent& Phone, bool bStored)
        {
            const auto* Sample = PromptSample(Player);
            if (!Sample) return false;
            if (PromptStep == EPromptStep::Close)
            {
                if (World.IsPaused() || Sample->bReading) return false;
                const bool bTouch = PromptProof == EPromptProof::Touch;
                const bool bResult = bTouch
                    ? !Phone.IsRaised() && Phone.GetMapRequestRevision() == MapRevisionBeforeRecall
                    : Phone.IsRaised() && Phone.GetRequestedMapFloor() == Map.GetOpeningFloor() &&
                      Phone.GetMapRequestRevision() != MapRevisionBeforeRecall;
                Test.TestTrue(TEXT("The selected native close/recall route leaves the stored plan intact with no retained PHONE row"),
                    !Pawn.HasLandingRead() && bStored && bResult && !Sample->bPresented && !Sample->Pose.retained);
                return true;
            }

            if (!Sample->bReading) return false;
            if (!Test.TestTrue(TEXT("PH3 samples the mounted placard while actual game time stays paused"),
                World.IsPaused() && Pawn.HasLandingRead())) return true;
            if (PausedWorldTime < 0.)
            {
                PausedWorldTime = World.GetTimeSeconds();
                FirstPromptReadFrame = Sample->FrameNumber;
            }
            if (!FMath::IsNearlyEqual(PausedWorldTime, double(World.GetTimeSeconds()), .001))
                return FailPrompt(TEXT("World time advanced while the native read was active"));
            if (Sample->Pose.line == PH3::Line::Phone && PromptStep < EPromptStep::PhoneOrTouch)
                return FailPrompt(TEXT("Physical PHONE appeared before both hints and the continuous quiet interval"));

            const bool bPadProof = PromptProof == EPromptProof::RightShoulder;
            const auto Shoot = [&](const TCHAR* Label)
            {
                if (!Capture.Ready(Test, View, Label, Map.Seed)) return false;
                ReportExposureCapture(Label);
                return true;
            };
            const auto Visible = [&](PH3::Line Line, float MinAlpha)
            {
                return Sample->Pose.line == Line && Sample->bPresented && Sample->Pose.alpha >= MinAlpha;
            };

            switch (PromptStep)
            {
            case EPromptStep::Back:
            {
                // BACK can reach .9 alpha before the native .25s input gate. Use the same settled framing age
                // as the first B1 read, measured conservatively from the first real presenter sample.
                const double ReadAge = double(Sample->FrameNumber - FirstPromptReadFrame) * FApp::GetFixedDeltaTime();
                if (ReadAge < .58 || !Visible(PH3::Line::Back, .9f) ||
                    (IsStablePromptProof() && !AtPhysicalFrame(Player))) return false;
                if (!Shoot(TEXT("ph3-back"))) return false;
                if (!Test.TestTrue(TEXT("The physical opening input resolves the matching keyboard or gamepad prompt"),
                    Sample->bGamepad == bPadProof && !Sample->PaintedWords.IsEmpty())) return true;
                if (!ReadablePromptPaper(Player, TEXT("ph3-back"))) return true;
                if (Sample->bFullView || Pawn.IsLandingFullView())
                    return FailPrompt(TEXT("Expected the native framed placard before requesting Full View"));
                const FKey FullInput = bPadProof ? EKeys::Gamepad_RightTrigger : EKeys::RightMouseButton;
                Test.AddInfo(FString::Printf(TEXT("PH3 requests native Full View with %s at sample frame %llu, %.3fs since first read sample (gate %.2fs)."),
                    *FullInput.GetDisplayName().ToString(), static_cast<unsigned long long>(Sample->FrameNumber), ReadAge,
                    FrontRoomsLandingReadCamera::SettleGate));
                MarkExposure(TEXT("second-full"));
                Press(View, Player, FullInput);
                break;
            }
            case EPromptStep::Full:
                if (!Sample->bFullView || !Pawn.IsLandingFullView()) return false;
                if (Sample->bPresented || Sample->QuietSeconds != 0.f)
                    return FailPrompt(TEXT("Full View showed a row or advanced its quiet gate"));
                FullTime += FApp::GetDeltaTime();
                if (FullTime < .65 || !Shoot(TEXT("ph3-full-view-held"))) return false;
                MarkExposure(TEXT("second-framed-resume"));
                Press(View, Player, bPadProof ? EKeys::Gamepad_RightTrigger : EKeys::LeftMouseButton);
                break;
            case EPromptStep::Resume:
                if (Sample->bFullView || Pawn.IsLandingFullView()) return false;
                if (Sample->Pose.line == PH3::Line::Closer)
                    return FailPrompt(TEXT("Closing Full View skipped the suspended BACK slot"));
                if (!Visible(PH3::Line::Back, .4f) ||
                    (IsStablePromptProof() && !AtPhysicalFrame(Player))) return false;
                if (!Shoot(TEXT("ph3-back-resumed"))) return false;
                if (!ReadablePromptPaper(Player, TEXT("ph3-back-resumed"))) return true;
                break;
            case EPromptStep::Closer:
                if (!Visible(PH3::Line::Closer, .85f)) return false;
                if (!Shoot(TEXT("ph3-closer"))) return false;
                if (PromptProof == EPromptProof::Touch && !SwitchToTouch(View, Player))
                    return FailPrompt(TEXT("A real off-look viewport contact could not enter the touch layout"));
                break;
            case EPromptStep::Quiet:
                if (Sample->bPresented || Sample->QuietSeconds <= 0.f || Sample->QuietSeconds >= PH3::Quiet) return false;
                bSawQuiet = true;
                break;
            case EPromptStep::PhoneOrTouch:
            {
                if (!bSawQuiet) return FailPrompt(TEXT("No independent quiet frame was observed"));
                const bool bTouchProof = PromptProof == EPromptProof::Touch;
                if (bTouchProof && (!Sample->bTouch || Sample->Pose.line == PH3::Line::Phone))
                    return FailPrompt(TEXT("The touch path published a physical prompt or lost the actual touch mode"));
                if (!bStored || !Sample->bPhoneOffered) return false;
                if (bTouchProof)
                {
                    if (Sample->QuietSeconds < PH3::Quiet + PH3::CalmFade + .10f) return false;
                    if (Sample->bPresented) return FailPrompt(TEXT("The touch-only row still had visible words after the PH3 window"));
                    if (!Shoot(TEXT("ph3-touch-no-physical-line"))) return false;
                }
                else
                {
                    if (!Visible(PH3::Line::Phone, .8f)) return false;
                    const FString LocalPhone = FrontRoomsPhoneText::Translate(TEXTVIEW("PHONE"), FrontRoomsPhoneText::Language());
                    const FString Prefix = Sample->PaintedWords.LeftChop(LocalPhone.Len());
                    const bool bLabel = Sample->PaintedWords.EndsWith(LocalPhone, ESearchCase::CaseSensitive) &&
                        (Sample->bGamepad ? Prefix == TEXT("RB  ·  ") || Prefix == TEXT("R1  ·  ") || Prefix == TEXT("R  ·  ")
                                          : Prefix == TEXT("TAB  ·  "));
                    if (!Test.TestTrue(TEXT("The live row uses its actual input device and canonical localized PHONE"), bLabel))
                        return true;
                    if (!Shoot(TEXT("ph3-stored-phone"))) return false;
                    if (bPadProof && !Sample->bGamepad)
                        Test.AddInfo(TEXT("The viewport reported keyboard, so this run proves the native RB action but does not claim a gamepad-label observation."));
                }
                MapRevisionBeforeRecall = Phone.GetMapRequestRevision();
                Press(View, Player, bTouchProof ? EKeys::E : bPadProof ? EKeys::Gamepad_RightShoulder : EKeys::Tab);
                break;
            }
            default: return FailPrompt(TEXT("Unexpected prompt verification step"));
            }
            PromptStep = EPromptStep(int32(PromptStep) + 1);
            return false;
        }

        struct FReturnSample
        {
            FMinimalViewInfo Pose, Eye;
            double WorldAge, AppDelta, Duration, Offset, RotationOffset;
        };

        TOptional<FReturnSample> SampleReturn(AFrontRoomsProceduralPreviewCharacter& Pawn)
        {
            auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
            if (!Test.TestNotNull(TEXT("The actual B1 pawn still owns its gameplay camera during the unpaused return"), Camera))
                return {};
            FReturnSample Seen{};
            Seen.WorldAge = Pawn.GetWorld()->GetTimeSeconds() - WorldSecondsAtClose;
            Seen.AppDelta = FApp::GetDeltaTime();
            const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
            Seen.Duration = FrontRoomsLandingReadCamera::ScaleDuration(
                FrontRoomsLandingReadCamera::ReturnSeconds, Motion ? Motion->GetFloat() : 1.);
            Pawn.CalcCamera(0.f, Seen.Pose);
            Camera->GetCameraView(0.f, Seen.Eye);
            const FVector Offset = Seen.Pose.Location - Seen.Eye.Location;
            const FVector FullLeg = FramedView.Location - Seen.Eye.Location;
            Seen.Offset = Offset.Size();
            const auto DegreesBetween = [](FRotator A, FRotator B)
            {
                return FMath::RadiansToDegrees(A.Quaternion().AngularDistance(B.Quaternion()));
            };
            Seen.RotationOffset = DegreesBetween(Seen.Pose.Rotation, Seen.Eye.Rotation);
            const double RotationSpan = DegreesBetween(FramedView.Rotation, Seen.Eye.Rotation);
            const double RotationFromFrame = DegreesBetween(FramedView.Rotation, Seen.Pose.Rotation);
            const double FovOffset = Seen.Pose.FOV - Seen.Eye.FOV;
            const double FovSpan = FramedView.FOV - Seen.Eye.FOV;
            const double PositionWeight = FVector::DotProduct(Offset, FullLeg) / FMath::Max(FullLeg.SizeSquared(), 1.);
            const double FovWeight = FMath::Abs(FovSpan) > .5 ? FovOffset / FovSpan : 0.;
            const bool bPosition = Seen.Offset > 3. && PositionWeight > .02 && PositionWeight < .98 &&
                FVector::Distance(Seen.Pose.Location, FramedView.Location) > 1.;
            const bool bRotation = Seen.RotationOffset > .15 && RotationFromFrame > .15 &&
                FMath::Abs(Seen.RotationOffset + RotationFromFrame - RotationSpan) < .20;
            const bool bLens = FovWeight > .02 && FovWeight < .98 && FMath::Abs(FovOffset) > .15;
            ++ReturnSamples;
            LargestReturnDelta = FMath::Max(LargestReturnDelta, Seen.AppDelta);
            if (ReturnSamples == 1)
            {
                FirstUnpausedAge = Seen.WorldAge;
                Test.AddInfo(FString::Printf(
                    TEXT("B1 first unpaused frame: world=%.4fs appDelta=%.4fs fixed=%d fixedDelta=%.4fs pos=%.3fcm rot=%.3fdeg FOV=%.3f/%.3f"),
                    Seen.WorldAge, Seen.AppDelta, int32(FApp::UseFixedTimeStep()), FApp::GetFixedDeltaTime(), Seen.Offset,
                    Seen.RotationOffset, Seen.Pose.FOV, Seen.Eye.FOV));
            }
            if (ReturnWitness.IsEmpty() && Seen.WorldAge > 0. && Seen.Duration > 0. && (bPosition || bRotation || bLens))
            {
                ReturnWitness = FString::Printf(TEXT("pos=%d rot=%d lens=%d world=%.4fs appDelta=%.4fs posWeight=%.4f fovWeight=%.4f"),
                    int32(bPosition), int32(bRotation), int32(bLens), Seen.WorldAge, Seen.AppDelta, PositionWeight, FovWeight);
                Test.AddInfo(FString(TEXT("B1 actual return witness: ")) + ReturnWitness);
            }
            return Seen;
        }

        bool ShowsPaper(const TCHAR* Filename, bool bCloseUp) const
        {
            FImage Readback;
            if (!FImageUtils::LoadImage(*(Frames / Filename), Readback) ||
                Readback.SizeX != 1920 || Readback.SizeY != 1080) return false;
            if (bCloseUp)
            {
                for (const FIntPoint Point : {FIntPoint(24, 24), FIntPoint(24, 440), FIntPoint(1896, 24), FIntPoint(1896, 440)})
                    if (Readback.GetOnePixelLinear(Point.X, Point.Y).GetLuminance() >= .12f) return false;

                // The original B1 English and Chinese sheets share a narrow frame along the left paper margin.
                // Its local contrast catches coarse streamed mips even when the paper still fills the screen.
                int32 SharpRows = 0;
                for (int32 Y = 325; Y < 565; Y += 12)
                {
                    const float Paper = Readback.GetOnePixelLinear(65, Y).GetLuminance();
                    float Ink = Paper;
                    for (int32 X = 78; X <= 88; ++X)
                        Ink = FMath::Min(Ink, Readback.GetOnePixelLinear(X, Y).GetLuminance());
                    if (Ink <= .28f && Paper - Ink >= .4f) ++SharpRows;
                }
                if (SharpRows < 15) return false;
            }

            int32 PaperSamples = 0;
            int32 Samples = 0;
            for (int32 Y = 508; Y < 572; Y += 4)
                for (int32 X = 916; X < 1004; X += 4)
                {
                    PaperSamples += Readback.GetOnePixelLinear(X, Y).GetLuminance() >= .035f;
                    ++Samples;
                }
            return PaperSamples >= Samples / 4;
        }

        static void Key(UGameViewportClient& View, APlayerController& P, FKey Button, EInputEvent Event)
        {
            P.InputKey(FInputKeyEventArgs(View.Viewport, FInputDeviceId::CreateFromInternalId(0),
                Button, Event, FPlatformTime::Cycles64()));
        }

        void Press(UGameViewportClient& View, APlayerController& P, FKey Button)
        {
            Key(View, P, Button, IE_Pressed);
            Pending = Button;
        }

        bool RejectThreatReads(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, UGameViewportClient& View)
        {
            namespace Relay = frontrooms::migration::relay;
            auto& Runtime = *Map.GetRelay();
            const auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
            if (!Test.TestNotNull(TEXT("Landing reader has its normal gameplay camera"), Camera)) return false;
            const FVector Eye = Camera->GetComponentLocation();
            const FVector Forward = Camera->GetForwardVector();
            if (!Test.TestNotNull(TEXT("The same real B1 target admits reading before release"), Map.AimLandingPrint(Eye, Forward, &Pawn)))
                return false;

            // Hold the adversary off the reading ray so this proves the inspection gate.
            // As in the Unity Inspect playtest, the rig states are driven by the fixture.
            if (!Runtime.ReadDirector().armed) Runtime.ArmFloor(Map.GetLiveTier(), false);
            if (!Test.TestTrue(TEXT("An explicit request reaches the real campaign director"),
                Runtime.ForceCall(Pawn.GetActorLocation(), 0, Relay::Cause::Device, true))) return false;

            const FVector Side = FVector::CrossProduct(FVector::UpVector, Forward).GetSafeNormal();
            auto* Rig = Map.GetWorld()->SpawnActor<AFrontRoomsRelayActor>();
            if (!Test.TestTrue(TEXT("The fixture uses an actual imported Relay rig"), Rig && Rig->PrepareBody(290.f)))
            {
                if (Rig) Rig->Destroy();
                return false;
            }
            for (const FVector Offset : {-Forward.GetSafeNormal2D()*300., Side*300., -Side*300.})
            {
                FVector At = Pawn.GetActorLocation() + Offset;
                At.Z = Map.GetActorLocation().Z;
                const auto Ground = FrontRoomsCampaignFloorTestAccess::GroundAt(Pawn, At);
                if (!Ground) continue;
                const double Height = Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight() + 2.2;
                Rig->StageAt(Ground->Centre - FVector::UpVector * Height, -Forward.GetSafeNormal2D(), 290.f);
                Rig->ShowStepIn(290.f, true);
                if (Runtime.CommitPlacement(Rig, Rig->RigFrame())) break;
            }
            if (!Test.TestTrue(TEXT("A supported real B1 cell owns the released rig"), Runtime.IsReleased()))
            {
                Rig->Destroy();
                return false;
            }

            const FVector2D Screen(View.Viewport->GetSizeXY());
            const auto BlocksBoth = [&](const TCHAR* Label)
            {
                bool bOk = Test.TestTrue(FString(Label) + TEXT(" suppresses the aimed plan and its touch prompt"),
                    Map.RelayInterruptsWatch() && !Map.AimLandingPrint(Eye, Forward, &Pawn) &&
                    !Pawn.QueryTouchHudUse().IsVisible());
                Key(View, Player, EKeys::E, IE_Pressed);
                Key(View, Player, EKeys::E, IE_Released);
                bOk &= Test.TestFalse(FString(Label) + TEXT(" blocks desktop E"), Pawn.QueryTouchHudUse().bInspect);
                bOk &= Test.TestFalse(FString(Label) + TEXT(" blocks the real world tap"), Pawn.TryTouchWorld(FVector2D(.5, .5), Screen));
                return bOk;
            };
            FFrontRoomsRelayRigFrame Frame = Rig->RigFrame();
            Frame.bLockedOn = true;
            Frame.bLockingOn = true;
            const bool bLocked = Test.TestTrue(TEXT("The released rig publishes lock-on"), Runtime.UpdateRig(Frame)) && BlocksBoth(TEXT("Released Relay lock"));
            Frame.bLockedOn = Frame.bLockingOn = false;
            Frame.State = EFrontRoomsRelayRigState::Chase;
            const bool bChasing = Test.TestTrue(TEXT("The released rig publishes chase"), Runtime.UpdateRig(Frame)) && BlocksBoth(TEXT("Released Relay chase"));
            Runtime.NotifyAway(Relay::AwayReason::ExitReached);
            return bLocked && bChasing && Test.TestNotNull(TEXT("Parking the rig restores the actual plan target"),
                Map.AimLandingPrint(Eye, Forward, &Pawn));
        }

        static bool Locate(AFrontRoomsProceduralWorld& Map, AFrontRoomsProceduralPreviewCharacter& Pawn,
            APlayerController& Player, FTransform& Mount)
        {
            const TInlineComponentArray<UStaticMeshComponent*> Parts(&Map);
            const auto* Entry = Parts.FindByPredicate([](const auto* Mesh)
            {
                return Mesh && Mesh->IsVisible() && Mesh->ComponentHasTag(TEXT("FrontRooms.StairLanding.Frame"));
            });
            if (!Entry) return false;
            const auto* Frame = *Entry;
            const FVector At = Frame->Bounds.Origin;
            const FVector Normal = Frame->GetForwardVector();
            for (const double Distance : {113., 146., 87.})
            {
                FVector Feet = At + Normal * Distance;
                Feet.Z = Map.GetActorLocation().Z;
                const auto Ground = FrontRoomsCampaignFloorTestAccess::GroundAt(Pawn, Feet);
                if (!Ground || !Map.AimLandingPrint(Ground->Eye, (At - Ground->Eye).GetSafeNormal(), &Pawn, &Mount)) continue;
                return FrontRoomsCampaignFloorTestAccess::Place(Pawn, Player, *Ground, At);
            }
            return false;
        }
    };
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLandingReturnCurveTest, "FrontRooms.Stair.Landing.ReturnCurve",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLandingReturnCurveTest::RunTest(const FString&)
{
    using namespace FrontRoomsLandingReadCamera;
    const FView Eye{FVector(100., 10., 170.), FRotator(0., 15., 0.).Quaternion(), 108.5f};
    const FView Closed{FVector(28., 14., 156.), FRotator(0., 50., 0.).Quaternion(), 92.f};
    const auto RotSeconds = RotationReturnSeconds(Eye, Closed);
    TestTrue(TEXT("35 degrees takes the authored separate .15 second rotation leg"),
        FMath::IsNearlyEqual(RotSeconds, .15, 1.e-6));
    const FView Wide{Closed.Position, FRotator(0., 120., 0.).Quaternion(), 92.f};
    TestTrue(TEXT("Larger initial eye angle increases the source rotation duration"),
        FMath::IsNearlyEqual(RotationReturnSeconds(Eye, Wide), .40, 1.e-6));

    FReturn Normal(Closed, RotSeconds, 1.);
    FReturn Half(Closed, RotSeconds, .5);
    FReturn Off(Closed, RotSeconds, 0.);
    TestTrue(TEXT("The full-pose return has original .4/.6/cut position timing and .15/.225/cut rotation timing"),
        Normal.PositionSeconds == .4 && FMath::IsNearlyEqual(Half.PositionSeconds, .6, 1.e-6) &&
        FMath::IsNearlyEqual(Half.RotationSeconds, .225, 1.e-6) && !Off.Active());
    TestTrue(TEXT("The original two-frame onset limits the first step and preserves the source .1s checkpoint"),
        FMath::IsNearlyEqual(ReturnWeight(.01, .4), .9938534444, 1.e-6) &&
        FMath::IsNearlyEqual(ReturnWeight(.10, .4), .6651203878, 1.e-6));
    Normal.Elapsed = Half.Elapsed = .20;
    const auto Blended = Normal.At(Eye);
    const auto Reduced = Half.At(Eye);
    TestTrue(TEXT("Rotation can be home while the position is still settling, and reduced motion slows the same positional path"),
        Blended.Rotation.Equals(Eye.Rotation, 1.e-6) &&
        FVector::Distance(Reduced.Position, Eye.Position) > FVector::Distance(Blended.Position, Eye.Position) &&
        FMath::IsNearlyEqual(ReturnWeight(.20, .6), .5261313375, 1.e-6));

    const FView MovingEye{FVector(140., 5., 180.), FRotator(-5., 32., 0.).Quaternion(), 104.f};
    Normal.Elapsed = .4;
    const auto Home = Normal.At(MovingEye);
    const auto Cut = Off.At(MovingEye);
    TestTrue(TEXT("Closing resolves to the moving player's current view, including at Motion Off"),
        !Normal.Active() && Home.Position.Equals(MovingEye.Position) && Home.Rotation.Equals(MovingEye.Rotation) &&
        FMath::IsNearlyEqual(Home.Fov, MovingEye.Fov) &&
        Cut.Position.Equals(MovingEye.Position) && Cut.Rotation.Equals(MovingEye.Rotation));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLandingReadTest, "FrontRooms.Stair.Landing.PlayRead",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLandingReadTest::RunTest(const FString&)
{
    FString Requested;
    EPromptProof Proof = EPromptProof::None;
    if (FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsTestPH3="), Requested))
    {
        if (Requested.Equals(TEXT("tab"), ESearchCase::IgnoreCase)) Proof = EPromptProof::Tab;
        else if (Requested.Equals(TEXT("rb"), ESearchCase::IgnoreCase)) Proof = EPromptProof::RightShoulder;
        else if (Requested.Equals(TEXT("touch"), ESearchCase::IgnoreCase)) Proof = EPromptProof::Touch;
        else
        {
            AddError(TEXT("FrontRoomsTestPH3 accepts tab, rb or touch"));
            return false;
        }
        if (!FApp::UseFixedTimeStep() || FApp::GetFixedDeltaTime() > .02 || FrontRoomsTouchDisplay::WantsTouchControls())
        {
            AddError(TEXT("PH3 proof starts with a desktop HUD and a fixed step at 50 FPS or faster, then explicitly enters touch if requested"));
            return false;
        }
    }
    if (FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestLandingExposure")))
    {
        FString AuditFrames;
        if (Proof != EPromptProof::Tab ||
            !FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), AuditFrames) || AuditFrames.IsEmpty())
        {
            AddError(TEXT("Landing exposure diagnostics require FrontRoomsTestPH3=tab and a fresh FrontRoomsAuditFrames path"));
            return false;
        }
    }
    ADD_LATENT_AUTOMATION_COMMAND(FLandingRead(*this, false, Proof));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLandingThreatTest, "FrontRooms.Stair.Landing.ThreatRead",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLandingThreatTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FLandingRead(*this, true));
    return true;
}

#endif
