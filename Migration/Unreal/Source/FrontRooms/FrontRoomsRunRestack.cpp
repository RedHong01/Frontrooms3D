#include "FrontRoomsRunRestack.h"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/StrongObjectPtr.h"

namespace Run = frontrooms::migration::run_recede;

namespace
{
    struct FKey
    {
        FVector Position;
        FQuat Rotation;
    };

    struct FContact
    {
        float Time;
        int32 Course;
        FName Kind;
        FVector Position;
    };

    struct FClip
    {
        TArray<FString> Names;
        TArray<TArray<FKey>> Tracks;
        TArray<FContact> Contacts;
        float Duration = 0.f, Hz = 0.f;
        float Phases[3]{};
        int32 Frames = 0;

        bool Load(FString File)
        {
            const FString Source = FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontRooms/RuntimeData/RunRestack"), File);
            FString Text;
            if (!FFileHelper::LoadFileToString(Text, *Source) &&
                !FFileHelper::LoadFileToString(Text, *FPaths::Combine(FPaths::ProjectDir(), TEXT("../../Assets/Resources/Props/Models"), File)))
                return false;
            TSharedPtr<FJsonObject> Json;
            if (!FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json) || !Json) return false;
            const TArray<TSharedPtr<FJsonValue>> *PhaseValues = nullptr, *Pieces = nullptr, *Events = nullptr;
            if (!Json->TryGetNumberField(TEXT("duration"), Duration) || !Json->TryGetNumberField(TEXT("hz"), Hz) ||
                !Json->TryGetNumberField(TEXT("frames"), Frames) || Frames < 2 || Hz <= 0.f || Duration <= 0.f ||
                !Json->TryGetArrayField(TEXT("phases"), PhaseValues) || PhaseValues->Num() != 3 ||
                !Json->TryGetArrayField(TEXT("pieces"), Pieces) || Pieces->IsEmpty() ||
                !Json->TryGetArrayField(TEXT("contacts"), Events)) return false;
            for (int32 I = 0; I < 3; ++I)
            {
                double Value;
                if (!(*PhaseValues)[I]->TryGetNumber(Value) || Value < 0.) return false;
                Phases[I] = Value;
            }

            for (const auto& PieceValue : *Pieces)
            {
                const auto Piece = PieceValue->AsObject();
                const TArray<TSharedPtr<FJsonValue>>* Keys = nullptr;
                FString Name;
                int32 Index = INDEX_NONE;
                if (!Piece || !Piece->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty() ||
                    !Piece->TryGetNumberField(TEXT("index"), Index) || Index != Tracks.Num() ||
                    !Piece->TryGetArrayField(TEXT("keys"), Keys) || Keys->Num() != Frames * 7) return false;
                Names.Add(MoveTemp(Name));
                auto& Track = Tracks.AddDefaulted_GetRef();
                Track.Reserve(Frames);
                for (int32 Frame = 0; Frame < Frames; ++Frame)
                {
                    double Values[7];
                    for (int32 I = 0; I < 7; ++I)
                        if (!(*Keys)[Frame * 7 + I]->TryGetNumber(Values[I]) || !FMath::IsFinite(Values[I])) return false;
                    Track.Add({FVector(Values[2], Values[0], Values[1]) * 100.,
                        FQuat(Values[5], Values[3], Values[4], Values[6]).GetNormalized()});
                }
            }

            for (const auto& Entry : *Events)
            {
                const auto Event = Entry->AsObject();
                FString Kind;
                FContact Contact{};
                double X, Y, Z;
                if (!Event || !Event->TryGetStringField(TEXT("kind"), Kind) ||
                    !Event->TryGetNumberField(TEXT("t"), Contact.Time) || !Event->TryGetNumberField(TEXT("course"), Contact.Course) ||
                    !Event->TryGetNumberField(TEXT("x"), X) || !Event->TryGetNumberField(TEXT("y"), Y) ||
                    !Event->TryGetNumberField(TEXT("z"), Z) || (!Contacts.IsEmpty() && Contacts.Last().Time > Contact.Time)) return false;
                Contact.Kind = FName(Kind);
                Contact.Position = FVector(Z, X, Y) * 100.;
                Contacts.Add(Contact);
            }
            return true;
        }

        FKey Sample(int32 Track, float At) const
        {
            const float Frame = FMath::Clamp(At * Hz, 0.f, static_cast<float>(Frames - 1));
            const int32 First = FMath::Min(static_cast<int32>(Frame), Frames - 2);
            const float Alpha = Frame - First;
            const auto& From = Tracks[Track][First];
            const auto& To = Tracks[Track][First + 1];
            return {FMath::Lerp(From.Position, To.Position, Alpha), FQuat::Slerp(From.Rotation, To.Rotation, Alpha)};
        }

        float At(const Run::Step& Step, const Run::Pose& Pose) const
        {
            const float Local = Pose.local;
            switch (Pose.phase)
            {
            case Run::Phase::Tell: return FMath::Min(Local, Step.tell) * Phases[0] / Step.tell;
            case Run::Phase::Travel: return Phases[0] + FMath::Min(Local, Step.travel) * Phases[1] / Step.travel;
            case Run::Phase::Seat: return Phases[0] + Phases[1] + FMath::Min(Local, Step.seat) * Phases[2] / Step.seat;
            default: return Duration;
            }
        }
    };

    UStaticMesh* LoadPiece(const FString& Kit, const FString& Piece, int32 LOD, bool bPhone)
    {
        const FString Name = bPhone ? Kit + TEXT("_") + Piece : FString::Printf(TEXT("%s_%s_L%d"), *Kit, *Piece, LOD);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), *Kit, *Name, *Name);
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet));
    }
}

struct FFrontRoomsRunRestack::FRuntime
{
    struct FPiece
    {
        TStrongObjectPtr<UStaticMesh> Levels[3];
        TWeakObjectPtr<UStaticMeshComponent> Draw;
    };

    FClip Flinch, Step;
    const FClip* Current = nullptr;
    TWeakObjectPtr<USceneComponent> Head;
    TArray<FPiece> Pieces;
    int32 ActiveStep = INDEX_NONE, Contact = 0, LOD = 0;
    uint16 Lifted = 0;
    bool bPhone = false;

    void Pose(float At, FVector Eye)
    {
        const double Meters = FVector::Dist(Head->GetComponentTransform().TransformPosition({0., 0., 130.}), Eye) / 100.;
        const int32 Selected = bPhone || Meters < 10. ? 0 : Meters < 28. ? 1 : 2;
        for (int32 I = 0; I < Pieces.Num(); ++I)
        {
            if (auto* Draw = Pieces[I].Draw.Get())
            {
                if (LOD != Selected) Draw->SetStaticMesh(Pieces[I].Levels[Selected].Get());
                const auto Sample = Current->Sample(I, At);
                Draw->SetRelativeLocationAndRotation(Sample.Position, Sample.Rotation);
            }
        }
        LOD = Selected;
    }

    void Fire(float At, FFrontRoomsRunRestack::FCueSink Sink)
    {
        const FTransform ToWorld = Head->GetComponentTransform();
        while (Contact < Current->Contacts.Num() && Current->Contacts[Contact].Time <= At + 1.e-5f)
        {
            const auto& Event = Current->Contacts[Contact++];
            const FVector Place = ToWorld.TransformPosition(Event.Position);
            if (Event.Kind == TEXT("crack")) Sink(Run::Cue::MortarCrack, 0, Place);
            else if (Event.Kind == TEXT("subframe")) Sink(Run::Cue::SubframeSlide, 0, Place);
            else if (Event.Kind == TEXT("stream"))
            {
                Sink(Run::Cue::StreamClatter, 0, ToWorld.TransformPosition({-60., -110., 140.}));
                Sink(Run::Cue::StreamClatter, 1, ToWorld.TransformPosition({-60., 110., 140.}));
            }
            else if (Event.Kind == TEXT("lift") && Event.Course >= 0 && Event.Course < 16)
            {
                const uint16 Bit = 1 << Event.Course;
                if (Lifted & Bit) continue;
                Lifted |= Bit;
                Sink(Run::Cue::BlockLift, Event.Course, Place);
            }
            else if (Event.Kind == TEXT("course"))
            {
                Sink(Run::Cue::CourseLand, Event.Course, Place);
                Sink(Run::Cue::MortarSift, Event.Course, Place);
            }
        }
    }

    void SetVisible(bool bActive)
    {
        for (const auto& Piece : Pieces)
            if (auto* Draw = Piece.Draw.Get()) Draw->SetVisibility(bActive);
    }
};

FFrontRoomsRunRestack::~FFrontRoomsRunRestack()
{
    Reset();
}

bool FFrontRoomsRunRestack::Build(AActor& Owner, USceneComponent& Head, bool bPhoneStrips)
{
    Reset();
    const FString Kit = bPhoneStrips ? TEXT("Kit_RunRestack_Strips") : TEXT("Kit_RunRestack_Blocks");
    auto New = MakeShared<FRuntime>();
    if (!New->Flinch.Load(Kit + TEXT("_flinch.json")) || !New->Step.Load(Kit + TEXT("_step.json")) ||
        New->Flinch.Names != New->Step.Names) return false;
    New->Head = &Head;
    New->bPhone = bPhoneStrips;
    for (const auto& Name : New->Step.Names)
    {
        auto& Piece = New->Pieces.AddDefaulted_GetRef();
        for (int32 LOD = 0; LOD < (bPhoneStrips ? 1 : 3); ++LOD)
        {
            Piece.Levels[LOD].Reset(LoadPiece(Kit, Name, LOD, bPhoneStrips));
            if (!Piece.Levels[LOD].IsValid()) return false;
        }
    }
    for (auto& Piece : New->Pieces)
    {
        auto* Draw = NewObject<UStaticMeshComponent>(&Owner);
        Owner.AddInstanceComponent(Draw);
        Draw->SetupAttachment(&Head);
        Draw->SetMobility(EComponentMobility::Movable);
        Draw->SetStaticMesh(Piece.Levels[0].Get());
        Draw->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Draw->SetVisibility(false);
        Draw->RegisterComponent();
        Piece.Draw = Draw;
    }
    Runtime = MoveTemp(New);
    return true;
}

bool FFrontRoomsRunRestack::Sample(const Run::Motion& Motion, FVector Eye, FCueSink Sink)
{
    return Sample(Motion.RestackStep(),Motion.Current(),Eye,Sink);
}

bool FFrontRoomsRunRestack::Sample(const Run::Step* Step,const Run::Pose& Pose,FVector Eye,FCueSink Sink)
{
    if (!Runtime || !Runtime->Head.IsValid()) return false;
    auto& State = *Runtime;
    if (!Step)
    {
        if (State.Current)
        {
            State.Fire(State.Current->Duration, Sink);
            State.SetVisible(false);
            State.Current = nullptr;
        }
        return false;
    }

    if (!State.Current || State.ActiveStep != Pose.step)
    {
        if (State.Current) State.Fire(State.Current->Duration, Sink);
        State.Current = Step->cells >= 2 ? &State.Flinch : &State.Step;
        State.ActiveStep = Pose.step;
        State.Contact = 0;
        State.Lifted = 0;
        State.SetVisible(true);
    }
    const float ClipTime = FMath::Clamp(State.Current->At(*Step, Pose), 0.f, State.Current->Duration);
    State.Pose(ClipTime, Eye);
    State.Fire(ClipTime, Sink);
    return true;
}

void FFrontRoomsRunRestack::ClearPose()
{
    if (!Runtime || !Runtime->Current) return;
    Runtime->SetVisible(false);
    Runtime->Current = nullptr;
}

bool FFrontRoomsRunRestack::IsVisible() const
{
    return Runtime && Runtime->Current;
}

int32 FFrontRoomsRunRestack::NumPieces() const
{
    return Runtime ? Runtime->Pieces.Num() : 0;
}

void FFrontRoomsRunRestack::Reset()
{
    if (!Runtime) return;
    for (const auto& Piece : Runtime->Pieces)
        if (auto* Draw = Piece.Draw.Get()) Draw->DestroyComponent();
    Runtime.Reset();
}
