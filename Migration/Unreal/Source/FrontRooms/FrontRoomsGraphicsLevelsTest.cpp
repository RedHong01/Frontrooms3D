#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsDisplayRules.h"
#include "FrontRoomsGraphicsLevels.h"

#include "Misc/AutomationTest.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGraphicsLevelsTest, "FrontRooms.Graphics.Levels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsGraphicsLevelsTest::RunTest(const FString&)
{
    namespace Levels = FrontRoomsGraphicsLevels;

    for (const bool bTraced : {true, false})
    {
        const TCHAR* Light = bTraced ? TEXT("traced") : TEXT("painted");
        for (int32 Level = Levels::Low; Level < Levels::Count; ++Level)
        {
            const auto Groups = Levels::Groups(Level, bTraced);
            TestTrue(FString::Printf(TEXT("Level %d, %s: fog, lamp cookies, the film look and full textures stay on"), Level, Light),
                Groups.ShadowQuality >= 2 && Groups.PostProcessQuality >= 2 && Groups.TextureQuality >= 2 && Groups.EffectsQuality >= 2);
            TestTrue(FString::Printf(TEXT("Level %d, %s: temporal anti-aliasing, which holds the ceiling's lines"), Level, Light),
                Levels::Rows(Level).AntiAliasing == 2 && Groups.AntiAliasingQuality >= 2);
            TestTrue(FString::Printf(TEXT("Level %d, %s: light bounces only where it is traced"), Level, Light),
                bTraced ? Groups.GlobalIlluminationQuality >= 2 : Groups.GlobalIlluminationQuality == 0);

            TMap<FString, TOptional<float>> Written;
            Levels::ApplyLight(bTraced, Levels::Rows(Level).Shadows,
                [&Written](const TCHAR* Key, TOptional<float> Value) { Written.Add(Key, Value); });
            const auto* Lamps = Written.Find(TEXT("r.MegaLights.Allowed"));
            TestTrue(FString::Printf(TEXT("Level %d, %s: the lamps go the same way as the bounce"), Level, Light),
                Lamps && Lamps->IsSet() && Lamps->GetValue() == (bTraced ? 1.f : 0.f));
        }
        for (int32 Level = Levels::Medium; Level < Levels::Count; ++Level)
        {
            const auto& Below = Levels::Rows(Level - 1);
            const auto& Rows = Levels::Rows(Level);
            const auto GroupsBelow = Levels::Groups(Level - 1, bTraced);
            const auto Groups = Levels::Groups(Level, bTraced);
            TestTrue(FString::Printf(TEXT("Level %d, %s: nothing is worse than one level down, and something is better"), Level, Light),
                Rows.Scale >= Below.Scale && Rows.AmbientOcclusion >= Below.AmbientOcclusion && Rows.Shadows >= Below.Shadows &&
                Rows.Bloom >= Below.Bloom && Rows.bDriftingAir >= Below.bDriftingAir &&
                Groups.GlobalIlluminationQuality >= GroupsBelow.GlobalIlluminationQuality &&
                Groups.ReflectionQuality >= GroupsBelow.ReflectionQuality && Groups.ShadowQuality >= GroupsBelow.ShadowQuality &&
                Groups.AntiAliasingQuality >= GroupsBelow.AntiAliasingQuality && Groups.ViewDistanceQuality >= GroupsBelow.ViewDistanceQuality &&
                (Rows.Scale > Below.Scale || Rows.Shadows > Below.Shadows));
        }
    }

    struct FShare
    {
        FIntPoint Window;
        int32 Percent[Levels::Count];
    };
    const FShare Shares[] = {{{1280, 720}, {70, 85, 100, 100}}, {{1920, 1080}, {70, 85, 100, 100}}, {{2560, 1440}, {70, 85, 100, 100}},
        {{3440, 1440}, {65, 75, 90, 100}}, {{3840, 2160}, {50, 60, 70, 100}}, {{5120, 2880}, {50, 50, 50, 100}}, {{0, 0}, {70, 85, 100, 100}}};
    for (const FShare& Share : Shares)
        for (int32 Level = Levels::Low; Level < Levels::Count; ++Level)
            TestEqual(FString::Printf(TEXT("Level %d in a window of %d x %d"), Level, Share.Window.X, Share.Window.Y),
                Levels::Scale(Level, double(Share.Window.X) * Share.Window.Y * 1e-6), Share.Percent[Level]);

    Levels::FComputer Computer;
    TestEqual(TEXT("A computer nobody has measured starts at the full look"), Levels::Recommend(Computer), Levels::Ultra);
    Computer.Megapixels = 1920. * 1080. * 1e-6;
    for (const bool bTraced : {true, false})
    {
        Computer.bTraced = bTraced;
        int32 Last = Levels::Low;
        for (const float Speed : {5.f, 50.f, 100.f, 200.f, 400.f, 800.f, 2000.f, 20000.f})
        {
            Computer.Speed = Speed;
            Computer.bHandheld = false;
            const int32 Level = Levels::Recommend(Computer);
            TestTrue(TEXT("A faster card never starts lower"), Level >= Last);
            Last = Level;

            auto Large = Computer;
            Large.Megapixels *= 4.;
            TestTrue(TEXT("The same card starts no higher on a 4K screen than on a 1080p one"), Levels::Recommend(Large) <= Level);
            Computer.bHandheld = true;
            TestTrue(TEXT("A handheld starts at MEDIUM or lower"), Levels::Recommend(Computer) <= FMath::Min(Level, Levels::Medium));
        }
        TestEqual(TEXT("The slowest card starts at LOW"), (Computer.Speed = 5.f, Computer.bHandheld = false, Levels::Recommend(Computer)), Levels::Low);
        TestEqual(TEXT("The fastest card starts at ULTRA"), (Computer.Speed = 20000.f, Levels::Recommend(Computer)), Levels::Ultra);
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDisplayRulesTest, "FrontRooms.Display.Rules",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDisplayRulesTest::RunTest(const FString&)
{
    using namespace FrontRoomsDisplayRules;

    // A 4K screen whose driver also lists other shapes, a 16:10 laptop panel, and an ultrawide.
    const FScreen Large{TEXT("DELL U2723QE"), TEXT("A"), {3840, 2160}, {3838, 2072},
        {{640, 480}, {1280, 720}, {1366, 768}, {1920, 1080}, {1920, 1200}, {2560, 1440}, {3840, 2160}, {5120, 2880}}};
    const FScreen Panel{TEXT(""), TEXT("B"), {2560, 1600}, {2558, 1512}, {{1280, 800}, {1920, 1080}, {1920, 1200}, {2560, 1600}}};
    const FScreen Wide{TEXT("LG ULTRAWIDE"), TEXT("C"), {3440, 1440}, {3438, 1352}, {{2560, 1080}, {3440, 1440}}};

    TestTrue(TEXT("Full screen offers the driver's sizes of the screen's own shape, up to the screen itself"),
        Sizes(Large, EMode::FullScreen) == TArray<FIntPoint>{{1280, 720}, {1366, 768}, {1920, 1080}, {2560, 1440}, {3840, 2160}});
    TestTrue(TEXT("A 16:10 screen offers 16:10"),
        Sizes(Panel, EMode::FullScreen) == TArray<FIntPoint>{{1280, 800}, {1920, 1200}, {2560, 1600}});
    for (const FScreen* Screen : {&Large, &Panel, &Wide})
    {
        const auto Windows = Sizes(*Screen, EMode::Windowed);
        bool bFits = Windows.Num() > 2, bAscends = true, bShaped = true;
        for (int32 Index = 0; Index < Windows.Num(); ++Index)
        {
            const FIntPoint Size = Windows[Index];
            bFits &= Size.X <= Screen->Room.X && Size.Y <= Screen->Room.Y && Size.Y >= 720 && Size.X % 2 == 0;
            bAscends &= Index == 0 || Size.Y > Windows[Index - 1].Y || (Size.Y == Windows[Index - 1].Y && Size.X > Windows[Index - 1].X);
            const double Shape = double(Screen->Native.X) / Screen->Native.Y;
            bShaped &= FMath::Abs(double(Size.X) / Size.Y - Shape) <= Shape * .01;
        }
        TestTrue(FString::Printf(TEXT("%s: windows leave room for the frame and the taskbar"), *Screen->Id), bFits);
        TestTrue(FString::Printf(TEXT("%s: windows go up in size and keep the screen's shape"), *Screen->Id), bAscends && bShaped);
    }
    const FScreen Small{TEXT("SMALL"), TEXT("D"), {1024, 600}, {1022, 520}, {{800, 600}, {1024, 600}}};
    TestTrue(TEXT("A screen under 720 high still offers itself"), Sizes(Small, EMode::FullScreen) == TArray<FIntPoint>{{1024, 600}});

    TestEqual(TEXT("The nearest size counts height first"), Nearest(TArray<FIntPoint>{{1280, 720}, {1920, 1080}, {2560, 1440}}, {3440, 1100}), 1);
    TestEqual(TEXT("Of two as near, the smaller"), Nearest(TArray<FIntPoint>{{1600, 900}, {2240, 1260}}, {1920, 1080}), 0);

    const TArray<FScreen> Screens{Large, Panel, Wide};
    const FSetup Shown{0, EMode::FullScreen, {3840, 2160}};
    auto Draft = Move(Screens, Shown, 0, EMode::Windowed, Shown, {1920, 1080});
    TestTrue(TEXT("A window comes back at its last size"), Draft == FSetup{0, EMode::Windowed, {1920, 1080}});
    TestTrue(TEXT("Back to what is on the screen changes nothing"), Move(Screens, Draft, 0, EMode::FullScreen, Shown, {1920, 1080}) == Shown);
    const FSetup Window{0, EMode::Windowed, {1920, 1080}};
    TestTrue(TEXT("Full screen takes the screen's own size"),
        Move(Screens, Window, 0, EMode::FullScreen, Window, {1920, 1080}) == FSetup{0, EMode::FullScreen, {3840, 2160}});
    TestTrue(TEXT("The largest stays the largest on another screen"),
        Move(Screens, Shown, 2, EMode::FullScreen, Shown, {1920, 1080}) == FSetup{2, EMode::FullScreen, {3440, 1440}});
    TestTrue(TEXT("Any other size takes the nearest there"),
        Move(Screens, {0, EMode::FullScreen, {1920, 1080}}, 1, EMode::FullScreen, Shown, {1920, 1080}) == FSetup{1, EMode::FullScreen, {1920, 1200}});
    TestTrue(TEXT("A screen that is not there changes nothing"), Move(Screens, Shown, 7, EMode::Windowed, Shown, {1920, 1080}) == Shown);

    TestEqual(TEXT("A screen's name is cut at a word"), ScreenWord(0, TEXT("Dell U2723QE")), FString(TEXT("1 \u00b7 DELL")));
    TestEqual(TEXT("A name one letter too long loses its last word"), ScreenWord(1, TEXT("LG HDR 4K")), FString(TEXT("2 \u00b7 LG HDR")));
    TestEqual(TEXT("A short name stays whole"), ScreenWord(1, TEXT("Odyssey")), FString(TEXT("2 \u00b7 ODYSSEY")));
    TestEqual(TEXT("A screen without a name is its number"), ScreenWord(1, TEXT("  ")), FString(TEXT("2")));
    TestEqual(TEXT("A name the face cannot set is its number"), ScreenWord(0, TEXT("\u5185\u5efa\u663e\u793a\u5668")), FString(TEXT("1")));
    TestEqual(TEXT("A size"), SizeWord({1920, 1080}), FString(TEXT("1920\u00d71080")));

    struct FCase
    {
        bool bVSync;
        int32 Rate;
        int32 Refresh;
        int32 Interval;
        int32 Limit;
        int32 Target;
    };
    const FCase Cases[] =
    {
        {true, FollowDisplay, 144, 1, 0, 144}, {true, NoCap, 144, 1, 0, 144}, {true, 60, 60, 1, 0, 60}, {true, 30, 60, 2, 0, 30},
        {true, 60, 144, 2, 0, 72}, {true, 30, 120, 4, 0, 30}, {true, 30, 240, 1, 30, 30}, {true, 120, 60, 1, 0, 60},
        {false, FollowDisplay, 144, 1, 144, 144}, {false, 30, 240, 1, 30, 30}, {false, 120, 60, 1, 120, 120},
        {false, NoCap, 144, 1, 0, 144}, {false, NoCap, 50, 1, 0, 60},
    };
    for (const FCase& Case : Cases)
    {
        const auto Pacing = Pace(Case.bVSync, Case.Rate, Case.Refresh);
        TestTrue(FString::Printf(TEXT("VSYNC %d, FRAME RATE %d on a %d Hz screen"), Case.bVSync, Case.Rate, Case.Refresh),
            Pacing.Interval == Case.Interval && Pacing.Limit == Case.Limit && Pacing.Target == Case.Target);
    }
    return true;
}

#endif
