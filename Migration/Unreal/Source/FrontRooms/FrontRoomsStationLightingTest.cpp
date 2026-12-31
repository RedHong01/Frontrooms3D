#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPhotometry.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "FrontRoomsTracedLight.h"
#include "../../../UnrealCore/FrontRoomsStartGroup.hpp"

#include "Camera/PlayerCameraManager.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"

namespace
{
    constexpr int32 Resolution = 96;
    constexpr double CellCm = frontrooms::migration::MapConstants::CellSizeMeters * 100.0;
    const FName WarmLamps(TEXT("FrontRooms.TitleWarmLamps"));

    void AdvanceTv(UFrontRoomsStationTvComponent& Tv, float Seconds)
    {
        static_cast<UActorComponent&>(Tv).TickComponent(Seconds, LEVELTICK_All, &Tv.PrimaryComponentTick);
    }

    FVector AtCell(const AFrontRoomsProceduralWorld& Runtime, FIntPoint Cell, double Z)
    {
        return Runtime.GetActorTransform().TransformPosition(FVector((Cell.Y + .5) * CellCm, (Cell.X + .5) * CellCm, Z));
    }

    bool OverCell(const USpotLightComponent& Light, FVector Point)
    {
        return Light.IsRegistered() && Light.GetForwardVector().Z < -.99 &&
            FVector::DistSquaredXY(Light.GetComponentLocation(), Point) < FMath::Square(.1);
    }

    float ActiveLumens(const AFrontRoomsProceduralWorld& Runtime, FVector Point)
    {
        TInlineComponentArray<USpotLightComponent*> Lights(&Runtime);
        float Total = 0.f;
        for (const auto* Light : Lights)
            if (OverCell(*Light, Point) && Light->IsVisible())
                Total += Light->Intensity / FrontRoomsSquareLamps::CandelaShare(*Light);
        return Total;
    }

    void ReleaseEntrance(AFrontRoomsProceduralWorld& Runtime)
    {
        const FVector Door = Runtime.GetEntranceWorldLocation();
        const FVector North = Runtime.GetActorForwardVector();
        Runtime.UpdateOpeningEntrance(Door - North * 130., .1f);
        Runtime.UpdateOpeningEntrance(Door - North * 90., .1f);
        for (int32 Step = 0; Step < 10; ++Step) Runtime.UpdateOpeningEntrance(Door - North * 45., .1f);
        for (int32 Step = 0; Step < 12; ++Step) Runtime.UpdateOpeningEntrance(Door + North * 410., .1f);
        static_cast<AActor&>(Runtime).Tick(1.f / 60.f);
    }

    class FStationLampReadback final : public IAutomationLatentCommand
    {
    public:
        FStationLampReadback(FAutomationTestBase& InTest, UWorld& InWorld, AFrontRoomsProceduralWorld& InRuntime,
            USceneCaptureComponent2D& InCapture, FVector InSteady, FVector InDim)
            : Test(InTest), World(InWorld), Runtime(InRuntime), Capture(InCapture), Steady(InSteady), Dim(InDim) {}

        ~FStationLampReadback() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            if (Pass == 1 && Warmup == 0)
            {
                ReleaseEntrance(Runtime);
                Test.TestTrue(TEXT("The actual entrance reached its sealed state"), Runtime.IsEntranceSealed());
                const float Lamp = FrontRoomsPhotometry::SpotLumens(5.f, 81.f);
                const float Full = ActiveLumens(Runtime, Steady) / Lamp;
                const float Dimmed = ActiveLumens(Runtime, Dim) / Lamp;
                Test.AddInfo(FString::Printf(TEXT("Station source cell after entrance release %.3f of a lamp, adjacent dim %.3f."),
                    Full, Dimmed));
                Test.TestTrue(TEXT("The changed source fixture is steady and the adjoining source fixture remains dim"),
                    Full >= .95f && Full <= 1.01f && Dimmed >= .38f && Dimmed <= .46f);
            }

            TInlineComponentArray<USpotLightComponent*> Lights(&Runtime);
            for (auto* Light : Lights)
                Light->SetLightingChannels(!OverCell(*Light, Steady), OverCell(*Light, Steady), false);

            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            auto* Output = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Capture the actual station fixture's direct light in linear HDR"),
                Output && Output->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == Resolution * Resolution))
                return true;
            NextFrame = GFrameCounter + 1;
            if (++Warmup <= 5) return false;

            auto& Value = Values[Pass];
            for (int32 Y = 32; Y < 64; ++Y)
                for (int32 X = 32; X < 64; ++X)
                    Value += Pixels[Y * Resolution + X];
            Value /= 32.f * 32.f;
            Warmup = 0;
            if (++Pass < UE_ARRAY_COUNT(Values)) return false;
            Test.AddInfo(FString::Printf(TEXT("Station steady fixture receiver, closed %s, released %s."),
                *Values[0].ToString(), *Values[1].ToString()));
            Test.TestTrue(TEXT("The updated lamp visibly lights the same station tile after the entry opens"),
                Values[1].R > Values[0].R + .002f && Values[1].G > Values[0].G + .002f &&
                Values[1].B > Values[0].B + .001f);
            return true;
        }

    private:
        const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads and isolates the lamps' spots.
        FAutomationTestBase& Test;
        UWorld& World;
        AFrontRoomsProceduralWorld& Runtime;
        USceneCaptureComponent2D& Capture;
        FVector Steady, Dim;
        FLinearColor Values[2]{FLinearColor::Transparent, FLinearColor::Transparent};
        uint64 NextFrame = 0;
        int32 Warmup = 0;
        int32 Pass = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationSourceLighting, "FrontRooms.Station.SourceLighting",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationSourceLighting::RunTest(const FString&)
{
    using namespace frontrooms::migration;
    const FrontRoomsTracedLight::FPaintedForTest Painted;
    FFrontRoomsStationEnvironmentData Data;
    FString Error;
    if (!TestTrue(TEXT("Load the shipped upper station data"),
        FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error) &&
        !Data.Catalog.Modules.empty()))
    {
        AddError(Error);
        return false;
    }
    const auto Template = MakeStartGroupTemplate(Data.Catalog.Modules.front());
    if (!TestTrue(TEXT("The exported front desk preserves the updated steady (3,2) and adjacent dim (2,2) lamp cells"),
        Template && Template->depth > 2 && Template->LampAt(3, 2) == ModuleLamp::Steady &&
        Template->LampAt(2, 2) == ModuleLamp::Dim)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Station lighting test world"), World)) return false;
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
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!TestNotNull(TEXT("Native campaign generator"), Runtime)) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseAuthoredModules = true;
    if (!TestTrue(TEXT("Prepare the actual reception room and its registered station assets"), Runtime->PrepareOpening()))
        return false;
    const FFrontRoomsDoorEdgeKey E1 = Runtime->GetReceptionEdge(0);
    if (!TestTrue(TEXT("The station's north E1 provides the actual mounted room origin"), E1.bNorth)) return false;
    const FIntPoint Origin = E1.Cell - FIntPoint(Template->entrance, Template->depth - 1);
    const FVector Steady = AtCell(*Runtime, Origin + FIntPoint(3, 2), 3.);
    const FVector Dim = AtCell(*Runtime, Origin + FIntPoint(2, 2), 3.);
    if (!TestTrue(TEXT("Stream the actual station lamp cells through the normal runtime"),
        Runtime->RefreshAtWorldLocation(Steady + FVector::UpVector * 160.))) return false;
    const auto* Station = Runtime->GetOpeningStation();
    if (!TestTrue(TEXT("The actual station, its prop plan and the CRT are registered"),
        Station && Station->PlacardTarget.IsValid() && Station->Television.IsValid())) return false;
    static_cast<AActor*>(Runtime)->Tick(1.f / 60.f);
    TInlineComponentArray<USpotLightComponent*> InitialLights(Runtime);
    const auto HasSpot = [&](FVector Point)
    {
        return InitialLights.ContainsByPredicate([&](const USpotLightComponent* Light)
        {
            return OverCell(*Light, Point) && Light->GetComponentLocation().Z > Point.Z + 200.;
        });
    };
    if (!TestTrue(TEXT("Both source cells mount actual downward spotlights at their ceiling centers"),
        HasSpot(Steady) && HasSpot(Dim))) return false;
    TestTrue(TEXT("The original entrance state keeps the two fixtures dark"),
        ActiveLumens(*Runtime, Steady) == 0.f && ActiveLumens(*Runtime, Dim) == 0.f);

    if (!FApp::CanEverRender())
    {
        ReleaseEntrance(*Runtime);
        TestTrue(TEXT("The real runtime releases the updated steady fixture above the adjacent dim fixture"),
            ActiveLumens(*Runtime, Steady) > 2.f * ActiveLumens(*Runtime, Dim) &&
            ActiveLumens(*Runtime, Dim) > 0.f);
        return true;
    }

    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Surface = LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Materials/M_Station_Floor.M_Station_Floor"));
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestTrue(TEXT("Use an independent sample of the actual station tile under the mounted fixture"),
        Owner && Plane && Surface && FrontRoomsSurfaceReadbackTest::Prepare(*this, *Surface))) return false;
    auto* Receiver = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Receiver);
    Receiver->SetStaticMesh(Plane);
    Receiver->SetMaterial(0, Surface);
    Receiver->SetCastShadow(false);
    Receiver->SetLightingChannels(false, true, false);
    Receiver->SetWorldLocation(Steady);
    Receiver->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Receiver);
    Capture->SetRelativeLocation(FVector(0., 0., 180.));
    Capture->SetRelativeRotation(FRotator(-90., 0., 0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 90.f;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyComponent(Receiver);
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetDynamicShadows(false);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    auto* Output = NewObject<UTextureRenderTarget2D>(Capture);
    Output->InitCustomFormat(Resolution, Resolution, PF_FloatRGBA, true);
    Output->ClearColor = FLinearColor::Black;
    Output->UpdateResourceImmediate(true);
    Capture->TextureTarget = Output;
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FStationLampReadback>(*this, *World, *Runtime, *Capture, Steady, Dim));
    bHandedOff = true;
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationWarmupLight, "FrontRooms.Station.WarmupLight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationWarmupLight::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Station warm-up test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Controller = World->SpawnActor<APlayerController>();
    if (!TestTrue(TEXT("Create the production station and its spectator"), Owner && Controller)) return false;
    FActorSpawnParameters CameraSpawn;
    CameraSpawn.Owner = Controller;
    if (!Controller->PlayerCameraManager)
        Controller->PlayerCameraManager = World->SpawnActor<APlayerCameraManager>(CameraSpawn);
    if (!TestNotNull(TEXT("The actual viewer controls the 24 m light gate"), Controller->PlayerCameraManager.Get())) return false;
    Controller->PlayerCameraManager->InitializeFor(Controller);
    Controller->SetAsLocalPlayerController();
    World->AddController(Controller);

    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FString Error;
    FFrontRoomsStationEnvironmentData Data;
    FFrontRoomsStationEnvironment Station;
    if (!TestTrue(TEXT("The authored station and TV cabinet load"),
        FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error) &&
        BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, {}, Station)))
    {
        if (!Error.IsEmpty()) AddError(Error);
        return false;
    }
    ON_SCOPE_EXIT { DestroyFrontRoomsStationEnvironment(*Owner, Station); };
    auto* Tv = Station.Television.Get();
    if (!TestNotNull(TEXT("Use the real station TV light"), Tv)) return false;

    FMinimalViewInfo View;
    View.Location = Tv->ScreenWorldPosition() + FVector(3000., 0., 0.);
    View.Rotation = (-FVector::ForwardVector).Rotation();
    Controller->PlayerCameraManager->FillCameraCache(View);
    if (!TestTrue(TEXT("The spectator is physically 30 m from the registered TV"), World->GetFirstPlayerController() == Controller &&
        Controller->PlayerCameraManager->GetCameraLocation().Equals(View.Location, .1))) return false;
    AdvanceTv(*Tv, .12f);
    TestEqual(TEXT("The unpowered regular TV stays dark at the distant warm-up camera"), Tv->GetShownAuthoredIntensity(), 0.f);

    Owner->Tags.AddUnique(WarmLamps);
    AdvanceTv(*Tv, .12f);
    const float Warmed = Tv->GetShownAuthoredIntensity();
    TestTrue(TEXT("The tagged title warm slot pre-lights the actual broadcast beyond the regular 24 m gate"), Warmed > 1.f);
    Tv->TakeKey();
    AdvanceTv(*Tv, .30f);
    TestTrue(TEXT("Key take still starts the source timed fade in the warm slot"),
        Tv->GetShownAuthoredIntensity() > 0.f && Tv->GetShownAuthoredIntensity() < Warmed);
    AdvanceTv(*Tv, .301f);
    TestEqual(TEXT("Key take still powers the warm slot completely off at 0.6 seconds"), Tv->GetShownAuthoredIntensity(), 0.f);
    return true;
}

#endif
