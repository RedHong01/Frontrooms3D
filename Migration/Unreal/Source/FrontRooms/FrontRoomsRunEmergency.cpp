#include "FrontRoomsRunEmergency.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsTracedLight.h"

#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsRunEmergencyOptics.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsRunRemoteCircuit.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsRunEmergency
{
    namespace
    {
        namespace Source = frontrooms::migration::run_rooms;
        namespace D9 = frontrooms::migration::run_d9;
        constexpr TCHAR StudyMaterials[] = TEXT("/Game/FrontRooms/RuntimeMaterials/RunStudy/");
        const FName LensDrive(TEXT("RunEmergencyEmission"));

        FVector Cm(FAlarmPoint P) { return FVector(P.z,P.x,P.y)*100.; }

        UStaticMesh* LoadKit(const TCHAR* Name)
        {
            const FString Object = FString::Printf(TEXT("%s_%s_LOD0"),Name,Name);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,
                *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),Name,*Object,*Object)));
        }

        UMaterialInterface* LoadStudyMaterial(const TCHAR* Name)
        {
            return FrontRoomsSurfaceBinding::PrepareForDraw(
                LoadObject<UMaterialInterface>(nullptr,*FString::Printf(TEXT("%s%s.%s"),StudyMaterials,Name,Name)));
        }

        int32 SlotIndex(UStaticMesh& Mesh, FName Wanted)
        {
            return Mesh.GetStaticMaterials().IndexOfByPredicate([Wanted](const FStaticMaterial& Slot)
            {
#if WITH_EDITORONLY_DATA
                if (Slot.ImportedMaterialSlotName == Wanted) return true;
#endif
                return Slot.MaterialSlotName == Wanted;
            });
        }

        template <typename T>
        T& Attach(AActor& Owner, USceneComponent& Parent, FVector At, FQuat Rotation,
            TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            auto* Component = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Parent);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeLocationAndRotation(At,Rotation);
            Parts.Add(Component);
            return *Component;
        }

        UStaticMeshComponent& Visual(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh,
            FVector At, FQuat Rotation, TArray<TWeakObjectPtr<USceneComponent>>& Parts, FVector Scale = FVector::OneVector,
            D9::Receiver Class = D9::Receiver::Unit)
        {
            auto& Component = Attach<UStaticMeshComponent>(Owner,Parent,At,Rotation,Parts);
            Component.SetRelativeScale3D(Scale);
            Component.SetStaticMesh(&Mesh);
            Component.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component.SetCanEverAffectNavigation(false);
            Component.SetCastShadow(false);
            Component.SetAffectDistanceFieldLighting(false);
            FrontRoomsRunD9::Mark(Component,Class);
            Component.RegisterComponent();
            return Component;
        }
    }

    bool FState::Build(AActor& Owner, USceneComponent& Parent, const FRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        if (!Units.IsEmpty()) return true;
        const FAlarmLayout Layout{Frame.cells};
        if (Frame.cells < 7 || Frame.cells > 14) return false;
        auto* Cabinet = LoadKit(TEXT("Kit_EmergencyTwinHead"));
        auto* Yoke = LoadKit(TEXT("Kit_EmergencyTwinHead_Yoke"));
        auto* Lamp = LoadKit(TEXT("Kit_EmergencyTwinHead_Lamp"));
        auto* Feed = LoadKit(TEXT("Kit_ConduitEMT"));
        auto* Remote = FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/RemotePlate/Models/ZL_RPLATE/ZL_RPLATE_Housing_L0.ZL_RPLATE_Housing_L0")));
        auto* LensMaterial = LoadStudyMaterial(TEXT("M_RunStudy_SealedBeamLens"));
        auto* PilotMaterial = LoadStudyMaterial(TEXT("M_RunStudy_NeonPilot"));
        auto* Cookie = FrontRoomsRunEmergencyOptics::Load(FrontRoomsRunEmergencyOptics::EOptic::FloodCookie);
        auto* GoalCookie = FrontRoomsRunEmergencyOptics::Load(FrontRoomsRunEmergencyOptics::EOptic::GoalCookie);
        auto* BeamMaterial = FrontRoomsRunEmergencyOptics::Load(FrontRoomsRunEmergencyOptics::EOptic::Beam);
        auto* BeamMesh = BeamMaterial ? FrontRoomsRunEmergencyOptics::CreateMesh(Owner,*BeamMaterial,
            FrontRoomsRunEmergencyOptics::EOptic::Beam) : nullptr;
        if (!Cabinet || !Yoke || !Lamp || !Feed || !Remote || !LensMaterial || !PilotMaterial ||
            !Cookie || !GoalCookie || !BeamMaterial || !BeamMesh)
        {
            UE_LOG(LogTemp, Warning, TEXT("Run emergency fixtures could not load their authored meshes and materials."));
            return false;
        }
        const int32 PilotSlot = SlotIndex(*Cabinet,TEXT("Run_NeonPilot"));
        const int32 LensSlot = SlotIndex(*Lamp,TEXT("Run_SealedBeamLens"));
        if (PilotSlot == INDEX_NONE || LensSlot == INDEX_NONE)
        {
            UE_LOG(LogTemp, Warning, TEXT("Run emergency fixtures could not find the authored pilot and lens slots."));
            return false;
        }

        constexpr float FeedY = 2.45f - .0955f + .1965f;
        const FQuat RoomRotation = FVector(Frame.axis.y,Frame.axis.x,0.).Rotation().Quaternion();
        const auto Warm = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f,.84f,.64f));
        Units.Reserve(Layout.HeadCount()/2);
        for (int32 I = 0; I < Layout.HeadCount()/2; ++I)
        {
            const auto Placement = Source::UnitPlacement(Layout,I);
            const FQuat UnitRotation(FVector::UpVector,FMath::DegreesToRadians(-90. * Placement.side));
            auto& Root = Attach<USceneComponent>(Owner,Parent,Cm(Frame.ToMap(Placement.origin)),RoomRotation*UnitRotation,Parts);
            Root.RegisterComponent();
            FUnit& Unit = Units.AddDefaulted_GetRef();
            Unit.Root = &Root;
            Unit.bRemote = Placement.remote;
            Unit.Housing = &Visual(Owner,Root,Placement.remote ? *Remote : *Cabinet,FVector::ZeroVector,FQuat::Identity,Parts);
            if (!Placement.remote)
            {
                Unit.Pilot = Unit.Housing->CreateDynamicMaterialInstance(PilotSlot,PilotMaterial);
                Unit.Feed = &Visual(Owner,Root,*Feed,FVector(1.85,0.,19.65),FQuat::Identity,Parts,
                    FVector(1.,1.,Source::Ceiling-FeedY));
            }

            for (int32 Number = 0; Number < 2; ++Number)
            {
                auto& Head = Unit.Heads[Number];
                Head.Source = Source::UnitHead(Layout,I*2+Number);
                const FVector Direction = (Cm(Head.Source.aim)-Cm(Head.Source.pivot)).GetSafeNormal();
                const FVector Flat(Direction.X,Direction.Y,0.);
                const FQuat Yaw = FRotationMatrix::MakeFromXZ(Flat.GetSafeNormal(),FVector::UpVector).ToQuat();
                const FQuat Pitch = FRotationMatrix::MakeFromXZ(Direction,FVector::UpVector).ToQuat();
                auto& Bracket = Visual(Owner,Root,*Yoke,FVector(5.928,Number == 0 ? 11.2 : -11.2,20.1),
                    UnitRotation.Inverse()*Yaw,Parts);
                auto& Lens = Visual(Owner,Bracket,*Lamp,FVector(0.,0.,8.5),Yaw.Inverse()*Pitch,Parts);
                Head.Yoke = &Bracket;
                Head.Lamp = &Lens;
                Head.Lens = Lens.CreateDynamicMaterialInstance(LensSlot,LensMaterial);

                auto& Cone = Visual(Owner,Lens,*BeamMesh,FVector(5.,0.,0.),FQuat::Identity,Parts,FVector::OneVector,D9::Receiver::None);
                Head.Beam = &Cone;
                Head.BeamRadiance = Cone.CreateDynamicMaterialInstance(0,BeamMaterial);
                Cone.SetVisibility(false);

                auto& Light = Attach<USpotLightComponent>(Owner,Lens,FVector(6.6,0.,0.),FQuat::Identity,Parts);
                Head.Light = &Light;
                Light.SetAttenuationRadius(Head.Source.range*100.f);
                Light.SetOuterConeAngle(Head.Source.outerFull*.5f);
                Light.SetInnerConeAngle(Head.Source.innerFull*.5f);
                Light.SetIntensityUnits(ELightUnits::Candelas);
                Light.SetUseInverseSquaredFalloff(true);
                Light.SetLightColor(Warm);
                Light.SetIntensity(0.f);
                Light.SetVisibility(false);
                Light.SetCastShadows(true);
                Light.SetIndirectLightingIntensity(0.f);
                FrontRoomsTracedLight::SetLightFunction(Light, Head.Source.goal ? GoalCookie : Cookie);
                Light.SetLightFunctionDisabledBrightness(1.f);
                Light.RegisterComponent();
            }
        }
        if (!FrontRoomsRunRemoteCircuit::Mount(Owner,Parent,Frame,Parts))
            UE_LOG(LogTemp, Warning, TEXT("Run emergency remote circuit could not load its original EMT components."));
        Update(Layout,FAlarm{},std::nullopt);
        return true;
    }

    void FState::Update(const FAlarmLayout& Layout, const FAlarm& Alarm, const std::optional<FAlarmPoint>& Viewer)
    {
        // The source has no bounce here. Where the light is traced the corridor gives it back by itself.
        const float Bounce = FrontRoomsPanelLight::Bounce(FrontRoomsTracedLight::IsLive());
        for (int32 I = 0; I < Units.Num(); ++I)
        {
            const auto& Unit = Units[I];
            if (auto* Pilot = Unit.Pilot.Get())
            {
                const float PilotLevel = Source::UnitDrive(Layout,Alarm,I*2).pilot;
                Pilot->SetVectorParameterValue(LensDrive,
                    FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(2.6f,.20f,.10f)*PilotLevel));
            }
            for (int32 Number = 0; Number < 2; ++Number)
            {
                const auto& Head = Unit.Heads[Number];
                const auto& Optic = Head.Source;
                const float Level = Source::UnitDrive(Layout,Alarm,I*2+Number).head;
                const bool bOn = Level > .0005f;
                if (auto* Lens = Head.Lens.Get())
                    Lens->SetVectorParameterValue(LensDrive,
                        FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f,.84f,.64f)*(8.f*Level)));
                if (auto* Cone = Head.Beam.Get()) Cone->SetVisibility(bOn);
                if (auto* BeamDrive = Head.BeamRadiance.Get()) FrontRoomsRunEmergencyOptics::SetBeam(*BeamDrive,Level);
                if (auto* Light = Head.Light.Get())
                {
                    const FVector Local = Cm(Optic.pivot) + (Cm(Optic.aim)-Cm(Optic.pivot)).GetSafeNormal()*6.6;
                    const float Cull = Viewer && !Optic.goal ?
                        Source::EmergencyCull(Layout,*Viewer,{float(Local.Y*.01),float(Local.Z*.01),float(Local.X*.01)}) : 1.f;
                    Light->SetIntensity(Optic.sourceIntensity*Level*Cull*CandelaPerSourceUnit);
                    Light->SetIndirectLightingIntensity(Bounce);
                    Light->SetVisibility(bOn && Cull > 0.f);
                }
            }
        }
    }
}
