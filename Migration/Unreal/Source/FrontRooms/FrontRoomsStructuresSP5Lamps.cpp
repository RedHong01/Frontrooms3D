#include "FrontRoomsStructuresSP5Lamps.h"

#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsRunArtMaterials.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTracedLight.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsStructuresSP5
{
    namespace
    {
        namespace Source=frontrooms::migration::sp5_lights;
        namespace Policy=frontrooms::migration::structures_sp3::lighting;
        using Circuit=Source::Circuit;
        constexpr TCHAR MeshRoot[]=TEXT("/Game/FrontRooms/UnityImported/Props/");
        constexpr TCHAR MaterialRoot[]=TEXT("/Game/FrontRooms/UnityImported/Materials/");
        constexpr TCHAR StudyMaterials[]=TEXT("/Game/FrontRooms/RuntimeMaterials/RunStudy/");
        const FName RunDrive(FrontRoomsRunArt::EmissionParameter);
        const FName BeamDrive(TEXT("RunEmergencyEmission"));
        const FName PilotDrive(FrontRoomsDoorLeakMaterial::ColorParameter);

        FVector Convert(Source::Vec3 V) { return FVector(V.z,V.x,V.y); }
        FVector Cm(Source::Vec3 V) { return Convert(V)*100.; }
        FTransform Pose(Source::Pose V)
        {
            return FTransform(FRotationMatrix::MakeFromXZ(Convert(V.forward),Convert(V.up)).ToQuat(),Cm(V.at));
        }
        FLinearColor Color(Source::Vec3 V) { return FLinearColor(V.x,V.y,V.z); }
        FLinearColor TypedDrive(Source::Vec3 V) { return FrontRoomsLampLens::LinearPropertyBlockEmission(Color(V)); }

        UStaticMesh* LoadMesh(const TCHAR* Prefix,const TCHAR* Name)
        {
            const FString Path=FString(MeshRoot)+Prefix+TEXT("/")+Name+TEXT(".")+Name;
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,*Path));
        }

        UStaticMesh* Kit(const TCHAR* Name)
        {
            return LoadMesh(Name,*(FString(Name)+TEXT("_")+Name+TEXT("_LOD0")));
        }

        UMaterialInterface* LoadMaterial(const TCHAR* Name,const TCHAR* Folder=MaterialRoot)
        {
            return FrontRoomsSurfaceBinding::PrepareForDraw(
                LoadObject<UMaterialInterface>(nullptr,*(FString(Folder)+Name+TEXT(".")+Name)));
        }

        struct FModel
        {
            UStaticMesh* Housing=nullptr;
            UStaticMesh* Lens=nullptr;
            UMaterialInterface* Material=nullptr;
        };

        struct FModels
        {
            FModel Strip, Globe, WallPack, DockArm;
            UStaticMesh* StripRed=nullptr;
            UMaterialInterface* StripRedMaterial=nullptr;
            UStaticMesh* Cabinet=nullptr;
            UStaticMesh* Remote=nullptr;
            UStaticMesh* Yoke=nullptr;
            UStaticMesh* SealedBeam=nullptr;
            UStaticMesh* Pilot=nullptr;
            UMaterialInterface* PilotMaterial=nullptr;
            UMaterialInterface* BeamMaterial=nullptr;

            bool Load()
            {
                const auto Fixture=[](const TCHAR* Folder,const TCHAR* Name)
                {
                    const FString Prefix=FString(TEXT("Lamps/"))+Folder+TEXT("/Models/")+Name;
                    const FString Mesh=FString(Name);
                    return FModel{LoadMesh(*Prefix,*(Mesh+TEXT("_Housing_L0"))),
                        LoadMesh(*Prefix,*(Mesh+TEXT("_Lens"))),LoadMaterial(*(TEXT("M_")+Mesh+TEXT("_Lens")))};
                };
                Strip=Fixture(TEXT("Strip"),TEXT("ZL_STRIP"));
                Globe=Fixture(TEXT("Globe"),TEXT("ZL_GLOBE"));
                WallPack=Fixture(TEXT("WallPack"),TEXT("ZL_WALLPACK"));
                DockArm=Fixture(TEXT("DockArm"),TEXT("ZL_DOCKARM"));
                StripRed=LoadMesh(TEXT("Lamps/Strip/Models/ZL_STRIP"),TEXT("ZL_STRIP_LensRed"));
                StripRedMaterial=LoadMaterial(TEXT("M_ZL_STRIP_Red"));
                Cabinet=Kit(TEXT("Kit_EmergencyTwinHead"));
                Remote=LoadMesh(TEXT("Lamps/RemotePlate/Models/ZL_RPLATE"),TEXT("ZL_RPLATE_Housing_L0"));
                Yoke=Kit(TEXT("Kit_EmergencyTwinHead_Yoke"));
                SealedBeam=Kit(TEXT("Kit_EmergencyTwinHead_Lamp"));
                Pilot=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
                PilotMaterial=FrontRoomsSurfaceBinding::PrepareForDraw(
                    LoadObject<UMaterialInterface>(nullptr,FrontRoomsDoorLeakMaterial::ObjectPath));
                BeamMaterial=LoadMaterial(TEXT("M_RunStudy_SealedBeamLens"),StudyMaterials);
                for (const auto* Model : {&Strip,&Globe,&WallPack,&DockArm})
                    if (!Model->Housing || !Model->Lens || !Model->Material) return false;
                return StripRed && StripRedMaterial && Cabinet && Remote && Yoke && SealedBeam &&
                    Pilot && PilotMaterial && BeamMaterial;
            }
        };

        template<class T>
        T& Part(AActor& Owner,USceneComponent& Root,TArray<TWeakObjectPtr<USceneComponent>>& Parts,
            const FTransform& Transform)
        {
            T* Item=NewObject<T>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Item);
            Item->SetupAttachment(&Root);
            Item->SetMobility(EComponentMobility::Movable);
            Item->SetRelativeTransform(Transform);
            Parts.Add(Item);
            return *Item;
        }

        UStaticMeshComponent& Model(AActor& Owner,USceneComponent& Root,TArray<TWeakObjectPtr<USceneComponent>>& Parts,
            UStaticMesh& Asset,const FTransform& Transform)
        {
            auto& Draw=Part<UStaticMeshComponent>(Owner,Root,Parts,Transform);
            Draw.SetStaticMesh(&Asset);
            Draw.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Draw.SetGenerateOverlapEvents(false);
            Draw.SetCanEverAffectNavigation(false);
            Draw.SetCastShadow(false);
            Draw.SetAffectDistanceFieldLighting(false);
            Draw.RegisterComponent();
            return Draw;
        }

        UMaterialInstanceDynamic* Lens(UStaticMeshComponent& Draw,UMaterialInterface& Finish,
            const FName Drive,const TCHAR* NamedSlot=nullptr)
        {
            int32 Index=0;
            if (NamedSlot)
            {
                const FName Wanted(NamedSlot);
                Index=Draw.GetStaticMesh()->GetStaticMaterials().IndexOfByPredicate([&](const FStaticMaterial& Entry)
                {
                    return Entry.MaterialSlotName==Wanted
#if WITH_EDITORONLY_DATA
                        || Entry.ImportedMaterialSlotName==Wanted
#endif
                        ;
                });
            }
            FLinearColor Exists;
            if (Index==INDEX_NONE || !Finish.GetVectorParameterValue(FMaterialParameterInfo(Drive),Exists)) return nullptr;
            return Draw.CreateDynamicMaterialInstance(Index,&Finish);
        }

    }

    bool FLamps::Build(AActor& Owner,USceneComponent& Root,int32 FirstShadowOrdinal)
    {
        Reset();
        FModels Art;
        if (!Art.Load())
        {
            LastError=TEXT("SP5 authored fixtures require their original Strip/Globe, WallPack/DockArm and SP7 emergency assets.");
            return false;
        }
        Actor=&Owner;
        int32 Ordinal=FirstShadowOrdinal;
        bool bComplete=true;
        Source::Layout([&](Source::Lamp Authored)
        {
            auto& Entry=Slots.AddDefaulted_GetRef();
            Entry.Circuit=Authored.circuit;
            Entry.State.spec.view=Authored.view;
            Entry.State.spec.forcedShadow=Authored.forceShadow;
            const bool bStrip=Authored.circuit==Circuit::CorridorStrip || Authored.circuit==Circuit::DockStrip;
            Entry.State.spec.hasLens=bStrip;
            Entry.State.ordinal=Ordinal++;
            const auto World=Authored.emitter+Source::Site;
            Entry.State.mode=Policy::Roll({World.x,World.y,World.z},!bStrip,5);
            const FModel* Fixture=nullptr;
            switch (Authored.circuit)
            {
                case Circuit::Closet: Fixture=&Art.Globe; break;
                case Circuit::Sodium: Fixture=&Art.WallPack; break;
                case Circuit::CorridorStrip: case Circuit::DockStrip: Fixture=&Art.Strip; break;
                case Circuit::DockArm: Fixture=&Art.DockArm; break;
                case Circuit::Battery: break;
            }
            if (Fixture)
            {
                const FTransform Transform=Pose(Authored.mount);
                Model(Owner,Root,Parts,*Fixture->Housing,Transform);
                auto& White=Model(Owner,Root,Parts,*Fixture->Lens,Transform);
                auto* EntryLens=Lens(White,*Fixture->Material,RunDrive);
                Entry.White.Add(EntryLens);
                bComplete&=EntryLens!=nullptr;
                if (bStrip)
                {
                    auto& Red=Model(Owner,Root,Parts,*Art.StripRed,Transform);
                    Entry.Red=Lens(Red,*Art.StripRedMaterial,RunDrive);
                    bComplete&=Entry.Red.IsValid();
                }
            }
            else
            {
                const auto Hardware=Source::HeadArt(Authored.mount.at,Authored.mount.forward,Authored.twin);
                Model(Owner,Root,Parts,*(Authored.twin?Art.Cabinet:Art.Remote),Pose(Hardware.base));
                for (int32 I=0;I<2;++I)
                {
                    Model(Owner,Root,Parts,*Art.Yoke,Pose(Hardware.yokes[I]));
                    auto& Beam=Model(Owner,Root,Parts,*Art.SealedBeam,Pose(Hardware.sealedBeams[I]));
                    auto* BeamLens=Lens(Beam,*Art.BeamMaterial,BeamDrive,TEXT("Run_SealedBeamLens"));
                    Entry.White.Add(BeamLens);
                    bComplete&=BeamLens!=nullptr;
                }
                if (Authored.twin)
                {
                    auto& Pilot=Model(Owner,Root,Parts,*Art.Pilot,
                        FTransform(FQuat::Identity,Cm(Hardware.pilot),FVector(.015)));
                    Entry.Pilot=Lens(Pilot,*Art.PilotMaterial,PilotDrive);
                    bComplete&=Entry.Pilot.IsValid();
                }
            }

            auto& Spot=Part<UFrontRoomsPanelLightComponent>(Owner,Root,Parts,
                FTransform(Convert(Authored.aim).Rotation(),Cm(Authored.emitter)));
            Spot.SetInnerConeAngle(Authored.inner*.5f);
            Spot.SetOuterConeAngle(Authored.outer*.5f);
            Spot.SetAttenuationRadius(Authored.range*100.f);
            Spot.SetIntensityUnits(ELightUnits::Candelas);
            Entry.PeakIntensity=FrontRoomsPhotometry::CandelaPerUnityIntensity*Authored.intensity;
            Spot.SetLightColor(TypedDrive(Authored.tint));
            Spot.SetCastShadows(false);
            Spot.SetVisibility(false);
            if (bStrip || Authored.circuit==Circuit::Closet)
            {
                FBox Seen=Fixture->Lens->GetBoundingBox().TransformBy(Pose(Authored.mount));
                // The strip in the riser shaft reaches into the wall beside it, which would shade that part of its light.
                constexpr double ShaftWall=142.;
                if (Authored.circuit==Circuit::CorridorStrip) Seen.Max.Y=FMath::Min(Seen.Max.Y,ShaftWall);
                Spot.SetLens(Seen);
            }
            Spot.RegisterComponent();
            Entry.Light=&Spot;
        });

        if (!bComplete)
        {
            Reset();
            LastError=TEXT("SP5 fixture lenses must expose the existing native emission drives before mounting.");
            return false;
        }
        return true;
    }

    void FLamps::Reset()
    {
        if (auto* Owner=Actor.Get())
            for (auto& Entry:Parts)
                if (auto* Item=Entry.Get())
                {
                    Owner->RemoveInstanceComponent(Item);
                    Item->DestroyComponent();
                }
        Parts.Reset();
        Slots.Reset();
        Actor.Reset();
        LastError.Reset();
        PreviousTrip.Reset();
    }

    void FLamps::Tick(const Source::State& Run,float DeltaSeconds,const FVector& Eye,bool bReduceFlashing,bool bGameModes)
    {
        const bool bTripChanged=!PreviousTrip.IsSet() || PreviousTrip.GetValue()!=Run.Tripped();
        PreviousTrip=Run.Tripped();
        const bool bTraced=FrontRoomsTracedLight::IsLive();
        for (auto& Entry:Slots)
        {
            auto* Light=Entry.Light.Get();
            if (!Light) continue;
            auto& State=Entry.State;
            State.spec.scale=Source::CircuitOn(Entry.Circuit,Run)?1.f:0.f;
            const bool bPowerChanged=Entry.LastPower!=State.spec.scale;
            Entry.LastPower=State.spec.scale;
            State.RefreshBudget(FrontRoomsPanelLight::FadeDistance(float(FVector::Distance(Eye,Light->GetComponentLocation())*.01),bTraced),
                true,false);
            State.TickMode(DeltaSeconds,true,true,bReduceFlashing,bGameModes);
            const auto& Drive=State.output;
            const float Peak=Entry.PeakIntensity*Drive.direct;
            if (Light->Intensity!=Peak) Light->SetIntensity(Peak);
            if (Light->IsVisible()!=Drive.visible) Light->SetVisibility(Drive.visible);
            const bool bShadow=Drive.shadow || (bTraced && Drive.visible);
            if (Light->CastShadows!=bShadow) Light->SetCastShadows(bShadow);
            const bool bBattery=Entry.Circuit==Circuit::Battery;
            const bool bStrip=Entry.Circuit==Circuit::CorridorStrip || Entry.Circuit==Circuit::DockStrip;
            if (bPowerChanged || (bStrip && Drive.writeLens))
            {
                FLinearColor Emission=FLinearColor::Black;
                if (bStrip) Emission=TypedDrive(Source::RunTint*(2.6f*State.modeLevel*State.spec.scale));
                else if (bBattery && Run.Tripped()) Emission=TypedDrive(Source::Flood*8.f);
                else if (Entry.Circuit==Circuit::Sodium) Emission=TypedDrive(Source::Sodium*2.4f);
                else if (Entry.Circuit==Circuit::Closet) Emission=TypedDrive(Source::RunTint*2.f);
                else if (Entry.Circuit==Circuit::DockArm && !Run.Tripped()) Emission=TypedDrive(Source::DockTint*2.6f);
                for (auto& Weak:Entry.White)
                    if (auto* White=Weak.Get()) White->SetVectorParameterValue(bBattery?BeamDrive:RunDrive,Emission);
            }
            if (auto* Red=Entry.Red.Get(); Red && bTripChanged)
                Red->SetVectorParameterValue(RunDrive,Run.Tripped()?Color(Source::RedTubeLinear):TypedDrive(Source::RedTubeBounce));
            if (auto* Pilot=Entry.Pilot.Get(); Pilot && bTripChanged)
                Pilot->SetVectorParameterValue(PilotDrive,TypedDrive(Run.Tripped()?Source::PilotOff:Source::PilotOn));
        }
    }
}

