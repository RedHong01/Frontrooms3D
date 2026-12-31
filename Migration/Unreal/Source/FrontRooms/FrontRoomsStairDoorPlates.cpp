#include "FrontRoomsStairDoorPlates.h"

#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

namespace FrontRoomsStairDoorPlates
{
    namespace Source = frontrooms::migration::stair_plates;
    namespace
    {
        constexpr TCHAR AssetFolder[] = TEXT("/Game/FrontRooms/UnityImported/StairPlates/");
        const FName PlateTag(TEXT("FrontRoomsAuthoredStairDoorPlate"));

        const TCHAR* AssetSuffix(Source::Plate Kind)
        {
            return Kind == Source::Plate::FarDoor ? TEXT("FarDoor") : TEXT("NotAnExit");
        }

        UMaterialInterface* FindPlateMaterial(Source::Plate Kind, FString Language)
        {
            Language.ReplaceInline(TEXT("-"), TEXT("_"));
            const auto Load = [&](const FString& Locale)
            {
                const FString Name = FString::Printf(TEXT("MI_StairDoorPlate_%s_%s"), AssetSuffix(Kind), *Locale);
                return LoadObject<UMaterialInterface>(nullptr, *(FString(AssetFolder) + Name + TEXT(".") + Name),
                    nullptr, LOAD_NoWarn);
            };
            if (auto* Material = Load(Language)) return Material;
            return Language == TEXT("en") ? nullptr : Load(TEXT("en"));
        }

        struct FMountedPlate
        {
            TWeakObjectPtr<UStaticMeshComponent> Component;
            Source::Plate Kind;
        };

        struct FPlateLocale
        {
            TArray<FMountedPlate> Live;
            FString Language;
            FTSTicker::FDelegateHandle Handle;

            void Add(UStaticMeshComponent& Part, Source::Plate Kind)
            {
                Live.Add({&Part, Kind});
                if (!Handle.IsValid())
                    Handle = FTSTicker::GetCoreTicker().AddTicker(
                        FTickerDelegate::CreateRaw(this, &FPlateLocale::Update), .2f);
            }

            bool Update(float)
            {
                Live.RemoveAll([](const FMountedPlate& Item) { return !Item.Component.IsValid(); });
                if (Live.IsEmpty())
                {
                    Handle.Reset();
                    return false;
                }
                const FString Next = FrontRoomsPhoneText::Language();
                if (Next != Language)
                {
                    Language = Next;
                    UMaterialInterface* Inside = FrontRoomsSurfaceBinding::PrepareForDraw(
                        FindPlateMaterial(Source::Plate::FarDoor, Next));
                    UMaterialInterface* Outside = FrontRoomsSurfaceBinding::PrepareForDraw(
                        FindPlateMaterial(Source::Plate::NotAnExit, Next));
                    for (const auto& Item : Live)
                        if (auto* Part = Item.Component.Get())
                            if (auto* Material = Item.Kind == Source::Plate::FarDoor ? Inside : Outside)
                                Part->SetMaterial(0, Material);
                }
                return true;
            }
        };

        FPlateLocale& Mounted()
        {
            static FPlateLocale Registry;
            return Registry;
        }

        FVector3f ModelVector(Source::Vec3 Vector)
        {
            return {Vector.x, Vector.y, Vector.z};
        }

        UStaticMesh* PlateMesh(Source::Plate Kind, UMaterialInterface& DefaultMaterial)
        {
            // The two door plates that name a floor or the way out are cut alike, and so are the signs of both landings.
            static TWeakObjectPtr<UStaticMesh> Shared[4];
            const auto Cut = [&]
            {
                switch (Kind)
                {
                case Source::Plate::ExitDoor:
                case Source::Plate::FarDoor: return 0;
                case Source::Plate::NotAnExit: return 1;
                case Source::Plate::IdSign:
                case Source::Plate::IdSignFar: return 2;
                default: return 3;
                }
            }();
            auto& Cache = Shared[Cut];
            if (auto* Mesh = Cache.Get()) return Mesh;

            FMeshDescription Description;
            FStaticMeshAttributes Attributes(Description);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            const auto Group = Description.CreatePolygonGroup();
            const FName Slot(TEXT("StairDoorPlate"));
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
            TArray<FVertexInstanceID, TInlineAllocator<101>> Corners;
            Source::Slab(Kind,
                [&](const Source::Vertex& Vertex)
                {
                    const auto Id = Description.CreateVertex();
                    const auto Corner = Description.CreateVertexInstance(Id);
                    Attributes.GetVertexPositions()[Id] = ModelVector(Vertex.position) * 100.f;
                    Attributes.GetVertexInstanceNormals()[Corner] = ModelVector(Vertex.normal);
                    Attributes.GetVertexInstanceTangents()[Corner] = ModelVector(Vertex.tangent);
                    Attributes.GetVertexInstanceBinormalSigns()[Corner] = Vertex.binormalSign;
                    Attributes.GetVertexInstanceUVs().Set(Corner, 0, {Vertex.u, Vertex.v});
                    Corners.Add(Corner);
                },
                [&](int32 A, int32 B, int32 C)
                {
                    const FVertexInstanceID Triangle[]{Corners[A], Corners[B], Corners[C]};
                    Description.CreateTriangle(Group, Triangle);
                });

            auto* Mesh = NewObject<UStaticMesh>(GetTransientPackage(), NAME_None, RF_Transient);
            FStaticMaterial Material(&DefaultMaterial, Slot);
#if WITH_EDITORONLY_DATA
            Material.ImportedMaterialSlotName = Slot;
#endif
            Mesh->SetStaticMaterials({Material});
            UStaticMesh::FBuildMeshDescriptionsParams Build;
            Build.bFastBuild = true;
            Build.bCommitMeshDescription = false;
            Build.bMarkPackageDirty = false;
            const TArray<const FMeshDescription*> Sources{&Description};
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh, Sources);
            if (!Mesh->BuildFromMeshDescriptions(Sources, Build)) return nullptr;
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
            Cache = Mesh;
            return Mesh;
        }

        auto MountPart(AActor& Door, USceneComponent& Hinge, const Source::Hanging& Plate, const FString& Language)
            -> UStaticMeshComponent*
        {
            auto* Base = FindPlateMaterial(Plate.kind, TEXT("en"));
            if (!Base) return nullptr;
            auto* Mesh = PlateMesh(Plate.kind, *Base);
            auto* Material = FrontRoomsSurfaceBinding::PrepareForDraw(FindPlateMaterial(Plate.kind, Language));
            if (!Mesh || !Material) return nullptr;
            auto* Part = NewObject<UStaticMeshComponent>(&Door, NAME_None, RF_Transient);
            Door.AddInstanceComponent(Part);
            Part->SetupAttachment(&Hinge);
            Part->ComponentTags.Add(PlateTag);
            Part->ComponentTags.Add(FName(AssetSuffix(Plate.kind)));
            Part->SetMobility(EComponentMobility::Movable);
            const auto P = Plate.origin;
            // Door X spans the leaf and Y is its normal. Both source north hinges face the stair at +Y.
            Part->SetRelativeLocation(FVector(P.z, P.x, P.y) * 100.f);
            Part->SetRelativeRotation(FRotator(0.f, Plate.outward.x > 0 ? 90.f : -90.f, 0.f));
            Part->SetStaticMesh(Mesh);
            Part->SetMaterial(0, Material);
            Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetLightingChannels(!Plate.ownLights, true, false);
            return Part;
        }
    }

    UStaticMesh* PlateSlab(Source::Plate Kind, UMaterialInterface& DefaultMaterial)
    {
        return PlateMesh(Kind, DefaultMaterial);
    }

    bool Mount(AActor& Door, USceneComponent& Hinge, bool bWalkableStair)
    {
        TInlineComponentArray<UStaticMeshComponent*> Existing(&Door);
        if (Existing.ContainsByPredicate([](const UStaticMeshComponent* Part)
            { return Part->ComponentHasTag(PlateTag); })) return true;

        const FString Language = FrontRoomsPhoneText::Language();
        const auto Layout = bWalkableStair ? Source::Shell::Walkable : Source::Shell::Vestibule;
        TArray<FMountedPlate, TInlineAllocator<2>> Parts;
        for (const auto& Plate : Source::FixedFarDoor(Layout))
        {
            auto* Part = MountPart(Door, Hinge, Plate, Language);
            if (!Part)
            {
                // No incomplete pair, and no dependency from handoff/door readiness to optional art.
                for (const auto& Made : Parts)
                    if (auto* Component = Made.Component.Get())
                    {
                        Door.RemoveInstanceComponent(Component);
                        Component->DestroyComponent();
                    }
                return false;
            }
            Parts.Add({Part, Plate.kind});
        }
        for (const auto& Item : Parts)
        {
            auto* Part = Item.Component.Get();
            Part->RegisterComponent();
            Mounted().Add(*Part, Item.Kind);
        }
        return true;
    }
}
