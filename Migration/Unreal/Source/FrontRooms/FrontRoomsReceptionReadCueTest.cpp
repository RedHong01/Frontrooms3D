#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsPhonePlanText.h"
#include "FrontRoomsStationPlanArt.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "UDynamicMesh.h"


namespace
{
    bool CheckNativePrint(FAutomationTestBase& Test, AActor& Owner, const FFrontRoomsStationEnvironment& Station,
        UDynamicMeshComponent& Rule)
    {
        if (!FApp::CanEverRender()) return true;
        auto* Print = Station.PlacardGlow.GetMaterial();
        if (!Print || !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Print)) return false;

        using namespace frontrooms::migration::read_cue;
        constexpr int32 PixelsPerSide = 512;
        constexpr double CropWidth = 18.;
        const KeyLine Line = LineForSheet(true);
        const double RuleMid = (Line.left + Line.right) * .5;
        const FTransform& Face = Station.PlacardPose;
        const FVector Focus = Face.TransformPosition(
            FVector(0., (SheetWidth * .5 - RuleMid) * .1, (SheetHeight * .5 - LineCenter) * .1));
        const FVector Front = Face.GetUnitAxis(EAxis::X);
        auto* Capture = NewObject<USceneCaptureComponent2D>(&Owner);
        Capture->ProjectionType = ECameraProjectionMode::Orthographic;
        Capture->OrthoWidth = CropWidth;
        Capture->bUpdateOrthoPlanes = true;
        Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetMotionBlur(false);
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->SetWorldLocationAndRotation(Focus + Front * 90., (-Front).Rotation());
        Capture->ShowOnlyComponent(&Rule);
        for (const auto& Part : Station.Components)
            if (auto* Mesh = Cast<UStaticMeshComponent>(Part.Get()); Mesh && Mesh->GetMaterials().Contains(Print))
                Capture->ShowOnlyComponent(Mesh);
        auto* Target = NewObject<UTextureRenderTarget2D>(Capture);
        Target->InitCustomFormat(PixelsPerSide, PixelsPerSide, PF_FloatRGBA, true);
        Target->UpdateResourceImmediate(true);
        Capture->TextureTarget = Target;
        Capture->RegisterComponent();
        ON_SCOPE_EXIT { Capture->DestroyComponent(); };

        const auto Sample = [&](bool bWithRule, TArray<FLinearColor>& Output) -> bool
        {
            Rule.SetVisibility(bWithRule);
            if (UWorld* World = Owner.GetWorld()) World->SendAllEndOfFrameUpdates();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            auto* Image = Target->GameThread_GetRenderTargetResource();
            for (int32 Frame = 0; Frame < 4; ++Frame)
            {
                Capture->CaptureScene();
                if (!Image || !Image->ReadLinearColorPixels(Output, Flags)) return false;
            }
            return Output.Num() == PixelsPerSide * PixelsPerSide;
        };
        TArray<FLinearColor> Without, With;
        if (!Test.TestTrue(TEXT("Read the real station print before and after adding the copied rule"),
            Sample(false, Without) && Sample(true, With))) return false;

        constexpr int32 Centre = PixelsPerSide / 2;
        const int32 HalfWidth = FMath::CeilToInt((Line.right - Line.left) * .05 * PixelsPerSide / CropWidth);
        const int32 HalfHeight = FMath::CeilToInt(LineHalfHeight * .1 * PixelsPerSide / CropWidth);
        int32 Columns = 0;
        int32 Outside = 0;
        for (int32 X = 0; X < PixelsPerSide; ++X)
        {
            bool bWithin = false;
            for (int32 Y = 0; Y < PixelsPerSide; ++Y)
            {
                const int32 I = Y * PixelsPerSide + X;
                if (Without[I].Equals(With[I], .045f)) continue;
                if (FMath::Abs(X - Centre) <= HalfWidth + 2 && FMath::Abs(Y - Centre) <= HalfHeight + 2)
                    bWithin = true;
                else
                    ++Outside;
            }
            Columns += bWithin ? 1 : 0;
        }
        const FString Details = FString::Printf(TEXT("The copied ink changes only the original thin strip below item 4 (%d/%d columns, %d outside)"),
            Columns, 2 * HalfWidth, Outside);
        return Test.TestTrue(*Details, Columns >= HalfWidth && Outside <= 6);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsReceptionReadCueTest, "FrontRooms.Reception.ReadCue",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsReceptionReadCueTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create a real campaign fixture world"), World)) return false;
    auto* Game = NewObject<UGameInstance>(GEngine);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.OwningGameInstance = Game;
    Context.SetCurrentWorld(World);
    World->SetGameInstance(Game);
    Game->Init();
    ON_SCOPE_EXIT
    {
        Game->Shutdown();
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if (!TestNotNull(TEXT("Use the real camera motion setting"), Motion)) return false;
    const float PreviousMotion = Motion->GetFloat();
    ON_SCOPE_EXIT { Motion->Set(PreviousMotion, ECVF_SetByConsole); };
    Motion->Set(1.f, ECVF_SetByConsole);

    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Runtime) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("Build the real Floor 1 station and its imported sheets"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Runtime->GetPreviewSpawnWorldLocation()))) return false;

    auto* Gate = Runtime->GetReception();
    auto* Phone = Runtime->GetPhone();
    const auto* Station = Runtime->GetOpeningStation();
    if (!Gate || !Phone || !Station || !Station->PlacardTarget.IsValid() ||
        !Station->KeyTarget.IsValid() || !Station->PlacardGlow.GetMaterial()) return false;

    const auto FindRule = [&]()
    {
        TInlineComponentArray<UDynamicMeshComponent*> Parts(Runtime);
        const auto* Part = Parts.FindByPredicate([](const UDynamicMeshComponent* Item)
        {
            return Item->ComponentHasTag(TEXT("FrontRooms.Reception.KeyLine"));
        });
        return Part ? *Part : nullptr;
    };
    const FVector PlanPoint = Station->PlacardTarget->Bounds.Origin;
    const FVector Front = Station->PlacardAnchor.GetUnitAxis(EAxis::X).GetSafeNormal2D();
    const FVector Eye = Station->PlacardAnchor.GetLocation() + Front * 140.;
    const FVector Aim = (PlanPoint - Eye).GetSafeNormal();
    const FVector AnchorAim = -Front;
    FHitResult FaceHit;
    World->LineTraceSingleByChannel(FaceHit, Eye, Eye + Aim * 240., ECC_Visibility);
    if (!TestTrue(TEXT("Normal aim hits the actual station placard"), FaceHit.GetComponent() == Station->PlacardTarget.Get())) return false;

    const auto UsePlan = [&]() { return Gate->HandleUse(nullptr, Eye, Aim, FaceHit); };
    const auto Step = [&](float GameTime, float RealTime, FVector Forward)
    {
        Gate->TickPlayer(nullptr, Eye, Forward, FaceHit, GameTime, RealTime);
    };
    const auto Key = [&]()
    {
        const FVector At = Station->KeyTarget->Bounds.Origin;
        const FVector KeyEye = At + FVector(-75., 0., 55.);
        FHitResult Hit;
        World->LineTraceSingleByChannel(Hit, KeyEye, At + (At - KeyEye).GetSafeNormal() * 5., ECC_Visibility);
        return Gate->HandleUse(nullptr, KeyEye, (At - KeyEye).GetSafeNormal(), Hit);
    };
    const auto HasMap = [&]()
    {
        const auto* Record = Phone->GetRecords().Floor(1);
        return Record && Record->bHasPlan;
    };
    const auto Document = [&]()
    {
        return Phone->GetRecords().FindDocument(TEXT("plan:1:station"));
    };

    Step(3.f, 3.f, AnchorAim);
    TestTrue(TEXT("Auto with a usable close-up cannot count a look or take the key"), !Gate->HasRead() && Key() && !Gate->HasKey());
    if (!TestTrue(TEXT("E opens the first close-up of the actual station plan"), UsePlan() && Gate->IsCloseUpOpen())) return false;
    if (!TestTrue(TEXT("Campaign's locked EXIT selects its actual locked station paper"), Gate->IsLockedSheet() &&
        Gate->GetPlanTexture()->GetFName() == TEXT("Prop_EvacPlan_A_Room"))) return false;
    const FString Language = FrontRoomsPhoneText::Language();
    const bool bCheckLocalizedStation = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsTestLocalizedStation"));
    const auto CheckLocalizedPaper = [&](bool bLocked)
    {
        const auto Expected = FrontRoomsStationPlanArt::LocalizedPath(Language, bLocked,
            FrontRoomsStationPlanArt::ELayer::Albedo);
        const auto* Texture = Gate->GetCloseUpPlanTexture();
        return TestTrue(TEXT("The station chooses the requested locale and the correct locked/unlocked art"),
            Texture && !Expected.IsNull() && Texture->GetPathName() == Expected.ToString());
    };
    if (bCheckLocalizedStation && !CheckLocalizedPaper(true)) return false;
    Step(0.f, .9f, Aim);
    Gate->HandleEscape();
    TestFalse(TEXT("A visit below one second files no document"), Document() != nullptr);
    UsePlan();
    Step(0.f, 1.1f, Aim);
    TestFalse(TEXT("An open visit does not file its document"), Document() != nullptr);
    Gate->HandleEscape();
    TestTrue(TEXT("A qualified close files the real locked-sheet text independently of map storage"),
        Document() && Document()->NoteUse == FFrontRoomsPhoneRecords::StairKeyCondition(1) && !HasMap());
    UsePlan();
    Step(0.f, 2.99f, Aim);
    TestTrue(TEXT("At 4.99s across three visits there is no confirmed gate, map or cue"),
        !Gate->HasRead() && !HasMap() && !FindRule());
    Step(0.f, .02f, Aim);
    TestTrue(TEXT("At the five-second edge the actual key gate and phone map store together, while the cue starts at zero"),
        Gate->HasRead() && Gate->HasStoredPlan() && HasMap() && Gate->GetReadCueDrawn() == 0.f);
    Step(0.f, .15f, Aim);
    TestTrue(TEXT("At .15 seconds the actual source sine draw is 14.64466 percent"),
        FMath::IsNearlyEqual(Gate->GetReadCueDrawn(), .1464466f, .00001f));
    const auto CheckRule = [&](const TCHAR* Label, double Width, double EndU)
    {
        auto* Rule = FindRule();
        if (!TestNotNull(Label, Rule)) return;
        TestTrue(TEXT("The source underline stays on the real print MID and has no physical blocking"),
            Rule->GetMaterial(0) == Station->PlacardGlow.GetMaterial() && !Rule->CastShadow &&
            Rule->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        const auto& Mesh = Rule->GetDynamicMesh()->GetMeshRef();
        TestTrue(TEXT("The actual rule preserves Unity width, 1.947mm height and .2mm lift"),
            Mesh.VertexCount() == 4 && Mesh.TriangleCount() == 2 &&
            FMath::IsNearlyEqual(FVector::Distance(Mesh.GetVertex(0), Mesh.GetVertex(1)), Width, .0002) &&
            FMath::IsNearlyEqual(FVector::Distance(Mesh.GetVertex(1), Mesh.GetVertex(2)), .1947142, .0002) &&
            FMath::IsNearlyEqual(Mesh.GetVertex(0).X, .02, .00001));
        const auto Indices = Mesh.GetTriangle(0);
        const FVector NativeFront = FVector::CrossProduct(Mesh.GetVertex(Indices.C) - Mesh.GetVertex(Indices.A),
            Mesh.GetVertex(Indices.B) - Mesh.GetVertex(Indices.A)).GetSafeNormal();
        TestTrue(TEXT("The one-sided print uses Unreal render winding and faces the normal viewing side"),
            NativeFront.Equals(FVector::ForwardVector, .001));
        const auto* UV = Mesh.Attributes()->PrimaryUV();
        TestTrue(TEXT("Growth reveals the same source print UVs and never stretches the band"),
            FMath::IsNearlyEqual(double(UV->GetElement(1).X), EndU, .00001) &&
            FMath::IsNearlyEqual(UV->GetElement(1).Y, .7836539f, .00001f));
    };
    CheckRule(TEXT("Growing physical rule attached to placard"), 1.2480177, .40733838);
    Gate->HandleEscape();
    Step(.15f, .15f, AnchorAim);
    TestTrue(TEXT("The draw keeps going once the view closes"), FMath::IsNearlyEqual(Gate->GetReadCueDrawn(), .5f));
    UsePlan();
    TestEqual(TEXT("Reopening after the read settles the line immediately"), Gate->GetReadCueDrawn(), 1.f);
    CheckRule(TEXT("Settled real locked-sheet rule"), 8.522, .5757176);
    if (auto* Rule = FindRule()) CheckNativePrint(*this, *Runtime, *Station, *Rule);
    Gate->HandleEscape();
    TestTrue(TEXT("The successful read permits the real security desk key"), Key() && Gate->HasKey());

    const auto Restart = [&](bool bLook, bool bEveryRun, bool bLocked)
    {
        Phone->EndPhoneRun();
        Phone->StartPhoneRun();
        const bool bStarted = Gate->StartReception(Runtime->GetReceptionEdge(0), Runtime->GetReceptionEdge(1), true, bLook, bEveryRun);
        Gate->SetTargets(Station->PlacardPose, Station->PlacardTarget.Get(), Station->KeyTarget.Get());
        Station->PlacardGlow.GetMaterial()->SetScalarParameterValue(FrontRoomsPlacardPhosphor::LockedSheet, bLocked ? 1.f : 0.f);
        Gate->SetPlanArtwork(Station->PlacardAnchor, Station->PlacardGlow.GetMaterial(), bLocked);
        return bStarted && !FindRule() && !HasMap() && !Document();
    };
    TestTrue(TEXT("The new run erases the physical cue and phone records"), Restart(false, false, true));
    TestTrue(TEXT("In the same game launch the key is immediately permitted"), Key() && Gate->HasKey() && !Gate->HasRead());
    UsePlan();
    Step(0.f, 5.f, Aim);
    TestTrue(TEXT("Reading after once-per-launch skip can store the plan again without replaying the cue"),
        HasMap() && !Document() && !FindRule() && !Gate->HasRead());
    Gate->HandleEscape();
    TestNotNull(TEXT("That visit files its own document when it closes"), Document());

    TestTrue(TEXT("Select the supported Look and EveryRun options"), Restart(true, true, true));
    Step(.9f, .9f, AnchorAim);
    Step(4.f, 4.f, -AnchorAim);
    Step(1.09f, 1.09f, AnchorAim);
    TestTrue(TEXT("Look counts only qualified time and preserves it across a turn away"), !Gate->HasRead() &&
        FMath::IsNearlyEqual(Gate->GetFacingSeconds(), 1.99f, .001f));
    Step(.02f, .02f, AnchorAim);
    TestTrue(TEXT("Look unlocks only the key gate, filing no map, document or cue"),
        Gate->HasRead() && !HasMap() && !Document() && !FindRule() && Key() && Gate->HasKey());
    UsePlan();
    Step(0.f, 5.f, Aim);
    TestTrue(TEXT("An explicit Look-mode visit can still store the plan without firing the cue"), HasMap() && !FindRule());
    Gate->HandleEscape();

    Motion->Set(0.f, ECVF_SetByConsole);
    TestTrue(TEXT("An explicit every-run gate can read the unlocked Phase0 station sheet"), Restart(false, true, false));
    if (!TestTrue(TEXT("Close-up selects the actual Phase0 sheet"), UsePlan() &&
        Gate->GetPlanTexture() && Gate->GetPlanTexture()->GetFName() == TEXT("Prop_EvacPlan_A_RoomPhase0"))) return false;
    Step(0.f, 5.f, Aim);
    if (bCheckLocalizedStation && !CheckLocalizedPaper(false)) return false;
    TestEqual(TEXT("Reducing motion shows the full Phase0 rule the instant the read completes"), Gate->GetReadCueDrawn(), 1.f);
    CheckRule(TEXT("Instant Phase0 physical rule"), 6.676, .5325);
    Gate->HandleEscape();
    TestTrue(TEXT("Phase0 filing carries the printed unlocked EXIT instruction and its stairdoor note condition"),
        Document() && Document()->NoteUse == FFrontRoomsPhoneRecords::StairDoorCondition(1) &&
        Document()->Note == FrontRoomsPhonePlanText::NoteFor(TEXT("LEVEL 0"), false, Language));

    return !HasAnyErrors();
}

#endif
