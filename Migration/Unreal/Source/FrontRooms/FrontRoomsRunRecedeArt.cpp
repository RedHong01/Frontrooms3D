#include "FrontRoomsRunRecedeArt.h"

#include "FrontRoomsSurfaceBinding.h"
#include "Algo/Find.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "UObject/StrongObjectPtr.h"

namespace run_recede_art
{
    namespace
    {
        constexpr float CellMeters = 3.f;
        constexpr float TrackAcross = 1.25f;
        constexpr float SlotAcross = .95f;
        constexpr float MagnetHeight = 1.95f;
        constexpr float MagnetAhead = .125f;

        struct FKit final
        {
            const TCHAR* Name;
            bool bSeparateLods;
            bool bCastShadow;
            TArrayView<const TCHAR* const> Finishes;
        };

        constexpr const TCHAR* HeadFinishes[] = {TEXT("RunB_BlockUpper_Piece"), TEXT("Prop_SteelBrown")};
        constexpr const TCHAR* WallFinishes[] = {TEXT("RunB_BlockUpper_Piece"), TEXT("RunB_BlockLower_Piece")};
        constexpr const TCHAR* GearFinishes[] = {TEXT("RunB_GalvSteel"), TEXT("Prop_Rubber")};
        constexpr const TCHAR* SweepFinishes[] = {TEXT("Prop_Rubber")};
        constexpr const TCHAR* TrackFinishes[] = {TEXT("Prop_SteelAlmond")};
        constexpr const TCHAR* StopFinishes[] = {TEXT("Prop_SteelAlmond"), TEXT("Prop_Rubber")};
        constexpr const TCHAR* SlotFinishes[] = {TEXT("Prop_PlasticBlack"), TEXT("RunB_GalvSteel")};
        constexpr const TCHAR* HolderFinishes[] = {TEXT("Prop_SteelAlmond"), TEXT("Prop_Aluminium"), TEXT("Prop_PlasticBlack")};

        const FKit Kits[] =
        {
            {TEXT("Kit_RunRecede_Head"), true, true, HeadFinishes},
            {TEXT("Kit_RunRecede_Wall"), false, true, WallFinishes},
            {TEXT("Kit_RunRecede_HeadGear"), true, false, GearFinishes},
            {TEXT("Kit_RunRecede_SweepSeated"), true, false, SweepFinishes},
            {TEXT("Kit_RunRecede_SweepMoving"), true, false, SweepFinishes},
            {TEXT("Kit_RunRecede_Track_3m"), true, false, TrackFinishes},
            {TEXT("Kit_RunRecede_TrackStop"), true, false, StopFinishes},
            {TEXT("Kit_RunRecede_FloorSlot_3m"), true, true, SlotFinishes},
            {TEXT("Kit_RunMagnetHolder"), true, false, HolderFinishes}
        };
        static_assert(UE_ARRAY_COUNT(Kits) == static_cast<int32>(EPart::MagnetHolder) + 1);

        struct FLoadedKit final
        {
            TStrongObjectPtr<UStaticMesh> Mesh;
            TArray<TStrongObjectPtr<UMaterialInterface>, TInlineAllocator<3>> Finishes;
        };

        bool LoadKit(const FKit& Spec, FLoadedKit& Loaded, FString& Error)
        {
            const FString Object = Spec.bSeparateLods ? FString::Printf(TEXT("%s_%s_LOD0"), Spec.Name, Spec.Name) : FString(Spec.Name);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Spec.Name, *Object, *Object);
            Loaded.Mesh.Reset(LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_Quiet | LOAD_NoWarn));
            if (!Loaded.Mesh.IsValid())
            {
                Error = FString::Printf(TEXT("Missing Run Recede mesh %s"), *Path);
                return false;
            }

            const auto& Slots = Loaded.Mesh->GetStaticMaterials();
            for (const FStaticMaterial& Slot : Slots)
            {
                FName Name = Slot.MaterialSlotName;
#if WITH_EDITORONLY_DATA
                if (!Slot.ImportedMaterialSlotName.IsNone()) Name = Slot.ImportedMaterialSlotName;
#endif
                const auto* Original = Algo::FindByPredicate(Spec.Finishes, [Name](const TCHAR* Finish) { return Name == FName(Finish); });
                if (!Original)
                {
                    Error = FString::Printf(TEXT("Unexpected slot %s on authored Run Recede mesh %s"), *Name.ToString(), *Path);
                    return false;
                }
                const FString MaterialPath = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), *Original, *Original);
                auto* Material = LoadObject<UMaterialInterface>(nullptr, *MaterialPath, nullptr, LOAD_Quiet | LOAD_NoWarn);
                if (!Material)
                {
                    Error = FString::Printf(TEXT("Missing Run Recede finish %s"), *MaterialPath);
                    return false;
                }
                Loaded.Finishes.Emplace(FrontRoomsSurfaceBinding::PrepareForDraw(Material));
            }
            if (Loaded.Finishes.IsEmpty())
            {
                Error = FString::Printf(TEXT("Missing material slots on authored Run Recede mesh %s"), *Path);
                return false;
            }
            return true;
        }

        template <typename T>
        T* Attach(AActor& Owner, USceneComponent& Parent, const FVector& Location, float Yaw, FName Name = NAME_None)
        {
            auto* Component = NewObject<T>(&Owner, Name, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Parent);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeLocationAndRotation(Location, FRotator(0.f, Yaw, 0.f));
            return Component;
        }

        USceneComponent* Anchor(AActor& Owner, USceneComponent& Parent, const FVector& Location, float Yaw, const TCHAR* Name)
        {
            auto* Component = Attach<USceneComponent>(Owner, Parent, Location, Yaw,
                MakeUniqueObjectName(&Owner, USceneComponent::StaticClass(), FName(Name)));
            Component->RegisterComponent();
            return Component;
        }

        void Destroy(USceneComponent* Component)
        {
            if (!Component) return;
            if (auto* Owner = Component->GetOwner()) Owner->RemoveInstanceComponent(Component);
            Component->DestroyComponent();
        }
    }

    FAssembly::~FAssembly()
    {
        Reset();
    }

    bool FAssembly::Build(AActor& Owner, USceneComponent& RunRoot, const FLayout& Layout, FString* OutError)
    {
        Reset();
        if (OutError) OutError->Reset();
        if (Owner.GetWorld() != RunRoot.GetWorld() ||
            !FMath::IsFinite(Layout.FirstLineMeters) || Layout.FirstLineMeters < 0.f ||
            !FMath::IsFinite(Layout.LengthMeters) || Layout.LengthMeters > 42.f ||
            (Layout.bStaticHead ? Layout.LengthMeters!=Layout.FirstLineMeters : Layout.LengthMeters<=Layout.FirstLineMeters+.5f) ||
            !FMath::IsFinite(Layout.HeightMeters) || Layout.HeightMeters <= 0.f ||
            !FMath::IsFinite(Layout.HalfWidthMeters) || Layout.HalfWidthMeters <= 0.f ||
            !FMath::IsFinite(Layout.WallHalfMeters) || Layout.WallHalfMeters < 0.f ||
            Layout.WallHalfMeters * 2.f >= Layout.LengthMeters ||
            !FMath::IsFinite(Layout.GoalXMeters) || !FMath::IsFinite(Layout.GoalHalfMeters) || Layout.GoalHalfMeters <= 0.f)
        {
            if (OutError) *OutError = TEXT("Invalid Run Recede art layout or root");
            return false;
        }

        FLoadedKit Loaded[UE_ARRAY_COUNT(Kits)];
        for (int32 Index = 0; Index < UE_ARRAY_COUNT(Kits); ++Index)
        {
            if (Layout.bUseSourceSweeps && (Index==static_cast<int32>(EPart::SweepSeated) ||
                Index==static_cast<int32>(EPart::SweepMoving))) continue;
            if ((Layout.bUseSourceRails || Layout.bStaticHead) && (Index==static_cast<int32>(EPart::Track) ||
                Index==static_cast<int32>(EPart::TrackStop) || Index==static_cast<int32>(EPart::FloorSlot))) continue;
            FString Error;
            if (!LoadKit(Kits[Index], Loaded[Index], Error))
            {
                if (OutError) *OutError = MoveTemp(Error);
                return false;
            }
        }

        auto* Head = Anchor(Owner, RunRoot, FVector(Layout.FirstLineMeters * 100., 0., 0.), 0.f, TEXT("RunRecedeHead"));
        MovingHead = Head;
        Hinge = Anchor(Owner, *Head, FVector(0., (Layout.GoalXMeters - Layout.GoalHalfMeters) * 100., 0.),
            90.f, TEXT("RunRecedeDoorHinge"));
        // The kit's lamp_mount and goal_window_light relative to the moving head's floor pivot.
        CarriedLamp = Anchor(Owner, *Head, FVector(-168., 0., 233.), 0.f, TEXT("RunRecedeLampMount"));
        C42 = Anchor(Owner, *Head, FVector(53., 0., 220.), 0.f, TEXT("RunRecedeGoalWindowLightMount"));

        const auto Add = [&](EPart Kind, USceneComponent& Parent, const FVector& Location, float Yaw = 0.f,
            float TravelScale = 1.f, int32 RevealCell = INDEX_NONE,float MagnetLine = -1.f)
        {
            const int32 Index = static_cast<int32>(Kind);
            const FKit& Kit = Kits[Index];
            const FLoadedKit& Asset = Loaded[Index];
            auto* Mesh = Attach<UStaticMeshComponent>(Owner, Parent, Location, Yaw);
            Mesh->SetRelativeScale3D(FVector(TravelScale, 1., 1.));
            Mesh->SetStaticMesh(Asset.Mesh.Get());
            for (int32 Slot = 0; Slot < Asset.Finishes.Num(); ++Slot)
                Mesh->SetMaterial(Slot, Asset.Finishes[Slot].Get());
            Mesh->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Mesh->SetGenerateOverlapEvents(false);
            Mesh->SetCanEverAffectNavigation(false);
            Mesh->SetCastShadow(Kit.bCastShadow);
            Mesh->SetAffectDistanceFieldLighting(Kit.bCastShadow);
            Mesh->SetVisibility(RevealCell == INDEX_NONE && Kind != EPart::SweepMoving);
            Mesh->RegisterComponent();
            Parts.Add({Kind,Mesh,RevealCell,MagnetLine});
        };

        Add(EPart::Head, *Head, FVector::ZeroVector);
        Add(EPart::WallSkin, *Head, FVector::ZeroVector);
        Add(EPart::Gear, *Head, FVector::ZeroVector);
        if (!Layout.bUseSourceSweeps)
        {
            Add(EPart::SweepSeated, *Head, FVector::ZeroVector);
            Add(EPart::SweepMoving, *Head, FVector::ZeroVector);
        }

        const float NearFace = Layout.WallHalfMeters;
        const float FarFace = Layout.LengthMeters - Layout.WallHalfMeters;
        const int32 CellCount = FMath::RoundToInt32((Layout.LengthMeters - Layout.FirstLineMeters) / CellMeters);
        const auto RevealCellAt = [&](float Travel)
        {
            const int32 Cell = FMath::FloorToInt32((Travel - Layout.FirstLineMeters) / CellMeters);
            return Cell >= 0 && Cell < CellCount ? Cell : INDEX_NONE;
        };

        for (const float Side : {-1.f, 1.f})
        {
            if (!Layout.bUseSourceRails && !Layout.bStaticHead)
            {
                const double RailAcrossCm = Side * TrackAcross * 100.;
                const double RailHeightCm = Layout.HeightMeters * 100.;
                for (float Travel = NearFace; Travel < FarFace - .01f;)
                {
                    const float Section = FMath::Min(CellMeters, FarFace - Travel);
                    Add(EPart::Track, RunRoot, FVector(Travel * 100., RailAcrossCm, RailHeightCm),
                        0.f, Section < 2.999f ? Section / CellMeters : 1.f);
                    Travel += Section;
                }
                Add(EPart::TrackStop, RunRoot, FVector(NearFace * 100., RailAcrossCm, RailHeightCm), 0.f);
                Add(EPart::TrackStop, RunRoot, FVector(FarFace * 100., RailAcrossCm, RailHeightCm), 180.f);

                for (float Travel = Layout.FirstLineMeters; Travel < Layout.LengthMeters - .01f; Travel += CellMeters)
                    Add(EPart::FloorSlot, RunRoot, FVector(Travel * 100., Side * SlotAcross * 100., 0.),
                        0.f, 1.f, RevealCellAt(Travel + .01f));
            }

            if (Layout.bUseSourceRails) continue;
            const float Ahead=Layout.bLookBackMagnets?.16f:MagnetAhead;
            const float Across=Layout.HalfWidthMeters-(Layout.bLookBackMagnets?.025f:0.f);
            const float Height=Layout.bLookBackMagnets?2.02f:MagnetHeight;
            for (float Travel=Layout.FirstLineMeters;Travel<=Layout.LengthMeters+.01f;Travel+=CellMeters)
                Add(EPart::MagnetHolder,RunRoot,FVector((Travel-Ahead)*100.,Side*Across*100.,Height*100.),
                    -Side*90.f,1.f,Travel<=Layout.FirstLineMeters+.01f?INDEX_NONE:RevealCellAt(Travel-(Layout.bLookBackMagnets?.2f:.05f)),Travel);
        }
        return true;
    }

    void FAssembly::ApplyPose(float LineMeters,float JoltMeters,bool bSweepsSeated,int32 RevealedCells,bool bShowWallSkin,
        TConstArrayView<float> MagnetLines)
    {
        auto* Head = MovingHead.Get();
        if (!Head) return;
        Head->SetRelativeLocation(FVector((LineMeters + JoltMeters) * 100., 0., 0.));
        for (const FPart& Part : Parts)
        {
            auto* Mesh = Part.Mesh.Get();
            if (!Mesh) continue;
            const bool bMagnetVisible=Part.Kind!=EPart::MagnetHolder || MagnetLines.IsEmpty() ||
                MagnetLines.ContainsByPredicate([&](float Line){return FMath::IsNearlyEqual(Line,Part.MagnetLine,.01f);});
            const bool bVisible = bMagnetVisible && (Part.RevealCell == INDEX_NONE || Part.RevealCell < RevealedCells)
                && (Part.Kind != EPart::SweepSeated || bSweepsSeated)
                && (Part.Kind != EPart::SweepMoving || !bSweepsSeated)
                && (Part.Kind != EPart::WallSkin || bShowWallSkin);
            if (Mesh->GetVisibleFlag() != bVisible) Mesh->SetVisibility(bVisible);
        }
    }

    void FAssembly::Reset()
    {
        for (const FPart& Part : Parts) Destroy(Part.Mesh.Get());
        Parts.Reset();
        Destroy(C42.Get());
        C42.Reset();
        Destroy(CarriedLamp.Get());
        CarriedLamp.Reset();
        Destroy(Hinge.Get());
        Hinge.Reset();
        Destroy(MovingHead.Get());
        MovingHead.Reset();
    }
}

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Engine.h"
#include "Engine/World.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunRecedeArtTest, "FrontRooms.Run.RecedeArt",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunRecedeArtTest::RunTest(const FString& Parameters)
{
    using namespace run_recede_art;
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Run Recede art test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Run Recede art owner"), Owner)) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->SetWorldLocationAndRotation(FVector(800., 410., -150.), FRotator(0., 90., 0.));
    Root->RegisterComponent();
    const int32 OldPartCount = Owner->GetInstanceComponents().Num();

    FAssembly Art;
    FString Error;
    if (!Art.Build(*Owner, *Root, {}, &Error))
    {
        AddError(Error);
        return false;
    }

    TestTrue(TEXT("The imported assembly is ready"), Art.IsReady());
    TestEqual(TEXT("All authored parts on the 27 to 42 metre run"), Art.GetParts().Num(), 59);
    TestTrue(TEXT("The RN-F hinge is half a metre across the head with the original axis"),
        Art.DoorMount()->GetRelativeLocation().Equals(FVector(0., -50., 0.))
        && Art.DoorMount()->GetRelativeRotation().Equals(FRotator(0., 90., 0.)));
    TestTrue(TEXT("The carried lamp and C42 use the model-defined head anchors"),
        Art.LampMount()->GetRelativeLocation().Equals(FVector(-168., 0., 233.))
        && Art.GoalWindowLightMount()->GetRelativeLocation().Equals(FVector(53., 0., 220.)));

    auto CountVisible = [&Art](EPart Kind)
    {
        int32 Count = 0;
        for (const FPart& Part : Art.GetParts())
            if (Part.Kind == Kind && Part.Mesh.IsValid() && Part.Mesh->GetVisibleFlag()) ++Count;
        return Count;
    };
    TestEqual(TEXT("The fixed track is present before reveal"), CountVisible(EPart::Track), 28);
    TestEqual(TEXT("No reserved floor slots are visible at rest"), CountVisible(EPart::FloorSlot), 0);
    TestEqual(TEXT("Only the magnets at the initial line are visible"), CountVisible(EPart::MagnetHolder), 2);
    TestEqual(TEXT("Only the seated sweep is shown at rest"), CountVisible(EPart::SweepSeated), 1);
    TestEqual(TEXT("The moving sweep starts hidden"), CountVisible(EPart::SweepMoving), 0);

    int32 TerminalRails = 0;
    for (const FPart& Part : Art.GetParts())
    {
        const auto* Component = Part.Mesh.Get();
        if (!TestNotNull(TEXT("Each authored piece is a live static mesh component"), Component)) return false;
        const UStaticMesh* Mesh = Component->GetStaticMesh();
        if (!TestNotNull(TEXT("Each piece uses a baked kit"), Mesh)) return false;
        TestTrue(TEXT("The head and track art leave collision to the route"), Component->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        for (int32 Slot = 0; Slot < Component->GetNumMaterials(); ++Slot)
        {
            const auto* Finish = Component->GetMaterial(Slot);
            TestTrue(TEXT("Each mesh slot uses a baked Unreal surface"),
                Finish && Finish->GetPathName().StartsWith(TEXT("/Game/FrontRooms/UnityImported/Materials/M_")));
        }

        const FVector Location = Component->GetRelativeLocation();
        if (Part.Kind == EPart::Track && FMath::IsNearlyEqual(Location.X, 3908., .05))
        {
            ++TerminalRails;
            FVector Min, Max;
            Component->GetLocalBounds(Min, Max);
            TestTrue(TEXT("The real U-shaped soffit section points along RunRoot and stops at the inner wall face"),
                FMath::IsNearlyEqual(FMath::Abs(Location.Y), 125., .05)
                && FMath::IsNearlyEqual(Location.Z, 290., .05)
                && FMath::IsNearlyEqual(Max.X, 300., .1)
                && FMath::IsNearlyEqual(Min.Z, -6.5, .1)
                && FMath::IsNearlyEqual(Location.X + Max.X * Component->GetRelativeScale3D().X, 4192., .1)
                && !Component->CastShadow);
        }
    }
    TestEqual(TEXT("Both rails have a native terminal cut"), TerminalRails, 2);

    Art.ApplyPose(30.f, -.012f, false, 2, false);
    TestTrue(TEXT("The rotated scene carries the head by the authored line plus its signed jolt"),
        Art.HeadRoot()->GetComponentLocation().Equals(Root->GetComponentTransform().TransformPosition(FVector(2998.8, 0., 0.)), .01));
    TestEqual(TEXT("Two revealed cells show two paired floor slots"), CountVisible(EPart::FloorSlot), 4);
    TestEqual(TEXT("The first and two newly visible magnet pairs"), CountVisible(EPart::MagnetHolder), 6);
    TestEqual(TEXT("Moving uses the relaxed rubber kit"), CountVisible(EPart::SweepMoving), 1);
    TestEqual(TEXT("Moving hides the compressed rubber kit"), CountVisible(EPart::SweepSeated), 0);
    TestEqual(TEXT("The external re-stack body can take over the static wall"), CountVisible(EPart::WallSkin), 0);

    Art.ApplyPose(42.f, 0.f, true, 5, true);
    TestEqual(TEXT("All five reserve cells have paired slots after the final seat"), CountVisible(EPart::FloorSlot), 10);
    TestEqual(TEXT("All magnetic holder pairs are visible at the final seat"), CountVisible(EPart::MagnetHolder), 12);
    TestEqual(TEXT("The static wall returns at rest"), CountVisible(EPart::WallSkin), 1);

    Art.Reset();
    TestFalse(TEXT("Reset clears the ready state"), Art.IsReady());
    TestEqual(TEXT("Reset releases the scene owner's art components"), Owner->GetInstanceComponents().Num(), OldPartCount);
    return true;
}

#endif
