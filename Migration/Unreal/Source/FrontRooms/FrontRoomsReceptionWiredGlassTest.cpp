#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "TextureResource.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsReceptionWiredGlassTest, "FrontRooms.Reception.WiredGlass",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsReceptionWiredGlassTest::RunTest(const FString&)
{
    using namespace frontrooms::migration::reception_door;
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Create an isolated DX12 door test"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT { World->DestroyWorld(false); GEngine->DestroyWorldContext(World); };

    auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>();
    if (!TestNotNull(TEXT("Spawn the actual A8 reception door"), Door)) return false;
    Door->InitializeDoor({FIntPoint(0, 0), true}, nullptr, FFrontRoomsStreamedDoorRest{},
        EFrontRoomsDoorFinish::Reception, TallTopCm, Face::S);
    Door->SetOpeningLock(true, true);
    auto* Leaf = Cast<UStaticMeshComponent>(Door->GetDefaultSubobjectByName(TEXT("LeafMesh")));
    if (!TestNotNull(TEXT("The real steel and lite mesh is mounted"), Leaf)) return false;
    UMaterialInstanceDynamic* Pane = nullptr;
    for (int32 Slot = 0; Slot < Leaf->GetNumMaterials(); ++Slot)
    {
        auto* Original = Leaf->GetMaterial(Slot);
        if (!Original || Original->GetFName() != TEXT("M_Glass_WiredBalanced")) continue;
        if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Original)) return false;
        Pane = Leaf->CreateDynamicMaterialInstance(Slot, Original);
        break;
    }
    if (!TestNotNull(TEXT("The mounted lite contains the actual baked RG7 glass material"), Pane)) return false;
    const FName WireParam(TEXT("TitleGlassWire"));
    FLinearColor Wire;
    if (!TestTrue(TEXT("The source wire profile is connected on the native material"), Pane->GetVectorParameterValue(WireParam, Wire)))
        return false;
    TestTrue(TEXT("Native wire retains actual 1.25cm pitch, 0.46mm wire and source 45-degree angle"),
        FMath::IsNearlyEqual(Wire.R, .0125f, 1.e-7f) && FMath::IsNearlyEqual(Wire.G, .00046f, 1.e-7f)
        && FMath::IsNearlyEqual(Wire.B, UE_PI / 4., 1.e-7));

    auto* Matte = NewObject<UMaterial>(GetTransientPackage());
    Matte->SetShadingModel(MSM_Unlit);
    auto* Constant = NewObject<UMaterialExpressionConstant3Vector>(Matte);
    Constant->Material = Matte;
    Constant->Constant = FLinearColor(.63f, .58f, .56f);
    Matte->GetExpressionCollection().AddExpression(Constant);
    Matte->GetEditorOnlyData()->EmissiveColor.Connect(0, Constant);
    Matte->PostEditChange();
    if (!FrontRoomsSurfaceReadbackTest::Prepare(*this, *Matte)) return false;

    auto* Backdrop = NewObject<UStaticMeshComponent>(Door);
    Backdrop->SetStaticMesh(LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")));
    Backdrop->SetMaterial(0, Matte);
    Backdrop->SetWorldScale3D(FVector(.45, .02, .45));
    Backdrop->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Backdrop->RegisterComponent();

    constexpr int32 Size = 384;
    auto* Capture = NewObject<USceneCaptureComponent2D>(Door);
    Capture->CaptureSource = SCS_FinalColorHDR;
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 13.4f;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyComponent(Leaf);
    Capture->ShowOnlyComponent(Backdrop);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetScreenPercentage(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->bAlwaysPersistRenderingState = true;
    Capture->PostProcessSettings.bOverride_AutoExposureMethod = true;
    Capture->PostProcessSettings.AutoExposureMethod = AEM_Manual;
    Capture->PostProcessSettings.bOverride_AutoExposureApplyPhysicalCameraExposure = true;
    Capture->PostProcessSettings.AutoExposureApplyPhysicalCameraExposure = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(Size, Size, PF_FloatRGBA, true);
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();

    auto* Resource = Capture->TextureTarget->GameThread_GetRenderTargetResource();
    if (!TestNotNull(TEXT("Actual native glass has a DX12 render target"), Resource)) return false;
    const auto Read = [&](TArray<FLinearColor>& Pixels)
    {
        FReadSurfaceDataFlags ReadFlags(RCM_MinMax);
        ReadFlags.SetLinearToGamma(false);
        for (int32 I = 0; I < 8; ++I)
        {
            Capture->CaptureScene();
            if (!Resource->ReadLinearColorPixels(Pixels, ReadFlags)) return false;
        }
        return Pixels.Num() == Size * Size;
    };
    const auto Aperture = GlassRect(TallTopCm);
    const FVector Glass(50., 0., (Aperture.bottom + Aperture.top) * .5);
    FString Folder;
    const bool bSave = FParse::Value(FCommandLine::Get(), TEXT("ReceptionWiredGlassProbeFolder="), Folder);
    if (bSave) IFileManager::Get().MakeDirectory(*Folder, true);
    for (const int32 Side : {-1, 1})
    {
        Backdrop->SetWorldLocation(Glass - FVector(0., Side * 35., 0.));
        const FVector Eye = Glass + FVector(0., Side * 75., 0.);
        Capture->SetWorldLocationAndRotation(Eye, (Glass - Eye).Rotation());
        TArray<FLinearColor> Wired, Clear;
        Pane->SetVectorParameterValue(WireParam, Wire);
        if (!TestTrue(TEXT("Read the native wired lite from its actual visible face"), Read(Wired))) return false;
        Pane->SetVectorParameterValue(WireParam, FLinearColor(Wire.R, 0.f, Wire.B, Wire.A));
        if (!TestTrue(TEXT("Read the unchanged pane with zero-width wires"), Read(Clear))) return false;
        int32 WirePixels = 0;
        int32 ClearPixels = 0;
        for (int32 I = 0; I < Wired.Num(); ++I)
        {
            if (!Wired[I].Equals(Clear[I], .015f)) ++WirePixels;
            else if (Clear[I].R > .1f) ++ClearPixels;
        }
        TestTrue(TEXT("The real lite shows both the dark crossed mesh and the background transmission"),
            WirePixels > Size * Size / 50 && ClearPixels > Size * Size / 2);
        AddInfo(FString::Printf(TEXT("RG7 %s lite face: %d wire pixels and %d transmitted background pixels."),
            Side > 0 ? TEXT("station") : TEXT("hall"), WirePixels, ClearPixels));
        if (!bSave) continue;
        TArray64<FColor> RGB;
        for (const auto& Pixel : Wired)
        {
            FColor Color = Pixel.ToFColor(true);
            Color.A = 255;
            RGB.Add(Color);
        }
        TArray64<uint8> PNG;
        FImageUtils::PNGCompressImageArray(Size, Size, RGB, PNG);
        const FString Name = Side > 0 ? TEXT("Reception-Wired-Glass-Station.png") : TEXT("Reception-Wired-Glass-Hall.png");
        TestTrue(TEXT("Save the actual mounted lite and its source wire"), FFileHelper::SaveArrayToFile(PNG, *(Folder / Name)));
    }
    return !HasAnyErrors();
}
#endif
