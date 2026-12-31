#include "FrontRoomsDoorDebris.h"

#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"
#include "Tasks/Task.h"

struct FFrontRoomsDoorDebrisClip
{
    struct FKey
    {
        FVector Position;
        FQuat Rotation;
    };

    struct FTrack
    {
        FString Name;
        FVector BakedOrigin;
        TArray<FKey> Keys;
    };

    FString MeshKit;
    TArray<FTrack> Tracks;
    int32 Frames = 0;
    float Rate = 0.f;
};

namespace
{
    struct FDebrisFamily
    {
        const TCHAR* Name;
        int32 ThrowCount;
        int32 PieceCount;
        bool bLatchStrip;
    };

    const FDebrisFamily& FamilyDefinition(EFrontRoomsDoorDebrisFamily Family)
    {
        static constexpr FDebrisFamily Veneer{TEXT("Kit_DoorLeafBreak_Veneer_DA"), 4, 31, true};
        static constexpr FDebrisFamily Steel{TEXT("Kit_DoorLeafBreak_Steel_DA"), 4, 16, false};
        return Family == EFrontRoomsDoorDebrisFamily::Steel ? Steel : Veneer;
    }

    TSharedPtr<FJsonObject> ReadSidecar(const FString& Name)
    {
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/DoorDebris") / (Name + TEXT(".json"));
        FString Text;
        TSharedPtr<FJsonObject> Json;
        if (FFileHelper::LoadFileToString(Text, *Path))
            FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Json);
        return Json;
    }

    double Number(const TArray<TSharedPtr<FJsonValue>>& Values, int32 Index)
    {
        return Values[Index]->AsNumber();
    }

    FVector Position(const TArray<TSharedPtr<FJsonValue>>& Values, int32 Index = 0)
    {
        // FBX import maps Unity (X normal, Y up, Z down the leaf) to UE (X along the leaf, Y normal, Z up).
        return 100. * FVector(Number(Values, Index + 2), Number(Values, Index), Number(Values, Index + 1));
    }

    bool Numbers(const TArray<TSharedPtr<FJsonValue>>& Values, int32 Count)
    {
        return Values.Num() == Count && !Values.ContainsByPredicate([](const TSharedPtr<FJsonValue>& Value)
        {
            return !Value || Value->Type != EJson::Number || !FMath::IsFinite(Value->AsNumber());
        });
    }

    using FClipPtr = TSharedPtr<const FFrontRoomsDoorDebrisClip>;

    FClipPtr ReadClip(const FDebrisFamily& Family, int32 Motif, int32 Throw)
    {
        const auto Catalog = ReadSidecar(Family.Name);
        const TArray<TSharedPtr<FJsonValue>>* Motifs = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Throws = nullptr;
        FString ThrowName;
        if (!Catalog || !Catalog->TryGetArrayField(TEXT("motifs"), Motifs) || !Motifs->IsValidIndex(Motif)
            || !Catalog->TryGetArrayField(TEXT("throws"), Throws) || Throws->Num() != Family.ThrowCount
            || !(*Throws)[Throw]->TryGetString(ThrowName)
            || ThrowName != FString::Printf(TEXT("%s_throw%d"), Family.Name, Throw))
            return {};

        const auto Motion = ReadSidecar(ThrowName);
        const TArray<TSharedPtr<FJsonValue>>* Pieces = nullptr;
        bool bRelative = false;
        double Rate = 0.;
        int32 Frames = 0;
        if (!Motion
            || !Motion->TryGetArrayField(TEXT("pieces"), Pieces) || Pieces->Num() != Family.PieceCount
            || !Motion->TryGetBoolField(TEXT("relative"), bRelative) || !bRelative
            || !Motion->TryGetNumberField(TEXT("hz"), Rate) || Rate != 30.
            || !Motion->TryGetNumberField(TEXT("frames"), Frames) || Frames != 61)
            return {};

        auto Result = MakeShared<FFrontRoomsDoorDebrisClip>();
        Result->Rate = static_cast<float>(Rate);
        Result->Frames = Frames;
        const TSharedPtr<FJsonObject>* Variant = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* RestPieces = nullptr;
        const FString ExpectedKit = FString::Printf(TEXT("%s_Deb%d"), Family.Name, Motif);
        if (!(*Motifs)[Motif]->TryGetObject(Variant) || !(*Variant)->TryGetStringField(TEXT("debris"), Result->MeshKit)
            || Result->MeshKit != ExpectedKit
            || !(*Variant)->TryGetArrayField(TEXT("debrisRest"), RestPieces) || RestPieces->Num() != Family.PieceCount)
            return {};

        TMap<FString, FVector> MotifRest;
        for (const auto& Item : *RestPieces)
        {
            const TSharedPtr<FJsonObject>* Piece = nullptr;
            const TArray<TSharedPtr<FJsonValue>>* Rest = nullptr;
            FString Name;
            if (!Item->TryGetObject(Piece) || !(*Piece)->TryGetStringField(TEXT("name"), Name) || Name.IsEmpty()
                || MotifRest.Contains(Name) || !(*Piece)->TryGetArrayField(TEXT("pos"), Rest) || !Numbers(*Rest, 3))
                return {};
            MotifRest.Add(MoveTemp(Name), Position(*Rest));
        }

        bool bHasStrip = false;
        Result->Tracks.Reserve(Family.PieceCount);
        for (const auto& Item : *Pieces)
        {
            const TSharedPtr<FJsonObject>* Piece = nullptr;
            const TArray<TSharedPtr<FJsonValue>>* Rest = nullptr;
            const TArray<TSharedPtr<FJsonValue>>* Keys = nullptr;
            FString Name;
            if (!Item->TryGetObject(Piece) || !(*Piece)->TryGetStringField(TEXT("name"), Name)
                || !(*Piece)->TryGetArrayField(TEXT("rest"), Rest) || !Numbers(*Rest, 3)
                || !(*Piece)->TryGetArrayField(TEXT("keys"), Keys) || !Numbers(*Keys, Frames * 7))
                return {};

            FVector Origin;
            if (!MotifRest.RemoveAndCopyValue(Name, Origin)) return {};
            bHasStrip |= Name == TEXT("deb_strip");
            auto& Track = Result->Tracks.AddDefaulted_GetRef();
            Track.Name = MoveTemp(Name);
            Track.BakedOrigin = Origin;
            const FVector Offset = Origin - Position(*Rest);
            Track.Keys.Reserve(Frames);
            for (int32 Index = 0; Index < Frames * 7; Index += 7)
            {
                FQuat Rotation(Number(*Keys, Index + 5), Number(*Keys, Index + 3),
                    Number(*Keys, Index + 4), Number(*Keys, Index + 6));
                if (FMath::Abs(Rotation.SizeSquared() - 1.) > .01) return {};
                Track.Keys.Add({Position(*Keys, Index) + Offset, Rotation.GetNormalized()});
            }
        }

        if (bHasStrip != Family.bLatchStrip) return {};
        return Result;
    }

    TMap<FString, UE::Tasks::TTask<FClipPtr>>& Clips()
    {
        static TMap<FString, UE::Tasks::TTask<FClipPtr>> Read;
        return Read;
    }

    FString ClipKey(const FDebrisFamily& Family, int32 Motif, int32 Throw)
    {
        return FString::Printf(TEXT("%s/%d/%d"), Family.Name, Motif, Throw);
    }

    void BeginClip(const FDebrisFamily& Family, int32 Motif, int32 Throw)
    {
        if (Motif < 0 || Throw < 0 || Throw >= Family.ThrowCount) return;
        auto& Clip = Clips().FindOrAdd(ClipKey(Family, Motif, Throw));
        if (!Clip.IsValid())
            Clip = UE::Tasks::Launch(UE_SOURCE_LOCATION, [&Family, Motif, Throw] { return ReadClip(Family, Motif, Throw); });
    }

    FClipPtr LoadClip(const FDebrisFamily& Family, int32 Motif, int32 Throw)
    {
        BeginClip(Family, Motif, Throw);
        const FString Key = ClipKey(Family, Motif, Throw);
        auto* Clip = Clips().Find(Key);
        if (!Clip) return {};
        const FClipPtr Result = Clip->GetResult();
        if (!Result) Clips().Remove(Key);
        return Result;
    }

    FString PiecePath(const FString& Kit, const FString& Piece)
    {
        const FString Name = Kit + TEXT("_") + Piece;
        return FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), *Kit, *Name, *Name);
    }

    FName AuthoredSlot(const FStaticMaterial& Slot)
    {
#if WITH_EDITORONLY_DATA
        if (!Slot.ImportedMaterialSlotName.IsNone()) return Slot.ImportedMaterialSlotName;
#endif
        return Slot.MaterialSlotName;
    }

    void ApplySurfaces(UStaticMeshComponent& Part, const UStaticMeshComponent* Source)
    {
        if (!Source || !Source->GetStaticMesh()) return;
        const auto& Slots = Part.GetStaticMesh()->GetStaticMaterials();
        const auto& SourceSlots = Source->GetStaticMesh()->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            const FName Name = AuthoredSlot(Slots[Index]);
            int32 Match = SourceSlots.IndexOfByPredicate([Name](const FStaticMaterial& Slot)
            {
                return AuthoredSlot(Slot) == Name;
            });
            if (Match == INDEX_NONE && Name == TEXT("Door_Enamel"))
            {
                // The enamel flakes take the original painted face, including the louvre's BackOfHouse finish.
                Match = SourceSlots.IndexOfByPredicate([](const FStaticMaterial& Slot)
                {
                    const FName SourceName = AuthoredSlot(Slot);
                    return SourceName == TEXT("Door_BackOfHouse_Map") || SourceName == TEXT("Painted_Metal");
                });
            }
            if (Match != INDEX_NONE)
                if (auto* Material = Source->GetMaterial(Match)) Part.SetMaterial(Index, Material);
        }
    }
}

int32 FFrontRoomsDoorDebris::ThrowVariant(uint64 EdgeBits, EFrontRoomsDoorDebrisFamily Family)
{
    // FrontRoomsDoorBreakRecords.Hash(edge, salt: 2), truncated before the modulo.
    uint64 Mix = EdgeBits * 0x9E3779B97F4A7C15ull ^ uint64(2) * 0xC2B2AE3D27D4EB4Full;
    Mix = (Mix ^ (Mix >> 30)) * 0xBF58476D1CE4E5B9ull;
    Mix = (Mix ^ (Mix >> 27)) * 0x94D049BB133111EBull;
    return static_cast<uint32>(Mix ^ (Mix >> 31)) % FamilyDefinition(Family).ThrowCount;
}

void FFrontRoomsDoorDebris::Prepare(int32 Motif, int32 Throw, EFrontRoomsDoorDebrisFamily Family, TArray<FSoftObjectPath>& Meshes)
{
    const auto& Definition = FamilyDefinition(Family);
    BeginClip(Definition, Motif, Throw);
    const FString Kit = FString::Printf(TEXT("%s_Deb%d"), Definition.Name, Motif);
    const auto Add = [&](const TCHAR* Kind, int32 Count)
    {
        for (int32 Index = 0; Index < Count; ++Index)
            Meshes.Emplace(PiecePath(Kit, FString::Printf(TEXT("deb_%s_%02d"), Kind, Index)));
    };
    if (Family == EFrontRoomsDoorDebrisFamily::Steel)
    {
        Add(TEXT("chip"), 10);
        Add(TEXT("gyp"), 6);
        return;
    }
    Add(TEXT("crm"), 16);
    Add(TEXT("spl"), 14);
    Meshes.Emplace(PiecePath(Kit, TEXT("deb_strip")));
}

bool FFrontRoomsDoorDebris::Start(USceneComponent& StationaryFrame, int32 Motif, int32 Throw, float BurstSign,
    const UStaticMeshComponent* FinishSource, bool bSettled, EFrontRoomsDoorDebrisFamily Family)
{
    AActor* Owner = StationaryFrame.GetOwner();
    if (!Owner || !StationaryFrame.IsRegistered()) return false;

    const auto& Definition = FamilyDefinition(Family);
    const auto Motion = LoadClip(Definition, Motif, Throw);
    if (!Motion)
    {
        UE_LOG(LogTemp, Warning, TEXT("%s debris sidecars are missing or invalid (motif %d, throw %d)."),
            Definition.Name, Motif, Throw);
        return false;
    }
    if (Frame.Get() == &StationaryFrame && Clip == Motion && !Pieces.IsEmpty()) return true;

    // Resolve the entire assembly before replacing any visible pieces.
    TArray<UStaticMesh*> Meshes;
    for (const auto& Track : Motion->Tracks)
    {
        const FString Path = PiecePath(Motion->MeshKit, Track.Name);
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
        if (!Mesh)
        {
            UE_LOG(LogTemp, Warning, TEXT("Missing door debris mesh %s."), *Path);
            return false;
        }
        Meshes.Add(Mesh);
    }

    Reset();
    Clip = Motion;
    Frame = &StationaryFrame;
    bMirrored = BurstSign < 0.f;
    Elapsed = bSettled ? (Clip->Frames - 1) / Clip->Rate : 0.f;
    for (int32 Index = 0; Index < Meshes.Num(); ++Index)
    {
        const auto& Track = Clip->Tracks[Index];
        const bool bStrip = Track.Name == TEXT("deb_strip");
        const FName ComponentName(*(TEXT("DoorDebris_") + Track.Name));
        auto* Part = NewObject<UStaticMeshComponent>(Owner,
            MakeUniqueObjectName(Owner, UStaticMeshComponent::StaticClass(), ComponentName), RF_Transient);
        Owner->AddInstanceComponent(Part);
        Part->SetMobility(EComponentMobility::Movable);
        if (bStrip)
        {
            // The loose latch hardware can mount at the animated authored origin, separate from the baked mesh.
            static const FName PivotName(TEXT("DoorDebrisStripPivot"));
            auto* Pivot = NewObject<USceneComponent>(Owner,
                MakeUniqueObjectName(Owner, USceneComponent::StaticClass(), PivotName), RF_Transient);
            Owner->AddInstanceComponent(Pivot);
            Pivot->SetupAttachment(&StationaryFrame);
            Pivot->SetMobility(EComponentMobility::Movable);
            StripOrigin = Pivot;
            StripPiece = Part;
            Part->SetupAttachment(Pivot);
            Part->SetRelativeLocation(-Track.BakedOrigin);
        }
        else
        {
            Part->SetupAttachment(&StationaryFrame);
        }
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCastShadow(true);
        Part->SetStaticMesh(Meshes[Index]);
        ApplySurfaces(*Part, FinishSource);
        Pieces.Add(Part);
        Free.Add(bStrip ? 1.f : FreeShare(Index, Meshes[Index]->GetBounds().BoxExtent.GetMax()));
    }
    ApplyPose();
    if (StripOrigin.IsValid()) StripOrigin->RegisterComponent();
    for (const auto& Part : Pieces) Part->RegisterComponent();
    return true;
}

bool FFrontRoomsDoorDebris::IsPlaying() const
{
    return Clip && Frame.IsValid() && Elapsed < (Clip->Frames - 1) / Clip->Rate;
}

bool FFrontRoomsDoorDebris::Tick(float GameDelta)
{
    if (!IsPlaying()) return false;
    Elapsed = FMath::Min(Elapsed + FMath::Max(0.f, GameDelta), (Clip->Frames - 1) / Clip->Rate);
    ApplyPose();
    return IsPlaying();
}

// The recorded throws know no furniture. A piece that would come to rest in or behind something stops in front of it.
float FFrontRoomsDoorDebris::FreeShare(int32 Track, float RadiusCm) const
{
    constexpr double LeafSweep = 90., FromWall = 15.;
    const auto* World = Frame->GetWorld();
    const FVector From = Clip->Tracks[Track].Keys[0].Position, To = Clip->Tracks[Track].Keys.Last().Position;
    const FVector2D Way(To - From);
    const double Length = Way.Size(), Flip = bMirrored ? -1. : 1.;
    if (!World || Length + RadiusCm < LeafSweep) return 1.f;
    const FVector Out(Way.X / Length, Way.Y / Length * Flip, 0.);
    const FVector Low(From.X, From.Y * Flip, FMath::Max(To.Z, 4.));
    const auto& Space = Frame->GetComponentTransform();
    FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsDoorDebris), false, Frame->GetOwner());
    FHitResult Hit;
    if (!World->LineTraceSingleByChannel(Hit, Space.TransformPosition(Low + Out * FromWall),
        Space.TransformPosition(Low + Out * (Length + RadiusCm)), ECC_Visibility, Query) || Hit.bStartPenetrating) return 1.f;
    return FMath::Clamp((FromWall + Hit.Distance - RadiusCm) / Length, 0., 1.);
}

void FFrontRoomsDoorDebris::ApplyPose()
{
    const float Sample = Elapsed * Clip->Rate;
    const int32 A = FMath::Min(FMath::FloorToInt(Sample), Clip->Frames - 2);
    const float Alpha = FMath::Clamp(Sample - A, 0.f, 1.f);
    for (int32 Index = 0; Index < Pieces.Num(); ++Index)
    {
        auto* Part = Pieces[Index].Get();
        if (!Part) continue;
        const auto& Track = Clip->Tracks[Index];
        const auto& Keys = Track.Keys;
        FVector Local = FMath::Lerp(Keys[A].Position, Keys[A + 1].Position, Alpha);
        FQuat Rotation = FQuat::Slerp(Keys[A].Rotation, Keys[A + 1].Rotation, Alpha);
        if (Free.IsValidIndex(Index) && Free[Index] < 1.f)
        {
            const FVector2D Way(Keys.Last().Position - Keys[0].Position), Out = Way.GetSafeNormal();
            const double Over = FVector2D::DotProduct(FVector2D(Local - Keys[0].Position), Out) - Way.Size() * Free[Index];
            if (Over > 0.) Local -= FVector(Out * Over, 0.);
        }
        USceneComponent* PoseTarget = Part;
        if (Part == StripPiece.Get() && StripOrigin.IsValid())
        {
            PoseTarget = StripOrigin.Get();
        }
        else
        {
            // UE flattened the FBX node translation into the vertices. Animate about the
            // original authored centroid by removing its rotated offset from the mesh origin.
            Local -= Rotation.RotateVector(Track.BakedOrigin);
        }
        if (bMirrored)
        {
            // Conjugate the rotation by the Y reflection and apply the matching mesh scale.
            Local.Y = -Local.Y;
            Rotation = FQuat(-Rotation.X, Rotation.Y, -Rotation.Z, Rotation.W);
        }
        PoseTarget->SetRelativeTransform(FTransform(Rotation, Local, FVector(1., bMirrored ? -1. : 1., 1.)));
    }
}

void FFrontRoomsDoorDebris::Reset()
{
    for (const auto& Piece : Pieces)
    {
        auto* Part = Piece.Get();
        if (!Part) continue;
        if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
        Part->DestroyComponent();
    }
    Pieces.Reset();
    Free.Reset();
    if (auto* Pivot = StripOrigin.Get())
    {
        if (auto* Owner = Pivot->GetOwner()) Owner->RemoveInstanceComponent(Pivot);
        Pivot->DestroyComponent();
    }
    StripOrigin.Reset();
    StripPiece.Reset();
    Frame.Reset();
    Clip.Reset();
    Elapsed = 0.f;
}
