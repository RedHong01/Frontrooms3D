#pragma once

#include "CoreMinimal.h"

class FJsonObject;
class FJsonValue;
class UMaterialInterface;
class UStaticMesh;

namespace FrontRoomsSurfaceBinding
{
    UMaterialInterface* PrepareForDraw(UMaterialInterface* Material);
    UStaticMesh* PrepareMeshForDraw(UStaticMesh* Mesh);
}

#if WITH_EDITOR
namespace FrontRoomsSurfaceBinding
{
    bool GeneratePrinted(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    int32 GenerateAndBind(const TArray<TSharedPtr<FJsonValue>>& Profiles, const FString& MeshRoot, bool bRequireAllSlots,
        const TSharedRef<FJsonObject>& Report);
}
#endif
