#pragma once

#include "Blueprint/UserWidget.h"
#include "FrontRoomsPlayerRunMeter.generated.h"

UCLASS()
class UFrontRoomsPlayerRunMeter : public UUserWidget
{
    GENERATED_BODY()

public:
    void SetMeterState(bool bShown, int32 Segments);

protected:
    int32 NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
        FSlateWindowElementList& Elements, int32 Layer, const FWidgetStyle& Style, bool bEnabled) const override;

private:
    int32 Filled = 0;
};
