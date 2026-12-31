#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsProceduralWarnLook.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "FrontRoomsWarnLookAssets.h"

#include "ColorManagement/TransferFunctions.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "CanvasTypes.h"
#include "EngineModule.h"
#include "GameFramework/Actor.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "HAL/IConsoleManager.h"
#include "ImageUtils.h"
#include "LegacyScreenPercentageDriver.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Math/InverseRotationMatrix.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "RendererInterface.h"
#include "RenderingThread.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "ShaderCompiler.h"
#include "TextureResource.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"

using namespace FrontRoomsAirRenderer;

namespace
{
    constexpr int32 WarnExtent = 288;
    constexpr float WarnPaperWhite = 300.f;

    struct FWarnOutput
    {
        EDisplayOutputFormat Format;
        EDisplayColorGamut Gamut;
        EPixelFormat Pixels;
        const TCHAR* Label;

        bool IsHdr() const { return Format != EDisplayOutputFormat::SDR_sRGB; }
        // Light with paper white = 1.
        float Luminance(FLinearColor Value) const
        {
            if (Format == EDisplayOutputFormat::HDR_ACES_1000nit_ST2084)
            {
                const auto Channel = [](float Code) { return UE::Color::DecodeST2084(FMath::Clamp(Code, 0.f, 1.f)); };
                return (.2627f * Channel(Value.R) + .6780f * Channel(Value.G) + .0593f * Channel(Value.B)) / WarnPaperWhite;
            }
            const auto Channel = [this](float Code)
            {
                if (IsHdr()) return Code * 80.f / WarnPaperWhite;
                return Code <= .04045f ? Code / 12.92f : FMath::Pow((Code + .055f) / 1.055f, 2.4f);
            };
            return .2126f * Channel(Value.R) + .7152f * Channel(Value.G) + .0722f * Channel(Value.B);
        }
    };

    constexpr FWarnOutput WarnOutputs[] {
        {EDisplayOutputFormat::SDR_sRGB, EDisplayColorGamut::sRGB_D65, PF_B8G8R8A8, TEXT("sRGB")},
        {EDisplayOutputFormat::HDR_ACES_1000nit_ST2084, EDisplayColorGamut::Rec2020_D65, PF_FloatRGBA, TEXT("PQ Rec. 2020")},
        {EDisplayOutputFormat::HDR_ACES_1000nit_ScRGB, EDisplayColorGamut::sRGB_D65, PF_FloatRGBA, TEXT("scRGB")}
    };

    class FWarnOutputTarget final : public FRenderTarget
    {
    public:
        FWarnOutputTarget(FTextureRenderTargetResource& InBacking, const FWarnOutput& InOutput) : Backing(InBacking), Output(InOutput) {}

        FIntPoint GetSizeXY() const override { return Backing.GetSizeXY(); }
        const FTextureRHIRef& GetRenderTargetTexture() const override { return Backing.GetRenderTargetTexture(); }
        EDisplayOutputFormat GetDisplayOutputFormat() const override { return Output.Format; }
        EDisplayColorGamut GetDisplayColorGamut() const override { return Output.Gamut; }
        bool GetSceneHDREnabled() const override { return Output.IsHdr(); }
        float GetMinimumLuminanceInNits() const override { return .005f; }
        float GetMaximumLuminanceInNits() const override { return 1000.f; }
        float GetMaximumFullFrameLuminanceInNits() const override { return 1000.f; }
        float GetHDRPaperWhiteInNits() const override { return WarnPaperWhite; }

    private:
        FTextureRenderTargetResource& Backing;
        const FWarnOutput& Output;
    };

    float WarnSrgbOf(float Light)
    {
        return Light <= .0031308f ? Light * 12.92f : 1.055f * FMath::Pow(Light, 1.f / 2.4f) - .055f;
    }

    // The grey the original's shader makes of an even area that has lost all of its colour, below paper white.
    float WarnGreyOf(float Luminance)
    {
        const float Light = FMath::Sqrt(Luminance), Pivot = .25f;
        const float Curve = Light < Pivot ? Pivot * FMath::Square(Light / Pivot) : 1.f - (1.f - Pivot) * FMath::Square((1.f - Light) / (1.f - Pivot));
        return FMath::Square(FMath::Clamp((Curve - .01f) / .99f, 0.f, 1.f));
    }

    // The engine's tone mapper lays a noise of one 8 bit step over the picture, another in every frame: as if for 16 bits it is none here.
    struct FWarnQuietPicture
    {
        FWarnQuietPicture() { Value->Set(16, ECVF_SetByConsole); }
        ~FWarnQuietPicture() { Value->Set(Before, ECVF_SetByConsole); }

        IConsoleVariable* Value = IConsoleManager::Get().FindConsoleVariable(TEXT("r.BackbufferQuantizationDitheringOverride"));
        int32 Before = Value->GetInt();
    };

    // A world of its own with an unlit scene and the engine's real picture of it.
    class FWarnTestWorld
    {
    public:
        FWarnTestWorld()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Owner = World->SpawnActor<AActor>();
            auto* Root = NewObject<USceneComponent>(Owner);
            Owner->SetRootComponent(Root);
            Root->RegisterComponent();
        }

        ~FWarnTestWorld()
        {
            FlushRenderingCommands();
            for (auto& ViewState : ViewStates) ViewState.Destroy();
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }

        bool Prepare(FAutomationTestBase& Test)
        {
            Plane = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Plane.Plane"));
            Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
            auto* Receiver = NewObject<UMaterial>(Owner, NAME_None, RF_Transient);
            Receiver->SetShadingModel(MSM_Unlit);
            auto* Colour = NewObject<UMaterialExpressionVectorParameter>(Receiver);
            Colour->Material = Receiver;
            Colour->ParameterName = TEXT("Colour");
            Receiver->GetExpressionCollection().AddExpression(Colour);
            Receiver->GetEditorOnlyData()->EmissiveColor.Connect(0, Colour);
            Receiver->PostEditChange();
            Paint = Receiver;
            BedN.Reset(LoadObject<UTexture2D>(nullptr, *FrontRoomsWarnLookAssets::ObjectPath(TEXT("SlotBedN"))));
            BedM.Reset(LoadObject<UTexture2D>(nullptr, *FrontRoomsWarnLookAssets::ObjectPath(TEXT("SlotBedM"))));
            if (!Test.TestTrue(TEXT("Load the shapes and the glass of the strip"), Plane && Cube && BedN && BedM) ||
                !FrontRoomsSurfaceReadbackTest::Prepare(Test, *Receiver)) return false;
            GShaderCompilingManager->FinishAllCompilation();
            return true;
        }

        UStaticMeshComponent* Add(bool bCube, FVector Place, FVector Size, FLinearColor Light, int32 Stencil = 0)
        {
            auto* Part = NewObject<UStaticMeshComponent>(Owner);
            Part->SetupAttachment(Owner->GetRootComponent());
            Part->SetRelativeLocationAndRotation(Place, bCube ? FQuat::Identity : FQuat::FindBetweenNormals(FVector::UpVector, -FVector::ForwardVector));
            Part->SetRelativeScale3D(bCube ? Size / 100. : FVector(Size.Z, Size.Y, 100.) / 100.);
            Part->SetStaticMesh(bCube ? Cube : Plane);
            auto* Own = UMaterialInstanceDynamic::Create(Paint, Owner);
            Own->SetVectorParameterValue(TEXT("Colour"), Light);
            Part->SetMaterial(0, Own);
            Part->SetCastShadow(false);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetCustomDepthStencilValue(Stencil);
            Part->SetRenderCustomDepth(Stencil != 0);
            Part->RegisterComponent();
            return Part;
        }

        // One frame of the main view: 90 degrees from Eye along the world's x axis.
        void Render(const FWarnOutput& Output, FVector Eye, float Yaw = 0.f)
        {
            const int32 Index = static_cast<int32>(&Output - WarnOutputs);
            if (!Targets[Index])
            {
                auto* New = NewObject<UTextureRenderTarget2D>(Owner);
                New->InitCustomFormat(WarnExtent, WarnExtent, Output.Pixels, true);
                New->UpdateResourceImmediate(true);
                Targets[Index].Reset(New);
                ViewStates[Index].Allocate(World->GetFeatureLevel());
            }
            FWarnOutputTarget Target(*Targets[Index]->GameThread_GetRenderTargetResource(), Output);

            FEngineShowFlags Flags(ESFIM_Game);
            Flags.SetAntiAliasing(false);
            Flags.SetEyeAdaptation(false);
            Flags.SetMotionBlur(false);
            Flags.SetBloom(false);
            Flags.SetVignette(false);
            FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(&Target, World->Scene, Flags)
                .SetRealtimeUpdate(true).SetTime(World->GetTime()));
            Family.SceneCaptureSource = SCS_FinalColorLDR;
            Family.bIsMainViewFamily = true;
            Family.SetScreenPercentageInterface(new FLegacyScreenPercentageDriver(Family, 1.f));
            Family.ViewExtensions = GEngine->ViewExtensions->GatherActiveExtensions(FSceneViewExtensionContext(World->Scene));
            for (auto& Extension : Family.ViewExtensions) Extension->SetupViewFamily(Family);

            FMinimalViewInfo Camera;
            Camera.Location = Eye;
            Camera.Rotation = FRotator(0., Yaw, 0.);
            Camera.FOV = 90.f;
            Camera.AspectRatio = 1.f;
            FSceneViewInitOptions Init;
            Init.ViewFamily = &Family;
            Init.SceneViewStateInterface = ViewStates[Index].GetReference();
            Init.PlayerIndex = 0;
            Init.SetViewRectangle(FIntRect(0, 0, WarnExtent, WarnExtent));
            Init.ViewOrigin = Camera.Location;
            Init.ViewLocation = Camera.Location;
            Init.ViewRotation = Camera.Rotation;
            Init.FOV = Init.DesiredFOV = Camera.FOV;
            Init.ViewRotationMatrix = FInverseRotationMatrix(Camera.Rotation) *
                FMatrix(FPlane(0, 0, 1, 0), FPlane(1, 0, 0, 0), FPlane(0, 1, 0, 0), FPlane(0, 0, 0, 1));
            Init.ProjectionMatrix = Camera.CalculateProjectionMatrix();
            Init.BackgroundColor = FLinearColor::Black;
            auto* View = new FSceneView(Init);
            Family.Views.Add(View);
            View->StartFinalPostprocessSettings(Camera.Location);
            View->EndFinalPostprocessSettings(Init);
            for (auto& Extension : Family.ViewExtensions) Extension->SetupView(Family, *View);

            FCanvas Canvas(&Target, nullptr, World, World->GetFeatureLevel());
            GetRendererModule().BeginRenderingViewFamily(&Canvas, &Family);
            FlushRenderingCommands();
        }

        // Every square round the origin as given: no openings, all of its colour lost.
        FWarnLook Look(TFunctionRef<bool(FIntPoint)> IsGrey) const
        {
            FWarnLook Result;
            Result.Squares.Init(FWarnSquare(), FWarnLook::Side * FWarnLook::Side);
            for (int32 Y = -4; Y <= 4; ++Y)
                for (int32 X = -4; X <= 4; ++X)
                {
                    FWarnSquare& Square = Result.Squares[FWarnLook::Index({X, Y})];
                    Square.Cell = {X, Y};
                    Square.Sides = 1u << 17 | 15u << 12;
                    Square.LampCeiling = 65535u << 16;
                    if (!IsGrey({X, Y})) continue;
                    Square.Number = 8.6f;
                    Square.LossDark = 65535u;
                }
            Result.bReduceFlashing = true;      // no snow, no lines: the grey alone
            Result.BedN = BedN.Get();
            Result.BedM = BedM.Get();
            return Result;
        }

        UWorld* World = nullptr;
        AActor* Owner = nullptr;

    private:
        FWarnQuietPicture Quiet;
        TStrongObjectPtr<UTexture2D> BedN, BedM;
        UStaticMesh* Plane = nullptr;
        UStaticMesh* Cube = nullptr;
        UMaterial* Paint = nullptr;
        TStrongObjectPtr<UTextureRenderTarget2D> Targets[UE_ARRAY_COUNT(WarnOutputs)];
        FSceneViewStateReference ViewStates[UE_ARRAY_COUNT(WarnOutputs)];
    };

    // Draws a look until the picture before and after it has come back from the card.
    TSharedPtr<FWarnLookView::FPixels, ESPMode::ThreadSafe> DrawWarnPixels(FWarnTestWorld& Scene, FWarnLookView& View, const FWarnLook& Look,
        const FWarnOutput& Output, FVector Eye)
    {
        TSharedPtr<FWarnLookView::FPixels, ESPMode::ThreadSafe> Pixels;
        for (int32 Frame = 0; Frame < 24; ++Frame)
        {
            Scene.World->Tick(LEVELTICK_All, 1.f / 60.f);
            if (!View.Publish(Look)) return nullptr;
            if (Frame == 4) Pixels = View.RequestPixels();
            Scene.Render(Output, Eye);
            View.PollPixels();
            FlushRenderingCommands();
            if (Pixels && Pixels->Ready.Load()) return Pixels;
        }
        return nullptr;
    }

    struct FWarnConsole
    {
        FWarnConsole() : Value(IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.WarnLook"))), Before(Value->GetInt()) {}
        ~FWarnConsole() { Set(Before); }
        void Set(int32 New) const { Value->Set(New, ECVF_SetByConsole); }

        IConsoleVariable* Value;
        int32 Before;
    };

    // Squares of the original's own table for the picture p05 (seed 20656951, the pursuer in the offices, west of the entrance's rooms, which
    // have no floor of their own here): what its map says of them, and the number each has come to rest at. Lengths in cm.
    struct FOriginalSquare
    {
        FIntPoint Cell;
        float Number;
        int32 Codes[4];
        uint32 Open, Wall;
        int32 Middle[4], HalfWidth[4];
        float Ceiling;
        bool bPaper;
    };

    const FOriginalSquare OriginalSquares[] = {
        {{143, 53}, 19.6f, {0, 0, 3, 1}, 12, 7, {1, 1, -32, 1}, {75, 75, 71, 75}, 288.6f, false},
        {{142, 54}, 8.6f, {1, 0, 2, 0}, 5, 10, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{143, 54}, 8.6f, {0, 1, 1, 3}, 14, 9, {1, 1, 1, -32}, {75, 75, 75, 71}, 288.6f, false},
        {{144, 54}, 19.6f, {0, 0, 3, 0}, 4, 15, {1, 1, 9, 1}, {75, 75, 85, 75}, 288.6f, false},
        {{145, 54}, 8.6f, {1, 0, 1, 0}, 5, 14, {1, 1, 61, 1}, {75, 75, 65, 75}, 288.6f, false},
        {{142, 55}, 19.6f, {0, 1, 0, 2}, 10, 7, {1, 1, 1, 1}, {75, 50, 75, 75}, 288.6f, false},
        {{143, 55}, 8.6f, {0, 0, 1, 1}, 12, 7, {1, 1, -34, 1}, {75, 75, 69, 75}, 288.6f, false},
        {{144, 55}, 8.6f, {1, 0, 0, 3}, 9, 15, {-31, 1, 1, 9}, {89, 75, 75, 85}, 288.6f, false},
        {{145, 55}, 7.9459f, {1, 1, 0, 1}, 11, 15, {3, -31, 1, 61}, {86, 89, 75, 65}, 288.6f, false},
        {{140, 56}, 25.4921f, {1, 1, 1, 1}, 15, 4, {1, 1, -36, 1}, {75, 75, 76, 75}, 241.6f, true},
        {{141, 56}, 22.4921f, {3, 1, 1, 0}, 7, 9, {1, 1, 1, 1}, {50, 75, 75, 75}, 241.6f, true},
        {{142, 56}, 8.6f, {1, 3, 0, 0}, 3, 14, {1, 1, 1, 1}, {75, 50, 75, 75}, 288.6f, false},
        {{143, 56}, 7.4921f, {1, 1, 0, 1}, 11, 12, {1, 1, 1, -34}, {75, 75, 75, 69}, 288.6f, false},
        {{144, 56}, 4.4921f, {1, 1, 1, 0}, 7, 8, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{145, 56}, 1.4921f, {1, 1, 1, 0}, 7, 8, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{141, 57}, 25.4921f, {1, 1, 0, 1}, 11, 5, {1, 1, 1, 1}, {50, 75, 75, 75}, 241.6f, true},
        {{142, 57}, 23.7348f, {1, 1, 1, 0}, 7, 10, {1, 1, 1, 1}, {75, 50, 75, 75}, 288.6f, false},
        {{143, 57}, 20.7348f, {0, 1, 1, 0}, 6, 13, {1, 1, -58, 1}, {75, 75, 69, 75}, 288.6f, false},
        {{144, 57}, 5.7348f, {1, 0, 1, 1}, 13, 2, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{145, 57}, 4.4921f, {1, 1, 1, 1}, 15, 0, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{142, 58}, 26.7348f, {0, 1, 1, 1}, 14, 7, {1, 1, -16, 1}, {75, 50, 60, 75}, 288.6f, false},
        {{143, 58}, 19.6f, {0, 0, 3, 1}, 12, 15, {1, 1, -51, -58}, {75, 75, 71, 69}, 288.6f, false},
        {{144, 58}, 8.6f, {1, 0, 1, 1}, 13, 2, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{145, 58}, 7.4921f, {1, 1, 1, 1}, 15, 0, {1, 1, 1, 1}, {75, 75, 75, 75}, 288.6f, false},
        {{143, 59}, 8.6f, {1, 0, 0, 3}, 9, 14, {1, 1, 1, -51}, {75, 75, 75, 71}, 288.6f, false}
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWarnGlassTest, "FrontRooms.WarnLook.Glass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWarnGlassTest::RunTest(const FString&)
{
    for (const TCHAR* Name : FrontRoomsWarnLookAssets::Names)
    {
        FImage File;
        auto* Texture = LoadObject<UTexture2D>(nullptr, *FrontRoomsWarnLookAssets::ObjectPath(Name));
        if (!TestTrue(FString::Printf(TEXT("%s: the picture and the texture made from it load"), Name),
            Texture && FImageUtils::LoadImage(*FrontRoomsWarnLookAssets::SourcePath(Name), File) && File.Format == ERawImageFormat::BGRA8)) continue;
        Texture->BlockOnAnyAsyncBuild();
        Texture->FinishCachePlatformData();
        FTexturePlatformData* Data = Texture->GetPlatformData();
        if (!TestTrue(FString::Printf(TEXT("%s: eight bits a channel without compression, every smaller size down to one texel"), Name), Data &&
            Data->PixelFormat == PF_B8G8R8A8 && Data->SizeX == File.SizeX && Data->SizeY == File.SizeY &&
            Data->Mips.Num() == FMath::FloorLog2(File.SizeX) + 1)) continue;
        TestTrue(FString::Printf(TEXT("%s: numbers, not colours; smooth between the sizes; repeated; always whole"), Name), !Texture->SRGB &&
            Texture->Filter == TF_Trilinear && Texture->AddressX == TA_Wrap && Texture->AddressY == TA_Wrap && Texture->NeverStream);

        TArray<void*> Sizes;
        Sizes.Init(nullptr, Data->Mips.Num());
        ON_SCOPE_EXIT { for (void* Size : Sizes) FMemory::Free(Size); };
        Texture->GetMipData(0, Sizes.GetData());
        if (!TestNotNull(FString::Printf(TEXT("%s: read the built sizes"), Name), Sizes[0])) continue;
        const TArrayView64<const uint8> Expected(File.RawData.GetData(), File.RawData.Num());
        const uint8* Built = static_cast<const uint8*>(Sizes[0]);
        int64 Different = 0;
        for (int64 Index = 0; Index < Expected.Num(); ++Index) Different += Expected[Index] != Built[Index];
        TestEqual(FString::Printf(TEXT("%s: values of the biggest size that are not the file's, of all four channels"), Name), Different, int64(0));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWarnTableTest, "FrontRooms.WarnLook.Table",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWarnTableTest::RunTest(const FString&)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create the isolated campaign world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    auto* Host = World->GetSubsystem<UFrontRoomsWarnLookSubsystem>();
    if (!TestTrue(TEXT("The map and the look's host are there"), Runtime && Host)) return false;
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->bUseAuthoredModules = true;
    Runtime->bUseReceptionOpening = true;
    Runtime->bUseExitSequence = true;
    const FFrontRoomsWarnMap Map(*Runtime);
    const FIntPoint Middle(145, 56);
    if (!TestTrue(TEXT("Build the campaign floor round the original's office picture"),
        Runtime->PrepareOpening() && Runtime->RefreshAtWorldLocation(Map.CentreOf(Middle)) && Map.IsBuilt(Middle))) return false;

    // The pursuer where it stood in the original: the same ways to the same squares.
    const FVector Feet(-2167. + 19200., 24574. + 19200., 0.);
    TestEqual(TEXT("The pursuer's square"), Map.CellAt(Feet), Middle);
    const TMap<FIntPoint, float> Ways = Map.Ways(Feet, FRotator(0., -68., 0.).Vector(), false, 40.f);
    TArray<FFrontRoomsWarnNumber> Numbers;
    TSet<FIntPoint> Listed;
    // A square at rest shows its way in metres, held at 8.6 where it has turned and at 19.6 where it has not. Which of the squares about 15.6 m away have
    // turned is a matter of the rules and not of the map: there the way must only lie on the side the hold leaves open.
    int32 Shown = 0;
    FString Astray;
    for (const auto& Square : OriginalSquares)
    {
        const float* Found = Ways.Find(Square.Cell);
        const float Metres = Found ? *Found : 40.f;
        const bool bHeldGrey = Square.Number == 8.6f, bHeldReal = Square.Number == 19.6f;
        Shown += !bHeldGrey && !bHeldReal;
        if (bHeldGrey ? Metres < 8.6f : bHeldReal ? Metres > 19.6f : FMath::Abs(Metres - Square.Number) > .002f)
            Astray += FString::Printf(TEXT(" %d,%d is %.4f m and not %.4f m;"), Square.Cell.X, Square.Cell.Y, Metres, Square.Number);
        Numbers.Add({Square.Cell, Square.Number, .75f, .25f, Square.Number < 15.6f});
        Listed.Add(Square.Cell);
    }
    TestEqual(TEXT("Squares that show their way itself"), Shown, 13);
    TestTrue(TEXT("The ways are the original's:") + Astray, Astray.IsEmpty());

    FWarnLook Look;
    Host->Fill(Look, *Runtime, Numbers, Map.CentreOf(Middle));
    int32 Held = 0, Codes = 0, WrongCodes = 0, WrongEdges = 0, WrongOpenings = 0, WrongCeilings = 0, WrongPaper = 0, WrongNumbers = 0;
    for (const auto& Original : OriginalSquares)
    {
        const FWarnSquare& Square = Look.Squares[FWarnLook::Index(Original.Cell)];
        if (Square.Cell != Original.Cell || !(Square.Sides >> 17 & 1u)) continue;
        ++Held;
        WrongNumbers += Square.Number != Original.Number || (Square.LossDark & 65535u) != 49151u || Square.LossDark >> 16 != 16384u;
        WrongEdges += (Square.Sides >> 8 & 15u) != Original.Open || (Square.Sides >> 12 & 15u) != Original.Wall;
        WrongPaper += (Square.Sides >> 16 & 1u) != static_cast<uint32>(Original.bPaper);
        WrongCeilings += FMath::Abs((Square.LampCeiling >> 16) / 65535.f * 800.f - Original.Ceiling) > 3.3f;
        for (int32 Side = 0; Side < 4; ++Side)
        {
            const auto Byte = [Side](uint32 Four) { return static_cast<float>(Four >> (8 * Side) & 255u) / 255.f; };
            WrongOpenings += FMath::Abs(Byte(Square.Middle) * 300.f - 150.f - Original.Middle[Side]) > 1.2f ||
                FMath::Abs(Byte(Square.HalfWidth) * 150.f - Original.HalfWidth[Side]) > .9f;
            // The line lies between a square that has turned and one that has not; toward a square that is not in the list nothing is known here.
            if (Original.Open >> Side & 1u && !Listed.Contains(FFrontRoomsWarnMap::Beside(Original.Cell, Side))) continue;
            ++Codes;
            WrongCodes += static_cast<int32>(Square.Sides >> (2 * Side) & 3u) != Original.Codes[Side];
        }
    }
    TestEqual(TEXT("Squares in the table"), Held, static_cast<int32>(UE_ARRAY_COUNT(OriginalSquares)));
    TestEqual(TEXT("Numbers, losses and dark lamps that did not arrive"), WrongNumbers, 0);
    TestTrue(TEXT("Enough sides are compared"), Codes > 60);
    TestEqual(TEXT("Side codes other than the original's"), WrongCodes, 0);
    TestEqual(TEXT("Openings and walls other than the original's"), WrongEdges, 0);
    TestEqual(TEXT("Doorways that stand or measure otherwise"), WrongOpenings, 0);
    TestEqual(TEXT("Ceilings of another height"), WrongCeilings, 0);
    TestEqual(TEXT("Walls with the wrong paper"), WrongPaper, 0);
    TestTrue(TEXT("The middle and the corner of the table"), Look.MiddleSquare == Middle && Look.MapCorner.IsNearlyZero());

    // Places 192 m apart share an entry: a square is held where it belongs on both sides of the seam, and only within 31 squares of the player.
    TestEqual(TEXT("192 m further on lies the same entry"), FWarnLook::Index({150, 57}), FWarnLook::Index({150 - 64, 57 + 64}));
    TestTrue(TEXT("Squares below zero have their own entry"), FWarnLook::Index({-1, -1}) == 64 * 64 - 1);
    TArray<FFrontRoomsWarnNumber> Seam;
    for (int32 North = 60; North <= 67; ++North)
        for (int32 East = 140; East <= 150; ++East)
            if (Map.IsBuilt({East, North})) Seam.Add({{East, North}, 5.f, 1.f, 0.f, true});
    Host->Fill(Look, *Runtime, Seam, Map.CentreOf(Middle));
    int32 Below = 0, Above = 0;
    for (const auto& Item : Seam)
        if (Look.Squares[FWarnLook::Index(Item.Cell)].Cell == Item.Cell) ++(Item.Cell.Y < 64 ? Below : Above);
    TestTrue(TEXT("Both sides of the seam at 64 squares are held"), Below > 0 && Above > 0 && Below + Above == Seam.Num());
    const auto Count = [&Look]()
    {
        int32 Sum = 0;
        for (const auto& Square : Look.Squares) Sum += Square.Cell.X != MIN_int32;
        return Sum;
    };
    Host->Fill(Look, *Runtime, Numbers, Map.CentreOf(Middle + FIntPoint(31, 0)));
    TestEqual(TEXT("From 31 squares away the nearest column is still held"), Count(),
        Numbers.FilterByPredicate([Middle](const auto& Item) { return Item.Cell.X == Middle.X; }).Num());
    Host->Fill(Look, *Runtime, Numbers, Map.CentreOf(Middle + FIntPoint(32, 0)));
    TestEqual(TEXT("Farther off nothing is"), Count(), 0);

    // The console's reader of the original's tables.
    const FString Text = TEXT("warn-look-table 1\n# a comment\n\nPicture test\nRoot -192 0 -192\nClock 100\nWindow 144 57\nSomethingNew 1 2 3\n")
        TEXT("Tune stripWidth 1.5\nScreen 0\nAge 1\nRelayBody 1\nRelayLoss 1\n")
        TEXT("Square 149 56 1 8.6 0.992156863 0 0.380392164 2.88627458 1 3 15 3 1 0 0 -0.276470572 0.441176534 0.005882442 0.005882442 ")
        TEXT("0.652941167 0.7411765 0.752941251 0.752941251 3 5 128 6 0.5\n");
    FFrontRoomsWarnTable Table;
    FString Error;
    if (TestTrue(TEXT("A table of the original is read"), FFrontRoomsWarnTable::Read(Text + TEXT("End 1\n"), Table, Error)))
    {
        const FWarnSquare& Square = Table.Look.Squares[FWarnLook::Index({149, 56})];
        TestTrue(TEXT("Its head"), Table.Picture == TEXT("test") && Table.Look.MapCorner.Equals(FVector3f(-192.f, 0.f, -192.f)) && Table.Look.Clock == 100.f &&
            Table.Look.MiddleSquare == FIntPoint(144, 57) && Table.Look.Tuning.StripWidth == 1.5f && Table.Look.PursuerLoss == 1.f && Table.Look.Age == 0.f);
        TestTrue(TEXT("Its square"), Square.Cell == FIntPoint(149, 56) && Square.Number == 8.6f && Square.Sides == (7u | 3u << 8 | 15u << 12 | 3u << 16) &&
            Square.Middle == (104u | 165u << 8 | 128u << 16 | 128u << 24) && Square.HalfWidth == (111u | 126u << 8 | 128u << 16 | 128u << 24) &&
            Square.Arrow == (3u | 5u << 8 | 128u << 16 | 6u << 24) && Square.Turn == .5f);
    }
    TestFalse(TEXT("A table that was cut short is refused"), FFrontRoomsWarnTable::Read(Text + TEXT("End 2\n"), Table, Error));
    TestFalse(TEXT("Another file is refused"), FFrontRoomsWarnTable::Read(TEXT("something else\nEnd 0\n"), Table, Error));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWarnPixelsTest, "FrontRooms.WarnLook.Pixels",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWarnPixelsTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    const auto Scene = MakeShared<FWarnTestWorld>();
    if (!Scene->Prepare(*this)) return false;

    // A wall in front of the camera, 3.5 m high round the eye: its left half in squares that have turned, its right half real. The phone hangs
    // before the grey half, the pursuer stands before the real one.
    const FVector Eye(0., 0., 150.);
    const auto At = [](double East, double Up) { return FIntPoint(FMath::FloorToInt32(144. * (1. + East)), FMath::FloorToInt32(144. * (1. - Up))); };
    Scene->Add(false, FVector(450., 0., 150.), FVector(1., 1000., 1000.), FLinearColor(.12f, .07f, .02f));
    Scene->Add(true, FVector(200., -100., 150.), FVector(50., 50., 50.), FLinearColor(.03f, .20f, .16f), 210);
    Scene->Add(true, FVector(200., 100., 150.), FVector(50., 50., 50.), FLinearColor(.16f, .05f, .10f), 211);
    const auto View = FSceneViewExtensions::NewExtension<FWarnLookView>(Scene->World);

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([this, Scene, View, Eye, At]()
    {
        const FWarnOutput& Output = WarnOutputs[0];
        FWarnLook Look = Scene->Look([](FIntPoint Cell) { return Cell.X < 0; });
        Look.PursuerLoss = 1.f;

        // Both draws once without the look, as they run to prepare their pipelines.
        FWarnLook Warm = Look;
        Warm.bWarm = true;
        Warm.Age = 1.f;
        const auto Same = [](const FWarnLookView::FPixels& Pixels, FIntRect Rect)
        {
            int32 Count = 0;
            for (int32 Y = Rect.Min.Y; Y < Rect.Max.Y; ++Y)
                for (int32 X = Rect.Min.X; X < Rect.Max.X; ++X) Count += Pixels.IsSame({X, Y});
            return Count == Rect.Area();
        };
        const FIntRect Whole(0, 0, WarnExtent, WarnExtent);
        auto Pixels = DrawWarnPixels(*Scene, *View, Warm, Output, Eye);
        if (TestTrue(TEXT("Read the picture of the first frames back"), Pixels && Pixels->Size == Whole.Size()))
            TestTrue(TEXT("The draws of the first frames return every pixel bit for bit"), Same(*Pixels, Whole));

        Pixels = DrawWarnPixels(*Scene, *View, Look, Output, Eye);
        if (!TestTrue(TEXT("Read the picture before and after the look back"), Pixels && Pixels->Size == Whole.Size() &&
            Pixels->Format == Output.Pixels)) return true;
        const FIntPoint Wall = At(-.8, .6), Own = At(.8, .6), Hand = At(-.5, 0.), Pursuer = At(.5, 0.);
        const auto IsGrey = [&](const TCHAR* What, FIntPoint Pixel)
        {
            const FLinearColor Old = Pixels->Value(Pixels->Before, Pixel), New = Pixels->Value(Pixels->After, Pixel);
            const float Expected = WarnSrgbOf(WarnGreyOf(Output.Luminance(Old)));
            TestTrue(FString::Printf(TEXT("%s was a colour"), What), FMath::Abs(Old.R - Old.B) > .05f);
            TestTrue(FString::Printf(TEXT("%s is grey now, %.4f as the original's curve says %.4f"), What, New.G, Expected),
                New.R == New.G && New.G == New.B && FMath::Abs(New.G - Expected) < 2.f / 255.f);
        };
        IsGrey(TEXT("The wall of a square that has turned"), Wall);
        IsGrey(TEXT("The pursuer on a real square"), Pursuer);
        TestTrue(TEXT("The phone before the grey keeps its bits"), Same(*Pixels, FIntRect(Hand - FIntPoint(12, 12), Hand + FIntPoint(12, 12))) &&
            FMath::Abs(Pixels->Value(Pixels->After, Hand).G - Pixels->Value(Pixels->After, Hand).R) > .05f);
        TestTrue(TEXT("The real half keeps its bits over the whole height"), Same(*Pixels, FIntRect(146, 0, WarnExtent, 100)) &&
            Same(*Pixels, FIntRect(146, 188, WarnExtent, WarnExtent)) && Same(*Pixels, FIntRect(250, 0, WarnExtent, WarnExtent)));
        TestFalse(TEXT("The real half is no grey picture by itself"), FMath::IsNearlyEqual(Pixels->Value(Pixels->After, Own).R, Pixels->Value(Pixels->After, Own).B, .05f));

        // The entries of the real half now belong to squares 192 m away: they say nothing here.
        for (FWarnSquare& Square : Look.Squares)
        {
            if (Square.Cell.X < 0) continue;
            Square.Cell.X += FWarnLook::Side;
            Square.Number = 8.6f;
            Square.LossDark = 65535u;
        }
        Pixels = DrawWarnPixels(*Scene, *View, Look, Output, Eye);
        if (TestTrue(TEXT("Read the picture with the far entries back"), Pixels.IsValid()))
            TestTrue(TEXT("An entry of a place 192 m away changes nothing"), Same(*Pixels, FIntRect(146, 0, WarnExtent, 100)));
        return true;
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWarnHDRTest, "FrontRooms.WarnLook.HDR",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWarnHDRTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    const auto Scene = MakeShared<FWarnTestWorld>();
    if (!Scene->Prepare(*this)) return false;

    // Twelve steps from near black to beyond white, all of them in squares that have turned.
    constexpr int32 Steps = 12;
    const FVector Eye(0., 0., 150.);
    for (int32 Step = 0; Step < Steps; ++Step)
        Scene->Add(false, FVector(450., -450. + 75. * (Step + .5), 150.), FVector(1., 75., 1000.),
            FLinearColor(FVector3f(.04f * FMath::Pow(1.35f, static_cast<float>(Step)))));
    const auto View = FSceneViewExtensions::NewExtension<FWarnLookView>(Scene->World);

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([this, Scene, View, Eye]()
    {
        const FWarnLook Look = Scene->Look([](FIntPoint) { return true; });
        for (const FWarnOutput& Output : WarnOutputs)
        {
            const auto Pixels = DrawWarnPixels(*Scene, *View, Look, Output, Eye);
            if (!TestTrue(FString::Printf(TEXT("%s: read the picture before and after the look back"), Output.Label), Pixels &&
                Pixels->Format == Output.Pixels)) continue;
            int32 Compared = 0;
            float Worst = 0.f, Brightest = 0.f;
            FString Values;
            for (int32 Step = 0; Step < Steps; ++Step)
            {
                const FIntPoint Pixel(24 * Step + 12, 144);
                const float Before = Output.Luminance(Pixels->Value(Pixels->Before, Pixel)), After = Output.Luminance(Pixels->Value(Pixels->After, Pixel));
                const float Expected = WarnGreyOf(FMath::Min(Before, 1.f));
                Values += FString::Printf(TEXT(" %.4f>%.4f"), Before, After);
                if (Expected < .004f || Expected > .9f) continue;
                ++Compared;
                Brightest = FMath::Max(Brightest, Expected);
                // 8 bits have their own step on top.
                const float Allowed = Output.IsHdr() ? .01f * Expected : .01f * Expected + 2.f / 255.f * 2.2f * FMath::Sqrt(Expected);
                Worst = FMath::Max(Worst, FMath::Abs(After - Expected) / Allowed);
            }
            TestTrue(FString::Printf(TEXT("%s: the steps of grey are those of the SDR picture (worst %.2f of what is allowed, %d steps up to %.2f of white;%s)"),
                Output.Label, Worst, Compared, Brightest, *Values), Worst <= 1.f && Compared >= 6 && Brightest > .5f);
        }
        return true;
    }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWarnIdleTest, "FrontRooms.WarnLook.Idle",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWarnIdleTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    const auto Scene = MakeShared<FWarnTestWorld>();
    if (!Scene->Prepare(*this)) return false;
    UWorld* World = Scene->World;
    auto* Runtime = World->SpawnActor<AFrontRoomsProceduralWorld>();
    auto* Controller = World->SpawnActor<APlayerController>();
    auto* Player = World->SpawnActor<ACharacter>();
    auto* Host = World->GetSubsystem<UFrontRoomsWarnLookSubsystem>();
    if (!TestTrue(TEXT("The map, a player and the look's host are there"), Runtime && Controller && Player && Host)) return false;
    World->AddController(Controller);
    Controller->Possess(Player);
    Runtime->Seed = 20656951;
    Runtime->bFollowPlayer = false;
    Runtime->ChunkRadius = 0;
    const FVector Start = Runtime->GetPreviewSpawnWorldLocation();
    if (!TestTrue(TEXT("Build a piece of the map"), Runtime->RefreshAtWorldLocation(Start))) return false;
    // The host takes the map that is in play; in a world that has not begun play an actor's tick is off until somebody asks for it.
    Runtime->SetActorTickEnabled(true);
    Player->SetActorLocation(Start + FVector(0., 0., 100.));
    auto* Hand = NewObject<UStaticMeshComponent>(Player);
    Hand->SetupAttachment(Player->GetRootComponent());
    Hand->SetFirstPersonPrimitiveType(EFirstPersonPrimitiveType::FirstPerson);
    Hand->RegisterComponent();

    const auto Console = MakeShared<FWarnConsole>();
    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FFunctionLatentCommand>([this, Scene, Host, Hand, Start, Console]()
    {
        // How many frames of six drew the look.
        const auto Draw = [&]()
        {
            const auto* Before = Host->GetView();
            const int32 Drawn = Before ? Before->DrawnFrames() : 0, Warmed = Before ? Before->WarmFrames() : 0;
            for (int32 Frame = 0; Frame < 6; ++Frame)
            {
                Scene->World->Tick(LEVELTICK_All, 1.f / 60.f);
                Scene->Render(WarnOutputs[0], Start + FVector(0., 0., 160.));
            }
            const auto* After = Host->GetView();
            return After ? After->DrawnFrames() - Drawn - (After->WarmFrames() - Warmed) : 0;
        };
        const auto IsIdle = [&](const TCHAR* When)
        {
            TestEqual(FString::Printf(TEXT("%s nothing is drawn"), When), Draw(), 0);
            TestFalse(FString::Printf(TEXT("%s nothing is shown"), When), Host->IsShown());
            TestFalse(FString::Printf(TEXT("%s the hand is not drawn a second time"), When), static_cast<bool>(Hand->bRenderCustomDepth));
            TestTrue(FString::Printf(TEXT("%s there is no table"), When), Host->LastRecord().Squares.IsEmpty());
        };
        const auto IsAtWork = [&](const TCHAR* When)
        {
            const int32 Drawn = Draw();
            TestTrue(FString::Printf(TEXT("%s every frame draws the look (%d of 6)"), When, Drawn), Drawn >= 5);
            TestTrue(FString::Printf(TEXT("%s the hand has its mark"), When), Hand->bRenderCustomDepth && Hand->CustomDepthStencilValue == 210);
            const auto& Squares = Host->LastRecord().Squares;
            const int32 Held = Squares.FilterByPredicate([](const FWarnSquare& Square) { return Square.Cell.X != MIN_int32; }).Num();
            TestTrue(FString::Printf(TEXT("%s there is a table (%d squares)"), When, Held), Host->IsShown() && Squares.ContainsByPredicate(
                [](const FWarnSquare& Square) { return Square.Number < 1.6f; }));
        };

        Console->Set(1);
        IsIdle(TEXT("With nobody near"));
        TestEqual(TEXT("The first frames alone prepared both draws"), Host->GetView() ? Host->GetView()->WarmFrames() : -1, 2);
        Host->Stage.Feet = Start;
        IsAtWork(TEXT("With a pursuer beside the player"));
        Console->Set(0);
        IsIdle(TEXT("With the switch at 0"));
        Console->Set(1);
        IsAtWork(TEXT("With the switch on again"));
        Host->Stage.Feet.Reset();
        IsIdle(TEXT("After it has gone"));
        return true;
    }));
    return true;
}

#endif
