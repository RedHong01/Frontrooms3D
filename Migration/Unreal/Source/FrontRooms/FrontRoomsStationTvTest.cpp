#include "FrontRoomsStationTv.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Camera/CameraComponent.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsStationEnvironment.h"
#include "GameFramework/Actor.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsStationBeacon.hpp"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationBeaconCurveTest, "FrontRooms.Station.BeaconCurve",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationBeaconCurveTest::RunTest(const FString& Parameters)
{
    using namespace frontrooms::migration::stationBeacon;
    TestEqual(TEXT("One metre reference gain"), GainDb(1.f, 0), 0.f, .01f);
    TestEqual(TEXT("Near path inverse square gain"), GainDb(3.f, 0), -9.5424f, .01f);
    TestEqual(TEXT("Both shut doors attenuate the 30 m path"), GainDb(30.f, 2), -26.5f, .01f);
    TestEqual(TEXT("Both shut doors filter the same 30 m path"), CutoffHz(30.f, 2), 288.f, .01f);
    TestEqual(TEXT("Ninety metre cutoff"), CutoffHz(90.f, 0), 250.f, .01f);
    TestEqual(TEXT("One hundred metre path is inaudible"), GainDb(100.f, 0), -80.f, .01f);
    TestEqual(TEXT("Shut door cutoff has a 100 Hz floor"), CutoffHz(90.f, 5), 100.f, .01f);
    TestEqual(TEXT("Handheld gain agrees with desktop below 15 m"), GainDb(14.999f, 3, true), GainDb(14.999f, 3), .001f);
    TestEqual(TEXT("Handheld cut-off agrees with desktop below 15 m"), CutoffHz(14.999f, 5, true), CutoffHz(14.999f, 5), .001f);
    TestEqual(TEXT("Handheld path adds four decibels at 15 m"), GainDb(15.f, 2, true), -22.f, .01f);
    TestEqual(TEXT("Handheld path preserves frequencies above its 600 Hz floor"), CutoffHz(15.f, 2, true), 900.f, .01f);
    TestEqual(TEXT("Handheld path preserves 600 Hz through two shut doors at 30 m"), CutoffHz(30.f, 2, true), 600.f, .01f);
    TestEqual(TEXT("Handheld path is still inaudible at 100 m"), GainDb(100.f, 0, true), -80.f, .01f);
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationTvTest, "FrontRooms.Station.Broadcast",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationTvTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Station broadcast test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Actor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Station environment actor"), Actor)) return false;
    auto* Root = NewObject<USceneComponent>(Actor);
    Actor->SetRootComponent(Root);
    Root->RegisterComponent();

    FString Error;
    FFrontRoomsStationEnvironmentData Data;
    if (!TestTrue(TEXT("The authored upper station catalog loads"),
        FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error)))
    {
        AddError(Error);
        return false;
    }
    FFrontRoomsStationEnvironment Station;
    if (!TestTrue(TEXT("The actual station dressing installs"), BuildFrontRoomsStationEnvironment(*Actor, *Root, Data, {}, Station)))
        return false;
    ON_SCOPE_EXIT { DestroyFrontRoomsStationEnvironment(*Actor, Station); };
    auto* Tv = Station.Television.Get();
    if (!TestNotNull(TEXT("The installed CRT owns the broadcast component"), Tv)) return false;
    TestTrue(TEXT("Original nonUFS media was staged by the build"),
        FPaths::FileExists(FPaths::ProjectContentDir() / TEXT("Movies/FrontRooms_Ad_01.mp4")));
    for (const TCHAR* Language : {TEXT("zh-Hans"), TEXT("zh-Hant"), TEXT("ja"), TEXT("ko"), TEXT("de"), TEXT("fr"), TEXT("es"), TEXT("pt-BR"), TEXT("ru")})
        TestTrue(FString::Printf(TEXT("The film in %s is staged too"), Language),
            FPaths::FileExists(FPaths::ProjectContentDir() / FString::Printf(TEXT("Movies/FrontRooms_Ad_01_%s.mp4"), Language)));
    TestTrue(TEXT("The native controller loaded 160 authored RGB/Y samples"), Tv->HasAuthoredTrack());

    auto* Cabinet = static_cast<UStaticMeshComponent*>(nullptr);
    TInlineComponentArray<UStaticMeshComponent*> Props(Actor);
    for (auto* Part : Props)
        if (Part->GetStaticMesh() && Part->GetStaticMesh()->GetName() == TEXT("Kit_CRTTV_Station_Kit_CRTTV_Station_LOD0"))
            Cabinet = Part;
    if (!TestNotNull(TEXT("The TV is the original imported station kit"), Cabinet)) return false;
    TestTrue(TEXT("Picture and light follow the bracket's front-down orientation"),
        FMath::IsNearlyEqual(Cabinet->GetForwardVector().Z, -FMath::Sin(FMath::DegreesToRadians(20.)), .001));
    TestTrue(TEXT("Light starts two centimetres in front of the authored screen anchor"),
        Tv->ScreenWorldPosition().Equals(Cabinet->GetComponentTransform().TransformPosition(FVector(26.5, 0., 28.4)), .1));

    const auto Advance = [Tv](float Seconds)
    {
        static_cast<UActorComponent*>(Tv)->TickComponent(Seconds, LEVELTICK_All, &Tv->PrimaryComponentTick);
    };
    Advance(.25f);
    TestEqual(TEXT("A sealed start door holds the independent TV light dark"), Tv->GetShownAuthoredIntensity(), 0.f);
    Tv->SetStartLampsNorth(1.f);
    Advance(.12f);
    const float Tau = FrontRoomsProceduralLighting::GetReduceFlashing() ? .50f : .12f;
    const float SourceTarget = 4.841679f;
    TestTrue(TEXT("Start release follows the current original light sample and comfort smoothing"),
        FMath::IsNearlyEqual(Tv->GetShownAuthoredIntensity(), SourceTarget * (1.f - FMath::Exp(-.12f / Tau)), .002f));
    Tv->TakeKey();
    Advance(.30f);
    TestTrue(TEXT("Taking the floor key fades through the first half of the shutdown"), Tv->GetShownAuthoredIntensity() > .001f);
    Advance(.301f);
    TestEqual(TEXT("Light is fully off after the authored 0.60 seconds"), Tv->GetShownAuthoredIntensity(), 0.f);
    Tv->SetStartLampsNorth(1.f);
    Advance(2.f);
    TestEqual(TEXT("A later door release cannot re-power the taken floor's TV"), Tv->GetShownAuthoredIntensity(), 0.f);
    return true;
}

namespace
{
    class FVerifyTvDecode final : public IAutomationLatentCommand
    {
    public:
        FVerifyTvDecode(FAutomationTestBase& InTest, UWorld& InWorld, UFrontRoomsStationTvComponent& InTv,
            UCameraComponent& InCamera, APlayerController& InController)
            : Test(InTest), World(&InWorld), Tv(&InTv), Camera(&InCamera), Controller(&InController),
              Timeout(FPlatformTime::Seconds() + 15.) {}

        ~FVerifyTvDecode() override
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        bool Update() override
        {
            static_cast<UActorComponent*>(Tv)->TickComponent(.016f, LEVELTICK_All, &Tv->PrimaryComponentTick);
            if (Tv->HasDecodedPicture())
            {
                Test.AddInfo(TEXT("The native player opened, decoded and displayed the original authored MP4."));
                Test.TestTrue(TEXT("The physical screen of the authored cabinet supplies WATCH after decode"),
                    Tv->CanWatch(*Camera, *Controller, 0.));
                const FVector RayStart = Camera->GetComponentLocation();
                const FVector RayDirection = Camera->GetForwardVector();
                Camera->SetWorldRotation(FQuat(FVector::UpVector, FMath::DegreesToRadians(28.)) * Camera->GetComponentQuat());
                Test.TestFalse(TEXT("The viewer's reticle no longer points at the screen"), Tv->CanWatch(*Camera, *Controller, 0.));
                Test.TestTrue(TEXT("An off-centre ray at the TV opens a live shot without pausing the ad or room"),
                    Tv->OpenWatchFromRay(*Camera, *Controller, 0., RayStart, RayDirection) &&
                    Tv->IsWatching() && !World->IsPaused() && Tv->HasDecodedPicture());
                Tv->TakeKey();
                Test.TestFalse(TEXT("Taking the key closes the actual video and removes the picture immediately"), Tv->HasDecodedPicture());
                Test.TestFalse(TEXT("Power loss dismisses WATCH and releases the player immediately"),
                    Tv->IsWatching() || Controller->IsMoveInputIgnored());
                return true;
            }
            if (FPlatformTime::Seconds() <= Timeout) return false;
            Test.AddError(TEXT("Native station video did not display a decoded frame after OpenSource."));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld* World;
        UFrontRoomsStationTvComponent* Tv;
        UCameraComponent* Camera;
        APlayerController* Controller;
        double Timeout;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationTvDecode, "FrontRooms.Station.BroadcastDecode",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationTvDecode::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Video decode is checked separately with a rendering RHI."));
        return true;
    }

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Rendered TV test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    auto* Actor = World->SpawnActor<AActor>();
    auto* Controller = World->SpawnActor<APlayerController>();
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CRTTV_Station/"
        "Kit_CRTTV_Station_Kit_CRTTV_Station_LOD0.Kit_CRTTV_Station_Kit_CRTTV_Station_LOD0"));
    if (!TestNotNull(TEXT("Rendered cabinet owner"), Actor) || !TestNotNull(TEXT("Rendered test controller"), Controller) ||
        !TestNotNull(TEXT("Imported station CRT cabinet"), Mesh)) return false;

    // Editor automation owns a detached Game world. In that world the controller has not
    // reached the normal GameMode initialization that creates and registers its camera.
    if (!Controller->PlayerCameraManager)
    {
        FActorSpawnParameters CameraSpawn;
        CameraSpawn.Owner = Controller;
        Controller->PlayerCameraManager = World->SpawnActor<APlayerCameraManager>(CameraSpawn);
        if (!TestNotNull(TEXT("Rendered test camera manager"), Controller->PlayerCameraManager.Get())) return false;
        Controller->PlayerCameraManager->InitializeFor(Controller);
    }
    Controller->SetAsLocalPlayerController();
    World->AddController(Controller);

    auto* Cabinet = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Cabinet);
    Cabinet->SetStaticMesh(Mesh);
    Cabinet->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Cabinet->RegisterComponent();
    auto* Tv = NewObject<UFrontRoomsStationTvComponent>(Actor);
    Actor->AddInstanceComponent(Tv);
    Tv->RegisterComponent();
    if (!TestTrue(TEXT("The native station TV configures"), Tv->Configure(*Cabinet))) return false;
    Tv->SetStartLampsNorth(1.f);

    Cabinet->SetWorldLocationAndRotation(FVector(0., 0., 203.), FRotator(-20., 0., 0.));
    auto* ViewActor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("A physical viewport camera for the native TV"), ViewActor)) return false;
    auto* Camera = NewObject<UCameraComponent>(ViewActor);
    ViewActor->SetRootComponent(Camera);
    Camera->RegisterComponent();
    Camera->SetFieldOfView(108.5f);

    FMinimalViewInfo View;
    View.Location = Tv->ScreenWorldPosition() + FVector(120., 0., 0.);
    View.Location.Z = 162.;
    View.Rotation = (Tv->ScreenWorldPosition() - View.Location).Rotation();
    Camera->SetWorldLocationAndRotation(View.Location, View.Rotation);
    Controller->PlayerCameraManager->FillCameraCache(View);
    TestFalse(TEXT("The high TV provides no WATCH target before first decode"), Tv->CanWatch(*Camera, *Controller, 0.));
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FVerifyTvDecode>(*this, *World, *Tv, *Camera, *Controller));
    bHandedOff = true;
    return true;
}

#endif
