#include "FrontRoomsWallEdgeMesh.h"

#include "Engine/StaticMesh.h"
#include "FrontRoomsShellMeshAsset.h"

#if WITH_EDITOR
#include "Math/RandomStream.h"
#include "StaticMeshAttributes.h"
#endif

namespace FrontRoomsWallEdgeMesh
{
    namespace
    {
        FString AssetName(EShape Shape, EFinish Finish, int32 Level, int32 Variant)
        {
            constexpr const TCHAR* Names[] = {TEXT("Corner"), TEXT("End"), TEXT("Arch"), TEXT("Lintel")};
            return FString::Printf(TEXT("SM_WallEdge_%s_%s_%d%c"), Names[int32(Shape)],
                Finish == EFinish::Paint ? TEXT("Paint") : TEXT("Paper"), Level, TCHAR(TEXT('a') + Variant));
        }

        constexpr TCHAR Folder[] = TEXT("WallEdges");
    }

    UStaticMesh* Load(EShape Shape, EFinish Finish, int32 Level, int32 Variant)
    {
        return FrontRoomsShellMeshAsset::Load(Folder, AssetName(Shape, Finish, Level, Variant));
    }

#if WITH_EDITOR
    namespace
    {
        constexpr double WallCm = 16., HalfWall = WallCm * .5;
        constexpr double ProudCm = .025;    // in front of the wall's own box

        struct FStrength
        {
            double Radius;      // of the round, cm
            double Crown;       // how far the compound stands proud at the edge
            double Wave;        // how far the line wanders
            double DentDepth;
            int32 Dents;
            double Blister;     // paper that let go of the wall beside the edge
        };
        constexpr FStrength PaintStrength[Levels] = {{.7, .12, .10, .35, 2, 0.}, {1.2, .22, .24, .70, 4, 0.}, {1.9, .34, .42, 1.15, 7, 0.}};
        constexpr FStrength PaperStrength[Levels] = {{.65, .12, .18, .40, 3, .09}, {.95, .20, .32, .70, 5, .16}, {1.3, .27, .45, .95, 7, .22}};

        double Smooth(double From, double To, double X) { return FMath::SmoothStep(From, To, X); }

        /** A line that wanders between about -1 and 1 along a height in cm. */
        struct FWave
        {
            FWave(FRandomStream& Dice, double Longest)
            {
                double Length = Longest, Share = .52;
                for (auto& Part : Parts)
                {
                    Part = FVector(UE_TWO_PI / (Length * Dice.FRandRange(.85f, 1.15f)), Dice.FRandRange(0.f, UE_TWO_PI), Share);
                    Length *= .47;
                    Share *= .56;
                }
            }
            double At(double Height) const
            {
                double Sum = 0.;
                for (const auto& Part : Parts) Sum += Part.Z * FMath::Sin(Height * Part.X + Part.Y);
                return Sum;
            }
            FVector Parts[5];
        };

        /** A knock that flattened the round: a plane that cuts it off, tilted towards one of the walls. */
        struct FDent { double Height, Half, Depth, Tilt, Lean; };
        struct FBlister { double Height, Half, Depth, From; bool bFirst; };

        struct FArris
        {
            FVector2D At;               // the sharp edge
            FVector2D First, Second;    // the faces before and behind it on the way round
            FWave MoveFirst, MoveSecond, Round, Build;
            TArray<FDent> Dents;
            TArray<FBlister> Blisters;
        };

        struct FColumn
        {
            int32 Arris;
            int32 Slot;
            double Distance;    // from the sharp edge along a face, or an angle on the round
            enum class EPlace : uint8 { First, Round, Second } Place;
        };

        struct FPoint { FVector Position; FVector Face; double Edge = 0., Damage = 0.; };

        class FShape
        {
        public:
            FShape(EShape InShape, EFinish Finish, int32 Level, int32 Variant)
                : Kind(InShape), Strength((Finish == EFinish::Paint ? PaintStrength : PaperStrength)[Level]),
                  Dice(7919 * (Variant + 1) + 101 * int32(InShape) + 13 * int32(Finish))
            {
                const FVector2D X(1., 0.), Y(0., 1.);
                if (Kind == EShape::Corner) AddArris({0., 0.}, X, Y);
                else
                {
                    AddArris({0., HalfWall}, Y, X);
                    AddArris({0., -HalfWall}, X, -Y);
                }
                AddColumns();
                AddRows();
            }

            void Write(FMeshDescription& Mesh) const
            {
                FStaticMeshAttributes Attributes(Mesh);
                Attributes.Register();
                Attributes.GetVertexInstanceUVs().SetNumChannels(2);
                TArray<FPolygonGroupID> Groups;
                for (int32 Slot = 0; Slot < (Kind == EShape::Corner ? 1 : EndSlots); ++Slot)
                {
                    Groups.Add(Mesh.CreatePolygonGroup());
                    Attributes.GetPolygonGroupMaterialSlotNames()[Groups.Last()] = *FString::Printf(TEXT("Surface%d"), Slot);
                }
                const int32 Across = Columns.Num();
                TArray<FPoint> Points;
                for (const double Height : Rows)
                    for (const FColumn& Column : Columns) Points.Add(At(Column, Height));
                TArray<FVertexID> Vertices;
                for (const FPoint& Point : Points)
                {
                    Vertices.Add(Mesh.CreateVertex());
                    Attributes.GetVertexPositions()[Vertices.Last()] = FVector3f(Point.Position);
                }
                const auto NormalAt = [&](int32 Row, int32 Index)
                {
                    const FPoint& Here = Points[Row * Across + Index];
                    if (Index == 0 || Index == Across - 1) return Here.Face;     // the wing runs out in the wall's own plane
                    int32 Before = Index - 1, Behind = Index + 1;
                    // The middle of an end has two columns in one place.
                    if ((Points[Row * Across + Behind].Position - Here.Position).IsNearlyZero(1.e-4)) ++Behind;
                    if ((Points[Row * Across + Before].Position - Here.Position).IsNearlyZero(1.e-4)) --Before;
                    const FVector Along = Points[Row * Across + Behind].Position - Points[Row * Across + Before].Position;
                    const FVector Up = Points[FMath::Min(Row + 1, Rows.Num() - 1) * Across + Index].Position -
                        Points[FMath::Max(Row - 1, 0) * Across + Index].Position;
                    const FVector Normal = FVector::CrossProduct(Along, Up).GetSafeNormal();
                    return (Normal | Here.Face) < 0. ? -Normal : Normal;
                };
                const auto Corner = [&](int32 Row, int32 Index)
                {
                    const FPoint& Point = Points[Row * Across + Index];
                    const FVertexInstanceID Id = Mesh.CreateVertexInstance(Vertices[Row * Across + Index]);
                    const FVector Normal = NormalAt(Row, Index);
                    Attributes.GetVertexInstanceNormals()[Id] = FVector3f(Normal);
                    const FVector Axis = FMath::Abs(Normal.Z) > .9 ? FVector::ForwardVector : FVector::UpVector;
                    Attributes.GetVertexInstanceTangents()[Id] = FVector3f(FVector::CrossProduct(Axis, Normal).GetSafeNormal());
                    Attributes.GetVertexInstanceBinormalSigns()[Id] = 1.f;
                    Attributes.GetVertexInstanceUVs().Set(Id, 0, FVector2f(Point.Edge * .01, Rows[Row] * .01));
                    Attributes.GetVertexInstanceUVs().Set(Id, 1, FVector2f(Point.Damage, ArrisSide(Columns[Index].Arris)));
                    return Id;
                };
                for (int32 Row = 0; Row + 1 < Rows.Num(); ++Row)
                    for (int32 Index = 0; Index + 1 < Across; ++Index)
                    {
                        const FVector A = Points[Row * Across + Index].Position, B = Points[Row * Across + Index + 1].Position;
                        if ((A - B).IsNearlyZero(1.e-4)) continue;
                        const FVector C = Points[(Row + 1) * Across + Index + 1].Position;
                        const FVertexInstanceID Ids[] = {Corner(Row, Index), Corner(Row, Index + 1), Corner(Row + 1, Index + 1), Corner(Row + 1, Index)};
                        // Unreal's front is where (C - A) x (B - A) points.
                        const bool bTurned = (FVector::CrossProduct(C - A, B - A) | Points[Row * Across + Index].Face) < 0.;
                        for (const FIntVector T : {FIntVector(0, 1, 2), FIntVector(0, 2, 3)})
                        {
                            const FVertexInstanceID Triangle[] = {Ids[T.X], Ids[bTurned ? T.Z : T.Y], Ids[bTurned ? T.Y : T.Z]};
                            Mesh.CreateTriangle(Groups[Groups.Num() > 1 ? Columns[Index].Slot : 0], Triangle);
                        }
                    }
            }

        private:
            /** Metres from the pivot to the edge along Y. An opening says so by a whole metre more: its reveal wears the walls' paper. */
            double ArrisSide(int32 Index) const
            {
                const double Side = Arrises[Index].At.Y;
                return Side * .01 + (Kind == EShape::Arch || Kind == EShape::Lintel ? FMath::Sign(Side) : 0.);
            }

            double Length() const { return Kind == EShape::Arch ? ArchTopCm + ArchStubCm : Kind == EShape::Lintel ? LintelCm : HeightCm; }

            /** From the upright section at a length of the way to its place. The way of an arch turns at the inner corner, where the section is cut on the mitre. */
            FVector Bend(const FVector2D& Section, double Way) const
            {
                if (Kind == EShape::Lintel) return FVector(Way, Section.Y, -Section.X);
                if (Kind != EShape::Arch) return FVector(Section, Way);
                const double Past = Way - ArchTopCm;
                if (Past <= 0.) return FVector(Section, Way - Section.X * Smooth(-60., 0., Past));
                return FVector(Past + Section.X * (1. - Smooth(0., ArchStubCm, Past)), Section.Y, ArchTopCm - Section.X);
            }

            bool IsSoffit(double Way) const { return Kind == EShape::Lintel || (Kind == EShape::Arch && Way > ArchTopCm); }

            void AddArris(FVector2D At, FVector2D First, FVector2D Second)
            {
                FArris& Arris = Arrises.Add_GetRef({At, First, Second, FWave(Dice, 170.), FWave(Dice, 150.), FWave(Dice, 60.), FWave(Dice, 90.), {}, {}});
                for (int32 I = 0; I < (Kind == EShape::Lintel ? 0 : Strength.Dents); ++I)
                {
                    // Bumpers and the vacuum below, handles and chair backs higher up.
                    const double Pick = Dice.FRand();
                    const double Height = Pick < .5 ? Dice.FRandRange(9.f, 46.f) : Pick < .88 ? Dice.FRandRange(68.f, 112.f) : Dice.FRandRange(120.f, 175.f);
                    const double Size = FMath::Square(Dice.FRand());
                    Arris.Dents.Add({Height, FMath::Lerp(1.2, 5.5, Size), Strength.DentDepth * FMath::Lerp(.4, 1., Dice.FRand()),
                        Dice.FRandRange(-.45f, .45f), Dice.FRandRange(-.5f, .5f)});
                }
                if (Strength.Blister > 0.)
                    for (int32 I = 0; I < 5; ++I)
                        Arris.Blisters.Add({Dice.FRandRange(20.f, 260.f), Dice.FRandRange(6.f, 26.f), Strength.Blister * Dice.FRandRange(.4f, 1.f),
                            Dice.FRandRange(1.6f, 4.8f), Dice.FRand() < .5f});
            }

            void AddColumns()
            {
                const double Near = Strength.Radius * 1.35;
                const auto Face = [&](int32 Arris, FColumn::EPlace Place, int32 Slot, TConstArrayView<double> Distances, bool bOutwards)
                {
                    for (int32 I = 0; I < Distances.Num(); ++I)
                    {
                        const double Distance = Distances[bOutwards ? I : Distances.Num() - 1 - I];
                        if (Distance > Near) Columns.Add({Arris, Slot, Distance, Place});
                    }
                };
                const auto Round = [&](int32 Arris, int32 Slot)
                {
                    constexpr int32 Steps = 8;
                    for (int32 I = 0; I <= Steps; ++I) Columns.Add({Arris, Slot, UE_HALF_PI * I / Steps, FColumn::EPlace::Round});
                };
                constexpr double Wing[] = {.9, 1.4, 2.1, 3., 4.2, 5.8, 7.8, 10.2, 13., 16.4, WingCm};
                constexpr double Half[] = {.9, 1.4, 2.1, 3., 4.4, 6.2, HalfWall};
                using EPlace = FColumn::EPlace;
                if (Kind == EShape::Corner)
                {
                    Face(0, EPlace::First, 0, Wing, false);
                    Round(0, 0);
                    Face(0, EPlace::Second, 0, Wing, true);
                    return;
                }
                Face(0, EPlace::First, 0, Wing, false);
                Round(0, 1);
                Face(0, EPlace::Second, 1, Half, true);
                Face(1, EPlace::First, 1, Half, false);
                Round(1, 1);
                Face(1, EPlace::Second, 2, Wing, true);
                // A strip of faces takes its slot from the column before it; the last strip of a wall's wing meets the round.
                for (int32 I = 0; I + 1 < Columns.Num(); ++I)
                    if (Columns[I].Arris == 1 && Columns[I].Place == EPlace::Round && Columns[I + 1].Place == EPlace::Second) Columns[I].Slot = 2;
            }

            void AddRows()
            {
                for (double Way = 0.; Way < Length() - 3.; Way += 6.) Rows.Add(Way);
                Rows.Add(Length());
                if (Kind == EShape::Arch)
                {
                    Rows.RemoveAll([](double Way) { return FMath::Abs(Way - ArchTopCm) < 3.; });
                    for (const double Off : {-2.4, -.6, 0., .6, 2.4}) Rows.Add(ArchTopCm + Off);
                }
                for (const FArris& Arris : Arrises)
                    for (const FDent& Dent : Arris.Dents)
                        for (const double Step : {-1.1, -.98, -.85, -.65, -.4, -.15, .1, .35, .6, .8, .95, 1.06})
                            Rows.Add(FMath::Clamp(Dent.Height + Step * Dent.Half, 0., Length()));
                Rows.Sort();
                for (int32 I = Rows.Num() - 2; I > 0; --I)
                    if (Rows[I + 1] - Rows[I] < .3 || Rows[I] - Rows[I - 1] < .3) Rows.RemoveAt(I);
            }

            /** How far the skin of a face stands out at a distance from one of its edges. */
            double Out(const FArris& Arris, bool bFirst, double Distance, double Height, double Ends) const
            {
                const double Build = 1. + .35 * Arris.Build.At(Height);
                // Behind the skirting the wall is as flat as the board left it.
                const double Above = Kind == EShape::Lintel ? 1. : .25 + .75 * Smooth(7., 17., Height);
                double Result = Strength.Crown * Build * Above * (1. - Smooth(1., WingCm * .92, Distance));
                Result += Strength.Wave * Ends * (bFirst ? Arris.MoveFirst : Arris.MoveSecond).At(Height) * (1. - Smooth(0., 14., Distance));
                for (const FBlister& Blister : Arris.Blisters)
                    if (Blister.bFirst == bFirst)
                        Result += Blister.Depth * FMath::Exp(-FMath::Square((Height - Blister.Height) / Blister.Half) -
                            FMath::Square((Distance - Blister.From) / 1.3));
                return Result;
            }

            FPoint At(const FColumn& Column, double Height) const
            {
                const FArris& Arris = Arrises[Column.Arris];
                const double Ends = Smooth(0., 7., Height) * Smooth(0., 7., Length() - Height);
                const double Radius = Strength.Radius * (1. + .28 * Ends * Arris.Round.At(Height));
                FVector2D Point, Face;
                double Edge = 0.;
                if (Column.Place == FColumn::EPlace::Round)
                {
                    const double C = FMath::Cos(Column.Distance), S = FMath::Sin(Column.Distance);
                    Face = Arris.First * C + Arris.Second * S;
                    Point = Arris.At + (Arris.First + Arris.Second) * -Radius + Face * Radius;
                    Point += Arris.First * Out(Arris, true, Radius * (1. - S), Height, Ends) + Arris.Second * Out(Arris, false, Radius * (1. - C), Height, Ends);
                    Edge = (Column.Distance / (UE_HALF_PI * .5) - 1.) * Radius;
                }
                else
                {
                    const bool bFirst = Column.Place == FColumn::EPlace::First;
                    Face = bFirst ? Arris.First : Arris.Second;
                    Point = Arris.At - (bFirst ? Arris.Second : Arris.First) * Column.Distance;
                    double Proud = Out(Arris, bFirst, Column.Distance, Height, Ends);
                    const bool bOnEnd = Kind != EShape::Corner && bFirst == (Column.Arris == 1);
                    if (bOnEnd)
                    {
                        // Both edges of the end reach its middle.
                        const FArris& Other = Arrises[1 - Column.Arris];
                        Proud += Out(Other, !bFirst, WallCm - Column.Distance, Height, Ends);
                    }
                    else if (Column.Distance > NotchCm - 2.)
                    {
                        const double Over = FMath::Max(Proud, ProudCm);
                        Proud = FMath::Lerp(Proud, Over, Smooth(NotchCm - 2., NotchCm, Column.Distance));
                    }
                    if (Column.Distance >= WingCm) Proud = ProudCm;
                    Point += Face * Proud;
                    Edge = bFirst ? -Column.Distance : Column.Distance;
                }
                double Damage = 0.;
                for (const FDent& Dent : Arris.Dents)
                {
                    const double Off = (Height - Dent.Height) / Dent.Half;
                    if (FMath::Abs(Off) >= 1.) continue;
                    const double Lens = FMath::Pow(1. - Off * Off, .8) * (1. + Dent.Lean * Off);
                    const double Angle = UE_HALF_PI * .5 + Dent.Tilt;
                    const FVector2D Push = Arris.First * FMath::Cos(Angle) + Arris.Second * FMath::Sin(Angle);
                    // The round's highest point against the push, less what the knock took.
                    const double Top = (Arris.At - (Arris.First + Arris.Second) * Strength.Radius | Push) + Strength.Radius + Strength.Crown;
                    const double Past = (Point | Push) - (Top - Dent.Depth * Lens);
                    if (Past <= -.12) continue;
                    const double Cut = Past > .12 ? Past : FMath::Square(Past + .12) / .48;
                    Point -= Push * Cut;
                    Damage = FMath::Max(Damage, FMath::Clamp(Cut / FMath::Max(.3 * Dent.Depth, .06), 0., 1.));
                }
                if (Kind != EShape::Corner && Column.Arris == 1) Edge = -Edge;    // on both sides: below 0 on the walls, above on the end
                FPoint Result;
                Result.Position = Bend(Point, Height);
                Result.Face = IsSoffit(Height) ? FVector(0., Face.Y, -Face.X) : FVector(Face, 0.);
                Result.Edge = Edge;
                Result.Damage = Damage;
                return Result;
            }

            EShape Kind;
            FStrength Strength;
            FRandomStream Dice;
            TArray<FArris> Arrises;
            TArray<FColumn> Columns;
            TArray<double> Rows;
        };

        bool BakeOne(EShape Shape, EFinish Finish, int32 Level, int32 Variant)
        {
            FMeshDescription Description;
            FShape(Shape, Finish, Level, Variant).Write(Description);
            const FString Name = AssetName(Shape, Finish, Level, Variant);
            if (Variant == 0) UE_LOG(LogTemp, Display, TEXT("Wall edge %s: %d triangles."), *Name, Description.Triangles().Num());
            return FrontRoomsShellMeshAsset::Save(Folder, Name, Shape == EShape::Corner ? 1 : EndSlots, MoveTemp(Description),
                {{1.f, 1.f}, {.4f, .42f}, {.1f, .16f}});
        }
    }

    bool Bake(TConstArrayView<EFinish> Finishes)
    {
        int32 Saved = 0, Asked = 0;
        for (const EShape Shape : {EShape::Corner, EShape::End, EShape::Arch, EShape::Lintel})
            for (const EFinish Finish : Finishes)
                for (int32 Level = 0; Level < Levels; ++Level)
                    for (int32 Variant = 0; Variant < Variants; ++Variant)
                    {
                        ++Asked;
                        Saved += BakeOne(Shape, Finish, Level, Variant);
                    }
        UE_LOG(LogTemp, Display, TEXT("FrontRooms wall edges: %d of %d meshes saved."), Saved, Asked);
        return Saved == Asked;
    }
#endif
}
