#include "FrontRoomsStructuresWellF3Pavers.h"

#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsStructuresWellF3PaversData.inl"
#include "FrontRoomsStructuresWellF3TodayData.inl"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Base64.h"
#include "Misc/Compression.h"
#include "Serialization/MemoryReader.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "MaterialShared.h"
#include "Misc/App.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsStructuresWellF3Pavers
{
namespace
{
    namespace Data=FrontRoomsStructuresWellF3PaversData;
    namespace Today=FrontRoomsStructuresWellF3TodayData;

    constexpr const TCHAR* GlassPath=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_GlassBlock.M_Prop_GlassBlock");
    constexpr const TCHAR* PhonePath=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_GlassBlock_Phone.M_Prop_GlassBlock_Phone");
    constexpr const TCHAR* GridPath=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Trans_AluminiumSatin.M_Trans_AluminiumSatin");
    constexpr const TCHAR* TodayGlassPath=TEXT("/Game/FrontRooms/RuntimeMaterials/Structures/SP2/M_SP2_F3E7Today.M_SP2_F3E7Today");
    constexpr const TCHAR* TodayGridPath=TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_StainlessSatin.M_Prop_StainlessSatin");
    constexpr int32 GlassSlot=0;
    constexpr int32 ExpectedVertices[]={20880,960,24};
    constexpr int32 ExpectedIndices[]={30240,1440,36};
    constexpr int32 ExpectedSlots[]={0,1,1};
    constexpr int32 TodayVertices[]={24,312};
    constexpr int32 TodayIndices[]={36,468};
    constexpr int32 TodaySlots[]={0,1};

    static_assert(UE_ARRAY_COUNT(ExpectedVertices)==Data::Batches);
    static_assert(UE_ARRAY_COUNT(ExpectedIndices)==Data::Batches);
    static_assert(UE_ARRAY_COUNT(ExpectedSlots)==Data::Batches);

    static_assert(UE_ARRAY_COUNT(TodayVertices)==Today::Batches);
    static_assert(UE_ARRAY_COUNT(TodayIndices)==Today::Batches);
    static_assert(UE_ARRAY_COUNT(TodaySlots)==Today::Batches);

    struct FSourceVertex
    {
        float X,Y,Z,Nx,Ny,Nz,U,V;
    };

    static_assert(sizeof(FSourceVertex)==32);

    bool ReadSourceGeometry(TArray<uint8>& Geometry, bool bToday)
    {
        const int32 Base64Chars=bToday ? Today::Base64Chars : Data::Base64Chars;
        const int32 CompressedBytes=bToday ? Today::CompressedBytes : Data::CompressedBytes;
        const int32 GeometryBytes=bToday ? Today::GeometryBytes : Data::GeometryBytes;
        const auto Chunks=bToday ? MakeArrayView(Today::Chunks) : MakeArrayView(Data::Chunks);
        FAnsiString Encoded;
        Encoded.Reserve(Base64Chars);
        for (const auto* Chunk:Chunks) Encoded+=Chunk;
        if (Encoded.Len()!=Base64Chars) return false;
        TArray<uint8> Compressed;
        Compressed.SetNumUninitialized(CompressedBytes);
        if (!FBase64::Decode(*Encoded,Encoded.Len(),Compressed.GetData())) return false;
        Geometry.SetNumUninitialized(GeometryBytes);
        return FCompression::UncompressMemory(NAME_Zlib,Geometry.GetData(),Geometry.Num(),
            Compressed.GetData(),Compressed.Num());
    }

    bool BuildGeometry(UE::Geometry::FDynamicMesh3& Render, bool bToday)
    {
        TArray<uint8> Geometry;
        if (!ReadSourceGeometry(Geometry,bToday)) return false;
        const int32* VertexCounts=bToday ? TodayVertices : ExpectedVertices;
        const int32* IndexCounts=bToday ? TodayIndices : ExpectedIndices;
        const int32* Slots=bToday ? TodaySlots : ExpectedSlots;
        const int32 BatchCount=bToday ? Today::Batches : Data::Batches;
        FMemoryReader Reader(Geometry);
        Render.EnableTriangleGroups();
        Render.EnableAttributes();
        auto& Attributes=*Render.Attributes();
        Attributes.EnableMaterialID();
        for (int32 Group=0;Group<BatchCount;++Group)
        {
            int32 Vertices=0,Indices=0,Slot=INDEX_NONE;
            Reader << Vertices << Indices << Slot;
            if (Reader.IsError() || Vertices!=VertexCounts[Group] || Indices!=IndexCounts[Group] || Slot!=Slots[Group]) return false;
            const int32 StartVertex=Render.MaxVertexID();
            const int32 StartNormal=Attributes.PrimaryNormals()->MaxElementID();
            const int32 StartUv=Attributes.PrimaryUV()->MaxElementID();
            for (int32 Index=0;Index<Vertices;++Index)
            {
                FSourceVertex V{};
                Reader << V.X << V.Y << V.Z << V.Nx << V.Ny << V.Nz << V.U << V.V;
                Render.AppendVertex(FVector(V.Z,V.X,V.Y)*100.);
                Attributes.PrimaryNormals()->AppendElement(FVector3f(V.Nz,V.Nx,V.Ny));
                // The existing tile graph decodes the imported Unity V convention.
                Attributes.PrimaryUV()->AppendElement(FVector2f(V.U,1.f-V.V));
            }
            for (int32 Index=0;Index<Indices;Index+=3)
            {
                uint16 A=0,B=0,C=0;
                Reader << A << B << C;
                if (Reader.IsError() || A>=Vertices || B>=Vertices || C>=Vertices) return false;
                // Source triangles face along their supplied Unity normals. Unreal's dynamic mesh
                // renderer uses the opposite order after the Y-up to Z-up axis permutation.
                const int32 Triangle=Render.AppendTriangle(StartVertex+A,StartVertex+C,StartVertex+B,Group);
                if (Triangle<0) return false;
                Attributes.PrimaryNormals()->SetTriangle(Triangle,{StartNormal+A,StartNormal+C,StartNormal+B});
                Attributes.PrimaryUV()->SetTriangle(Triangle,{StartUv+A,StartUv+C,StartUv+B});
                Attributes.GetMaterialID()->SetScalarValue(Triangle,Slot);
            }
        }
        return !Reader.IsError() && Reader.Tell()==Reader.TotalSize();
    }
}

bool Build(AActor& Owner, USceneComponent& Root, FParts& Out, bool bPhoneTier, bool bToday)
{
    if (Root.GetOwner()!=&Owner)
    {
        Out.Error=TEXT("SP2 F3 E7 glass pavers require the district root.");
        return false;
    }
    auto* Draw=Out.Draw.Get();
    if (Draw && (Draw->GetOwner()!=&Owner || Draw->GetAttachParent()!=&Root))
    {
        Out.Error=TEXT("SP2 F3 E7 glass pavers are already mounted on another root.");
        return false;
    }
    Out.Error.Reset();
    const bool bSameArt=Draw && Out.bToday==bToday;
    if (bSameArt && (bToday || Out.bPhoneTier==bPhoneTier))
    {
        Out.bPhoneTier=bPhoneTier;
        return true;
    }

    // Unity's laminate uses the opaque pass. Keep the native bound finish and the authored below-floor lighting as separate inputs.
    const auto LoadOpaque=[](const TCHAR* Path)
    {
        auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(
            LoadObject<UMaterialInterface>(nullptr,Path,nullptr,LOAD_NoWarn));
        return Material && Material->GetBlendMode()==BLEND_Opaque ? Material : nullptr;
    };
    const TCHAR* Path=bToday ? TodayGlassPath : (bPhoneTier ? PhonePath : GlassPath);
    auto* Glass=LoadOpaque(Path);
    if (!Glass)
    {
        Out.Error=FString::Printf(TEXT("SP2 F3 E7 requires the original opaque glass material %s."),Path);
        return false;
    }
    if (bSameArt)
    {
        Draw->SetMaterial(GlassSlot,Glass);
        Out.bPhoneTier=bPhoneTier;
        return true;
    }
    auto* Grid=LoadOpaque(bToday ? TodayGridPath : GridPath);
    if (!Grid)
    {
        Out.Error=TEXT("SP2 F3 E7 requires its original steel or aluminium grid finish.");
        return false;
    }

    UE::Geometry::FDynamicMesh3 Geometry;
    if (!BuildGeometry(Geometry,bToday))
    {
        Out.Error=TEXT("The pinned SP2 F3 E7 glass pavers triangle and texture coordinate table was invalid.");
        return false;
    }

    if (!Draw)
    {
        Draw=NewObject<UDynamicMeshComponent>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Draw);
        Draw->SetupAttachment(&Root);
        Draw->SetMobility(EComponentMobility::Movable);
        Draw->SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
        Draw->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Draw->SetCanEverAffectNavigation(false);
    }
    Draw->ConfigureMaterialSet({Glass,Grid});
    Draw->SetCastShadow(bToday);
    Draw->SetMesh(MoveTemp(Geometry));
    if (!Draw->IsRegistered()) Draw->RegisterComponent();
    Out.Draw=Draw;
    Out.bPhoneTier=bPhoneTier;
    Out.bToday=bToday;
    return true;
}

#if WITH_EDITOR
bool GenerateTodayMaterial()
{
    const FString ObjectPath(TodayGlassPath);
    const FString PackageName=FPackageName::ObjectPathToPackageName(ObjectPath);
    const FString ObjectName=FPackageName::ObjectPathToObjectName(ObjectPath);
    auto* Material=LoadObject<UMaterial>(nullptr,TodayGlassPath,nullptr,LOAD_NoWarn|LOAD_Quiet);
    const auto Linear=[](float V) { return FMath::Pow((V+.055f)/1.055f,2.4f); };
    const FLinearColor Base(Linear(.80f),Linear(.86f),Linear(.84f));
    const FLinearColor Emission(.95f*1.3f,.97f*1.3f,.9f*1.3f);
    constexpr float Roughness=.30f;
    const FName BaseName(TEXT("E7SourceBase"));
    const FName EmissionName(TEXT("E7SourceEmission"));
    const FName RoughnessName(TEXT("E7SourceRoughness"));
    if (Material)
    {
        FLinearColor ExistingBase=FLinearColor::Black;
        FLinearColor ExistingEmission=FLinearColor::Black;
        float ExistingRoughness=0.f;
        if (Material->MaterialDomain==MD_Surface && Material->GetBlendMode()==BLEND_Opaque &&
            Material->GetShadingModels().HasOnlyShadingModel(MSM_DefaultLit) &&
            Material->GetVectorParameterValue(FMaterialParameterInfo(BaseName),ExistingBase) && ExistingBase.Equals(Base,1.e-6f) &&
            Material->GetVectorParameterValue(FMaterialParameterInfo(EmissionName),ExistingEmission) && ExistingEmission.Equals(Emission,1.e-6f) &&
            Material->GetScalarParameterValue(FMaterialParameterInfo(RoughnessName),ExistingRoughness) &&
            FMath::IsNearlyEqual(ExistingRoughness,Roughness,1.e-6f)) return true;
    }

    auto* Package=CreatePackage(*PackageName);
    if (!Package) return false;
    const bool bNew=!Material;
    if (bNew) Material=NewObject<UMaterial>(Package,FName(*ObjectName),RF_Public|RF_Standalone|RF_Transactional);
    if (!Material) return false;

    Material->PreEditChange(nullptr);
    Material->GetExpressionCollection().Empty();
    Material->MaterialDomain=MD_Surface;
    Material->BlendMode=BLEND_Opaque;
    Material->SetShadingModel(MSM_DefaultLit);
    auto& Graph=*Material->GetEditorOnlyData();
    const auto Vector=[&](FName Parameter,FLinearColor Value)
    {
        auto* Node=NewObject<UMaterialExpressionVectorParameter>(Material);
        Node->Material=Material;
        Node->ParameterName=Parameter;
        Node->DefaultValue=Value;
        Material->GetExpressionCollection().AddExpression(Node);
        return Node;
    };
    Graph.BaseColor.Connect(0,Vector(BaseName,Base));
    Graph.EmissiveColor.Connect(0,Vector(EmissionName,Emission));
    auto* Rough=NewObject<UMaterialExpressionScalarParameter>(Material);
    Rough->Material=Material;
    Rough->ParameterName=RoughnessName;
    Rough->DefaultValue=Roughness;
    Material->GetExpressionCollection().AddExpression(Rough);
    Graph.Roughness.Connect(0,Rough);
    Graph.Metallic.UseConstant=true;
    Graph.Metallic.Constant=0.f;
    Material->PostEditChange();
    if (FApp::CanEverRender())
        if (auto* Resource=Material->GetMaterialResource(SP_PCD3D_SM6))
        {
            Resource->FinishCompilation();
            if (!Resource->GetCompileErrors().IsEmpty())
            {
                UE_LOG(LogTemp,Error,TEXT("SP2 E7 TODAY material failed shader compilation: %s."),
                    *FString::Join(Resource->GetCompileErrors(),TEXT(" | ")));
                return false;
            }
        }
    if (bNew) FAssetRegistryModule::AssetCreated(Material);
    Package->MarkPackageDirty();
    FSavePackageArgs Args;
    Args.TopLevelFlags=RF_Public|RF_Standalone;
    const FString Filename=FPackageName::LongPackageNameToFilename(PackageName,FPackageName::GetAssetPackageExtension());
    return UPackage::SavePackage(Package,Material,*Filename,Args);
}
#endif
}
