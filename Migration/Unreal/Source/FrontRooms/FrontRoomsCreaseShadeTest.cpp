#include "FrontRoomsCreaseShade.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/DirectionalLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 CreaseViewSize = 160;

    // A box on a floor under light that casts no shadow, drawn without the pass, with it, and once more without: the first and the
    // last picture tell how much the scene itself differs from one frame to another.
    class FCompareCreases final : public IAutomationLatentCommand
    {
    public:
        FCompareCreases(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture)
            : Test(InTest), World(InWorld), Capture(InCapture),
              Switch(IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.CreaseShade"))),
              Before(Switch->GetInt()), NextFrame(GFrameCounter + 2)
        {
            Switch->Set(0, ECVF_SetByCode);
        }

        ~FCompareCreases() override
        {
            Switch->Set(Before, ECVF_SetByCode);
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            NextFrame = GFrameCounter + 1;
            if (Primed++ < 6)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                TArray<FColor> Sync;
                Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                return false;
            }
            auto& Picture = Pictures[Taken];
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Target->ReadLinearColorPixels(Picture, Flags) || Picture.Num() != CreaseViewSize * CreaseViewSize)
            {
                Test.AddError(TEXT("The picture could not be read."));
                return true;
            }
            if (++Taken < 3)
            {
                Primed = 0;
                Switch->Set(Taken == 1 ? 1 : 0, ECVF_SetByCode);
                return false;
            }
            Compare();
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        IConsoleVariable* Switch;
        int32 Before;
        uint64 NextFrame;
        int32 Primed = 0, Taken = 0;
        TArray<FLinearColor> Pictures[3];

        void Compare()
        {
            TArray<float> Kept;
            float Restless = 1.f;
            for (int32 Index = 0; Index < Pictures[0].Num(); ++Index)
                if (Pictures[0][Index].G > .01f)
                {
                    Kept.Add(Pictures[1][Index].G / Pictures[0][Index].G);
                    Restless = FMath::Max(Restless, Pictures[2][Index].G / Pictures[0][Index].G);
                }
            if (!Test.TestTrue(TEXT("The box and the floor are in the picture"), Kept.Num() > Pictures[0].Num() / 2)) return;
            Kept.Sort();
            const float Darkest = Kept[Kept.Num() / 200], Usual = Kept[Kept.Num() / 2], Brightest = Kept.Last();
            Test.AddInfo(FString::Printf(TEXT("Light kept: crease %.3f, half of the picture %.3f, most %.3f; without the pass, from frame to frame, most %.3f."),
                Darkest, Usual, Brightest, Restless));
            Test.TestTrue(TEXT("The floor darkens where the box stands on it"), Darkest < .92f);
            Test.TestTrue(TEXT("A crease never loses more than half of its light"), Kept[0] > .47f);
            Test.TestTrue(TEXT("Open surfaces keep their light"), Usual > .985f && Brightest < FMath::Max(1.005f, Restless + .001f));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsCreaseShadeTest, "FrontRooms.Materials.CreaseShade",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsCreaseShadeTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Reading pixels needs a graphics device."));
        return true;
    }
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);

    auto* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const auto Place = [Owner, Root](const TCHAR* Mesh, FVector At, FVector Scale)
    {
        auto* Part = NewObject<UStaticMeshComponent>(Owner);
        Part->SetupAttachment(Root);
        Part->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, Mesh));
        Part->SetRelativeLocation(At);
        Part->SetRelativeScale3D(Scale);
        Part->RegisterComponent();
    };
    Place(TEXT("/Engine/BasicShapes/Plane.Plane"), FVector(300., 0., 0.), FVector(12., 12., 1.));
    Place(TEXT("/Engine/BasicShapes/Cube.Cube"), FVector(300., 0., 40.), FVector(.8, .8, .8));
    auto* Light = NewObject<UDirectionalLightComponent>(Owner);
    Light->SetupAttachment(Root);
    Light->SetRelativeRotation(FRotator(-50., 20., 0.));
    Light->SetMobility(EComponentMobility::Movable);
    Light->SetIntensity(3.f);
    Light->SetCastShadows(false);
    Light->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->SetRelativeLocationAndRotation(FVector(0., 0., 162.), FRotator(-24., 0., 0.));
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    // Sampled reflections and lamps carry a noise that differs from frame to frame, and the pictures are some frames apart.
    Capture->PostProcessSettings.bOverride_bMegaLights = true;
    Capture->PostProcessSettings.bMegaLights = false;
    Capture->PostProcessSettings.bOverride_ReflectionMethod = true;
    Capture->PostProcessSettings.ReflectionMethod = EReflectionMethod::None;
    Capture->PostProcessSettings.bOverride_AmbientOcclusionIntensity = true;
    Capture->PostProcessSettings.AmbientOcclusionIntensity = 0.f;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    // The engine leaves post-process materials out of a view that keeps nothing between frames.
    Capture->bAlwaysPersistRenderingState = true;
    Capture->FOVAngle = 60.f;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(CreaseViewSize, CreaseViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    auto* Creases = World->GetSubsystem<UFrontRoomsCreaseShade>();
    if (TestNotNull(TEXT("The pass runs in a game world"), Creases))
    {
        Creases->OnWorldBeginPlay(*World);
        World->Tick(LEVELTICK_All, 1.f / 60.f);
        // Until its shaders are there, the pass is left out.
        if (TestNotNull(TEXT("The pass is on by default"), Creases->GetSurface()))
            FrontRoomsSurfaceBinding::PrepareForDraw(Creases->GetSurface()->Parent);
    }
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCompareCreases>(*this, *World, *Capture));
    return true;
}

#endif
