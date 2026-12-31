#include "FrontRoomsRelayRehearsal.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Engine/SkeletalMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"
#include "Rendering/SkeletalMeshLODRenderData.h"
#include "Rendering/SkeletalMeshRenderData.h"

namespace
{
    constexpr float FrameSeconds = 1.f / 60.f;
    constexpr double WallHalfCm = 8.;
    constexpr double DoorTopCm = 210.;
    constexpr double LeafFaceCm = 2.5;
    /** The most that the way a hand or a boot makes in a frame may change to the next one. A fist that stops on the leaf comes to 28. */
    constexpr double JoltCm = 31.;

    /** The finest mesh, skinned on the processor, so that the test measures what is drawn. */
    struct FSkin
    {
        const FSkeletalMeshLODRenderData* Lod = nullptr;
        TArray<FVector3f> Points;
        TArray<FMatrix44f> Matrices;
        TArray<int32> Bones;

        bool Bind(UFrontRoomsRelayBodyComponent& Body)
        {
            const auto* Data = Body.GetSkeletalMeshRenderData();
            if (!Data || Data->LODRenderData.IsEmpty()) return false;
            Lod = &Data->LODRenderData[0];
            Bones.Init(INDEX_NONE, Lod->GetNumVertices());
            for (const auto& Section : Lod->RenderSections)
                for (uint32 Vertex = Section.BaseVertexIndex; Vertex < Section.BaseVertexIndex + Section.NumVertices; ++Vertex)
                    Bones[Vertex] = Section.BoneMap[Lod->SkinWeightVertexBuffer.GetBoneIndex(Vertex, 0)];
            return Bones.Num() > 1000;
        }

        void Read(UFrontRoomsRelayBodyComponent& Body)
        {
            Body.CacheRefToLocalMatrices(Matrices);
            USkinnedMeshComponent::ComputeSkinnedPositions(&Body, Points, Matrices, *Lod, Lod->SkinWeightVertexBuffer);
        }
    };

    struct FWorst
    {
        double OverHead = -1000., PastJamb = -1000., ThroughLeaf = -1000.;
        FString HeadAt, JambAt, LeafAt;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRelayDoorwayTest, "FrontRooms.Relay.Doorway",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRelayDoorwayTest::RunTest(const FString& Parameters)
{
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Relay doorway test world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };

    // One body is drawn through the doorway, the other is what the pursuer itself goes by.
    FFrontRoomsRelayRehearsal Drawn, Plain;
    FString Error;
    if (!Drawn.Spawn(*World, Error) || !Plain.Spawn(*World, Error))
    {
        AddError(Error);
        return false;
    }
    FSkin Skin;
    if (!TestTrue(TEXT("Skin of the finest mesh"), Skin.Bind(*Drawn.Body))) return false;
    const auto& Reference = Drawn.Body->GetSkinnedAsset()->GetRefSkeleton();
    TArray<int32> Fist;
    for (const TCHAR* Name : {TEXT("hand_R"), TEXT("fingers_R"), TEXT("thumb_R")}) Fist.Add(Reference.FindBoneIndex(Name));

    const FName Ends[] = {TEXT("hand_L"), TEXT("hand_R"), TEXT("fingers_L"), TEXT("fingers_R"), TEXT("foot_L"), TEXT("foot_R")};

    const auto Play = [&](const TCHAR* Scene, bool bRunning, float CeilingCm, bool bMirrored = false)
    {
        const FString Label = FString::Printf(TEXT("%s%s, %s, ceiling %.0f cm"), Scene, bMirrored ? TEXT(" mirrored") : TEXT(""),
            bRunning ? TEXT("running") : TEXT("walking"), CeilingCm);
        FWorst Worst;
        for (auto* Walk : {&Drawn, &Plain})
        {
            Walk->bRunning = bRunning;
            Walk->CeilingCm = CeilingCm;
            Walk->bMirrored = bMirrored;
            Walk->Begin(Scene);
        }
        const auto DrawnYaw = [&] { return Drawn.Body->ReadCarried().Root.Rotator().Yaw; };
        double LastYaw = Drawn.Owner->GetActorRotation().Yaw;
        double MaxTurn = 0., SensesApart = 0., FistOff = 0., Jolt = 0.;
        FString JoltAt;
        FVector Before[UE_ARRAY_COUNT(Ends)][2] = {};
        int32 Frame = 0;
        int32 Steps = 0, StepsApart = 0, Blows = 0;
        for (bool bGoing = true; bGoing;)
        {
            const float Burst = Drawn.LeafDegrees;
            bGoing = Drawn.Step(FrameSeconds);
            Plain.LeafDegrees = Drawn.LeafDegrees;
            Plain.Step(FrameSeconds, false);
            if (Drawn.bBroke || (Burst > 0.f && Burst < 80.f)) Drawn.LeafDegrees = FMath::Min(80.f, Burst + 80.f * FrameSeconds / .12f);

            const double Yaw = DrawnYaw();
            MaxTurn = FMath::Max(MaxTurn, FMath::Abs(FMath::FindDeltaAngleDegrees(LastYaw, Yaw)) / FrameSeconds);
            LastYaw = Yaw;
            FVector Own, Bare;
            if (Drawn.Body->ReadLensForward(Own) && Plain.Body->ReadLensForward(Bare)) SensesApart = FMath::Max(SensesApart, FVector::Dist(Own, Bare));
            for (int32 Leg = 0; Leg < 2; ++Leg)
            {
                FVector Heard, Bared;
                const bool bHeard = Drawn.Body->ReadFootPlant(Leg, Heard), bBared = Plain.Body->ReadFootPlant(Leg, Bared);
                Steps += bBared;
                StepsApart += bHeard != bBared || (bHeard && !Heard.Equals(Bared, .001));
            }

            ++Frame;
            for (int32 End = 0; End < UE_ARRAY_COUNT(Ends); ++End)
            {
                const FVector At = Drawn.Body->GetSocketTransform(Ends[End], RTS_Component).GetLocation();
                const double Change = Frame > 3 ? (At - Before[End][0] * 2. + Before[End][1]).Length() : 0.;
                if (Change > Jolt)
                {
                    Jolt = Change;
                    JoltAt = FString::Printf(TEXT("%s at %.2f s, feet %.0f cm"), *Ends[End].ToString(), Drawn.Seconds, Drawn.ReadFeet().X);
                }
                Before[End][1] = Before[End][0];
                Before[End][0] = At;
            }

            if (Drawn.ReadFeet().Length() > 260.) continue;
            Skin.Read(*Drawn.Body);
            const FTransform& Mesh = Drawn.Body->GetComponentTransform();
            double Knuckles = -1000.;
            for (int32 Vertex = 0; Vertex < Skin.Points.Num(); ++Vertex)
            {
                const FVector At = Mesh.TransformPosition(FVector(Skin.Points[Vertex]));
                const int32 Bone = Skin.Bones[Vertex];
                if (Drawn.Blow && Fist.Contains(Bone)) Knuckles = FMath::Max(Knuckles, At.X);
                const auto Note = [&](double& Value, FString& Where, double Amount)
                {
                    if (Amount <= Value) return;
                    Value = Amount;
                    Where = FString::Printf(TEXT("%s at %.2f s, feet %.0f cm"), *Reference.GetBoneName(Bone).ToString(), Drawn.Seconds, Drawn.ReadFeet().X);
                };
                const double Across = FMath::Abs(At.Y);
                if (Burst <= 0.f && Across < 49. && At.Z < 208.) Note(Worst.ThroughLeaf, Worst.LeafAt, At.X + LeafFaceCm);
                if (FMath::Abs(At.X) >= WallHalfCm || Across > 200. || At.Z > CeilingCm) continue;
                if (Across < Drawn.HalfCm) Note(Worst.OverHead, Worst.HeadAt, At.Z - DoorTopCm);
                else Note(Worst.PastJamb, Worst.JambAt, Across - Drawn.HalfCm);
            }
            if (Drawn.Blow)
            {
                ++Blows;
                FistOff = FMath::Max(FistOff, FMath::Abs(Knuckles + LeafFaceCm));
            }
        }
        AddInfo(FString::Printf(TEXT("%s: over the head %.1f cm (%s), past the jamb %.1f cm (%s), fastest turn %.0f degrees a second, %d steps, largest jolt %.1f cm (%s)"),
            *Label, FMath::Max(0., Worst.OverHead), *Worst.HeadAt, FMath::Max(0., Worst.PastJamb), *Worst.JambAt, MaxTurn, Steps, Jolt, *JoltAt));
        TestTrue(*(Label + TEXT(": the hood keeps under the head of the door")), Worst.OverHead < 1.);
        TestTrue(*(Label + TEXT(": nothing goes through the jambs")), Worst.PastJamb < 2.);
        TestTrue(*(Label + TEXT(": it turns, rather than snaps")), MaxTurn < FFrontRoomsRelayCarriage::TurnDegreesPerSecond + 1.);
        TestTrue(*(Label + TEXT(": hands and boots move without a jolt")), Jolt < JoltCm);
        TestTrue(*(Label + TEXT(": its lens points where it did for its own senses")), SensesApart < 1e-6);
        TestTrue(*(Label + TEXT(": its steps are heard when and where they were")), Steps > 0 && StepsApart == 0);
        TestTrue(*(Label + TEXT(": it ends on its heading")),
            FMath::Abs(FMath::FindDeltaAngleDegrees(Drawn.Owner->GetActorRotation().Yaw, LastYaw)) < 1.);
        if (Blows == 0) return;
        AddInfo(FString::Printf(TEXT("%s: %d blows, knuckles at most %.1f cm off the leaf, %.1f cm through it (%s)"),
            *Label, Blows, FistOff, FMath::Max(0., Worst.ThroughLeaf), *Worst.LeafAt));
        TestEqual(*(Label + TEXT(": blows")), Blows, FFrontRoomsRelayRehearsal::BlowCount);
        TestTrue(*(Label + TEXT(": every blow lands on the leaf")), FistOff < 3.);
        TestTrue(*(Label + TEXT(": nothing goes through the shut leaf")), Worst.ThroughLeaf < 1.);
    };

    for (const float CeilingCm : {240.f, 290.f, 340.f, 520.f})
    {
        for (const TCHAR* Scene : {TEXT("straight"), TEXT("side"), TEXT("zig"), TEXT("back")})
            for (const bool bRunning : {false, true})
                for (const bool bMirrored : {false, true})
                    if (!bMirrored || FCString::Strcmp(Scene, TEXT("straight")) != 0) Play(Scene, bRunning, CeilingCm, bMirrored);
        for (const bool bRunning : {false, true}) Play(TEXT("break"), bRunning, CeilingCm);
    }
    return !HasAnyErrors();
}
#endif
