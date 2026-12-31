#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsOfficeWallBase.h"
#include "FrontRoomsShellDetailTest.h"
#include "FrontRoomsOfficePortal.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Dom/JsonObject.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstance.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"

namespace
{
    using namespace FrontRoomsOfficeWallBase;
    using UE::Geometry::FDynamicMesh3;
    constexpr double PositionTolerance = .0015; // UE centimetres, including Unity's float roundoff at a chunk boundary.
    constexpr float NormalTolerance = .00004f;
    constexpr float UVTolerance = .000003f;

    GridCoord Coord(const FJsonObject& Object, const TCHAR* Key)
    {
        const auto& Value = *Object.GetObjectField(Key);
        return {Value.GetIntegerField(TEXT("x")), Value.GetIntegerField(TEXT("y"))};
    }

    FVector NativeVector(const FJsonObject& Object)
    {
        return {Object.GetNumberField(TEXT("z")), Object.GetNumberField(TEXT("x")), Object.GetNumberField(TEXT("y"))};
    }

    struct FSourceMesh
    {
        TArray<FVector> Positions;
        TArray<FVector3f> Normals;
        TArray<FVector2f> UVs;
        TArray<int32> Indices;

        explicit FSourceMesh(const FJsonObject& Object)
        {
            for (const auto& P : Object.GetArrayField(TEXT("vertices")))
                Positions.Add(NativeVector(*P->AsObject()) * 100.);
            for (const auto& N : Object.GetArrayField(TEXT("normals")))
                Normals.Emplace(NativeVector(*N->AsObject()));
            for (const auto& UV : Object.GetArrayField(TEXT("uv")))
                UVs.Emplace(UV->AsObject()->GetNumberField(TEXT("x")), 1. - UV->AsObject()->GetNumberField(TEXT("y")));
            for (const auto& Index : Object.GetArrayField(TEXT("triangles")))
                Indices.Add(static_cast<int32>(Index->AsNumber()));
        }

        bool MatchesVertex(const FDynamicMesh3& Mesh, int32 Native, int32 Source) const
        {
            const auto* Attributes = Mesh.Attributes();
            return Mesh.IsVertex(Native)
                && Mesh.GetVertex(Native).Equals(Positions[Source], PositionTolerance)
                && Attributes->PrimaryNormals()->GetElement(Native).Equals(Normals[Source], NormalTolerance)
                && Attributes->PrimaryUV()->GetElement(Native).Equals(UVs[Source], UVTolerance);
        }
    };

    struct FProbeTopology
    {
        struct FLink { GridCoord A, B; EdgeKind Kind; };

        GridCoord A, Office, SpecialCell;
        bool bNorth, bLine, bSingle, bSpecial;
        TArray<FLink, TInlineAllocator<2>> Links;

        explicit FProbeTopology(const FJsonObject& Fixture)
            : A(Coord(Fixture, TEXT("point"))), Office(Coord(Fixture, TEXT("office"))),
            SpecialCell(Coord(Fixture, TEXT("specialCell"))), bNorth(Fixture.GetBoolField(TEXT("north"))),
            bLine(Fixture.GetBoolField(TEXT("hasLine"))), bSingle(Fixture.GetBoolField(TEXT("hasSingleOffice"))),
            bSpecial(Fixture.GetBoolField(TEXT("special")))
        {
            for (const auto& Link : Fixture.GetArrayField(TEXT("edges")))
            {
                const auto& Object = *Link->AsObject();
                Links.Add({Coord(Object, TEXT("a")), Coord(Object, TEXT("b")), static_cast<EdgeKind>(Object.GetIntegerField(TEXT("kind")))});
            }
        }

        ZoneTheme Theme(GridCoord Cell) const
        {
            const bool bOffice = bLine ? (bNorth ? Cell.y <= A.y : Cell.x <= A.x) : (!bSingle || Cell == Office);
            return bOffice ? ZoneTheme::Office : ZoneTheme::Level0;
        }

        EdgeKind Edge(GridCoord From, GridCoord To) const
        {
            for (const auto& Link : Links)
                if ((Link.A == From && Link.B == To) || (Link.B == From && Link.A == To)) return Link.Kind;
            return EdgeKind::Open;
        }
    };

    void CompareGeometry(FAutomationTestBase& Test, const FString& Name, const FSourceMesh& Source,
        const FDynamicMesh3& Mesh)
    {
        if (!Test.TestEqual(*FString::Printf(TEXT("%s source vertices"), *Name), Mesh.VertexCount(), Source.Positions.Num()) ||
            !Test.TestEqual(*FString::Printf(TEXT("%s source triangles"), *Name), Mesh.TriangleCount(), Source.Indices.Num() / 3))
            return;
        for (int32 Index = 0; Index < Source.Positions.Num(); ++Index)
        {
            if (Source.MatchesVertex(Mesh, Index, Index)) continue;
            Test.AddError(FString::Printf(TEXT("%s vertex %d changed Unity authored profile/normal/UV: native %s, source %s."),
                *Name, Index, *Mesh.GetVertex(Index).ToString(), *Source.Positions[Index].ToString()));
            break;
        }
        for (int32 Index = 0; Index < Mesh.TriangleCount(); ++Index)
        {
            const auto T = Mesh.GetTriangle(Index);
            const int32 I = Index * 3;
            if (T.A == Source.Indices[I] && T.B == Source.Indices[I + 2] && T.C == Source.Indices[I + 1]) continue;
            Test.AddError(FString::Printf(TEXT("%s triangle %d changed Unity sweep/cap triangulation."), *Name, Index));
            break;
        }
        Test.AddInfo(FString::Printf(TEXT("%s: Unity %d vertices and %d triangles."), *Name, Mesh.VertexCount(), Mesh.TriangleCount()));
    }

    void CompareCase(FAutomationTestBase& Test, AActor& Owner, const FJsonObject& Fixture, bool bReduced)
    {
        const FString Name = Fixture.GetStringField(TEXT("name"));
        const FSourceMesh Source(*Fixture.GetObjectField(TEXT("mesh")));
        const FProbeTopology Input(Fixture);
        const auto Theme = [&](GridCoord Cell) { return Input.Theme(Cell); };
        const auto Excluded = [&](GridCoord Cell) { return Input.bSpecial && Cell == Input.SpecialCell; };
        const auto Edge = [&](GridCoord From, GridCoord To) { return Input.Edge(From, To); };
        const FTopology Topology{Edge, Theme, Excluded};
        FBuilder Build(Coord(Fixture, TEXT("origin")), bReduced);
        if (Fixture.GetBoolField(TEXT("corner")))
            Build.AddCorner(Input.A, Topology, Fixture.GetBoolField(TEXT("freePost")));
        else
            Build.AddEdge(Input.A, Input.bNorth, static_cast<EdgeKind>(Fixture.GetIntegerField(TEXT("kind"))),
                Fixture.GetNumberField(TEXT("centre")), Fixture.GetNumberField(TEXT("width")),
                Fixture.GetBoolField(TEXT("renovated")), Topology);

        UDynamicMeshComponent* Component = Build.CreateComponent(Owner, *Owner.GetRootComponent());
        if (Source.Positions.IsEmpty())
        {
            Test.TestNull(*FString::Printf(TEXT("%s suppresses all base geometry"), *Name), Component);
            return;
        }
        if (!Test.TestNotNull(*FString::Printf(TEXT("%s builds the actual Cove_Base mesh"), *Name), Component)) return;
        ON_SCOPE_EXIT { Owner.RemoveInstanceComponent(Component); Component->DestroyComponent(); };
        CompareGeometry(Test, Name, Source, *Component->GetMesh());
    }

    bool HasParent(UMaterialInterface* Material, FName Name)
    {
        while (Material)
        {
            if (Material->GetFName() == Name) return true;
            const auto* Instance = Cast<UMaterialInstance>(Material);
            Material = Instance ? Instance->Parent.Get() : nullptr;
        }
        return false;
    }

    void CaptureWallBase(FAutomationTestBase& Test, AActor& Runtime, UDynamicMeshComponent& Base,
        FVector WallCentre, FVector Facing, bool bWrite)
    {
        if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12) return;
        UMaterialInterface* Material = Base.GetMaterial(0);
        if (!Material || !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Material)) return;

        constexpr int32 Size = 320;
        auto* Capture = NewObject<USceneCaptureComponent2D>(&Runtime);
        Capture->CaptureSource = SCS_BaseColor;
        Capture->ProjectionType = ECameraProjectionMode::Perspective;
        Capture->FOVAngle = 43.f;
        Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Capture->ShowOnlyComponent(&Base);
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetScreenPercentage(false);
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        const FVector Target = WallCentre + FVector::UpVector * 6.;
        const FVector Along = FVector::CrossProduct(Facing, FVector::UpVector);
        const FVector Eye = Target + Facing * 82. + Along * 31. + FVector::UpVector * 27.;
        Capture->SetWorldLocationAndRotation(Eye, (Target - Eye).Rotation());
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
        Capture->TextureTarget->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
        Capture->TextureTarget->UpdateResourceImmediate(true);
        Capture->RegisterComponent();
        ON_SCOPE_EXIT { Capture->DestroyComponent(); };
        auto* Resource = Capture->TextureTarget->GameThread_GetRenderTargetResource();
        if (!Test.TestNotNull(TEXT("Office cove close-up has a genuine render target"), Resource)) return;

        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        TArray<FLinearColor> Pixels;
        const auto Read = [&]
        {
            for (int32 Frame = 0; Frame < 8; ++Frame)
            {
                Capture->CaptureScene();
                if (!Resource->ReadLinearColorPixels(Pixels, Flags)) return false;
            }
            return Pixels.Num() == Size * Size;
        };
        if (!Test.TestTrue(TEXT("Read the native Cove_Base base-color raster"), Read())) return;
        int32 WarmRubber = 0;
        FLinearColor Mean = FLinearColor::Transparent;
        for (const auto& Pixel : Pixels)
        {
            if (!(Pixel.R > Pixel.G && Pixel.G > Pixel.B && Pixel.B > .0001f)) continue;
            ++WarmRubber;
            Mean += Pixel;
        }
        if (WarmRubber > 0) Mean /= static_cast<float>(WarmRubber);
        Test.TestTrue(TEXT("The genuine Cove_Base pass has contiguous warm rubber coverage"), WarmRubber > 500);
        Test.AddInfo(FString::Printf(TEXT("DX12 Cove_Base close-up: %d source-tinted pixels, mean linear color %s."),
            WarmRubber, *Mean.ToString()));
        if (!bWrite) return;

        TInlineComponentArray<UInstancedStaticMeshComponent*> ShellParts(&Runtime);
        for (auto* Part : ShellParts)
            if (HasParent(Part->GetMaterial(0), TEXT("M_Office_Wall")) || HasParent(Part->GetMaterial(0), TEXT("M_Office_Carpet")))
                Capture->ShowOnlyComponent(Part);
        if (!Test.TestTrue(TEXT("Read the Office wall and carpet with their mounted cove"), Read())) return;
        FString Folder;
        if (!FParse::Value(FCommandLine::Get(), TEXT("OfficeWallBaseProbeFolder="), Folder)) return;
        IFileManager::Get().MakeDirectory(*Folder, true);
        TArray64<FColor> RGB;
        RGB.Reserve(Pixels.Num());
        for (const FLinearColor& Pixel : Pixels)
        {
            FColor Color = Pixel.ToFColor(true);
            Color.A = 255;
            RGB.Add(Color);
        }
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(Size, Size, RGB, PNG);
        Test.TestTrue(TEXT("Save the actual Office Cove_Base close-up"),
            FFileHelper::SaveArrayToFile(PNG, *(Folder / TEXT("Office-Wall-Base.png"))));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeWallBaseTest, "FrontRooms.Structures.OfficeWallBase",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeWallBaseTest::RunTest(const FString&)
{
    FString OraclePath;
    if (!FParse::Value(FCommandLine::Get(), TEXT("OfficeWallBaseOracle="), OraclePath))
    {
        AddInfo(TEXT("Use -OfficeWallBaseOracle=<original Unity FrameKit capture> to run the source differential."));
        return true;
    }
    const FFrontRoomsScopedShellDetail Plain(false);    // Unity's one strip, whose runs the lengths of FrontRoomsWallBasePieces follow
    FString JsonText;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Load the captured Unity cove geometry"), FFileHelper::LoadFileToString(JsonText, *OraclePath)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText), Oracle) && Oracle.IsValid()))
        return false;
    TestEqual(TEXT("Source cove fixture schema"), Oracle->GetIntegerField(TEXT("schemaVersion")), 1);
    TestEqual(TEXT("Pinned Unity project"), Oracle->GetStringField(TEXT("sourceCommit")),
        FString(TEXT("25746afff7215058a14c85d45b912aa9634d74aa")));
    TestEqual(TEXT("Original Unity process"), Oracle->GetStringField(TEXT("unityVersion")), FString(TEXT("6000.6.3f1")));
    TestEqual(TEXT("Use the genuine Cove_Base profile"), Oracle->GetStringField(TEXT("material")), FString(TEXT("Cove_Base")));
    TestEqual(TEXT("Use the original actual wear map"), Oracle->GetStringField(TEXT("wearTexture")), FString(TEXT("Office_WallBase_W")));
    TestEqual(TEXT("Use the original rubber stipple"), Oracle->GetStringField(TEXT("detailTexture")), FString(TEXT("Office_PaintStipple_D")));
    TestEqual(TEXT("The material is world projected"), Oracle->GetNumberField(TEXT("meshUv")), 0.);

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create an isolated Office verification world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Host = World->SpawnActor<AActor>();
    if (!Host) return false;
    auto* Root = NewObject<USceneComponent>(Host);
    Host->AddInstanceComponent(Root);
    Host->SetRootComponent(Root);
    Root->RegisterComponent();
    for (const auto& Case : Oracle->GetArrayField(TEXT("cases"))) CompareCase(*this, *Host, *Case->AsObject(), false);
    CompareCase(*this, *Host, *Oracle->GetObjectField(TEXT("reduced")), true);

    const auto& Live = *Oracle->GetObjectField(TEXT("live"));
    const GridCoord Cell = Coord(Live, TEXT("coordinate"));
    const FSourceMesh Source(*Live.GetObjectField(TEXT("mesh")));
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Runtime) return false;
    Runtime->Seed = Live.GetIntegerField(TEXT("seed"));
    Runtime->bUseAuthoredModules = true;
    Runtime->bFollowPlayer = false;
    Runtime->ChunkRadius = 0;
    const FVector ChunkOffset(Cell.y * 2400., Cell.x * 2400., 0.);
    const FVector Focus = ChunkOffset + FVector(1200., 1200., 90.);
    if (!TestTrue(TEXT("Build the settled source Office coordinate through the normal campaign streamer"),
        Runtime->RefreshAtWorldLocation(Focus))) return false;
    TInlineComponentArray<UDynamicMeshComponent*> Components(Runtime);
    auto** Found = Components.FindByPredicate([](const auto* Part)
    {
        return Part->ComponentHasTag(TEXT("FrontRooms.OfficeWallBase"));
    });
    if (!TestNotNull(TEXT("The real Office world owns its wall-base component"), Found)) return false;
    auto& Base = **Found;
    TestTrue(TEXT("Source chunk origin is preserved"), Base.GetRelativeLocation().Equals(ChunkOffset, PositionTolerance));
    TestTrue(TEXT("Base is render-only"), Base.GetCollisionEnabled() == ECollisionEnabled::NoCollision
        && !Base.GetGenerateOverlapEvents() && !Base.CastShadow);
    TestTrue(TEXT("The runtime mesh uses the actual mapped Cove_Base material"), HasParent(Base.GetMaterial(0), TEXT("M_Cove_Base")));

    const FDynamicMesh3& Mesh = *Base.GetMesh();
    constexpr int32 DesktopStripVertices = 28;
    int32 Match = INDEX_NONE;
    // Every full sweep has 28 vertices. The captured map includes cap vertices between its full sweeps.
    // Look for an entire long wall run in the actual world without assuming their renderer iteration orders.
    for (int32 I = 0; I + DesktopStripVertices <= Source.Positions.Num() && Match == INDEX_NONE; ++I)
    {
        const FVector Delta = Source.Positions[I + 1] - Source.Positions[I];
        if (Delta.Size() < 170. || FMath::Abs(Delta.Z) > .001 || Source.Positions[I].Z < 9.99
            || Source.Normals[I].Z < .55f || Source.Normals[I].Z > .80f) continue;
        for (const int32 Native : Mesh.VertexIndicesItr())
        {
            if (!Source.MatchesVertex(Mesh, Native, I)) continue;
            bool bSame = true;
            for (int32 J = 1; J < DesktopStripVertices && bSame; ++J)
                bSame = Source.MatchesVertex(Mesh, Native + J, I + J);
            if (!bSame) continue;
            Match = I;
            break;
        }
    }
    if (!TestTrue(TEXT("A complete long live Office wall run matches Unity positions, fillet normals and metre UVs"),
        Match != INDEX_NONE)) return false;
    const FVector Centre = (Source.Positions[Match] + Source.Positions[Match + 1]) * .5;
    const FVector Facing = FVector(Source.Normals[Match].X, Source.Normals[Match].Y, 0.).GetSafeNormal();
    AddInfo(FString::Printf(TEXT("Office wall base seed %d chunk (%d,%d), Unity live triangles %d, native triangles %d, exact 28-vertex run starting at source element %d, centre %s facing %s."),
        Runtime->Seed, Cell.x, Cell.y, Source.Indices.Num() / 3, Mesh.TriangleCount(), Match, *Centre.ToString(), *Facing.ToString()));
    CaptureWallBase(*this, *Runtime, Base, ChunkOffset + FVector(Centre.X, Centre.Y, 0.), Facing, true);
    const TWeakObjectPtr<UDynamicMeshComponent> StreamedBase = &Base;
    if (TestTrue(TEXT("Stream beyond the source Office chunk normally"), Runtime->RefreshAtWorldLocation(Focus + FVector(2400. * 8, 0., 0.))))
        TestFalse(TEXT("The authored base leaves with its streamed owner chunk"), StreamedBase.IsValid());
    return !HasAnyErrors();
}
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficePortalTest, "FrontRooms.Structures.OfficePortal",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficePortalTest::RunTest(const FString&)
{
    FString OraclePath;
    if (!FParse::Value(FCommandLine::Get(), TEXT("OfficePortalOracle="), OraclePath))
    {
        AddInfo(TEXT("Use -OfficePortalOracle=<original Unity portal capture> to run the source differential."));
        return true;
    }
    FString JsonText;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Load real Unity portal geometry and physical boxes"), FFileHelper::LoadFileToString(JsonText, *OraclePath)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText), Oracle) && Oracle.IsValid()))
        return false;
    TestEqual(TEXT("Source portal fixture schema"), Oracle->GetIntegerField(TEXT("schemaVersion")), 1);
    TestEqual(TEXT("Pinned Unity source"), Oracle->GetStringField(TEXT("sourceCommit")),
        FString(TEXT("25746afff7215058a14c85d45b912aa9634d74aa")));

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create an isolated Office portal world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };
    auto* Owner = World->SpawnActor<AActor>();
    if (!Owner) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    for (const auto& Value : Oracle->GetArrayField(TEXT("cases")))
    {
        const auto& Sample = *Value->AsObject();
        const auto& Fixture = *Sample.GetObjectField(TEXT("topology"));
        const FString Name = Fixture.GetStringField(TEXT("name"));
        const FProbeTopology Input(Fixture);
        const auto Theme = [&](GridCoord Cell) { return Input.Theme(Cell); };
        const auto Excluded = [&](GridCoord Cell) { return Input.bSpecial && Cell == Input.SpecialCell; };
        const auto Edge = [&](GridCoord From, GridCoord To) { return Input.Edge(From, To); };
        const FTopology Topology{Edge, Theme, Excluded};
        const GridCoord Origin = Coord(Fixture, TEXT("origin"));
        FBuilder Cove(Origin);
        FrontRoomsOfficePortal::FBuilder Portal(Origin);
        const float Height = Sample.GetNumberField(TEXT("height"));
        const auto Ceiling = [&](GridCoord) { return Height; };
        if (Fixture.GetBoolField(TEXT("corner")))
            Portal.AddCorner(Input.A, Topology, Ceiling, Cove);
        else
            Portal.AddEdge(Input.A, Input.bNorth, Height, Fixture.GetBoolField(TEXT("renovated")), Topology, Cove);
        const FVector Offset(-320., 550., 0.);
        const auto Surfaces = Portal.CreateComponents(*Owner, *Root, Offset);
        const auto Boxes = Portal.CreateFreePostCollision(*Owner, *Root, Offset);
        auto* Base = Cove.CreateComponent(*Owner, *Root);
        ON_SCOPE_EXIT
        {
            for (auto* Component : Surfaces) { Owner->RemoveInstanceComponent(Component); Component->DestroyComponent(); }
            for (auto* Box : Boxes) { Owner->RemoveInstanceComponent(Box); Box->DestroyComponent(); }
            if (Base) { Owner->RemoveInstanceComponent(Base); Base->DestroyComponent(); }
        };

        const auto& Materials = Sample.GetArrayField(TEXT("surfaces"));
        TestEqual(*FString::Printf(TEXT("%s material batch count"), *Name), Surfaces.Num(), Materials.Num());
        for (const auto& Material : Materials)
        {
            const auto& Source = *Material->AsObject();
            const FName Wanted(TEXT("M_") + Source.GetStringField(TEXT("name")));
            auto* const* Match = Surfaces.FindByPredicate([&](const UDynamicMeshComponent* Component)
            {
                return HasParent(Component->GetMaterial(0), Wanted);
            });
            if (!TestNotNull(*FString::Printf(TEXT("%s uses %s"), *Name, *Wanted.ToString()), Match)) continue;
            const auto& Part = **Match;
            TestTrue(TEXT("The original trim is mounted to the chunk without collision"), Part.GetRelativeLocation().Equals(Offset)
                && Part.GetCollisionEnabled() == ECollisionEnabled::NoCollision);
            TestEqual(TEXT("Original surface shadow policy"), bool(Part.CastShadow), Source.GetBoolField(TEXT("castShadows")));
            CompareGeometry(*this, Name + TEXT(" ") + Wanted.ToString(), FSourceMesh(*Source.GetObjectField(TEXT("mesh"))), *Part.GetMesh());
        }

        const FSourceMesh CoveSource(*Sample.GetObjectField(TEXT("cove")));
        if (CoveSource.Positions.IsEmpty()) TestNull(TEXT("Source has no base in this portal"), Base);
        else if (TestNotNull(TEXT("Portal keeps the source cove around pilasters/free posts"), Base))
            CompareGeometry(*this, Name + TEXT(" cove"), CoveSource, *Base->GetMesh());
        const auto& Collision = Sample.GetArrayField(TEXT("sourceColliders"));
        TestEqual(*FString::Printf(TEXT("%s has only the source free-post collision"), *Name), Boxes.Num(), Collision.Num());
        for (int32 I = 0; I < FMath::Min(Boxes.Num(), Collision.Num()); ++I)
        {
            const auto& Shape = *Collision[I]->AsObject();
            const FVector Centre = NativeVector(*Shape.GetObjectField(TEXT("centre"))) * 100. + Offset;
            const FVector Extents = NativeVector(*Shape.GetObjectField(TEXT("size"))) * 50.;
            const auto* Box = Boxes[I];
            TestTrue(TEXT("The native collider has the physical position and extents of the exact Unity box"),
                Box->GetRelativeLocation().Equals(Centre, PositionTolerance) && Box->GetUnscaledBoxExtent().Equals(Extents, PositionTolerance));
            FHitResult Hit;
            TestTrue(TEXT("A real streamed-wall visibility trace hits the free post"),
                World->LineTraceSingleByChannel(Hit, Centre - FVector(80., 0., 0.), Centre + FVector(80., 0., 0.), ECC_Visibility)
                && Hit.Component.Get() == Box);
            constexpr float PlayerRadius = 30.f;
            constexpr float PlayerHalfHeight = 87.5f;
            const FCollisionShape Capsule = FCollisionShape::MakeCapsule(PlayerRadius, PlayerHalfHeight);
            const FVector Along(80., 0., 0.);
            const FVector Player(Centre.X, Centre.Y, Offset.Z + PlayerHalfHeight);
            FHitResult Block;
            TestTrue(TEXT("The authored-size player capsule is blocked through the free post"),
                World->SweepSingleByChannel(Block, Player - Along, Player + Along, FQuat::Identity, ECC_Pawn, Capsule)
                    && Block.GetComponent() == Box);
            // Both endpoints use the same lateral offset so the player passes alongside the post.
            const FVector OffsetPath = Player + FVector(0., Extents.Y + PlayerRadius + 5., 0.);
            FHitResult Clearance;
            if (World->SweepSingleByChannel(Clearance, OffsetPath - Along, OffsetPath + Along,
                FQuat::Identity, ECC_Pawn, Capsule))
                AddError(FString::Printf(TEXT("The clear adjacent portal was blocked by %s at %s."),
                    *GetNameSafe(Clearance.GetComponent()), *Clearance.ImpactPoint.ToString()));
            FBuilder ColumnCove(Origin);
            FrontRoomsOfficePortal::FBuilder ExistingColumn(Origin);
            ExistingColumn.AddCorner(Input.A, Topology, Ceiling, ColumnCove, true);
            TestTrue(TEXT("A physical column already occupying this point is not duplicated"),
                ExistingColumn.CreateFreePostCollision(*Owner, *Root, Offset).IsEmpty());
        }
    }

    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Runtime) return false;
    Runtime->Seed = 2554;
    Runtime->bUseAuthoredModules = true;
    Runtime->bFollowPlayer = false;
    Runtime->ChunkRadius = 0;
    const FVector Focus(-5. * 2400. + 1200., 20. * 2400. + 1200., 90.);
    if (!TestTrue(TEXT("Stream the normal Office border from production seed 2554"), Runtime->RefreshAtWorldLocation(Focus)))
        return false;
    TInlineComponentArray<UDynamicMeshComponent*> Parts(Runtime);
    TArray<TWeakObjectPtr<UDynamicMeshComponent>> PortalParts;
    for (auto* Part : Parts)
        if (Part->ComponentHasTag(TEXT("FrontRooms.OfficePortal"))) PortalParts.Add(Part);
    if (!TestTrue(TEXT("The actual Office streamer mounts original portal materials and geometry"), !PortalParts.IsEmpty()))
        return false;
    if (TestTrue(TEXT("Move the stream focus normally"), Runtime->RefreshAtWorldLocation(Focus + FVector(2400. * 8, 0., 0.))))
        for (const auto& PortalPart : PortalParts)
            TestFalse(TEXT("The streamed portal renderer leaves with its owner chunk"), PortalPart.IsValid());
    return !HasAnyErrors();
}

#endif
