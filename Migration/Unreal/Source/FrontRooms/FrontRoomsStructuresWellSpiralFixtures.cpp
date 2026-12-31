#include "FrontRoomsStructuresWellSpiralFixtures.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsTracedLight.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsStructuresWellSpiralFixtures
{
namespace
{
    using frontrooms::migration::structures_well::Point;
    constexpr float CandelaPerSource=FrontRoomsPhotometry::CandelaPerUnityIntensity;
    const FName DiffuserTag(TEXT("SP2 laylight diffuser"));
    const FName GlowParameter(FrontRoomsDoorLeakMaterial::ColorParameter);

    FVector Metres(Point P) { return FVector(P.north,P.east,P.up); }
    FVector Cm(Point P) { return 100.*Metres(P); }
    FLinearColor Color(Point P) { return FLinearColor(P.east,P.up,P.north); }
}

FState::~FState() { Reset(); }

bool FState::Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal)
{
    Reset();
    Error.Reset();
    if (!Root.IsRegistered() || Root.GetOwner()!=&Owner)
    {
        Error=TEXT("SP2 B4-L lights require the registered district owner and root.");
        return false;
    }
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Quad=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Steel=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,FrontRoomsDoorLeakMaterial::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    if (!Cube || !Quad || !Steel || !Glow)
    {
        Error=TEXT("SP2 B4-L lights require the original stainless finish and native HDR surface.");
        return false;
    }

    const auto Attach=[&]<class T>(FVector At,FQuat Rotation,FVector Scale=FVector::OneVector)
    {
        auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Root);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetRelativeTransform(FTransform(Rotation,At,Scale));
        Components.Add(Part);
        return Part;
    };
    const auto Mesh=[&](UStaticMesh& Shape,FVector At,FQuat Rotation,FVector Scale,UMaterialInterface& Mat,bool bShadow)
    {
        auto* Part=Attach.template operator()<UStaticMeshComponent>(At,Rotation,Scale);
        Part->SetStaticMesh(&Shape);
        Part->SetMaterial(0,&Mat);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(bShadow);
        Part->RegisterComponent();
        return Part;
    };
    const auto WriteHDR=[&](UStaticMeshComponent& Part,Point Drive)
    {
        auto* Mid=Part.CreateDynamicMaterialInstance(0,Glow);
        FLinearColor Old;
        if (!Mid || !Mid->GetVectorParameterValue(FMaterialParameterInfo(GlowParameter),Old)) return false;
        Mid->SetVectorParameterValue(GlowParameter,FrontRoomsLampLens::LinearPropertyBlockEmission(Color(Drive)));
        return true;
    };

    Lamps.Reserve(15);
    bool bReady=true;
    Original::EmitLamps([&](const Original::Lamp& Source)
    {
        auto& Fixture=Lamps.AddDefaulted_GetRef();
        Fixture.Source=Source;
        Fixture.ShadowOrdinal=FirstShadowOrdinal+Source.ordinal;
        const auto At=Cm(Source.mount);
        const auto Aim=Metres(Source.aim).GetSafeNormal();
        const auto Up=FMath::Abs(Aim.Z)>.95?FVector::ForwardVector:FVector::UpVector;
        const auto Frame=FRotationMatrix::MakeFromXZ(Aim,Up);
        if (Source.kind!=Original::Kind::Laylight)
        {
            const Point Size=Source.fixtureSize;
            Fixture.Housing=Mesh(*Cube,At-Aim*(Size.north*50.),Frame.ToQuat(),
                FVector(Size.north,Size.east,Size.up),*Steel,false);
            const auto LensFrame=FRotationMatrix::MakeFromXZ(Frame.GetScaledAxis(EAxis::Y),Aim).ToQuat();
            Fixture.Lens=Mesh(*Quad,At+Aim*.2,LensFrame,FVector(Size.east*.86,Size.up*.8,1.),*Glow,false);
            bReady&=WriteHDR(*Fixture.Lens,Source.emission);
        }
        // The common Unity Kit.Lamp offsets the real emitter 50 mm along the fixture.
        // The laylight's emitter ends below the panel at 9.15 m, so the diffuser never occludes it.
        auto* Spot=Attach.template operator()<UFrontRoomsPanelLightComponent>(At+Aim*5.,Frame.ToQuat());
        Fixture.Light=Spot;
        const FVector Laylight=Cm(Original::DiffuserHigh)-Cm(Original::DiffuserLow);
        if (Source.kind==Original::Kind::Laylight) Spot->SetLens(Laylight.Y,Laylight.X);
        else Spot->SetLens(Source.fixtureSize.east*86.,Source.fixtureSize.up*80.);
        Fixture.PeakCandela=Source.intensity*CandelaPerSource;
        Spot->SetIntensityUnits(ELightUnits::Candelas);
        Spot->SetUseInverseSquaredFalloff(true);
        Spot->SetIntensity(Fixture.PeakCandela);
        Spot->SetOuterConeAngle(Source.fullOuter*.5f);
        Spot->SetInnerConeAngle(Source.fullInner*.5f);
        Spot->SetAttenuationRadius(Source.range*100.f);
        Spot->SetLightColor(Color(Source.tint),false);
        Spot->SetCastShadows(false);
        Spot->RegisterComponent();
    });

    // The four tiled coffer sides are already part of the source dry-shell mesh.
    // The panel and steel strips are their own render-only geometry, as in BuildB4L.
    const auto Lo=Cm(Original::DiffuserLow),Hi=Cm(Original::DiffuserHigh);
    const FVector At=(Lo+Hi)*.5, Size=(Hi-Lo)*.01;
    Panel=Mesh(*Quad,At,FRotationMatrix::MakeFromXZ(FVector::ForwardVector,-FVector::UpVector).ToQuat(),
        FVector(Size.X,Size.Y,1.),*Glow,true);
    Panel->ComponentTags.AddUnique(DiffuserTag);
    bReady&=WriteHDR(*Panel,Original::DiffuserEmission);
    Original::EmitGrid([&](const Original::GridStrip& Strip)
    {
        const auto A=Cm(Strip.lo),B=Cm(Strip.hi);
        Strips.Add(Mesh(*Cube,(A+B)*.5,FQuat::Identity,(B-A)*.01,*Steel,true));
    });

    if (!bReady)
    {
        Reset();
        Error=TEXT("The B4-L HDR surface is missing its authored emissive vector control.");
        return false;
    }
    Tick(0.f,Root.GetComponentTransform().TransformPosition(FVector(800.,1050.,1842.)));
    BudgetClock={};
    return true;
}

void FState::Tick(float DeltaSeconds,FVector Eye,bool bCurrent,bool bForceCapture)
{
    if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds<0.f) return;
    const bool bRefresh=!bTicked || bLastCurrent!=bCurrent || bLastCapture!=bForceCapture;
    bTicked=true;
    bLastCurrent=bCurrent;
    bLastCapture=bForceCapture;
    if (!BudgetClock.BudgetDue(DeltaSeconds,bRefresh)) return;

    const bool bTraced=FrontRoomsTracedLight::IsLive();
    for (const auto& Fixture:Lamps)
    {
        auto* Light=Fixture.Light.Get();
        if (!Light) continue;
        const float Distance=FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced);
        const float Gain=Policy::Budget(Distance,bCurrent,false,Fixture.Source.view,bForceCapture,1.f);
        const bool bLit=Gain>.001f;
        if (Light->IsVisible()!=bLit) Light->SetVisibility(bLit);
        if (bLit && Light->Intensity!=Fixture.PeakCandela*Gain) Light->SetIntensity(Fixture.PeakCandela*Gain);
        const bool bShadow=bLit && Distance<9.f && Policy::MayShadow(Fixture.ShadowOrdinal,false);
        if (Light->CastShadows!=bShadow) Light->SetCastShadows(bShadow);
    }
}

void FState::Reset()
{
    for (const auto& Weak:Components)
        if (auto* Part=Weak.Get())
        {
            if (auto* Owner=Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    Lamps.Reset();
    Strips.Reset();
    Components.Reset();
    Panel.Reset();
    BudgetClock={};
    bTicked=false;
}
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWellSpiralFixturesTest,"FrontRooms.Structures.SP2.SpiralFixtures",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWellSpiralFixturesTest::RunTest(const FString&)
{
    const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
    using namespace FrontRoomsStructuresWellSpiralFixtures;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An independent game world for B4-L fixtures"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("SP2 district root owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(FVector(-76800.,-76800.,0.));
    FState Fixtures;
    if (!TestTrue(TEXT("B4-L builds using native stainless and HDR materials"),Fixtures.Build(*Owner,*Root,40)))
    {
        AddError(Fixtures.GetError());
        return false;
    }
    const auto Lamps=Fixtures.Fixtures();
    const auto Grid=Fixtures.Grid();
    if (!TestEqual(TEXT("Eight steps, six floor spots, one view spot"),Lamps.Num(),15) ||
        !TestEqual(TEXT("Three pairs of original 1.5 m grid strips"),Grid.Num(),6) ||
        !TestNotNull(TEXT("Original labelled laylight panel"),Fixtures.Diffuser())) return false;
    const int32 Treads[]{2,5,8,11,17,20,23,26};
    bool bGood=true;
    for (const auto& Lamp:Lamps)
    {
        const int32 Index=Lamp.Source.ordinal;
        bGood&=TestTrue(TEXT("Real light preserves original build ordinal, source cone, range and expected tread selector"),
            Lamp.Light.IsValid() && Lamp.ShadowOrdinal==40+Index &&
            Lamp.Source.tread==(Index<8?Treads[Index]:INDEX_NONE) &&
            FMath::IsNearlyEqual(Lamp.Light->OuterConeAngle,Lamp.Source.fullOuter*.5f) &&
            FMath::IsNearlyEqual(Lamp.Light->InnerConeAngle,Lamp.Source.fullInner*.5f) &&
            FMath::IsNearlyEqual(Lamp.Light->AttenuationRadius,Lamp.Source.range*100.f));
        if (Index<14)
        {
            bGood&=TestTrue(TEXT("A real primitive source lens and matching stainless body remain render-only"),
                Lamp.Lens.IsValid() && Lamp.Housing.IsValid() &&
                Lamp.Lens->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Lamp.Housing->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Lamp.Housing->GetMaterial(0)->GetFName()==TEXT("M_Prop_StainlessSatin"));
        }
    }
    const auto* Panel=Fixtures.Diffuser();
    const auto& View=Lamps.Last();
    bGood&=TestTrue(TEXT("The downward-facing 6 m original diffuser and actual light are 15 cm apart"),
        Panel->GetRelativeLocation().Equals(FVector(450.,1950.,930.),.02) && Panel->GetRelativeScale3D().Equals(FVector(6.,6.,1.),.002) &&
        Panel->GetUpVector().Equals(-FVector::UpVector,.001) &&
        Panel->ComponentHasTag(FName(TEXT("SP2 laylight diffuser"))) &&
        Panel->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
        View.Light.IsValid() && View.Light->GetRelativeLocation().Equals(FVector(450.,1950.,915.),.02));
    for (int32 I=0;I<6;++I)
    {
        const auto* Bar=Grid[I].Get();
        const double Offset=150.*(I/2+1);
        const FVector At=I%2==0?FVector(450.,1650.+Offset,926.):FVector(150.+Offset,1950.,926.);
        const FVector Size=I%2==0?FVector(6.,.05,.08):FVector(.05,6.,.08);
        bGood&=TestTrue(TEXT("Steel grid strips have exact spans and zero collision"),
            Bar && Bar->GetRelativeLocation().Equals(At,.02) && Bar->GetRelativeScale3D().Equals(Size,.002) &&
            Bar->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
    }
    if (!bGood) return false;
    const FVector Far=Root->GetComponentLocation()+FVector(10000.,0.,0.);
    Fixtures.Tick(.11f,Far);
    bGood&=TestTrue(TEXT("A far view keeps the laylight lit while ordinary spots respect the original range budget"),
        View.Light->IsVisible() && !Lamps[0].Light->IsVisible() && !Lamps[8].Light->IsVisible());
    Fixtures.Tick(0.f,Far,true,true);
    bGood&=TestTrue(TEXT("A requested original probe views all direct emitters"),Lamps[0].Light->IsVisible());
    const auto* First=Lamps[0].Light.Get();
    Fixtures.Tick(.11f,First->GetComponentLocation());
    bGood&=TestTrue(TEXT("Source ordinal 40 is non-shadowing while 42 can shadow nearby"),
        !First->CastShadows && Lamps[2].Light->CastShadows);
    Fixtures.Tick(0.f,Far,false);
    bGood&=TestTrue(TEXT("Leaving the district retires direct spots and retains the authored diffuser mesh"),
        !View.Light->IsVisible() && !First->IsVisible() && Panel->IsRegistered());
    Fixtures.Reset();
    bGood&=TestTrue(TEXT("Fixture teardown preserves the district root"),Fixtures.Fixtures().IsEmpty() &&
        Fixtures.Grid().IsEmpty() && !Fixtures.Diffuser() && Root->IsRegistered());
    return bGood;
}
#endif
