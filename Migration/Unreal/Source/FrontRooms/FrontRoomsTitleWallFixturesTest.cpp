#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsTitleVignetteArt.h"
#include "FrontRoomsTitleWallFixtures.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsTitleWallFixturePlan.hpp"

namespace
{
    TArray<UStaticMeshComponent*> VisiblePlates(AActor& Owner)
    {
        TArray<UStaticMeshComponent*> Parts;
        Owner.GetComponents(Parts);
        Parts.RemoveAll([](const UStaticMeshComponent* Part)
        {
            const UStaticMesh* Mesh = Part->GetStaticMesh();
            if (!Mesh || !Part->IsVisible() || !Part->IsRegistered()) return true;
            const FString Name = Mesh->GetName();
            return Name.StartsWith(TEXT("Kit_OutletScrew")) ||
                (!Name.StartsWith(TEXT("Kit_Outlet")) && !Name.StartsWith(TEXT("Kit_JackPhone")) &&
                    !Name.StartsWith(TEXT("Kit_JackData")) && !Name.StartsWith(TEXT("Kit_JackBNC")));
        });
        return Parts;
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleWallFixturesTest, "FrontRooms.Title.WallFixtures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleWallFixturesTest::RunTest(const FString&)
{
    namespace Source = frontrooms::title_wall_fixtures;
    using frontrooms::wallfixture::FixtureClass;
    const auto Faces = Source::StreamFaces(false);
    TestTrue(TEXT("Unity's ten ordered title wall faces keep their inner wall, door return and baseboard coordinates"),
        Faces[0].start.x == -5.62f && Faces[4].start.x == 5.62f &&
        Faces[3].start.z == 9.f && Faces[8].start.z == 11.978f &&
        FMath::IsNearlyEqual(Faces[9].length, 4.42f, .00001f) && Faces[9].baseTop == .26f);
    const auto Lobby = frontrooms::wallfixture::PlanLocal(Source::LocalSeed(0), Faces, FixtureClass::StreamLobby);
    const auto Office = frontrooms::wallfixture::PlanLocal(Source::LocalSeed(1), Source::StreamFaces(true),
        FixtureClass::StreamOffice);
    if (!TestTrue(TEXT("The original opening Lobby and Office bank seeds both plan real fixture plates"),
        !Lobby.empty() && !Office.empty())) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Title fixture acceptance world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Title = World->SpawnActor<AFrontRoomsTitleCamera>();
    if (!TestTrue(TEXT("The real title actor builds the original initial stream slots"), Title && Title->InitializeStream()))
        return false;
    const auto Initial = VisiblePlates(*Title);
    const auto LobbyAfterFirstDoor = frontrooms::wallfixture::PlanLocal(Source::LocalSeed(1), Faces, FixtureClass::StreamLobby);
    int32 FirstRoom = 0, AcrossFirstDoor = 0, BehindSecondDoor = 0;
    for (const auto* Plate : Initial)
    {
        TestTrue(TEXT("Title plates use imported LOD0 and no collision during the Hold state"),
            Plate->GetStaticMesh()->GetName().EndsWith(TEXT("_LOD0")) && Plate->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        const double X = Plate->GetComponentLocation().X;
        if (X < 600.) ++FirstRoom;
        else if (X < 1800.) ++AcrossFirstDoor;
        else ++BehindSecondDoor;
    }
    AddInfo(FString::Printf(TEXT("Initial title portal: %d plates in the first slot, %d past the first shut door, %d past the second."),
        FirstRoom, AcrossFirstDoor, BehindSecondDoor));
    TestEqual(TEXT("The first actual title room shows its initial sequence-zero Lobby set"),
        FirstRoom, static_cast<int32>(Lobby.size()));
    TestEqual(TEXT("As in Unity the room past the first shut door pre-displays its own physical-slot set"),
        AcrossFirstDoor, static_cast<int32>(LobbyAfterFirstDoor.size()));
    TestEqual(TEXT("The second shut door culls every later wall fixture set"), BehindSecondDoor, 0);

    auto* Owner = World->SpawnActor<AActor>();
    auto* Wall = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Wall.M_Office_Wall"));
    if (!TestTrue(TEXT("The Office bank test has its actual authored painted wall"), Owner && Wall)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FrontRoomsTitleWallFixtures::FSlot Slot;
    ON_SCOPE_EXIT { Slot.Reset(); };
    FrontRoomsTitleVignetteArt::FInstance Art;
    Art.bHasVignette = true;
    Art.Wall = Wall;
    const FVector FarEye(90000., 0., 162.);
    Slot.Refresh(*Owner, *Root, Art, true, true, FarEye, 1.f, true);
    const auto Held = VisiblePlates(*Owner);
    TestEqual(TEXT("The native unbaked Office wall set uses the fixed Unity bank seed and LOD0 beyond its normal cull"),
        Held.Num(), static_cast<int32>(Office.size()));
    if (Held.IsEmpty()) return false;

    Slot.Refresh(*Owner, *Root, Art, true, true, FarEye, 1.f, false);
    TestTrue(TEXT("After title Hold releases, the original distance cull applies again"), VisiblePlates(*Owner).IsEmpty());
    Slot.Refresh(*Owner, *Root, Art, true, false, FVector::ZeroVector, 1.f, true);
    TestTrue(TEXT("A closed portal still hides its rendered wall fixture set during Hold"), VisiblePlates(*Owner).IsEmpty());

    UStaticMesh* BakedPlate = Held[0]->GetStaticMesh();
    Slot.Refresh(*Owner, *Root, Art, false, false, FVector::ZeroVector, 1.f, true);
    auto* Exported = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Exported);
    Exported->SetupAttachment(Root);
    Exported->SetStaticMesh(BakedPlate);
    Exported->RegisterComponent();
    Art.Parts.Add(Exported);
    Slot.Refresh(*Owner, *Root, Art, true, true, FVector::ZeroVector, 1.f, true);
    const auto Visible = VisiblePlates(*Owner);
    TestTrue(TEXT("An already-exported Office plate stays alone when its authored vignette returns"),
        Visible.Num() == 1 && Visible[0] == Exported);
    return true;
}

#endif
