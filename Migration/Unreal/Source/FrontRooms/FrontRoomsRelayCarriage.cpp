#include "FrontRoomsRelayCarriage.h"

namespace
{
    // Signed centimetres to the wall's middle plane, measured from the boots.
    constexpr float FoldFrom = 160.f;
    constexpr float FoldFull = 110.f;
    constexpr float UnfoldFrom = 60.f;
    constexpr float UnfoldDone = 95.f;
    constexpr float FoldSeconds = .14f;
    constexpr float UnfoldSeconds = .22f;
    /** A running body starts to fold this much earlier. */
    constexpr float FoldLeadSeconds = .06f;
    constexpr float TravelIn = -62.f;
    constexpr float TravelOut = 60.f;
    constexpr float TravelSpeed = 800.f;

    constexpr float LineUpFrom = 200.f;
    constexpr float LineUpDone = 70.f;
    constexpr float LineUpSpeed = 400.f;
    constexpr float TurnReach = 160.f;
    constexpr float TurnLeadSeconds = .25f;
    constexpr float AimBehindCm = 80.f;
    // The pursuer turns to where it goes next this far behind the wall.
    constexpr float PastWallCm = 35.f;

    // Boots to a shut leaf: room for the hood when the chest is thrown at it.
    constexpr float StandLow = 134.f;
    constexpr float StandStd = 127.f;
    constexpr float StandTall = 86.f;
    constexpr float StandSoftCm = 25.f;
    constexpr float StandInSpeed = 300.f;
    // From higher up the fist would not reach the leaf, and there would be no time left to fold when it gives way.
    constexpr float StoopCm = 330.f;
    constexpr float StoopFrom = 340.f;

    // The hood goes ahead of the boots.
    constexpr float LeadLow = 101.f;
    constexpr float LeadStd = 108.f;
    constexpr float LeadTall = 72.f;
    constexpr float WallClearCm = 5.f;
    constexpr float WallBackMax = 80.f;
    constexpr float WallOutSpeed = 500.f;
    constexpr float WallInSpeed = 120.f;

    constexpr float StrikeSeconds = .10f;
    constexpr float DwellSeconds = .05f;
    constexpr float LeanDegrees = 14.f;
    constexpr float FinalLeanDegrees = 22.f;
    constexpr float WindUpLeanDegrees = 6.f;

    float Ease(float T)
    {
        T = FMath::Clamp(T, 0.f, 1.f);
        return T * T * (3.f - 2.f * T);
    }

    float Smooth(float From, float To, float Value) { return Ease((Value - From) / (To - From)); }

    float Toward(float Current, float Goal, float Step) { return Current + FMath::Clamp(Goal - Current, -Step, Step); }

    float YawOf(const FVector& Direction) { return FMath::RadiansToDegrees(FMath::Atan2(Direction.Y, Direction.X)); }
}

FFrontRoomsRelayBlows FFrontRoomsRelayBlows::Read(int32 Struck, int32 Count, float Seconds, float From, float Clock)
{
    // Two blows a second. The last falls a tenth before the leaf gives, and the one before it keeps clear of the last.
    const int32 Final = Count - 1;
    const auto At = [&](int32 Blow)
    {
        const float Last = Seconds - .1f;
        return (Blow >= Final ? Last : Blow == Final - 1 ? FMath::Min(Final * .5f, Last - .3f) : (Blow + 1) * .5f) - From;
    };
    FFrontRoomsRelayBlows Blows;
    Blows.Clock = Clock;
    Blows.BreakAt = Seconds - From;
    // A leaf it has struck before begins with those blows behind it.
    if (Struck > 0 && At(Struck - 1) > 0.f) Blows.Last = FMath::Min(At(Struck - 1), Clock);
    if (Struck <= Final) Blows.Next = At(Struck);
    Blows.bLastWasFinal = Struck > Final;
    Blows.bNextIsFinal = Struck == Final;
    return Blows;
}

void FFrontRoomsRelayCarriage::FWay::Measure(const FVector& Feet)
{
    Side = FVector(-Through.Y, Through.X, 0.);
    const FVector Offset = Feet - Centre;
    Along = Offset | Through;
    Across = Offset | Side;
}

void FFrontRoomsRelayCarriage::Reset(const FTransform& Feet)
{
    Carried = {};
    Carried.Root = Feet;
    Ahead = Passed = {};
    LastFeet = Feet.GetLocation();
    Pull = FVector::ZeroVector;
    StandBackCm = WallBackCm = HeightCm = 0.f;
    Yaw = Feet.Rotator().Yaw;
}

void FFrontRoomsRelayCarriage::FindWays(const FVector& Feet, const FVector& Facing, const FFrontRoomsRelayStage& Stage)
{
    // The one it was about to pass is passed once the boots are over its plane.
    if (Ahead.bSet)
    {
        Ahead.Measure(Feet);
        if (Ahead.Along > 0. && FMath::Abs(Ahead.Across) <= Ahead.HalfCm + 60.) Passed = Ahead;
    }
    Ahead = {};
    for (const auto& Opening : Stage.Openings)
    {
        FWay Way;
        Way.bSet = true;
        Way.Centre = Opening.Centre;
        Way.HalfCm = Opening.HalfCm;
        Way.LeafDegrees = Opening.LeafDegrees;
        Way.bAhead = Opening.bAhead;
        Way.Through = Opening.bAhead || (Facing | Opening.Through) >= 0. ? Opening.Through : -Opening.Through;
        Way.Measure(Feet);
        if (Way.Along > 0.) continue;
        if (!Way.bAhead)
        {
            // It only stands before this one. It counts when the body looks into it.
            const double Cos = Facing | Way.Through;
            if (Cos < .35 || FMath::Abs(Way.Across - (Facing | Way.Side) * Way.Along / Cos) > Way.HalfCm + 25.) continue;
        }
        if (!Ahead.bSet || Way.bAhead > Ahead.bAhead || (Way.bAhead == Ahead.bAhead && Way.Along > Ahead.Along)) Ahead = Way;
    }
    if (!Passed.bSet) return;
    Passed.Measure(Feet);
    const bool bTurnedBack = Ahead.bSet && Ahead.Centre.Equals(Passed.Centre, 1.);
    // Long arms trail by the wall for a while.
    if (bTurnedBack || Passed.Along <= 0. || Passed.Along > 220. + StandBackCm || FMath::Abs(Passed.Across) > Passed.HalfCm + 170.)
        Passed = {};
}

const FFrontRoomsRelayCarried& FFrontRoomsRelayCarriage::Advance(const FTransform& Feet, const FFrontRoomsRelayStage& Stage,
    float DeltaSeconds)
{
    const float Dt = FMath::Clamp(DeltaSeconds, 0.f, .1f);
    const FVector At = Feet.GetLocation();
    if (FVector::DistSquared(At, LastFeet) > FMath::Square(300.)) Reset(Feet);
    const double Speed = Dt > 0.f ? FVector::Dist2D(At, LastFeet) / Dt : 0.;
    LastFeet = At;
    const float Heading = Feet.Rotator().Yaw;
    FindWays(At, Feet.GetUnitAxis(EAxis::X), Stage);

    const float Opened = Ahead.bSet ? Smooth(20.f, 50.f, Ahead.LeafDegrees) : 1.f;
    const bool bStoops = Ahead.bSet && Ahead.bAhead && Opened < 1.f && Ahead.Along > -StoopFrom;
    Carried.CeilingCm = bStoops ? FMath::Min(Stage.CeilingCm, StoopCm) : Stage.CeilingCm;
    // As fast as the body itself takes to another height.
    HeightCm = HeightCm <= 0.f ? Carried.CeilingCm :
        FMath::Lerp(HeightCm, Carried.CeilingCm, 1.f - FMath::Exp(-Dt / (Carried.CeilingCm < HeightCm ? .25f : 1.f)));
    Carried.LowShare = 1.f - Smooth(240.f, 290.f, HeightCm);
    Carried.TallShare = Smooth(400.f, 520.f, HeightCm);
    const float StdShare = FMath::Max(0.f, 1.f - Carried.LowShare - Carried.TallShare);
    const auto ByHeight = [&](float Low, float Std, float Tall)
    {
        return Low * Carried.LowShare + Std * StdShare + Tall * Carried.TallShare;
    };

    // A shut leaf holds the body off while the pursuer stands right at it.
    float StandGoal = 0.f;
    if (Ahead.bSet && Opened < 1.f)
    {
        const float Near = Ahead.Along + ByHeight(StandLow, StandStd, StandTall);
        const float Held = Near <= -StandSoftCm ? 0.f : Near >= StandSoftCm ? Near : FMath::Square(Near + StandSoftCm) / (4.f * StandSoftCm);
        StandGoal = Held * (1.f - Opened);
        if (StandGoal > 0.f) StandBackAlong = Ahead.Through;
    }
    // Once the leaf gives way it goes in, but not upright.
    const float MayGoIn = Ahead.bSet && Opened > 0.f ? Smooth(.5f, .95f, Carried.DoorWeight) : 1.f;
    StandBackCm = FMath::Max(StandGoal, StandBackCm - StandInSpeed * MayGoIn * Dt);

    const auto BodyAlong = [&](const FWay& Way) { return Way.Along - StandBackCm * (StandBackAlong | Way.Through); };
    const auto FoldFor = [&](double Along)
    {
        return Along <= 0. ? 1.f - Smooth(FoldFull, FoldFrom, -Along - Speed * FoldLeadSeconds) : 1.f - Smooth(UnfoldFrom, UnfoldDone, Along);
    };
    const double AheadAlong = Ahead.bSet ? BodyAlong(Ahead) : -1000.;
    const double PassedAlong = Passed.bSet ? BodyAlong(Passed) : 1000.;
    // Along the wall towards an opening it stays upright until the opening itself is near.
    const double AheadReach = Ahead.bAhead ? -FMath::Max(-Ahead.Along, FVector::Dist2D(At, Ahead.Centre) - 60.) : Ahead.Along;
    const float AheadFold = Ahead.bSet ? FoldFor(AheadReach) * Opened : 0.f;
    const float PassedFold = Passed.bSet ? FoldFor(PassedAlong) : 0.f;
    const bool bPassing = PassedFold >= AheadFold;
    const float FoldGoal = FMath::Max(AheadFold, PassedFold);
    if (FoldGoal > 0.f)
    {
        const float Travel = FMath::Clamp(static_cast<float>(bPassing ? PassedAlong : AheadAlong), TravelIn, TravelOut);
        Carried.DoorTravelCm = Carried.DoorWeight > 0.f ? Toward(Carried.DoorTravelCm, Travel, TravelSpeed * Dt) : Travel;
    }
    Carried.DoorWeight = Toward(Carried.DoorWeight, FoldGoal, Dt / (FoldGoal > Carried.DoorWeight ? FoldSeconds : UnfoldSeconds));

    // Line up with the opening and look through it, until the back is out of the frame too.
    if (!Stage.bFrozen)
    {
        const auto PullFor = [](const FWay& Way)
        {
            const double Room = FMath::Max(0., Way.HalfCm - static_cast<double>(FoldedHalfCm));
            return Way.Side * (FMath::Clamp(Way.Across, -Room, Room) - Way.Across);
        };
        FVector PullGoal = FVector::ZeroVector;
        float YawGoal = Heading;
        const FVector Boots = At + Pull - StandBackAlong * StandBackCm;
        if (Ahead.bSet && Ahead.bAhead)
        {
            PullGoal = PullFor(Ahead) * (1.f - Smooth(LineUpDone, LineUpFrom, -AheadAlong));
            const float Share = 1.f - Smooth(TurnReach, TurnReach + FMath::Max(1., Speed * TurnLeadSeconds), FVector::Dist2D(Boots, Ahead.Centre));
            YawGoal += Share * FMath::FindDeltaAngleDegrees(YawGoal, YawOf(Ahead.Centre + Ahead.Through * AimBehindCm - Boots));
        }
        if (Passed.bSet)
        {
            PullGoal = FMath::Lerp(PullGoal, PullFor(Passed), PassedAlong <= 0. ? 1.f : 1.f - Smooth(30.f, 105.f, PassedAlong));
            const float Share = PassedAlong <= 0. ? 1.f : 1.f - Smooth(PastWallCm, 85.f, PassedAlong);
            YawGoal += Share * FMath::FindDeltaAngleDegrees(YawGoal, YawOf(Passed.Through));
        }
        Yaw = FRotator::NormalizeAxis(Yaw + FMath::Clamp(FMath::FindDeltaAngleDegrees(Yaw, YawGoal),
            -TurnDegreesPerSecond * Dt, TurnDegreesPerSecond * Dt));
        Pull += (PullGoal - Pull).GetClampedToMaxSize(LineUpSpeed * Dt);
    }

    const float WallGoal = Stage.ClearAheadCm ? FMath::Clamp(ByHeight(LeadLow, LeadStd, LeadTall) + WallClearCm -
        *Stage.ClearAheadCm, 0.f, WallBackMax) * (1.f - FoldGoal) : 0.f;
    WallBackCm = WallGoal > WallBackCm ? FMath::Min(WallGoal, WallBackCm + WallOutSpeed * Dt) :
        FMath::Max(WallGoal, WallBackCm - WallInSpeed * Dt);

    const FRotator Turn(0., Yaw, 0.);
    const FVector Stand = At + Pull - StandBackAlong * StandBackCm - Turn.Vector() * WallBackCm + Stage.Aside;
    Carried.bStepping = Dt > 0.f && FVector::Dist2D(Stand, Carried.Root.GetLocation()) > 15. * Dt;
    Carried.Root = FTransform(Turn, Stand, Feet.GetScale3D());

    const FWay& Beside = Passed.bSet && (!Ahead.bSet || PassedAlong < -AheadAlong) ? Passed : Ahead;
    Carried.bInOpening = Beside.bSet;
    if (Beside.bSet)
    {
        Carried.Centre = Beside.Centre;
        Carried.Through = Beside.Through;
        Carried.HalfCm = Beside.HalfCm;
    }
    AdvanceBlows(Stage.Blows, Dt);
    return Carried;
}

void FFrontRoomsRelayCarriage::AdvanceBlows(const TOptional<FFrontRoomsRelayBlows>& Blows, float DeltaSeconds)
{
    const bool bStriking = Blows && Blows->Clock < Blows->BreakAt + StrikeSeconds;
    Carried.HammerWeight = Toward(Carried.HammerWeight, bStriking ? 1.f : 0.f, DeltaSeconds / .16f);
    if (Carried.HammerWeight <= 0.f) return;
    if (!bStriking)
    {
        Carried.HammerLean *= 1.f - Carried.DoorWeight;
        return;
    }

    // Draw back, hang there, and come down so that the fist is on the leaf in the frame of the blow.
    const float Clock = Blows->Clock;
    float Back = 0.f;
    if (!Blows->Last) Back = Ease(Clock / .3f);
    else if (Blows->Next)
    {
        const float Rise = FMath::Clamp(*Blows->Next - *Blows->Last - StrikeSeconds - DwellSeconds - .04f, .08f, .26f);
        Back = Ease((Clock - *Blows->Last - DwellSeconds) / Rise);
    }
    const float Left = Blows->Next ? *Blows->Next - Clock : TNumericLimits<float>::Max();
    if (Left < StrikeSeconds) Back *= 1.f - FMath::Square(1.f - FMath::Max(0.f, Left) / StrikeSeconds);
    const bool bFinal = Left < StrikeSeconds ? Blows->bNextIsFinal : Blows->bLastWasFinal;
    const float Thrown = (bFinal ? FinalLeanDegrees : LeanDegrees) * (Blows->Last ? 1.f : Ease(Clock / .25f));
    Carried.HammerBack = Back;
    Carried.HammerLean = ((1.f - Back) * Thrown - Back * WindUpLeanDegrees) * (1.f - Carried.DoorWeight);
}
