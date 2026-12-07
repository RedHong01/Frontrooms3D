#include "FrontRoomsRunStudyLite.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsSurfaceReadbackTest.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 Extent = 96;
    const FVector LiteCenter(34., 0., 138.43);
    const FName EmissionName(TEXT("RunGoalLiteEmission"));

    class FC42Readback final : public IAutomationLatentCommand
    {
    public:
        FC42Readback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InGlow)
            : Test(InTest), World(InWorld), Capture(InCapture), Glow(InGlow)
        {
            Configure();
        }

        ~FC42Readback() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (Samples < 5)
            {
                TArray<FColor> Fence;
                if (Target) Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                ++Samples;
                NextFrame = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Read(RCM_MinMax);
            Read.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read linear C42 viewport pixels"),
                Target && Target->ReadLinearColorPixels(Pixels, Read) && Pixels.Num() == Extent * Extent)) return true;
            const int32 Center = Extent / 2;
            const auto ReadPatch = [&](int32 X, int32 Y)
            {
                FLinearColor Total(0.f, 0.f, 0.f, 0.f);
                for (int32 Row = Y - 2; Row <= Y + 2; ++Row)
                    for (int32 Col = X - 2; Col <= X + 2; ++Col)
                        Total += Pixels[Row * Extent + Col];
                return Total / 25.f;
            };
            Field[View] = ReadPatch(Center, Center);
            Outside[View] = ReadPatch(Center + 30, Center);
            Test.AddInfo(FString::Printf(TEXT("C42 view %d linear center RGB %.6f %.6f %.6f, outside RGB %.6f %.6f %.6f."),
                View, Field[View].R, Field[View].G, Field[View].B, Outside[View].R, Outside[View].G, Outside[View].B));
            if (++View < Field.Num())
            {
                Configure();
                return false;
            }

            const auto DeltaMax = [](const FLinearColor& A, const FLinearColor& B)
            {
                return FMath::Max3(FMath::Abs(A.R - B.R), FMath::Abs(A.G - B.G), FMath::Abs(A.B - B.B));
            };
            const auto Forward = Field[1] - Field[0];
            Test.TestTrue(TEXT("The real corridor face renders the authored warm, bright F5 square"),
                Forward.R > 1.f && Forward.R > Forward.G && Forward.G > Forward.B && Forward.B > .4f);
            Test.TestTrue(TEXT("The F5 sheet leaves adjacent steel pixels untouched"),
                DeltaMax(Outside[0], Outside[1]) < .003f);
            Test.TestTrue(TEXT("The hall sees through the actual tinted F5 glass; toggling the sheet adds no rear emission"),
                Field[2].R > .1f && Field[2].R > Field[2].G * 1.5f && DeltaMax(Field[2], Field[3]) < .003f);
            return true;
        }

    private:
        void Configure()
        {
            const double Side = View < 2 ? 1. : -1.;
            const FVector Location = LiteCenter + FVector(0., 140. * Side, 0.);
            Capture.SetWorldLocationAndRotation(Location, (LiteCenter - Location).Rotation());
            Glow.SetVisibility(View == 1 || View == 2);
            FlushRenderingCommands();
            Samples = 0;
            NextFrame = GFrameCounter + 2;
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& Glow;
        TStaticArray<FLinearColor, 4> Field{InPlace, FLinearColor::Transparent};
        TStaticArray<FLinearColor, 4> Outside{InPlace, FLinearColor::Transparent};
        uint64 NextFrame = 0;
        int32 View = 0;
        int32 Samples = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsC42ReadbackTest, "FrontRooms.Run.GoalLiteRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsC42ReadbackTest::RunTest(const FString&)
{
    auto* DoorMesh = FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_SteelRun_DA/")
        TEXT("Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0.Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0")));
    if (!TestNotNull(TEXT("Run! goal leaf uses the actual imported RN-F with F5"), DoorMesh)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("C42 native fixture world"), World)) return false;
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

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("C42 fixture owner"), Owner)) return false;
    auto* Hinge = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Hinge);
    Hinge->RegisterComponent();
    auto* Door = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Door);
    Door->SetupAttachment(Hinge);
    Door->SetStaticMesh(DoorMesh);
    Door->RegisterComponent();
    FrontRoomsRunStudyLite::FLite Lite;
    if (!TestTrue(TEXT("Bind the original F5 cutout, clear glass, C42 sheet and source driver"), Lite.Build(*Owner, *Hinge, *Door))) return false;
    TestTrue(TEXT("The 38.1 cm square faces the corridor, with its driver above on the hall side"),
        Lite.Glow->GetRelativeLocation().Equals(FVector(34., 2.6, 138.43))
        && Lite.Glow->GetUpVector().Equals(FVector::RightVector)
        && Lite.Glow->GetRelativeScale3D().Equals(FVector(.381, .381, 1.))
        && Lite.Driver->GetRelativeLocation().Equals(FVector(34., -7.25, 175.)));

    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("C42 one-sided pixel readback requires a graphics RHI."));
        return true;
    }
    auto* GlowParent = Lite.GlowMaterial->Parent.Get();
    if (!GlowParent || !FrontRoomsSurfaceReadbackTest::Prepare(*this, *GlowParent)) return false;
    for (int32 Slot = 0; Slot < Door->GetNumMaterials(); ++Slot)
        if (auto* Material = Door->GetMaterial(Slot); Material && !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Material)) return false;

    // A small red control on the corridor side, facing only the hall. It must be
    // seen through the center of the actual glass and not through the adjacent steel.
    auto* Control = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Control);
    Control->SetupAttachment(Hinge);
    Control->SetStaticMesh(Lite.Glow->GetStaticMesh());
    Control->SetRelativeTransform(FTransform(FRotator(0., 0., -90.), LiteCenter + FVector(0., 30., 0.), FVector(.14, .14, 1.)));
    auto* ControlMaterial = Control->CreateDynamicMaterialInstance(0, GlowParent);
    if (!TestNotNull(TEXT("C42 hall-side readback control material"), ControlMaterial)) return false;
    ControlMaterial->SetVectorParameterValue(EmissionName, FLinearColor(2.f, .015f, .015f));
    Control->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Hinge);
    Capture->FOVAngle = 35.f;
    // Measure the sheet and adjacent steel before the HDR image-space filters.
    Capture->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
    Capture->ShowFlags.SetLensFlares(false);
    Capture->ShowFlags.SetDepthOfField(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    auto& Post = Capture->PostProcessSettings;
    Post.bOverride_AutoExposureMethod = true;
    Post.AutoExposureMethod = AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Post.AutoExposureApplyPhysicalCameraExposure = false;
    Post.bOverride_ToneCurveAmount = true;
    Post.ToneCurveAmount = 0.f;
    Post.bOverride_DynamicGlobalIlluminationMethod = true;
    Post.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(Extent, Extent, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FC42Readback>(*this, *World, *Capture, *Lite.Glow.Get()));
    bHandedOff = true;
    return true;
}

#endif
