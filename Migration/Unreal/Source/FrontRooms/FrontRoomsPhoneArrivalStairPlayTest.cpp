#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsCampaign.h"
#include "FrontRoomsCampaignFloorTestAccess.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPlayStart.h"

#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "EngineUtils.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"

namespace
{
    const FString DepartingNoteId=TEXT("test:outgoing-stair-note");

    int32 CountStairs(const FFrontRoomsPhoneRecords& Records,int32 Floor)
    {
        const auto* Record=Records.Floor(Floor);
        int32 Count=0;
        if (Record)
            for (const auto& Mark:Record->Marks)
                if (Mark.Kind==EFrontRoomsPhoneMapMark::StairDoor) ++Count;
        return Count;
    }

    class FPhoneArrivalStairPlay : public IAutomationLatentCommand
    {
    public:
        explicit FPhoneArrivalStairPlay(FAutomationTestBase& InTest):Test(InTest)
        {
            FParse::Value(FCommandLine::Get(),TEXT("FrontRoomsPhoneStairArrival="),RequestedArrival);
        }

        bool Update() override
        {
            namespace Access=FrontRoomsCampaignFloorTestAccess;
            auto* View=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=View ? View->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Incoming StairDoor record timed out, route phase %d, type %s."),
                    Route.GetPhase(),*RequestedArrival));
                return true;
            }
            if (!Mode || !Player || !View->Viewport) return false;
            auto* Map=Mode->GetRuntimeWorld();
            auto* Pawn=Player->GetPawn<AFrontRoomsProceduralPreviewCharacter>();
            auto* Phone=Map ? Map->GetPhone() : nullptr;
            if (!Phone || !PhoneInHand.Ready(*Map) || !Phone->IsLiveForPhone() || !Pawn || Player->GetViewTarget()!=Pawn || Mode->IsAtTitle())
            {
                if (Mode->IsAtTitle() && FPlatformTime::Seconds()>=NextSpace)
                {
                    for (auto Input:{IE_Pressed,IE_Released})
                        Player->InputKey(FInputKeyEventArgs(View->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            EKeys::SpaceBar,Input,FPlatformTime::Cycles64()));
                    NextSpace=FPlatformTime::Seconds()+.75;
                }
                return false;
            }
            const auto& Records=Phone->GetRecords();
            const int32 Floor=Map->GetOpeningFloor();
            if (!bMeasuredDeparture)
            {
                if (Floor!=1 || Player->IsMoveInputIgnored()) return false;
                const auto* Exit=Map->GetExitInteraction();
                const auto Edge=Map->GetExitDoorEdge();
                if (!Exit || !Exit->IsActive() || !Exit->IsExitDoor(Edge)) return false;
                bWalkable=Map->GetOutgoingStair()!=nullptr;
                const FString Actual=bWalkable ? TEXT("Walkable") : TEXT("C22");
                if (!Test.TestTrue(TEXT("The actual first floor uses the requested source stairs variant"),
                    RequestedArrival.IsEmpty() || RequestedArrival.Equals(Actual,ESearchCase::IgnoreCase)) ||
                    !Test.TestTrue(TEXT("The initial campaign begins with no incoming stair mark on either floor"),
                        CountStairs(Records,1)==0 && CountStairs(Records,2)==0) ||
                    !Test.TestTrue(TEXT("The actual first EXIT edge faces source map north"),Edge.bNorth)) return true;
                // Source FrontRooms3DGame uses N'=N under a walkable X1, or X's north neighbour for C22.
                ArrivalCell=Edge.Cell+(bWalkable ? FIntPoint::ZeroValue : FIntPoint(0,2));
                FFrontRoomsPhoneDocument Note;
                Note.Id=DepartingNoteId;
                Note.Floor=1;
                Note.Note=TEXT("The outgoing EXIT note is struck on real descent.");
                Note.NoteUse=FFrontRoomsPhoneRecords::StairDoorCondition(1);
                Phone->FilePhoneDocument(MoveTemp(Note));
                const auto* Filed=Records.FindDocument(DepartingNoteId);
                if (!Test.TestTrue(TEXT("The outgoing note is active before taking the actual EXIT"),
                    Filed && !Records.IsNoteUsed(*Filed))) return true;
                bMeasuredDeparture=true;
            }
            if (!bMeasuredArrival)
            {
                const auto Progress=Route.Update(Test,*Map,*Pawn,*Player,*View);
                if (Progress==Access::EProgress::Failed) return true;
                if (Progress==Access::EProgress::Waiting) return false;
                const auto* Filed=Records.FindDocument(DepartingNoteId);
                if (!Test.TestTrue(TEXT("The actual old-floor EXIT still consumes its own note condition"),
                    Filed && Records.IsNoteUsed(*Filed)) || !CheckMark(Records,Floor) ||
                    !MatchRealIncomingDoor(*Map)) return true;

                // Existing phone APIs may see the same address again. A second input remains a single spot.
                const uint32 Revision=Records.GetRevision();
                Phone->AddMapMark(2,EFrontRoomsPhoneMapMark::StairDoor,ArrivalCell);
                if (!Test.TestTrue(TEXT("The already registered physical stair mark deduplicates on repeat"),
                    Records.GetRevision()==Revision && CountStairs(Records,2)==1)) return true;
                bMeasuredArrival=true;
                ReadyFrame=GFrameCounter+12;
                return false;
            }
            if (GFrameCounter<ReadyFrame) return false;
            CheckMark(Records,Floor);
            return true;
        }

    private:
        bool CheckMark(const FFrontRoomsPhoneRecords& Records,int32 Floor)
        {
            const auto* B1=Records.Floor(2);
            Test.AddInfo(FString::Printf(TEXT("Actual %s arrival address %s; Level 0 stair marks %d, B1 stair marks %d."),
                bWalkable?TEXT("Walkable"):TEXT("C22"),*ArrivalCell.ToString(),CountStairs(Records,1),CountStairs(Records,2)));
            return Test.TestTrue(TEXT("Only B1 records one incoming stair, exactly on the room side of the real arrival"),
                Floor==2 && CountStairs(Records,1)==0 && CountStairs(Records,2)==1 && B1 &&
                B1->Marks.Contains(FFrontRoomsPhoneMapMark{EFrontRoomsPhoneMapMark::StairDoor,ArrivalCell}));
        }

        bool MatchRealIncomingDoor(AFrontRoomsProceduralWorld& Map)
        {
            constexpr double Tile=frontrooms::migration::MapConstants::CellSizeMeters*100.;
            const FTransform Origin=Map.GetActorTransform();
            const auto* Stair=bWalkable ? Map.GetWalkableStair() : nullptr;
            if (Stair)
            {
                const FVector Far=Stair->ToWorld(frontrooms::migration::WalkableStairGeometry::FarDoorPoint);
                const FVector Cell=Origin.InverseTransformPosition(Far-Origin.GetUnitAxis(EAxis::X)*(.25*Tile));
                const FIntPoint Actual(FMath::FloorToInt32(Cell.Y/Tile),FMath::FloorToInt32(Cell.X/Tile));
                return Test.TestTrue(TEXT("Walkable arrival mark belongs to the south room-side cell of its materialized far leaf"),
                    Stair->GetFarDoor() && Actual==ArrivalCell);
            }
            if (bWalkable) return Test.TestTrue(TEXT("The walked stairs retain their actual arrival shell"),false);
            const double Plane=ArrivalCell.Y*Tile;
            const double Middle=(ArrivalCell.X+.5)*Tile;
            for (TActorIterator<AFrontRoomsStreamedDoor> It(Map.GetWorld());It;++It)
            {
                const FVector Hinge=Origin.InverseTransformPosition(It->GetActorLocation());
                if (It->GetOwner()==&Map && It->GetEdgeKey()==FFrontRoomsDoorEdgeKey{} &&
                    FMath::IsNearlyEqual(Hinge.X,Plane,20.) && FMath::Abs(Hinge.Y-Middle)<90.)
                    return Test.TestTrue(TEXT("C22 arrival mark lies just north of the materialized vestibule leaf"),true);
            }
            return Test.TestTrue(TEXT("C22 arrival mark lies just north of the materialized vestibule leaf"),false);
        }

        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+80.;
        FrontRoomsPlayStart::FPhoneInHand PhoneInHand;
        FrontRoomsCampaignFloorTestAccess::FFirstLowerFloor Route;
        FIntPoint ArrivalCell=FIntPoint::ZeroValue;
        FString RequestedArrival;
        double NextSpace=0.;
        uint64 ReadyFrame=0;
        bool bWalkable=false,bMeasuredDeparture=false,bMeasuredArrival=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPhoneArrivalStairPlay,"FrontRooms.Phone.Play.ArrivalStair",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsPhoneArrivalStairPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FPhoneArrivalStairPlay(*this));
    return true;
}

#endif
