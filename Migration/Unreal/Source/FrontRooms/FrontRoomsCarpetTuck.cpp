#include "FrontRoomsCarpetTuck.h"

#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsVariation.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

#if WITH_EDITOR
#include "FrontRoomsShellLoft.h"
#include "Math/RandomStream.h"
#endif

namespace FrontRoomsCarpetTuck
{
    namespace
    {
        constexpr TCHAR Folder[] = TEXT("CarpetTuck");
        constexpr double LengthCm = 150.;
        constexpr int32 Variants = 4;
        FString RollName(int32 Variant) { return FString::Printf(TEXT("SM_CarpetTuck_%c"), TCHAR(TEXT('a') + Variant)); }
        const FString GapName(TEXT("SM_CarpetTuck_Gap"));

        UInstancedStaticMeshComponent* Lay(AActor& Owner, USceneComponent& Root, const FVector& Offset, UStaticMesh* Mesh, UMaterialInterface* Surface,
            const TArray<FTransform>& Places)
        {
            auto* Component = NewObject<UInstancedStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->ComponentTags.Add(TEXT("FrontRooms.CarpetTuck"));
            Component->SetupAttachment(&Root);
            Component->SetRelativeLocation(Offset);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetStaticMesh(Mesh);
            Component->SetMaterial(0, Surface);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCastShadow(false);
            Component->SetVisibleInRayTracing(false);   // as thin as the skirting: rays go on to the floor and the wall
            Component->SetCullDistances(0, 2400);
            Component->RegisterComponent();
            Component->AddInstances(Places, false, false, false);
            return Component;
        }
    }

    void LoadArt()
    {
        FrontRoomsShellMeshAsset::Load(Folder, GapName);
        for (int32 Variant = 0; Variant < Variants; ++Variant) FrontRoomsShellMeshAsset::Load(Folder, RollName(Variant));
    }

    void Cut(TArray<FRun>& Runs, TConstArrayView<FBox2D> Bare)
    {
        if (Bare.IsEmpty()) return;
        TArray<FRun> Kept;
        for (const FRun& Run : Runs)
        {
            const double Length = (Run.End - Run.Start).Size();
            const FVector Along = (Run.End - Run.Start).GetSafeNormal();
            TArray<FVector2D, TInlineAllocator<4>> Gone;
            for (const FBox2D& Area : Bare)
            {
                const FVector2D Near = Area.GetClosestPointTo(FVector2D(Run.Start + Run.Out * 2.));
                const double Across = (FVector(Near, 0.) - Run.Start) | Run.Out;
                if (Across < 1. || Across > 3.) continue;
                const double A = (FVector(Area.Min, 0.) - Run.Start) | Along, B = (FVector(Area.Max, 0.) - Run.Start) | Along;
                Gone.Emplace(FMath::Min(A, B), FMath::Max(A, B));
            }
            Gone.Sort([](const FVector2D& A, const FVector2D& B) { return A.X < B.X; });
            Gone.Emplace(Length, Length);
            double From = 0.;
            for (const FVector2D& Hole : Gone)
            {
                const double To = FMath::Min(Hole.X, Length);
                if (To - From > 2.)
                    Kept.Add({Run.Start + Along * From, Run.Start + Along * To, Run.Out, From == 0. && Run.bStartCorner, To == Length && Run.bEndCorner});
                From = FMath::Max(From, Hole.Y);
            }
        }
        Runs = MoveTemp(Kept);
    }

    bool Place(TConstArrayView<FRun> Runs, int32 Seed, AActor& Owner, USceneComponent& Root, const FVector& Offset, UMaterialInterface* Carpet,
        UMaterialInterface* Dark, TArray<TObjectPtr<UPrimitiveComponent>>& Parts)
    {
        using namespace FrontRoomsVariation;
        if (!FrontRoomsShellMeshAsset::IsDetailed()) return false;
        UStaticMesh* Rolls[Variants];
        UStaticMesh* const Gap = FrontRoomsShellMeshAsset::Load(Folder, GapName);
        for (int32 I = 0; I < Variants; ++I)
            if (Rolls[I] = FrontRoomsShellMeshAsset::Load(Folder, RollName(I)); !Rolls[I]) return false;
        if (!Gap || !Carpet || !Dark) return false;
        TArray<FTransform> Places[Variants], Gaps;
        for (const FRun& Run : Runs)
        {
            const FVector Along = (Run.End - Run.Start).GetSafeNormal();
            // Round an outside corner the two rolls run into each other.
            constexpr double Past = 3.;
            const double From = Run.bStartCorner ? -Past : 0., To = (Run.End - Run.Start).Size() + (Run.bEndCorner ? Past : 0.);
            if (To - From < 2.) continue;
            const int32 Count = FMath::Max(1, FMath::RoundToInt32((To - From) / LengthCm));
            const double Step = (To - From) / Count;
            const bool bTurned = (FVector::CrossProduct(Along, Run.Out) | FVector::UpVector) < 0.;
            const FQuat Turn = FRotationMatrix::MakeFromXY(bTurned ? -Along : Along, Run.Out).ToQuat();
            const FIntPoint Here(FMath::RoundToInt32(Run.Start.X + Offset.X), FMath::RoundToInt32(Run.Start.Y + Offset.Y));
            const int32 Way = FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(Run.Out.Y, Run.Out.X)));
            for (int32 Index = 0; Index < Count; ++Index)
            {
                const FVector Start = Run.Start + Along * (From + Step * (bTurned ? Index + 1 : Index));
                const int32 Variant = Pick(Seed, Here, EKind::CarpetTile, Way * 64 + Index, Variants);
                Places[Variant].Emplace(Turn, Start, FVector(Step / LengthCm, 1., 1.));
                Gaps.Emplace(Turn, Start, FVector(Step / LengthCm, 1., 1.));
            }
        }
        for (int32 I = 0; I < Variants; ++I)
            if (!Places[I].IsEmpty()) Parts.Add(Lay(Owner, Root, Offset, Rolls[I], Carpet, Places[I]));
        if (!Gaps.IsEmpty()) Parts.Add(Lay(Owner, Root, Offset, Gap, Dark, Gaps));
        return true;
    }

#if WITH_EDITOR
    namespace
    {
        using FrontRoomsShellMeshAsset::FLoft;

        // Away from the wall and up, cm: down in the gap, over the roll and out to where the carpet lies flat.
        constexpr double Roll[][2] = {{.02, -.5}, {.03, -.1}, {.12, .22}, {.32, .44}, {.62, .55}, {1.0, .53}, {1.5, .41}, {2.2, .23}, {3.1, .07}, {4.2, -.05}};

        bool BakeRoll(int32 Variant)
        {
            FRandomStream Dice(6857 + 41 * Variant);
            struct FHump { double At, Half, Size; };
            TArray<FHump> Rises, Gaps;
            for (int32 I = 0; I < 9; ++I) Rises.Add({Dice.FRandRange(0.f, 150.f), Dice.FRandRange(4.f, 18.f), Dice.FRandRange(-.45f, .6f)});
            for (int32 I = 0; I < 11; ++I) Gaps.Add({Dice.FRandRange(0.f, 150.f), Dice.FRandRange(1.5f, 12.f), Dice.FRandRange(-.16f, .26f)});
            const auto Sum = [](const TArray<FHump>& Humps, double X)
            {
                double Value = 0.;
                for (const FHump& Hump : Humps) Value += Hump.Size * FMath::Exp(-FMath::Square((X - Hump.At) / Hump.Half));
                return Value * FMath::SmoothStep(0., 4., X) * FMath::SmoothStep(0., 4., LengthCm - X);     // all ends fit all others
            };
            TArray<double> Marks;
            for (const auto& P : Roll) Marks.Add(P[0]);
            TArray<FLoft::FStation> Stations;
            for (double X = 0.; X < LengthCm + .1; X += 3.)
            {
                auto& Station = Stations.AddDefaulted_GetRef();
                Station.Along = X;
                Station.Out = FVector::RightVector;
                Station.Foot = FVector(X, 0., 0.);
                const double Rise = FMath::Clamp(1. + Sum(Rises, X), .45, 1.7), Gap = FMath::Clamp(.10 + Sum(Gaps, X), -.04, .45);
                for (const auto& P : Roll)
                    Station.Points.Add(FVector(X, P[0] + Gap * FMath::Clamp(1. - P[0] / 3., 0., 1.), P[1] > 0. ? P[1] * Rise : P[1]));
            }
            FLoft Skin(Marks);
            Skin.Join(Stations, false);
            return FrontRoomsShellMeshAsset::Save(Folder, RollName(Variant), 1, MoveTemp(Skin.Mesh), {{1.f, 1.f}, {.5f, .09f}});
        }

        bool BakeGap()
        {
            // What one sees between the roll and the wall.
            const double Marks[] = {0., .35, .7};
            TArray<FLoft::FStation> Stations;
            for (const double X : {0., LengthCm})
            {
                auto& Station = Stations.AddDefaulted_GetRef();
                Station.Along = X;
                Station.Out = FVector::RightVector;
                Station.Foot = FVector(X, 0., 0.);
                for (const double Y : Marks) Station.Points.Add(FVector(X, Y, .03));
            }
            FLoft Skin(Marks);
            Skin.Join(Stations, false);
            return FrontRoomsShellMeshAsset::Save(Folder, GapName, 1, MoveTemp(Skin.Mesh), {{1.f, 1.f}});
        }
    }

    bool Bake()
    {
        bool bGood = BakeGap();
        for (int32 Variant = 0; Variant < Variants; ++Variant) bGood &= BakeRoll(Variant);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms carpet tuck: %s."), bGood ? TEXT("saved") : TEXT("not saved"));
        return bGood;
    }
#endif
}
