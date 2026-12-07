#include "FrontRoomsPoolReflectionBinding.h"

#include "FrontRoomsPoolRouteWater.h"
#include "Components/BoxReflectionCaptureComponent.h"
#include "Engine/Level.h"
#include "Engine/MapBuildDataRegistry.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Math/Float16Color.h"
#include "Misc/ScopeExit.h"
#include "RenderingThread.h"

namespace FrontRoomsPoolReflection
{
    namespace
    {
        using FrontRoomsPoolRouteWater::EKind;

        bool ReadProbe(EKind Kind, int32 Size, FReflectionCaptureData& Out)
        {
            constexpr const TCHAR* Names[] = {TEXT("Level"), TEXT("Club"), TEXT("Dark")};
            const auto Index = static_cast<int32>(Kind);
            if (Index < 0 || Index >= UE_ARRAY_COUNT(Names)) return false;

            const FString Name = FString(TEXT("T_RouteProbe_")) + Names[Index];
            const FString Path = FString(TEXT("/Game/FrontRooms/PoolRoute/Materials/Reflections/")) + Name + TEXT(".") + Name;
            auto* Cube = LoadObject<UTextureCube>(nullptr, *Path, nullptr, LOAD_NoWarn | LOAD_Quiet);
            if (!Cube) return false;
#if WITH_EDITOR
            Cube->BlockOnAnyAsyncBuild();
#endif
            if (!Cube->GetPlatformData() || Cube->GetPixelFormat() != PF_FloatRGBA || Cube->GetSizeX() < Size ||
                Cube->GetSizeX() != Cube->GetSizeY() || !FMath::IsPowerOfTwo(Size)) return false;

            const int32 FirstMip = FMath::FloorLog2(Cube->GetSizeX()) - FMath::FloorLog2(Size);
            const int32 Count = Cube->GetNumMips() - FirstMip;
            if (Count != FMath::FloorLog2(Size) + 1) return false;

            TArray<void*, TInlineAllocator<10>> Mips;
            Mips.SetNumZeroed(Count);
            Cube->GetMipData(FirstMip, Mips.GetData());
            ON_SCOPE_EXIT
            {
                for (void* Mip : Mips) FMemory::Free(Mip);
            };
            if (Mips.Contains(nullptr)) return false;

            Out.CubemapSize = Size;
            for (int32 Mip = 0; Mip < Count; ++Mip)
            {
                const int32 Side = Size >> Mip;
                const int32 Bytes = Side * Side * 6 * sizeof(FFloat16Color);
                Out.FullHDRCapturedData.Append(static_cast<const uint8*>(Mips[Mip]), Bytes);
            }
            const auto* SmallestMip = static_cast<const FFloat16Color*>(Mips.Last());
            float Total = 0.f;
            for (int32 Face = 0; Face < 6; ++Face)
            {
                const auto& Color = SmallestMip[Face];
                Total += FLinearColor(Color.R.GetFloat(), Color.G.GetFloat(), Color.B.GetFloat()).GetLuminance();
            }
            Out.AverageBrightness = Total / 6.f;
            return true;
        }
    }

    FBinding::~FBinding()
    {
        Reset();
    }

    bool FBinding::Install(AActor& Owner, TConstArrayView<FVolume> Volumes, FString& Error)
    {
        Error.Reset();
        UWorld* World = Owner.GetWorld();
        ULevel* Level = Owner.GetLevel();
        if (!World || !Level || !World->IsGameWorld() || !FApp::CanEverRender() ||
            Volumes.IsEmpty() || World->GetFeatureLevel() < ERHIFeatureLevel::SM5)
        {
            Error = TEXT("Pool reflection probes require an active desktop Scene 4 with volumes.");
            return false;
        }
        // A level with another lighting build keeps its own registry and capture data.
        if (World->GetActiveLightingScenario() || (Level->MapBuildData && Level->MapBuildData != Data.Get()))
        {
            Error = TEXT("Pool reflection probes require a route level with no pre-existing lighting registry.");
            return false;
        }

        const int32 Size = UReflectionCaptureComponent::GetReflectionCaptureSize();
        TMap<FrontRoomsPoolRouteWater::EKind, FReflectionCaptureData> RoleData;
        for (const FVolume& Volume : Volumes)
        {
            if (!Volume.Bounds.IsValid || Volume.Bounds.Min.ContainsNaN() || Volume.Bounds.Max.ContainsNaN() ||
                Volume.Bounds.GetExtent().GetMin() <= 1. || Volume.ProbePosition.ContainsNaN())
            {
                Error = TEXT("Pool reflection volume has no usable bounds or capture origin.");
                return false;
            }
            if (!RoleData.Contains(Volume.Water) && !ReadProbe(Volume.Water, Size, RoleData.Add(Volume.Water)))
            {
                Error = TEXT("Pool reflection cubemap is missing or lacks a complete HDR mip chain.");
                return false;
            }
        }

        Reset();
        UMapBuildDataRegistry* Registry = NewObject<UMapBuildDataRegistry>(Level, NAME_None, RF_Transient);
        Level->MapBuildData = Registry;
        OwnerLevel = Level;
        Data = Registry;
        for (const FVolume& Volume : Volumes)
        {
            auto* Capture = NewObject<UBoxReflectionCaptureComponent>(&Owner, NAME_None, RF_Transient);
            Capture->ReflectionSourceType = EReflectionSourceType::SpecifiedCubemap;
            Capture->MapBuildDataId = FGuid::NewGuid();
            Capture->BoxTransitionDistance = 1.f;
            // Stock box captures blend down at their extents. Keep the water receiver inside the bottom boundary.
            const FBox Bounds(Volume.Bounds.Min - FVector(0., 0., 2.), Volume.Bounds.Max);
            Capture->CaptureOffset = Volume.ProbePosition - Bounds.GetCenter();
            Capture->SetWorldLocation(Bounds.GetCenter());
            Capture->SetWorldScale3D(Bounds.GetExtent());
            const FReflectionCaptureData& Source = RoleData.FindChecked(Volume.Water);
            auto& Build = Registry->AllocateReflectionCaptureBuildData(Capture->MapBuildDataId, false);
            Build.CubemapSize = Source.CubemapSize;
            Build.AverageBrightness = Source.AverageBrightness;
            Build.FullHDRCapturedData = Source.FullHDRCapturedData;
            Build.FinalizeLoad();
            Owner.AddInstanceComponent(Capture);
            Capture->RegisterComponent();
            Capture->MarkDirtyForRecaptureOrUpload();
            Captures.Add(Capture);
        }
        return true;
    }

    void FBinding::Reset()
    {
        for (const auto& Capture : Captures)
        {
            if (UBoxReflectionCaptureComponent* Component = Capture.Get())
            {
                if (AActor* Owner = Component->GetOwner()) Owner->RemoveInstanceComponent(Component);
                Component->DestroyComponent();
            }
        }
        Captures.Reset();

        ULevel* Level = OwnerLevel.Get();
        if (Level && Level->MapBuildData == Data.Get() && Data.IsValid())
        {
            // Release the capture render state before dropping this transient, route-owned build registry.
            Level->ReleaseRenderingResources();
            FlushRenderingCommands();
            Level->MapBuildData = nullptr;
            Level->InitializeRenderingResources();
        }
        OwnerLevel.Reset();
        Data.Reset();
    }
}
