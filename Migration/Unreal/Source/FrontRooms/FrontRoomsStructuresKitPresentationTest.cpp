#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresKitPresentation.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsKitRowDrySigns,"FrontRooms.Structures.KitRow.DrySigns",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsKitRowDrySigns::RunTest(const FString&)
{
    using FrontRoomsStructuresKitPresentation::FState;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("An isolated world mounts the same original KIT signs as the map"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    FState State;
    ON_SCOPE_EXIT
    {
        State.Reset();
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    if (!TestTrue(TEXT("Baked grid and signs use the shared authored faces and finishes"),State.Build(*World))) return false;
    TInlineComponentArray<UPrimitiveComponent*> Draws;
    State.GetOwner()->GetComponents(Draws);
    int32 MarkCount=0,SmallLabels=0,MainText=0,MainRules=0,MainPosts=0,Blocking=0;
    const UPrimitiveComponent* MainPanel=nullptr;
    for (const auto* Draw:Draws)
    {
        Blocking+=Draw->GetCollisionEnabled()!=ECollisionEnabled::NoCollision;
        SmallLabels+=Draw->ComponentHasTag(TEXT("KitRowLabelText"));
        MainText+=Draw->ComponentHasTag(TEXT("KitRowMainText"));
        MainRules+=Draw->ComponentHasTag(TEXT("KitRowMainRule"));
        MainPosts+=Draw->ComponentHasTag(TEXT("KitRowMainPost"));
        if (Draw->ComponentHasTag(TEXT("KitRowMainPanel"))) MainPanel=Draw;
        if (const auto* Marks=Cast<UInstancedStaticMeshComponent>(Draw)) MarkCount+=Marks->GetInstanceCount();
        if (const auto* Label=Cast<UWidgetComponent>(Draw))
            TestTrue(TEXT("Source text stays on a depth-tested, single-faced world widget"),
                Label->GetSlateWidget().IsValid() && Label->GetWidgetSpace()==EWidgetSpace::World && !Label->GetTwoSided());
    }
    TestEqual(TEXT("The 16 floor lines, 28 gauge steps, and two caps are native"),MarkCount,46);
    TestTrue(TEXT("All twelve plinth and both void labels plus the complete main sign are mounted"),
        SmallLabels==14 && MainText==1 && MainRules==5 && MainPosts==2);
    TestTrue(TEXT("Only the original main panel blocks the player"),
        Blocking==1 && MainPanel && MainPanel->GetCollisionEnabled()!=ECollisionEnabled::NoCollision);
    if (MainPanel)
    {
        TestTrue(TEXT("The main source panel is 1.2 m wide and 0.975 m tall"),
            MainPanel->GetComponentScale().Equals(FVector(.03,1.2,.975),.0001));
        TestTrue(TEXT("The panel hangs from the original 2.05 m top edge"),
            FMath::IsNearlyEqual(MainPanel->GetComponentLocation().Z+48.75,205.,.003));
    }
    State.Reset();
    TestNull(TEXT("Unloading KIT releases all of the presentation"),State.GetOwner());
    return !HasAnyErrors();
}

#endif
