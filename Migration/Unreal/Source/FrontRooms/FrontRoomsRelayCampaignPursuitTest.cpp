#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCampaignFloorTestAccess.h"
#include "FrontRoomsCaughtTv.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsThreatReadout.h"
#include "FrontRoomsViewportAudit.h"
#include "Engine/GameViewportClient.h"

#include "Algo/AnyOf.h"
#include "Components/CapsuleComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/LocalPlayer.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "Layout/Children.h"
#include "EngineUtils.h"
#include "CoreGlobals.h"
#include "InputKeyEventArgs.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsExitInteraction.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayTestAccess.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsWalkableStairScene.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Paths.h"
#include "Misc/PackageName.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/SWindow.h"

namespace
{
    constexpr int32 CampaignSeed = 20656951;
    constexpr const TCHAR* CampaignMap = TEXT("/Game/FrontRooms/UnityMapped/Level0_CampaignPreview");
    constexpr const TCHAR* StationPlanId = TEXT("plan:1:station");
    constexpr float Step = .025f;
    constexpr double CellCm = frontrooms::migration::MapConstants::CellSizeMeters * 100.0;
    namespace Relay = frontrooms::migration::relay;

    FHitResult Aim(UWorld& World, FVector Eye, FVector Point)
    {
        FHitResult Hit;
        const FVector Axis = (Point - Eye).GetSafeNormal();
        World.LineTraceSingleByChannel(Hit, Eye, Eye + Axis * AFrontRoomsStreamedDoor::Reach, ECC_Visibility);
        return Hit;
    }

    bool TakeStationKey(UWorld& World, AFrontRoomsProceduralWorld& Map, const FFrontRoomsStationEnvironment& Station)
    {
        const auto* Art = Map.GetExitEnvironment();
        auto* Gate = Map.GetExitInteraction();
        const auto* Target = Art ? Art->StairKeyTarget.Get() : nullptr;
        if (!Gate || !Target) return false;
        const FVector Face = Station.FloorKeyPose.GetRotation().GetForwardVector();
        const FVector Right = FVector::CrossProduct(FVector::UpVector, Face).GetSafeNormal();
        for (const FVector Side : {Face, -Face, Right, -Right})
        {
            FVector Eye = Target->Bounds.Origin + Side * 75.;
            Eye.Z = Map.GetActorLocation().Z + 162.;
            const FHitResult Hit = Aim(World, Eye, Target->Bounds.Origin);
            if (Hit.GetComponent() == Target) return Gate->HandleUse(nullptr, Eye, Hit) && Gate->HasStairKey();
        }
        return false;
    }

    bool OpenReception(UWorld& World, AFrontRoomsProceduralWorld& Map, const FFrontRoomsStationEnvironment& Station)
    {
        auto* Gate = Map.GetReception();
        const auto* E1 = Map.FindLoadedDoor(Map.GetReceptionEdge(0));
        if (!Gate || !E1 || !Station.PlacardTarget.IsValid() || !Station.KeyTarget.IsValid()) return false;
        const auto Use = [&](FVector Eye, FVector Point)
        {
            return Gate->HandleUse(nullptr, Eye, (Point - Eye).GetSafeNormal(), Aim(World, Eye, Point));
        };
        const FVector Plan = Station.PlacardTarget->Bounds.Origin;
        const FVector Normal = Station.PlacardPose.GetRotation().GetForwardVector();
        const FVector ReadEye = Plan + Normal * 140.;
        if (!Use(ReadEye, Plan)) return false;
        Gate->TickPlayer(nullptr, ReadEye, -Normal, Aim(World, ReadEye, Plan), 0.f, 5.f);
        if (!Use(ReadEye, Plan)) return false;

        const FVector Key = Station.KeyTarget->Bounds.Origin;
        if (!Use(Key + FVector(-75., 0., 55.), Key) || !Gate->HasKey()) return false;
        const FTransform Door = E1->GetActorTransform();
        const FVector Leaf = Door.TransformPosition(FVector(50., 0., 110.));
        for (const double Side : {-105., 105.})
        {
            const FVector Eye = Door.TransformPosition(FVector(50., Side, 162.));
            if (!Use(Eye, Leaf) || !Gate->IsUnlockInProgress()) continue;
            const FVector Direction = (Leaf - Eye).GetSafeNormal();
            Gate->TickPlayer(nullptr, Eye, Direction, Aim(World, Eye, Leaf), .86f, .86f);
            Gate->TickPlayer(nullptr, Eye, Direction, Aim(World, Eye, Leaf), 180.1f, 180.1f);
            return Gate->IsUnlocked();
        }
        return false;
    }

    FIntPoint CellAt(const AFrontRoomsProceduralWorld& Map, FVector World)
    {
        const FVector Local = Map.GetActorTransform().InverseTransformPosition(World);
        return FIntPoint(FMath::FloorToInt32(Local.Y / CellCm), FMath::FloorToInt32(Local.X / CellCm));
    }

    struct FBargeApproach
    {
        TWeakObjectPtr<AFrontRoomsStreamedDoor> Door;
        FVector Feet = FVector::ZeroVector;
        FVector Forward = FVector::ZeroVector;
        double Side = 0.;
    };

    TOptional<FBargeApproach> FindBargeApproach(const AFrontRoomsProceduralWorld& Map, FVector RelayFeet)
    {
        using frontrooms::migration::EdgeKind;
        struct FVisit { FIntPoint Cell; int32 Steps; };
        const FIntPoint From = CellAt(Map, RelayFeet);
        TArray<FVisit> Queue{{From, 0}};
        TSet<FIntPoint> Seen{From};
        for (int32 Index = 0; Index < Queue.Num(); ++Index)
        {
            const FVisit Here = Queue[Index];
            for (const FIntPoint Direction : {FIntPoint(0, 1), FIntPoint(1, 0), FIntPoint(0, -1), FIntPoint(-1, 0)})
            {
                const FIntPoint Ahead = Here.Cell + Direction;
                const auto Kind = Map.TryRuntimeEdge(Here.Cell, Ahead);
                if (Kind == EdgeKind::Door)
                {
                    const bool bNorth = Direction.X == 0;
                    const bool bPositive = Direction.X > 0 || Direction.Y > 0;
                    auto* Door = Map.FindLoadedDoor({bPositive ? Here.Cell : Ahead, bNorth});
                    if (!Door || !Door->RelayMayOpen() || Door->IsPassable() || Door->IsBroken()) continue;
                    const FTransform Frame = Door->GetActorTransform();
                    const FVector CellCenter = Map.GetActorTransform().TransformPosition(
                        FVector((Here.Cell.Y + .5) * CellCm, (Here.Cell.X + .5) * CellCm, 0.));
                    const double Side = Frame.InverseTransformPosition(CellCenter).Y > 0. ? 1. : -1.;
                    const FVector Feet = Frame.TransformPosition(FVector(60., Side * 42., 0.));
                    const FVector Forward = Frame.TransformVectorNoScale(FVector(0., -Side, 0.));
                    if (Door->BodyOpenContact(Feet, Forward * 20., .04f, true, 1.f))
                        return FBargeApproach{Door, Feet, Forward, Side};
                }
                else if ((Kind == EdgeKind::Open || Kind == EdgeKind::Arch) && Here.Steps < 4 && !Seen.Contains(Ahead))
                {
                    Seen.Add(Ahead);
                    Queue.Add({Ahead, Here.Steps + 1});
                }
            }
        }
        return {};
    }

    void PlacePlayer(AFrontRoomsProceduralPreviewCharacter& Pawn, APlayerController& Player, FVector Feet, FVector Forward)
    {
        Pawn.GetCharacterMovement()->StopMovementImmediately();
        Pawn.SetActorLocationAndRotation(Feet + FVector::UpVector * Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight(),
            Forward.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
        Player.SetControlRotation(Forward.Rotation());
    }

    bool PlaceInRealSight(UWorld& World, AFrontRoomsRelayActor& Rig, AFrontRoomsProceduralPreviewCharacter& Pawn,
        APlayerController& Player)
    {
        // Use only a clear, non-contact starting pose. The imported hunter must acquire and move on its own.
        const auto Frame = Rig.RigFrame();
        const FVector Heading = Frame.HeadForward.GetSafeNormal2D();
        const auto* Capsule = Pawn.GetCapsuleComponent();
        const float HalfHeight = Capsule->GetScaledCapsuleHalfHeight();
        const FCollisionShape Body = FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(), HalfHeight);
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRelayPursuitFixture), false, &Pawn);
        Query.AddIgnoredActor(&Rig);
        for (const float Length : {200.f, 175.f, 240.f})
            for (const float Degrees : {0.f, 18.f, -18.f, 36.f, -36.f, 54.f, -54.f})
            {
                const FVector Axis = Heading.RotateAngleAxis(Degrees, FVector::UpVector);
                const FVector Feet = Frame.Feet + Axis * Length;
                const FVector EyeHeight = FVector::UpVector * 162.;
                if (World.OverlapBlockingTestByChannel(Feet + FVector::UpVector * (HalfHeight + 2.), FQuat::Identity,
                    ECC_Pawn, Body, Query)) continue;
                if (World.LineTraceTestByChannel(Frame.Feet + EyeHeight, Feet + EyeHeight, ECC_Visibility, Query)) continue;
                if (World.SweepTestByChannel(Frame.Feet + FVector::UpVector * 95., Feet + FVector::UpVector * 95.,
                    FQuat::Identity, ECC_Pawn, FCollisionShape::MakeCapsule(26.f, 54.f), Query)) continue;
                PlacePlayer(Pawn, Player, Feet, -Axis);
                return true;
            }
        return false;
    }

    class FThreatViewportProof
    {
    public:
        explicit FThreatViewportProof(FAutomationTestBase& InTest) : Test(InTest) {}

        TOptional<bool> Advance(AFrontRoomsCampaignMode& Mode, AFrontRoomsCampaignController& Player,
            const AFrontRoomsProceduralWorld& Map, const AFrontRoomsProceduralPreviewCharacter& Pawn)
        {
            const auto* Relay = Map.GetRelay();
            if (Phase == EPhase::Done) return true;
            if (Phase == EPhase::WaitRelease && Relay && !Relay->IsReleased()) return true;
            if (Phase == EPhase::WaitRelease && !bObservingRelease)
            {
                bObservingRelease = true;
                Deadline = FPlatformTime::Seconds() + 8.;
            }
            auto* Viewport = Mode.GetWorld()->GetGameViewport();
            const auto Window = Viewport ? Viewport->GetWindow() : nullptr;
            if (!Relay || !Window || !FSlateApplication::IsInitialized()) return {};
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Threat readout live proof timed out in phase %d"), int32(Phase)));
                return false;
            }
            const auto Find = [&](const TCHAR* Tag) { return FindTag(Window->GetContent(), FName(Tag)); };
            const auto Widget = Find(TEXT("FrontRooms.Hud.ThreatReadout"));
            const auto* Paint = Widget ? FrontRoomsThreatReadout::ReadPaintSample(*Widget) : nullptr;
            switch (Phase)
            {
            case EPhase::OpenSettings:
                if (!Test.TestTrue(TEXT("A fresh profile starts with no threat widget before release"),
                        !Widget && !Relay->IsReleased()))
                    return false;
                Escape(Player, *Viewport);
                Enter(EPhase::WaitSettings);
                return {};

            case EPhase::WaitSettings:
                if (!Mode.IsCampaignPaused()) return {};
                Mode.StepSettingsTab(Player, 3 - Mode.GetPauseTabForTest());
                Enter(EPhase::EnableReadout);
                return {};

            case EPhase::EnableReadout:
            {
                const auto Row = Find(TEXT("FrontRooms.Pause.ThreatReadout"));
                auto& Slate = FSlateApplication::Get();
                if (!Row || Row->GetCachedGeometry().GetLocalSize().GetMin() <= 0. ||
                    (!Row->HasKeyboardFocus() && !Slate.SetKeyboardFocus(Row, EFocusCause::Navigation)))
                    return {};
                const auto CheckBox = StaticCastSharedPtr<SCheckBox>(Row);
                if (!Test.TestFalse(TEXT("The authored THREAT READOUT switch is initially off"), CheckBox->IsChecked()))
                    return false;
                const FKeyEvent Accept(EKeys::Enter, FModifierKeysState(), 0, false, 0, 0);
                Slate.ProcessKeyDownEvent(Accept);
                Slate.ProcessKeyUpEvent(Accept);
                Enter(EPhase::ReadoutEnabled);
                return {};
            }

            case EPhase::ReadoutEnabled:
            {
                const auto Row = Find(TEXT("FrontRooms.Pause.ThreatReadout"));
                bool bPreference = false;
                if (!Test.TestTrue(TEXT("Actual checkbox input enables the HUD and saved assist setting"),
                        Row && StaticCastSharedPtr<SCheckBox>(Row)->IsChecked() && GConfig &&
                        GConfig->GetBool(TEXT("FrontRooms.Assist"), TEXT("RelayReadout"), bPreference, GGameUserSettingsIni) &&
                        bPreference))
                    return false;
                const auto Enabled = Find(TEXT("FrontRooms.Hud.ThreatReadout"));
                const auto* LastPaint = Enabled ? FrontRoomsThreatReadout::ReadPaintSample(*Enabled) : nullptr;
                ObservedPaint = LastPaint ? LastPaint->Paint : 0;
                Escape(Player, *Viewport);
                Enter(EPhase::BeforeRelease);
                return {};
            }

            case EPhase::BeforeRelease:
                if (!Paint || Paint->Paint <= ObservedPaint || Mode.IsCampaignPaused()) return {};
                if (!Frame.Ready(Test, *Viewport, TEXT("threat-readout-before-release"), Map.Seed)) return {};
                if (!Test.TestTrue(TEXT("An enabled readout paints neither line in play before Relay release"),
                        !Relay->IsReleased() && !Paint->IsDrawn()))
                    return false;
                ObservedPaint = Paint->Paint;
                Enter(EPhase::WaitRelease);
                return true;

            case EPhase::WaitRelease:
                if (!Paint || Paint->Paint <= ObservedPaint || !Paint->IsDrawn()) return {};
                if (Paint->State != Relay->ReadRigFrame().State) return {};
                if (!Frame.Ready(Test, *Viewport, TEXT("threat-readout-released"), Map.Seed)) return {};
                if (!VerifyLive(*Paint, Map, Pawn)) return false;
                Test.AddInfo(FString::Printf(TEXT("Real release painted %s | %s"), *Paint->StateText, *Paint->DistanceText));
                ObservedPaint = Paint->Paint;
                Escape(Player, *Viewport);
                Enter(EPhase::Paused);
                return {};

            case EPhase::Paused:
                if (!Mode.IsCampaignPaused() || !Paint || Paint->Paint <= ObservedPaint) return {};
                if (!Frame.Ready(Test, *Viewport, TEXT("threat-readout-paused"), Map.Seed)) return {};
                if (!Test.TestTrue(TEXT("A still-released Relay has no painted readout while the campaign is paused"),
                        Relay->IsReleased() && !Paint->IsDrawn()))
                    return false;
                ObservedPaint = Paint->Paint;
                Escape(Player, *Viewport);
                Enter(EPhase::Resumed);
                return {};

            case EPhase::Resumed:
                if (Mode.IsCampaignPaused() || !Paint || Paint->Paint <= ObservedPaint || !Paint->IsDrawn()) return {};
                if (!Frame.Ready(Test, *Viewport, TEXT("threat-readout-resumed"), Map.Seed)) return {};
                if (!VerifyLive(*Paint, Map, Pawn)) return false;
                Enter(EPhase::Done);
                return true;

            case EPhase::Done:
                return true;
            }
            return false;
        }

    private:
        static TSharedPtr<SWidget> FindTag(const TSharedRef<SWidget>& Widget, FName Tag)
        {
            if (!Widget->GetVisibility().IsVisible()) return nullptr;
            if (Widget->GetTag() == Tag) return Widget;
            if (auto* Children = Widget->GetChildren())
                for (int32 I = 0; I < Children->Num(); ++I)
                    if (auto Found = FindTag(Children->GetChildAt(I), Tag)) return Found;
            return nullptr;
        }

        static void Escape(AFrontRoomsCampaignController& Player, UGameViewportClient& Viewport)
        {
            const auto Device = FInputDeviceId::CreateFromInternalId(0);
            for (const auto Action : {IE_Pressed, IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport, Device, EKeys::Escape, Action, FPlatformTime::Cycles64()));
        }

        bool VerifyLive(const FrontRoomsThreatReadout::FPaintSample& Paint, const AFrontRoomsProceduralWorld& Map,
            const AFrontRoomsProceduralPreviewCharacter& Pawn)
        {
            const bool bChinese = FrontRoomsPhoneText::Language() == TEXT("zh-Hans");
            const TCHAR* English[] = {TEXT("DORMANT"), TEXT("LISTEN"), TEXT("HUNT"), TEXT("SEARCH"), TEXT("CHASE"),
                TEXT("BREAKING DOOR"), TEXT("WANDER"), TEXT("AWAY"), TEXT("ARRIVE"), TEXT("WITHDRAW")};
            const TCHAR* Chinese[] = {TEXT("休眠"), TEXT("倾听"), TEXT("猎杀"), TEXT("搜寻"), TEXT("追逐"),
                TEXT("正在破门"), TEXT("游荡"), TEXT("离开"), TEXT("到来"), TEXT("撤离")};
            const auto Index = static_cast<uint8>(Paint.State);
            if (!Test.TestTrue(TEXT("The drawn row belongs to a released campaign Relay state"),
                    Index < UE_ARRAY_COUNT(English) && Paint.State != EFrontRoomsRelayRigState::Dormant &&
                    Paint.State != EFrontRoomsRelayRigState::Away && Paint.State != EFrontRoomsRelayRigState::Arrive))
                return false;
            const FString State = bChinese ? FString::Printf(TEXT("它  /  %s"), Chinese[Index]) :
                FString::Printf(TEXT("IT  /  %s"), English[Index]);
            const FVector Delta = Paint.Relay - Paint.Player;
            const int32 Metres = int32(FMath::RoundHalfToEven(FMath::Sqrt(Delta.X * Delta.X + Delta.Y * Delta.Y) / 100.));
            const int32 Tier = Map.GetLiveTier();
            const FString Distance = bChinese ? FString::Printf(TEXT("它  %d 米  /  等级 %d"), Metres, Tier) :
                FString::Printf(TEXT("IT  %d M  /  TIER %d"), Metres, Tier);
            return Test.TestEqual(TEXT("The actual state line matches the chosen source language"), Paint.StateText, State) &&
                Test.TestTrue(TEXT("The paint sampled the real local pawn, moving Relay and live campaign Tier"),
                    Paint.Tier == Tier && Paint.Player.Equals(Pawn.GetActorLocation(), 2.) &&
                    FVector::Dist2D(Paint.Relay, Map.GetRelay()->ReadRigFrame().Feet) < 100.) &&
                Test.TestEqual(TEXT("The actual second line has rounded planar metres and live Tier"), Paint.DistanceText, Distance);
        }

        enum class EPhase { OpenSettings, WaitSettings, EnableReadout, ReadoutEnabled, BeforeRelease, WaitRelease, Paused, Resumed, Done };

        void Enter(EPhase NextPhase)
        {
            Phase = NextPhase;
            Deadline = FPlatformTime::Seconds() + 8.;
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Frame;
        EPhase Phase = EPhase::OpenSettings;
        double Deadline = FPlatformTime::Seconds() + 65.;
        uint32 ObservedPaint = 0;
        bool bObservingRelease = false;
    };

    class FCampaignPursuitRun final : public IAutomationLatentCommand
    {
    public:
        explicit FCampaignPursuitRun(FAutomationTestBase& InTest, bool bSafeExit = false, bool bRealViewport = false,
            bool bBrace = false, bool bThreatReadout = false) : Test(InTest),
            bVerifyRetryTravel(!bRealViewport && !bSafeExit && FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsVerifyRetryTravel"))),
            bVerifySafeExit(bSafeExit), bRealViewport(bRealViewport), bVerifyBrace(bBrace),
            bLeaveBeforeThrow(bBrace && FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsBraceStepAside"))),
            ViewDeadline(FPlatformTime::Seconds() + 65.)
        {
            if (bThreatReadout) Threat = MakeUnique<FThreatViewportProof>(Test);
            // The chase begins with the older first room's own key and door. The newer way out is FrontRooms.FirstRoom's.
            if (!bRealViewport) FCommandLine::Append(TEXT(" -FrontRoomsRulesOff=OneDoor+DeskTerminal+RaiseSignsIn+HallScene"));
        }

        ~FCampaignPursuitRun() override
        {
            if (!bRealViewport) FCommandLine::Set(*GivenCommandLine);
            if (!World) return;
            if (Runtime && PolicyListener.IsValid()) Runtime->OnPolicyEvent.Remove(PolicyListener);
            StopWatchingBarge();
            if (bBraceWalkHeld) SendBraceWalk(IE_Released);
            if (Threat && Mode && Player && Mode->IsCampaignPaused()) Mode->ToggleCampaignPause(*Player);
            if (bRealViewport) return;
            if (World->HasBegunPlay())
            {
                World->BeginTearingDown();
                World->EndPlay(EEndPlayReason::Quit);
            }
            Game->Shutdown();
            GEngine->DestroyWorldContext(World);
            World->DestroyWorld(false);
            World->RemoveFromRoot();
        }

        bool Update() override
        {
            if (!World)
            {
                if (!bRealViewport) return !Start();
                if (!bVerifyBrace && !Threat && !Audit.IsEnabled()) return true;
                const auto Started = StartViewport();
                return Started.IsSet() && !*Started;
            }
            // FTickFunction queues each actor once for the engine's GFrameCounter. A loop of
            // UWorld::Tick calls in RunTest advances time without ticking the actors again.
            if (LastWorldFrame == GFrameCounter) return false;
            LastWorldFrame = GFrameCounter;
            if (Threat && (Stage == EStage::Arming || Stage == EStage::Arrival))
            {
                const auto Result = Threat->Advance(*Mode, *Player, *Map, *Pawn);
                if (!Result) return false;
                if (!*Result) return true;
            }
            if (Stage == EStage::Reload) return !LoadRetry();
            if (Stage == EStage::Crossing) Pawn->AddMovementInput(Approach.Forward, 1.f);
            if (!bRealViewport) World->Tick(LEVELTICK_All, Step);
            StageElapsed += bRealViewport ? World->GetDeltaSeconds() : Step;

            switch (Stage)
            {
                case EStage::Arming: return !BeginCall();
                case EStage::Arrival: return WaitForArrival();
                case EStage::Crossing: return CrossDoor();
                case EStage::Pursuit: return WaitForCatch();
                case EStage::SafeExit: return VerifySafeExit();
                case EStage::BraceDoor: return VerifyBrace();
                case EStage::Restart: return WaitForRestart();
                case EStage::RetryInput: return VerifyRetryInput();
                case EStage::Reload: break;
            }
            return true;
        }

    private:
        enum class EStage { Arming, Arrival, Crossing, Pursuit, SafeExit, BraceDoor, Reload, Restart, RetryInput };

        FAutomationTestBase& Test;
        const FString GivenCommandLine = FCommandLine::Get();
        const bool bVerifyRetryTravel;
        const bool bVerifySafeExit;
        const bool bRealViewport;
        const bool bVerifyBrace;
        const bool bLeaveBeforeThrow;
        FrontRoomsViewportAudit::FFrame Audit;
        TUniquePtr<FThreatViewportProof> Threat;
        const double ViewDeadline;
        double NextTitleStart = 0.;
        bool bReleaseTitle = false;
        uint32 WarmFrames = 0;
        UWorld* World = nullptr;
        UGameInstance* Game = nullptr;
        AFrontRoomsCampaignMode* Mode = nullptr;
        AFrontRoomsCampaignController* Player = nullptr;
        AFrontRoomsProceduralWorld* Map = nullptr;
        AFrontRoomsProceduralPreviewCharacter* Pawn = nullptr;
        UFrontRoomsRelayRuntimeComponent* Runtime = nullptr;
        TWeakObjectPtr<AFrontRoomsRelayActor> Rig;
        FBargeApproach Approach;
        FDelegateHandle PolicyListener;
        FDelegateHandle BargeCueListener;
        FDelegateHandle BargeNoiseListener;
        TOptional<FFrontRoomsRelayNoise> BargeNoise;
        int32 BargeCues = 0;
        int32 BargeReports = 0;
        EStage Stage = EStage::Arming;
        uint64 LastWorldFrame = MAX_uint64;
        float StageElapsed = 0.f;
        bool bCalled = false;
        bool bDropped = false;
        bool bSaw = false;
        bool bChase = false;
        float TubeSeen = 0.f;
        bool bStoppedAtExit = false;
        bool bBraceWalkHeld = false;
        bool bBraceBegan = false;
        double BraceSide = 0.;
        float SawBreakAt = -1.f;
        int32 DoorCountBeforeBrace = 0;
        TWeakObjectPtr<AFrontRoomsStreamedDoor> SafeExitDoor;
        FVector SafeExitStand = FVector::ZeroVector;
        FVector SafeExitFacing = FVector::ForwardVector;
        uint64 PreviousPlan = 0;
        FVector RetryInitialTitleEye = FVector::ZeroVector;
        FVector RetryInputStart = FVector::ZeroVector;

        void Enter(EStage Next)
        {
            Stage = Next;
            StageElapsed = 0.f;
        }

        bool CanLoadRetryMap() const
        {
            if (!FApp::IsUnattended() || GEngine->GameViewport ||
                Algo::AnyOf(GEngine->GetWorldContexts(), [](const FWorldContext& Context)
                {
                    return Context.WorldType == EWorldType::PIE;
                }))
            {
                Test.AddError(TEXT("Campaign travel verification requires a separate unattended editor process with no game viewport or PIE."));
                return false;
            }
            if (auto* Package = FindPackage(nullptr, CampaignMap))
                if (const auto* Existing = UWorld::FindWorldInPackage(Package);
                    Existing && (Existing->IsInitialized() || GEngine->GetWorldContextFromWorld(Existing)))
                {
                    Test.AddError(TEXT("The campaign destination is already active in this process. Use Template_Default as EditorStartupMap."));
                    return false;
                }
            return Test.TestTrue(TEXT("Exact saved campaign package is present"), FPackageName::DoesPackageExist(CampaignMap));
        }

        TOptional<bool> StartViewport()
        {
            if (FPlatformTime::Seconds() > ViewDeadline)
            {
                Test.AddError(TEXT("The real Relay capture did not acquire the active campaign viewport."));
                return false;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* Active = Viewport ? Viewport->GetWorld() : nullptr;
            auto* ActiveMode = Active ? Active->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* ActivePlayer = Active ? Cast<AFrontRoomsCampaignController>(Active->GetFirstPlayerController()) : nullptr;
            if (!ActiveMode || !ActivePlayer || !Viewport->Viewport) return {};
            if (!Active->URL.HasOption(TEXT("Retry")))
            {
                Test.AddError(TEXT("Launch Relay capture with the fixed campaign seed and ?Retry to pin the first title handoff."));
                return false;
            }

            const auto Key = [&](EInputEvent Action) {
                ActivePlayer->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::SpaceBar, Action, FPlatformTime::Cycles64()));
            };
            if (bReleaseTitle) { Key(IE_Released); bReleaseTitle = false; }
            auto* ActiveMap = ActiveMode->GetRuntimeWorld();
            auto* ActivePawn = Cast<AFrontRoomsProceduralPreviewCharacter>(ActivePlayer->GetPawn());
            if (!ActiveMap || !ActivePawn || ActivePlayer->GetViewTarget() != ActivePawn)
            {
                if (ActiveMode->IsAtTitle() && FPlatformTime::Seconds() >= NextTitleStart)
                {
                    Key(IE_Pressed);
                    bReleaseTitle = true;
                    NextTitleStart = FPlatformTime::Seconds() + .75;
                }
                return {};
            }
            if (++WarmFrames < 5) return {};
            const FVector JustInside = ActiveMap->GetEntranceWorldLocation() + ActiveMap->GetActorForwardVector() * 2.;
            if (!Test.TestEqual(TEXT("The production retry uses the same opening cell as the pinned pursuit"),
                CellAt(*ActiveMap, JustInside), FIntPoint(149, 66))) return false;
            World = Active;
            Player = ActivePlayer;
            Mode = ActiveMode;
            Map = ActiveMap;
            Pawn = ActivePawn;
            return PrepareEntrance();
        }

        bool Start()
        {
            if (bVerifyRetryTravel && !CanLoadRetryMap()) return false;
            Game = NewObject<UGameInstance>(GEngine);
            if (bVerifyRetryTravel)
            {
                Game->InitializeStandalone();
                World = Game->GetWorld();
            }
            else
            {
                World = UWorld::CreateWorld(EWorldType::Game, false);
                if (!World) return false;
                auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
                Context.OwningGameInstance = Game;
                Context.SetCurrentWorld(World);
                World->SetGameInstance(Game);
                Game->Init();
            }
            if (!Test.TestNotNull(TEXT("Transient campaign game world"), World)) return false;
            World->AddToRoot();

            FURL URL;
            URL.AddOption(TEXT("game=/Script/FrontRooms.FrontRoomsCampaignMode"));
            const FString SeedOption = FString::Printf(TEXT("Seed=%d"), CampaignSeed);
            URL.AddOption(*SeedOption);
            World->SetGameMode(URL);
            Mode = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
            if (!Test.TestNotNull(TEXT("Authoritative campaign mode owns the world"), Mode)) return false;
            World->InitializeActorsForPlay(URL);
            World->BeginPlay();

            auto* Local = NewObject<ULocalPlayer>(GEngine, GEngine->LocalPlayerClass);
            if (!Test.TestTrue(TEXT("Actual local campaign player registered"),
                Local && Game->AddLocalPlayer(Local, FPlatformUserId::CreateFromInternalId(0)) != INDEX_NONE)) return false;
            Player = World->SpawnActor<AFrontRoomsCampaignController>();
            if (!Test.TestNotNull(TEXT("Actual campaign player controller"), Player)) return false;
            Player->SetPlayer(Local);
            if (!Test.TestTrue(TEXT("The production title hands off control"), Mode->StartFromTitle(*Player))) return false;
            Map = Mode->GetRuntimeWorld();
            Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if (!Test.TestNotNull(TEXT("Campaign procedural world"), Map) ||
                !Test.TestNotNull(TEXT("Possessed campaign walker"), Pawn)) return false;
            return PrepareEntrance();
        }

        bool PrepareEntrance()
        {
            if (!Test.TestEqual(TEXT("Pinned campaign fixture seed"), Map->Seed, CampaignSeed)) return false;
            Test.TestFalse(TEXT("Retry is unavailable during live play"), Mode->TryAgain(*Player, false));

            const FVector Entrance = Map->GetEntranceWorldLocation();
            const FVector North = Map->GetActorForwardVector();
            Map->UpdateOpeningEntrance(Entrance - North * 130., .1f);
            Map->UpdateOpeningEntrance(Entrance - North * 90., .1f);
            for (int32 Index = 0; Index < 10; ++Index) Map->UpdateOpeningEntrance(Entrance - North * 45., .1f);
            for (int32 Index = 0; Index < 12; ++Index) Map->UpdateOpeningEntrance(Entrance + North * 410., .1f);
            if (!Test.TestTrue(TEXT("The authored entrance sealed"), Map->IsEntranceSealed())) return false;
            PlacePlayer(*Pawn, *Player, Entrance + North * 440., North);
            return true;
        }

        bool BeginCall()
        {
            Runtime = Map->GetRelay();
            const auto* Station = Map->GetOpeningStation();
            if (!Test.TestTrue(TEXT("Original first-call hold is armed"), Runtime && Runtime->ReadDirector().armed &&
                Runtime->ReadDirector().firstCallHeld && Station)) return false;
            if (!Test.TestTrue(TEXT("Taking the real stair key queues the first call"),
                TakeStationKey(*World, *Map, *Station) && Runtime->ReadDirector().hasQueuedDevice)) return false;
            if (!Test.TestTrue(TEXT("Original reception unlock releases onboarding"),
                OpenReception(*World, *Map, *Station) && Map->GetReception()->GetOnboardingSeconds() >= 180.f))
                return false;
            PolicyListener = Runtime->OnPolicyEvent.AddLambda([this](const Relay::Event& Event)
            {
                bCalled |= Event.kind == Relay::EventKind::Called;
                bDropped |= Event.kind == Relay::EventKind::PendingDropped;
            });
            Enter(EStage::Arrival);
            return true;
        }

        bool WaitForArrival()
        {
            if (!Runtime->IsReleased())
            {
                if (!bDropped && StageElapsed < 13.25f) return false;
                const auto& Director = Runtime->ReadDirector();
                Test.AddError(FString::Printf(TEXT("Relay first call did not release: called=%d dropped=%d phase=%d held=%d "
                    "sanctuary=%d pending=%.2fs onboarding=%.2fs player=%s"),
                    bCalled, bDropped, static_cast<int32>(Director.phase), Director.firstCallHeld, Director.inSanctuary,
                    Director.pendingTime, Map->GetReception()->GetOnboardingSeconds(), *Pawn->GetActorLocation().ToCompactString()));
                return true;
            }
            Test.TestTrue(TEXT("Real onboarding released the pending call"), bCalled && !Runtime->ReadDirector().firstCallHeld);
            for (TActorIterator<AFrontRoomsRelayActor> It(World); It; ++It)
                if (It->GetAttachParentActor() == Map && !It->IsHidden()) { Rig = *It; break; }
            if (!Test.TestNotNull(TEXT("Released imported campaign hunter"), Rig.Get())) return true;

            const auto Available = FindBargeApproach(*Map, Rig->GetActorLocation());
            if (!Test.TestTrue(TEXT("Generated topology places a free door near the live hunter"), Available.IsSet()))
                return true;
            Approach = Available.GetValue();
            if (bVerifyBrace) return !PrepareBrace();
            PlacePlayer(*Pawn, *Player, Approach.Feet, Approach.Forward);
            auto* Door = Approach.Door.Get();
            if (!Test.TestNotNull(TEXT("Barge target is still loaded"), Door)) return true;
            WatchBarge(*Door);
            if (!Test.TestTrue(TEXT("The ordinary body-contact path barges the generated door"),
                Map->TryBodyOpenDoor(Approach.Feet, Approach.Forward * 20., Approach.Forward, .04f, true, 1.f) == Door))
                return true;
            Enter(EStage::Crossing);
            return false;
        }

        void SendBraceWalk(EInputEvent Event) const
        {
            const auto* View = GEngine ? GEngine->GameViewport.Get() : nullptr;
            if (View && View->Viewport && Player)
                Player->InputKey(FInputKeyEventArgs(View->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::W, Event, FPlatformTime::Cycles64()));
        }

        bool PrepareBrace()
        {
            auto* Door = Approach.Door.Get();
            if (!Door || !Test.TestTrue(TEXT("Actual game uses Body Doors"), Map->bBodyDoors && Runtime->IsReleased())) return false;
            const FTransform Frame = Door->GetActorTransform();
            // Pin the real hunter's opening stance. The test calls the ordinary OPEN entry once;
            // the world's native ticks alone own the leaf sweep, timed escalation, blows and capture.
            const FVector RelayFeet = Frame.TransformPosition(FVector(50., Approach.Side * 110., 0.));
            Rig->SetActorLocationAndRotation(RelayFeet, (Approach.Forward).Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
            BraceSide = -Approach.Side;
            const auto Pose = FrontRoomsCampaignFloorTestAccess::GroundAt(*Pawn,
                Frame.TransformPosition(FVector(61., BraceSide * 105., 0.)));
            if (!Test.TestTrue(TEXT("The authentic doorway has grounded room on the leaf side"), Pose.IsSet())) return false;
            const FVector LookAt = Pose->Eye + Frame.TransformVectorNoScale(FVector(0., -BraceSide, 0.));
            if (!FrontRoomsCampaignFloorTestAccess::Place(*Pawn, *Player, *Pose, LookAt)) return false;
            if (!Test.TestTrue(TEXT("The real Relay can initiate a free leaf's normal OPEN"), Door->OpenAjarForRelay(RelayFeet))) return false;
            DoorCountBeforeBrace = Map->GetCaughtRunStats().DoorsBroken;
            bBraceWalkHeld = true;
            SendBraceWalk(IE_Pressed);
            Enter(EStage::BraceDoor);
            return true;
        }

        bool VerifyBrace()
        {
            auto* Door = Approach.Door.Get();
            if (!Test.TestNotNull(TEXT("The braced original edge remains streamed"), Door)) return true;
            const FTransform Frame = Door->GetActorTransform();
            const auto Local = Frame.InverseTransformPosition(Pawn->GetActorLocation());
            if (bBraceWalkHeld && Local.Y * BraceSide <= 67.)
            {
                bBraceWalkHeld = false;
                SendBraceWalk(IE_Released);
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                bBraceBegan = true;
            }
            if (FFrontRoomsRelayBraceTestAccess::BreakingDoor(*Map) == Door && SawBreakAt < 0.f)
            {
                SawBreakAt = StageElapsed;
                if (!Test.TestTrue(TEXT("The body blocks this non-passable leaf before the .6-second escalation"),
                    bBraceBegan && Door->IsBracedAgainstRelay() && SawBreakAt >= .6f && !Door->IsPassable())) return true;
                if (bLeaveBeforeThrow)
                {
                    const auto Clear = FrontRoomsCampaignFloorTestAccess::GroundAt(*Pawn,
                        Frame.TransformPosition(FVector(60., BraceSide * 220., 0.)));
                    if (!Test.TestTrue(TEXT("A grounded test pose clears the same leaf before its throw"), Clear.IsSet())) return true;
                    if (!FrontRoomsCampaignFloorTestAccess::Place(*Pawn, *Player, *Clear, Clear->Eye - Approach.Forward)) return true;
                }
            }
            if (Map->IsRelayCaught() || (bLeaveBeforeThrow && Door->IsBroken() && Door->GetDoorMotion() != EFrontRoomsDoorMotion::BreakThrow))
            {
                Test.TestTrue(TEXT("The active player brace started the real damage cycle exactly once"), SawBreakAt >= .6f &&
                    Door->IsBroken() && Map->GetCaughtRunStats().DoorsBroken == DoorCountBeforeBrace + 1);
                Test.TestEqual(TEXT("Only a player's real obstruction in the throw catches"),
                    Door->WasRelayThrowStoppedByPlayer(), !bLeaveBeforeThrow);
                Test.TestEqual(TEXT("Only the player who stays against the throw is caught"), Map->IsRelayCaught(), !bLeaveBeforeThrow);
                Test.AddInfo(FString::Printf(TEXT("Relay brace at %.3f s, stop=%d, caught=%d, door angle %.2f deg."),
                    SawBreakAt, Door->WasRelayThrowStoppedByPlayer(), Map->IsRelayCaught(), Door->GetDoorOpenAngle()));
                return true;
            }
            if (StageElapsed < 8.f) return false;
            Test.AddError(FString::Printf(TEXT("Relay brace timed out: walk=%d location=%s angle=%.2f motion=%d braced=%d brokeAt=%.3f."),
                bBraceBegan, *Local.ToCompactString(), Door->GetDoorOpenAngle(), int32(Door->GetDoorMotion()),
                Door->IsBracedAgainstRelay(), SawBreakAt));
            return true;
        }

        void WatchBarge(AFrontRoomsStreamedDoor& Door)
        {
            const auto Edge = Door.GetEdgeKey();
            const FVector Local((Edge.Cell.Y + (Edge.bNorth ? 1. : .5)) * CellCm,
                (Edge.Cell.X + (Edge.bNorth ? .5 : 1.)) * CellCm, 0.);
            const FVector Crossing = Map->GetActorTransform().TransformPosition(Local);

            // Body contact starts the swing. Its noise is reported on the first physical door-motion sample.
            BargeCueListener = Door.OnDoorCue.AddLambda([this](const AFrontRoomsStreamedDoor&, const FFrontRoomsDoorCue& Cue)
            {
                if (Cue.Kind == EFrontRoomsDoorCue::OpenStarted && Cue.bPlayerAction && Cue.bFast) ++BargeCues;
            });
            BargeNoiseListener = Runtime->OnNoiseReported.AddLambda([this, Crossing](const FFrontRoomsRelayNoise& Event)
            {
                if (!Event.Position.Equals(Crossing, .01)) return;
                BargeNoise = Event;
                ++BargeReports;
            });
        }

        void StopWatchingBarge()
        {
            if (auto* Door = Approach.Door.Get(); Door && BargeCueListener.IsValid())
                Door->OnDoorCue.Remove(BargeCueListener);
            if (Runtime && BargeNoiseListener.IsValid())
                Runtime->OnNoiseReported.Remove(BargeNoiseListener);
            BargeCueListener.Reset();
            BargeNoiseListener.Reset();
        }

        void VerifyBarge()
        {
            StopWatchingBarge();
            Test.TestEqual(TEXT("Player barge emits one physical swing-start cue"), BargeCues, 1);
            Test.TestEqual(TEXT("The generated crossing reports one acoustic event"), BargeReports, 1);
            if (!BargeNoise || BargeNoise->Hearing.result == Relay::Hearing::Heard) return;
            const auto& Hearing = BargeNoise->Hearing;
            Test.AddError(FString::Printf(TEXT("Relay did not hear the barge at %s: result=%d route=%.2fm "
                "range=%.2fm openingCost=%.2fm source=(%d,%d)"),
                *BargeNoise->Position.ToCompactString(), static_cast<int32>(Hearing.result), Hearing.route.metres,
                Hearing.range, Hearing.route.openingCost, Hearing.sourceCell.x, Hearing.sourceCell.y));
        }

        void ObservePursuit()
        {
            bSaw |= Runtime->ReadSight().bRelaySeesPlayer;
            bChase |= Runtime->ReadRigFrame().State == EFrontRoomsRelayRigState::Chase;
            if (const auto* Look = World->GetSubsystem<UFrontRoomsWarnLookSubsystem>(); Look && !Map->IsRelayCaught())
                TubeSeen = Look->IsShown() ? Look->LastRecord().Tube : 0.f;
        }

        bool CrossDoor()
        {
            ObservePursuit();
            const auto* Door = Approach.Door.Get();
            const bool bCrossed = Door && Door->IsPassable() &&
                Door->GetActorTransform().InverseTransformPosition(Pawn->GetActorLocation()).Y * Approach.Side < -30.;
            if (!bCrossed && StageElapsed < 2.5f && !Map->IsRelayCaught()) return false;
            VerifyBarge();
            if (!Test.TestTrue(TEXT("The possessed player physically crossed the barged leaf"), bCrossed)) return true;

            if (!Map->IsRelayCaught() && !Test.TestTrue(TEXT("Real scene has a clear non-contact spotting pose"),
                Rig.IsValid() && PlaceInRealSight(*World, *Rig, *Pawn, *Player))) return true;
            Enter(EStage::Pursuit);
            return false;
        }

        bool OpenSafeExit()
        {
            const auto* Stair = Map->GetOutgoingStair();
            auto* Gate = Map->GetExitInteraction();
            if (!Test.TestTrue(TEXT("The real chase reached a campaign with a loaded stair key"),
                Stair && Gate && Gate->HasStairKey() && Rig.IsValid())) return false;
            const FVector Front = Stair->ToWorld({0.f, 0.f, -.80f});
            if (!Test.TestTrue(TEXT("Build the generated EXIT approach before the chase enters it"),
                Map->RefreshAtWorldLocation(Front))) return false;
            auto* Door = Map->FindLoadedDoor(Map->GetExitDoorEdge());
            if (!Test.TestNotNull(TEXT("Generated map-side EXIT door"), Door)) return false;
            const FVector Axis = (Stair->ToWorld({0.f, 0.f, 1.f}) - Stair->ToWorld({0.f, 0.f, 0.f})).GetSafeNormal2D();
            const FVector Leaf = Door->GetActorTransform().TransformPosition(FVector(55, 0, 110));
            const FVector Eye = Leaf - Axis * 102.f + FVector::UpVector * 45.f;
            const FHitResult Lock = Aim(*World, Eye, Leaf);
            if (!Test.TestTrue(TEXT("Use the ordinary EXIT lock and turn the collected key"),
                Lock.GetActor() == Door && Gate->HandleUse(nullptr, Eye, Lock))) return false;
            // The original gives a turn up while the pursuer has the player (FrontRoomsDoorShot.Tick). It is made in a moment when it has not.
            const FFrontRoomsRelayRigFrame Chasing = Runtime->ReadRigFrame();
            FFrontRoomsRelayRigFrame Unaware = Chasing;
            Unaware.bLockedOn = false;
            Unaware.Spotting = 0.f;
            if (Chasing.bLockedOn)
            {
                Gate->TickPlayer(nullptr, 1.55f);
                Test.TestTrue(TEXT("Under the pursuer's eyes the key does not turn"), !Gate->IsUnlockInProgress() && !Gate->IsUnlocked());
                Runtime->UpdateRig(Unaware);
                if (!Test.TestTrue(TEXT("Out of its sight the lock takes the key again"), Gate->HandleUse(nullptr, Eye, Lock))) return false;
            }
            Runtime->UpdateRig(Unaware);
            Gate->TickPlayer(nullptr, 1.55f);
            Runtime->UpdateRig(Chasing);

            const FTransform Hinge = Door->GetActorTransform();
            const double Side = Hinge.InverseTransformPosition(Front).Y > 0. ? 1. : -1.;
            const FVector PushFeet = Hinge.TransformPosition(FVector(50, Side * 40, 0));
            const FVector PushMotion = Hinge.TransformVectorNoScale(FVector(0, -Side * 25, 0));
            if (!Test.TestTrue(TEXT("The player opens the unlocked leaf from the map side"),
                Gate->IsUnlocked() && Door->TryBodyOpen(PushFeet, PushMotion, .10f, false, 1.f))) return false;
            for (int32 Frame = 0; Frame < 240 && Door->GetDoorMotion() != EFrontRoomsDoorMotion::Rest; ++Frame)
                Door->AdvanceMotion(1.f / 60.f);
            if (!Test.TestTrue(TEXT("The EXIT is passable before the sanctuary crossing"), Door->IsPassable())) return false;

            SafeExitDoor = Door;
            SafeExitStand = Stair->ToWorld({0.f, 0.f, -.45f});
            SafeExitFacing = Axis;
            Rig->SetActorLocationAndRotation(Front, Axis.Rotation(), false, nullptr, ETeleportType::TeleportPhysics);
            PlacePlayer(*Pawn, *Player, Stair->ToWorld({.70f, 0.f, 1.42f}), Axis);
            Map->UpdateWalkableStair(*Pawn, Step);
            if (!Test.TestTrue(TEXT("The native stair defers sealing on the live chase's first sanctuary frame"),
                Map->ShouldDeferExitSeal() && Door->IsPassable() && !Door->IsOpeningLocked())) return false;
            Enter(EStage::SafeExit);
            return true;
        }

        bool VerifySafeExit()
        {
            if (Map->GetOpeningFloor() > 1)
            {
                Test.TestTrue(TEXT("The Relay faced the authored 45 cm stop point before the stair could advance"),
                    bStoppedAtExit && StageElapsed >= 1.2f);
                Test.TestFalse(TEXT("Sanctuary entry stayed out of the caught state"), Map->IsRelayCaught());
                Test.AddInfo(FString::Printf(TEXT("SAFE EXIT: live chase released floor 1 after %.2f seconds."), StageElapsed));
                return true;
            }
            if (StageElapsed > 10.f)
            {
                Test.AddError(TEXT("The safe-door beat never released the ordinary stair seal."));
                return true;
            }
            if (!Rig.IsValid()) return false;
            const auto& Frame = Runtime->ReadRigFrame();
            const bool bAtStand = FVector::Dist2D(Frame.Feet, SafeExitStand) < 12.f &&
                FVector::DotProduct(Frame.BodyForward.GetSafeNormal2D(), SafeExitFacing) > .985f;
            bStoppedAtExit |= Map->ShouldDeferExitSeal() && bAtStand && Frame.State == EFrontRoomsRelayRigState::Hunt;
            if (bStoppedAtExit && StageElapsed < 1.20f)
            {
                const auto* Door = SafeExitDoor.Get();
                Test.TestTrue(TEXT("The leaf remains passable throughout the safe-door stop"),
                    Door && Door->IsPassable() && Map->ShouldDeferExitSeal());
            }
            return false;
        }

        bool WaitForCatch()
        {
            ObservePursuit();
            if (bRealViewport && bChase)
            {
                const auto* View = GEngine->GameViewport.Get();
                if (View && !Audit.Ready(Test, *View, TEXT("campaign-relay-pursuit"), Map->Seed, 0)) return false;
            }
            if (bVerifySafeExit && Runtime->ReadRigFrame().State == EFrontRoomsRelayRigState::Chase)
                return !OpenSafeExit();
            if (!Map->IsRelayCaught() && StageElapsed < 6.f) return false;
            if (!Test.TestTrue(TEXT("Real sight leads to chase and capture under production ticks"),
                bSaw && bChase && Map->IsRelayCaught())) return true;
            const auto Run=Map->GetCaughtRunStats();
            Test.TestTrue(TEXT("The live caught snapshot records the active floor, elapsed time and visited zones"),
                Run.Floor==1 && Run.Seconds>0 && Run.ZonesVisited>0);
            Test.TestTrue(TEXT("Caught state freezes the player and world through campaign mode"),
                Player->IsMoveInputIgnored() && Player->IsLookInputIgnored() && Player->IsPaused());
            if (const auto* Television = UFrontRoomsCaughtTv::Get(World); Television && Television->IsOn())
            {
                const float Tube = Television->ReadForTest().TubeBefore;
                Test.TestEqual(TEXT("The television takes the picture as far as the look had bent it"), Tube, TubeSeen, .05f);
                Test.AddInfo(FString::Printf(TEXT("The picture lay %.2f of the way on its pane at the catch"), Tube));
            }
            if (bRealViewport) return true;
            if (!Test.TestTrue(TEXT("Real campaign retry is accepted after capture"), Mode->TryAgain(*Player, false))) return true;
            const auto* Context = GEngine->GetWorldContextFromWorld(World);
            if (!Test.TestNotNull(TEXT("Real campaign travel world context"), Context)) return true;
            const FURL Retry(nullptr, *Context->TravelURL, TRAVEL_Absolute);
            const bool bRequested = Test.TestTrue(TEXT("Retry requests the real campaign map with its fixed seed and retry option"),
                Retry.Map == CampaignMap && Retry.HasOption(TEXT("Retry")) &&
                FString(Retry.GetOption(TEXT("Seed="), TEXT(""))) == FString::FromInt(CampaignSeed));
            Test.TestFalse(TEXT("Retry releases the caught pause"), Player->IsPaused());
            if (!bRequested || !bVerifyRetryTravel) return true;

            Test.TestTrue(TEXT("The old run actually took both keys, unlocked reception and filed its phone plan"),
                Map->GetReception()->IsKeyTaken() && Map->GetReception()->IsUnlocked() &&
                Map->GetExitInteraction()->HasStairKey() && Map->GetPhone()->GetRecords().FindDocument(StationPlanId));
            Test.TestEqual(TEXT("The frozen run records both actually picked-up keys"),Map->GetCaughtRunStats().KeysTaken,2);
            PreviousPlan = Map->GetOpeningPlanHash();
            Enter(EStage::Reload);
            return false;
        }

        bool LoadRetry()
        {
            if (!CanLoadRetryMap()) return false;
            auto* Context = Game->GetWorldContext();
            if (!Test.TestTrue(TEXT("Pending travel belongs only to the fixture's game instance"),
                Context && Context->World() == World && Context->OwningGameInstance == Game && !Context->TravelURL.IsEmpty()))
                return false;

            Runtime->OnPolicyEvent.Remove(PolicyListener);
            PolicyListener.Reset();
            Runtime = nullptr;
            StopWatchingBarge();
            Mode = nullptr;
            Player = nullptr;
            Map = nullptr;
            Pawn = nullptr;
            const TWeakObjectPtr<UWorld> OldWorld(World);
            UWorld* PreviousGlobal = GWorld;
            const TWeakObjectPtr<UWorld> RestoreGlobal(PreviousGlobal);
            ON_SCOPE_EXIT { GWorld = RestoreGlobal.Get(); };
            GEngine->TickWorldTravel(*Context, Step);
            World = Context->World();
            if (!Test.TestTrue(TEXT("Normal engine travel loaded a different world from the real campaign package"),
                World && World != OldWorld.Get() && World->GetGameInstance() == Game && Context->LastURL.Map == CampaignMap))
                return false;

            Mode = World->GetAuthGameMode<AFrontRoomsCampaignMode>();
            const auto* Local = Game->GetFirstGamePlayer();
            Player = Local ? Cast<AFrontRoomsCampaignController>(Local->PlayerController) : nullptr;
            if (!Test.TestNotNull(TEXT("Reload creates the saved map's actual campaign mode"), Mode) ||
                !Test.TestNotNull(TEXT("Reload respawns the local player's campaign controller"), Player)) return false;

            TActorIterator<AFrontRoomsTitleCamera> Title(World);
            Test.TestTrue(TEXT("The reloaded campaign creates a fresh title before entering play"),
                Title && Title->FindHandoff() && Mode->GetRuntimeWorld() == nullptr);
            if (Title) RetryInitialTitleEye = Title->GetCrawlEye();
            Test.TestEqual(TEXT("Reloaded title retained the fixed seed"), Mode->PreviewSeed, CampaignSeed);
            Enter(EStage::Restart);
            return true;
        }

        bool WaitForRestart()
        {
            // Campaign HandleStartingNewPlayer schedules its own retry handoff. The fixture does not start it.
            auto* CurrentMap = Mode->GetRuntimeWorld();
            auto* CurrentPawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn());
            if ((!CurrentMap || !CurrentPawn) && StageElapsed < 2.f) return false;
            if (!Test.TestNotNull(TEXT("Retry hands off to a fresh playing runtime"), CurrentMap) ||
                !Test.TestNotNull(TEXT("The reloaded player possesses a real walker"), CurrentPawn)) return true;
            Map = CurrentMap;
            Pawn = CurrentPawn;
            Test.TestEqual(TEXT("Retry world retained the fixed seed"), Map->Seed, CampaignSeed);
            Test.TestEqual(TEXT("Retry generation retained the floor seed"), Map->GetOpeningFloorSeed(), CampaignSeed);
            Test.TestEqual(TEXT("Retry begins on floor one"), Map->GetOpeningFloor(), 1);
            Test.TestEqual(TEXT("Retry regenerated the same authored opening plan"), Map->GetOpeningPlanHash(), PreviousPlan);
            Test.TestFalse(TEXT("The new title entrance has not yet been sealed"), Map->IsEntranceSealed());

            const FVector Expected = Map->GetPreviewSpawnWorldLocation();
            const FVector Actual = Pawn->GetActorLocation();
            Test.TestTrue(TEXT("Retry hands off before the title camera crawls"),
                FVector::DistSquared2D(Expected, RetryInitialTitleEye) <= FMath::Square(.1));
            const auto& Floor = Pawn->GetCharacterMovement()->CurrentFloor;
            const double FloorZ = Floor.HitResult.ImpactPoint.Z;
            const double Clearance = Actual.Z - FloorZ - Pawn->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            Test.AddInfo(FString::Printf(TEXT("Retry title spawn %s, pawn %s, floor Z %.3f cm, walking clearance %.3f cm"),
                *Expected.ToCompactString(), *Actual.ToCompactString(), FloorZ, Clearance));
            Test.TestTrue(TEXT("Retry keeps the authored title handoff's horizontal pose"),
                FVector::DistSquared2D(Expected, Actual) <= FMath::Square(.1));
            // A tick can settle the capsule before the test observes it. Check the engine's native walking clearance.
            const bool bStanding = Floor.IsWalkableFloor() &&
                Clearance >= UCharacterMovementComponent::MIN_FLOOR_DIST - .1 &&
                Clearance <= UCharacterMovementComponent::MAX_FLOOR_DIST + .1;
            Test.TestTrue(TEXT("Retry height matches the handoff or the native walking clearance"),
                FMath::IsNearlyEqual(Actual.Z, Expected.Z, .1) || bStanding);

            const auto* Reception = Map->GetReception();
            const auto* Exit = Map->GetExitInteraction();
            const auto* Phone = Map->GetPhone();
            const auto* FreshRelay = Map->GetRelay();
            Test.TestTrue(TEXT("New run has both keys uncollected and both authored locks closed"),
                Reception && !Reception->IsKeyTaken() && !Reception->HasKey() && !Reception->IsUnlocked() &&
                Exit && Exit->HasFloorKeyRule() && !Exit->HasStairKey() && !Exit->IsUnlocked());
            const auto FreshStats=Map->GetCaughtRunStats();
            Test.TestTrue(TEXT("Retry clears both run-long key and break counters"),FreshStats.KeysTaken==0 && FreshStats.DoorsBroken==0);
            Test.TestTrue(TEXT("Phone has its original charge, is away and has no old run records"),
                Phone && Phone->IsActive() && Phone->GetPose() == EFrontRoomsPhonePose::Away &&
                !Phone->HasCharger() && !Phone->IsReaderOpen() && Phone->GetRecords().List(false).IsEmpty() &&
                !Phone->GetRecords().FindDocument(StationPlanId) && FMath::IsNearlyEqual(Phone->GetCharge01(),
                    UFrontRoomsPlayerPhoneComponent::StartSeconds / UFrontRoomsPlayerPhoneComponent::FullSeconds));
            Test.TestTrue(TEXT("Old Relay is gone and the new director waits unarmed with no queued calls"),
                FreshRelay && !FreshRelay->ReadDirector().armed && !FreshRelay->ReadDirector().pending &&
                !FreshRelay->ReadDirector().hasQueuedDevice && !FreshRelay->IsReleased() && !Map->IsRelayCaught() &&
                !TActorIterator<AFrontRoomsRelayActor>(World));
            Test.TestTrue(TEXT("Reloaded campaign restores move/look input and world time"),
                !Player->IsMoveInputIgnored() && !Player->IsLookInputIgnored() && !Player->IsPaused());
            RetryInputStart = Pawn->GetActorLocation();
            InputRetryWalk(IE_Pressed);
            Enter(EStage::RetryInput);
            return false;
        }

        bool VerifyRetryInput()
        {
            const bool bWalked = FVector::DistSquared2D(Pawn->GetActorLocation(), RetryInputStart) > FMath::Square(10.);
            if (!bWalked && StageElapsed < .75f) return false;
            InputRetryWalk(IE_Released);
            Test.TestTrue(TEXT("Real W input moves the new pawn from the retry title room"), bWalked);
            if (bWalked) Test.AddInfo(FString::Printf(TEXT("Campaign retry travelled, handed off seed %d and moved %.1f cm"),
                Map->Seed, FVector::Dist2D(Pawn->GetActorLocation(), RetryInputStart)));
            return true;
        }

        void InputRetryWalk(EInputEvent Event) const
        {
            const FInputDeviceId Device = FInputDeviceId::CreateFromInternalId(0);
            Player->InputKey(FInputKeyEventArgs(nullptr, Device, EKeys::W, Event, FPlatformTime::Cycles64()));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayCampaignPursuitTest, "FrontRooms.Relay.CampaignPursuit",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayCampaignPursuitTest::RunTest(const FString& Parameters)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCampaignPursuitRun(*this));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayCampaignSafeExitTest, "FrontRooms.Relay.SafeDoor",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayCampaignSafeExitTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCampaignPursuitRun(*this, true));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayViewportAuditTest, "FrontRooms.Visual.Play.RelayPursuit",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsRelayViewportAuditTest::RunTest(const FString&)
{
    const bool bThreat = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestThreatReadout"));
    if (bThreat)
    {
        const auto Language = FrontRoomsPhoneText::Language();
        const auto* Branch = GConfig ? GConfig->FindBranch(FName(*GGameUserSettingsIni), GGameUserSettingsIni) : nullptr;
        const FString Settings = Branch ? FPaths::ConvertRelativePathToFull(Branch->IniPath) : FString();
        const FString Name = FPaths::GetCleanFilename(Settings);
        FString Requested;
        FParse::Value(FCommandLine::Get(), TEXT("GameUserSettingsINI="), Requested);
        if (!Branch || Requested.IsEmpty() || !FPaths::IsSamePath(Settings, FPaths::ConvertRelativePathToFull(Requested)) ||
            !FPaths::IsUnderDirectory(Settings, FPaths::ConvertRelativePathToFull(FPaths::ProjectUserDir())) ||
            !Name.StartsWith(TEXT("FrontRoomsThreat-")) || !Name.EndsWith(TEXT(".ini")))
        {
            AddError(TEXT("Threat proof requires a fresh FrontRoomsThreat-<id>.ini supplied by -GameUserSettingsINI under -UserDir."));
            return false;
        }
        if (Language != TEXT("en") && Language != TEXT("zh-Hans"))
        {
            AddError(TEXT("Threat proof requires -frLanguage=en or -frLanguage=zh-Hans."));
            return false;
        }
    }
    ADD_LATENT_AUTOMATION_COMMAND(FCampaignPursuitRun(*this, false, true, false, bThreat));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayBracePlay, "FrontRooms.Relay.BodyBrace.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsRelayBracePlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCampaignPursuitRun(*this, false, true, true));
    return true;
}

#endif
