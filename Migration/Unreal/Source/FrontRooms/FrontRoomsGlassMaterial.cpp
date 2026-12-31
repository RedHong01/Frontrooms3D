#include "FrontRoomsGlassMaterial.h"

#if WITH_EDITOR
#include "Dom/JsonObject.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTitleDoorMaterials.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionObjectLocalBounds.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionPreSkinnedNormal.h"
#include "Materials/MaterialExpressionPreSkinnedPosition.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexColor.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsGlassMaterial
{
    namespace
    {
        constexpr TCHAR Shader[] = TEXT("/Project/FrontRoomsGlass.ush");

        // Unity keeps a colour property as the picked sRGB value and decodes it when the shader reads it.
        FString Decoded(FLinearColor Swatch)
        {
            const auto Linear = [](float Value)
            {
                return Value <= .04045f ? Value / 12.92f : FMath::Pow((Value + .055f) / 1.055f, 2.4f);
            };
            return FString::Printf(TEXT("float3(%.7g, %.7g, %.7g)"), Linear(Swatch.R), Linear(Swatch.G), Linear(Swatch.B));
        }

        struct FGraph
        {
            UMaterial& Material;
            int32 Row = 0;

            template<class T>
            T& Node(int32 Column = -700)
            {
                auto* Expression = NewObject<T>(&Material);
                Expression->Material = &Material;
                Expression->MaterialExpressionEditorX = Column;
                Expression->MaterialExpressionEditorY = Row += 90;
                Material.GetExpressionCollection().AddExpression(Expression);
                return *Expression;
            }

            void Feed(UMaterialExpressionCustom& Custom, const TCHAR* Name, UMaterialExpression& Source, int32 Output = 0)
            {
                auto& Pin = Custom.Inputs.AddDefaulted_GetRef();
                Pin.InputName = Name;
                Pin.Input.Connect(Output, &Source);
            }

            template<class T>
            UMaterialExpression& FromVertex()
            {
                auto& Source = Node<T>(-950);
                auto& Interpolator = Node<UMaterialExpressionVertexInterpolator>();
                Interpolator.Input.Connect(0, &Source);
                return Interpolator;
            }

            UMaterialExpression& LocalAxis(FLinearColor Axis)
            {
                auto& Constant = Node<UMaterialExpressionConstant3Vector>(-950);
                Constant.Constant = Axis;
                auto& World = Node<UMaterialExpressionTransform>();
                World.TransformSourceType = TRANSFORMSOURCE_Local;
                World.TransformType = TRANSFORM_World;
                World.Input.Connect(0, &Constant);
                return World;
            }
        };
    }

    const TCHAR* Version()
    {
        return TEXT("One premultiplied pane: decoded colours, Fresnel cover, grime maps, crack faces version 1\n");
    }

    void Build(UMaterial& Material, FScalarSource Scalar, FColorSource Color, const FBuild& Options)
    {
        Material.BlendMode = BLEND_AlphaComposite;
        Material.TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
        Material.SetShadingModel(MSM_DefaultLit);
        Material.bTangentSpaceNormal = false;
        // Where no traced reflection reaches the pane, it mirrors what the screen already shows.
        Material.bScreenSpaceReflections = true;
        Material.TwoSided = Options.MiddleAxis.IsSet() || Options.bBothFaces || Scalar(TEXT("_Cull"), 2.f) == 0.f;

        FGraph Graph{Material};
        auto& Pane = Graph.Node<UMaterialExpressionCustom>(-200);
        Pane.Description = TEXT("Pane of glass");
        Pane.OutputType = CMOT_Float3;
        Pane.IncludeFilePaths.Add(Shader);
        Pane.Inputs.Reset();
        const auto Result = [&Pane](const TCHAR* Name, ECustomMaterialOutputType Type)
        {
            auto& Pin = Pane.AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = Type;
            return Pane.AdditionalOutputs.Num();
        };
        const int32 Cover = Result(TEXT("PaneOpacity"), CMOT_Float1);
        const int32 Rough = Result(TEXT("PaneRoughness"), CMOT_Float1);
        const int32 Gloss = Result(TEXT("PaneSpecular"), CMOT_Float1);
        const int32 Metal = Result(TEXT("PaneMetallic"), CMOT_Float1);
        const int32 Normal = Result(TEXT("PaneNormal"), CMOT_Float3);
        Pane.RebuildOutputs();

        Graph.Feed(Pane, TEXT("LocalCm"), Graph.FromVertex<UMaterialExpressionPreSkinnedPosition>());
        Graph.Feed(Pane, TEXT("LocalNormal"), Graph.FromVertex<UMaterialExpressionPreSkinnedNormal>());
        Graph.Feed(Pane, TEXT("AxisX"), Graph.LocalAxis(FLinearColor(1.f, 0.f, 0.f)));
        Graph.Feed(Pane, TEXT("AxisY"), Graph.LocalAxis(FLinearColor(0.f, 1.f, 0.f)));
        Graph.Feed(Pane, TEXT("AxisZ"), Graph.LocalAxis(FLinearColor(0.f, 0.f, 1.f)));
        auto& Bounds = Graph.Node<UMaterialExpressionObjectLocalBounds>();
        Graph.Feed(Pane, TEXT("BoundsMin"), Bounds, 2);
        Graph.Feed(Pane, TEXT("BoundsMax"), Bounds, 3);
        Graph.Feed(Pane, TEXT("ObjectCm"), Graph.Node<UMaterialExpressionObjectPositionWS>());
        Graph.Feed(Pane, TEXT("PixelCm"), Graph.Node<UMaterialExpressionWorldPosition>());
        for (int32 Channel = 0; Channel < 4; ++Channel)
        {
            auto& Coordinate = Graph.Node<UMaterialExpressionTextureCoordinate>();
            Coordinate.CoordinateIndex = Channel;
            Graph.Feed(Pane, *FString::Printf(TEXT("Frame%d"), Channel), Coordinate);
        }
        Graph.Feed(Pane, TEXT("Shard"), Graph.Node<UMaterialExpressionVertexColor>());

        FString Code = TEXT("FRGlassLook Look = (FRGlassLook)0;\n");
        const auto Number = [&](const TCHAR* Field, const TCHAR* Property, float Default)
        {
            Code += FString::Printf(TEXT("Look.%s = %.7g;\n"), Field, Scalar(Property, Default));
        };
        const auto Swatch = [&](const TCHAR* Field, const TCHAR* Property, FLinearColor Default)
        {
            Code += FString::Printf(TEXT("Look.%s = %s;\n"), Field, *Decoded(Color(Property, Default)));
        };
        Swatch(TEXT("Base"), TEXT("_BaseColor"), FLinearColor(.1517f, .1718f, .1601f));
        Swatch(TEXT("DustColor"), TEXT("_DustColor"), FLinearColor(.68f, .665f, .618f));
        Swatch(TEXT("EdgeColor"), TEXT("_EdgeColor"), FLinearColor(.566f, .68f, .618f));
        Swatch(TEXT("WireColor"), TEXT("_WireColor"), FLinearColor(.247f, .247f, .242f));
        Number(TEXT("AlphaFace"), TEXT("_AlphaFace"), .11f);
        Number(TEXT("AlphaFresnel"), TEXT("_AlphaFresnel"), .89f);
        Number(TEXT("Smoothness"), TEXT("_Smoothness"), .96f);
        Number(TEXT("F0"), TEXT("_PaneF0"), .08f);
        Number(TEXT("RollStrength"), TEXT("_RollStrength"), 0.f);
        Number(TEXT("RollPeriod"), TEXT("_RollPeriod"), .37f);
        Number(TEXT("DustFilm"), TEXT("_DustFilm"), 0.f);
        Number(TEXT("DustAlpha"), TEXT("_DustAlpha"), .25f);
        Number(TEXT("Dust"), TEXT("_Dust"), 1.f);
        Number(TEXT("Smear"), TEXT("_Smear"), 1.f);
        Number(TEXT("Prints"), TEXT("_Prints"), 1.f);
        Number(TEXT("Scatter"), TEXT("_Scatter"), 1.f);
        Number(TEXT("SmudgeSmoothness"), TEXT("_SmudgeSmoothness"), .62f);
        Number(TEXT("SmudgeNormal"), TEXT("_SmudgeNormal"), .05f);
        Number(TEXT("AutoEdge"), TEXT("_AutoEdge"), 0.f);
        Number(TEXT("EdgeAlpha"), TEXT("_EdgeAlpha"), .92f);
        Number(TEXT("EdgeSmoothness"), TEXT("_EdgeSmoothness"), .6f);
        Code += FString::Printf(TEXT("Look.Wired = %d.0;\n"), Options.bWired ? 1 : 0);
        Code += TEXT("float3 Face = normalize(Parameters.TangentToWorld[2]);\n");
        if (Options.MiddleAxis.IsSet())
        {
            // The far face is dropped rather than made clear: a premultiplied pane would still add its reflection.
            const TCHAR* Side = *Options.MiddleAxis == 0 ? TEXT("x") : TEXT("y");
            const TCHAR* Axis = *Options.MiddleAxis == 0 ? TEXT("AxisX") : TEXT("AxisY");
            if (!Options.bBothFaces)
                Code += FString::Printf(TEXT("clip(%s * FRGlassToward(LocalNormal.%s, LocalCm.%s, %s, Face, Parameters.CameraVector));\n"),
                    Options.bInsideOut ? TEXT("-1.0") : TEXT("1.0"), Side, Side, Axis);
            Code += TEXT("Face *= dot(Face, Parameters.CameraVector) < 0.0 ? -1.0 : 1.0;\n");
        }
        Code += TEXT("FRGlassPane Pane = FRGlassFrame(LocalCm, LocalNormal, AxisX, AxisY, AxisZ, BoundsMin, BoundsMax, ObjectCm, ")
            TEXT("Frame0, Frame1, Frame2, Frame3, Shard, Face, Parameters.CameraVector, ")
            TEXT("GetTranslatedWorldPosition(Parameters) - ResolvedView.TranslatedWorldCameraOrigin, PixelCm.z);\n");
        if (Options.Grime && Options.Relief)
        {
            const auto Map = [&](const TCHAR* Name, UTexture2D& Texture)
            {
                auto& Object = Graph.Node<UMaterialExpressionTextureObject>();
                Object.Texture = &Texture;
                Object.AutoSetSampleType();
                Graph.Feed(Pane, Name, Object);
            };
            Map(TEXT("Grime"), *Options.Grime);
            Map(TEXT("Relief"), *Options.Relief);
            Code += TEXT("FRGlassDirt Dirt = FRGlassGrime(Pane, Look, Grime, GrimeSampler, Relief, ReliefSampler);\n");
        }
        else Code += TEXT("FRGlassDirt Dirt = FRGlassClean();\n");
        if (Options.bWired)
        {
            auto& Mesh = Graph.Node<UMaterialExpressionVectorParameter>();
            Mesh.ParameterName = TEXT("TitleGlassWire");
            Mesh.DefaultValue = FLinearColor(Scalar(TEXT("_WirePitch"), .0125f), Scalar(TEXT("_WireWidth"), .00046f),
                FMath::DegreesToRadians(Scalar(TEXT("_WireAngle"), 45.f)), Scalar(TEXT("_WireSoftPx"), 1.f));
            Graph.Feed(Pane, TEXT("Mesh"), Mesh, 5);
            Code += TEXT("float Wire = FRGlassWires(Pane, Mesh);\n");
        }
        else Code += TEXT("float Wire = 0.0;\n");
        if (Options.Dark.IsSet())
        {
            auto& Dark = Graph.Node<UMaterialExpressionScalarParameter>();
            Dark.ParameterName = TEXT("LiteDark");
            Dark.DefaultValue = *Options.Dark;
            Graph.Feed(Pane, TEXT("Dark"), Dark);
        }
        else Code += TEXT("float Dark = 0.0;\n");
        Code += TEXT("FRGlassSurface Surface = FRGlassShade(Pane, Look, Dirt, Dark, Wire);\n")
            TEXT("PaneOpacity = Surface.Opacity;\nPaneRoughness = Surface.Roughness;\nPaneSpecular = Surface.Specular;\n")
            TEXT("PaneMetallic = Surface.Metallic;\n");
        Code += TEXT("PaneNormal = Surface.Normal;\nreturn Surface.BaseColor;\n");
        Pane.Code = MoveTemp(Code);

        auto* Data = Material.GetEditorOnlyData();
        Data->BaseColor.Connect(0, &Pane);
        Data->Opacity.Connect(Cover, &Pane);
        Data->Roughness.Connect(Rough, &Pane);
        Data->Specular.Connect(Gloss, &Pane);
        Data->Metallic.Connect(Metal, &Pane);
        Data->Normal.Connect(Normal, &Pane);
    }

    bool Generate(const TArray<TSharedPtr<FJsonValue>>& Profiles)
    {
        bool bValid = FrontRoomsSurfaceBinding::GenerateGlass(Profiles);
        for (const bool bStation : {false, true})
        {
            const FString Path = FPaths::ProjectContentDir() / (bStation ? TEXT("FrontRooms/RuntimeData/station-entrance-art.json")
                : TEXT("FrontRooms/RuntimeData/title-doors.json"));
            FString Text;
            TSharedPtr<FJsonObject> Catalog;
            const TArray<TSharedPtr<FJsonValue>>* Records = nullptr;
            if (!FFileHelper::LoadFileToString(Text, *Path) ||
                !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Catalog) || !Catalog ||
                !Catalog->TryGetArrayField(TEXT("materials"), Records) || !Records)
            {
                UE_LOG(LogTemp, Error, TEXT("Door glass catalogue %s could not be read."), *Path);
                bValid = false;
                continue;
            }
            int32 Written = 0;
            for (const auto& Value : *Records)
            {
                const auto Record = Value ? Value->AsObject() : nullptr;
                const TSharedPtr<FJsonObject>* Asset = nullptr;
                FString Name;
                if (!Record || !Record->TryGetObjectField(TEXT("asset"), Asset) || !(*Asset)->TryGetStringField(TEXT("name"), Name) ||
                    !Name.StartsWith(TEXT("Glass_"))) continue;
                if (FrontRoomsTitleDoorMaterials::Bake(Record, false, bStation)) ++Written;
                else bValid = false;
            }
            UE_LOG(LogTemp, Display, TEXT("Door glass from %s: %d materials."), *FPaths::GetCleanFilename(Path), Written);
        }
        return bValid;
    }
}
#endif
