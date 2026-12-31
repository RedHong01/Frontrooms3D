#include "FrontRoomsRunStudy.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsStructuresGalleryWalkerBody.h"
#include "FrontRoomsStructuresGalleryTravel.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/InputComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsRecedingRun.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsRunStudyLite.h"
#include "FrontRoomsStructuresWellRelayWitness.h"
#include "FrontRoomsRunArtMaterials.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsRunLookBackHardware.h"
#include "FrontRoomsRunLightLeavesVisuals.h"
#include "FrontRoomsRunPost.h"
#include "FrontRoomsRoomAmbient.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/CapsuleComponent.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "Kismet/GameplayStatics.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsRunStudyLamps.hpp"
#include "../../../UnrealCore/FrontRoomsRunEndFarShoreCatalog.hpp"

namespace RunLookBack = frontrooms::migration::run_recede::look_back;
namespace RunLeaves = frontrooms::migration::run_recede::light_leaves;

namespace
{
    float RunCameraMotion()
    {
        const auto* Setting=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
        return Setting ? Setting->GetFloat() : 1.f;
    }

    UMaterialInterface* RunMaterial(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path));
    }

    UStaticMesh* RunMesh(const TCHAR* Path)
    {
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, Path));
    }

    template <typename T>
    T* Part(AActor& Owner, USceneComponent& Parent, FVector At)
    {
        auto* Component = NewObject<T>(&Owner);
        Owner.AddInstanceComponent(Component);
        Component->SetupAttachment(&Parent);
        Component->SetRelativeLocation(At);
        Component->SetMobility(EComponentMobility::Movable);
        return Component;
    }

    UStaticMeshComponent* Surface(AActor& Owner, USceneComponent& Parent,UStaticMesh& Cube,UMaterialInterface& Material,
        FVector Minimum,FVector Maximum,bool bSolid=true)
    {
        auto* Component = Part<UStaticMeshComponent>(Owner, Parent, (Minimum + Maximum) * .5);
        Component->SetRelativeScale3D((Maximum - Minimum) / 100.);
        Component->SetStaticMesh(&Cube);
        Component->SetMaterial(0, &Material);
        Component->SetCollisionProfileName(bSolid?UCollisionProfile::BlockAll_ProfileName:UCollisionProfile::NoCollision_ProfileName);
        Component->RegisterComponent();
        return Component;
    }
}

AFrontRoomsRunStudyMode::AFrontRoomsRunStudyMode()
{
    DefaultPawnClass = AFrontRoomsRunStudyWalker::StaticClass();
    PrimaryActorTick.bCanEverTick = true;
}

void AFrontRoomsRunStudyMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    if (UGameplayStatics::HasOption(Options,TEXT("StructuresGallery")))
        if (const auto Recalled=frontrooms::migration::run_study::Preferences::Unpack(
            FrontRoomsStructuresGallery::SP7StudyMemory(*GetWorld())))
            StudyPreferences=*Recalled;

    const auto Number=[&](const TCHAR* Name,int32 Min,int32 Max) -> TOptional<int32>
    {
        const FString Value=UGameplayStatics::ParseOption(Options,Name);
        TCHAR* End=nullptr;
        const int32 Parsed=FCString::Strtoi(*Value,&End,10);
        if (End==*Value || *End!=TEXT('\0') || Parsed<Min || Parsed>Max) return {};
        return Parsed;
    };
    const auto Flag=[&](const TCHAR* Name,bool& Output)
    {
        if (!UGameplayStatics::HasOption(Options,Name)) return;
        const FString Value=UGameplayStatics::ParseOption(Options,Name);
        if (Value.IsEmpty() || Value==TEXT("1")) Output=true;
        else if (Value==TEXT("0")) Output=false;
    };
    if (const auto Requested=Number(TEXT("RunTreatment"),1,5))
        StudyPreferences.treatment=static_cast<Treatment>(*Requested);
    if (const auto Row=Number(TEXT("RunLightLeavesRow"),1,static_cast<int32>(RunLeaves::Rows.size())))
        StudyPreferences.leavesRow=*Row-1;

    using LengthVariant=frontrooms::migration::run_study::LengthVariant;
    const auto ApplyLength=[&](const TCHAR* Name)
    {
        const FString Value=UGameplayStatics::ParseOption(Options,Name);
        if (Value!=TEXT("9") && Value!=TEXT("15")) return false;
        StudyPreferences.variant=Value==TEXT("9")?LengthVariant::Recede36:LengthVariant::Recede42;
        return true;
    };
    if (StudyPreferences.treatment!=Treatment::LightLeaves || !ApplyLength(TEXT("RunLightLeavesLength")))
        ApplyLength(TEXT("RunRange"));
    if (const auto Variant=Number(TEXT("RunVariant"),0,5)) StudyPreferences.variant=static_cast<LengthVariant>(*Variant);
    Flag(TEXT("RunPhoneStrips"),StudyPreferences.phoneStrips);
    const FString LivingSideOption=UGameplayStatics::ParseOption(Options,TEXT("RunLivingSide"));
    if (LivingSideOption==TEXT("0") || LivingSideOption==TEXT("1")) StudyPreferences.livingSide=LivingSideOption==TEXT("1");
    Flag(TEXT("RunTailAtStep"),StudyPreferences.tailAtStep);
    if (const auto Look=Number(TEXT("RunLook"),0,3)) StudyPreferences.look=*Look;
    FrameChoices={StudyPreferences.look,StudyPreferences.bodyT2,StudyPreferences.tube};
    FrameChoices.doorEntrance=StudyPreferences.doorEntrance;
    FrameChoices.Rearm(frontrooms::migration::run_study::DescribeLength(StudyPreferences.variant).Receding());
    if (ErrorMessage.IsEmpty() && !BuildSelectedStudy())
        ErrorMessage=TEXT("Run! native preview could not load the authored assets.");
}

bool AFrontRoomsRunStudyMode::BuildStudy(bool bPhoneStrips,bool bLookBack,bool bTailAtStep,bool bFarShore,bool bDreamRun,
    FrontRoomsRunFarShore::Source::Look FarLook,int32 LightLeavesRow,
    frontrooms::migration::run_study::LengthVariant InVariant,bool bLivingSideTrial)
{
    const auto Length=frontrooms::migration::run_study::DescribeLength(InVariant);
    const bool bStatic=!Length.Receding();
    const bool bShortRun=Length.final==36.f;
    using Range=FrontRoomsRunFarShore::Source::Range;
    const auto FarRange=bShortRun?Range::Nine:Range::Fifteen;
    auto* Cube = RunMesh(TEXT("/Engine/BasicShapes/Cube.Cube"));
    auto* Floor = RunMaterial(TEXT("RunB_Floor"));
    auto* Lane = RunMaterial(TEXT("RunB_FloorLane"));
    auto* Accent = RunMaterial(TEXT("RunB_FloorAccent"));
    auto* LowerWall = RunMaterial(TEXT("RunB_BlockLower"));
    auto* UpperWall = RunMaterial(TEXT("RunB_BlockUpper"));
    auto* Soffit = RunMaterial(TEXT("RunB_Soffit"));
    auto* Door = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeaf_SteelRun_DA/")
        TEXT("Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0.Kit_DoorLeaf_SteelRun_DA_Kit_DoorLeaf_SteelRun_DA_LOD0"));
    auto* Housing = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Strip/Models/ZL_STRIP/ZL_STRIP_Housing_L0.ZL_STRIP_Housing_L0"));
    auto* Lens = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Strip/Models/ZL_STRIP/ZL_STRIP_Lens.ZL_STRIP_Lens"));
    auto* RedLens = RunMesh(TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/Strip/Models/ZL_STRIP/ZL_STRIP_LensRed.ZL_STRIP_LensRed"));
    if (!Cube || !Floor || !Lane || !Accent || !LowerWall || !UpperWall || !Soffit || !Door || !Housing || !Lens || !RedLens) return false;

    const FTransform Pose = FTransform::Identity;
    Mechanism = GetWorld()->SpawnActorDeferred<AFrontRoomsRecedingRun>(AFrontRoomsRecedingRun::StaticClass(), Pose);
    if (!Mechanism) return false;
    Mechanism->UsePhoneStrips(bPhoneStrips);
    Mechanism->SetStudyLength(InVariant);
    Mechanism->SetStudyFrameChoices(FrameChoices.bodyT2,FrameChoices.EffectiveLook()==0);
    if (bFarShore) Mechanism->UseFarShore();
    if (bDreamRun) Mechanism->UseDreamRun();
    Mechanism->UseLookBack(bLookBack,bTailAtStep);
    const bool bLightLeaves=LightLeavesRow!=INDEX_NONE;
    if (bLightLeaves) Mechanism->UseLightLeaves(LightLeavesRow,bShortRun,FrameChoices.EffectiveLook()==0);
    Mechanism->FinishSpawning(Pose);
    if (!Mechanism || !Mechanism->Build() || !Mechanism->GetGoalMount()) return false;
    auto& Root = *Mechanism->GetRootComponent();
    auto& StudyActor = *Mechanism;
    // Original static Relay sightline at local Unity (-.6, 0, 6), looking toward (-.6, 0, 20).
    // It belongs to the corridor, so every treatment and length keeps the same foothold.
    FrontRoomsStructuresWellRelayWitness::FParts StaticRelay;
    if (!FrontRoomsStructuresWellRelayWitness::BuildStandIn(StudyActor,Root,{600.,-60.,0.},{2000.,-60.,0.},StaticRelay))
    {
        UE_LOG(LogTemp,Error,TEXT("SP7 could not mount the original Relay stand-in: %s"),*StaticRelay.Error);
        return false;
    }
    AddTickPrerequisiteActor(Mechanism);
    Mechanism->OnCue.AddWeakLambda(this, [this](frontrooms::migration::run_recede::Cue Cue, int32 Index, FVector)
    {
        if (Cue == frontrooms::migration::run_recede::Cue::StripStrike && Strips.IsValidIndex(9 + Index))
        {
            Strips[9 + Index].StrikeAt = FMath::Max(0.f, LightClock);
            if (Mechanism && Mechanism->GetMotion()) Emergency.StrikeCell(9 + Index, Mechanism->GetMotion()->Clock());
        }
    });
    Mechanism->OnLookBackSignal.AddWeakLambda(this,[this](const RunLookBack::Signal& Signal)
    {
        if (Signal.event==RunLookBack::Event::CloseDoor) SetGoalOpen(false);
        if (!LookBackGrit) return;
        const float Clock=Mechanism->GetLookBackGritClock();
        if (Signal.event==RunLookBack::Event::Land)
        {
            const auto& Block=Mechanism->GetLookBack()->Geometry().Blocks()[static_cast<std::size_t>(Signal.block)];
            LookBackGrit->Bed(Clock,Signal.to,Block.seat.x,Block.seat.y,Block.size.x,Block.size.y);
        }
        else if (Signal.event==RunLookBack::Event::Knock)
            LookBackGrit->Sill(Clock,Signal.to);
    });
    Mechanism->OnLookBackReset.AddWeakLambda(this,[this]
    {
        SetGoalOpen(false);
        Entrance.Close();
        if (LookBackGrit) LookBackGrit->ResetClock(Mechanism->GetLookBackGritClock());
        FinalSeatAt=-1.f;
        LookBackPulse.Reset(-1.f,false);
        UpdateShortRoom(0.f,false);
    });
    // The source has one box over the whole district, its hall included.
    if (bFarShore || bDreamRun) FrontRoomsRunPost::Attach(StudyActor, Root, FTransform::Identity, 4200.f, 70.f);
    else UFrontRoomsGradeVolume::Attach(StudyActor, Root, TEXT("RunLook"), FrontRoomsGrade::EZone::Run,
        FTransform(FVector(2565., 300., 270.)), FVector(2535., 450., 270.), 100.f, 1.f);
    TArray<FrontRoomsRunFarShore::FLining> Lining;
    TArray<UPrimitiveComponent*> LivingStock,LivingCove;
    const auto Box = [&](UMaterialInterface& Material,FVector A,FVector B,bool bLining=false,bool bLivingStock=false)
    {
        const auto RegisterStock=[&](UStaticMeshComponent* Part)
        {
            if(!bLivingStock) return;
            Part->ComponentTags.Add(TEXT("SP7LivingSideStock"));
            LivingStock.Add(Part);
        };
        if (bLightLeaves && A.X<2700. && B.X==4200.)
        {
            FVector ClosedEnd=B;
            ClosedEnd.X=2700.;
            RegisterStock(Surface(StudyActor,Root,*Cube,Material,A,ClosedEnd));
            for (int32 Reserve=0;Reserve<5;++Reserve)
            {
                A.X=2700.+300.*Reserve;
                B.X=A.X+300.;
                auto* Cell=Surface(StudyActor,Root,*Cube,Material,A,B,false);
                Cell->SetVisibility(false);
                LightLeavesReserve[Reserve].Add(Cell);
                RegisterStock(Cell);
            }
            return;
        }
        auto* Geometry=Surface(StudyActor, Root, *Cube, Material, A, B);
        if (bFarShore && bLining) Lining.Add({Geometry,FBox(A,B)});
        RegisterStock(Geometry);
    };
    // Scene 4 SP7, 1 x 14 cells. The lane, accent and field are adjoining surfaces.
    Box(*Floor, {-600., -142., -16.}, {0., 142., 0.});
    if (bDreamRun)
    {
        auto* FloorCollision=Surface(StudyActor,Root,*Cube,*Floor,{0.,-142.,-2.},{4200.,142.,0.});
        FloorCollision->SetVisibility(false);
        FloorCollision->SetCastShadow(false);
    }
    else
    {
        Box(*Lane, {0., -45., -16.}, {4200., 45., 0.},true);
        Box(*Accent, {0., -75., -16.}, {4200., -45., 0.},true);
        Box(*Accent, {0., 45., -16.}, {4200., 75., 0.},true);
        Box(*Floor, {0., -142., -16.}, {4200., -75., 0.},true);
        Box(*Floor, {0., 75., -16.}, {4200., 142., 0.},true);
    }
    Box(*Soffit, {-600., -142., 290.}, {4200., 142., 306.},true);
    for (const double Across : {-150., 150.})
    {
        const auto SideWall=[&](UMaterialInterface& Finish,double Low,double High)
        {
            if(bLivingSideTrial)
                Box(Finish,{-600.,Across-8.,Low},{0.,Across+8.,High},true);
            Box(Finish,{bLivingSideTrial?0.:-600.,Across-8.,Low},{4200.,Across+8.,High},true,bLivingSideTrial);
        };
        SideWall(*LowerWall,0.,120.);
        SideWall(*UpperWall,120.,290.);
    }
    if(bLivingSideTrial)
    {
        auto* Cove=RunMaterial(TEXT("RunB_Cove"));
        if(!Cove)return false;
        for(double Side:{-1.,1.})
        {
            const double Centre=Side*141.85;
            auto* Part=Surface(StudyActor,Root,*Cube,*Cove,{0.,Centre-.5,0.},{4200.,Centre+.5,10.2},false);
            Part->ComponentTags.Add(TEXT("SP7LivingSideCove"));
            Part->SetVisibility(false);
            Part->SetCastShadow(false);
            LivingCove.Add(Part);
        }
    }
    Box(*UpperWall, {-616., -158., 0.}, {-600., 158., 290.});
    if (bStatic)
    {
        if (!Entrance.Build(StudyActor,Root,*Cube,FrameChoices.doorEntrance)) return false;
        Mechanism->SetStudyDoorEntrance(FrameChoices.doorEntrance);
    }
    else
    {
        Box(*UpperWall, {-8., -142., 0.}, {8., -70., 220.});
        Box(*UpperWall, {-8., 70., 0.}, {8., 142., 220.});
        Box(*UpperWall, {-8., -142., 220.}, {8., 142., 290.});
    }

    Box(*Floor, {4200., -150., -20.}, {5100., 750., 0.});
    Box(*Soffit, {4200., -150., 540.}, {5100., 750., 556.});
    Box(*UpperWall, {5100., -150., 0.}, {5116., 750., 540.});
    Box(*UpperWall, {4200., -166., 0.}, {5100., -150., 540.});
    Box(*UpperWall, {4200., 750., 0.}, {5100., 766., 540.});
    if (bFarShore)
    {
        Box(*UpperWall,{4210.,-158.,0.},{4226.,-50.,540.});
        Box(*UpperWall,{4210.,50.,0.},{4226.,758.,540.});
        Box(*UpperWall,{4210.,-50.,210.},{4226.,50.,540.});
    }
    else
    {
        Surface(StudyActor,Root,*Cube,*UpperWall,{4200.,142.,0.},{4216.,750.,540.},!bStatic);
        Surface(StudyActor,Root,*Cube,*UpperWall,{4200.,-150.,290.},{4216.,142.,540.},!bStatic);
    }

    if (bStatic)
    {
        // Original hallway entry at 42.18m. Its blind panel is solid while the fixed head stands short.
        const auto HallBox=[&](FVector Minimum,FVector Maximum)
        {
            auto* Shape=Part<UBoxComponent>(StudyActor,Root,(Minimum+Maximum)*.5);
            Shape->SetBoxExtent((Maximum-Minimum)*.5);
            Shape->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            Shape->RegisterComponent();
        };
        HallBox({4210.,-158.,0.},{4226.,-50.,540.});
        HallBox({4210.,50.,0.},{4226.,758.,540.});
        HallBox({4210.,-50.,210.},{4226.,50.,540.});
        if (Length.HasBlindAtRest()) HallBox({4212.,-50.,0.},{4224.,50.,210.});
    }
    if (bLightLeaves)
    {
        LightLeavesBlind.Add(Surface(StudyActor,Root,*Cube,*LowerWall,{4212.,-50.,0.},{4224.,50.,120.}));
        LightLeavesBlind.Add(Surface(StudyActor,Root,*Cube,*UpperWall,{4212.,-50.,120.},{4224.,50.,210.}));
    }
    auto* DoorPanel = Part<UStaticMeshComponent>(StudyActor, *Mechanism->GetGoalMount(), FVector::ZeroVector);
    DoorPanel->SetStaticMesh(Door);
    DoorPanel->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    DoorPanel->RegisterComponent();
    if (!GoalLite.Build(StudyActor, *Mechanism->GetGoalMount(), *DoorPanel)) return false;
    if (bLookBack || bLightLeaves)
    {
        LookBackPanicBar=FrontRoomsRunLookBackHardware::MountPanicBar(StudyActor,*Mechanism->GetGoalMount());
        if (!LookBackPanicBar.IsValid()) return false;
    }
    GoalCollider = Part<UBoxComponent>(StudyActor, *Mechanism->GetGoalMount(), {50., 0., 105.});
    GoalCollider->SetBoxExtent({49., 2.25, 104.});
    GoalCollider->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    GoalCollider->RegisterComponent();

    auto* WhiteLensFinish=bFarShore||bDreamRun?RunMaterial(TEXT("ZL_STRIP_Lens")):nullptr;
    auto* RedLensFinish=bFarShore||bDreamRun?RunMaterial(TEXT("ZL_STRIP_Red")):nullptr;
    if (bDreamRun && (!WhiteLensFinish || !RedLensFinish)) return false;
    using EDreamFixture=FrontRoomsRunDreamRun::FOptics::EFixture;
    if (bDreamRun) DreamOptics.Initialise(Root);
    bool bLightLeavesMaterialsReady=true;
    const auto Lamp = [&](FVector At, bool bHall)
    {
        const auto DrawPart = [&](UStaticMesh& Source)
        {
            auto* Draw = Part<UStaticMeshComponent>(StudyActor, Root, At);
            Draw->SetStaticMesh(&Source);
            Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Draw->SetCastShadow(false);
            if (bHall && !bDreamRun) Draw->SetRelativeScale3D(FVector(1.6));
            Draw->RegisterComponent();
            return Draw;
        };
        auto* Body = DrawPart(*Housing);
        auto* White = DrawPart(*Lens);
        auto* Red = bHall ? nullptr : DrawPart(*RedLens);
        auto* Spot = Part<USpotLightComponent>(StudyActor, Root, At - FVector(0., 0., bLightLeaves && !bHall?9.2:11.));
        Spot->SetRelativeRotation(FRotator(-90., 0., 0.));
        Spot->SetAttenuationRadius(bHall ? 1400.f : 1000.f);
        Spot->SetInnerConeAngle(62.f);
        Spot->SetOuterConeAngle(86.f);
        Spot->SetIntensityUnits(ELightUnits::Lumens);
        Spot->SetIntensity(FrontRoomsPhotometry::SpotLumens(5.5f * (bHall ? 1.6f : 1.f), Spot->OuterConeAngle));
        Spot->SetLightColor(FLinearColor(.7874f, .8900f, 1.f));
        if (bDreamRun) DreamOptics.Attach(Root,*Spot,At,bHall?EDreamFixture::Hall:EDreamFixture::Corridor);
        Spot->RegisterComponent();
        if (!bDreamRun && !bFarShore) FrontRoomsPanelLight::Share(*Spot);
        if (bHall && bDreamRun)
            if (auto* MID=White->CreateDynamicMaterialInstance(0,WhiteLensFinish))
                MID->SetVectorParameterValue(FName(FrontRoomsRunArt::EmissionParameter),
                    FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.9f,.95f,1.f)*2.6f));
        if (!bHall)
        {
            auto& Added=Strips.Add_GetRef({Body,White,Red,Spot});
            if (WhiteLensFinish) Added.WhiteDrive=White->CreateDynamicMaterialInstance(0,WhiteLensFinish);
            if (RedLensFinish) Added.RedDrive=Red->CreateDynamicMaterialInstance(0,RedLensFinish);
            if (bLightLeaves)
            {
                auto* WhiteLens=FrontRoomsRunLightLeavesVisuals::BindLamp(*White,false);
                auto* RedLensDrive=FrontRoomsRunLightLeavesVisuals::BindLamp(*Red,true);
                bLightLeavesMaterialsReady&=WhiteLens && RedLensDrive;
                LightLeavesLenses.Add({WhiteLens,RedLensDrive});
            }
            const bool bOpen = Strips.Num() <= 9;
            Body->SetVisibility(bOpen);
            White->SetVisibility(bOpen);
            Red->SetVisibility(false);
            Spot->SetVisibility(bOpen);
        }
        else if (bLookBack) LookBackHallLights.Add(Spot);
    };
    for (int32 I = 0; I < 14; ++I) Lamp({180. + 300. * I, 0., 290.}, false);
    for (int32 X = 0; X < 3; ++X)
        for (int32 Y = 0; Y < 3; ++Y)
            Lamp({4350. + 300. * X, 300. * Y, 540.}, true);

    auto* LampPad = Mechanism->GetLampMount();
    auto* MovingHead = LampPad ? LampPad->GetAttachParent() : nullptr;
    if (!MovingHead || !bLightLeavesMaterialsReady || !Emergency.Build(StudyActor,Root,*MovingHead)) return false;
    if (bFarShore)
    {
        TArray<USceneComponent*> Rides;
        for (const int32 I : FrontRoomsRunFarShore::Source::CarriedCellObjects)
        {
            const auto& Strip=Strips[I];
            Rides.Append({Strip.Housing.Get(),Strip.White.Get(),Strip.Red.Get(),Strip.Light.Get()});
        }
        for (const auto& Unit : Emergency.GetUnits())
            if (Unit.Cell>=6 && Unit.Cell<=8) Rides.Add(Unit.Root.Get());
        for (const auto& Unit : Emergency.GetUnits())
            if (Unit.Cell==7)
                FarShore.ConfigureAlarm(FarLook,Unit.Heads[0].DistanceMeters,Unit.Heads[1].DistanceMeters);
        return FarShore.Build(StudyActor,Root,Mechanism->GetFarShoreAssembly(),*Cube,*GoalCollider,FarRange,Lining,Rides);
    }
    if (bLightLeaves)
    {
        BindLightLeaves();
        BindLightLeavesCameraBreath();
    }
    if (bLivingSideTrial && !LivingSideTrial.Build(*this,*Mechanism,*Cube,LivingStock,LivingCove)) return false;
    if (bDreamRun)
    {
        using Variant=FrontRoomsRunDreamRun::Source::Variant;
        if (!BuildShortRoom(*Cube,*Housing,*Lens,true) ||
            !DreamRun.Build(Root,*Cube,FarRange==FrontRoomsRunFarShore::Source::Range::Nine?Variant::R9:Variant::R15,FarLook))
            return false;
        UpdateShortRoom(0.f,false);
        return true;
    }
    if (!bLookBack) return true;
    if (!BuildShortRoom(*Cube,*Housing,*Lens)) return false;
    const auto Units=Emergency.GetUnits();
    if (Units.IsEmpty() || !Units.Last().Root.IsValid()) return false;
    GoalCabinet=Units.Last().Root;
    GoalCabinetHome=GoalCabinet->GetRelativeTransform();
    LookBackGrit=MakeUnique<FFrontRoomsRunLookBackGrit>();
    if (!LookBackGrit->Start(*GetWorld())) LookBackGrit.Reset();
    UpdateShortRoom(0.f,false);
    return true;
}


bool AFrontRoomsRunStudyMode::BuildShortRoom(UStaticMesh& Cube,UStaticMesh& Housing,UStaticMesh& Lens,bool bDreamRun)
{
    auto* Head=Mechanism->GetLampMount()->GetAttachParent();
    UMaterialInterface* Materials[]={
        RunMaterial(TEXT("RunB_BlockLower")),RunMaterial(TEXT("RunB_BlockUpper")),RunMaterial(TEXT("RunB_Cove")),
        RunMaterial(TEXT("RunB_Floor")),RunMaterial(TEXT("RunB_Soffit"))
    };
    if (!Head || !Materials[0] || !Materials[1] || !Materials[2] || !Materials[3] || !Materials[4]) return false;
    auto& StudyActor=*Mechanism;
    auto* Root=Part<USceneComponent>(StudyActor,*Head,FVector::ZeroVector);
    Root->RegisterComponent();
    ShortRoomRoot=Root;
    const auto Native=[](frontrooms::migration::run_recede::Point Point) { return FVector(Point.z,Point.x,Point.y)*100.; };
    for (const auto& Box : RunLookBack::ShortRoom)
    {
        auto* Piece=Surface(StudyActor,*Root,Cube,*Materials[static_cast<uint8>(Box.surface)],Native(Box.minimum),
            Native(Box.maximum),Box.solid);
        if (Box.solid) ShortRoomCollision.Add(Piece);
    }
    const FVector StripAt(160.,0.,RunLookBack::ShortLid*100.);
    const auto MountStrip=[&](UStaticMesh& Mesh)
    {
        auto* Component=Part<UStaticMeshComponent>(StudyActor,*Root,StripAt);
        Component->SetStaticMesh(&Mesh);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetCastShadow(false);
        Component->RegisterComponent();
        return Component;
    };
    MountStrip(Housing);
    ShortRoomLens=MountStrip(Lens);
    if (bDreamRun)
        if (auto* Finish=RunMaterial(TEXT("ZL_STRIP_Lens")))
            ShortRoomLensDrive=ShortRoomLens->CreateDynamicMaterialInstance(0,Finish);
    auto* Spot=Part<USpotLightComponent>(StudyActor,*Root,StripAt-FVector(0.,0.,11.));
    Spot->SetRelativeRotation(FRotator(-90.,0.,0.));
    Spot->SetAttenuationRadius(320.f);
    Spot->SetInnerConeAngle(40.f);
    Spot->SetOuterConeAngle(60.f);
    Spot->SetIntensityUnits(ELightUnits::Lumens);
    Spot->SetLightColor(FLinearColor(.7874f,.89f,1.f));
    Spot->SetIntensity(0.f);
    Spot->SetVisibility(false);
    if (bDreamRun) DreamOptics.Attach(*Root,*Spot,StripAt,FrontRoomsRunDreamRun::FOptics::EFixture::ShortRoom);
    Spot->RegisterComponent();
    if (!bDreamRun) FrontRoomsPanelLight::Share(*Spot);
    ShortRoomSpot=Spot;
    auto* Fill=Part<UPointLightComponent>(StudyActor,*Root,{162.,0.,130.});
    Fill->SetAttenuationRadius(240.f);
    Fill->SetIntensityUnits(ELightUnits::Lumens);
    Fill->SetLightColor(FLinearColor(.7874f,.89f,1.f));
    Fill->SetCastShadows(false);
    Fill->SetIntensity(0.f);
    Fill->SetVisibility(false);
    Fill->RegisterComponent();
    if (!bDreamRun) FrontRoomsPanelLight::StandIn(*Fill);
    ShortRoomFill=Fill;
    return true;
}

void AFrontRoomsRunStudyMode::UpdateShortRoom(float DeltaSeconds,bool bReduceFlashing)
{
    auto* Root=ShortRoomRoot.Get();
    if (!Root) return;
    const auto* LookBack=Mechanism->GetLookBack();
    const bool bVisible=DreamRun.IsReady() || (LookBack && LookBack->HeadLine()<42.f-RunLookBack::Epsilon);
    if (Root->GetVisibleFlag()!=bVisible)
    {
        Root->SetVisibility(bVisible,true);
        for (const auto& Weak : ShortRoomCollision)
            if (auto* Collider=Weak.Get())
                Collider->SetCollisionEnabled(bVisible?ECollisionEnabled::QueryAndPhysics:ECollisionEnabled::NoCollision);
    }
    const float Target=bVisible && bGoalOpen?1.f:0.f;
    ShortRoomLevel=DeltaSeconds<=0.f?Target:FMath::FInterpConstantTo(ShortRoomLevel,Target,DeltaSeconds,bReduceFlashing?2.f:4.f);
    const bool bOn=bVisible && ShortRoomLevel>.001f;
    if (auto* Lens=ShortRoomLens.Get())
    {
        const bool bShowLens=DreamRun.IsReady()?bVisible:bOn;
        if (Lens->GetVisibleFlag()!=bShowLens) Lens->SetVisibility(bShowLens);
    }
    if (auto* MID=ShortRoomLensDrive.Get())
        MID->SetVectorParameterValue(FName(FrontRoomsRunArt::EmissionParameter),
            FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.9f,.95f,1.f)*(2.6f*ShortRoomLevel)));
    if (DreamRun.IsReady()) DreamOptics.SetShortRoom(bVisible?ShortRoomLevel:0.f);
    if (auto* Spot=ShortRoomSpot.Get())
    {
        Spot->SetIntensity(FrontRoomsPhotometry::SpotLumens(5.5f*ShortRoomLevel,Spot->OuterConeAngle));
        if (Spot->GetVisibleFlag()!=bOn) Spot->SetVisibility(bOn);
    }
    if (auto* Fill=ShortRoomFill.Get())
    {
        Fill->SetIntensity(FrontRoomsPhotometry::PointLumens(.9f*ShortRoomLevel));
        if (Fill->GetVisibleFlag()!=bOn) Fill->SetVisibility(bOn);
    }
}

void AFrontRoomsRunStudyMode::SetGoalOpen(bool bOpen)
{
    bGoalOpen=bOpen;
    Mechanism->SetLookBackGoalOpen(bOpen);
    Mechanism->GetGoalMount()->SetRelativeRotation(FRotator(0.,bOpen?-5.:90.,0.));
}

void AFrontRoomsRunStudyMode::UpdateLookBackKnock()
{
    const auto* State=Mechanism->GetLookBack();
    const bool bKnock=State->TailState()==RunLookBack::TailPhase::Settling && State->TailClock()>=State->Geometry().LastLand();
    if (!bKnock && !bLookBackKnocked) return;
    bLookBackKnocked=bKnock;
    const float Time=State->TailClock()-State->Geometry().LastLand();
    const auto Pose=bKnock ? RunLookBack::Tail::Knock(Time,IsReducingFlashes(),bGoalOpen) :
        RunLookBack::KnockPose{};
    if (auto* Bar=LookBackPanicBar.Get()) FrontRoomsRunLookBackHardware::SetPanicBarLift(*Bar,Pose.barLift);
    if (!bGoalOpen)
        Mechanism->GetGoalMount()->SetRelativeRotation(FRotator(0.,90.+Pose.leafYaw,0.));
    if (auto* Cabinet=GoalCabinet.Get())
    {
        const FQuat Tilt(FVector::RightVector,FMath::DegreesToRadians(Pose.lampTilt));
        const FVector Pivot(-120.,0.,265.);
        const auto HomePosition=GoalCabinetHome.GetLocation();
        Cabinet->SetRelativeLocationAndRotation(Pivot+Tilt.RotateVector(HomePosition-Pivot),
            Tilt*GoalCabinetHome.GetRotation());
    }
}

void AFrontRoomsRunStudyMode::UpdateAmbient() const
{
    // Far Shore and Dream Run light their rooms with a pass of their own.
    if (!Mechanism || FarShore.GetCycle() || DreamRun.IsReady()) return;
    const auto* Player=GetWorld()->GetFirstPlayerController();
    const APawn* Walker=Player?Player->GetPawn():nullptr;
    if (!Walker) return;
    namespace Authored=frontrooms::migration::dream_run;
    using FrontRoomsRoomAmbient::ESet;
    const FVector Feet=Walker->GetActorLocation()-FVector(0.,0.,Walker->GetSimpleCollisionHalfHeight());
    const auto InShortRoom=[&]
    {
        if (!IsShortRoomVisible()) return false;
        const FVector In=ShortRoomRoot->GetComponentTransform().InverseTransformPosition(Feet)*.01;
        return In.X>Authored::HeadWallHalf && In.X<Authored::ShortDepth && FMath::Abs(In.Y)<Authored::HalfWidth && In.Z>-.5 && In.Z<2.9;
    };
    const FVector At=Mechanism->GetActorTransform().InverseTransformPosition(Feet)*.01;
    const auto& Alarm=Mechanism->GetStudyAlarm();
    const auto Shown=InShortRoom()?Authored::Ambient::Armed:Authored::PresetAt(static_cast<Authored::Alarm>(Alarm.Current()),Alarm.Clock(),
        static_cast<Authored::fixed_alarm::Look>(FrameChoices.EffectiveLook()),float(At.Y),float(At.Z),float(At.X),false);
    FrontRoomsRoomAmbient::Want(GetWorld(),
        Shown==Authored::Ambient::Red?ESet::RunRed:Shown==Authored::Ambient::Tripped?ESet::RunTripped:ESet::Run);
}

void AFrontRoomsRunStudyMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    UpdateAmbient();
    if (Mechanism && Mechanism->GetLightLeaves())
    {
        const bool bReduce=IsReducingFlashes();
        UpdateLightLeavesCameraBreath(bReduce);
        LivingSideTrial.Tick(*Mechanism,DeltaSeconds,bReduce);
        const auto& Alarm=Mechanism->GetLightLeavesAlarm();
        if (Alarm.Current()==RunLookBack::Phase::Armed) LightLeavesWarp.Reset();
        else
        {
            const float Distance=Mechanism->GetLightLeaves()->Line()-RunLeaves::HeadWallHalf-Mechanism->GetLightLeavesFeet();
            LightLeavesWarp.Update({static_cast<float>(GetWorld()->GetTimeSeconds()-LightLeavesCameraEpoch),
                Alarm.Clock(),Distance,RunCameraMotion(),Alarm.Current()==RunLookBack::Phase::Resetting,bReduce});
        }
        RearmFrameChoices();
        RenderLightLeaves(DeltaSeconds,bReduce);
        return;
    }
    const auto* Motion=Mechanism ? Mechanism->GetMotion() : nullptr;
    const auto* LookBack=Mechanism ? Mechanism->GetLookBack() : nullptr;
    const auto* Shore=FarShore.GetCycle();
    const bool bDream=DreamRun.IsReady();
    const bool bStatic=Mechanism && Mechanism->IsStaticStudy();
    if (!Motion && !LookBack && !Shore && !bDream && !bStatic) return;
    const bool bReduce=IsReducingFlashes();
    float HeadLine;
    int32 Revealed,Open;
    bool bResetting=false;
    if (Shore)
    {
        if (auto* Player=GetWorld()->GetFirstPlayerController())
            FarShore.Tick(DeltaSeconds,*Player,bReduce,FrameChoices.EffectiveLook());
        RearmFrameChoices();
        using Alarm=FrontRoomsRunFarShore::Source::Alarm;
        LightClock=Shore->CurrentAlarm()==Alarm::Armed?-1.f:Shore->AlarmClock();
        HeadLine=Shore->HeadLine();
        Revealed=Open=9;
        FinalSeatAt=Shore->FinalSeatTime();
        bResetting=Shore->CurrentAlarm()==Alarm::Resetting;
    }
    else if (bDream)
    {
        const auto* Player=GetWorld()->GetFirstPlayerController();
        if (auto* Walker=Player?Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()):nullptr)
        {
            DreamRun.Tick(*Walker,DeltaSeconds,bReduce);
            RearmFrameChoices();
            DreamOptics.UpdateFeet(DreamRun.ReadFeet(*Walker),DreamRun.GetPhase(),DreamRun.GetClock(),
                DreamRun.GetLook(),IsShortRoomVisible());
        }
        using Alarm=FrontRoomsRunDreamRun::Source::Alarm;
        LightClock=DreamRun.GetPhase()==Alarm::Armed?-1.f:DreamRun.GetClock();
        HeadLine=FrontRoomsRunDreamRun::Source::Rest;
        Revealed=Open=9;
        FinalSeatAt=-1.f;
        bResetting=DreamRun.GetPhase()==Alarm::Resetting;
        UpdateShortRoom(DeltaSeconds,bReduce);
    }
    else if (LookBack)
    {
        UpdateShortRoom(DeltaSeconds,bReduce);
        LightClock=Mechanism->GetLookBackClock();
        HeadLine=LookBack->HeadLine();
        Revealed=FMath::RoundToInt(HeadLine/3.f);
        Open=Revealed;
        RearmFrameChoices();
        const auto& Alarm=Mechanism->GetLookBackAlarm();
        FinalSeatAt=Alarm.FinalSeatTime();
        const auto Phase=Alarm.Current();
        if (LookBackLightPhase!=Phase)
        {
            LookBackLightPhase=Phase;
            LookBackPulse.Reset(FinalSeatAt,LookBack->HeadMoving());
        }
        bResetting=Phase==RunLookBack::Phase::Resetting;
        if (!bReduce && Phase==RunLookBack::Phase::Tripped)
            LookBackPulse.Update(LightClock,LookBack->HeadMoving(),FinalSeatAt);
        UpdateLookBackKnock();
    }
    else if (bStatic)
    {
        RearmFrameChoices();
        const auto& Alarm=Mechanism->GetStudyAlarm();
        LightClock=Alarm.Current()==RunLookBack::Phase::Armed?-1.f:Alarm.Clock();
        HeadLine=Mechanism->GetStudyRestLine();
        Revealed=Open=FMath::RoundToInt(HeadLine/3.f);
        bResetting=Alarm.Current()==RunLookBack::Phase::Resetting;
    }
    else
    {
        RearmFrameChoices();
        if (Motion->Clock()<0.f) return;
        LightClock=LightClock<0.f ? Motion->Clock() : LightClock+FMath::Clamp(DeltaSeconds,0.f,.1f);
        if (FinalSeatAt<0.f && Motion->Current().phase==frontrooms::migration::run_recede::Phase::Seated)
            FinalSeatAt=LightClock;
        HeadLine=Motion->Current().line;
        Revealed=9+Motion->RevealedCells();
        Open=9+Motion->LiveStrips();
    }
    TOptional<FVector> Eye;
    if (const auto* Player = GetWorld()->GetFirstPlayerController())
    {
        FVector Position;
        FRotator Rotation;
        Player->GetPlayerViewPoint(Position, Rotation);
        Eye = Position;
    }
    const auto* AuthoredLight=Shore?&FarShore.GetAlarmLighting():bDream?&DreamRun.GetLights():nullptr;
    if (bDream)
        if (const auto* Player=GetWorld()->GetFirstPlayerController())
            if (auto* Walker=Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()))
                if (auto* Camera=Walker->FrontRoomsCamera.Get())
                {
                    FMinimalViewInfo Current;
                    Camera->GetCameraView(0.f,Current);
                    Eye=Current.Location;
                }
    Emergency.Update(bResetting?0.f:LightClock,HeadLine,Revealed,Open,bReduce,Eye,AuthoredLight);
    const FLinearColor White(.7874f, .89f, 1.f), Alarm(1.f, 0.f, .004f);
    for (int32 I = 0; I < Strips.Num(); ++I)
    {
        auto& Strip = Strips[I];
        if (AuthoredLight)
        {
            const auto Drive=AuthoredLight->Strip(I);
            const bool bShown=I<Revealed;
            Strip.Housing->SetVisibility(bShown);
            if (bDream) DreamOptics.SetCorridor(I,Drive.lens,Drive.red,bShown);
            Strip.White->SetVisibility(bShown && (Strip.WhiteDrive.IsValid() || Drive.lens>.001f));
            Strip.Red->SetVisibility(bShown && (Strip.RedDrive.IsValid() || Drive.tube>.001f));
            const FName Emission(FrontRoomsRunArt::EmissionParameter);
            using FrontRoomsLampLens::LinearPropertyBlockEmission;
            if (auto* MID=Strip.WhiteDrive.Get())
                MID->SetVectorParameterValue(Emission,LinearPropertyBlockEmission(FLinearColor(.9f,.95f,1.f)*(2.6f*Drive.lens)));
            if (auto* MID=Strip.RedDrive.Get())
            {
                const FLinearColor Bounce=FLinearColor(.40f,.045f,.05f)*Drive.lens;
                const FLinearColor Encoded=FLinearColor(FMath::Pow(3.f,1.f/2.2f),0.f,
                    1.055f*FMath::Pow(.012f,1.f/2.4f)-.055f)*Drive.tube;
                const FLinearColor Burn(FMath::Max(Bounce.R,Encoded.R),FMath::Max(Bounce.G,Encoded.G),
                    FMath::Max(Bounce.B,Encoded.B));
                MID->SetVectorParameterValue(Emission,LinearPropertyBlockEmission(Burn));
            }
            const float W=5.5f*Drive.white,R=3.5f*Drive.red,Sum=W+R;
            Strip.Light->SetVisibility(Sum>.0005f);
            if (Sum>.0005f)
            {
                Strip.Light->SetIntensity(FrontRoomsPhotometry::SpotLumens(Sum,Strip.Light->OuterConeAngle));
                static const FLinearColor SourceWhite=LinearPropertyBlockEmission(FLinearColor(.90f,.95f,1.f));
                Strip.Light->SetLightColor((SourceWhite*W+FLinearColor(1.f,0.f,.004f)*R)/Sum);
            }
            continue;
        }
        const auto Levels=[&]() -> frontrooms::migration::run_study::StripLevels
        {
            if (!LookBack) return frontrooms::migration::run_study::LookB(I,Revealed,LightClock,Strip.StrikeAt,FinalSeatAt,bReduce);
            if (bResetting)
                return {I<Revealed?RunLookBack::WhiteRestrike(LightClock,1.8f+3.f*static_cast<float>(I),bReduce):0.f,0.f};
            const auto Drive=LookBackPulse.Sample(I,Revealed,LightClock,bReduce);
            return {Drive.white,Drive.red};
        }();
        Strip.Housing->SetVisibility(I < Revealed);
        Strip.White->SetVisibility(Levels.white > .001f);
        Strip.Red->SetVisibility(Levels.red > .001f);
        const float A = 5.5f * Levels.white, B = 3.5f * Levels.red;
        const float Sum = A + B;
        Strip.Light->SetVisibility(Sum > .001f);
        if (Sum <= .001f) continue;
        Strip.Light->SetIntensity(FrontRoomsPhotometry::SpotLumens(Sum, Strip.Light->OuterConeAngle));
        Strip.Light->SetLightColor((White * A + Alarm * B) / Sum);
    }
    if (bDream && Eye.IsSet()) DreamOptics.UpdateShadows(DeltaSeconds,Eye.GetValue());
    if (LookBack) UpdateLookBackGrit(Mechanism->GetRootComponent()->GetComponentTransform());
}

void AFrontRoomsRunStudyMode::UpdateLookBackGrit(const FTransform& Corridor)
{
    if (!LookBackGrit) return;
    namespace Source = frontrooms::migration::run_recede::grit;
    TArray<const ULocalLightComponent*,TInlineAllocator<32>> Heads;
    TArray<const ULocalLightComponent*,TInlineAllocator<32>> Wrap;

    const auto Units=Emergency.GetUnits();
    if (!Units.IsEmpty())
        for (const auto& Head : Units.Last().Heads) Heads.Add(Head.Light.Get());
    for (const auto& Unit : Units)
        if (Unit.Cell!=INDEX_NONE)
            for (const auto& Head : Unit.Heads) Heads.Add(Head.Light.Get());
    for (const auto& Strip : Strips) Wrap.Add(Strip.Light.Get());
    for (const auto& Hall : LookBackHallLights) Wrap.Add(Hall.Get());
    Wrap.Add(ShortRoomSpot.Get());
    Wrap.Add(ShortRoomFill.Get());

    const auto Phase=Mechanism->GetLookBackAlarm().Current();
    auto Alarm=Source::Alarm::Armed;
    if (Phase==RunLookBack::Phase::Tripped) Alarm=Source::Alarm::Tripped;
    if (Phase==RunLookBack::Phase::Resetting) Alarm=Source::Alarm::Resetting;
    LookBackGrit->Submit(Mechanism->GetLookBackGritClock(),Mechanism->GetLookBack()->HeadLine(),
        Corridor,Alarm,LightClock,Heads,Wrap);
}

void AFrontRoomsRunStudyMode::EndPlay(const EEndPlayReason::Type Reason)
{
    ReleaseTreatment();
    Super::EndPlay(Reason);
}

void AFrontRoomsRunStudyMode::RestartPlayer(AController* NewPlayer)
{
    if (!NewPlayer || !Mechanism) return;
    RestartPlayerAtTransform(NewPlayer, FTransform(FRotator::ZeroRotator, FVector(-200., 0., 90.)));
    if (auto* Player = Cast<APlayerController>(NewPlayer)) Player->SetControlRotation(FRotator::ZeroRotator);
    auto* Walker=Cast<AFrontRoomsRunStudyWalker>(NewPlayer->GetPawn());
    if (!Walker) return;
    FrontRoomsStructuresGalleryWalkerBody::Restore(*Walker);
    Mechanism->SeedStudyArrival(*Walker);
    BindDreamWalker(*Walker);
}

bool AFrontRoomsRunStudyMode::CanUseStudyGoal() const
{
    if (!Mechanism || !GoalCollider) return false;
    if (DreamRun.IsReady()) return true;
    if (const auto* Leaves=Mechanism->GetLightLeaves()) return Leaves->DoorCanOpen();
    if (const auto* LookBack=Mechanism->GetLookBack()) return LookBack->DoorReachable();
    const auto Length=frontrooms::migration::run_study::DescribeLength(StudyPreferences.variant);
    if (Mechanism->IsStaticStudy()) return Length.StaticGoalCanOpen();
    const auto* Motion=Mechanism->GetMotion();
    return Motion && Length.final==42.f && Motion->Current().phase==frontrooms::migration::run_recede::Phase::Seated;
}

void AFrontRoomsRunStudyMode::TryGoal(AFrontRoomsRunStudyWalker& Walker)
{
    if (!Mechanism || !GoalCollider) return;
    if (FarShore.GetCycle())
    {
        if (auto* Player=Cast<APlayerController>(Walker.GetController()); Player && !FarShore.UseGoal(*Player))
            TryStudyHallReturn(Walker);
        return;
    }
    if (auto* Camera=Walker.FrontRoomsCamera.Get())
    {
        FVector Eye=Camera->GetComponentLocation(), Forward=Camera->GetForwardVector();
        if (DreamRun.IsReady())
        {
            FMinimalViewInfo View;
            Camera->GetCameraView(0.f,View);
            Eye=View.Location;
            Forward=View.Rotation.Vector();
        }
        FHitResult Hit;
        if (GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+240.*Forward,ECC_Visibility,
            FCollisionQueryParams(SCENE_QUERY_STAT(RunGoalUse),false,&Walker)))
        {
            if (Entrance.Use(Hit.GetComponent())) return;
            if (Hit.GetComponent()==GoalCollider)
            {
                if (CanUseStudyGoal()) SetGoalOpen(!bGoalOpen);
                return;
            }
        }
    }

    TryStudyHallReturn(Walker);
}

bool AFrontRoomsRunStudyMode::IsReducingFlashes() const
{
    return Mechanism ? Mechanism->IsReducingFlashes() : FrontRoomsProceduralLighting::GetReduceFlashing();
}

void AFrontRoomsRunStudyMode::ToggleLocalReduceFlashing()
{
    if (auto* World=GetWorld(); Mechanism && World)
        FrontRoomsStructuresGallery::SetSP7ReduceFlashing(*World,!FrontRoomsStructuresGallery::SP7ReduceFlashing(*World));
}

void AFrontRoomsRunStudyMode::PressLookBackAlarm()
{
    if (DreamRun.IsReady()) DreamRun.PressAlarm(IsReducingFlashes());
    else if (FarShore.GetCycle()) FarShore.PressAlarm();
    else if (Mechanism) Mechanism->PressLookBackAlarm();
}

void AFrontRoomsRunStudyMode::ResetLookBackRoom(AFrontRoomsRunStudyWalker& Walker)
{
    if (auto* Player=Cast<APlayerController>(Walker.GetController()); Mechanism && Player)
    {
        const FVector Before=Walker.GetActorLocation();
        if (DreamRun.IsReady())
        {
            SetGoalOpen(false);
            DreamRun.ResetRoom(Walker);
            UpdateShortRoom(0.f,false);
            DreamOptics.UpdateFeet(DreamRun.ReadFeet(Walker),DreamRun.GetPhase(),DreamRun.GetClock(),
                DreamRun.GetLook(),IsShortRoomVisible());
        }
        else if (FarShore.GetCycle()) FarShore.ResetRoom(*Player);
        else Mechanism->ResetLookBack(*Player);
        if (!Walker.GetActorLocation().Equals(Before,.01)) GoToStudyStop(Walker,0);
        RearmFrameChoices();
    }
}

void AFrontRoomsRunStudyWalker::CalcCamera(float DeltaSeconds,FMinimalViewInfo& OutResult)
{
    Super::CalcCamera(DeltaSeconds,OutResult);
    const auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsRunStudyMode>();
    if (!Mode || OutResult.ProjectionMode!=ECameraProjectionMode::Perspective || OutResult.AspectRatio<=0.f) return;
    const float Widening=Mode->GetLightLeavesCameraWidening(RunCameraMotion());
    if (Widening==0.f) return;

    const auto* LegacyY=IConsoleManager::Get().FindConsoleVariable(TEXT("r.UseLegacyMaintainYFOVViewMatrix"));
    const float ReferenceAspect=LegacyY && LegacyY->GetBool() && !OutResult.bConstrainAspectRatio ? 1.f : OutResult.AspectRatio;
    OutResult.FOV=frontrooms::migration::run_recede::light_leaves::AddVerticalFov(OutResult.FOV,ReferenceAspect,Widening);
}

void AFrontRoomsRunStudyMode::ToggleLookBackTailTiming(bool bReverse)
{
    if (DreamRun.IsReady()) DreamRun.ToggleBelt();
    else if (FarShore.GetCycle()) FarShore.ToggleGate();
    else
    {
        if (!Mechanism) return;
        if (Mechanism->GetLightLeaves()) Mechanism->CycleLightLeaves(bReverse);
        else Mechanism->ToggleLookBackTailTiming();
    }
}

void AFrontRoomsRunStudyWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    FrontRoomsStructuresGalleryWalkerBody::Bind(*Input,*this);
    Input->BindAction(TEXT("Interact"), IE_Pressed, this, &AFrontRoomsRunStudyWalker::TryGoal);
    auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsRunStudyMode>();
    if (Mode && Mode->GetMechanism())
    {
        for (const auto& Key : {EKeys::L,EKeys::N,EKeys::T,EKeys::F,EKeys::V,EKeys::B,EKeys::Y,EKeys::O,EKeys::H,
            EKeys::X,EKeys::R,EKeys::LeftBracket,EKeys::RightBracket})
            Input->BindKey(Key,IE_Pressed,Mode,&AFrontRoomsRunStudyMode::QueueStudyInput);
    }
}

void AFrontRoomsRunStudyWalker::TryGoal()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsRunStudyMode>()) Mode->TryGoal(*this);
}
