#include "FrontRoomsRunServiceProps.h"

#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Math/RotationMatrix.h"
#include "Misc/PackageName.h"
#include "../../../UnrealCore/FrontRoomsRunServiceProps.hpp"

namespace FrontRoomsRunServiceProps
{
    namespace
    {
        namespace Run = frontrooms::migration::run_rooms;
        namespace Source = frontrooms::migration::run_service_props;
        namespace D9 = frontrooms::migration::run_d9;

        struct FLodSource
        {
            Run::AlarmPoint Minimum, Maximum;
            float Metres[3];
        };

        // Imported prefab bounding boxes and sidecar thresholds, pin 58356626.
        constexpr FLodSource Sources[] = {
            {{-0.0689999982714653f, -0.003999993205070496f, 0.0f}, {0.0689999982714653f, 0.18400000035762787f, 0.08399999886751175f}, {2.0f, 6.0f, 25.0f}},
            {{-0.07620000094175339f, -0.07620000094175339f, -2.447837710306544E-09f}, {0.07620000094175339f, 0.07620000094175339f, 0.0794999971985817f}, {2.0f, 6.0f, 25.0f}},
            {{-0.46000000834465027f, 0.0f, -0.25999999046325684f}, {0.46000000834465027f, 0.9211227297782898f, 0.25999999046325684f}, {4.0f, 20.0f, 0.0f}},
            {{-0.7750000357627869f, 0.0f, -0.28299999237060547f}, {0.559999942779541f, 1.4044418334960938f, 0.28299999237060547f}, {4.0f, 12.0f, 0.0f}},
            {{-0.26899999380111694f, 0.0f, -0.31053975224494934f}, {0.26899999380111694f, 1.1854761838912964f, 0.32077062129974365f}, {5.800000190734863f, 12.0f, 0.0f}},
            {{-0.4000000059604645f, 0.9599999189376831f, 0.0f}, {0.4000000059604645f, 1.7300496101379395f, 0.21199999749660492f}, {6.0f, 18.0f, 60.0f}},
            {{-0.4569999873638153f, 0.216744527220726f, 0.0f}, {0.4819999933242798f, 2.062000036239624f, 0.2870892882347107f}, {5.0f, 15.0f, 50.0f}},
            {{-0.12700000405311584f, -0.08900000154972076f, 0.00020000006770715117f}, {0.12700000405311584f, 0.08900000154972076f, 0.003399999812245369f}, {2.0f, 6.0f, 25.0f}},
        };
        static_assert(UE_ARRAY_COUNT(Sources) == UE_ARRAY_COUNT(Source::Names));

        FVector Axes(Run::AlarmPoint Point) { return FVector(Point.z,Point.x,Point.y); }

        FString Name(size_t Index)
        {
            return UTF8_TO_TCHAR(Source::Names[Index].data());
        }

        FSoftObjectPath MeshPath(size_t Index, int32 Lod)
        {
            const FString Kit = Name(Index);
            const FString Mesh = FString::Printf(TEXT("%s_%s_LOD%d"),*Kit,*Kit,Lod);
            return FSoftObjectPath(FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),*Kit,*Mesh,*Mesh));
        }

        UStaticMesh* Load(size_t Index, int32 Lod)
        {
            return Cast<UStaticMesh>(MeshPath(Index,Lod).TryLoad());
        }

        TArray<TSharedPtr<FJsonValue>> VectorField(Run::AlarmPoint Point)
        {
            return {
                MakeShared<FJsonValueNumber>(Point.x),
                MakeShared<FJsonValueNumber>(Point.y),
                MakeShared<FJsonValueNumber>(Point.z)
            };
        }

        FJsonObject LodMetadata(const FLodSource& Authored)
        {
            FJsonObject Object;
            Object.SetArrayField(TEXT("boundsMin"), VectorField(Authored.Minimum));
            Object.SetArrayField(TEXT("boundsMax"), VectorField(Authored.Maximum));
            TArray<TSharedPtr<FJsonValue>> Distances;
            for (float Metres : Authored.Metres)
                Distances.Add(MakeShared<FJsonValueNumber>(Metres));
            Object.SetArrayField(TEXT("lodDistances"), MoveTemp(Distances));
            return Object;
        }

        template<class T>
        T* Attach(AActor& Owner, USceneComponent& Parent, FName Tag,
            TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            auto* Result = NewObject<T>(&Owner,NAME_None,RF_Transient);
            Owner.AddInstanceComponent(Result);
            Result->SetupAttachment(&Parent);
            Result->SetMobility(EComponentMobility::Movable);
            Result->SetCanEverAffectNavigation(false);
            Result->ComponentTags.Add(Tag);
            Parts.Add(Result);
            return Result;
        }
    }

    bool Mount(AActor& Owner, USceneComponent& Parent, const Run::PlainRoomFrame& Frame,
        const Run::PlainDressing& Dressing, TArray<TWeakObjectPtr<USceneComponent>>& Parts, FOptions Options)
    {
        const auto Layout = Source::Plan({Frame.cells},Dressing,Options.EntranceHinge,Options.bP20,Options.bHandheld);
        UStaticMesh* Meshes[UE_ARRAY_COUNT(Sources)]{};
        for (const auto& Placement : Layout)
        {
            const size_t Index = static_cast<size_t>(Placement.kit);
            if (Meshes[Index]) continue;
            Meshes[Index] = FrontRoomsSurfaceBinding::PrepareMeshForDraw(Load(Index,0));
            if (!Meshes[Index]) return false;
        }

        UWorld* World = Owner.GetWorld();
        auto* Lod = World ? World->GetSubsystem<UFrontRoomsOfficeKitLodSubsystem>() : nullptr;
        for (const auto& Placement : Layout)
        {
            const size_t Index = static_cast<size_t>(Placement.kit);
            const FString Kit = Name(Index);
            auto* Model = Attach<UStaticMeshComponent>(Owner,Parent,FName(*Kit),Parts);
            const FVector Point = Axes(Frame.ToMap(Placement.position))*100.;
            const auto& F = Placement.forward;
            const FVector Ahead(Frame.axis.y*F.z-Frame.axis.x*F.x,Frame.axis.y*F.x+Frame.axis.x*F.z,F.y);
            Model->SetRelativeLocationAndRotation(Point,FRotationMatrix::MakeFromXZ(Ahead,FVector::UpVector).Rotator());
            Model->SetStaticMesh(Meshes[Index]);
            Model->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Model->SetCastShadow(Placement.shadows);
            const auto Receiver = D9::Classify(Placement.position.y+Sources[Index].Minimum.y);
            FrontRoomsRunD9::Mark(*Model,Receiver);
            Model->RegisterComponent();

            if (Placement.collision)
            {
                auto* Box = Attach<UBoxComponent>(Owner,*Model,FName(*(Kit+TEXT(".Collision"))),Parts);
                Box->SetRelativeLocation(Axes(Placement.collision->centre)*100.);
                Box->SetBoxExtent(Axes(Placement.collision->size)*50.);
                Box->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
                Box->SetCollisionEnabled(ECollisionEnabled::QueryAndPhysics);
                Box->SetGenerateOverlapEvents(false);
                Box->RegisterComponent();
            }

            if (!Lod) continue;
            TArray<TObjectPtr<UStaticMeshComponent>> ViewMeshes;
            Lod->Track(*Model,LodMetadata(Sources[Index]),ViewMeshes);
            for (UStaticMeshComponent* Draw : ViewMeshes)
            {
                Draw->ComponentTags.Add(TEXT("FrontRooms.RunService.View"));
                FrontRoomsRunD9::Mark(*Draw,Receiver);
                Parts.Add(Draw);
            }
        }
        return true;
    }

#if WITH_EDITOR
    TOptional<bool> BakeAvailableLodMaterials()
    {
        bool bAny = false;
        for (size_t Index = 0; Index < UE_ARRAY_COUNT(Sources); ++Index)
            for (int32 Tier = 0; Tier < 3; ++Tier)
                bAny |= FPackageName::DoesPackageExist(MeshPath(Index,Tier).GetLongPackageName());
        if (!bAny) return {};
        return BakeLodMaterials();
    }

    bool BakeLodMaterials()
    {
        TArray<UStaticMesh*> Meshes;
        for (size_t Index = 0; Index < UE_ARRAY_COUNT(Sources); ++Index)
        {
            for (int32 Tier = 0; Tier < 3; ++Tier)
            {
                UStaticMesh* Mesh = Load(Index,Tier);
                if (!Mesh) return false;
                Meshes.Add(Mesh);
            }
        }
        return FrontRoomsOfficeKitLod::BakeMaterialsFor(Meshes);
    }
#endif
}
