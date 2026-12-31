#include "FrontRoomsStationRoomTrim.h"
#include "FrontRoomsSurfaceBinding.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "UDynamicMesh.h"

namespace FrontRoomsStationRoomTrim
{
    namespace
    {
        using namespace frontrooms::station_room_trim;

        UDynamicMeshComponent* MountPart(AActor& Owner, USceneComponent& Root,
            const Mesh& Source, const TCHAR* MaterialName, const TCHAR* PartTag, bool bCastsShadows, bool bVisible)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), MaterialName, MaterialName);
            auto* Material = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path));
            if (!Material || Source.triangles.empty()) return nullptr;

            UE::Geometry::FDynamicMesh3 Mesh;
            Mesh.EnableAttributes();
            auto* Normals = Mesh.Attributes()->PrimaryNormals();
            auto* UV0 = Mesh.Attributes()->PrimaryUV();
            for (const auto& V : Source.vertices)
            {
                Mesh.AppendVertex(FVector(V.position.z, V.position.x, V.position.y) * 100.);
                Normals->AppendElement(FVector3f(V.normal.z, V.normal.x, V.normal.y));
                UV0->AppendElement({V.uv.u, 1.f - V.uv.v});
            }
            for (const auto& Triangle : Source.triangles)
            {
                // The source uses the mathematical cross as its facing. Unreal's raster needs the opposite winding.
                const UE::Geometry::FIndex3i Corners(Triangle[0], Triangle[2], Triangle[1]);
                const int32 Index = Mesh.AppendTriangle(Corners);
                if (Index < 0) continue;
                Normals->SetTriangle(Index, Corners);
                UV0->SetTriangle(Index, Corners);
            }

            auto* Part = NewObject<UDynamicMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->ComponentTags.Add(FName(PartTag));
            Part->SetupAttachment(&Root);
            Part->SetMaterial(0, Material);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetLightingChannels(true, false, true);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(bCastsShadows);
            Part->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
            Part->SetVisibleInRayTracing(bCastsShadows);  // the flat strips have no light of their own to give
            Part->SetVisibility(bVisible);
            Part->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
            Part->GetDynamicMesh()->SetMesh(MoveTemp(Mesh));
            Part->RegisterComponent();
            return Part;
        }
        void AddTrim(AActor& Owner, USceneComponent& Root, const Room& RoomLayout, float SouthFace,
            bool bVisible, TArray<TWeakObjectPtr<USceneComponent>>& Group)
        {
            const Trim Geometry = Build(RoomLayout, SouthFace);
            if (auto* Rail = MountPart(Owner, Root, Geometry.rail, TEXT("M_Station_CrashRail"),
                TEXT("FrontRooms.Station.CrashRail"), true, bVisible)) Group.Add(Rail);
            if (auto* Base = MountPart(Owner, Root, Geometry.base, TEXT("M_Station_Base"),
                TEXT("FrontRooms.Station.Base"), false, bVisible)) Group.Add(Base);
            if (auto* Border = MountPart(Owner, Root, Geometry.border, TEXT("M_Station_FloorBorder"),
                TEXT("FrontRooms.Station.FloorBorder"), false, bVisible)) Group.Add(Border);
        }

        UStaticMeshComponent* MountPanel(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube,
            UMaterialInterface& Material, const Panel& Geometry, FName Tag, bool bVisible)
        {
            auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->ComponentTags.Add(Tag);
            Part->SetupAttachment(&Root);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetStaticMesh(&Cube);
            Part->SetMaterial(0, &Material);
            Part->SetRelativeLocation(FVector(Geometry.center.z, Geometry.center.x, Geometry.center.y) * 100.);
            Part->SetRelativeScale3D(FVector(Geometry.size.z, Geometry.size.x, Geometry.size.y));
            Part->SetLightingChannels(true, false, true);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetVisibility(bVisible);
            Part->RegisterComponent();
            return Part;
        }

        void AddEntrance(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube, const Room& RoomLayout,
            const FEntranceArt& Art, TArray<TWeakObjectPtr<USceneComponent>>& Group)
        {
            if (!Art.Leaf || !Art.Trim) return;
            for (const auto& Part : PlanEntrance(RoomLayout, Art.Dimensions))
            {
                switch (Part.part)
                {
                    case EntrancePart::Leaf:
                        Group.Add(MountPanel(Owner, Root, Cube, *Art.Leaf, Part.panel,
                            TEXT("FrontRooms.Station.StaticEntranceLeaf"), false));
                        break;
                    case EntrancePart::Jamb:
                        Group.Add(MountPanel(Owner, Root, Cube, *Art.Trim, Part.panel,
                            TEXT("FrontRooms.Station.StaticEntranceJamb"), false));
                        break;
                    case EntrancePart::Head:
                        Group.Add(MountPanel(Owner, Root, Cube, *Art.Trim, Part.panel,
                            TEXT("FrontRooms.Station.StaticEntranceHead"), false));
                        break;
                }
            }
        }
    }

    void FPhases::Mount(AActor& Owner, USceneComponent& Root, const frontrooms::station_room_trim::Room& Room,
        const FLiner& Liner, UMaterialInterface* Wall, const FEntranceArt& Entrance, bool bStartWithLiner,
        TArray<TWeakObjectPtr<USceneComponent>>& Owned)
    {
        auto* Cube = bStartWithLiner && Wall
            ? LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")) : nullptr;
        const auto Start = Cube ? PlanLiner(Room, Liner) : std::nullopt;
        bLinerActive = Start.has_value();
        AddTrim(Owner, Root, Room, Room.south + Room.wallHalf, !bLinerActive, DataParts);
        if (Start)
        {
            for (const auto& Panel : Start->panels)
                LinerParts.Add(MountPanel(Owner, Root, *Cube, *Wall, Panel, TEXT("FrontRooms.Station.SouthLiner"), true));
            AddTrim(Owner, Root, Room, Start->innerFace, true, LinerParts);
            AddEntrance(Owner, Root, *Cube, Room, Entrance, BasicEntranceParts);
            EntranceDress.Mount(Owner, Root, 100. * FVector(Room.south, Entrance.Dimensions.axis, 0.), Owned);
        }
        Owned.Append(DataParts);
        Owned.Append(LinerParts);
        Owned.Append(BasicEntranceParts);
    }

    void FPhases::ReturnToDataWall()
    {
        if (!bLinerActive) return;
        bLinerActive = false;
        for (const auto& Part : LinerParts)
            if (auto* Component = Part.Get()) Component->SetVisibility(false);
        for (const auto& Part : DataParts)
            if (auto* Component = Part.Get()) Component->SetVisibility(true);
        if (EntranceDress.IsMounted()) EntranceDress.ReturnToDataWall();
        else
            for (const auto& Part : BasicEntranceParts)
                if (auto* Component = Part.Get()) Component->SetVisibility(true);
    }
}