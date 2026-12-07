#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6Casbah.h"
#include "FrontRoomsStructuresSP6Approach.h"
#include "FrontRoomsStructuresSP6DomeMode.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6Casbah.hpp"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Casbah=frontrooms::migration::sp6_casbah;
    using namespace FrontRoomsStructuresSP6Casbah;
    FVector ToWorld(Casbah::Vec3 Point) { return FVector(Point.z,Point.x,Point.y)*100.; }

    constexpr auto AllDryLandings()
    {
        std::array<Casbah::Waypoint,Casbah::DryPath.size()+2*(Casbah::BlockBDryPath.size()-1)> Path{};
        size_t Dest=0;
        for (const auto& Point:Casbah::DryPath)
        {
            Path[Dest++]=Point;
            if (&Point!=&Casbah::DryPath[6]) continue;
            // Exercise the source branch A -> B, then retrace its actual ramp to A before leaving for C.
            for (size_t I=1;I<Casbah::BlockBDryPath.size();++I) Path[Dest++]=Casbah::BlockBDryPath[I];
            for (size_t I=Casbah::BlockBDryPath.size()-1;I>0;--I) Path[Dest++]=Casbah::BlockBDryPath[I-1];
        }
        return Path;
    }

    constexpr auto CoveredDryPath=AllDryLandings();

    class FCasbahWalk final : public IAutomationLatentCommand
    {
    public:
        explicit FCasbahWalk(FAutomationTestBase& InTest):Test(InTest),Deadline(FPlatformTime::Seconds()+90.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsStructuresSP6DomeWalker>(Player->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Casbah walk stopped approaching %hs, pawn feet %s"),
                    Target<int32(CoveredDryPath.size())?CoveredDryPath[Target].name:"source observation cycling",
                    Walker?*Walker->GetActorLocation().ToString():TEXT("walker unavailable")));
                if (Player && Viewport->Viewport && bForward) Key(*Player,*Viewport,IE_Released);
                return true;
            }
            if (!Walker || !Viewport->Viewport || !World->GetMapName().EndsWith(TEXT("Structures_SP6_TerrainDry"))) return false;
            auto* Movement=Walker->GetCharacterMovement();
            if (!Movement->IsMovingOnGround() && Target==0) return false;
            const FVector Feet=Walker->GetActorLocation()-FVector::UpVector*Walker->GetSimpleCollisionHalfHeight();
            if (Target==0)
            {
                int32 Mounted=0;
                for (TActorIterator<AActor> It(World);It;++It)
                {
                    TInlineComponentArray<UBoxComponent*> Parts(*It);
                    for (const auto* Part:Parts)
                        if (Part->IsRegistered() && Part->ComponentHasTag(SolidTag)) ++Mounted;
                }
                if (!Test.TestEqual(TEXT("Normal TerrainDry mode mounted the 88 original Casbah shape components"),Mounted,88) ||
                    !Test.TestTrue(TEXT("The real Walker starts at the original corridor arrival before turning to Casbah"),
                        FVector::Dist2D(Feet,ToWorld(CoveredDryPath.front().foot))<3.)) return true;
                Target=1;
            }

            if (Target==int32(CoveredDryPath.size()))
            {
                constexpr int32 Expected[]={0,10,9,10};
                if (Walker->SourceStop()!=Expected[Observation] || !Movement->IsMovingOnGround()) return false;
                if (Observation==2)
                {
                    const auto Original=Casbah::OriginalStop();
                    if (!Test.TestTrue(TEXT("Source observation 9 uses the original Casbah foothold and aim"),
                        FVector::Dist2D(Feet,ToWorld(Original.floor))<4. &&
                        Player->GetControlRotation().Equals(FRotator(-Original.pitch,Original.yaw,0.),.05))) return true;
                }
                if (Observation==3) return true;
                const auto Button=Observation<2?EKeys::LeftBracket:EKeys::RightBracket;
                Key(*Player,*Viewport,IE_Pressed,Button);
                Key(*Player,*Viewport,IE_Released,Button);
                ++Observation;
                return false;
            }
            const auto& Next=CoveredDryPath[Target];
            const FVector Aim=ToWorld(Next.foot)-Feet;
            if (Aim.SizeSquared2D()<16.*16.)
            {
                if (bForward)
                {
                    Key(*Player,*Viewport,IE_Released);
                    bForward=false;
                }
                if (!Movement->IsMovingOnGround()) return false;
                Movement->StopMovementImmediately();
                if (!Test.TestTrue(FString::Printf(TEXT("Standard pawn walked to %hs on dry source support at %.2fcm"),Next.name,Feet.Z),
                    Feet.Z>Casbah::WaterDatum*100.f && FMath::Abs(Aim.Z)<12.)) return true;
                ++Target;
                return false;
            }
            Player->SetControlRotation(FRotator(0.,Aim.Rotation().Yaw,0.));
            if (!bForward)
            {
                Key(*Player,*Viewport,IE_Pressed);
                bForward=true;
            }
            return false;
        }

    private:
        static void Key(APlayerController& Player,UGameViewportClient& Client,EInputEvent Event,FKey Button=EKeys::W)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),
                Button,Event,FPlatformTime::Cycles64()));
        }
        FAutomationTestBase& Test;
        const double Deadline;
        int32 Target=0;
        int32 Observation=0;
        bool bForward=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6CasbahGeometry,"FrontRooms.Structures.SP6.Casbah.Geometry",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6CasbahGeometry::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresSP6Casbah;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Casbah collision test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("SP6 Casbah root owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Root->SetMobility(EComponentMobility::Static);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FParts Room;
    if (!TestTrue(TEXT("Mount the reused original Beach approach"),FrontRoomsStructuresSP6Approach::Mount(*Owner,*Root)) ||
        !TestTrue(TEXT("All original Casbah shapes and materials mount"),Mount(*Owner,*Root,Room)))
    {
        if (!Room.Error.IsEmpty()) AddError(Room.Error);
        return false;
    }
    bool bGood=TestEqual(TEXT("The actual original Casbah collision records are used exactly once"),Room.Solids.Num(),88);
    bGood&=TestTrue(TEXT("The render mesh keeps its three original surface materials, 10,046 triangles and no duplicate collision"),
        Room.Draw.IsValid() && Room.Draw->GetNumMaterials()==3 &&
        Room.Draw->GetMaterial(0)->GetFName()==TEXT("M_Prop_PoolTile_Field108Mesh") &&
        Room.Draw->GetMaterial(1)->GetFName()==TEXT("M_Prop_PoolTile_FieldMesh") &&
        Room.Draw->GetMaterial(2)->GetFName()==TEXT("M_Prop_PoolTile_Nosing") &&
        Room.Draw->GetDynamicMesh()->GetTriangleCount()==10046 &&
        Room.Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
    const auto Floor=[&](const TCHAR* Label,Casbah::Vec3 Position,float Expected)
    {
        FHitResult Hit;
        const FVector P=ToWorld(Position);
        const bool bHit=World->LineTraceSingleByChannel(Hit,P+FVector(0.,0.,15.),P-FVector(0.,0.,240.),ECC_Pawn);
        return TestTrue(Label,bHit && Hit.GetActor()==Owner && FMath::IsNearlyEqual(Hit.ImpactPoint.Z,100.*Expected,.1));
    };
    bGood&=Floor(TEXT("A and Beach terrace meet at the original height"),{-1.5f,1.2f,15.75f},1.2f);
    bGood&=Floor(TEXT("B can be reached by the original stair without entering the basin"),{-5.55f,0.f,19.5f},0.f);
    bGood&=Floor(TEXT("Original stop 9 sits on block C at 2.40 m"),Casbah::OriginalFeet,2.4f);
    bGood&=Floor(TEXT("The original descending flight connects to block D at .60 m"),{-16.1f,.6f,13.2f},.6f);
    bGood&=Floor(TEXT("The original D–E guarded bridge is suspended at +1.20 m"),{-13.2f,1.2f,7.5f},1.2f);
    bGood&=Floor(TEXT("The basin still has its original deep structural slab"),{-8.f,-.05f,8.f},-1.2f);

    FHitResult Hit;
    bGood&=TestFalse(TEXT("Beach west arch remains open at the original 1.8 m entrance"),
        World->LineTraceSingleByChannel(Hit,ToWorld({.65f,2.2f,15.9f}),ToWorld({-.65f,2.2f,15.9f}),ECC_Pawn));
    bGood&=TestTrue(TEXT("The wall immediately beside the Beach west arch continues to block passage"),
        World->LineTraceSingleByChannel(Hit,ToWorld({.65f,2.2f,14.f}),ToWorld({-.65f,2.2f,14.f}),ECC_Pawn));
    bGood&=TestFalse(TEXT("The real north arch from B remains open toward the intermittent stepping stones"),
        World->LineTraceSingleByChannel(Hit,ToWorld({-4.5f,1.65f,20.65f}),ToWorld({-4.5f,1.65f,21.4f}),ECC_Pawn));
    return bGood;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6CasbahPlay,"FrontRooms.Structures.SP6.Casbah.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6CasbahPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FCasbahWalk(*this));
    return true;
}

#endif
