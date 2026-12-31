#include "FrontRoomsGraphicsLevels.h"
#include "FrontRoomsDisplaySettings.h"

#include "DynamicRHI.h"
#include "HAL/IConsoleManager.h"
#include "HAL/PlatformMisc.h"
#include "Misc/App.h"
#include "Misc/ConfigCacheIni.h"
#include "RenderUtils.h"
#include "RHIGlobals.h"

namespace FrontRoomsGraphicsLevels
{
    namespace
    {
        constexpr TCHAR Section[] = TEXT("FrontRooms.Graphics");
        constexpr TCHAR CardKey[] = TEXT("MeasuredCard");
        constexpr TCHAR SpeedKey[] = TEXT("MeasuredSpeed");

        TAutoConsoleVariable<int32> CVarChooseFirstLevel(TEXT("FrontRooms.Graphics.ChooseFirstLevel"), -1,
            TEXT("Whether a first start measures the graphics card and picks its level.\n")
            TEXT("-1: yes, but not in unattended runs. 0: never, ULTRA. 1: always."));

        /** What the page never shows: the parts of a level that no single row stands for. */
        struct FEngine
        {
            int32 ViewDistance;
            int32 AntiAliasing;
            int32 Shadow;
            int32 PostProcess;
            int32 Texture;
            int32 Effects;
            /** The bounce of traced light, and what mirrors it. A painted room has neither. */
            int32 Bounce;
            int32 Reflection;
        };

        struct FLevel
        {
            FRows Rows;
            FEngine Engine;
            /** Million pixels drawn at most, before the upscaler. */
            double Most;
        };

        // Fog and lamp cookies need shadow group 2, thin ceiling lines the flicker filter of anti-aliasing group 2, and the lens
        // and film look post group 2, so nothing goes lower. Bounce 1 draws dark triangles along the walls; 4 costs two thirds
        // more than 3 and looks the same. The lowest SHADOWS leaves grain on the furniture and saves a fiftieth of LOW's frame:
        // it is there for a player who wants it, but no level takes it.
        constexpr FLevel Table[Count] =
        {
            {{70, 2, 0, 1, 0, false}, {2, 2, 2, 2, 2, 2, 2, 1}, 2.1},
            {{85, 2, 0, 1, 1, true}, {2, 2, 2, 2, 2, 2, 2, 2}, 3.},
            {{100, 2, 1, 1, 1, true}, {3, 2, 3, 3, 3, 3, 3, 3}, 4.1},
            {{100, 2, 1, 2, 1, true}, {3, 3, 3, 3, 3, 3, 3, 4}, 1000.},
        };

        /** Milliseconds on the graphics card: a fixed part, one for every million pixels drawn and one for every million shown. */
        struct FCost
        {
            double Fixed;
            double PerDrawn;
            double PerShown;
        };

        // Measured on one card, an RTX 5090 Laptop, whose benchmark says ReferenceSpeed. Other cards are scaled from it.
        constexpr double ReferenceSpeed = 1000.;
        constexpr FCost TracedCost[Count] = {{2., 1.4, .3}, {2., 1.8, .3}, {2.2, 2.3, .3}, {2.4, 3.5, .4}};
        constexpr FCost PaintedCost[Count] = {{2.2, 2., .3}, {2.5, 2.9, .3}, {2.7, 3.1, .3}, {2.8, 3.4, .4}};

        float Speed = 0.f;
        bool bNewCard = false;

        bool MayChoose()
        {
            const int32 Choice = CVarChooseFirstLevel.GetValueOnGameThread();
            return Choice > 0 || (Choice < 0 && !FApp::IsUnattended() && !GIsEditor && !IsRunningCommandlet());
        }
    }

    const FRows& Rows(int32 Level) { return Table[FMath::Clamp(Level, Low, Ultra)].Rows; }

    int32 Scale(int32 Level, double Megapixels)
    {
        const FLevel& Row = Table[FMath::Clamp(Level, Low, Ultra)];
        if (Megapixels * FMath::Square(Row.Rows.Scale * .01) <= Row.Most) return Row.Rows.Scale;
        // RENDER SCALE goes from 50 in steps of 5.
        return FMath::Max(50, 5 * FMath::FloorToInt32(20. * FMath::Sqrt(Row.Most / Megapixels)));
    }

    Scalability::FQualityLevels Groups(int32 Level, bool bTraced)
    {
        const FEngine& Engine = Table[FMath::Clamp(Level, Low, Ultra)].Engine;
        Scalability::FQualityLevels Levels;
        // The game has no hair, foliage or landscape: their groups stay where the engine puts them.
        Levels.SetFromSingleQualityLevel(Ultra);
        Levels.ViewDistanceQuality = Engine.ViewDistance;
        Levels.AntiAliasingQuality = Engine.AntiAliasing;
        Levels.ShadowQuality = Engine.Shadow;
        Levels.PostProcessQuality = Engine.PostProcess;
        Levels.TextureQuality = Engine.Texture;
        Levels.EffectsQuality = Engine.Effects;
        // Without traced light Lumen does not see the rooms. It would only cost a quarter of the frame.
        Levels.GlobalIlluminationQuality = bTraced ? Engine.Bounce : 0;
        Levels.ReflectionQuality = bTraced ? Engine.Reflection : 1;
        return Levels;
    }

    bool CanTrace()
    {
        static const auto* Lamps = IConsoleManager::Get().FindConsoleVariable(TEXT("r.MegaLights.EnableForProject"));
        return IsRayTracingEnabled() && Lamps && Lamps->GetInt() != 0;
    }

    void ApplyLight(bool bTraced, int32 Shadows, FWrite Write)
    {
        // Without tracing the engine would sample the lamps through distance fields, which the room shells do not have.
        Write(TEXT("r.MegaLights.Allowed"), bTraced ? 1.f : 0.f);

        // Traced lamps throw rays: so many a pixel, for every pixel (0), every second one (1) or every fourth (2). Painted lamps
        // draw shadow maps of this many pixels a side.
        struct FDensity
        {
            float Samples;
            float Downsample;
            float MapSize;
        };
        constexpr FDensity Densities[] = {{2.f, 2.f, 512.f}, {4.f, 2.f, 1024.f}, {4.f, 1.f, 2048.f}};
        const FDensity* Density = Shadows >= 0 && Shadows < UE_ARRAY_COUNT(Densities) ? &Densities[Shadows] : nullptr;
        Write(TEXT("r.MegaLights.NumSamplesPerPixel"), Density ? Density->Samples : TOptional<float>());
        Write(TEXT("r.MegaLights.DownsampleMode"), Density ? Density->Downsample : TOptional<float>());
        Write(TEXT("r.Shadow.MaxResolution"), Density ? Density->MapSize : TOptional<float>());
    }

    double ExpectedCost(const FComputer& Computer, int32 Level)
    {
        if (Computer.Speed <= 0.f) return 0.;
        const FCost& Cost = (Computer.bTraced ? TracedCost : PaintedCost)[FMath::Clamp(Level, Low, Ultra)];
        // The benchmark mostly fills pixels, and these rooms ask for more. An estimate from data sheets and reviews, since no other
        // card was here: one with a third of the number takes four times as long, almost five where it traces. A faster one gains
        // only part of its lead.
        const double Behind = ReferenceSpeed / Computer.Speed;
        const double Power = Behind < 1. ? .5 : Computer.bTraced ? 1.4 : 1.25;
        const double Drawn = Computer.Megapixels * FMath::Square(Scale(Level, Computer.Megapixels) * .01);
        return (Cost.Fixed + Cost.PerDrawn * Drawn + Cost.PerShown * Computer.Megapixels) * FMath::Pow(Behind, Power);
    }

    int32 Recommend(const FComputer& Computer)
    {
        if (Computer.Speed <= 0.f) return Ultra;
        // A tenth is left for rooms with more in them than the measured ones.
        constexpr double Budget = 1000. / 60. * .9;
        int32 Level = Computer.bHandheld ? Medium : Ultra;
        while (Level > Low && ExpectedCost(Computer, Level) > Budget) --Level;
        return Level;
    }

    void Measure()
    {
        bNewCard = false;
        if (!GConfig || !MayChoose() || !GDynamicRHI) return;
        FString Card;
        GConfig->GetString(Section, CardKey, Card, GGameUserSettingsIni);
        GConfig->GetFloat(Section, SpeedKey, Speed, GGameUserSettingsIni);
        if (Speed > 0.f && Card == GRHIAdapterName) return;

        bNewCard = true;
        Speed = Scalability::BenchmarkQualityLevels(10, 1.f, 1.f).GPUBenchmarkResults;
        GConfig->SetString(Section, CardKey, *GRHIAdapterName, GGameUserSettingsIni);
        GConfig->SetFloat(Section, SpeedKey, Speed, GGameUserSettingsIni);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms measured the graphics card at %.0f and starts at level %d."), Speed, Default());
    }

    bool IsMeasured() { return Speed > 0.f; }

    bool IsNewCard() { return bNewCard; }

    int32 Default()
    {
        // The player's whole desktop, whatever size the window or a switched screen has now: the default belongs to the computer.
        const FIntPoint Screen = FrontRoomsDisplaySettings::DesktopSize();
        FComputer Computer;
        Computer.Speed = Speed;
        Computer.Megapixels = double(Screen.X) * Screen.Y * 1e-6;
        Computer.bTraced = TracesByDefault();
        Computer.bHandheld = FPlatformMisc::IsDeviceGamingHandheld();
        return Recommend(Computer);
    }

    bool TracesByDefault() { return CanTrace() && !FPlatformMisc::IsDeviceGamingHandheld(); }
}
