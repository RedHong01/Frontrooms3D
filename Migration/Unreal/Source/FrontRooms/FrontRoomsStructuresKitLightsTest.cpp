#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresKitLights.h"
#include "FrontRoomsTracedLight.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsKitRowDryFixtures,"FrontRooms.Structures.KitRow.DryFixtures",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsKitRowDryFixtures::RunTest(const FString&)
{
    const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
    using namespace FrontRoomsStructuresKitLights;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Isolated world mounts the normal KIT fixture state"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FState Fixtures;
    ON_SCOPE_EXIT
    {
        Fixtures.Reset();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    if (!TestTrue(TEXT("Original fixtures mount with the baked glow assets and L03 meshes"),Fixtures.Build(*World))) return false;
    const auto Slots=Fixtures.GetSlots();
    if (!TestEqual(TEXT("Both halls and their lower rooms mount all 73 original emitters"),Slots.Num(),73)) return false;
    const auto Cm=[](Source::Point P){return FVector(P.z,P.x,P.y)*100.;};
    const auto Near=[](double A,double B){return FMath::IsNearlyEqual(A,B,.001);};

    bool bOptics=true,bMounts=true,bL03Art=true,bPrimitiveArt=true,bClearCollision=true;
    TSet<int32> LensIndices;
    int32 WallBoxes=0,DownFills=0,ViewLamps=0;
    const auto DrawHasMesh=[](const UStaticMeshComponent* Draw,const TCHAR* Name)
    {
        return Draw && Draw->GetStaticMesh() && Draw->GetStaticMesh()->GetFName()==FName(Name);
    };
    const auto NoCollision=[](const UStaticMeshComponent* Draw)
    {
        return Draw && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Draw->CastShadow;
    };
    for (const auto& Slot:Slots)
    {
        const auto& F=Slot.Fixture;
        const auto* Light=Slot.Light.Get();
        if (!TestNotNull(TEXT("Each KIT fixture owns a real native spotlight"),Light)) return false;
        ViewLamps+=F.view;
        bOptics&=Light->IntensityUnits==ELightUnits::Candelas && Near(Light->Intensity,F.intensity*CandelaPerUnityIntensity)
            && Near(Light->OuterConeAngle,F.outer*.5f) && Near(Light->InnerConeAngle,F.inner*.5f)
            && Near(Light->AttenuationRadius,F.range*100.f);
        bMounts&=Light->GetComponentLocation().Equals(Cm(F.emitter),.001)
            && Light->GetForwardVector().Equals(Cm(F.aim).GetSafeNormal(),.001);
        if (F.IsTroffer())
        {
            bL03Art&=Slot.LensInstance!=INDEX_NONE && DrawHasMesh(Slot.NearHousing.Get(),TEXT("Troffer_L03_Housing_L0"))
                && DrawHasMesh(Slot.FarHousing.Get(),TEXT("Troffer_L03_Housing_L1")) && Slot.Soil.IsValid()
                && !Slot.PrimitiveLens.IsValid() && !Slot.Body.IsValid();
            bClearCollision&=NoCollision(Slot.NearHousing.Get()) && NoCollision(Slot.FarHousing.Get()) && NoCollision(Slot.Soil.Get());
            LensIndices.Add(Slot.LensInstance);
            continue;
        }

        const bool bWall=F.kind==Source::Kind::WallBox;
        WallBoxes+=bWall;
        DownFills+=!bWall;
        const auto* Body=Slot.Body.Get();
        const auto* Glow=Slot.PrimitiveLens.Get();
        const auto* GlowMaterial=Glow?Glow->GetMaterial(0):nullptr;
        bPrimitiveArt&=Slot.LensInstance==INDEX_NONE && DrawHasMesh(Body,TEXT("Cube")) && DrawHasMesh(Glow,TEXT("Plane"))
            && GlowMaterial && GlowMaterial->GetFName()==FName(bWall?TEXT("M_KitRowWallBoxLens"):TEXT("M_KitRowDownFillLens"));
        bClearCollision&=NoCollision(Body) && NoCollision(Glow);
        bMounts&=Body && Glow && Body->GetComponentLocation().Equals(Cm(F.body),.001)
            && Glow->GetComponentLocation().Equals(Cm(F.lens),.001)
            && Glow->GetUpVector().Equals(Cm(F.fixtureForward).GetSafeNormal(),.001);
    }
    TInlineComponentArray<UInstancedStaticMeshComponent*> LensDraws;
    Fixtures.GetOwner()->GetComponents(LensDraws);
    TestTrue(TEXT("50 L03 housings use the two original meshes, their soil, and one named 50-lens batch"),
        bL03Art && LensIndices.Num()==50 && LensDraws.Num()==1 && LensDraws[0]->GetInstanceCount()==50
        && DrawHasMesh(LensDraws[0],TEXT("Troffer_L03_Lens")) && NoCollision(LensDraws[0]));
    TestTrue(TEXT("14 wall boxes and 9 downfills use the original primitive body and distinct fixed lens coatings"),
        bPrimitiveArt && WallBoxes==14 && DownFills==9);
    TestTrue(TEXT("Every fixture preserves source mount, forward axis, cone, range and candela conversion"),bOptics && bMounts);
    TestTrue(TEXT("No decorative fixture participates in collision or casts geometry shadows"),bClearCollision);
    TestTrue(TEXT("The 41 plate lamps and the void L03 retain the original 1.6 gain"),
        Slots[0].Fixture.location==Source::Location::Plate && Near(Slots[0].Fixture.intensity,8.)
        && Slots[41].Fixture.location==Source::Location::LowerLevel0 && Near(Slots[41].Fixture.intensity,5.)
        && Slots[49].Fixture.location==Source::Location::Level0Void && Near(Slots[49].Fixture.intensity,8.));
    TestEqual(TEXT("Original per-lamp view flags remain intact"),ViewLamps,61);

    const auto LampCount=[&]()
    {
        int32 Count=0;
        for (const auto& Slot:Slots) Count+=Slot.Light->IsVisible();
        return Count;
    };
    const auto LensVisible=[](FVector){return true;};
    const auto FarEye=FVector(100000.,100000.,1000.);
    Fixtures.Tick(.11f,FarEye,true,false,LensVisible,false,false);
    TestEqual(TEXT("View flags alone keep the exact 61 lamps on at remote seats"),LampCount(),61);
    if (bL03Art)
        TestTrue(TEXT("Remote L03 uses the original L1 housing and drops soil"),
            !Slots[0].NearHousing->IsVisible() && Slots[0].FarHousing->IsVisible() && !Slots[0].Soil->IsVisible());

    const auto NearEye=Slots[41].Light->GetComponentLocation();
    Fixtures.Tick(.11f,NearEye,true,false,LensVisible,false,false);
    TestTrue(TEXT("The source local lamp rejoins the live budget at its authored ordinal 81"),
        Slots[41].Light->IsVisible() && Slots[41].Light->CastShadows && !Slots[42].Light->CastShadows);
    if (bL03Art)
        TestTrue(TEXT("A near L03 restores L0 and its distinct soil draw"),
            Slots[41].NearHousing->IsVisible() && !Slots[41].FarHousing->IsVisible() && Slots[41].Soil->IsVisible());

    Fixtures.Tick(.11f,FarEye,true,false,LensVisible,true,false);
    TestEqual(TEXT("The existing source capture override includes all 73 local and view lamps"),LampCount(),73);
    Fixtures.Tick(.11f,NearEye,false,false,LensVisible,false,false);
    TestTrue(TEXT("Leaving KIT hides fixture art and clears all light budget outputs"),Fixtures.GetOwner()->IsHidden() && LampCount()==0);
    Fixtures.Reset();
    TestTrue(TEXT("Reset removes all ownership for reentry"),Fixtures.GetOwner()==nullptr && Fixtures.GetSlots().IsEmpty());
    return !HasAnyErrors();
}

#endif
