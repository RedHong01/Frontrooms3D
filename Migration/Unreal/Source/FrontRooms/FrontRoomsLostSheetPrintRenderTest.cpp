#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsLostSheetPaperMaterial.h"
#include "FrontRoomsLostSheetRender.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/ScopeExit.h"
#include "RHI.h"
#include "RenderingThread.h"
#include "StaticMeshResources.h"

namespace
{
    namespace Paint = FrontRoomsLostSheetRender;
    namespace Paper = Paint::Paper;
    using frontrooms::migration::EdgeKind;
    using frontrooms::migration::GridCoord;

    constexpr int32 Resolution = 640;
    constexpr TCHAR FramePath[] =
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_EvacPlacard/Kit_EvacPlacard.Kit_EvacPlacard");
    const FName PaperSlot(TEXT("Prop_EvacPlan"));
    const FName EmissionParameter(TEXT("FrontRoomsPlacardEmission"));

    struct FPaperFace
    {
        FVector Position[3];
        FVector2D UV[3];
    };

    bool PaperFaces(UStaticMesh& Mesh, int32 Slot, TArray<FPaperFace>& Out)
    {
        const auto* Data = Mesh.GetRenderData();
        if (!Data || Data->LODResources.IsEmpty()) return false;
        const auto& LOD = Data->LODResources[0];
        const auto& Location = LOD.VertexBuffers.PositionVertexBuffer;
        const auto& UV = LOD.VertexBuffers.StaticMeshVertexBuffer;
        const auto Indices = LOD.IndexBuffer.GetArrayView();
        for (const auto& Section : LOD.Sections)
        {
            if (Section.MaterialIndex != Slot) continue;
            if (Section.FirstIndex + 3 * Section.NumTriangles > static_cast<uint32>(Indices.Num())) return false;
            for (uint32 Triangle = 0; Triangle < Section.NumTriangles; ++Triangle)
            {
                FPaperFace Face;
                for (int32 Corner = 0; Corner < 3; ++Corner)
                {
                    const uint32 Index = Indices[Section.FirstIndex + 3 * Triangle + Corner];
                    Face.Position[Corner] = FVector(Location.VertexPosition(Index));
                    Face.UV[Corner] = FVector2D(UV.GetVertexUV(Index, 0));
                }
                if (FVector::CrossProduct(Face.Position[1] - Face.Position[0],
                    Face.Position[2] - Face.Position[0]).SizeSquared() > UE_SMALL_NUMBER)
                    Out.Add(Face);
            }
        }
        return !Out.IsEmpty();
    }

    bool Locate(const TArray<FPaperFace>& Faces, FVector2D UV, FVector& Position)
    {
        for (const auto& Face : Faces)
        {
            const FVector2D X = Face.UV[1] - Face.UV[0], Y = Face.UV[2] - Face.UV[0];
            const double Area = FVector2D::CrossProduct(X, Y);
            if (FMath::IsNearlyZero(Area)) continue;
            const FVector2D P = UV - Face.UV[0];
            const double U = FVector2D::CrossProduct(P, Y) / Area, V = FVector2D::CrossProduct(X, P) / Area;
            if (U >= 0. && V >= 0. && U + V <= 1.)
            {
                Position = Face.Position[0] + U * (Face.Position[1] - Face.Position[0])
                    + V * (Face.Position[2] - Face.Position[0]);
                return true;
            }
        }
        return false;
    }

    float GlowAt(const Paint::FTextureData& Data, FVector2D UV)
    {
        // The material flips imported mesh V to sample the source's bottom-up rows.
        const int32 X = FMath::Clamp(FMath::FloorToInt(UV.X * Data.Width), 0, Data.Width - 1);
        const int32 Y = FMath::Clamp(FMath::FloorToInt((1. - UV.Y) * Data.Height), 0, Data.Height - 1);
        return Data.Bytes[4 * (static_cast<size_t>(X) + static_cast<size_t>(Y) * Data.Width)] / 255.f;
    }

    bool Capture(USceneCaptureComponent2D& Camera, UTextureRenderTarget2D& Target, TArray<FLinearColor>& Pixels)
    {
        Camera.CaptureScene();
        FlushRenderingCommands();
        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        return Target.GameThread_GetRenderTargetResource()->ReadLinearColorPixels(Pixels, Flags)
            && Pixels.Num() == Resolution * Resolution;
    }

    bool CheckPaper(FAutomationTestBase& Test, const Paint::FTextures& CPU, const Paint::FTextures& Native)
    {
        if (!Test.TestTrue(TEXT("Original paper and phosphor mip chains uploaded"),
            !CPU.bBC1 && CPU.Print.Offsets.size() > 1 && CPU.Glow.Offsets.size() > 1 &&
            Native.Print.Offsets.size() == CPU.Print.Offsets.size() && Native.Glow.Offsets.size() == CPU.Glow.Offsets.size()))
            return false;
        Paint::FUploaded Textures;
        if (!Test.TestTrue(TEXT("Native uploads retain the independent sRGB paper and linear phosphor"),
            Paint::Upload(Native, Textures) && Textures.Print->SRGB && !Textures.Glow->SRGB)) return false;
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, FramePath);
        auto* Base = FrontRoomsLostSheetPaperMaterial::Load();
        if (!Test.TestTrue(TEXT("Load the real placard FBX and baked native print material"), Mesh && Base
            && FrontRoomsSurfaceReadbackTest::Prepare(Test, *Base))) return false;
        const auto& Slots = Mesh->GetStaticMaterials();
        const int32 Slot = Slots.IndexOfByPredicate([](const FStaticMaterial& Material)
        {
            return Material.MaterialSlotName == PaperSlot || Material.ImportedMaterialSlotName == PaperSlot;
        });
        TArray<FPaperFace> Faces;
        if (!Test.TestTrue(TEXT("Authored paper slot exposes its indexed UV faces"),
            Slot != INDEX_NONE && PaperFaces(*Mesh, Slot, Faces))) return false;

        auto* World = UWorld::CreateWorld(EWorldType::Game, false);
        if (!Test.TestNotNull(TEXT("Isolated paper renderer world"), World)) return false;
        GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
        ON_SCOPE_EXIT
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        };
        auto* Owner = World->SpawnActor<AActor>();
        auto* Frame = NewObject<UStaticMeshComponent>(Owner);
        Owner->SetRootComponent(Frame);
        Frame->SetStaticMesh(Mesh);
        Frame->SetForcedLodModel(1);
        auto* MID = UMaterialInstanceDynamic::Create(Base, Frame);
        if (!Test.TestTrue(TEXT("Bind both native source textures to the actual placard slot"),
            MID && FrontRoomsLostSheetPaperMaterial::Bind(*MID, *Textures.Print, *Textures.Glow))) return false;
        Frame->SetMaterial(Slot, MID);
        Frame->RegisterComponent();

        auto* Camera = NewObject<USceneCaptureComponent2D>(Owner);
        Camera->SetupAttachment(Frame);
        Camera->ProjectionType = ECameraProjectionMode::Orthographic;
        Camera->bUpdateOrthoPlanes = true;
        Camera->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Camera->ShowOnlyComponent(Frame);
        Camera->CaptureSource = ESceneCaptureSource::SCS_SceneColorHDR;
        Camera->ShowFlags.SetPostProcessing(false);
        Camera->ShowFlags.SetEyeAdaptation(false);
        Camera->ShowFlags.SetAntiAliasing(false);
        Camera->ShowFlags.SetBloom(false);
        Camera->bCaptureEveryFrame = false;
        Camera->bCaptureOnMovement = false;
        auto* Target = NewObject<UTextureRenderTarget2D>(Camera);
        Target->ClearColor = FLinearColor::Black;
        Target->InitCustomFormat(Resolution, Resolution, PF_FloatRGBA, true);
        Target->UpdateResourceImmediate(true);
        Camera->TextureTarget = Target;
        Camera->RegisterComponent();

        FBox Bounds(ForceInit);
        for (const auto& Face : Faces)
            for (FVector P : Face.Position) Bounds += P;
        const auto& Main = Faces[0];
        const FVector Normal = FVector::CrossProduct(Main.Position[2] - Main.Position[0],
            Main.Position[1] - Main.Position[0]).GetSafeNormal();
        Camera->OrthoWidth = 1.15f * static_cast<float>(Bounds.GetSize().GetMax());
        TArray<FLinearColor> Dark, Light;
        for (const double Side : {1., -1.})
        {
            const FVector Look = -Side * Normal;
            FVector Up = FVector::UpVector;
            if (FMath::Abs(FVector::DotProduct(Look, Up)) > .95) Up = FVector::YAxisVector;
            Camera->SetWorldLocationAndRotation(Bounds.GetCenter() - 100. * Look,
                FRotationMatrix::MakeFromXZ(Look, Up).Rotator());
            MID->SetVectorParameterValue(EmissionParameter, FLinearColor::Black);
            if (!Capture(*Camera, *Target, Dark)) continue;
            MID->SetVectorParameterValue(EmissionParameter, FLinearColor(.60f, .23f, .11f));
            if (!Capture(*Camera, *Target, Light)) continue;

            int32 HighSamples = 0, BlackSamples = 0;
            double HighDelta = 0., BlackDelta = 0.;
            const FVector Right = Camera->GetRightVector(), ScreenUp = Camera->GetUpVector();
            for (int32 Y = 4; Y < 96; ++Y)
            {
                for (int32 X = 4; X < 96; ++X)
                {
                    const FVector2D UV(X / 100., Y / 100.);
                    const float Authored = GlowAt(CPU.Glow, UV);
                    const float Reflected = GlowAt(CPU.Glow, {UV.X, 1. - UV.Y});
                    if (!(Authored > .30f && Reflected < .04f) && !(Authored < .01f && Reflected > .30f))
                        continue;
                    FVector P;
                    if (!Locate(Faces, UV, P)) continue;
                    const FVector Offset = P - Bounds.GetCenter();
                    const int32 Px = FMath::FloorToInt(Resolution * (.5 + FVector::DotProduct(Offset, Right) / Camera->OrthoWidth));
                    const int32 Py = FMath::FloorToInt(Resolution * (.5 - FVector::DotProduct(Offset, ScreenUp) / Camera->OrthoWidth));
                    if (Px < 0 || Px >= Resolution || Py < 0 || Py >= Resolution) continue;
                    const int32 Index = Px + Py * Resolution;
                    const float Delta = Light[Index].R - Dark[Index].R;
                    if (Authored > .30f)
                    {
                        HighDelta += Delta;
                        ++HighSamples;
                    }
                    else
                    {
                        BlackDelta += Delta;
                        ++BlackSamples;
                    }
                }
            }
            if (!HighSamples || !BlackSamples) continue;
            HighDelta /= HighSamples;
            BlackDelta /= BlackSamples;
            Test.AddInfo(FString::Printf(TEXT("%s paper side %.0f, phosphor %d samples %.6f, reflected blank %d samples %.6f"),
                Native.bBC1 ? TEXT("BC1") : TEXT("RGBA"), Side, HighSamples, HighDelta, BlackSamples, BlackDelta));
            if (HighSamples >= 6 && BlackSamples >= 6 && HighDelta > .035 && BlackDelta < HighDelta * .25)
                return true;
        }
        Test.AddError(TEXT("The physical paper face did not light the authored mask without illuminating the vertically reflected blank."));
        return false;
    }

    class FFinishPrint final : public IAutomationLatentCommand
    {
    public:
        FFinishPrint(FAutomationTestBase& InTest, TUniquePtr<Paint::FPrintJob> InJob, Paint::FSheetKey InKey,
            TSharedRef<const Paint::FAtlasData, ESPMode::ThreadSafe> InAtlas, const Paper::Plan& InPlan)
            : Test(InTest), Job(MoveTemp(InJob)), Key(InKey), Atlas(MoveTemp(InAtlas)), Plan(InPlan),
              Cells(InPlan.cells.begin(), InPlan.cells.end()), Route(InPlan.route.begin(), InPlan.route.end()),
              Start(FPlatformTime::Seconds())
        {
            Plan.cells = Cells;
            Plan.route = Route;
        }

        bool Update() override
        {
            Paint::FTextures Data;
            switch (Job->Consume(Key, Data))
            {
            case Paint::ECompletion::Ready:
                if (bCompressed)
                {
                    CheckPaper(Test, Reference, Data);
                    return true;
                }
                if (!CheckPaper(Test, Data, Data) || !Paint::DesktopBC1Available()) return true;
                Reference = MoveTemp(Data);
                ++Key.Token;
                bCompressed = Job->Begin(Key, Plan, Atlas, 2, true);
                Test.TestTrue(TEXT("The same authored plate is painted in the original desktop BC1 path"), bCompressed);
                Start = FPlatformTime::Seconds();
                return !bCompressed;
            case Paint::ECompletion::Painting:
                if (FPlatformTime::Seconds() - Start < 35.) return false;
                Test.AddError(TEXT("The native source sheet was not painted within the test deadline."));
                return true;
            default:
                Test.AddError(TEXT("The native source sheet job dropped the current fixture."));
                return true;
            }
        }

    private:
        FAutomationTestBase& Test;
        TUniquePtr<Paint::FPrintJob> Job;
        Paint::FSheetKey Key;
        TSharedRef<const Paint::FAtlasData, ESPMode::ThreadSafe> Atlas;
        Paper::Plan Plan;
        std::vector<Paper::Cell> Cells;
        std::vector<GridCoord> Route;
        Paint::FTextures Reference;
        double Start;
        bool bCompressed = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLostSheetPrintRenderTest, "FrontRooms.LostHelp.PrintRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsLostSheetPrintRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("NullRHI")))
    {
        AddInfo(TEXT("The lost-sheet optical gate requires an actual renderer."));
        return true;
    }
    auto Atlas = Paint::LoadAtlas();
    if (!TestTrue(TEXT("The pinned layout, word mask and swatch are staged with the project"), Atlas.IsValid())) return false;

    constexpr GridCoord Route[] = {{3, 4}, {4, 4}, {5, 4}, {6, 4}, {6, 5}, {7, 5}, {8, 5}, {9, 5}};
    std::vector<Paper::Cell> Cells(15 * 9);
    for (GridCoord C : Route)
    {
        auto& Cell = Cells[C.x + 15 * C.y];
        Cell.shown = true;
        for (auto& Side : Cell.sides) Side.kind = EdgeKind::Wall;
    }
    constexpr int32 East = 0, North = 1, West = 2, South = 3;
    for (int32 Index = 1; Index < UE_ARRAY_COUNT(Route); ++Index)
    {
        const GridCoord A = Route[Index - 1], B = Route[Index];
        const bool bEast = B.x > A.x;
        Cells[A.x + 15 * A.y].sides[bEast ? East : North].kind = EdgeKind::Open;
        Cells[B.x + 15 * B.y].sides[bEast ? West : South].kind = EdgeKind::Open;
    }
    Paper::Plan Plan;
    Plan.window = {0, 0, 15, 9};
    Plan.cells = Cells;
    Plan.route = Route;
    Plan.reader = Route[0];
    Plan.target = Plan.exit = Route[UE_ARRAY_COUNT(Route) - 1];
    Plan.goal = Paper::Goal::Exit;
    Plan.exitStair = true;
    Plan.exitLocked = true;
    const Paint::FSheetKey Key{1, FIntPoint::ZeroValue, 1};
    auto Job = MakeUnique<Paint::FPrintJob>();
    if (!TestTrue(TEXT("One native worker accepted the painted dossier and its chunk revision"),
        Job->Begin(Key, Plan, Atlas.ToSharedRef(), 2, false))) return false;
    TestFalse(TEXT("A second dossier cannot overtake the outstanding worker"),
        Job->Begin(Key, Plan, Atlas.ToSharedRef(), 2, false));
    ADD_LATENT_AUTOMATION_COMMAND(FFinishPrint(*this, MoveTemp(Job), Key, Atlas.ToSharedRef(), Plan));
    return true;
}

#endif
