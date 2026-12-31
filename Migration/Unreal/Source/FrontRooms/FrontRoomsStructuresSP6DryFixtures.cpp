#include "FrontRoomsStructuresSP6DryFixtures.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresSP6DomeBFixtures.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsTracedLight.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsStructuresSP6DryFixtures
{
namespace
{
    constexpr TCHAR GlobePath[]=TEXT("/Game/FrontRooms/UnityImported/Materials/M_SP6_C9GlobeGlass.M_SP6_C9GlobeGlass");
    const FName GlowParameter(FrontRoomsDoorLeakMaterial::ColorParameter);
    constexpr float CandelaPerSource=FrontRoomsPhotometry::CandelaPerUnityIntensity;
    FVector Axes(Original::Vec P) { return FVector(P.z,P.x,P.y); }
    FLinearColor Color(Original::Vec P) { return FLinearColor(P.x,P.y,P.z); }
}

FState::~FState() { Reset(); }

bool FState::Build(AActor& Owner,USceneComponent& Root,bool bWithApproach,int32 FirstShadowOrdinal)
{
    Reset();
    Error.Reset();
    if (!Root.IsRegistered() || Root.GetOwner()!=&Owner)
    {
        Error=TEXT("SP6 source fixtures require the registered dry district owner.");
        return false;
    }

    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Quad=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Steel=LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin"),nullptr,LOAD_NoWarn|LOAD_Quiet);
    auto* Glow=LoadObject<UMaterialInterface>(nullptr,FrontRoomsDoorLeakMaterial::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    auto* Globe=bWithApproach?LoadObject<UMaterialInterface>(nullptr,GlobePath,nullptr,LOAD_NoWarn|LOAD_Quiet):nullptr;
    if (!Cube || !Quad || !Steel || !Glow || (bWithApproach && !Globe))
    {
        Error=TEXT("SP6 source fixtures require stainless, the HDR lens parent, and the C9 authored globe finish.");
        return false;
    }

    const auto Attach=[&]<class T>(FVector At,FQuat Rotation,FVector Scale=FVector::OneVector)
    {
        auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Root);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetRelativeTransform(FTransform(Rotation,At,Scale));
        Parts.Add(Part);
        return Part;
    };
    const auto Mesh=[&](UStaticMesh& Shape,FVector At,FQuat Rotation,FVector Scale,UMaterialInterface& Finish)
    {
        auto* Part=Attach.template operator()<UStaticMeshComponent>(At,Rotation,Scale);
        Part->SetStaticMesh(&Shape);
        Part->SetMaterial(0,&Finish);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        Part->RegisterComponent();
        return Part;
    };

    Lamps.Reserve(23);
    bool bReady=true;
    Original::Emit([&](const Original::Fixture& Source)
    {
        if (!bWithApproach && Source.family!=Original::Family::Dome) return;
        auto& Fixture=Lamps.AddDefaulted_GetRef();
        Fixture.Source=Source;
        Fixture.ShadowOrdinal=FirstShadowOrdinal+Source.ordinal;
        Fixture.PeakCandela=Source.intensity*CandelaPerSource;
        const auto At=Axes(Source.mount)*100.;
        const auto Aim=Axes(Source.aim).GetSafeNormal();
        const auto Up=FMath::Abs(Aim.Z)>.95?FVector::ForwardVector:FVector::UpVector;
        const auto Frame=FRotationMatrix::MakeFromXZ(Aim,Up);
        if (Source.size.x>0.f)
        {
            // These source lamps are the actual Kit.Lamp cube and quad, including the F5 and F7 labels.
            auto* Finish=Source.family==Original::Family::WetBlockCeiling?Globe:Steel;
            const auto Size=Source.size;
            Fixture.Housing=Mesh(*Cube,At-Aim*(Size.z*50.),Frame.ToQuat(),FVector(Size.z,Size.x,Size.y),*Finish);
            const auto LensFrame=FRotationMatrix::MakeFromXZ(Frame.GetScaledAxis(EAxis::Y),Aim).ToQuat();
            Fixture.Lens=Mesh(*Quad,At+Aim*.2,LensFrame,FVector(Size.x*.86,Size.y*.8,1.),*Glow);
            auto* Drive=Fixture.Lens->CreateDynamicMaterialInstance(0,Glow);
            FLinearColor Present;
            bReady&=Drive && Drive->GetVectorParameterValue(FMaterialParameterInfo(GlowParameter),Present);
            if (Drive) Drive->SetVectorParameterValue(GlowParameter,
                FrontRoomsLampLens::LinearPropertyBlockEmission(Color(Source.emission)));
        }

        const auto LightAt=At+Aim*5.; // FrontRoomsStructuresKit.Lamp child forward offset.
        UPointLightComponent* Light=nullptr;
        if (Source.form==Original::Form::Spot)
        {
            auto* Spot=Attach.template operator()<UFrontRoomsPanelLightComponent>(LightAt,Frame.ToQuat());
            if (Source.size.x>0.f) Spot->SetLens(Source.size.x*86.,Source.size.y*80.);
            Spot->SetOuterConeAngle(Source.outer*.5f);
            Spot->SetInnerConeAngle(Source.inner*.5f);
            Light=Spot;
        }
        else
        {
            Light=Attach.template operator()<UPointLightComponent>(LightAt,Frame.ToQuat());
            FrontRoomsPanelLight::Share(*Light);
        }
        Fixture.Light=Light;
        if (FrontRoomsStructuresSP6DomeBFixtures::Source::ASoffit(Source.ordinal))
        {
            Light->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::ATag);
            Fixture.Housing->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::AArtTag);
            Fixture.Lens->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::AArtTag);
        }
        if (FrontRoomsStructuresSP6DomeBFixtures::Source::SharedDomeLamp(Source.ordinal))
            Light->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::SharedTag);
        if (Source.ordinal==56)
            Light->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::SharedOculusTag);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetUseInverseSquaredFalloff(true);
        Light->SetIntensity(Fixture.PeakCandela);
        Light->SetAttenuationRadius(Source.range*100.f);
        Light->SetLightColor(Color(Source.tint),false);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    });
    if (!bReady)
    {
        Reset();
        Error=TEXT("SP6 dry fixture lenses require the native HDR vector drive.");
        return false;
    }
    const FVector Arrival=bWithApproach?FVector(150.,450.,162.):FVector(3860.,150.,-18.);
    Tick(0.f,Root.GetComponentTransform().TransformPosition(Arrival));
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
    for (auto& Fixture:Lamps)
    {
        auto* Light=Fixture.Light.Get();
        if (!Light) continue;
        const float Distance=FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced);
        const float Gain=Policy::Budget(Distance,bCurrent,false,Fixture.Source.view,bForceCapture,1.f);
        Fixture.Budget=Gain;
        const bool bSuppressed=!bDomeAEnabled && FrontRoomsStructuresSP6DomeBFixtures::Source::ASoffit(Fixture.Source.ordinal);
        const bool bOn=Gain>.001f && !bSuppressed;
        if (Light->IsVisible()!=bOn) Light->SetVisibility(bOn);
        if (bOn && Light->Intensity!=Fixture.PeakCandela*Gain) Light->SetIntensity(Fixture.PeakCandela*Gain);
        const bool bShadow=bOn && (bTraced || (Distance<9.f && Policy::MayShadow(Fixture.ShadowOrdinal,false)));
        if (Light->CastShadows!=bShadow) Light->SetCastShadows(bShadow);
    }
}

bool FState::HasDomeAChannels() const
{
    int32 Count=0;
    for (const auto& Fixture:Lamps)
        if (FrontRoomsStructuresSP6DomeBFixtures::Source::ASoffit(Fixture.Source.ordinal) &&
            Fixture.Light.IsValid() && Fixture.Housing.IsValid() && Fixture.Lens.IsValid()) ++Count;
    return Count==2;
}

void FState::SetDomeAEnabled(bool bOn)
{
    if (bDomeAEnabled==bOn) return;
    bDomeAEnabled=bOn;
    BudgetClock={};
    for (auto& Fixture:Lamps)
    {
        if (!FrontRoomsStructuresSP6DomeBFixtures::Source::ASoffit(Fixture.Source.ordinal)) continue;
        if (auto* Light=Fixture.Light.Get())
        {
            const bool bRestore=bOn && Fixture.Budget>.001f;
            Light->SetVisibility(bRestore);
            if (bRestore) Light->SetIntensity(Fixture.PeakCandela*Fixture.Budget);
        }
        if (auto* Body=Fixture.Housing.Get()) Body->SetVisibility(bOn);
        if (auto* Lens=Fixture.Lens.Get()) Lens->SetVisibility(bOn);
    }
}

void FState::Reset()
{
    for (const auto& Weak:Parts)
        if (auto* Part=Weak.Get())
        {
            if (auto* Owner=Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    Lamps.Reset();
    Parts.Reset();
    BudgetClock={};
    bTicked=false;
    bDomeAEnabled=true;
}

#if WITH_EDITOR
bool GenerateGlobeGlass()
{
    const FString Path=FPackageName::ObjectPathToPackageName(FString(GlobePath));
    UPackage* Package=CreatePackage(*Path);
    auto* Material=LoadObject<UMaterial>(nullptr,GlobePath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    const bool bNew=!Material;
    if (bNew) Material=NewObject<UMaterial>(Package,FName(TEXT("M_SP6_C9GlobeGlass")),RF_Public|RF_Standalone|RF_Transactional);
    if (!Material) return false;
    Material->PreEditChange(nullptr);
    Material->SetShadingModel(MSM_DefaultLit);
    Material->GetExpressionCollection().Empty();
    auto* Base=NewObject<UMaterialExpressionConstant3Vector>(Material,NAME_None,RF_Transactional);
    Base->Material=Material;
    Base->Constant=FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.9f,.92f,.92f));
    Material->GetExpressionCollection().AddExpression(Base);
    auto* Data=Material->GetEditorOnlyData();
    Data->BaseColor.Connect(0,Base);
    Data->Roughness.UseConstant=true;
    Data->Roughness.Constant=.2f; // Original Lit globe glass, smoothness .8.
    Data->Metallic.UseConstant=true;
    Data->Metallic.Constant=0.f;
    Material->PostEditChange();
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();
    const FString Filename=FPackageName::LongPackageNameToFilename(Path,FPackageName::GetAssetPackageExtension());
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    return UPackage::SavePackage(Package,Material,*Filename,Args);
}
#endif
}

#if WITH_DEV_AUTOMATION_TESTS
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6DryFixturesTest,"FrontRooms.Structures.SP6.DryFixtures",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6DryFixturesTest::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresSP6DryFixtures;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("SP6 fixture world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Source district owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FState Fixtures;
    if (!TestTrue(TEXT("Build actual native Corridor, C9 ceiling, Weir and Dome A fixtures"),Fixtures.Build(*Owner,*Root,true,40)))
    {
        AddError(Fixtures.GetError());
        return false;
    }
    auto Lamps=Fixtures.Fixtures();
    if (!TestEqual(TEXT("23 source direct lights with no stand-in for excluded WallBoxes or niches"),Lamps.Num(),23)) return false;
    bool bGood=true;
    const int32 Ordinals[]{0,1,2,20,22,23,24,38,39,43,44,45,46,47,48,49,50,51,52,53,54,55,56};
    for (int32 I=0;I<Lamps.Num();++I)
    {
        const auto& Lamp=Lamps[I];
        auto* Light=Lamp.Light.Get();
        if (!TestNotNull(TEXT("Real native light component"),Light)) return false;
        bGood&=TestTrue(TEXT("Source fixture ordinal, location, range and actual emitter offset survive"),
            Lamp.ShadowOrdinal==Ordinals[I]+40 &&
            Light->GetRelativeLocation().Equals(Axes(Lamp.Source.mount)*100.+Axes(Lamp.Source.aim).GetSafeNormal()*5.,.02) &&
            FMath::IsNearlyEqual(Light->AttenuationRadius,Lamp.Source.range*100.f) &&
            Light->IntensityUnits==ELightUnits::Candelas);
        if (auto* Spot=Cast<USpotLightComponent>(Light))
            bGood&=TestTrue(TEXT("Unity full cone maps to Unreal half cone"),
                FMath::IsNearlyEqual(Spot->OuterConeAngle,Lamp.Source.outer*.5f) &&
                FMath::IsNearlyEqual(Spot->InnerConeAngle,Lamp.Source.inner*.5f));
        else bGood&=TestEqual(TEXT("Only the original C9 ceiling globe has a point light"),I,3);
        if (I<22)
        {
            const auto* Body=Lamp.Housing.Get();
            const auto* Lens=Lamp.Lens.Get();
            const FName Expected=I==3?TEXT("M_SP6_C9GlobeGlass"):TEXT("M_Prop_StainlessSatin");
            FLinearColor Emission;
            bGood&=TestTrue(TEXT("Real authored primitive dimensions, steel/glass and emissive lens are render-only"),
                Body && Lens && Body->GetMaterial(0)->GetFName()==Expected &&
                Body->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Lens->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                Lens->GetMaterial(0)->GetVectorParameterValue(FMaterialParameterInfo(FName(FrontRoomsDoorLeakMaterial::ColorParameter)),Emission) &&
                Emission.Equals(FrontRoomsLampLens::LinearPropertyBlockEmission(Color(Lamp.Source.emission)),.0001f));
        }
    }
    bGood&=TestTrue(TEXT("The original unbodied oculus lamp stays in its 7.05 m lightwell"),
        !Lamps.Last().Housing.IsValid() && !Lamps.Last().Lens.IsValid() &&
        Lamps.Last().Light->GetRelativeLocation().Equals(FVector(4350.,150.,705.),.02));
    const FVector Far(10000.,10000.,3000.);
    Fixtures.Tick(.11f,Far);
    bGood&=TestTrue(TEXT("The default A oculus is a view lamp; corridor fixtures obey district budget"),
        Lamps.Last().Light->IsVisible() && !Lamps[0].Light->IsVisible());
    Fixtures.Tick(0.f,Far,true,true);
    bGood&=TestTrue(TEXT("Source probe view can request the whole district's direct emitters"),Lamps[0].Light->IsVisible());
    Fixtures.Tick(0.f,Far,false);
    bGood&=TestFalse(TEXT("Leaving the district retires even the view lamp"),Lamps.Last().Light->IsVisible());
    auto PastLight=Lamps[0].Light;
    if (!TestTrue(TEXT("Dome-only preview keeps original offsets and avoids missing approach geometry"),Fixtures.Build(*Owner,*Root,false,40))) return false;
    Lamps=Fixtures.Fixtures();
    bGood&=TestTrue(TEXT("Dome-only has the original 16 lamps and replaced prior components"),
        Lamps.Num()==16 && Lamps[0].ShadowOrdinal==78 &&
        (!PastLight.IsValid() || !PastLight->IsRegistered()) && Root->IsRegistered());
    return bGood;
}
#endif
