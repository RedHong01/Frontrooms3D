#include "FrontRoomsTitleDoor.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "AssetCompilingManager.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialRenderProxy.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"
#include "StaticMeshResources.h"
#include "StaticMeshSceneProxy.h"
#include "StaticMeshSceneProxyDesc.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleDoorSectionsTest, "FrontRooms.Title.DoorRenderedSections",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleDoorSectionsTest::RunTest(const FString&)
{
    FString Error;
    const auto Catalog = FrontRoomsTitleDoor::FCatalog::Load(Error);
    if (!TestTrue(*FString::Printf(TEXT("Read the production title door catalog %s"), *Error), Catalog.IsValid())) return false;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Title door section test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Title door actor"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FrontRoomsTitleDoor::FInstance Pair;
    ON_SCOPE_EXIT { Pair.Destroy(); };
    if (!TestTrue(TEXT("Mount the same authored Level 0 door pair as the title"),
        Catalog->Attach(*Owner, *Root, FVector::ZeroVector, {frontrooms::migration::TitleDoorZone::Level0, 0}, Pair)))
        return false;

    FAssetCompilingManager::Get().FinishAllCompilation();
    World->Tick(LEVELTICK_All, 1.f / 60.f);
    World->SendAllEndOfFrameUpdates();
    FlushRenderingCommands();

    struct FDrawSection
    {
        const FStaticMeshSceneProxy* Scene = nullptr;
        const FMaterialRenderProxy* Expected = nullptr;
        const FMaterialRenderProxy* Submitted = nullptr;
        const FMaterialRenderProxy* Fallback = nullptr;
        int32 Index = INDEX_NONE;
        FString Name;
        bool bSubmitted = false;
    };
    TArray<FDrawSection> Sections;
    int32 Leaves = 0, Frames = 0;
    TInlineComponentArray<UStaticMeshComponent*> Components;
    Owner->GetComponents(Components);
    for (const auto* Draw : Components)
    {
        const auto* SlotZero = Draw->GetMaterial(0);
        if (!Draw->IsVisible() || !SlotZero) continue;
        const FName MaterialName = SlotZero->GetFName();
        if (MaterialName == TEXT("M_Door_Veneer")) ++Leaves;
        else if (MaterialName == TEXT("M_Door_FrameU")) ++Frames;
        else continue;

        const UStaticMesh* Model = Draw->GetStaticMesh();
        const auto* RenderData = Model ? Model->GetRenderData() : nullptr;
        if (!TestTrue(TEXT("The exact baked door mesh has a real LOD 0"), RenderData && RenderData->LODResources.Num() > 0)) return false;
        const auto& Lod = RenderData->LODResources[0];
        if (!TestTrue(TEXT("The expected visible door component has drawable sections"), Lod.Sections.Num() > 0)) return false;
        const FStaticMeshSceneProxyDesc Description(Draw);
        const auto* Primitive = Draw->GetSceneProxy();
        const bool bDrawProxy = Primitive && !Primitive->IsNaniteMesh();
        if (FApp::CanEverRender())
            TestTrue(TEXT("Each baked opaque title door has a real raster mesh proxy"), bDrawProxy);
        for (int32 Index = 0; Index < Lod.Sections.Num(); ++Index)
        {
            const auto& Section = Lod.Sections[Index];
            const auto* Bound = Description.GetMaterial(Section.MaterialIndex);
            const FString Label = FString::Printf(TEXT("%s section %d (slot %d)"), *GetNameSafe(Model), Index, Section.MaterialIndex);
            TestTrue(*FString::Printf(TEXT("%s resolves %s on the actual section descriptor"), *Label, *MaterialName.ToString()),
                Bound == SlotZero);
            AddInfo(FString::Printf(TEXT("%s bound %s, comp %s, PSO fallback proxy %s."),
                *Label, *GetNameSafe(Bound), *GetNameSafe(SlotZero),
                Description.UsePSOPrecacheFallbackMaterial() ? TEXT("yes") : TEXT("no")));
            if (bDrawProxy)
            {
                auto& Item = Sections.AddDefaulted_GetRef();
                Item.Scene = static_cast<const FStaticMeshSceneProxy*>(Primitive);
                Item.Expected = SlotZero->GetRenderProxy();
                Item.Index = Index;
                Item.Name = Label;
            }
        }
    }

    TestEqual(TEXT("Inspect two original veneer leaves"), Leaves, 2);
    TestEqual(TEXT("Inspect the original walnut casing"), Frames, 1);
    if (!FApp::CanEverRender()) return true;
    if (!TestTrue(TEXT("The renderer exposes section batches for the three door meshes"), Sections.Num() >= 3)) return false;
    const auto Feature = World->GetFeatureLevel();
    ENQUEUE_RENDER_COMMAND(FrontRoomsTitleDoorSectionMaterials)(
        [&Sections, Feature](FRHICommandListImmediate&)
        {
            for (auto& Item : Sections)
            {
                FMeshBatch Batch;
                if (!Item.Scene->GetMeshElement(0, 0, Item.Index, SDPG_World, false, false, Batch))
                    continue;
                Item.bSubmitted = true;
                Item.Submitted = Batch.MaterialRenderProxy;
                if (Item.Submitted) Item.Submitted->GetMaterialWithFallback(Feature, Item.Fallback);
            }
        });
    FlushRenderingCommands();
    for (const auto& Item : Sections)
    {
        const auto* Expected = Item.Expected ? Item.Expected->GetMaterialInterface() : nullptr;
        const auto* Submitted = Item.Submitted ? Item.Submitted->GetMaterialInterface() : nullptr;
        const auto* Fallback = Item.Fallback ? Item.Fallback->GetMaterialInterface() : nullptr;
        AddInfo(FString::Printf(TEXT("%s raster batch expected %s, submitted %s, shader fallback %s."),
            *Item.Name, *GetNameSafe(Expected), *GetNameSafe(Submitted), *GetNameSafe(Fallback)));
        TestTrue(*FString::Printf(TEXT("%s raster batch uses the authored material"), *Item.Name),
            Item.bSubmitted && Item.Submitted && Item.Submitted == Item.Expected);
        TestTrue(*FString::Printf(TEXT("%s authored material has its actual shader"), *Item.Name), Item.Submitted && !Item.Fallback);
    }
    return true;
}

#endif
