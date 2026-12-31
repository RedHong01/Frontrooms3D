#include "FrontRoomsRoomAmbient.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsTracedLight.h"
#include "../../../UnrealCore/FrontRoomsRunDreamRunOptics.hpp"

#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureCube.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "SceneManagement.h"
#include "SceneView.h"
#include "TextureResource.h"

namespace
{
    namespace Authored = frontrooms::migration::dream_run;
    using FrontRoomsRoomAmbient::ESet;

    Authored::Probe ProbeOf(ESet Set)
    {
        const auto& Colours = FrontRoomsRoomAmbient::ColoursOf(Set);
        const auto Plain = [](const FLinearColor& Value) { return Authored::RGB{Value.R, Value.G, Value.B}; };
        return Authored::DeriveProbe({Plain(Colours.Sky), Plain(Colours.Side), Plain(Colours.Ground)});
    }

    constexpr int32 FrameSize = 96;

    /** A ball under the painted ambient alone, then under a lamp alone: to a camera without an exposure, and to one with. */
    class FReadRoomAmbient final : public IAutomationLatentCommand
    {
    public:
        FReadRoomAmbient(FAutomationTestBase& InTest, UWorld& InWorld, UDirectionalLightComponent& InLamp,
            USceneCaptureComponent2D& InPlain, USceneCaptureComponent2D& InExposed)
            : Test(InTest), World(InWorld), Lamp(InLamp), Cameras{&InPlain, &InExposed} {}

        ~FReadRoomAmbient() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            enum { Base, Normal, Ambient, Lit, ExposedAmbient, ExposedLit, Count };
            const int32 Shot = Pictures.Num();
            auto& Camera = *Cameras[Shot >= ExposedAmbient];
            const bool bLamp = Shot == Lit || Shot == ExposedLit;
            // Only a finished picture has an exposure. This one is linear and has no tone curve.
            Camera.CaptureSource = Shot == Base ? SCS_BaseColor : Shot == Normal ? SCS_Normal :
                Shot >= ExposedAmbient ? SCS_FinalColorHDR : SCS_SceneColorHDR;
            Lamp.SetVisibility(bLamp);
            FrontRoomsRoomAmbient::Want(&World, bLamp ? ESet::None : ESet::DisplayPool);
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Camera.CaptureScene();
            if (++Frames <= 4) return false;
            Frames = 0;

            auto* Target = Camera.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the picture of the ball"), Target && Target->ReadLinearColorPixels(Pictures.AddDefaulted_GetRef(), Flags)))
                return true;
            if (Pictures.Num() < Count) return false;

            const auto Probe = ProbeOf(ESet::DisplayPool);
            int32 Pixels = 0, Off = 0;
            double Seen = 0., Wanted = 0., Shares[2] = {}, Lights[2] = {}, Facing[3] = {};
            int32 Counts[3] = {};
            for (int32 I = 0; I < FrameSize * FrameSize; ++I)
            {
                if (Pictures[Base][I].G <= 0.f) continue;      // beside the ball
                const auto Up = Pictures[Normal][I];
                if (FMath::Abs(FVector(Up.R, Up.G, Up.B).Size() - 1.) > .05) continue;
                ++Pixels;
                bool bOff = false;
                for (int32 C = 0; C < 3; ++C)
                {
                    const float Light = Probe.constant[C] + Up.B * (Probe.vertical[C] + Up.B * Probe.square[C]);
                    const float Want = Pictures[Base][I].Component(C) * Light, Got = Pictures[Ambient][I].Component(C);
                    Seen += Got;
                    Wanted += Want;
                    bOff |= FMath::Abs(Got / Want - 1.f) > .08f;
                }
                Off += bOff;
                const int32 Way = Up.B > .8f ? 0 : Up.B < -.8f ? 2 : FMath::Abs(Up.B) < .2f ? 1 : INDEX_NONE;
                if (Way != INDEX_NONE)
                {
                    Facing[Way] += Pictures[Ambient][I].G;
                    ++Counts[Way];
                }
                Shares[0] += Pictures[Ambient][I].G;
                Lights[0] += Pictures[Lit][I].G;
                Shares[1] += Pictures[ExposedAmbient][I].G;
                Lights[1] += Pictures[ExposedLit][I].G;
            }
            const auto* State = Cameras[1]->GetViewState(0);
            const float PreExposure = State ? State->GetPreExposure() : 0.f;
            Test.AddInfo(FString::Printf(
                TEXT("%d pixels: seen/wanted %.4f, %d off; up, side, down %.4f %.4f %.4f; ambient/lamp %.4f plain, %.4f exposed by %.3f"),
                Pixels, Seen / Wanted, Off, Facing[0] / Counts[0], Facing[1] / Counts[1], Facing[2] / Counts[2],
                Shares[0] / Lights[0], Shares[1] / Lights[1], PreExposure));
            Test.TestTrue(TEXT("Every part of the ball has the source's light for the way it faces"),
                Pixels > 1500 && FMath::IsNearlyEqual(Seen / Wanted, 1., .03) && Off < Pixels / 50);
            // The source's own three colours, worked out by its probe for the same parts of a ball: 0.370, 0.285 and 0.237.
            Test.TestTrue(TEXT("The pool lights a ceiling more than a wall, and a wall more than a floor, by the source's measure"),
                FMath::IsNearlyEqual((Facing[2] / Counts[2]) / (Facing[1] / Counts[1]), 1.297, .03) &&
                FMath::IsNearlyEqual((Facing[1] / Counts[1]) / (Facing[0] / Counts[0]), 1.205, .03));
            Test.TestTrue(TEXT("The second camera exposes its picture"), PreExposure > 2.f);
            Test.TestTrue(TEXT("The light keeps its strength beside a lamp's whatever the exposure"),
                FMath::IsNearlyEqual((Shares[1] / Lights[1]) / (Shares[0] / Lights[0]), 1., .03));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        UDirectionalLightComponent& Lamp;
        USceneCaptureComponent2D* Cameras[2];
        TArray<TArray<FLinearColor>> Pictures;
        int32 Frames = 0;
        FrontRoomsTracedLight::FPaintedForTest Painted;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRoomAmbient, "FrontRooms.Lighting.RoomAmbient",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRoomAmbient::RunTest(const FString&)
{
    using FrontRoomsGrade::EZone;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Ambient test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Ambient = World->GetSubsystem<UFrontRoomsRoomAmbient>();
    if (!TestNotNull(TEXT("Every world has the painted ambient"), Ambient)) return false;

    const auto Constant = [Ambient](const FVector& Point)
    {
        FVector Light = FVector::ZeroVector;
        for (const auto& Share : Ambient->At(Point))
        {
            const auto Probe = ProbeOf(Share.Set);
            Light += FVector(Probe.constant[0], Probe.constant[1], Probe.constant[2]) * Share.Amount;
        }
        return Light;
    };
    // The light a wall is given in the picture of a camera at this point, or none.
    const auto Drawn = [World](const FVector& Point) -> TOptional<FVector>
    {
        FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(nullptr, World->Scene, FEngineShowFlags(ESFIM_Game)));
        FSceneViewInitOptions Eye;
        Eye.ViewFamily = &Family;
        Eye.SetViewRectangle(FIntRect(0, 0, 64, 64));
        Eye.ViewOrigin = Eye.ViewLocation = Point;
        Eye.ViewRotationMatrix = FMatrix::Identity;
        Eye.ProjectionMatrix = FMinimalViewInfo().CalculateProjectionMatrix();
        FSceneView View(Eye);
        View.StartFinalPostprocessSettings(Point);
        TOptional<FVector> Light;
        for (const auto& Entry : View.FinalPostProcessSettings.ContributingCubemaps)
        {
            const auto& Data = CastChecked<UTextureCube>(Entry.AmbientCubemap)->GetPlatformData()->Mips[1].BulkData;
            const auto* Texels = static_cast<const FFloat16Color*>(Data.LockReadOnly());
            FVector Horizon = FVector::ZeroVector;
            for (const int32 Middle : {27, 28, 35, 36})
                Horizon += FVector(Texels[Middle].R.GetFloat(), Texels[Middle].G.GetFloat(), Texels[Middle].B.GetFloat()) / 4.;
            Data.Unlock();
            Light = Light.Get(FVector::ZeroVector) + Horizon * Entry.AmbientCubemapTintMulScaleValue.G;
        }
        return Light;
    };
    const auto Near = [](const FVector& A, const FVector& B) { return A.Equals(B, .0002); };
    const auto Close = [](const TOptional<FVector>& A, const FVector& B) { return A.IsSet() && A->Equals(B, .001); };
    const FVector Inside(0., 0., 150.), HalfWay(425., 0., 150.), Beyond(560., 0., 150.);

    TestFalse(TEXT("A world whose scenes ask for nothing is left alone"), Drawn(Inside).IsSet());

    auto* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const auto Room = [&](EZone Zone, bool bDisplay)
    {
        auto* Box = UFrontRoomsGradeVolume::Attach(*Owner, *Root, TEXT("Room"), Zone, FTransform(FVector(0., 0., 150.)), FVector(300.), 250.f, 1.f);
        FrontRoomsRoomAmbient::AddRoom(*Box, Zone, bDisplay);
        return Box;
    };

    // The figures are the probes the source's engine makes of its colours.
    const FVector Pool(.2287, .2851, .3039), Night(.0540, .0669, .0710), Office(.0614, .0519, .0265);
    const FVector Hall(.0530, .0661, .0702), Level(.0696, .0848, .0894);
    FrontRoomsRoomAmbient::Want(World, ESet::Level0);
    TestTrue(TEXT("Level 0 has the source's colours"), Near(Constant(Inside), Office));
    FrontRoomsRoomAmbient::Want(World, ESet::DisplayPool);
    TestTrue(TEXT("So have the pools of the display rooms"), Near(Constant(Inside), Pool));
    {
        const FrontRoomsTracedLight::FPaintedForTest Painted;
        TestTrue(TEXT("While the light is painted, all of it is drawn"), Close(Drawn(Inside), Pool));
    }
    if (FrontRoomsTracedLight::IsLive())
    {
        const auto* Rest = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Ambient.LitShare"));
        TestTrue(TEXT("Traced lamps bounce, so only the campaign's rest of it stays"),
            Rest && Rest->GetFloat() < .5f && Close(Drawn(Inside), Pool * Rest->GetFloat()));
    }

    auto* Box = Room(EZone::PoolHall, false);
    TestTrue(TEXT("A room of the pool route has its zone's colours, blended out by the square of the distance"),
        Near(Constant(Inside), Hall) && Near(Constant(HalfWay), Pool * .25 + Hall * .75) && Near(Constant(Beyond), Pool));
    {
        const FrontRoomsTracedLight::FPaintedForTest Painted;
        TestTrue(TEXT("A camera between two rooms draws both"), Close(Drawn(HalfWay), Pool * .25 + Hall * .75));
    }
    Box->SetVisibility(false);
    TestTrue(TEXT("It keeps them while the looks of the rooms are switched off"), Near(Constant(Inside), Hall));
    UFrontRoomsGradeVolume::Remove(Box);

    Box = Room(EZone::PoolLevel, true);
    TestTrue(TEXT("A display room has three times its zone's light"), Constant(Inside).Equals(Level * 3., .0006));
    Box->SetVisibility(false);
    TestTrue(TEXT("Switched off, it leaves the scene's own"), Near(Constant(Inside), Pool));
    Box->SetVisibility(true);
    FrontRoomsRoomAmbient::Want(World, ESet::DisplayPoolNight);
    TestTrue(TEXT("At night it has seven tenths, and the hall the night's colours"),
        Near(Constant(Inside), Level * .7) && Near(Constant(Beyond), Night));
    UFrontRoomsGradeVolume::Remove(Box);
    TestTrue(TEXT("A room that is gone counts for nothing"), Near(Constant(Inside), Night));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRoomAmbientRender, "FrontRooms.Lighting.RoomAmbientRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRoomAmbientRender::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The picture of the painted ambient needs a graphics card."));
        return true;
    }
    auto* Ball = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Sphere.Sphere"));
    auto* Paint = LoadObject<UMaterialInterface>(nullptr, TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestTrue(TEXT("The ball and its test world"), Ball && Paint && World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

    auto* Owner = World->SpawnActor<AActor>();
    auto* Mesh = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Mesh);
    Mesh->SetStaticMesh(Ball);
    Mesh->SetMaterial(0, Paint);
    Mesh->SetWorldLocation(FVector(200., 0., 0.));
    Mesh->RegisterComponent();
    auto* Lamp = NewObject<UDirectionalLightComponent>(Owner);
    Lamp->SetMobility(EComponentMobility::Movable);
    Lamp->SetIntensity(3.f);
    Lamp->SetCastShadows(false);
    Lamp->SetIndirectLightingIntensity(0.f);
    Lamp->RegisterComponent();
    const auto Camera = [Owner](bool bExposed)
    {
        auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
        Capture->SetWorldLocationAndRotation(FVector::ZeroVector, FRotator::ZeroRotator);
        Capture->FOVAngle = 32.f;
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = bExposed;
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetScreenPercentage(false);
        Capture->ShowFlags.SetAmbientOcclusion(false);
        Capture->ShowFlags.SetPostProcessing(bExposed);
        Capture->ShowFlags.SetEyeAdaptation(bExposed);
        if (bExposed)
        {
            auto& Settings = Capture->PostProcessSettings;
            Settings.bOverride_AutoExposureMethod = Settings.bOverride_AutoExposureBias = true;
            Settings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
            Settings.AutoExposureMethod = AEM_Manual;
            Settings.AutoExposureApplyPhysicalCameraExposure = false;
            Settings.AutoExposureBias = 2.f;
            Settings.bOverride_VignetteIntensity = Settings.bOverride_BloomIntensity = true;
            Settings.VignetteIntensity = Settings.BloomIntensity = 0.f;
        }
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
        Capture->TextureTarget->InitCustomFormat(FrameSize, FrameSize, PF_FloatRGBA, true);
        Capture->TextureTarget->ClearColor = FLinearColor::Black;
        Capture->TextureTarget->UpdateResourceImmediate(true);
        Capture->RegisterComponent();
        return Capture;
    };
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadRoomAmbient>(*this, *World, *Lamp, *Camera(false), *Camera(true)));
    return true;
}

#endif
