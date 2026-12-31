#include "FrontRoomsTitleDoorMaterials.h"

#if WITH_EDITOR
#include "FrontRoomsGlassMaterial.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Misc/PackageName.h"
#include "UObject/SavePackage.h"

namespace FrontRoomsTitleDoorMaterials
{
    namespace
    {
        using FObject = TSharedPtr<FJsonObject>;

        FObject Entry(const FObject& Object, const TCHAR* Array, const TCHAR* Key)
        {
            const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
            if (!Object || !Object->TryGetArrayField(Array, Values) || !Values) return {};
            for (const auto& Value : *Values)
            {
                const auto Row = Value->AsObject();
                FString Name;
                if (Row && Row->TryGetStringField(TEXT("name"), Name) && Name == Key) return Row;
            }
            return {};
        }

        float Number(const FObject& Object, const TCHAR* Key, float Default)
        {
            double Out = 0.;
            return Object && Object->TryGetNumberField(Key, Out) ? static_cast<float>(Out) : Default;
        }

        float Scalar(const FObject& Data, const TCHAR* Key, float Default)
        {
            const FObject* Source = nullptr;
            if (Data && Data->TryGetObjectField(TEXT("scalarParameters"), Source))
                return Number(*Source, Key, Default);
            return Number(Entry(Data, TEXT("scalars"), Key), TEXT("value"), Default);
        }

        FLinearColor Color(const FObject& Data, const TCHAR* Key, FLinearColor Default)
        {
            const FObject* Source = nullptr;
            const TArray<TSharedPtr<FJsonValue>>* Components = nullptr;
            if (Data && Data->TryGetObjectField(TEXT("colorParameters"), Source)
                && (*Source)->TryGetArrayField(Key, Components) && Components->Num() >= 3)
                return FLinearColor((*Components)[0]->AsNumber(), (*Components)[1]->AsNumber(), (*Components)[2]->AsNumber(),
                    Components->Num() > 3 ? (*Components)[3]->AsNumber() : 1.);
            const auto Row = Entry(Data, TEXT("vectors"), Key);
            const FObject* Value = nullptr;
            if (!Row || !Row->TryGetObjectField(TEXT("value"), Value)) return Default;
            return FLinearColor(Number(*Value, TEXT("x"), Default.R), Number(*Value, TEXT("y"), Default.G),
                Number(*Value, TEXT("z"), Default.B), Number(*Value, TEXT("w"), Default.A));
        }

        template<class T>
        T* Node(UMaterial& Mat, int32 X, int32 Y)
        {
            auto* Expression = NewObject<T>(&Mat);
            Expression->Material = &Mat;
            Expression->MaterialExpressionEditorX = X;
            Expression->MaterialExpressionEditorY = Y;
            Mat.GetExpressionCollection().AddExpression(Expression);
            return Expression;
        }

        UMaterialExpression& Constant(UMaterial& Mat, float Value, int32 Y)
        {
            auto* Expression = Node<UMaterialExpressionConstant>(Mat, -500, Y);
            Expression->R = Value;
            return *Expression;
        }

        UMaterialExpression& Constant(UMaterial& Mat, FLinearColor Value, int32 Y)
        {
            auto* Expression = Node<UMaterialExpressionConstant3Vector>(Mat, -500, Y);
            Expression->Constant = Value;
            return *Expression;
        }

        void BuildPane(UMaterial& Material, const FObject& Record, FrontRoomsGlassMaterial::FBuild Pane)
        {
            const float Cull = Scalar(Record, TEXT("_Cull"), 2.f);
            Pane.bInsideOut = Cull == 1.f;
            Pane.bBothFaces |= Cull == 0.f;
            Material.TranslucencyPass = MTP_BeforeDOF;
            FrontRoomsGlassMaterial::Build(Material,
                [&Record](const TCHAR* Property, float Default) { return Scalar(Record, Property, Default); },
                [&Record](const TCHAR* Property, FLinearColor Default) { return Color(Record, Property, Default); }, Pane);
        }
    }

    void BuildDoorLite(UMaterial& Material, const TSharedPtr<FJsonObject>& Profile)
    {
        // The kit's leaves are thin along local Y, with the lite round the middle of that thickness.
        FrontRoomsGlassMaterial::FBuild Pane;
        Pane.bWired = Scalar(Profile, TEXT("_Wire"), 0.f) > .5f;
        Pane.Dark = Scalar(Profile, TEXT("_LiteDark"), 0.f);
        Pane.MiddleAxis = 1;
        BuildPane(Material, Profile, Pane);
    }

    UMaterialInterface* Bake(const TSharedPtr<FJsonObject>& Record, bool bTwoSidedProbe, bool bStationEntrance)
    {
        const FObject* Identity = nullptr;
        FString Source;
        if (!Record || !Record->TryGetObjectField(TEXT("asset"), Identity) ||
            !(*Identity)->TryGetStringField(TEXT("name"), Source)) return nullptr;
        const bool bWired = Source == TEXT("Glass_Wired") || Source == TEXT("Glass_WiredDark");
        const bool bTempered = Source == TEXT("Glass_Tempered") || Source == TEXT("Glass_TemperedDark");
        const bool bSteel = Source == TEXT("Door / brushed steel");
        if ((!bWired && !bTempered && !bSteel) || (bTwoSidedProbe && bSteel)) return nullptr;

        const FString Prefix = bStationEntrance ? TEXT("M_StationEntrance") : TEXT("M_TitleDoor");
        const FString Name = Prefix + (bSteel ? TEXT("Hardware") : bWired ? TEXT("Wired") : TEXT("Tempered"));
        const FString PackageFolder = bStationEntrance ? TEXT("/Game/FrontRooms/UnityImported/StationEntrance/Materials/")
            : bTwoSidedProbe ? TEXT("/Game/FrontRooms/UnityImported/TitleDoorsProbe/Materials/TwoSided/")
            : TEXT("/Game/FrontRooms/UnityImported/TitleDoors/Materials/");
        const FString PackageName = PackageFolder + Name;
        const FString Path = PackageName + TEXT(".") + Name;
        auto* Material = LoadObject<UMaterial>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
        const bool bNew = !Material;
        auto* Package = bNew ? CreatePackage(*PackageName) : Material->GetOutermost();
        if (bNew) Material = NewObject<UMaterial>(Package, *Name, RF_Public | RF_Standalone);
        Material->PreEditChange(nullptr);
        Material->GetExpressionCollection().Empty();
        auto* Editor = Material->GetEditorOnlyData();
        Editor->BaseColor = FColorMaterialInput();
        Editor->Roughness = FScalarMaterialInput();
        Editor->Metallic = FScalarMaterialInput();
        Editor->Specular = FScalarMaterialInput();
        Editor->Normal = FVectorMaterialInput();
        Editor->Opacity = FScalarMaterialInput();
        Material->MaterialDomain = MD_Surface;
        Material->SetShadingModel(MSM_DefaultLit);
        if (bSteel)
        {
            Editor->BaseColor.Connect(0, &Constant(*Material,
                Color(Record, TEXT("_BaseColor"), FLinearColor(.64f, .63f, .60f)), 0));
            Editor->Roughness.Connect(0, &Constant(*Material, 1.f - Scalar(Record, TEXT("_Smoothness"), .55f), 160));
            Editor->Metallic.Connect(0, &Constant(*Material, Scalar(Record, TEXT("_Metallic"), 0.f), 330));
        }
        else
        {
            // Every exported title lite has its thickness midpoint at local X = 0; the leaf fades from dark to live by LiteDark.
            FrontRoomsGlassMaterial::FBuild Pane;
            Pane.bWired = bWired;
            Pane.Dark = 1.f;
            Pane.MiddleAxis = 0;
            Pane.bBothFaces = bTwoSidedProbe;
            BuildPane(*Material, Record, Pane);
        }

        Material->PostEditChange();
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        Package->MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
        return UPackage::SavePackage(Package, Material, *Filename, Args) ? Material : nullptr;
    }
}
#endif
