#include "FrontRoomsTitleDoor.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStreamedDoor.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"
#include "SceneInterface.h"
#include "TextureResource.h"

namespace
{
    constexpr int32 SampleSize = 64;
    struct FDoorProbe
    {
        const TCHAR* Name;
        UStaticMeshComponent* Authored;
        UStaticMeshComponent* Fallback;
    };

    class FDoorWearCapture final : public IAutomationLatentCommand
    {
    public:
        FDoorWearCapture(FAutomationTestBase& InTest, UWorld& InWorld, USceneCaptureComponent2D& InCapture,
            FrontRoomsTitleDoor::FInstance&& InPair, TArray<FDoorProbe>&& InProbes)
            : Test(InTest), World(InWorld), Capture(InCapture), Pair(MoveTemp(InPair)), Probes(MoveTemp(InProbes)) {}

        ~FDoorWearCapture() override
        {
            Pair.Destroy();
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            const FDoorProbe& Probe = Probes[ProbeIndex];
            if (WarmFrames == 0)
            {
                Capture.ClearShowOnlyComponents();
                Capture.ShowOnlyComponent(bAuthored ? Probe.Authored : Probe.Fallback);
                const FBox Bounds = Probe.Authored->GetStaticMesh()->GetBoundingBox();
                const FTransform& Transform = Probe.Authored->GetComponentTransform();
                FVector Local = Bounds.GetCenter();
                // Inspect the pane-free lower third of the actual leaf from the broad face.
                Local.Z = Bounds.Min.Z + Bounds.GetSize().Z * .30;
                const FVector Axis = Bounds.GetSize().X < Bounds.GetSize().Y ? FVector::ForwardVector : FVector::RightVector;
                const FVector Out = Transform.TransformVectorNoScale(Axis).GetSafeNormal();
                Capture.SetWorldLocationAndRotation(Transform.TransformPosition(Local) + Out * 180., (-Out).Rotation());
            }

            World.Tick(LEVELTICK_All, 1.f / 60.f);
            Capture.CaptureScene();
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (++WarmFrames < 6) return false;

            TArray<FLinearColor> Pixels;
            if (!Test.TestTrue(TEXT("Read the door's native DX12 GBuffer BaseColor"),
                Target && Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == SampleSize * SampleSize)) return true;
            WarmFrames = 0;
            if (!bAuthored)
            {
                Reference = MoveTemp(Pixels);
                bAuthored = true;
                return false;
            }

            FLinearColor Visible = FLinearColor::Transparent;
            FLinearColor Default = FLinearColor::Transparent;
            double Difference = 0.;
            int32 Count = 0, Seen = 0, ControlSeen = 0;
            for (int32 Y = SampleSize / 4; Y < 3 * SampleSize / 4; ++Y)
            for (int32 X = SampleSize / 4; X < 3 * SampleSize / 4; ++X)
            {
                const int32 Index = Y * SampleSize + X;
                const FLinearColor& A = Pixels[Index];
                const FLinearColor& B = Reference[Index];
                const float Delta = FMath::Max3(FMath::Abs(A.R - B.R), FMath::Abs(A.G - B.G), FMath::Abs(A.B - B.B));
                Difference += Delta;
                Visible += A;
                Default += B;
                Seen += FMath::Max3(A.R, A.G, A.B) > .002f;
                ControlSeen += FMath::Max3(B.R, B.G, B.B) > .002f;
                ++Count;
            }
            const FLinearColor AuthoredMean = Visible / static_cast<float>(Count);
            const FLinearColor FallbackMean = Default / static_cast<float>(Count);
            Test.AddInfo(FString::Printf(TEXT("%s DX12 BaseColor authored %s, default %s, difference %.5f, coverage %d/%d/%d."),
                Probe.Name, *AuthoredMean.ToString(), *FallbackMean.ToString(), Difference / Count, Seen, ControlSeen, Count));
            Test.TestTrue(FString::Printf(TEXT("%s wood base color draws distinctly from the same mesh's engine fallback"), Probe.Name),
                Seen > Count * .85 && ControlSeen > Count * .85 && Difference / Count > .025 &&
                AuthoredMean.R > AuthoredMean.B + .015f);

            bAuthored = false;
            return ++ProbeIndex == Probes.Num();
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        USceneCaptureComponent2D& Capture;
        FrontRoomsTitleDoor::FInstance Pair;
        TArray<FDoorProbe> Probes;
        TArray<FLinearColor> Reference;
        int32 ProbeIndex = 0;
        int32 WarmFrames = 0;
        bool bAuthored = false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorLeafWearTest, "FrontRooms.Materials.DoorLeafWear",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorLeafWearTest::RunTest(const FString&)
{
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        AddInfo(TEXT("The door wear shader resources are verified with Direct3D 12."));
        return true;
    }

    const auto Texture = [](const TCHAR* Name)
    {
        return LoadObject<UTexture2D>(nullptr, *FString::Printf(
            TEXT("/Game/FrontRooms/UnityImported/Textures/%s.%s"), Name, Name));
    };

    auto* PairMask = Texture(TEXT("DoorWear_Office"));
    auto* MapMask = Texture(TEXT("DoorWear_OfficeMap"));
    if (!TestNotNull(TEXT("The exact Office title mask is present"), PairMask) ||
        !TestNotNull(TEXT("The exact Office streamed mask is present"), MapMask)) return false;
    TestTrue(TEXT("The original pair mask uses Repeat on both axes and retains its linear RGBA"),
        PairMask->AddressX == TA_Wrap && PairMask->AddressY == TA_Wrap && !PairMask->SRGB && !PairMask->CompressionNoAlpha);
    for (const TCHAR* Name : {TEXT("DoorWear_OfficeMap"), TEXT("DoorWear_BackOfHouseMap"),
        TEXT("DoorWear_RunMap"), TEXT("DoorWear_PoolMap")})
    {
        auto* Mask = Texture(Name);
        if (TestNotNull(FString::Printf(TEXT("The authored %s mask is present"), Name), Mask))
        {
            TestTrue(FString::Printf(TEXT("%s mirrors signed U, repeats V and retains linear RGBA"), Name),
                Mask->AddressX == TA_Mirror && Mask->AddressY == TA_Wrap && !Mask->SRGB && !Mask->CompressionNoAlpha);
        }
    }

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door wear test world"), World)) return false;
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

    FString Error;
    const auto Catalog = FrontRoomsTitleDoor::FCatalog::Load(Error);
    auto* Owner = World->SpawnActor<AActor>();
    auto* Streamed = World->SpawnActor<AFrontRoomsStreamedDoor>();
    if (!TestTrue(FString::Printf(TEXT("The normal Office doors are available: %s"), *Error), Catalog && Owner && Streamed))
        return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FrontRoomsTitleDoor::FInstance Pair;
    ON_SCOPE_EXIT { if (!bHandedOff) Pair.Destroy(); };
    if (!TestTrue(TEXT("The title attaches the actual paired Office leaf meshes"),
        Catalog->Attach(*Owner, *Root, FVector::ZeroVector, {frontrooms::migration::TitleDoorZone::Office, 1}, Pair)))
        return false;
    Streamed->InitializeDoor({FIntPoint(0, 0), false}, nullptr, {}, EFrontRoomsDoorFinish::Office);
    TestTrue(TEXT("The streamed Office door uses its authored kit"), Streamed->HasAuthoredAppearance());

    struct FSurface
    {
        UStaticMeshComponent* Mesh = nullptr;
        UMaterial* Material = nullptr;
    };
    const auto FindSurface = [](const AActor& Actor, FName Name) -> FSurface
    {
        for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(&Actor))
            for (int32 Slot = 0; Mesh->IsVisible() && Slot < Mesh->GetNumMaterials(); ++Slot)
                if (auto* Surface = Cast<UMaterial>(Mesh->GetMaterial(Slot)); Surface && Surface->GetFName() == Name)
                    return {Mesh, Surface};
        return {};
    };
    struct FLeaf
    {
        const TCHAR* Name;
        FSurface Surface;
        UTexture2D* Mask;
        FLinearColor Rect;
        bool bLiveMask = false;
    };
    FLeaf Leaves[] = {
        {TEXT("Office title left"), FindSurface(*Owner, TEXT("M_Door_Veneer_OfficeWear_L")), PairMask,
            FLinearColor(0.f, 0.f, .8364701f, .3789314f)},
        {TEXT("Office title right"), FindSurface(*Owner, TEXT("M_Door_Veneer_OfficeWear_R")), PairMask,
            FLinearColor(1.1955f, 0.f, -.8364701f, .3789314f)},
        {TEXT("Office streamed"), FindSurface(*Streamed, TEXT("M_Door_Veneer_OfficeMap")), MapMask,
            FLinearColor(0.f, 0.f, 1.f, .47393364f)}
    };

    const EShaderPlatform Platform = World->Scene->GetShaderPlatform();
    TArray<FDoorProbe> Probes;
    for (const FLeaf& Leaf : Leaves)
    {
        UMaterial* Material = Leaf.Surface.Material;
        if (!TestNotNull(FString::Printf(TEXT("%s uses its actual worn surface"), Leaf.Name), Material)) continue;

        TArray<UTexture*> Used;
        Material->GetUsedTextures(Used, {}, Platform);
        TestTrue(FString::Printf(TEXT("%s compiled shader references its exact wear texture"), Leaf.Name), Used.Contains(Leaf.Mask));
        bool bAuthoredMapping = false;
        for (const UMaterialExpression* Expression : Material->GetExpressions())
        {
            const auto* Node = Cast<UMaterialExpressionCustom>(Expression);
            if (!Node) continue;
            const auto* Rect = Node->Inputs.FindByPredicate([](const FCustomInput& In) { return In.InputName == TEXT("WearRect"); });
            const auto* Mask = Node->Inputs.FindByPredicate([](const FCustomInput& In) { return In.InputName == TEXT("WearMask"); });
            const auto* RectValue = Rect ? Cast<UMaterialExpressionConstant4Vector>(Rect->Input.Expression) : nullptr;
            const auto* MaskValue = Mask ? Cast<UMaterialExpressionTextureObject>(Mask->Input.Expression) : nullptr;
            bAuthoredMapping |= RectValue && RectValue->Constant.Equals(Leaf.Rect, .00001f) &&
                MaskValue && MaskValue->Texture == Leaf.Mask;
        }
        TestTrue(FString::Printf(TEXT("%s binds the intended raw metre wear rectangle and sampler"), Leaf.Name), bAuthoredMapping);
        auto* Source = Leaf.Surface.Mesh;
        UStaticMesh* Mesh = Source->GetStaticMesh();
        if (!TestNotNull(FString::Printf(TEXT("%s has the real door mesh"), Leaf.Name), Mesh)) continue;
        auto* Fallback = NewObject<UStaticMeshComponent>(Owner);
        Owner->AddInstanceComponent(Fallback);
        Fallback->SetMobility(EComponentMobility::Movable);
        Fallback->SetStaticMesh(Mesh);
        Fallback->SetWorldTransform(Source->GetComponentTransform());
        Fallback->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        auto* Default = UMaterial::GetDefaultMaterial(MD_Surface);
        for (int32 Slot = 0; Slot < Fallback->GetNumMaterials(); ++Slot) Fallback->SetMaterial(Slot, Default);
        Fallback->RegisterComponent();
        Probes.Add({Leaf.Name, Source, Fallback});
    }

    ENQUEUE_RENDER_COMMAND(FrontRoomsDoorWearResources)([&Leaves](FRHICommandListImmediate&)
    {
        for (FLeaf& Leaf : Leaves)
        {
            const auto* Resource = Leaf.Mask->GetResource();
            Leaf.bLiveMask = Resource && Resource->TextureRHI.IsValid();
        }
    });
    FlushRenderingCommands();
    for (const FLeaf& Leaf : Leaves)
    {
        TestTrue(FString::Printf(TEXT("%s has a live DX12 resource for the authored mask"), Leaf.Name),
            Leaf.bLiveMask && !Leaf.Mask->IsDefaultTexture());
    }
    if (!TestEqual(TEXT("The actual left, right and streamed doors are available to the scene capture"),
        Probes.Num(), int32(UE_ARRAY_COUNT(Leaves)))) return false;

    auto* Capture = NewObject<USceneCaptureComponent2D>(Owner);
    Owner->AddInstanceComponent(Capture);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = 48.f;
    Capture->bUpdateOrthoPlanes = true;
    Capture->CaptureSource = ESceneCaptureSource::SCS_BaseColor;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->ShowFlags.SetBloom(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(SampleSize, SampleSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FDoorWearCapture>(*this, *World, *Capture, MoveTemp(Pair), MoveTemp(Probes)));
    bHandedOff = true;
    return true;
}

#endif
