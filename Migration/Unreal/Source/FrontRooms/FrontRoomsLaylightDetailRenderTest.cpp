#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsDrySurfaceDetailShader.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialShaderPrecompileMode.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshSceneProxyDesc.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    constexpr int32 ReadSize = 192;
    constexpr float FieldOfView = 30.f;
    constexpr float CloseDistanceCm = 2.f;
    constexpr float FarDistanceCm = 25.f;

    enum EProbe
    {
        ProbeDepth, BaseColorOff, BaseColorOn, NormalOff, NormalOn, RoughnessOff, RoughnessRepeat, RoughnessOn, ProbeCount
    };

    UMaterial* MakeRoughnessReadback(FAutomationTestBase& Test, UMaterial& Actual, UObject& Outer)
    {
        const FName Name = MakeUniqueObjectName(&Outer, UMaterial::StaticClass(), TEXT("LaylightRoughnessProbe"));
        auto* Material = DuplicateObject<UMaterial>(&Actual, &Outer, Name);
        Material->ClearFlags(RF_Public | RF_Standalone);
        Material->SetFlags(RF_Transient);
        auto* Data = Material->GetEditorOnlyData();
        if (!Test.TestTrue(TEXT("The installed material has a connected roughness output"),
            Data && Data->Roughness.Expression && !Data->Roughness.UseConstant)) return nullptr;

        // Route the actual production roughness expression to the native unlit BaseColor readback.
        Material->PreEditChange(nullptr);
        Data->BaseColor = FColorMaterialInput();
        static_cast<FExpressionInput&>(Data->BaseColor) = Data->Roughness;
        Material->PostEditChange();
        Material->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        return Material;
    }

    class FReadLaylight final : public IAutomationLatentCommand
    {
    public:
        FReadLaylight(FAutomationTestBase& InTest, UWorld& InWorld, UStaticMeshComponent& InPart,
            USceneCaptureComponent2D& InView, int32 InSlot, UMaterialInstanceDynamic& InBase,
            UMaterialInstanceDynamic& InDetail, UMaterialInstanceDynamic& InBaseRoughness,
            UMaterialInstanceDynamic& InDetailedRoughness)
            : Test(InTest), World(InWorld), Part(InPart), View(InView), BaseOnly(&InBase),
              Detailed(&InDetail), BaseRoughness(&InBaseRoughness), DetailedRoughness(&InDetailedRoughness), Slot(InSlot)
        {
            SetPass(0);
        }

        ~FReadLaylight() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Part.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Part).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < Deadline) return false;
                Test.AddError(TEXT("The imported laylight never received its authored raster mesh proxy."));
                return true;
            }
            auto* Target = View.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("Laylight native GBuffer target"), Target)) return true;
            View.CaptureScene();
            TArray<FColor> Fence;
            Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
            if (++Warmup <= 6)
            {
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read the authored diffuser's color, normal and roughness"),
                Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == ReadSize * ReadSize)) return true;
            const int32 Probe = Pass % ProbeCount;
            if (Probe == ProbeDepth)
            {
                const double Measured = Pixels[ReadSize * (ReadSize / 2) + ReadSize / 2].R;
                const double FootprintMm = 20. * Measured * FMath::Tan(FMath::DegreesToRadians(FieldOfView * .5f)) / ReadSize;
                const double FadeOutMm = 1000. * .0254 * 4.5 / 512.;
                Test.AddInfo(FString::Printf(TEXT("Laylight center depth %.3f cm and projected footprint %.5f mm/px (fade cutoff %.5f)."),
                    Measured, FootprintMm, FadeOutMm));
                Test.TestTrue(TEXT("Both captures look directly at the same authored center panel"), FMath::IsNearlyEqual(Measured, Distance(), .2));
                Test.TestTrue(TEXT("The measured near and far projections bracket the source fade cutoff"),
                    Pass < ProbeCount ? FootprintMm < FadeOutMm : FootprintMm > FadeOutMm);
            }
            else if (Probe == BaseColorOn || Probe == NormalOn || Probe >= RoughnessRepeat) Compare(Pixels, Probe);
            else Before = MoveTemp(Pixels);
            if (Pass + 1 == 2 * ProbeCount) return true;
            SetPass(Pass + 1);
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        UStaticMeshComponent& Part;
        USceneCaptureComponent2D& View;
        TStrongObjectPtr<UMaterialInstanceDynamic> BaseOnly;
        TStrongObjectPtr<UMaterialInstanceDynamic> Detailed;
        TStrongObjectPtr<UMaterialInstanceDynamic> BaseRoughness;
        TStrongObjectPtr<UMaterialInstanceDynamic> DetailedRoughness;
        int32 Slot;
        TArray<FLinearColor> Before;
        int32 Pass = 0;
        int32 Warmup = 0;
        uint64 ReadyAt = 0;
        double Deadline = 0.;

        double Distance() const { return Pass < ProbeCount ? CloseDistanceCm : FarDistanceCm; }

        void SetPass(int32 Next)
        {
            Pass = Next;
            const int32 Probe = Pass % ProbeCount;
            auto* Surface = Probe == BaseColorOn || Probe == NormalOn ? Detailed.Get() : BaseOnly.Get();
            if (Probe >= RoughnessOff)
                Surface = Probe == RoughnessOn ? DetailedRoughness.Get() : BaseRoughness.Get();
            Part.SetMaterial(Slot, Surface);
            View.CaptureSource = Probe == ProbeDepth ? SCS_SceneDepth
                : Probe == NormalOff || Probe == NormalOn ? SCS_Normal : SCS_BaseColor;
            // The center panel's authored underside is 1 mm above the kit origin.
            View.SetWorldLocationAndRotation(FVector(0., 0., .1 - Distance()), FRotator(90., 0., 0.));
            ReadyAt = GFrameCounter + 2;
            Warmup = 0;
            Deadline = World.GetRealTimeSeconds() + 5.;
        }

        void Compare(const TArray<FLinearColor>& After, int32 Probe)
        {
            constexpr int32 Border = 14;
            constexpr int32 Count = (ReadSize - 2 * Border) * (ReadSize - 2 * Border);
            double Difference = 0.;
            double Reference = 0.;
            for (int32 Y = Border; Y < ReadSize - Border; ++Y)
            for (int32 X = Border; X < ReadSize - Border; ++X)
            {
                const int32 Index = Y * ReadSize + X;
                const FLinearColor Change = After[Index] - Before[Index];
                Difference += FMath::Max3(FMath::Abs(Change.R), FMath::Abs(Change.G), FMath::Abs(Change.B));
                const FLinearColor& Base = Before[Index];
                Reference += FMath::Max3(FMath::Abs(Base.R), FMath::Abs(Base.G), FMath::Abs(Base.B));
            }
            Difference /= Count;
            Reference /= Count;
            const TCHAR* Channel = Probe == BaseColorOn ? TEXT("BaseColor") : Probe == NormalOn ? TEXT("WorldNormal") : TEXT("Roughness");
            const double NearMinimum = Probe == BaseColorOn ? .0001 : Probe == NormalOn ? .014 : .0005;
            Test.AddInfo(FString::Printf(TEXT("Laylight at %.1f cm %s %s mean delta %.7f, reference %.7f."),
                Distance(), Channel, Probe == RoughnessRepeat ? TEXT("A/A") : TEXT("A/B"), Difference, Reference));
            Test.TestTrue(*FString::Printf(TEXT("Visible authored diffuser %s reference"), Channel), Reference > .06);
            if (Probe == RoughnessRepeat)
                Test.TestTrue(TEXT("Two identical roughness captures have no readback drift"), Difference < .00035);
            else if (Pass < ProbeCount)
                Test.TestTrue(*FString::Printf(TEXT("Resolved source prisms alter native %s"), Channel), Difference > NearMinimum);
            else
                Test.TestTrue(*FString::Printf(TEXT("The source analytic footprint fades unresolved prisms from %s"), Channel),
                    Difference < .00035);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLaylightDetailRenderTest, "FrontRooms.Materials.LaylightPrisms",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLaylightDetailRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* Original = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_Laylight_Module/Kit_Laylight_Module_Kit_Laylight_Module_LOD0.Kit_Laylight_Module_Kit_Laylight_Module_LOD0"));
    if (!TestNotNull(TEXT("The original imported 3 m laylight bay"), Original)) return false;
    const auto& Materials = Original->GetStaticMaterials();
    const int32 DiffuserSlot = Materials.IndexOfByPredicate([](const FStaticMaterial& Slot)
    {
        return Slot.MaterialInterface && Slot.MaterialInterface->GetFName() == TEXT("M_Prop_LaylightDiffuser");
    });
    if (!TestTrue(TEXT("The real fixture contains the authored diffuser material slot"), DiffuserSlot != INDEX_NONE))
        return false;
    auto* Material = Cast<UMaterial>(Materials[DiffuserSlot].MaterialInterface.Get());
    if (!TestNotNull(TEXT("The imported diffuser slot owns the generated surface graph"), Material) ||
        !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Material)) return false;

    TArray<UTexture*> Textures;
    Material->GetUsedTextures(Textures, {}, GMaxRHIShaderPlatform);
    for (UTexture* Texture : Textures)
    {
        if (auto* Image = Cast<UTexture2D>(Texture))
        {
            Image->SetForceMipLevelsToBeResident(30.f);
            Image->WaitForStreaming();
            AddInfo(FString::Printf(TEXT("Laylight %s: %d/%d source mips resident."), *Image->GetName(),
                Image->GetNumResidentMips(), Image->GetNumMips()));
        }
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Laylight optics fixture world"), World)) return false;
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
    auto* Actor = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Laylight original mesh host"), Actor)) return false;
    auto* Mesh = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Mesh);
    Mesh->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Original));
    Mesh->SetCastShadow(false);
    Mesh->RegisterComponent();
    auto* Detail = UMaterialInstanceDynamic::Create(Material, Actor);
    auto* Base = UMaterialInstanceDynamic::Create(Material, Actor);
    float Enabled = 0.f;
    if (!TestTrue(TEXT("The mapped desktop diffuser enables the original fine-detail layer"),
        Base && Detail && Detail->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsDrySurfaceDetail::EnabledParameter), Enabled)
        && Enabled == 1.f)) return false;
    Base->SetScalarParameterValue(FrontRoomsDrySurfaceDetail::EnabledParameter, 0.f);

    auto* RoughnessGraph = MakeRoughnessReadback(*this, *Material, *Actor);
    if (!RoughnessGraph) return false;
    auto* BaseRoughness = UMaterialInstanceDynamic::Create(RoughnessGraph, Actor);
    auto* DetailedRoughness = UMaterialInstanceDynamic::Create(RoughnessGraph, Actor);
    if (!TestTrue(TEXT("Two raw roughness controls share the original connected graph"), BaseRoughness && DetailedRoughness))
        return false;
    BaseRoughness->SetScalarParameterValue(FrontRoomsDrySurfaceDetail::EnabledParameter, 0.f);

    auto* View = NewObject<USceneCaptureComponent2D>(Actor);
    Actor->AddInstanceComponent(View);
    View->SetupAttachment(Mesh);
    View->ProjectionType = ECameraProjectionMode::Perspective;
    View->FOVAngle = FieldOfView;
    View->bOverride_CustomNearClippingPlane = true;
    View->CustomNearClippingPlane = .5f;
    View->bCaptureEveryFrame = false;
    View->bCaptureOnMovement = false;
    View->bAlwaysPersistRenderingState = true;
    View->ShowFlags.SetAntiAliasing(false);
    View->ShowFlags.SetEyeAdaptation(false);
    View->ShowFlags.SetBloom(false);
    View->ShowFlags.SetMotionBlur(false);
    View->ShowFlags.SetDepthOfField(false);
    View->PostProcessSettings.bOverride_DynamicGlobalIlluminationMethod = true;
    View->PostProcessSettings.DynamicGlobalIlluminationMethod = EDynamicGlobalIlluminationMethod::None;
    View->TextureTarget = NewObject<UTextureRenderTarget2D>(View);
    View->TextureTarget->InitCustomFormat(ReadSize, ReadSize, PF_FloatRGBA, true);
    View->TextureTarget->ClearColor = FLinearColor::Black;
    View->TextureTarget->UpdateResourceImmediate(true);
    View->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadLaylight>(*this, *World, *Mesh, *View, DiffuserSlot, *Base, *Detail, *BaseRoughness, *DetailedRoughness));
    bHandedOff = true;
    return true;
}

#endif
