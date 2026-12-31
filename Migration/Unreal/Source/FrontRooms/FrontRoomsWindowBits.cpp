#include "FrontRoomsWindowBits.h"

#include "../../../UnrealCore/FrontRoomsGlassBits.hpp"
#include "../../../UnrealCore/FrontRoomsGlassFracture.hpp"
#include "Components/SceneComponent.h"
#include "FrontRoomsBreakDust.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsWindowFracture.h"
#include "GameFramework/Actor.h"

namespace
{
    namespace Rules = frontrooms::migration::glass_bits;
    using FPiece = frontrooms::migration::glass_fracture::Piece;
    using ELayer = UFrontRoomsBreakDust::ELayer;

    Rules::SlabPoint Slab(frontrooms::migration::glass_fracture::Point P)
    {
        return {static_cast<float>(P.x), static_cast<float>(P.y)};
    }

    std::vector<Rules::SlabPoint> Slab(const std::vector<frontrooms::migration::glass_fracture::Point>& Points)
    {
        std::vector<Rules::SlabPoint> Result;
        Result.reserve(Points.size());
        for (const auto& Point : Points) Result.push_back(Slab(Point));
        return Result;
    }
}

struct FFrontRoomsWindowBits::FWork
{
    using FBody = UFrontRoomsBreakDust::FBody;

    FWork(const FPattern& Pattern, const frontrooms::migration::WindowRest& Rest)
        : Glass(Pattern), Bits(Rest.seed, Rest.strikeSide, UFrontRoomsBreakDust::IsSmallDevice()) {}

    FPattern Glass;
    Rules::Bits Bits;
    TArray<FBody> Bodies;

    void Blow(int32 Stage)
    {
        const auto& Pattern = *Glass->Pattern;
        const auto Middles = [&Pattern](FPiece::Kind Kind)
        {
            std::vector<Rules::SlabPoint> Result;
            for (const auto& Piece : Pattern.pieces) if (Piece.kind == Kind) Result.push_back(Slab(Piece.centre));
            return Result;
        };
        const float Crater = static_cast<float>(Pattern.craterRadius);
        if (Stage == 1) Bits.FirstCrack(Slab(Pattern.firstChips), Slab(Pattern.impact), Crater);
        else if (Stage == 2) Bits.SecondCrack(Slab(Pattern.secondChips), Middles(FPiece::Kind::Core));
        else Bits.Shatter(Slab(Pattern.impact), Crater, Middles(FPiece::Kind::Tooth));
    }

    void Release(int32 Index, Rules::Vec Velocity)
    {
        const int32 Id = Glass->Shards[Index].Id;
        Bits.Shed(Slab(Glass->Pattern->pieces[Id].outline), Velocity, Id, Index, Glass->Shards.Num());
    }

    // The rules' x along the pane, y up, z through it, in metres, become the opening's Y, Z and X.
    void Lay(float Roughness)
    {
        constexpr int32 Shapes = Rules::Bits::Shapes;
        const int32 Capacity = UFrontRoomsBreakDust::Capacity(ELayer::Glass);
        const auto Cm = [](Rules::Vec V) { return FVector3f(V.z, V.x, V.y) * 100.f; };
        int32 Next[Shapes];
        for (int32 Shape = 0; Shape < Shapes; ++Shape) Next[Shape] = Shape;
        Bodies.Reset(Capacity);
        for (const auto& Bit : Bits.All())
        {
            // The mesh holds the eight shapes in turn, so every bit takes the next place of its own shape. The crumbs of falling
            // shards share a few shapes: when those are used up, the one with the most places left does as well.
            int32* Place = &Next[Bit.shape % Shapes];
            if (*Place >= Capacity) Place = std::min_element(Next, Next + Shapes);
            const int32 Slot = *Place;
            if (Slot >= Capacity) break;
            *Place += Shapes;
            if (Bodies.Num() <= Slot) Bodies.SetNumZeroed(Slot + 1);
            FQuat4f Turn(Bit.turn.z, Bit.turn.x, Bit.turn.y, Bit.turn.w);
            if (Turn.W < 0.f) Turn = -Turn;
            const float Size = Bit.size * 100.f;
            Bodies[Slot] = {FVector4f(Cm(Bit.at), Size), FVector4f(Turn.X, Turn.Y, Turn.Z, Size),
                FVector4f(.74f, .86f, .79f, Size), FVector4f(Cm(Bit.velocity), Roughness)};
        }
    }
};

bool FFrontRoomsWindowBits::Follow(USceneComponent& Opening, const FPattern& Pattern,
    const frontrooms::migration::WindowRest& Rest, int32 RestoredStage)
{
    AActor* Owner = Opening.GetOwner();
    if (Rest.pried || Rest.stage <= Stage || !Pattern || !Pattern->Pattern || !Owner || !Opening.IsRegistered() ||
        !UFrontRoomsBreakDust::IsWanted()) return false;
    if (!Work)
    {
        auto* Component = NewObject<UFrontRoomsBreakDust>(Owner, NAME_None, RF_Transient);
        Owner->AddInstanceComponent(Component);
        Component->SetupAttachment(&Opening);
        Component->RegisterComponent();
        Drawn = Component;
        Work = MakeShared<FWork, ESPMode::ThreadSafe>(Pattern, Rest);
    }
    if (Stage < RestoredStage)
    {
        Stage = FMath::Min<int32>(RestoredStage, Rest.stage);
        Restoring = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Work = Work, To = Stage, Rest]
        {
            using namespace frontrooms::migration;
            for (int32 Beat = 1; Beat <= To; ++Beat)
            {
                Work->Blow(Beat);
                const auto& Shards = Work->Glass->Shards;
                for (int32 Index = 0; Beat == 3 && Index < Shards.Num(); ++Index)
                {
                    const auto& Shard = Shards[Index];
                    Work->Release(Index, PlanGlassShard(Rest.seed, Shard.Id, Shard.Wave, Shard.CentroidX, Shard.CentroidY,
                        Rest.impactAcross, Rest.impactUp - Rules::Bits::SlabCentre, Shard.Area, Shard.Milliseconds, Shard.Speed,
                        Rest.strikeSide, {0.f, 0.f, 3.f * Rest.strikeSide}).velocity);
                }
                Work->Bits.Settle();
            }
        });
    }
    if (Stage < Rest.stage) Collect();
    while (Stage < Rest.stage) Work->Blow(++Stage);
    bAtRest = false;
    return true;
}

void FFrontRoomsWindowBits::Release(int32 Index, FVector3f Velocity)
{
    if (!Work || Stage < 3 || !Work->Glass->Shards.IsValidIndex(Index)) return;
    Collect();
    Work->Release(Index, {Velocity.X, Velocity.Y, Velocity.Z});
    bAtRest = false;
}

void FFrontRoomsWindowBits::Collect()
{
    if (!Restoring.IsValid()) return;
    Restoring.Wait();
    Restoring = {};
}

bool FFrontRoomsWindowBits::Tick(float Seconds)
{
    if (bAtRest || !Work) return false;
    if (Restoring.IsValid() && !Restoring.IsCompleted()) return true;
    Collect();
    Work->Bits.Tick(Seconds);
    bAtRest = Work->Bits.Quiet();
    // Reduced flashing: frosted bits throw no glints.
    Work->Lay(FrontRoomsProceduralLighting::GetReduceFlashing() ? .5f : .12f);
    if (auto* Component = Drawn.Get()) Component->Show(ELayer::Glass, Work->Bodies);
    return !bAtRest;
}
