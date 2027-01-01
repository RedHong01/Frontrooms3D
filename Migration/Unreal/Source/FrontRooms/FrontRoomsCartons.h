#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;

/**
 * The records boxes of the offices. Each of Unity's five models comes in a few forms (unreal_records_cartons.py): the same boxes, used in
 * another way. Which form stands somewhere follows from the place, so it is the same at every visit, and nothing the map or the
 * furnishing decides by chance is touched. All forms of a model have its size and its collision.
 */
namespace FrontRoomsCartons
{
    /** Every form of a model, the model itself first. Nothing for other models. */
    TArray<FName> FormsOf(FName Kit);

    /** The form of this model that stands at a place (centimetres in the frame of its map or room), at the same level of detail. Other meshes come back as they are. */
    UStaticMesh* At(UStaticMesh* Mesh, const FVector& Place);

    /** The finish that only these models know how to wear: what is written and worn is told by their own faces. */
    bool WearsOwn(const UMaterialInterface* Material);
}
