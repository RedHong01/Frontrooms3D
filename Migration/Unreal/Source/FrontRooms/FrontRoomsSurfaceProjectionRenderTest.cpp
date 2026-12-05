#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/BaseDynamicMeshSceneProxy.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "CoreGlobals.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsDrySurfaceDetailShader.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    constexpr int32 ViewSize = 128;
    constexpr float ViewWidth = 150.f;
    constexpr int32 Border = 16;
    const FVector StationPatchPosition(38., 69., 0.);
    const FVector CameraOffset(0., 0., 330.);
    constexpr TCHAR FloorPath[] = TEXT("/Game/FrontRooms/UnityImported/Materials/M_Station_Floor.M_Station_Floor");

    void MakeQuad(UDynamicMeshComponent& Panel, FVector2f UvScale, FVector2f UvBias)
    {
        using namespace UE::Geometry;
        FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto& Attributes = *Mesh.Attributes();
        auto& TextureCoords = *Attributes.PrimaryUV();
        auto& VertexNormals = *Attributes.PrimaryNormals();

        const FVector3d Points[] = {{-95.,-95.,0.}, {-95.,95.,0.}, {95.,95.,0.}, {95.,-95.,0.}};
        const FVector2f Texels[] = {{0.f,0.f}, {0.f,1.f}, {1.f,1.f}, {1.f,0.f}};
        int32 Vertices[4], UV[4], Normals[4];
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Points); ++Index)
        {
            Vertices[Index] = Mesh.AppendVertex(Points[Index]);
            UV[Index] = TextureCoords.AppendElement(Texels[Index] * UvScale + UvBias);
            Normals[Index] = VertexNormals.AppendElement(FVector3f::UpVector);
        }

        // The clockwise front face and its authored upward normals are visible from the overhead view.
        const FIndex3i Quads[] = {{0,1,2}, {0,2,3}};
        for (const auto& T : Quads)
        {
            const int32 Triangle = Mesh.AppendTriangle(Vertices[T.A], Vertices[T.B], Vertices[T.C]);
            TextureCoords.SetTriangle(Triangle, {UV[T.A], UV[T.B], UV[T.C]});
            VertexNormals.SetTriangle(Triangle, {Normals[T.A], Normals[T.B], Normals[T.C]});
        }

        Panel.SetMesh(MoveTemp(Mesh));
    }

    struct FSample
    {
        TArray<FLinearColor> Pixel;
        float GreenMean = 0.f;
        float GreenSpread = 0.f;

        float GreenDistance(const FSample& Other) const
        {
            check(Pixel.Num() == Other.Pixel.Num());
            float Sum = 0.f;
            for (int32 Index = 0; Index < Pixel.Num(); ++Index)
                Sum += FMath::Abs(Pixel[Index].G - Other.Pixel[Index].G);
            return Sum / Pixel.Num();
        }
    };

    class FProjectionCapture final : public IAutomationLatentCommand
    {
    public:
        FProjectionCapture(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UDynamicMeshComponent& InPanel)
            : Test(InTest), World(InWorld), Capture(InCapture), Panel(InPanel), ReadyAt(GFrameCounter + 2) {}

        ~FProjectionCapture() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (Warmup < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (Target)
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++Warmup;
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            if (!CheckSubmittedGeometry()) return true;
            TArray<FLinearColor> Colors;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read GBuffer BaseColor from the native station floor"),
                Target && Target->ReadLinearColorPixels(Colors, Flags) && Colors.Num() == ViewSize * ViewSize)) return true;

            auto& Sample = Samples[Pass];
            constexpr int32 SampleWidth = ViewSize - 2 * Border;
            Sample.Pixel.Reserve(SampleWidth * SampleWidth);
            float GreenMin = 1.f;
            float GreenMax = 0.f;
            for (int32 Y = Border; Y < ViewSize - Border; ++Y)
            for (int32 X = Border; X < ViewSize - Border; ++X)
            {
                const auto Color = Colors[Y * ViewSize + X];
                Sample.Pixel.Add(Color);
                GreenMin = FMath::Min(GreenMin, Color.G);
                GreenMax = FMath::Max(GreenMax, Color.G);
                Sample.GreenMean += Color.G;
            }
            Sample.GreenMean /= Sample.Pixel.Num();
            Sample.GreenSpread = GreenMax - GreenMin;
            Test.AddInfo(FString::Printf(TEXT("Station floor sample %d: linear green mean %.6f, range [%.6f, %.6f]."),
                Pass, Sample.GreenMean, GreenMin, GreenMax));

            if (++Pass == PassCount)
            {
                Verify();
                return true;
            }

            if (Pass == DistortedUV)
                MakeQuad(Panel, FVector2f(3.17f, 1.43f), FVector2f(-.39f, .32f));
            else
            {
                // Preserve the same panel/camera relationship while sampling different physical world positions.
                const float Shift = Pass == Moved ? 37.f : 120.f;
                const FVector Position = StationPatchPosition + FVector(Shift, 0., 0.);
                Panel.SetWorldLocation(Position);
                Capture.SetWorldLocation(Position + CameraOffset);
            }
            Warmup = 0;
            ReadyAt = GFrameCounter + 2;
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UDynamicMeshComponent& Panel;
        enum : uint8 { Baseline, DistortedUV, Moved, WholeTile, PassCount };
        FSample Samples[PassCount];
        uint64 ReadyAt;
        int32 Warmup = 0;
        int32 Pass = Baseline;

        bool CheckSubmittedGeometry()
        {
            const auto* Scene = static_cast<const FBaseDynamicMeshSceneProxy*>(Panel.GetSceneProxy());
            if (!Test.TestNotNull(TEXT("The station floor comparison has registered raster geometry"), Scene))
                return false;
            const auto* Expected = Panel.GetMaterial(0);
            bool bMatchingGeometry = false;
            ENQUEUE_RENDER_COMMAND(FrontRoomsProjectionRasterBinding)(
                [Scene, Expected, &bMatchingGeometry](FRHICommandListImmediate&)
                {
                    TArray<FMeshRenderBufferSet*> Buffers;
                    Scene->GetActiveRenderBufferSets(Buffers);
                    bMatchingGeometry = Buffers.Num() == 1 && Buffers[0]->TriangleCount == 2
                        && Buffers[0]->Material == Expected;
                });
            FlushRenderingCommands();
            return Test.TestTrue(TEXT("The GBuffer samples the panel's actual station floor draw"), bMatchingGeometry);
        }

        void Verify()
        {
            const FSample& Base = Samples[Baseline];
            for (const auto& Sample : Samples)
                if (!Test.TestTrue(TEXT("Every compared frame contains the patterned station albedo"),
                    Sample.GreenMean > .12f && Sample.GreenMean < .70f && Sample.GreenSpread > .06f))
                    return;

            const float UVError = Base.GreenDistance(Samples[DistortedUV]);
            const float ShiftSignal = Base.GreenDistance(Samples[Moved]);
            const float PeriodError = Base.GreenDistance(Samples[WholeTile]);
            Test.AddInfo(FString::Printf(TEXT("Station Floor BaseColor G difference: remapped mesh UV %.6f, +37 cm %.6f, +120 cm %.6f; mean %.6f range %.6f."),
                UVError, ShiftSignal, PeriodError, Base.GreenMean, Base.GreenSpread));
            Test.TestTrue(TEXT("Changing only the mesh UVs leaves world-projected base color unchanged"), UVError <= .001f);
            Test.TestTrue(TEXT("A 37 cm world shift advances the rendered tile phase"), ShiftSignal > .008f);
            Test.TestTrue(TEXT("A full 120 cm world shift repeats the original floor tile"),
                PeriodError < FMath::Max(.004f, ShiftSignal * .25f));
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSurfaceWorldProjectionTest, "FrontRooms.Materials.WorldProjectionRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSurfaceWorldProjectionTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Material projection readback requires the graphics renderer."));
        return true;
    }

    auto* Surface = LoadObject<UMaterialInterface>(nullptr, FloorPath);
    if (!TestNotNull(TEXT("The real Station_Floor material generated from Unity"), Surface)) return false;
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Surface)) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Material projection fixture world"), World)) return false;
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
    if (!TestNotNull(TEXT("Material projection fixture actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    auto* Panel = NewObject<UDynamicMeshComponent>(Owner);
    Owner->AddInstanceComponent(Panel);
    Panel->SetupAttachment(Root);
    Panel->SetWorldLocation(StationPatchPosition);
    Panel->SetCastShadow(false);
    MakeQuad(*Panel, FVector2f(1.f, 1.f), FVector2f::ZeroVector);
    auto* BaseOnly = UMaterialInstanceDynamic::Create(Surface, Owner);
    if (!TestNotNull(TEXT("Scoped station floor projection material"), BaseOnly)) return false;
    float Detail = 0.f;
    const auto DetailParameter = FrontRoomsDrySurfaceDetail::EnabledParameter;
    if (!TestTrue(TEXT("The production station floor has its own default-on dry detail switch"),
        BaseOnly->GetScalarParameterValue(FMaterialParameterInfo(DetailParameter), Detail) && Detail == 1.f))
        return false;
    BaseOnly->SetScalarParameterValue(DetailParameter, 0.f);
    if (!TestTrue(TEXT("The control overrides the original dry detail layer"),
        BaseOnly->GetScalarParameterValue(FMaterialParameterInfo(DetailParameter), Detail) && Detail == 0.f)) return false;

    TArray<UMaterialInterface*> Materials{BaseOnly};
    Panel->ConfigureMaterialSet(Materials);
    Panel->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    Capture->SetWorldLocationAndRotation(StationPatchPosition + CameraOffset, FRotator(-90., 0., 0.));
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = ViewWidth;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FProjectionCapture>(*this, *World, *Capture, *Panel));
    bHandedOff = true;
    return true;
}

#endif
