#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsSettingsTestDriver.h"
#include "FrontRoomsTracedLight.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/SpotLight.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "SceneInterface.h"
#include "UObject/UObjectIterator.h"

namespace FrontRoomsLampShadowsTest
{
    using namespace FrontRoomsSettingsTest;

    /**
     * A painted lamp draws the shadows of the things on its list. In a project that can trace, the engine's own rule puts nothing
     * on that list that arrives or moves while the light is traced. After the light went off, its shadow is missing until the lamp
     * starts anew. The lamps of the maze do so at every change of the light, those of doors, stairs and the title do not.
     */
    class FStayOnTheList final : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;

        ~FStayOnTheList() override
        {
            for (const auto& Thing : {Box, EarlyBox}) if (Thing.IsValid()) Thing->Destroy();
            if (Hanging.IsValid()) Hanging->Destroy();
            if (Stage > 0 && GEngine) GEngine->Exec(nullptr, TEXT("FrontRooms.Graphics.Level 3 1"));
        }

    private:
        bool Run(const FGame& Game) override
        {
            if (!bAmongLamps)
            {
                bAmongLamps = StandAmongLamps(Game);
                Wait(90);
                return false;
            }
            switch (Stage)
            {
                case 0:
                    if (!Settled()) return false;
                    PickLevel(TEXT("3 1"));
                    return false;
                case 1:
                {
                    if (!Settled(60)) return false;
                    const FVector Above = Game.Player->GetPawn()->GetActorLocation() + FVector(0., 0., 110.);
                    Hanging = Game.World->SpawnActor<ASpotLight>(Above, FRotator::ZeroRotator);  // it looks down by itself
                    if (!Test.TestNotNull(TEXT("A lamp that never starts anew hangs above the player"), Hanging.Get())) return true;
                    Hanging->SetMobility(EComponentMobility::Movable);
                    Test.TestTrue(TEXT("It looks down"), Hanging->GetActorForwardVector().Z < -.99);
                    Next();
                    return false;
                }
                case 2:
                    if (!Settled()) return false;
                    EarlyBox = PutBox(Game, Hanging->GetActorLocation() - FVector(0., 0., 60.));
                    Next();
                    return false;
                case 3:
                    if (!Settled()) return false;
                    PickLevel(TEXT("0 0"));
                    return false;
                case 4:
                {
                    if (!Settled(60)) return false;
                    Test.TestTrue(TEXT("The lamp throws the shadow of a box that came while the light was traced"), EarlyBox.IsValid() &&
                        Hanging.IsValid() && Knows(Game, *Hanging->GetLightComponent(), *EarlyBox->GetStaticMeshComponent()));
                    Lamp = NearestLamp(Game);
                    if (!Test.TestTrue(TEXT("The painted light is on and a lamp of the maze burns above something"),
                        !FrontRoomsTracedLight::IsLive() && Lamp.IsValid())) return true;
                    // Only the lamps around the player cast shadows, and the run starts in a corridor that has none.
                    StandUnder(Game, Lamp->GetComponentLocation());
                    Next();
                    return false;
                }
                case 5:
                    if (!Settled(60) || !Casts()) return false;
                    if (!Test.TestTrue(TEXT("The lamp still hangs there with the player below"), Lamp.IsValid())) return true;
                    Box = PutBox(Game, Lamp->GetComponentLocation() - FVector(0., 0., 120.));
                    Next();
                    return false;
                case 6:
                    if (!Settled() || !Casts()) return false;
                    Check(Game, TEXT("what arrives after it"));
                    if (Box.IsValid()) Box->AddActorWorldOffset(FVector(0., 0., -20.));
                    Next();
                    return false;
                case 7:
                    if (!Settled() || !Casts()) return false;
                    Check(Game, TEXT("what moves under it"));
                    PickLevel(TEXT("1 0"));
                    return false;
                case 8:
                    if (!Settled(60) || !Casts()) return false;
                    Check(Game, TEXT("everything after a level with drifting air"));
                    PickLevel(TEXT("0 0"));
                    return false;
                case 9:
                    if (!Settled(60) || !Casts()) return false;
                    Check(Game, TEXT("everything after a level without it"));
                    PickLevel(TEXT("3 1"));
                    return false;
                case 10:
                    if (!Settled(60)) return false;
                    PickLevel(TEXT("3 0"));
                    return false;
                default:
                    if (!Settled(60) || !Casts()) return false;
                    Check(Game, TEXT("everything after the traced light went off"));
                    return true;
            }
        }

        void PickLevel(const TCHAR* Level)
        {
            GEngine->Exec(nullptr, *FString::Printf(TEXT("FrontRooms.Graphics.Level %s"), Level));
            Next();
        }

        /** A cube of 30 cm that nobody can walk into. */
        static AStaticMeshActor* PutBox(const FGame& Game, const FVector& At)
        {
            auto* Actor = Game.World->SpawnActor<AStaticMeshActor>(At, FRotator::ZeroRotator);
            if (!Actor) return nullptr;
            Actor->SetMobility(EComponentMobility::Movable);
            Actor->SetActorEnableCollision(false);
            Actor->SetActorScale3D(FVector(.3));
            Actor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
            return Actor;
        }

        /** What stands or lies under a lamp and could throw its shadow. */
        static TArray<UStaticMeshComponent*> ThingsUnder(const FGame& Game, const USpotLightComponent& Light)
        {
            TArray<UStaticMeshComponent*> Things;
            for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
            {
                if (It->GetWorld() != Game.World || !It->SceneProxy || !It->CastShadow || !It->bCastDynamicShadow ||
                    !It->LightingChannels.bChannel0) continue;
                const FVector Offset = It->Bounds.Origin - Light.GetComponentLocation();
                if (Offset.Z > -50. || Offset.Z < -Light.AttenuationRadius || Offset.Size2D() > 150.) continue;
                Things.Add(*It);
            }
            return Things;
        }

        /** The nearest lamp with something under it. */
        static USpotLightComponent* NearestLamp(const FGame& Game)
        {
            const auto Lamps = BurningLamps<USpotLightComponent>(Game);
            auto* const* Found = Lamps.FindByPredicate([&Game](const USpotLightComponent* Light) { return !ThingsUnder(Game, *Light).IsEmpty(); });
            return Found ? *Found : nullptr;
        }

        /** A lamp that flickers gives its shadows up while it is dark, so the test waits for a few bright frames in a row. */
        bool Casts()
        {
            Bright = Lamp.IsValid() && Lamp->CastShadows && Lamp->Intensity > 0.f ? Bright + 1 : 0;
            return Bright > 5 || !Lamp.IsValid();
        }

        static bool Knows(const FGame& Game, const ULightComponent& Light, UPrimitiveComponent& Thing)
        {
            TArray<const ULightComponent*> Lights;
            Game.World->Scene->GetRelevantLights(&Thing, &Lights);
            return Lights.Contains(&Light);
        }

        void Check(const FGame& Game, const TCHAR* What)
        {
            if (!Test.TestTrue(TEXT("The lamp and the box are still there"), Lamp.IsValid() && Box.IsValid())) return;
            const FVector Light = Lamp->GetComponentLocation();
            const auto Under = ThingsUnder(Game, *Lamp);
            const int32 Things = Under.Num();
            int32 Known = 0;
            for (auto* Thing : Under)
            {
                if (Knows(Game, *Lamp, *Thing)) ++Known;
                else Test.AddInfo(FString::Printf(TEXT("It does not know %s of %s, %.0f cm wide, at %s from it."), *Thing->GetName(),
                    *GetNameSafe(Thing->GetOwner()), Thing->Bounds.BoxExtent.X * 2., *(Thing->Bounds.Origin - Light).ToCompactString()));
            }
            Test.AddInfo(FString::Printf(TEXT("The lamp %s of %s, at %s, reaches %.0f cm in a cone of %.0f degrees. It knows %d of the %d things under it."),
                *Lamp->GetName(), *GetNameSafe(Lamp->GetOwner()), *Light.ToCompactString(), Lamp->AttenuationRadius, Lamp->OuterConeAngle, Known, Things));
            Test.TestTrue(FString::Printf(TEXT("The lamp throws the shadow of the box: %s"), What),
                Knows(Game, *Lamp, *Box->GetStaticMeshComponent()));
            Test.TestTrue(FString::Printf(TEXT("The lamp throws the shadows of the room: %s"), What), Things > 1 && Known == Things);
        }

        const FKeepInt KeepLevel{TEXT("FrontRooms.Graphics"), TEXT("Preset")};
        const FKeepInt KeepChooser{TEXT("FrontRooms.Graphics"), TEXT("PresetChosenByGame")};
        const FKeepInt KeepTracing{TEXT("FrontRooms.Graphics"), TEXT("RayTracing")};
        TWeakObjectPtr<USpotLightComponent> Lamp;
        int32 Bright = 0;
        TWeakObjectPtr<AStaticMeshActor> Box, EarlyBox;
        TWeakObjectPtr<ASpotLight> Hanging;
        bool bAmongLamps = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLampShadowsTest, "FrontRooms.Graphics.Play.LampShadows",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLampShadowsTest::RunTest(const FString&)
{
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FrontRoomsLampShadowsTest::FStayOnTheList>(*this));
    return true;
}

#endif
