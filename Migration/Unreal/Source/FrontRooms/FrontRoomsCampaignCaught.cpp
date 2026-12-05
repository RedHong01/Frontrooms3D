#include "FrontRoomsCampaign.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "Kismet/GameplayStatics.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Text/STextBlock.h"

void AFrontRoomsCampaignController::RetryCampaign()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>())
        if (!Mode->TryAgain(*this, false)) Mode->EndCampaignFromPause(*this);
}

void AFrontRoomsCampaignMode::ShowCaught(APlayerController& Player, int32 Floor, int32 Explored)
{
    if (bCaught) return;
    bCaught = true;
    CaughtAt = FPlatformTime::Seconds();
    Player.SetIgnoreMoveInput(true);
    Player.SetIgnoreLookInput(true);
    Player.SetPause(true);
    if (auto* Audio = GetWorld()->GetSubsystem<UFrontRoomsEnvironmentAudioSubsystem>()) Audio->SetSuppressed(true);
    Player.bShowMouseCursor = true;
    Player.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    if (!GEngine || !GEngine->GameViewport) return;

    const FText RunStats = FText::Format(NSLOCTEXT("FrontRooms", "CaughtRunStats", "FLOOR {0}   ·   {1} CELLS EXPLORED"), Floor, Explored);
    TWeakObjectPtr<APlayerController> RetryPlayer(&Player);
    CaughtOverlay = SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder)
            .BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(0.f, 0.f, 0.f, .82f))
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center)
        [
            SNew(SVerticalBox)
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 12)
            [
                SNew(STextBlock)
                .Text(NSLOCTEXT("FrontRooms", "CaughtTitle", "CAUGHT"))
                .Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 42))
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center).Padding(0, 0, 0, 32)
            [
                SNew(STextBlock).Text(RunStats)
            ]
            + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Center)
            [
                SNew(SButton)
                .Text(NSLOCTEXT("FrontRooms", "TryAgain", "R  TRY AGAIN"))
                .OnClicked_Lambda([this, RetryPlayer]
                {
                    if (RetryPlayer.IsValid()) TryAgain(*RetryPlayer, false);
                    return FReply::Handled();
                })
            ]
        ];
    GEngine->GameViewport->AddViewportWidgetContent(CaughtOverlay.ToSharedRef(), 60);
}

bool AFrontRoomsCampaignMode::TryAgain(APlayerController& Player, bool bDelayedInput)
{
    if (!bCaught || (bDelayedInput && FPlatformTime::Seconds() - CaughtAt < .6)) return false;
    const FString Options = bHasFixedSeed ? FString::Printf(TEXT("Retry=1?Seed=%d"), PreviewSeed) : TEXT("Retry=1");
    Player.SetPause(false);
    UGameplayStatics::OpenLevelBySoftObjectPtr(this,
        TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/FrontRooms/UnityMapped/Level0_CampaignPreview.Level0_CampaignPreview"))),
        true, Options);
    return true;
}

void AFrontRoomsCampaignMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if (CaughtOverlay && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(CaughtOverlay.ToSharedRef());
    CaughtOverlay.Reset();
    SetSoundCaptions(false);
    RemovePauseOverlay();
    if (RelayReadout && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(RelayReadout.ToSharedRef());
    RelayReadout.Reset();
    Super::EndPlay(Reason);
}
