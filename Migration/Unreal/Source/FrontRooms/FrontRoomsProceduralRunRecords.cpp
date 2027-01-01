#include "FrontRoomsProceduralWorld.h"

#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "FrontRoomsCaptions.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsProceduralOpening.h"
#include "FrontRoomsReception.h"
#include "FrontRoomsRelayRuntime.h"
#include "FrontRoomsRunRecords.h"

#include "../../../UnrealCore/FrontRoomsSteadyLamps.hpp"

namespace
{
    using namespace frontrooms::migration;
    using ERule = run_records::Rule;

    // How long after a sign the Relay still has to be seen for the sign to teach what it meant.
    constexpr float SignSeconds = 12.f;
    // A lamp flickered when it falls under this share of its own light.
    constexpr float FlickerUnder = .7f;
    const TCHAR* RulesPage = TEXT("codex:rules");
    constexpr double CellCm = MapConstants::CellSizeMeters * 100.;
}

/** The run's records and what the player has just noticed; the line a landing shows. */
struct FFrontRoomsRunRecords
{
    run_records::RunRecords Kept;
    TOptional<ERule> CaughtRule;
    int32 Floor = 1;
    float Clock = 0.f, NoiseAt = -SignSeconds, FlickerAt = -SignSeconds;

    // The phone's page: whether its words changed since it was filed, and whether a rule of this run is among them.
    bool bPageStale = true, bPageOnTop = false;
    FString PageLanguage;

    FString Shown;
    float ShownFor = 0.f;
    bool bHidden = false;
    TSharedPtr<SWidget> Overlay;
    TWeakObjectPtr<UGameViewportClient> Viewport;

    ~FFrontRoomsRunRecords()
    {
        if (Overlay && Viewport.IsValid()) Viewport->RemoveViewportWidgetContent(Overlay.ToSharedRef());
    }

    // Before what is held comes out at a landing or a catch.
    void Releasing()
    {
        bPageStale = true;
        bPageOnTop |= Kept.HeldCount() > 0;
    }

    void KeepPage(UFrontRoomsPlayerPhoneComponent& Phone)
    {
        if (!Phone.IsActive()) return;      // Floor 1's phone still lies on the desk.
        const auto* Page = Phone.GetRecords().FindDocument(RulesPage);
        if (Page && Page->bOpened && !bPageStale && Kept.MarkRead()) FrontRoomsRunRecords::Save(Kept.Save());
        const FString Language = FrontRoomsPhoneText::Language();
        if ((Page && !bPageStale && Language == PageLanguage) || (Kept.ShownCount() == 0 && !Kept.HasRecord())) return;
        FFrontRoomsPhoneDocument Document;
        Document.Id = RulesPage;
        Document.Title = FrontRoomsRunRecords::PageTitle(Language);
        Document.Place = FrontRoomsRunRecords::PagePlace(Kept, Language);
        Document.Body = FrontRoomsRunRecords::PageBody(Kept, Language);
        Document.bOpened = !Kept.UnreadShown();
        if (!Phone.FileRulesPage(MoveTemp(Document), bPageOnTop)) return;
        bPageStale = bPageOnTop = false;
        PageLanguage = Language;
    }
};

const run_records::RunRecords* AFrontRoomsProceduralWorld::GetRunRecords() const
{
    return RunRecords ? &RunRecords->Kept : nullptr;
}

TOptional<ERule> AFrontRoomsProceduralWorld::GetCaughtRule() const
{
    return RunRecords ? RunRecords->CaughtRule : TOptional<ERule>();
}

void AFrontRoomsProceduralWorld::BeginRunRecords()
{
    if (!Rules.bKeepRecords) return;
    RunRecords = MakeShared<FFrontRoomsRunRecords>();
    auto& Kept = RunRecords->Kept;
    const bool bNewWords = Kept.Load(FrontRoomsRunRecords::Load());
    if (Kept.BeginRun() || bNewWords) FrontRoomsRunRecords::Save(Kept.Save());
}

void AFrontRoomsProceduralWorld::LearnRule(ERule Rule)
{
    if (!RunRecords || !RunRecords->Kept.Learn(Rule)) return;
    FrontRoomsRunRecords::Save(RunRecords->Kept.Save());
    UE_LOG(LogTemp, Display, TEXT("FrontRooms records: learned %s"), UTF8_TO_TCHAR(run_records::Words(Rule)));
}

void AFrontRoomsProceduralWorld::CatchRunRecords(bool bCalledByNoise)
{
    if (!RunRecords || RunRecords->CaughtRule) return;
    RunRecords->Releasing();
    if (const auto Rule = RunRecords->Kept.Caught(bCalledByNoise)) RunRecords->CaughtRule = *Rule;
    RunRecords->ShownFor = 0.f;
    FrontRoomsRunRecords::Save(RunRecords->Kept.Save());
}

void AFrontRoomsProceduralWorld::TickRunRecords(float DeltaSeconds, bool bRelayTookNoise)
{
    if (!RunRecords || !Opening) return;
    auto& Run = *RunRecords;
    Run.Clock += DeltaSeconds;
    if (Run.Floor != Opening->Floor)
    {
        Run.Floor = Opening->Floor;
        Run.Kept.Reach(Run.Floor);
        Run.Releasing();
        Run.Kept.Landing(Run.Floor);
        FrontRoomsRunRecords::Save(Run.Kept.Save());
    }

    Run.KeepPage(*Phone);

    // The Relay is read here only to learn a rule once, never to tell where it is.
    if (bRelayTookNoise) Run.NoiseAt = Run.Clock;
    const FVector Feet = GetActorTransform().InverseTransformPosition(PlayerWorldLocation(LastFocus)) / CellCm;
    const auto Lamp = GetLampNow({FMath::FloorToInt32(Feet.Y), FMath::FloorToInt32(Feet.X)});
    if ((Lamp.meaning == lamps::LampMeaning::Relay || Lamp.meaning == lamps::LampMeaning::Out) &&
        Lamp.level < FlickerUnder * lamps::SteadyLevel(Lamp.kind)) Run.FlickerAt = Run.Clock;
    const bool bPerceived = RelayLayer->ReadSight().IsPerceived();
    if (bPerceived && Run.Clock - Run.NoiseAt < SignSeconds) LearnRule(ERule::ComesToSound);
    // Floor 1's scene behind the glass teaches this one too, by its own line of sight, whichever way the player looks.
    if (Run.Clock - Run.FlickerAt < SignSeconds && !Run.Kept.Knows(ERule::FlickerMeansNear) && (bPerceived || IsStagedRelayInSight()))
        LearnRule(ERule::FlickerMeansNear);

    Run.bHidden = Phone->IsReaderOpen() || Reception->IsCloseUpOpen();
    if (Run.bHidden) return;
    Run.ShownFor -= DeltaSeconds;
    if (Run.ShownFor > 0.f) return;
    if (const auto Line = Run.Kept.Next())
    {
        Run.Shown = FrontRoomsRunRecords::LandingLine(*Line, FrontRoomsPhoneText::Language());
        Run.ShownFor = Line->seconds;
        UE_LOG(LogTemp, Display, TEXT("FrontRooms records: %s"), *Run.Shown);
        UGameViewportClient* Viewport = GetWorld()->GetGameViewport();
        if (Viewport && !Run.Overlay)
        {
            Run.Overlay = FrontRoomsCaptions::MakeLandingLine([Kept = TWeakPtr<FFrontRoomsRunRecords>(RunRecords)]
            {
                const auto Records = Kept.Pin();
                return Records && !Records->bHidden && Records->ShownFor > 0.f ? Records->Shown : FString();
            });
            Run.Viewport = Viewport;
            Viewport->AddViewportWidgetContent(Run.Overlay.ToSharedRef(), 20);
        }
    }
}
