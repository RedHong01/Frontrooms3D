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
    bool GenerateSP4Laylight(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    /** The slide's milky tube and the well's glass pavers: light from behind comes through them. */
    bool GenerateThinLaminates(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GeneratePlacardLens(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GenerateGlass(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GenerateReceptionDamage(const TArray<TSharedPtr<FJsonValue>>& Profiles, TArray<UMaterialInterface*>& Out);
    bool GeneratePrinted(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    /** Bakes only the named profiles. Out holds every material written or already up to date. */
    bool GenerateNamed(const TArray<TSharedPtr<FJsonValue>>& Profiles, const TArray<FString>& Names, TArray<UMaterialInterface*>& Out);
    bool GenerateRunEmissives(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GenerateFarShore(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GenerateRunLightLeavesLivingHead(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GenerateRunLightLeavesLivingSide(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    bool GenerateDreamRun(const TArray<TSharedPtr<FJsonValue>>& Profiles);
    int32 GenerateAndBind(const TArray<TSharedPtr<FJsonValue>>& Profiles, const FString& MeshRoot, bool bRequireAllSlots,
        const TSharedRef<FJsonObject>& Report);
}
#endif
