#include "FrontRoomsDoorDamageMaterial.h"
#include "FrontRoomsStreamedDoor.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "CoreGlobals.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "FrontRoomsSurfaceReadbackTest.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "StaticMeshSceneProxyDesc.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
    UStaticMeshComponent* FindPart(AFrontRoomsStreamedDoor& Door, FName Name)
    {
        for (auto* Mesh : TInlineComponentArray<UStaticMeshComponent*>(&Door))
            if (Mesh->GetFName() == Name) return Mesh;
        return nullptr;
    }

    UMaterialInterface* FindSurface(const UStaticMeshComponent& Component, const FString& Name)
    {
        for (auto* Material : Component.GetMaterials())
            if (Material && Material->GetName() == Name) return Material;
        return nullptr;
    }

    AFrontRoomsStreamedDoor* SpawnDoor(UWorld& World, EFrontRoomsDoorFinish Finish,
        const FFrontRoomsStreamedDoorRest& Rest, FVector Position)
    {
        FActorSpawnParameters Spawn;
        Spawn.SpawnCollisionHandlingOverride = ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
        auto* Door = World.SpawnActor<AFrontRoomsStreamedDoor>(Position, FRotator::ZeroRotator, Spawn);
        if (Door) Door->InitializeDoor({FIntPoint(-14, 5), true}, nullptr, Rest, Finish);
        return Door;
    }

    constexpr int32 CaptureSize = 144;
    constexpr float ProbeWidth = 108.f;
    constexpr float ProbeX = 62.f;
    constexpr float ProbeZ = 110.f;

    class FReadDoorDamage final : public IAutomationLatentCommand
    {
    public:
        FReadDoorDamage(FAutomationTestBase& InTest, UWorld& InWorld, UStaticMeshComponent& InLeaf,
            USceneCaptureComponent2D& InCapture, UMaterialInterface& InTorn, UMaterialInstanceDynamic& InControl)
            : Test(InTest), World(InWorld), Leaf(InLeaf), Capture(InCapture), Torn(&InTorn), Control(&InControl)
        {
            SetPass(0);
        }

        ~FReadDoorDamage() override
        {
            World.DestroyWorld(false);
            GEngine->DestroyWorldContext(&World);
        }

        bool Update() override
        {
            if (GFrameCounter < ReadyAt) return false;
            auto* Target = Capture.TextureTarget->GameThread_GetRenderTargetResource();
            if (!Test.TestNotNull(TEXT("Door damage GBuffer render target"), Target)) return true;
            World.Tick(LEVELTICK_All, 1.f / 60.f);
            if (!Leaf.GetSceneProxy() || FStaticMeshSceneProxyDesc(&Leaf).UsePSOPrecacheFallbackMaterial())
            {
                if (World.GetRealTimeSeconds() < PsoDeadline) return false;
                Test.AddError(TEXT("The authored door face never got its raster mesh proxy."));
                return true;
            }
            Capture.CaptureScene();
            TArray<FColor> Fence;
            Target->ReadPixels(Fence, FReadSurfaceDataFlags(), FIntRect(0, 0, 1, 1));
            if (++Warmup <= 5)
            {
                ReadyAt = GFrameCounter + 1;
                return false;
            }

            TArray<FLinearColor> Pixels;
            FReadSurfaceDataFlags Flags(RCM_MinMax);
            Flags.SetLinearToGamma(false);
            if (!Test.TestTrue(TEXT("Read rendered door damage channels"),
                Target->ReadLinearColorPixels(Pixels, Flags) && Pixels.Num() == CaptureSize * CaptureSize)) return true;
            if (Pass & 1) Compare(Pixels);
            else Before = MoveTemp(Pixels);
            if (Pass == 7) return true;
            SetPass(Pass + 1);
            return false;
        }

    private:
        FAutomationTestBase& Test;
        UWorld& World;
        UStaticMeshComponent& Leaf;
        USceneCaptureComponent2D& Capture;
        TStrongObjectPtr<UMaterialInterface> Torn;
        TStrongObjectPtr<UMaterialInstanceDynamic> Control;
        TArray<FLinearColor> Before;
        int32 Pass = 0;
        int32 Warmup = 0;
        uint64 ReadyAt = 0;
        double PsoDeadline = 0.;

        void SetPass(int32 Next)
        {
            Pass = Next;
            const bool bBurst = Pass < 4;
            Leaf.SetMaterial(0, (Pass & 1) ? Torn.Get() : Control.Get());
            Capture.SetWorldLocationAndRotation(FVector(ProbeX, bBurst ? 250.f : -250.f, ProbeZ),
                FRotator(0., bBurst ? -90. : 90., 0.));
            Capture.CaptureSource = (Pass & 2) ? ESceneCaptureSource::SCS_Normal : ESceneCaptureSource::SCS_BaseColor;
            Warmup = 0;
            ReadyAt = GFrameCounter + 2;
            PsoDeadline = World.GetRealTimeSeconds() + 5.;
        }

        void Compare(const TArray<FLinearColor>& After)
        {
            constexpr float CmPerPixel = ProbeWidth / CaptureSize;
            const float Right = Capture.GetRightVector().X;
            double InteriorDelta = 0., OutsideDelta = 0.;
            int32 Interior = 0, Outside = 0, Altered = 0;
            for (int32 Y = 0; Y < CaptureSize; ++Y)
            for (int32 X = 0; X < CaptureSize; ++X)
            {
                const float LocalX = ProbeX + (float(X) + .5f - CaptureSize * .5f) * CmPerPixel * Right;
                const float LocalZ = ProbeZ - (float(Y) + .5f - CaptureSize * .5f) * CmPerPixel;
                if (LocalZ < 82.f || LocalZ > 138.f) continue;
                const int32 Index = Y * CaptureSize + X;
                const FLinearColor Difference = After[Index] - Before[Index];
                const float Delta = FMath::Max3(FMath::Abs(Difference.R), FMath::Abs(Difference.G), FMath::Abs(Difference.B));
                if (LocalX > 61.f && LocalX < 95.f)
                {
                    InteriorDelta += Delta;
                    ++Interior;
                    Altered += Delta > .002f;
                }
                else if (LocalX > 19.f && LocalX < 50.f)
                {
                    OutsideDelta += Delta;
                    ++Outside;
                }
            }
            const TCHAR* Face = Pass < 4 ? TEXT("burst") : TEXT("push");
            const TCHAR* Channel = (Pass & 2) ? TEXT("normal") : TEXT("base color");
            Test.AddInfo(FString::Printf(TEXT("Door damage %s %s: %d/%d pixels changed, mean in/out %.7f/%.7f."),
                Face, Channel, Altered, Interior, InteriorDelta / FMath::Max(Interior, 1),
                OutsideDelta / FMath::Max(Outside, 1)));
            Test.TestTrue(TEXT("The real damage changes visible pixels within the canonical leaf rectangle"),
                Interior > 0 && Altered >= 20 && InteriorDelta / Interior > .00035);
            Test.TestTrue(TEXT("The same leaf stays unchanged outside its authored damage rectangle"),
                Outside > 0 && OutsideDelta / Outside <= .00075);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorDamageMaterialStateTest, "FrontRooms.Doors.DamageMaterialPersistence",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorDamageMaterialStateTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door damage state fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    struct FFinish
    {
        EFrontRoomsDoorFinish Finish;
        const TCHAR* Profile;
    };
    constexpr FFinish Finishes[] = {
        {EFrontRoomsDoorFinish::Lobby, TEXT("M_Door_Veneer")},
        {EFrontRoomsDoorFinish::Office, TEXT("M_Door_Veneer_OfficeMap")},
        {EFrontRoomsDoorFinish::BackOfHouse, TEXT("M_Door_BackOfHouse_Map")}
    };
    const TCHAR* Stages[] = {TEXT("M"), TEXT("D1"), TEXT("D2"), TEXT("TORN")};
    for (int32 Preset = 0; Preset < UE_ARRAY_COUNT(Finishes); ++Preset)
    {
        const auto& Finish = Finishes[Preset];
        auto* Door = SpawnDoor(*World, Finish.Finish, {}, FVector(Preset * 300., 0., 0.));
        if (!TestNotNull(TEXT("The native streamed door"), Door)) return false;
        for (int32 StageIndex = 0; StageIndex < UE_ARRAY_COUNT(Stages); ++StageIndex)
        {
            TestTrue(TEXT("The actual Relay strike advances the shown stage"),
                Door->StrikeForRelay(StageIndex, UE_ARRAY_COUNT(Stages), .5f));
            const FString StageProfile = FString::Printf(TEXT("%s_Damage_%s"), Finish.Profile, Stages[StageIndex]);
            const auto* Cassette = FindPart(*Door, TEXT("DamageCassette"));
            auto* Material = Cassette && Cassette->IsVisible() ? FindSurface(*Cassette, StageProfile) : nullptr;
            float AuthoredStage = 0.f;
            TestTrue(*StageProfile, Material && Material->GetScalarParameterValue(
                FMaterialParameterInfo(FrontRoomsDoorDamage::StageParameter), AuthoredStage)
                && AuthoredStage == .25f * (StageIndex + 1));

            if (StageIndex != 2) continue;
            const auto Save = Door->CaptureStreamedRest();
            auto* Reloaded = SpawnDoor(*World, Finish.Finish, Save, FVector(Preset * 300., 350., 0.));
            if (!TestNotNull(TEXT("The saved damaged door reloads"), Reloaded)) return false;
            const auto* ReloadedCassette = FindPart(*Reloaded, TEXT("DamageCassette"));
            TestTrue(TEXT("D2 restores the authored material on the original mirrored cassette"),
                Cassette && ReloadedCassette && ReloadedCassette->IsVisible() && Material &&
                FindSurface(*ReloadedCassette, StageProfile) == Material &&
                ReloadedCassette->GetRelativeScale3D().Equals(Cassette->GetRelativeScale3D()));
            Reloaded->Destroy();
        }
        const auto* Body = FindPart(*Door, TEXT("DamagedBody"));
        TestTrue(TEXT("The fixed body keeps the original face finish"),
            Body && Body->IsVisible() && FindSurface(*Body, Finish.Profile));
    }
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsDoorDamageRenderTest, "FrontRooms.Materials.DoorDamageRender",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsDoorDamageRenderTest::RunTest(const FString&)
{
    if (!FApp::CanEverRender()) return true;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Door damage pixel fixture world"), World)) return false;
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
    auto* Door = SpawnDoor(*World, EFrontRoomsDoorFinish::Lobby, {}, FVector(0., 600., 0.));
    auto* Actor = World->SpawnActor<AActor>();
    if (!TestTrue(TEXT("Native imported leaf is available"), Door && Actor)) return false;
    const auto* Intact = FindPart(*Door, TEXT("LeafMesh"));
    UStaticMesh* OriginalMesh = Intact ? Intact->GetStaticMesh().Get() : nullptr;
    Door->Destroy();
    if (!TestTrue(TEXT("The fixture draws the original veneer leaf geometry"),
        OriginalMesh && OriginalMesh->GetName().Contains(TEXT("Kit_DoorLeaf_Veneer_DA")))) return false;
    auto* Torn = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Door_Veneer_Damage_TORN.M_Door_Veneer_Damage_TORN"));
    if (!TestNotNull(TEXT("The real baked TORN stage"), Torn) || !FrontRoomsSurfaceReadbackTest::Prepare(*this, *Torn))
        return false;
    auto* Control = UMaterialInstanceDynamic::Create(Torn, Actor);
    float Stage = 0.f;
    if (!TestTrue(TEXT("The baked material carries the original final-stage value"),
        Control && Control->GetScalarParameterValue(FMaterialParameterInfo(FrontRoomsDoorDamage::StageParameter), Stage)
        && Stage == 1.f)) return false;
    Control->SetScalarParameterValue(FrontRoomsDoorDamage::StageParameter, 0.f);

    auto* Leaf = NewObject<UStaticMeshComponent>(Actor);
    Actor->SetRootComponent(Leaf);
    Leaf->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(OriginalMesh));
    Leaf->SetCastShadow(false);
    Leaf->SetMaterial(0, Torn);
    Leaf->RegisterComponent();

    auto* Capture = NewObject<USceneCaptureComponent2D>(Actor);
    Actor->AddInstanceComponent(Capture);
    Capture->SetupAttachment(Leaf);
    Capture->ProjectionType = ECameraProjectionMode::Orthographic;
    Capture->OrthoWidth = ProbeWidth;
    Capture->bUpdateOrthoPlanes = true;
    Capture->PrimitiveRenderMode = ESceneCapturePrimitiveRenderMode::PRM_UseShowOnlyList;
    Capture->ShowOnlyComponent(Leaf);
    Capture->ShowFlags.SetAntiAliasing(false);
    Capture->ShowFlags.SetEyeAdaptation(false);
    Capture->bCaptureEveryFrame = false;
    Capture->bCaptureOnMovement = false;
    Capture->TextureTarget = NewObject<UTextureRenderTarget2D>(Capture);
    Capture->TextureTarget->InitCustomFormat(CaptureSize, CaptureSize, PF_FloatRGBA, true);
    Capture->TextureTarget->ClearColor = FLinearColor::Black;
    Capture->TextureTarget->UpdateResourceImmediate(true);
    Capture->RegisterComponent();
    FAutomationTestFramework::Get().EnqueueLatentCommand(
        MakeShared<FReadDoorDamage>(*this, *World, *Leaf, *Capture, *Torn, *Control));
    bHandedOff = true;
    return true;
}

#endif
