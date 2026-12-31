#pragma once

#include "CoreMinimal.h"

class UMaterial;
class UMaterialExpression;
class UMaterialExpressionTextureSample;

/**
 * The square lamp's lens as the source draws it (FrontRoomsTrofferLensDepth.shader): the light of the lamp's inside at its real depths,
 * so that tubes and tray slide behind the plate as the eye passes. The plate keeps the mean of its flat light, and from far away the
 * flat light itself.
 */
namespace FrontRoomsSquareLensMaterial
{
#if WITH_EDITOR
    inline constexpr TCHAR Profile[] = TEXT("Troffer_L11_Lens");

    /** Gives both imported maps the source's form: no compression, no smaller sizes, clamped. */
    bool PrepareMaps();

    /** The lens's light in place of the flat sample. Without its maps the sample stays. */
    UMaterialExpression* AddDepth(UMaterial& Material, UMaterialExpressionTextureSample& Flat);

    /** True for the node that AddDepth made. */
    bool IsDepth(const UMaterialExpression* Expression);
#endif
}
