#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsSquareLamps.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleAirTest, "FrontRooms.Title.AirTransport",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleAirTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The title air runtime needs a rendering world."));
        return true;
    }
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Title air test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Title = World->SpawnActor<AFrontRoomsTitleCamera>();
    if (!TestNotNull(TEXT("Campaign title camera"), Title) ||
        !TestTrue(TEXT("The campaign's resident rooms and lights initialize"), Title->InitializeStream())) return false;

    Title->UpdateRooms(1.f / 60.f);
    const auto& State = Title->TitleAir;
    if (!TestTrue(TEXT("Normal title update supplies enabled retained room gate and spot components"),
        State.Frame() && State.Frame()->Gate.gate && !State.Frame()->Lamps.IsEmpty())) return false;

    TestTrue(TEXT("The opening troffers supply volumetric shafts"), State.LitShaftCount() > 0);
    TestTrue(TEXT("The same title spots feed haze and motes"), State.LampCount() > 0 && State.WorldMoteCount() > 0);
    const auto* Source = State.Frame()->Lamps.FindByPredicate([](const auto& Lamp)
    {
        return Lamp.LensHalfCm.X > 0. && Lamp.LensHalfCm.Y > 0.;
    });
    if (!TestNotNull(TEXT("Live spot reads its actual attached lens bounds"), Source)) return false;
    TestTrue(TEXT("Lens aperture and direct intensity remain physical"),
        Source->Spot.IsValid() && Source->LensHalfCm.X < Source->LensHalfCm.Y &&
        Source->UnityIntensity > 0.f && FMath::IsNearlyEqual(Source->Spot->Intensity / FrontRoomsSquareLamps::CandelaShare(*Source->Spot),
            Source->UnityIntensity * FrontRoomsPhotometry::CandelaPerUnityIntensity, .001f));

    auto Disabled = State.Frame()->Gate;
    Disabled.gate = false;
    Title->TitleAir.BeginFrame(Disabled);
    Title->TitleAir.FinishFrame(*Title->GetRootComponent(), Title->Camera->GetComponentLocation(), false);
    TestEqual(TEXT("Disabling the sole wall authority clears uploaded title spots"), State.Frame()->Lamps.Num(), 0);
    TestEqual(TEXT("Disabling the title gate stops mote rendering"), State.WorldMoteCount(), 0);
    TestEqual(TEXT("Disabling the title gate dims troffer shafts"), State.LitShaftCount(), 0);
    return true;
}
#endif
