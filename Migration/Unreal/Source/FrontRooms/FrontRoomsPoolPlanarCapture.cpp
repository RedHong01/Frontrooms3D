#include "FrontRoomsPoolPlanarCapture.h"

#include "FrontRoomsPoolPlanarRoute.h"
#include "FrontRoomsPoolRouteWorld.h"

#include "Algo/Find.h"
#include "Camera/PlayerCameraManager.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "ConvexVolume.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "Math/RotationMatrix.h"
#include "Math/TranslationMatrix.h"
#include "RHI.h"
#include "SceneView.h"

namespace FrontRoomsPoolPlanarCapture
{
    namespace
    {
        namespace Rules = frontrooms::migration::pool_planar;
        constexpr double Cm = 100.;

        Rules::Point UnityWorldPoint(FVector Unreal)
        {
            return {static_cast<float>(Unreal.Y / Cm), static_cast<float>(Unreal.Z / Cm), static_cast<float>(Unreal.X / Cm)};
        }

        FVector UnrealWorldVector(Rules::Point Unity) { return FVector(Unity.z, Unity.x, Unity.y); }

        int32 CaptureAge(uint64 Now, uint64 Previous)
        {
            return Now < Previous ? -1 : static_cast<int32>(FMath::Min<uint64>(Now - Previous, 121));
        }

        FMatrix CaptureReversedZ(const Rules::Matrix& Matrix)
        {
            FMatrix Converted(ForceInitToZero);
            for (int32 Col = 0; Col < 4; ++Col)
            {
                // UE's capture view uses +Z forward, centimetres, row vectors, and [1,0] near-to-far.
                const double Scale = Col == 2 ? -1. : Col == 3 ? Cm : 1.;
                Converted.M[Col][0] = Matrix[0][Col] * Scale;
                Converted.M[Col][1] = Matrix[1][Col] * Scale;
                Converted.M[Col][2] = (Matrix[3][Col] - Matrix[2][Col]) * (.5 * Scale);
                Converted.M[Col][3] = Matrix[3][Col] * Scale;
            }
            return Converted;
        }

        USceneCaptureComponent2D* CreateCapture(AActor& Owner)
        {
            auto* Capture = NewObject<USceneCaptureComponent2D>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Capture);
            Capture->bCaptureEveryFrame = false;
            Capture->bCaptureOnMovement = false;
            Capture->bEnableClipPlane = false;
            Capture->bUseCustomProjectionMatrix = true;
            Capture->bAlwaysPersistRenderingState = false;
            Capture->bRenderInMainRenderer = false;
            Capture->CaptureSource = SCS_SceneColorHDRNoAlpha;
            Capture->ShowFlags.SetAntiAliasing(false);
            Capture->ShowFlags.SetEyeAdaptation(false);
            Capture->ShowFlags.SetMotionBlur(false);
            Capture->ShowFlags.SetPostProcessing(false);
            Capture->ShowFlags.SetDynamicShadows(false);
            Capture->ShowFlags.SetAmbientOcclusion(false);
            Capture->ShowFlags.SetScreenSpaceReflections(false);
            Capture->ShowFlags.SetLumenReflections(false);
            Capture->ShowFlags.SetScreenPercentage(false);
            Capture->RegisterComponent();
            return Capture;
        }

        UTextureRenderTarget2D* PrepareTarget(USceneCaptureComponent2D& Capture, FIntPoint Size)
        {
            auto* Target = Capture.TextureTarget.Get();
            if (Target && Target->SizeX == Size.X && Target->SizeY == Size.Y) return Target;

            constexpr EPixelFormat RGB = PF_FloatR11G11B10;
            const EPixelFormat Format = GPixelFormats[RGB].Supported &&
                EnumHasAllFlags(GPixelFormats[RGB].Capabilities, EPixelFormatCapabilities::RenderTarget | EPixelFormatCapabilities::TextureMipmaps)
                ? RGB : PF_FloatRGBA;
            if (!Target)
            {
                Target = NewObject<UTextureRenderTarget2D>(&Capture, NAME_None, RF_Transient);
                Target->ClearColor = FLinearColor::Black;
                Target->bAutoGenerateMips = true;
                Target->MipsSamplerFilter = TF_Trilinear;
                Target->MipsAddressU = Target->MipsAddressV = TA_Clamp;
                Capture.TextureTarget = Target;
            }
            Target->InitCustomFormat(Size.X, Size.Y, Format, true);
            Target->UpdateResourceImmediate(true);
            return Target;
        }
    }

    FState::~FState() { Reset(); }

    void FState::Clear(FSlot& Slot)
    {
        if (auto* Capture = Slot.Capture.Get())
        {
            Capture->TextureTarget = nullptr;
            if (auto* Actor = Capture->GetOwner()) Actor->RemoveInstanceComponent(Capture);
            Capture->DestroyComponent();
        }
        Slot = {};
    }

    void FState::Reset()
    {
        Published.Reset();
        for (auto& Slot : Slots) Clear(Slot);
        OwnedRoute.Reset();
        PlanHash.Reset();
        LastUpdateFrame = MAX_uint64;
    }

    void FState::Update(AFrontRoomsPoolRouteWorld& Owner, const APlayerController& Player, Tier Quality,
        TConstArrayView<FWaterSheet> Sheets, TConstArrayView<UPrimitiveComponent*> ExcludedPrimitives)
    {
        const UWorld* World = Owner.GetWorld();
        const auto* Plan = Owner.CurrentPlan();
        if (!Plan || !FrontRoomsPoolPlanarRoute::FState::Requested(World) ||
            Player.GetWorld() != World || !Player.IsLocalPlayerController())
        {
            Reset();
            return;
        }
        if (OwnedRoute.Get() != &Owner || PlanHash != Plan->PlanHash)
        {
            Reset();
            OwnedRoute = &Owner;
            PlanHash = Plan->PlanHash;
        }

        const uint64 CurrentFrame = GFrameCounter;
        if (LastUpdateFrame == CurrentFrame) return;
        LastUpdateFrame = CurrentFrame;
        Published.Reset();

        const ULocalPlayer* LocalPlayer = Player.GetLocalPlayer();
        FSceneViewProjectionData View;
        TArray<Rules::Body, TInlineAllocator<12>> BodyList;
        FIntPoint ViewSize = FIntPoint::ZeroValue;
        const auto* Camera = Player.PlayerCameraManager.Get();
        if (Quality != Tier::Probe && !Sheets.IsEmpty() && !ExcludedPrimitives.IsEmpty() && Camera && LocalPlayer &&
            LocalPlayer->ViewportClient && LocalPlayer->ViewportClient->Viewport &&
            LocalPlayer->GetProjectionData(LocalPlayer->ViewportClient->Viewport, View))
        {
            ViewSize = View.GetConstrainedViewRect().Size();
            FConvexVolume Visible;
            GetViewFrustumBounds(Visible, View.ComputeViewProjectionMatrix(), true);
            for (const auto& Sheet : Sheets.Left(FMath::Min(Sheets.Num(), 12)))
            {
                if (!Sheet.DrawableBounds.IsValid || !Sheet.RoomBounds.IsValid || !FMath::IsFinite(Sheet.SurfaceZ)) continue;
                const FBox& Draw = Sheet.DrawableBounds;
                const FBox& Room = Sheet.RoomBounds;
                BodyList.Add({static_cast<float>(Sheet.SurfaceZ / Cm),
                    {UnityWorldPoint(Draw.Min), UnityWorldPoint(Draw.Max)},
                    {UnityWorldPoint(Room.Min), UnityWorldPoint(Room.Max)}, true, true,
                    Visible.IntersectBox(Draw.GetCenter(), Draw.GetExtent()), Sheet.bRefract});
            }
        }

        const std::span<const Rules::Body> Bodies(BodyList.GetData(), BodyList.Num());
        const auto Eye = Bodies.empty() ? Rules::Point{} : UnityWorldPoint(View.ViewOrigin);
        const auto Choice = Rules::Select(Bodies, Eye, Quality);
        const auto Picked = Choice.Picked();
        const auto IsPicked = [&](int32 Key) { return std::ranges::find(Picked, Key) != Picked.end(); };
        for (auto& Slot : Slots)
            if (Slot.bHasKey && Rules::Expired(IsPicked(Slot.Frame.HeightMillimetres),
                CaptureAge(CurrentFrame, Slot.Frame.CaptureFrame), 0)) Clear(Slot);
        if (Picked.empty() || ViewSize.X <= 0 || ViewSize.Y <= 0) return;

        const FMinimalViewInfo& CameraView = Camera->GetCameraCacheView();
        const double NearCm = CameraView.GetFinalPerspectiveNearClipPlane();
        const double ScaleY = FMath::Abs(View.ProjectionMatrix.M[1][1]);
        if (NearCm <= 0. || ScaleY <= UE_SMALL_NUMBER || !View.IsPerspectiveProjection()) return;

        const auto Orientation = CameraView.Rotation.Quaternion();
        const auto ToUnityDirection = [](FVector V) { return UnityWorldPoint(V * Cm); };
        const Rules::Pose Viewer{Eye, ToUnityDirection(Orientation.GetForwardVector()), ToUnityDirection(Orientation.GetUpVector())};
        const float Near = static_cast<float>(NearCm / Cm);
        const double DepthScale = View.ProjectionMatrix.M[2][2];
        const float ViewerFar = DepthScale < -UE_SMALL_NUMBER
            ? static_cast<float>(-View.ProjectionMatrix.M[3][2] / (DepthScale * Cm)) : 60.f;
        const float Aspect = static_cast<float>(ViewSize.X) / ViewSize.Y;
        const float Fov = static_cast<float>(2. * FMath::Atan(1. / ScaleY));
        const auto Image = Rules::TargetSize(Quality, ViewSize.X, ViewSize.Y);
        const int32 GpuLimit = static_cast<int32>(GetMax2DTextureDimension());
        const FIntPoint ImageSize(FMath::Min(Image.width, GpuLimit), FMath::Min(Image.height, GpuLimit));
        const FMatrix WorldToViewer = FTranslationMatrix(-View.ViewOrigin) * View.ViewRotationMatrix;

        const auto WorldToUnityView = [&](Rules::Point P)
        {
            const auto V = WorldToViewer.TransformPosition(UnrealWorldVector(P) * Cm);
            return Rules::Point{static_cast<float>(V.X / Cm), static_cast<float>(V.Y / Cm), static_cast<float>(-V.Z / Cm)};
        };
        const auto Project = [&](Rules::Point P)
        {
            const auto H = View.ProjectionMatrix.TransformFVector4(FVector4(P.x * Cm, P.y * Cm, -P.z * Cm, 1.));
            return Rules::Projected{static_cast<float>(H.X / Cm), static_cast<float>(H.Y / Cm), static_cast<float>(H.W / Cm)};
        };

        for (const int32 Key : Picked)
        {
            auto* Slot = Algo::FindByPredicate(Slots, [Key](const FSlot& Entry)
                { return Entry.bHasKey && Entry.Frame.HeightMillimetres == Key; });
            if (!Slot)
                for (auto& Entry : Slots)
                {
                    if (Entry.bHasKey && IsPicked(Entry.Frame.HeightMillimetres)) continue;
                    if (!Slot || !Entry.bHasKey || Entry.Frame.CaptureFrame < Slot->Frame.CaptureFrame) Slot = &Entry;
                    if (!Entry.bHasKey) break;
                }
            if (!Slot) continue;
            const bool bValid = Slot->bHasKey && Slot->Frame.HeightMillimetres == Key && Slot->Capture.IsValid() && Slot->Frame.Texture;
            if (Rules::NeedsCapture(Quality, CaptureAge(CurrentFrame, Slot->Frame.CaptureFrame), 0, bValid))
            {
                const float Height = Rules::PlaneHeight(Key);
                const auto Mirror = Rules::Mirror(Viewer, Height);
                const auto Crop = Rules::WaterRect(Bodies, Key, Near, Rules::Scale(Quality, ViewSize.Y), WorldToUnityView, Project);
                const float Far = Rules::FarFor(Bodies, Key, Mirror.eye, Quality, ViewerFar);
                if (Far <= Near) continue;

                const FVector Origin = UnrealWorldVector(Mirror.eye) * Cm;
                const FMatrix Basis = FRotationMatrix::MakeFromXZ(
                    UnrealWorldVector(Mirror.forward), UnrealWorldVector(Mirror.up));
                const FVector CameraUpInWorld = Basis.GetScaledAxis(EAxis::Z);
                const FVector CameraRightInWorld = Basis.GetScaledAxis(EAxis::Y);
                const FVector CameraForwardInWorld = Basis.GetScaledAxis(EAxis::X);
                const Rules::Point N{static_cast<float>(CameraRightInWorld.Z), static_cast<float>(CameraUpInWorld.Z),
                    static_cast<float>(-CameraForwardInWorld.Z)};
                const float PlaneY = Height + Rules::ClipOffset - Mirror.eye.y;
                const Rules::Point ClipPoint{N.x * PlaneY, N.y * PlaneY, N.z * PlaneY};
                const auto Frustum = Rules::CaptureFrustum(Crop, Fov, Aspect, Near, Far);
                const auto Projection = CaptureReversedZ(Rules::ObliqueCapture(Frustum, ClipPoint, N));
                if (Projection.ContainsNaN()) continue;

                auto* Capture = Slot->Capture.Get();
                if (!Capture)
                {
                    Capture = CreateCapture(Owner);
                    Slot->Capture = Capture;
                }
                auto* Target = PrepareTarget(*Capture, ImageSize);
                Capture->ClearHiddenComponents();
                for (auto* Primitive : ExcludedPrimitives)
                    if (IsValid(Primitive) && Primitive->GetWorld() == Owner.GetWorld()) Capture->HideComponent(Primitive);
                const double HorizontalRadians = 2. * FMath::Atan(Aspect * Rules::Overscan * FMath::Tan(Fov * .5));
                Capture->FOVAngle = FMath::RadiansToDegrees(HorizontalRadians);
                Capture->MaxViewDistanceOverride = Far * Cm;
                Capture->CustomProjectionMatrix = Projection;
                Capture->SetWorldLocationAndRotation(Origin, Basis.ToQuat());
                Capture->CaptureSceneDeferred();

                const FMatrix ToCaptureAxis(FPlane(0., 0., 1., 0.), FPlane(1., 0., 0., 0.),
                    FPlane(0., 1., 0., 0.), FPlane(0., 0., 0., 1.));
                Slot->Frame = {Target, FTranslationMatrix(-Origin) * Basis.GetTransposed() * ToCaptureAxis * Projection,
                    Key, CurrentFrame, ImageSize};
                Slot->bHasKey = true;
            }
            if (Slot->bHasKey && Slot->Frame.HeightMillimetres == Key && Slot->Frame.Texture) Published.Add(Slot->Frame);
        }
    }
}
