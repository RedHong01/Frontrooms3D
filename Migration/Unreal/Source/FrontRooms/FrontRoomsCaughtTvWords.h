#pragma once

#include "../../../UnrealCore/FrontRoomsCampaignRunStats.hpp"
#include "../../../UnrealCore/FrontRoomsCaughtTv.hpp"

#include "CoreMinimal.h"
#include "Fonts/SlateFontInfo.h"

struct FGeometry;
class FSlateWindowElementList;

// What the caught screen says, in the run's language, and the faces it is set in. The card that shows it otherwise fills this in.
struct FFrontRoomsCaughtTvFacts
{
    FString Title, Subtitle, Where, Retry, Key;
    TArray<FString> Numbers, Labels;                    // four of each
    TArray<TPair<FString, FString>> Log;                // more lines, each a label and its value
    TFunction<FSlateFontInfo(float Pixels)> Display, Serif, Detail, Mono;   // titles and labels, numbers and the sentence, the log, the key

    /** Adds one line to the log: its label ends at the first colon. */
    void Tell(FStringView Line);
};

// The facts of one catch. It stands beside the paper card (FrontRoomsCampaignCaught.cpp), whose words and faces these are.
enum class EFrontRoomsCaughtVenue : uint8;
// Without a language: the game's.
FFrontRoomsCaughtTvFacts FrontRoomsCaughtTvFactsOf(const frontrooms::migration::campaign_stats::Summary& Stats, EFrontRoomsCaughtVenue Venue,
    const FString& Language = FString());

// The words of one catch: beside the set, under it, or on its glass. Each row is a card; they come down a staircase from the right and leave
// as they came. Places, sizes and strengths are the approved films', in units of a 1920 x 1080 frame.
class FFrontRoomsCaughtTvWords final
{
public:
    using FPlan = frontrooms::migration::caughtTv::Plan;

    void Lay(const FPlan& Plan, const FFrontRoomsCaughtTvFacts& Facts, FIntPoint Frame);

    bool AreOnGlass() const { return bGlass; }
    // What they are painted on, in pixels: the frame, or the glass's own sheet.
    FIntPoint Sheet() const { return Page; }

    void Deal(float Seconds, bool bStill);              // seconds after their start
    void Undeal(float Seconds);                         // seconds after TRY AGAIN
    bool HaveStarted() const { return !Cards.IsEmpty() && Cards[0].Seen > 0.f; }
    bool AreWhole() const { return !Cards.IsEmpty() && !bLeaving && Cards.Last().Seen >= 1.f; }
    FBox2D RetryBox() const { return Hit; }             // on the sheet, with half a key of air round it

    // Sheet: a geometry whose units are the sheet's pixels.
    int32 Paint(const FGeometry& Sheet, FSlateWindowElementList& Elements, int32 Layer) const;

#if WITH_DEV_AUTOMATION_TESTS
    // What stands on the page: every row's ink, and the hairline or the key, whose baseline is its foot. In the sheet's pixels.
    struct FPiece
    {
        FString Words;
        int32 Card = 0;
        FBox2D Ink = FBox2D(ForceInit);
        float Baseline = 0.f, Left = 0.f;
        bool bOnKey = false;
    };
    TArray<FPiece> ReadForTest() const;
    float ReadScale() const { return Scale; }
#endif

private:
    struct FRow
    {
        FString Text;
        FSlateFontInfo Font;
        FVector2D At;                                   // its box's top left corner
        float Strength;
        bool bOnKey = false;                            // dark, on the key
    };

    struct FCard
    {
        TArray<FRow> Rows;
        FBox2D Block = FBox2D(ForceInit);               // the hairline, or the key
        float BlockStrength = 0.f, X = 0.f, Seen = 0.f, LeftX = 0.f, LeftSeen = 0.f;
        bool bHairline = false;
    };

    float Snap(float Units) const { return FMath::RoundToFloat(Units * Scale); }
    float Put(FCard& Card, const FString& Text, const FSlateFontInfo& Font, float X, float Baseline, float Strength, bool bCentred);
    float Paragraph(FCard& Card, const FString& Text, const FSlateFontInfo& Font, float X, float Width, float Baseline, float Pitch, float Strength);
    int32 MeasureLog(const FFrontRoomsCaughtTvFacts& Facts, const FSlateFontInfo& Font, float Width, float& ValueX, float& Block) const;
    float Log(const FFrontRoomsCaughtTvFacts& Facts, float Size, float X, float Width, float Above, float Gap, float Pitch, float Strength, bool bCentred);
    void Retry(const FFrontRoomsCaughtTvFacts& Facts, float Size, float X, float Middle, bool bCentred);

    TArray<FCard> Cards;
    FBox2D Hit = FBox2D(ForceInit);
    FIntPoint Page = FIntPoint::ZeroValue;
    float Scale = 1.f;                                  // pixels a unit
    bool bGlass = false, bLeaving = false;
};
