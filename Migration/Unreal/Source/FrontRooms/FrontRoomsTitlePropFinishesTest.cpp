#include "FrontRoomsTitleVignetteArt.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Algo/AnyOf.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "../../../UnrealCore/FrontRoomsTitleProgramme.hpp"

/**
 * The title's rooms name the finishes of a model in the order of the source's own import, level by level. Ours can have them in another
 * order, and a model that was made again can have more of them: then the counter's front would wear the oak of its top.
 */
IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitlePropFinishesTest, "FrontRooms.Title.PropFinishes",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitlePropFinishesTest::RunTest(const FString&)
{
    using frontrooms::migration::TitleFamily;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("A world for the title's rooms"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    USceneComponent* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FString Error;
    const auto Catalog = FrontRoomsTitleVignetteArt::FCatalog::Load(Error);
    if (!TestTrue(FString::Printf(TEXT("The title rooms load (%s)"), *Error), Catalog.IsValid())) return false;
    int32 Rooms = 0, Finishes = 0;
    TSet<FString> Seen, Mixed;
    const auto BaseName = [](UMaterialInterface* Material) { return Material ? Material->GetBaseMaterial()->GetFName() : NAME_None; };
    for (int32 Family = 0; Family <= int32(TitleFamily::Dock); ++Family)
    {
        FrontRoomsTitleVignetteArt::FInstance Art;
        ON_SCOPE_EXIT { Art.Destroy(); };
        if (!Catalog->Attach(*Owner, *Root, TitleFamily(Family), nullptr, Art)) continue;
        ++Rooms;
        for (const auto& Entry : Art.Parts)
        {
            const auto* Part = Cast<UStaticMeshComponent>(Entry.Get());
            const UStaticMesh* Mesh = Part ? Part->GetStaticMesh() : nullptr;
            if (!Mesh) continue;
            const FString Name = Mesh->GetName();
            TArray<FName> Own, Worn;
            for (int32 Slot = 0; Slot < Part->GetNumMaterials(); ++Slot)
            {
                Own.Add(BaseName(FrontRoomsSurfaceBinding::PrepareForDraw(Mesh->GetMaterial(Slot))));
                Worn.Add(BaseName(Part->GetMaterial(Slot)));
            }
            // A room may dress a model in something else on purpose. The same finishes in another order are never meant.
            TArray<FName> Sorted[] = {Own, Worn};
            for (auto& Names : Sorted) Names.Sort(FNameLexicalLess());
            if (Sorted[0] != Sorted[1]) continue;
            Seen.Add(Name);
            Finishes += Own.Num();
            if (Own != Worn) Mixed.Add(Name);
        }
    }
    for (const FString& Name : Mixed) AddError(FString::Printf(TEXT("%s wears its own finishes in another order"), *Name));
    AddInfo(FString::Printf(TEXT("%d rooms, %d models, %d finishes"), Rooms, Seen.Num(), Finishes));
    for (const TCHAR* Shown : {TEXT("Kit_StationCounter_Run120"), TEXT("Kit_WaterCooler")})
        TestTrue(FString::Printf(TEXT("The title shows %s"), Shown), Algo::AnyOf(Seen, [&](const FString& Name) { return Name.StartsWith(Shown); }));
    return !HasAnyErrors();
}

#endif
