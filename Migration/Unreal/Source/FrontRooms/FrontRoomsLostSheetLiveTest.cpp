#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsLostHelpComponent.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    using namespace frontrooms::migration;

    // The Unity SheetWallPure opening with an actual UE visibility blocker,
    // frame mesh, rendered print, and phone records.
    class FSheetRoom final : public LostSheetMap
    {
    public:
        bool IsBuilt(GridCoord Cell) const override
        {
            return Cell == GridCoord{1, 1} || (Cell.y == 2 && Cell.x >= 0 && Cell.x <= 2);
        }

        EdgeKind Edge(GridCoord A, GridCoord B) const override
        {
            if (B.x < A.x || B.y < A.y) std::swap(A, B);
            if (A == GridCoord{1, 1} && B == GridCoord{1, 2}) return EdgeKind::Door;
            if (A.y == 2 && B.y == 2 && IsBuilt(A) && IsBuilt(B)) return EdgeKind::Open;
            return EdgeKind::Wall;
        }

        bool Passable(GridCoord A, GridCoord B) const override
        {
            return Edge(A, B) != EdgeKind::Wall;
        }

        bool RoomExcluded(GridCoord Cell) const override { return false; }

        std::vector<GridCoord> Room(GridCoord Cell) const override
        {
            if (!IsBuilt(Cell)) return {};
            if (Cell.y == 1) return {Cell};
            return {{0, 2}, {1, 2}, {2, 2}};
        }

        std::optional<SheetPoint> Crossing(GridCoord A, GridCoord B) const override
        {
            const auto Line = lost_sheet_detail::EdgeFrame::For(A, B);
            return Line.start + Line.axis * 1.5f;
        }

        std::optional<SheetSpan> Opening(GridCoord A, GridCoord B) const override
        {
            if (Edge(A, B) == EdgeKind::Door) return SheetSpan{1.f, 2.f};
            return std::nullopt;
        }

        bool HingeHigh(GridCoord A, GridCoord B) const override { return false; }
        bool Routed(GridCoord Cell) const override { return true; }
        int32 Seed() const override { return 20261112; }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLostSheetLiveTest, "FrontRooms.LostHelp.ReadSheet",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLostSheetLiveTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Physical sheet fixture world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    AActor* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Owner->AddInstanceComponent(Root);
    Root->RegisterComponent();
    auto* Help = NewObject<UFrontRoomsLostHelpComponent>(Owner);
    Owner->AddInstanceComponent(Help);
    Help->RegisterComponent();
    auto* Phone = NewObject<UFrontRoomsPlayerPhoneComponent>(Owner);
    Owner->AddInstanceComponent(Phone);
    Phone->RegisterComponent();
    Phone->StartPhoneRun();

    // A door or wall occluder separates the approach from the next room.
    auto* Screen = NewObject<UBoxComponent>(Owner);
    Screen->SetupAttachment(Root);
    Screen->SetRelativeLocation(FVector(600, 450, 140));
    Screen->SetBoxExtent(FVector(6, 440, 140));
    Screen->SetCollisionProfileName(TEXT("BlockAll"));
    Owner->AddInstanceComponent(Screen);
    Screen->RegisterComponent();

    FSheetRoom Grid;
    FFrontRoomsLostHelpCallbacks Bindings;
    Bindings.Grid = &Grid;
    Bindings.FindChunk = [Root](GridCoord) { return TOptional<FFrontRoomsLostHelpChunk>(FFrontRoomsLostHelpChunk{Root, 0, true}); };
    Bindings.RouteFrom = [](GridCoord C) { return TArray<FIntPoint>{FIntPoint(C.x, C.y), FIntPoint(C.x, C.y + 1)}; };
    Bindings.ClassifyBlocker = [Screen](const UPrimitiveComponent& Component)
    {
        return &Component == Screen ? EFrontRoomsSheetBlocker::Architecture : EFrontRoomsSheetBlocker::Ignore;
    };

    FFrontRoomsLostHelpFrame Frame;
    Frame.Floor = 2;
    Frame.bLostSheet = true;
    Frame.Phone = Phone;
    Frame.PlayerCell = {1, 1};
    Frame.Forward = FVector::ForwardVector;
    Frame.Velocity = FVector::ForwardVector * 100.0;
    Frame.RouteMetres = 78.f;
    Frame.Play.goal = LostGoal{{20, 20}, false};
    Frame.Play.dt = .05f;
    Frame.bExitLocked = true;
    for (int32 Step = 0; Step < 370; ++Step)
    {
        Frame.Play.now = Step * .05f;
        Frame.Feet = FVector(Step % 2 ? 500 : 400, 450, 0);
        Frame.Eye = Frame.Feet + FVector(0, 0, 156);
        Help->TickLostHelp(Frame, Bindings);
    }
    TestEqual(TEXT("Lost walk reaches the physical sheet cadence"), Help->LostStage(), 2);

    UStaticMeshComponent* Mounted = nullptr;
    TInlineComponentArray<UStaticMeshComponent*> Meshes(Owner);
    for (UStaticMeshComponent* Mesh : Meshes)
        if (Mesh->GetName().StartsWith(TEXT("EGRESSLiveSheet")) && !Mesh->GetName().Contains(TEXT("Lens")))
            Mounted = Mesh;
    if (!TestNotNull(TEXT("A live framed sheet was generated behind architecture"), Mounted)) return false;

    Screen->DestroyComponent();
    Frame.Eye = Mounted->GetComponentLocation() + Mounted->GetForwardVector() * 90.f;
    Frame.Forward = -Mounted->GetForwardVector();
    const auto Read = Help->FindReadableSheet(Frame.Eye, Frame.Forward, 160.f, Bindings);
    if (!TestTrue(TEXT("Walking into the room exposes the physical sheet and its render target"),
        Read && Read->Print && Help->OpenSheet(Read->Id))) return false;

    Frame.Play.inspecting = true;
    Frame.Play.dt = 0.f;
    Frame.ReadDeltaSeconds = 5.1f;
    Help->TickLostHelp(Frame, Bindings);
    TestTrue(TEXT("Reading for five seconds stores and offers the phone map"), Help->PhoneOffered());
    TestTrue(TEXT("Phone action closes the paper and selects its actual floor"), Help->RaisePhoneFromSheet(*Phone, 5.1f, .2f));
    TestEqual(TEXT("The live handset receives the sheet's floor"), Phone->GetRequestedMapFloor(), 2);
    TestFalse(TEXT("The paper interaction closed"), Help->IsReadingSheet());
    Frame.ReadDeltaSeconds = 0.f;
    Help->TickLostHelp(Frame, Bindings);
    return true;
}

#endif
