#include "FrontRoomsPhoneGradeView.h"

#include "Engine/VolumeTexture.h"
#include "RenderGraphBuilder.h"
#include "RenderTargetPool.h"
#include "RHICommandList.h"
#include "SceneViewState.h"
#include "TextureResource.h"

FrontRoomsPhoneGrade::FView::FView(const FAutoRegister& Register, UWorld* World, UVolumeTexture* Reference)
    : FWorldSceneViewExtension(Register, World), Target(Reference)
{
}

bool FrontRoomsPhoneGrade::FView::IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const
{
    return LocalView.Load() != 0 && FWorldSceneViewExtension::IsActiveThisFrame_Internal(Context);
}

void FrontRoomsPhoneGrade::FView::PreRenderView_RenderThread(FRDGBuilder& GraphBuilder, FSceneView& View)
{
    if (!View.State || View.GetViewKey() != LocalView.Load() || !Target.Get()) return;
    const auto* State = View.State->GetConcreteViewState();
    const auto* Grade = State && State->HasValidTonemappingLUT() ? State->GetTonemappingLUT() : nullptr;
    FRHITexture* Texture = Grade ? Grade->GetRHI() : nullptr;
    auto* Resource = Target->GetResource();
    const auto& Ref = Target->TextureReference.TextureReferenceRHI;
    if (!Resource || !Ref) return;
    const bool bValid = Texture && Texture->GetDesc().IsTexture3D();
    if (bValid ? LastGrade.GetReference() != Texture : LastGrade.IsValid())
    {
        // The opaque handset samples the preceding view's completed LUT, just as exposure uses view history.
        GraphBuilder.RHICmdList.UpdateTextureReference(Ref.GetReference(),
            bValid ? Texture : Resource->TextureRHI.GetReference());
        LastGrade = bValid ? Texture : nullptr;
    }
    bHasTexture.Store(bValid);
}
