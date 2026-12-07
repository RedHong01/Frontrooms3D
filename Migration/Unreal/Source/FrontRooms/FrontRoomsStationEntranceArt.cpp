#include "FrontRoomsStationEntranceArt.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStationBusinessHoursArt.h"
#include "FrontRoomsSurfaceBinding.h"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsStationEntranceArt
{
    namespace
    {
        using FObject = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;

        FObject Child(const FObject& Value, const TCHAR* Field)
        {
            const FObject* Result = nullptr;
            return Value && Value->TryGetObjectField(Field, Result) ? *Result : FObject{};
        }

        const FValues& Array(const FObject& Value, const TCHAR* Field)
        {
            static const FValues Empty;
            const FValues* Result = nullptr;
            return Value && Value->TryGetArrayField(Field, Result) ? *Result : Empty;
        }

        FString Text(const FObject& Value, const TCHAR* Field)
        {
            FString Result;
            if (Value) Value->TryGetStringField(Field, Result);
            return Result;
        }

        double Number(const FObject& Value, const TCHAR* Field, double Fallback = 0.)
        {
            double Result = 0.;
            return Value && Value->TryGetNumberField(Field, Result) ? Result : Fallback;
        }

        bool Flag(const FObject& Value, const TCHAR* Field)
        {
            bool Result = false;
            return Value && Value->TryGetBoolField(Field, Result) && Result;
        }

        int32 Index(const FObject& Value, const TCHAR* Field)
        {
            return static_cast<int32>(Number(Value, Field, -1.));
        }

        FVector Axes(const FObject& Value, double Fallback = 0.)
        {
            return {Number(Value, TEXT("z"), Fallback), Number(Value, TEXT("x"), Fallback), Number(Value, TEXT("y"), Fallback)};
        }

        FQuat Rotation(const FObject& Value)
        {
            const FVector Direction = Axes(Value);
            return FQuat(Direction.X, Direction.Y, Direction.Z, Number(Value, TEXT("w"), 1.)).GetNormalized();
        }

        template <typename Asset>
        bool LoadAssets(const FValues& Records, TArray<Asset*>& Assets)
        {
            Assets.SetNumZeroed(Records.Num());
            for (const auto& Record : Records)
            {
                const auto Row = Record->AsObject();
                const auto Package = Text(Row, TEXT("package"));
                const auto Id = Index(Row, TEXT("id"));
                if (!Assets.IsValidIndex(Id) || Assets[Id] || Package.IsEmpty()) return false;
                Assets[Id] = LoadObject<Asset>(nullptr, *Package);
                if (!Assets[Id]) return false;
            }
            return !Assets.IsEmpty();
        }
    }

    bool FState::Mount(AActor& Owner, USceneComponent& Root, FVector DoorLine, TArray<TWeakObjectPtr<USceneComponent>>& Owned)
    {
        FObject Catalog;
        FString TextData;
        const FString Manifest = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/station-entrance-art.json");
        if (!FFileHelper::LoadFileToString(TextData, *Manifest) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(TextData), Catalog) ||
            Text(Catalog, TEXT("schema")) != TEXT("frontrooms.unreal.station-entrance") ||
            Index(Catalog, TEXT("version")) != 1 || Array(Catalog, TEXT("parts")).Num() != 3) return false;

        TArray<UStaticMesh*> Meshes;
        TArray<UMaterialInterface*> Materials;
        if (!LoadAssets(Array(Catalog, TEXT("meshes")), Meshes) ||
            !LoadAssets(Array(Catalog, TEXT("materials")), Materials)) return false;

        TArray<TWeakObjectPtr<USceneComponent>> Created;
        const auto Fail = [&]
        {
            for (int32 At = Created.Num() - 1; At >= 0; --At)
                if (auto* Part = Created[At].Get())
                {
                    Owner.RemoveInstanceComponent(Part);
                    Part->DestroyComponent();
                }
            *this = {};
            return false;
        };
        for (const auto& Part : Array(Catalog, TEXT("parts")))
        {
            const auto Record = Part->AsObject();
            const auto Kind = Text(Record, TEXT("part"));
            const bool bDoor = Kind == TEXT("staticDoor");
            const bool bLiner = Kind == TEXT("linerPlate");
            const auto& SourceNodes = Array(Record, TEXT("nodes"));
            if (SourceNodes.IsEmpty() || (!bDoor && !bLiner && Kind != TEXT("returnedPlate"))) return Fail();

            TArray<USceneComponent*> Nodes;
            Nodes.SetNumZeroed(SourceNodes.Num());
            TArray<UStaticMeshComponent*> Draws;
            Draws.SetNumZeroed(SourceNodes.Num());
            TMap<int32, USceneComponent*> LockAnchors;
            TMap<int32, FLockedLeaf> LeafBoxes;
            for (int32 At = 0; At < SourceNodes.Num(); ++At)
            {
                const auto Source = SourceNodes[At]->AsObject();
                const int32 Parent = Index(Source, TEXT("parent"));
                if ((At == 0 && Parent != INDEX_NONE) || (At > 0 && (Parent < 0 || Parent >= At))) return Fail();
                auto* ParentComponent = At == 0 ? &Root : Nodes[Parent];
                if (!ParentComponent || !Flag(Source, TEXT("active"))) continue;

                USceneComponent* Component = nullptr;
                const int32 MeshId = Index(Source, TEXT("mesh"));
                if (MeshId >= 0 && Flag(Source, TEXT("render")))
                {
                    if (!Meshes.IsValidIndex(MeshId)) return Fail();
                    const auto& Slots = Array(Source, TEXT("materials"));
                    if (Slots.Num() != Meshes[MeshId]->GetStaticMaterials().Num()) return Fail();
                    TArray<UMaterialInterface*, TInlineAllocator<4>> Finishes;
                    for (const auto& Slot : Slots)
                    {
                        const auto Id = static_cast<int32>(Slot->AsNumber());
                        if (!Materials.IsValidIndex(Id)) return Fail();
                        Finishes.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Materials[Id]));
                    }
                    auto* Draw = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
                    Draw->SetMobility(EComponentMobility::Movable);
                    Draw->SetStaticMesh(Meshes[MeshId]);
                    for (int32 Slot = 0; Slot < Finishes.Num(); ++Slot) Draw->SetMaterial(Slot, Finishes[Slot]);
                    Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                    Draw->SetGenerateOverlapEvents(false);
                    Draw->SetCanEverAffectNavigation(false);
                    Draw->SetLightingChannels(true, false, true);
                    Draw->SetCastShadow(Text(Source, TEXT("shadows")) == TEXT("On"));
                    Draw->SetVisibility(bLiner);
                    Draw->ComponentTags.Add(bDoor ? TEXT("FrontRooms.Station.EntranceDress") :
                        bLiner ? TEXT("FrontRooms.Station.BusinessHoursLiner") : TEXT("FrontRooms.Station.BusinessHoursData"));
                    Draws[At] = Draw;
                    Component = Draw;
                }
                else
                {
                    Component = NewObject<USceneComponent>(&Owner, NAME_None, RF_Transient);
                    Component->SetMobility(EComponentMobility::Movable);
                }

                Owner.AddInstanceComponent(Component);
                Created.Add(Component);
                Component->SetupAttachment(ParentComponent);
                Component->SetRelativeTransform(At == 0
                    ? FTransform(Rotation(Child(Record, TEXT("rotation"))), DoorLine + 100. * Axes(Child(Record, TEXT("origin"))))
                    : FTransform(Rotation(Child(Source, TEXT("rotation"))), 100. * Axes(Child(Source, TEXT("position"))),
                        Axes(Child(Source, TEXT("scale")), 1.)));
                Component->RegisterComponent();
                Nodes[At] = Component;
                const auto NodeLabel = Text(Source, TEXT("name"));
                if (NodeLabel == TEXT("locked door lock point")) LockAnchors.Add(Parent, Component);
                for (const auto& Value : Array(Source, TEXT("colliders")))
                {
                    const auto Shape = Value->AsObject();
                    if (!bDoor || NodeLabel != TEXT("locked door collider") || Text(Shape, TEXT("type")) != TEXT("box") ||
                        LeafBoxes.Contains(Parent) || !Flag(Shape, TEXT("enabled"))) return Fail();
                    LeafBoxes.Add(Parent, {Component, {}, 100. * Axes(Child(Shape, TEXT("center"))),
                        50. * Axes(Child(Shape, TEXT("size")))});
                }
            }

            if (!bDoor)
            {
                if (Draws.Num() != 1 || !Draws[0]) return Fail();
                (bLiner ? StartPlate : DataPlate) = Draws[0];
                continue;
            }

            const auto& LodGroups = Array(Record, TEXT("lods"));
            TSet<int32> GroupedDraws;
            for (const auto& Value : LodGroups)
            {
                const auto Group = Value->AsObject();
                const int32 Node = Index(Group, TEXT("node"));
                if (!Nodes.IsValidIndex(Node) || !Nodes[Node]) continue;

                auto& Lod = DoorLods.AddDefaulted_GetRef();
                Lod.Root = Nodes[Node];
                Lod.Reference = 100. * Axes(Child(Group, TEXT("reference")));
                Lod.Size = 100. * Number(Group, TEXT("size"));
                for (const auto& Level : Array(Group, TEXT("levels")))
                {
                    auto& Target = Lod.Levels.AddDefaulted_GetRef();
                    Target.Height = Number(Level->AsObject(), TEXT("height"));
                    for (const auto& Item : Array(Level->AsObject(), TEXT("renderers")))
                    {
                        const int32 Renderer = static_cast<int32>(Item->AsNumber());
                        if (!Draws.IsValidIndex(Renderer) || !Draws[Renderer]) return Fail();
                        GroupedDraws.Add(Renderer);
                        Target.Draws.Add(Draws[Renderer]);
                    }
                }
                if (Lod.Levels.IsEmpty()) return Fail();
            }
            for (int32 Node = 0; Node < Draws.Num(); ++Node)
                if (Draws[Node] && !GroupedDraws.Contains(Node)) DoorDraws.Add(Draws[Node]);

            if (LeafBoxes.Num() != 2 || LockAnchors.Num() != 2) return Fail();
            for (int32 Node = 0; Node < Nodes.Num(); ++Node)
                if (auto* Leaf = LeafBoxes.Find(Node))
                {
                    auto* const* Anchor = LockAnchors.Find(Node);
                    if (!Anchor) return Fail();
                    Leaf->LockPoint = *Anchor;
                    LockedLeaves.Add(*Leaf);
                }
        }
        if (!IsMounted() || DoorDraws.IsEmpty() || LockedLeaves.Num() != 2) return Fail();
        Owned.Append(Created);
        RefreshBusinessHours(FrontRoomsPhoneText::Language());
        return true;
    }

    void FState::RefreshBusinessHours(FStringView Language)
    {
        if (auto* Plate = StartPlate.Get()) FrontRoomsStationBusinessHoursArt::Apply(*Plate, Language);
        if (auto* Plate = DataPlate.Get()) FrontRoomsStationBusinessHoursArt::Apply(*Plate, Language);
    }

    void FState::ReturnToDataWall()
    {
        if (bReturned || !IsMounted()) return;
        bReturned = true;
        StartPlate->SetVisibility(false);
        DataPlate->SetVisibility(true);
        for (const auto& Part : DoorDraws)
            if (auto* Draw = Part.Get()) Draw->SetVisibility(true);
        for (const auto& Lod : DoorLods)
            for (const auto& Draw : Lod.Levels[0].Draws)
                if (auto* Mesh = Draw.Get()) Mesh->SetVisibility(true);
    }

    bool FState::StartLockedRattle(int32 LeafIndex, FVector /* From */)
    {
        if (!bReturned || !LockedLeaves.IsValidIndex(LeafIndex)) return false;
        const auto* Frame = LockedLeaves[LeafIndex].Frame.Get();
        const auto* Carrier = Frame ? Frame->GetAttachParent() : nullptr;
        if (!Carrier) return false;

        // This door stands against a solid wall and always moves toward its authored room face.
        auto& Rattle = LeafRattles[LeafIndex];
        if (!Rattle.Timeline.IsActive()) Rattle.Home = Carrier->GetRelativeTransform();
        Rattle.Timeline.Restart();
        return true;
    }

    bool FState::IsLockedRattling(int32 LeafIndex) const
    {
        return LockedLeaves.IsValidIndex(LeafIndex) && LeafRattles[LeafIndex].Timeline.IsActive();
    }

    void FState::TickLockedRattles(float DeltaSeconds)
    {
        for (int32 LeafIndex = 0; LeafIndex < LockedLeaves.Num(); ++LeafIndex)
        {
            auto& Rattle = LeafRattles[LeafIndex];
            if (!Rattle.Timeline.IsActive()) continue;
            const auto& Leaf = LockedLeaves[LeafIndex];
            const auto* Frame = Leaf.Frame.Get();
            auto* Carrier = Frame ? Frame->GetAttachParent() : nullptr;
            if (!Carrier)
            {
                Rattle = {};
                continue;
            }

            // Unity's frame +X becomes Unreal +Y before the frame rotation. Its local span's sign is the latch side.
            const FVector Normal = Frame->GetRelativeRotation().Quaternion().RotateVector(FVector::RightVector);
            const auto Motion = Rattle.Timeline.Tick(DeltaSeconds, Leaf.Center.X >= 0. ? 1.f : -1.f);
            const FQuat Turn(FVector::UpVector, FMath::DegreesToRadians(static_cast<double>(Motion.yawDegrees)));
            // The original pair carriers are already placed at their hinges, so no hinge offset is needed.
            Carrier->SetRelativeLocationAndRotation(
                Rattle.Home.GetLocation() + Rattle.Home.GetRotation().RotateVector(Normal * (100. * Motion.outwardMetres)),
                Rattle.Home.GetRotation() * Turn);
        }
    }

    void FState::SelectDetail(FVector Eye, double VerticalFovDegrees)
    {
        if (!bReturned) return;
        const double TanHalfFov = FMath::Tan(FMath::DegreesToRadians(FMath::Clamp(VerticalFovDegrees, 1., 179.)) * .5);
        for (auto& Lod : DoorLods)
        {
            auto* Root = Lod.Root.Get();
            if (!Root) continue;
            const FVector At = Root->GetComponentTransform().TransformPosition(Lod.Reference);
            const double Distance = FMath::Max(1., FVector::Distance(At, Eye));
            const double ScreenHeight = Lod.Size * Root->GetComponentScale().GetAbsMax() / (2. * Distance * TanHalfFov);
            const int32 Level = Lod.Levels.IndexOfByPredicate([ScreenHeight](const FLevel& Item) { return ScreenHeight >= Item.Height; });
            if (Lod.Selected == Level) continue;
            if (Lod.Levels.IsValidIndex(Lod.Selected))
                for (const auto& Draw : Lod.Levels[Lod.Selected].Draws)
                    if (auto* Mesh = Draw.Get()) Mesh->SetVisibility(false);
            Lod.Selected = Level;
            if (Lod.Levels.IsValidIndex(Level))
                for (const auto& Draw : Lod.Levels[Level].Draws)
                    if (auto* Mesh = Draw.Get()) Mesh->SetVisibility(true);
        }
    }
}
