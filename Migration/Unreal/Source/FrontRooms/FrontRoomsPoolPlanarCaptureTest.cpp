#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsSurfaceReadbackTest.h"
#include "../../../UnrealCore/FrontRoomsPoolPlanar.hpp"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Math/RotationMatrix.h"
#include "Misc/AutomationTest.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    namespace Planar = frontrooms::migration::pool_planar;
    const FIntPoint TargetSize(160, 90);
    const FVector AboveWaterMarkerPosition(420., 52., 65.), BelowWaterMarkerPosition(350., -70., -55.);
    constexpr float NearMetres = .17f, FarMetres = 24.f;
    constexpr Planar::Rect Centered{-1.15f, -1.15f, 1.15f, 1.15f};
    constexpr Planar::Rect Cropped{-.80f, -.65f, .35f, .65f};

    FVector ToUnrealDirection(Planar::Point Value) { return FVector(Value.z, Value.x, Value.y); }

    FMatrix ToCaptureProjection(Planar::Matrix View)
    {
        FMatrix Matrix(ForceInitToZero);
        for (int32 Column = 0; Column < 4; ++Column)
        {
            // Unity's camera looks down -Z and uses metres. UE's local projection camera looks down +Z in cm.
            const double Scale = Column == 2 ? -1. : Column == 3 ? 100. : 1.;
            Matrix.M[Column][0] = View[0][Column] * Scale;
            Matrix.M[Column][1] = View[1][Column] * Scale;
            Matrix.M[Column][2] = (View[3][Column] - View[2][Column]) * (.5 * Scale);
            Matrix.M[Column][3] = View[3][Column] * Scale;
        }
        return Matrix;
    }

    FMatrix CaptureProjection(int32 Phase, Planar::Pose Pose)
    {
        const FVector Fwd = ToUnrealDirection(Pose.forward);
        const FVector Up = ToUnrealDirection(Pose.up);
        const Planar::Point Normal{0.f, static_cast<float>(Up.Z), static_cast<float>(-Fwd.Z)};
        const float ClipDistance = Planar::ClipOffset - Pose.eye.y;
        const Planar::Point PlanePoint{0.f, Normal.y * ClipDistance, Normal.z * ClipDistance};
        const float Fov = FMath::DegreesToRadians(61.f);
        const auto Frustum = Planar::CaptureFrustum(Phase == 0 ? Centered : Cropped, Fov, 16.f / 9.f, NearMetres, FarMetres);
        auto Matrix = Planar::ObliqueCapture(Frustum, PlanePoint, Normal);
        if (Phase < 2)
        {
            // Same optics control with only the standard near/far plane, before applying the world water cut.
            Matrix[2] = {0.f, 0.f, -(FarMetres + NearMetres) / (FarMetres - NearMetres),
                -2.f * FarMetres * NearMetres / (FarMetres - NearMetres)};
        }
        return ToCaptureProjection(Matrix);
    }

    UMaterial* MarkerMaterial(FLinearColor Color)
    {
        auto* Material = NewObject<UMaterial>(GetTransientPackage());
        Material->SetShadingModel(MSM_Unlit);
        auto* Value = NewObject<UMaterialExpressionConstant3Vector>(Material);
        Value->Constant = Color;
        Material->GetExpressionCollection().AddExpression(Value);
        Material->GetEditorOnlyData()->EmissiveColor.Connect(0, Value);
        Material->PostEditChange();
        return Material;
    }

    UStaticMeshComponent* Marker(AActor& Owner, UStaticMesh& Mesh, UMaterial& Material, FVector Location)
    {
        auto* Item = NewObject<UStaticMeshComponent>(&Owner);
        Owner.AddInstanceComponent(Item);
        Item->SetStaticMesh(&Mesh);
        Item->SetMaterial(0, &Material);
        Item->SetWorldLocation(Location);
        Item->SetWorldScale3D(FVector(.34));
        Item->RegisterComponent();
        return Item;
    }

    struct FMarks
    {
        FVector2D Red = FVector2D::ZeroVector, Green = FVector2D::ZeroVector;
        int32 RedCount = 0, GreenCount = 0;
    };

    FMarks FindMarkers(TConstArrayView<FLinearColor> Pixels)
    {
        FMarks Marks;
        for (int32 Index = 0; Index < Pixels.Num(); ++Index)
        {
            const auto& Color = Pixels[Index];
            const FVector2D UV((Index % TargetSize.X + .5) / TargetSize.X, (Index / TargetSize.X + .5) / TargetSize.Y);
            if (Color.R > Color.G + .2f && Color.R > Color.B + .2f) { Marks.Red += UV; ++Marks.RedCount; }
            if (Color.G > Color.R + .2f && Color.G > Color.B + .2f) { Marks.Green += UV; ++Marks.GreenCount; }
        }
        if (Marks.RedCount > 0) Marks.Red /= Marks.RedCount;
        if (Marks.GreenCount > 0) Marks.Green /= Marks.GreenCount;
        return Marks;
    }

    class FPlanarCaptureReadback final : public IAutomationLatentCommand
    {
    public:
        FPlanarCaptureReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCamera,
            UStaticMeshComponent& InAbove, UStaticMeshComponent& InBelow, Planar::Pose InPose)
            : Test(InTest), World(InWorld), Camera(InCamera), UpperMarker(InAbove), LowerMarker(InBelow), Pose(InPose)
        {}
        ~FPlanarCaptureReadback() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Drawable(UpperMarker) || !Drawable(LowerMarker))
            {
                if (World.GetRealTimeSeconds() < 10.) return false;
                Test.AddError(TEXT("Planar reflection markers never finished their draw state."));
                return true;
            }
            Camera.CustomProjectionMatrix = CaptureProjection(Phase, Pose);
            Camera.CaptureScene();
            auto* Target = Camera.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Actual HDR mirror render target readback"), Target &&
                Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == TargetSize.X * TargetSize.Y))
                return true;
            if (++Warmup < 4) return false;
            Warmup = 0;

            const FMarks Marks = FindMarkers(Pixels);
            Test.AddInfo(FString::Printf(TEXT("Planar mirror step %d: above %d pixels at %.5f %.5f, submerged %d"),
                Phase, Marks.GreenCount, Marks.Green.X, Marks.Green.Y, Marks.RedCount));
            if (!Test.TestTrue(TEXT("Above-water geometry renders at the custom axis projection"),
                Marks.GreenCount >= 4 && (Marks.Green - Project(AboveWaterMarkerPosition)).Size() < .04)) return true;
            if (Phase < 2 && !Test.TestTrue(TEXT("Without the oblique cut the submerged marker is visible"),
                Marks.RedCount >= 4 && (Marks.Red - Project(BelowWaterMarkerPosition)).Size() < .04)) return true;

            if (Phase == 0) CenteredImage = Marks.Green;
            else if (Phase == 1)
            {
                CroppedImage = Marks.Green;
                Test.TestTrue(TEXT("Off-axis crop shifts the real image independently of the mirror pose"),
                    FMath::Abs(CenteredImage.X - CroppedImage.X) > .10);
            }
            else
            {
                Test.TestTrue(TEXT("Authored 5mm clip plane removes below-water pixels without shifting the mirror image"),
                    Marks.RedCount == 0 && (Marks.Green - CroppedImage).Size() < .015);
                return true;
            }
            ++Phase;
            return false;
        }

    private:
        static bool Drawable(const UStaticMeshComponent& Comp)
        {
            return Comp.GetSceneProxy() && !FStaticMeshSceneProxyDesc(&Comp).UsePSOPrecacheFallbackMaterial();
        }
        FVector2D Project(FVector WorldPoint) const
        {
            const FVector Local = Camera.GetComponentTransform().InverseTransformPosition(WorldPoint);
            const FVector4 Clip = Camera.CustomProjectionMatrix.TransformFVector4(FVector4(Local.Y, Local.Z, Local.X, 1.));
            return FVector2D(.5 + .5 * Clip.X / Clip.W, .5 - .5 * Clip.Y / Clip.W);
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Camera;
        UStaticMeshComponent& UpperMarker;
        UStaticMeshComponent& LowerMarker;
        const Planar::Pose Pose;
        FVector2D CenteredImage = FVector2D::ZeroVector, CroppedImage = FVector2D::ZeroVector;
        int32 Phase = 0, Warmup = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolPlanarCaptureTest, "FrontRooms.Pool.PlanarCaptureProjection",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolPlanarCaptureTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("The SceneCapture2D matrix verification requires rendered pixels."));
        return true;
    }
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Green = MarkerMaterial(FLinearColor(0.f, 3.f, 0.f));
    auto* Red = MarkerMaterial(FLinearColor(3.f, 0.f, 0.f));
    if (!TestNotNull(TEXT("Actual cube for above and below the source waterline"), Mesh) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Green) || !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Red))
        return false;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Private planar-capture fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    AActor* Owner = World->SpawnActor<AActor>();
    auto* UpperMarker = Marker(*Owner, *Mesh, *Green, AboveWaterMarkerPosition);
    auto* LowerMarker = Marker(*Owner, *Mesh, *Red, BelowWaterMarkerPosition);

    const float Angle = FMath::DegreesToRadians(25.f);
    const Planar::Pose Viewer{{0.f, 1.65f, 0.f}, {0.f, -FMath::Sin(Angle), FMath::Cos(Angle)},
        {0.f, FMath::Cos(Angle), FMath::Sin(Angle)}};
    const auto Mirror = Planar::Mirror(Viewer, 0.f);
    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetWorldLocationAndRotation(ToUnrealDirection(Mirror.eye) * 100.,
        FRotationMatrix::MakeFromXZ(ToUnrealDirection(Mirror.forward), ToUnrealDirection(Mirror.up)).ToQuat());
    Capture->bCaptureEveryFrame = Capture->bCaptureOnMovement = false;
    Capture->bUseCustomProjectionMatrix = true;
    Capture->FOVAngle = 106.f;
    Capture->bEnableClipPlane = false;
    Capture->CaptureSource = SCS_SceneColorHDR;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetScreenSpaceReflections(false);
    Capture->ShowFlags.SetLumenReflections(false);
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(TargetSize.X, TargetSize.Y, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FPlanarCaptureReadback>(*this, *World, *Capture, *UpperMarker, *LowerMarker, Mirror));
    return true;
}

#endif
