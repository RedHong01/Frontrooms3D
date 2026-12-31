#include "FrontRoomsStructuresSP6PoolFixtures.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresDryHidSession.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6CasbahLamps.hpp"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsStructuresSP6DomeBFixtures.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsTracedLight.h"
#include "Algo/Count.h"
#include "CollisionQueryParams.h"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"

namespace FrontRoomsStructuresSP6PoolFixtures
{
namespace
{
    namespace Special = FrontRoomsLampSpecialMaterials;
    using frontrooms::migration::ModuleLamp;
    constexpr auto GlowPart=Special::EPart::WallBoxGlow;
    constexpr float CandelaPerSource=FrontRoomsPhotometry::CandelaPerUnityIntensity;
    const FName LensParameter(TEXT("TitleLensEmission"));
    const FLinearColor BoxTint(.90f,.97f,1.f), FillTint(.92f,.98f,1.f);

    FVector Mapped(Source::Vec3 V) { return FVector(V.z,V.x,V.y); }
    FVector Cm(Source::Vec3 V) { return Mapped(V)*100.; }
    Source::Vec3 SourceVec(FVector V) { return {float(V.Y),float(V.Z),float(V.X)}; }
    FLinearColor Color(const Hid::Color& C) { return FLinearColor(C[0],C[1],C[2]); }

    class FShellTrace
    {
    public:
        FShellTrace(AActor& Owner,const USceneComponent& Root)
            : LocalToWorld(Root.GetComponentTransform())
        {
            TInlineComponentArray<UPrimitiveComponent*> Parts(&Owner);
            for (auto* Part:Parts)
                if (Part->IsRegistered() && Part->IsQueryCollisionEnabled() && Part->IsAttachedTo(&Root))
                    Colliders.Add(Part);
        }

        std::optional<Source::RayHit> operator()(Source::Vec3 P,Source::Vec3 Direction,float Length) const
        {
            const FVector A=LocalToWorld.TransformPosition(Cm(P));
            const FVector B=LocalToWorld.TransformPosition(Cm(P+Direction*Length));
            const FBox Segment(A.ComponentMin(B),A.ComponentMax(B));
            const FCollisionQueryParams Parameters(SCENE_QUERY_STAT(SP6PoolFixtureFit),false);
            const auto Near=Segment.ExpandBy(.001);
            std::optional<Source::RayHit> Closest;
            for (auto* Part:Colliders)
            {
                if (!Part->Bounds.GetBox().Intersect(Near)) continue;
                FHitResult Hit;
                if (!Part->LineTraceComponent(Hit,A,B,Parameters) || Hit.bStartPenetrating) continue;
                const float Distance=Hit.Distance*.01f;
                if (Closest && Distance>=Closest->distance) continue;
                const FVector Local=LocalToWorld.InverseTransformPosition(Hit.ImpactPoint)*.01;
                const FVector Normal=LocalToWorld.InverseTransformVectorNoScale(Hit.ImpactNormal);
                Closest=Source::RayHit{SourceVec(Local),SourceVec(Normal),Distance};
            }
            return Closest;
        }

    private:
        FTransform LocalToWorld;
        TArray<UPrimitiveComponent*> Colliders;
    };

    template<class T>
    T* LoadNamed(const FString& Folder,const FString& Name)
    {
        const FString Path=FString::Printf(TEXT("%s%s.%s"),*Folder,*Name,*Name);
        return LoadObject<T>(nullptr,*Path,nullptr,LOAD_NoWarn|LOAD_Quiet);
    }

    int32 MaterialSlot(const UStaticMesh& Mesh,FName Name)
    {
        const auto& Slots=Mesh.GetStaticMaterials();
        const int32 Slot=Slots.IndexOfByPredicate([Name](const FStaticMaterial& Material)
        {
#if WITH_EDITORONLY_DATA
            if (Material.ImportedMaterialSlotName==Name) return true;
#endif
            return Material.MaterialSlotName==Name;
        });
        return Slot==INDEX_NONE && Slots.Num()==1?0:Slot;
    }

    struct FKit
    {
        UStaticMesh* Housing=nullptr;
        UStaticMesh* Lens=nullptr;
        UMaterialInterface* Material=nullptr;
        int32 Slot=INDEX_NONE;
        bool IsReady() const { return Housing && Lens && Material && Slot!=INDEX_NONE; }
    };

    FKit BindKit(const TCHAR* Folder,const TCHAR* Stem)
    {
        const FString KitRoot=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/%s/Models/%s/"),Folder,Stem);
        const FString Name=FString(Stem)+TEXT("_Lens");
        auto* Lens=LoadNamed<UStaticMesh>(KitRoot,Name);
        return {LoadNamed<UStaticMesh>(KitRoot,FString(Stem)+TEXT("_Housing_L0")),Lens,
            LoadNamed<UMaterialInterface>(TEXT("/Game/FrontRooms/UnityImported/TitleLenses/"),TEXT("M_TitleLens_")+Name),
            Lens?MaterialSlot(*Lens,FName(*Name)):INDEX_NONE};
    }

    float Drift(Source::Vec3 Local)
    {
        const auto P=Local+frontrooms::migration::sp6_dome::Site;
        uint32 Hash=Policy::LampSeed(0,{P.x,P.y,P.z});
        Hash^=Hash>>13;
        Hash*=0x5bd1e995u;
        Hash^=Hash>>15;
        return float(Hash&0xffffu)/32767.5f-1.f;
    }

    ModuleLamp RollWall(Source::Vec3 Local)
    {
        const uint32 Seed=Policy::LampSeed(6,{Local.x,Local.y,Local.z})^1013904223u;
        auto Rng=frontrooms::migration::MapHash::Mix(Seed^0x51ed27u)|1u;
        return frontrooms::migration::lamps::AutoMode(frontrooms::migration::lamps::Rand(Rng),1);
    }

    void WriteLens(UMaterialInstanceDynamic* Material,FLinearColor Drive)
    {
        if (Material) Material->SetVectorParameterValue(LensParameter,FrontRoomsLampLens::LinearPropertyBlockEmission(Drive));
    }

    void PublishArc(FFixture& Lamp,const Hid::HidOutput& Sample)
    {
        Lamp.Output=Sample;
        const auto Tint=Lamp.Tint*Color(Sample.tint);
        if (auto* Light=Lamp.Light.Get()) Light->SetLightColor(Tint,false);
        const auto Emission=Tint*(1.65f*Sample.level);
        WriteLens(Lamp.LensDrive.Get(),Emission);
        if (auto* Glow=Lamp.GlowDrive.Get())
            Special::SetGlowDrive(*Glow,GlowPart,FrontRoomsLampLens::LinearPropertyBlockEmission(Emission));
    }
}

FState::~FState() { Reset(); }

bool FState::Build(AActor& Owner,USceneComponent& Root,bool bWithApproach,int32 FirstShadowOrdinal,bool bWithCasbah)
{
    Reset();
    Error.Reset();
    if (!Root.IsRegistered() || Root.GetOwner()!=&Owner)
    {
        Error=TEXT("SP6 pool fixture fitting requires the registered district-owned dry shell.");
        return false;
    }

    const FShellTrace Trace(Owner,Root);
    TArray<const Source::Wall*> RequestedWalls;
    TArray<Source::FittedWall> Walls;
    bool bNeedGlow=false;
    const auto AddWall=[&](const Source::Wall& Wall)
    {
        RequestedWalls.Add(&Wall);
        const auto Fit=Source::FitWall(Wall,Trace);
        Walls.Add(Fit);
        bNeedGlow|=Fit.flat;
    };
    for (const auto& Wall:Source::Walls)
        if (bWithApproach || Wall.dome) AddWall(Wall);
    if (bWithApproach && bWithCasbah)
        for (const auto& Wall:frontrooms::migration::sp6_casbah::Walls) AddWall(Wall);

    TArray<const Source::Fill*> RequestedFills;
    TArray<Source::FittedFill> Fills;
    bool bNeedFlush=false;
    const auto AddFill=[&](const Source::Fill& Fill)
    {
        RequestedFills.Add(&Fill);
        const auto Fit=Source::FitFill(Fill,std::span(Walls.GetData(),Walls.Num()),Trace);
        Fills.Add(Fit);
        bNeedFlush|=Fit.kind==Source::FillKind::Flush;
    };
    if (bWithApproach)
        for (const auto& Fill:Source::Fills) AddFill(Fill);
    if (bWithApproach && bWithCasbah)
        for (const auto& Fill:frontrooms::migration::sp6_casbah::Fills) AddFill(Fill);

    const auto BoxKit=BindKit(TEXT("WallBox"),TEXT("ZL_WALLBOX"));
    const auto FlushKit=bNeedFlush?BindKit(TEXT("Flush"),TEXT("ZL_FLUSH")):FKit{};
    auto* GlowMesh=bNeedGlow?Special::LoadMesh(GlowPart):nullptr;
    auto* GlowMaterial=bNeedGlow?Special::LoadMaterial(GlowPart):nullptr;
    const int32 GlowSlot=GlowMesh?Special::FindSlot(*GlowMesh,GlowPart):INDEX_NONE;
    if (!BoxKit.IsReady() || (bNeedFlush && !FlushKit.IsReady()) ||
        (bNeedGlow && (GlowSlot==INDEX_NONE || !GlowMaterial)))
    {
        Error=TEXT("SP6 dry rig needs the original P1-A and, where fitted, the ZL_FLUSH and ceiling glow packages.");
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
    const auto Mesh=[&](UStaticMesh& Shape,FVector At,FQuat Rotation,FVector Scale=FVector::OneVector)
    {
        auto* Part=Attach.template operator()<UStaticMeshComponent>(At,Rotation,Scale);
        Part->SetStaticMesh(&Shape);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(false);
        return Part;
    };
    const auto Mount=[&](FFixture& Lamp,const FKit& Kit,FVector At,FQuat Rotation)
    {
        Lamp.Housing=Mesh(*Kit.Housing,At,Rotation);
        Lamp.Housing->RegisterComponent();
        Lamp.Lens=Mesh(*Kit.Lens,At,Rotation);
        Lamp.LensDrive=Lamp.Lens->CreateDynamicMaterialInstance(Kit.Slot,Kit.Material);
        Lamp.Lens->RegisterComponent();
        FLinearColor Existing;
        return Lamp.LensDrive.IsValid() && Lamp.LensDrive->GetVectorParameterValue(FMaterialParameterInfo(LensParameter),Existing);
    };
    const auto Spot=[&](FFixture& Lamp,FVector At,FVector Aim,float Outer,float Inner,float Intensity,float Range)
    {
        auto* Light=Attach.template operator()<UFrontRoomsPanelLightComponent>(At,Aim.Rotation().Quaternion());
        Lamp.Light=Light;
        // A wall box throws its light up past its lens, so that one stays a plain spot.
        if (const auto* Seen=Lamp.Lens.Get(); Seen && !Lamp.bWallBox)
            Light->SetLens(Seen->GetStaticMesh()->GetBoundingBox().TransformBy(Seen->GetRelativeTransform()));
        Lamp.Peak=Intensity*CandelaPerSource;
        Light->SetIntensityUnits(ELightUnits::Candelas);
        Light->SetUseInverseSquaredFalloff(true);
        Light->SetAttenuationRadius(Range*100.f);
        Light->SetOuterConeAngle(Outer*.5f);
        Light->SetInnerConeAngle(Inner*.5f);
        Light->SetIntensity(Lamp.Peak);
        Light->SetLightColor(Lamp.Tint,false);
        Light->SetCastShadows(false);
        Light->RegisterComponent();
    };

    bool bReady=true;
    const FVector Up=FVector::UpVector;
    Lamps.Reserve(Walls.Num()+Fills.Num());
    for (int32 I=0;I<Walls.Num();++I)
    {
        const auto& Request=*RequestedWalls[I];
        const auto& Fit=Walls[I];
        auto& Lamp=Lamps.AddDefaulted_GetRef();
        Lamp.bWallBox=true;
        Lamp.bView=Request.view;
        Lamp.bNoShadow=true;
        Lamp.SourceOrdinal=Request.ordinal;
        Lamp.ShadowOrdinal=FirstShadowOrdinal+Request.ordinal;
        Lamp.Wall=Fit;
        Lamp.Tint=BoxTint;
        Lamp.Arc=Hid::Lit(Drift(Request.mount));
        const int32 Room=Source::RoomAt(Fit.face+Fit.inward*.5f);
        const int32 Mates=Room<0?0:Algo::CountIf(Walls,[Room](const Source::FittedWall& Other)
        {
            return Source::RoomAt(Other.face+Other.inward*.5f)==Room;
        });
        Lamp.Mode=Mates>0 && Mates<3?ModuleLamp::Steady:RollWall(Request.mount);
        const FVector Inward=Mapped(Fit.inward), MountPoint=Cm(Fit.face);
        const auto Rotation=FRotationMatrix::MakeFromXZ(Inward,Up).ToQuat();
        bReady&=Mount(Lamp,BoxKit,MountPoint,Rotation);
        if (Fit.flat)
        {
            const double Scale=2.4*Fit.rise;
            const FVector At=MountPoint+Up*(Fit.rise*100.-.2);
            Lamp.Glow=Mesh(*GlowMesh,At,Rotation,FVector(Scale,Scale,1.));
            Lamp.Glow->SetTranslucentSortPriority(-10);
            Lamp.GlowDrive=Lamp.Glow->CreateDynamicMaterialInstance(GlowSlot,GlowMaterial);
            Lamp.Glow->RegisterComponent();
            FrontRoomsPanelLight::StandIn(*Lamp.Glow);
            bReady&=Lamp.GlowDrive.IsValid();
        }
        const FVector Aim=Source::Length(Request.aim)>1.e-3f?Mapped(Request.aim).GetSafeNormal():Inward*.5+Up*.8660254037844386;
        Spot(Lamp,MountPoint+Inward*16.+Up*22.,Aim,Request.outer,Request.inner,Request.intensity,Request.range);
        if (FrontRoomsStructuresSP6DomeBFixtures::Source::AWallBox(Lamp.SourceOrdinal))
        {
            Lamp.Light->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::ATag);
            Lamp.Housing->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::AArtTag);
            Lamp.Lens->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::AArtTag);
            if (auto* Glow=Lamp.Glow.Get()) Glow->ComponentTags.AddUnique(FrontRoomsStructuresSP6DomeBFixtures::AArtTag);
        }
    }
    for (int32 I=0;I<Fills.Num();++I)
    {
        const auto& Request=*RequestedFills[I];
        const auto& Fit=Fills[I];
        auto& Lamp=Lamps.AddDefaulted_GetRef();
        Lamp.SourceOrdinal=Request.ordinal;
        Lamp.ShadowOrdinal=FirstShadowOrdinal+Request.ordinal;
        Lamp.bView=Request.view;
        Lamp.bNoShadow=Fit.kind!=Source::FillKind::Flush;
        Lamp.Leader=Fit.leader;
        Lamp.Fill=Fit;
        Lamp.Tint=FillTint;
        if (Fit.kind==Source::FillKind::Flush)
        {
            bReady&=Mount(Lamp,FlushKit,Cm(Fit.mount),FQuat::Identity);
            WriteLens(Lamp.LensDrive.Get(),FillTint*.9f);
        }
        Spot(Lamp,Cm(Request.mount)-Up*5.,-Up,150.f,110.f,Request.intensity,Request.range);
        if (Fit.kind!=Source::FillKind::Flush) FrontRoomsPanelLight::StandIn(*Lamp.Light);
    }
    if (!bReady)
    {
        Reset();
        Error=TEXT("SP6 fitted lens parent did not expose the original HDR vector drive.");
        return false;
    }
    const FVector Start=bWithApproach?FVector(150.,450.,162.):FVector(3860.,150.,-18.);
    Tick(0.f,Root.GetComponentTransform().TransformPosition(Start));
    Clock={};
    return true;
}

void FState::Tick(float DeltaSeconds,FVector Eye,const FDrive& Drive)
{
    if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds<0.f) return;
    const bool bBudget=Clock.BudgetDue(DeltaSeconds,!bTicked || bLastCurrent!=Drive.bCurrent || bLastForce!=Drive.bForceCapture);
    bTicked=true;
    bLastCurrent=Drive.bCurrent;
    bLastForce=Drive.bForceCapture;
    const float Mains=FMath::IsFinite(Drive.PoolMains)?FMath::Clamp(Drive.PoolMains,0.f,1.f):1.f;
    const bool bTraced=FrontRoomsTracedLight::IsLive();
    for (auto& Lamp:Lamps)
    {
        auto* Light=Lamp.Light.Get();
        if (!Light) continue;
        float Distance=0.f;
        if (bBudget)
        {
            Distance=FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced);
            Lamp.Budget=Policy::Budget(Distance,Drive.bCurrent,false,Lamp.bView,Drive.bForceCapture,1.f);
        }
        const bool bFollowing=Lamp.Leader!=INDEX_NONE;
        if (Drive.bCurrent && (Lamp.bWallBox || bFollowing))
        {
            const auto Sample=Lamp.bWallBox?Hid::Advance(Lamp.Arc,Drive.bGameModes?Lamp.Mode:ModuleLamp::Steady,Mains,DeltaSeconds)
                : Lamps[Lamp.Leader].Output;
            if (FMath::Abs(Sample.level-Lamp.Output.level)>=.004f ||
                FMath::Abs(Sample.tint[0]-Lamp.Output.tint[0])+FMath::Abs(Sample.tint[1]-Lamp.Output.tint[1])+
                FMath::Abs(Sample.tint[2]-Lamp.Output.tint[2])>=.006f)
                PublishArc(Lamp,Sample);
        }
        const float Level=Lamp.Budget*((Lamp.bWallBox || bFollowing)?Lamp.Output.level:1.f);
        const bool bSuppressed=!bDomeAEnabled && FrontRoomsStructuresSP6DomeBFixtures::Source::AWallBox(Lamp.SourceOrdinal);
        const bool bLit=Level>.001f && !bSuppressed;
        if (Light->IsVisible()!=bLit) Light->SetVisibility(bLit);
        if (bLit && Lamp.Peak*Level!=Light->Intensity) Light->SetIntensity(Lamp.Peak*Level);
        if (bBudget)
        {
            const bool bShadow=bLit && (bTraced || (!Lamp.bNoShadow && Distance<9.f && Policy::MayShadow(Lamp.ShadowOrdinal,false)));
            if (Light->CastShadows!=bShadow) Light->SetCastShadows(bShadow);
        }
    }
}

void FState::SaveWallArcs(UFrontRoomsStructuresDryHidSession& Session,const UWorld& World) const
{
    constexpr auto District=FrontRoomsGalleryDryHid::District::PoolTerrain;
    for (const auto& Lamp:Lamps)
        if (Lamp.bWallBox) Session.SaveLamp(World,District,{uint32(Lamp.SourceOrdinal)},{Lamp.Arc,Lamp.Output});
}

void FState::RestoreWallArcs(UFrontRoomsStructuresDryHidSession& Session,const UWorld& World)
{
    constexpr auto District=FrontRoomsGalleryDryHid::District::PoolTerrain;
    for (auto& Lamp:Lamps)
    {
        if (Lamp.bWallBox)
        {
            if (const auto Snapshot=Session.RestoreLamp(World,District,{uint32(Lamp.SourceOrdinal)}))
            {
                Lamp.Arc=Snapshot->arc;
                PublishArc(Lamp,Snapshot->published);
            }
        }
        else if (Lamp.Leader!=INDEX_NONE)
            PublishArc(Lamp,Lamps[Lamp.Leader].Output);
    }
}

void FState::RestartWallArcs()
{
    for (auto& Lamp:Lamps)
        if (Lamp.bWallBox) Lamp.Arc=Hid::Lit(Lamp.Arc.drift);
}

bool FState::HasDomeAChannels() const
{
    int32 Count=0;
    for (const auto& Fixture:Lamps)
        if (FrontRoomsStructuresSP6DomeBFixtures::Source::AWallBox(Fixture.SourceOrdinal) &&
            Fixture.Light.IsValid() && Fixture.Housing.IsValid() && Fixture.Lens.IsValid()) ++Count;
    return Count==2;
}

void FState::SetDomeAEnabled(bool bOn)
{
    if (bDomeAEnabled==bOn) return;
    bDomeAEnabled=bOn;
    Clock={};
    for (auto& Fixture:Lamps)
    {
        if (!FrontRoomsStructuresSP6DomeBFixtures::Source::AWallBox(Fixture.SourceOrdinal)) continue;
        if (auto* Light=Fixture.Light.Get())
        {
            const float Level=Fixture.Budget*Fixture.Output.level;
            const bool bRestore=bOn && Level>.001f;
            Light->SetVisibility(bRestore);
            if (bRestore) Light->SetIntensity(Fixture.Peak*Level);
        }
        if (auto* Body=Fixture.Housing.Get()) Body->SetVisibility(bOn);
        if (auto* Lens=Fixture.Lens.Get()) Lens->SetVisibility(bOn);
        if (auto* Glow=Fixture.Glow.Get()) Glow->SetVisibility(bOn);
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
    Parts.Reset();
    Lamps.Reset();
    Clock={};
    bTicked=false;
    bDomeAEnabled=true;
}
}


#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsStructuresSP6Approach.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6PoolFixturesTest,"FrontRooms.Structures.SP6.PoolFixtures",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6PoolFixturesTest::RunTest(const FString&)
{
    const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
    using namespace FrontRoomsStructuresSP6PoolFixtures;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("SP6 native fitting world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("SP6 geometry owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Root->SetMobility(EComponentMobility::Static);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    if (!TestTrue(TEXT("Mount the already verified original dry approach collision"),FrontRoomsStructuresSP6Approach::Mount(*Owner,*Root)))
        return false;
    TInlineComponentArray<UBoxComponent*> ApproachParts(Owner);
    int32 AttachedShapes=0;
    for (const auto* Part:ApproachParts)
        if (Part->IsRegistered() && Part->IsAttachedTo(Root) && Part->IsQueryCollisionEnabled()) ++AttachedShapes;
    if (!TestEqual(TEXT("All original approach shapes are actually attached as query collision"),AttachedShapes,812)) return false;
    // These are the same registered collision primitives used by the live Dome mode.
    const auto DomeShell=frontrooms::migration::sp6_dome::Build();
    for (const auto& Shape:DomeShell.collisionBoxes)
    {
        auto* Component=NewObject<UBoxComponent>(Owner);
        Owner->AddInstanceComponent(Component);
        Component->SetMobility(EComponentMobility::Static);
        Component->SetupAttachment(Root);
        Component->SetRelativeTransform(FTransform(FRotationMatrix::MakeFromXZ(Mapped(Shape.forward),Mapped(Shape.up)).ToQuat(),
            Cm(Shape.centre)));
        Component->InitBoxExtent(FVector(Shape.size.z,Shape.size.x,Shape.size.y)*50.);
        Component->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Component->RegisterComponent();
    }

    auto* Foreign=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Foreign actor in the source wall ray"),Foreign)) return false;
    auto* Intruder=NewObject<UBoxComponent>(Foreign);
    Foreign->AddInstanceComponent(Intruder);
    Foreign->SetRootComponent(Intruder);
    Intruder->InitBoxExtent(FVector(10.,3.,10.));
    Intruder->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    Intruder->RegisterComponent();
    Intruder->SetWorldLocation(FVector(1050.,1155.,340.));

    FState Fixtures;
    if (!TestTrue(TEXT("Actual named P1-A assets fit the existing SP6 shell"),Fixtures.Build(*Owner,*Root,true,40)))
    {
        AddError(Fixtures.GetError());
        return false;
    }
    const auto Lamps=Fixtures.Fixtures();
    if (!TestEqual(TEXT("14 physical WallBoxes and 8 original down-fills"),Lamps.Num(),22)) return false;
    bool bGood=true;
    int32 Glows=0;
    const int32 WallOrdinals[]{3,4,5,6,11,12,13,28,29,30,31,32,36,37};
    for (int32 I=0;I<14;++I)
    {
        const auto& Lamp=Lamps[I];
        const bool bDome=I>=12;
        bGood&=TestTrue(TEXT("A fitted P1-A source body and glass are real mesh components with original no-shadow light"),
            Lamp.bWallBox && Lamp.SourceOrdinal==WallOrdinals[I] && Lamp.ShadowOrdinal==40+WallOrdinals[I] &&
            Lamp.Housing.IsValid() && Lamp.Lens.IsValid() && Lamp.Light.IsValid() &&
            Lamp.Housing->GetStaticMesh()->GetFName()==TEXT("ZL_WALLBOX_Housing_L0") &&
            Lamp.Lens->GetStaticMesh()->GetFName()==TEXT("ZL_WALLBOX_Lens") &&
            Lamp.Housing->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
            !Lamp.Light->CastShadows && (!bDome || (!Lamp.Glow.IsValid() && Lamp.Mode==frontrooms::migration::ModuleLamp::Steady)));
        Glows+=Lamp.Glow.IsValid()?1:0;
    }
    bGood&=TestEqual(TEXT("Eleven patches have compatible flat source ceilings on this route"),Glows,11);
    bGood&=TestTrue(TEXT("Beach Hall's wall fixture is flush with the real east wall, ignoring a closer foreign collider"),
        Lamps[0].Wall.foundWall && FMath::IsNearlyEqual(Lamps[0].Wall.face.x,11.85f,.001f) &&
        Lamps[0].Light.IsValid() && Lamps[0].Light->GetRelativeLocation().Equals(FVector(1050.,1169.,362.),.08));
    const int32 FillOrdinals[]{7,8,14,15,16,33,34,35};
    const int32 Followers[]{3,4,11,13,12,31,31,32};
    for (int32 I=0;I<8;++I)
    {
        const auto& Lamp=Lamps[I+14];
        bGood&=TestTrue(TEXT("The source same-lid relationship drives a real fill with no visible stand-in"),
            Lamp.SourceOrdinal==FillOrdinals[I] && Lamp.ShadowOrdinal==40+FillOrdinals[I] &&
            Lamp.Fill.kind==Source::FillKind::Follow && Lamp.Leader>=0 && Lamps[Lamp.Leader].SourceOrdinal==Followers[I] &&
            Lamp.Light.IsValid() && !Lamp.Light->CastShadows && !Lamp.Lens.IsValid());
    }
    if (!bGood) return false;

    FDrive Drive;
    Drive.bGameModes=false;
    const auto Eye=FVector(1050.,750.,250.);
    Fixtures.Tick(.1f,Eye,Drive);
    const float Before=Lamps[14].Light->Intensity;
    Drive.PoolMains=.5f;
    Fixtures.Tick(.1f,Eye,Drive);
    bGood&=TestTrue(TEXT("Mains below source restrike threshold switches a real leader and fill to matching quartz level"),
        Before>0.f && FMath::IsNearlyEqual(Lamps[0].Output.level,.15f,.001f) &&
        FMath::IsNearlyEqual(Lamps[14].Light->Intensity,Before*.15f,.02f));
    Drive.bCurrent=false;
    Fixtures.Tick(0.f,Eye,Drive);
    bGood&=TestFalse(TEXT("The district's former view fixture shuts off outside its room set"),Lamps[0].Light->IsVisible());

    const auto Hit=[](Source::Vec3 Origin,Source::Vec3,float) -> std::optional<Source::RayHit>
    {
        return Source::RayHit{{Origin.x,5.4f,Origin.z},{0.f,-1.f,0.f},5.4f-Origin.y};
    };
    bGood&=TestTrue(TEXT("An independently proved fallback retains a mount when a real lid is available and no box fits"),
        Source::FitFill(Source::Fills[0],{},Hit).kind==Source::FillKind::Flush);
    const auto Miss=[](Source::Vec3,Source::Vec3,float)->std::optional<Source::RayHit>{return std::nullopt;};
    bGood&=TestTrue(TEXT("A missing lid keeps only the original downward light"),
        Source::FitFill(Source::Fills[0],{},Miss).kind==Source::FillKind::Bare);
    const auto Prior=Lamps[0].Housing;
    if (!TestTrue(TEXT("Rebuild the original Dome-only hosted fixture set"),Fixtures.Build(*Owner,*Root,false,40))) return false;
    const auto DomeOnly=Fixtures.Fixtures();
    bGood&=TestTrue(TEXT("Dome-only retains source order and tears down only previous hardware"),
        DomeOnly.Num()==2 && DomeOnly[0].SourceOrdinal==36 && Root->IsRegistered() &&
        (!Prior.IsValid() || !Prior->IsRegistered()));
    return bGood;
}
#endif
