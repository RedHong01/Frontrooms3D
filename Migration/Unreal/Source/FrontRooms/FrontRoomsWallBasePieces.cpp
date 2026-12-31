#include "FrontRoomsWallBasePieces.h"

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

namespace FrontRoomsWallBasePieces
{
    namespace
    {
        constexpr TCHAR Folder[] = TEXT("WallBase");
        FString LengthName(int32 Variant) { return FString::Printf(TEXT("SM_WallBase_Length_%c"), TCHAR(TEXT('a') + Variant)); }
        FString CornerName(int32 Variant) { return FString::Printf(TEXT("SM_WallBase_Corner_%c"), TCHAR(TEXT('a') + Variant)); }
    }

    UStaticMesh* LoadLength(int32 Variant) { return FrontRoomsShellMeshAsset::Load(Folder, LengthName(Variant)); }
    UStaticMesh* LoadCorner(int32 Variant) { return FrontRoomsShellMeshAsset::Load(Folder, CornerName(Variant)); }

    void LoadArt()
    {
        for (int32 I = 0; I < Variants; ++I) LoadLength(I);
        for (int32 I = 0; I < CornerVariants; ++I) LoadCorner(I);
    }

    bool Place(TConstArrayView<FRun> Runs, int32 Seed, AActor& Owner, USceneComponent& Root, const FVector& Offset, UMaterialInterface* Surface,
        TArray<TObjectPtr<UPrimitiveComponent>>& Parts)
    {
        if (!FrontRoomsShellMeshAsset::IsDetailed()) return false;
        UStaticMesh* Meshes[Variants + CornerVariants];
        for (int32 I = 0; I < UE_ARRAY_COUNT(Meshes); ++I)
            if (Meshes[I] = I < Variants ? LoadLength(I) : LoadCorner(I - Variants); !Meshes[I]) return false;
        if (!Surface) return false;
        using FrontRoomsVariation::EKind;
        TArray<FTransform> Places[Variants + CornerVariants];
        TSet<FIntPoint> Corners;
        const auto Key = [&](const FVector& Point) { return FIntPoint(FMath::RoundToInt32(Point.X + Offset.X), FMath::RoundToInt32(Point.Y + Offset.Y)); };
        for (const FRun& Run : Runs)
        {
            const FVector Along = (Run.End - Run.Start).GetSafeNormal();
            double From = 0., To = (Run.End - Run.Start).Size();
            for (const bool bEnd : {false, true})
            {
                if (!(bEnd ? Run.bEndCorner : Run.bStartCorner)) continue;
                const FVector Corner = bEnd ? Run.End : Run.Start, Beside = bEnd ? Along : -Along;
                (bEnd ? To : From) += bEnd ? -LegCm : LegCm;
                bool bKnown = false;
                Corners.Add(Key(Corner), &bKnown);
                if (bKnown) continue;           // the run on the other wall ends in the same corner
                const bool bRight = (FVector::CrossProduct(Run.Out, Beside) | FVector::UpVector) > 0.;
                const int32 Variant = FrontRoomsVariation::Pick(Seed, Key(Corner), EKind::WallBase, 1, CornerVariants);
                Places[Variants + Variant].Emplace(FRotationMatrix::MakeFromXY(bRight ? Run.Out : Beside, bRight ? Beside : Run.Out).ToQuat(), Corner);
            }
            if (To - From < .5) continue;
            const FIntPoint Here = Key(Run.Start);
            const int32 Way = FMath::RoundToInt32(FMath::RadiansToDegrees(FMath::Atan2(Run.Out.Y, Run.Out.X)));
            // The first length is what was left of the last one from the wall before.
            constexpr double Shortest = 14.;
            double At = From, Next = From + FMath::Lerp(Shortest, LengthCm, FrontRoomsVariation::Unit(Seed, Here, EKind::WallBase, Way));
            for (int32 Index = 0; At < To - .01; ++Index)
            {
                if (Next > To - Shortest) Next = To;
                const int32 Number = Way * 64 + Index;
                const int32 Variant = FrontRoomsVariation::Pick(Seed, Here, EKind::WallBase, Number, Variants, 1);
                // Glued by hand: a millimetre or so up or down and a hair askew.
                const double Rise = .13 * FrontRoomsVariation::Slip(Seed, Here, EKind::WallBase, Number, 2);
                const FVector X = (Along + FVector::UpVector * (.0009 * FrontRoomsVariation::Slip(Seed, Here, EKind::WallBase, Number, 3))).GetSafeNormal();
                // The mesh runs along X with the wall on its left or on its right, so half of the lengths lie the other way round.
                const bool bTurned = (FVector::CrossProduct(Along, Run.Out) | FVector::UpVector) < 0.;
                const FVector Start = Run.Start + Along * (bTurned ? Next : At) + FVector::UpVector * Rise;
                Places[Variant].Emplace(FRotationMatrix::MakeFromXY(bTurned ? -X : X, Run.Out).ToQuat(), Start, FVector((Next - At) / LengthCm, 1., 1.));
                At = Next;
                Next += LengthCm;
            }
        }
        for (int32 I = 0; I < UE_ARRAY_COUNT(Meshes); ++I)
        {
            if (Places[I].IsEmpty()) continue;
            auto* Component = NewObject<UInstancedStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->ComponentTags.Add(TEXT("FrontRooms.OfficeWallBase"));
            Component->SetupAttachment(&Root);
            Component->SetRelativeLocation(Offset);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetStaticMesh(Meshes[I]);
            Component->SetMaterial(0, Surface);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetGenerateOverlapEvents(false);
            Component->SetCastShadow(false);
            Component->SetVisibleInRayTracing(false);   // a strip this thin has no light of its own to give: rays go on to the wall
            Component->RegisterComponent();
            Component->AddInstances(Places[I], false, false, false);
            Parts.Add(Component);
        }
        return true;
    }

#if WITH_EDITOR
    namespace
    {
        // Out of the wall and up, cm: from behind the lip over the face down to the toe on the carpet.
        constexpr double Outline[][2] = {{.02, 10.}, {.14, 10.05}, {.25, 9.99}, {.32, 9.84}, {.345, 9.4}, {.36, 7.}, {.36, 4.2}, {.37, 2.7},
            {.42, 1.95}, {.52, 1.35}, {.68, .85}, {.88, .48}, {1.06, .24}, {1.14, .1}, {1.15, 0.}};
        using FrontRoomsShellMeshAsset::FLoft;

        TConstArrayView<double> Marks()
        {
            static const TArray<double> Heights = [] { TArray<double> Result; for (const auto& P : Outline) Result.Add(P[1]); return Result; }();
            return Heights;
        }

        /** What the glue, the heat and the vacuum did to a section. Lift pulls the lip off the wall, Wave moves the lip up and down. */
        void Section(FLoft::FStation& Station, const FVector& Base, const FVector& Out, double Lift, double Wave, double Toe, double Thick)
        {
            Station.Out = Out;
            Station.Foot = Base;
            for (const auto& P : Outline)
            {
                const double Up = P[1] / 10., Low = FMath::Clamp(1. - P[1] / 1.6, 0., 1.);
                const double Reach = P[0] * Thick + Lift * FMath::Square(FMath::Clamp(Up, 0., 1.)) + Toe * Low;
                Station.Points.Add(Base + Out * Reach + FVector::UpVector * (P[1] + Wave * Up));
            }
        }

        bool BakeLength(int32 Variant)
        {
            FRandomStream Dice(4111 + 31 * Variant);
            struct FHump { double At, Half, Size; };
            TArray<FHump> Lifts, Waves, Toes;
            for (int32 I = 0; I < 3; ++I) Lifts.Add({Dice.FRandRange(12.f, 110.f), Dice.FRandRange(4.f, 13.f), Dice.FRandRange(.04f, .20f)});
            for (int32 I = 0; I < 5; ++I) Waves.Add({Dice.FRandRange(0.f, 122.f), Dice.FRandRange(7.f, 24.f), Dice.FRandRange(-.09f, .09f)});
            for (int32 I = 0; I < 9; ++I) Toes.Add({Dice.FRandRange(0.f, 122.f), Dice.FRandRange(2.5f, 9.f), Dice.FRandRange(-.22f, .28f)});
            // The ends curl: that is where the glue was thinnest and the vacuum catches.
            Lifts.Add({0., Dice.FRandRange(2.5f, 6.f), Dice.FRandRange(.02f, .16f)});
            Lifts.Add({LengthCm, Dice.FRandRange(2.5f, 6.f), Dice.FRandRange(.02f, .16f)});
            const auto Sum = [](const TArray<FHump>& Humps, double X)
            {
                double Value = 0.;
                for (const FHump& Hump : Humps) Value += Hump.Size * FMath::Exp(-FMath::Square((X - Hump.At) / Hump.Half));
                return Value;
            };
            TArray<FLoft::FStation> Stations;
            const double Gap[] = {Dice.FRandRange(.02f, .09f), Dice.FRandRange(.02f, .09f)};
            for (double X : {0., 1., 2.5, 5., 8., 12., 17., 23., 29., 35., 41., 47., 53., 59., 65., 71., 77., 83., 89., 95., 101., 106., 111., 115., 118., 120.4, 121.5, 122.})
            {
                X = FMath::Clamp(X, Gap[0], LengthCm - Gap[1]);
                auto& Station = Stations.AddDefaulted_GetRef();
                Station.Along = X;
                Section(Station, FVector(X, 0., 0.), FVector::RightVector, Sum(Lifts, X), Sum(Waves, X), Sum(Toes, X), 1.);
            }
            FLoft Skin(Marks());
            Skin.Join(Stations, true);
            return FrontRoomsShellMeshAsset::Save(Folder, LengthName(Variant), 1, MoveTemp(Skin.Mesh), {{1.f, 1.f}, {.35f, .28f}, {.08f, .09f}});
        }

        bool BakeCorner(int32 Variant)
        {
            FRandomStream Dice(5903 + 17 * Variant);
            constexpr double Radius = .85;
            TArray<FLoft::FStation> Stations;
            const auto Leg = [&](bool bFirst, double Distance)
            {
                // Both legs end like the lengths beside them, so that no seam shows where two corners meet.
                const double Off = FMath::Clamp((LegCm - Distance) / 5., 0., 1.);
                const FVector Out = bFirst ? FVector::ForwardVector : FVector::RightVector, Back = bFirst ? FVector::RightVector : FVector::ForwardVector;
                auto& Station = Stations.AddDefaulted_GetRef();
                Station.Along = (bFirst ? -1. : 1.) * Distance;
                Station.Bent = FMath::Exp(-FMath::Square(Distance / 1.8));
                Section(Station, Back * -Distance, Out, Off * Dice.FRandRange(.02f, .10f), 0., Off * Dice.FRandRange(-.12f, .1f), 1.);
            };
            for (const double Distance : {LegCm, 5.5, 3.5, 2., 1.2}) Leg(true, Distance);
            for (int32 I = 0; I <= 6; ++I)
            {
                const double Angle = UE_HALF_PI * I / 6.;
                const FVector Out(FMath::Cos(Angle), FMath::Sin(Angle), 0.);
                auto& Station = Stations.AddDefaulted_GetRef();
                Station.Along = (I / 3. - 1.) * Radius;
                Station.Bent = 1.;
                // Pulled round the corner its lip dips and its toe gets short.
                Section(Station, FVector(-Radius, -Radius, 0.) + Out * Radius, Out, .02, -.12, -.25, 1.);
            }
            for (const double Distance : {1.2, 2., 3.5, 5.5, LegCm}) Leg(false, Distance);
            FLoft Skin(Marks());
            Skin.Join(Stations, false);
            return FrontRoomsShellMeshAsset::Save(Folder, CornerName(Variant), 1, MoveTemp(Skin.Mesh), {{1.f, 1.f}, {.4f, .1f}});
        }
    }

    bool Bake()
    {
        bool bGood = true;
        for (int32 Variant = 0; Variant < Variants; ++Variant) bGood &= BakeLength(Variant);
        for (int32 Variant = 0; Variant < CornerVariants; ++Variant) bGood &= BakeCorner(Variant);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms skirting: %s."), bGood ? TEXT("saved") : TEXT("not saved"));
        return bGood;
    }
#endif
}
