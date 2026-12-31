#include "FrontRoomsProceduralWallFixtures.h"
#include "Components/SceneComponent.h"
#include "GameFramework/Actor.h"
#include "FrontRoomsModuleCatalog.h"
#include "FrontRoomsOfficeDressingRuntime.h"

namespace wf = frontrooms::wallfixture;
namespace visuals = FrontRoomsWallFixtureVisuals;

void FFrontRoomsWallDevices::Build(AActor& Owner, USceneComponent& Parent, FVector Offset, FIntPoint Coordinate, int32 Seed,
    const frontrooms::migration::ChunkSnapshot& Data, frontrooms::migration::MapGenerator& Generator,
    frontrooms::migration::CellRect Start, const FFrontRoomsModuleCatalog& Catalog,
    const std::vector<wf::KeepOut>& KeepOut, TConstArrayView<FFrontRoomsOfficeFixtureEvent> Office, UMaterialInterface* Lobby, UMaterialInterface* OfficeWall,
    TFunctionRef<bool(const wf::Fixture&)> HiddenByNeighbour)
{
    auto Rules = wf::ReadChunkRules(Data, Generator, [&](const std::string& Name) -> std::optional<wf::KitExtent>
    {
        const auto* Kit = Catalog.PropKits.Find(UTF8_TO_TCHAR(Name.c_str()));
        if (!Kit || !Kit->Footprint.bIsValid) return {};
        return wf::KitExtent{float(Kit->Footprint.Min.X),float(Kit->Footprint.Min.Y),
            float(Kit->Footprint.Max.X),float(Kit->Footprint.Max.Y),Kit->Height};
    });
    Rules.keepOut.insert(Rules.keepOut.end(), KeepOut.begin(), KeepOut.end());
    Fixtures = wf::Plan(Seed, Faces, Data, Start, Rules.themes, Rules.dressed, Rules.keepOut);
    const int32 PlannedCount = int32(Fixtures.size());
    auto* Anchor = NewObject<USceneComponent>(&Owner, NAME_None, RF_Transient);
    Owner.AddInstanceComponent(Anchor);
    Anchor->SetupAttachment(&Parent);
    Anchor->SetMobility(EComponentMobility::Movable);
    Anchor->SetRelativeLocation(Offset);
    Anchor->RegisterComponent();
    Root = Anchor;
    const auto SourcePoint = [](FVector P) { return wf::Point{float(P.Y*.01),float(P.Z*.01),float(P.X*.01)}; };
    TArray<FBox> KeepOuts, Occluders;
    for (const auto& K : Rules.keepOut)
        KeepOuts.Emplace(FVector(K.minZ,K.minX,K.y0)*100., FVector(K.maxZ,K.maxX,K.y1)*100.);
    const auto FaceView = MakeArrayView(Faces.data(), int32(Faces.size()));
    for (const auto& Event : Office)
    {
        using EKind = FFrontRoomsOfficeFixtureEvent::EKind;
        if (Event.Kind == EKind::Obstacle) Occluders.Add(Event.Box);
        else if (Event.Kind == EKind::Desk)
            wf::EnsureReceptacleNear(Seed, Faces, Fixtures, Rules.keepOut, SourcePoint(Event.Position), [&](const wf::Fixture& F)
            {
                if (F.cls == wf::FixtureClass::Floor) return false;
                const FBox Volume = visuals::LocalOcclusionBounds(F, FaceView);
                for (const auto& O : Occluders) if (O.Intersect(Volume)) return true;
                if (F.face >= 0 && Faces[F.face].foreign)
                    for (int32 K=0; K<KeepOuts.Num(); ++K)
                        if (KeepOuts[K].Intersect(Volume) && wf::InFront(Rules.keepOut[K],F.position,F.normal)) return true;
                return HiddenByNeighbour(F);
            });
        else
        {
            wf::Fixture F;
            F.kit=wf::FixtureKit::FloorBox;
            F.position=SourcePoint(Event.Position);
            F.normal={float(Event.Forward.Y),float(Event.Forward.Z),float(Event.Forward.X)};
            F.plate=wf::Finish::Stainless;
            F.cls=wf::FixtureClass::Floor;
            Fixtures.push_back(F);
        }
    }
    ExtraCount=int32(Fixtures.size())-PlannedCount;
    visuals::Build(Visuals,Owner,*Anchor,Coordinate,FaceView,MakeArrayView(Fixtures.data(),int32(Fixtures.size())),ExtraCount,Lobby,OfficeWall);
    visuals::SetObstacles(Visuals,KeepOuts,Occluders);
    Hidden.Init(false,int32(Fixtures.size()));
}

void FFrontRoomsWallDevices::Reset(AActor& Owner)
{
    visuals::Reset(Visuals);
    if (auto* Anchor = Root.Get())
    {
        Owner.RemoveInstanceComponent(Anchor);
        Anchor->DestroyComponent();
    }
    Root.Reset();
}
