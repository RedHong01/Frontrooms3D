#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsWallFixtureVisuals.h"
#include "FrontRoomsPrintMaterialState.h"
#include "Materials/MaterialInstanceDynamic.h"

#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "GameFramework/Actor.h"
#include "ImageUtils.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Visuals = FrontRoomsWallFixtureVisuals;
    namespace Plan = frontrooms::wallfixture;

    constexpr int32 CaptureWidth = 1024;
    constexpr int32 CaptureHeight = 768;
    const FVector Eye(157., 0., 107.);

    class FReadWallFixtures final : public IAutomationLatentCommand
    {
    public:
        FReadWallFixtures(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            Visuals::FChunk InChunk, UFrontRoomsPlayerPhoneComponent& InPhone, FString ImagePath)
            : Test(InTest), World(InWorld), Capture(InCapture), Chunk(MoveTemp(InChunk)), Phone(InPhone),
              Image(MoveTemp(ImagePath))
        {
            StartPass(0);
        }

        ~FReadWallFixtures() override
        {
            Visuals::Reset(Chunk);
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("The wall fixture scene has a capture target"), Target)) return true;
            Capture.CaptureScene();
            TArray<FColor> Fence;
            Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
            if (++Frames <= 12)
            {
                NextFrame = GFrameCounter + 1;
                return false;
            }

            TArray<FColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_UNorm);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the real fixture mesh raster"), Target->ReadPixels(Pixels, Flags) &&
                Pixels.Num() == CaptureWidth * CaptureHeight)) return true;
            if (Pass == 0)
            {
                Baseline = MoveTemp(Pixels);
                StartPass(1);
                return false;
            }
            if (Pass == 1)
            {
                int32 Changed = 0;
                for (int32 Index = 0; Index < Pixels.Num(); ++Index)
                {
                    const FColor& A = Baseline[Index];
                    const FColor& B = Pixels[Index];
                    const int32 Difference = FMath::Max3(FMath::Abs(int32(A.R) - B.R), FMath::Abs(int32(A.G) - B.G),
                        FMath::Abs(int32(A.B) - B.B));
                    Changed += Difference > 6 ? 1 : 0;
                }
                Test.AddInfo(FString::Printf(TEXT("The imported fixture geometry changed %d native BaseColor pixels."), Changed));
                Test.TestTrue(TEXT("The authored fixtures and EMT visibly replace the control wall pixels"), Changed > 500);
                if (Image.IsEmpty()) return true;
                StartPass(2);
                return false;
            }

            for (auto& Pixel : Pixels) Pixel.A = 255;
            TArray64<uint8> Data;
            FImageUtils::PNGCompressImageArray(CaptureWidth, CaptureHeight, Pixels, Data);
            Test.TestTrue(TEXT("Save the lit wall fixtures evidence PNG"), !Data.IsEmpty() && FFileHelper::SaveArrayToFile(Data, *Image));
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        Visuals::FChunk Chunk;
        UFrontRoomsPlayerPhoneComponent& Phone;
        FString Image;
        TArray<FColor> Baseline;
        int32 Pass = 0;
        int32 Frames = 0;
        uint64 NextFrame = 0;

        void StartPass(int32 InPass)
        {
            Pass = InPass;
            const bool bHide = Pass == 0;
            Visuals::Refresh(Chunk, Eye, 48.f, 1.f, [bHide](int32) { return bHide; }, &Phone);
            Capture.CaptureSource = Pass < 2 ? SCS_BaseColor : SCS_FinalColorLDR;
            Frames = 0;
            NextFrame = GFrameCounter + 2;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallFixtureVisualsTest, "FrontRooms.WallFixtures.NativeVisuals",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallFixtureVisualsTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* Wallpaper = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_L0_Wallpaper.M_L0_Wallpaper"));
    auto* Office = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Office_Wall.M_Office_Wall"));
    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!TestTrue(TEXT("Authored wall parents and solid support mesh are available"), Wallpaper && Office && Cube)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Native fixture visual control world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    Visuals::FChunk Chunk;
    Visuals::FChunk Neighbor;
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        Visuals::Reset(Neighbor);
        if (!bHandedOff)
        {
            Visuals::Reset(Chunk);
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("The native fixture owner spawned"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* BlockerRoot = NewObject<USceneComponent>(Owner);
    BlockerRoot->SetupAttachment(Root);
    BlockerRoot->SetRelativeLocation(FVector(0., 70., 0.));
    BlockerRoot->RegisterComponent();

    Plan::WallFace Face;
    Face.normal = {0.f, 0.f, 1.f};
    Face.ceiling = 2.4f;
    const TArray<Plan::WallFace> Faces{Face};
    const TArray<Plan::Fixture> Fixtures{
        {.kit=Plan::FixtureKit::Duplex, .position={-.42f,.52f,0.f}, .normal=Face.normal,
            .screwRoll=41.f, .plate=Plan::Finish::White, .face=0},
        {.kit=Plan::FixtureKit::HandyBox, .position={.42f,.52f,0.f}, .normal=Face.normal,
            .plate=Plan::Finish::Stainless, .face=0},
        {.kit=Plan::FixtureKit::Blank, .position={-.38f,1.18f,0.f}, .normal=Face.normal,
            .plate=Plan::Finish::WallMatch, .flags=Plan::FixtureFlags::NoScrew, .face=0},
        {.kit=Plan::FixtureKit::FloorBox, .position={-.17f,0.f,.28f}, .normal=Face.normal,
            .plate=Plan::Finish::Stainless, .cls=Plan::FixtureClass::Floor},
        {.kit=Plan::FixtureKit::FloorBox2, .position={.17f,0.f,.28f}, .normal=Face.normal,
            .plate=Plan::Finish::Stainless, .cls=Plan::FixtureClass::Floor}
    };
    FFrontRoomsPrintMaterialState Prints;
    auto* LiveWall = Prints.ForSurface(Wallpaper);
    auto* LivePlate = Prints.ForSurface(Wallpaper, true);
    TestTrue(TEXT("The printed wall and the snapped plate are independent instances"), LiveWall != LivePlate);
    Visuals::Build(Chunk, *Owner, *Root, FIntPoint(2, -3), Faces, Fixtures, 1, LivePlate, Office);
    Visuals::Build(Neighbor, *Owner, *BlockerRoot, FIntPoint(2, -2), {}, {}, 0, Wallpaper, Office);
    const TArray<FBox> Obstacles{FBox(FVector(-1., -40., 120.), FVector(4., -20., 153.))};
    Visuals::SetObstacles(Neighbor, {}, Obstacles);
    TestTrue(TEXT("Adjacent furniture hides a HandyBox when it touches the EMT above the plate"),
        Visuals::IsOccludedBy(Chunk, 1, Neighbor) &&
        Visuals::OccludesCandidate(Fixtures[1], Faces, Root->GetComponentTransform(), Neighbor));
    const FBox FromPlan = Visuals::LocalOcclusionBounds(Fixtures[1], Faces);
    const FBox FromBuilt = Visuals::LocalOcclusionBounds(Chunk, 1);
    TestTrue(TEXT("A Stage 2 candidate and rendered fixture use the same full ceiling-height envelope"),
        FromPlan.Min.Equals(FromBuilt.Min) && FromPlan.Max.Equals(FromBuilt.Max) && FMath::IsNearlyEqual(FromBuilt.Max.Z, 240., .001));
    TestFalse(TEXT("Office floor feeds ignore wall occluders"), Visuals::IsOccludedBy(Chunk, 4, Neighbor));

    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Owner);
    Owner->AddInstanceComponent(Phone);
    Visuals::Refresh(Chunk, FVector(90., 0., 100.), 48.f, 1.f, [](int32) { return false; }, Phone);
    const auto Close = Visuals::GetCounts(Chunk);
    TestTrue(TEXT("All authored kits mount with their screws and tile/strap pieces"), Close.ResolvedKits == 5 &&
        Close.UnavailableKits == 0 && Close.VisiblePlates == 5 && Close.VisibleScrews == 1 && Close.VisibleAttachments == 3);
    TestEqual(TEXT("Only the two wall receptacles and planned floor box can dock the phone"), Close.RegisteredOutlets, 3);

    const FLinearColor UpdatedClock(.1f, .2f, .3f, .4f);
    TArray<FColor> Cells;
    Cells.Init(FColor::Red, FFrontRoomsPrintMaterialState::Side * FFrontRoomsPrintMaterialState::Side);
    Prints.Update(FVector(400., -300., 0.), Cells, UpdatedClock);
    TInlineComponentArray<UStaticMeshComponent*> Draws(Owner);
    bool bGlazedPlate = false, bCleanConduit = false, bWallpaperSnap = false;
    for (const auto* Draw : Draws)
    {
        TestTrue(TEXT("A visual fixture stays outside collision, navigation, and shadow draws"),
            !Draw->IsCollisionEnabled() && !Draw->CanEverAffectNavigation() && !Draw->CastShadow);
        const FString MeshName = Draw->GetStaticMesh()->GetName();
        for (int32 Slot = 0; Slot < Draw->GetNumMaterials(); ++Slot)
        {
            const auto* Material = Draw->GetMaterial(Slot);
            if (!Material) continue;
            if (MeshName.Contains(TEXT("Kit_OutletDuplex_")))
                bGlazedPlate |= Material->GetFName() == TEXT("M_Prop_CeramicGlaze");
            if (MeshName.Contains(TEXT("Kit_ConduitEMT_")))
                bCleanConduit |= Material->GetFName() == TEXT("M_Prop_AluminiumAnodised") ||
                    Material->GetFName() == TEXT("M_Prop_Galvanized");
            if (MeshName.Contains(TEXT("Kit_OutletBlank_")))
            {
                float Snap = 0.f;
                if (Material != LivePlate) continue;
                FLinearColor Clock, Origin;
                UTexture* WallCells = nullptr;
                UTexture* PlateCells = nullptr;
                const auto* Instance = Cast<UMaterialInstanceDynamic>(Material);
                bWallpaperSnap |= Instance && Instance->Parent.Get() == Wallpaper &&
                    Material->GetScalarParameterValue(FMaterialParameterInfo(TEXT("FrontRoomsPlanarSnap")), Snap) && Snap == 1.f &&
                    Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("PrintClock")), Clock) && Clock == UpdatedClock &&
                    Material->GetVectorParameterValue(FMaterialParameterInfo(TEXT("WayCueOrigin")), Origin) && Origin.A == 1.f &&
                    LiveWall->GetTextureParameterValue(FMaterialParameterInfo(TEXT("WayCueCells")), WallCells) &&
                    Material->GetTextureParameterValue(FMaterialParameterInfo(TEXT("WayCueCells")), PlateCells) && PlateCells == WallCells;
            }
        }
    }
    TestTrue(TEXT("Actual mesh slots pick the authored glazed plate, galvanized fallback and snapped wallpaper"),
        bGlazedPlate && bCleanConduit && bWallpaperSnap);
    Prints.Update(FVector::ZeroVector, {}, FLinearColor::Transparent);

    Visuals::Refresh(Chunk, FVector(4200., 0., 110.), 48.f, 1.f, [](int32) { return false; }, Phone);
    const auto Far = Visuals::GetCounts(Chunk);
    TestTrue(TEXT("The actual meshes, fixtures and phone entries leave the authored range"),
        Far.VisiblePlates == 0 && Far.VisibleAttachments == 0 && Far.RegisteredOutlets == 0);

    auto* Wall = NewObject<UStaticMeshComponent>(Owner);
    Wall->SetupAttachment(Root);
    Wall->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Cube));
    Wall->SetMaterial(0, Wallpaper);
    Wall->SetRelativeLocation(FVector(-6., 0., 125.));
    Wall->SetRelativeScale3D(FVector(.12, 4., 2.5));
    Wall->RegisterComponent();

    auto* Light = NewObject<UPointLightComponent>(Owner);
    Light->SetupAttachment(Root);
    Light->SetRelativeLocation(FVector(90., -50., 170.));
    Light->SetIntensity(1200.f);
    Light->SetAttenuationRadius(350.f);
    Light->RegisterComponent();

    auto* View = NewObject<USceneCaptureComponent2D>(Owner);
    View->SetupAttachment(Root);
    View->SetRelativeLocationAndRotation(Eye, (FVector(0., 0., 109.) - Eye).Rotation());
    View->FOVAngle = 62.f;
    View->bCaptureEveryFrame = false;
    View->bCaptureOnMovement = false;
    View->bAlwaysPersistRenderingState = true;
    View->ShowFlags.SetAntiAliasing(false);
    View->ShowFlags.SetMotionBlur(false);
    View->ShowFlags.SetEyeAdaptation(false);
    View->TextureTarget = NewObject<UTextureRenderTarget2D>(View);
    View->TextureTarget->InitCustomFormat(CaptureWidth, CaptureHeight, PF_B8G8R8A8, false);
    View->TextureTarget->UpdateResourceImmediate(true);
    View->RegisterComponent();

    FString ImagePath;
    FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsWallFixturesPng="), ImagePath);
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadWallFixtures>(*this, *World, *View, MoveTemp(Chunk), *Phone, MoveTemp(ImagePath)));
    bHandedOff = true;
    return true;
}

#endif
