#pragma once

#include "CoreMinimal.h"

class UMaterialInterface;
class UStaticMesh;
struct FStaticMaterial;

namespace FrontRoomsRunOverheadLod
{
    UStaticMesh* LoadTier(const TCHAR* Kit, int32 Tier);
    UMaterialInterface* ResolveStock(const FStaticMaterial& Slot, UMaterialInterface* JunctionIvory);
    UMaterialInterface* LoadFade(const UMaterialInterface& Stock);

#if WITH_EDITOR
    bool BakeFadeMaterials(TConstArrayView<UMaterialInterface*> Surfaces);
#endif
}
