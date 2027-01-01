#include "FrontRoomsPropUse.h"
#include "FrontRoomsDrySurfaceDetailShader.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPrintMaterialState.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "StaticMeshSceneProxyDesc.h"

namespace
{
    constexpr int32 FinishSide = 256;
    constexpr double FinishDistance = 160.;

    /** One look at a finish: a component, the point in the middle of the picture and the centimetres across it. */
    struct FFinishShot
    {
        UStaticMeshComponent* Mesh = nullptr;
        FVector Aim = FVector::ZeroVector;
        FRotator View = FRotator::ZeroRotator;
        double Width = 10.;
        bool bNormal = false;
        TArray<FLinearColor> Pixels;

        /** Mean of the pixels in a part of the picture, both ways from 0 (left, top) to 1. */
        FLinearColor Mean(double Left, double Right, double Top, double Bottom) const
        {
            FLinearColor Sum = FLinearColor::Transparent;
            int32 Count = 0;
            for (int32 Y = FMath::CeilToInt32(Top * FinishSide); Y < FMath::FloorToInt32(Bottom * FinishSide); ++Y)
                for (int32 X = FMath::CeilToInt32(Left * FinishSide); X < FMath::FloorToInt32(Right * FinishSide); ++X, ++Count)
                    Sum += Pixels[Y * FinishSide + X];
            return Count ? Sum / Count : Sum;
        }

        double Light(double Left, double Right, double Top, double Bottom) const
        {
            return Mean(Left, Right, Top, Bottom).GetLuminance();
        }
    };

    class FReadFinishes final : public IAutomationLatentCommand
    {
    public:
        FReadFinishes(FAutomationTestBase& Test, UWorld& World, USceneCaptureComponent2D& Capture, TArray<FFinishShot> Shots,
            TFunction<void(FAutomationTestBase&, const TArray<FFinishShot>&)> Judge)
            : Test(Test), World(World), Capture(Capture), Shots(MoveTemp(Shots)), Judge(MoveTemp(Judge)) {}

        ~FReadFinishes() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            FFinishShot& Shot = Shots[Index];
            if (Frames++ == 0)
            {
                Capture.ClearShowOnlyComponents();
                Capture.ShowOnlyComponent(Shot.Mesh);
                Capture.SetWorldLocationAndRotation(Shot.Aim - Shot.View.Vector() * FinishDistance, Shot.View);
                Capture.FOVAngle = FMath::RadiansToDegrees(2. * FMath::Atan(Shot.Width * .5 / FinishDistance));
                Capture.CaptureSource = Shot.bNormal ? SCS_Normal : SCS_BaseColor;
                Deadline = FPlatformTime::Seconds() + 12.;
                return false;
            }
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Shot.Mesh->GetSceneProxy() || FStaticMeshSceneProxyDesc(Shot.Mesh).UsePSOPrecacheFallbackMaterial())
            {
                if (FPlatformTime::Seconds() < Deadline) return false;
                Test.AddError(FString::Printf(TEXT("Finish %d never drew with its own material."), Index));
                return true;
            }
            Capture.CaptureScene();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            TArray<FLinearColor> Pixels;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestTrue(TEXT("The finish has a readable buffer"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == FinishSide * FinishSide)) return true;

            double Drift = 1.;
            if (Shot.Pixels.Num() == Pixels.Num())
            {
                Drift = 0.;
                for (int32 Pixel = 0; Pixel < Pixels.Num(); ++Pixel)
                    Drift += FMath::Abs(Pixels[Pixel].R - Shot.Pixels[Pixel].R) + FMath::Abs(Pixels[Pixel].G - Shot.Pixels[Pixel].G);
                Drift /= Pixels.Num();
            }
            Shot.Pixels = MoveTemp(Pixels);
            if (Drift > .0001 || Frames < 5)
            {
                if (Frames < 40) return false;
                Test.AddError(FString::Printf(TEXT("Finish %d did not settle (drift %.6f)."), Index, Drift));
                return true;
            }
            Frames = 0;
            if (++Index < Shots.Num()) return false;
            Judge(Test, Shots);
            return true;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        TArray<FFinishShot> Shots;
        TFunction<void(FAutomationTestBase&, const TArray<FFinishShot>&)> Judge;
        double Deadline = 0.;
        int32 Index = 0;
        int32 Frames = 0;
    };

    struct FFinishStage
    {
        UWorld* World = nullptr;
        AActor* Owner = nullptr;
        USceneCaptureComponent2D* Capture = nullptr;

        FFinishStage()
        {
            World = UWorld::CreateWorld(EWorldType::Game, false);
            GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
            Owner = World->SpawnActor<AActor>();
            auto* Root = NewObject<USceneComponent>(Owner);
            Owner->SetRootComponent(Root);
            Root->RegisterComponent();
            Capture = NewObject<USceneCaptureComponent2D>(Owner);
            Owner->AddInstanceComponent(Capture);
            Capture->SetupAttachment(Root);
            Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
            Capture->bCaptureEveryFrame = false;
            Capture->bCaptureOnMovement = false;
            Capture->bAlwaysPersistRenderingState = true;
            Capture->ShowFlags.SetAntiAliasing(false);
            Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
            Capture->TextureTarget->InitCustomFormat(FinishSide, FinishSide, PF_FloatRGBA, true);
            Capture->TextureTarget->ClearColor = FLinearColor::Black;
            Capture->TextureTarget->UpdateResourceImmediate(true);
            Capture->RegisterComponent();
        }

        template<class T = UStaticMeshComponent>
        T* Add(UStaticMesh& Mesh, int32 Slot, UMaterialInterface& Surface, const FTransform& Place) const
        {
            auto* Component = NewObject<T>(Owner);
            Owner->AddInstanceComponent(Component);
            Component->SetupAttachment(Owner->GetRootComponent());
            Component->SetStaticMesh(&Mesh);
            Component->SetMaterial(Slot, &Surface);
            Component->SetForcedLodModel(1);
            Component->bDisallowNanite = true;
            Component->SetRelativeTransform(Place);
            Component->RegisterComponent();
            return Component;
        }

        void Close() const
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };

    UMaterialInterface* Finish(const TCHAR* Name)
    {
        return LoadObject<UMaterialInterface>(nullptr,
            *FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name));
    }

    UStaticMesh* EngineCube()
    {
        return LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWallpaperHungSheets, "FrontRooms.Wallpaper.HungSheets",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWallpaperHungSheets::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* Surface = Finish(TEXT("L0_Wallpaper"));
    auto* Cube = EngineCube();
    if (!TestNotNull(TEXT("The authored campaign wallpaper is baked"), Surface) || !TestNotNull(TEXT("The wall has geometry"), Cube) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Surface)) return false;

    const FFinishStage Stage;
    // The state owns the wall's own instance and has to outlive the pictures.
    auto Print = MakeShared<FFrontRoomsPrintMaterialState>();
    auto* Paper = Print->ForSurface(Surface);
    if (!TestNotNull(TEXT("The wallpaper has a drawable instance"), Paper))
    {
        Stage.Close();
        return false;
    }
    auto* Wall = Stage.Add(*Cube, 0, *Paper, FTransform(FQuat::Identity, FVector(150., 0., 150.), FVector(.1, 3., 3.)));

    // A 27 inch roll hangs 0.75 m wide, its first joint at 0.35 of a sheet. This wall counts towards the west.
    const auto Joint = [](int32 Index) { return -(Index + .35) * 75.; };
    constexpr double Width = 12.;
    TArray<FFinishShot> Shots;
    for (const double Y : {Joint(0), Joint(-1), Joint(0) + 37.5})
        for (const bool bNormal : {false, true})
            Shots.Add({Wall, FVector(145., Y, 160.), FRotator::ZeroRotator, Width, bNormal, {}});

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadFinishes>(*this, *Stage.World, *Stage.Capture, MoveTemp(Shots),
        [Print](FAutomationTestBase& Test, const TArray<FFinishShot>& Views)
        {
            struct FColumn { double Depth = 1., Centimetres = 0., Turn = 0.; };
            const auto Darkest = [](const FFinishShot& Colour, const FFinishShot& Normal)
            {
                TArray<double> Columns;
                for (int32 X = 0; X < FinishSide; ++X)
                    Columns.Add(Colour.Light(double(X) / FinishSide, double(X + 1) / FinishSide, .05, .95));
                TArray<double> Sorted = Columns;
                Sorted.Sort();
                const int32 At = Columns.IndexOfByKey(Sorted[0]);
                // The sheets rise to their joint from both sides.
                const auto Lean = [&Normal](double From, double To)
                {
                    return Normal.Mean(.5 + From / Width, .5 + To / Width, .05, .95).G;
                };
                return FColumn{Sorted[0] / Sorted[Sorted.Num() / 2], ((At + .5) / FinishSide - .5) * Width, Lean(.1, .4) - Lean(-.4, -.1)};
            };
            const FColumn First = Darkest(Views[0], Views[1]), Second = Darkest(Views[2], Views[3]), Between = Darkest(Views[4], Views[5]);
            Test.AddInfo(FString::Printf(TEXT("Darkest column against the median: joint %.3f at %.2f cm, next joint %.3f at %.2f cm, mid sheet %.3f. Turn across it: %.3f, %.3f, %.3f."),
                First.Depth, First.Centimetres, Second.Depth, Second.Centimetres, Between.Depth, First.Turn, Second.Turn, Between.Turn));
            for (const FColumn& Seam : {First, Second})
            {
                Test.TestTrue(TEXT("Every sheet ends in a dark hairline at its joint"), Seam.Depth < .8 && Seam.Depth < Between.Depth - .1);
                Test.TestTrue(TEXT("The hairline lies on the joint"), FMath::Abs(Seam.Centimetres) < .25);
                Test.TestTrue(TEXT("The paper rises to the joint from both sides"), FMath::Abs(Seam.Turn) > FMath::Abs(Between.Turn) + .02);
            }
        }));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeFinishes, "FrontRooms.Materials.OfficeFinishes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeFinishes::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* Panel = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_CubiclePanel/Kit_CubiclePanel_Kit_CubiclePanel_LOD0.Kit_CubiclePanel_Kit_CubiclePanel_LOD0"));
    auto* Cube = EngineCube();
    auto* Fabric = Finish(TEXT("Prop_FabricCubicle"));
    auto* Vinyl = Finish(TEXT("Cove_Base"));
    auto* Chrome = Finish(TEXT("Prop_Chrome"));
    if (!TestTrue(TEXT("The cubicle panel, its cloth, the wall base and the chrome are imported"),
        Panel && Cube && Fabric && Vinyl && Chrome)) return false;
    const int32 Slot = Panel->GetStaticMaterials().IndexOfByPredicate([Fabric](const FStaticMaterial& Record)
    {
        const auto* Worn = Record.MaterialInterface.Get();
        return Worn && (Worn->GetMaterial() == Fabric->GetMaterial() || Worn->GetName() == Fabric->GetName() + FrontRoomsPropUse::Suffix);
    });
    if (!TestTrue(TEXT("The panel wears the cubicle cloth"), Slot != INDEX_NONE) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Fabric) || !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Vinyl) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Chrome)) return false;

    const FFinishStage Stage;
    const auto Plain = [&Stage](UMaterialInterface& Surface)
    {
        auto* Result = UMaterialInstanceDynamic::Create(&Surface, Stage.Owner);
        Result->SetScalarParameterValue(FrontRoomsDrySurfaceDetail::EnabledParameter, 0.f);
        return Result;
    };

    // Four panels of one batch, each its own dye lot, and the same batch without the finish.
    constexpr int32 Panels = 4;
    const FBox Bounds = Panel->GetBoundingBox();
    const bool bFaceAlongX = Bounds.GetSize().X < Bounds.GetSize().Y;
    const FVector Outward = bFaceAlongX ? FVector::ForwardVector : FVector::RightVector;
    const FVector Along = bFaceAlongX ? FVector::RightVector : FVector::ForwardVector;
    const auto PanelAt = [](int32 Index) { return FVector(Index * 415., Index * 730., 0.); };
    UInstancedStaticMeshComponent* Batches[2] = {};
    for (int32 Batch = 0; Batch < 2; ++Batch)
    {
        auto* Component = Stage.Add<UInstancedStaticMeshComponent>(*Panel, Slot, Batch ? *Fabric : *Plain(*Fabric), FTransform::Identity);
        for (int32 Index = 0; Index < Panels; ++Index) Component->AddInstance(FTransform(PanelAt(Index)));
        Batches[Batch] = Component;
    }
    const FVector Face = Bounds.GetCenter() + Outward * (Bounds.GetExtent() | Outward);
    TArray<FFinishShot> Shots;
    for (int32 Index = 0; Index < Panels; ++Index)
        for (UInstancedStaticMeshComponent* Batch : Batches)
            Shots.Add({Batch, PanelAt(Index) + Face, (-Outward).Rotation(), 20., false, {}});
    const int32 Grazing = Shots.Num();
    // 15 degrees off the cloth.
    const FRotator Skimming = (-(Outward * .2588 + Along * .9659)).Rotation();
    for (UInstancedStaticMeshComponent* Batch : Batches) Shots.Add({Batch, Face, Skimming, 5., false, {}});

    // Ten centimetres of the wall base on the floor, seen from the front: 12 cm of picture, the floor 1 cm above its lower edge.
    const int32 Base = Shots.Num();
    const FTransform Strip(FQuat::Identity, FVector(0., -900., 5.), FVector(1., 1., .1));
    auto* Worn = Stage.Add(*Cube, 0, *Vinyl, Strip);
    auto* Bare = Stage.Add(*Cube, 0, *Plain(*Vinyl), Strip);
    for (const bool bNormal : {false, true})
        for (UStaticMeshComponent* Mesh : {Bare, Worn})
            Shots.Add({Mesh, FVector(50., -900., 5.), FRotator(0., 180., 0.), 12., bNormal, {}});

    // A metre of bare metal, one whole repeat of its scratches in the picture.
    const int32 Metal = Shots.Num();
    const FTransform Block(FQuat::Identity, FVector(0., 900., 50.), FVector::OneVector);
    auto* Handled = Stage.Add(*Cube, 0, *Chrome, Block);
    auto* Factory = Stage.Add(*Cube, 0, *Plain(*Chrome), Block);
    for (const bool bNormal : {false, true})
        for (UStaticMeshComponent* Mesh : {Factory, Handled})
            Shots.Add({Mesh, FVector(50., 900., 50.), FRotator(0., 180., 0.), 50., bNormal, {}});

    FAutomationTestFramework::Get().EnqueueLatentCommand(MakeShared<FReadFinishes>(*this, *Stage.World, *Stage.Capture, MoveTemp(Shots),
        [Grazing, Base, Metal](FAutomationTestBase& Test, const TArray<FFinishShot>& Views)
        {
            const auto Ratio = [&Views](int32 First) { return Views[First + 1].Light(.1, .9, .1, .9) / Views[First].Light(.1, .9, .1, .9); };
            double Low = 10., High = 0.;
            FString Lots;
            for (int32 Index = 0; Index < Panels; ++Index)
            {
                const double Lot = Ratio(Index * 2);
                Low = FMath::Min(Low, Lot);
                High = FMath::Max(High, Lot);
                Lots += FString::Printf(TEXT(" %.4f"), Lot);
            }
            const double Rim = Ratio(Grazing) / Ratio(0);
            // How far the brightness of single points strays from the picture's mean, without the threads of the photo itself.
            const auto Heather = [&Views](int32 First)
            {
                double Sum = 0., Square = 0.;
                for (int32 Pixel = 0; Pixel < FinishSide * FinishSide; ++Pixel)
                {
                    const double Point = Views[First + 1].Pixels[Pixel].GetLuminance() / FMath::Max(Views[First].Pixels[Pixel].GetLuminance(), 1.e-4f);
                    Sum += Point;
                    Square += Point * Point;
                }
                const double Count = FinishSide * FinishSide, Mean = Sum / Count;
                return FMath::Sqrt(FMath::Max(Square / Count - Mean * Mean, 0.)) / Mean;
            };
            const double Yarn = Heather(0);
            Test.AddInfo(FString::Printf(TEXT("Dye lots of four panels:%s. Skimming view against facing view: %.3f. Heathered yarn: %.4f."), *Lots, Rim, Yarn));
            Test.TestTrue(TEXT("Panels of one batch come from different dye lots"), High - Low > .01);
            Test.TestTrue(TEXT("No lot strays far from the cloth"), Low > .8 && High < 1.2);
            Test.TestTrue(TEXT("Cloth shows its soft rim at a grazing view"), Rim > 1.2 && Rim < 2.6);
            Test.TestTrue(TEXT("The cloth is heathered, not one flat tone"), Yarn > .01 && Yarn < .08);

            // Heights in centimetres to parts of the picture, the top row first.
            const auto Part = [](double Height) { return 1. - (Height + 1.) / 12.; };
            const auto Colour = [&](double From, double To)
            {
                return Views[Base + 1].Light(.1, .9, Part(To), Part(From)) / Views[Base].Light(.1, .9, Part(To), Part(From));
            };
            const auto Up = [&](int32 View, double From, double To) { return Views[Base + View].Mean(.1, .9, Part(To), Part(From)).B; };
            const double Foot = Colour(.02, .12), Middle = Colour(3., 7.);
            const double Toe = Up(3, .05, .35), Straight = Up(3, 3., 7.), Before = Up(2, .05, .35);
            Test.AddInfo(FString::Printf(TEXT("Wall base: tone at the floor %.3f, half way up %.3f; normal towards the ceiling at the toe %.3f (plain %.3f), half way up %.3f."),
                Foot, Middle, Toe, Before, Straight));
            Test.TestTrue(TEXT("The base darkens where it meets the floor"), Foot < Middle * .85);
            Test.TestTrue(TEXT("Its toe turns out onto the floor"), Toe > .35 && FMath::Abs(Before) < .1);
            Test.TestTrue(TEXT("The strip above the toe stays upright"), FMath::Abs(Straight) < .1);

            const double Tone = Views[Metal + 1].Light(0., 1., 0., 1.) / Views[Metal].Light(0., 1., 0., 1.);
            const FLinearColor Tilt = Views[Metal + 3].Mean(0., 1., 0., 1.) - Views[Metal + 2].Mean(0., 1., 0., 1.);
            double Scratches = 0.;
            for (int32 Pixel = 0; Pixel < FinishSide * FinishSide; ++Pixel)
            {
                const FLinearColor Turn = Views[Metal + 3].Pixels[Pixel] - Views[Metal + 2].Pixels[Pixel];
                Scratches += FMath::Sqrt(FMath::Square(Turn.G) + FMath::Square(Turn.B)) / (FinishSide * FinishSide);
            }
            Test.AddInfo(FString::Printf(TEXT("Bare metal: tone %.4f of the plain one, mean tilt %.5f, mean scratch %.5f."),
                Tone, FMath::Max(FMath::Abs(Tilt.G), FMath::Abs(Tilt.B)), Scratches));
            Test.TestTrue(TEXT("Handled metal keeps its average colour and direction"), FMath::Abs(Tone - 1.) < .01 &&
                FMath::Abs(Tilt.G) < .003 && FMath::Abs(Tilt.B) < .003);
            // At two millimetres a pixel the map's own slopes average 0.0022. A lost map leaves nothing at all.
            Test.TestTrue(TEXT("Handled metal shows scratches"), Scratches > .0011);
        }));
    return true;
}

#endif
