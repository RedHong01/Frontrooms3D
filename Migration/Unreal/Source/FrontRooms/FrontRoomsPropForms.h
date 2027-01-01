#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class USceneComponent;
class UStaticMesh;

/**
 * Things of which one meets many: records boxes, monitors, cabinets. Such a model comes in a few forms (the scripts that gen_unreal_props.py
 * names): the same thing, used in another way. They lie side by side in the project, Kit_X, Kit_X__B, Kit_X__C and so on, and need no list.
 * Which form stands somewhere follows from the place, so it is the same at every visit, and nothing the map or the furnishing decides by
 * chance is touched. All forms of a model have its size, its sockets and its collision.
 */
namespace FrontRoomsPropForms
{
    /** How many forms a model has; 1 for most. */
    int32 CountOf(const FString& Kit);

    /** Every form of a model, the model itself first. Nothing for other models. */
    TArray<FName> FormsOf(FName Kit);

    /** The form of this model that stands at a place (centimetres in the frame of its map or room), at the same level of detail. Other meshes come back as they are. */
    UStaticMesh* At(UStaticMesh* Mesh, const FVector& Place);

    /** A place in a part of a map, in the frame of the map itself: the same number wherever the map lies. */
    FVector InMap(const USceneComponent& Part, FVector Place);

    /** Loads every form of a model at the moment the model itself is loaded, so that none has to be fetched while one walks. */
    void Warm(UStaticMesh* Mesh);

    /** A finish that only a model of ours knows how to wear, because what is worn or written is told by its own faces. */
    bool WearsOwn(const UMaterialInterface* Material);
}
