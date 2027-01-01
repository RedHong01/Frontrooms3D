#include "FrontRoomsOfficeTerminal.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraTypes.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/StringConv.h"
#include "ConvexVolume.h"
#include "Engine/CollisionProfile.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "GameFramework/Actor.h"
#include "GameFramework/GameModeBase.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/PlayerInput.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "InputKeyEventArgs.h"
#include "Kismet/GameplayStatics.h"
#include "Math/RotationMatrix.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Misc/SecureHash.h"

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

    /** The keys that the bottom row names, made out from the picture's dots with the terminal's own letters. */
    FString NamedKeys(const UFrontRoomsOfficeTerminalComponent& Terminal)
    {
        using FProgram = FFrontRoomsOfficeTerminalProgram;
        constexpr int32 FaceWidth = 128, FirstArrow = 0x18, LastArrow = 0x1b;
        TArray<uint8> Face;
        TArray<FColor> Pixels;
        FFileHelper::LoadFileToArray(Face, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Terminal/TerminalFace.bin")));
        Terminal.GetProgram()->Raster(*Terminal.GetState(), FDateTime(2026, 12, 5, 1, 23), Pixels);
        if (Face.Num() < FaceWidth * 128 || Pixels.Num() != FProgram::Width * FProgram::Height) return {};

        FString Named, Word;
        for (int32 Column = 0; Column < FProgram::Columns; ++Column)
        {
            const FColor* Cell = &Pixels[(FProgram::Rows - 1) * 16 * FProgram::Width + Column * 9];
            TCHAR Letter = TEXT('?');
            for (int32 Slot = FirstArrow; Slot < 0x7f; ++Slot)
            {
                if (Slot > LastArrow && Slot < ' ') continue;
                bool bSame = true;
                for (int32 Dot = 0; bSame && Dot < 8 * 16; ++Dot)
                {
                    // No letter reaches into the ninth column, so the paper shows there.
                    const bool bInk = Cell[Dot / 8 * FProgram::Width + Dot % 8] != Cell[8];
                    bSame = bInk == (Face[(Slot / 16 * 16 + Dot / 8) * FaceWidth + Slot % 16 * 8 + Dot % 8] != 0);
                }
                if (!bSame) continue;
                Letter = Slot <= LastArrow ? TEXT("\u2191\u2193\u2192\u2190")[Slot - FirstArrow] : static_cast<TCHAR>(Slot);
                break;
            }
            if (Letter == TEXT('=')) Named += Named.IsEmpty() ? Word : TEXT(" ") + Word;
            if (Letter == TEXT('=') || Letter == TEXT(' ')) Word.Reset();
            else Word.AppendChar(Letter);
        }
        return Named;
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


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalLocalizedMemoTest, "FrontRooms.Terminal.LocalizedMemo",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalLocalizedMemoTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::terminal;
    const FDateTime FixedClock(2026, 12, 5, 1, 23);
    const auto BodyDigest = [](const FString& Body)
    {
        const FTCHARToUTF8 Encoded(*Body);
        uint8 Hash[20];
        FSHA1::HashBuffer(Encoded.Get(), Encoded.Length(), Hash);
        return BytesToHex(Hash, UE_ARRAY_COUNT(Hash));
    };

    // Body hashes and exact words are from the original Unity filing reducer at FixedClock, with the pages of c6fbf18f.
    struct FExpectedMemo
    {
        int32 ContentKey, Index;
        const TCHAR* Language;
        const TCHAR* Id;
        const TCHAR* Title;
        const TCHAR* Note;
        const TCHAR* BodyHash;
    };
    const FExpectedMemo Expected[] = {
        {0, 0, TEXT("zh-Hans"), TEXT("memo:interoffice:0"), TEXT("R.M., 物业部 · 火警须知"),
            TEXT("R.M. · 打破窗户会触发警报。"), TEXT("54CEEA259D2B357DAA177987443CD962D14725F2")},
        {0, 0, TEXT("ja"), TEXT("memo:interoffice:0"), TEXT("R.M., 設備管理 · 火災警報時の手順"),
            TEXT("R.M. · 窓を割ると警報が鳴ります。"), TEXT("93DA71B0BAB29AFE76401B4FAB9BBD90B3928923")},
        {0, 0, TEXT("ru"), TEXT("memo:interoffice:0"), TEXT("R.M., Хозчасть · При пожарной тревоге"),
            TEXT("R.M. · Разбитое окно включает тревогу."), TEXT("2140003A11BBA7FA82EF317916DA95CC0C704186")},
        {1, 1, TEXT("ja"), TEXT("memo:terminal_1:1"), TEXT("R.M., 設備管理 · 改装工事"),
            TEXT("R.M. · 工事完了まで、階が掲示の図と異なる場合があります。"), TEXT("0F825E0E50683A4FAA8F00445CDFD88CE6C08A7F")},
        {2, 0, TEXT("ru"), TEXT("memo:terminal_2:0"), TEXT("R.M., Хозчасть · Чистка ковролина"),
            TEXT("R.M. · В понедельник ковролин может быть ещё влажным."), TEXT("8F6F9FA0CB427F0000E833621C25E4808F6AB1F6")},
        {3, 1, TEXT("zh-Hans"), TEXT("memo:terminal_3:1"), TEXT("R.M., 物业部 · 禁止吸烟"),
            TEXT("R.M. · 自本月一日起，大楼内全面禁止吸烟。"), TEXT("9DBEEAF348AF34B937BA12D8B72C33D7EB8AF8D8")}
    };

    FString Error;
    for (const auto& Row : Expected)
    {
        const auto Program = FFrontRoomsOfficeTerminalProgram::Load(Row.ContentKey, Error);
        if (!TestTrue(TEXT("Packaged authored terminal program is available"), Program.IsValid()))
        {
            AddError(Error);
            return false;
        }
        const auto Memo = Program->BuildPhoneMemo(Row.Index, 4, FixedClock, Row.Language);
        const FString Label = FString::Printf(TEXT("%s %s"), Row.Language, Row.Id);
        TestTrue(Label + TEXT(" preserves original identity and source floor"),
            Memo.Id.Equals(Row.Id, ESearchCase::CaseSensitive) && Memo.Floor == 4);
        TestTrue(Label + TEXT(" uses the exact original title and note"),
            Memo.Title.Equals(Row.Title, ESearchCase::CaseSensitive) && Memo.Note.Equals(Row.Note, ESearchCase::CaseSensitive));
        TestEqual(Label + TEXT(" matches the entire original body including localized drill tokens"),
            BodyDigest(Memo.Body), FString(Row.BodyHash));
    }

    const auto Base = FFrontRoomsOfficeTerminalProgram::Load(0, Error);
    if (!TestTrue(TEXT("The base memo set is available for fallback"), Base.IsValid())) return false;
    const auto English = Base->BuildPhoneMemo(0, 4, FixedClock);
    const auto Fallback = Base->BuildPhoneMemo(0, 4, FixedClock, TEXT("not-a-locale"));
    TestTrue(TEXT("An unavailable locale retains the displayed English set and original ID"),
        Fallback.Id == English.Id && Fallback.Title == English.Title &&
        Fallback.Body == English.Body && Fallback.Note == English.Note);
    TestTrue(TEXT("An invalid memo index never produces a fileable ID"),
        Base->BuildPhoneMemo(2, 4, FixedClock, TEXT("ja")).Id.IsEmpty());

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Local refile test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Mesh = AddTerminalViewFixture(*World);
    if (!TestNotNull(TEXT("Actual imported office CRT for refile"), Mesh)) return false;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::Attach(*Mesh, 0, Error);
    if (!TestNotNull(TEXT("The actual terminal component attaches"), Terminal))
    {
        AddError(Error);
        return false;
    }
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Mesh->GetOwner());
    Phone->RegisterComponent();
    Phone->StartPhoneRun();
    Phone->TickPhone({}, 0.f, 0.f, true);
    const auto Face = Terminal->GetScreenPose();
    const FVector Normal = Face.GetUnitAxis(EAxis::X), Eye = Face.GetLocation() + Normal * 100.;
    if (!TestNotNull(TEXT("The in-memory settings cache is available"), GConfig)) return false;
    constexpr const TCHAR* Section = TEXT("FrontRooms");
    constexpr const TCHAR* Key = TEXT("Language");
    FString PreviousLanguage;
    const bool bHadLanguage = GConfig->GetString(Section, Key, PreviousLanguage, GGameUserSettingsIni);
    const auto* PreviousConfig = GConfig->FindConfigFile(GGameUserSettingsIni);
    const bool bWasDirty = PreviousConfig && PreviousConfig->Dirty;
    ON_SCOPE_EXIT
    {
        if (bHadLanguage) GConfig->SetString(Section, Key, *PreviousLanguage, GGameUserSettingsIni);
        else GConfig->RemoveKey(Section, Key, GGameUserSettingsIni);
        if (auto* File = GConfig->FindConfigFile(GGameUserSettingsIni)) File->Dirty = bWasDirty;
    };
    const auto OpenMemo = [&](int32 Floor, const TCHAR* Language)
    {
        GConfig->SetString(Section, Key, Language, GGameUserSettingsIni);
        if (!Terminal->TryRead(*Phone, Floor, Eye, -Normal)) return false;
        Terminal->ApplyReaderInput({}, .4f);
        Input Select;
        Select.select = true;
        Terminal->ApplyReaderInput(Select, .02f);
        const bool bOpenedMemo = Terminal->GetState()->CurrentPanel() == Panel::Doc;
        Terminal->CloseReader();
        return bOpenedMemo;
    };

    const FIntPoint FirstRoom(-3, 2), OtherRoom(7, -5);
    Phone->SetRecordFloor(4);
    Phone->EnterMapRoom(4, FirstRoom, FirstRoom, {}, TEXT("OFFICE"));
    if (!TestTrue(TEXT("The real terminal files an opened memo in Simplified Chinese"), OpenMemo(4, TEXT("zh-Hans"))))
        return false;
    const TCHAR* MemoId = Expected[0].Id;
    const auto* First = Phone->GetRecords().FindDocument(MemoId);
    if (!TestNotNull(TEXT("The authoring ID reaches the active phone"), First)) return false;
    TestTrue(TEXT("First filing captures the source room and localized words"),
        First->Floor == 4 && First->SourceRoom == FirstRoom && First->RoomName == TEXT("OFFICE") &&
        First->Title.Equals(Expected[0].Title, ESearchCase::CaseSensitive));
    Phone->OpenDocument(MemoId);
    const int32 OriginalCount = Phone->GetRecords().List(false).Num();
    Phone->SetRecordFloor(6);
    Phone->EnterMapRoom(6, OtherRoom, OtherRoom, {}, TEXT("HALL"));
    const uint32 OriginalRevision = Phone->GetRecords().GetRevision();
    if (!TestTrue(TEXT("Reading it in Japanese from another room refiles the original memo"), OpenMemo(6, TEXT("ja"))))
        return false;
    const auto* Refiled = Phone->GetRecords().FindDocument(MemoId);
    if (!TestNotNull(TEXT("Refiling preserves the original memo identity"), Refiled)) return false;
    TestTrue(TEXT("The refile replaces text and preserves read state and original floor and room"),
        Refiled->Title.Equals(Expected[1].Title, ESearchCase::CaseSensitive) &&
        Refiled->Note.Equals(Expected[1].Note, ESearchCase::CaseSensitive) &&
        Refiled->bOpened && Refiled->Floor == 4 && Refiled->SourceRoom == FirstRoom && Refiled->RoomName == TEXT("OFFICE"));
    TestEqual(TEXT("Refiling does not add a duplicate"), Phone->GetRecords().List(false).Num(), OriginalCount);
    TestTrue(TEXT("Refiling changed the record revision"), Phone->GetRecords().GetRevision() > OriginalRevision);
    const auto* FirstFloor = Phone->GetRecords().Floor(4);
    const auto* OtherFloor = Phone->GetRecords().Floor(6);
    const FFrontRoomsPhoneMapMark FirstMark{EFrontRoomsPhoneMapMark::DocumentSource, FirstRoom};
    const FFrontRoomsPhoneMapMark OtherMark{EFrontRoomsPhoneMapMark::DocumentSource, OtherRoom};
    TestTrue(TEXT("The map keeps only the first document-source mark"),
        FirstFloor && FirstFloor->Marks.Contains(FirstMark) && OtherFloor && !OtherFloor->Marks.Contains(OtherMark));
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

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalWorldTextTest, "FrontRooms.Terminal.WorldTextRaster",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeTerminalWorldTextTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::terminal;
    // Of Unity's own pictures of the four sets at c6fbf18f, where the offices' terminals have a face for every language.
    struct FProof { const TCHAR* Requested; const TCHAR* Screen; const TCHAR* Title; const TCHAR* Headlines; };
    constexpr FProof Cases[] = {
        {TEXT("en"), TEXT("en"), TEXT("86B20D2985A4AD21C0FBB6ABF175A6810184B0AB"), TEXT("E496EAF5382C76606D317CA197DDE16AAE649E90")},
        {TEXT("de"), TEXT("de"), TEXT("AABD3BD7810C51B83947CFA85AC6DE6DDED7B232"), TEXT("2D11718A992B95D787FDFBF96734C14A6278644C")},
        {TEXT("es"), TEXT("es"), TEXT("27F00B56B9EE1E9CC19CEAF5DAFCF4D760500FAF"), TEXT("8D14B638C8C267EDCD06BB0A27474535D8384512")},
        {TEXT("fr"), TEXT("fr"), TEXT("C9D18612270994CD39BC5E6F7D9615477D87968B"), TEXT("4D7C220E2F6CB619BA9E795E9018334E68A50758")},
        {TEXT("pt-BR"), TEXT("pt-BR"), TEXT("C9D18612270994CD39BC5E6F7D9615477D87968B"), TEXT("6597AADB432D4CC73C305CC73AB58F1805A4CCB2")},
        {TEXT("ru"), TEXT("ru"), TEXT("626FEF199FD1B1AFD50A84580BCA32B54EAAA574"), TEXT("2DCCEDDF5D5C8121C2FB76174FDC599A1552D7DC")},
        {TEXT("ja"), TEXT("ja"), TEXT("C5084D78EDBD7CEC1C0A1A85BF3CEF7E1EAAF76F"), TEXT("CE0FFC1137A9AF68520E7977F308D34C3E9B3DE7")},
        {TEXT("ko"), TEXT("ko"), TEXT("D60F1E1CC2AC138A7C1755A8826D8B562710BE46"), TEXT("17428A734568FE23AEC4B0343B4D5D839B2AAA63")},
        {TEXT("zh-Hans"), TEXT("zh-Hans"), TEXT("EF5287AD231F31AD0FFAC7DBE7FA3CD1B084318C"), TEXT("80516AD7A669D78B44D931E7D7EC4D1BA2B8FAF6")},
        {TEXT("zh-Hant"), TEXT("zh-Hant"), TEXT("7827417D78A33326D9442A6D1CEA86CB3D1B9853"), TEXT("BB51CD777EFF4D3E7BEB994A3382A0BADAE7417C")},
    };
    const FDateTime Clock(2026, 12, 5, 1, 23);
    TArray<FColor> Pixels;
    const auto Compare = [&](const FFrontRoomsOfficeTerminalProgram& Program, const State& Current, const FProof& Case)
    {
        Program.Raster(Current, Clock, Pixels);
        if (!TestEqual(TEXT("720x400 reconstructed CRT raster"), Pixels.Num(), 720 * 400)) return false;
        const auto Digest = [&](int32 FirstRow, int32 Rows)
        {
            const int32 RowPixels = 720 * 16;
            return FSHA1::HashBuffer(Pixels.GetData() + FirstRow * RowPixels, Rows * RowPixels * sizeof(FColor)).ToString();
        };
        const FString Context = Program.GetSource() + TEXT(" ") + Case.Requested;
        bool bPass = TestEqual(Context + TEXT(" resolves the screen language separately from the phone"), Program.GetScreenLanguage(), FString(Case.Screen));
        bPass &= TestEqual(Context + TEXT(" matches actual bitmap pixels in the 9x16 title cells"), Digest(0, 1).ToUpper(), FString(Case.Title));
        bPass &= TestEqual(Context + TEXT(" matches the original C20 and W18 headline and secondary grids"), Digest(2, 13).ToUpper(), FString(Case.Headlines));
        if (!bPass)
        {
            FString Rows, FrameFolder;
            for (int32 Row = 2; Row < 15; ++Row)
                Rows += FString::Printf(TEXT(" %d=%s"), Row, *Digest(Row, 1));
            AddInfo(Context + Rows);
            if (FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), FrameFolder))
            {
                const FString Path = FrameFolder / (Context.Replace(TEXT(" "), TEXT("-")) + TEXT(".bgra"));
                const auto Bytes = MakeArrayView(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor));
                if (FFileHelper::SaveArrayToFile(Bytes, *Path)) AddInfo(FString::Printf(TEXT("Captured CRT test raster: %s"), *Path));
            }
        }
        return bPass;
    };
    for (int32 Key = 0; Key <= 3; ++Key)
    {
        FString Error;
        auto Program = FFrontRoomsOfficeTerminalProgram::Load(Key, Error);
        if (!TestTrue(Error, Program.IsValid())) return false;
        for (const FProof& Case : Cases)
        {
            Program->SetDisplayLanguage(Case.Requested);
            const State Initial(Program->GetShape(Clock));
            if (!Compare(*Program, Initial, Case)) return false;
        }
    }

    FString UserDir, Explicit;
    auto* Branch = GConfig ? GConfig->FindBranch(FName(TEXT("GameUserSettings")), GGameUserSettingsIni) : nullptr;
    if (!TestTrue(TEXT("Mounted CRT language switch uses a disposable profile without a fixed language command"),
        FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir) && Branch &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Branch->IniPath), FPaths::ConvertRelativePathToFull(UserDir)) &&
        !FParse::Value(FCommandLine::Get(), TEXT("frLanguage="), Explicit) &&
        !FParse::Param(FCommandLine::Get(), TEXT("frLanguage")))) return false;

    auto& Settings = Branch->InMemoryFile;
    FString Previous;
    const bool bHadLanguage = GConfig->GetString(TEXT("FrontRooms"), TEXT("Language"), Previous, GGameUserSettingsIni);
    const bool bNoSave = Settings.NoSave, bDirty = Settings.Dirty;
    Settings.NoSave = true;
    ON_SCOPE_EXIT
    {
        if (bHadLanguage) GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Previous, GGameUserSettingsIni);
        else GConfig->RemoveKey(TEXT("FrontRooms"), TEXT("Language"), GGameUserSettingsIni);
        Settings.NoSave = bNoSave;
        Settings.Dirty = bDirty;
    };
    GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), TEXT("en"), GGameUserSettingsIni);
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The CRT fixture has a real world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Mesh = AddTerminalViewFixture(*World);
    if (!TestNotNull(TEXT("The fixture uses an imported office CRT"), Mesh)) return false;
    FString Error;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::Attach(*Mesh, 0, Error);
    if (!TestNotNull(Error, Terminal)) return false;
    const auto* Machine = Terminal->GetState();
    if (!Machine || !Compare(*Terminal->GetProgram(), *Machine, Cases[0])) return false;

    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Mesh->GetOwner());
    Phone->RegisterComponent();
    const FTransform Screen = Terminal->GetScreenPose();
    const FVector Normal = Screen.GetUnitAxis(EAxis::X);
    if (!TestTrue(TEXT("READ opens the original CRT on MAIN"), Terminal->TryRead(*Phone, 1, Screen.GetLocation() + Normal * 120., -Normal)))
        return false;
    Terminal->ApplyReaderInput({}, .4f);
    Input Select;
    Select.select = true;
    Terminal->ApplyReaderInput(Select, .02f);
    if (!TestTrue(TEXT("Original CRT input opens and marks the memo"), Machine->CurrentPanel() == Panel::Doc && Machine->WasRead(0)))
        return false;

    auto* Tickable = static_cast<UActorComponent*>(Terminal);
    GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), TEXT("ru"), GGameUserSettingsIni);
    Tickable->TickComponent(0.f, LEVELTICK_PauseTick, &Tickable->PrimaryComponentTick);
    TestTrue(TEXT("The mounted display updates in its paused tick, preserving the open memo and read flags"),
        Terminal->GetProgram()->GetScreenLanguage() == TEXT("ru") && Terminal->GetState() == Machine &&
        Machine->IsOpen() && Machine->CurrentPanel() == Panel::Doc && Machine->Memo() == 0 && Machine->WasRead(0));
    Terminal->CloseReader();
    GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), TEXT("ja"), GGameUserSettingsIni);
    Tickable->TickComponent(0.f, LEVELTICK_PauseTick, &Tickable->PrimaryComponentTick);
    TestTrue(TEXT("The same CRT retains the read mark when Settings goes on to a language with full-width letters"),
        Terminal->GetProgram()->GetScreenLanguage() == TEXT("ja") && Terminal->GetState() == Machine &&
        Machine->CurrentPanel() == Panel::Main && Machine->WasRead(0));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalReaderViewTest, "FrontRooms.Terminal.ReaderView",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// The picture on a real monitor through the reader's camera, for every shape of screen: whole, and as large as it can be.
bool FFrontRoomsOfficeTerminalReaderViewTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world for the reader's view"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Monitor = AddTerminalViewFixture(*World);
    if (!TestNotNull(TEXT("An office monitor"), Monitor)) return false;
    FString Error;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::Attach(*Monitor, 0, Error);
    if (!TestNotNull(Error, Terminal)) return false;
    const FTransform Face = Terminal->GetScreenPose();
    const FVector Normal = Face.GetUnitAxis(EAxis::X);

    struct FScreen { const TCHAR* Name; double Aspect; };
    constexpr FScreen Screens[] = {{TEXT("9:16"), 9. / 16.}, {TEXT("4:3"), 4. / 3.}, {TEXT("16:9"), 16. / 9.}, {TEXT("19.5:9"), 19.5 / 9.}};
    for (const bool bPhone : {false, true})
    for (const FScreen& Shown : Screens)
    {
        FMinimalViewInfo View;
        View.Location = Face.GetLocation() + Normal * 25.1;
        View.Rotation = FRotationMatrix::MakeFromXZ(-Normal, Face.GetUnitAxis(EAxis::Z)).Rotator();
        View.FOV = static_cast<float>(UFrontRoomsOfficeTerminalComponent::ReadingFov(Shown.Aspect, bPhone));
        View.AspectRatio = static_cast<float>(Shown.Aspect);
        FMatrix ViewMatrix, Projection, ViewProjection;
        UGameplayStatics::CalculateViewProjectionMatricesFromMinimalView(View, {}, ViewMatrix, Projection, ViewProjection);
        // The picture is 27.6 by 20.7 cm. A share of 1 reaches the edges of the view.
        double Wide = 0., High = 0.;
        for (const double Y : {-13.8, 13.8})
        for (const double Z : {-10.35, 10.35})
        {
            const FVector4 Corner = ViewProjection.TransformFVector4(FVector4(Face.TransformPosition(FVector(0., Y, Z)), 1.));
            Wide = FMath::Max(Wide, FMath::Abs(Corner.X / Corner.W));
            High = FMath::Max(High, FMath::Abs(Corner.Y / Corner.W));
        }
        const FString Label = FString::Printf(TEXT("%s %s: %.3f of the width and %.3f of the height"), bPhone ? TEXT("Phone") : TEXT("Monitor"), Shown.Name, Wide, High);
        TestTrue(Label + TEXT(" shows every column and every row"), Wide < 1. && High < 1.);
        // As high as its kind of screen wants it, or as wide as the original lets it be in a view that is too narrow for that.
        TestTrue(Label + TEXT(" is as large as it can be"),
            FMath::IsNearlyEqual(High, bPhone ? .95 : .70, .002) || FMath::IsNearlyEqual(Wide, bPhone ? .980 : .862, .002));
    }
    return !HasAnyErrors();
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeTerminalReaderKeysTest, "FrontRooms.Terminal.ReaderKeys",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

// A player's own keys, from the press to what the screen shows: whose they are, where they were moved to, and the ones that are never held.
bool FFrontRoomsOfficeTerminalReaderKeysTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::terminal;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world that a reader can hold"), World)) return false;
    auto* Game = NewObject<UGameInstance>(GEngine);
    auto& Context = GEngine->CreateNewWorldContext(EWorldType::Game);
    Context.OwningGameInstance = Game;
    Context.SetCurrentWorld(World);
    World->SetGameInstance(Game);
    Game->Init();
    auto* Preview = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Touch.HudPreview"));
    const int32 OldPreview = Preview ? Preview->GetInt() : 0;
    const double OldDelta = FApp::GetDeltaTime();
    ON_SCOPE_EXIT
    {
        if (Preview) Preview->Set(OldPreview, ECVF_SetByCode);
        FApp::SetDeltaTime(OldDelta);
        World->EndPlay(EEndPlayReason::Quit);
        Game->Shutdown();
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    World->GetWorldSettings()->DefaultGameMode = AGameModeBase::StaticClass();
    const FURL URL;
    if (!TestTrue(TEXT("Its game mode, which pauses"), World->SetGameMode(URL))) return false;
    World->InitializeActorsForPlay(URL);
    World->BeginPlay();
    auto* Controller = World->SpawnActor<APlayerController>();
    auto* Monitor = AddTerminalViewFixture(*World);
    if (!TestTrue(TEXT("A player with a view, and a monitor"), Controller && Controller->PlayerCameraManager && Monitor && Preview)) return false;
    auto* Hands = NewObject<UPlayerInput>(Controller);
    Controller->PlayerInput = Hands;
    FString Error;
    auto* Terminal = UFrontRoomsOfficeTerminalComponent::Attach(*Monitor, 0, Error);
    if (!TestNotNull(Error, Terminal)) return false;
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Monitor->GetOwner());
    Phone->RegisterComponent();
    const FTransform Face = Terminal->GetScreenPose();
    const FVector Normal = Face.GetUnitAxis(EAxis::X);
    const auto* Machine = Terminal->GetState();

    constexpr float FrameSeconds = .05f;
    FApp::SetDeltaTime(FrameSeconds);
    auto* Tickable = static_cast<UActorComponent*>(Terminal);
    const auto Frames = [&](int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
        {
            Hands->ProcessInputStack({}, FrameSeconds, true);
            Tickable->TickComponent(FrameSeconds, LEVELTICK_PauseTick, &Tickable->PrimaryComponentTick);
        }
    };
    const auto Send = [Hands](const FKey& Key, EInputEvent Event, float Depressed)
    {
        Hands->InputKey(FInputKeyEventArgs::CreateSimulated(Key, Event, Depressed));
    };
    // Held for a frame, and then a moment in which the screen gets ready for the next key.
    const auto Press = [&](const FKey& Key)
    {
        Send(Key, IE_Pressed, 1.f);
        Frames(1);
        Send(Key, IE_Released, 0.f);
        Frames(8);
    };
    // Pressed and let go before the next frame sees it.
    const auto Flick = [&](const FKey& Key)
    {
        Send(Key, IE_Pressed, 1.f);
        Send(Key, IE_Released, 0.f);
        Frames(1);
    };
    const auto Open = [&]
    {
        const bool bOpened = Terminal->TryRead(*Phone, 1, Face.GetLocation() + Normal * 100., -Normal, Controller);
        Frames(8);
        return bOpened && Terminal->IsReading() && World->IsPaused();
    };
    const auto IsLeft = [&] { return !Terminal->IsReading() && !World->IsPaused(); };

    // A tablet with a keyboard beside it.
    Preview->Set(1, ECVF_SetByCode);
    if (!TestTrue(TEXT("The screen is read, and the game waits"), Open())) return false;
    TestEqual(TEXT("A tablet's keyboard needs no F keys on the menu"), NamedKeys(*Terminal), FString(TEXT("Enter E")));
    Press(EKeys::Enter);
    TestTrue(TEXT("Enter opens the first page"), Machine->CurrentPanel() == Panel::Doc && Machine->Memo() == 0);
    TestEqual(TEXT("Nor on a page"), NamedKeys(*Terminal), FString(TEXT("Bksp E \u2190/\u2192")));
    Flick(EKeys::Android_Volume_Up);
    Flick(EKeys::Android_Back);
    TestTrue(TEXT("Back goes back to the menu, let go at once as it is"), Machine->CurrentPanel() == Panel::Main && Terminal->IsReading());
    TestEqual(TEXT("The device's own buttons are no pad"), NamedKeys(*Terminal), FString(TEXT("Enter E")));

    Frames(8);
    Flick(EKeys::MouseScrollDown);
    TestEqual(TEXT("A notch of the wheel lights the next line"), Machine->Selected(), 1);
    Flick(EKeys::MouseScrollDown);
    Frames(8);
    TestEqual(TEXT("More of them in the same turn light no other"), Machine->Selected(), 1);
    Flick(EKeys::MouseScrollUp);
    TestEqual(TEXT("A turn back lights the one before it"), Machine->Selected(), 0);
    Frames(8);

    // Back moved from S to D, and right from D to F.
    Hands->RemoveAxisMapping(FInputAxisKeyMapping(TEXT("MoveForward"), EKeys::S, -1.f));
    Hands->AddAxisMapping(FInputAxisKeyMapping(TEXT("MoveForward"), EKeys::D, -1.f));
    Hands->RemoveAxisMapping(FInputAxisKeyMapping(TEXT("MoveRight"), EKeys::D, 1.f));
    Hands->AddAxisMapping(FInputAxisKeyMapping(TEXT("MoveRight"), EKeys::F, 1.f));
    Press(EKeys::S);
    TestEqual(TEXT("A key that nobody walks with any more moves nothing"), Machine->Selected(), 0);
    Press(EKeys::D);
    TestEqual(TEXT("The player's key for back goes down a line"), Machine->Selected(), 1);
    Press(EKeys::W);
    TestEqual(TEXT("And the one for forward up again"), Machine->Selected(), 0);
    Press(EKeys::Enter);
    Press(EKeys::D);
    TestTrue(TEXT("On a page it goes down a line at most"), Machine->CurrentPanel() == Panel::Doc && Machine->Memo() == 0 && Machine->Scroll() <= 1);
    Press(EKeys::F);
    TestTrue(TEXT("The one for right turns the page"), Machine->Memo() == 1 || Machine->Scroll() > 1);
    Press(EKeys::E);
    TestTrue(TEXT("The key for using things leaves, and the game goes on"), IsLeft());

    Hands->RemoveActionMapping(FInputActionKeyMapping(TEXT("Interact"), EKeys::E));
    Hands->AddActionMapping(FInputActionKeyMapping(TEXT("Interact"), EKeys::G));
    if (!TestTrue(TEXT("The screen is read again"), Open())) return false;
    TestEqual(TEXT("It names the key that was chosen since"), NamedKeys(*Terminal), FString(TEXT("Enter G")));
    Press(EKeys::E);
    TestTrue(TEXT("The old one does nothing"), Terminal->IsReading());

    Send(EKeys::Gamepad_LeftX, IE_Axis, .1f);
    Frames(2);
    TestEqual(TEXT("A stick that trembles takes no names over"), NamedKeys(*Terminal), FString(TEXT("Enter G")));
    Press(EKeys::Gamepad_DPad_Down);
    TestEqual(TEXT("A press on the pad does"), NamedKeys(*Terminal), FString(TEXT("A X")));
    Send(EKeys::MouseX, IE_Axis, 3.f);
    Frames(2);
    TestEqual(TEXT("A nudged mouse does not take them back"), NamedKeys(*Terminal), FString(TEXT("A X")));
    Press(EKeys::Gamepad_FaceButton_Left);
    TestTrue(TEXT("The pad leaves with its own button"), IsLeft());

    // At a desk.
    Preview->Set(0, ECVF_SetByCode);
    if (!TestTrue(TEXT("The screen is read at a desk"), Open())) return false;
    TestEqual(TEXT("With the period's keys, or a Mac's"), NamedKeys(*Terminal), FString(PLATFORM_MAC ? TEXT("Return G") : TEXT("F1 Enter F3")));
    Press(EKeys::Escape);
    TestTrue(TEXT("Escape leaves from the menu"), IsLeft());
    return !HasAnyErrors();
}

#endif
