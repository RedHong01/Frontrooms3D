#include "FrontRoomsTitleDoorMaterials.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionFresnel.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionPreSkinnedNormal.h"
#include "Materials/MaterialExpressionPreSkinnedPosition.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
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

        void Connect(UMaterialExpressionCustom& Custom, const TCHAR* Name, UMaterialExpression& Expression, int32 Output = 0)
        {
            auto& Pin = Custom.Inputs.AddDefaulted_GetRef();
            Pin.InputName = Name;
            Pin.Input.Connect(Output, &Expression);
        }

        // Unity's FrontRoomsGlass WireStripeI/WireCoverage and lite DARK/alpha rules.
        constexpr TCHAR WireShader[] = TEXT(R"SHADER(
struct WireFilter {
    float Integral(float x, float pitch, float width) {
        float cell = floor(x / pitch);
        return cell * width + min(x - cell * pitch, width);
    }
    float Coverage(float x, float pitch, float width, float softness) {
#if PIXELSHADER
        float footprint = max(fwidth(x) * softness, 1e-7);
#else
        float footprint = 1e-4;
#endif
        return saturate((Integral(x + 0.5*footprint, pitch, width)
                       - Integral(x - 0.5*footprint, pitch, width)) / footprint);
    }
};
float2 pane = LocalCm.yz * 0.01;
float ca = cos(WireData.z), sa = sin(WireData.z);
float x1 = ca*pane.x + sa*pane.y, x2 = -sa*pane.x + ca*pane.y;
WireFilter filter;
float c1 = filter.Coverage(x1, WireData.x, WireData.y, max(WireData.w, 1.0));
float c2 = filter.Coverage(x2, WireData.x, WireData.y, max(WireData.w, 1.0));
return Wired * (1.0 - (1.0 - c1) * (1.0 - c2)) * (1.0 - Edge);
)SHADER");

        UMaterialExpression& ScalarParameter(UMaterial& Mat, const TCHAR* Name, float Start, int32 Y)
        {
            auto* Expression = Node<UMaterialExpressionScalarParameter>(Mat, -500, Y);
            Expression->ParameterName = Name;
            Expression->DefaultValue = Start;
            return *Expression;
        }

        UMaterialExpression& VectorParameter(UMaterial& Mat, const TCHAR* Name, FLinearColor Value, int32 Y)
        {
            auto* Expression = Node<UMaterialExpressionVectorParameter>(Mat, -500, Y);
            Expression->ParameterName = Name;
            Expression->DefaultValue = Value;
            return *Expression;
        }

        TArray<UMaterialExpression*> GlassInputs(UMaterial& Material, const FObject& Record, bool bWired, bool bAlongX)
        {
            auto* PanePosition = Node<UMaterialExpressionVertexInterpolator>(Material, -420, -180);
            PanePosition->Input.Connect(0, Node<UMaterialExpressionPreSkinnedPosition>(Material, -650, -180));
            auto* PaneNormal = Node<UMaterialExpressionVertexInterpolator>(Material, -420, -40);
            PaneNormal->Input.Connect(0, Node<UMaterialExpressionPreSkinnedNormal>(Material, -650, -40));

            auto* Edge = Node<UMaterialExpressionCustom>(Material, -150, -390);
            Edge->Description = TEXT("Title glass edge");
            Edge->OutputType = CMOT_Float1;
            Edge->Inputs.Reset();
            Edge->Code = bAlongX ? TEXT("return AutoEdge * step(abs(LocalNormal.y), 0.5);")
                : TEXT("return AutoEdge * step(abs(LocalNormal.x), 0.5);");
            Connect(*Edge, TEXT("LocalNormal"), *PaneNormal);
            Connect(*Edge, TEXT("AutoEdge"), Constant(Material, Scalar(Record, TEXT("_AutoEdge"), 1.f), -440));

            auto* Filter = Node<UMaterialExpressionCustom>(Material, -150, -30);
            Filter->Description = TEXT("Footprint-filtered door lite wires");
            Filter->OutputType = CMOT_Float1;
            Filter->Inputs.Reset();
            Filter->Code = bAlongX ? FString(WireShader).Replace(TEXT("LocalCm.yz"), TEXT("LocalCm.xz")) : FString(WireShader);
            Connect(*Filter, TEXT("LocalCm"), *PanePosition);
            Connect(*Filter, TEXT("Edge"), *Edge);
            Connect(*Filter, TEXT("Wired"), Constant(Material, bWired ? 1.f : 0.f, 90));
            Connect(*Filter, TEXT("WireData"), VectorParameter(Material, TEXT("TitleGlassWire"), FLinearColor(
                Scalar(Record, TEXT("_WirePitch"), .0125f), Scalar(Record, TEXT("_WireWidth"), .00046f),
                FMath::DegreesToRadians(Scalar(Record, TEXT("_WireAngle"), 45.f)), Scalar(Record, TEXT("_WireSoftPx"), 1.f)), 170), 5);
            return {Edge, Filter, PanePosition, PaneNormal};
        }

        UMaterialExpression& Blend(UMaterial& Material, UMaterialExpression& A, UMaterialExpression& B,
            UMaterialExpression& Weight, int32 X, int32 Y)
        {
            auto* NodeValue = Node<UMaterialExpressionLinearInterpolate>(Material, X, Y);
            NodeValue->A.Connect(0, &A);
            NodeValue->B.Connect(0, &B);
            NodeValue->Alpha.Connect(0, &Weight);
            return *NodeValue;
        }

        void BuildGlass(UMaterial& Material, const FObject& Record, bool bWired, bool bTwoSidedProbe, bool bReception = false)
        {
            Material.BlendMode = BLEND_Translucent;
            Material.TranslucencyPass = MTP_BeforeDOF;
            Material.TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
            Material.TwoSided = true;
            const auto Inputs = GlassInputs(Material, Record, bWired, bReception);
            auto& Edge = *Inputs[0];
            auto& Wire = *Inputs[1];
            auto& Dark = ScalarParameter(Material, TEXT("LiteDark"), bReception ? 0.f : 1.f, 310);
            auto& One = Constant(Material, 1.f, 380);

            auto* Fresnel = Node<UMaterialExpressionFresnel>(Material, -150, 425);
            Fresnel->Exponent = 5.f;
            Fresnel->BaseReflectFraction = 0.f;
            auto* GrazingAlpha = Node<UMaterialExpressionMultiply>(Material, 60, 440);
            GrazingAlpha->A.Connect(0, Fresnel);
            GrazingAlpha->ConstB = Scalar(Record, TEXT("_AlphaFresnel"), .60f);
            auto* FaceAlpha = Node<UMaterialExpressionAdd>(Material, 260, 440);
            FaceAlpha->A.Connect(0, GrazingAlpha);
            FaceAlpha->ConstB = Scalar(Record, TEXT("_AlphaFace"), .14f);
            auto& EdgeAlpha = Constant(Material, Scalar(Record, TEXT("_EdgeAlpha"), .92f), 500);
            auto& EdgeOpacity = Blend(Material, *FaceAlpha, EdgeAlpha, Edge, 470, 440);
            auto& WireOpacity = Blend(Material, EdgeOpacity, One, Wire, 690, 440);
            auto& Opacity = Blend(Material, WireOpacity, One, Dark, 900, 440);

            auto& Tint = Constant(Material, Color(Record, TEXT("_BaseColor"), FLinearColor::Gray), 620);
            auto& EdgeTint = Constant(Material, Color(Record, TEXT("_EdgeColor"), FLinearColor(.03f, .12f, .07f)), 740);
            auto& WireTint = Constant(Material, Color(Record, TEXT("_WireColor"), FLinearColor::Gray), 860);
            auto& DarkTint = Constant(Material, FLinearColor(.006f, .0065f, .006f), 980);
            auto* WireLift = Node<UMaterialExpressionMultiply>(Material, 60, 910);
            WireLift->A.Connect(0, &Wire);
            WireLift->ConstB = .010f;
            auto* DarkPane = Node<UMaterialExpressionAdd>(Material, 270, 910);
            DarkPane->A.Connect(0, &DarkTint);
            DarkPane->B.Connect(0, WireLift);
            auto& EdgeColor = Blend(Material, Tint, EdgeTint, Edge, 470, 680);
            auto& WireColor = Blend(Material, EdgeColor, WireTint, Wire, 690, 680);
            auto& BaseColor = Blend(Material, WireColor, *DarkPane, Dark, 900, 680);

            auto& FaceRough = Constant(Material, 1.f - Scalar(Record, TEXT("_Smoothness"), .95f), 1110);
            auto& EdgeRough = Constant(Material, 1.f - Scalar(Record, TEXT("_EdgeSmoothness"), .85f), 1230);
            auto& WireRough = Constant(Material, .60f, 1350);
            auto& EdgeRoughness = Blend(Material, FaceRough, EdgeRough, Edge, 560, 1100);
            auto& Roughness = Blend(Material, EdgeRoughness, WireRough, Wire, 830, 1100);

            auto* Editor = Material.GetEditorOnlyData();
            Editor->BaseColor.Connect(0, &BaseColor);
            // All exported lites have local X=0 as their thickness midpoint. Pick the camera-side
            // surface geometrically, then alpha zero keeps the far face from contributing.
            const float Cull = Scalar(Record, TEXT("_Cull"), 2.f);
            if (bTwoSidedProbe || Cull == 0.f) Editor->Opacity.Connect(0, &Opacity);
            else
            {
                auto* Camera = Node<UMaterialExpressionTransform>(Material, 420, 505);
                Camera->TransformSourceType = TRANSFORMSOURCE_World;
                Camera->TransformType = TRANSFORM_Local;
                Camera->Input.Connect(0, Node<UMaterialExpressionCameraVectorWS>(Material, 150, 505));
                auto* FaceMask = Node<UMaterialExpressionCustom>(Material, 720, 505);
                FaceMask->Description = TEXT("Title pane camera-side coverage");
                FaceMask->OutputType = CMOT_Float1;
                FaceMask->Code = TEXT(R"SHADER(
float broad = step(0.0, CullSign * LocalCm.x * LocalView.x);
float edge = step(0.0, CullSign * dot(LocalNormal, LocalView));
return lerp(edge, broad, step(0.5, abs(LocalNormal.x)));
)SHADER");
                if (bReception)
                    FaceMask->Code = TEXT("LocalCm = LocalCm.yxz; LocalNormal = LocalNormal.yxz; LocalView = LocalView.yxz;\n") + FaceMask->Code;
                Connect(*FaceMask, TEXT("LocalCm"), *Inputs[2]);
                Connect(*FaceMask, TEXT("LocalNormal"), *Inputs[3]);
                Connect(*FaceMask, TEXT("LocalView"), *Camera);
                Connect(*FaceMask, TEXT("CullSign"), Constant(Material, Cull == 1.f ? -1.f : 1.f, 530));
                auto* SingleFaceOpacity = Node<UMaterialExpressionMultiply>(Material, 1110, 480);
                SingleFaceOpacity->A.Connect(0, &Opacity);
                SingleFaceOpacity->B.Connect(0, FaceMask);
                Editor->Opacity.Connect(0, SingleFaceOpacity);
            }
            Editor->Roughness.Connect(0, &Roughness);
        }
    }

    void BuildReceptionWiredGlass(UMaterial& Material, const TSharedPtr<FJsonObject>& Profile)
    {
        BuildGlass(Material, Profile, true, false, true);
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
        else BuildGlass(*Material, Record, bWired, bTwoSidedProbe);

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
