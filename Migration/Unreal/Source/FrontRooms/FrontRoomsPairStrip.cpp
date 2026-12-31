#include "FrontRoomsPairStrip.h"
#include "FrontRoomsAirAnalytic.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsTitleLightMaterial.h"
#include "FrontRoomsWallRows.h"

#include "Components/SpotLightComponent.h"
#include "Engine/Texture2D.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsPairStrip
{
    void FTable::Begin()
    {
        Lamps.Init(FLinearColor::Transparent, 2 * Slots);
        Heights = FVector2f(UE_MAX_FLT, -UE_MAX_FLT);
        Count = 0;
    }

    void FTable::Add(const USpotLightComponent& Light, float Candela, int32 Slot, int32 WallRow)
    {
        if (Candela <= 0.f || !Lamps.IsValidIndex(Slot + Slots) || !Light.IsVisible() || Light.AttenuationRadius <= 0.f ||
            !FrontRoomsSquareLamps::DrawsPair(Light)) return;
        // The first texel is the lamp's place in the source's axes and its range, the second its light on a white wall and its wall row.
        const FVector At = Light.GetComponentLocation() * .01;
        const FLinearColor Color = Light.GetLightColor() * (Candela / UE_PI);
        Lamps[Slot] = FLinearColor(At.Y, At.Z, At.X, 1.f / FMath::Square(Light.AttenuationRadius * .01f));
        Lamps[Slot + Slots] = FLinearColor(Color.R, Color.G, Color.B, WallRow);
        Heights.X = FMath::Min(Heights.X, static_cast<float>(At.Z) - FrontRoomsSquareLamps::FunctionPair.A);
        Heights.Y = FMath::Max(Heights.Y, static_cast<float>(At.Z) + .1f);
        ++Count;
    }

    void FTable::End(UMaterialInstanceDynamic& Material)
    {
        if (Count > 0 && (Shown != Lamps || !Texture.IsValid()))
        {
            if (!FrontRoomsAirAnalytic::Upload(Texture, Slots, 2, Lamps)) Count = 0;
            else Shown = Lamps;
        }
        Material.SetVectorParameterValue(Parameter, Count > 0 ? FLinearColor(Heights.X, Heights.Y, Count) : FLinearColor::Transparent);
        if (Count > 0) Material.SetTextureParameterValue(TableParameter, Texture.Get());
    }

#if WITH_EDITOR
    namespace
    {
        FString Shader(const TCHAR* Seeing, const TCHAR* Lamps, const TCHAR* Slot, const TCHAR* Visibility)
        {
            const FLinearColor& Pair = FrontRoomsSquareLamps::FunctionPair;
            return FString(FrontRoomsSquareLamps::ShaderText) + Seeing + FString::Printf(TEXT(R"FR(
float3 stripAt = LWCToFloat(WorldCm).yzx * 0.01;
if (PairStrip.z > 0.5 && normal.z > -0.95 && stripAt.y > PairStrip.x && stripAt.y < PairStrip.y)
{
    FSquarePair lenses;
    const float4 pair = float4(%f, %f, %f, %f);
    float3 facing = normal.yzx;
    float3 seen = stripAt + facing * 0.05;
    LOOP for (int index = 0; index < %s; ++index)
    {
        int slot = %s;
        float4 lamp = PairLamps.Load(int3(slot, 0, 0));
        float share = lamp.w > 0.0 ? lenses.Strip(lamp.xyz - stripAt, facing, pair, lamp.w) : 0.0;
        BRANCH if (share > 1e-4)
        {
            float4 light = PairLamps.Load(int3(slot, 1, 0));
            strip += light.rgb * (share * %s);
        }
    }
}
)FR"), Pair.R, Pair.G, Pair.B, Pair.A, Lamps, Slot, Visibility);
        }
    }

    FString MapShader()
    {
        // The strip's farthest lamps, six metres away, are at most two cells off.
        return Shader(FrontRoomsWallRows::ShaderText, TEXT("25"),
            TEXT("(((int)cell.x + index % 5 - 2) & 15) + (((int)cell.y + index / 5 - 2) & 15) * 16"),
            TEXT("walls.Visibility(FixtureWalls, seen, lamp.xyz, (int)light.w)"));
    }

    FString TitleShader()
    {
        return Shader(FrontRoomsTitleLightMaterial::GateShaderText, TEXT("(int)PairStrip.z"), TEXT("index"),
            TEXT("gate.Visibility(lamp.xyz, seen)"));
    }
#endif
}
