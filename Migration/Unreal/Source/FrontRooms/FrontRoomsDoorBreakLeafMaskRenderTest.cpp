#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsOfficeKitLod.h"
#include "FrontRoomsSurfaceReadbackTest.h"

#include "Components/SceneCaptureComponent2D.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/ScopeExit.h"

namespace
{
    constexpr int32 Extent = 192;
    constexpr float Cut = .35f;
    constexpr float ColorTolerance = .004f;

    enum EPass : int32 { Empty, Stock, Outgoing, Incoming, Pair, PassCount };

    float Difference(const FLinearColor& A, const FLinearColor& B)
    {
        const FVector3f Delta(A.R - B.R, A.G - B.G, A.B - B.B);
        if (Delta.ContainsNaN()) return TNumericLimits<float>::Max();
        return Delta.GetAbsMax();
    }

    bool PrepareMaterial(FAutomationTestBase& Test, UMaterial& Material)
    {
        if (!FrontRoomsSurfaceReadbackTest::Prepare(Test, Material)) return false;
        const auto* Resource = Material.GetMaterialResource(GMaxRHIShaderPlatform);
        const bool bComplete = Resource && Resource->IsGameThreadShaderMapComplete();
        const bool bMap = Resource && Resource->GetGameThreadShaderMap();
        const bool bError = Resource && !Resource->GetCompileErrors().IsEmpty();
        Test.AddInfo(FString::Printf(TEXT("D1 material %s resource=%d complete=%d shaderMap=%d compileErrors=%d"),
            *Material.GetName(), Resource != nullptr, bComplete, bMap, bError));
        if (bError)
            for (const FString& Error : Resource->GetCompileErrors()) Test.AddError(Error);
        return Test.TestTrue(FString::Printf(TEXT("%s has its compiled D3D12 material shader map"), *Material.GetName()),
            bMap && bComplete && !bError);
    }

    UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Root, UStaticMesh& Mesh, UMaterial& Finish,
        TOptional<float> Side = {})
    {
        auto* Draw = NewObject<UStaticMeshComponent>(&Owner);
        Owner.AddInstanceComponent(Draw);
        Draw->SetupAttachment(&Root);
        Draw->SetMobility(EComponentMobility::Movable);
        Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Draw->SetCanEverAffectNavigation(false);
        Draw->SetCastShadow(false);
        Draw->SetStaticMesh(&Mesh);
        Draw->SetForcedLodModel(1);

        UMaterialInterface* Material = &Finish;
        if (Side.IsSet())
        {
            auto* Transition = UMaterialInstanceDynamic::Create(&Finish, Draw);
            if (!Transition) return nullptr;
            Transition->SetScalarParameterValue(FrontRoomsOfficeKitLod::FadeProgress, Cut);
            Transition->SetScalarParameterValue(FrontRoomsOfficeKitLod::FadeIncoming, Side.GetValue());
            Material = Transition;
        }
        // Use the D1 face finish across this one real mesh specimen so its
        // fixed core and hardware slots do not contribute permanent coverage.
        for (int32 Slot = 0; Slot < Mesh.GetStaticMaterials().Num(); ++Slot)
            Draw->SetMaterial(Slot, Material);
        Draw->RegisterComponent();
        return Draw;
    }

    class FD1OpacityReadback final : public IAutomationLatentCommand
    {
    public:
        FD1OpacityReadback(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            UStaticMeshComponent& InStock, UStaticMeshComponent& InOutgoing, UStaticMeshComponent& InIncoming)
            : Test(InTest), World(InWorld), Capture(InCapture), StockDraw(InStock), OutDraw(InOutgoing),
              InDraw(InIncoming), Deadline(FPlatformTime::Seconds() + 20.) {}

        ~FD1OpacityReadback() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(TEXT("The isolated D1 DX12 capture timed out waiting for the registered draw proxies."));
                return true;
            }
            if (GFrameCounter < NextFrame) return false;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Target)
            {
                Test.AddError(TEXT("The 192-square D1 capture has no render target resource."));
                return true;
            }

            if (!bPrimed)
            {
                Capture.CaptureScene();
                TArray<FColor> Fence;
                Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
                bool bReady = true;
                for (auto* Draw : {&StockDraw, &OutDraw, &InDraw})
                {
                    const bool bPending = Draw->CheckPSOPrecachingAndBoostPriority(EPSOPrecachePriority::Highest);
                    bReady &= !bPending && Draw->GetSceneProxy() != nullptr;
                }
                if (bReady)
                {
                    bPrimed = true;
                    SelectPass();
                }
                NextFrame = GFrameCounter + 1;
                return false;
            }

            Capture.CaptureScene();
            FReadSurfaceDataFlags Read(RCM_MinMax);
            Read.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("The actual D1 BaseColor capture returned every linear pixel"),
                Target->ReadLinearColorPixels(Images[Pass], Read) && Images[Pass].Num() == Extent * Extent)) return true;
            if (++Pass == PassCount)
            {
                Verify();
                return true;
            }
            SelectPass();
            NextFrame = GFrameCounter + 1;
            return false;
        }

    private:
        void SelectPass()
        {
            // Draws remain registered and keep their materials for all five
            // passes. Only membership in this fixed view changes.
            Capture.ClearShowOnlyComponents();
            if (Pass == Stock) Capture.ShowOnlyComponent(&StockDraw);
            if (Pass == Outgoing || Pass == Pair) Capture.ShowOnlyComponent(&OutDraw);
            if (Pass == Incoming || Pass == Pair) Capture.ShowOnlyComponent(&InDraw);
        }

        void Verify()
        {
            int32 Reference = 0, OutCovered = 0, InCovered = 0;
            int32 Gaps = 0, Overlap = 0, InvalidSingles = 0, PairDifferences = 0;
            float PairMaxError = 0.f;
            for (int32 Pixel = 0; Pixel < Extent * Extent; ++Pixel)
            {
                const auto& Background = Images[Empty][Pixel];
                const auto& Full = Images[Stock][Pixel];
                const auto& OutHalf = Images[Outgoing][Pixel];
                const auto& InHalf = Images[Incoming][Pixel];
                const float PairError = Difference(Images[Pair][Pixel], Full);
                PairMaxError = FMath::Max(PairMaxError, PairError);
                PairDifferences += PairError > ColorTolerance;
                if (Difference(Background, Full) <= .035f) continue;

                ++Reference;
                const bool bOut = Difference(OutHalf, Full) <= ColorTolerance;
                const bool bIn = Difference(InHalf, Full) <= ColorTolerance;
                OutCovered += bOut;
                InCovered += bIn;
                Gaps += !bOut && !bIn;
                Overlap += bOut && bIn;
                InvalidSingles += !bOut && Difference(OutHalf, Background) > ColorTolerance;
                InvalidSingles += !bIn && Difference(InHalf, Background) > ColorTolerance;
            }
            const float InShare = Reference ? float(InCovered) / Reference : 0.f;
            Test.AddInfo(FString::Printf(TEXT("D1 DX12 192x192 cut %.2f: stock support %d, outgoing %d, incoming %d (%.4f), gaps %d, overlap %d, unexpected singles %d, pair differing %d, max linear RGB error %.6f."),
                Cut, Reference, OutCovered, InCovered, InShare, Gaps, Overlap, InvalidSingles, PairDifferences, PairMaxError));
            Test.TestTrue(TEXT("The stock D1 mesh has substantial measured coverage and both midpoint signs draw a real part of it"),
                Reference >= 1024 && InShare > .23f && InShare < .47f &&
                OutCovered > Reference / 2 && OutCovered < Reference);
            Test.TestTrue(TEXT("Every measured source pixel belongs to exactly one sign and each single pixel equals source or empty"),
                Gaps == 0 && Overlap == 0 && InvalidSingles == 0);
            Test.TestEqual(TEXT("The complementary pair restores the stock BaseColor across the entire linear capture"),
                PairDifferences, 0);
        }

        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        UStaticMeshComponent& StockDraw;
        UStaticMeshComponent& OutDraw;
        UStaticMeshComponent& InDraw;
        TArray<FLinearColor> Images[PassCount];
        double Deadline;
        uint64 NextFrame = 0;
        int32 Pass = Empty;
        bool bPrimed = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorBreakD1MaskRenderTest, "FrontRooms.Doors.Leaf.D1MaskRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorBreakD1MaskRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender() || !GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddError(TEXT("The D1 mask proof requires a rendering Editor process with D3D12."));
        return false;
    }

    auto* Mesh = LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_DoorLeafBreak_Veneer_DA_M0/Kit_DoorLeafBreak_Veneer_DA_M0_cas_D1_L0.Kit_DoorLeafBreak_Veneer_DA_M0_cas_D1_L0"));
    auto* Material = LoadObject<UMaterial>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_Veneer_OfficeMap_Damage_D1.M_Door_Veneer_OfficeMap_Damage_D1"));
    auto* Fade = Material ? Cast<UMaterial>(FrontRoomsOfficeKitLod::FadeMaterialPath(*Material).TryLoad()) : nullptr;
    if (!TestNotNull(TEXT("The real M0 D1 L0 cassette mesh"), Mesh) ||
        !TestNotNull(TEXT("The original Office D1 face graph"), Material) ||
        !TestNotNull(TEXT("The baked D1 face complement graph"), Fade)) return false;
    if (!TestTrue(TEXT("The real face remains opaque in stock and uses the masked variant during fade"),
        Material->GetBlendMode() == BLEND_Opaque && Fade->GetBlendMode() == BLEND_Masked &&
        Mesh->GetMaterialIndex(TEXT("Door_Veneer")) != INDEX_NONE)) return false;
    if (!PrepareMaterial(*this, *Material) || !PrepareMaterial(*this, *Fade)) return false;

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("An isolated D1 rendering world"), World)) return false;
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
    if (!TestNotNull(TEXT("A D1 capture owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    auto* StockPart = Mount(*Owner, *Root, *Mesh, *Material);
    auto* OutPart = Mount(*Owner, *Root, *Mesh, *Fade, 0.f);
    auto* InPart = Mount(*Owner, *Root, *Mesh, *Fade, 1.f);
    if (!TestTrue(TEXT("Three co-located render-state fixtures use the actual D1 world geometry"),
        StockPart && OutPart && InPart)) return false;

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Root);
    const auto Bounds = Mesh->GetBounds();
    const FVector Eye = Bounds.Origin + FVector(0., -300., 0.);
    Capture->SetRelativeLocationAndRotation(Eye, (Bounds.Origin - Eye).Rotation());
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = static_cast<float>(2.4 * FMath::Max(Bounds.BoxExtent.X, Bounds.BoxExtent.Z));
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(Extent, Extent, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->ShowOnlyComponent(StockPart);
    Capture->ShowOnlyComponent(OutPart);
    Capture->ShowOnlyComponent(InPart);
    Capture->RegisterComponent();

    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FD1OpacityReadback>(*this, *World, *Capture, *StockPart, *OutPart, *InPart));
    bHandedOff = true;
    return true;
}

#endif
