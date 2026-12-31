#include "FrontRoomsRollingChairs.h"

#include "Components/CapsuleComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsRelayActor.h"
#include "FrontRoomsRelayBody.h"
#include "FrontRoomsStreamedDoor.h"
#include "GameFramework/Character.h"
#include "GameFramework/PlayerController.h"
#include "PhysicsEngine/BodySetup.h"
#include "../../../UnrealCore/FrontRoomsCasterChair.hpp"

namespace
{
    namespace Rule = frontrooms::migration::caster_chair;
    using Rule::Flat;

    constexpr float Cm = 100.f;
    constexpr float SearchCm = 350.f, SearchSeconds = .25f;
    // What the player's body keeps to a chair it pushes.
    constexpr float PlayerSkin = .03f;
    constexpr float FloorApartCm = 100.f;
    constexpr float KnockSpeed = 1.f, FastKnockSpeed = 2.f, FastDegrees = 250.f;
    // A leaf that a chair holds this long rests on it.
    constexpr float RestSeconds = .5f, ThroughSeconds = .35f, FrameDegrees = 3.f;

    // The rule's floor plan: x is Unreal's Y, z Unreal's X, in metres. Yaw is the same.
    Flat ToFlat(const FVector& At) { return {float(At.Y / Cm), float(At.X / Cm)}; }
    FVector ToWorld(Flat At, double Z) { return {At.z * Cm, At.x * Cm, Z}; }
    FVector ToWorld(Flat Way) { return {Way.z, Way.x, 0.}; }

    // The chairs of a furnished office, which its dressing marks. In a pile of furniture a chair lies as it was heaped and never rolls.
    bool IsCaster(const UStaticMeshComponent& Part)
    {
        const UStaticMesh* Mesh = Part.GetStaticMesh();
        if (!Mesh || !Part.ComponentHasTag(TEXT("FrontRooms.OfficeFurniture"))) return false;
        TCHAR Name[NAME_SIZE];
        Mesh->GetFName().GetPlainNameString(Name);
        return FCString::Strncmp(Name, TEXT("Kit_TaskChair"), 13) == 0;
    }

    // The sound line's events: a push begins, it meets something, and one voice while it rolls.
    namespace Sound
    {
        constexpr TCHAR Casters[] = TEXT("event:/Mechanism/Chair/Casters");
        constexpr TCHAR Bump[] = TEXT("event:/Mechanism/Chair/Bump");
        constexpr TCHAR Roll[] = TEXT("event:/Mechanism/Chair/Roll");
        constexpr float FullSpeed = 1.6f, HearWithinCm = 1400.f, RestSeconds = .2f;
        constexpr int32 Voices = 4;

        bool IsKnown(const TCHAR* Event)
        {
            FrontRoomsAudioBridge::FEventInfo Info;
            return FrontRoomsAudioBridge::InspectEvent(Event, Info);
        }
    }
}

/** What is known of the chairs of one world. */
struct UFrontRoomsRollingChairs::FFloor
{
    struct FChair;
    struct FSwing
    {
        Rule::Leaf Leaf;
        double Z = 0.;
    };
    struct FHold
    {
        float Seconds = 0.f;
        bool bKnocked = false;
    };
    /** Where a chair was put up, and by which maze. */
    struct FStart
    {
        FIntVector At = FIntVector::ZeroValue;
        int32 Seed = 0;
        int32 Revision = 0;
        bool operator==(const FStart&) const = default;
        friend uint32 GetTypeHash(const FStart& Start)
        {
            return HashCombineFast(GetTypeHash(Start.At), HashCombineFast(uint32(Start.Seed), uint32(Start.Revision)));
        }
    };

    explicit FFloor(UWorld& InWorld) : World(InWorld) {}

    static FStart StartOf(const UStaticMeshComponent& Chair);
    void Find(FVector Near);
    int32 Remember(UPrimitiveComponent* Part);

    UWorld& World;
    TArray<TUniquePtr<FChair>> Chairs;
    TArray<FSwing> Swings;
    TMap<TWeakObjectPtr<const AFrontRoomsStreamedDoor>, FHold> Holds;
    TSet<TWeakObjectPtr<const AFrontRoomsStreamedDoor>> Searched;
    TMap<TWeakObjectPtr<const UStaticMeshComponent>, FStart> Starts;
    TMap<FStart, FTransform> Left;
    const AFrontRoomsStreamedDoor* Asking = nullptr;
    FVector PursuerWas = FVector::ZeroVector;
    float SearchIn = 0.f;
    int32 Voices = 0;
};

struct UFrontRoomsRollingChairs::FFloor::FChair final : Rule::Scene
{
    FChair(FFloor& InAll, UStaticMeshComponent& InPart, const Rule::Box& Box, const FStart& InStart)
        : All(InAll), Part(&InPart), Chair(Box), Start(InStart) { Stand(); }

    ~FChair() override
    {
        LetPlayer(nullptr, false);
        if (Voice.IsSet())
        {
            FrontRoomsAudioBridge::StopVoice(Voice);
            --All.Voices;
        }
    }

    // It was moved from outside: that is where it stands now, silent.
    void Stand()
    {
        const FTransform Pose = Part->GetComponentTransform();
        Z = Pose.GetLocation().Z;
        Chair.Place({ToFlat(Pose.GetLocation()), float(Pose.Rotator().Yaw)});
        Drawn = Pose;
    }

    bool WasMoved() const { return !Part->GetComponentTransform().Equals(Drawn, .01); }

    void Draw()
    {
        const Rule::Pose& Pose = Chair.Where();
        const FTransform Next(FRotator(0., Pose.yaw, 0.), ToWorld(Pose.at, Z), Drawn.GetScale3D());
        if (Next.Equals(Drawn, 1.e-4)) return;
        Part->SetWorldTransform(Next, false, nullptr, ETeleportType::TeleportPhysics);
        Drawn = Part->GetComponentTransform();
        bLeft = true;
    }

    // While it gives way the player's body does not feel it: the chair is out of the body before the frame is drawn.
    void LetPlayer(UCapsuleComponent* Body, bool bPasses)
    {
        if (Passing.Get() != Body && Passing.IsValid() && Part.IsValid()) Passing->IgnoreComponentWhenMoving(Part.Get(), false);
        if (Body && bPasses != (Passing.Get() == Body)) Body->IgnoreComponentWhenMoving(Part.Get(), bPasses);
        Passing = bPasses ? Body : nullptr;
    }

    float Sweep(const Rule::Pose& Pose, Flat Way, float Far, bool bPassesPlayer, Rule::Met& Met) override
    {
        const FQuat Turn(FRotator(0., Pose.yaw, 0.));
        const FVector From = Middle(Pose);
        auto Query = Ask(bPassesPlayer);
        // What it stands in already only stops a move into it.
        TArray<FOverlapResult> Found;
        World().OverlapMultiByChannel(Found, From, Turn, ECC_Pawn, Shape(Rule::Chair::SkinGap), Query);
        for (const FOverlapResult& In : Found)
        {
            const UPrimitiveComponent* Other = In.bBlockingHit ? In.GetComponent() : nullptr;
            const FBodyInstance* Body = Other ? Other->GetBodyInstance(NAME_None, true, In.ItemIndex) : nullptr;
            FMTDResult Out;
            if (!Body || !Body->OverlapTest(From, Turn, Shape(0.f), &Out)) continue;
            const Flat Away = ToFlat(Out.Direction * Cm);
            if (Away.Dot(Way) >= -1.e-4f) continue;
            Met = {true, Away, Pose.at, KindOf(In.GetComponent()), All.Remember(In.GetComponent())};
            return 0.f;
        }
        Query.bFindInitialOverlaps = false;
        FHitResult Hit;
        if (!World().SweepSingleByChannel(Hit, From, From + ToWorld(Way) * ((Far + Rule::Chair::SkinGap) * Cm), Turn, ECC_Pawn,
            Shape(Rule::Chair::SkinGap), Query)) return Far;
        const float Free = FMath::Max(0.f, Hit.Distance / Cm - Rule::Chair::SkinGap);
        if (Free >= Far) return Far;
        Met = {true, ToFlat(Hit.ImpactNormal * Cm), ToFlat(Hit.ImpactPoint), KindOf(Hit.GetComponent()), All.Remember(Hit.GetComponent())};
        return Free;
    }

    bool Clear(const Rule::Pose& Pose, bool bPassesPlayer) override
    {
        return !World().OverlapBlockingTestByChannel(Middle(Pose), FQuat(FRotator(0., Pose.yaw, 0.)), ECC_Pawn,
            Shape(Rule::Chair::SkinGap), Ask(bPassesPlayer));
    }

    void Pushed(Rule::Push Why, Flat At) override
    {
        ++Pushes;
        if (!IsHeard() || !Sound::IsKnown(Sound::Casters)) return;
        const float Speed = FMath::Max(Chair.Velocity().Length(), Chair.Roll().Length());
        const FrontRoomsAudioBridge::FParameter Impact[]{{TEXT("Impact"), FMath::Clamp(Speed / Sound::FullSpeed, .2f, 1.f)}};
        FrontRoomsAudioBridge::EmitAt(&World(), Sound::Casters, Part->GetComponentLocation(), Impact);
    }

    void Bumped(Rule::Hit What, Flat At, float Closing) override
    {
        if (!IsHeard() || !Sound::IsKnown(Sound::Bump)) return;
        // A body gives way: half as hard as a wall at the same speed.
        const bool bBody = What == Rule::Hit::Player || What == Rule::Hit::Relay;
        const FrontRoomsAudioBridge::FParameter Hit[]{
            {TEXT("Impact"), FMath::Clamp(Closing / Sound::FullSpeed, 0.f, 1.f) * (bBody ? .5f : 1.f)},
            {TEXT("ChairHit"), What == Rule::Hit::Desk ? 1.f : 0.f}};
        FrontRoomsAudioBridge::EmitAt(&World(), Sound::Bump, ToWorld(At, Z + 50.), Hit);
    }

    void HandOn(int Other, Flat Velocity, Flat At) override
    {
        if (All.Chairs.IsValidIndex(Other)) All.Chairs[Other]->Chair.Shove(Velocity, 0.f, Rule::Push::Chair, At, *All.Chairs[Other]);
    }

    void SendOff(int Other, Flat Way, Flat At) override
    {
        if (All.Chairs.IsValidIndex(Other)) All.Chairs[Other]->Chair.SentOff(Way, At, *All.Chairs[Other]);
    }

    // One voice a rolling chair, for the few nearest to begin.
    void Hear(float Seconds)
    {
        if (!Voice.IsSet() && (Chair.Settled() || All.Voices >= Sound::Voices || !IsHeard() || !Sound::IsKnown(Sound::Roll))) return;
        const FrontRoomsAudioBridge::FEmitter At{Part->GetComponentLocation()};
        if (!Voice.IsSet())
        {
            FrontRoomsAudioBridge::FPlayOptions Options;
            Options.Emitter = At;
            Voice = FrontRoomsAudioBridge::StartVoice(&World(), Sound::Roll, Options);
            if (!Voice.IsSet()) return;
            ++All.Voices;
            Loud = Rested = 0.f;
        }
        Rested = Chair.Settled() ? Rested + Seconds : 0.f;
        if (Rested >= Sound::RestSeconds)
        {
            FrontRoomsAudioBridge::StopVoice(Voice);
            Voice.Reset();
            --All.Voices;
            return;
        }
        // One that is walked along starts and stops every few frames: the level glides over it.
        const float Speed = FMath::Clamp(Chair.Velocity().Length() / Sound::FullSpeed, 0.f, 1.f);
        Loud = FMath::FInterpConstantTo(Loud, Speed, Seconds, Speed > Loud ? 8.f : 4.f);
        FrontRoomsAudioBridge::SetVoiceEmitter(Voice, At);
        FrontRoomsAudioBridge::SetVoiceParameter(Voice, {TEXT("Speed"), Loud});
    }

    FFloor& All;
    TWeakObjectPtr<UStaticMeshComponent> Part;
    Rule::Chair Chair;
    FStart Start;
    FTransform Drawn;
    TWeakObjectPtr<UCapsuleComponent> Passing;
    FrontRoomsAudioBridge::FVoice Voice;
    double Z = 0.;
    float Loud = 0.f, Rested = 0.f;
    int32 Pushes = 0;
    bool bLeft = false;

private:
    UWorld& World() const { return All.World; }

    FVector Middle(const Rule::Pose& Pose) const
    {
        const Rule::Box& Box = Chair.Shape();
        return ToWorld(Pose.Point(Box.centre), Z + (Box.bottom + Rule::Chair::FloorLift + Box.top) * .5 * Cm);
    }

    FCollisionShape Shape(float Less) const
    {
        const Rule::Box& Box = Chair.Shape();
        return FCollisionShape::MakeBox(FVector(Box.half.z - Less, Box.half.x - Less,
            (Box.top - Box.bottom - Rule::Chair::FloorLift) * .5f - Less) * Cm);
    }

    FCollisionQueryParams Ask(bool bPassesPlayer) const
    {
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsRollingChair), false);
        Query.AddIgnoredComponent(Part.Get());
        if (All.Asking) Query.AddIgnoredActor(All.Asking);
        for (TActorIterator<AFrontRoomsRelayActor> It(&World()); It; ++It) Query.AddIgnoredActor(*It);
        const auto* Player = bPassesPlayer ? World().GetFirstPlayerController() : nullptr;
        if (Player && Player->GetPawn()) Query.AddIgnoredActor(Player->GetPawn());
        return Query;
    }

    Rule::Hit KindOf(const UPrimitiveComponent* Other) const
    {
        if (!Other) return Rule::Hit::Other;
        if (Cast<APawn>(Other->GetOwner())) return Rule::Hit::Player;
        const auto* Mesh = Cast<UStaticMeshComponent>(Other);
        if (Mesh && IsCaster(*Mesh)) return Rule::Hit::Chair;
        const FBoxSphereBounds& Bounds = Other->Bounds;
        if (Bounds.BoxExtent.Z * 2. > 120.) return Rule::Hit::Wall;
        const double Top = Bounds.Origin.Z + Bounds.BoxExtent.Z - Z;
        return Top > 60. && Top < 85. ? Rule::Hit::Desk : Rule::Hit::Other;
    }

    bool IsHeard() const
    {
        const auto* Player = World().GetFirstPlayerController();
        const APawn* Pawn = Player ? Player->GetPawn() : nullptr;
        return Pawn && FVector::DistSquared(Pawn->GetActorLocation(), Drawn.GetLocation()) < FMath::Square(Sound::HearWithinCm);
    }
};

bool UFrontRoomsRollingChairs::DoesSupportWorldType(EWorldType::Type Type) const
{
    return Type == EWorldType::Game || Type == EWorldType::PIE;
}

TStatId UFrontRoomsRollingChairs::GetStatId() const
{
    RETURN_QUICK_DECLARE_CYCLE_STAT(UFrontRoomsRollingChairs, STATGROUP_Tickables);
}

void UFrontRoomsRollingChairs::Deinitialize()
{
    Known.Reset();
    Super::Deinitialize();
}

UFrontRoomsRollingChairs::FFloor& UFrontRoomsRollingChairs::Floor()
{
    if (!Known) Known = MakeShared<FFloor>(*GetWorld());
    return *Known;
}

UFrontRoomsRollingChairs::FFloor::FStart UFrontRoomsRollingChairs::FFloor::StartOf(const UStaticMeshComponent& Chair)
{
    FStart Start;
    const FVector At = Chair.GetComponentLocation();
    Start.At = FIntVector(FMath::RoundToInt32(At.X), FMath::RoundToInt32(At.Y), FMath::RoundToInt32(At.Z));
    if (const auto* Map = Cast<AFrontRoomsProceduralWorld>(Chair.GetOwner()))
    {
        Start.Seed = Map->Seed;
        Start.Revision = Map->Revision;
    }
    return Start;
}

void UFrontRoomsRollingChairs::Place(UStaticMeshComponent& Chair)
{
    auto* Self = Chair.GetWorld() ? Chair.GetWorld()->GetSubsystem<UFrontRoomsRollingChairs>() : nullptr;
    if (!Self || !Self->Known || !IsCaster(Chair)) return;
    const FFloor::FStart Start = FFloor::StartOf(Chair);
    const FTransform* Where = Self->Known->Left.Find(Start);
    if (!Where) return;
    Self->Known->Starts.Add(&Chair, Start);
    Chair.SetWorldTransform(*Where, false, nullptr, ETeleportType::TeleportPhysics);
}

int32 UFrontRoomsRollingChairs::FFloor::Remember(UPrimitiveComponent* Any)
{
    auto* Part = Cast<UStaticMeshComponent>(Any);
    if (!Part || !IsCaster(*Part) || Part->Mobility != EComponentMobility::Movable) return INDEX_NONE;
    const int32 Old = Chairs.IndexOfByPredicate([Part](const TUniquePtr<FChair>& Chair) { return Chair->Part == Part; });
    if (Old != INDEX_NONE) return Old;
    const UBodySetup* Body = Part->GetStaticMesh()->GetBodySetup();
    if (!Body || Body->AggGeom.BoxElems.Num() != 1) return INDEX_NONE;
    const FKBoxElem& Box = Body->AggGeom.BoxElems[0];
    const Rule::Box Shape{ToFlat(Box.Center), {Box.Y * .5f / Cm, Box.X * .5f / Cm},
        float(Box.Center.Z - Box.Z * .5) / Cm, float(Box.Center.Z + Box.Z * .5) / Cm};
    FStart Start;
    if (!Starts.RemoveAndCopyValue(Part, Start)) Start = StartOf(*Part);
    return Chairs.Add(MakeUnique<FChair>(*this, *Part, Shape, Start));
}

void UFrontRoomsRollingChairs::FFloor::Find(FVector Near)
{
    TArray<FOverlapResult> Found;
    World.OverlapMultiByObjectType(Found, Near, FQuat::Identity, FCollisionObjectQueryParams(ECC_WorldDynamic),
        FCollisionShape::MakeSphere(SearchCm), FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsRollingChairs), false));
    for (const FOverlapResult& Part : Found) Remember(Part.GetComponent());
}

void UFrontRoomsRollingChairs::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (Seconds <= 0.f) return;
    using FChair = FFloor::FChair;
    FFloor& All = Floor();
    auto& Chairs = All.Chairs;
    Chairs.RemoveAll([](const TUniquePtr<FChair>& Chair) { return !Chair->Part.IsValid(); });

    const auto* Controller = GetWorld()->GetFirstPlayerController();
    auto* Player = Controller ? Cast<ACharacter>(Controller->GetPawn()) : nullptr;
    const FVector Feet = Player ? Player->GetActorLocation() - FVector::UpVector * Player->GetSimpleCollisionHalfHeight() : FVector::ZeroVector;
    const AFrontRoomsRelayActor* Pursuer = nullptr;
    for (TActorIterator<AFrontRoomsRelayActor> It(GetWorld()); It && !Pursuer; ++It)
        if (!It->IsHidden()) Pursuer = *It;
    All.SearchIn -= Seconds;
    if (All.SearchIn <= 0.f)
    {
        All.SearchIn = SearchSeconds;
        if (Player) All.Find(Feet);
        if (Pursuer) All.Find(Pursuer->GetActorLocation());
        All.Searched.Reset();
    }

    Rule::Body Body;
    if (Player)
    {
        Body.at = ToFlat(Feet);
        Body.radius = Player->GetCapsuleComponent()->GetScaledCapsuleRadius() / Cm + PlayerSkin;
        Body.velocity = ToFlat(Player->GetVelocity());
    }
    TArray<Rule::Body, TInlineAllocator<32>> Legs;
    const FVector PursuerAt = Pursuer ? Pursuer->GetActorLocation() : FVector::ZeroVector;
    const Flat Stride = Pursuer && !All.PursuerWas.IsZero() ? ToFlat((PursuerAt - All.PursuerWas) / Seconds) : Flat{};
    All.PursuerWas = PursuerAt;

    constexpr double WakeCm = Rule::Chair::WakeRadius * Cm;
    const auto IsNear = [](const FChair& Chair, const FVector& At)
    {
        return FVector::DistSquared2D(At, Chair.Drawn.GetLocation()) < WakeCm * WakeCm && FMath::Abs(At.Z - Chair.Z) < FloorApartCm;
    };
    // By index: a chair that is met for the first time joins them.
    for (int32 Index = 0; Index < Chairs.Num(); ++Index)
    {
        FChair& Chair = *Chairs[Index];
        if (Chair.WasMoved()) Chair.Stand();
        const bool bPlayer = Player && Player->GetActorEnableCollision() && IsNear(Chair, Feet);
        const bool bPursuer = Pursuer && IsNear(Chair, PursuerAt);
        Legs.Reset();
        if (bPursuer)
            for (const auto& Leg : Pursuer->GetBody().ReadLegs())
                for (int32 Part = 0; Part <= 4; ++Part)
                {
                    const FVector At = FMath::Lerp(Leg.From, Leg.To, Part * .25);
                    if (At.Z - Leg.RadiusCm > Chair.Z + Chair.Chair.Shape().top * Cm || At.Z + Leg.RadiusCm < Chair.Z + Rule::Chair::FloorLift * Cm) continue;
                    Legs.Add({ToFlat(At), Leg.RadiusCm / Cm, Stride});
                }
        TArray<Rule::Leaf, TInlineAllocator<4>> Leaves;
        for (const FFloor::FSwing& Swing : All.Swings)
            if (FMath::Abs(Swing.Z - Chair.Z) < FloorApartCm) Leaves.Add(Swing.Leaf);

        Rule::Frame Frame;
        Frame.seconds = Seconds;
        Frame.player = bPlayer ? &Body : nullptr;
        Frame.awake = bPlayer || bPursuer || !Leaves.IsEmpty();
        Frame.legs = {Legs.GetData(), size_t(Legs.Num())};
        Frame.leaves = {Leaves.GetData(), size_t(Leaves.Num())};
        Chair.Chair.Step(Frame, Chair);
        Chair.Draw();
        Chair.LetPlayer(bPlayer ? Player->GetCapsuleComponent() : nullptr, bPlayer && Chair.Chair.PlayerPasses());
        Chair.Hear(Seconds);
        if (Chair.bLeft && Chair.Chair.Settled())
        {
            Chair.bLeft = false;
            All.Left.Add(Chair.Start, Chair.Drawn);
        }
    }
    All.Swings.Reset();
}

float UFrontRoomsRollingChairs::LimitLeaf(const AFrontRoomsStreamedDoor& Door, float From, float To, bool bShutting, float Seconds, bool& bRests)
{
    bRests = false;
    auto* Self = Door.GetWorld() ? Door.GetWorld()->GetSubsystem<UFrontRoomsRollingChairs>() : nullptr;
    if (!Self || FMath::Abs(To - From) < 1.e-4f || Seconds <= 0.f) return To;
    using FChair = FFloor::FChair;
    FFloor& All = Self->Floor();
    const FVector Hinge = Door.GetActorLocation();
    bool bSearched = false;
    All.Searched.Add(&Door, &bSearched);
    if (!bSearched) All.Find(Hinge);
    Rule::Doorway Way;
    Way.hinge = ToFlat(Hinge);
    Way.along = ToFlat(Door.GetActorForwardVector() * Cm);
    Way.side = ToFlat(Door.GetActorRightVector() * (Cm * Door.GetLeafSwingDirection()));

    TArray<Rule::Neighbour, TInlineAllocator<8>> Near;
    FChair* Nearest = nullptr;
    const FVector Leaf = ToWorld(Way.hinge + Rule::Chair::Tip(Way, From) * (Way.leafLength * .7f), Hinge.Z);
    for (const TUniquePtr<FChair>& Chair : All.Chairs)
    {
        if (!Chair->Part.IsValid() || FMath::Abs(Chair->Z - Hinge.Z) > FloorApartCm ||
            FVector::DistSquared2D(Chair->Drawn.GetLocation(), Hinge) > FMath::Square((Way.leafLength + .5f) * Cm)) continue;
        if (Chair->WasMoved()) Chair->Stand();
        Near.Add({&Chair->Chair, Chair.Get()});
        if (!Nearest || FVector::DistSquared2D(Chair->Drawn.GetLocation(), Leaf) < FVector::DistSquared2D(Nearest->Drawn.GetLocation(), Leaf))
            Nearest = Chair.Get();
    }
    if (Near.IsEmpty())
    {
        All.Holds.Remove(&Door);
        return To;
    }

    FFloor::FHold& Hold = All.Holds.FindOrAdd(&Door);
    const bool bThrough = Door.GetDoorMotion() == EFrontRoomsDoorMotion::Through;
    const bool bWaits = To < From && From > FrameDegrees && !Door.IsBroken() && !Door.IsRunGoal() &&
        (bShutting || (bThrough && Hold.Seconds < ThroughSeconds));
    All.Asking = &Door;
    const float Got = Rule::LimitLeaf(Way, From, To, bWaits, Seconds, {Near.GetData(), size_t(Near.Num())});
    All.Asking = nullptr;
    for (const Rule::Neighbour& Chair : Near) static_cast<FChair*>(Chair.scene)->Draw();
    All.Swings.Add({{Way, Got}, Hinge.Z});

    // Only a leaf that waits ever falls short of its step.
    if (FMath::Abs(Got - To) < 1.e-4f || FMath::Abs(Got - From) > .05f)
    {
        if (bShutting) Hold = {};
        return Got;
    }
    if (!Hold.bKnocked)
        Hold.bKnocked = Nearest->Chair.Knock(ToFlat(FMath::Lerp(Leaf, Nearest->Drawn.GetLocation(), .5)),
            (From - To) / Seconds > FastDegrees ? FastKnockSpeed : KnockSpeed, *Nearest);
    Hold.Seconds += Seconds;
    if (bShutting && Hold.Seconds >= RestSeconds && !Door.IsFollowingBody())
    {
        Hold = {};
        bRests = true;
    }
    return Got;
}

#if WITH_DEV_AUTOMATION_TESTS
UFrontRoomsRollingChairs::FProof UFrontRoomsRollingChairs::ReadForTest(const UStaticMeshComponent& Part) const
{
    FProof Proof;
    if (!Known) return Proof;
    for (const TUniquePtr<FFloor::FChair>& Chair : Known->Chairs)
    {
        if (Chair->Part != &Part) continue;
        Proof.bRolls = true;
        Proof.VelocityCm = ToWorld(Chair->Chair.Velocity()) * Cm;
        Proof.Pushes = Chair->Pushes;
        Proof.Bumps = Chair->Chair.Bumps();
        Proof.bSettled = Chair->Chair.Settled();
        Proof.bPlayerPasses = Chair->Passing.IsValid();
    }
    return Proof;
}
#endif
