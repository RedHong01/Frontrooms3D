#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP4LaylightLighting.h"
#include "FrontRoomsTracedLight.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsStructuresSP4LaylightArt.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FSP4LaylightLighting,"FrontRooms.Structures.SP4.LaylightLighting",
    EAutomationTestFlags_ApplicationContextMask|EAutomationTestFlags::EngineFilter)

bool FSP4LaylightLighting::RunTest(const FString&)
{
    const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
    namespace Original=frontrooms::structures::sp4::laylight;
    if (!GEngine) return false;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("A real Office fixture world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("A district owner for the original fixtures"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FrontRoomsStructuresSP4LaylightArt::FParts Art;
    if (!FrontRoomsStructuresSP4LaylightArt::Build(*Owner,*Root,Art))
    {
        AddError(Art.Error);
        return false;
    }

    FrontRoomsStructuresSP4LaylightLighting::FState Lighting;
    if (!Lighting.Build(*Owner,*Root,Art))
    {
        AddError(Lighting.GetError());
        return false;
    }
    ON_SCOPE_EXIT { Lighting.Reset(); };

    TInlineComponentArray<USpotLightComponent*> Spots;
    Owner->GetComponents(Spots);
    bool bOk=TestEqual(TEXT("Exactly twelve movable source lights are mounted"),Spots.Num(),12);
    for (int32 I=0;I<12;++I)
    {
        const auto* Spot=Lighting.Light(I);
        const FVector Point(500.+400.*(I%3),487.5+375.*(I/3),1057.);
        if (!TestTrue(TEXT("Original Light child is 5 centimetres along its downward beam"),
            Spot && Spot->GetRelativeLocation().Equals(Point,.001) &&
            Spot->GetForwardVector().Equals(FVector::DownVector,1.e-5))) return false;
        bOk &= TestTrue(TEXT("Original cone, range, no-shadow and reflection participation are installed"),
            Spot->OuterConeAngle==70.f && Spot->InnerConeAngle==50.f && Spot->AttenuationRadius==2200.f &&
            Spot->GetLightUnits()==ELightUnits::Candelas &&
            FMath::IsNearlyEqual(Spot->Intensity,28.f*2.984f,1.e-4f) &&
            Spot->bAffectReflection && !Spot->CastShadows && Spot->IsVisible());
    }
    const auto ColorAt=[&](double X,double Y)
    {
        for (const auto& Ptr:Art.BaysByVariant)
        {
            const auto* Batch=Ptr.Get();
            if (!Batch || Batch->NumCustomDataFloats!=3) continue;
            for (int32 Index=0;Index<Batch->GetInstanceCount();++Index)
            {
                FTransform Pose;
                const int32 Data=Index*3;
                if (!Batch->GetInstanceTransform(Index,Pose,false) ||
                    !Batch->PerInstanceSMCustomData.IsValidIndex(Data+2)) continue;
                const auto P=Pose.GetTranslation();
                if (P.X!=X || P.Y!=Y) continue;
                return FLinearColor(Batch->PerInstanceSMCustomData[Data],Batch->PerInstanceSMCustomData[Data+1],
                    Batch->PerInstanceSMCustomData[Data+2],1.f);
            }
        }
        return FLinearColor(-1.f,-1.f,-1.f,1.f);
    };
    for (const auto& Ptr:Art.BaysByVariant)
    {
        const auto* Batch=Ptr.Get();
        if (!Batch) return false;
        TSet<FName> Finishes;
        for (int32 Slot=0;Slot<Batch->GetNumMaterials();++Slot)
            if (const auto* Finish=Batch->GetMaterial(Slot)) Finishes.Add(Finish->GetFName());
        bOk &= TestTrue(TEXT("Dynamic emission uses the same authored diffuser graph variant and untouched original metal"),
            Finishes.Num()==2 && Finishes.Contains(TEXT("M_Prop_LaylightDiffuser_SP4Live")) &&
            Finishes.Contains(TEXT("M_Painted_Metal")) && Batch->bVisibleInReflectionCaptures);
    }
    const FLinearColor Full=ColorAt(450.,450.);
    const FLinearColor Independent=ColorAt(1350.,1650.);
    bOk &= TestTrue(TEXT("The initial diffuse source drive is the normalized cool-white tint at 0.9"),
        Full.B>.77f && Full.B<.80f && Full.G<Full.B && Full.R<Full.G && Full.Equals(Independent,1.e-6f));

    Lighting.SetScale(0,0.f);
    Lighting.Tick(.017f,true,false,true,false);
    bOk &= TestTrue(TEXT("Source district tick publishes the old diffuser value before the light changes"),
        !Lighting.Light(0)->IsVisible() && ColorAt(450.,450.).Equals(Full,1.e-6f));
    Lighting.Tick(.017f,true,false,true,false);
    bOk &= TestTrue(TEXT("Only the bay attached to the disabled source driver turns dark on the following frame"),
        ColorAt(450.,450.).Equals(FLinearColor(0,0,0,1),1.e-6f) &&
        ColorAt(1350.,1650.).Equals(Independent,1.e-6f));

    Lighting.SetScale(0,.42f);
    Lighting.Tick(.017f,true,true,true,false);
    Lighting.Tick(.017f,true,true,true,false);
    const FLinearColor Dim=ColorAt(450.,450.);
    bOk &= TestTrue(TEXT("The source capture flag preserves the lamp's scale and gamma-composed diffuser tint"),
        Lighting.Light(0)->IsVisible() && FMath::IsNearlyEqual(Lighting.Light(0)->Intensity,28.f*2.984f*.42f,1.e-4f) &&
        Dim.B>.11f && Dim.B<.13f && Dim.R<Dim.G && Dim.G<Dim.B);

    Lighting.SetScale(0,.43f);
    Lighting.Tick(.017f,true,false,true,false);
    Lighting.Tick(.017f,true,false,true,false);
    bOk &= TestTrue(TEXT("The source .05 diffuser write threshold leaves a minor change uncommitted"),
        ColorAt(450.,450.).Equals(Dim,1.e-6f));
    Lighting.Tick(.12f,false,true,true,false);
    bOk &= TestTrue(TEXT("An inactive root cannot be forced by a foreign probe and does not publish lens changes"),
        !Lighting.Light(0)->IsVisible() && ColorAt(450.,450.).Equals(Dim,1.e-6f));

    Lighting.Reset();
    Spots.Reset();
    Owner->GetComponents(Spots);
    bOk &= TestTrue(TEXT("Uninstall leaves no fixture lights and restores original unanimated dry art"),Spots.IsEmpty());
    for (const auto& Ptr:Art.BaysByVariant)
    {
        const auto* Batch=Ptr.Get();
        if (!Batch) return false;
        TSet<FName> Finishes;
        for (int32 Slot=0;Slot<Batch->GetNumMaterials();++Slot)
            if (const auto* Finish=Batch->GetMaterial(Slot)) Finishes.Add(Finish->GetFName());
        bOk &= TestTrue(TEXT("Cleanup releases the RGB data and leaves both original material slots"),
            Batch->NumCustomDataFloats==0 && Finishes.Contains(TEXT("M_Prop_LaylightDiffuser")) &&
            Finishes.Contains(TEXT("M_Painted_Metal")));
    }
    return bOk;
}

#endif
