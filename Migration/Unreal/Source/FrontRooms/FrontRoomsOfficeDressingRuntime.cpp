#include "FrontRoomsOfficeDressingRuntime.h"
#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsSurfaceBinding.h"
#include "../../../UnrealCore/FrontRoomsOfficeRecords.hpp"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsPhoneOutletBinding.h"
#include "GameFramework/Actor.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace frontrooms::migration;

    const FName OfficePropTag(TEXT("FrontRooms.OfficeFurniture"));
    const FName PodPowerTag(TEXT("FrontRooms.OfficePodFloorFeed"));
    constexpr TCHAR FloorFeed[] = TEXT("Kit_FloorBoxTombstone");

    struct FKit
    {
        TWeakObjectPtr<UStaticMesh> Mesh;
        FString Path;
    };

    // Both names come from the existing import: a single-node FBX keeps its kit name
    // and a multi-LOD FBX imports the unmodified LOD0 mesh under the kit folder.
    UStaticMesh* FindKit(FName Kit)
    {
        static TMap<FName, FKit> Cached;
        FKit& Entry = Cached.FindOrAdd(Kit);
        if (UStaticMesh* Mesh = Entry.Mesh.Get()) return Mesh;
        if (!Entry.Path.IsEmpty())
        {
            UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Entry.Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
            Entry.Mesh = Mesh;
            return Mesh;
        }
        const FString Name = Kit.ToString();
        const FString Folder = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/"), *Name);
        FString Node = Name;
        if (Kit == FName(TEXT("Kit_StackChair_Stack6_Charcoal")) || Kit == FName(TEXT("Kit_StackChair_Stack6_Teal")))
            Node = TEXT("Kit_StackChair_Stack6");
        for (const FString& Asset : {Name + TEXT("_") + Node + TEXT("_LOD0"), Name})
        {
            const FString Path = Folder + Asset + TEXT(".") + Asset;
            if (UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet))
            {
                Entry.Path = Path;
                Entry.Mesh = Mesh;
                return Mesh;
            }
        }
        return nullptr;
    }

    TSharedPtr<FJsonObject> ReadSidecar(const TCHAR* Name)
    {
        FString Json;
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Office") / (FString(Name) + TEXT(".json"));
        TSharedPtr<FJsonObject> Object;
        if (FFileHelper::LoadFileToString(Json, *Path))
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Object);
        return Object;
    }

    TOptional<FVector> Position(const FJsonObject& Object, const TCHAR* Key, int32 Dimension = 3)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Object.TryGetArrayField(Key, Values) || Values->Num() < Dimension) return {};
        FVector Result = FVector::ZeroVector;
        for (int32 Index = 0; Index < Dimension; ++Index)
        {
            double Number = 0.;
            if (!(*Values)[Index]->TryGetNumber(Number) || !FMath::IsFinite(Number)) return {};
            Result[Index] = Number;
        }
        return Result;
    }

    TOptional<float> TopSupport(const TSharedPtr<FJsonObject>& Kit)
    {
        const TArray<TSharedPtr<FJsonValue>>* Supports = nullptr;
        if (!Kit || !Kit->TryGetArrayField(TEXT("supports"), Supports)) return {};
        for (const TSharedPtr<FJsonValue>& Value : *Supports)
        {
            const auto Support = Value->AsObject();
            FString Name;
            if (!Support || !Support->TryGetStringField(TEXT("name"), Name) || Name != TEXT("top")) continue;
            if (const TOptional<FVector> Centre = Position(*Support, TEXT("centre")))
                return static_cast<float>(Centre->Y);
        }
        return {};
    }

    TOptional<FVector> KitSize(const TSharedPtr<FJsonObject>& Kit)
    {
        if (!Kit) return {};
        const auto Min = Position(*Kit, TEXT("boundsMin"));
        const auto Max = Position(*Kit, TEXT("boundsMax"));
        return Min && Max ? TOptional<FVector>(*Max - *Min) : TOptional<FVector>();
    }

    std::optional<OfficeWallKit> ReadWallUnit(const TCHAR* Name)
    {
        if (!FindKit(FName(Name))) return {};
        const auto Data = ReadSidecar(Name);
        if (!Data) return {};
        const auto Min = Position(*Data, TEXT("boundsMin"));
        const auto Max = Position(*Data, TEXT("boundsMax"));
        if (!Min || !Max) return {};
        const auto Foot = Position(*Data, TEXT("footprintSize"), 2);
        const auto Centre = Position(*Data, TEXT("footprintCentre"), 2);
        const double HalfWidth = Foot && Centre ? FMath::Abs(Centre->X) + Foot->X * .5 : FMath::Max(-Min->X, Max->X);
        const double Depth = Foot && Centre ? Foot->Y : Max->Z - Min->Z;
        return OfficeWallKit{static_cast<float>(HalfWidth), static_cast<float>(Depth), static_cast<float>(Max->Y),
            static_cast<float>(Max->X - Min->X)};
    }

    OfficeRoomKits LoadProfile()
    {
        OfficeRoomKits Profile;
        const auto Desk = ReadSidecar(TEXT("Kit_OfficeDesk"));
        if (const auto Size = KitSize(Desk))
        {
            Profile.deskWidth = static_cast<float>(Size->X);
            Profile.stations.deskDepth = static_cast<float>(Size->Z);
        }
        Profile.stations.deskTop = TopSupport(Desk).Get(.74f);
        Profile.stations.pcTop = TopSupport(ReadSidecar(TEXT("Kit_PCDesktop"))).Get(.13f);
        if (const auto Panel = KitSize(ReadSidecar(TEXT("Kit_CubiclePanelShort"))))
            Profile.stations.endPanelWidth = static_cast<float>(Panel->X);
        Profile.stations.hasPC = FindKit(TEXT("Kit_PCDesktop")) != nullptr;
        Profile.stations.hasNavyChair = FindKit(TEXT("Kit_TaskChair_Navy")) != nullptr;
        Profile.stations.hasArmedChair = FindKit(TEXT("Kit_TaskChair_Armed")) != nullptr;
        Profile.stations.hasPoweredSpine = FindKit(TEXT("Kit_CubiclePanel_Powered")) != nullptr;
        Profile.hasTallSpine = FindKit(TEXT("Kit_CubiclePanelTall")) != nullptr;
        Profile.wallUnits = {ReadWallUnit(TEXT("Kit_InteriorWindow")), ReadWallUnit(TEXT("Kit_VendingMachine")),
            ReadWallUnit(TEXT("Kit_WaterCooler")), ReadWallUnit(TEXT("Kit_Copier")), ReadWallUnit(TEXT("Kit_FilingCabinet"))};
        return Profile;
    }

    OfficeRecordsKits ReadRecords()
    {
        OfficeRecordsKits Records;
        for (size_t Index = 0; Index < OfficeRecordKitNames.size(); ++Index)
        {
            const std::string_view Name = OfficeRecordKitNames[Index];
            const FUTF8ToTCHAR Converted(Name.data(), static_cast<int32>(Name.size()));
            const FString Kit(Converted.Length(), Converted.Get());
            OfficeRecordKit& Info = Records.kits[Index];
            Info.available = FindKit(FName(*Kit)) != nullptr;
            const auto Data = ReadSidecar(*Kit);
            if (!Data) continue;
            const auto Min = Position(*Data, TEXT("boundsMin"));
            const auto Max = Position(*Data, TEXT("boundsMax"));
            if (!Min || !Max) continue;
            const auto Foot = Position(*Data, TEXT("footprintSize"), 2);
            const auto Centre = Position(*Data, TEXT("footprintCentre"), 2);
            const bool bAuthoredFootprint = Foot && Centre;
            const auto HalfWidth = bAuthoredFootprint ? FMath::Abs(Centre->X) + Foot->X * .5 : FMath::Max(-Min->X, Max->X);
            const auto Depth = bAuthoredFootprint ? Foot->Y : Max->Z - Min->Z;
            const auto CentreX = Centre ? Centre->X : 0.0;
            const auto CentreZ = Centre ? Centre->Y : 0.0;
            const auto Top = TopSupport(Data);
            Info.bounds = OfficeRecordBounds{static_cast<float>(HalfWidth), static_cast<float>(Depth),
                static_cast<float>(Max->Y), static_cast<float>(Max->Z), static_cast<float>(Max->X - Min->X),
                static_cast<float>(CentreX), static_cast<float>(CentreZ), Top ? std::optional<float>(*Top) : std::nullopt};
        }
        return Records;
    }

    FTransform LocalTransform(roomMarkers::Point Point, float Yaw)
    {
        return FTransform(FRotator(0.0, Yaw, 0.0), FVector(Point.z, Point.x, Point.y) * 100.0);
    }

    FName KitName(std::string_view Name)
    {
        const FUTF8ToTCHAR Converted(Name.data(), static_cast<int32>(Name.size()));
        return FName(Converted.Length(), Converted.Get());
    }

    bool HasTerminalKits()
    {
        const UStaticMesh* Crt = FindKit(TEXT("Kit_CRTMonitor"));
        return Crt && Crt->FindSocket(TEXT("screen")) && FindKit(TEXT("Kit_OfficeDesk")) &&
            FindKit(TEXT("Kit_PCDesktop")) && FindKit(TEXT("Kit_Keyboard")) && FindKit(TEXT("Kit_Mouse")) &&
            TopSupport(ReadSidecar(TEXT("Kit_OfficeDesk"))) && TopSupport(ReadSidecar(TEXT("Kit_PCDesktop")));
    }

    std::vector<OfficeTerminalBox> KitColliders(FName Kit)
    {
        const UStaticMesh* Mesh = FindKit(Kit);
        const UBodySetup* Body = Mesh ? Mesh->GetBodySetup() : nullptr;
        std::vector<OfficeTerminalBox> Boxes;
        if (!Body) return Boxes;
        Boxes.reserve(Body->AggGeom.BoxElems.Num());
        // Office imports use +X forward. Undo the same basis and centimetre conversion as LocalTransform.
        for (const FKBoxElem& Box : Body->AggGeom.BoxElems)
            Boxes.push_back({{static_cast<float>(Box.Center.Y * .01), static_cast<float>(Box.Center.Z * .01),
                static_cast<float>(Box.Center.X * .01)}, {Box.Y * .005f, Box.Z * .005f, Box.X * .005f}, static_cast<float>(Box.Rotation.Yaw)});
        return Boxes;
    }

    UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Root, FName Kit, const FTransform& Pose,
        bool bCollides, TArray<TObjectPtr<UStaticMeshComponent>>& Components)
    {
        UStaticMesh* Mesh = FindKit(Kit);
        if (!Mesh)
        {
            static TSet<FName> Missing;
            if (!Missing.Contains(Kit))
            {
                Missing.Add(Kit);
                UE_LOG(LogTemp, Warning, TEXT("FrontRooms office kit is not imported: %s."), *Kit.ToString());
            }
            return nullptr;
        }
        auto* Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Component);
        Component->SetupAttachment(&Root);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetRelativeTransform(Pose);
        Component->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
        const UBodySetup* Body = Mesh->GetBodySetup();
        const bool bHasCollision = bCollides && Body && Body->AggGeom.BoxElems.Num() > 0;
        Component->SetCollisionProfileName(bHasCollision ?
            UCollisionProfile::BlockAllDynamic_ProfileName : UCollisionProfile::NoCollision_ProfileName);
        if (Mesh->GetBoundingBox().GetSize().GetMax() <= 30.0) Component->SetCastShadow(false);
        Component->SetCanEverAffectNavigation(false);
        Component->ComponentTags.Add(OfficePropTag);
        Component->RegisterComponent();
        Components.Add(Component);
        RegisterFrontRoomsPhoneOutlet(Owner.FindComponentByClass<UFrontRoomsPlayerPhoneComponent>(), Kit, *Component);
        if (auto* Lod = Owner.GetWorld()->GetSubsystem<UFrontRoomsOfficeKitLodSubsystem>())
            if (const auto Authored = ReadSidecar(*Kit.ToString())) Lod->Track(*Component, *Authored, Components);
        return Component;
    }
}

FFrontRoomsOfficeTerminalGeometry AddFrontRoomsOfficeDressing(AActor& Owner, USceneComponent& Root, const FVector& ChunkOffset,
    const frontrooms::migration::RoomFurnishingPlan& Room, TArray<TObjectPtr<UStaticMeshComponent>>& Components,
    const frontrooms::migration::OfficeTerminalRoom* TerminalRoom,
    TArray<FFrontRoomsOfficeFixtureEvent>* FixtureEvents)
{
    FFrontRoomsOfficeTerminalGeometry Geometry;
    if (Room.kind != RoomFillKind::Office) return Geometry;
    const OfficeRoomKits Kits = LoadProfile();
    const bool bRecords = !FParse::Param(FCommandLine::Get(), TEXT("officeRecordsOff"));
    const OfficeRoomLayout Layout = bRecords ? PlanOfficeRoomWithRecords(Room, Kits, ReadRecords()) : PlanOfficeRoom(Room, Kits);
    std::optional<OfficeTerminalSetup> Setup;
    if (TerminalRoom && HasTerminalKits())
    {
        TMap<FName, std::vector<OfficeTerminalBox>> Colliders;
        Setup = PlanOfficeTerminalSetup(Layout.dressing, Room, Kits.stations, *TerminalRoom,
            [&](std::string_view Name) -> std::span<const OfficeTerminalBox>
            {
                const FName Kit = KitName(Name);
                if (const auto* Cached = Colliders.Find(Kit)) return *Cached;
                return Colliders.Add(Kit, KitColliders(Kit));
            });
    }
    const OfficeDressPlan& Plan = Setup ? Setup->dressing : Layout.dressing;
    const FTransform ChunkTransform(ChunkOffset);
    TArray<TOptional<FTransform>, TInlineAllocator<64>> Poses;
    Poses.SetNum(static_cast<int32>(Plan.nodes.size()));

    for (int32 Index = 0; Index < Poses.Num(); ++Index)
    {
        if (Setup && Setup->omitted[Index]) continue;
        const OfficeDressNode& Node = Plan.nodes[Index];
        const int32 Parent = Node.parent - Plan.firstNode;
        if (Node.parent >= 0 && (!Poses.IsValidIndex(Parent) || !Poses[Parent])) continue;
        const FTransform& Basis = Node.parent < 0 ? ChunkTransform : Poses[Parent].GetValue();
        const FTransform Pose = LocalTransform(Node.position, Node.yaw) * Basis;
        if (Node.kind == OfficeNodeKind::Group)
        {
            Poses[Index] = Pose;
            continue;
        }
        UStaticMeshComponent* Mounted = Mount(Owner, Root, KitName(Node.name), Pose, Node.colliders, Components);
        if (!Mounted) continue;
        Poses[Index] = Pose;
        if (Setup && Index + Plan.firstNode == Setup->monitor)
        {
            Geometry.Monitor = Mounted;
            Geometry.StandBox = LocalTransform(Setup->stand.centre, Setup->stand.yaw) * ChunkTransform * Root.GetComponentTransform();
            Geometry.HalfExtents = FVector(Setup->stand.half.z, Setup->stand.half.x, Setup->stand.half.y) * 100.;
            Geometry.StationNode = Setup->station;
        }

        if (FixtureEvents && Node.hook == OfficeArtHook::OccludeWallOutlets)
        {
            const auto Sidecar = ReadSidecar(*KitName(Node.name).ToString());
            if (Sidecar)
            {
                const auto Min = Position(*Sidecar, TEXT("boundsMin"));
                const auto Max = Position(*Sidecar, TEXT("boundsMax"));
                if (Min && Max)
                {
                    const FBox LocalBox(FVector(Min->Z, Min->X, Min->Y)*100., FVector(Max->Z, Max->X, Max->Y)*100.);
                    FixtureEvents->Add({FFrontRoomsOfficeFixtureEvent::EKind::Obstacle,
                        LocalBox.TransformBy(Pose.GetRelativeTransform(ChunkTransform))});
                }
            }
        }
        if (FixtureEvents && Node.hook == OfficeArtHook::WallRowOutlets)
        {
            // The source powers the middle desk first, breaking any tie to its left.
            TArray<int32, TInlineAllocator<4>> Stations;
            for (int32 S = 0; S < Index; ++S)
                if (Plan.nodes[S].parent == Node.parent && Plan.nodes[S].name == "workstation" && Poses[S])
                    Stations.Add(S);
            Stations.Sort([&](int32 A, int32 B)
            {
                const float X = Plan.nodes[A].position.x, Y = Plan.nodes[B].position.x;
                return FMath::Abs(X) == FMath::Abs(Y) ? X < Y : FMath::Abs(X) < FMath::Abs(Y);
            });
            for (int32 S : Stations)
                FixtureEvents->Add({FFrontRoomsOfficeFixtureEvent::EKind::Desk, FBox(ForceInit),
                    Poses[S]->TransformPosition(FVector(43.,0.,0.)) - ChunkOffset});
        }
        if (Node.hook != OfficeArtHook::PodFloorFeed || Node.parent < 0) continue;
        for (const OfficePlacedRun& Run : Layout.runs)
        {
            if (Run.node != Node.parent) continue;
            const FTransform Feed = LocalTransform(OfficePodFloorFeed(Run.shape), 90.f) * Basis;
            if (FixtureEvents)
                FixtureEvents->Add({FFrontRoomsOfficeFixtureEvent::EKind::PodFeed, FBox(ForceInit),
                    Feed.GetLocation() - ChunkOffset, Basis.GetUnitAxis(EAxis::Y)});
            else if (auto* Component = Mount(Owner, Root, FName(FloorFeed), Feed, false, Components))
                Component->ComponentTags.Add(PodPowerTag);
            break;
        }
    }
    return Geometry;
}
