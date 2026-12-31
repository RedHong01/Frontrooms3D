#pragma once

#include "CoreMinimal.h"

class UStaticMesh;
struct FMeshDescription;

/** Small parts of the shell that are computed once in the editor and saved, so that Lumen has cards for them. */
namespace FrontRoomsShellMeshAsset
{
    /**
     * FrontRooms.ShellDetail: worn wall edges, skirting in lengths, ceiling tiles in their grid and the carpet's edge. 0 builds the plain
     * boxes and strips that all of it stands on. Nobody can walk or see differently for it: whatever collides is the same.
     */
    bool IsDetailed();

    /** Folder is below /Game/FrontRooms/Shell. */
    UStaticMesh* Load(const TCHAR* Folder, const FString& Name);

#if WITH_EDITOR
    struct FLod { float Triangles; float ScreenSize; };
    /** The slots are called Surface0 and so on, like the polygon groups of the description. */
    bool Save(const TCHAR* Folder, const FString& Name, int32 Slots, FMeshDescription&& Description, TConstArrayView<FLod> Lods);
#endif
}
