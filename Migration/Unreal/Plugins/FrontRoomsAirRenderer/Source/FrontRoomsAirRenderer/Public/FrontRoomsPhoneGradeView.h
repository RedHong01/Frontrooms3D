#pragma once

#include "CoreMinimal.h"
#include "RHIResources.h"
#include "SceneViewExtension.h"
#include "UObject/StrongObjectPtr.h"

class UVolumeTexture;

namespace FrontRoomsPhoneGrade
{
    class FRONTROOMSAIRRENDERER_API FView final : public FWorldSceneViewExtension
    {
    public:
        FView(const FAutoRegister& Register, UWorld* World, UVolumeTexture* Reference);
        void SetView(uint32 Key)
        {
            LocalView.Store(Key);
            if (Key == 0) bHasTexture.Store(false);
        }
        bool HasTexture() const { return bHasTexture.Load(); }

    private:
        bool IsActiveThisFrame_Internal(const FSceneViewExtensionContext& Context) const override;
        void PreRenderView_RenderThread(FRDGBuilder& GraphBuilder, FSceneView& View) override;

        TStrongObjectPtr<UVolumeTexture> Target;
        FTextureRHIRef LastGrade;
        TAtomic<uint32> LocalView{0};
        TAtomic<bool> bHasTexture{false};
    };
}
