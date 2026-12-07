#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP4BladeField.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP4Blades.hpp"
#include "Components/BoxComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP4BladeFieldTest,"FrontRooms.Structures.SP4.BladeField",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP4BladeFieldTest::RunTest(const FString&)
{
    namespace Source=frontrooms::structures::sp4;
    auto* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Blade field physics world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    auto* Owner=World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Blade field actor"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(1500.,-250.,55.);
    Root->SetWorldLocation(Origin);
    const auto Cm=[](Source::V V){return FVector(V.z,V.x,V.y)*100.;};
    FrontRoomsStructuresSP4::FBladeField Field;
    if (!TestTrue(TEXT("Authored E5b meshes and physical prisms mount"),
        FrontRoomsStructuresSP4::MountBladeField(*Owner,*Root,Field)))
    {
        AddError(Field.Error);
        return false;
    }
    TestEqual(TEXT("Native source mesh instance count"),Field.ScreenCount,26);
    TestEqual(TEXT("Original one blocking prism each"),Field.ColliderCount,26);
    TestEqual(TEXT("Three authored mesh batches plus one collider per placement"),Field.Parts.Num(),29);
    Source::BuildBlades([&](Source::Blade Blade)
    {
        const auto Point=Cm(Blade.foot);
        const auto Pose=Source::BladeBody(Blade);
        const FString Name(UTF8_TO_TCHAR(Source::BladeAssets[Blade.asset]));
        int32 MeshMatches=0, BoxMatches=0;
        for (const auto& Ref:Field.Parts)
        {
            if (const auto* Box=Cast<UBoxComponent>(Ref.Get()))
            {
                if (Box->GetRelativeLocation().Equals(Cm(Pose.center),.02) &&
                    Box->GetUnscaledBoxExtent().Equals(Cm(Pose.size)*.5,.02) &&
                    Box->GetRelativeRotation().Quaternion().Equals(FRotationMatrix::MakeFromXZ(Cm(Pose.forward),Cm(Pose.up)).ToQuat(),.001))
                    ++BoxMatches;
            }
            if (const auto* Batch=Cast<UInstancedStaticMeshComponent>(Ref.Get()); Batch && Batch->GetStaticMesh() &&
                Batch->GetStaticMesh()->GetName().StartsWith(Name))
            {
                for (int32 I=0;I<Batch->GetInstanceCount();++I)
                {
                    FTransform Instance;
                    if (Batch->GetInstanceTransform(I,Instance,false) && Instance.GetLocation().Equals(Point,.02) &&
                        Instance.Rotator().Equals(FRotator(0.,Blade.yaw,0.),.01)) ++MeshMatches;
                }
                TestTrue(TEXT("Imported panel has native draw only and one separate body"),
                    Batch->GetCollisionEnabled()==ECollisionEnabled::NoCollision);
            }
        }
        TestEqual(TEXT("Unique authored kit and yaw"),MeshMatches,1);
        TestEqual(TEXT("Exactly one original 60 mm blade body"),BoxMatches,1);
    });
    Field.Reset(*Owner);
    return TestTrue(TEXT("The optional field unloads without leaving model or collision state"),
        Field.Parts.IsEmpty() && Field.ScreenCount==0 && Field.ColliderCount==0);
}

#endif
