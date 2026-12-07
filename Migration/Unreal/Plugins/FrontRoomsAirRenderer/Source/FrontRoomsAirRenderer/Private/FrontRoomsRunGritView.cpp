#include "FrontRoomsRunGritView.h"

#include "FrontRoomsRunGritDraw.h"
#include "EngineModule.h"
#include "RendererInterface.h"
#include "RenderingThread.h"
#include "SceneRendering.h"
#if WITH_DEV_AUTOMATION_TESTS
#include "Math/PackedVector.h"
#include "RenderGraphUtils.h"
#include "RHIGPUReadback.h"
#endif

namespace FrontRoomsRunGrit
{
#if WITH_DEV_AUTOMATION_TESTS
    namespace
    {
        struct FPixelPair
        {
            explicit FPixelPair(TSharedRef<FPixelSample,ESPMode::ThreadSafe> InRequest)
                : Result(MoveTemp(InRequest))
            {}

            TSharedRef<FPixelSample,ESPMode::ThreadSafe> Result;
            FRHIGPUTextureReadback Before{TEXT("FrontRooms Run Grit Before")};
            FRHIGPUTextureReadback After{TEXT("FrontRooms Run Grit After")};
            EPixelFormat Format = PF_Unknown;

            bool Decode(FRHIGPUTextureReadback& Readback,TArray<FLinearColor>& Out) const
            {
                if (Format!=PF_FloatRGBA && Format!=PF_A32B32G32R32F &&
                    !((Format==PF_FloatRGB || Format==PF_FloatR11G11B10) && GPixelFormats[Format].BlockBytes==sizeof(FFloat3Packed))) return false;
                int32 Pitch=0,Height=0;
                const void* Raw=Readback.Lock(Pitch,&Height);
                const auto Size=Result->PrimarySize;
                const bool bValid=Raw && Size.X>0 && Size.Y>0 && Pitch>=Size.X && Height>=Size.Y;
                if (bValid)
                {
                    Out.SetNumUninitialized(Size.X*Size.Y);
                    for (int32 Y=0; Y<Size.Y; ++Y)
                        for (int32 X=0; X<Size.X; ++X)
                        {
                            const int32 In=Y*Pitch+X;
                            const int32 Dst=Y*Size.X+X;
                            if (Format==PF_FloatRGBA)
                                Out[Dst]=static_cast<const FFloat16Color*>(Raw)[In].GetFloats();
                            else if (Format==PF_A32B32G32R32F)
                                Out[Dst]=static_cast<const FLinearColor*>(Raw)[In];
                            else
                                Out[Dst]=static_cast<const FFloat3Packed*>(Raw)[In].ToLinearColor();
                        }
                }
                if (Raw) Readback.Unlock();
                return bValid;
            }

            bool Complete()
            {
                if (!Before.IsReady() || !After.IsReady()) return false;
                Result->bReadSucceeded=Decode(Before,Result->Before) && Decode(After,Result->After);
                Result->Ready.Store(true);
                return true;
            }
        };

        FIntRect ProjectedControl(const FBox& Box,const FSceneView& View,const FIntRect& Frame)
        {
            FVector2D Min(TNumericLimits<double>::Max(),TNumericLimits<double>::Max());
            FVector2D Max(-TNumericLimits<double>::Max(),-TNumericLimits<double>::Max());
            for (int32 Index=0; Index<8; ++Index)
            {
                const FVector Point(Index&1?Box.Max.X:Box.Min.X,Index&2?Box.Max.Y:Box.Min.Y,Index&4?Box.Max.Z:Box.Min.Z);
                FVector2D Pixel;
                if (!FSceneView::ProjectWorldToScreen(Point,Frame,View.ViewMatrices.GetWorldToClip(),Pixel,true))
                    return FIntRect(0,0,0,0);
                Min.X=FMath::Min(Min.X,Pixel.X);
                Min.Y=FMath::Min(Min.Y,Pixel.Y);
                Max.X=FMath::Max(Max.X,Pixel.X);
                Max.Y=FMath::Max(Max.Y,Pixel.Y);
            }
            const FVector2D Margin=(Max-Min)*.20;
            return FIntRect(
                FMath::Clamp(FMath::CeilToInt(Min.X+Margin.X)-Frame.Min.X,0,Frame.Width()),
                FMath::Clamp(FMath::CeilToInt(Min.Y+Margin.Y)-Frame.Min.Y,0,Frame.Height()),
                FMath::Clamp(FMath::FloorToInt(Max.X-Margin.X)-Frame.Min.X,0,Frame.Width()),
                FMath::Clamp(FMath::FloorToInt(Max.Y-Margin.Y)-Frame.Min.Y,0,Frame.Height()));
        }
    }
#endif

    struct FView::FState
    {
        FState(FSceneInterface& InScene, bool bInAllowSceneCapture)
            : Scene(&InScene), bAllowSceneCapture(bInAllowSceneCapture)
        {}

        void Accept(FFrame&& Incoming)
        {
            for (const FUpload& Upload : Incoming.Writes)
                Ring.QueueWrite(Upload.Destination,Upload.Grains);
            Incoming.Writes.Reset();
            Frame = MoveTemp(Incoming);
        }

        void Render(FPostOpaqueRenderParameters& Stage)
        {
            const FSceneView* View = Stage.View;
            if (!View || !View->Family || View->Family->Scene!=Scene ||
                View->bIsReflectionCapture || View->bIsPlanarReflection ||
                (View->bIsSceneCapture && !bAllowSceneCapture) ||
                !View->IsPerspectiveProjection()) return;

            FDraw Draw;
            if (Frame.Atlas.IsValid())
                if (FRHITexture* Texture=Frame.Atlas->GetReferencedTexture();
                    Texture && Texture->GetDesc().Extent==FIntPoint(128,16)) Draw.Atlas=Texture;
            const FTransform& Corridor = Frame.WorldFromCorridor;
            Draw.SourceOriginWorldCm=Corridor.GetLocation();
            Draw.SourceRightWorld=Corridor.GetUnitAxis(EAxis::Y);
            Draw.SourceUpWorld=Corridor.GetUnitAxis(EAxis::Z);
            Draw.SourceForwardWorld=Corridor.GetUnitAxis(EAxis::X);
            Draw.AdditionalLights=Frame.Lights;
            const FVector Eye=Corridor.InverseTransformPositionNoScale(View->ViewMatrices.GetViewOrigin())*.01;
            const auto& Ambient=Eye.X>42.1 ? Frame.HallAmbient : Frame.CorridorAmbient;
            Draw.AmbientPolynomial=MakeArrayView(Ambient.GetData(),Ambient.Num());
            Draw.FogLinearColor=Frame.FogLinearColor;
            Draw.FogDepthProjection=Frame.FogDepthProjection;
            Draw.FogParameters=FVector2f(Frame.FogExp2Scale,0);
            Draw.FogMode=3;
            Draw.SourceFarMetres=Frame.SourceFarMetres;
            Draw.FloorMetres=Frame.FloorMetres;
            Draw.Clock=Frame.Clock;
            const auto Bounds=FBox::BuildAABB(FVector((Frame.HeadLine-3.f)*100.,0.,130.),FVector(700.,700.,160.))
                .TransformBy(Corridor);
            Draw.Count=View->ViewFrustum.IntersectBox(Bounds.GetCenter(),Bounds.GetExtent()) ? Frame.Count : 0;
#if WITH_DEV_AUTOMATION_TESTS
            if (Capture && Capture->Complete()) Capture.Reset();
            FPixelPair* ThisFrame=nullptr;
            if (PendingCapture.IsValid() && !Capture && Stage.GraphBuilder && Stage.ColorTexture &&
                !Stage.ViewportRect.IsEmpty() && Stage.ColorTexture->Desc.NumSamples==1 && View->bIsGameView)
            {
                Capture=MakeUnique<FPixelPair>(PendingCapture.ToSharedRef());
                PendingCapture.Reset();
                ThisFrame=Capture.Get();
                auto& Result=ThisFrame->Result.Get();
                Result.PrimarySize=Stage.ViewportRect.Size();
                Result.OutputSize=View->UnscaledViewRect.Size();
                Result.ControlRect=ProjectedControl(Result.ProjectedControl,*View,Stage.ViewportRect);
                Result.Clock=Frame.Clock;
                Result.Count=Draw.Count;
                Result.NumLights=Draw.AdditionalLights.Num();
                Result.bAtlasIsReady=Draw.Atlas.IsValid();
                ThisFrame->Format=Stage.ColorTexture->Desc.Format;
                const auto& Rect=Stage.ViewportRect;
                AddEnqueueCopyPass(*Stage.GraphBuilder,&ThisFrame->Before,Stage.ColorTexture,
                    FResolveRect(Rect.Min.X,Rect.Min.Y,Rect.Max.X,Rect.Max.Y));
            }
#endif
            Ring.Render(Stage,Draw);
#if WITH_DEV_AUTOMATION_TESTS
            if (ThisFrame)
            {
                const auto& Rect=Stage.ViewportRect;
                AddEnqueueCopyPass(*Stage.GraphBuilder,&ThisFrame->After,Stage.ColorTexture,
                    FResolveRect(Rect.Min.X,Rect.Min.Y,Rect.Max.X,Rect.Max.Y));
            }
#endif
        }

        FSceneInterface* Scene;
        const bool bAllowSceneCapture;
        FDelegateHandle Delegate;
        FFrame Frame;
        FRing Ring;
#if WITH_DEV_AUTOMATION_TESTS
        TSharedPtr<FPixelSample,ESPMode::ThreadSafe> PendingCapture;
        TUniquePtr<FPixelPair> Capture;
#endif
    };

    FView::FView() = default;
    FView::~FView() { Stop(); }

    void FView::Start(FSceneInterface& Scene, bool bAllowSceneCapture)
    {
        check(IsInGameThread());
        if (State.IsValid()) return;
        State=MakeShared<FState,ESPMode::ThreadSafe>(Scene,bAllowSceneCapture);
        auto* Renderer=&GetRendererModule();
        ENQUEUE_RENDER_COMMAND(RegisterFrontRoomsRunGritView)(
            [Data=State,Renderer](FRHICommandListImmediate&)
            {
                Data->Delegate=Renderer->RegisterPostOpaqueRenderDelegate(
                    FPostOpaqueRenderDelegate::CreateSP(Data.ToSharedRef(),&FState::Render));
            });
    }

    void FView::Publish(FFrame&& Frame)
    {
        check(IsInGameThread());
        if (!State.IsValid()) return;
        ENQUEUE_RENDER_COMMAND(UpdateFrontRoomsRunGritView)(
            [Data=State,Incoming=MoveTemp(Frame)](FRHICommandListImmediate&) mutable
            {
                Data->Accept(MoveTemp(Incoming));
            });
    }

#if WITH_DEV_AUTOMATION_TESTS
    void FView::RequestPixelSample(TSharedRef<FPixelSample,ESPMode::ThreadSafe> Request) const
    {
        check(IsInGameThread());
        if (!State.IsValid()) return;
        ENQUEUE_RENDER_COMMAND(RequestFrontRoomsRunGritPixels)(
            [Data=State,Request=MoveTemp(Request)](FRHICommandListImmediate&)
            {
                check(!Data->PendingCapture.IsValid() && !Data->Capture);
                Data->PendingCapture=Request;
            });
    }
#endif

    void FView::Stop()
    {
        if (!State.IsValid()) return;
        check(IsInGameThread());
        auto* Renderer=&GetRendererModule();
        ENQUEUE_RENDER_COMMAND(UnregisterFrontRoomsRunGritView)(
            [Data=MoveTemp(State),Renderer](FRHICommandListImmediate&)
            {
                Renderer->RemovePostOpaqueRenderDelegate(Data->Delegate);
            });
    }
}
