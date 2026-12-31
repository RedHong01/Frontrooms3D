#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsSettingsTestDriver.h"
#include "FrontRoomsTracedLight.h"

#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshActor.h"
#include "SceneInterface.h"
#include "UObject/UObjectIterator.h"

namespace FrontRoomsLampShadowsTest
{
    using namespace FrontRoomsSettingsTest;

    /**
     * A painted lamp draws the shadows of the things on its list. In a project that can trace, the engine's own rule takes
     * whatever arrives or moves after the lamp off that list, and its shadow is gone until the lamp starts anew.
     */
    class FStayOnTheList final : public FCampaignStages
    {
    public:
        using FCampaignStages::FCampaignStages;

        ~FStayOnTheList() override
        {
            if (Box.IsValid()) Box->Destroy();
            if (Stage > 0 && GEngine) GEngine->Exec(nullptr, TEXT("FrontRooms.Graphics.Level 3 1"));
        }

    private:
        bool Run(const FGame& Game) override
        {
            switch (Stage)
            {
                case 0:
                    PickLevel(TEXT("0 0"));
                    return false;
                case 1:
                {
                    if (!Settled(60)) return false;
                    Lamp = NearestLamp(Game);
                    if (!Test.TestTrue(TEXT("The painted light is on and a lamp near the player casts shadows"),
                        !FrontRoomsTracedLight::IsLive() && Lamp.IsValid())) return true;
                    auto* Actor = Game.World->SpawnActor<AStaticMeshActor>(
                        Lamp->GetComponentLocation() - FVector(0., 0., 120.), FRotator::ZeroRotator);
                    if (!Test.TestNotNull(TEXT("A box appears under the lamp"), Actor)) return true;
                    Actor->SetMobility(EComponentMobility::Movable);
                    Actor->SetActorScale3D(FVector(.3));
                    Actor->GetStaticMeshComponent()->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
                    Box = Actor;
                    Next();
                    return false;
                }
                case 2:
                    if (!Settled()) return false;
                    Check(Game, TEXT("what arrives after it"));
                    Box->AddActorWorldOffset(FVector(0., 0., -20.));
                    Next();
                    return false;
                case 3:
                    if (!Settled()) return false;
                    Check(Game, TEXT("what moves under it"));
                    PickLevel(TEXT("1 0"));
                    return false;
                case 4:
                    if (!Settled(60)) return false;
                    Check(Game, TEXT("everything after a level with drifting air"));
                    PickLevel(TEXT("0 0"));
                    return false;
                case 5:
                    if (!Settled(60)) return false;
                    Check(Game, TEXT("everything after a level without it"));
                    PickLevel(TEXT("3 1"));
                    return false;
                case 6:
                    if (!Settled(60)) return false;
                    PickLevel(TEXT("3 0"));
                    return false;
                default:
                    if (!Settled(60)) return false;
                    Check(Game, TEXT("everything after the traced light went off"));
                    return true;
            }
        }

        void PickLevel(const TCHAR* Level)
        {
            GEngine->Exec(nullptr, *FString::Printf(TEXT("FrontRooms.Graphics.Level %s"), Level));
            Next();
        }

        static USpotLightComponent* NearestLamp(const FGame& Game)
        {
            const FVector Eye = Game.Player->GetPawn()->GetActorLocation();
            USpotLightComponent* Nearest = nullptr;
            for (TObjectIterator<USpotLightComponent> It; It; ++It)
            {
                if (It->GetWorld() != Game.World || !It->SceneProxy || !It->CastShadows || It->Intensity <= 0.f) continue;
                // The lamps of a stair light nothing but the stair, so they would not know the box.
                if (It->GetForwardVector().Z > -.99 || !It->LightingChannels.bChannel0) continue;
                if (!Nearest || FVector::DistSquared(It->GetComponentLocation(), Eye) <
                    FVector::DistSquared(Nearest->GetComponentLocation(), Eye)) Nearest = *It;
            }
            return Nearest;
        }

        bool Knows(const FGame& Game, UPrimitiveComponent& Thing) const
        {
            TArray<const ULightComponent*> Lights;
            Game.World->Scene->GetRelevantLights(&Thing, &Lights);
            return Lights.Contains(Lamp.Get());
        }

        void Check(const FGame& Game, const TCHAR* What)
        {
            if (!Test.TestTrue(TEXT("The lamp and the box are still there"), Lamp.IsValid() && Box.IsValid())) return;
            int32 Things = 0, Known = 0;
            const FVector Light = Lamp->GetComponentLocation();
            for (TObjectIterator<UStaticMeshComponent> It; It; ++It)
            {
                if (It->GetWorld() != Game.World || !It->SceneProxy || !It->CastShadow || !It->bCastDynamicShadow) continue;
                const FVector Offset = It->Bounds.Origin - Light;
                if (Offset.Z > -50. || Offset.Z < -Lamp->AttenuationRadius || Offset.Size2D() > 150.) continue;
                ++Things;
                if (Knows(Game, **It)) ++Known;
                else Test.AddInfo(FString::Printf(TEXT("It does not know %s of %s, %.0f cm wide, at %s from it."), *It->GetName(),
                    *GetNameSafe(It->GetOwner()), It->Bounds.BoxExtent.X * 2., *Offset.ToCompactString()));
            }
            Test.AddInfo(FString::Printf(TEXT("The lamp %s of %s, at %s, reaches %.0f cm in a cone of %.0f degrees. It knows %d of the %d things under it."),
                *Lamp->GetName(), *GetNameSafe(Lamp->GetOwner()), *Light.ToCompactString(), Lamp->AttenuationRadius, Lamp->OuterConeAngle, Known, Things));
            Test.TestTrue(FString::Printf(TEXT("The lamp throws the shadow of the box: %s"), What),
                Knows(Game, *Box->GetStaticMeshComponent()));
            Test.TestTrue(FString::Printf(TEXT("The lamp throws the shadows of the room: %s"), What), Things > 1 && Known == Things);
        }

        const FKeepInt KeepLevel{TEXT("FrontRooms.Graphics"), TEXT("Preset")};
        const FKeepInt KeepChooser{TEXT("FrontRooms.Graphics"), TEXT("PresetChosenByGame")};
        const FKeepInt KeepTracing{TEXT("FrontRooms.Graphics"), TEXT("RayTracing")};
        TWeakObjectPtr<USpotLightComponent> Lamp;
        TWeakObjectPtr<AStaticMeshActor> Box;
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
