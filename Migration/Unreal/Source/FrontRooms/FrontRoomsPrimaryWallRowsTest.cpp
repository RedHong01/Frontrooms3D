#include "FrontRoomsWallRows.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPrimaryWallRowsCapacity, "FrontRooms.Lighting.PrimaryWallRows",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPrimaryWallRowsCapacity::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The primary wall-row texture and its light-function bindings are verified with Direct3D 12."));
        return true;
    }

    using namespace FrontRoomsWallRows;
    constexpr int32 LampCount = 73; // Two full bridge batches and a partial third batch.
    constexpr int32 StartCell = -36;
    constexpr float Intensity = 1000.f;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Primary wall-row test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Primary wall-row fixture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    TArray<FCell> Cells;
    TArray<FLamp> Lamps;
    Cells.Reserve(LampCount);
    Lamps.Reserve(LampCount);
    for (int32 Index = 0; Index < LampCount; ++Index)
    {
        const int32 X = StartCell + Index;
        auto& Cell = Cells.AddDefaulted_GetRef();
        Cell.Built = 1;
        Cell.X = X;
        Cell.EastKind = EEdge::Wall;
        Cell.NorthKind = EEdge::Wall;
        Cell.Theme = 1; // Office blue channel has no tint multiplier.

        auto* Light = NewObject<USpotLightComponent>(Owner);
        Owner->AddInstanceComponent(Light);
        Light->SetupAttachment(Root);
        Light->SetMobility(EComponentMobility::Movable);
        Light->SetCastShadows(false);
        Light->SetRelativeLocation(FVector(150., (X + .5) * 300., 250.));
        Light->SetIntensity(Intensity);
        Light->RegisterComponent();
        Lamps.Add({Light, FIntPoint(X, 0), 1000.f, Intensity});
    }

    FState State;
    ON_SCOPE_EXIT { State.Reset(); };
    State.Refresh(*Root, Cells, Lamps);
    if (!TestEqual(TEXT("Rows beyond 32 bind across the entire primary table"), State.BoundLamps(), LampCount)) return false;
    const auto* Atlas = State.AirWallRows();
    if (!TestNotNull(TEXT("The primary RGBA16F atlas is allocated"), Atlas)) return false;
    TestEqual(TEXT("The shared light-function atlas uses all 256 row slots"), Atlas->GetSizeY(), PrimaryLampCapacity);
    TestEqual(TEXT("Each row retains its 512 direction bins"), Atlas->GetSizeX(), 512);

    for (const int32 Index : {0, 31, 32, 63, 64, LampCount - 1})
    {
        const auto& Lamp = Lamps[Index];
        const auto* Binding = Cast<UMaterialInstanceDynamic>(Lamp.Light->LightFunctionMaterial);
        FLinearColor Row;
        UTexture* BoundAtlas = nullptr;
        TestTrue(FString::Printf(TEXT("Native row %d addresses the correct texels in the one shared atlas"), Index),
            Binding && Binding->GetVectorParameterValue(FMaterialParameterInfo(TEXT("FixtureLamp")), Row) &&
            Row.A == static_cast<float>(Index) &&
            Binding->GetTextureParameterValue(FMaterialParameterInfo(TEXT("FixtureWalls")), BoundAtlas) &&
            BoundAtlas == Atlas);
        TestEqual(FString::Printf(TEXT("Unquantized wall data from row %d drives its occupied room tone"), Index),
            State.GetRoomTone(Lamp.Cell).Get(FLinearColor::Transparent).B, .3f + .7f / 1.6f, .001f);
    }

    TArray<FLamp> Portable;
    State.ReadAirLamps(Portable);
    TestTrue(TEXT("The Low air path keeps the first 32 native row indices"),
        Portable.Num() == 32 && Portable[0].Light == Lamps[0].Light && Portable.Last().Light == Lamps[31].Light);

    Lamps[64].Light->SetIntensity(0.f);
    State.Refresh(*Root, Cells, Lamps);
    TestTrue(TEXT("Brightness changes preserve the atlas resource and row count"),
        State.AirWallRows() == Atlas && State.BoundLamps() == LampCount);
    TestEqual(TEXT("The dimmed light in the third batch updates room tone without a rebake"),
        State.GetRoomTone(Lamps[64].Cell).Get(FLinearColor::Transparent).B, .3f, .001f);
    TestEqual(TEXT("A neighboring row retains its own full room tone"),
        State.GetRoomTone(Lamps[65].Cell).Get(FLinearColor::Transparent).B, .3f + .7f / 1.6f, .001f);
    return true;
}

#endif

