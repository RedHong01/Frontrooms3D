#if WITH_DEV_AUTOMATION_TESTS && PLATFORM_WINDOWS

#include "FrontRoomsDisplaySettings.h"
#include "FrontRoomsFmodRuntime.h"
#include "FrontRoomsGraphicsLevels.h"
#include "FrontRoomsHdrSettings.h"
#include "FrontRoomsLookPreferences.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsSettingsTestDriver.h"

#include "GameFramework/GameUserSettings.h"
#include "HAL/IConsoleManager.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "RHIGlobals.h"

/**
 * Two starts of the game that share a user folder. The first turns every row of the desktop page away from what it was, with the
 * keys a player uses, and notes what the game does then. The second looks whether the game does the same from its first room on.
 */
namespace FrontRoomsSettingsRestartTest
{
    using namespace FrontRoomsSettingsTest;
    using FState = TMap<FString, FString>;

    FString NotePath() { return FPaths::ProjectSavedDir() / TEXT("SettingsRestart.txt"); }

    /** What the rows act on, in the systems themselves. */
    FState Read(const FGame& Game)
    {
        FState State;
        for (const TCHAR* Name : {TEXT("r.ScreenPercentage"), TEXT("r.SecondaryScreenPercentage.GameViewport"), TEXT("r.AntiAliasingMethod"),
            TEXT("r.TemporalAA.Upsampling"), TEXT("r.Upscale.Quality"), TEXT("r.VSync"), TEXT("t.MaxFPS"), TEXT("r.MegaLights.Allowed"),
            TEXT("r.MegaLights.NumSamplesPerPixel"), TEXT("r.MegaLights.DownsampleMode"), TEXT("r.Shadow.MaxResolution"),
            TEXT("r.Lumen.DiffuseIndirect.Allow"), TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.DownsampleFactor"), TEXT("r.BloomQuality"),
            TEXT("r.SceneColorFormat"), TEXT("sg.ViewDistanceQuality"), TEXT("sg.AntiAliasingQuality"), TEXT("sg.ShadowQuality"),
            TEXT("sg.GlobalIlluminationQuality"), TEXT("sg.ReflectionQuality"), TEXT("sg.PostProcessQuality"), TEXT("sg.TextureQuality"),
            TEXT("sg.EffectsQuality")})
            State.Add(Name, IConsoleManager::Get().FindConsoleVariable(Name)->GetString());
        State.Add(TEXT("Air"), FString::FromInt(int32(FrontRoomsProceduralAir::GetQuality())));
        // AUTO and FIXED at 100 % draw the same picture.
        bool bFixed = false;
        GConfig->GetBool(TEXT("FrontRooms.Graphics"), TEXT("FixedResolution"), bFixed, GGameUserSettingsIni);
        State.Add(TEXT("FixedResolution"), LexToString(bFixed));

        using FrontRoomsLookPreferences::EChoice;
        for (int32 Choice = 0; Choice <= int32(EChoice::PadRumbleStrength); ++Choice)
            State.Add(FString::Printf(TEXT("Look.%d"), Choice), FString::FromInt(FrontRoomsLookPreferences::Get(EChoice(Choice))));
        const auto Sound = FrontRoomsFmodRuntime::ReadEngineForTest();
        for (int32 Volume = 0; Volume < 3; ++Volume)
            State.Add(FString::Printf(TEXT("Volume.%d"), Volume), FString::Printf(TEXT("%.3f"), Sound.Volumes[Volume]));

        // Without a screen in HDR the game keeps sending SDR. What it holds ready for one is what counts.
        State.Add(TEXT("Hdr.On"), LexToString(GEngine->GetGameUserSettings()->IsHDREnabled()));
        State.Add(TEXT("Hdr.Peak"), FString::FromInt(FrontRoomsHdrSettings::Peak()));
        State.Add(TEXT("Hdr.PaperWhite"), FString::FromInt(FrontRoomsHdrSettings::PaperWhite()));
        State.Add(TEXT("Window"), Game.Viewport->Viewport->GetSizeXY().ToString());
        return State;
    }

    struct FTurn
    {
        int32 Tab;
        const TCHAR* Tag;
    };

    class FWrite final : public FCampaignStages
    {
    public:
        explicit FWrite(FAutomationTestBase& InTest) : FCampaignStages(InTest), bSupported(GRHISupportsHDROutput)
        {
            // Two of the HDR rows are there only on a screen in HDR.
            GRHISupportsHDROutput = true;
            FrontRoomsHdrSettings::SetScreenForTest(true);
        }
        ~FWrite() override
        {
            FrontRoomsHdrSettings::SetScreenForTest({});
            GRHISupportsHDROutput = bSupported;
        }

    private:
        bool Run(const FGame& Game) override
        {
            static const FTurn Turns[] = {
                {0, TEXT("FrontRooms.Graphics.Quality.0")}, {0, TEXT("FrontRooms.Graphics.Resolution.Auto")},
                {0, TEXT("FrontRooms.Graphics.Resolution.Scale")}, {0, TEXT("FrontRooms.Graphics.Upscale.0")},
                {0, TEXT("FrontRooms.Graphics.VSync")}, {0, TEXT("FrontRooms.Graphics.Rate.30")}, {0, TEXT("FrontRooms.Graphics.AA.0")},
                {0, TEXT("FrontRooms.Graphics.AO.0")}, {0, TEXT("FrontRooms.Graphics.Shadows.0")}, {0, TEXT("FrontRooms.Graphics.RayTracing")},
                {0, TEXT("FrontRooms.Graphics.Air.0")}, {0, TEXT("FrontRooms.Graphics.Bloom.0")},
                {0, TEXT("FrontRooms.Graphics.SceneHDRPrototype")}, {0, TEXT("FrontRooms.Display.HDR")},
                {0, TEXT("FrontRooms.Display.Peak.0")}, {0, TEXT("FrontRooms.Display.PaperWhite")},
                {1, TEXT("FrontRooms.Pause.Volume.Master")}, {1, TEXT("FrontRooms.Pause.Volume.Effects")},
                {1, TEXT("FrontRooms.Pause.Volume.Ambience")}, {2, TEXT("FrontRooms.Pause.MouseSensitivity")},
                {2, TEXT("FrontRooms.Pause.InvertMouse")}, {2, TEXT("FrontRooms.Pause.PadLookSpeed")}, {2, TEXT("FrontRooms.Pause.InvertPad")},
                {2, TEXT("FrontRooms.Pause.PadResponse")}, {2, TEXT("FrontRooms.Pause.PadDeadZone")}, {2, TEXT("FrontRooms.Pause.VerticalLook")},
                {2, TEXT("FrontRooms.Pause.PadRumbleStrength")}, {2, TEXT("FrontRooms.Pause.PadRumble")}};

            constexpr int32 ResolutionTurn = 1;
            // Painted light has no such occlusion, and a card that does not trace cannot switch that on.
            const auto IsForTracing = [](FStringView Tag) { return Tag == TEXTVIEW("FrontRooms.Graphics.AO.0") || Tag == TEXTVIEW("FrontRooms.Graphics.RayTracing"); };

            if (!Settled(8)) return false;
            Wait();
            if (Stage < UE_ARRAY_COUNT(Turns))
            {
                const FTurn& Turn = Turns[Stage];
                if (!FrontRoomsGraphicsLevels::CanTrace() && IsForTracing(Turn.Tag))
                {
                    Next();
                    return false;
                }
                if (!OnTab(Game, Turn.Tab)) return false;
                if (Tries == 0) Before = Read(Game);
                else if (const FState Now = Read(Game); !Now.OrderIndependentCompareEqual(Before))
                {
                    Tries = 0;
                    // AUTO takes RENDER SCALE and UPSCALING off the page, so this row is turned once more then.
                    if (Stage != ResolutionTurn || Now[TEXT("FixedResolution")] == LexToString(true)) Next();
                    return false;
                }
                else if (Tries == 2)
                {
                    Test.AddError(FString::Printf(TEXT("%s changes nothing"), Turn.Tag));
                    Tries = 0;
                    Next();
                    return false;
                }
                const auto Row = Game.Row(Turn.Tag);
                if (!Test.TestTrue(FString::Printf(TEXT("%s is on its page"), Turn.Tag), Row.IsValid())) return true;
                FSlateApplication::Get().SetKeyboardFocus(Row, EFocusCause::Navigation);
                // At one end of a row only the other key has something left to do.
                PressInSheet(Tries++ == 0 ? EKeys::Left : EKeys::Right);
                return false;
            }

            using namespace FrontRoomsDisplaySettings;
            const auto Press = [&Game](const TCHAR* Tag, FKey Key)
            {
                FSlateApplication::Get().SetKeyboardFocus(Game.Row(Tag), EFocusCause::Navigation);
                PressInSheet(Key);
            };
            switch (Stage - UE_ARRAY_COUNT(Turns))
            {
                case 0:
                    if (!OnTab(Game, 0)) return false;
                    Before = Read(Game);
                    Press(TEXT("FrontRooms.Display.FullScreen"), EKeys::Right);
                    // Some steps down: a window as large as a 5K screen takes the memory of two.
                    for (int32 Step = 0; Step < 3; ++Step) Press(TEXT("FrontRooms.Display.Size"), EKeys::Left);
                    AcceptOn(Game.Row(TEXT("FrontRooms.Display.Apply")));
                    Next();
                    return false;
                case 1:
                    if (!IsAsking()) return false;
                    if (Asked == 0.) Asked = FPlatformTime::Seconds();
                    if (FPlatformTime::Seconds() < Asked + 1.) return false;
                    PressInSheet(EKeys::Enter);
                    Next();
                    return false;
                default:
                {
                    const FState Now = Read(Game);
                    Test.TestFalse(TEXT("The display was kept"), IsAsking());
                    Test.TestTrue(TEXT("The picture has another size"), Now[TEXT("Window")] != Before[TEXT("Window")]);
                    TArray<FString> Lines;
                    for (const auto& [Name, Value] : Now) Lines.Add(Name + TEXT("=") + Value);
                    Test.AddInfo(FString::Join(Lines, TEXT(", ")));
                    Test.TestTrue(TEXT("The note for the next start is written"), FFileHelper::SaveStringArrayToFile(Lines, *NotePath()));
                    return true;
                }
            }
        }

        static bool OnTab(const FGame& Game, int32 Tab)
        {
            if (!Game.Mode->IsCampaignPaused())
            {
                if (Game.IsWalking()) Game.Press(EKeys::Escape);
                return false;
            }
            if (Game.Mode->GetPauseTabForTest() == Tab) return true;
            Game.Mode->StepSettingsTab(*Game.Player, 1);
            return false;
        }

        const bool bSupported;
        FState Before;
        int32 Tries = 0;
        double Asked = 0.;
    };

    class FCheck final : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;

    private:
        bool Run(const FGame& Game) override
        {
            TArray<FString> Lines;
            if (!Test.TestTrue(TEXT("The start before this one left its note"), FFileHelper::LoadFileToStringArray(Lines, *NotePath()))) return true;
            const FState Now = Read(Game);
            for (const FString& Line : Lines)
            {
                FString Name, Value;
                if (!Line.Split(TEXT("="), &Name, &Value)) continue;
                Test.TestEqual(Name, Now.FindRef(Name), Value);
            }
            Test.TestEqual(TEXT("Everything noted was looked at"), Lines.Num(), Now.Num());
            return true;
        }
    };
}

IMPLEMENT_COMPLEX_AUTOMATION_TEST(FFrontRoomsSettingsRestartTest, "FrontRooms.Settings.Restart",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

void FFrontRoomsSettingsRestartTest::GetTests(TArray<FString>& OutBeautifiedNames, TArray<FString>& OutTestCommands) const
{
    // Two processes, one after the other, with one -UserDir. The first leaves its changes behind, so a run of every test has neither.
    if (!FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsRestart"))) return;
    for (const TCHAR* Part : {TEXT("Write"), TEXT("Check")})
    {
        OutBeautifiedNames.Add(Part);
        OutTestCommands.Add(Part);
    }
}

bool FFrontRoomsSettingsRestartTest::RunTest(const FString& Part)
{
    using namespace FrontRoomsSettingsRestartTest;
    if (Part == TEXT("Write")) FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FWrite>(*this));
    else FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FCheck>(*this));
    return true;
}

#endif
