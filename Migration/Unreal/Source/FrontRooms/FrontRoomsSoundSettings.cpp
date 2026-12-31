#include "FrontRoomsSoundSettings.h"

#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsCampaign.h"
#include "Containers/Ticker.h"
#include "Engine/World.h"
#include "Misc/ConfigCacheIni.h"

namespace FrontRoomsSoundSettings
{
    namespace
    {
        constexpr const TCHAR* Section = TEXT("FrontRooms.Sound");
        constexpr const TCHAR* RoomToneBus = TEXT("bus:/AMB");
        constexpr int32 Step = 10;
        constexpr int32 Full = 100;

        struct FVolume
        {
            EVolume Which;
            const TCHAR* Key;
            const TCHAR* Word;
            const TCHAR* Sentence;
        };
        // The banks have a music group as well, but the game plays nothing in it yet, so it has no row: one line here adds it.
        const FVolume Volumes[] = {
            {EVolume::Master, TEXT("Master"), TEXT("MASTER VOLUME"),
                TEXT("How loud everything is. 100% is the level the sounds were mixed at.")},
            {EVolume::Effects, TEXT("Effects"), TEXT("EFFECTS"),
                TEXT("Doors, glass, footsteps, the phone and the screens, and its steps too: turned down, you hear it later.")},
            {EVolume::Ambience, TEXT("Ambience"), TEXT("AMBIENCE"), TEXT("The hum of the lamps and the air in the rooms.")}
        };

        const FVolume& Find(EVolume Which)
        {
            for (const FVolume& Volume : Volumes)
                if (Volume.Which == Which) return Volume;
            return Volumes[0];
        }

        void Apply(EVolume Which)
        {
            FrontRoomsFmodRuntime::SetVolume(Which, FMath::Square(Percent(Which) * .01f));
        }

        /** The pause menu holds the world's sounds. A padlock, or two seconds of the room, lets the player judge a change. */
        void PlaySample(UWorld& World, EVolume Which)
        {
            if (Which != EVolume::Ambience)
            {
                static double Last = 0.;
                if (const double Now = FPlatformTime::Seconds(); Now - Last > .25)
                {
                    Last = Now;
                    FrontRoomsAudioBridge::EmitEvent(&World, TEXT("event:/UI/HudLockTug"));
                }
            }
            if (Which == EVolume::Effects) return;

            static FTSTicker::FDelegateHandle Hold;
            if (Hold.IsValid()) FTSTicker::RemoveTicker(Hold);
            const auto* Mode = World.GetAuthGameMode<AFrontRoomsCampaignMode>();
            if (!Mode || !Mode->IsCampaignPaused()) return;
            if (!FrontRoomsAudioBridge::SetBusPaused(&World, RoomToneBus, false)) return;
            Hold = FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateWeakLambda(&World, [&World](float)
            {
                const auto* Paused = World.GetAuthGameMode<AFrontRoomsCampaignMode>();
                if (Paused && Paused->IsCampaignPaused()) FrontRoomsAudioBridge::SetBusPaused(&World, RoomToneBus, true);
                Hold.Reset();
                return false;
            }), 2.f);
        }
    }

    int32 Percent(EVolume Which)
    {
        int32 Value = Full;
        if (GConfig) GConfig->GetInt(Section, Find(Which).Key, Value, GGameUserSettingsIni);
        return FMath::Clamp(FMath::RoundToInt(float(Value) / Step) * Step, 0, Full);
    }

    void Save(EVolume Which, int32 Percent)
    {
        if (GConfig)
        {
            GConfig->SetInt(Section, Find(Which).Key, FMath::Clamp(Percent, 0, Full), GGameUserSettingsIni);
            GConfig->Flush(false, GGameUserSettingsIni);
        }
        Apply(Which);
    }

    void Load()
    {
        for (const FVolume& Volume : Volumes) Apply(Volume.Which);
    }

    void Append(UWorld& World, TSharedRef<FrontRoomsDesktopSettingsRows::FFocus> Focus, TArray<TSharedRef<SWidget>>& Rows)
    {
        using namespace FrontRoomsDesktopSettingsRows;
        const auto Word = [](const TCHAR* Text) { return FText::FromString(Text); };
        Rows.Add(FrontRoomsDesktopSettingsRows::Section(Word(TEXT("SOUND"))));
        for (const FVolume& Volume : Volumes)
        {
            TArray<FChoice> Choices;
            TArray<float> Positions;
            for (int32 Value = 0; Value <= Full; Value += Step)
            {
                Choices.Add({Value ? FText::FromString(FString::Printf(TEXT("%d%%"), Value)) : Word(TEXT("OFF")), FText(), NAME_None,
                    TAttribute<bool>::CreateLambda([Which = Volume.Which, Value] { return Percent(Which) == Value; }),
                    FOnClicked::CreateLambda([Which = Volume.Which, Value, In = TWeakObjectPtr<UWorld>(&World)]
                    {
                        Save(Which, Value);
                        if (UWorld* Here = In.Get()) PlaySample(*Here, Which);
                        return FReply::Handled();
                    })});
                Positions.Add(float(Value) / Full);
            }
            Rows.Add(SliderRow(Focus, Word(Volume.Word), Word(Volume.Sentence), FName(FString(TEXT("FrontRooms.Pause.Volume.")) + Volume.Key),
                MoveTemp(Choices), MoveTemp(Positions), Full / Step));
        }
    }
}
