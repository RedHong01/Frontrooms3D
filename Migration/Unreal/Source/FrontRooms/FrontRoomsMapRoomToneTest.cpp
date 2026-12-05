#include "FrontRoomsWallRows.h"

#if WITH_DEV_AUTOMATION_TESTS
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsMapRoomToneTest, "FrontRooms.Lighting.MapRoomTone",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsMapRoomToneTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The wall-row and room-tone textures are verified with Direct3D 12."));
        return true;
    }

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Room tone test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Room tone fixture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* Spot = NewObject<USpotLightComponent>(Owner);
    Spot->SetupAttachment(Root);
    Spot->SetRelativeLocation(FVector(150., 150., 250.));
    Spot->SetIntensity(1000.f);
    Spot->RegisterComponent();

    using namespace FrontRoomsWallRows;
    TArray<FCell> Cells;
    for (int32 Index = 0; Index < 3; ++Index)
    {
        auto& Cell = Cells.AddDefaulted_GetRef();
        Cell.Built = 1;
        Cell.X = Index;
        Cell.EastKind = Index == 0 ? EEdge::Open : EEdge::Wall;
        Cell.NorthKind = EEdge::Wall;
        Cell.Theme = Index == 0 ? 0 : 1;
    }
    const TArray<FLamp> Lamps{{Spot, FIntPoint(0, 0), 1000.f, 1000.f}};
    FState State;
    ON_SCOPE_EXIT { State.Reset(); };
    State.Refresh(*Root, Cells, Lamps);
    const auto Warm = State.GetRoomTone(FIntPoint(0, 0));
    const auto Open = State.GetRoomTone(FIntPoint(1, 0));
    const auto Blocked = State.GetRoomTone(FIntPoint(2, 0));
    if (!TestTrue(TEXT("The native solver binds the live lamp and all three occupied cell tones"),
        State.BoundLamps() == 1 && Warm.IsSet() && Open.IsSet() && Blocked.IsSet())) return false;
    TestEqual(TEXT("The warm source cell follows the authored 1.6 fill normalization"),
        Warm->R, (.3f + .7f / 1.6f) * 1.05f, .001f);
    TestEqual(TEXT("The open neighbouring Office cell takes half of the source lamp contribution"),
        Open->B, .3f + .7f * .5f / 1.6f, .001f);
    TestEqual(TEXT("A solid wall preserves the Office ambient floor across the blocked boundary"),
        Blocked->B, .3f, .001f);
    TestFalse(TEXT("A cell outside the occupied map has no room tone"), State.GetRoomTone(FIntPoint(3, 0)).IsSet());

    Spot->SetIntensity(0.f);
    State.Refresh(*Root, Cells, Lamps);
    TestEqual(TEXT("Switching off a light updates the room even when wall topology is unchanged"),
        State.GetRoomTone(FIntPoint(0, 0)).Get(FLinearColor::Transparent).R, .3f * 1.05f, .001f);
    State.Refresh(*Root, Cells, {});
    TestEqual(TEXT("An occupied zone with no registered lamps retains its dark ambient floor"),
        State.GetRoomTone(FIntPoint(1, 0)).Get(FLinearColor::Transparent).B, .3f, .001f);
    return true;
}
#endif
