#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCampaignFloorTestAccess.h"
#include "FrontRoomsPhoneChargerShot.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStairReceptacle.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsTouchHud.h"
#include "FrontRoomsViewportAudit.h"
#include "FrontRoomsWaitingPrintArt.h"
#include "Containers/ArrayView.h"

#include "Camera/CameraComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/SplineMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GenericPlatform/GenericApplicationMessageHandler.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
enum class EChargerEvidence { Card, Station, Stair };

bool VerifyB1WaitingPrints(FAutomationTestBase& Test, const AFrontRoomsProceduralWorld& Map,
    const FFrontRoomsStationEnvironment& Station)
{
    using namespace FrontRoomsWaitingPrintArt;
    const FString Language = FrontRoomsPhoneText::Language();
    const auto Verify = [&](const TCHAR* Kit, FName SlotName, int32 Slot, const TCHAR* StockPath,
        const FSoftObjectPath& LocalizedPath, TConstArrayView<FSoftObjectPath> SourcePaths, FSoftObjectPath Shared = {})
    {
        const FString MeshPath = FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s_%s_LOD0.%s_%s_LOD0"), Kit, Kit, Kit, Kit, Kit);
        const UStaticMeshComponent* Mounted = nullptr;
        int32 Count = 0;
        for (const auto& Entry : Station.Components)
        {
            const auto* Part = Cast<UStaticMeshComponent>(Entry.Get());
            const UStaticMesh* Mesh = Part ? Part->GetStaticMesh().Get() : nullptr;
            if (Mesh && Mesh->GetPathName() == MeshPath)
            {
                Mounted = Part;
                ++Count;
            }
        }
        if (!Test.TestTrue(FString::Printf(TEXT("Real B1 Waiting draws one original %s LOD0"), Kit),
            Count == 1 && Mounted->GetOwner() == &Map && Mounted->IsRegistered() && Mounted->ShouldRender())) return false;
        const auto& StockSlots = Mounted->GetStaticMesh()->GetStaticMaterials();
        const auto* Material = Mounted->GetMaterial(Slot);
        if (!Test.TestTrue(FString::Printf(TEXT("B1 %s uses the localized material in its exact authored slot"), Kit),
            StockSlots.IsValidIndex(Slot) && Mounted->GetMaterialIndex(SlotName) == Slot &&
            GetPathNameSafe(StockSlots[Slot].MaterialInterface.Get()) == StockPath &&
            GetPathNameSafe(Material) == LocalizedPath.ToString())) return false;

        TArray<UTexture*> Textures;
        Material->GetUsedTextures(Textures);
        bool bExpected = true;
        for (const auto& Source : SourcePaths)
            bExpected &= Test.TestTrue(FString::Printf(TEXT("B1 %s references non-streamed source %s"), Kit, *Source.ToString()),
                Textures.ContainsByPredicate([&](const UTexture* Texture) {
                    return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == Source;
                }));
        if (Shared.IsValid())
            bExpected &= Test.TestTrue(FString::Printf(TEXT("B1 %s retains shared stock %s"), Kit, *Shared.ToString()),
                Textures.ContainsByPredicate([&](const UTexture* Texture) {
                    return Texture && FSoftObjectPath(Texture) == Shared;
                }));
        return bExpected;
    };

    const FSoftObjectPath Sign[] = {
        NoSmoking::TexturePath(Language, 0), NoSmoking::TexturePath(Language, 1), NoSmoking::TexturePath(Language, 2)
    };
    const FSoftObjectPath Cover[] = {Magazine::TexturePath(Language, 0)};
    const FSoftObjectPath MacroWear(TEXT("/Game/FrontRooms/UnityImported/Textures/MacroWear_M.MacroWear_M"));
    const bool bSign = Verify(TEXT("Kit_SignNoSmoking"), NoSmoking::SlotName, 0, NoSmoking::EnglishMaterialPath,
        NoSmoking::MaterialPath(Language), Sign);
    const bool bCover = Verify(TEXT("Kit_MagazineRack"), Magazine::SlotName, 1, Magazine::EnglishMaterialPath,
        Magazine::MaterialPath(Language), Cover, MacroWear);
    return bSign && bCover;
}

class FChargerSourceRun final : public IAutomationLatentCommand
{
public:
    explicit FChargerSourceRun(FAutomationTestBase& InTest, EChargerEvidence Scope=EChargerEvidence::Card,
        IConsoleVariable* InTouchPreview=nullptr)
        : Test(InTest), Deadline(FPlatformTime::Seconds() + (Scope==EChargerEvidence::Card ? 85. : 165.)), Evidence(Scope),
          TouchPreview(InTouchPreview), PreviousTouchPreview(TouchPreview ? TouchPreview->GetInt() : 0)
    {
        if (TouchPreview) TouchPreview->Set(0, ECVF_SetByCode);
        if (Evidence!=EChargerEvidence::Card)
        {
            FApp::SetFixedDeltaTime(1./30.);
            FApp::SetUseFixedTimeStep(true);
        }
    }

    ~FChargerSourceRun() override
    {
        if (TouchPreview) TouchPreview->Set(PreviousTouchPreview, ECVF_SetByCode);
        if (bUseDown) Key(EKeys::E, IE_Released);
        if (bStartDown) Key(EKeys::SpaceBar, IE_Released);
        if (bWalking) Key(EKeys::W, IE_Released);
        if (auto* Phone=ChargingPhone.Get())
        {
            Phone->OnChargeFull.Remove(ChargedHandle);
            Phone->OnUndocked.Remove(UndockedHandle);
        }
        if (Evidence!=EChargerEvidence::Card)
        {
            FApp::SetUseFixedTimeStep(bPreviousFixed);
            FApp::SetFixedDeltaTime(PreviousDelta);
        }
    }

    bool Update() override
    {
        auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
        auto* World = Viewport ? Viewport->GetWorld() : nullptr;
        auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        auto* Controller = World ? World->GetFirstPlayerController() : nullptr;
        const double Now = FPlatformTime::Seconds();
        if (Now >= Deadline)
        {
            Test.AddError(FString::Printf(TEXT("Live charger-card timed out at step %d, B1 route phase %d, approach %d."),
                int32(Stage),LowerFloor.GetPhase(),CandidateIndex));
            return true;
        }
        if (!Mode || !Controller || !Viewport->Viewport) return false;
        Player = Controller;
        if (bStartDown)
        {
            Key(EKeys::SpaceBar, IE_Released);
            bStartDown = false;
        }
        if (bUseDown)
        {
            Key(EKeys::E, IE_Released);
            bUseDown = false;
        }
        auto* Map = Mode->GetRuntimeWorld();
        auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Controller->GetPawn());
        auto* Phone = Map ? Map->GetPhone() : nullptr;
        // The pickup shot holds world phone use until E closes it, but the fixture must still observe the shot and its card.
        const bool bNeedsLiveAim = Stage==EStage::Handoff || Stage==EStage::Descend || Stage==EStage::Aim;
        if (!Pawn || !Phone || Mode->IsAtTitle() || !PhoneInHand.Ready(*Map) || (bNeedsLiveAim && !Phone->IsLiveForPhone()))
        {
            if (Mode->IsAtTitle() && Now >= NextTitlePress)
            {
                Key(EKeys::SpaceBar, IE_Pressed);
                bStartDown = true;
                NextTitlePress = Now + .75;
            }
            return false;
        }
        const int32 FloorNumber = Map->GetOpeningFloor();
        const auto* Floor = Phone->GetRecords().Floor(FloorNumber);
        const auto* Card = Phone->GetRecords().FindDocument(TEXT("paper:charger_card"));
        auto* Shot = Pawn->FindComponentByClass<UFrontRoomsPhoneChargerShotComponent>();
        if (!Test.TestNotNull(TEXT("The live Pawn owns the production charger shot"), Shot)) return true;
        switch (Stage)
        {
        case EStage::Handoff:
            if (Controller->IsMoveInputIgnored() || ++HandoffFrames <= 3) return false;
            if (!Test.TestEqual(TEXT("Fixed campaign seed"), Map->Seed, 20656951) ||
                !Test.TestEqual(TEXT("Entry is LEVEL 0"),FloorNumber,1) ||
                !Test.TestFalse(TEXT("No fake pre-acquired charger"),Phone->HasCharger())) return true;
            if (const auto* Station=Map->GetOpeningStation();
                !Test.TestTrue(TEXT("Original LEVEL 0 reception has no phone charging set"),
                    Station && !Station->ChargerPresentation.IsValid())) return true;
            Stage=EStage::Descend;
            return false;
        case EStage::Descend:
        {
            const auto Progress=LowerFloor.Update(Test,*Map,*Pawn,*Controller,*Viewport);
            if (Progress==EProgress::Failed) return true;
            if (Progress==EProgress::Waiting) return false;
            const auto* Station=Map->GetOpeningStation();
            if (!Test.TestTrue(TEXT("The normal B1 station mounts the original charging set"),
                FloorNumber==2 && Station && Station->ChargerPresentation.IsValid() && !Phone->HasCharger() &&
                Map->RefreshAtWorldLocation(Station->ChargerAimPoint))) return true;
            if (Evidence == EChargerEvidence::Card && FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestB1WaitingPrints")) &&
                !VerifyB1WaitingPrints(Test, *Map, *Station)) return true;
            if (!Aim(*Map,*Pawn)) return true;
            Stage=EStage::Aim;
            return false;
        }
        case EStage::Aim:
        {
            const bool bInRoom=Floor && Floor->CurrentRoom && Floor->RoomNames.FindRef(*Floor->CurrentRoom)==TEXT("SECURITY DESK");
            const bool bAtRest=Pawn->GetCharacterMovement()->IsMovingOnGround() && Pawn->GetVelocity().SizeSquared()<16. &&
                !Controller->IsMoveInputIgnored() && !Phone->IsRaised();
            if (!bInRoom || !bAtRest || !FindCharger(*Phone,*Pawn))
            {
                StableAimFrames=0;
                if (++AimFrames<16) return false;
                ReportUse(*Map,*Pawn,*Phone,Floor,TEXT("Camera did not settle on the B1 charger"));
                if (!Aim(*Map,*Pawn)) return true;
                return false;
            }
            if (++StableAimFrames<3) return false;
            if (Evidence == EChargerEvidence::Card && !Audit.Ready(Test, *Viewport, TEXT("charger-card-desk"), Map->Seed)) return false;
            if (TouchPreview && !bTouchHudVerified)
            {
                TouchPreview->Set(1, ECVF_SetByCode);
                if (!Test.TestTrue(TEXT("Viewport touch selects the handset HUD after the desktop capture"),
                    TouchPreview->GetInt() != 0 && TapNeutralStick(*Viewport))) return true;
                TouchHudDeadline = Now + 5.;
                Stage = EStage::TouchHud;
                return false;
            }
            StationRoom = *Floor->CurrentRoom;
            if (!Test.TestTrue(TEXT("The card and the map mark both start unfiled"), !Card && CountMarks(*Floor) == 0))
                return true;
            ReportUse(*Map,*Pawn,*Phone,Floor,TEXT("Physical E aimed from the settled production camera"));
            Key(EKeys::E, IE_Pressed);
            bUseDown = true;
            UsedAt=Now;
            Stage = EStage::Read;
            return false;
        }
        case EStage::TouchHud:
        {
            const auto* Campaign = Cast<AFrontRoomsCampaignController>(Controller);
            const auto* Hud = Campaign ? Campaign->GetTouchHudForTest() : nullptr;
            if (!Test.TestTrue(TEXT("Touch presentation still uses the settled B1 charger aim"),
                FindCharger(*Phone, *Pawn) && !Phone->HasCharger())) return true;
            if (Hud && Hud->GetPaintCount() > 0 && Hud->GetHudAlpha() > .9f &&
                Hud->GetPaintState().useAlpha > .1f && Campaign->UsesTouchActionPrompt())
            {
                if (!Test.TestEqual(TEXT("The live B1 charger touch button shows the authored Simplified Chinese TAKE"),
                    Hud->GetUseVerb().ToString(), FString(TEXT("\u62fe\u53d6")))) return true;
                TouchPreview->Set(0, ECVF_SetByCode);
                bTouchHudVerified = true;
                Stage = EStage::Aim;
                return false;
            }
            if (Now < TouchHudDeadline) return false;
            Test.AddError(FString::Printf(TEXT("The B1 charger touch button did not become visible. HUD=%d, alpha=%.2f, verb=\"%s\"."),
                Hud != nullptr, Hud ? Hud->GetHudAlpha() : 0.f, Hud ? *Hud->GetUseVerb().ToString() : TEXT("")));
            return true;
        }
        case EStage::Read:
            if (!Phone->HasCharger())
            {
                if (Now-UsedAt<1.25) return false;
                ReportUse(*Map,*Pawn,*Phone,Floor,TEXT("Physical E did not collect from this B1 stand"));
                if (!Aim(*Map,*Pawn)) return true;
                Stage=EStage::Aim;
                return false;
            }
            if (!Test.TestTrue(TEXT("Physical E takes the set and opens the launch's real close-up"),
                Shot->IsReading())) return true;
            if (!Test.TestTrue(TEXT("The production close-up owns the card before any document or mark"),
                Floor && !Card && CountMarks(*Floor) == 0)) return true;
            ClosingAt = Now + .52;
            ReadSeconds = 0.;
            Stage = EStage::Close;
            return false;
        case EStage::Close:
            // The close-up ignores E for its first moments, counted in its own time. On a busy computer half a second
            // by the clock is only a few fixed steps, so both must have passed.
            ReadSeconds += FApp::GetDeltaTime();
            if (Now < ClosingAt || ReadSeconds < .52) return false;
            if (!Test.TestTrue(TEXT("The production close-up suspends ordinary phone use and keeps the card unfiled"),
                Floor && Shot->IsReading() && !Phone->IsLiveForPhone() && !Card && CountMarks(*Floor) == 0)) return true;
            if (Evidence == EChargerEvidence::Card && Audit.IsEnabled())
            {
                const auto* Camera = Pawn->FindComponentByClass<UCameraComponent>();
                const FIntPoint Size = Viewport->Viewport->GetSizeXY();
                if (!Test.TestTrue(TEXT("The live charger close-up has a valid camera and viewport"),
                    Camera && Size.GetMin() > 0)) return true;
                const double ExpectedFov = FMath::RadiansToDegrees(2. * FMath::Atan(
                    double(Size.X) / Size.Y * FMath::Tan(FMath::DegreesToRadians(18.))));
                // A wall-clock delay may end during the zoom in a slow DX12 test.
                // Wait at the source reading lens for the temporal image to settle.
                if (!FMath::IsNearlyEqual(double(Camera->FieldOfView), ExpectedFov, .02))
                {
                    StableReadFrames = 0;
                    return false;
                }
                if (++StableReadFrames < 24 || !Audit.Ready(Test, *Viewport, TEXT("charger-card-closeup"), Map->Seed)) return false;
            }
            Key(EKeys::E, IE_Pressed);
            bUseDown = true;
            Stage = EStage::Filed;
            return false;
        case EStage::Filed:
            if (Shot->IsPresenting() || !Phone->IsLiveForPhone() || !Card || !Floor) return false;
            Test.TestTrue(TEXT("Real E closes the original shot and files the card with its source metadata"),
                Card->Floor == FloorNumber && Card->SourceRoom == StationRoom && Card->RoomName == TEXT("SECURITY DESK"));
            if (!Test.TestTrue(TEXT("The actual map adds exactly one document icon for the station room"),
                CountMarks(*Floor) == 1 &&
                Floor->Marks.Contains(FFrontRoomsPhoneMapMark{EFrontRoomsPhoneMapMark::DocumentSource, StationRoom}))) return true;
            if (Evidence==EChargerEvidence::Card) return true;
            if (!Test.TestFalse(TEXT("The source charger note stays active until the first actual dock"),Phone->GetRecords().IsNoteUsed(*Card)) ||
                !GatherOutlets(*Map,*Pawn) || !PlaceForNextOutlet(*Pawn)) return true;
            ChargingPhone=Phone;
            ChargedHandle=Phone->OnChargeFull.AddLambda([this] { ++FullSignals; });
            UndockedHandle=Phone->OnUndocked.AddLambda([this](bool bWalkedAway)
            {
                ++UndockSignals;
                bAutoUndocked=bWalkedAway;
            });
            Stage=EStage::Outlet;
            return false;
        case EStage::Outlet:
        {
            if (!Test.TestFalse(TEXT("The authored charge stance is reached safely"),Map->IsRelayCaught())) return true;
            if (++OutletFrames<9) return false;
            const auto* Camera=Pawn->FindComponentByClass<UCameraComponent>();
            if (!Test.TestNotNull(TEXT("The campaign has its real gameplay camera"),Camera)) return true;
            if (!Outlet.IsValid() || !Pawn->GetCharacterMovement()->IsMovingOnGround() ||
                !MatchesOutlet(Phone->FindAim(Pawn,Camera->GetComponentLocation(),Camera->GetForwardVector())))
                return !PlaceForNextOutlet(*Pawn);
            DockStart=World->GetTimeSeconds();
            StartCharge=Phone->GetCharge01();
            Key(EKeys::E,IE_Pressed);
            bUseDown=true;
            Stage=EStage::Charge;
            return false;
        }
        case EStage::Charge:
        {
            const double Elapsed=World->GetTimeSeconds()-DockStart;
            if (!Phone->IsDocked() && Elapsed<.2) return false;
            if (!Test.TestTrue(TEXT("Real E docks on the source plug, using its world pose and striking the original note"),
                Phone->IsDocked() && Phone->GetDockPose().Point.Equals(OutletFace,.05) && Card &&
                Phone->GetRecords().IsNoteUsed(*Card) && !Map->IsRelayCaught())) return true;
            if (Evidence==EChargerEvidence::Stair)
            {
                if (Elapsed<.5) return false;
                Test.TestTrue(TEXT("The live stair receptacle uses its own-lit plastic cord while the phone charges safely"),
                    Phone->GetDockPose().bStairLighting && Phone->IsCharging() && HasLeadMaterial(*Pawn,TEXT("M_Prop_PlasticBlack_StairInside")));
                return true;
            }
            if (!bSawStationLead && Elapsed>=.5)
            {
                if (!Test.TestTrue(TEXT("The live station outlet has the original standard plastic spline cord"),
                    HasLeadMaterial(*Pawn,TEXT("M_Prop_PlasticBlack")))) return true;
                bSawStationLead=true;
            }
            if (Phone->IsCharging())
            {
                const bool bFast=Phone->GetCharge01()<.75f;
                const auto ExpectedLamp=bFast ? EFrontRoomsPhoneChargeLamp::Red : EFrontRoomsPhoneChargeLamp::Green;
                if (!Test.TestEqual(TEXT("The native indicator is red during fast charge and green during the original slow charge"),
                    Phone->GetChargeLamp(),ExpectedLamp)) return true;
                bSawFastRed|=bFast;
                bSawSlowGreen|=!bFast;
                return false;
            }
            const double Expected=(.75-StartCharge)*18./.75+60.;
            if (!Test.TestTrue(TEXT("The original fast and slow charging stages end once at green"),
                StartCharge>0.f && StartCharge<.75f && FMath::Abs(Elapsed-Expected)<.15 &&
                bSawStationLead && bSawFastRed && bSawSlowGreen && Phone->GetSegments()==8 && FullSignals==1 &&
                Phone->GetChargeLamp()==EFrontRoomsPhoneChargeLamp::Green)) return true;
            Test.AddInfo(FString::Printf(TEXT("Live socket %s at %s, base %.5f, charged green after %.3f source seconds."),
                *Outlet.Get()->GetName(),*OutletFace.ToCompactString(),StartCharge,Elapsed));
            Controller->SetControlRotation(WalkDirection.Rotation());
            Key(EKeys::W,IE_Pressed);
            bWalking=true;
            WalkAt=World->GetTimeSeconds();
            Stage=EStage::Walk;
            return false;
        }
        case EStage::Walk:
            if (Phone->IsDocked() && World->GetTimeSeconds()-WalkAt<4.) return false;
            Key(EKeys::W,IE_Released);
            bWalking=false;
            Test.TestTrue(TEXT("Real walking passes the source 270 cm auto-return distance and undocks once"),
                !Phone->IsDocked() && Phone->GetPose()==EFrontRoomsPhonePose::Away && bAutoUndocked && UndockSignals==1 &&
                FVector::Dist2D(Pawn->GetActorLocation(),OutletFace)>270. && Phone->GetCharge01()==1.f);
            return true;
        }
        return true;
    }

private:
    enum class EStage { Handoff, Descend, Aim, Read, Close, Filed, Outlet, Charge, Walk, TouchHud };
    using EProgress=FrontRoomsCampaignFloorTestAccess::EProgress;

    static int32 CountMarks(const FFrontRoomsPhoneFloorRecord& Floor)
    {
        return Floor.Marks.FilterByPredicate([](const FFrontRoomsPhoneMapMark& Mark)
        {
            return Mark.Kind == EFrontRoomsPhoneMapMark::DocumentSource;
        }).Num();
    }

    void Key(const FKey& Input, EInputEvent Event)
    {
        auto* Controller = Player.Get();
        auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
        if (Controller && Viewport && Viewport->Viewport)
            Controller->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                Input, Event, FPlatformTime::Cycles64()));
    }

    static bool TapNeutralStick(UGameViewportClient& Viewport)
    {
        const auto Display = FrontRoomsTouchDisplay::Query(FVector2D(Viewport.Viewport->GetSizeXY()));
        const FVector2D Pixel = Display.ToPixels({Display.Points.X * .23, Display.Points.Y * .30});
        const FTouchId Finger(FInputDeviceId::CreateFromInternalId(0), ETouchIndex::Touch2);
        const bool bBegan = Viewport.InputTouch(Viewport.Viewport, Finger, ETouchType::Began, Pixel, 1.f,
            FPlatformTime::Cycles64());
        const bool bEnded = Viewport.InputTouch(Viewport.Viewport, Finger, ETouchType::Ended, Pixel, 0.f,
            FPlatformTime::Cycles64());
        return bBegan && bEnded;
    }

    bool FindCharger(const UFrontRoomsPlayerPhoneComponent& Phone,
        const AFrontRoomsProceduralPreviewCharacter& Pawn) const
    {
        const auto* Camera = Pawn.FindComponentByClass<UCameraComponent>();
        return Camera && Phone.FindAim(&Pawn,Camera->GetComponentLocation(),Camera->GetForwardVector()).Target
            == EFrontRoomsPhoneTarget::Charger;
    }

    void ReportUse(AFrontRoomsProceduralWorld& Map,AFrontRoomsProceduralPreviewCharacter& Pawn,
        const UFrontRoomsPlayerPhoneComponent& Phone,const FFrontRoomsPhoneFloorRecord* Floor,const TCHAR* Context)
    {
        const auto* Camera=Pawn.FindComponentByClass<UCameraComponent>();
        const auto* Controller=Player.Get();
        if (!Camera || !Controller) return;
        const FVector Eye=Camera->GetComponentLocation();
        const FVector Direction=Camera->GetForwardVector();
        const auto Aim=Phone.FindAim(&Pawn,Eye,Direction);
        FHitResult Hit;
        Map.GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Direction*UFrontRoomsPlayerPhoneComponent::Reach,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsB1ChargerE),false,&Pawn));
        const FString Room=Floor && Floor->CurrentRoom ? Floor->RoomNames.FindRef(*Floor->CurrentRoom) : FString();
        Test.AddInfo(FString::Printf(TEXT("%s, candidate=%d, eye=%s camera=%s control=%s phone aim=%d blocker=%s room=%s raised=%d caught=%d."),
            Context,CandidateIndex-1,*Eye.ToCompactString(),*Direction.ToCompactString(),
            *Controller->GetControlRotation().Vector().ToCompactString(),int32(Aim.Target),*GetNameSafe(Hit.GetComponent()),
            *Room,Phone.IsRaised(),Map.IsRelayCaught()));
    }

    bool Aim(AFrontRoomsProceduralWorld& Map,AFrontRoomsProceduralPreviewCharacter& Pawn)
    {
        namespace Access=FrontRoomsCampaignFloorTestAccess;
        const auto* Station=Map.GetOpeningStation();
        auto* Phone=Map.GetPhone();
        if (!Station || !Station->ChargerPresentation.IsValid() || !Phone)
        {
            Test.AddError(TEXT("The B1 charging-set mount was unavailable during eye placement."));
            return false;
        }
        const FVector Target=Station->ChargerAimPoint;
        const double FloorZ=Map.GetActorLocation().Z;
        const double Yaw=Station->ChargerPresentation->GetComponentRotation().Yaw;
        constexpr double Distances[]{65.,82.,104.,126.,150.,174.,195.};
        constexpr int32 Directions=16;
        // Probe the real stations from their own placement axis, including the desk aisle on either template.
        for (;CandidateIndex<UE_ARRAY_COUNT(Distances)*Directions;)
        {
            const int32 Candidate=CandidateIndex++;
            const double Angle=FMath::DegreesToRadians(Yaw+(Candidate%Directions)*(360./Directions));
            const double Distance=Distances[Candidate/Directions];
            const FVector Feet(Target.X+FMath::Cos(Angle)*Distance,Target.Y+FMath::Sin(Angle)*Distance,FloorZ);
            const auto Pose=Access::GroundAt(Pawn,Feet);
            if (!Pose) continue;
            ++SupportedPoses;
            if (FVector::DistSquared(Target,Pose->Eye)>FMath::Square(UFrontRoomsPlayerPhoneComponent::Reach)) continue;
            ++InReachPoses;
            const FVector Heading=(Target-Pose->Eye).GetSafeNormal();
            if (Phone->FindAim(&Pawn,Pose->Eye,Heading).Target!=EFrontRoomsPhoneTarget::Charger)
            {
                FHitResult Hit;
                const auto Query=FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsB1ChargerAim),false,&Pawn);
                if (Map.GetWorld()->LineTraceSingleByChannel(Hit,Pose->Eye,Target,ECC_Visibility,Query))
                    LastBlocker=GetNameSafe(Hit.GetComponent());
                continue;
            }
            ++ResolvedChargerPoses;
            if (!Access::Place(Pawn,*Player.Get(),*Pose,Target)) continue;
            AimFrames=StableAimFrames=0;
            Test.AddInfo(FString::Printf(TEXT("Real B1 charging set at %s, candidate %d, eyes %s, body %s."),
                *Target.ToCompactString(),Candidate,*Pose->Eye.ToCompactString(),*Pose->Centre.ToCompactString()));
            return true;
        }
        Test.AddError(FString::Printf(TEXT("No B1 charger view remained inside the station. Aim %s, floor Z %.1f, %d/%d supported, %d in reach, %d resolved, blocker=%s, phone raised=%d docked=%d."),
            *Target.ToCompactString(),FloorZ,SupportedPoses,CandidateIndex,InReachPoses,ResolvedChargerPoses,
            *LastBlocker,Phone->IsRaised(),Phone->IsDocked()));
        return false;
    }


    TOptional<FVector> ClearWalkDirection(const AFrontRoomsProceduralPreviewCharacter& Pawn,
        const FrontRoomsCampaignFloorTestAccess::FGroundedPose& Pose,FVector Face) const
    {
        const auto* Capsule=Pawn.GetCapsuleComponent();
        const auto& World=*Pawn.GetWorld();
        const double Half=Capsule->GetScaledCapsuleHalfHeight();
        const auto Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Half);
        const auto Query=FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsChargerWalk),false,&Pawn);
        const FVector Floor=Pose.Centre-FVector::UpVector*(Half+2.2);
        constexpr int32 Directions=16;
        for (int32 I=0;I<Directions;++I)
        {
            const auto Heading=FRotator(0.,I*(360./Directions),0.).Vector();
            FVector Previous=Pose.Centre;
            for (double Distance=35.;Distance<=385.;Distance+=35.)
            {
                const auto Next=FrontRoomsCampaignFloorTestAccess::GroundAt(Pawn,Floor+Heading*Distance);
                if (!Next || World.SweepTestByChannel(Previous,Next->Centre,FQuat::Identity,ECC_Pawn,Shape,Query)) break;
                if (FVector::Dist2D(Next->Centre,Face)>302.) return Heading;
                Previous=Next->Centre;
            }
        }
        return {};
    }

    struct FOutletApproach
    {
        TWeakObjectPtr<UStaticMeshComponent> Mesh;
        FrontRoomsCampaignFloorTestAccess::FGroundedPose Stand;
        FVector Target, Walk;
    };

    bool HasLeadMaterial(const AFrontRoomsProceduralPreviewCharacter& Pawn,FName Name) const
    {
        TInlineComponentArray<USplineMeshComponent*> Parts(&Pawn);
        return Parts.ContainsByPredicate([Name](const auto* Part)
        {
            const auto* Material=Part->GetMaterial(0);
            return Part->IsRegistered() && Material && Material->GetFName()==Name;
        });
    }

    bool GatherOutlets(AFrontRoomsProceduralWorld& Map,AFrontRoomsProceduralPreviewCharacter& Pawn)
    {
        namespace Access=FrontRoomsCampaignFloorTestAccess;
        const bool bStair=Evidence==EChargerEvidence::Stair;
        TArray<UStaticMeshComponent*> Outlets;
        if (bStair)
        {
            TInlineComponentArray<UStaticMeshComponent*> Meshes(&Map);
            for (auto* Mesh:Meshes)
                if (Mesh->ComponentHasTag(TEXT("FrontRooms.Stair.Receptacle.Outlet"))) Outlets.Add(Mesh);
        }
        else if (const auto* Station=Map.GetOpeningStation())
            for (const auto& Component:Station->Components)
                if (auto* Mesh=Cast<UStaticMeshComponent>(Component.Get());
                    Mesh && Mesh->GetStaticMesh() && Mesh->GetStaticMesh()->GetName().StartsWith(TEXT("Kit_OutletDuplex"))) Outlets.Add(Mesh);
        constexpr double Distances[]{65.,85.,105.,130.,155.,175.};
        constexpr double Angles[]{0.,-30.,30.,-60.,60.};
        for (auto* Mesh:Outlets)
        {
            if (!Mesh->IsRegistered()) continue;
            const FVector Mount=Mesh->GetComponentLocation();
            const FVector Floor(Mount.X,Mount.Y,bStair ? Mount.Z-FFrontRoomsStairReceptacle::CentreHeightCm : Map.GetActorLocation().Z);
            for (const auto Distance:Distances)
            {
                for (const auto Offset:Angles)
                {
                    const auto Heading=FRotator(0.,Mesh->GetComponentRotation().Yaw+Offset,0.).Vector();
                    const auto Pose=Access::GroundAt(Pawn,Floor+Heading*Distance);
                    if (!Pose) continue;
                    if (bStair) OutletApproaches.Add({Mesh,*Pose,Mount,FVector::ZeroVector});
                    else if (const auto Path=ClearWalkDirection(Pawn,*Pose,Mount)) OutletApproaches.Add({Mesh,*Pose,Mount,*Path});
                }
            }
        }
        return Test.TestTrue(TEXT("The original receptacle has a supported docking position"),!OutletApproaches.IsEmpty());
    }

    bool PlaceForNextOutlet(AFrontRoomsProceduralPreviewCharacter& Pawn)
    {
        namespace Access=FrontRoomsCampaignFloorTestAccess;
        while (OutletApproaches.IsValidIndex(NextOutlet))
        {
            const auto& Candidate=OutletApproaches[NextOutlet++];
            auto* Mesh=Candidate.Mesh.Get();
            if (!Mesh || !Access::Place(Pawn,*Player.Get(),Candidate.Stand,Candidate.Target)) continue;
            Outlet=Mesh;
            WalkDirection=Candidate.Walk;
            OutletFrames=0;
            return true;
        }
        Test.AddError(FString::Printf(TEXT("None of %d grounded source poses resolved a production-registered B1 outlet."),
            OutletApproaches.Num()));
        return false;
    }

    bool MatchesOutlet(const FFrontRoomsPhoneAim& Aim)
    {
        const auto& Candidate=OutletApproaches[NextOutlet-1];
        if (Aim.Target!=EFrontRoomsPhoneTarget::Outlet || Aim.OutletKey!=Outlet.Get()->GetFName() ||
            Aim.bStairLighting!=(Evidence==EChargerEvidence::Stair) ||
            FVector::DistSquared(Aim.Point,Candidate.Target)>FMath::Square(16.)) return false;
        OutletFace=Aim.Point;
        return true;
    }

    FAutomationTestBase& Test;
    const double Deadline;
    const EChargerEvidence Evidence;
    IConsoleVariable* const TouchPreview;
    const int32 PreviousTouchPreview;
    double TouchHudDeadline = 0.;
    bool bTouchHudVerified = false;
    FrontRoomsViewportAudit::FFrame Audit;
    const bool bPreviousFixed=FApp::UseFixedTimeStep();
    const double PreviousDelta=FApp::GetFixedDeltaTime();
    TWeakObjectPtr<UStaticMeshComponent> Outlet;
    TArray<FOutletApproach> OutletApproaches;
    int32 NextOutlet=0;
    TWeakObjectPtr<UFrontRoomsPlayerPhoneComponent> ChargingPhone;
    FDelegateHandle ChargedHandle,UndockedHandle;
    FVector OutletFace=FVector::ZeroVector,WalkDirection=FVector::ZeroVector;
    float StartCharge=0.f;
    double DockStart=0.,WalkAt=0.;
    int32 OutletFrames=0,FullSignals=0,UndockSignals=0;
    bool bWalking=false,bAutoUndocked=false;
    bool bSawFastRed=false,bSawSlowGreen=false,bSawStationLead=false;
    TWeakObjectPtr<APlayerController> Player;
    FIntPoint StationRoom = FIntPoint::ZeroValue;
    EStage Stage = EStage::Handoff;
    double NextTitlePress = 0.;
    double ClosingAt = 0.;
    double ReadSeconds = 0.;
    int32 StableReadFrames = 0;
    double UsedAt = 0.;
    FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
    FrontRoomsCampaignFloorTestAccess::FFirstLowerFloor LowerFloor;
    int32 HandoffFrames = 0;
    int32 AimFrames=0,StableAimFrames=0,CandidateIndex=0,SupportedPoses=0,InReachPoses=0,ResolvedChargerPoses=0;
    FString LastBlocker;
    bool bStartDown = false;
    bool bUseDown = false;
};
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneChargerSourcePlayTest, "FrontRooms.Phone.Play.ChargerCardSource",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneChargerSourcePlayTest::RunTest(const FString&)
{
    IConsoleVariable* TouchPreview = nullptr;
    const TCHAR* Command = FCommandLine::Get();
    if (FParse::Param(Command, TEXT("FrontRoomsTestChargerTouchHud")))
    {
        if (!TestEqual(TEXT("The charger touch HUD check uses Simplified Chinese (-frLanguage=zh-Hans)"),
            FrontRoomsPhoneText::Language(), FString(TEXT("zh-Hans"))) ||
            !TestTrue(TEXT("The charger touch HUD check uses a rendered viewport"),
                FApp::CanEverRender() && !FParse::Param(Command, TEXT("NullRHI"))))
            return false;
        TouchPreview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
        if (!TestNotNull(TEXT("The desktop handset HUD preview is registered"), TouchPreview)) return false;
    }
    ADD_LATENT_AUTOMATION_COMMAND(FChargerSourceRun(*this, EChargerEvidence::Card, TouchPreview));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneLiveChargePlayTest, "FrontRooms.Phone.Play.LiveAuthoredCharge",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneLiveChargePlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FChargerSourceRun(*this,EChargerEvidence::Station));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneStairChargePlayTest, "FrontRooms.Phone.Play.LiveStairOutlet",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPhoneStairChargePlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FChargerSourceRun(*this,EChargerEvidence::Stair));
    return true;
}

#endif
