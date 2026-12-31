#include "FrontRoomsBreakDust.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionDeltaTime.h"
#include "Materials/MaterialExpressionPixelDepth.h"
#include "Materials/MaterialExpressionPreSkinnedNormal.h"
#include "Materials/MaterialExpressionPreSkinnedPosition.h"
#include "Materials/MaterialExpressionPreviousFrameSwitch.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionSceneDepth.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTime.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "MeshDescription.h"
#include "Misc/PackageName.h"
#include "PhysicsEngine/BodySetup.h"
#include "StaticMeshAttributes.h"
#include "UObject/SavePackage.h"

namespace
{
    using FDust = UFrontRoomsBreakDust;

    bool Save(UObject& Asset, const FString& Path, bool bNew)
    {
        if (bNew) FAssetRegistryModule::AssetCreated(&Asset);
        Asset.MarkPackageDirty();
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        const bool bSaved = UPackage::SavePackage(Asset.GetPackage(), &Asset,
            *FPackageName::LongPackageNameToFilename(Path, FPackageName::GetAssetPackageExtension()), Args);
        UE_LOG(LogTemp, Display, TEXT("Break dust asset %s: %s."), *Path, bSaved ? TEXT("saved") : TEXT("not saved"));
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

    // ---- materials

    struct FGraph
    {
        UMaterial& Material;
        int32 Row = 0;

        template<class T>
        T& Node(int32 Column = -900)
        {
            auto* Expression = NewObject<T>(&Material);
            Expression->Material = &Material;
            Expression->MaterialExpressionEditorX = Column;
            Expression->MaterialExpressionEditorY = Row += 90;
            Material.GetExpressionCollection().AddExpression(Expression);
            return *Expression;
        }

        UMaterialExpressionCustom& Code(int32 Column, const TCHAR* What, ECustomMaterialOutputType Type,
            std::initializer_list<TPair<const TCHAR*, ECustomMaterialOutputType>> More = {})
        {
            auto& Custom = Node<UMaterialExpressionCustom>(Column);
            Custom.Description = What;
            Custom.OutputType = Type;
            Custom.IncludeFilePaths.Add(TEXT("/Project/FrontRoomsBreakDust.ush"));
            Custom.Inputs.Reset();
            for (const auto& [Name, Kind] : More)
            {
                auto& Pin = Custom.AdditionalOutputs.AddDefaulted_GetRef();
                Pin.OutputName = Name;
                Pin.OutputType = Kind;
            }
            Custom.RebuildOutputs();
            return Custom;
        }

        void Feed(UMaterialExpressionCustom& Custom, const TCHAR* Name, UMaterialExpression& Source, int32 Output = 0)
        {
            auto& Pin = Custom.Inputs.AddDefaulted_GetRef();
            Pin.InputName = Name;
            Pin.Input.Connect(Output, &Source);
        }

        // Every custom value here is made once per vertex.
        UMaterialExpression& Carried(UMaterialExpressionCustom& Custom, int32 Output)
        {
            auto& Interpolator = Node<UMaterialExpressionVertexInterpolator>(-300);
            Interpolator.Input.Connect(Output, &Custom);
            return Interpolator;
        }

        UMaterialExpression& Turned(UMaterialExpression& Vector, int32 Output, bool bToWorld)
        {
            auto& Turn = Node<UMaterialExpressionTransform>(bToWorld ? -150 : -700);
            Turn.TransformSourceType = bToWorld ? TRANSFORMSOURCE_Local : TRANSFORMSOURCE_World;
            Turn.TransformType = bToWorld ? TRANSFORM_World : TRANSFORM_Local;
            Turn.Input.Connect(Output, &Vector);
            return Turn;
        }

        UMaterialExpression& Scalar(const TCHAR* Name, float Default)
        {
            auto& Parameter = Node<UMaterialExpressionScalarParameter>();
            Parameter.ParameterName = Name;
            Parameter.DefaultValue = Default;
            return Parameter;
        }

        UMaterialExpression& Map(const TCHAR* Name)
        {
            auto& Object = Node<UMaterialExpressionTextureObject>(-300);
            Object.Texture = LoadObject<UTexture2D>(nullptr,
                *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/%s.%s"), Name, Name));
            if (Object.Texture) Object.AutoSetSampleType();
            return Object;
        }

        // What every layer's vertices read: the table of bodies, which of them this one is, and how far back the frame lies
        // that motion vectors are measured from.
        void Bodies(UMaterialExpressionCustom& Place)
        {
            auto& Table = Node<UMaterialExpressionTextureObjectParameter>();
            Table.ParameterName = TEXT("BreakBodies");
            Table.Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
            Table.SamplerType = SAMPLERTYPE_LinearColor;
            if (Table.Texture && Table.Texture->SRGB) Table.SamplerType = SAMPLERTYPE_Color;
            Feed(Place, TEXT("Table"), Table);
            auto& Slot = Node<UMaterialExpressionTextureCoordinate>();
            Slot.CoordinateIndex = 1;
            Feed(Place, TEXT("Slot"), Slot);
            Feed(Place, TEXT("Here"), Node<UMaterialExpressionPreSkinnedPosition>());
            auto& Now = Node<UMaterialExpressionConstant>(-1100);
            auto& Back = Node<UMaterialExpressionPreviousFrameSwitch>();
            Back.CurrentFrame.Connect(0, &Now);
            Back.PreviousFrame.Connect(0, &Node<UMaterialExpressionDeltaTime>(-1100));
            Feed(Place, TEXT("Back"), Back);
        }

        // The eye in the doorway's own frame, for bodies that turn to it.
        void Eye(UMaterialExpressionCustom& Place)
        {
            auto& Local = Node<UMaterialExpressionTransformPosition>();
            Local.TransformSourceType = TRANSFORMPOSSOURCE_World;
            Local.TransformType = TRANSFORMPOSSOURCE_Local;
            Local.Input.Connect(0, &Node<UMaterialExpressionCameraPositionWS>(-1100));
            Feed(Place, TEXT("Eye"), Local);
            Feed(Place, TEXT("Corner"), Node<UMaterialExpressionTextureCoordinate>());
        }

        void Moves(UMaterialExpressionCustom& Place)
        {
            Material.GetEditorOnlyData()->WorldPositionOffset.Connect(0, &Turned(Place, 0, true));
        }
    };

    void Grains(FGraph& Graph)
    {
        auto& Material = Graph.Material;
        Material.BlendMode = BLEND_Masked;
        Material.TwoSided = true;
        Material.bTangentSpaceNormal = false;
        auto& Place = Graph.Code(-500, TEXT("One grain, turned to the eye"), CMOT_Float3,
            {{TEXT("GrainColour"), CMOT_Float3}, {TEXT("GrainNormal"), CMOT_Float3}, {TEXT("GrainLook"), CMOT_Float4},
             {TEXT("GrainShape"), CMOT_Float1}});
        Graph.Bodies(Place);
        Graph.Eye(Place);
        auto& Ahead = Graph.Code(-900, TEXT("Where the camera looks"), CMOT_Float3);
        Ahead.IncludeFilePaths.Reset();
        Ahead.Code = TEXT("return View.ViewForward;");
        Graph.Feed(Place, TEXT("Ahead"), Graph.Turned(Ahead, 0, false));
        Graph.Feed(Place, TEXT("Far"), Graph.Scalar(TEXT("BreakFar"), 1.5f));
        Graph.Feed(Place, TEXT("Clock"), Graph.Node<UMaterialExpressionTime>());
        Place.Code = TEXT(R"HLSL(FRBreakBody Body = FRBreakLoad(Table, Slot.y * FR_BREAK_ROW + Slot.x);
FRBreakGrain Grain = FRBreakGrainAt(Body.A.xyz - Body.B.xyz * Back - Eye, Body.B.xyz, Body.A.w, Body.B.w, Corner, Ahead,
    View.ViewSizeAndInvSize.y * 0.5 * View.ViewToClip[1][1], Far, Clock);
GrainColour = Body.C.rgb;
GrainNormal = Grain.Normal;
GrainLook = float4(Grain.At, Grain.Aspect, Body.A.w > 0.0 ? Grain.Keep : -1.0);
GrainShape = Grain.Shape;
return (GrainLook.w > 0.0 ? Grain.Position + Eye : 0.0) - Here;)HLSL");
        Graph.Moves(Place);

        auto& Cut = Graph.Code(0, TEXT("The grain's outline"), CMOT_Float1);
        Graph.Feed(Cut, TEXT("Look"), Graph.Carried(Place, 3));
        Graph.Feed(Cut, TEXT("Shape"), Graph.Carried(Place, 4));
        Graph.Feed(Cut, TEXT("Atlas"), Graph.Map(TEXT("Door_Grain_D")));
        Cut.Code = TEXT("return Look.w > 0.0 ? Texture2DSample(Atlas, AtlasSampler, FRBreakGrainUV(Look.xy, Look.z, floor(Shape + 0.5))).r : 0.0;");
        auto& Matte = Graph.Node<UMaterialExpressionConstant>(0);
        Matte.R = .9f;
        auto* Data = Material.GetEditorOnlyData();
        Data->BaseColor.Connect(0, &Graph.Carried(Place, 1));
        Data->Normal.Connect(0, &Graph.Turned(Graph.Carried(Place, 2), 0, true));
        Data->OpacityMask.Connect(0, &Cut);
        Data->Roughness.Connect(0, &Matte);
    }

    void Pieces(FGraph& Graph)
    {
        auto& Material = Graph.Material;
        Material.bTangentSpaceNormal = false;
        auto& Place = Graph.Code(-500, TEXT("One tumbling piece"), CMOT_Float3,
            {{TEXT("PieceColour"), CMOT_Float4}, {TEXT("PieceNormal"), CMOT_Float3}});
        Graph.Bodies(Place);
        Graph.Feed(Place, TEXT("Outward"), Graph.Node<UMaterialExpressionPreSkinnedNormal>());
        Place.Code = TEXT(R"HLSL(FRBreakBody Body = FRBreakLoad(Table, Slot.y * FR_BREAK_ROW + Slot.x);
float3 Size = float3(Body.A.w, Body.B.w, Body.C.w);
float4 Turn = float4(Body.B.xyz, sqrt(saturate(1.0 - dot(Body.B.xyz, Body.B.xyz))));
PieceColour = float4(Body.C.rgb, Body.D.w);
PieceNormal = FRBreakTurn(Turn, normalize(Outward / max(Size, 0.001)));
return Body.A.xyz - Body.D.xyz * Back + FRBreakTurn(Turn, Here * Size) - Here;)HLSL");
        Graph.Moves(Place);
        auto& Colour = Graph.Carried(Place, 1);
        auto* Data = Material.GetEditorOnlyData();
        Data->BaseColor.Connect(0, &Colour);
        Data->BaseColor.SetMask(1, 1, 1, 1, 0);
        Data->Roughness.Connect(0, &Colour);
        Data->Roughness.SetMask(1, 0, 0, 0, 1);
        Data->Metallic.Connect(0, &Graph.Scalar(TEXT("BreakMetal"), 0.f));
        Data->Normal.Connect(0, &Graph.Turned(Graph.Carried(Place, 2), 0, true));
    }

    void Haze(FGraph& Graph)
    {
        auto& Material = Graph.Material;
        Material.BlendMode = BLEND_Translucent;
        Material.TwoSided = true;
        Material.bTangentSpaceNormal = false;
        // Lit as a volume from the engine's light grid, so haze in the leaf's shadow stays dark in both light tiers.
        Material.TranslucencyLightingMode = TLM_VolumetricDirectional;
        auto& Place = Graph.Code(-500, TEXT("One wisp, turned to the eye"), CMOT_Float3,
            {{TEXT("WispColour"), CMOT_Float3}, {TEXT("WispUV"), CMOT_Float2}, {TEXT("WispState"), CMOT_Float3},
             {TEXT("WispAway"), CMOT_Float3}});
        Graph.Bodies(Place);
        Graph.Eye(Place);
        Place.Code = TEXT(R"HLSL(FRBreakBody Body = FRBreakLoad(Table, Slot.y * FR_BREAK_ROW + Slot.x);
float3 Centre = Body.A.xyz - Body.B.xyz * Back - Eye;
FRBreakWisp Wisp = FRBreakWispAt(Body, Centre, Body.B.xyz, Corner);
WispColour = Body.C.rgb;
WispUV = Wisp.UV;
WispState = float3(Body.C.w, Body.D.xy);
WispAway = normalize(Centre);
return (Body.A.w > 0.0 ? Wisp.Position + Eye : 0.0) - Here;)HLSL");
        Graph.Moves(Place);

        auto& Cover = Graph.Code(0, TEXT("How much the wisp hides"), CMOT_Float1);
        Graph.Feed(Cover, TEXT("UV"), Graph.Carried(Place, 2));
        Graph.Feed(Cover, TEXT("State"), Graph.Carried(Place, 3));
        Graph.Feed(Cover, TEXT("Atlas"), Graph.Map(TEXT("Door_DustWisp_D")));
        Graph.Feed(Cover, TEXT("Solid"), Graph.Node<UMaterialExpressionSceneDepth>(-300));
        Graph.Feed(Cover, TEXT("Own"), Graph.Node<UMaterialExpressionPixelDepth>(-300));
        Cover.Code = TEXT("return FRBreakWispCover(Texture2DSample(Atlas, AtlasSampler, UV).rg, State.x, State.y, State.z, Solid - Own, Own);");
        auto& Colour = Graph.Carried(Place, 1);
        auto& Glow = Graph.Code(0, TEXT("What the engine leaves out of the light on dust"), CMOT_Float3);
        Graph.Feed(Glow, TEXT("Colour"), Colour);
        Graph.Feed(Glow, TEXT("Share"), Graph.Scalar(TEXT("BreakAmbient"), 0.f));
        auto& Bounce = Graph.Node<UMaterialExpressionVectorParameter>();
        Bounce.ParameterName = TEXT("BreakBounce");
        Bounce.DefaultValue = FLinearColor(.0614f, .0519f, .0265f);
        Graph.Feed(Glow, TEXT("Bounce"), Bounce);
        for (const TCHAR* Name : {TEXT("BreakLamps"), TEXT("BreakLampsPull")})
        {
            auto& Lamps = Graph.Node<UMaterialExpressionVectorParameter>();
            Lamps.ParameterName = Name;
            Lamps.DefaultValue = FLinearColor::Transparent;
            Graph.Feed(Glow, Name + 5, Lamps);
        }
        auto& Away = Graph.Turned(Graph.Carried(Place, 4), 0, true);
        Graph.Feed(Glow, TEXT("Away"), Away);
        Glow.Code = TEXT("float3 Beyond = normalize(Away);\nreturn Colour * (Bounce.rgb * Share + FRBreakHazeLight(Parameters.WorldPosition_CamRelative, Beyond)")
            TEXT(" + FRBreakLampLight(Lamps.rgb, LampsPull.rgb, Beyond));");
        auto* Data = Material.GetEditorOnlyData();
        Data->BaseColor.Connect(0, &Colour);
        Data->Opacity.Connect(0, &Cover);
        Data->EmissiveColor.Connect(0, &Glow);
        // Dust scatters forward: facing away from the eye, it takes most from a lamp behind it.
        Data->Normal.Connect(0, &Away);
    }

    void FloorDust(FGraph& Graph)
    {
        auto& Material = Graph.Material;
        Material.MaterialDomain = MD_DeferredDecal;
        Material.BlendMode = BLEND_Translucent;
        auto& Cover = Graph.Code(-200, TEXT("Dust that stayed on the floor"), CMOT_Float1);
        Graph.Feed(Cover, TEXT("UV"), Graph.Node<UMaterialExpressionTextureCoordinate>());
        auto& Density = Graph.Node<UMaterialExpressionTextureObjectParameter>();
        Density.ParameterName = TEXT("BreakFloor");
        Density.Texture = LoadObject<UTexture2D>(nullptr, TEXT("/Engine/EngineResources/Black.Black"));
        Density.SamplerType = Density.Texture && Density.Texture->SRGB ? SAMPLERTYPE_Color : SAMPLERTYPE_LinearColor;
        Graph.Feed(Cover, TEXT("Density"), Density);
        Graph.Feed(Cover, TEXT("Hard"), Graph.Scalar(TEXT("BreakFloorHard"), 0.f));
        Cover.Code = TEXT(R"HLSL(float2 Cells;
Density.GetDimensions(Cells.x, Cells.y);
return FRBreakFloorCover(Texture2DSample(Density, DensitySampler, UV).r, 0.25, Hard, UV * Cells * 1.6);)HLSL");
        auto& Colour = Graph.Node<UMaterialExpressionVectorParameter>();
        Colour.ParameterName = TEXT("BreakFloorColour");
        Colour.DefaultValue = FLinearColor(.45f, .36f, .25f);
        auto& Matte = Graph.Node<UMaterialExpressionConstant>(0);
        Matte.R = .95f;
        auto* Data = Material.GetEditorOnlyData();
        Data->BaseColor.Connect(0, &Colour);
        Data->Roughness.Connect(0, &Matte);
        Data->Opacity.Connect(0, &Cover);
    }

    UMaterial* Surface(const TCHAR* Name, void (*Draw)(FGraph&))
    {
        const FString Path = FString(FDust::Folder) + Name;
        bool bNew = false;
        auto& Material = Asset<UMaterial>(Path, bNew);
        Material.PreEditChange(nullptr);
        Material.GetExpressionCollection().Empty();
        FGraph Graph{Material};
        Draw(Graph);
        Material.PostEditChange();
        return Save(Material, Path, bNew) ? &Material : nullptr;
    }

    // ---- meshes

    struct FShape
    {
        TArray<FVector3f> Points, Normals;
        TArray<FVector2f> Corners;
        TArray<int32> Triangles;                       // clockwise from outside, as the original has them
    };

    // Smooth normals: a crumb of a few millimetres reads as a lit pebble.
    void Round(FShape& Shape)
    {
        Shape.Normals.Init(FVector3f::ZeroVector, Shape.Points.Num());
        for (int32 First = 0; First < Shape.Triangles.Num(); First += 3)
        {
            const int32* Corner = &Shape.Triangles[First];
            const FVector3f Face = FVector3f::CrossProduct(Shape.Points[Corner[1]] - Shape.Points[Corner[0]],
                Shape.Points[Corner[2]] - Shape.Points[Corner[0]]);
            for (int32 Index = 0; Index < 3; ++Index) Shape.Normals[Corner[Index]] += Face;
        }
        for (auto& Normal : Shape.Normals) Normal = Normal.GetSafeNormal(UE_SMALL_NUMBER, FVector3f::ZAxisVector);
    }

    // The rules' z, x, y, as for every length and turn that reaches the component.
    FVector3f Axes(float X, float Y, float Z)
    {
        return FVector3f(Z, X, Y);
    }

    FShape Quad()
    {
        FShape Shape;
        for (const FVector2f Corner : {FVector2f(-1.f, -1.f), FVector2f(1.f, -1.f), FVector2f(1.f, 1.f), FVector2f(-1.f, 1.f)})
        {
            Shape.Points.Emplace(Corner.X * .5f, Corner.Y * .5f, 0.f);
            Shape.Normals.Emplace(0.f, 0.f, 1.f);
            Shape.Corners.Add(Corner);
        }
        Shape.Triangles = {0, 1, 2, 0, 2, 3};
        return Shape;
    }

    // Eight broken crumbs: jittered octahedra and jittered capped prisms.
    FShape Crumb(int32 Which)
    {
        FShape Shape;
        FRandomStream Random(4210 + Which);
        const auto Jitter = [&] { return .55f + .6f * Random.FRand(); };
        if (Which % 2 == 0)
        {
            for (int32 Axis = 0; Axis < 3; ++Axis)
                for (const float Side : {1.f, -1.f})
                {
                    const float Reach = Side * Jitter();
                    Shape.Points.Add(Axes(Axis == 0 ? Reach : 0.f, Axis == 1 ? Reach : 0.f, Axis == 2 ? Reach : 0.f));
                }
            Shape.Triangles = {0, 2, 4, 2, 1, 4, 1, 3, 4, 3, 0, 4, 2, 0, 5, 1, 2, 5, 3, 1, 5, 0, 3, 5};
        }
        else
        {
            for (const bool bTop : {false, true})
                for (int32 Index = 0; Index < 4; ++Index)
                {
                    const float Angle = Index * UE_HALF_PI + (bTop ? .4f : 0.f) + Random.FRand() * .5f;
                    const float Reach = Jitter() * (bTop ? .8f : 1.f), Height = (bTop ? .5f : -.5f) * Jitter();
                    Shape.Points.Add(Axes(FMath::Cos(Angle) * Reach, Height, FMath::Sin(Angle) * Reach));
                }
            Shape.Triangles = {0, 1, 2, 0, 2, 3, 4, 6, 5, 4, 7, 6, 0, 4, 5, 0, 5, 1, 1, 5, 6, 1, 6, 2, 2, 6, 7, 2, 7, 3, 3, 7, 4, 3, 4, 0};
        }
        Round(Shape);
        return Shape;
    }

    // A flat strip that runs out to a point.
    FShape Sliver()
    {
        FShape Shape;
        Shape.Points = {Axes(-.5f, -.5f, -.5f), Axes(.5f, -.5f, -.5f), Axes(.5f, .5f, -.5f), Axes(-.5f, .5f, -.5f),
            Axes(-.08f, 0.f, .5f), Axes(.08f, 0.f, .5f)};
        Shape.Triangles = {0, 2, 1, 0, 3, 2, 3, 4, 5, 3, 5, 2, 0, 1, 5, 0, 5, 4, 1, 2, 5, 0, 4, 3};
        Round(Shape);
        return Shape;
    }

    // Glass bits are little prisms: two faces of the pane and three to five broken sides, all flat and sharp.
    FShape GlassBit(int32 Which)
    {
        FShape Shape;
        FRandomStream Random(1990 + Which);
        const int32 Sides = 3 + Which % 3;
        const bool bFlake = Which < 4;
        const float Half = bFlake ? .11f : .25f;
        TArray<FVector2f> Ring;
        for (int32 Index = 0; Index < Sides; ++Index)
        {
            const float Angle = (Index + .35f * (Random.FRand() - .5f)) / Sides * UE_TWO_PI;
            const float Reach = .5f * (.7f + .3f * Random.FRand());
            Ring.Emplace(FMath::Cos(Angle) * Reach * (bFlake ? 1.6f : 1.f), FMath::Sin(Angle) * Reach);
        }
        const auto Face = [&Shape](TConstArrayView<FVector3f> Loop)
        {
            const int32 First = Shape.Points.Num();
            FVector3f Middle = FVector3f::ZeroVector;
            for (const auto& Point : Loop) Middle += Point / Loop.Num();
            FVector3f Normal = FVector3f::CrossProduct(Loop[1] - Loop[0], Loop[2] - Loop[0]).GetSafeNormal();
            const bool bInward = FVector3f::DotProduct(Normal, Middle) < 0.f;
            if (bInward) Normal *= -1.f;
            for (const auto& Point : Loop) { Shape.Points.Add(Point); Shape.Normals.Add(Normal); }
            for (int32 Index = 2; Index < Loop.Num(); ++Index)
                Shape.Triangles.Append({First, First + (bInward ? Index : Index - 1), First + (bInward ? Index - 1 : Index)});
        };
        for (const float Side : {-Half, Half})
        {
            TArray<FVector3f> Loop;
            for (const auto& Point : Ring) Loop.Add(Axes(Point.X, Point.Y, Side));
            Face(Loop);
        }
        for (int32 Index = 0; Index < Sides; ++Index)
        {
            const FVector2f A = Ring[Index], B = Ring[(Index + 1) % Sides];
            Face({Axes(A.X, A.Y, -Half), Axes(B.X, B.Y, -Half), Axes(B.X, B.Y, Half), Axes(A.X, A.Y, Half)});
        }
        return Shape;
    }

    void Add(FMeshDescription& Mesh, FPolygonGroupID Group, const FShape& Shape, int32 Slot)
    {
        FStaticMeshAttributes Attributes(Mesh);
        auto Coordinates = Attributes.GetVertexInstanceUVs();
        TArray<FVertexInstanceID, TInlineAllocator<32>> Corners;
        for (int32 Index = 0; Index < Shape.Points.Num(); ++Index)
        {
            const FVertexID Vertex = Mesh.CreateVertex();
            const FVertexInstanceID Instance = Corners.Add_GetRef(Mesh.CreateVertexInstance(Vertex));
            const FVector3f Normal = Shape.Normals[Index];
            Attributes.GetVertexPositions()[Vertex] = Shape.Points[Index];
            Attributes.GetVertexInstanceNormals()[Instance] = Normal;
            Attributes.GetVertexInstanceTangents()[Instance] = FVector3f::CrossProduct(
                FMath::Abs(Normal.Z) > .9f ? FVector3f::YAxisVector : FVector3f::ZAxisVector, Normal).GetSafeNormal();
            Attributes.GetVertexInstanceBinormalSigns()[Instance] = 1.f;
            Attributes.GetVertexInstanceColors()[Instance] = FVector4f(1.f, 1.f, 1.f, 1.f);
            Coordinates.Set(Instance, 0, Shape.Corners.IsEmpty() ? FVector2f::ZeroVector : Shape.Corners[Index]);
            // Column and row, so that half precision holds every number exactly.
            Coordinates.Set(Instance, 1, FVector2f(Slot % FDust::RowBodies, Slot / FDust::RowBodies));
        }
        for (int32 First = 0; First < Shape.Triangles.Num(); First += 3)
            Mesh.CreateTriangle(Group, {Corners[Shape.Triangles[First]], Corners[Shape.Triangles[First + 2]],
                Corners[Shape.Triangles[First + 1]]});
    }

    bool Bodies(FDust::ELayer Layer, TConstArrayView<FShape> Shapes, UMaterial& Material)
    {
        // Each further level of detail is the first quarter of the bodies, for when no more are in use.
        const int32 Levels = FDust::Capacity(Layer) > FDust::RowBodies ? 3 : 1;
        const FName Slot(TEXT("Break"));
        TArray<FMeshDescription> Descriptions;
        TArray<const FMeshDescription*> Sources;
        Descriptions.SetNum(Levels);
        for (int32 Level = 0; Level < Levels; ++Level)
        {
            auto& Mesh = Descriptions[Level];
            FStaticMeshAttributes Attributes(Mesh);
            Attributes.Register();
            Attributes.GetVertexInstanceUVs().SetNumChannels(2);
            const FPolygonGroupID Group = Mesh.CreatePolygonGroup();
            Attributes.GetPolygonGroupMaterialSlotNames()[Group] = Slot;
            for (int32 Index = 0; Index < FDust::Capacity(Layer) >> (2 * Level); ++Index)
                Add(Mesh, Group, Shapes[Index % Shapes.Num()], Index);
            Sources.Add(&Mesh);
        }

        const FString Path = FString(FDust::Folder) + FDust::MeshName(Layer);
        bool bNew = false;
        auto& Mesh = Asset<UStaticMesh>(Path, bNew);
        Mesh.SetStaticMaterials({FStaticMaterial(&Material, Slot, Slot)});
        Mesh.SetNumSourceModels(Levels);
        Mesh.SetAutoComputeLODScreenSize(false);
        Mesh.bSupportRayTracing = false;
        // The bodies are moved by the material, up to three metres from the doorway's corner.
        Mesh.SetPositiveBoundsExtension(FVector(320.));
        Mesh.SetNegativeBoundsExtension(FVector(320.));
        for (int32 Level = 0; Level < Levels; ++Level)
        {
            auto& Source = Mesh.GetSourceModel(Level);
            Source.ScreenSize.Default = FMath::Pow(.5f, Level);
            Source.BuildSettings.bRecomputeNormals = false;
            Source.BuildSettings.bRecomputeTangents = false;
            Source.BuildSettings.bGenerateLightmapUVs = false;
            Source.BuildSettings.DistanceFieldResolutionScale = 0.f;
            Source.BuildSettings.MaxLumenMeshCards = 0;
        }
        UStaticMesh::FBuildMeshDescriptionsParams Build;
        Build.bCommitMeshDescription = true;
        if (!Mesh.BuildFromMeshDescriptions(Sources, Build) || !Mesh.GetRenderData()) return false;
        if (auto* Collision = Mesh.GetBodySetup()) Collision->bNeverNeedsCookedCollisionData = true;
        return Save(Mesh, Path, bNew);
    }
}

bool FrontRoomsBreakDustAssets::Generate()
{
    using ELayer = FDust::ELayer;
    UMaterial* Grain = Surface(TEXT("M_BreakGrain"), Grains);
    UMaterial* Piece = Surface(TEXT("M_BreakPiece"), Pieces);
    UMaterial* Wisp = Surface(TEXT("M_BreakHaze"), Haze);
    if (!Grain || !Piece || !Wisp || !Surface(TEXT("M_BreakFloorDust"), FloorDust)) return false;
    TArray<FShape> Crumbs, Glass;
    for (int32 Which = 0; Which < 8; ++Which)
    {
        Crumbs.Add(Crumb(Which));
        Glass.Add(GlassBit(Which));
    }
    return Bodies(ELayer::Grains, {Quad()}, *Grain) && Bodies(ELayer::Crumbs, Crumbs, *Piece) &&
        Bodies(ELayer::Slivers, {Sliver()}, *Piece) && Bodies(ELayer::Glass, Glass, *Piece) &&
        Bodies(ELayer::Haze, {Quad()}, *Wisp);
}
#endif
