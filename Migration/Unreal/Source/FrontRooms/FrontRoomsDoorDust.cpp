#include "FrontRoomsDoorDust.h"

#include "../../../UnrealCore/FrontRoomsDoorBreakDust.hpp"
#include "Components/PrimitiveComponent.h"
#include "Components/SceneComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/World.h"
#include "FrontRoomsBreakDust.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    namespace Rules = frontrooms::migration::door_dust;
    using ELayer = UFrontRoomsBreakDust::ELayer;

    // What the original's kit files say about a family: where each motif splits, and eight colours of every matter.
    struct FKit
    {
        struct FMotif
        {
            std::vector<float> Height, Across;
            float DentHeight = 1.08f, DentAcross = .745f, SeamLow = .60f, SeamHigh = .855f;
        };
        TArray<FMotif> Motifs;
        TMap<FString, TArray<Rules::Vec>> Palettes;
    };

    TArray<float> Numbers(const FJsonObject& Json, const TCHAR* Field)
    {
        TArray<float> Result;
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (Json.TryGetArrayField(Field, Values))
            for (const auto& Value : *Values) Result.Add(Value->AsNumber());
        return Result;
    }

    FKit ReadKit(EFrontRoomsDoorDebrisFamily Family)
    {
        FKit Kit;
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/DoorDebris") /
            (Family == EFrontRoomsDoorDebrisFamily::Steel ? TEXT("Kit_DoorLeafBreak_Steel_DA.json") : TEXT("Kit_DoorLeafBreak_Veneer_DA.json"));
        FString Text;
        TSharedPtr<FJsonObject> Json;
        if (!FFileHelper::LoadFileToString(Text, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json) return Kit;
        const TArray<TSharedPtr<FJsonValue>>* List = nullptr;
        if (Json->TryGetArrayField(TEXT("motifs"), List))
            for (const auto& Value : *List)
            {
                const auto Source = Value->AsObject();
                auto& Motif = Kit.Motifs.AddDefaulted_GetRef();
                for (const float Number : Numbers(*Source, TEXT("ys"))) Motif.Height.push_back(Number);
                for (const float Number : Numbers(*Source, TEXT("zs"))) Motif.Across.push_back(Number);
                Source->TryGetNumberField(TEXT("dishY"), Motif.DentHeight);
                Source->TryGetNumberField(TEXT("dishZ"), Motif.DentAcross);
                const auto Peel = Numbers(*Source, TEXT("peel"));
                if (Peel.Num() >= 2) { Motif.SeamLow = Peel[0]; Motif.SeamHigh = Peel[1]; }
            }
        if (Json->TryGetArrayField(TEXT("palettes"), List))
            for (const auto& Value : *List)
            {
                const auto Source = Value->AsObject();
                const auto Linear = Numbers(*Source, TEXT("linear"));
                auto& Shades = Kit.Palettes.Add(Source->GetStringField(TEXT("name")));
                for (int32 Index = 0; Index + 2 < Linear.Num(); Index += 3)
                    Shades.Add({Linear[Index], Linear[Index + 1], Linear[Index + 2]});
            }
        return Kit;
    }

    UE::Tasks::TTask<FKit>& KitTask(EFrontRoomsDoorDebrisFamily Family)
    {
        static UE::Tasks::TTask<FKit> Kits[2];
        auto& Kit = Kits[Family == EFrontRoomsDoorDebrisFamily::Steel ? 1 : 0];
        if (!Kit.IsValid()) Kit = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Family] { return ReadKit(Family); });
        return Kit;
    }

    // Grit under a millimetre sinks into a carpet and scatters on a hard floor.
    bool IsHardFloor(const USceneComponent& Doorway, float BurstSign)
    {
        const auto* World = Doorway.GetWorld();
        if (!World) return false;
        const auto& Frame = Doorway.GetComponentTransform();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsDoorDustFloor), false, Doorway.GetOwner());
        FHitResult Hit;
        if (!World->LineTraceSingleByChannel(Hit, Frame.TransformPosition(FVector(50., 60. * BurstSign, 50.)),
            Frame.TransformPosition(FVector(50., 60. * BurstSign, -70.)), ECC_Visibility, Query) || !Hit.GetComponent()) return false;
        const UMaterialInterface* Material = Hit.GetComponent()->GetMaterial(0);
        const UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
        const FString Name = Base ? Base->GetName() : FString();
        return !Name.Contains(TEXT("Carpet")) && (Name.Contains(TEXT("Floor")) || Name.Contains(TEXT("VCT")) || Name.Contains(TEXT("Tile")));
    }

    // What stands round the doorway, at the height of a chair's foot and of its seat.
    void LookAround(const USceneComponent& Doorway, float BurstSign, Rules::Setup& Setup)
    {
        const auto* World = Doorway.GetWorld();
        if (!World) return;
        const auto& Frame = Doorway.GetComponentTransform();
        FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsDoorDustWays), false, Doorway.GetOwner());
        for (int32 Way = 0; Way < Rules::Setup::Ways; ++Way)
        {
            const float Turn = Way * 2.f * UE_PI / Rules::Setup::Ways;
            const FVector Out(FMath::Cos(Turn), FMath::Sin(Turn) * BurstSign, 0.);
            for (const double Height : {6., 45.})
            {
                FHitResult Hit;
                const FVector From(50., 0., Height);
                // Whatever is closer than this belongs to the door's own frame.
                if (!World->LineTraceSingleByChannel(Hit, Frame.TransformPosition(From), Frame.TransformPosition(From + Out * 320.),
                    ECC_Visibility, Query) || Hit.Distance < 70.f) continue;
                float& End = Setup.ways[Way];
                const float Free = FMath::Max(Hit.Distance / 100.f - .01f, Rules::Setup::WayFrom);
                End = End > 0.f ? FMath::Min(End, Free) : Free;
            }
        }
    }

    Rules::Setup Describe(const USceneComponent& Doorway, const FFrontRoomsDoorDust::FDoor& Door)
    {
        const FKit& Kit = KitTask(Door.Family).GetResult();
        Rules::Setup Setup;
        Setup.seed = Door.Seed;
        Setup.phone = UFrontRoomsBreakDust::IsSmallDevice();
        Setup.hardFloor = IsHardFloor(Doorway, Door.BurstSign);
        LookAround(Doorway, Door.BurstSign, Setup);
        Setup.steel = Door.Family == EFrontRoomsDoorDebrisFamily::Steel;
        Setup.woodFrame = Door.bWoodFrame;
        Setup.leafTop += (Door.OpeningTopCm - 210.f) / 100.f;
        if (Kit.Motifs.IsValidIndex(Door.Motif))
        {
            const auto& Motif = Kit.Motifs[Door.Motif];
            Setup.splitHeight = Motif.Height;
            Setup.splitAcross = Motif.Across;
            Setup.dentHeight = Motif.DentHeight;
            Setup.dentAcross = Motif.DentAcross;
            Setup.seamLow = Motif.SeamLow;
            Setup.seamHigh = Motif.SeamHigh;
        }
        const TCHAR* Frame = Door.bWoodFrame ? TEXT("frame") : TEXT("steelframe");
        const TCHAR* Wood[] = {TEXT("core"), TEXT("stile"), Door.bLaminate ? TEXT("laminate") : TEXT("veneer"), Frame,
            TEXT("steel"), TEXT("gypsum"), TEXT("settled"), TEXT("glue")};
        const TCHAR* Steel[] = {TEXT("kraft"), TEXT("glue"), TEXT("steel"), Frame, TEXT("steel"), TEXT("gypsum"),
            TEXT("settled"), TEXT("glue")};
        for (int32 Tone = 0; Tone < Rules::ToneCount; ++Tone)
        {
            const auto* Shades = Kit.Palettes.Find((Setup.steel ? Steel : Wood)[Tone]);
            if (!Shades && Tone == Rules::Frame) Shades = Kit.Palettes.Find(TEXT("frame"));
            for (int32 Shade = 0; Shade < Rules::Shades; ++Shade)
                Setup.tones[Tone * Rules::Shades + Shade] = Shades && Shades->IsValidIndex(Shade) ? (*Shades)[Shade] : Rules::Vec{.3f, .3f, .3f};
        }
        return Setup;
    }
}

struct FFrontRoomsDoorDust::FWork
{
    using FBody = UFrontRoomsBreakDust::FBody;
    using FFilm = Rules::FloorDust;

    FWork(Rules::Setup Setup, float BurstSign) : Dust(MoveTemp(Setup)), Side(BurstSign) {}

    Rules::Dust Dust;
    float Side = 1.f, SinceFilm = 1.f;
    TArray<FBody> Bodies[static_cast<int32>(ELayer::Count)];
    TArray<float> Film;                                // rows along the leaf, for the component
    bool bFilm = false;

    // The rules' x to the burst side, y up, z along the leaf, in metres, become the doorway's X along the leaf, Y, Z up.
    FVector3f Cm(Rules::Vec V) const { return FVector3f(V.z, V.x * Side, V.y) * 100.f; }
    static FVector3f Colour(Rules::Vec V) { return FVector3f(V.x, V.y, V.z); }

    TArray<FBody>& Start(ELayer Layer)
    {
        auto& List = Bodies[static_cast<int32>(Layer)];
        List.Reset(UFrontRoomsBreakDust::Capacity(Layer));
        return List;
    }

    // Runs on a worker, after the rules have moved everything.
    void Lay(float Seconds)
    {
        const auto& Made = Dust.Made();
        const auto Tone = [&Made](Rules::Tone Which, int32 Shade) { return Made.tones[Which * Rules::Shades + Shade]; };

        auto& Grains = Start(ELayer::Grains);
        for (const auto& Grain : Dust.Grains())
        {
            const float Left = Grain.state == Rules::Grain::State::Sinking ? 1.f - Grain.fading / .15f : 1.f;
            Grains.Add({FVector4f(Cm(Grain.at), Grain.size * Left * 100.f), FVector4f(Cm(Grain.velocity), Grain.roll),
                FVector4f(Colour(Grain.colour), 0.f), FVector4f(ForceInitToZero)});
        }

        auto& Crumbs = Start(ELayer::Crumbs);
        auto& Slivers = Start(ELayer::Slivers);
        for (const auto& Piece : Dust.Pieces())
        {
            // A piece keeps its place in the list for good, so it keeps its shape as well.
            auto& List = Piece.sliver ? Slivers : Crumbs;
            if (List.Num() >= UFrontRoomsBreakDust::Capacity(Piece.sliver ? ELayer::Slivers : ELayer::Crumbs)) continue;
            const auto Extent = Piece.Extent();
            FQuat4f Turn(Piece.turn.z, Piece.turn.x, Piece.turn.y, Piece.turn.w);
            if (Side < 0.f) { Turn.X = -Turn.X; Turn.Z = -Turn.Z; }
            if (Turn.W < 0.f) Turn = -Turn;
            const bool bFace = Piece.matter == Rules::Matter::Face, bCore = Piece.matter == Rules::Matter::Core;
            const auto Matter = bCore ? Rules::Core : bFace ? Rules::Face : Made.steel ? Rules::Gypsum : Rules::Stile;
            List.Add({FVector4f(Cm(Piece.at), Extent.z * 100.f), FVector4f(Turn.X, Turn.Y, Turn.Z, Extent.x * 100.f),
                FVector4f(Colour(Tone(Matter, Piece.shade)), Extent.y * 100.f), FVector4f(Cm(Piece.velocity), bFace ? .45f : .85f)});
        }

        auto& Haze = Start(ELayer::Haze);
        for (const auto& Wisp : Dust.Wisps())
        {
            const auto Albedo = Wisp.tone == Rules::HazeTone::Wood ? Rules::Vec{.45f, .33f, .19f}
                : Wisp.tone == Rules::HazeTone::Gypsum ? Rules::Vec{.70f, .68f, .63f}
                : Wisp.tone == Rules::HazeTone::Core ? Tone(Rules::Core, 4) : Tone(Rules::Settled, 4) * 1.2f;
            Haze.Add({FVector4f(Cm(Wisp.at), Wisp.Size() * 100.f), FVector4f(Cm(Wisp.Seen()), Wisp.roll),
                FVector4f(Colour(Albedo), Wisp.depth), FVector4f(Wisp.Eroded(), Wisp.Shown(), Wisp.frame, Wisp.aspect)});
        }

        SinceFilm += Seconds;
        if (Dust.Floor().changed && (SinceFilm >= .1f || Dust.Quiet()))
        {
            SinceFilm = 0.f;
            bFilm = true;
            Film.SetNumUninitialized(FFilm::Width * FFilm::Depth);
            for (int32 Across = 0; Across < FFilm::Width; ++Across)
                for (int32 Along = 0; Along < FFilm::Depth; ++Along)
                    Film[Across * FFilm::Depth + Along] =
                        Dust.Floor().density[Along * FFilm::Width + (Side > 0.f ? Across : FFilm::Width - 1 - Across)];
            Dust.FloorDrawn();
        }
    }

    void Show(UFrontRoomsBreakDust& Drawn)
    {
        for (int32 Layer = 0; Layer < static_cast<int32>(ELayer::Count); ++Layer)
            if (Layer != static_cast<int32>(ELayer::Glass)) Drawn.Show(static_cast<ELayer>(Layer), Bodies[Layer]);
        if (!bFilm) return;
        bFilm = false;
        const auto& Made = Dust.Made();
        const auto Fines = Made.steel ? Made.tones[Rules::Gypsum * Rules::Shades + 3] * .95f : Made.tones[Rules::Core * Rules::Shades + 5] * 1.15f;
        constexpr float Texel = FFilm::Texel * 100.f, Low = FFilm::X0 * 100.f, High = Low + FFilm::Width * Texel;
        const FBox2D Area(FVector2D(FFilm::Z0 * 100.f, Side > 0.f ? Low : -High),
            FVector2D(FFilm::Z0 * 100.f + FFilm::Depth * Texel, Side > 0.f ? High : -Low));
        Drawn.ShowFloor(Film, FIntPoint(FFilm::Depth, FFilm::Width), Area, FLinearColor(Fines.x, Fines.y, Fines.z), Made.hardFloor);
    }
};

void FFrontRoomsDoorDust::Prepare(EFrontRoomsDoorDebrisFamily Family)
{
    if (UFrontRoomsBreakDust::IsWanted()) KitTask(Family);
}

bool FFrontRoomsDoorDust::Ready(USceneComponent& Doorway, const FDoor& Door)
{
    AActor* Owner = Doorway.GetOwner();
    if (!UFrontRoomsBreakDust::IsWanted() || !Owner || !Doorway.IsRegistered()) return false;
    Collect();
    if (!Drawn.IsValid())
    {
        auto* Component = NewObject<UFrontRoomsBreakDust>(Owner, NAME_None, RF_Transient);
        Owner->AddInstanceComponent(Component);
        Component->SetupAttachment(&Doorway);
        Component->RegisterComponent();
        Drawn = Component;
        Work.Reset();
    }
    if (!Work) Work = MakeShared<FWork, ESPMode::ThreadSafe>(Describe(Doorway, Door), Door.BurstSign < 0.f ? -1.f : 1.f);
    bAtRest = false;
    return true;
}

void FFrontRoomsDoorDust::Strike(USceneComponent& Doorway, const FDoor& Door, int32 Stage, int32 StruckBefore, bool bNewStage)
{
    if (Ready(Doorway, Door)) Work->Dust.Blow(Stage, StruckBefore, bNewStage);
}

void FFrontRoomsDoorDust::Break(USceneComponent& Doorway, const FDoor& Door)
{
    if (Ready(Doorway, Door)) Work->Dust.Break();
}

void FFrontRoomsDoorDust::Restore(USceneComponent& Doorway, const FDoor& Door, int32 Stage, bool bBroken, float LeafDegrees)
{
    Reset();
    if (Stage < 1 || !Ready(Doorway, Door)) return;
    bRestoring = true;
    Step = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Work = Work, Stage, bBroken, LeafDegrees]
    {
        auto& Dust = Work->Dust;
        for (int32 Beat = 1; Beat <= Stage; ++Beat)
        {
            Dust.Blow(Beat, Beat - 1, true);
            if (Beat < Stage || !bBroken) Dust.Settle(0.f, 0.f);
        }
        if (bBroken)
        {
            Dust.Break();
            const auto& Made = Dust.Made();
            for (float Clock = 0.f; Clock < Made.throwSeconds + Made.bounceSeconds; Clock += Rules::Dust::Step * 2.f)
            {
                const float Thrown = Clock / Made.throwSeconds, Back = FMath::Clamp((Clock - Made.throwSeconds) / Made.bounceSeconds, 0.f, 1.f);
                Dust.Tick(Rules::Dust::Step * 2.f, Thrown < 1.f ? Made.throwDegrees * Thrown
                    : FMath::Lerp(Made.throwDegrees, LeafDegrees, Back * (2.f - Back)), Back * (2.f - Back));
            }
            Dust.Settle(LeafDegrees, 1.f);
        }
        Work->Lay(1.f);
    });
}

void FFrontRoomsDoorDust::Collect()
{
    if (!Step.IsValid()) return;
    Step.Wait();
    Step = {};
    bRestoring = false;
    if (Work && Drawn.IsValid()) Work->Show(*Drawn);
}

void FFrontRoomsDoorDust::Tick(float Seconds, float LeafDegrees, float Leaned)
{
    if (!IsPlaying() || (bRestoring && !Step.IsCompleted())) return;
    const bool bMoved = Step.IsValid();
    Collect();
    if (bMoved && Work->Dust.Quiet())
    {
        bAtRest = true;
        if (Drawn.IsValid()) Drawn->Rest();
        return;
    }
    Step = UE::Tasks::Launch(UE_SOURCE_LOCATION, [Work = Work, Seconds, LeafDegrees, Leaned]
    {
        Work->Dust.Tick(Seconds, FMath::Max(0.f, LeafDegrees), Leaned);
        Work->Lay(Seconds);
    });
}

void FFrontRoomsDoorDust::Reset()
{
    // A step that is still running keeps its own share of the work.
    Step = {};
    Work.Reset();
    if (auto* Component = Drawn.Get())
    {
        if (auto* Owner = Component->GetOwner()) Owner->RemoveInstanceComponent(Component);
        Component->DestroyComponent();
    }
    Drawn.Reset();
    bAtRest = true;
    bRestoring = false;
}
