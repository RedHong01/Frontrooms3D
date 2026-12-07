#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPoolRouteWorld.h"

#include "Components/BoxReflectionCaptureComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/Level.h"
#include "Engine/MapBuildDataRegistry.h"
#include "Engine/TextureCube.h"
#include "Engine/World.h"
#include "GameFramework/GameUserSettings.h"
#include "GameFramework/PlayerController.h"
#include "Materials/Material.h"
#include "Math/Float16Color.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RenderCommandFence.h"
#include "RHI.h"
#include "UObject/Package.h"

namespace
{
    using FrontRoomsPoolRoute::FPlan;
    using frontrooms::migration::ZoneTheme;

    constexpr TCHAR Scene4Package[] = TEXT("/Game/FrontRooms/PoolRoute/Scene4_Live");

    struct FExpectedBox
    {
        FBox Bounds;
        ZoneTheme Theme;
        FString Module;
    };

    TArray<FExpectedBox> WetRoomBoxes(const FPlan& Plan, const FTransform& RouteTransform)
    {
        constexpr double CellCm = 300.;
        constexpr double Metre = 100.;
        TSet<int32> WetRooms;
        for (const auto& Cell : Plan.Cells)
            if (Cell.Terrain.HasWater()) WetRooms.Add(Cell.Room);

        TArray<FExpectedBox> Boxes;
        for (const auto& Room : Plan.Rooms)
        {
            if (Room.Width * Room.Depth < 8 || !WetRooms.Contains(Room.Index)) continue;
            const FBox LocalBox(
                FVector(Room.Origin.Y * CellCm, Room.Origin.X * CellCm, Room.BaseY * Metre),
                FVector((Room.Origin.Y + Room.Depth) * CellCm, (Room.Origin.X + Room.Width) * CellCm, Room.CeilingY * Metre));
            Boxes.Add({LocalBox.TransformBy(RouteTransform), Room.Theme, Room.Id});
        }
        return Boxes;
    }

    const TCHAR* CubeRole(ZoneTheme Theme)
    {
        if (Theme == ZoneTheme::PoolClub) return TEXT("Club");
        if (Theme == ZoneTheme::PoolDark) return TEXT("Dark");
        return TEXT("Level");
    }

    TOptional<float> CookedCubeMean(const TCHAR* Role)
    {
        const FString Path = FString::Printf(
            TEXT("/Game/FrontRooms/PoolRoute/Materials/Reflections/T_RouteProbe_%s.T_RouteProbe_%s"), Role, Role);
        auto* Cube = LoadObject<UTextureCube>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn);
#if WITH_EDITOR
        if (Cube) Cube->BlockOnAnyAsyncBuild();
#endif
        if (!Cube || !Cube->GetPlatformData() || Cube->GetPixelFormat() != PF_FloatRGBA || Cube->GetNumMips() < 1)
            return {};
        void* CoarsestMip = nullptr;
        Cube->GetMipData(Cube->GetNumMips() - 1, &CoarsestMip);
        if (!CoarsestMip) return {};

        const auto* Faces = static_cast<const FFloat16Color*>(CoarsestMip);
        float Average = 0.f;
        for (int32 Face = 0; Face < 6; ++Face)
        {
            const auto& C = Faces[Face];
            Average += FLinearColor(C.R.GetFloat(), C.G.GetFloat(), C.B.GetFloat()).GetLuminance();
        }
        FMemory::Free(CoarsestMip);
        return Average / 6.f;
    }

    class FLivePoolProbes final : public IAutomationLatentCommand
    {
    public:
        FLivePoolProbes(FAutomationTestBase& InTest, bool bInProbeOnly)
            : Test(InTest), Deadline(FPlatformTime::Seconds() + 40.), bProbeOnly(bInProbeOnly) {}

        ~FLivePoolProbes() override
        {
            if (auto* Quality = UGameUserSettings::GetGameUserSettings(); Quality && OriginalReflection.IsSet())
                Quality->SetReflectionQuality(OriginalReflection.GetValue());
        }

        bool Update() override
        {
            const auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsPoolRouteGameMode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            auto* Route = Mode ? Mode->GetRoute() : nullptr;
            if (FPlatformTime::Seconds() >= Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Scene4 live probe step %d timed out with %d/%d uploads; map='%s'"),
                    Variant, Uploaded, Total, World ? *World->GetOutermost()->GetName() : TEXT("none")));
                return true;
            }
            if (!Route || !Player || !Cast<AFrontRoomsPoolRouteWalker>(Player->GetPawn()) || !Route->CurrentPlan()) return false;
            if (!Test.TestEqual(TEXT("Play uses the shipped Scene4_Live map"), World->GetOutermost()->GetName(), FString(Scene4Package)))
                return true;

            if (bProbeOnly && !OriginalReflection.IsSet())
            {
                auto* Quality = UGameUserSettings::GetGameUserSettings();
                if (!Test.TestNotNull(TEXT("The local graphics preset exists"), Quality)) return true;
                OriginalReflection = Quality->GetReflectionQuality();
                Quality->SetReflectionQuality(3);
                return false;
            }

            const auto& Plan = *Route->CurrentPlan();
            if (!Test.TestEqual(TEXT("Route is on the requested A or B plan"), Plan.Variant, Variant)) return true;
            auto* Level = Route->GetLevel();
            auto* Registry = Level ? Level->MapBuildData.Get() : nullptr;
            if (!Test.TestTrue(TEXT("Scene4 uses a transient, level-owned capture registry"),
                Registry && Registry->HasAnyFlags(RF_Transient) && Registry->GetOuter() == Level))
                return true;

            TArray<UBoxReflectionCaptureComponent*> Captures;
            Route->GetComponents(Captures);
            const auto Expected = WetRoomBoxes(Plan, Route->GetActorTransform());
            Total = Captures.Num();
            if (!Test.TestTrue(TEXT("One actual box capture per eligible wet room"), Total > 0 && Total == Expected.Num())) return true;

            // The standalone world normally batches uploads from its own render loop. Sample only after a render fence.
            if (bBeginFence)
            {
                Fence.BeginFence();
                bBeginFence = false;
                return false;
            }
            if (!Fence.IsFenceComplete()) return false;
            Uploaded = 0;
            for (const auto* Capture : Captures)
                if (const auto* Data = Capture->GetMapBuildData(); Data && Data->HasBeenUploadedFinal()) ++Uploaded;
            if (Uploaded < Total)
            {
                bBeginFence = true;
                return false;
            }

            if (!CheckBoxes(*Registry, Captures, Expected) || (bProbeOnly && !CheckProbeOnly(*Route))) return true;
            Test.AddInfo(FString::Printf(TEXT("Scene4 variant %c %s: %d authored room probes completed stock GPU upload"),
                Variant == 0 ? TEXT('A') : TEXT('B'), *Plan.PlanHash, Uploaded));

            if (Variant == 0)
            {
                HashA = Plan.PlanHash;
                RegistryA = Registry;
                for (auto* Capture : Captures)
                {
                    GuidA.Add(Capture->MapBuildDataId);
                    ComponentsA.Add(Capture);
                }
                Route->ChangeVariant(*Player);
                Variant = 1;
                bBeginFence = true;
                return false;
            }

            Test.TestTrue(TEXT("Normal variant swap replaces the plan and registry"),
                Plan.PlanHash != HashA && RegistryA.Get() != Registry);
            Test.TestTrue(TEXT("A capture components retire on normal variant swap"), Retired(ComponentsA));
            for (const auto* Capture : Captures)
                Test.TestFalse(TEXT("Variant B uses new capture build-data IDs"), GuidA.Contains(Capture->MapBuildDataId));
            for (const FGuid& Id : GuidA)
                Test.TestNull(TEXT("Variant A IDs are absent from B's active registry"), Registry->GetReflectionCaptureBuildData(Id));

            TArray<TWeakObjectPtr<UBoxReflectionCaptureComponent>> ComponentsB;
            for (auto* Capture : Captures) ComponentsB.Add(Capture);
            Test.TestTrue(TEXT("Production route actor runs EndPlay"), Route->Destroy());
            Test.TestNull(TEXT("Route-owned lighting registry is removed on EndPlay"), Level->MapBuildData.Get());
            Test.TestTrue(TEXT("All B capture components are retired on EndPlay"), Retired(ComponentsB));
            return true;
        }

    private:
        bool CheckProbeOnly(AFrontRoomsPoolRouteWorld& Route)
        {
            TArray<USceneCaptureComponent2D*> Planars;
            Route.GetComponents(Planars);
            if (!Test.TestTrue(TEXT("Probe-only suppresses planar receivers and cameras even on Ultra"),
                !Route.CurrentPlanarReflection() && Planars.IsEmpty())) return false;

            const auto* Water = FindObjectFast<UDynamicMeshComponent>(&Route, TEXT("RouteWaterAndGlazing"));
            bool bHasStockWater = false;
            if (Water)
                Water->ProcessMesh([&](const UE::Geometry::FDynamicMesh3& Mesh)
                {
                    const auto* IDs = Mesh.HasAttributes() ? Mesh.Attributes()->GetMaterialID() : nullptr;
                    if (!IDs) return;
                    for (const int32 Id : Mesh.TriangleIndicesItr())
                    {
                        const auto* Material = Water->GetMaterial(IDs->GetValue(Id));
                        const auto* Base = Material ? Material->GetMaterial() : nullptr;
                        if (!Base) continue;
                        const FName Name = Base->GetFName();
                        if (Name == TEXT("M_RouteWaterLevel") || Name == TEXT("M_RouteWaterClub") ||
                            Name == TEXT("M_RouteWaterDark"))
                        {
                            bHasStockWater = true;
                            return;
                        }
                    }
                });
            return Test.TestTrue(TEXT("Real wet triangles still use the existing stock water material"), bHasStockWater);
        }

        static bool Retired(const TArray<TWeakObjectPtr<UBoxReflectionCaptureComponent>>& Components)
        {
            return !Components.ContainsByPredicate([](const auto& Component) { return Component.IsValid() && Component->IsRegistered(); });
        }

        bool CheckBoxes(UMapBuildDataRegistry& Registry, TConstArrayView<UBoxReflectionCaptureComponent*> Captures,
            TConstArrayView<FExpectedBox> Expected)
        {
            TSet<FGuid> Matched;
            for (const auto& Room : Expected)
            {
                // The native volume keeps receivers two centimetres inside its lower blend boundary.
                const FBox Box(Room.Bounds.Min - FVector(0., 0., 2.), Room.Bounds.Max);
                const auto* Found = Captures.FindByPredicate([&](const auto* Capture)
                {
                    return Capture->GetComponentLocation().Equals(Box.GetCenter(), .01) &&
                        Capture->GetComponentScale().Equals(Box.GetExtent(), .01);
                });
                if (!Test.TestNotNull(FString::Printf(TEXT("%s has its authored room box"), *Room.Module), Found))
                    return false;
                const auto* Capture = *Found;
                const FGuid& Id = Capture->MapBuildDataId;
                const auto* Data = Capture->GetMapBuildData();
                if (!Test.TestTrue(TEXT("Registered capture has a unique map-build GUID"), Capture->IsRegistered() &&
                    Id.IsValid() && !Matched.Contains(Id) && Data && Registry.GetReflectionCaptureBuildData(Id) == Data))
                    return false;
                Matched.Add(Id);

                if (!Test.TestTrue(TEXT("Probe sampling origin remains the authored room centre"),
                    (Capture->GetComponentLocation() + Capture->CaptureOffset).Equals(Room.Bounds.GetCenter(), .01)))
                    return false;
                const TCHAR* Role = CubeRole(Room.Theme);
                const FName RoleName(Role);
                if (!CubeMeans.Contains(RoleName))
                {
                    const auto Mean = CookedCubeMean(Role);
                    if (!Test.TestTrue(FString::Printf(TEXT("The real %s cubemap was cooked"), Role), Mean.IsSet())) return false;
                    CubeMeans.Add(RoleName, Mean.GetValue());
                }
                if (!Test.TestTrue(FString::Printf(TEXT("%s uploaded its authored %s reflection role"), *Room.Module, Role),
                    FMath::IsNearlyEqual(Data->AverageBrightness, CubeMeans.FindChecked(RoleName), .000001f)))
                    return false;
            }
            return true;
        }

        FAutomationTestBase& Test;
        double Deadline;
        const bool bProbeOnly;
        TOptional<int32> OriginalReflection;
        int32 Variant = 0, Uploaded = 0, Total = 0;
        FRenderCommandFence Fence;
        bool bBeginFence = true;
        FString HashA;
        TWeakObjectPtr<UMapBuildDataRegistry> RegistryA;
        TSet<FGuid> GuidA;
        TMap<FName, float> CubeMeans;
        TArray<TWeakObjectPtr<UBoxReflectionCaptureComponent>> ComponentsA;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPoolProbeLiveTest, "FrontRooms.Pool.ReflectionProbeLive",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPoolProbeLiveTest::RunTest(const FString&)
{
    const bool bProbeOnly = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolProbeOnly"));
    const bool bAuthoredProbes = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsPoolAuthoredProbes"));
    if (!TestTrue(TEXT("The standalone client requests probe-only rollback or explicit probe inspection"),
        !GIsEditor && !GUsingNullRHI && FApp::CanEverRender() && bProbeOnly != bAuthoredProbes))
        return false;
    ADD_LATENT_AUTOMATION_COMMAND(FLivePoolProbes(*this, bProbeOnly));
    return true;
}

#endif
