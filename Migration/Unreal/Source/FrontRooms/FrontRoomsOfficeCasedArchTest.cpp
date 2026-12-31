#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsOfficePortal.h"
#include "FrontRoomsProceduralWorld.h"

#include "Components/DynamicMeshComponent.h"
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
#include "Misc/AutomationTest.h"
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

    struct FArchSample
    {
        const FJsonObject& Source;
        const GridCoord Origin, A, B;
        const bool bNorth;
        const float Centre, Width, Head;
        const FVector Along, Across;
        const FVector Start;

        explicit FArchSample(const FJsonObject& Object)
            : Source(Object), Origin(ReadCell(Object, TEXT("origin"))), A(ReadCell(Object, TEXT("a"))),
            B{A.x + (Object.GetBoolField(TEXT("north")) ? 0 : 1), A.y + (Object.GetBoolField(TEXT("north")) ? 1 : 0)},
            bNorth(Object.GetBoolField(TEXT("north"))), Centre(Object.GetNumberField(TEXT("centre"))),
            Width(Object.GetNumberField(TEXT("width"))), Head(Object.GetNumberField(TEXT("head"))),
            Along(bNorth ? FVector::RightVector : FVector::ForwardVector),
            Across(bNorth ? FVector::ForwardVector : FVector::RightVector),
            Start((B.y - Origin.y) * 300., (B.x - Origin.x) * 300., 0.) {}

        static GridCoord ReadCell(const FJsonObject& Object, const TCHAR* Field)
        {
            const auto& Value = *Object.GetObjectField(Field);
            return {Value.GetIntegerField(TEXT("x")), Value.GetIntegerField(TEXT("y"))};
        }
    };

    FVector Basis(const FJsonObject& Source)
    {
        return {Source.GetNumberField(TEXT("z")), Source.GetNumberField(TEXT("x")), Source.GetNumberField(TEXT("y"))};
    }

    struct FArchSourceGeometry
    {
        TArray<FVector> Vertices;
        TArray<FVector3f> Normals;
        TArray<FVector2f> UV;
        TArray<int32> Triangles;

        explicit FArchSourceGeometry(const FJsonObject& Source)
        {
            for (const auto& V : Source.GetArrayField(TEXT("vertices"))) Vertices.Add(Basis(*V->AsObject()) * 100.);
            for (const auto& N : Source.GetArrayField(TEXT("normals"))) Normals.Emplace(Basis(*N->AsObject()));
            for (const auto& V : Source.GetArrayField(TEXT("uv")))
                UV.Emplace(V->AsObject()->GetNumberField(TEXT("x")), 1. - V->AsObject()->GetNumberField(TEXT("y")));
            for (const auto& I : Source.GetArrayField(TEXT("triangles"))) Triangles.Add(static_cast<int32>(I->AsNumber()));
        }

        bool VertexMatches(const FDynamicMesh3& Mesh, int32 Native, int32 Source) const
        {
            return Mesh.IsVertex(Native)
                && Mesh.GetVertex(Native).Equals(Vertices[Source], .0015)
                && Mesh.Attributes()->PrimaryNormals()->GetElement(Native).Equals(Normals[Source], .00004f)
                && Mesh.Attributes()->PrimaryUV()->GetElement(Native).Equals(UV[Source], .000003f);
        }

        bool Matches(const FDynamicMesh3& Mesh, int32 Vertex, int32 Triangle) const
        {
            for (int32 I = 0; I < Vertices.Num(); ++I)
                if (!VertexMatches(Mesh, Vertex + I, I)) return false;
            for (int32 I = 0; I < Triangles.Num(); I += 3)
            {
                const int32 Id = Triangle + I / 3;
                if (!Mesh.IsTriangle(Id)) return false;
                const auto T = Mesh.GetTriangle(Id);
                if (T.A != Vertex + Triangles[I] || T.B != Vertex + Triangles[I + 2] || T.C != Vertex + Triangles[I + 1])
                    return false;
            }
            return true;
        }
    };

    UDynamicMeshComponent* FindSurface(TConstArrayView<UDynamicMeshComponent*> Parts, FName Name)
    {
        for (auto* Part : Parts)
            if (auto* Material = Part->GetMaterial(0); Material && Material->GetFName() == Name) return Part;
        return nullptr;
    }

    void VerifySourceCase(FAutomationTestBase& Test, AActor& Owner, const FArchSample& Sample)
    {
        const auto Theme = [&](GridCoord Cell)
        {
            return static_cast<ZoneTheme>(Sample.Source.GetIntegerField(Cell == Sample.A ? TEXT("themeA") : TEXT("themeB")));
        };
        const auto Edge = [](GridCoord, GridCoord) { return EdgeKind::Arch; };
        const auto Special = [&](GridCoord Cell) { return Cell == Sample.A && Sample.Source.GetBoolField(TEXT("excluded")); };
        const FTopology Topology{Edge, Theme, Special};
        const auto& SourceMaterials = Sample.Source.GetArrayField(TEXT("surfaces"));
        const FString Name = Sample.Source.GetStringField(TEXT("name"));

        FrontRoomsOfficePortal::FBuilder Build(Sample.Origin);
        Test.TestEqual(*FString::Printf(TEXT("%s uses the exact classic cased arch gate"), *Name),
            Build.AddCasedArch(Sample.A, Sample.bNorth, Sample.Centre - Sample.Width * .5f, Sample.Centre + Sample.Width * .5f,
                Sample.Head, Sample.Source.GetBoolField(TEXT("renovated")), Topology), !SourceMaterials.IsEmpty());
        const auto Parts = Build.CreateComponents(Owner, *Owner.GetRootComponent(), FVector::ZeroVector);
        ON_SCOPE_EXIT
        {
            for (auto* Component : Parts) { Owner.RemoveInstanceComponent(Component); Component->DestroyComponent(); }
        };
        Test.TestEqual(*FString::Printf(TEXT("%s has the source material groups"), *Name), Parts.Num(), SourceMaterials.Num());
        for (const auto& Entry : SourceMaterials)
        {
            const auto& Surface = *Entry->AsObject();
            const FString Asset = TEXT("M_") + Surface.GetStringField(TEXT("name"));
            const FArchSourceGeometry Expected(*Surface.GetObjectField(TEXT("mesh")));
            auto* Part = FindSurface(Parts, FName(Asset));
            if (!Test.TestNotNull(*FString::Printf(TEXT("%s binds %s"), *Name, *Asset), Part)) continue;
            const FDynamicMesh3& Mesh = *Part->GetMesh();
            Test.TestEqual(*FString::Printf(TEXT("%s %s source triangles"), *Name, *Asset), Mesh.TriangleCount(), Expected.Triangles.Num() / 3);
            Test.TestEqual(*FString::Printf(TEXT("%s %s source vertex count"), *Name, *Asset), Mesh.VertexCount(), Expected.Vertices.Num());
            Test.TestTrue(*FString::Printf(TEXT("%s %s follows the original section coordinates, normals, UVs and indices"), *Name, *Asset),
                Expected.Matches(Mesh, 0, 0));
            Test.TestTrue(TEXT("Arch casing and threshold are render-only with source shadow flags"),
                Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision && bool(Part->CastShadow) == Surface.GetBoolField(TEXT("castShadows")));
        }
    }

    void CapturePlayerView(FAutomationTestBase& Test, AActor& World, UDynamicMeshComponent& Strip, FVector Floor, FVector Across)
    {
        if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12) return;
        constexpr int32 Size = 512;
        auto* Capture = NewObject<USceneCaptureComponent2D>(&World);
        Capture->CaptureSource = SCS_BaseColor;
        Capture->FOVAngle = 79.f;
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetScreenPercentage(false);
        Capture->ShowFlags.SetPostProcessing(false);
        const FVector Eye = Floor - Across * 215. + FVector::UpVector * 162.;
        const FVector Focus = Floor + FVector::UpVector * 107.;
        Capture->SetWorldLocationAndRotation(Eye, (Focus - Eye).Rotation());
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
        Capture->TextureTarget->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
        Capture->TextureTarget->UpdateResourceImmediate(true);
        Capture->RegisterComponent();
        ON_SCOPE_EXIT { Capture->DestroyComponent(); };
        auto* RenderTarget = Capture->TextureTarget->GameThread_GetRenderTargetResource();
        if (!Test.TestNotNull(TEXT("A real scene capture exists at Unity player eye height"), RenderTarget)) return;
        const auto Read = [&](TArray<FLinearColor>& Pixels)
        {
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            for (int32 I = 0; I < 8; ++I)
            {
                Capture->CaptureScene();
                if (!RenderTarget->ReadLinearColorPixels(Pixels, Flags)) return false;
            }
            return Pixels.Num() == Size * Size;
        };
        TArray<FLinearColor> With, Without;
        if (!Test.TestTrue(TEXT("Read the native cased arch from the actual map and eye height"), Read(With))) return;
        Strip.SetVisibility(false);
        ON_SCOPE_EXIT { Strip.SetVisibility(true); };
        if (!Test.TestTrue(TEXT("Read the same game scene with only its satin arch strip suppressed"), Read(Without))) return;
        const FVector AtBar = Floor + FVector::UpVector * .5 - Eye;
        const double HalfView = FMath::Tan(FMath::DegreesToRadians(Capture->FOVAngle * .5));
        const double ScreenY = .5 - .5 * FVector::DotProduct(AtBar, Capture->GetUpVector()) /
            (FVector::DotProduct(AtBar, Capture->GetForwardVector()) * HalfView);
        const int32 BarY = FMath::Clamp(FMath::RoundToInt(ScreenY * Size), 7, Size - 8);
        int32 Changed = 0;
        for (int32 Y = BarY - 7; Y <= BarY + 7; ++Y)
        for (int32 X = Size / 4; X < Size * 3 / 4; ++X)
        {
            const int32 Pixel = Y * Size + X;
            Changed += !With[Pixel].Equals(Without[Pixel], .02f);
        }
        Test.TestTrue(TEXT("The authentic satin threshold makes a visible pixel difference on the mounted opening"), Changed > 25);
        Test.AddInfo(FString::Printf(TEXT("Cased arch player view: %d pixels changed at the authentic threshold."), Changed));

        FString Folder;
        if (!FParse::Value(FCommandLine::Get(), TEXT("OfficeCasedArchProbeFolder="), Folder)) return;
        IFileManager::Get().MakeDirectory(*Folder, true);
        TArray64<FColor> RGB;
        for (const auto& Pixel : With)
        {
            FColor Color = Pixel.ToFColor(true);
            Color.A = 255;
            RGB.Add(Color);
        }
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(Size, Size, RGB, PNG);
        Test.TestTrue(TEXT("Save the actual installed arch at player eye height"),
            FFileHelper::SaveArrayToFile(PNG, *(Folder / TEXT("Office-Cased-Arch.png"))));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeCasedArchTest, "FrontRooms.Structures.OfficeCasedArch",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeCasedArchTest::RunTest(const FString&)
{
    FString OraclePath;
    if (!FParse::Value(FCommandLine::Get(), TEXT("OfficeCasedArchOracle="), OraclePath))
    {
        AddInfo(TEXT("Use -OfficeCasedArchOracle=<original Unity cased arch capture> to run the source differential."));
        return true;
    }
    FString JsonText;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Load real Unity cased arch geometry"), FFileHelper::LoadFileToString(JsonText, *OraclePath)
        && FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(JsonText), Oracle) && Oracle.IsValid()))
        return false;
    TestEqual(TEXT("Source cased arch fixture schema"), Oracle->GetIntegerField(TEXT("schemaVersion")), 1);
    TestEqual(TEXT("Pinned Unity source"), Oracle->GetStringField(TEXT("sourceCommit")),
        FString(TEXT("25746afff7215058a14c85d45b912aa9634d74aa")));
    TestEqual(TEXT("Native source Unity version"), Oracle->GetStringField(TEXT("unityVersion")), FString(TEXT("6000.6.3f1")));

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
    for (const auto& Case : Oracle->GetArrayField(TEXT("cases"))) VerifySourceCase(*this, *Host, FArchSample(*Case->AsObject()));

    const auto& Live = *Oracle->GetObjectField(TEXT("live"));
    const FArchSample Arch(*Live.GetObjectField(TEXT("geometry")));
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!Runtime) return false;
    Runtime->Seed = Live.GetIntegerField(TEXT("seed"));
    Runtime->bUseAuthoredModules = true;
    Runtime->bFollowPlayer = false;
    Runtime->ChunkRadius = 0;
    const GridCoord Chunk = FArchSample::ReadCell(Live, TEXT("chunk"));
    const FVector Offset(Chunk.y * 2400., Chunk.x * 2400., 0.);
    if (!TestTrue(TEXT("Stream the canonical Office arch through normal gameplay"),
        Runtime->RefreshAtWorldLocation(Offset + FVector(1200., 1200., 90.)))) return false;
    TInlineComponentArray<UDynamicMeshComponent*> Parts(Runtime);
    UDynamicMeshComponent* Threshold = nullptr;
    for (const auto& Entry : Arch.Source.GetArrayField(TEXT("surfaces")))
    {
        const auto& EntryObject = *Entry->AsObject();
        const FName Name(TEXT("M_") + EntryObject.GetStringField(TEXT("name")));
        const FArchSourceGeometry Source(*EntryObject.GetObjectField(TEXT("mesh")));
        // Portals that do not touch are separate parts, and the building site shares some of their surfaces.
        const auto Candidates = Parts.FilterByPredicate([&](const UDynamicMeshComponent* Part)
        {
            return Part->ComponentHasTag(TEXT("FrontRooms.OfficePortal")) && Part->GetMaterial(0) && Part->GetMaterial(0)->GetFName() == Name;
        });
        if (!TestTrue(*FString::Printf(TEXT("The normal streamer registers %s"), *Name.ToString()), !Candidates.IsEmpty())) continue;
        if (Name == TEXT("M_Trans_AluminiumSatin")) Threshold = Candidates[0];
        bool bFound = false;
        for (const auto* Part : Candidates)
        {
            TestTrue(TEXT("The frame is rendered at the root-relative source offset"), Part->GetRelativeLocation().Equals(Offset));
            const FDynamicMesh3& Mesh = *Part->GetMesh();
            for (const int32 Id : Mesh.TriangleIndicesItr())
            {
                const int32 Vertex = Mesh.GetTriangle(Id).A - Source.Triangles[0];
                if (Vertex < 0 || !Source.VertexMatches(Mesh, Vertex, 0)) continue;
                if ((bFound = Source.Matches(Mesh, Vertex, Id))) break;
            }
            if (bFound) break;
        }
        TestTrue(*FString::Printf(TEXT("Actual streamed arch contains the complete original %s frame geometry"), *Name.ToString()), bFound);
    }

    const FVector Floor = Offset + Arch.Start + Arch.Along * (Arch.Centre * 100.);
    const auto Trace = [&](FVector P, bool bExpected)
    {
        FHitResult Hit;
        const FVector Axis = Arch.Across * 26.;
        const bool bHit = World->LineTraceSingleByChannel(Hit, P - Axis, P + Axis, ECC_Visibility);
        return bExpected ? bHit && Hit.GetComponent() && Hit.GetComponent()->ComponentHasTag(TEXT("FrontRooms.OfficeArch.Collision")) : !bHit;
    };
    TestTrue(TEXT("The unmodified jamb collision remains inside the renderer's 12mm relief"),
        Trace(Floor - Arch.Along * (Arch.Width * 50. + .5) + FVector::UpVector * 120., true));
    TestTrue(TEXT("The unmodified header collision remains at the original source floor-to-head height"),
        Trace(Floor + FVector::UpVector * (Arch.Head * 100. + .5), true));
    TestTrue(TEXT("The physical opening remains clear just below the original head"),
        Trace(Floor + FVector::UpVector * (Arch.Head * 100. - .5), false));
    if (Threshold) CapturePlayerView(*this, *Runtime, *Threshold, Floor, Arch.Across);
    return !HasAnyErrors();
}
#endif
