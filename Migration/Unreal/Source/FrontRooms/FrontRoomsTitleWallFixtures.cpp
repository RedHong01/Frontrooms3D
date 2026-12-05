#include "FrontRoomsTitleWallFixtures.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsTitleVignetteArt.h"
#include "../../../UnrealCore/FrontRoomsTitleWallFixturePlan.hpp"

namespace FrontRoomsTitleWallFixtures
{
    namespace Visuals = FrontRoomsWallFixtureVisuals;
    namespace Source = frontrooms::title_wall_fixtures;
    using frontrooms::wallfixture::FixtureClass;

    namespace
    {
        void BuildLocal(Visuals::FChunk& Set, AActor& Owner, USceneComponent& Root, int32 Seed,
            bool bOffice, UMaterialInterface& Wall)
        {
            const auto Faces = Source::StreamFaces(bOffice);
            const auto Fixtures = frontrooms::wallfixture::PlanLocal(Seed, Faces,
                bOffice ? FixtureClass::StreamOffice : FixtureClass::StreamLobby);
            Visuals::Build(Set, Owner, Root, FIntPoint(Seed, 0),
                TConstArrayView<frontrooms::wallfixture::WallFace>(Faces.data(), static_cast<int32>(Faces.size())),
                TConstArrayView<frontrooms::wallfixture::Fixture>(Fixtures.data(), static_cast<int32>(Fixtures.size())),
                0, &Wall, &Wall);
        }

        bool HasExportedWallPlates(const FrontRoomsTitleVignetteArt::FInstance& Art)
        {
            for (const auto& Part : Art.Parts)
            {
                const auto* Component = Cast<UStaticMeshComponent>(Part.Get());
                const UStaticMesh* Mesh = Component ? Component->GetStaticMesh().Get() : nullptr;
                if (!Mesh) continue;
                const FString Name = Mesh->GetName();
                if (Name.StartsWith(TEXT("Kit_Outlet")) || Name.StartsWith(TEXT("Kit_Switch")) ||
                    Name.StartsWith(TEXT("Kit_JackPhone")) || Name.StartsWith(TEXT("Kit_JackData")) ||
                    Name.StartsWith(TEXT("Kit_JackBNC")))
                    return true;
            }
            return false;
        }
    }

    void FSlot::Build(AActor& Owner, USceneComponent& Root, int32 InitialSequence, UMaterialInterface& Wall)
    {
        // Unity builds the Lobby fixtures once per physical stream slot and moves them with that slot on recycling.
        BuildLocal(Lobby, Owner, Root, Source::LocalSeed(InitialSequence), false, Wall);
    }

    void FSlot::Refresh(AActor& Owner, USceneComponent& Root, const FrontRoomsTitleVignetteArt::FInstance& Art,
        bool bOfficeVignette, bool bVisible, FVector Eye, float LodBias, bool bHoldDetail)
    {
        const bool bShowLobby = bVisible && !Art.bHasVignette;
        Visuals::Refresh(Lobby, Eye, 76.f, LodBias, [bShowLobby](int32) { return !bShowLobby; }, nullptr, bHoldDetail);
        if (!bOfficeVignette || !Art.bHasVignette)
        {
            if (bOfficeAttached) Visuals::Reset(Office);
            bOfficeAttached = false;
            return;
        }
        if (!bOfficeAttached)
        {
            bOfficeAttached = true;
            if (Art.Wall && !HasExportedWallPlates(Art))
            {
                // Unity attaches a single Office bank vignette with its family-derived seed, independent of stream slots.
                const auto Family = frontrooms::migration::TitleFamily::Office;
                BuildLocal(Office, Owner, Root, Source::LocalSeed(static_cast<int32>(Family)), true, *Art.Wall);
            }
        }
        Visuals::Refresh(Office, Eye, 76.f, LodBias, [bVisible](int32) { return !bVisible; }, nullptr, bHoldDetail);
    }

    void FSlot::Reset()
    {
        Visuals::Reset(Lobby);
        Visuals::Reset(Office);
        bOfficeAttached = false;
    }
}
