#include "FrontRoomsCeilingCells.h"

#include "Engine/StaticMesh.h"
#include "FrontRoomsShellMeshAsset.h"
#include "FrontRoomsVariation.h"
#include "HAL/IConsoleManager.h"

#if WITH_EDITOR
#include "Math/RandomStream.h"
#include "StaticMeshAttributes.h"
#endif

namespace FrontRoomsCeilingCells
{
    namespace
    {
        constexpr TCHAR Folder[] = TEXT("Ceilings");
        FString MeshName(int32 Variant) { return FString::Printf(TEXT("SM_CeilingCell_%c"), TCHAR(TEXT('a') + Variant)); }

        TAutoConsoleVariable<int32> Tiles(TEXT("FrontRooms.CeilingTiles"), 1,
            TEXT("1: ceiling tiles lie in their grid. 0: the flat slab with the grid painted on. Rooms that are already up keep theirs."));
    }

    bool IsEnabled() { return FrontRoomsShellMeshAsset::IsDetailed() && Tiles.GetValueOnGameThread() != 0; }

    UStaticMesh* Load(int32 Variant) { return FrontRoomsShellMeshAsset::Load(Folder, MeshName(Variant)); }

    void LoadArt()
    {
        for (int32 Variant = 0; Variant < Variants; ++Variant) Load(Variant);
    }

    FTransform Place(int32 Seed, FIntPoint Cell, const FVector& Centre, int32& OutVariant)
    {
        using namespace FrontRoomsVariation;
        // One cell in nine has a tile that somebody touched.
        const bool bTouched = Unit(Seed, Cell, EKind::CeilingTile, 0) < .11f;
        OutVariant = bTouched ? Plain + Pick(Seed, Cell, EKind::CeilingTile, 1, Variants - Plain) : Pick(Seed, Cell, EKind::CeilingTile, 2, Plain);
        return FTransform(FRotator(0., 90. * Pick(Seed, Cell, EKind::CeilingTile, 3, 4), 0.), Centre);
    }

#if WITH_EDITOR
    namespace
    {
        constexpr double Tile = 60., Half = Tile * .5, Open = Half - 1.19;     // the bar that the surface paints is 23.8 mm wide
        constexpr int32 Across = 5, Steps = 4;

        class FSheet
        {
        public:
            FSheet() : Attributes(Mesh)
            {
                Attributes.Register();
                Attributes.GetVertexInstanceUVs().SetNumChannels(2);
                for (int32 Slot = 0; Slot < Slots; ++Slot)
                {
                    Groups[Slot] = Mesh.CreatePolygonGroup();
                    Attributes.GetPolygonGroupMaterialSlotNames()[Groups[Slot]] = *FString::Printf(TEXT("Surface%d"), Slot);
                }
            }

            /** Corners go round the face, which looks along the normals. */
            void Quad(const FVector (&Corners)[4], const FVector (&Normals)[4], int32 Slot = 0)
            {
                FVertexInstanceID Ids[4];
                for (int32 I = 0; I < 4; ++I) Ids[I] = Add(Corners[I], Normals[I]);
                const FVector Front = FVector::CrossProduct(Corners[2] - Corners[0], Corners[1] - Corners[0]);
                const bool bTurned = (Front | (Normals[0] + Normals[2])) < 0.;
                for (const FIntVector T : {FIntVector(0, 1, 2), FIntVector(0, 2, 3)})
                {
                    if (FVector::CrossProduct(Corners[T.Y] - Corners[T.X], Corners[T.Z] - Corners[T.X]).SizeSquared() < 1.e-10) continue;
                    const FVertexInstanceID Triangle[] = {Ids[T.X], Ids[bTurned ? T.Z : T.Y], Ids[bTurned ? T.Y : T.Z]};
                    Mesh.CreateTriangle(Groups[Slot], Triangle);
                }
            }
            void Flat(const FVector& A, const FVector& B, const FVector& C, const FVector& D, const FVector& Normal, int32 Slot = 0)
            {
                Quad({A, B, C, D}, {Normal, Normal, Normal, Normal}, Slot);
            }

            FMeshDescription Mesh;
            float Tone = 1.f;       // of what is added next: 1 a clean tile, 0 the most yellowed

        private:
            FVertexInstanceID Add(const FVector& Position, const FVector& Normal)
            {
                const FVertexID Vertex = Mesh.CreateVertex();
                Attributes.GetVertexPositions()[Vertex] = FVector3f(Position);
                const FVertexInstanceID Id = Mesh.CreateVertexInstance(Vertex);
                Attributes.GetVertexInstanceNormals()[Id] = FVector3f(Normal);
                const FVector Axis = FMath::Abs(Normal.Z) > .9 ? FVector::RightVector : FVector::UpVector;
                Attributes.GetVertexInstanceTangents()[Id] = FVector3f(FVector::CrossProduct(Axis, Normal).GetSafeNormal());
                Attributes.GetVertexInstanceBinormalSigns()[Id] = 1.f;
                Attributes.GetVertexInstanceUVs().Set(Id, 0, FVector2f(Position.X * .01f, Position.Y * .01f));
                Attributes.GetVertexInstanceUVs().Set(Id, 1, FVector2f(Tone, 0.f));
                return Id;
            }

            FStaticMeshAttributes Attributes;
            FPolygonGroupID Groups[Slots];
        };

        bool BakeCell(int32 Variant)
        {
            FRandomStream Dice(2711 + 53 * Variant);
            FSheet Sheet;
            const int32 Touched = Variant < Plain ? INDEX_NONE : Dice.RandRange(0, Across * Across - 1);
            for (int32 Index = 0; Index < Across * Across; ++Index)
            {
                const FVector Middle((Index % Across - 2) * Tile, (Index / Across - 2) * Tile, 0.);
                // Tiles lie half a centimetre above the bars' face, lean by a third of a degree and hang through by up to four millimetres.
                // None comes down to that face: the light that a pendant throws on the ceiling is a sheet of its own right under it.
                double Rise = Dice.FRandRange(.50f, .85f), Sag = Dice.FRandRange(.04f, .42f);
                FVector2D Lean(Dice.FRandRange(-.006f, .006f), Dice.FRandRange(-.006f, .006f));
                // They came from several cartons, and smoke and damp did the rest. One in nine was damp once and never went back.
                Sheet.Tone = Dice.FRandRange(.55f, 1.f);
                if (Dice.FRand() < .11f)
                {
                    Rise = Dice.FRandRange(.90f, 1.10f);
                    Sag = Dice.FRandRange(.62f, .85f);
                    Sheet.Tone = Dice.FRandRange(.05f, .45f);
                }
                else if (Dice.FRand() < .08f) Sheet.Tone = 1.35f;       // a new one
                Rise = FMath::Max(Rise, FMath::Max(Sag, (FMath::Abs(Lean.X) + FMath::Abs(Lean.Y)) * Open) + .12);
                const bool bPushed = Index == Touched && Variant % 2 == 0, bChipped = Index == Touched && !bPushed;
                if (bPushed)
                {
                    // One side rests on the bar, the other on a wire above it.
                    const double Up = Dice.FRandRange(.024f, .042f);
                    Lean = Dice.FRand() < .5f ? FVector2D(Up, .004) : FVector2D(-.003, Up);
                    Rise = .3 + (Up + .004) * Open;
                    Sag = .05;
                }
                const auto Height = [&](double X, double Y)
                {
                    const double Gx = X / Open, Gy = Y / Open;
                    return Rise + Lean.X * X + Lean.Y * Y - Sag * (1. - Gx * Gx) * (1. - Gy * Gy);
                };
                const auto At = [&](double X, double Y) { return Middle + FVector(X, Y, Height(X, Y)); };
                const auto Normal = [&](double X, double Y)
                {
                    const double E = .5;
                    return FVector((Height(X + E, Y) - Height(X - E, Y)) / (2. * E), (Height(X, Y + E) - Height(X, Y - E)) / (2. * E), -1.).GetSafeNormal();
                };
                for (int32 I = 0; I < Steps; ++I)
                    for (int32 J = 0; J < Steps; ++J)
                    {
                        const double X0 = -Open + 2. * Open * I / Steps, X1 = -Open + 2. * Open * (I + 1) / Steps;
                        const double Y0 = -Open + 2. * Open * J / Steps, Y1 = -Open + 2. * Open * (J + 1) / Steps;
                        Sheet.Quad({At(X0, Y0), At(X1, Y0), At(X1, Y1), At(X0, Y1)}, {Normal(X0, Y0), Normal(X1, Y0), Normal(X1, Y1), Normal(X0, Y1)});
                    }
                for (const FVector& Out : {FVector::ForwardVector, FVector::RightVector, FVector::BackwardVector, FVector::LeftVector})
                {
                    // The side of the bar up to the tile, and this tile's half of the bar's face.
                    Sheet.Tone = 1.f;
                    const FVector Side(-Out.Y, Out.X, 0.), A = Out * Open - Side * Open, B = Out * Open + Side * Open;
                    const FVector TopA = At(A.X, A.Y), TopB = At(B.X, B.Y);
                    constexpr double Closed = 1.45;     // cm: beyond that one looks past the bar into the dark
                    if (FMath::Max(TopA.Z, TopB.Z) < Closed) Sheet.Flat(Middle + A, Middle + B, TopB, TopA, -Out);
                    else
                    {
                        const FVector Rim(0., 0., .12);
                        Sheet.Flat(Middle + A, Middle + B, Middle + B + Rim, Middle + A + Rim, -Out);
                        Sheet.Flat(Middle + A + Rim, Middle + B + Rim, TopB, TopA, -Out, 1);
                    }
                    Sheet.Flat(Middle + A, Middle + B, Middle + (Out + Side) * Half, Middle + (Out - Side) * Half, FVector::DownVector);
                }
                if (bChipped)
                {
                    // A corner broke off when the tile was last taken out. The dark shows through, just below the tile.
                    const FVector2D Way(Dice.FRand() < .5f ? 1. : -1., Dice.FRand() < .5f ? 1. : -1.);
                    const double Long = Dice.FRandRange(5.f, 11.f), Short = Dice.FRandRange(3.f, 6.f);
                    constexpr int32 Teeth = 7;
                    FVector2D Edge[Teeth + 1];
                    for (int32 I = 0; I <= Teeth; ++I)
                    {
                        const double S = double(I) / Teeth, Bite = I == 0 || I == Teeth ? 0. : Dice.FRandRange(-.55f, .75f) - .8 * S * (1. - S);
                        Edge[I] = FVector2D(Open, Open) - FVector2D(Long * (1. - S), Short * S) + FVector2D(Bite, Bite);
                    }
                    const auto Dark = [&](FVector2D P) { return At(P.X * Way.X, P.Y * Way.Y) - FVector(0., 0., .03); };
                    for (int32 I = 0; I < Teeth; ++I)
                    {
                        const FVector Corner = Dark({Open, Open}), A = Dark(Edge[I]), B = Dark(Edge[I + 1]);
                        Sheet.Flat(Corner, A, B, B, FVector::DownVector, 1);
                    }
                }
            }
            return FrontRoomsShellMeshAsset::Save(Folder, MeshName(Variant), Slots, MoveTemp(Sheet.Mesh), {{1.f, 1.f}, {.3f, .32f}, {.07f, .14f}});
        }
    }

    bool Bake()
    {
        bool bGood = true;
        for (int32 Variant = 0; Variant < Variants; ++Variant) bGood &= BakeCell(Variant);
        UE_LOG(LogTemp, Display, TEXT("FrontRooms ceiling cells: %s."), bGood ? TEXT("saved") : TEXT("not saved"));
        return bGood;
    }
#endif
}
