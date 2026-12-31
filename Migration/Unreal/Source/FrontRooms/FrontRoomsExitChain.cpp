#include "FrontRoomsExitChain.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsExitChainMotion.h"

#include "../../../UnrealCore/FrontRoomsExitChainGeometry.hpp"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

namespace FrontRoomsExitChain
{
    namespace Authored = frontrooms::migration::exitChain;

    namespace
    {
        const FName LockedTag(TEXT("FrontRoomsExitChainLocked"));
        const FName ReleasedTag(TEXT("FrontRoomsExitChainReleased"));
        const FName StapleTag(TEXT("FrontRoomsExitChainStaple"));
        const FName LinkTag(TEXT("FrontRoomsExitChainLinks"));
        const FName ChainSlot(TEXT("Prop_ChainOxide"));

        struct FKit
        {
            const TCHAR* Name;
            float FirstDistance;
            float SecondDistance;
            UStaticMesh* Lod[3]{};
        };

        FVector3f Axes(Authored::Vector V)
        {
            return {V.z, V.x, V.y};
        }

        FTransform Transform(const Authored::Pose& Pose)
        {
            const auto R = Pose.rotation;
            const auto Axis = Axes(R.xyz);
            const FQuat Rotation(Axis.X, Axis.Y, Axis.Z, R.w);
            return {Rotation.GetNormalized(), FVector(Axes(Pose.position)) * 100.f};
        }

        bool Resolve(FKit& Kit)
        {
            for (int32 Lod = 0; Lod < 3; ++Lod)
            {
                const FString Object = FString::Printf(TEXT("%s_%s_LOD%d"), Kit.Name, Kit.Name, Lod);
                const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),
                    Kit.Name, *Object, *Object);
                Kit.Lod[Lod] = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
                if (!Kit.Lod[Lod]) return false;
            }
            return true;
        }

        UStaticMesh* ChainMesh(bool bLocked)
        {
            static TWeakObjectPtr<UStaticMesh> Cache[2];
            auto& Cached = Cache[bLocked ? 0 : 1];
            if (auto* Existing = Cached.Get()) return Existing;

            auto* Material = LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_ChainOxide.M_Prop_ChainOxide"), nullptr, LOAD_NoWarn);
            if (!Material) return nullptr;
            const auto Line = Authored::MakeLockedLine();
            const auto Locked = Authored::LockedLinks(Line);
            const auto Released = bLocked ? std::vector<Authored::Link>() : Authored::ReleasedLinks(Locked.size());
            const auto& Links = bLocked ? Locked : Released;
            FMeshDescription Descriptions[3];
            TArray<const FMeshDescription*> Sources;
            for (int32 Lod = 0; Lod < 3; ++Lod)
            {
                FMeshDescription& Description = Descriptions[Lod];
                FStaticMeshAttributes Attributes(Description);
                Attributes.Register();
                Attributes.GetVertexInstanceUVs().SetNumChannels(1);
                const auto Group = Description.CreatePolygonGroup();
                Attributes.GetPolygonGroupMaterialSlotNames()[Group] = ChainSlot;
                TArray<FVertexInstanceID> Corners;
                Authored::Mesh(Links, Authored::Details[Lod],
                    [&](const Authored::Vertex& Source)
                    {
                        const auto Id = Description.CreateVertex();
                        const auto Corner = Description.CreateVertexInstance(Id);
                        Attributes.GetVertexPositions()[Id] = Axes(Source.position) * 100.f;
                        Attributes.GetVertexInstanceNormals()[Corner] = Axes(Source.normal);
                        Attributes.GetVertexInstanceTangents()[Corner] = Axes(Source.tangent);
                        Attributes.GetVertexInstanceBinormalSigns()[Corner] = 1.f;
                        Attributes.GetVertexInstanceUVs().Set(Corner, 0, FVector2f(Source.u, 1.f - Source.v));
                        Corners.Add(Corner);
                    },
                    [&](int32 A, int32 B, int32 C)
                    {
                        // Unreal's geometric front normal is C-A crossed with B-A.
                        const FVertexInstanceID Triangle[]{Corners[A], Corners[C], Corners[B]};
                        Description.CreateTriangle(Group, Triangle);
                    });
                Sources.Add(&Description);
            }

            auto* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
            FStaticMaterial MaterialSlot(Material, ChainSlot);
#if WITH_EDITORONLY_DATA
            MaterialSlot.ImportedMaterialSlotName = ChainSlot;
#endif
            Mesh->SetStaticMaterials({MaterialSlot});
            UStaticMesh::FBuildMeshDescriptionsParams Build;
            Build.bFastBuild = true;
            Build.bCommitMeshDescription = false;
            Build.bMarkPackageDirty = false;
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, Sources);
            if (!Mesh->BuildFromMeshDescriptions(Sources, Build)) return nullptr;
            Mesh->GetRenderData()->ScreenSize[1].Default = .12f;
            Mesh->GetRenderData()->ScreenSize[2].Default = .04f;
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
            Cached = Mesh;
            return Mesh;
        }

        template<class T>
        T& Part(AActor& Door, USceneComponent& Parent, FName Tag, const FTransform& Pose)
        {
            auto* Component = NewObject<T>(&Door, NAME_None, RF_Transient);
            Door.AddInstanceComponent(Component);
            Component->SetupAttachment(&Parent);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeTransform(Pose);
            Component->ComponentTags.Add(Tag);
            return *Component;
        }

        USceneComponent& Group(AActor& Door, USceneComponent& Parent, FName Tag, const FTransform& Pose,
            bool bVisible = true)
        {
            auto& Component = Part<USceneComponent>(Door, Parent, Tag, Pose);
            Component.SetVisibility(bVisible);
            Component.RegisterComponent();
            return Component;
        }

        UStaticMeshComponent& MeshPart(AActor& Door, USceneComponent& Parent, FName Tag, UStaticMesh& Asset, float Min = 0.f, float Max = 0.f)
        {
            auto& PartComponent = Part<UStaticMeshComponent>(Door, Parent, Tag, FTransform::Identity);
            PartComponent.SetStaticMesh(&Asset);
            PartComponent.MinDrawDistance = Min;
            PartComponent.bAllowCullDistanceVolume = false;
            PartComponent.SetCullDistance(Max);
            PartComponent.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            PartComponent.SetCanEverAffectNavigation(false);
            PartComponent.SetVisibility(Parent.IsVisible());
            PartComponent.RegisterComponent();
            return PartComponent;
        }

        USceneComponent& Hardware(AActor& Door, USceneComponent& Parent, FName Tag, const Authored::Pose& Pose, const FKit& Kit)
        {
            auto& Root = Group(Door, Parent, Tag, Transform(Pose), Parent.IsVisible());
            const float Starts[]{0.f, Kit.FirstDistance, Kit.SecondDistance};
            const float Ends[]{Kit.FirstDistance, Kit.SecondDistance, 0.f};
            for (int32 Lod = 0; Lod < 3; ++Lod)
                MeshPart(Door, Root, Tag, *Kit.Lod[Lod], Starts[Lod], Ends[Lod]);
            return Root;
        }

        struct FPadlockParts { USceneComponent& Root; USceneComponent& Shackle; USceneComponent& Plug; };

        FPadlockParts Padlock(AActor& Door, USceneComponent& Parent, const Authored::Pose& Pose, bool bOpen,
            const FKit& Body, const FKit& Shackle, const FKit& Plug)
        {
            auto& Root = Group(Door, Parent, TEXT("FrontRoomsExitPadlock"), Transform(Pose), Parent.IsVisible());
            Hardware(Door, Root, TEXT("FrontRoomsExitPadlockBody"), {}, Body);
            auto& ShackleMount = Hardware(Door, Root, TEXT("FrontRoomsExitPadlockShackle"),
                Authored::Shackle(bOpen ? Authored::PopTravel : 0.f, bOpen ? Authored::Swivel : 0.f), Shackle);
            auto& PlugMount = Hardware(Door, Root, TEXT("FrontRoomsExitPadlockPlug"), {Authored::PlugPoint, {}}, Plug);
            return {Root, ShackleMount, PlugMount};
        }
    }

    bool Attach(AActor& Door, USceneComponent& ShutFrame, USceneComponent& MovingLeaf, bool bLocked)
    {
        if (Door.FindComponentByTag<USceneComponent>(LockedTag))
        {
            SetLocked(Door, bLocked);
            return true;
        }

        // Source kit sidecar distances, authored at 76 degrees / LOD bias 1, converted to cm.
        FKit Staple{TEXT("Kit_ChainStaple"), 610.f, 800.f};
        FKit Body{TEXT("Kit_Padlock_Body"), 150.f, 500.f};
        FKit Shackle{TEXT("Kit_Padlock_Shackle"), 150.f, 500.f};
        FKit Plug{TEXT("Kit_Padlock_Plug"), 100.f, 300.f};
        if (!Resolve(Staple) || !Resolve(Body) || !Resolve(Shackle) || !Resolve(Plug)) return false;
        UStaticMesh* const LockedChain = ChainMesh(true);
        UStaticMesh* const ReleasedChain = ChainMesh(false);
        if (!LockedChain || !ReleasedChain) return false;

        Hardware(Door, ShutFrame, StapleTag, {Authored::StapleAnchor, Authored::AngleAxis(90.f, Authored::Up)}, Staple);
        auto& Locked = Group(Door, MovingLeaf, LockedTag, FTransform::Identity, bLocked);
        MeshPart(Door, Locked, LinkTag, *LockedChain);
        Padlock(Door, Locked, Authored::LockedBody(), false, Body, Shackle, Plug);
        auto& Released = Group(Door, ShutFrame, ReleasedTag, FTransform::Identity, !bLocked);
        auto& ReleasedMesh = MeshPart(Door, Released, LinkTag, *ReleasedChain);
        const auto Parts = Padlock(Door, Released, Authored::ReleasedBody(), true, Body, Shackle, Plug);
        auto* Motion = NewObject<UFrontRoomsExitChainMotion>(&Door, NAME_None, RF_Transient);
        Door.AddInstanceComponent(Motion);
        Motion->Bind(ShutFrame, MovingLeaf, Locked, Released, ReleasedMesh, Parts.Root, Parts.Shackle, Parts.Plug, bLocked);
        Motion->AddTickPrerequisiteActor(&Door);
        Motion->RegisterComponent();
        return true;
    }

    void SetLocked(AActor& Door, bool bLocked)
    {
        if (auto* Motion = Door.FindComponentByClass<UFrontRoomsExitChainMotion>()) Motion->SetLocked(bLocked);
    }

    void BeginTurn(AActor& Door)
    {
        if (auto* Motion = Door.FindComponentByClass<UFrontRoomsExitChainMotion>()) Motion->BeginTurn();
    }

    void UpdateTurn(AActor& Door, float Clock)
    {
        if (auto* Motion = Door.FindComponentByClass<UFrontRoomsExitChainMotion>())
        {
            if (!Motion->IsPlaying() && Clock < .86f) Motion->BeginTurn();
            Motion->UpdateTurn(Clock);
        }
    }

    void FinishTurn(AActor& Door, bool bCommitted, bool bReset)
    {
        if (auto* Motion = Door.FindComponentByClass<UFrontRoomsExitChainMotion>()) Motion->FinishTurn(bCommitted, bReset);
    }

    const USceneComponent* Plug(const AActor& Door)
    {
        const auto* Motion = Door.FindComponentByClass<UFrontRoomsExitChainMotion>();
        return Motion ? Motion->GetPlug() : nullptr;
    }
}
