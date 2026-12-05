#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsPlacardPhosphor.h"
#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/PrimitiveComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using namespace frontrooms::migration;
    using namespace FrontRoomsPlacardPhosphor;
    constexpr int32 Resolution = 512;
    constexpr float Step = 1.f / 60.f;

    class FPlacardReadback final : public IAutomationLatentCommand
    {
    public:
        FPlacardReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            FFrontRoomsStationEnvironment&& InStation)
            : Test(InTest), World(InWorld), Capture(InCapture), Station(MoveTemp(InStation)) {}

        ~FPlacardReadback() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < NextFrame) return false;
            if (Warmup == 0) Configure();

            World.Tick(LEVELTICK_All, Step);
            Capture.CaptureScene();
            auto* Output = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read actual evacuation sheet in linear HDR"),
                Output && Output->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == Resolution * Resolution))
                return true;
            NextFrame = GFrameCounter + 1;
            if (++Warmup <= 5) return false;
            Warmup = 0;
            Images[Pass++] = MoveTemp(Pixels);
            if (Pass < UE_ARRAY_COUNT(Images)) return false;
            Verify();
            return true;
        }

    private:
        void Configure()
        {
            auto& State = Station.PlacardGlow;
            const FIntPoint OwnCell = State.GetCell();
            const auto Advance = [&State, OwnCell](float Level, bool bBuilt, bool bCaught)
            {
                State.Tick([=](FIntPoint Cell) -> FSample
                {
                    return {bBuilt, ModuleLamp::Steady, Cell == OwnCell ? Level : .97f};
                }, false, bCaught, Step);
            };

            if (Pass == 0)
            {
                State.SelectStationSheet(true);
                for (int32 Frame = 0; Frame < 120; ++Frame) Advance(.98f, true, false);
                Test.TestEqual(TEXT("Logical steady light keeps the mounted ink dark with no direct lights in the scene"),
                    State.GetShown(), 0.f);
            }
            else if (Pass == 1)
            {
                for (int32 Frame = 0; Frame < 90; ++Frame) Advance(0.f, true, false);
                Test.TestTrue(TEXT("The ink charges from the adjacent four cells and becomes bright during a logical blackout"),
                    State.GetShown() > .6f);
            }
            else if (Pass == 2)
            {
                const float Before = State.GetShown();
                for (int32 Frame = 0; Frame < 120; ++Frame) Advance(.98f, Frame > 30, Frame > 30);
                Test.TestEqual(TEXT("An unloaded chunk and Relay catch hold the mounted ink's exact last brightness"),
                    State.GetShown(), Before);
            }
            else if (Pass == 3)
                State.SelectStationSheet(false);
            else
            {
                Capture.CaptureSource = ESceneCaptureSource::SCS_BaseColor;
                State.SelectStationSheet(Pass == 4);
            }
        }

        void Verify()
        {
            int32 Active = 0, Black = 0, ChangedInk = 0, ChangedPrint = 0;
            FIntRect InkRegion(Resolution, Resolution, 0, 0);
            float Peak = 0.f, WorstFreeze = 0.f;
            for (int32 I = 0; I < Images[0].Num(); ++I)
            {
                const auto Delta = Images[1][I] - Images[0][I];
                const auto Freeze = Images[2][I] - Images[1][I];
                const auto Ink = Images[3][I] - Images[2][I];
                const auto Print = Images[5][I] - Images[4][I];
                Peak = FMath::Max(Peak, Delta.G);
                WorstFreeze = FMath::Max(WorstFreeze, FVector3f(Freeze.R, Freeze.G, Freeze.B).GetAbsMax());
                const bool bInk = Delta.G > .01f && Delta.G > Delta.R && Delta.R > Delta.B;
                Active += bInk ? 1 : 0;
                Black += FVector3f(Delta.R, Delta.G, Delta.B).GetAbsMax() < .0005f ? 1 : 0;
                if (FVector3f(Ink.R, Ink.G, Ink.B).GetAbsMax() > .01f)
                {
                    const FIntPoint At(I % Resolution, I / Resolution);
                    InkRegion.Min = InkRegion.Min.ComponentMin(At);
                    InkRegion.Max = InkRegion.Max.ComponentMax(At + FIntPoint(1, 1));
                    ++ChangedInk;
                }
                ChangedPrint += FVector3f(Print.R, Print.G, Print.B).GetAbsMax() > .01f ? 1 : 0;
            }
            Test.AddInfo(FString::Printf(TEXT("Actual placard: %d green overprint, %d unchanged, peak %.6f, frozen maximum %.6f, switch E %d in %dx%d, switch A %d."),
                Active, Black, Peak, WorstFreeze, ChangedInk, InkRegion.Width(), InkRegion.Height(), ChangedPrint));
            Test.TestTrue(TEXT("The original emission mask adds yellow-green light only to the authored overprint"),
                Active > 70 && Black > 800 && Peak >= .025f);
            Test.TestTrue(TEXT("Freeze keeps the rendered ink pixels stable"), WorstFreeze < .001f);
            // The source E variants differ in one 134 x 81 texel label high on the sheet.
            // The two A variants also change several separate printed regions.
            Test.TestTrue(TEXT("The no-lock E mask changes the localized label with the original optical threshold"),
                ChangedInk > 60 && InkRegion.Width() > 2 && InkRegion.Height() > 2 &&
                InkRegion.Width() < Resolution / 6 && InkRegion.Height() < Resolution / 6);
            Test.TestTrue(TEXT("The no-lock variant switches the actual diffuse print independently of glow"),
                ChangedPrint > 600 && ChangedPrint > ChangedInk * 2);
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        FFrontRoomsStationEnvironment Station;
        TArray<FLinearColor> Images[6];
        uint64 NextFrame = 0;
        int32 Warmup = 0;
        int32 Pass = 0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationPlacardTimeline, "FrontRooms.Station.PlacardTimeline",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationPlacardTimeline::RunTest(const FString&)
{
    FString Path;
    if (!FParse::Value(FCommandLine::Get(), TEXT("StationPhosphorOracle="), Path))
    {
        AddInfo(TEXT("Supply the actual Unity trace with -StationPhosphorOracle for pinned source numeric comparison."));
        return true;
    }

    FString Json;
    TSharedPtr<FJsonObject> Data;
    if (!TestTrue(TEXT("Load the original Unity sampling result"), FFileHelper::LoadFileToString(Json, *Path) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Data) && Data.IsValid())) return false;
    TestEqual(TEXT("Reference editor version"), Data->GetStringField(TEXT("unityVersion")), FString(TEXT("6000.6.3f1")));
    TestEqual(TEXT("Reference source snapshot"), Data->GetStringField(TEXT("source")), FString(TEXT("ba1e6b10")));
    const auto& Records = Data->GetArrayField(TEXT("timelines"));
    TestEqual(TEXT("Three reference waveforms and seven authored time samples each"), Records.Num(), 21);
    const auto& Masks = Data->GetArrayField(TEXT("masks"));
    TestEqual(TEXT("The actual original captures include both sheet emission masks"), Masks.Num(), 2);
    for (const auto& Value : Masks)
    {
        const auto Mask = Value->AsObject();
        if (!Mask) return false;
        TestTrue(TEXT("The Unity source texture has deliberately inked and clear texels"),
            Mask->GetNumberField(TEXT("active")) > 100. && Mask->GetNumberField(TEXT("dark")) > 100. &&
            Mask->GetNumberField(TEXT("peak")) >= .5);
    }

    int32 Verified = 0;
    for (const auto Profile : {TEXT("steady"), TEXT("calm-failing"), TEXT("stutter")})
    {
        const bool bCalm = FCString::Strcmp(Profile, TEXT("calm-failing")) == 0;
        const ModuleLamp Mode = bCalm ? ModuleLamp::Failing
            : FCString::Strcmp(Profile, TEXT("stutter")) == 0 ? ModuleLamp::Stutter : ModuleLamp::Steady;
        placard::Phosphor Ink;
        int32 Frame = 0;
        for (const auto& Value : Records)
        {
            const auto Record = Value->AsObject();
            if (!Record || Record->GetStringField(TEXT("profile")) != Profile) continue;
            const int32 Target = Record->GetIntegerField(TEXT("tick"));
            if (!TestTrue(TEXT("Source sample frames are ordered"), Target > Frame && Target <= 1080)) return false;
            while (Frame < Target)
            {
                const int32 I = ++Frame;
                const float Own = I <= 120 || (I > 360 && I <= 540) ? .98f : .01f;
                Ink.Tick(Own, {0.f, I <= 360 ? .90f : 0.f, I <= 360 ? .42f : 0.f, 0.f}, Mode, bCalm, Step);
            }
            const FString Context = FString::Printf(TEXT("%s original tick %d"), Profile, Frame);
            TestEqual(*(Context + TEXT(" charge")), Ink.charge, static_cast<float>(Record->GetNumberField(TEXT("charge"))), .00005f);
            TestEqual(*(Context + TEXT(" shown")), Ink.shown, static_cast<float>(Record->GetNumberField(TEXT("shown"))), .00005f);
            TestEqual(*(Context + TEXT(" smoothed")), Ink.smoothed, static_cast<float>(Record->GetNumberField(TEXT("smoothed"))), .00005f);
            ++Verified;
        }
    }
    TestEqual(TEXT("All original Unity references are compared"), Verified, 21);
    return true;
}


IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStationPlacardRender, "FrontRooms.Station.PlacardRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStationPlacardRender::RunTest(const FString&)
{
    if (!FApp::CanEverRender())
    {
        AddInfo(TEXT("Placard optical readback is checked with the rendering RHI."));
        return true;
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The station placard capture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    bool bHandedOff = false;
    ON_SCOPE_EXIT
    {
        if (!bHandedOff)
        {
            World->DestroyWorld(false);
            GEngine->DestroyWorldContext(World);
        }
    };
    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Station fixture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FString Error;
    FFrontRoomsStationEnvironmentData Data;
    FFrontRoomsStationEnvironment Station;
    if (!TestTrue(TEXT("Build the actual registered station dressing and its frame"),
        FFrontRoomsStationEnvironmentData::Load(FFrontRoomsStationEnvironmentData::DefaultPath(), Data, Error) &&
        BuildFrontRoomsStationEnvironment(*Owner, *Root, Data, {}, Station)))
    {
        if (!Error.IsEmpty()) AddError(Error);
        return false;
    }

    auto* Instance = Station.PlacardGlow.GetMaterial();
    if (!TestTrue(TEXT("The imported print mesh owns its private bound phosphor material"),
        Instance && Station.PlacardTarget.IsValid() && FrontRoomsSurfaceReadbackTest::Prepare(*this, *Instance))) return false;

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Capture->SetupAttachment(Root);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->bUpdateOrthoPlanes = true;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetAtmosphere(false);
    Capture->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    Capture->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = false;
    const auto Position = Station.PlacardPose.GetLocation();
    const auto Facing = Station.PlacardPose.GetRotation().GetForwardVector();
    const auto Extent = Station.PlacardTarget->Bounds.BoxExtent;
    Capture->OrthoWidth = static_cast<float>(FMath::Max3(Extent.X, Extent.Y, Extent.Z) * 2.4);
    Capture->SetWorldLocationAndRotation(Position + Facing * 100., (-Facing).Rotation());
    int32 PrintMeshes = 0;
    for (const auto& Part : Station.Components)
        if (auto* Mesh = Cast<UStaticMeshComponent>(Part.Get()); Mesh && Mesh->GetMaterials().Contains(Instance))
        {
            Capture->ShowOnlyComponent(Mesh);
            ++PrintMeshes;
        }
    if (!TestTrue(TEXT("Render only the actual frame mesh subset carrying the bound ink shader"), PrintMeshes > 0)) return false;

    auto* Output = NewObject<UTextureRenderTarget2D>(Capture);
    Output->InitCustomFormat(Resolution, Resolution, PF_FloatRGBA, true);
    Output->ClearColor = FLinearColor::Black;
    Output->UpdateResourceImmediate(true);
    Capture->TextureTarget = Output;
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FPlacardReadback>(*this, *World, *Capture, MoveTemp(Station)));
    bHandedOff = true;
    return true;
}

#endif
