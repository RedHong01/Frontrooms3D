#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsStructuresSP1WallBoxes.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstance.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Art = FrontRoomsStructuresSP1WallBoxes;
    namespace Gallery = FrontRoomsStructuresGallery;
    constexpr int32 LampFramePixels = 192;
    const int32 ShotIndices[] = {4, 8};
    // Independently sampled original SP1 wall-box positions in the main hall and west connector.
    const FVector ExpectedNewAt[] = {FVector(450., -1034.99755859375, 540.000057220459), FVector(600., -1934.99755859375, 399.999976158142)};
    const FVector ExpectedTodayAt[] = {FVector(450., -1020.99609375, 528.999996185303), FVector(600., -1920.99609375, 389.000010490417)};

    struct FSpotState
    {
        FTransform World;
        FColor Color;
        float Intensity, Radius, Inner, Outer;
        bool bVisible, bShadows;

        bool EqualShape(const FSpotState& Other) const
        {
            return World.Equals(Other.World, .001) && Radius==Other.Radius && Inner==Other.Inner &&
                Outer==Other.Outer && bShadows==Other.bShadows;
        }
    };

    struct FWallBoxFrame
    {
        TArray<FLinearColor> BaseColor;
        TBitArray<> FixturePixels;
    };

    bool Render(UWorld& World, const FVector& At, const FVector& Out, UPrimitiveComponent& Body,
        UPrimitiveComponent& Lens, FWallBoxFrame& Frame)
    {
        auto* Camera = World.SpawnActor<AActor>();
        if (!Camera) return false;
        ON_SCOPE_EXIT { Camera->Destroy(); };
        auto* Capture = NewObject<USceneCaptureComponent2D>(Camera);
        Camera->AddInstanceComponent(Capture);
        Camera->SetRootComponent(Capture);
        const FVector Eye = At + Out * 112. + FVector::UpVector * 36.;
        Capture->SetWorldLocationAndRotation(Eye, (At + Out * 14. - Eye).Rotation());
        Capture->FOVAngle = 45.f;
        Capture->CaptureSource = SCS_BaseColor;
        Capture->ShowFlags.SetAntiAliasing(false);
        Capture->ShowFlags.SetScreenPercentage(false);
        Capture->ShowFlags.SetPostProcessing(false);
        Capture->bCaptureEveryFrame = false;
        Capture->bCaptureOnMovement = false;
        Capture->bAlwaysPersistRenderingState = true;
        Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
        Capture->TextureTarget->InitCustomFormat(LampFramePixels, LampFramePixels, PF_FloatRGBA, true);
        Capture->TextureTarget->UpdateResourceImmediate(true);
        Capture->RegisterComponent();
        auto* Resource = Capture->TextureTarget->GameThread_GetRenderTargetResource();
        if (!Resource) return false;
        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        const auto Read = [&](TArray<FLinearColor>& Pixels)
        {
            for (int32 Step=0; Step<7; ++Step)
            {
                Capture->CaptureScene();
                if (!Resource->ReadLinearColorPixels(Pixels, Flags)) return false;
            }
            return Pixels.Num()==LampFramePixels*LampFramePixels;
        };
        if (!Read(Frame.BaseColor)) return false;

        // Both variants use the same projection. Actual depth from the two registered draw parts
        // supplies their silhouette, including the original housing where it reaches the frame edge.
        Capture->CaptureSource = SCS_SceneDepth;
        Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
        Capture->ShowOnlyComponent(&Body);
        Capture->ShowOnlyComponent(&Lens);
        TArray<FLinearColor> Depth;
        if (!Read(Depth)) return false;
        Frame.FixturePixels.Init(false, Depth.Num());
        for (int32 Pixel=0; Pixel<Depth.Num(); ++Pixel)
            Frame.FixturePixels[Pixel] = FMath::IsFinite(Depth[Pixel].R) && Depth[Pixel].R>1.f && Depth[Pixel].R<250.f;
        return true;
    }

    bool Store(int32 Shot, bool bToday, const TArray<FLinearColor>& Pixels)
    {
        FString Folder;
        if (!FParse::Value(FCommandLine::Get(), TEXT("SP1WallBoxesPngFolder="), Folder)) return true;
        IFileManager::Get().MakeDirectory(*Folder, true);
        TArray64<FColor> Image;
        for (const FLinearColor& Pixel : Pixels)
        {
            FColor Color = Pixel.ToFColor(true);
            Color.A = 255;
            Image.Add(Color);
        }
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(LampFramePixels, LampFramePixels, Image, Png);
        return FFileHelper::SaveArrayToFile(Png, *(Folder/FString::Printf(TEXT("%s-%s.png"),
            Shot==0 ? TEXT("main-hall") : TEXT("connector"), bToday ? TEXT("today") : TEXT("new"))));
    }

    class FSP1WallBoxPlay final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds()+95.;
        uint64 ReadyFrame = 0;
        bool bToday = false;
        bool bWaited = false;
        TMap<const USpotLightComponent*, FSpotState> OriginalSpots;
        FWallBoxFrame NewFrames[UE_ARRAY_COUNT(ShotIndices)];

        bool LightingUnchanged(AActor& Site)
        {
            TInlineComponentArray<USpotLightComponent*> Lights(&Site);
            TMap<const USpotLightComponent*, FSpotState> Current;
            for (const auto* Light : Lights)
                if (Light->GetFName().ToString().StartsWith(TEXT("SP1SourceEmitter")))
                    Current.Add(Light, {Light->GetComponentTransform(), Light->LightColor,
                        Light->Intensity, Light->AttenuationRadius, Light->InnerConeAngle, Light->OuterConeAngle,
                        Light->GetVisibleFlag(), Light->CastShadows != 0});
            if (!Test.TestEqual(TEXT("All 26 previous SP1 spots and the nine restored grid emitters remain registered"), Current.Num(), 35)) return false;
            if (!bToday)
            {
                OriginalSpots = MoveTemp(Current);
                return true;
            }
            bool bSame = Current.Num()==OriginalSpots.Num();
            for (const auto& Pair : Current)
            {
                const auto* Previous = OriginalSpots.Find(Pair.Key);
                bSame &= Previous && Previous->EqualShape(Pair.Value);
                if (Pair.Key->ComponentHasTag(Art::SpotFamily))
                {
                    const bool bConnector = Pair.Key->ComponentHasTag(TEXT("SP1WallBox8")) ||
                        Pair.Key->ComponentHasTag(TEXT("SP1WallBox9"));
                    const FColor Stock = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(.9f,.97f,1.f)).ToFColor(false);
                    bSame &= Pair.Value.Color == Stock && Pair.Value.bVisible &&
                        FMath::IsNearlyEqual(Pair.Value.Intensity, (bConnector ? 4.f : 10.f) * 2.984f);
                }
                else
                {
                    bSame &= Previous && Previous->Color==Pair.Value.Color && Previous->Intensity==Pair.Value.Intensity &&
                        Previous->bVisible==Pair.Value.bVisible;
                }
            }
            return Test.TestTrue(TEXT("Semicolon restores the stock wall emitters and keeps all 26 spotlight shapes"),
                bSame);
        }

        bool CheckDraws(AActor& Site, UWorld& World)
        {
            const FName Names[] = {Art::NewBody, Art::NewLens, Art::TodayBody, Art::TodayLens};
            const FString Meshes[] = {TEXT("ZL_WALLBOX_Housing_L0"), TEXT("ZL_WALLBOX_Lens"), TEXT("Cube"), TEXT("Plane")};
            const FName MaterialNames[] = {TEXT("M_ZL_WALLBOX_Lens"), TEXT("M_TitleLens_ZL_WALLBOX_Lens"),
                TEXT("M_Prop_StainlessSatin"), TEXT("M_Door_LeakCard")};
            UStaticMeshComponent* DrawByIndex[UE_ARRAY_COUNT(Names)][Art::FixtureCount]{};
            TInlineComponentArray<UStaticMeshComponent*> Draws(&Site);
            for (auto* Draw : Draws)
                for (int32 Kind=0; Kind<UE_ARRAY_COUNT(Names); ++Kind)
                {
                    if (!Draw->ComponentHasTag(Names[Kind])) continue;
                    for (int32 Index=0; Index<Art::FixtureCount; ++Index)
                    {
                        if (!Draw->ComponentHasTag(FName(*FString::Printf(TEXT("SP1WallBox%d"), Index)))) continue;
                        if (!Test.TestNull(TEXT("One source identity per SP1 part"), DrawByIndex[Kind][Index])) return false;
                        DrawByIndex[Kind][Index] = Draw;
                    }
                }
            for (int32 Kind=0; Kind<UE_ARRAY_COUNT(Names); ++Kind)
                for (int32 Index=0; Index<Art::FixtureCount; ++Index)
                {
                    auto* Draw = DrawByIndex[Kind][Index];
                    if (!Test.TestNotNull(TEXT("Both variants have every original native visual part"), Draw)) return false;
                    const UStaticMesh* Mesh = ToRawPtr(Draw->GetStaticMesh());
                    const int32 Slot = Kind<2 && Mesh ? Mesh->GetMaterialIndex(TEXT("ZL_WALLBOX_Lens")) : 0;
                    const auto* Material = Slot>=0 ? Draw->GetMaterial(Slot) : nullptr;
                    if (const auto* Instance = Cast<UMaterialInstance>(Material)) Material = Instance->Parent;
                    if (!Test.TestTrue(TEXT("Real mounted mesh, original finish, variant visibility and no added collision or shadow"),
                        Mesh && Mesh->GetName()==Meshes[Kind] && Material && Material->GetFName()==MaterialNames[Kind] &&
                        Draw->IsRegistered() && Draw->GetVisibleFlag()==(bToday==(Kind>=2)) &&
                        Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision && !Draw->CastShadow)) return false;
                }

            for (int32 Shot=0; Shot<UE_ARRAY_COUNT(ShotIndices); ++Shot)
            {
                const auto* Mount = DrawByIndex[0][ShotIndices[Shot]];
                const FVector At = Mount->GetComponentLocation();
                const FVector Out = Mount->GetForwardVector();
                if (!Test.TestTrue(TEXT("The main hall and connector preserve independent original Unity mounting coordinates"),
                    At.Equals(ExpectedNewAt[Shot],.02) && Out.Equals(FVector::RightVector,.001) &&
                    DrawByIndex[2][ShotIndices[Shot]]->GetComponentLocation().Equals(ExpectedTodayAt[Shot],.02))) return false;
                const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsSP1WallBoxFace),false);
                FHitResult Hit;
                if (!Test.TestTrue(TEXT("A wall behind the actual main court or connector kit remains solid at the authored normal"),
                    World.LineTraceSingleByChannel(Hit, At + Out * 65., At - Out * 35., ECC_Pawn, Query) &&
                    Hit.GetActor()==&Site && FVector::DotProduct(Hit.ImpactNormal, Out)>.9 &&
                    FVector::Dist(At, Hit.ImpactPoint)<18.)) return false;

                if (!GDynamicRHI || RHIGetInterfaceType()!=ERHIInterfaceType::D3D12) continue;
                FWallBoxFrame Frame;
                const int32 Kind = bToday ? 2 : 0;
                const int32 Index = ShotIndices[Shot];
                if (!Test.TestTrue(TEXT("The real scene renders the selected fixture at its wall"),
                    Render(World, At, Out, *DrawByIndex[Kind][Index], *DrawByIndex[Kind+1][Index], Frame) &&
                    Store(Shot, bToday, Frame.BaseColor))) return false;
                const int32 FixtureCoverage = Frame.FixturePixels.CountSetBits();
                if (!Test.TestTrue(FString::Printf(TEXT("Native depth contains the actual %s lamp silhouette (%d pixels)"),
                    bToday ? TEXT("TODAY") : TEXT("NEW"), FixtureCoverage), FixtureCoverage>250)) return false;
                if (!bToday) NewFrames[Shot] = MoveTemp(Frame);
                else
                {
                    const auto& Original = NewFrames[Shot];
                    int32 Changed = 0, Outside = 0, Background = 0, Silhouette = 0;
                    for (int32 Pixel=0; Pixel<Frame.BaseColor.Num(); ++Pixel)
                    {
                        const bool bNewPart = Original.FixturePixels[Pixel];
                        const bool bTodayPart = Frame.FixturePixels[Pixel];
                        const bool bFixture = bNewPart || bTodayPart;
                        Background += !bFixture;
                        Silhouette += bNewPart != bTodayPart;
                        const auto Delta = Original.BaseColor[Pixel] - Frame.BaseColor[Pixel];
                        if (FMath::Max3(FMath::Abs(Delta.R), FMath::Abs(Delta.G), FMath::Abs(Delta.B))<.02f) continue;
                        if (bFixture) ++Changed;
                        else ++Outside;
                    }
                    const FString Claim = FString::Printf(
                        TEXT("Variant changes the original %s lamp raster (%d silhouette, %d color, %d outside of %d background)"),
                        Shot==0 ? TEXT("main hall") : TEXT("connector"), Silhouette, Changed, Outside, Background);
                    if (!Test.TestTrue(Claim, Silhouette>100 && Changed>100 && Background>250 && Outside<30)) return false;
                }
            }
            return true;
        }

    public:
        explicit FSP1WallBoxPlay(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(TEXT("SP1 wall-box visual test did not finish the actual gallery variant switch."));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Mode || !Player || !Player->GetPawn<AFrontRoomsStructuresSP1Walker>() || !Viewport->Viewport) return false;
            if (!bWaited)
            {
                if (!Test.TestTrue(TEXT("Start the actual SP1 gallery in NEW"),
                    World->URL.HasOption(TEXT("StructuresGallery")) && !Gallery::AssetsToday(*World))) return true;
                bWaited = true;
                ReadyFrame=GFrameCounter+12;
                return false;
            }
            if (GFrameCounter<ReadyFrame) return false;
            if (!Test.TestEqual(TEXT("Real semicolon selects TODAY"), Gallery::AssetsToday(*World), bToday)) return true;
            const auto Shell = Mode->GetScene().Shell();
            auto* Draw = Shell.IsEmpty() ? nullptr : Shell[0].Lods[0].Get();
            if (!Test.TestNotNull(TEXT("Use the actual SP1 district"), Draw)) return true;
            if (!LightingUnchanged(*Draw->GetOwner()) || !CheckDraws(*Draw->GetOwner(), *World)) return true;
            if (bToday) return true;
            for (const auto Event : {IE_Pressed, IE_Released})
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport, FInputDeviceId::CreateFromInternalId(0),
                    EKeys::Semicolon, Event, FPlatformTime::Cycles64()));
            ReadyFrame=GFrameCounter+10;
            bToday = true;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1WallBoxesPlayTest, "FrontRooms.Structures.SP1.WallBoxes.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1WallBoxesPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1WallBoxPlay(*this));
    return true;
}

#endif
