#include "FrontRoomsCampaign.h"

#include "FrontRoomsEnvironmentAudio.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsRelayRuntime.h"
#include "GameFramework/GameUserSettings.h"
#include "Kismet/GameplayStatics.h"
#include "Misc/ConfigCacheIni.h"
#include "Styling/CoreStyle.h"
#include "Widgets/Input/SButton.h"
#include "Widgets/Input/SCheckBox.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/Layout/SBox.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    constexpr auto Controls = TEXT("FrontRooms.Controls");
    constexpr auto Assist = TEXT("FrontRooms.Assist");
    constexpr auto Comfort = TEXT("FrontRooms.Comfort");

    bool ReadBool(const TCHAR* Section, const TCHAR* Key)
    {
        bool bValue = false;
        if (GConfig) GConfig->GetBool(Section, Key, bValue, GGameUserSettingsIni);
        return bValue;
    }

    void SaveBool(const TCHAR* Section, const TCHAR* Key, bool bValue)
    {
        if (!GConfig) return;
        GConfig->SetBool(Section, Key, bValue, GGameUserSettingsIni);
        GConfig->Flush(false, GGameUserSettingsIni);
    }

    float ReadLookScale()
    {
        float Scale = 1.f;
        if (GConfig) GConfig->GetFloat(Controls, TEXT("LookScale"), Scale, GGameUserSettingsIni);
        return FMath::Clamp(Scale, .5f, 2.f);
    }

    TSharedRef<SWidget> Label(const FText& Text, int32 Size = 14)
    {
        return SNew(STextBlock).Text(Text).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), Size))
            .ColorAndOpacity(FLinearColor(.957f, .945f, .91f));
    }

    TSharedRef<SWidget> Toggle(const FText& Text, TFunction<bool()> Read, TFunction<void(bool)> Write)
    {
        return SNew(SCheckBox)
            .IsChecked_Lambda([Read] { return Read() ? ECheckBoxState::Checked : ECheckBoxState::Unchecked; })
            .OnCheckStateChanged_Lambda([Write](ECheckBoxState State) { Write(State == ECheckBoxState::Checked); })
            [
                Label(Text)
            ];
    }
}

void AFrontRoomsCampaignMode::LoadPlayerPreferences()
{
    SetSoundCaptions(ReadBool(Assist, TEXT("Captions")));
    if (auto* Player = GetWorld()->GetFirstPlayerController())
        if (auto* Walker = Cast<AFrontRoomsProceduralPreviewCharacter>(Player->GetPawn()))
            Walker->ApplyControlPreferences(ReadLookScale(), ReadBool(Controls, TEXT("InvertLook")),
                ReadBool(Comfort, TEXT("TapToBreak")));
    if (auto* Runtime = GetRuntimeWorld())
        Runtime->GetPhone()->SetHoldToRaise(ReadBool(Assist, TEXT("HoldToRaise")));
    UpdateRelayReadout();
}

void AFrontRoomsCampaignMode::ToggleCampaignPause(APlayerController& Player)
{
    if (!bStarted || bCaught) return;
    if (bCampaignPaused)
    {
        bCampaignPaused = false;
        RemovePauseOverlay();
        Player.SetPause(false);
        UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), false);
        Player.SetIgnoreMoveInput(false);
        Player.SetIgnoreLookInput(false);
        Player.bShowMouseCursor = false;
        Player.SetInputMode(FInputModeGameOnly());
        return;
    }

    if (UGameplayStatics::IsGamePaused(this) || !Player.SetPause(true)) return;
    bCampaignPaused = true;
    UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), true);
    Player.SetIgnoreMoveInput(true);
    Player.SetIgnoreLookInput(true);
    Player.bShowMouseCursor = true;
    Player.SetInputMode(FInputModeGameAndUI().SetHideCursorDuringCapture(false));
    ShowPauseOverlay(Player, PauseTab);
}

void AFrontRoomsCampaignMode::RemovePauseOverlay()
{
    if (PauseOverlay && GEngine && GEngine->GameViewport)
        GEngine->GameViewport->RemoveViewportWidgetContent(PauseOverlay.ToSharedRef());
    PauseOverlay.Reset();
}

void AFrontRoomsCampaignMode::EndCampaignFromPause(APlayerController& Player)
{
    if (!bCampaignPaused) return;
    RemovePauseOverlay();
    bCampaignPaused = false;
    Player.SetPause(false);
    UFrontRoomsEnvironmentAudioSubsystem::SetPauseMenuMix(GetWorld(), false);
    Player.SetIgnoreMoveInput(false);
    Player.SetIgnoreLookInput(false);
    const FString Options = bHasFixedSeed ? FString::Printf(TEXT("Seed=%d"), PreviewSeed) : FString{};
    UGameplayStatics::OpenLevelBySoftObjectPtr(this,
        TSoftObjectPtr<UWorld>(FSoftObjectPath(TEXT("/Game/FrontRooms/UnityMapped/Level0_CampaignPreview.Level0_CampaignPreview"))),
        true, Options);
}

void AFrontRoomsCampaignMode::ShowPauseOverlay(APlayerController& Player, int32 Tab)
{
    if (!GEngine || !GEngine->GameViewport) return;
    RemovePauseOverlay();
    PauseTab = Tab;
    TWeakObjectPtr<APlayerController> PausedPlayer(&Player);
    TSharedRef<SVerticalBox> SettingsRows = SNew(SVerticalBox);
    const auto AddRow = [&SettingsRows](TSharedRef<SWidget> Widget)
    {
        SettingsRows->AddSlot().AutoHeight().Padding(0, 9)[Widget];
    };
    UGameUserSettings* Quality = UGameUserSettings::GetGameUserSettings();
    if (Tab == 0 && Quality)
    {
        AddRow(Label(NSLOCTEXT("FrontRooms", "GraphicsQuality", "QUALITY")));
        static const FText Names[] = {
            NSLOCTEXT("FrontRooms", "QualityLow", "LOW"), NSLOCTEXT("FrontRooms", "QualityMedium", "MEDIUM"),
            NSLOCTEXT("FrontRooms", "QualityHigh", "HIGH"), NSLOCTEXT("FrontRooms", "QualityUltra", "ULTRA")
        };
        TSharedRef<SHorizontalBox> Choices = SNew(SHorizontalBox);
        for (int32 Index = 0; Index < 4; ++Index)
        {
            Choices->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton)
                .Text(Names[Index])
                .IsEnabled_Lambda([Quality, Index] { return Quality->GetOverallScalabilityLevel() != Index; })
                .OnClicked_Lambda([Quality, Index]
                {
                    Quality->SetOverallScalabilityLevel(Index);
                    Quality->ApplyNonResolutionSettings();
                    Quality->SaveSettings();
                    return FReply::Handled();
                })
            ];
        }
        AddRow(Choices);
        AddRow(Label(NSLOCTEXT("FrontRooms", "MazeAirQuality", "VOLUMETRIC LIGHT")));
        const FText AirNames[] = {NSLOCTEXT("FrontRooms", "MazeAirLow", "LOW"),
            NSLOCTEXT("FrontRooms", "MazeAirHigh", "HIGH")};
        TSharedRef<SHorizontalBox> AirChoices = SNew(SHorizontalBox);
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(AirNames); ++Index)
        {
            const auto Mode = Index == 0 ? FrontRoomsProceduralAir::EQuality::Low : FrontRoomsProceduralAir::EQuality::High;
            AirChoices->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton)
                .Text(AirNames[Index])
                .IsEnabled_Lambda([Mode] { return FrontRoomsProceduralAir::GetQuality() != Mode; })
                .OnClicked_Lambda([Mode]
                {
                    FrontRoomsProceduralAir::SetQuality(Mode);
                    return FReply::Handled();
                })
            ];
        }
        AddRow(AirChoices);
        AddRow(Label(NSLOCTEXT("FrontRooms", "FrameRate", "FRAME RATE")));
        TSharedRef<SHorizontalBox> Rates = SNew(SHorizontalBox);
        for (const int32 Limit : {30, 60, 120, 0})
        {
            Rates->AddSlot().AutoWidth().Padding(0, 0, 8, 0)
            [
                SNew(SButton)
                .Text(Limit ? FText::AsNumber(Limit) : NSLOCTEXT("FrontRooms", "FrameRateUnlimited", "UNLIMITED"))
                .IsEnabled_Lambda([Quality, Limit] { return !FMath::IsNearlyEqual(Quality->GetFrameRateLimit(), float(Limit)); })
                .OnClicked_Lambda([Quality, Limit]
                {
                    Quality->SetFrameRateLimit(float(Limit));
                    Quality->ApplyNonResolutionSettings();
                    Quality->SaveSettings();
                    return FReply::Handled();
                })
            ];
        }
        AddRow(Rates);
    }
    else if (Tab == 1)
    {
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "ReduceFlashing", "REDUCE FLASHING"),
            FrontRoomsProceduralLighting::GetReduceFlashing, FrontRoomsProceduralLighting::SetReduceFlashing));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "TapToBreak", "TAP TO BREAK GLASS"),
            [] { return ReadBool(Comfort, TEXT("TapToBreak")); },
            [this](bool bOn) { SaveBool(Comfort, TEXT("TapToBreak"), bOn); LoadPlayerPreferences(); }));
    }
    else if (Tab == 2)
    {
        AddRow(Label(NSLOCTEXT("FrontRooms", "LookSpeed", "LOOK SPEED")));
        AddRow(SNew(SSlider).Value((ReadLookScale() - .5f) / 1.5f).StepSize(1.f / 15.f)
            .OnValueChanged_Lambda([this](float Value)
            {
                if (!GConfig) return;
                GConfig->SetFloat(Controls, TEXT("LookScale"), .5f + 1.5f * Value, GGameUserSettingsIni);
                GConfig->Flush(false, GGameUserSettingsIni);
                LoadPlayerPreferences();
            }));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "InvertLook", "INVERT LOOK"),
            [] { return ReadBool(Controls, TEXT("InvertLook")); },
            [this](bool bOn) { SaveBool(Controls, TEXT("InvertLook"), bOn); LoadPlayerPreferences(); }));
        AddRow(Label(NSLOCTEXT("FrontRooms", "KeyboardControls", "W A S D   MOVE     CTRL   RUN     SHIFT   SLOW     E   USE     TAB   PHONE"), 12));
    }
    else
    {
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "Captions", "CAPTIONS"),
            [this] { return bSoundCaptions; },
            [this](bool bOn) { SaveBool(Assist, TEXT("Captions"), bOn); SetSoundCaptions(bOn); }));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "RelayReadout", "RELAY READOUT"),
            [] { return ReadBool(Assist, TEXT("RelayReadout")); },
            [this](bool bOn) { SaveBool(Assist, TEXT("RelayReadout"), bOn); UpdateRelayReadout(); }));
        AddRow(Toggle(NSLOCTEXT("FrontRooms", "RaisePhone", "HOLD TO RAISE PHONE"),
            [] { return ReadBool(Assist, TEXT("HoldToRaise")); },
            [this](bool bOn) { SaveBool(Assist, TEXT("HoldToRaise"), bOn); LoadPlayerPreferences(); }));
    }

    static const FText Tabs[] = {
        NSLOCTEXT("FrontRooms", "GraphicsTab", "GRAPHICS"), NSLOCTEXT("FrontRooms", "ComfortTab", "COMFORT"),
        NSLOCTEXT("FrontRooms", "ControlsTab", "CONTROLS"), NSLOCTEXT("FrontRooms", "AssistTab", "ASSIST")
    };
    TSharedRef<SHorizontalBox> TabStrip = SNew(SHorizontalBox);
    for (int32 Index = 0; Index < 4; ++Index)
    {
        TabStrip->AddSlot().FillWidth(1.f).Padding(0, 0, 6, 0)
        [
            SNew(SButton).Text(Tabs[Index]).IsEnabled(Index != Tab)
            .OnClicked_Lambda([this, Index, PausedPlayer]
            {
                if (PausedPlayer.IsValid()) ShowPauseOverlay(*PausedPlayer, Index);
                return FReply::Handled();
            })
        ];
    }

    PauseOverlay = SNew(SOverlay)
        + SOverlay::Slot()
        [
            SNew(SBorder).BorderImage(FCoreStyle::Get().GetBrush(TEXT("WhiteBrush")))
            .BorderBackgroundColor(FLinearColor(.055f, .055f, .051f, .92f))
        ]
        + SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Center).Padding(24)
        [
            SNew(SBox).WidthOverride(600.f).MinDesiredHeight(290.f)
            [
                SNew(SVerticalBox)
                + SVerticalBox::Slot().AutoHeight().Padding(0, 0, 0, 24)[TabStrip]
                + SVerticalBox::Slot().FillHeight(1.f)[SettingsRows]
                + SVerticalBox::Slot().AutoHeight().HAlign(HAlign_Right)
                [
                    SNew(SHorizontalBox)
                    + SHorizontalBox::Slot().AutoWidth().Padding(0, 0, 10, 0)
                    [
                        SNew(SButton).Text(NSLOCTEXT("FrontRooms", "EndRun", "END RUN"))
                        .OnClicked_Lambda([this, PausedPlayer]
                        {
                            if (PausedPlayer.IsValid()) EndCampaignFromPause(*PausedPlayer);
                            return FReply::Handled();
                        })
                    ]
                    + SHorizontalBox::Slot().AutoWidth()
                    [
                        SNew(SButton).Text(NSLOCTEXT("FrontRooms", "Resume", "RESUME"))
                        .OnClicked_Lambda([this, PausedPlayer]
                        {
                            if (PausedPlayer.IsValid()) ToggleCampaignPause(*PausedPlayer);
                            return FReply::Handled();
                        })
                    ]
                ]
            ]
        ];
    GEngine->GameViewport->AddViewportWidgetContent(PauseOverlay.ToSharedRef(), 55);
}

void AFrontRoomsCampaignMode::UpdateRelayReadout()
{
    if (!GEngine || !GEngine->GameViewport) return;
    if (!ReadBool(Assist, TEXT("RelayReadout")))
    {
        if (RelayReadout) GEngine->GameViewport->RemoveViewportWidgetContent(RelayReadout.ToSharedRef());
        RelayReadout.Reset();
        return;
    }
    if (RelayReadout) return;

    RelayReadout = SNew(SOverlay)
        + SOverlay::Slot().HAlign(HAlign_Left).VAlign(VAlign_Top).Padding(24.f)
        [
            SNew(STextBlock).Font(FCoreStyle::GetDefaultFontStyle(TEXT("Bold"), 16))
            .Text_Lambda([this]
            {
                if (!GetRuntimeWorld() || bCaught || bCampaignPaused) return FText::GetEmpty();
                const auto* Relay = GetRuntimeWorld()->GetRelay();
                if (!Relay->IsReleased()) return FText::GetEmpty();
                const auto& Frame = Relay->ReadRigFrame();
                if (Frame.bLockedOn) return NSLOCTEXT("FrontRooms", "ReadoutLock", "RELAY  ·  LOCKED ON");
                if (Frame.WarnStage > 0)
                    return FText::Format(NSLOCTEXT("FrontRooms", "ReadoutWarn", "RELAY  ·  STAGE {0}"), Frame.WarnStage);
                return FText::GetEmpty();
            })
        ];
    GEngine->GameViewport->AddViewportWidgetContent(RelayReadout.ToSharedRef(), 1);
}
