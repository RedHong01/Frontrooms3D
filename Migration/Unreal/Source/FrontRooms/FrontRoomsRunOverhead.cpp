#include "FrontRoomsRunOverhead.h"
#include "FrontRoomsRunOverheadLod.h"
#include "FrontRoomsRunOverheadLodMaterial.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsLumenShell.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsRuntimeMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunOverhead
{
    namespace Source = frontrooms::migration::run_overhead;
    namespace Run = frontrooms::migration::run_rooms;
    using Source::PartKind;

    namespace
    {
        constexpr const TCHAR* Names[] = {
            TEXT("Kit_SprinklerMain_3m"),TEXT("Kit_SprinklerHead_Upright"),TEXT("Kit_PipeHanger_Band"),
            TEXT("Kit_CableTray_3m"),nullptr,nullptr,TEXT("Kit_ConduitEMT"),TEXT("Kit_ConduitStrap"),
            TEXT("Kit_OutletHandyBox"),TEXT("Kit_Duct_3m"),TEXT("Kit_DuctHanger"),TEXT("Kit_DuctWallCollar"),
            TEXT("Kit_Duct_0500"),nullptr,nullptr,nullptr
        };
        static_assert(UE_ARRAY_COUNT(Names) == static_cast<int32>(PartKind::Count));

        constexpr TCHAR NylonPackage[] = TEXT("/Game/FrontRooms/RuntimeMaterials/Run/M_Run_OverheadNylonIvory");
        constexpr TCHAR NylonName[] = TEXT("M_Run_OverheadNylonIvory");

        FString NylonPath()
        {
            return FString(NylonPackage)+TEXT(".")+NylonName;
        }

        bool IsNylon(const FStaticMaterial& Slot)
        {
            const FName Nylon(TEXT("Prop_NylonIvory"));
#if WITH_EDITORONLY_DATA
            if (Slot.ImportedMaterialSlotName == Nylon) return true;
#endif
            return Slot.MaterialSlotName == Nylon ||
                (Slot.MaterialInterface && Slot.MaterialInterface->GetFName() == TEXT("M_Prop_PlasticPutty"));
        }

        FVector MapAxes(Run::AlarmPoint P) { return FVector(P.z,P.x,P.y); }

        UStaticMesh* LoadKit(const TCHAR* Kit)
        {
            const FString Name = FString::Printf(TEXT("%s_%s_LOD0"),Kit,Kit);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"),Kit,*Name,*Name);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,*Path));
        }

        UMaterialInterface* LoadFinish(const TCHAR* Name)
        {
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,
                *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name)));
        }

        bool IsDuctSheet(PartKind Kind)
        {
            return Kind == PartKind::DuctCap || Kind == PartKind::DuctCapSlip || Kind == PartKind::DuctCapCleat;
        }

        UStaticMesh* BuildSheets(AActor& Owner,const Source::Plan& Layout)
        {
            auto* Steel = LoadFinish(TEXT("RunB_GalvSteel"));
            auto* DuctSteel = LoadFinish(TEXT("Prop_DoorSlatGalv"));
            if (!Steel || !DuctSteel) return nullptr;

            FMeshDescription Description;
            FStaticMeshAttributes Attributes(Description);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            const FName NamesOfSheets[] = {TEXT("RunB_GalvSteel"),TEXT("Prop_DoorSlatGalv")};
            UMaterialInterface* Finishes[] = {Steel,DuctSteel};
            FPolygonGroupID Groups[2];
            TArray<FStaticMaterial> Materials;
            for (const auto& Part : Layout.parts)
            {
                if (Names[static_cast<int32>(Part.kind)]) continue;
                const int32 Index = IsDuctSheet(Part.kind) ? 1 : 0;
                if (Groups[Index].GetValue() == INDEX_NONE)
                {
                    Groups[Index] = Description.CreatePolygonGroup();
                    Attributes.GetPolygonGroupMaterialSlotNames()[Groups[Index]] = NamesOfSheets[Index];
                    Materials.Emplace(Finishes[Index],NamesOfSheets[Index]);
                }

                const auto Centre = FVector3f(MapAxes(Part.position))*100.f;
                for (const auto& Face : Run::PlanarBox(Part.size))
                {
                    const FVector3f Normal(MapAxes(Face.normal));
                    const FVector3f Start(MapAxes(Face.corners[0]));
                    const FVector3f Tangent = (FVector3f(MapAxes(Face.corners[1]))-Start).GetSafeNormal();
                    const FVector3f Bitangent = (Start-FVector3f(MapAxes(Face.corners[3]))).GetSafeNormal();
                    const float Sign = FVector3f::DotProduct(FVector3f::CrossProduct(Normal,Tangent),Bitangent) < 0.f ? -1.f : 1.f;
                    const FVector2f UVs[] = {{0.f,1.f},{Face.u,1.f},{Face.u,1.f-Face.v},{0.f,1.f-Face.v}};
                    FVertexInstanceID Instances[4];
                    for (int32 I = 0; I < 4; ++I)
                    {
                        const auto Vertex = Description.CreateVertex();
                        const auto Instance = Description.CreateVertexInstance(Vertex);
                        Instances[I] = Instance;
                        Attributes.GetVertexPositions()[Vertex] = Centre+FVector3f(MapAxes(Face.corners[I]))*100.f;
                        Attributes.GetVertexInstanceNormals()[Instance] = Normal;
                        Attributes.GetVertexInstanceTangents()[Instance] = Tangent;
                        Attributes.GetVertexInstanceBinormalSigns()[Instance] = Sign;
                        Attributes.GetVertexInstanceUVs().Set(Instance,0,UVs[I]);
                    }
                    const FVertexInstanceID First[] = {Instances[0],Instances[2],Instances[1]};
                    const FVertexInstanceID Second[] = {Instances[0],Instances[3],Instances[2]};
                    Description.CreateTriangle(Groups[Index],First);
                    Description.CreateTriangle(Groups[Index],Second);
                }
            }

            auto* Mesh = NewObject<UStaticMesh>(&Owner,NAME_None,RF_Transient);
            Mesh->SetStaticMaterials(MoveTemp(Materials));
            FrontRoomsRuntimeMesh::PrepareStreaming(*Mesh,{&Description});
            UStaticMesh::FBuildMeshDescriptionsParams Params;
            Params.bFastBuild = true;
            Params.bCommitMeshDescription = false;
            Params.bMarkPackageDirty = false;
            if (!Mesh->BuildFromMeshDescriptions({&Description},Params)) return nullptr;
            FrontRoomsLumenShell::GiveCards(*Mesh,Description);
            Mesh->GetBodySetup()->bNeverNeedsCookedCollisionData = true;
            return Mesh;
        }

        void Configure(AActor& Owner,USceneComponent& Root,UStaticMeshComponent& Component,UStaticMesh& Mesh,
            TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            Owner.AddInstanceComponent(&Component);
            Component.SetupAttachment(&Root);
            Component.SetMobility(EComponentMobility::Movable);
            Component.SetStaticMesh(&Mesh);
            Component.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component.SetCanEverAffectNavigation(false);
            Component.SetCastShadow(false);
            Component.SetAffectDistanceFieldLighting(false);
            FrontRoomsRunD9::Mark(Component,frontrooms::migration::run_d9::Receiver::High);
            Parts.Add(&Component);
        }
    }

    bool Mount(AActor& Owner,USceneComponent& MapRoot,const Run::PlainRoomFrame& Frame,
        TArray<TWeakObjectPtr<USceneComponent>>& Parts, FrontRoomsRunOverheadLod::FState* ViewLod)
    {
        const Source::Plan Layout = Source::Build({Frame.cells});
        if (Layout.parts.empty()) return false;
        TArray<FTransform> Instances[UE_ARRAY_COUNT(Names)];
        for (const auto& Part : Layout.parts)
        {
            const int32 Index = static_cast<int32>(Part.kind);
            if (!Names[Index]) continue;
            Instances[Index].Emplace(FRotationMatrix::MakeFromXZ(MapAxes(Part.forward),MapAxes(Part.up)).ToQuat(),
                MapAxes(Part.position)*100.,MapAxes(Part.scale));
        }

        UStaticMesh* Meshes[UE_ARRAY_COUNT(Names)]{};
        for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
        {
            if (Instances[I].IsEmpty()) continue;
            Meshes[I] = LoadKit(Names[I]);
            if (!Meshes[I]) return false;
        }
        const int32 Junction = static_cast<int32>(PartKind::JunctionBox);
        auto* Nylon = FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,*NylonPath(),nullptr,LOAD_NoWarn));
        const int32 NylonSlot = Meshes[Junction]->GetStaticMaterials().IndexOfByPredicate(IsNylon);
        auto* Sheets = BuildSheets(Owner,Layout);
        if (!Sheets || !Nylon || NylonSlot == INDEX_NONE) return false;

        auto* Root = NewObject<USceneComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Root);
        Root->SetupAttachment(&MapRoot);
        Root->SetMobility(EComponentMobility::Movable);
        Root->SetRelativeLocationAndRotation(MapAxes(Frame.origin)*100.,FVector(Frame.axis.y,Frame.axis.x,0.).Rotation());
        Root->ComponentTags.Add(TEXT("FrontRooms.RunOverhead"));
        Root->RegisterComponent();
        Parts.Add(Root);

        auto* SheetBatch = NewObject<UStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
        Configure(Owner,*Root,*SheetBatch,*Sheets,Parts);
        SheetBatch->ComponentTags.Add(TEXT("FrontRooms.RunOverhead.Sheets"));
        SheetBatch->RegisterComponent();
        for (int32 I = 0; I < UE_ARRAY_COUNT(Names); ++I)
        {
            if (!Meshes[I]) continue;
            auto* Component = NewObject<UInstancedStaticMeshComponent>(&Owner,NAME_None,RF_Transient);
            Configure(Owner,*Root,*Component,*Meshes[I],Parts);
            Component->ComponentTags.Add(Names[I]);
            if (I == Junction) Component->SetMaterial(NylonSlot,Nylon);
            Component->RegisterComponent();
            if (!ViewLod || !ViewLod->Track(*Component,Names[I],static_cast<PartKind>(I),Instances[I],
                    I == Junction ? Nylon : nullptr,Parts))
                Component->AddInstances(Instances[I],false,false,false);
        }
        return true;
    }
#if WITH_EDITOR
    bool BakeLodMaterials()
    {
        if (!GenerateNylon()) return false;
        auto* Ivory = LoadObject<UMaterialInterface>(nullptr,*NylonPath());
        if (!Ivory) return false;
        TArray<UMaterialInterface*> Surfaces;
        for (const auto& Profile : Source::LodProfiles)
        {
            const int32 Index = static_cast<int32>(Profile.kind);
            for (int32 Tier = 0; Tier < static_cast<int32>(Profile.count); ++Tier)
            {
                const auto* Mesh = FrontRoomsRunOverheadLod::LoadTier(Names[Index],Tier);
                if (!Mesh || Mesh->GetStaticMaterials().IsEmpty()) return false;
                for (const auto& Slot : Mesh->GetStaticMaterials())
                {
                    auto* Material = FrontRoomsRunOverheadLod::ResolveStock(Slot,
                        Profile.kind == PartKind::JunctionBox ? Ivory : nullptr);
                    if (!Material) return false;
                    Surfaces.AddUnique(Material);
                }
            }
        }
        return FrontRoomsRunOverheadLod::BakeFadeMaterials(Surfaces);
    }

    bool GenerateNylon()
    {
        auto* Existing = LoadObject<UMaterial>(nullptr,*NylonPath(),nullptr,LOAD_NoWarn | LOAD_Quiet);
        auto* Package = Existing ? Existing->GetOutermost() : CreatePackage(NylonPackage);
        if (!Package) return false;
        const FName Key(TEXT("FrontRoomsRunOverheadNylon"));
        constexpr TCHAR Revision[] = TEXT("58356626-fbx-ivory-instanced");
        if (Existing && FString(Revision) == Package->GetMetaData().GetValue(Existing,Key) && !Package->IsDirty()) return true;
        auto* Material = Existing ? Existing : NewObject<UMaterial>(Package,FName(NylonName),RF_Public | RF_Standalone);
        if (!Material) return false;

        Material->PreEditChange(nullptr);
        Material->MaterialDomain = MD_Surface;
        Material->BlendMode = BLEND_Opaque;
        Material->SetShadingModel(MSM_DefaultLit);
        auto& Expressions = Material->GetExpressionCollection();
        Expressions.Empty();
        auto& Inputs = *Material->GetEditorOnlyData();
        auto* Color = NewObject<UMaterialExpressionConstant3Vector>(Material);
        // Exact linear color of the embedded textureless URP/Lit FBX material.
        Color->Constant = FLinearColor(.886f,.851f,.749f);
        Expressions.AddExpression(Color);
        Inputs.BaseColor.Connect(0,Color);
        const auto Scalar = [&](float Value)
        {
            auto* Node = NewObject<UMaterialExpressionConstant>(Material);
            Node->R = Value;
            Expressions.AddExpression(Node);
            return Node;
        };
        Inputs.Roughness.Connect(0,Scalar(.45f));
        Inputs.Metallic.Connect(0,Scalar(0.f));
        Inputs.Specular.Connect(0,Scalar(.5f));
        Material->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes,true);   // the junction boxes are drawn as instances
        Material->PostEditChange();

        Package->GetMetaData().SetValue(Material,Key,Revision);
        Package->MarkPackageDirty();
        if (!Existing) FAssetRegistryModule::AssetCreated(Material);
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package,Material,
            *FPackageName::LongPackageNameToFilename(NylonPackage,FPackageName::GetAssetPackageExtension()),Args);
    }
#endif
}
