#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6C8.h"
#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresSP6Approach.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6C8.hpp"

#include "Components/BoxComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace C8=frontrooms::migration::sp6_c8;
    using namespace FrontRoomsStructuresSP6C8;

    FVector WorldPoint(C8::Vec3 P) { return FVector(P.z,P.x,P.y)*100.; }

    class FC8Play final : public IAutomationLatentCommand
    {
    public:
        explicit FC8Play(FAutomationTestBase& InTest):Test(InTest),Deadline(FPlatformTime::Seconds()+60.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Cast<AFrontRoomsStructuresSP6DomeWalker>(Player->GetPawn()):nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("C8 native dry walk stopped at source path index %d, feet actor %s."),
                    Index,Walker ? *Walker->GetActorLocation().ToString():TEXT("missing")));
                if (Player && Viewport->Viewport && bWalking) Key(*Player,*Viewport,IE_Released);
                return true;
            }
            if (!Walker || !Viewport->Viewport || !World->GetMapName().EndsWith(TEXT("Structures_SP6_TerrainDry"))) return false;
            auto* Movement=Walker->GetCharacterMovement();
            const FVector Feet=Walker->GetActorLocation()-FVector::UpVector*Walker->GetSimpleCollisionHalfHeight();
            if (Index==0)
            {
                if (!Movement->IsMovingOnGround()) return false;
                int32 Solids=0;
                for (TActorIterator<AActor> It(World);It;++It)
                {
                    TInlineComponentArray<UBoxComponent*> Parts(*It);
                    for (const auto* Part:Parts)
                        if (Part->ComponentHasTag(SolidTag) && Part->IsRegistered()) ++Solids;
                }
                if (!Test.TestEqual(TEXT("Real TerrainDry map owns the full C8 source collision"),Solids,98) ||
                    !Test.TestTrue(TEXT("Walking starts at the original Corridor arrival"),
                        FVector::Dist2D(Feet,WorldPoint(C8::DryPath.front()))<3.)) return true;
                Index=1;
            }
            if(Index==int32(C8::DryPath.size()))
            {
                if(!bSelectingObservation)
                {
                    Key(*Player,*Viewport,IE_Pressed,EKeys::LeftBracket);
                    Key(*Player,*Viewport,IE_Released,EKeys::LeftBracket);
                    bSelectingObservation=true;
                    return false;
                }
                if(Walker->SourceStop()!=10 || !Movement->IsMovingOnGround())return false;
                const auto Original=C8::OriginalStop();
                Test.TestTrue(TEXT("Brackets select source observation 10 without changing the original floor or view"),
                    FVector::Dist2D(Feet,WorldPoint(Original.floor))<4. &&
                    Player->GetControlRotation().Equals(FRotator(-Original.pitch,Original.yaw,0.),.05));
                return true;
            }
            const auto& Target=C8::DryPath[Index];
            const FVector Aim=WorldPoint(Target)-Feet;
            if (Aim.SizeSquared2D()<11.*11.)
            {
                if (bWalking)
                {
                    Key(*Player,*Viewport,IE_Released);
                    bWalking=false;
                }
                Movement->StopMovementImmediately();
                if (!Test.TestTrue(TEXT("Standard pawn feet remain on the original dry deck"),Movement->IsMovingOnGround() &&
                    FMath::Abs(Feet.Z)<8.)) return true;
                ++Index;
                return false;
            }
            Player->SetControlRotation(FRotator(0.,Aim.Rotation().Yaw,0.));
            if (!bWalking)
            {
                Key(*Player,*Viewport,IE_Pressed);
                bWalking=true;
            }
            return false;
        }

    private:
        static void Key(APlayerController& Player,UGameViewportClient& Client,EInputEvent Event,FKey Code=EKeys::W)
        {
            Player.InputKey(FInputKeyEventArgs(Client.Viewport,FInputDeviceId::CreateFromInternalId(0),
                Code,Event,FPlatformTime::Cycles64()));
        }
        FAutomationTestBase& Test;
        const double Deadline;
        int32 Index=0;
        bool bWalking=false;
        bool bSelectingObservation=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6C8Geometry,"FrontRooms.Structures.SP6.C8.Geometry",
    EAutomationTestFlags::EditorContext|EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6C8Geometry::RunTest(const FString&)
{
    using namespace FrontRoomsStructuresSP6C8;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("C8 geometry source test world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("C8 source root owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner);
    Root->SetMobility(EComponentMobility::Static);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    FParts Room;
    if (!TestTrue(TEXT("Mount C8 on the same source Corridor side"),FrontRoomsStructuresSP6Approach::Mount(*Owner,*Root)) ||
        !TestTrue(TEXT("The entire original C8 geometry and fittings mount from authored source"),Mount(*Owner,*Root,Room)))
    {
        if (!Room.Error.IsEmpty()) AddError(Room.Error);
        return false;
    }
    if (!TestEqual(TEXT("98 actual source-shaped query colliders"),Room.Solids.Num(),98) ||
        !TestEqual(TEXT("12 original braced flanges and 12 real saddles"),Room.Fittings.Num(),24) ||
        !TestTrue(TEXT("Source surfaces retain all four opaque materials and 15,188 authored triangles"),
            Room.Draw.IsValid() && Room.Draw->GetDynamicMesh()->GetTriangleCount()==15188 &&
            Room.Draw->GetNumMaterials()==4 && Room.Draw->GetMaterial(0)->GetFName()==TEXT("M_Prop_AccessFloor") &&
            Room.Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision)) return false;

    int32 RailColliders=0,Flanges=0,Saddles=0;
    for (const auto& Part:Room.Solids)
        if (Part.IsValid() && Part->GetUnscaledBoxExtent().Equals(FVector(35.,2.5,53.5),.04)) ++RailColliders;
    for (const auto& Part:Room.Fittings)
        if (Part.IsValid() && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision)
        {
            if (Part->GetStaticMesh()->GetFName()==TEXT("Kit_RailPost_BaseFlange_Kit_RailPost_BaseFlange_LOD0")) ++Flanges;
            else if (Part->GetStaticMesh()->GetFName()==TEXT("Kit_RailBracket_PostTop_Kit_RailBracket_PostTop_LOD0")) ++Saddles;
        }
    bool bGood=TestTrue(TEXT("The three actual access holes use twelve 1.07m guard boxes and authored shared-corner render fittings"),
        RailColliders==12 && Flanges==12 && Saddles==12);
    const auto Floor=[&](const TCHAR* Label,C8::Vec3 Position,float Expected)
    {
        FHitResult Hit;
        const FVector P=WorldPoint(Position);
        const bool bHit=World->LineTraceSingleByChannel(Hit,P+FVector(0.,0.,8.),P-FVector(0.,0.,260.),ECC_Pawn);
        return TestTrue(Label,bHit && Hit.GetActor()==Owner && FMath::IsNearlyEqual(Hit.ImpactPoint.Z,100.*Expected,.09));
    };
    for (auto Point:C8::OpenPanels)
        bGood&=Floor(TEXT("Each missing panel opens all the way to the authored basin slab 1.8m below"),Point,-1.8f);
    bGood&=Floor(TEXT("The source observation has genuine access-panel support"),C8::OriginalFeet,0.f);
    bGood&=Floor(TEXT("The source upper shore stair is still above the source water datum"),{11.45f,0.f,0.f},-.325f);
    bGood&=Floor(TEXT("The source lower stair remains built and has its original below-water classification"),{12.65f,0.f,0.f},-.925f);

    FHitResult Through;
    bGood&=TestFalse(TEXT("A chamber entrance trace through the centre of the original Corridor arch is unobstructed"),
        World->LineTraceSingleByChannel(Through,FVector(-126.,550.,110.),FVector(-126.,655.,110.),ECC_Pawn));
    return bGood;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6C8Play,"FrontRooms.Structures.SP6.C8.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6C8Play::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FC8Play(*this));
    return true;
}
#endif
