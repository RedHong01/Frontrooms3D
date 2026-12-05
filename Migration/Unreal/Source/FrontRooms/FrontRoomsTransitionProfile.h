#pragma once

#include "CoreMinimal.h"

namespace FrontRoomsTransitionProfile
{
    struct FPoint
    {
        FVector2D Position;
        FVector2D Normal;
    };

    using FStrip = TArray<FPoint, TInlineAllocator<9>>;

    struct FProfile
    {
        TArray<FStrip> Strips;
        TArray<FVector2D> Outline;
        TArray<FIntVector> CapTriangles;

        void Line(FVector2D A, FVector2D B, FVector2D Normal)
        {
            auto& Strip = Strips.AddDefaulted_GetRef();
            Strip.Add({A, Normal});
            Strip.Add({B, Normal});
        }

        void Arc(FVector2D Centre, double Radius, FVector2D From, FVector2D To, int32 Segments)
        {
            const double Start = FMath::Atan2(From.Y, From.X);
            const double Delta = FMath::FindDeltaAngleRadians(Start, FMath::Atan2(To.Y, To.X));
            auto& Strip = Strips.AddDefaulted_GetRef();
            for (int32 I = 0; I <= Segments; ++I)
            {
                const double Angle = Start + Delta * I / Segments;
                const FVector2D N(FMath::Cos(Angle), FMath::Sin(Angle));
                Strip.Add({Centre + N * Radius, N});
            }
        }

        void BuildCap(TConstArrayView<FVector2D> Hidden = {})
        {
            for (const FStrip& Strip : Strips)
            for (const FPoint& Point : Strip)
                if (Outline.IsEmpty() || (Outline.Last() - Point.Position).SizeSquared() > 1.e-12)
                    Outline.Add(Point.Position);
            Outline.Append(Hidden.GetData(), Hidden.Num());
            if (Outline.Num() < 3) return;
            if ((Outline[0] - Outline.Last()).SizeSquared() < 1.e-12) Outline.Pop();

            TArray<int32, TInlineAllocator<24>> Polygon;
            double Area = 0.;
            for (int32 I = 0; I < Outline.Num(); ++I)
            {
                Polygon.Add(I);
                Area += FVector2D::CrossProduct(Outline[I], Outline[(I + 1) % Outline.Num()]);
            }
            const double Sign = Area > 0. ? 1. : -1.;
            const auto Cross = [Sign](FVector2D A, FVector2D B, FVector2D C)
            {
                return Sign * FVector2D::CrossProduct(B - A, C - A);
            };
            while (Polygon.Num() > 3)
            {
                bool bClipped = false;
                for (int32 I = 0; I < Polygon.Num(); ++I)
                {
                    const int32 A = Polygon[(I + Polygon.Num() - 1) % Polygon.Num()];
                    const int32 B = Polygon[I];
                    const int32 C = Polygon[(I + 1) % Polygon.Num()];
                    if (Cross(Outline[A], Outline[B], Outline[C]) <= 1.e-14) continue;
                    const bool bContainsPoint = Polygon.ContainsByPredicate([&](int32 P)
                    {
                        return P != A && P != B && P != C
                            && Cross(Outline[A], Outline[B], Outline[P]) > 1.e-12
                            && Cross(Outline[B], Outline[C], Outline[P]) > 1.e-12
                            && Cross(Outline[C], Outline[A], Outline[P]) > 1.e-12;
                    });
                    if (bContainsPoint) continue;
                    CapTriangles.Emplace(A, B, C);
                    Polygon.RemoveAt(I);
                    bClipped = true;
                    break;
                }
                if (!bClipped) break;
            }
            if (Polygon.Num() == 3) CapTriangles.Emplace(Polygon[0], Polygon[1], Polygon[2]);
        }
    };

    inline FProfile Rounded(TConstArrayView<FVector2D> Poly, TConstArrayView<double> Radii, bool bClosed, int32 ArcSegments)
    {
        const int32 Size = Poly.Num();
        const auto Direction = [&](int32 Index)
        {
            return (Poly[(Index + 1) % Size] - Poly[Index]).GetSafeNormal(1.e-16);
        };
        const auto Left = [](FVector2D D) { return FVector2D(-D.Y, D.X); };
        struct FFillet { FVector2D In, Out; double Radius = 0.; };
        TArray<FFillet, TInlineAllocator<14>> Fillets;
        Fillets.SetNum(Size);
        for (int32 I = 0; I < Size; ++I)
        {
            auto& F = Fillets[I];
            F.In = F.Out = Poly[I];
            if (Radii[I] <= 0. || (!bClosed && (I == 0 || I == Size - 1))) continue;
            const int32 Prev = (I + Size - 1) % Size;
            const int32 Next = (I + 1) % Size;
            const FVector2D Before = Direction(Prev);
            const FVector2D After = Direction(I);
            const double Angle = FMath::Acos(FMath::Clamp(Before | After, -1., 1.));
            if (Angle < .001) continue;
            const double T = FMath::Min3(Radii[I] * FMath::Tan(Angle * .5),
                (Poly[I] - Poly[Prev]).Size() * .5, (Poly[Next] - Poly[I]).Size() * .5);
            F.In -= Before * T;
            F.Out += After * T;
            F.Radius = (F.Out - F.In).Size() / FMath::Max(1.e-6, 2. * FMath::Sin(Angle * .5));
        }

        FProfile Profile;
        const int32 Segments = bClosed ? Size : Size - 1;
        for (int32 I = 0; I < Segments; ++I)
        {
            const int32 Next = (I + 1) % Size;
            const auto& F = Fillets[Next];
            const FVector2D Before = Direction(I);
            const FVector2D N0 = Left(Before);
            if ((F.In - Fillets[I].Out).SizeSquared() > 1.e-12)
                Profile.Line(Fillets[I].Out, F.In, N0);
            if (F.Radius <= 0.) continue;
            const FVector2D After = Direction(Next);
            const FVector2D N1 = Left(After);
            const double Side = FVector2D::CrossProduct(Before, After) > 0. ? 1. : -1.;
            const FVector2D Centre = F.In + N0 * (Side * F.Radius);
            const FVector2D R0 = F.In - Centre;
            const FVector2D R1 = F.Out - Centre;
            const double A0 = FMath::Atan2(R0.Y, R0.X);
            const double DA = FMath::FindDeltaAngleRadians(A0, FMath::Atan2(R1.Y, R1.X));
            const double NA0 = FMath::Atan2(N0.Y, N0.X);
            const double DNA = FMath::FindDeltaAngleRadians(NA0, FMath::Atan2(N1.Y, N1.X));
            auto& Arc = Profile.Strips.AddDefaulted_GetRef();
            for (int32 J = 0; J <= ArcSegments; ++J)
            {
                const double Fraction = double(J) / ArcSegments;
                const double A = A0 + DA * Fraction;
                const double N = NA0 + DNA * Fraction;
                Arc.Add({Centre + FVector2D(FMath::Cos(A), FMath::Sin(A)) * R0.Size(),
                    FVector2D(FMath::Cos(N), FMath::Sin(N))});
            }
        }
        return Profile;
    }
}
