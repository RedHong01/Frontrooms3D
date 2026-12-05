#include "FrontRoomsTitleDoor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsTitleDoor
{
    namespace
    {
        using FObject = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;
        using frontrooms::migration::TitleDoorZone;

        constexpr double M = 100.0;
        const FName LiteDarkName(TEXT("LiteDark"));

        FObject Child(const FObject& Object, const TCHAR* Key)
        {
            const FObject* Value = nullptr;
            return Object && Object->TryGetObjectField(Key, Value) ? *Value : FObject{};
        }

        const FValues& List(const FObject& Object, const TCHAR* Key)
        {
            static const FValues Empty;
            const FValues* Value = nullptr;
            return Object && Object->TryGetArrayField(Key, Value) && Value ? *Value : Empty;
        }

        FString Text(const FObject& Object, const TCHAR* Key)
        {
            FString Value;
            if (Object) Object->TryGetStringField(Key, Value);
            return Value;
        }

        double Number(const FObject& Object, const TCHAR* Key, double Default = 0.0)
        {
            double Value;
            return Object && Object->TryGetNumberField(Key, Value) ? Value : Default;
        }

        int32 Index(const FObject& Object, const TCHAR* Key)
        {
            return static_cast<int32>(Number(Object, Key, -1.));
        }

        bool Flag(const FObject& Object, const TCHAR* Key, bool Default = false)
        {
            bool Value;
            return Object && Object->TryGetBoolField(Key, Value) ? Value : Default;
        }

        FVector Axes(const FObject& Value, double Default = 0.)
        {
            return {Number(Value, TEXT("z"), Default), Number(Value, TEXT("x"), Default), Number(Value, TEXT("y"), Default)};
        }

        FTransform Pose(const FObject& Node)
        {
            const auto Rotation = Child(Node, TEXT("rotation"));
            const FVector Direction = Axes(Rotation);
            const FQuat Q(Direction.X, Direction.Y, Direction.Z, Number(Rotation, TEXT("w"), 1.));
            return {Q.GetNormalized(), M * Axes(Child(Node, TEXT("position"))), Axes(Child(Node, TEXT("scale")), 1.)};
        }

        bool ReadPackages(const FValues& Records, TArray<FString>& Packages)
        {
            Packages.SetNum(Records.Num());
            for (const auto& Entry : Records)
            {
                const auto Row = Entry->AsObject();
                const int32 Id = Index(Row, TEXT("id"));
                const FString Path = Text(Row, TEXT("package"));
                if (!Packages.IsValidIndex(Id) || Path.IsEmpty() || !Packages[Id].IsEmpty()) return false;
                Packages[Id] = Path;
            }
            return !Packages.IsEmpty();
        }

        template<class T>
        T* LoadPart(const TArray<FString>& Packages, int32 Id)
        {
            return Packages.IsValidIndex(Id) ? LoadObject<T>(nullptr, *Packages[Id]) : nullptr;
        }

        template<class T>
        T* AddPart(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            auto* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Parent);
            Part->SetMobility(EComponentMobility::Movable);
            Parts.Add(Part);
            return Part;
        }

        bool AddColliders(AActor& Owner, USceneComponent& Node, const FValues& Shapes,
            TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            for (const auto& Value : Shapes)
            {
                const auto Shape = Value->AsObject();
                if (!Flag(Shape, TEXT("enabled"))) continue;
                if (Text(Shape, TEXT("type")) != TEXT("box") || Flag(Shape, TEXT("trigger"))) return false;
                auto* Box = AddPart<UBoxComponent>(Owner, Node, Parts);
                Box->InitBoxExtent(0.5 * M * Axes(Child(Shape, TEXT("size"))));
                Box->SetRelativeLocation(M * Axes(Child(Shape, TEXT("center"))));
                Box->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
                Box->SetCanEverAffectNavigation(false);
                Box->RegisterComponent();
            }
            return true;
        }

        int32 Key(TitleDoorZone Zone, int32 FamilySide)
        {
            return 2 * static_cast<int32>(Zone) + (Zone == TitleDoorZone::NightPost && FamilySide < 0 ? 1 : 0);
        }
    }

    FString FCatalog::TwoSidedProbePath()
    {
        return FPaths::ProjectSavedDir() / TEXT("RuntimeParity/TitleDoorTwoSidedProbe/title-doors.json");
    }

    TSharedPtr<FCatalog> FCatalog::Load(FString& Error, bool bTwoSidedProbe)
    {
        const FString Path = bTwoSidedProbe ? TwoSidedProbePath()
            : FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/title-doors.json");
        FString Json;
        FObject Manifest;
        if (!FFileHelper::LoadFileToString(Json, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Manifest) ||
            Text(Manifest, TEXT("schema")) != TEXT("frontrooms.unreal.title-doors") ||
            Index(Manifest, TEXT("version")) != 1)
        {
            Error = FString::Printf(TEXT("No baked authored title door catalog at %s."), *Path);
            return nullptr;
        }

        auto Catalog = MakeShared<FCatalog>();
        Catalog->LiteFadeSeconds = static_cast<float>(Number(Manifest, TEXT("liteFadeSeconds")));
        if (!ReadPackages(List(Manifest, TEXT("meshes")), Catalog->Meshes) ||
            !ReadPackages(List(Manifest, TEXT("materials")), Catalog->Materials) || Catalog->LiteFadeSeconds <= 0.f)
        {
            Error = TEXT("The title door catalog has unresolved assets or invalid timing.");
            return nullptr;
        }
        for (const auto& Entry : List(Manifest, TEXT("doors")))
        {
            const auto Profile = Entry->AsObject();
            if (Flag(Profile, TEXT("stationFace")) || Index(Profile, TEXT("finish")) != 0) continue;
            const int32 Zone = Index(Profile, TEXT("zone"));
            const int32 FamilySide = Index(Profile, TEXT("familySide"));
            const int32 ProfileKey = Key(static_cast<TitleDoorZone>(Zone), FamilySide);
            if (Zone < 0 || Zone > static_cast<int32>(TitleDoorZone::Pool) ||
                Catalog->Profiles.Contains(ProfileKey) || List(Profile, TEXT("nodes")).IsEmpty() ||
                List(Profile, TEXT("leaves")).Num() != 2)
            {
                Error = TEXT("The title door catalog has an invalid or repeated profile.");
                return nullptr;
            }
            Catalog->Profiles.Add(ProfileKey, Profile);
        }
        if (Catalog->Profiles.Num() != 7)
        {
            Error = TEXT("The title door catalog is missing one of the six zone looks or a Night Post guard side.");
            return nullptr;
        }
        return Catalog;
    }

    bool FCatalog::Attach(AActor& Owner, USceneComponent& Room, FVector Centre,
        frontrooms::migration::TitleDoorLook Look, FInstance& Result) const
    {
        Result.Destroy();
        const auto* Profile = Profiles.Find(Key(Look.zone, Look.side));
        if (!Profile) return false;
        const auto Fail = [&Result] { Result.Destroy(); return false; };
        auto* Origin = AddPart<USceneComponent>(Owner, Room, Result.Parts);
        Origin->SetRelativeLocation(Centre);
        Origin->RegisterComponent();
        Result.LiteFadeSeconds = LiteFadeSeconds;

        const auto& LeafRecords = List(*Profile, TEXT("leaves"));
        if (LeafRecords.Num() != 2) return Fail();
        const TArray<int32, TInlineAllocator<2>> GlassNodes{
            Index(LeafRecords[0]->AsObject(), TEXT("glass")),
            Index(LeafRecords[1]->AsObject(), TEXT("glass"))
        };
        if (GlassNodes[0] == GlassNodes[1]) return Fail();

        const auto& SourceNodes = List(*Profile, TEXT("nodes"));
        TArray<USceneComponent*> Nodes;
        Nodes.SetNumZeroed(SourceNodes.Num());
        TArray<UStaticMeshComponent*> Draws;
        Draws.SetNumZeroed(SourceNodes.Num());
        for (int32 At = 0; At < SourceNodes.Num(); ++At)
        {
            const auto Source = SourceNodes[At]->AsObject();
            const int32 ParentIndex = Index(Source, TEXT("parent"));
            if ((At == 0 && ParentIndex != -1) || (At > 0 && (ParentIndex < 0 || ParentIndex >= At))) return Fail();
            USceneComponent* Parent = At == 0 ? Origin : Nodes[ParentIndex];
            if (!Parent || !Flag(Source, TEXT("active"))) continue;

            USceneComponent* Part = nullptr;
            const int32 MeshId = Index(Source, TEXT("mesh"));
            if (MeshId >= 0)
            {
                auto* Mesh = LoadPart<UStaticMesh>(Meshes, MeshId);
                if (!Mesh) return Fail();
                auto* Draw = AddPart<UStaticMeshComponent>(Owner, *Parent, Result.Parts);
                Draw->SetStaticMesh(Mesh);
                Draw->SetRelativeTransform(Pose(Source));
                Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Draw->SetCastShadow(Text(Source, TEXT("shadows")) != TEXT("Off"));
                Draw->SetVisibility(Flag(Source, TEXT("render")));
                const int32 GlassLeaf = GlassNodes.IndexOfByKey(At);
                const auto& Slots = List(Source, TEXT("materials"));
                for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
                {
                    const int32 MaterialId = static_cast<int32>(Slots[SlotIndex]->AsNumber());
                    if (MaterialId < 0) continue;
                    auto* Material = LoadPart<UMaterialInterface>(Materials, MaterialId);
                    if (!Material) return Fail();
                    if (SlotIndex != 0 || GlassLeaf == INDEX_NONE)
                        Draw->SetMaterial(SlotIndex, FrontRoomsSurfaceBinding::PrepareForDraw(Material));
                }
                if (GlassLeaf != INDEX_NONE)
                {
                    const auto LeafRecord = LeafRecords[GlassLeaf]->AsObject();
                    auto* Material = LoadPart<UMaterialInterface>(Materials, Index(LeafRecord, TEXT("live")));
                    if (!Material) return Fail();
                    auto* Drive = UMaterialInstanceDynamic::Create(Material, Draw);
                    if (!Drive) return Fail();
                    Drive->SetScalarParameterValue(LiteDarkName, 1.f);
                    Draw->SetMaterial(0, Drive);
                    Result.Leaves[GlassLeaf].Material = Drive;
                }
                // The component enters the scene with its final mesh and authored material overrides.
                Draws[At] = Draw;
                Part = Draw;
            }
            else
            {
                Part = AddPart<USceneComponent>(Owner, *Parent, Result.Parts);
                Part->SetRelativeTransform(Pose(Source));
            }
            Part->RegisterComponent();
            Nodes[At] = Part;
            if (!AddColliders(Owner, *Part, List(Source, TEXT("colliders")), Result.Parts)) return Fail();
        }

        const auto ResolveNode = [&Nodes](int32 Id) { return Nodes.IsValidIndex(Id) ? Nodes[Id] : nullptr; };
        const auto ResolveDraw = [&Draws](int32 Id) { return Draws.IsValidIndex(Id) ? Draws[Id] : nullptr; };
        for (int32 i = 0; i < 2; ++i)
        {
            const auto Source = LeafRecords[i]->AsObject();
            auto& Leaf = Result.Leaves[i];
            Leaf.Pivot = ResolveNode(Index(Source, TEXT("pivot")));
            Leaf.Glass = ResolveDraw(GlassNodes[i]);
            if (!Leaf.Pivot.IsValid() || !Leaf.Glass.IsValid() || !Leaf.Material.IsValid()) return Fail();
            for (const auto& Entry : List(Source, TEXT("negative")))
            {
                const auto RenderPose = Entry->AsObject();
                auto* Node = ResolveNode(Index(RenderPose, TEXT("node")));
                auto* Parent = ResolveNode(Index(RenderPose, TEXT("parent")));
                if (!Node || !Parent) return Fail();
                Leaf.Negative.Add({Node, Parent, Pose(RenderPose)});
                Leaf.Positive.Add({Node, Node->GetAttachParent(), Node->GetRelativeTransform()});
            }
            if (Leaf.Negative.Num() != 3) return Fail();
        }

        for (const auto& Entry : List(*Profile, TEXT("lods")))
        {
            const auto Source = Entry->AsObject();
            auto* Root = ResolveNode(Index(Source, TEXT("node")));
            if (!Root) continue;
            auto& Group = Result.Lods.AddDefaulted_GetRef();
            Group.Root = Root;
            Group.Reference = M * Axes(Child(Source, TEXT("reference")));
            Group.Size = static_cast<float>(M * Number(Source, TEXT("size")));
            for (const auto& EntryLevel : List(Source, TEXT("levels")))
            {
                const auto Level = EntryLevel->AsObject();
                auto& Target = Group.Levels.AddDefaulted_GetRef();
                Target.Fraction = static_cast<float>(Number(Level, TEXT("height")));
                for (const auto& Value : List(Level, TEXT("renderers")))
                    if (auto* Draw = ResolveDraw(static_cast<int32>(Value->AsNumber()))) Target.Draws.Add(Draw);
            }
        }
        return true;
    }

    bool FInstance::HasLites() const
    {
        return Leaves[0].Material.IsValid() && Leaves[1].Material.IsValid();
    }

    bool FInstance::AreLiteProxiesReady() const
    {
        if (!HasLites() || !FApp::CanEverRender()) return true;

        bool bReady = true;
        for (const auto& Leaf : Leaves)
        {
            if (auto* Glass = Leaf.Glass.Get())
            {
                const bool bPending = Glass->CheckPSOPrecachingAndBoostPriority(EPSOPrecachePriority::Highest);
                bReady &= !bPending && Glass->GetSceneProxy() != nullptr;
            }
            else bReady = false;
        }
        return bReady;
    }

    void FInstance::Destroy()
    {
        for (int32 At = Parts.Num() - 1; At >= 0; --At)
            if (auto* Part = Parts[At].Get())
            {
                if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
                Part->DestroyComponent();
            }
        *this = {};
    }

    void FInstance::Pose(float Progress, float Swing)
    {
        if (!IsBuilt()) return;
        const int32 Side = Swing < 0.f ? -1 : 1;
        if (HingeSide != Side)
        {
            for (auto& Leaf : Leaves)
            {
                for (const auto& Item : Side < 0 ? Leaf.Negative : Leaf.Positive)
                {
                    auto* Node = Item.Node.Get();
                    auto* Parent = Item.Parent.Get();
                    if (!Node || !Parent) continue;
                    if (Node->GetAttachParent() != Parent)
                        Node->AttachToComponent(Parent, FAttachmentTransformRules::KeepRelativeTransform);
                    Node->SetRelativeTransform(Item.Relative);
                }
            }
            HingeSide = Side;
        }
        const float P = FMath::Clamp(Progress, 0.f, 1.f);
        const float Angle = Swing * 88.f * P * P * (3.f - 2.f * P);
        if (auto* Left = Leaves[0].Pivot.Get()) Left->SetRelativeRotation(FRotator(0., -Angle, 0.));
        if (auto* Right = Leaves[1].Pivot.Get()) Right->SetRelativeRotation(FRotator(0., Angle, 0.));
    }

    void FInstance::TickLites(bool bReady, float DeltaSeconds)
    {
        const float Target = bReady ? 1.f : 0.f;
        for (auto& Leaf : Leaves)
        {
            auto* Glass = Leaf.Glass.Get();
            auto* Drive = Leaf.Material.Get();
            if (!Glass || !Drive) continue;
            if (Leaf.bTargetLive != bReady && !Glass->WasRecentlyRendered(.05f)) Leaf.Live = Target;
            Leaf.bTargetLive = bReady;
            Leaf.Live = FMath::FInterpConstantTo(Leaf.Live, Target, DeltaSeconds, 1.f / LiteFadeSeconds);
            if (FMath::Abs(Leaf.Live - Target) < 1.e-4f) Leaf.Live = Target;
            Drive->SetScalarParameterValue(LiteDarkName, .5f + .5f * FMath::Cos(UE_PI * Leaf.Live));
        }
    }

    void FInstance::SelectDetail(FVector Eye, double VerticalFovDegrees)
    {
        const double Projection = 2. * FMath::Tan(FMath::DegreesToRadians(VerticalFovDegrees) * .5);
        for (auto& Group : Lods)
        {
            const auto* Root = Group.Root.Get();
            if (!Root) continue;
            const FVector Centre = Root->GetComponentTransform().TransformPosition(Group.Reference);
            const double Scale = Root->GetComponentScale().GetAbsMax();
            const double Fraction = Group.Size * Scale / FMath::Max(Projection * FVector::Distance(Eye, Centre), 1.);
            int32 At = 0;
            while (At < Group.Levels.Num() && Fraction < Group.Levels[At].Fraction) ++At;
            if (At == Group.Selected) continue;
            for (const auto& Level : Group.Levels)
                for (const auto& Entry : Level.Draws)
                    if (auto* Mesh = Entry.Get()) Mesh->SetVisibility(false);
            if (Group.Levels.IsValidIndex(At))
                for (const auto& Entry : Group.Levels[At].Draws)
                    if (auto* Mesh = Entry.Get()) Mesh->SetVisibility(true);
            Group.Selected = At;
        }
    }
}
