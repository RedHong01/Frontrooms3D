#include "FrontRoomsRunDressing.h"

#include "FrontRoomsRunSideLite.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsRunServiceProps.h"

#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

namespace FrontRoomsRunDressing
{
    namespace Run = frontrooms::migration::run_rooms;
    using frontrooms::migration::GridCoord;
    namespace D9 = frontrooms::migration::run_d9;

    namespace
    {
        constexpr const TCHAR* SurfaceNames[] = {
            TEXT("RunB_Floor"), TEXT("RunB_FloorLane"), TEXT("RunB_FloorAccent"), TEXT("RunB_FloorWax"),
            TEXT("RunB_BlockLower"), TEXT("RunB_BlockUpper"), TEXT("RunB_Soffit"), TEXT("RunB_Cove")
        };
        static_assert(UE_ARRAY_COUNT(SurfaceNames) == static_cast<int32>(Run::Surface::Count));

        FVector3f FromUnity(Run::AlarmPoint P) { return {P.z,P.x,P.y}; }

        Run::AlarmPoint Turn(Run::AlarmPoint Point, GridCoord Forward)
        {
            return {Forward.y*Point.x+Forward.x*Point.z, Point.y, -Forward.x*Point.x+Forward.y*Point.z};
        }

        UMaterialInterface* Material(const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path));
        }

        UStaticMesh* Kit(const TCHAR* Folder, const TCHAR* Stem = nullptr, bool bSingle = false)
        {
            const FString Name = bSingle ? FString(Folder) : FString::Printf(TEXT("%s_%s_LOD0"), Folder, Stem ? Stem : Folder);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Folder, *Name, *Name);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path));
        }

        UStaticMeshComponent* Visual(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, const FVector& At,
            const FRotator& Rotation, bool bShadow, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            auto* Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Parent);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeLocationAndRotation(At, Rotation);
            Component->SetStaticMesh(&Mesh);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(bShadow);
            const auto Bounds = Mesh.GetBounds();
            const float Bottom = float(At.Z + Bounds.Origin.Z - Bounds.BoxExtent.Z)*.01f;
            FrontRoomsRunD9::Mark(*Component,D9::Classify(Bottom));
            Component->RegisterComponent();
            Parts.Add(Component);
            return Component;
        }

        UStaticMesh* MeshFor(AActor& Owner, const Run::PlainDressing& Layout, bool bShadows,
            D9::Receiver Subset = D9::Receiver::None)
        {
            FMeshDescription Description;
            FStaticMeshAttributes Attributes(Description);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            FPolygonGroupID Groups[UE_ARRAY_COUNT(SurfaceNames)];
            TArray<FStaticMaterial> Materials;

            for (const auto& Slab : Layout.slabs)
            {
                if (Slab.shadow != bShadows) continue;
                const auto Class = D9::Classify(Slab.centre.y - FMath::Max(.01f,Slab.size.y)*.5f);
                if (Subset != D9::Receiver::None && Subset != Class) continue;
                const int32 Index = static_cast<int32>(Slab.surface);
                if (Groups[Index].GetValue() == INDEX_NONE)
                {
                    auto* Surface = Material(SurfaceNames[Index]);
                    if (!Surface) return nullptr;
                    const FName Slot(SurfaceNames[Index]);
                    Groups[Index] = Description.CreatePolygonGroup();
                    Attributes.GetPolygonGroupMaterialSlotNames()[Groups[Index]] = Slot;
                    Materials.Emplace(Surface, Slot);
                }

                for (const auto& Face : Run::PlanarBox(Slab.size))
                {
                    const FVector3f Centre = FromUnity(Slab.centre) * 100.f;
                    const FVector3f Normal = FromUnity(Turn(Face.normal, Slab.forward));
                    const FVector3f Start = FromUnity(Turn(Face.corners[0],Slab.forward));
                    const FVector3f Tangent = (FromUnity(Turn(Face.corners[1],Slab.forward)) - Start).GetSafeNormal();
                    const FVector3f Bitangent = (Start - FromUnity(Turn(Face.corners[3],Slab.forward))).GetSafeNormal();
                    const float Sign = FVector3f::DotProduct(FVector3f::CrossProduct(Normal,Tangent),Bitangent) < 0.f ? -1.f : 1.f;
                    const FVector2f UVs[] = {{0.f,1.f},{Face.u,1.f},{Face.u,1.f-Face.v},{0.f,1.f-Face.v}};
                    FVertexInstanceID Instances[4];
                    for (int32 I = 0; I != 4; ++I)
                    {
                        const auto Vertex = Description.CreateVertex();
                        const auto Instance = Description.CreateVertexInstance(Vertex);
                        Instances[I] = Instance;
                        Attributes.GetVertexPositions()[Vertex] = Centre + FromUnity(Turn(Face.corners[I], Slab.forward)) * 100.f;
                        Attributes.GetVertexInstanceNormals()[Instance] = Normal;
                        Attributes.GetVertexInstanceTangents()[Instance] = Tangent;
                        Attributes.GetVertexInstanceBinormalSigns()[Instance] = Sign;
                        Attributes.GetVertexInstanceUVs().Set(Instance, 0, UVs[I]);
                    }
                    const FVertexInstanceID First[]{Instances[0],Instances[2],Instances[1]};
                    const FVertexInstanceID Second[]{Instances[0],Instances[3],Instances[2]};
                    Description.CreateTriangle(Groups[Index], First);
                    Description.CreateTriangle(Groups[Index], Second);
                }
            }

            auto* Mesh = NewObject<UStaticMesh>(&Owner, NAME_None, RF_Transient);
            Mesh->SetStaticMaterials(MoveTemp(Materials));
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild = true;
            Params.bCommitMeshDescription = false;
            Params.bMarkPackageDirty = false;
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, {&Description});
            if (!Mesh->BuildFromMeshDescriptions({&Description}, Params)) return nullptr;
            FrontRoomsLumenShell::GiveCards(*Mesh, Description);
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
            return Mesh;
        }

        void Override(UStaticMeshComponent& Target, const TCHAR* Old, UMaterialInterface* Replacement)
        {
            if (!Replacement) return;
            const auto& Slots = Target.GetStaticMesh()->GetStaticMaterials();
            for (int32 Slot = 0; Slot < Slots.Num(); ++Slot)
                if (Slots[Slot].MaterialSlotName.ToString().Contains(Old) ||
                    Slots[Slot].ImportedMaterialSlotName.ToString().Contains(Old))
                    Target.SetMaterial(Slot, Replacement);
        }
    }

    bool Mount(AActor& Owner, USceneComponent& Parent, const Run::PlainRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts, TArray<FFrontRoomsRunSideLock>& SideLocks)
    {
        const FVector Origin(FromUnity(Frame.origin) * 100.f);
        const float WorldOriginX = float(Parent.GetComponentTransform().TransformPosition(Origin).Y / 100.);
        const FRotator RoomFacing = FVector(Frame.axis.y,Frame.axis.x,0.).Rotation();
        const auto Layout = Run::DressPlainRoom(Frame.cells, WorldOriginX);
        auto* Floor = MeshFor(Owner, Layout, true);
        const bool bSplit = FrontRoomsRunD9::PrototypeEnabled();
        auto* Skin = MeshFor(Owner,Layout,false,bSplit ? D9::Receiver::Low : D9::Receiver::None);
        auto* Soffit = bSplit ? MeshFor(Owner,Layout,false,D9::Receiver::High) : nullptr;
        auto* Bumper = Kit(TEXT("Kit_BumperRail_1200"));
        // Where a run of rail ends, its last tile comes back to the wall in a moulded cap: A at the tile's own +x, B at -x, AB at both.
        UStaticMesh* Capped[] = {Bumper, Kit(TEXT("Kit_BumperRail_1200_A")), Kit(TEXT("Kit_BumperRail_1200_B")), Kit(TEXT("Kit_BumperRail_1200_AB"))};
        auto* Cabinet = Kit(TEXT("Kit_ExtinguisherCabinet"));
        auto* FrameKit = Kit(TEXT("Kit_DoorFrame_Steel_DA_Wall"));
        auto* Leaf = Kit(TEXT("Kit_DoorLeaf_SteelRun_DA"));
        auto* Strike = Kit(TEXT("Kit_Lock_StrikeMortise_DA"));
        auto* Escutcheon = Kit(TEXT("Kit_Lock_Escutcheon"));
        auto* Cylinder = Kit(TEXT("Kit_Lock_CylinderShell"));
        auto* Plug = Kit(TEXT("Kit_Lock_Plug"));
        auto* Knob = Kit(TEXT("Kit_Lock_Knob"));
        UStaticMesh* Plates[] = {
            Kit(TEXT("Kit_SafetyPlate_Electrical"), TEXT("Kit_SafetyPlate_10x7")),
            Kit(TEXT("Kit_SafetyPlate_Staff"), TEXT("Kit_SafetyPlate_10x7")),
            Kit(TEXT("Kit_StencilNotExit"), nullptr, true)
        };
        if (!Floor || !Skin || (bSplit && !Soffit) || !Bumper || !Cabinet || !FrameKit || !Leaf || !Strike || !Escutcheon || !Cylinder ||
            !Plug || !Knob || !Plates[0] || !Plates[1] || !Plates[2]) return false;

        auto* Satin = Material(TEXT("Prop_ChromeSatin"));
        auto* Steel = Material(TEXT("Prop_StainlessSatin"));
        auto* Almond = Material(TEXT("Door_RunAlmond_Map"));
        if (!Satin || !Steel || !Almond) return false;
        if (!FrontRoomsRunServiceProps::Mount(Owner, Parent, Frame, Layout, Parts))
            UE_LOG(LogTemp, Warning, TEXT("One or more authored Run service meshes are unavailable."));

        auto* FinishedFloor = Visual(Owner, Parent, *Floor, Origin, RoomFacing, true, Parts);
        auto* FinishedWalls = Visual(Owner, Parent, *Skin, Origin, RoomFacing, false, Parts);
        FinishedFloor->ComponentTags.Add(TEXT("FrontRooms.RunDress.Floor"));
        FinishedWalls->ComponentTags.Add(TEXT("FrontRooms.RunDress.Skin"));
        if (Soffit)
            Visual(Owner,Parent,*Soffit,Origin,RoomFacing,false,Parts)->ComponentTags.Add(TEXT("FrontRooms.RunDress.Soffit"));

        const auto OnRoom = [&](UStaticMesh& Asset, Run::AlarmPoint Position, GridCoord Forward, bool bShadow = false)
        {
            const FVector At(FromUnity(Frame.ToMap(Position)) * 100.f);
            const FVector Direction(Frame.axis.y*Forward.y-Frame.axis.x*Forward.x,
                Frame.axis.y*Forward.x+Frame.axis.x*Forward.y, 0.);
            return Visual(Owner, Parent, Asset, At, Direction.Rotation(), bShadow, Parts);
        };
        for (const auto& Rail : Layout.rails)
        {
            const auto Ends = [&](float Side)
            {
                const float X = Rail.position.x + Side*1.2f*Rail.forward.y, Z = Rail.position.z - Side*1.2f*Rail.forward.x;
                return std::none_of(Layout.rails.begin(),Layout.rails.end(),[&](const auto& Next)
                {
                    return Next.forward.x == Rail.forward.x && Next.forward.y == Rail.forward.y &&
                        FMath::Abs(Next.position.x-X) < .05f && FMath::Abs(Next.position.z-Z) < .05f;
                });
            };
            auto* Tile = Capped[(Ends(1.f) ? 1 : 0) + (Ends(-1.f) ? 2 : 0)];
            OnRoom(Tile ? *Tile : *Bumper, Rail.position, Rail.forward);
        }
        for (float Z = 10.2f; ; Z += 21.f)
        {
            OnRoom(*Cabinet, {-1.42f,.795f,Z}, {1,0}, true);
            if (Z+22.86f >= Frame.Length()) break;
        }

        for (const auto& Door : Layout.doors)
        {
            const Run::AlarmPoint OriginDoor{Door.side*1.44f,0.f,Door.travel+Door.side*.5f};
            const GridCoord Forward{0,-Door.side};
            auto* FrameVisual = OnRoom(*FrameKit, OriginDoor, Forward, true);
            auto* LeafVisual = OnRoom(*Leaf, OriginDoor, Forward);
            Override(*FrameVisual,TEXT("Prop_Chrome"),Satin);
            Override(*LeafVisual,TEXT("Prop_Chrome"),Satin);
            Override(*LeafVisual,TEXT("Prop_Aluminium"),Steel);
            Override(*LeafVisual,TEXT("Door_Enamel"),Almond);
            FrontRoomsRunSideLite::Attach(Owner,*LeafVisual,Door.plate,Parts);

            const auto Trim = [&](UStaticMesh& KitMesh, Run::AlarmPoint ByLeaf, GridCoord LocalFacing, bool bOnLeaf = true)
            {
                const auto Rotated = Turn(ByLeaf, Forward);
                auto* Part = OnRoom(KitMesh, {OriginDoor.x+Rotated.x,OriginDoor.y+Rotated.y,OriginDoor.z+Rotated.z},
                    {LocalFacing.x*Forward.y,LocalFacing.y*Forward.y});
                Override(*Part,TEXT("Prop_Chrome"),Satin);
                if (bOnLeaf) Part->AttachToComponent(LeafVisual,FAttachmentTransformRules::KeepWorldTransform);
                return Part;
            };
            Trim(*Strike,{0.f,.968f,.9977f},{0,-1},false);
            auto* Lock = Trim(*Escutcheon,{.022f,.968f,.920f},{1,0});
            Trim(*Cylinder,{.0315f,1.f,.920f},{1,0});
            Trim(*Plug,{.0315f,1.f,.920f},{1,0});
            auto* KnobVisual = Trim(*Knob,{.024f,.9365f,.920f},{1,0});
            Trim(*Plates[static_cast<int32>(Door.plate)],{.0225f,1.75f,.5f},{1,0});
            SideLocks.Emplace(*LeafVisual,*Lock,*KnobVisual,Parts);
        }
        return true;
    }
}
