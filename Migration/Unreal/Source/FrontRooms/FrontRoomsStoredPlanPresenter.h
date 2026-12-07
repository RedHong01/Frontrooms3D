#pragma once

#include "CoreMinimal.h"
#include "../../../UnrealCore/FrontRoomsStoredPlanPrompt.hpp"

class AFrontRoomsCampaignController;
class SFrontRoomsStoredPlanPrompt;
class UGameViewportClient;

#if WITH_DEV_AUTOMATION_TESTS
struct FFrontRoomsStoredPlanPromptSample
{
    frontrooms::migration::stored_plan_prompt::Pose Pose;
    FString PaintedWords;
    uint64 FrameNumber = TNumericLimits<uint64>::Max();
    float QuietSeconds = 0.f;
    bool bReading = false;
    bool bFullView = false;
    bool bPhoneOffered = false;
    bool bTouch = false;
    bool bGamepad = false;
    bool bPresented = false;
};
#endif

class FFrontRoomsStoredPlanPresenter
{
public:
    ~FFrontRoomsStoredPlanPresenter();

    void SetRead(bool bReading, bool bFullView, bool bCanGetCloser, bool bPhoneOffered);
    void Tick(AFrontRoomsCampaignController& Player, UGameViewportClient* Viewport,
        bool bMayShow, bool bTouch, bool bGamepad, float Delta);
    void ResetPresentation();

#if WITH_DEV_AUTOMATION_TESTS
    const FFrontRoomsStoredPlanPromptSample* FreshSampleForTest() const;
#endif

private:
    void Detach();

    frontrooms::migration::stored_plan_prompt::Frame Frame;
    frontrooms::migration::stored_plan_prompt::State State;
    TWeakObjectPtr<UGameViewportClient> OwnerViewport;
    TSharedPtr<SFrontRoomsStoredPlanPrompt> Widget;
    FString LastWords;
#if WITH_DEV_AUTOMATION_TESTS
    FFrontRoomsStoredPlanPromptSample TestSample;
#endif
};
