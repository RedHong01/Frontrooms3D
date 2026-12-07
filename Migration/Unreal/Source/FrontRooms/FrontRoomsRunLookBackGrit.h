#pragma once

#include "../../../UnrealCore/FrontRoomsRunGrit.hpp"
#include "../../../UnrealCore/FrontRoomsRunGritLight.hpp"
#include "FrontRoomsRunGritView.h"
#include "UObject/StrongObjectPtr.h"

class ULocalLightComponent;
class UTexture2D;
class UWorld;

class FFrontRoomsRunLookBackGrit final
{
public:
    FFrontRoomsRunLookBackGrit();
    ~FFrontRoomsRunLookBackGrit();

    bool Start(UWorld& World);
    void Stop();
    void Bed(float Clock, float Line, float CenterX, float CenterY, float Width, float Height);
    void Sill(float Clock, float Line);
    void ResetClock(float Clock);
    void Submit(float Clock, float HeadLine, const FTransform& Corridor,
        frontrooms::migration::run_recede::grit::Alarm Alarm, float LightClock,
        TConstArrayView<const ULocalLightComponent*> Emergency, TConstArrayView<const ULocalLightComponent*> Wrap);

#if WITH_DEV_AUTOMATION_TESTS
    void RequestPixelSample(TSharedRef<FrontRoomsRunGrit::FPixelSample,ESPMode::ThreadSafe> Request) const
        { View.RequestPixelSample(MoveTemp(Request)); }
#endif

    int32 GetEmitted() const { return Emitter.Emitted(); }
    int32 GetAlive() const { return Emitter.Alive(); }

private:
    void Emit(float Clock, float Line, std::span<const frontrooms::migration::run_recede::grit::Span> Spans,
        float Bed, float Height);

    frontrooms::migration::run_recede::grit::Emitter Emitter;
    FrontRoomsRunGrit::FView View;
    TStrongObjectPtr<UTexture2D> Atlas;
    TArray<FrontRoomsRunGrit::FUpload> Uploads;
    double NextResidencyRefresh = 0.;
};
