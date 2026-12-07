#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolReflectionBinding.h"
#include "FrontRoomsPoolRouteWater.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Components/ReflectionCaptureComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/Level.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    using FrontRoomsPoolReflection::FBinding;
    using FrontRoomsPoolReflection::FVolume;
    using FrontRoomsPoolRouteWater::EKind;
    constexpr int32 CaptureSize = 64;

    class FProbeReadback final : public IAutomationLatentCommand
    {
    public:
        FProbeReadback(FAutomationTestBase& InTest, UWorld& InWorld, AActor& InOwner, UStaticMeshComponent& InWater,
            USceneCaptureComponent2D& InCamera)
            : Test(InTest), World(InWorld), Owner(InOwner), Water(InWater), Camera(InCamera)
        {}

        ~FProbeReadback() override
        {
            Binding.Reset();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Water.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Water).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < 10.) return false;
                Test.AddError(TEXT("The authored water mesh never became drawable."));
                return true;
            }

            UReflectionCaptureComponent::UpdateReflectionCaptureContents(&World, TEXT("Scene 4 pool probe regression"));
            Camera.CaptureScene();
            auto* Target = Camera.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(TEXT("Read reflected Scene 4 water pixels"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == FMath::Square(CaptureSize)))
                return true;
            if (++Warmup < 5) return false;
            Warmup = 0;

            FLinearColor Mean = FLinearColor::Black;
            for (int32 Y = 20; Y < 44; ++Y)
            for (int32 X = 20; X < 44; ++X)
                Mean += Pixels[Y * CaptureSize + X] * (1.f / (24 * 24));
            Test.AddInfo(FString::Printf(TEXT("Pool probe phase %d: linear scene RGB %.6f %.6f %.6f"),
                Phase, Mean.R, Mean.G, Mean.B));
            switch (Phase++)
            {
                case 0:
                    Baseline = Mean;
                    return !Install(EKind::Club);
                case 1:
                    Club = Mean;
                    Test.TestTrue(TEXT("A genuine Pool cube adds above-water reflected radiance"),
                        Club.GetLuminance() > Baseline.GetLuminance() + .001f);
                    return !Install(EKind::Dark);
                case 2:
                    Test.TestTrue(TEXT("The authored Dark cube changes the reflection independently"),
                        Distance(Club, Mean) > .002f);
                    Binding.Reset();
                    Test.TestTrue(TEXT("Removing probe volumes restores the untouched level registry"),
                        World.PersistentLevel->MapBuildData == nullptr && Binding.Num() == 0);
                    return false;
                default:
                    Test.TestTrue(TEXT("Removing the experiment returns to the original optical pass"),
                        Distance(Mean, Baseline) < .001f);
                    return true;
            }
        }

    private:
        bool Install(EKind Kind)
        {
            const FVolume Volume{
                FBox(FVector(-350., -350., 0.), FVector(350., 350., 290.)),
                FVector(0., 0., 160.), Kind};
            FString Error;
            if (Binding.Install(Owner, MakeArrayView(&Volume, 1), Error))
                return Test.TestEqual(TEXT("One authored box reflection capture"), Binding.Num(), 1);
            Test.AddError(Error);
            return false;
        }

        static float Distance(FLinearColor A, FLinearColor B)
        {
            return FMath::Abs(A.R - B.R) + FMath::Abs(A.G - B.G) + FMath::Abs(A.B - B.B);
        }

        FAutomationTestBase& Test;
        UWorld& World;
        AActor& Owner;
        UStaticMeshComponent& Water;
        USceneCaptureComponent2D& Camera;
        FBinding Binding;
        FLinearColor Baseline = FLinearColor::Black, Club = FLinearColor::Black;
        int32 Phase = 0, Warmup = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolProbeBindingTest, "FrontRooms.Pool.ReflectionProbeRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolProbeBindingTest::RunTest(const FString& Parameters)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Rendered pool probe verification requires a GPU."));
        return true;
    }
    auto* Material = FrontRoomsPoolRouteWater::LoadSurface(EKind::Club);
    auto* Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
    if (!TestNotNull(TEXT("Original Scene 4 water"), Material) ||
        !TestNotNull(TEXT("Water receiver mesh"), Plane) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Material)) return false;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Private reflection fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    auto* Owner = World->SpawnActor<AActor>();
    auto* Water = NewObject<UStaticMeshComponent>(Owner);
    Owner->SetRootComponent(Water);
    Owner->AddInstanceComponent(Water);
    Water->SetStaticMesh(Plane);
    Water->SetMaterial(0, Material);
    Water->SetWorldScale3D(FVector(8., 8., 1.));
    Water->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->bCaptureEveryFrame = Capture->bCaptureOnMovement = false;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->ShowFlags.SetLumenReflections(false);
    Capture->SetWorldLocationAndRotation(FVector(-250., 0., 130.), FRotator(-27.47, 0., 0.));
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(CaptureSize, CaptureSize, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FProbeReadback>(*this, *World, *Owner, *Water, *Capture));
    return true;
}

#endif
