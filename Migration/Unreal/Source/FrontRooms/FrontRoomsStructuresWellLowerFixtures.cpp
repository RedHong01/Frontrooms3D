#include "FrontRoomsStructuresWellLowerFixtures.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresDryHidSession.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsTracedLight.h"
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

namespace FrontRoomsStructuresWellLowerFixtures
{
namespace
{
    namespace Special = FrontRoomsLampSpecialMaterials;
    using Well::LampKind;
    using frontrooms::migration::ModuleLamp;

    using FrontRoomsPhotometry::CandelaPerUnityIntensity;
    constexpr int32 B3Ordinal = 15, HallOrdinal = B3Ordinal + 17 + 23 + 53;
    const FName LensParameter(TEXT("TitleLensEmission"));
    const FLinearColor BoxTint(.90f,.97f,1.f), FillTint(.92f,.98f,1.f), RunTint(.93f,.97f,1.f);
    const FLinearColor RedBounce(.40f,.045f,.05f);

    FVector Cm(Well::Point P) { return 100. * FVector(P.north,P.east,P.up); }
    FLinearColor Color(Well::Point P) { return FLinearColor(P.east,P.up,P.north); }
    FLinearColor Color(const Hid::Color& P) { return FLinearColor(P[0],P[1],P[2]); }

    template<class T> T* LoadNamed(const FString& Folder,const FString& Name)
    {
        return LoadObject<T>(nullptr,*FString::Printf(TEXT("%s%s.%s"),*Folder,*Name,*Name),nullptr,LOAD_NoWarn|LOAD_Quiet);
    }

    struct FKit
    {
        UStaticMesh* Housing = nullptr;
        UStaticMesh* Lens = nullptr;
        UMaterialInterface* DrivenLens = nullptr;
        int32 LensSlot = INDEX_NONE;
        bool IsReady() const { return Housing && Lens && DrivenLens && LensSlot != INDEX_NONE; }
    };

    int32 FindLensSlot(const UStaticMesh& Mesh,FName Name)
    {
        const auto& Slots=Mesh.GetStaticMaterials();
        const int32 Slot=Slots.IndexOfByPredicate([&](const FStaticMaterial& Material)
        {
#if WITH_EDITORONLY_DATA
            if(Material.ImportedMaterialSlotName==Name)return true;
#endif
            return Material.MaterialSlotName==Name;
        });
        return Slot==INDEX_NONE && Slots.Num()==1?0:Slot;
    }

    UMaterialInterface* DrivenLens(const FString& Name)
    {
        return LoadNamed<UMaterialInterface>(TEXT("/Game/FrontRooms/UnityImported/TitleLenses/"),TEXT("M_TitleLens_")+Name);
    }

    FString KitFolder(const TCHAR* Family,const TCHAR* Key)
    {
        return FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/%s/Models/%s/"),Family,Key);
    }

    FKit ReadKit(const TCHAR* Family,const TCHAR* Key)
    {
        const FString Folder=KitFolder(Family,Key);
        const FString Stem(Key);
        const FString LensName=Stem+TEXT("_Lens");
        auto* Lens=LoadNamed<UStaticMesh>(Folder,LensName);
        return {LoadNamed<UStaticMesh>(Folder,Stem+TEXT("_Housing_L0")),Lens,DrivenLens(LensName),
            Lens?FindLensSlot(*Lens,FName(*LensName)):INDEX_NONE};
    }

    class FShellRay
    {
    public:
        FShellRay(AActor& Owner,const USceneComponent& Root)
            : LocalToWorld(Root.GetComponentTransform())
        {
            TInlineComponentArray<UPrimitiveComponent*> Parts(&Owner);
            for (auto* Part:Parts)
                if (Part->IsRegistered() && Part->IsQueryCollisionEnabled() && Part->IsAttachedTo(&Root))
                    Colliders.Add(Part);
        }

        bool Hit(FVector Start,FVector Direction,double Length,FVector& Point,FVector* Normal=nullptr) const
        {
            const FVector A=LocalToWorld.TransformPosition(Start);
            const FVector B=LocalToWorld.TransformPosition(Start+Direction*Length);
            const FBox Segment(A.ComponentMin(B),A.ComponentMax(B));
            const FCollisionQueryParams Params(SCENE_QUERY_STAT(SP2LowerFixtureFit),false);
            float Closest=TNumericLimits<float>::Max();
            for (auto* Part:Colliders)
            {
                const FBox Bounds=Part->Bounds.GetBox();
                if (!Bounds.Intersect(Segment.ExpandBy(.001))) continue;
                FHitResult Result;
                if (!Part->LineTraceComponent(Result,A,B,Params) || Result.bStartPenetrating || Result.Distance>=Closest) continue;
                Closest=Result.Distance;
                Point=LocalToWorld.InverseTransformPosition(Result.ImpactPoint);
                if (Normal) *Normal=LocalToWorld.InverseTransformVectorNoScale(Result.ImpactNormal);
            }
            return Closest<TNumericLimits<float>::Max();
        }

        bool Blocked(FVector A,FVector B) const
        {
            const FVector Path=B-A;
            const double Length=Path.Length();
            FVector HitPoint;
            return Length>.01 && Hit(A,Path/Length,Length,HitPoint);
        }

    private:
        FTransform LocalToWorld;
        TArray<UPrimitiveComponent*> Colliders;
    };

    // FrontRoomsStructuresPoolLamps.PlaceWallBox / Bind / PlaceFlush.
    struct FBoxFit
    {
        FVector Face, Inward;
        double Throw = 0.;
        double LidTop = -TNumericLimits<double>::Max();
        bool bFlat = false;
        bool bFace = false;
    };

    FBoxFit FindWall(const FShellRay& Shell,const Well::LampMount& Source)
    {
        FBoxFit Box{Cm(Source.position),Cm(Source.direction).GetSafeNormal()};
        const auto Up=FVector::UpVector;
        FVector Point,Normal;
        if (Shell.Hit(Box.Face+Box.Inward*60.,-Box.Inward,120.,Point,&Normal) &&
            FVector::DotProduct(Normal.GetSafeNormal2D(),Box.Inward)>.9 && FMath::Abs(Normal.Z)<.26)
        {
            Box.Face=Point;
            Box.bFace=true;
        }
        if (!Shell.Hit(Box.Face+Box.Inward*30.+Up*30.,Up,3000.,Point)) return Box;

        const double Throw=Box.Throw=Point.Z-Box.Face.Z;
        Box.LidTop=Point.Z;
        Box.bFlat=Throw>20.;
        const FVector Along=FVector::CrossProduct(Box.Inward,Up); // Source X/Z/Y is a reflected axis mapping.
        for (int32 I=0;I<5;++I)
            for (int32 J=0;J<4;++J)
            {
                const FVector At=Box.Face+Along*((I/4.-.5)*2.4*Throw)+Box.Inward*((.1+J/3.*2.1)*Throw)+Up*30.;
                if (Shell.Hit(At,Up,3000.,Point))
                {
                    if (FMath::Abs(Point.Z-Box.Face.Z-Throw)>FMath::Max(8.,.03*Throw)) Box.bFlat=false;
                    Box.LidTop=FMath::Max(Box.LidTop,Point.Z);
                }
                else Box.bFlat=false;
            }
        return Box;
    }

    bool InPoolRoom(const FVector& Local)
    {
        // SP2 BuildVolumes registers one F0 room; PlaceQueued permits 25 cm below its deck.
        return Local.X>=0. && Local.X<=2100. && Local.Y>=0. && Local.Y<=2400. &&
            Local.Z>=-25. && Local.Z<=870.;
    }

    int32 RelatedWall(const FShellRay& Shell,FVector Fill,TConstArrayView<FBoxFit> Walls)
    {
        FVector Lid;
        const auto Up=FVector::UpVector;
        if (!Shell.Hit(Fill-Up*2.,Up,400.,Lid)) return INDEX_NONE;

        const FVector From=Fill-Up*30.;
        double Best=TNumericLimits<double>::Max();
        int32 BestIndex=INDEX_NONE;
        for (int32 Index=0;Index<Walls.Num();++Index)
        {
            const auto& Box=Walls[Index];
            const double Reach=FMath::Max(Box.Throw,50.);
            const auto Along=FVector::CrossProduct(Box.Inward,Up);
            const auto Delta=Fill-Box.Face;
            const double A=FVector::DotProduct(Delta,Along), B=FVector::DotProduct(Delta,Box.Inward);
            const double Distance=FMath::Sqrt(FMath::Square(A-FMath::Clamp(A,-1.2*Reach,1.2*Reach))+
                FMath::Square(B-FMath::Clamp(B,0.,2.2*Reach)));
            if (Distance>700. || Distance>=Best ||
                (FMath::Abs(Lid.Z-Box.LidTop)>50. && FMath::Abs(Lid.Z-Box.Face.Z-Box.Throw)>50.)) continue;
            const FVector Front=Box.Face+Box.Inward*50.+Up*30.;
            const FVector Patch=Box.Face+Box.Inward*(Reach*.6)+Up*FMath::Max(Box.Throw-30.,30.);
            if (Shell.Blocked(From,Front) && Shell.Blocked(From,Patch)) continue;
            // The only pool room is this hall. The source checks mismatch only if both rooms exist.
            Best=Distance;
            BestIndex=Index;
        }
        return BestIndex;
    }

    uint32 PositionSeed(Well::Point Point,int32 District)
    {
        return Policy::LampSeed(District,{Point.east,Point.up,Point.north});
    }

    float Drift(Well::Point Position)
    {
        uint32 Hash=PositionSeed({Position.east-768.f,Position.up,Position.north-768.f},0);
        Hash^=Hash>>13;
        Hash*=0x5bd1e995u;
        Hash^=Hash>>15;
        return static_cast<float>(Hash&0xffffu)/32767.5f-1.f;
    }

    ModuleLamp WallMode(Well::Point Position)
    {
        const uint32 Seed=PositionSeed(Position,2)^1013904223u;
        uint32 Rng=frontrooms::migration::MapHash::Mix(Seed^0x51ed27u)|1u;
        return frontrooms::migration::lamps::AutoMode(frontrooms::migration::lamps::Rand(Rng),1);
    }

    Policy::Position SourceWorld(FVector Local)
    {
        return {float(Local.Y*.01)-768.f,float(Local.Z*.01),float(Local.X*.01)-768.f};
    }

    bool HasDrive(UMaterialInstanceDynamic* Material,FName Name)
    {
        FLinearColor Current;
        return Material && Material->GetVectorParameterValue(FMaterialParameterInfo(Name),Current);
    }

    void WriteLens(UMaterialInstanceDynamic* Material,FLinearColor Value,FName Param=LensParameter)
    {
        if (Material) Material->SetVectorParameterValue(Param,FrontRoomsLampLens::LinearPropertyBlockEmission(Value));
    }
}

FState::~FState() { Reset(); }

bool FState::Build(AActor& Owner,USceneComponent& DistrictRoot,int32 FirstShadowOrdinal)
{
    Reset();
    Error.Reset();
    if (!DistrictRoot.IsRegistered() || DistrictRoot.GetOwner()!=&Owner)
    {
        Error=TEXT("Register SP2 district root and dry shell before fitting its fixtures.");
        return false;
    }

    const FShellRay Ray(Owner,DistrictRoot);
    TArray<Well::LampMount> Main,Core;
    Well::EmitWellMainLamps([&](const auto& Source){ Main.Add(Source); });
    Well::EmitWellCoreLamps([&](const auto& Source){ Core.Add(Source); });
    TArray<FBoxFit> Walls;
    TArray<int32> Follow;
    TArray<TOptional<FVector>> Flush;
    for (const auto& Source:Main)
        if (Source.kind==LampKind::WallBox) Walls.Add(FindWall(Ray,Source));
    int32 PoolWallCount=0;
    for (const auto& Wall:Walls)
        PoolWallCount+=InPoolRoom(Wall.Face+Wall.Inward*50.)?1:0;
    bool bNeedsFlush=false;
    bool bNeedsGlow=false;
    for (const auto& Wall:Walls) bNeedsGlow|=Wall.bFlat;
    for (const auto& Source:Main)
    {
        if (Source.kind!=LampKind::DownFill) continue;
        const auto At=Cm(Source.position);
        const int32 Index=RelatedWall(Ray,At,MakeArrayView(Walls));
        Follow.Add(Index);
        FVector Point;
        const bool bFlush=Index==INDEX_NONE && Ray.Hit(At-FVector::UpVector*2.,FVector::UpVector,100.,Point);
        Flush.Add(bFlush?TOptional<FVector>(Point):TOptional<FVector>());
        bNeedsFlush|=bFlush;
    }

    const FKit WallKit=ReadKit(TEXT("WallBox"),TEXT("ZL_WALLBOX"));
    const FKit StripKit=ReadKit(TEXT("Strip"),TEXT("ZL_STRIP"));
    const FKit FlushKit=bNeedsFlush?ReadKit(TEXT("Flush"),TEXT("ZL_FLUSH")):FKit{};
    auto* Red=LoadNamed<UStaticMesh>(KitFolder(TEXT("Strip"),TEXT("ZL_STRIP")),TEXT("ZL_STRIP_LensRed"));
    auto* RedMaterial=DrivenLens(TEXT("ZL_STRIP_Red"));
    const int32 RedSlot=Red?FindLensSlot(*Red,FName(TEXT("ZL_STRIP_Red"))):INDEX_NONE;
    constexpr auto GlowPart=Special::EPart::WallBoxGlow;
    auto* GlowMesh=bNeedsGlow?Special::LoadMesh(GlowPart):nullptr;
    auto* GlowMaterial=bNeedsGlow?Special::LoadMaterial(GlowPart):nullptr;
    const int32 GlowSlot=GlowMesh?Special::FindSlot(*GlowMesh,GlowPart):INDEX_NONE;
    auto* Cube=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Quad=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Plane.Plane"));
    auto* Steel=LoadNamed<UMaterialInterface>(TEXT("/Game/FrontRooms/UnityImported/Materials/"),TEXT("M_Prop_StainlessSatin"));
    auto* PlainGlow=LoadObject<UMaterialInterface>(nullptr,FrontRoomsDoorLeakMaterial::ObjectPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    if (!WallKit.IsReady() || !StripKit.IsReady() || (bNeedsFlush && !FlushKit.IsReady()) ||
        RedSlot==INDEX_NONE || !RedMaterial || (bNeedsGlow && (GlowSlot==INDEX_NONE || !GlowMaterial)) ||
        !Cube || !Quad || !Steel || !PlainGlow)
    {
        Error=TEXT("SP2 lower fixtures need the authored P1-A, R-B, ZL_FLUSH driven lenses and original B3 primitive finishes.");
        return false;
    }

    const auto Attach=[&]<class T>(FVector At,FQuat Rotation,FVector Scale=FVector::OneVector)
    {
        auto* Part=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&DistrictRoot);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetRelativeTransform(FTransform(Rotation,At,Scale));
        Components.Add(Part);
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
    const auto MountKit=[&](FFixture& Lamp,const FKit& Kit,FVector At,FQuat Rotation)
    {
        Lamp.Housing=Mesh(*Kit.Housing,At,Rotation);
        Lamp.Housing->RegisterComponent();
        Lamp.Lens=Mesh(*Kit.Lens,At,Rotation);
        Lamp.LensDrive=Lamp.Lens->CreateDynamicMaterialInstance(Kit.LensSlot,Kit.DrivenLens);
        Lamp.Lens->RegisterComponent();
        return HasDrive(Lamp.LensDrive.Get(),LensParameter);
    };
    const auto Spot=[&](FFixture& Lamp,FVector At,FVector Aim,float Outer,float Inner,bool bNearBudget,
        bool bNoShadow,bool bStrip)
    {
        const bool bModed=bStrip; // Native emissive white tubes are the only AddLamp lens in this lower build.
        Lamp.PolicyState.spec={!bNearBudget,false,bNoShadow,false,bModed,1.f};
        Lamp.PolicyState.ordinal=Lamp.ShadowOrdinal;
        Lamp.PolicyState.mode=Policy::Roll(SourceWorld(At),!bModed,2);
        auto& Light=*Attach.template operator()<UFrontRoomsPanelLightComponent>(At,Aim.Rotation().Quaternion());
        Lamp.Light=&Light;
        // A wall box throws its light up past its lens, so that one stays a plain spot.
        if (const auto* Seen=Lamp.Lens.Get(); Seen && Lamp.Fit!=EFit::WallBox)
            Light.SetLens(Seen->GetStaticMesh()->GetBoundingBox().TransformBy(Seen->GetRelativeTransform()));
        Light.SetUseInverseSquaredFalloff(true);
        Light.SetIntensityUnits(ELightUnits::Candelas);
        Lamp.Peak=Lamp.Source.unityIntensity*CandelaPerUnityIntensity;
        Light.SetAttenuationRadius(Lamp.Source.range*100.f);
        Light.SetOuterConeAngle(Outer*.5f);
        Light.SetInnerConeAngle(Inner*.5f);
        Light.SetCastShadows(false);
        Light.SetIntensity(Lamp.Peak);
        Light.SetLightColor(Lamp.Tint,false);
        Light.RegisterComponent();
    };

    int32 WallIndex=0,FillIndex=0,Order=FirstShadowOrdinal+HallOrdinal;
    Fixtures.Reserve(47);
    bool bReady=true;
    const auto Up=FVector::UpVector;
    for (const auto& Source:Main)
    {
        const int32 Ordinal=Order++;
        if (Source.kind==LampKind::Basin) continue; // Original ordinals still consume their turn.
        auto& Lamp=Fixtures.AddDefaulted_GetRef();
        Lamp.Source=Source;
        Lamp.ShadowOrdinal=Ordinal;
        const auto At=Cm(Source.position);
        Lamp.LocalMount=At;
        if (Source.kind==LampKind::WallBox)
        {
            const auto& Box=Walls[WallIndex++];
            Lamp.Fit=EFit::WallBox;
            Lamp.LocalMount=Box.Face;
            Lamp.bWallFaceFound=Box.bFace;
            Lamp.bFlatLid=Box.bFlat;
            Lamp.ThrowCm=Box.Throw;
            Lamp.Tint=BoxTint;
            Lamp.AuthoredLens=BoxTint*1.65f;
            Lamp.Arc=Hid::Lit(Drift(Source.position));
            Lamp.ArcMode=InPoolRoom(Box.Face+Box.Inward*50.) && PoolWallCount<3?ModuleLamp::Steady:WallMode(Source.position);
            const auto Rotation=FRotationMatrix::MakeFromXZ(Box.Inward,Up).ToQuat();
            bReady&=MountKit(Lamp,WallKit,Box.Face,Rotation);
            if (Box.bFlat)
            {
                const auto Throw=Box.Throw;
                const double Scale=2.4*Throw*.01;
                Lamp.Glow=Mesh(*GlowMesh,Box.Face+Up*(Throw-.2),Rotation,FVector(Scale,Scale,1.));
                Lamp.Glow->SetTranslucentSortPriority(-10);
                Lamp.GlowDrive=Lamp.Glow->CreateDynamicMaterialInstance(GlowSlot,GlowMaterial);
                Lamp.Glow->RegisterComponent();
                FrontRoomsPanelLight::StandIn(*Lamp.Glow);
                bReady&=Lamp.GlowDrive.IsValid();
            }
            Spot(Lamp,Box.Face+Box.Inward*16.+Up*22.,Box.Inward*.5+Up*.8660254037844386,110.f,70.f,false,true,false);
        }
        else if (Source.kind==LampKind::DownFill)
        {
            Lamp.Tint=FillTint;
            Lamp.Leader=Follow[FillIndex];
            const auto& FlushAt=Flush[FillIndex++];
            Lamp.Fit=Lamp.Leader!=INDEX_NONE?EFit::Follow:FlushAt.IsSet()?EFit::Flush:EFit::Bare;
            if (FlushAt.IsSet())
            {
                Lamp.LocalMount=FlushAt.GetValue();
                Lamp.AuthoredLens=FillTint*.9f;
                bReady&=MountKit(Lamp,FlushKit,Lamp.LocalMount,FQuat::Identity);
                WriteLens(Lamp.LensDrive.Get(),Lamp.AuthoredLens);
            }
            Spot(Lamp,At-Up*5.,-Up,150.f,110.f,false,Lamp.Fit!=EFit::Flush,false);
            if (Lamp.Fit!=EFit::Flush) FrontRoomsPanelLight::StandIn(*Lamp.Light);
        }
        else
        {
            Lamp.Fit=EFit::Strip;
            Lamp.Tint=RunTint;
            Lamp.AuthoredLens=RunTint*2.6f;
            const auto Rotation=FRotator(0.,Source.alongEast?90.:0.,0.).Quaternion();
            bReady&=MountKit(Lamp,StripKit,At,Rotation);
            Lamp.RedTube=Mesh(*Red,At,Rotation);
            Lamp.RedDrive=Lamp.RedTube->CreateDynamicMaterialInstance(RedSlot,RedMaterial);
            Lamp.RedTube->RegisterComponent();
            bReady&=HasDrive(Lamp.RedDrive.Get(),LensParameter);
            WriteLens(Lamp.RedDrive.Get(),RedBounce);
            WriteLens(Lamp.LensDrive.Get(),Lamp.AuthoredLens);
            Spot(Lamp,At-Up*9.2,-Up,Source.outer,Source.inner,true,false,true);
        }
    }
    Order=FirstShadowOrdinal+B3Ordinal;
    for (const auto& Source:Core)
    {
        auto& Lamp=Fixtures.AddDefaulted_GetRef();
        Lamp.Fit=EFit::Core;
        Lamp.Source=Source;
        Lamp.ShadowOrdinal=Order++;
        Lamp.LocalMount=Cm(Source.position);
        Lamp.Tint=Color(Source.sourceColor);
        Lamp.AuthoredLens=Color(Source.lensEmission);
        const auto Aim=Cm(Source.direction).GetSafeNormal();
        const auto Reference=FMath::Abs(Aim.Z)>.95?FVector::ForwardVector:Up;
        const auto Rotation=FRotationMatrix::MakeFromXZ(Aim,Reference);
        const auto Size=Source.lensSize;
        Lamp.Housing=Mesh(*Cube,Lamp.LocalMount-Aim*(Size.north*50.),Rotation.ToQuat(),FVector(Size.north,Size.east,Size.up));
        Lamp.Housing->SetMaterial(0,Steel);
        Lamp.Housing->RegisterComponent();
        const auto LensRotation=FRotationMatrix::MakeFromXZ(Rotation.GetScaledAxis(EAxis::Y),Aim).ToQuat();
        Lamp.Lens=Mesh(*Quad,Lamp.LocalMount+Aim*.2,LensRotation,FVector(Size.east*.86,Size.up*.8,1.));
        Lamp.LensDrive=Lamp.Lens->CreateDynamicMaterialInstance(0,PlainGlow);
        Lamp.Lens->RegisterComponent();
        const FName Param(FrontRoomsDoorLeakMaterial::ColorParameter);
        bReady&=HasDrive(Lamp.LensDrive.Get(),Param);
        WriteLens(Lamp.LensDrive.Get(),Lamp.AuthoredLens,Param);
        Spot(Lamp,Lamp.LocalMount+Aim*5.,Aim,Source.outer,Source.inner,true,false,false);
    }
    if (!bReady)
    {
        Reset();
        Error=TEXT("An SP2 fixture material does not expose the required authored emission drive.");
        return false;
    }
    const FVector Arrival=Cm({10.5f,18.42f,8.f});
    Tick(0.f,DistrictRoot.GetComponentTransform().TransformPosition(Arrival));
    BudgetClock={};
    return true;
}

namespace
{
    void PublishArc(FFixture& Lamp,USpotLightComponent& Light,const Hid::HidOutput& Sample)
    {
        Lamp.ArcSample=Sample;
        const auto Tinted=Color(Sample.tint);
        Light.SetLightColor(Lamp.Tint*Tinted,false);
        const auto Emission=Lamp.AuthoredLens*Tinted*Sample.level;
        WriteLens(Lamp.LensDrive.Get(),Emission);
        if (auto* Glow=Lamp.GlowDrive.Get())
            Special::SetGlowDrive(*Glow,Special::EPart::WallBoxGlow,FrontRoomsLampLens::LinearPropertyBlockEmission(Emission));
    }

    void PublishDirect(const FFixture& Lamp,USpotLightComponent& Light)
    {
        const bool bHid=Lamp.Fit==EFit::WallBox || Lamp.Fit==EFit::Follow;
        const float Direct=Lamp.PolicyState.output.direct*(bHid?Lamp.ArcSample.level:1.f);
        const bool bOn=Direct>.001f;
        if (Light.IsVisible()!=bOn) Light.SetVisibility(bOn);
        if (bOn && Light.Intensity!=Lamp.Peak*Direct) Light.SetIntensity(Lamp.Peak*Direct);
        const bool bShadow=bOn && (Lamp.PolicyState.output.shadow || FrontRoomsTracedLight::IsLive());
        if (Light.CastShadows!=bShadow) Light.SetCastShadows(bShadow);
    }
}

void FState::Tick(float DeltaSeconds,FVector Eye,const FDrive& Drive)
{
    if (!FMath::IsFinite(DeltaSeconds) || DeltaSeconds<0.f) return;
    const bool bBudget=BudgetClock.BudgetDue(DeltaSeconds,
        !bHasTicked || bLastCurrent!=Drive.bCurrent || bLastForce!=Drive.bForceCapture);
    bHasTicked=true;
    bLastCurrent=Drive.bCurrent;
    bLastForce=Drive.bForceCapture;
    const float Mains=FMath::IsFinite(Drive.PoolMains)?FMath::Clamp(Drive.PoolMains,0.f,1.f):1.f;
    const bool bTraced=FrontRoomsTracedLight::IsLive();
    for (auto& Lamp:Fixtures)
    {
        auto* Light=Lamp.Light.Get();
        if (!Light) continue;
        auto& State=Lamp.PolicyState;
        if (bBudget)
            State.RefreshBudget(FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced),
                Drive.bCurrent,Drive.bForceCapture);
        const bool bWall=Lamp.Fit==EFit::WallBox;
        const bool bFollowing=Lamp.Fit==EFit::Follow;
        if (Drive.bCurrent && (bWall || bFollowing))
        {
            const auto Sample=bWall?Hid::Advance(Lamp.Arc,Drive.bGameModes?Lamp.ArcMode:ModuleLamp::Steady,Mains,DeltaSeconds)
                :Fixtures[Lamp.Leader].ArcSample;
            if (FMath::Abs(Sample.level-Lamp.ArcSample.level)>=.004f ||
                FMath::Abs(Sample.tint[0]-Lamp.ArcSample.tint[0])+FMath::Abs(Sample.tint[1]-Lamp.ArcSample.tint[1])+
                FMath::Abs(Sample.tint[2]-Lamp.ArcSample.tint[2])>=.006f)
                PublishArc(Lamp,*Light,Sample);
        }
        State.TickMode(DeltaSeconds,Drive.bCurrent,true,Drive.bReduceFlashing,Drive.bGameModes);
        PublishDirect(Lamp,*Light);
        if (State.output.writeLens) WriteLens(Lamp.LensDrive.Get(),Lamp.AuthoredLens*State.output.lens);
    }
}

void FState::RestartPoolArcs()
{
    for (auto& Lamp:Fixtures)
        if (Lamp.Fit==EFit::WallBox) Lamp.Arc=Hid::Lit(Drift(Lamp.Source.position));
}

void FState::SaveDryHid(UFrontRoomsStructuresDryHidSession& Session,const UWorld& World) const
{
    constexpr auto District=FrontRoomsGalleryDryHid::District::Well;
    uint32 WallRequest=0;
    for (const auto& Lamp:Fixtures)
        if (Lamp.Fit==EFit::WallBox)
            Session.SaveLamp(World,District,{WallRequest++},{Lamp.Arc,Lamp.ArcSample});
}

void FState::RestoreDryHid(const UFrontRoomsStructuresDryHidSession& Session,const UWorld& World)
{
    constexpr auto District=FrontRoomsGalleryDryHid::District::Well;
    uint32 WallRequest=0;
    bool bRestored=false;
    for (auto& Lamp:Fixtures)
    {
        if (Lamp.Fit!=EFit::WallBox) continue;
        // Use the original wall-box request order independently of the scene's shadow offset.
        const auto Saved=Session.RestoreLamp(World,District,{WallRequest++});
        if (auto* Light=Lamp.Light.Get(); Saved && Light)
        {
            Lamp.Arc=Saved->arc;
            PublishArc(Lamp,*Light,Saved->published);
            PublishDirect(Lamp,*Light);
            bRestored=true;
        }
    }
    if (!bRestored) return;
    for (auto& Lamp:Fixtures)
        if (auto* Light=Lamp.Light.Get(); Lamp.Fit==EFit::Follow && Light)
        {
            PublishArc(Lamp,*Light,Fixtures[Lamp.Leader].ArcSample);
            PublishDirect(Lamp,*Light);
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
    Components.Reset();
    Fixtures.Reset();
    BudgetClock={};
    bHasTicked=false;
}
}


#if WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsStructuresWellCollision.h"
#include "Components/BoxComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWellLowerFixtureTest,"FrontRooms.Structures.SP2.LowerFixtures",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWellLowerFixtureTest::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresWellLowerFixtures;
    const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("SP2 test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Well shell owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    Root->SetWorldLocation(FVector(-76800.,-76800.,0.));
    FrontRoomsStructuresWellCollision::FParts Collision;
    FrontRoomsStructuresWellCollision::Build(*Owner,*Root,Collision);

    // A collider from another actor may not become the lamp's fitting surface.
    auto* Foreign=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Separate actor for the fit scope"),Foreign)) return false;
    auto* Intruder=NewObject<UBoxComponent>(Foreign);
    Foreign->AddInstanceComponent(Intruder);
    Foreign->SetRootComponent(Intruder);
    Intruder->InitBoxExtent(FVector(10.,5.,10.));
    Intruder->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
    Intruder->RegisterComponent();
    Intruder->SetWorldLocation(Root->GetComponentLocation()+FVector(450.,35.,540.));

    FState Fixtures;
    if (!TestTrue(TEXT("Build original SP2 fixture assets on registered Chaos shell"),Fixtures.Build(*Owner,*Root,40)))
    {
        AddError(Fixtures.GetError());
        return false;
    }
    const auto Parts=Fixtures.GetFixtures();
    if (!TestEqual(TEXT("12 P1-A, 9 fills, 9 R-B and 17 B3 fixtures with no submerged light"),Parts.Num(),47)) return false;
    const auto Local=[&](const USceneComponent& Part)
    {
        return Root->GetComponentTransform().InverseTransformPosition(Part.GetComponentLocation());
    };
    bool bGood=true;
    const auto& Wall=Parts[0];
    bGood&=TestTrue(TEXT("P1-A fits the real west face and ignores a closer collider owned by another actor"),
        Wall.Fit==EFit::WallBox && Wall.bWallFaceFound && Wall.LocalMount.Equals(FVector(450.,0.,540.),.03) &&
        Wall.Light.IsValid() && Local(*Wall.Light).Equals(FVector(450.,16.,562.),.03) &&
        Wall.Housing.IsValid() && Wall.Housing->GetStaticMesh()->GetFName()==TEXT("ZL_WALLBOX_Housing_L0") &&
        Wall.Lens.IsValid() && Wall.Lens->GetStaticMesh()->GetFName()==TEXT("ZL_WALLBOX_Lens"));
    const auto& Bounce=Parts[12];
    bGood&=TestTrue(TEXT("First roof fill follows the related west P1-A with no visible housing"),
        Bounce.Fit==EFit::Follow && Bounce.Leader==0 && !Bounce.Lens.IsValid() &&
        Bounce.Light.IsValid() && Local(*Bounce.Light).Equals(FVector(450.,300.,858.),.03));
    for (int32 Index=19;Index<21;++Index)
    {
        const auto& Fill=Parts[Index];
        bGood&=TestTrue(TEXT("Under-gallery unpaired fill is a true flush kit fitted to the 4.2 m slab and leaves its spot in place"),
            Fill.Fit==EFit::Flush && Fill.Leader==INDEX_NONE && Fill.Housing.IsValid() && Fill.Lens.IsValid() &&
            Fill.Housing->GetStaticMesh()->GetFName()==TEXT("ZL_FLUSH_Housing_L0") &&
            Fill.Lens->GetStaticMesh()->GetFName()==TEXT("ZL_FLUSH_Lens") &&
            FMath::IsNearlyEqual(Fill.LocalMount.Z,420.,.03) &&
            Fill.Light.IsValid() && FMath::IsNearlyEqual(Local(*Fill.Light).Z,408.,.03) &&
            Fill.ShadowOrdinal==175+Index-19);
    }
    const auto& Strip=Parts[21];
    bGood&=TestTrue(TEXT("F1 uses original R-B housing and white/red lenses, 92 mm light offset and full 172/124 source cones"),
        Strip.Fit==EFit::Strip && Strip.ShadowOrdinal==177 && Strip.Housing.IsValid() &&
        Strip.Housing->GetStaticMesh()->GetFName()==TEXT("ZL_STRIP_Housing_L0") &&
        Strip.Housing->GetRelativeRotation().Equals(FRotator(0.,90.,0.),.01) &&
        Strip.RedTube.IsValid() && Strip.RedTube->GetStaticMesh()->GetFName()==TEXT("ZL_STRIP_LensRed") &&
        Strip.Light.IsValid() && FMath::IsNearlyEqual(Strip.Light->OuterConeAngle,86.f) &&
        FMath::IsNearlyEqual(Strip.Light->InnerConeAngle,62.f) &&
        Local(*Strip.Light).Equals(FVector(1950.,150.,1175.8),.03));
    const auto& Core=Parts[30];
    bGood&=TestTrue(TEXT("First B3 scissor flight source ordinal and stainless fixture are retained"),
        Core.Fit==EFit::Core && Core.ShadowOrdinal==55 && Core.Housing.IsValid() && Core.Lens.IsValid() &&
        Core.Housing->GetMaterial(0)->GetFName()==TEXT("M_Prop_StainlessSatin") &&
        Core.Light.IsValid() && FMath::IsNearlyEqual(Core.Light->AttenuationRadius,500.f));
    if (!bGood) return false;

    FDrive Drive;
    Drive.bGameModes=false;
    const FVector Eye=Root->GetComponentTransform().TransformPosition(FVector(1200.,1000.,612.));
    Fixtures.Tick(.1f,Eye,Drive);
    const float NormalIntensity=Bounce.Light->Intensity;
    FLinearColor NormalLens,DimLens,RedLens;
    bGood&=TestTrue(TEXT("Real red tube material stays at the authored idle bounce"),
        Strip.RedDrive.IsValid() && Strip.RedDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")),RedLens) &&
        RedLens.Equals(FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.40f,.045f,.05f)),.0001f));
    bGood&=TestTrue(TEXT("Setup sees the live P1-A emission before the original HID dip"),
        Wall.LensDrive.IsValid() && Wall.LensDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")),NormalLens) &&
        NormalIntensity>0.f);
    if (!bGood) return false;
    Drive.PoolMains=.5f;
    Fixtures.Tick(.1f,Eye,Drive);
    bGood&=TestTrue(TEXT("Real fill follows its leader's 15 percent quartz output and the WallBox lens dims"),
        FMath::IsNearlyEqual(Bounce.Light->Intensity,NormalIntensity*.15f,.02f) && !Bounce.Light->CastShadows &&
        Wall.LensDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")),DimLens) && DimLens.R<NormalLens.R);
    Drive.bCurrent=false;
    Fixtures.Tick(.1f,Eye,Drive);
    bGood&=TestFalse(TEXT("The previous district's direct lights retire"),Wall.Light->IsVisible());
    const auto Previous=Strip.Lens;
    Fixtures.Reset();
    bGood&=TestTrue(TEXT("All lamps retire but the owning shell remains"),Fixtures.GetFixtures().IsEmpty() &&
        (!Previous.IsValid() || !Previous->IsRegistered()) && Root->IsRegistered() && Collision.Colliders[0]->IsRegistered());
    return bGood;
}
#endif
