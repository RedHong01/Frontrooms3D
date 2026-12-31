#include "FrontRoomsPlayerBody.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsPlayerBodyMesh
{
    namespace
    {
#include "FrontRoomsPlayerBodyMesh.inl"

        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/PlayerBody/");

        bool Save(UObject& Asset, const FString& Path, bool bNew)
        {
            if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
            Asset.MarkPackageDirty();
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            const bool bSaved = UPackage::SavePackage(Asset.GetPackage(), &Asset,
                *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args);
            UE_LOG(LogTemp, Display, TEXT("Player body asset %s: %s."), *Path, bSaved ? TEXT("saved") : TEXT("not saved"));
            return bSaved;
        }

        template<class T>
        T& Asset(const FString& Path, bool& bNew)
        {
            const FString Name = FPackageName::GetShortName(Path);
            auto* Existing = LoadObject<T>(nullptr, *(Path + TEXT(".") + Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
            bNew = !Existing;
            return Existing ? *Existing : *NewObject<T>(CreatePackage(*Path), *Name, RF_Public | RF_Standalone);
        }

        // One material for the whole body: the cloth, shoe, skin and shirt colours and their gloss are in the vertices.
        UMaterial* Clothes()
        {
            const FString Path = FString(Folder) + TEXT("M_PlayerBody");
            bool bNew = false;
            auto& Material = Asset<UMaterial>(Path, bNew);
            Material.PreEditChange(nullptr);
            Material.GetExpressionCollection().Empty();
            auto* Painted = NewObject<UMaterialExpressionVertexColor>(&Material);
            auto* Finish = NewObject<UMaterialExpressionCustom>(&Material);
            for (UMaterialExpression* Node : TArray<UMaterialExpression*>{Painted, Finish})
            {
                Node->Material = &Material;
                Material.GetExpressionCollection().AddExpression(Node);
            }
            Finish->MaterialExpressionEditorX = -300;
            Painted->MaterialExpressionEditorX = -600;
            Finish->OutputType = CMOT_Float3;
            Finish->Inputs.Reset();
            const auto Input = [&](const TCHAR* Name, int32 Output)
            {
                auto& Pin = Finish->Inputs.AddDefaulted_GetRef();
                Pin.InputName = Name;
                Pin.Input.Connect(Output, Painted);
            };
            Input(TEXT("Swatch"), 0);
            Input(TEXT("Gloss"), 4);
            auto& Roughness = Finish->AdditionalOutputs.AddDefaulted_GetRef();
            Roughness.OutputName = TEXT("ClothRoughness");
            Roughness.OutputType = CMOT_Float1;
            Finish->RebuildOutputs();
            Finish->Code = TEXT("ClothRoughness = 1.0 - Gloss;\n")
                TEXT("return select(Swatch <= 0.04045, Swatch / 12.92, pow(max((Swatch + 0.055) / 1.055, 0.0), 2.4));");
            auto* Data = Material.GetEditorOnlyData();
            Data->BaseColor.Connect(0, Finish);
            Data->Roughness.Connect(1, Finish);
            Material.PostEditChange();
            return Save(Material, Path, bNew) ? &Material : nullptr;
        }

        void Part(FMeshDescription& Mesh, FPolygonGroupID Group, TConstArrayView<uint16> Indices, FColor Finish)
        {
            FStaticMeshAttributes Attributes(Mesh);
            TMap<uint16, FVertexInstanceID> Corners;
            const auto Corner = [&](uint16 Index)
            {
                if (const auto* Known = Corners.Find(Index)) return *Known;
                const auto Axes = [Index](const auto* Values) // the original's z, x, y
                {
                    return FVector3f(Values[Index * 3 + 2], Values[Index * 3], Values[Index * 3 + 1]);
                };
                const FVertexID Vertex = Mesh.CreateVertex();
                const FVertexInstanceID Instance = Mesh.CreateVertexInstance(Vertex);
                const FVector3f Normal = Axes(Normals).GetSafeNormal();
                Attributes.GetVertexPositions()[Vertex] = Axes(Points) * .1f;
                Attributes.GetVertexInstanceNormals()[Instance] = Normal;
                Attributes.GetVertexInstanceTangents()[Instance] = FVector3f::CrossProduct(
                    FMath::Abs(Normal.Z) > .9f ? FVector3f::YAxisVector : FVector3f::ZAxisVector, Normal).GetSafeNormal();
                Attributes.GetVertexInstanceBinormalSigns()[Instance] = 1.f;
                Attributes.GetVertexInstanceColors()[Instance] = FVector4f(FLinearColor(Finish));
                return Corners.Add(Index, Instance);
            };
            for (int32 First = 0; First < Indices.Num(); First += 3)
                Mesh.CreateTriangle(Group, {Corner(Indices[First]), Corner(Indices[First + 2]), Corner(Indices[First + 1])});
        }
    }

    bool Generate()
    {
        UMaterial* Material = Clothes();
        if (!Material) return false;

        FMeshDescription Body;
        FStaticMeshAttributes(Body).Register();
        const FPolygonGroupID Group = Body.CreatePolygonGroup();
        const FName Slot(TEXT("Clothes"));
        FStaticMeshAttributes(Body).GetPolygonGroupMaterialSlotNames()[Group] = Slot;
        // Dark and matte, so a lit head never stands out against the wallpaper. Alpha is the gloss.
        Part(Body, Group, Suit, FColor(0x2B, 0x2E, 0x36, 46));
        Part(Body, Group, ShoesHairTie, FColor(0x17, 0x15, 0x16, 64));
        Part(Body, Group, Skin, FColor(0x3A, 0x2F, 0x29, 77));
        Part(Body, Group, Shirt, FColor(0x4A, 0x4C, 0x50, 38));

        const FString Path = FString(Folder) + TEXT("SM_PlayerBody");
        bool bNew = false;
        auto& Mesh = Asset<UStaticMesh>(Path, bNew);
        Mesh.SetStaticMaterials({FStaticMaterial(Material, Slot, Slot)});
        Mesh.SetNumSourceModels(1);
        auto& Settings = Mesh.GetSourceModel(0).BuildSettings;
        Settings.bRecomputeNormals = false;
        Settings.bRecomputeTangents = false;
        Settings.bGenerateLightmapUVs = false;
        UStaticMesh::FBuildMeshDescriptionsParams Build;
        Build.bCommitMeshDescription = true;
        if (!Mesh.BuildFromMeshDescriptions({&Body}, Build) || !Mesh.GetRenderData()) return false;
        if (auto* Collision = Mesh.GetBodySetup()) Collision->bNeverNeedsCookedCollisionData = true;
        return Save(Mesh, Path, bNew);
    }
}
#endif
