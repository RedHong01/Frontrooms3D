#include "FrontRoomsOfficeTerminal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "ConvexVolume.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "GameFramework/Actor.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    UStaticMeshComponent* AddTerminalViewFixture(UWorld& World)
    {
        auto* MeshAsset = LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CRTMonitor/Kit_CRTMonitor_Kit_CRTMonitor_LOD0.Kit_CRTMonitor_Kit_CRTMonitor_LOD0"));
        AActor* Owner = World.SpawnActor<AActor>();
        if (!Owner || !MeshAsset) return nullptr;
        auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
        Owner->SetRootComponent(Mesh);
        Mesh->SetStaticMesh(MeshAsset);
        Mesh->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
        Mesh->SetWorldLocationAndRotation(FVector(900., -215., 88.), FRotator(0., 23., 0.));
        Mesh->RegisterComponent();
        return Mesh;
    }

    FConvexVolume TerminalTestFrustum(FVector Eye, FVector Forward)
    {
        FMinimalViewInfo View;
        View.Location = Eye;
        View.Rotation = Forward.Rotation();
        View.FOV = 90.f;
        View.AspectRatio = 16.f / 9.f;
        FMatrix ViewMatrix, Projection, ViewProjection;
        UGameplayStatics::CalculateViewProjectionMatricesFromMinimalView(View, {}, ViewMatrix, Projection, ViewProjection);
        FConvexVolume Frustum;
        GetViewFrustumBounds(Frustum, ViewProjection, true);
        return Frustum;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalMemoTest, "FrontRooms.Terminal.AuthoredMemoToPhone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalMemoTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration;
    using namespace terminal;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Terminal fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Terminal fixture host"), Owner)) return false;
    auto* CRT = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CRTMonitor/Kit_CRTMonitor_Kit_CRTMonitor_LOD0.Kit_CRTMonitor_Kit_CRTMonitor_LOD0"));
    if (!TestNotNull(TEXT("Actual imported Office CRT"), CRT)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Mesh);
    Mesh->SetStaticMesh(CRT);
    Mesh->RegisterComponent();
    Mesh->SetWorldLocation(FVector(900., 0., 0.));

    FString Error;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::Attach(*Mesh, 0, Error);
    if (!TestNotNull(TEXT("Source museum content key 0 mounts onto the authored CRT"), Terminal))
    {
        AddError(Error);
        return false;
    }
    const auto* Program = Terminal->GetProgram();
    const FDateTime FixedClock(2026, 12, 5, 1, 23);
    TestEqual(TEXT("Key 0 uses the original interoffice program"), Program->GetSource(), FString(TEXT("interoffice")));
    const auto Example = Program->BuildPhoneMemo(0, 4, FixedClock);
    TestTrue(TEXT("The signed memo expands the authoritative 1990 date and drill"),
        Example.Title == TEXT("R.M., Facilities \u00b7 Fire alarm procedure") &&
        Example.Body.Contains(TEXT("DATE: 12/05/90")) && Example.Body.Contains(TEXT("Next drill: Tuesday, December 18, at 10:00 AM.")) &&
        Example.Note == TEXT("R.M. \u00b7 Breaking a window sounds the alarm."));
    TArray<FColor> Raster;
    Program->Raster(*Terminal->GetState(), FixedClock, Raster);
    if (TestEqual(TEXT("Actual 80 by 25 cells at the VGA 9 by 16 pitch"), Raster.Num(), 80 * 25 * 9 * 16))
        TestTrue(TEXT("Authored VGA title band and body field"),
            Raster[0] == FColor(0, 170, 170) && Raster[16 * Program->Width] == FColor(0, 0, 170));

    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Owner);
    Phone->RegisterComponent();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);
    auto* Charger = NewObject<USceneComponent>(Owner);
    Charger->RegisterComponent();
    Charger->SetWorldLocation(FVector(120., 0., 0.));
    Phone->SetChargerPickup(Charger, Charger->GetComponentLocation());
    if (!TestTrue(TEXT("Take the charger through USE"), Phone->HandleUse(nullptr, FVector::ZeroVector, FVector::ForwardVector)))
        return false;
    const FIntPoint Room(-3, 2);
    Phone->SetRecordFloor(4);
    Phone->EnterMapRoom(4, Room, Room, {}, TEXT("OFFICE"));

    const FTransform Face = Terminal->GetScreenPose();
    const FVector Normal = Face.GetUnitAxis(EAxis::X);
    const FVector Eye = Face.GetLocation() + Normal * 100.;
    TestFalse(TEXT("The back of the CRT has no READ target"), Terminal->CanRead(Face.GetLocation() - Normal * 100., Normal));
    if (!TestTrue(TEXT("Use aimed at the actual CRT's glass opens MAIN"), Terminal->TryRead(*Phone, 4, Eye, -Normal)))
        return false;
    TestNull(TEXT("Glancing and opening MAIN do not file a memo"), Phone->GetRecords().FindDocument(TEXT("memo:interoffice:0")));
    Input Select;
    Select.select = true;
    Terminal->ApplyReaderInput(Select, .21f);
    Terminal->ApplyReaderInput(Select, .05f);
    TestTrue(TEXT("A key held into the close-up never opens a memo"), Terminal->GetState()->CurrentPanel() == Panel::Main);
    Terminal->ApplyReaderInput({}, .01f);
    Terminal->ApplyReaderInput(Select, .01f);
    TestTrue(TEXT("A fresh SELECT opens Read Memo"), Terminal->GetState()->CurrentPanel() == Panel::Doc);
    const auto* Filed = Phone->GetRecords().FindDocument(TEXT("memo:interoffice:0"));
    if (TestNotNull(TEXT("Opening the real memo files its authoritative ID"), Filed))
        TestTrue(TEXT("Actual memo appears as the authored phone note"), Filed->Floor == 4 && Filed->Note == Example.Note);
    Program->Raster(*Terminal->GetState(), FixedClock, Raster);
    TestTrue(TEXT("The authored DOC raster is rendered with the same palette and grid"), Raster.Num() == 720 * 400);

    Input Exit;
    Exit.exit = true;
    Terminal->ApplyReaderInput(Exit, .02f);
    TestFalse(TEXT("F3 closes without waiting for a panel change"), Terminal->IsReading());
    Phone->HandlePhoneInput(true, true);
    Phone->TickPhone({}, 0.f, .35f, true);
    const auto A73 = Phone->TickPhoneEvents(1., phoneEvents::Page::Notes, true);
    TestTrue(TEXT("The actually filed B3 memo releases the A73 cue in its real room"),
        A73.active == phoneEvents::Cue::B3ForeignNote && A73.resetNotesSelection);

    const uint32 Revision = Phone->GetRecords().GetRevision();
    if (TestTrue(TEXT("The same reader can be reopened"), Terminal->TryRead(*Phone, 4, Eye, -Normal)))
    {
        Terminal->ApplyReaderInput({}, .4f);
        Terminal->ApplyReaderInput(Select, .02f);
        TestEqual(TEXT("Re-opening identical wording does not file a duplicate"), Phone->GetRecords().GetRevision(), Revision);
        Terminal->CloseReader();
    }
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalDeckTest, "FrontRooms.Terminal.FirstActiveDeck",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalDeckTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration::terminal;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Terminal deck fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Terminal deck fixture host"), Owner)) return false;
    auto* CRT = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CRTMonitor/Kit_CRTMonitor_Kit_CRTMonitor_LOD0.Kit_CRTMonitor_Kit_CRTMonitor_LOD0"));
    if (!TestNotNull(TEXT("Actual imported Office CRT"), CRT)) return false;

    int32 MonitorCount = 0;
    const auto AddMonitor = [&]() -> UStaticMeshComponent&
    {
        auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
        Owner->AddInstanceComponent(Mesh);
        Mesh->SetStaticMesh(CRT);
        Mesh->RegisterComponent();
        Mesh->SetWorldLocation(FVector(900. * ++MonitorCount, 0., 0.));
        return *Mesh;
    };

    const TSharedRef<Deck> Run = MakeShared<Deck>(2554);
    const ZoneKey Zones[] = {{1, 2554, -3, 2}, {2, 2554, -3, 2}, {1, 20388, -3, 2}, {1, 2554, 0, 2},
        {1, 2554, -3, 3}, {2, 2554, 0, 2}, {3, 2554, -3, 2}, {4, 2554, -3, 2}};
    FString Error;
    TArray<UFrontRoomsOfficeTerminalComponent*> Terminals;
    for (const ZoneKey& Zone : Zones)
    {
        auto* Terminal = UFrontRoomsOfficeTerminalComponent::AttachDeferred(AddMonitor(), Run, Zone, Error);
        if (!TestNotNull(TEXT("A registered CRT mounts without loading a content file"), Terminal))
        {
            AddError(Error);
            return false;
        }
        TestNull(TEXT("A mounted CRT has no assigned program before ACTIVE"), Terminal->GetProgram());
        const FTransform Picture = Terminal->GetScreenPose();
        const FVector Normal = Picture.GetUnitAxis(EAxis::X);
        TestFalse(TEXT("A TELL-only CRT never offers READ"), Terminal->CanRead(Picture.GetLocation() + Normal * 100., -Normal));
        Terminals.Add(Terminal);
    }

    auto* Duplicate = UFrontRoomsOfficeTerminalComponent::AttachDeferred(AddMonitor(), Run, Zones[0], Error);
    TestNull(TEXT("Only one mounted presentation may claim the same floor and raw zone"), Duplicate);
    auto* Unseen = UFrontRoomsOfficeTerminalComponent::AttachDeferred(AddMonitor(), Run, {1, 2554, 8, -4}, Error);
    if (!TestNotNull(TEXT("Off-camera CRT can mount"), Unseen)) return false;
    Unseen->Detach();

    const int32 ActiveOrder[] = {3, 1, 0, 2, 7, 4, 6, 5};
    const TCHAR* Expected[] = {TEXT("terminal_2"), TEXT("terminal_1"), TEXT("interoffice"), TEXT("terminal_3"),
        TEXT("terminal_3"), TEXT("interoffice"), TEXT("terminal_2"), TEXT("terminal_1")};

    auto* First = Terminals[ActiveOrder[0]];
    if (!TestTrue(TEXT("First actual ACTIVE CRT gets the first authored set"), First->ActivateContent(Error)))
    {
        AddError(Error);
        return false;
    }
    TestEqual(TEXT("2554 starts with the authored terminal_2 file"), First->GetProgram()->GetSource(), FString(Expected[0]));

    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Owner);
    Phone->RegisterComponent();
    const FTransform Picture = First->GetScreenPose();
    const FVector Normal = Picture.GetUnitAxis(EAxis::X);
    if (!TestTrue(TEXT("The first live CRT opens its assigned program"), First->TryRead(*Phone, 1, Picture.GetLocation() + Normal * 100., -Normal)))
        return false;
    First->ApplyReaderInput({}, .22f);
    Input Down;
    Down.move = 1;
    First->ApplyReaderInput(Down, .01f);
    Input Select;
    Select.select = true;
    First->ApplyReaderInput(Select, .4f);
    TestTrue(TEXT("The real second memo is marked read"), First->GetState()->WasRead(1));

    First->Detach();
    auto* Revisit = UFrontRoomsOfficeTerminalComponent::AttachDeferred(AddMonitor(), Run, Zones[ActiveOrder[0]], Error);
    if (!TestNotNull(TEXT("The original raw zone can mount a new CRT when revisited"), Revisit)) return false;
    TestNull(TEXT("A revisiting CRT still defers its presentation until ACTIVE"), Revisit->GetProgram());
    if (!TestTrue(TEXT("Revisit loads its original assignment"), Revisit->ActivateContent(Error))) return false;
    TestEqual(TEXT("The content deal follows the raw zone, not the old monitor"), Revisit->GetProgram()->GetSource(), FString(Expected[0]));
    TestFalse(TEXT("A streamed unload closes the previous reading session"), Revisit->IsReading());
    TestEqual(TEXT("The last selected memo survives the old CRT"), Revisit->GetState()->Selected(), 1);
    TestTrue(TEXT("Read memo flags survive the old CRT"), Revisit->GetState()->WasRead(1));

    for (int32 Index = 1; Index < UE_ARRAY_COUNT(ActiveOrder); ++Index)
    {
        auto* Terminal = Terminals[ActiveOrder[Index]];
        if (!TestTrue(TEXT("Next CRT may activate"), Terminal->ActivateContent(Error)))
        {
            AddError(Error);
            return false;
        }
        TestEqual(FString::Printf(TEXT("Pinned seed first-ACTIVE deal %d"), Index),
            Terminal->GetProgram()->GetSource(), FString(Expected[Index]));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalViewTest, "FrontRooms.Terminal.ViewActivation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalViewTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration::terminal;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Terminal activation fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Monitor = AddTerminalViewFixture(*World);
    if (!TestNotNull(TEXT("Actual imported CRT and authored screen socket"), Monitor)) return false;

    FString Error;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::AttachDeferred(*Monitor, MakeShared<Deck>(2554), {1, 2554, -3, 2}, Error);
    if (!TestNotNull(TEXT("Deferred terminal mounts on the real CRT"), Terminal))
    {
        AddError(Error);
        return false;
    }
    const FTransform Face = Terminal->GetScreenPose();
    const FVector Centre = Face.GetLocation(), Normal = Face.GetUnitAxis(EAxis::X), Right = Face.GetUnitAxis(EAxis::Y);
    double Distance = 0.;
    const auto WantsFromFront = [&](double Reach, double CullDistance = UFrontRoomsOfficeTerminalComponent::DesktopCullDistanceCm)
    {
        const FVector Eye = Centre + Normal * Reach;
        return Terminal->WantsActive(Eye, TerminalTestFrustum(Eye, -Normal), Distance, CullDistance);
    };

    TestNull(TEXT("TELL has always deferred the program"), Terminal->GetProgram());
    TestEqual(TEXT("Desktop has two live display places"), UFrontRoomsOfficeTerminalComponent::DesktopLiveBudget, 2);
    TestTrue(TEXT("A front-facing CRT in the view is wanted at 7.99 m"), WantsFromFront(799.));
    TestTrue(TEXT("Viewer distance is measured to the glass in centimetres"), FMath::IsNearlyEqual(Distance, 799., .001));
    TestFalse(TEXT("A TELL CRT beyond 8 m does not enter the live set"), WantsFromFront(801.));
    const FVector FrontEye = Centre + Normal * 150.;
    TestFalse(TEXT("A CRT in front of the eye but outside the camera frustum is not wanted"),
        Terminal->WantsActive(FrontEye, TerminalTestFrustum(FrontEye, Right), Distance));
    const FVector BackEye = Centre - Normal * 150.;
    TestFalse(TEXT("A rear-facing CRT inside the frustum is not wanted"),
        Terminal->WantsActive(BackEye, TerminalTestFrustum(BackEye, Normal), Distance));

    if (!TestTrue(TEXT("First promotion assigns its authored program"), Terminal->SetDisplayActive(true, Error)))
    {
        AddError(Error);
        return false;
    }
    const auto* Assigned = Terminal->GetProgram();
    if (!TestNotNull(TEXT("The live display actually has a program"), Assigned)) return false;
    const auto* Remembered = Terminal->GetState();
    TestTrue(TEXT("A live CRT stays wanted until 8.5 m"), WantsFromFront(849.));
    TestFalse(TEXT("A live CRT beyond 8.5 m loses its subscription"), WantsFromFront(851.));
    TestTrue(TEXT("Reduced LOD cull uses ninety percent of cull plus the live slack"), WantsFromFront(499., 500.));
    TestFalse(TEXT("Reduced LOD cull can lower the live radius below 8 m"), WantsFromFront(501., 500.));

    TestTrue(TEXT("Releasing a live place restores TELL"), Terminal->SetDisplayActive(false, Error));
    TestFalse(TEXT("TELL does not report itself live"), Terminal->IsDisplayActive());
    TestTrue(TEXT("TELL retains the same assigned program and reader state"),
        Terminal->GetProgram() == Assigned && Terminal->GetState() == Remembered);
    TestFalse(TEXT("A demoted CRT may not use the live radius slack"), WantsFromFront(801.));
    TestFalse(TEXT("A TELL CRT does not offer READ even when aimed at"), Terminal->CanRead(FrontEye, -Normal));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalReadPathTest, "FrontRooms.Terminal.ReaderPath",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalReadPathTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Terminal reader path fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Monitor = AddTerminalViewFixture(*World);
    if (!TestNotNull(TEXT("Actual imported CRT with collision"), Monitor)) return false;
    FString Error;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::Attach(*Monitor, 0, Error);
    if (!TestNotNull(TEXT("The CRT can run its original program"), Terminal))
    {
        AddError(Error);
        return false;
    }

    const FTransform Face = Terminal->GetScreenPose();
    const FVector Centre = Face.GetLocation(), Normal = Face.GetUnitAxis(EAxis::X), Right = Face.GetUnitAxis(EAxis::Y);
    const FVector Eye = Centre + Normal * 120.;
    const FVector Destination = Centre + Normal * 25.1;
    const FFrontRoomsTerminalReadContext Context;
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Monitor->GetOwner());
    Phone->RegisterComponent();
    TestTrue(TEXT("The real CRT allows a clear near-read path"), Terminal->CanRead(Eye, -Normal, nullptr, &Context));

    auto* BlockerOwner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Reader path blocker host"), BlockerOwner)) return false;
    auto* Blocker = NewObject<UBoxComponent>(BlockerOwner);
    BlockerOwner->SetRootComponent(Blocker);
    Blocker->InitBoxExtent(FVector(2.));
    Blocker->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
    Blocker->SetCollisionResponseToAllChannels(ECR_Ignore);
    Blocker->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Blocker->SetWorldLocation(Centre + Normal * 70. + Right * 8.);
    Blocker->RegisterComponent();

    TestTrue(TEXT("The off-axis obstacle leaves a clear point ray to the glass"), Terminal->CanRead(Eye, -Normal));
    TestFalse(TEXT("The camera sphere rejects the same path"), Terminal->CanRead(Eye, -Normal, nullptr, &Context));
    TestFalse(TEXT("USE applies the same path rejection"), Terminal->TryRead(*Phone, 1, Eye, -Normal, nullptr, &Context));

    Blocker->SetBoxExtent(FVector(.25));
    Blocker->SetWorldLocation(Destination + Right * 14.);
    FHitResult Hit;
    TestFalse(TEXT("The 14 cm side obstacle lies outside even a 13 cm swept sphere"),
        World->SweepSingleByChannel(Hit, Eye, Destination, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(13.f)));
    TestTrue(TEXT("The 14 cm side obstacle touches the 15 cm destination stand-off sphere"),
        World->OverlapBlockingTestByChannel(Destination, FQuat::Identity, ECC_Visibility, FCollisionShape::MakeSphere(15.f)));
    TestFalse(TEXT("The clear sweep alone does not allow reading without stand-off"),
        Terminal->CanRead(Eye, -Normal, nullptr, &Context));
    TestFalse(TEXT("USE also rejects the blocked stand-off"), Terminal->TryRead(*Phone, 1, Eye, -Normal, nullptr, &Context));

    Blocker->SetWorldLocation(Destination + Right * 17.);
    TestTrue(TEXT("Moving the obstacle beyond 15 cm permits READ again"), Terminal->CanRead(Eye, -Normal, nullptr, &Context));
    TestTrue(TEXT("USE opens the real CRT after P6 succeeds"), Terminal->TryRead(*Phone, 1, Eye, -Normal, nullptr, &Context));
    Terminal->CloseReader();
    return true;
}

#endif
