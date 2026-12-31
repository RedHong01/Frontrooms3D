#include "FrontRoomsStairRescueSign.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Containers/Ticker.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsSafetyPlacardArt.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    template <typename Component>
    Component* Attach(AActor& Owner, USceneComponent& Parent, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        auto* Part = NewObject<Component>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Part->SetCanEverAffectNavigation(false);
        Part->SetLightingChannels(false, true, false);
        Parts.Add(Part);
        return Part;
    }

    UE::Geometry::FDynamicMesh3 MakeFace()
    {
        using namespace UE::Geometry;
        constexpr double HalfWidth = 46.99 * .5, HalfHeight = 16.51 * .5;
        FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto& Normals = *Mesh.Attributes()->PrimaryNormals();
        auto& UV = *Mesh.Attributes()->PrimaryUV();
        const auto Sheet = [&](double X, double Share)
        {
            const int32 First = Mesh.VertexCount();
            for (const FVector2f Texel : {FVector2f(0.f, 0.f), FVector2f(1.f, 0.f),
                                          FVector2f(1.f, 1.f), FVector2f(0.f, 1.f)})
            {
                Mesh.AppendVertex(FVector3d(X, (1. - 2. * Texel.X) * HalfWidth * Share, (1. - 2. * Texel.Y) * HalfHeight * Share));
                Normals.AppendElement(FVector3f(1.f, 0.f, 0.f));
                UV.AppendElement(Texel);
            }
            for (const FIndex3i Triangle : {FIndex3i(First, First + 2, First + 1), FIndex3i(First, First + 3, First + 2)})
            {
                const int32 Index = Mesh.AppendTriangle(Triangle);
                Normals.SetTriangle(Index, Triangle);
                UV.SetTriangle(Index, Triangle);
            }
        };
        Sheet(0., 1.);
        // Lumen lays its cards round a mesh's bounds and misses a sheet that is their far side: the print was black in
        // bounced light. A scrap of it inside the case gives the sheet its depth.
        Sheet(-1., .02);
        return Mesh;
    }
}

void FrontRoomsStairRescueSign::Mount(AActor& Owner, USceneComponent& Root, UStaticMesh& Cube,
    TConstArrayView<FVector> WallBases, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    using FrontRoomsSafetyPlacardArt::StairRescue::Load;
    // Unity FrontRoomsStairKit and StairShell.BuildSigns, converted to centimetres.
    constexpr double Width = 49.53, Height = 19.05, Depth = 5.715;
    constexpr double Rim = 1.27, Lip = .2;
    constexpr double CentreHeight = 152.4 + (35.56 * .5) + 5.08 + (Height * .5);
    auto* Enamel = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Stair_SignBox.M_Stair_SignBox"));
    FString Language = FrontRoomsPhoneText::Language();
    auto* Print = Load(Language);
    TArray<TWeakObjectPtr<UDynamicMeshComponent>, TInlineAllocator<2>> Faces;
    for (const FVector& WallBase : WallBases)
    {
        const FVector MountPoint = WallBase + FVector(0., 0., CentreHeight);
        const auto AddCase = [&](FVector Offset, FVector Size)
        {
            auto* Box = Attach<UStaticMeshComponent>(Owner, Root, Parts);
            Box->SetStaticMesh(&Cube);
            if (Enamel) Box->SetMaterial(0, Enamel);
            Box->SetRelativeLocation(MountPoint + Offset);
            Box->SetRelativeScale3D(Size / 100.);
            Box->RegisterComponent();
        };
        AddCase({(Depth - Lip) * .5, 0., 0.}, {Depth - Lip, Width, Height});
        for (const double Side : {-1., 1.})
        {
            AddCase({Depth - Lip * .5, 0., Side * (Height - Rim) * .5}, {Lip, Width, Rim});
            AddCase({Depth - Lip * .5, Side * (Width - Rim) * .5, 0.}, {Lip, Rim, Height - 2. * Rim});
        }

        auto* Face = Attach<UDynamicMeshComponent>(Owner, Root, Parts);
        Face->ComponentTags.Add(TEXT("FrontRooms.Stair.RescueFace"));
        Face->SetRelativeLocation(MountPoint + FVector(Depth - .12, 0., 0.));
        Face->SetMesh(MakeFace());
        Face->SetMaterial(0, Print);
        Face->SetMeshDrawPath(EDynamicMeshDrawPath::StaticDraw);
        Face->SetCastShadow(false);
        Face->RegisterComponent();
        Faces.Add(Face);
    }

    // The signs switch language in Settings even while the stair world is paused.
    FTSTicker::GetCoreTicker().AddTicker(FTickerDelegate::CreateLambda(
        [Faces = MoveTemp(Faces), Language = MoveTemp(Language)](float) mutable
        {
            Faces.RemoveAll([](const auto& Face) { return !Face.IsValid() || !Face->IsRegistered(); });
            if (Faces.IsEmpty()) return false;
            FString Current = FrontRoomsPhoneText::Language();
            if (Current != Language)
            {
                Language = MoveTemp(Current);
                auto* Localized = Load(Language);
                for (const auto& Face : Faces) Face->SetMaterial(0, Localized);
            }
            return true;
        }), .1f);
}
