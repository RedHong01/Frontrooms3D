#pragma once

#include "Components/DynamicMeshComponent.h"
#include "CoreMinimal.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "FrontRoomsLumenShell.generated.h"

class FMeshCardsBuildData;
class UMaterialInterface;
class UStaticMesh;
struct FMeshDescription;

/**
 * A piece of a room shell that Lumen can light.
 *
 * Lumen keeps the light of a surface on cards, flat pictures taken from outside. The engine gives a dynamic mesh the six sides of
 * its box, where every inner wall hides behind an outer one and stays black. This component shows Lumen its own cards instead.
 */
UCLASS(NotBlueprintable, Transient)
class UFrontRoomsShellComponent : public UDynamicMeshComponent
{
    GENERATED_BODY()

public:
    /** Made by FrontRoomsLumenShell::Cut. A piece without cards draws like any other dynamic mesh. */
    TSharedPtr<const FMeshCardsBuildData> Cards;

protected:
    virtual FPrimitiveSceneProxy* CreateSceneProxy() override;
};

namespace FrontRoomsLumenShell
{
    struct FPiece
    {
        UE::Geometry::FDynamicMesh3 Mesh;
        /** Unset for what Lumen cannot keep on cards: glass, and materials that move their vertices. */
        TSharedPtr<const FMeshCardsBuildData> Cards;
        /** Wire mesh, which stays out of the rays' scene. */
        bool bWire = false;
        /** Square centimetres of surface, and how much of that no card sees. */
        double Area = 0.;
        double Unseen = 0.;
    };

    /**
     * Cuts a shell into pieces that are small enough for sharp cards and simple enough for the 32 cards a piece may have.
     * Triangles move to their piece whole, with all their attributes. What cannot go on cards follows as one last piece, wire mesh as another.
     */
    TArray<FPiece> Cut(const UE::Geometry::FDynamicMesh3& Shell, TConstArrayView<UMaterialInterface*> Materials);

    /** Hangs a shell under a component, in as many pieces as it takes and without collision. Prepare sees each before it is registered. */
    TArray<UFrontRoomsShellComponent*> Mount(USceneComponent& Parent, const UE::Geometry::FDynamicMesh3& Shell,
        const TArray<UMaterialInterface*>& Materials, const TCHAR* Label = TEXT("Shell"),
        TFunctionRef<void(UFrontRoomsShellComponent&)> Prepare = [](UFrontRoomsShellComponent&) {});

    /** For a part that stays one component because it is shown and hidden as a whole: it gets the 32 cards that see most of it. */
    void FillWhole(UFrontRoomsShellComponent& Component, UE::Geometry::FDynamicMesh3&& Mesh, const TArray<UMaterialInterface*>& Materials);

    /**
     * Wire mesh is a flat face with a picture of wires and holes. Rays do not look at the picture: the traced lamps and Lumen would take it
     * for a solid board and leave everything behind it black. So it stays out of their scene; shadow maps still draw its wires.
     */
    bool IsWire(const UMaterialInterface* Material);
    bool HasWire(const UStaticMesh& Mesh);

    /** The same cards for a static mesh that was built while the game runs, which the engine leaves without any. */
    void GiveCards(UStaticMesh& Mesh, const FMeshDescription& Shape);

#if WITH_DEV_AUTOMATION_TESTS
    /** What a test sees of a shell: all pieces with one label or tag, and the triangles they hold together. */
    struct FPiecesForTest
    {
        TArray<UFrontRoomsShellComponent*> Parts;
        int32 Triangles = 0;

        FPiecesForTest(const AActor& Owner, const TCHAR* LabelOrTag);
        /** Every piece draws with these materials and leaves the collision to others. */
        bool Draws(int32 Materials, std::initializer_list<TPair<int32, const TCHAR*>> Named) const;
    };
#endif
}
