#pragma once

#include "CoreMinimal.h"
#include "UObject/StrongObjectPtrTemplates.h"

class ULightComponent;
class UMaterialInstanceDynamic;
class UPostProcessComponent;
class USceneComponent;
class UTexture2D;
namespace frontrooms::migration { struct TitleLightGate; }

namespace FrontRoomsWallRows
{
    inline constexpr int32 PrimaryLampCapacity = 256;

    enum class EEdge : uint8 { Unknown, Open, Opening, Wall, Door };

    struct FOpening
    {
        float Lo = 0.f;
        float Hi = 0.f;
        float Head = 0.f;
        float Sill = 0.f;
        float Half = .08f;
    };

    /** Layout of the Unity job input in WallRowsNative. Distances are in map-local metres. */
    struct FCell
    {
        int32 X = 0;
        int32 Y = 0;
        FOpening East;
        FOpening North;
        uint8 Built = 0;
        EEdge EastKind = EEdge::Unknown;
        EEdge NorthKind = EEdge::Unknown;
        uint8 EastOpen = 0;
        uint8 NorthOpen = 0;
        uint8 Theme = 0; // Occupies trailing padding and is ignored by the native row solver.
    };

    struct FLamp
    {
        ULightComponent* Light = nullptr;
        FIntPoint Cell = FIntPoint::ZeroValue;
        float RangeCm = 0.f;
        float BaseLumens = 0.f;
        TSharedPtr<const float> LogicalPower;

        float ReadDirectPower() const;
    };

    struct FDesktopFixture
    {
        FIntPoint Cell = FIntPoint::ZeroValue;
        FVector WorldPosition = FVector::ZeroVector;
        FVector WorldHeading = FVector::DownVector;
        FVector2D LensHalfCm = FVector2D::ZeroVector;
        FLinearColor Color = FLinearColor::Black;
        double DistanceSquared = 0.;
        float Lumens = 0.f;
        float RangeCm = 0.f;
        float CosInner = 1.f;
        float CosOuter = 1.f;
    };

    class FState final
    {
    public:
        /** Supply the portable lamps first. The surface/tone table retains input order after rejecting invalid rows. */
        void Refresh(const USceneComponent& Root, TConstArrayView<FCell> Cells, TConstArrayView<FLamp> Lamps);
        void Reset();
        int32 BoundLamps() const { return NumBound; }
        void SetRunAmbient(FLinearColor Weights);
        void SetTitleRoomToneMask(const frontrooms::migration::TitleLightGate& Gate);
        TOptional<FLinearColor> GetRoomTone(FIntPoint Cell) const;
        UTexture2D* AirWallRows() const { return Texture.Get(); }
        UTexture2D* AirRoomTone(FIntPoint& GridAnchor) const;
        UMaterialInstanceDynamic* AirMapAmbient(UPostProcessComponent*& Presentation) const;
        /** Read the compact prefix consumed by the portable air shader, in the same order as the primary texture. */
        void ReadAirLamps(TArray<FLamp>& Out) const;
        void RefreshDesktopAir(const USceneComponent& Root, TConstArrayView<FCell> Cells,
            TConstArrayView<FDesktopFixture> Visible);
        UTexture2D* ReadDesktopAir(TConstArrayView<FDesktopFixture>& Fixtures) const;

    private:
        struct FRoomTone;
        struct FDesktopAir;
        TSharedPtr<FDesktopAir> DesktopAir;
        TStrongObjectPtr<UTexture2D> Texture;
        TSharedPtr<FRoomTone> RoomTone;
        TOptional<uint32> Fingerprint;
        int32 NumBound = 0;
    };

#if WITH_EDITOR
    bool Generate();
#endif
}
