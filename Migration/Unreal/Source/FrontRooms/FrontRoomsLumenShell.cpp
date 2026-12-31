#include "FrontRoomsLumenShell.h"

#include "Algo/BinarySearch.h"
#include "Algo/Sort.h"
#include "Async/ParallelFor.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "DynamicSubmesh3.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "MeshCardBuild.h"
#include "MeshCardRepresentation.h"
#include "PrimitiveSceneProxy.h"
#include "RHIShaderPlatform.h"
#include "StaticMeshAttributes.h"
#include "StaticMeshResources.h"

DEFINE_LOG_CATEGORY_STATIC(LogFrontRoomsLumenShell, Log, All);

using UE::Geometry::FDynamicMesh3;

namespace
{
    // Lumen gives a card at most 512 texels a side, so a wall of this length still gets one every five centimetres.
    constexpr double LargestPiece = 2600.;
    // Lumen finds the cards of a piece in a 32-bit mask.
    constexpr int32 MostCards = 32;
    // A ray that hits a surface takes the light of a card texel up to 40 cm in front of it or behind it.
    constexpr float Reach = 35.f;
    constexpr float CardFront = 10.f, CardBack = 5.f;
    constexpr float SmallestCell = 20.f;
    // Splitting a card has to save this much: square centimetres of unseen surface, with empty card counted at a tenth.
    constexpr double SplitGain = 3000., EmptyCard = .1;
    constexpr int32 Shares = 8;

    struct FFace
    {
        FVector3f Corners[3];
        FVector3f Normal = FVector3f::ZeroVector;
        float Area = 0.f;
        bool bTwoSided = false;
    };

    // Winding decides which side is drawn, so it also decides which cards see the face.
    FFace MakeFace(const FVector& A, const FVector& B, const FVector& C, bool bTwoSided)
    {
        FFace Face{{FVector3f(A), FVector3f(B), FVector3f(C)}};
        const FVector Cross = FVector::CrossProduct(C - A, B - A);
        const double Length = Cross.Size();
        if (Length > UE_DOUBLE_SMALL_NUMBER) Face.Normal = FVector3f(Cross / Length);
        Face.Area = float(Length * .5);
        Face.bTwoSided = bTwoSided;
        return Face;
    }

    /** What a direction sees of one face. Depth grows towards the viewer. */
    struct FView
    {
        FBox2f Rect = FBox2f(ForceInit);
        float Back = 0.f, Front = 0.f, Area = 0.f;
        // For equal shares of the face, the depth at which something else starts to stand in front of it.
        float Blocked[Shares];
    };

    void Look(TConstArrayView<FFace> Faces, int32 Direction, const FBox3f& Bounds, TArray<FView>& Views)
    {
        const int32 W = Direction / 2, U = (W + 1) % 3, V = (W + 2) % 3;
        const float Sign = Direction & 1 ? 1.f : -1.f;
        const FVector3f Size = Bounds.GetSize();
        const float Cell = FMath::Max(SmallestCell, FMath::Max(Size[U], Size[V]) / 160.f);
        const int32 Columns = FMath::Max(1, FMath::CeilToInt32(Size[U] / Cell)), Rows = FMath::Max(1, FMath::CeilToInt32(Size[V] / Cell));

        struct FSample
        {
            float Depth;
            int32 View;
        };
        struct FPlaced
        {
            int32 Cell;
            FSample Sample;
        };
        TArray<FPlaced> Placed;
        for (const FFace& Face : Faces)
        {
            const float Facing = Face.bTwoSided ? FMath::Abs(Face.Normal[W]) : Sign * Face.Normal[W];
            if (Facing < .05f) continue;
            const FVector3f Axis = Face.Normal.GetAbs();
            const bool bMain = Axis[W] >= Axis[U] - UE_KINDA_SMALL_NUMBER && Axis[W] >= Axis[V] - UE_KINDA_SMALL_NUMBER;
            int32 View = INDEX_NONE;
            if (bMain)
            {
                View = Views.Num();
                FView& Added = Views.AddDefaulted_GetRef();
                Added.Area = Face.Area * Facing;
                Added.Back = UE_MAX_FLT;
                Added.Front = -UE_MAX_FLT;
                for (const FVector3f& Corner : Face.Corners)
                {
                    Added.Rect += FVector2f(Corner[U], Corner[V]);
                    Added.Back = FMath::Min(Added.Back, Sign * Corner[W]);
                    Added.Front = FMath::Max(Added.Front, Sign * Corner[W]);
                }
            }
            FVector2f P[3];
            for (int32 I = 0; I < 3; ++I)
                P[I] = FVector2f((Face.Corners[I][U] - Bounds.Min[U]) / Cell, (Face.Corners[I][V] - Bounds.Min[V]) / Cell);
            const auto DepthAt = [&](float X, float Y)
            {
                const float Across = (X - P[0].X) * Face.Normal[U] + (Y - P[0].Y) * Face.Normal[V];
                return Sign * (Face.Corners[0][W] - Across * Cell / Face.Normal[W]);
            };
            const int32 Before = Placed.Num();
            const float Low = FMath::Min3(P[0].Y, P[1].Y, P[2].Y), High = FMath::Max3(P[0].Y, P[1].Y, P[2].Y);
            const int32 LastRow = FMath::Min(Rows - 1, FMath::FloorToInt32(High - .5f));
            for (int32 Row = FMath::Max(0, FMath::CeilToInt32(Low - .5f)); Row <= LastRow; ++Row)
            {
                const float Y = Row + .5f;
                float From = UE_MAX_FLT, To = -UE_MAX_FLT;
                for (int32 I = 0; I < 3; ++I)
                {
                    const FVector2f A = P[I], B = P[(I + 1) % 3];
                    if ((A.Y > Y && B.Y > Y) || (A.Y < Y && B.Y < Y)) continue;
                    const float X = A.Y == B.Y ? A.X : A.X + (B.X - A.X) * (Y - A.Y) / (B.Y - A.Y);
                    From = FMath::Min3(From, X, A.Y == B.Y ? B.X : X);
                    To = FMath::Max3(To, X, A.Y == B.Y ? B.X : X);
                }
                const int32 LastColumn = FMath::Min(Columns - 1, FMath::FloorToInt32(To - .5f));
                for (int32 Column = FMath::Max(0, FMath::CeilToInt32(From - .5f)); Column <= LastColumn; ++Column)
                    Placed.Add({Row * Columns + Column, {DepthAt(Column + .5f, Y), View}});
            }
            // Narrow faces fall between the cells but still want a card.
            if (bMain && Placed.Num() == Before)
            {
                const FVector2f Middle = (P[0] + P[1] + P[2]) / 3.f;
                const int32 Column = FMath::Clamp(FMath::FloorToInt32(Middle.X), 0, Columns - 1);
                const int32 Row = FMath::Clamp(FMath::FloorToInt32(Middle.Y), 0, Rows - 1);
                Placed.Add({Row * Columns + Column, {(Views[View].Back + Views[View].Front) * .5f, View}});
            }
        }

        TArray<int32> Starts;
        Starts.SetNumZeroed(Rows * Columns + 1);
        for (const FPlaced& Item : Placed) ++Starts[Item.Cell + 1];
        for (int32 I = 1; I < Starts.Num(); ++I) Starts[I] += Starts[I - 1];
        TArray<FSample> Samples;
        Samples.SetNumUninitialized(Placed.Num());
        TArray<int32> Next(Starts);
        for (const FPlaced& Item : Placed) Samples[Next[Item.Cell]++] = Item.Sample;

        TArray<TArray<float, TInlineAllocator<4>>> Blocks;
        Blocks.SetNum(Views.Num());
        for (int32 Cell0 = 0; Cell0 + 1 < Starts.Num(); ++Cell0)
        {
            const auto Column = MakeArrayView(Samples.GetData() + Starts[Cell0], Starts[Cell0 + 1] - Starts[Cell0]);
            Algo::Sort(Column, [](const FSample& A, const FSample& B) { return A.Depth > B.Depth || (A.Depth == B.Depth && A.View < B.View); });
            for (int32 I = 0; I < Column.Num(); ++I)
            {
                if (Column[I].View == INDEX_NONE) continue;
                int32 InFront = I - 1;
                while (InFront >= 0 && Column[InFront].Depth <= Column[I].Depth + Reach) --InFront;
                Blocks[Column[I].View].Add(InFront >= 0 ? Column[InFront].Depth : UE_MAX_FLT);
            }
        }
        for (int32 I = 0; I < Views.Num(); ++I)
        {
            auto& Block = Blocks[I];
            Block.Sort();
            for (int32 Share = 0; Share < Shares; ++Share)
                Views[I].Blocked[Share] = Block.Num() ? Block[Block.Num() * (2 * Share + 1) / (2 * Shares)] : UE_MAX_FLT;
        }
    }

    /** Faces that share a card. */
    struct FGroup
    {
        int32 Direction = 0;
        TArray<int32> Views;
        FBox2f Rect = FBox2f(ForceInit);
        float Back = UE_MAX_FLT, Front = -UE_MAX_FLT;
        double Area = 0., Unseen = 0., Cost = 0.;
        // The better way to cover the same faces with two cards, once it has been looked for.
        TArray<int32> Halves[2];
        double Gain = -1.;
    };

    void Measure(FGroup& Group, TConstArrayView<FView> All)
    {
        Group.Rect = FBox2f(ForceInit);
        Group.Back = UE_MAX_FLT;
        Group.Front = -UE_MAX_FLT;
        Group.Area = Group.Unseen = 0.;
        for (const int32 Index : Group.Views)
        {
            const FView& View = All[Index];
            Group.Rect += View.Rect;
            Group.Back = FMath::Min(Group.Back, View.Back);
            Group.Front = FMath::Max(Group.Front, View.Front);
            Group.Area += View.Area;
        }
        for (const int32 Index : Group.Views)
        {
            int32 Hidden = 0;
            while (Hidden < Shares && All[Index].Blocked[Hidden] <= Group.Front + CardFront) ++Hidden;
            Group.Unseen += All[Index].Area * Hidden / Shares;
        }
        Group.Cost = Group.Unseen + EmptyCard * FMath::Max(0., double(Group.Rect.GetArea()) - Group.Area);
    }

    void FindSplit(FGroup& Group, TConstArrayView<FView> All)
    {
        Group.Gain = 0.;
        if (Group.Views.Num() < 2 || Group.Cost < SplitGain) return;
        TArray<int32> Order(Group.Views);
        FGroup Parts[2];
        for (int32 Axis = 0; Axis < 3; ++Axis)
        {
            const auto Key = [&](int32 Index)
            {
                const FView& View = All[Index];
                return Axis == 2 ? (View.Back + View.Front) * .5f : (View.Rect.Min[Axis] + View.Rect.Max[Axis]) * .5f;
            };
            Algo::Sort(Order, [&](int32 A, int32 B) { const float X = Key(A), Y = Key(B); return X < Y || (X == Y && A < B); });
            // The widest gaps, and the middle for what has none.
            TArray<TPair<float, int32>, TInlineAllocator<8>> Cuts;
            for (int32 I = 1; I < Order.Num(); ++I)
            {
                const float Gap = Key(Order[I]) - Key(Order[I - 1]);
                if (Gap < .5f || (Cuts.Num() == 6 && Gap <= Cuts.Last().Key)) continue;
                if (Cuts.Num() == 6) Cuts.Pop();
                const int32 At = Algo::LowerBound(Cuts, Gap, [](const TPair<float, int32>& Cut, float Value) { return Cut.Key >= Value; });
                Cuts.Insert({Gap, I}, At);
            }
            if (Cuts.Num() == 6) Cuts.Add({0.f, Order.Num() / 2});
            for (const auto& Cut : Cuts)
            {
                Parts[0].Views = TArray<int32>(MakeArrayView(Order.GetData(), Cut.Value));
                Parts[1].Views = TArray<int32>(MakeArrayView(Order.GetData() + Cut.Value, Order.Num() - Cut.Value));
                Measure(Parts[0], All);
                Measure(Parts[1], All);
                const double Gain = Group.Cost - Parts[0].Cost - Parts[1].Cost;
                if (Gain <= Group.Gain) continue;
                Group.Gain = Gain;
                Swap(Group.Halves[0], Parts[0].Views);
                Swap(Group.Halves[1], Parts[1].Views);
            }
        }
    }

    struct FCards
    {
        FMeshCardsBuildData Data;
        double Area = 0., Unseen = 0.;
        bool bFull = false;
    };

    FCards MakeCards(TConstArrayView<FFace> Faces)
    {
        FCards Out;
        FBox3f Bounds(ForceInit);
        for (const FFace& Face : Faces)
            for (const FVector3f& Corner : Face.Corners) Bounds += Corner;
        if (!Bounds.IsValid) return Out;
        Out.Data.Bounds = FBox(Bounds);

        TArray<FView> Views[6];
        TArray<FGroup> Groups;
        for (int32 Direction = 0; Direction < 6; ++Direction)
        {
            Look(Faces, Direction, Bounds, Views[Direction]);
            if (Views[Direction].IsEmpty()) continue;
            FGroup& Group = Groups.AddDefaulted_GetRef();
            Group.Direction = Direction;
            for (int32 I = 0; I < Views[Direction].Num(); ++I) Group.Views.Add(I);
            Measure(Group, Views[Direction]);
        }
        // Always split the card that gains most, so that the 32 go where they are needed.
        while (true)
        {
            int32 Best = INDEX_NONE;
            for (int32 I = 0; I < Groups.Num(); ++I)
            {
                if (Groups[I].Gain < 0.) FindSplit(Groups[I], Views[Groups[I].Direction]);
                if (Best == INDEX_NONE || Groups[I].Gain > Groups[Best].Gain) Best = I;
            }
            if (Best == INDEX_NONE || Groups[Best].Gain < SplitGain) break;
            if (Groups.Num() == MostCards)
            {
                Out.bFull = true;
                break;
            }
            FGroup Halves[2];
            for (int32 I = 0; I < 2; ++I)
            {
                Halves[I].Direction = Groups[Best].Direction;
                Halves[I].Views = MoveTemp(Groups[Best].Halves[I]);
                Measure(Halves[I], Views[Halves[I].Direction]);
            }
            Groups[Best] = MoveTemp(Halves[0]);
            Groups.Add(MoveTemp(Halves[1]));
        }

        for (const FGroup& Group : Groups)
        {
            Out.Area += Group.Area;
            Out.Unseen += Group.Unseen;
            const int32 W = Group.Direction / 2, U = (W + 1) % 3, V = (W + 2) % 3;
            const float Sign = Group.Direction & 1 ? 1.f : -1.f;
            const float Back = Group.Back - CardBack, Front = Group.Front + CardFront;
            FVector3f Centre, Half;
            Centre[U] = Group.Rect.GetCenter().X;
            Centre[V] = Group.Rect.GetCenter().Y;
            Centre[W] = Sign * (Back + Front) * .5f;
            Half[U] = Group.Rect.GetExtent().X;
            Half[V] = Group.Rect.GetExtent().Y;
            Half[W] = (Front - Back) * .5f;
            FLumenCardBuildData& Card = Out.Data.CardBuildData.AddDefaulted_GetRef();
            Card.AxisAlignedDirectionIndex = uint8(Group.Direction);
            // The same axes as the engine's own box cards.
            Card.OBB.AxisZ = MeshCardRepresentation::GetAxisAlignedDirection(Group.Direction);
            Card.OBB.AxisZ.FindBestAxisVectors(Card.OBB.AxisX, Card.OBB.AxisY);
            Card.OBB.AxisX = FVector3f::CrossProduct(Card.OBB.AxisZ, Card.OBB.AxisY);
            Card.OBB.AxisX.Normalize();
            Card.OBB.Origin = Centre;
            Card.OBB.Extent = FVector3f(FMath::Abs(Card.OBB.AxisX.Dot(Half)), FMath::Abs(Card.OBB.AxisY.Dot(Half)),
                FMath::Abs(Card.OBB.AxisZ.Dot(Half)));
        }
        return Out;
    }

    struct FShell
    {
        const FDynamicMesh3& Mesh;
        TArray<FFace> Faces;
        // The triangles Lumen can keep on cards, the others, and wire mesh.
        TArray<int32> Solid, Rest, Wire;

        FShell(const FDynamicMesh3& InMesh, TConstArrayView<UMaterialInterface*> Materials) : Mesh(InMesh)
        {
            struct FSlot
            {
                bool bCards = true, bTwoSided = false, bWire = false;
            };
            TArray<FSlot> Slots;
            for (const UMaterialInterface* Material : Materials)
            {
                FSlot& Slot = Slots.AddDefaulted_GetRef();
                if (!Material) continue;
                const EBlendMode Blend = Material->GetBlendMode();
                Slot.bCards = (Blend == BLEND_Opaque || Blend == BLEND_Masked) && !Material->IsUsingWorldPositionOffset_Concurrent(GMaxRHIShaderPlatform);
                Slot.bTwoSided = Material->IsTwoSided();
                Slot.bWire = FrontRoomsLumenShell::IsWire(Material);
            }
            Faces.SetNum(Mesh.MaxTriangleID());
            const auto* Ids = Mesh.HasAttributes() ? Mesh.Attributes()->GetMaterialID() : nullptr;
            for (const int32 Triangle : Mesh.TriangleIndicesItr())
            {
                const int32 Id = Ids ? Ids->GetValue(Triangle) : 0;
                const FSlot Slot = Slots.IsValidIndex(Id) ? Slots[Id] : FSlot{};
                if (Slot.bWire || !Slot.bCards)
                {
                    (Slot.bWire ? Wire : Rest).Add(Triangle);
                    continue;
                }
                FVector A, B, C;
                Mesh.GetTriVertices(Triangle, A, B, C);
                Faces[Triangle] = MakeFace(A, B, C, Slot.bTwoSided);
                Solid.Add(Triangle);
            }
        }

        FBox3f BoundsOf(TConstArrayView<int32> Triangles) const
        {
            FBox3f Bounds(ForceInit);
            for (const int32 Triangle : Triangles)
                for (const FVector3f& Corner : Faces[Triangle].Corners) Bounds += Corner;
            return Bounds;
        }

        /** Parts the triangles across the longest side, near the middle and where the fewest of them cross. */
        bool Halve(TConstArrayView<int32> Triangles, TArray<int32> (&Halves)[2]) const
        {
            const FBox3f Bounds = BoundsOf(Triangles);
            const FVector3f Size = Bounds.GetSize();
            const int32 Axis = Size.X >= Size.Y ? (Size.X >= Size.Z ? 0 : 2) : (Size.Y >= Size.Z ? 1 : 2);
            constexpr int32 Tries = 17;
            double Crossing[Tries]{};
            const auto At = [&](int32 Try) { return Bounds.Min[Axis] + Size[Axis] * (.3f + .4f * Try / (Tries - 1)); };
            for (const int32 Triangle : Triangles)
            {
                const FFace& Face = Faces[Triangle];
                const float Low = FMath::Min3(Face.Corners[0][Axis], Face.Corners[1][Axis], Face.Corners[2][Axis]);
                const float High = FMath::Max3(Face.Corners[0][Axis], Face.Corners[1][Axis], Face.Corners[2][Axis]);
                for (int32 Try = 0; Try < Tries; ++Try)
                    if (Low < At(Try) - 1.f && High > At(Try) + 1.f) Crossing[Try] += Face.Area;
            }
            int32 Best = Tries / 2;
            for (int32 Step = 0; Step < Tries; ++Step)
            {
                const int32 Try = Tries / 2 + (Step & 1 ? -1 : 1) * ((Step + 1) / 2);
                if (Crossing[Try] < Crossing[Best] - 1.) Best = Try;
            }
            Halves[0].Reset();
            Halves[1].Reset();
            for (const int32 Triangle : Triangles)
            {
                const FFace& Face = Faces[Triangle];
                const float Middle = (Face.Corners[0][Axis] + Face.Corners[1][Axis] + Face.Corners[2][Axis]) / 3.f;
                Halves[Middle > At(Best) ? 1 : 0].Add(Triangle);
            }
            return !Halves[0].IsEmpty() && !Halves[1].IsEmpty();
        }

        FrontRoomsLumenShell::FPiece Take(TArray<int32>& Triangles) const
        {
            FrontRoomsLumenShell::FPiece Piece;
            Algo::Sort(Triangles);
            UE::Geometry::FDynamicSubmesh3 Part(&Mesh);
            Part.bComputeTriMaps = false;
            Part.Compute(MakeArrayView(Triangles));
            Piece.Mesh = MoveTemp(Part.GetSubmesh());
            return Piece;
        }

        FCards CardsOf(TConstArrayView<int32> Triangles) const
        {
            TArray<FFace> Own;
            Own.Reserve(Triangles.Num());
            for (const int32 Triangle : Triangles) Own.Add(Faces[Triangle]);
            return MakeCards(Own);
        }

        void Finish(TArray<int32>&& Triangles, TArray<FrontRoomsLumenShell::FPiece>& Pieces) const
        {
            FCards Made = CardsOf(Triangles);
            TArray<int32> Halves[2];
            // Out of cards with walls still hidden behind others: two smaller pieces have twice as many.
            if (Made.bFull && Made.Unseen > .01 * Made.Area && BoundsOf(Triangles).GetSize().GetMax() > 300.f && Halve(Triangles, Halves))
            {
                Finish(MoveTemp(Halves[0]), Pieces);
                Finish(MoveTemp(Halves[1]), Pieces);
                return;
            }
            auto& Piece = Pieces.Add_GetRef(Take(Triangles));
            Piece.Area = Made.Area;
            Piece.Unseen = Made.Unseen;
            Piece.Cards = MakeShared<const FMeshCardsBuildData>(MoveTemp(Made.Data));
        }
    };

    void Fill(UFrontRoomsShellComponent& Component, FrontRoomsLumenShell::FPiece&& Piece, const TArray<UMaterialInterface*>& Materials)
    {
        Component.ConfigureMaterialSet(Materials);
        if (Piece.Cards)
        {
            // Lumen photographs only what is drawn from cached commands. The shell never deforms, so its shadow pages can stay as well.
            Component.SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
            Component.ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid;
        }
        if (Piece.bWire)
        {
            Component.SetVisibleInRayTracing(false);
            Component.ShadowCacheInvalidationBehavior = EShadowCacheInvalidationBehavior::Rigid;
        }
        Component.Cards = MoveTemp(Piece.Cards);
        Component.SetMesh(MoveTemp(Piece.Mesh));
    }
}

FPrimitiveSceneProxy* UFrontRoomsShellComponent::CreateSceneProxy()
{
    FPrimitiveSceneProxy* Proxy = Super::CreateSceneProxy();
    // The proxy has just made itself six box cards and nobody else has seen it yet. It has none where Lumen cannot run.
    if (Proxy && Cards)
        if (auto* Data = const_cast<FCardRepresentationData*>(Proxy->GetMeshCardRepresentation()))
            Data->MeshCardsBuildData = *Cards;
    return Proxy;
}

TArray<FrontRoomsLumenShell::FPiece> FrontRoomsLumenShell::Cut(const FDynamicMesh3& Shell, TConstArrayView<UMaterialInterface*> Materials)
{
    const double Began = FPlatformTime::Seconds();
    FShell Source(Shell, Materials);
    TArray<TArray<int32>> Parts;
    Parts.Add(MoveTemp(Source.Solid));
    // First by size alone, which is quick, then each part on a thread of its own.
    for (int32 I = 0; I < Parts.Num();)
    {
        TArray<int32> Halves[2];
        if (Parts[I].Num() < 2 || Source.BoundsOf(Parts[I]).GetSize().GetMax() <= LargestPiece || !Source.Halve(Parts[I], Halves))
        {
            ++I;
            continue;
        }
        Parts[I] = MoveTemp(Halves[0]);
        Parts.Insert(MoveTemp(Halves[1]), I + 1);
    }
    TArray<TArray<FPiece>> Made;
    Made.SetNum(Parts.Num());
    ParallelFor(Parts.Num(), [&](int32 I) { if (Parts[I].Num()) Source.Finish(MoveTemp(Parts[I]), Made[I]); });

    TArray<FPiece> Pieces;
    int32 Cards = 0;
    double Area = 0., Unseen = 0.;
    for (auto& List : Made)
        for (FPiece& Piece : List)
        {
            Cards += Piece.Cards->CardBuildData.Num();
            Area += Piece.Area;
            Unseen += Piece.Unseen;
            Pieces.Add(MoveTemp(Piece));
        }
    if (Source.Rest.Num()) Pieces.Add(Source.Take(Source.Rest));
    if (Source.Wire.Num()) Pieces.Add_GetRef(Source.Take(Source.Wire)).bWire = true;
    UE_LOG(LogFrontRoomsLumenShell, Log, TEXT("%d triangles in %d pieces with %d cards, %.1f of %.0f m2 unseen, %.1f ms."),
        Shell.TriangleCount(), Pieces.Num(), Cards, Unseen / 10000., Area / 10000., (FPlatformTime::Seconds() - Began) * 1000.);
    return Pieces;
}

TArray<UFrontRoomsShellComponent*> FrontRoomsLumenShell::Mount(USceneComponent& Parent, const FDynamicMesh3& Shell,
    const TArray<UMaterialInterface*>& Materials, const TCHAR* Label, TFunctionRef<void(UFrontRoomsShellComponent&)> Prepare)
{
    AActor& Owner = *Parent.GetOwner();
    TArray<UFrontRoomsShellComponent*> Parts;
    for (FPiece& Piece : Cut(Shell, Materials))
    {
        auto* Part = NewObject<UFrontRoomsShellComponent>(&Owner,
            MakeUniqueObjectName(&Owner, UFrontRoomsShellComponent::StaticClass(), Label), RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(Parent.Mobility);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetGenerateOverlapEvents(false);
        Part->SetCanEverAffectNavigation(false);
        Fill(*Part, MoveTemp(Piece), Materials);
        Prepare(*Part);
        Part->RegisterComponent();
        Parts.Add(Part);
    }
    return Parts;
}

void FrontRoomsLumenShell::FillWhole(UFrontRoomsShellComponent& Component, FDynamicMesh3&& Mesh, const TArray<UMaterialInterface*>& Materials)
{
    FPiece Piece;
    {
        const FShell Source(Mesh, Materials);
        if (Source.Solid.Num())
        {
            FCards Made = Source.CardsOf(Source.Solid);
            UE_LOG(LogFrontRoomsLumenShell, Log, TEXT("%d triangles in one part with %d cards, %.1f of %.0f m2 unseen."),
                Mesh.TriangleCount(), Made.Data.CardBuildData.Num(), Made.Unseen / 10000., Made.Area / 10000.);
            Piece.Cards = MakeShared<const FMeshCardsBuildData>(MoveTemp(Made.Data));
        }
    }
    Piece.Mesh = MoveTemp(Mesh);
    Fill(Component, MoveTemp(Piece), Materials);
}

bool FrontRoomsLumenShell::IsWire(const UMaterialInterface* Material)
{
    const UMaterial* Base = Material ? Material->GetMaterial() : nullptr;
    if (!Base || Base->GetBlendMode() != BLEND_Masked) return false;
    const FString Name = Base->GetName();
    return Name.Contains(TEXT("WireMesh")) || Name.Contains(TEXT("ChainLink"));
}

bool FrontRoomsLumenShell::HasWire(const UStaticMesh& Mesh)
{
    return Mesh.GetStaticMaterials().ContainsByPredicate([](const FStaticMaterial& Slot) { return IsWire(Slot.MaterialInterface); });
}

void FrontRoomsLumenShell::GiveCards(UStaticMesh& Mesh, const FMeshDescription& Shape)
{
    const double Began = FPlatformTime::Seconds();
    FStaticMeshRenderData* Render = Mesh.GetRenderData();
    if (!Render || Render->LODResources.IsEmpty() || Render->LODResources[0].CardRepresentationData) return;
    FStaticMeshConstAttributes Attributes(Shape);
    const auto Positions = Attributes.GetVertexPositions();
    const auto Names = Attributes.GetPolygonGroupMaterialSlotNames();
    TArray<FFace> Faces;
    for (const FTriangleID Triangle : Shape.Triangles().GetElementIDs())
    {
        const int32 Slot = Mesh.GetMaterialIndex(Names[Shape.GetTrianglePolygonGroup(Triangle)]);
        const UMaterialInterface* Material = Mesh.GetMaterial(Slot);
        if (Material && Material->GetBlendMode() != BLEND_Opaque && Material->GetBlendMode() != BLEND_Masked) continue;
        const auto Corners = Shape.GetTriangleVertices(Triangle);
        Faces.Add(MakeFace(FVector(Positions[Corners[0]]), FVector(Positions[Corners[1]]), FVector(Positions[Corners[2]]),
            Material && Material->IsTwoSided()));
    }
    FCards Made = MakeCards(Faces);
    if (Made.Data.CardBuildData.IsEmpty()) return;
    UE_LOG(LogFrontRoomsLumenShell, Verbose, TEXT("%s: %d triangles, %d cards, %.1f of %.0f m2 unseen, %.1f ms."), *Mesh.GetName(), Faces.Num(),
        Made.Data.CardBuildData.Num(), Made.Unseen / 10000., Made.Area / 10000., (FPlatformTime::Seconds() - Began) * 1000.);
    auto* Data = new FCardRepresentationData;
    Data->MeshCardsBuildData = MoveTemp(Made.Data);
    Render->LODResources[0].CardRepresentationData = Data;
}

#if WITH_DEV_AUTOMATION_TESTS
FrontRoomsLumenShell::FPiecesForTest::FPiecesForTest(const AActor& Owner, const TCHAR* LabelOrTag)
{
    TInlineComponentArray<UFrontRoomsShellComponent*> All(&Owner);
    for (auto* Part : All)
        if (Part->IsRegistered() && (Part->GetName().StartsWith(LabelOrTag) || Part->ComponentHasTag(LabelOrTag)))
        {
            Parts.Add(Part);
            Triangles += Part->GetMesh()->TriangleCount();
        }
}

bool FrontRoomsLumenShell::FPiecesForTest::Draws(int32 Materials, std::initializer_list<TPair<int32, const TCHAR*>> Named) const
{
    for (const auto* Part : Parts)
    {
        if (Part->GetNumMaterials() != Materials || Part->GetCollisionEnabled() != ECollisionEnabled::NoCollision) return false;
        for (const auto& Slot : Named)
            if (const auto* Material = Part->GetMaterial(Slot.Key); !Material || Material->GetFName() != Slot.Value) return false;
    }
    return !Parts.IsEmpty();
}
#endif
