#pragma once

#include "Engine/BlendableInterface.h"
#include "UObject/Object.h"
#include "FrontRoomsPhoneRegisteredLayer.generated.h"

class UCameraComponent;
class UMaterialInstanceDynamic;
class UVolumeTexture;
namespace FrontRoomsPhoneGrade { class FView; }

UCLASS()
class UFrontRoomsPhoneRegisteredLayer : public UObject, public IBlendableInterface
{
    GENERATED_BODY()

public:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> Surface;

    void SetPanel(UMaterialInstanceDynamic* Panel);
    bool HasLiveGrade() const;
    void SetToneEnabled(bool bEnabled) { bToneEnabled = bEnabled; }
    virtual void OverrideBlendableSettings(FSceneView& View, float Weight) const override;

private:
    UPROPERTY(Transient)
    TObjectPtr<UMaterialInstanceDynamic> PhysicalPanel;

    UPROPERTY(Transient)
    TObjectPtr<UVolumeTexture> ToneLut;

    TSharedPtr<FrontRoomsPhoneGrade::FView, ESPMode::ThreadSafe> Grade;
    bool bToneEnabled = true;
    mutable bool bLinearInput = false;
};

namespace FrontRoomsPhoneRegisteredLayer
{
    class FState
    {
    public:
        UMaterialInstanceDynamic* Bind(UCameraComponent& Camera);
        void SetPanel(UMaterialInstanceDynamic* Panel);
        void Hide();
        void Reset();

    private:
        TWeakObjectPtr<UCameraComponent> Camera;
        TWeakObjectPtr<UFrontRoomsPhoneRegisteredLayer> Layer;
        bool bUnavailable = false;
    };
}
