#include "FrontRoomsRunStudyEntrance.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Actor.h"
#include "../../../UnrealCore/FrontRoomsRunStudyEntrance.hpp"

namespace FrontRoomsRunStudyEntrance
{
    namespace
    {
        namespace Source=frontrooms::migration::run_study::entrance;

        FVector Native(Source::Point Point) { return FVector(Point.along,Point.across,Point.up)*100.; }

        UMaterialInterface* Surface(const TCHAR* Name)
        {
            const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"),Name,Name);
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
        }

        template<class T>
        T& Attach(AActor& Owner,USceneComponent& Parent,FVector At,const TCHAR* Label)
        {
            auto& Component=*NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),FName(Label)));
            Owner.AddInstanceComponent(&Component);
            Component.SetupAttachment(&Parent);
            Component.SetMobility(EComponentMobility::Movable);
            Component.SetRelativeLocation(At);
            return Component;
        }
    }

    bool FState::Build(AActor& Owner,USceneComponent& Root,UStaticMesh& Cube,bool bDoor)
    {
        auto* Paper=Surface(TEXT("L0_Wallpaper"));
        auto* Upper=Surface(TEXT("RunB_BlockUpper"));
        auto* Lower=Surface(TEXT("RunB_BlockLower"));
        auto* Cove=Surface(TEXT("RunB_Cove"));
        auto* Bronze=Surface(TEXT("Prop_SteelBrown"));
        auto* Enamel=Surface(TEXT("Door_Enamel"));
        auto* Glass=Surface(TEXT("Glass_Window"));
        auto* Steel=Surface(TEXT("Prop_StainlessSatin"));
        if (!Paper || !Upper || !Lower || !Cove || !Bronze || !Enamel || !Glass || !Steel) return false;

        const auto RenderBox=[&](TArray<FPart>& Group,USceneComponent& Parent,const Source::Box& Box,
            UMaterialInterface& Material,const TCHAR* Name,bool bSolid=false)
        {
            const FVector Min=Native(Box.min),Max=Native(Box.max);
            auto& Draw=Attach<UStaticMeshComponent>(Owner,Parent,(Min+Max)*.5,Name);
            Draw.SetStaticMesh(&Cube);
            Draw.SetMaterial(0,&Material);
            Draw.SetRelativeScale3D((Max-Min)/100.);
            Draw.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Draw.SetGenerateOverlapEvents(false);
            Draw.RegisterComponent();
            Group.Add({&Draw,bSolid});
            return &Draw;
        };
        for (const bool bRunDoor : {false,true})
        {
            auto& Group=bRunDoor?DoorParts:ArchParts;
            const TCHAR* Label=bRunDoor?TEXT("SP7EntranceDoorWall"):TEXT("SP7EntranceArchWall");
            for (const auto& Face : Source::Wall(bRunDoor,-.08f,0.f)) RenderBox(Group,Root,Face,*Paper,Label,true);
            for (const auto& Face : Source::Wall(bRunDoor,0.f,.08f)) RenderBox(Group,Root,Face,*Upper,Label,true);
            const float Edge=Source::Aperture(bRunDoor).halfWidth+(bRunDoor?.06f:0.f);
            for (const bool bLeft : {false,true})
            {
                const float Lo=bLeft?-1.42f:Edge,Hi=bLeft?-Edge:1.42f;
                RenderBox(Group,Root,{{.081f,Lo,0.f},{.083f,Hi,1.20f}},*Lower,TEXT("SP7EntranceLower"));
                RenderBox(Group,Root,{{.083f,Lo,0.f},{.086f,Hi,.102f}},*Cove,TEXT("SP7EntranceCove"));
            }
        }
        for (const auto& Part : Source::Casing) RenderBox(DoorParts,Root,Part,*Bronze,TEXT("SP7EntranceCasing"));
        auto& DoorHinge=Attach<USceneComponent>(Owner,Root,Native(Source::Hinge),TEXT("SP7EntranceHinge"));
        DoorHinge.RegisterComponent();
        Hinge=&DoorHinge;

        const FVector Min=Native(Source::LeafCollision.min),Max=Native(Source::LeafCollision.max);
        auto& LeafCollision=Attach<UBoxComponent>(Owner,DoorHinge,(Min+Max)*.5,TEXT("SP7EntranceLeafCollision"));
        LeafCollision.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        LeafCollision.SetBoxExtent((Max-Min)*.5);
        LeafCollision.SetGenerateOverlapEvents(false);
        LeafCollision.RegisterComponent();
        Leaf=&LeafCollision;

        for (const auto& Piece : Source::LeafPieces)
            RenderBox(DoorParts,DoorHinge,Piece,*Enamel,TEXT("SP7EntranceLeafPanel"));
        RenderBox(DoorParts,DoorHinge,Source::Lite,*Glass,TEXT("SP7EntranceF5Glass"))->SetCastShadow(false);
        RenderBox(DoorParts,DoorHinge,Source::PanicBar,*Steel,TEXT("SP7EntrancePushBar"));
        RenderBox(DoorParts,DoorHinge,Source::Lever,*Steel,TEXT("SP7EntranceLever"));

        Select(bDoor);
        return true;
    }

    void FState::Select(bool bDoor)
    {
        const auto Show=[](const TArray<FPart>& Parts,bool bVisible)
        {
            for (const auto& Part : Parts)
                if (auto* Component=Part.Component.Get())
                {
                    Component->SetVisibility(bVisible);
                    Component->SetCollisionProfileName(bVisible && Part.bSolid?
                        UCollisionProfile::BlockAll_ProfileName:UCollisionProfile::NoCollision_ProfileName);
                }
        };
        bDoorActive=bDoor;
        Close();
        Show(ArchParts,!bDoor);
        Show(DoorParts,bDoor);
        if (auto* Shape=Leaf.Get())
            Shape->SetCollisionProfileName(bDoor?UCollisionProfile::BlockAllDynamic_ProfileName:UCollisionProfile::NoCollision_ProfileName);
    }

    void FState::Close()
    {
        bOpen=false;
        if (auto* Pivot=Hinge.Get()) Pivot->SetRelativeRotation(FRotator::ZeroRotator);
    }

    bool FState::Use(UPrimitiveComponent* Hit)
    {
        if (!bDoorActive || !Hit || Hit!=Leaf.Get() || !Hinge.IsValid()) return false;
        bOpen=!bOpen;
        Hinge->SetRelativeRotation(FRotator(0.,bOpen?Source::OpenYaw:0.f,0.));
        return true;
    }
}
