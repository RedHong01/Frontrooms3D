#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsSettingsTestDriver.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsTracedLight.h"

#include "Components/RectLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "HAL/IConsoleManager.h"
#include "Scalability.h"

/** The run stands still behind the open settings sheet, which shows it beside its rows. So its light has to follow them at once. */
namespace FrontRoomsLightRowsTest
{
    using namespace FrontRoomsSettingsTest;
    using FrontRoomsProceduralAir::EQuality;

    class FLightRows final : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;
        ~FLightRows() override
        {
            if (GEngine) GEngine->Exec(nullptr, TEXT("FrontRooms.Graphics.Level 3 1"));
        }

    private:
        struct FLamps
        {
            int32 Traced = 0;
            int32 Painted = 0;
        };

        /** The ceiling lamps that burn, in each of the two ways of lighting. */
        static FLamps Burning(const FGame& Game)
        {
            FLamps Lamps;
            TInlineComponentArray<ULocalLightComponent*> Lights(Game.Mode->GetRuntimeWorld());
            for (const auto* Light : Lights)
            {
                if (!Light->IsRegistered() || Light->Intensity <= 0.f || Light->GetForwardVector().Z > -.99) continue;
                Lamps.Traced += Light->IsA<URectLightComponent>() && Light->IESTexture;
                Lamps.Painted += Light->IsA<USpotLightComponent>();
            }
            return Lamps;
        }

        /** What a level gives this console variable, and how often it must be in there while a lamp is two lights. */
        static float WantedLights()
        {
            float Lights = 0.f;
            GConfig->GetFloat(*FString::Printf(TEXT("GlobalIlluminationQuality@%d"), Scalability::GetQualityLevels().GlobalIlluminationQuality),
                LightLimit, Lights, GScalabilityIni);
            return FrontRoomsSquareLamps::Enabled() ? 2.f * Lights : Lights;
        }

        static void Turn(const FGame& Game, const TCHAR* Tag, FKey Key)
        {
            FSlateApplication::Get().SetKeyboardFocus(Game.Row(Tag), EFocusCause::Navigation);
            PressInSheet(Key);
        }

        bool Run(const FGame& Game) override
        {
            if (!Settled(bAmongLamps ? 20 : 0)) return false;
            if (!bAmongLamps)
            {
                bAmongLamps = StandAmongLamps(Game);
                Wait(90);
                return false;
            }
            Wait();
            if (!Game.Mode->IsCampaignPaused())
            {
                if (Game.IsWalking()) Game.Press(EKeys::Escape);
                return false;
            }
            if (Game.Mode->GetPauseTabForTest() != 0)
            {
                Game.Mode->StepSettingsTab(*Game.Player, 1);
                return false;
            }

            const auto& Air = Game.Mode->GetRuntimeWorld()->GetAirReport();
            const FLamps Now = Burning(Game);
            Test.AddInfo(FString::Printf(TEXT("Stage %d: %d lamps traced, %d painted"), Stage, Now.Traced, Now.Painted));
            const auto CheckLimit = [this](const TCHAR* Level)
            {
                const float Limit = IConsoleManager::Get().FindConsoleVariable(LightLimit)->GetFloat();
                Test.TestEqual(FString::Printf(TEXT("%s: the lights that Lumen looks at for one tile"), Level), Limit, WantedLights());
            };
            Test.TestTrue(TEXT("The run stands still"), Game.World->IsPaused());
            switch (Stage)
            {
                case 0:
                    if (!FrontRoomsTracedLight::IsLive())
                    {
                        Test.AddInfo(TEXT("This run cannot trace light, so there is nothing to switch."));
                        return true;
                    }
                    Before = Now;
                    Test.TestTrue(TEXT("The lamps are traced"), Now.Traced > 0);
                    CheckLimit(TEXT("ULTRA"));
                    Turn(Game, TracingTag, EKeys::Left);
                    break;
                case 1:
                    Test.TestFalse(TEXT("RAY TRACING is off"), FrontRoomsTracedLight::IsLive());
                    Test.TestTrue(TEXT("The lamps of the room behind the sheet are painted now"), Now.Traced == 0 && Now.Painted > Before.Painted);
                    Turn(Game, TracingTag, EKeys::Right);
                    break;
                case 2:
                    Test.TestTrue(TEXT("RAY TRACING is on"), FrontRoomsTracedLight::IsLive());
                    Test.TestTrue(TEXT("The lamps are traced again, all of them"), Now.Traced == Before.Traced && Now.Painted == Before.Painted);
                    Turn(Game, AirTag, EKeys::Left);
                    break;
                case 3:
                    Test.TestTrue(TEXT("LOW haze is still at once"), FrontRoomsProceduralAir::GetQuality() == EQuality::Low &&
                        Air.Requested == EQuality::Low && !Air.bMarchTransport);
                    Turn(Game, AirTag, EKeys::Right);
                    break;
                case 4:
                    Test.TestTrue(TEXT("HIGH haze drifts again"), Air.Requested == EQuality::High && Air.bMarchTransport);
                    Turn(Game, LevelTag, EKeys::Left);
                    Turn(Game, LevelTag, EKeys::Left);
                    break;
                case 5:
                    CheckLimit(TEXT("MEDIUM"));
                    Turn(Game, LevelTag, EKeys::Right);
                    break;
                default:
                    CheckLimit(TEXT("HIGH"));
                    return true;
            }
            Next();
            return false;
        }

        static constexpr const TCHAR* TracingTag = TEXT("FrontRooms.Graphics.RayTracing");
        static constexpr const TCHAR* AirTag = TEXT("FrontRooms.Graphics.Air.0");
        static constexpr const TCHAR* LevelTag = TEXT("FrontRooms.Graphics.Quality.0");
        static constexpr const TCHAR* LightLimit = TEXT("r.LumenScene.DirectLighting.MaxLightsPerTile");

        const FKeepInt KeepLevel{TEXT("FrontRooms.Graphics"), TEXT("Preset")};
        const FKeepInt KeepChooser{TEXT("FrontRooms.Graphics"), TEXT("PresetChosenByGame")};
        const FKeepInt KeepTracing{TEXT("FrontRooms.Graphics"), TEXT("RayTracing")};
        FLamps Before;
        bool bAmongLamps = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLightRowsTest, "FrontRooms.Settings.Play.LightFollowsRows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLightRowsTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FrontRoomsLightRowsTest::FLightRows>(*this));
    return true;
}

#endif
