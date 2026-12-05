#include "FrontRoomsPoolRouteMaterials.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/DirectionalLightComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Containers/StaticArray.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"

#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 ViewSize = 128;
    constexpr double ViewWidth = 610.;
    constexpr double ViewDistance = 350.;
    const FVector Positions[] = {
        FVector(0., -225., 0.),
        FVector(0., -75., 0.),
        FVector(0., 75., 0.),
        FVector(0., 225., 0.)
    };

    void SetPanelMesh(UDynamicMeshComponent& Panel, UMaterialInterface& Material)
    {
        using namespace UE::Geometry;
        FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto& Attributes = *Mesh.Attributes();
        Attributes.EnableMaterialID();
        auto& UV = *Attributes.PrimaryUV();
        auto& Normals = *Attributes.PrimaryNormals();
        const FVector3d Points[] = {{0., -50., -50.}, {0., -50., 50.}, {0., 50., 50.}, {0., 50., -50.}};
        const FVector2f Coordinates[] = {{0.f, 0.f}, {0.f, 1.f}, {1.f, 1.f}, {1.f, 0.f}};
        int32 Vertices[4], Texels[4], Directions[4];
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Points); ++Index)
        {
            Vertices[Index] = Mesh.AppendVertex(Points[Index]);
            Texels[Index] = UV.AppendElement(Coordinates[Index]);
            Directions[Index] = Normals.AppendElement(FVector3f::BackwardVector);
        }
        // DynamicMesh front-face winding runs opposite the geometric cross product.
        const int32 Corners[][3] = {{0, 2, 1}, {0, 3, 2}};
        for (const auto& Triangle : Corners)
        {
            const int32 A = Triangle[0], B = Triangle[1], C = Triangle[2];
            const int32 Id = Mesh.AppendTriangle(Vertices[A], Vertices[B], Vertices[C]);
            UV.SetTriangle(Id, {Texels[A], Texels[B], Texels[C]});
            Normals.SetTriangle(Id, {Directions[A], Directions[B], Directions[C]});
            Attributes.GetMaterialID()->SetScalarValue(Id, 0);
        }
        Panel.SetMesh(MoveTemp(Mesh));
        TArray<UMaterialInterface*> MaterialSet{&Material};
        Panel.ConfigureMaterialSet(MaterialSet);
    }

    class FReadPoolRouteFinish final : public IAutomationLatentCommand
    {
    public:
        FReadPoolRouteFinish(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture)
            : Test(InTest), World(InWorld), Capture(InCapture), ReadyAt(GFrameCounter + 2) {}

        ~FReadPoolRouteFinish() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (CaptureCount < 5)
            {
                World.Tick(LEVELTICK_All, 1.f / 60.f);
                Capture.CaptureScene();
                if (Target)
                {
                    TArray<FColor> Sync;
                    Target->ReadPixels(Sync, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                }
                ++CaptureCount;
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the actual pool material comparison pixels"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ViewSize * ViewSize)) return true;

            TStaticArray<FLinearColor, UE_ARRAY_COUNT(Positions)> Sample(InPlace, FLinearColor::Transparent);
            for (int32 Index = 0; Index < UE_ARRAY_COUNT(Positions); ++Index)
            {
                const double ScreenX = .5 + FVector::DotProduct(
                    Positions[Index] - Capture.GetComponentLocation(), Capture.GetRightVector()) / ViewWidth;
                const int32 X = FMath::FloorToInt32(ScreenX * ViewSize);
                const int32 Y = ViewSize / 2;
                // Cover several 150 mm tiles and their joints.
                constexpr int32 Half = 7;
                constexpr float Weight = 1.f / ((Half * 2 + 1) * (Half * 2 + 1));
                auto& Color = Sample[Index];
                for (int32 DY = -Half; DY <= Half; ++DY)
                    for (int32 DX = -Half; DX <= Half; ++DX)
                        Color += Pixels[(Y + DY) * ViewSize + X + DX] * Weight;
                Test.AddInfo(FString::Printf(TEXT("Pool %s finish %d [%d,%d]: linear RGB %.6f %.6f %.6f"),
                    bLit ? TEXT("lit HDR") : TEXT("base color"), Index, X, Y, Color.R, Color.G, Color.B));
            }
            if (!bLit)
            {
                BaseColor = Sample;
                Capture.CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
                bLit = true;
                CaptureCount = 0;
                ReadyAt = GFrameCounter + 2;
                return false;
            }
            Test.TestTrue(TEXT("The lit HDR panel reference is visible"),
                Sample[3].R > .002f && Sample[3].G > .002f && Sample[3].B > .002f);
            const auto& Dry = BaseColor[0];
            const auto& Wet = BaseColor[1];
            const auto& Course = BaseColor[2];
            const auto& Block = BaseColor[3];
            Test.TestTrue(TEXT("The packed field map renders as light ceramic and grout"),
                Dry.R > .55f && Dry.G > .55f && Dry.B > .55f);
            Test.TestTrue(TEXT("The same original decoded tile gains a darker wet grouting at a real runtime water height"),
                Wet.R > Dry.R * .8f && Wet.R < Dry.R - .0015f);
            Test.TestTrue(TEXT("The course uses the authored aqua palette on the same packed maps"),
                Course.G > Course.R * 1.25f && Course.B > Course.R * 1.25f);
            Test.TestTrue(TEXT("The FireStair block keeps its authored gray face"),
                FVector3f(Block.R, Block.G, Block.B).Equals(FVector3f(.66f, .67f, .66f), .02f));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        uint64 ReadyAt;
        int32 CaptureCount = 0;
        bool bLit = false;
        TStaticArray<FLinearColor, UE_ARRAY_COUNT(Positions)> BaseColor{InPlace, FLinearColor::Transparent};
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolRouteFinishMaterialsTest, "FrontRooms.Pool.RouteFinishMaterials",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolRouteFinishMaterialsTest::RunTest(const FString&)
{
    using namespace FrontRoomsPoolRouteMaterials;
    auto* Field = Load(EFinish::Field);
    auto* Course = Load(EFinish::Course);
    auto* Block = Load(EFinish::FireStairBlock);
    if (!TestTrue(TEXT("All three native route-only finishes are installed"), Field && Course && Block)) return false;

    const FString FacePath(TEXT("/Game/FrontRooms/UnityImported/Textures/PoolTile_Face_F.PoolTile_Face_F"));
    auto* AuthoredFace = LoadObject<UTexture2D>(nullptr, *FacePath);
    const FMaterialParameterInfo FaceParameter(TEXT("PoolTileFace"));
    UTexture* FieldFace = nullptr;
    UTexture* CourseFace = nullptr;
    TestTrue(TEXT("Field and course read the exact imported RGBA glaze and grout face map"),
        AuthoredFace && !AuthoredFace->CompressionNoAlpha &&
        Field->GetTextureParameterValue(FaceParameter, FieldFace) && FieldFace == AuthoredFace &&
        Course->GetTextureParameterValue(FaceParameter, CourseFace) && CourseFace == AuthoredFace);

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Pool finish test world"), World)) return false;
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
    if (!TestNotNull(TEXT("Pool finish test owner"), Owner)) return false;
    TArray<UMaterialInterface*> MaterialSet{Field, Course, Block};
    FWaterlineSlots Lines;
    const int32 WetFieldSlot = Lines.FindOrAdd(EFinish::Field, .8001f, *Owner, MaterialSet);
    const int32 SameFieldSlot = Lines.FindOrAdd(EFinish::Field, .8004f, *Owner, MaterialSet);
    const int32 NextHeightSlot = Lines.FindOrAdd(EFinish::Field, .801f, *Owner, MaterialSet);
    const int32 WetCourseSlot = Lines.FindOrAdd(EFinish::Course, .8001f, *Owner, MaterialSet);
    if (!TestTrue(TEXT("Different finishes and millimetres get independent wet slots"),
        WetFieldSlot >= 0 && WetFieldSlot == SameFieldSlot && NextHeightSlot > WetFieldSlot && WetCourseSlot > NextHeightSlot &&
        MaterialSet.Num() == 6)) return false;
    TestEqual(TEXT("The plain block has no waterline slot"),
        Lines.FindOrAdd(EFinish::FireStairBlock, .8f, *Owner, MaterialSet), INDEX_NONE);

    const auto* Wet = Cast<UMaterialInstanceDynamic>(MaterialSet[WetFieldSlot]);
    float WaterY = DryWaterY;
    float DryY = 0.f;
    TestTrue(TEXT("The native wet MID stores the grouped world height, and the dry parent retains its sentinel"),
        Wet && Wet->GetScalarParameterValue(FMaterialParameterInfo(WaterHeightParameter), WaterY) &&
        FMath::IsNearlyEqual(WaterY, .8f, .0001f) &&
        Field->GetScalarParameterValue(FMaterialParameterInfo(WaterHeightParameter), DryY) && DryY == DryWaterY);

    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Pool finish pixel readback requires a graphics RHI."));
        return true;
    }

    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    auto* Key = NewObject<UDirectionalLightComponent>(Owner);
    Owner->AddInstanceComponent(Key);
    Key->SetupAttachment(Root);
    Key->SetMobility(EComponentMobility::Movable);
    Key->SetIntensity(3.f);
    Key->SetCastShadows(false);
    Key->SetIndirectLightingIntensity(0.f);
    Key->RegisterComponent();
    UMaterialInterface* PanelMaterials[] = {Field, MaterialSet[WetFieldSlot], Course, Block};
    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    Capture->SetWorldLocationAndRotation(FVector(-ViewDistance, 0., 0.), FRotator::ZeroRotator);
    Capture->ProjectionType = ECameraProjectionMode::Perspective;
    Capture->FOVAngle = FMath::RadiansToDegrees(2. * FMath::Atan(ViewWidth / (2. * ViewDistance)));
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    auto& Exposure = Capture->PostProcessSettings;
    Exposure.bOverride_AutoExposureMethod = true;
    Exposure.AutoExposureMethod = AEM_Manual;
    Exposure.bOverride_AutoExposureBias = true;
    Exposure.AutoExposureBias = 0.f;
    Exposure.bOverride_ToneCurveAmount = true;
    Exposure.ToneCurveAmount = 0.f;
    Exposure.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Exposure.AutoExposureApplyPhysicalCameraExposure = false;
    Exposure.bOverride_DynamicGlobalIlluminationMethod = true;
    Exposure.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(ViewSize, ViewSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    for (int32 Index = 0; Index < UE_ARRAY_COUNT(Positions); ++Index)
    {
        auto* Panel = NewObject<UDynamicMeshComponent>(Owner);
        Owner->AddInstanceComponent(Panel);
        Panel->SetupAttachment(Root);
        Panel->SetWorldLocation(Positions[Index]);
        SetPanelMesh(*Panel, *PanelMaterials[Index]);
        Panel->RegisterComponent();
    }
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadPoolRouteFinish>(*this, *World, *Capture));
    bHandedOff = true;
    return true;
}

#endif
