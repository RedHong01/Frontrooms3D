#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsStructuresSP3.h"
#include "FrontRoomsStructuresSP3Spiral.hpp"
#include "Components/DynamicMeshComponent.h"
#include "Components/SceneComponent.h"
#include "Engine/Engine.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    namespace Source = frontrooms::migration::structures_sp3;
    namespace Spiral = Source::spiral;
    FVector FromUnity(Source::Point P) { return FVector(P.z,P.x,P.y); }

    TOptional<double> WalkHeight(const Spiral::Plan& Plan, Source::Point At)
    {
        for (const auto& Quad : Plan.walk)
        {
            const auto A=Quad[0];
            for (int32 Index=1;Index<=2;++Index)
            {
                const auto B=Quad[Index]-A, C=Quad[Index+1]-A, P=At-A;
                const double Denominator=B.x*C.z-B.z*C.x;
                const double U=(P.x*C.z-P.z*C.x)/Denominator;
                const double V=(B.x*P.z-B.z*P.x)/Denominator;
                if (U>=-1.e-6 && V>=-1.e-6 && U+V<=1.+1.e-6)
                    return A.y+U*B.y+V*C.y;
            }
        }
        return {};
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3SpiralTest, "FrontRooms.Structures.SP3.Spiral",
    EAutomationTestFlags_ApplicationContextMask | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP3SpiralTest::RunTest(const FString& Parameters)
{
    FString OraclePath,Raw;
    if (!TestTrue(TEXT("Pass the original Unity reference via -Sp3Oracle"),
        FParse::Value(FCommandLine::Get(),TEXT("Sp3Oracle="),OraclePath) &&
        FFileHelper::LoadFileToString(Raw,*OraclePath))) return false;
    TSharedPtr<FJsonObject> Oracle;
    if (!TestTrue(TEXT("Original pinned SP3 stops"),
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Raw),Oracle) && Oracle &&
        Oracle->GetStringField(TEXT("sourceCommit"))==TEXT("5835662609ebb839afa85991ed8c54ed3c0c53c1") &&
        Oracle->GetIntegerField(TEXT("district"))==3 && Oracle->GetArrayField(TEXT("stops")).Num()==15)) return false;
    const auto Stop=[&](const TCHAR* Name)->TOptional<FVector>
    {
        const auto& Stops=Oracle->GetArrayField(TEXT("stops"));
        const auto* Match=Stops.FindByPredicate([Name](const TSharedPtr<FJsonValue>& Entry)
        {
            return Entry->AsObject()->GetStringField(TEXT("name"))==Name;
        });
        if (!Match || !(*Match)->AsObject()->GetBoolField(TEXT("arrived"))) return {};
        const auto& P=*(*Match)->AsObject()->GetObjectField(TEXT("localFloor"));
        return FVector(P.GetNumberField(TEXT("z")),P.GetNumberField(TEXT("x")),P.GetNumberField(TEXT("y")))*100.;
    };
    const auto Ground=Stop(TEXT("分层套间：地面")),Gallery=Stop(TEXT("分层套间：夹层"));
    if (!TestTrue(TEXT("Unity reached both original ground and gallery stops"),Ground.IsSet() && Gallery.IsSet())) return false;

    UWorld* World=UWorld::CreateWorld(EWorldType::Game,false);
    if (!TestNotNull(TEXT("Transient Chaos world"),World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        GEngine->DestroyWorldContext(World);
        World->DestroyWorld(false);
    };
    FActorSpawnParameters Spawn;
    Spawn.SpawnCollisionHandlingOverride=ESpawnActorCollisionHandlingMethod::AlwaysSpawn;
    AActor* Owner=World->SpawnActor<AActor>(AActor::StaticClass(),FTransform::Identity,Spawn);
    if (!TestNotNull(TEXT("Transient SP3 owner"),Owner)) return false;
    auto* Root=NewObject<USceneComponent>(Owner,NAME_None,RF_Transient);
    Owner->AddInstanceComponent(Root);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const FVector Origin(1380,-930,35);
    Root->SetWorldLocation(Origin);

    FrontRoomsStructuresSP3::FPlate Plate;
    FrontRoomsStructuresSP3::FOptions Options;
    Options.bSpiral=true;
    if (!TestTrue(TEXT("Actual carpet, painted steel, glass and Chaos corridor build"),
        FrontRoomsStructuresSP3::Build(*Owner,*Root,Plate,Options)))
    {
        AddError(Plate.Error);
        return false;
    }
    World->UpdateWorldComponents(false,false);

    TestEqual(TEXT("The source 60-quad ramp is one 120-triangle collision surface"),Plate.SpiralWalkTriangles,120);
    TestEqual(TEXT("Only the two original Relay-body blockers exist"),Plate.SpiralRelayBlockers.Num(),2);
    const auto Plan=Spiral::Make();
    TArray<FVector> Route{*Ground,{580,2760,0},{580,3300,0},
        FromUnity(Spiral::Polar(1.6f,105.f,0)),FromUnity(Spiral::Polar(.8f,105.f,0)),
        FromUnity(Spiral::Polar(.8f,116.5f,0))};
    const int32 ArcStart=Route.Num();
    TArray<bool> HelixSupport;
    HelixSupport.Reserve(60);
    for (int32 Index=0;Index<60;++Index)
    {
        const float Angle=116.5f+(Index+.5f)*5.75f;
        // Keep the real foot lane between the 32 cm post and 125 cm edge.
        // At the guard's top turn, move outward to clear the south landing panel.
        const float Extra=.07f*FMath::Clamp((Angle-438.5f)/20.f,0.f,1.f);
        auto P=Spiral::Polar(.8f+Extra,Angle,0);
        const auto Height=WalkHeight(Plan,P);
        if (!TestTrue(TEXT("Source mesh provides support for every angular path sample"),Height.IsSet())) return false;
        P.y=*Height;
        const bool bLanding=P.y>240 && P.x<=Spiral::Landing.max.x && P.x>=Spiral::Landing.min.x &&
            P.z>=Spiral::Landing.min.z && P.z<=Spiral::Landing.max.z;
        if (bLanding) P.y=Spiral::Landing.max.y;
        HelixSupport.Add(!bLanding);
        Route.Add(FromUnity(P));
    }
    Route.Add(FVector(550,3405,270));
    Route.Add(FVector(615,3405,270));
    Route.Add(FVector(720,3405,270));
    Route.Add(FVector(780,3405,270));
    Route.Add(*Gallery);

    constexpr double Radius=30., HalfHeight=87.5, FloorHover=2.15, SourceStep=30.;
    const auto Player=FCollisionShape::MakeCapsule(Radius,HalfHeight);
    const auto Sweep=[&](FVector A,FVector B,FHitResult& Hit)
    {
        return World->SweepSingleByChannel(Hit,A,B,FQuat::Identity,ECC_Visibility,Player);
    };
    auto Clears=[&](FVector A,FVector B)
    {
        FHitResult Hit;
        if (!Sweep(A,B,Hit)) return true;
        // The original controller can step 30 cm. Verify an actual up,
        // across and down sequence where the final landing has a riser.
        for (double Raised=FMath::Max(A.Z,B.Z)+2.;Raised<=A.Z+SourceStep;Raised+=2.)
        {
            const FVector UpFrom(A.X,A.Y,Raised), UpTo(B.X,B.Y,Raised);
            if (!Sweep(A,UpFrom,Hit) && !Sweep(UpFrom,UpTo,Hit) && !Sweep(UpTo,B,Hit)) return true;
        }
        return false;
    };
    FVector Previous=FVector::ZeroVector;
    int32 ClearLegs=0;
    for (int32 Index=0;Index<Route.Num();++Index)
    {
        const FVector Desired=Origin+Route[Index];
        FHitResult Floor,Rest;
        const bool bFloor=World->LineTraceSingleByChannel(Floor,Desired+FVector(0,0,8),Desired-FVector(0,0,8),ECC_Visibility);
        if (!TestTrue(*FString::Printf(TEXT("Source route support %d"),Index),
            bFloor && Floor.ImpactPoint.Equals(Desired,.22))) return false;
        const int32 ArcIndex=Index-ArcStart;
        if (HelixSupport.IsValidIndex(ArcIndex))
            TestEqual(TEXT("The sampled arc uses the source helix or its original landing"),
                Cast<UDynamicMeshComponent>(Floor.GetComponent())!=nullptr,HelixSupport[ArcIndex]);
        if (!TestTrue(*FString::Printf(TEXT("Real capsule finds contact at sample %d"),Index),
            Sweep(Desired+FVector(0,0,HalfHeight+18.),Desired+FVector(0,0,HalfHeight-.3),Rest) &&
            !Rest.bStartPenetrating && Rest.ImpactNormal.Z>.2)) return false;
        const FVector PlayerAt=Rest.Location+FVector(0,0,FloorHover);
        if (Index>0)
        {
            if (!TestTrue(*FString::Printf(TEXT("Real player capsule clears spiral leg %d"),Index),
                Clears(Previous,PlayerAt))) return false;
            ++ClearLegs;
        }
        Previous=PlayerAt;
    }
    TestEqual(TEXT("Every original-stop to original-stop leg physically clears"),ClearLegs,Route.Num()-1);

    FHitResult Foot,Top;
    const auto Blocked=[&](FVector A,FVector B,FHitResult& Hit)
    {
        return World->LineTraceSingleByChannel(Hit,Origin+A,Origin+B,ECC_Visibility);
    };
    TestFalse(TEXT("The original foot box is disabled for the player"),Blocked({480,3400,60},{515,3400,60},Foot));
    TestFalse(TEXT("The original top box is disabled for the player"),Blocked({620,3405,310},{575,3405,310},Top));
    Plate.SetSpiralRelayBody(true);
    TestTrue(TEXT("Relay-body test closes the foot"),Blocked({480,3400,60},{515,3400,60},Foot) &&
        FMath::IsNearlyEqual(Foot.ImpactPoint.X-Origin.X,490.,.2));
    TestTrue(TEXT("Relay-body test closes the landing"),Blocked({620,3405,310},{575,3405,310},Top) &&
        FMath::IsNearlyEqual(Top.ImpactPoint.X-Origin.X,600.,.2));
    Plate.SetSpiralRelayBody(false);

    bool bAuthoredFinishes=false;
    for (const auto& Component : Plate.Components)
        if (const auto* Surface=Cast<UDynamicMeshComponent>(Component.Get()))
        {
            const auto* Carpet=Surface->GetMaterial(0);
            const auto* Painted=Surface->GetMaterial(5);
            bAuthoredFinishes|=Carpet && Painted && Carpet->GetName()==TEXT("M_L0_Carpet") &&
                Painted->GetName()==TEXT("M_Painted_Metal");
        }
    TestTrue(TEXT("Visible treads and rail use the original real imported surfaces"),bAuthoredFinishes);
    Plate.Reset(*Owner);
    return true;
}

#endif
