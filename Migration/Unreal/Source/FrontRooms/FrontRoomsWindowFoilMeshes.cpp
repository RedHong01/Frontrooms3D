#include "FrontRoomsWindowFoilMeshes.h"
#include "FrontRoomsWindowFoilMeshCommandlet.h"

#include "Engine/StaticMesh.h"
#include "Misc/Parse.h"

#if WITH_EDITOR
#include "FrontRoomsWindowFoilMaterials.h"

#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Materials/MaterialInterface.h"
#include "MeshDescription.h"
#include "Misc/Base64.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/SecureHash.h"
#include "PhysicsEngine/BodySetup.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsWindowFoilMeshes
{
    namespace
    {
        const TCHAR* const MeshRoot = TEXT("/Game/FrontRooms/WindowFoil");
        struct FPart
        {
            const TCHAR* Source;
            const TCHAR* Name;
            int32 Slots;
        };

        constexpr FPart Parts[] = {
            {TEXT("block"),         TEXT("SM_WindowFoilBlock"),         5},
            {TEXT("contactSwitch"), TEXT("SM_WindowFoilContactSwitch"), 3},
            {TEXT("magnet"),        TEXT("SM_WindowFoilMagnet"),        3},
            {TEXT("terminal"),      TEXT("SM_WindowFoilTerminal"),      4},
            {TEXT("clip"),          TEXT("SM_WindowFoilClip"),          2}
        };

        FString ObjectPath(const FPart& Part)
        {
            return FString::Printf(TEXT("%s/%s.%s"), MeshRoot, Part.Name, Part.Name);
        }

#if WITH_EDITOR
        using FJson = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;
        const FName SourceFingerprint(TEXT("FrontRooms.WindowFoil.Fingerprint"));

        // JSON stores Unity's raw IEEE float and signed index streams as little-endian Base64.
        template <typename T>
        bool ReadStream(const FJsonObject& Parent, const TCHAR* Key, const TCHAR* Encoding,
            int32 Width, int32 Count, TArray<T>& Values)
        {
            const FJson* Field = nullptr;
            int32 StoredWidth = 0, StoredCount = 0;
            FString StoredEncoding, Base64;
            TArray<uint8> Bytes;
            if (!Parent.TryGetObjectField(Key, Field) || !Field || !Field->IsValid() ||
                !(*Field)->TryGetNumberField(TEXT("dimensions"), StoredWidth) || StoredWidth != Width ||
                !(*Field)->TryGetNumberField(TEXT("count"), StoredCount) || StoredCount != Count ||
                !(*Field)->TryGetStringField(TEXT("encoding"), StoredEncoding) || StoredEncoding != Encoding ||
                !(*Field)->TryGetStringField(TEXT("bytes"), Base64) || !FBase64::Decode(Base64, Bytes) ||
                Bytes.Num() != static_cast<int32>(sizeof(T)) * Count)
                return false;
            Values.SetNumUninitialized(Count);
            if (Count) FMemory::Memcpy(Values.GetData(), Bytes.GetData(), Bytes.Num());
            return true;
        }

        FVector3f Axes(FVector3f Source)
        {
            return {Source.Z, Source.X, Source.Y};
        }

        UMaterialInterface* Finish(FName Name)
        {
            using FrontRoomsWindowFoilMaterials::ELeadFinish;
            if (Name == TEXT("SlotInk")) return FrontRoomsWindowFoilMaterials::Load(ELeadFinish::SlotInk);
            if (Name == TEXT("TapeOnBlock")) return FrontRoomsWindowFoilMaterials::Load(ELeadFinish::TapeOnBlock);
            if (Name == TEXT("Copper")) return FrontRoomsWindowFoilMaterials::Load(ELeadFinish::Copper);
            if (Name == TEXT("Plastic"))
                return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_PlasticPutty.M_Prop_PlasticPutty"));
            if (Name == TEXT("Clamp"))
                return LoadObject<UMaterialInterface>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_ChromeSatin.M_Prop_ChromeSatin"));
            return nullptr;
        }

        bool ReadLod(const FJsonObject& Part, const FPart& Definition, FMeshDescription& Mesh, TArray<FName>& Slots)
        {
            int32 Count = 0;
            if (!Part.TryGetNumberField(TEXT("vertexCount"), Count) || Count < 3 || Count > 100000) return false;

            TArray<FVector3f> Position, Normal;
            TArray<FVector4f> Tangent;
            TArray<FVector2f> UV;
            const TCHAR* Float = TEXT("f32-le-base64");
            if (!ReadStream(Part, TEXT("position"), Float, 3, Count, Position) ||
                !ReadStream(Part, TEXT("normal"), Float, 3, Count, Normal) ||
                !ReadStream(Part, TEXT("tangent"), Float, 4, Count, Tangent) ||
                !ReadStream(Part, TEXT("uv0"), Float, 2, Count, UV))
                return false;

            const FValues* Sections = nullptr;
            if (!Part.TryGetArrayField(TEXT("sections"), Sections) || Sections->Num() != Definition.Slots) return false;

            FStaticMeshAttributes Attributes(Mesh);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(1);
            TArray<FVertexInstanceID> Corners;
            Corners.Reserve(Count);
            for (int32 Index = 0; Index < Count; ++Index)
            {
                const FVertexID Vertex = Mesh.CreateVertex();
                const FVertexInstanceID Corner = Mesh.CreateVertexInstance(Vertex);
                Attributes.GetVertexPositions()[Vertex] = 100.f * Axes(Position[Index]);
                Attributes.GetVertexInstanceNormals()[Corner] = Axes(Normal[Index]);
                Attributes.GetVertexInstanceTangents()[Corner] = Axes(FVector3f(Tangent[Index].X, Tangent[Index].Y, Tangent[Index].Z));
                Attributes.GetVertexInstanceBinormalSigns()[Corner] = -Tangent[Index].W;
                Attributes.GetVertexInstanceUVs().Set(Corner, 0, FVector2f(UV[Index].X, 1.f - UV[Index].Y));
                Corners.Add(Corner);
            }

            for (int32 SectionIndex = 0; SectionIndex < Sections->Num(); ++SectionIndex)
            {
                const FJson Section = (*Sections)[SectionIndex]->AsObject();
                FString SlotName, Topology;
                int32 IndexCount = 0, BaseVertex = 0;
                TArray<int32> Indices;
                if (!Section || !Section->TryGetStringField(TEXT("slot"), SlotName) ||
                    !Section->TryGetStringField(TEXT("topology"), Topology) || Topology != TEXT("Triangles") ||
                    !Section->TryGetNumberField(TEXT("indexCount"), IndexCount) ||
                    IndexCount < 0 || IndexCount > 300000 || IndexCount % 3 != 0 ||
                    !Section->TryGetNumberField(TEXT("baseVertex"), BaseVertex) || BaseVertex < 0 || BaseVertex >= Count ||
                    !ReadStream(*Section, TEXT("indices"), TEXT("i32-le-base64"), 1, IndexCount, Indices))
                    return false;
                const FName Slot(SlotName);
                if (Slots.Num() == SectionIndex) Slots.Add(Slot);
                if (!Slots.IsValidIndex(SectionIndex) || Slots[SectionIndex] != Slot) return false;
                if (Indices.IsEmpty()) continue;
                const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
                Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
                for (int32 Index = 0; Index < Indices.Num(); Index += 3)
                {
                    int32 A = Indices[Index], B = Indices[Index + 1], C = Indices[Index + 2];
                    if (A < 0 || A >= Count - BaseVertex || B < 0 || B >= Count - BaseVertex || C < 0 || C >= Count - BaseVertex)
                        return false;
                    A += BaseVertex;
                    B += BaseVertex;
                    C += BaseVertex;
                    const FVector3f AB = Axes(Position[B] - Position[A]);
                    const FVector3f AC = Axes(Position[C] - Position[A]);
                    // Unity's tiny screw slots and mould seams can have an absent vertex normal.
                    // Keep the authored normals elsewhere and reconstruct only the absent basis.
                    const FVector3f FaceNormal = FVector3f::CrossProduct(AB, AC).GetSafeNormal(1.e-25f);
                    for (int32 VertexIndex : {A, B, C})
                    {
                        const FVertexInstanceID Corner = Corners[VertexIndex];
                        FVector3f VertexNormal = Attributes.GetVertexInstanceNormals()[Corner];
                        FVector3f VertexTangent = Attributes.GetVertexInstanceTangents()[Corner];
                        if (VertexNormal.IsNearlyZero())
                        {
                            Attributes.GetVertexInstanceNormals()[Corner] = FaceNormal;
                            VertexNormal = FaceNormal;
                        }
                        if (VertexTangent.IsNearlyZero() || FMath::Abs(FVector3f::DotProduct(VertexTangent, VertexNormal)) > .99f)
                        {
                            const FVector3f Axis = FMath::Abs(VertexNormal.Z) > .9f
                                ? FVector3f::YAxisVector : FVector3f::ZAxisVector;
                            Attributes.GetVertexInstanceTangents()[Corner] =
                                FVector3f::CrossProduct(Axis, VertexNormal).GetSafeNormal();
                            Attributes.GetVertexInstanceBinormalSigns()[Corner] = 1.f;
                        }
                    }
                    // UE derives its face normal from (C-A) crossed with (B-A).
                    const FVertexInstanceID Triangle[]{Corners[A], Corners[C], Corners[B]};
                    Mesh.CreateTriangle(Group, Triangle);
                }
            }
            return Mesh.Triangles().Num() > 0;
        }

        bool BakePart(const FPart& Part, const FValues& Inputs, const FString& Fingerprint, float HeroHeight)
        {
            const FString Path = ObjectPath(Part);
            const int32 LodCount = Part.Slots == 2 ? 1 : 2;
            UStaticMesh* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (Mesh && Mesh->GetPackage()->GetMetaData().GetValue(Mesh, SourceFingerprint) == Fingerprint &&
                Mesh->GetNumSourceModels() == LodCount && Mesh->GetStaticMaterials().Num() == Part.Slots)
            {
                UE_LOG(LogTemp, Display, TEXT("Verified window foil mesh %s (%d LODs)."), Part.Name, LodCount);
                return true;
            }

            FMeshDescription Descriptions[2];
            TArray<const FMeshDescription*> DescriptionViews;
            TArray<FName> Slots;
            for (int32 Lod = 0; Lod < LodCount; ++Lod)
            {
                const TCHAR* ExpectedTier = Lod == 0 ? TEXT("desktop") : TEXT("phone");
                const TSharedPtr<FJsonValue>* Input = Inputs.FindByPredicate([&](const auto& Value)
                {
                    const FJson Entry = Value->AsObject();
                    FString Id, Tier;
                    return Entry && Entry->TryGetStringField(TEXT("id"), Id) && Id == Part.Source &&
                        Entry->TryGetStringField(TEXT("tier"), Tier) && Tier == ExpectedTier;
                });
                if (!Input || !ReadLod(*(*Input)->AsObject(), Part, Descriptions[Lod], Slots)) return false;
                DescriptionViews.Add(&Descriptions[Lod]);
            }

            TArray<FStaticMaterial> Materials;
            for (FName Slot : Slots)
            {
                UMaterialInterface* Material = Finish(Slot);
                if (!Material) return false;
                Materials.Emplace(Material, Slot, Slot);
            }

            const FString PackageName = FPackageName::ObjectPathToPackageName(Path);
            UPackage* Package = CreatePackage(*PackageName);
            const bool bNew = Mesh == nullptr;
            if (bNew) Mesh = NewObject<UStaticMesh>(Package, FName(Part.Name), RF_Public | RF_Standalone);
            if (!Mesh) return false;
            Mesh->SetStaticMaterials(MoveTemp(Materials));
            Mesh->SetNumSourceModels(LodCount);
            Mesh->SetAutoComputeLODScreenSize(false);
            for (int32 Lod = 0; Lod < LodCount; ++Lod)
            {
                FStaticMeshSourceModel& SourceModel = Mesh->GetSourceModel(Lod);
                SourceModel.BuildSettings.bRecomputeNormals = false;
                SourceModel.BuildSettings.bRecomputeTangents = false;
                SourceModel.BuildSettings.bRemoveDegenerates = false;
                SourceModel.BuildSettings.bGenerateLightmapUVs = false;
                SourceModel.ScreenSize.Default = Lod == 0 ? 1.f : HeroHeight;
            }

            UStaticMesh::FBuildMeshDescriptionsParams Build;
            Build.bBuildSimpleCollision = false;
            Build.bFastBuild = true;
            Build.bCommitMeshDescription = true;
            if (!Mesh->BuildFromMeshDescriptions(DescriptionViews, Build) || !Mesh->GetRenderData()) return false;
            if (UBodySetup* Body = Mesh->GetBodySetup()) Body->bNeverNeedsCookedCollisionData = true;
            for (int32 Lod = 0; Lod < LodCount; ++Lod)
            {
                auto& RenderLod = Mesh->GetRenderData()->LODResources[Lod];
                Mesh->GetRenderData()->ScreenSize[Lod].Default = Lod == 0 ? 1.f : HeroHeight;
                for (int32 Section = 0; Section < RenderLod.Sections.Num(); ++Section)
                {
                    auto& BufferSection = RenderLod.Sections[Section];
                    FMeshSectionInfo Info(BufferSection.MaterialIndex);
                    Info.bEnableCollision = false;
                    Info.bCastShadow = Lod == 0;
                    Mesh->GetSectionInfoMap().Set(Lod, Section, Info);
                    Mesh->GetOriginalSectionInfoMap().Set(Lod, Section, Info);
                    BufferSection.bEnableCollision = false;
                    BufferSection.bCastShadow = Info.bCastShadow;
                }
                UE_LOG(LogTemp, Display, TEXT("Baked window foil %s LOD %d from %d source triangles in %d sections."),
                    Part.Name, Lod, Descriptions[Lod].Triangles().Num(), RenderLod.Sections.Num());
            }

            Package->GetMetaData().SetValue(Mesh, SourceFingerprint, *Fingerprint);
            if (bNew) FAssetRegistryModule::AssetCreated(Mesh);
            Package->MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            return UPackage::SavePackage(Package, Mesh, *Filename, Args);
        }
#endif
    }

    UStaticMesh* Load(EPart Part)
    {
        return LoadObject<UStaticMesh>(nullptr, *ObjectPath(Parts[static_cast<uint8>(Part)]), nullptr, LOAD_NoWarn | LOAD_Quiet);
    }

#if WITH_EDITOR
    bool Bake(const FString& CaptureFile)
    {
        FString Text;
        FJson Root;
        const FValues* PartsData = nullptr;
        float HeroHeight = 0.f;
        FString Schema;
        int32 Version = 0;
        if (!FFileHelper::LoadFileToString(Text, *CaptureFile) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Root) || !Root ||
            !Root->TryGetStringField(TEXT("schema"), Schema) || Schema != TEXT("frontrooms.unity.window-foil-meshes") ||
            !Root->TryGetNumberField(TEXT("schemaVersion"), Version) || Version != 1 ||
            !Root->TryGetNumberField(TEXT("heroLodScreenHeight"), HeroHeight) || HeroHeight <= 0.f || HeroHeight > 1.f ||
            !Root->TryGetArrayField(TEXT("parts"), PartsData) || PartsData->Num() < 9)
        {
            UE_LOG(LogTemp, Error, TEXT("Cannot validate Unity window foil mesh capture %s."), *CaptureFile);
            return false;
        }
        const FString Fingerprint = TEXT("1:") + FMD5::HashAnsiString(*Text);
        for (const FPart& Part : Parts)
            if (!BakePart(Part, *PartsData, Fingerprint, HeroHeight))
            {
                UE_LOG(LogTemp, Error, TEXT("Cannot bake original window foil mesh %s."), Part.Name);
                return false;
            }
        return true;
    }
#endif
}

UFrontRoomsWindowFoilMeshCommandlet::UFrontRoomsWindowFoilMeshCommandlet()
{
    IsClient = false;
    IsEditor = true;
    IsServer = false;
    LogToConsole = true;
    ShowErrorCount = true;
}

int32 UFrontRoomsWindowFoilMeshCommandlet::Main(const FString& Params)
{
#if WITH_EDITOR
    FString Capture;
    if (FParse::Value(*Params, TEXT("Capture="), Capture) && FrontRoomsWindowFoilMeshes::Bake(Capture)) return 0;
#endif
    return 1;
}
