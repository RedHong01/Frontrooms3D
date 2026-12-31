#include "FrontRoomsRelayBody.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS

#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayAnimationTest, "FrontRooms.Relay.Animation",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayDanglesTest, "FrontRooms.Relay.Dangles",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

namespace
{
    TSharedPtr<FFrontRoomsRelayRig> ReadRig(FString& Error)
    {
        const auto* Mesh = LoadObject<USkeletalMesh>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Characters/Relay/Relay_NightShift.Relay_NightShift"));
        FString Json;
        const auto Rig = MakeShared<FFrontRoomsRelayRig>();
        const bool bRead = Mesh && FFileHelper::LoadFileToString(Json, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/relay-night-shift-poses.json"))) &&
            Rig->Read(Json, Mesh->GetRefSkeleton(), Error);
        return bRead ? Rig.ToSharedPtr() : nullptr;
    }
}

// The mesh shows exactly the pose that was worked out for it, in the same call.
bool FFrontRoomsRelayAnimationTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("World"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    AActor* Owner = World->SpawnActor<AActor>();
    auto* Body = NewObject<UFrontRoomsRelayBodyComponent>(Owner);
    Owner->AddInstanceComponent(Body);
    Owner->SetRootComponent(Body);
    Body->RegisterComponent();
    FString Error;
    const auto Rig = ReadRig(Error);
    if (!TestTrue(TEXT("Rig ") + Error, Rig.IsValid()) || !TestTrue(TEXT("Body ") + Error, Body->InitializeBody(Error))) return false;

    FFrontRoomsRelayPoser Twin;
    Twin.Bind(Rig.ToSharedRef());
    double Worst = 0.;
    int32 Compared = 0;
    const auto Compare = [&]()
    {
        const auto& Shown = Body->GetComponentSpaceTransforms();
        for (int32 Bone = 0; Bone < Rig->Bones.Num(); ++Bone)
        {
            const int32 Index = Rig->Bones[Bone].MeshIndex;
            if (!Shown.IsValidIndex(Index)) Worst = 1.e6;
            else Worst = FMath::Max(Worst, FVector::Dist(Shown[Index].GetLocation(), Twin.ReadBone(Bone)));
            ++Compared;
        }
    };

    FFrontRoomsRelayBodyInput Input;
    Input.DeltaSeconds = 1.f / 60.f;
    for (const float Ceiling : {240.f, 290.f, 520.f})
    for (const float Face : {0.f, 1.f})
    for (const float Door : {0.f, 1.f})
    for (const float Travel : {-62.f, 0.f, 60.f})
    for (const auto State : {EFrontRoomsRelayRigState::Listen, EFrontRoomsRelayRigState::Hunt})
    {
        Input.CeilingCm = Ceiling;
        Input.FaceLift = Face;
        Input.DoorWeight = Door;
        Input.DoorTravelCm = Travel;
        Input.State = State;
        Body->ResetArrival(Ceiling);
        Twin.Reset(Body->GetComponentTransform(), Ceiling);
        Body->UpdateBody(Input);
        Twin.Update(Input, Body->GetComponentTransform());
        Compare();
    }
    Input = {};
    Input.DeltaSeconds = 1.f / 60.f;
    Input.State = EFrontRoomsRelayRigState::Chase;
    Input.bMoving = Input.bRunning = true;
    Body->ResetArrival(290.f);
    Twin.Reset(Body->GetComponentTransform(), 290.f);
    for (int32 Frame = 0; Frame < 240; ++Frame)
    {
        Body->AddWorldOffset(Body->ReadBindReport().ModelForward * (430. / 60.));
        Body->UpdateBody(Input);
        Twin.Update(Input, Body->GetComponentTransform());
        Compare();
    }
    AddInfo(FString::Printf(TEXT("%d bones compared, largest distance %.2g cm"), Compared, Worst));
    TestTrue(TEXT("Mesh shows the pose of its own update"), Worst < 1.e-6);
    TestFalse(TEXT("The engine does not move it a second time"), Body->IsComponentTickEnabled());
    for (int32 Part = 0; Part < Body->ReadDangles().Num(); ++Part)
        TestEqual(TEXT("With nobody near, nothing swings"), Body->ReadDangles().ReadSwing(Part), 0.f);
    return !HasAnyErrors();
}

bool FFrontRoomsRelayDanglesTest::RunTest(const FString& Parameters)
{
    FString Error;
    const auto Rig = ReadRig(Error);
    if (!TestTrue(TEXT("Rig ") + Error, Rig.IsValid())) return false;

    // Runs for two seconds, stops dead for six, and takes a blow on a door in the middle of the wait. It waits in a state in which it does not
    // look about: a turn of the head swings the cords too.
    struct FTake
    {
        float Walking[4] = {}, Stopped[4] = {}, Settled[4] = {}, Struck[4] = {}, Worst[4] = {};
        TArray<float> Cord;
        double Lean = 0.;
    };
    const auto Run = [&](int32 Rate, bool bSeen)
    {
        FTake Take;
        FFrontRoomsRelayPoser Body;
        FFrontRoomsRelayDangles Dangles;
        Body.Bind(Rig.ToSharedRef());
        Dangles.Bind(*Rig);
        const FTransform Mount = Rig->Mount();
        FVector At = FVector::ZeroVector;
        Body.Reset(Mount, 290.f);
        FFrontRoomsRelayBodyInput Input;
        Input.DeltaSeconds = 1.f / Rate;
        for (int32 Frame = 0; Frame < Rate * 8; ++Frame)
        {
            const float Now = float(Frame) / Rate;
            Input.bMoving = Input.bRunning = Now < 2.f;
            Input.State = Now < 2.f ? EFrontRoomsRelayRigState::Chase : EFrontRoomsRelayRigState::Hunt;
            if (Input.bMoving) At.X += 430. / Rate;
            const FTransform Model = Mount * FTransform(At);
            Body.Update(Input, Model);
            if (Frame == Rate * 6) Dangles.Jolt(FVector(-60., 0., 0.));
            const int32 Cord = Rig->Bones.IndexOfByPredicate([](const auto& Bone) { return Bone.Name == TEXT("cord_L"); });
            const FVector Before = Body.ReadTurn(Cord).RotateVector(-Rig->BindReport.ModelUp);
            Dangles.Advance(Body, Model, Input.DeltaSeconds, bSeen);
            const FVector After = Body.ReadTurn(Cord).RotateVector(-Rig->BindReport.ModelUp);
            if (Now > 2.05f && Now < 2.35f) Take.Lean = FMath::Max(Take.Lean, (After - Before) | Rig->BindReport.ModelForward);
            for (int32 Part = 0; Part < Dangles.Num(); ++Part)
            {
                const float Swing = Dangles.ReadSwing(Part);
                auto& Slot = Now < 2.f ? Take.Walking[Part] : Now < 3.f ? Take.Stopped[Part] : Now >= 6.f && Now < 7.f ? Take.Struck[Part] : Take.Worst[Part];
                Slot = FMath::Max(Slot, Swing);
                Take.Worst[Part] = FMath::Max(Take.Worst[Part], Swing);
                if (Now >= 5.8f && Now < 6.f) Take.Settled[Part] = FMath::Max(Take.Settled[Part], Swing);
            }
            // It starts at full speed within one frame, and that jerk is as long as the frame: compared from half a second on.
            if (Now >= .5f && (Frame + 1) % (Rate / 30) == 0) Take.Cord.Add(Dangles.ReadSwing(0));
        }
        return Take;
    };

    const FTake Fine = Run(120, true);
    const FTake Coarse = Run(30, true);
    const FTake Unseen = Run(60, false);
    constexpr const TCHAR* Names[] = {TEXT("left cord"), TEXT("right cord"), TEXT("key ring"), TEXT("pouch")};
    constexpr float Limits[] = {50.f, 50.f, 62.f, 20.f};
    for (int32 Part = 0; Part < 4; ++Part)
    {
        AddInfo(FString::Printf(TEXT("%s: %.1f degrees running, %.1f on stopping, %.2f at rest, %.1f after a blow"),
            Names[Part], Fine.Walking[Part], Fine.Stopped[Part], Fine.Settled[Part], Fine.Struck[Part]));
        TestTrue(FString(Names[Part]) + TEXT(" is carried along"), Fine.Walking[Part] > (Part == 3 ? .5f : 3.f));
        TestTrue(FString(Names[Part]) + TEXT(" swings on when the body stops"), Fine.Stopped[Part] > (Part == 3 ? 1.f : 6.f));
        TestTrue(FString(Names[Part]) + TEXT(" comes to rest"), Fine.Settled[Part] < 2.5f);
        TestTrue(FString(Names[Part]) + TEXT(" jumps at a blow"), Fine.Struck[Part] > (Part == 3 ? 1.f : 6.f));
        TestTrue(FString(Names[Part]) + TEXT(" stays on the body"), Fine.Worst[Part] <= Limits[Part] + .1f && Coarse.Worst[Part] <= Limits[Part] + .1f);
        TestTrue(FString(Names[Part]) + TEXT(" hangs still when nobody sees it"), Unseen.Worst[Part] == 0.f);
    }
    TestTrue(TEXT("A cord swings on the way the body went"), Fine.Lean > .08);
    double Apart = 0.;
    for (int32 Index = 0; Index < FMath::Min(Fine.Cord.Num(), Coarse.Cord.Num()); ++Index) Apart = FMath::Max(Apart, FMath::Abs(Fine.Cord[Index] - Coarse.Cord[Index]));
    AddInfo(FString::Printf(TEXT("30 and 120 frames a second are at most %.1f degrees apart"), Apart));
    TestTrue(TEXT("The swing does not depend on the frame rate"), Apart < 9.);
    return !HasAnyErrors();
}
#endif
