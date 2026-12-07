#include "FrontRoomsRunStudy.h"

#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"

namespace
{
    namespace Leaves=frontrooms::migration::run_recede::light_leaves;
    using Phase=frontrooms::migration::run_recede::look_back::Phase;
}

void AFrontRoomsRunStudyMode::BindLightLeavesCameraBreath()
{
    Mechanism->OnLightLeavesTrip.AddWeakLambda(this,[this] { LightLeavesBreath.Reset(); });
    Mechanism->OnLookBackReset.AddWeakLambda(this,[this] { LightLeavesBreath.Reset(); });
    Mechanism->OnLightLeavesSignal.AddWeakLambda(this,[this](const Leaves::Signal& Signal)
    {
        if (Signal.event!=Leaves::Event::CloudOrLensTell ||
            Mechanism->GetLightLeaves()->Run().lens!=Leaves::Lens::TunnelBreath)
            return;

        const float Tell=static_cast<float>(Signal.value-LightLeavesCameraEpoch);
        const float Travel=Mechanism->GetLightLeavesFinalLine()-Mechanism->GetStudyRestLine();
        // The row's glide begins braking at the same time as the original living wall's landing.
        const float Land=Tell+Leaves::TellTime+Leaves::TravelTime(Travel,false)-Leaves::RampDown;
        LightLeavesBreath.Tell(Tell,Land);
    });
}

void AFrontRoomsRunStudyMode::UpdateLightLeavesCameraBreath(bool bReduce)
{
    const auto Alarm=Mechanism->GetLightLeavesAlarm().Current();
    if (Alarm==Phase::Armed)
        LightLeavesBreath.Reset();
    else
    {
        const float Now=static_cast<float>(GetWorld()->GetTimeSeconds()-LightLeavesCameraEpoch);
        LightLeavesBreath.Update(Now,Alarm==Phase::Resetting,bReduce);
    }
}
