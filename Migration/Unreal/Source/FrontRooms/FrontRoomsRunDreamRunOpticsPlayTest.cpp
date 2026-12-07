#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsRunStudy.h"

#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "UObject/UObjectHash.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsRunDreamRun;
    const FName Corridor(TEXT("DreamRunCorridorStrip"));
    const FName Hall(TEXT("DreamRunHallStrip"));
    const FName ShortRoom(TEXT("DreamRunShortRoomStrip"));

    class FDreamRunOpticsPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FDreamRunOpticsPlay(FAutomationTestBase& TestOwner)
            : Test(TestOwner),Deadline(FPlatformTime::Seconds()+45.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsRunStudyMode>():nullptr;
            auto* PC=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=PC?Cast<AFrontRoomsRunStudyWalker>(PC->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Dream Run optical game fixture stopped at step %d."),Step));
                return true;
            }
            if (!Mode || !Walker || !Viewport->Viewport) return false;
            const auto& Dream=Mode->GetDreamRun();
            if (!Test.TestTrue(TEXT("The client opened the opt-in Dream Run study"),Dream.IsReady())) return true;

            const auto Put=[&](double Forward)
            {
                Walker->GetCharacterMovement()->StopMovementImmediately();
                Walker->SetActorLocation({Forward,0.,Walker->GetSimpleCollisionHalfHeight()+.2},
                    false,nullptr,ETeleportType::TeleportPhysics);
                WaitUntil=World->GetTimeSeconds()+.24;
            };
            if (World->GetTimeSeconds()<WaitUntil) return false;

            switch (Step)
            {
            case 0:
                if (!FindParts(*Mode->GetMechanism())) return true;
                Put(-200.);
                break;
            case 1:
                if (!Test.TestEqual(TEXT("Arrival shadows are the three nearest lit corridor strips"),ShadowMask(),7)
                    || !CheckIndirect(OpticsSource::Ambient::Armed)) return true;
                Put(750.);
                break;
            case 2:
                if (!Test.TestEqual(TEXT("Walking has moved the three-shadow budget to the closer strip group"),ShadowMask(),14))
                    return true;
                for (const auto Input:{IE_Pressed,IE_Released})
                    PC->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        EKeys::T,Input,FPlatformTime::Cycles64()));
                WaitUntil=World->GetTimeSeconds()+.45;
                break;
            case 3:
                if (!Test.TestTrue(TEXT("The real alarm input left the scene tripped"),
                    Dream.GetPhase()==Source::Alarm::Tripped)) return true;
                if (Dream.GetLook()==Lighting::Look::Tide)
                {
                    Test.AddError(TEXT("Run this optical fixture with Today, Alarm or Pulse, using the default Pulse for red verification."));
                    return true;
                }
                if (!CheckIndirect(Dream.GetLook()==Lighting::Look::Today
                    ?OpticsSource::Ambient::Tripped:OpticsSource::Ambient::Red)) return true;
                Put(2780.);
                break;
            case 4:
                CheckIndirect(OpticsSource::Ambient::Armed);
                Test.TestTrue(TEXT("The alarm remains tripped while the short-room feet select the armed environment"),
                    Dream.GetPhase()==Source::Alarm::Tripped);
                return true;
            default:
                return true;
            }
            ++Step;
            return false;
        }

    private:
        bool FindParts(const AFrontRoomsRecedingRun& Owner)
        {
            TInlineComponentArray<USpotLightComponent*> Spots(&Owner);
            TInlineComponentArray<UStaticMeshComponent*> Meshes(&Owner);
            for (auto* Mesh:Meshes)
                if ((Mesh->ComponentHasTag(Corridor) || Mesh->ComponentHasTag(Hall) || Mesh->ComponentHasTag(ShortRoom)) &&
                    Mesh->GetMaterial(0) && Mesh->GetStaticMesh())
                    Halos.Add(Mesh);
            for (auto* Spot:Spots)
                if (Spot->ComponentHasTag(Corridor)) Lights.Add(Spot);
                else if (Spot->ComponentHasTag(Hall) || Spot->ComponentHasTag(ShortRoom)) NonCorridor.Add(Spot);
            Lights.Sort([](const auto& A,const auto& B)
                { return A->GetComponentLocation().X<B->GetComponentLocation().X; });
            if (!Test.TestTrue(TEXT("All 14 corridor, nine hall and one short-room fixture have actual halos and lights"),
                Halos.Num()==24 && Lights.Num()==14 && NonCorridor.Num()==10)) return false;
            for (auto* Spot:Spots)
            {
                if (!Spot->ComponentHasTag(Corridor) && !Spot->ComponentHasTag(Hall) && !Spot->ComponentHasTag(ShortRoom))
                    continue;
                const auto At=Spot->GetComponentLocation();
                const auto* Match=Halos.FindByPredicate([At](const auto& Candidate)
                {
                    const auto Deck=Candidate->GetComponentLocation();
                    return FMath::IsNearlyEqual(At.X,Deck.X,.001) && FMath::IsNearlyEqual(At.Y,Deck.Y,.001);
                });
                if (!Test.TestTrue(TEXT("The 2.6 by 1.2 metre non-colliding halo lies 8.9 cm above its own emitter"),
                    Match && FMath::IsNearlyEqual((*Match)->GetComponentLocation().Z-At.Z,8.9,.001)
                    && (*Match)->GetCollisionEnabled()==ECollisionEnabled::NoCollision
                    && (*Match)->GetStaticMesh()->GetBoundingBox().GetSize().Equals(FVector(260.,120.,0.),.01))) return false;
            }
            TInlineComponentArray<UPostProcessComponent*> Volumes(&Owner);
            for (auto* Found:Volumes)
                if (Found->GetFName()==TEXT("DreamRunAuthoredEnvironment")) Volume=Found;
            return Test.TestTrue(TEXT("The scoped authored environment is registered after the material bake"),
                Volume.IsValid() && Volume->IsRegistered()
                && Volume->Settings.DynamicGlobalIlluminationMethod==EDynamicGlobalIlluminationMethod::None
                && Volume->Settings.ReflectionMethod==EReflectionMethod::None);
        }

        int32 ShadowMask() const
        {
            Test.TestTrue(TEXT("The hall and short-room emitters remain outside the shadow budget"),
                !NonCorridor.ContainsByPredicate([](const auto& Light){ return Light.IsValid() && Light->CastShadows; }));
            int32 Result=0;
            for (int32 Index=0; Index<Lights.Num(); ++Index)
                if (Lights[Index].IsValid() && Lights[Index]->CastShadows) Result|=1<<Index;
            return Result;
        }

        bool CheckIndirect(OpticsSource::Ambient Expected)
        {
            if (!Volume.IsValid()) return false;
            TArray<UMaterialInstanceDynamic*> MaterialInstances;
            ForEachObjectWithOuter(Volume.Get(),[&](UObject* Object)
            {
                if (auto* MID=Cast<UMaterialInstanceDynamic>(Object)) MaterialInstances.Add(MID);
            },EGetObjectsFlags::None);
            FLinearColor Constant(0.f,0.f,0.f,0.f);
            UTexture* Cube=nullptr;
            float Gain=-1.f;
            for (auto* MID:MaterialInstances)
            {
                if (MID->GetBaseMaterial() && MID->GetBaseMaterial()->GetFName()==TEXT("M_DreamRun_Trilight"))
                    MID->GetVectorParameterValue(FMaterialParameterInfo(TEXT("ProbeConstant")),Constant);
                else
                {
                    MID->GetTextureParameterValue(FMaterialParameterInfo(TEXT("Environment")),Cube);
                    MID->GetScalarParameterValue(FMaterialParameterInfo(TEXT("EnvironmentLinearGain")),Gain);
                }
            }
            const auto Probe=OpticsSource::DeriveProbe(OpticsSource::Colours(Expected)).constant;
            const FName ExpectedCube=Expected==OpticsSource::Ambient::Armed?TEXT("T_FarShore_Level0"):TEXT("T_FarShore_DeadLamp");
            return Test.TestTrue(TEXT("Real view materials carry the selected ambient coefficients and 0.5-gain source cube"),
                Constant.Equals(FLinearColor(Probe[0],Probe[1],Probe[2],0.f),.000001f) &&
                Cube && Cube->GetFName()==ExpectedCube && Gain==.5f);
        }

        FAutomationTestBase& Test;
        double Deadline,WaitUntil=0.;
        int32 Step=0;
        TArray<TWeakObjectPtr<USpotLightComponent>> Lights,NonCorridor;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> Halos;
        TWeakObjectPtr<UPostProcessComponent> Volume;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDreamRunOpticsPlay,"FrontRooms.RunStudy.DreamRunOptics.Hardware",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)
bool FFrontRoomsDreamRunOpticsPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDreamRunOpticsPlay(*this));
    return true;
}
#endif
