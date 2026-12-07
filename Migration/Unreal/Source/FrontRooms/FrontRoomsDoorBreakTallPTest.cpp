#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsDoorBreakLodScene.h"
#include "FrontRoomsStreamedDoor.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace LeafLod = FrontRoomsDoorBreakLod;
    namespace Reception = frontrooms::migration::reception_door;

    UStaticMeshComponent* FindPart(AActor& Owner, FName Name)
    {
        for (auto* Part : TInlineComponentArray<UStaticMeshComponent*>(&Owner))
            if (Part->GetFName() == Name) return Part;
        return nullptr;
    }

    FString KitOf(const UStaticMeshComponent& Part)
    {
        const UStaticMesh* Mesh = Part.GetStaticMesh();
        return Mesh ? FPaths::GetCleanFilename(FPaths::GetPath(Mesh->GetOutermost()->GetName())) : FString();
    }

    const UStaticMeshComponent* VisibleSibling(const UStaticMeshComponent& Parent)
    {
        const UStaticMeshComponent* Result = nullptr;
        for (const USceneComponent* Child : Parent.GetAttachChildren())
            if (const auto* Mesh = Cast<UStaticMeshComponent>(Child);
                Mesh && Mesh->GetName().StartsWith(TEXT("DoorLeafLod")) && Mesh->IsVisible())
            {
                if (Result) return nullptr;
                Result = Mesh;
            }
        return Result;
    }

    bool HasTier(const UStaticMeshComponent* Part, const TCHAR* Family, const TCHAR* Stem, int32 Tier)
    {
        const UStaticMesh* Mesh = Part ? Part->GetStaticMesh().Get() : nullptr;
        return Mesh && KitOf(*Part) == Family &&
            Mesh->GetFName() == FName(*FString::Printf(TEXT("%s_%s_L%d"), Family, Stem, Tier));
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTallPLeafLodTest, "FrontRooms.Doors.Leaf.TallP",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTallPLeafLodTest::RunTest(const FString&)
{
    auto* World = UWorld::CreateWorld(EWorldType::EditorPreview, false);
    if (!TestNotNull(TEXT("An isolated reception renderer fixture"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    if (!TestFalse(TEXT("The explicit view fixture leaves ordinary game-world camera registration inactive"),
        World->IsGameWorld())) return false;

    auto* Wired = LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Glass_WiredBalanced.M_Glass_WiredBalanced"));
    if (!TestNotNull(TEXT("The actual tall reception wired-glass material"), Wired)) return false;
    const FName WiredSlot(TEXT("Glass_WiredBalanced"));

    for (const int32 Sign : {-1, 1})
    {
        auto* Door = World->SpawnActor<AFrontRoomsStreamedDoor>(FVector(30., Sign * 400., 0.),
            FRotator(0., 41. * Sign, 0.));
        if (!TestNotNull(TEXT("A native authored reception door"), Door)) return false;
        FFrontRoomsStreamedDoorRest Record;
        Record.RelayDamage = 3;
        Record.DamageSourceSide = float(Sign);
        Door->InitializeDoor({FIntPoint(2, 1), false}, nullptr, Record, EFrontRoomsDoorFinish::Reception,
            Reception::TallTopCm, Reception::Face::S);
        auto* Intact = FindPart(*Door, TEXT("LeafMesh"));
        auto* Body = FindPart(*Door, TEXT("DamagedBody"));
        auto* Cassette = FindPart(*Door, TEXT("DamageCassette"));
        auto* Collider = Door->FindComponentByClass<UBoxComponent>();
        if (!TestTrue(TEXT("The real D2 restoration keeps the gameplay-protected door and its original collider"),
            Door->HasAuthoredAppearance() && Door->GetRelayDamageStage() == 3 && !Door->RelayMayBreak() &&
            Intact && KitOf(*Intact) == TEXT("Kit_DoorLeaf_ReceptionTallP_DA") && Body && Cassette &&
            Collider && Collider->GetCollisionEnabled() != ECollisionEnabled::NoCollision)) return false;

        const auto Group = LeafLod::FindIntactLeafGroup(*Intact->GetStaticMesh());
        if (!TestTrue(TEXT("TallP uses its own measured Unity GUID, mirrored reference and three imported thresholds"),
            Group && Group->SourceGuid.ToString(EGuidFormats::Digits).Equals(TEXT("187c727a5a5f74d4a86d344990304dd0"), ESearchCase::IgnoreCase) &&
            Group->LocalReferenceCm.Equals(FVector(50.01000165939331, -.040480028837919235, 122.49999046325684), 1.e-6) &&
            FMath::IsNearlyEqual(Group->Selection.sizeMetres, 2.420300006866455f, 1.e-7f) &&
            FMath::IsNearlyEqual(Group->Selection.heights[0], .3872303366661072f, 1.e-7f) &&
            FMath::IsNearlyEqual(Group->Selection.heights[1], .1290767788887024f, 1.e-7f) &&
            Group->Selection.heights[2] == 0.f)) return false;

        // A Face::S opening wears the authored P intact leaf. Restore keeps
        // the original BurstSign XOR when it selects the damaged body hand.
        const TCHAR* BodyKit = Sign < 0 ? TEXT("Kit_DoorLeafBreak_ReceptionTallP_DA") : TEXT("Kit_DoorLeafBreak_ReceptionTall_DA");
        const FString Motif = KitOf(*Cassette);
        if (!TestTrue(TEXT("The real source break uses its exact hand and steel D2 cassette"),
            HasTier(Body, BodyKit, TEXT("body"), 0) && Motif.StartsWith(TEXT("Kit_DoorLeafBreak_Steel_DA_M")) &&
            HasTier(Cassette, *Motif, TEXT("cas_D2"), 0))) return false;

        const auto Collision = Collider->GetCollisionEnabled();
        const auto CollisionProfile = Collider->GetCollisionProfileName();
        const FVector Extent = Collider->GetUnscaledBoxExtent();
        LeafLod::FScene Scene;
        const LeafLod::FLeafParts Parts{BodyKit, Motif, TEXT("D2"), Body, Cassette};
        if (!TestTrue(TEXT("Attach the real TallP hand and D2 cassette to their baked render-only LODs"),
            Scene.BindLeaf(*Intact, *Group, Parts, LeafLod::ResolvePreparedMaterial))) return false;

        const FVector Center = Intact->GetComponentTransform().TransformPosition(Group->LocalReferenceCm);
        struct FSample { float Cm; int32 Tier; };
        constexpr FSample Samples[] = {{399.f, 0}, {401.f, 1}, {1199.f, 1}, {1201.f, 2}, {100000.f, 2}};
        for (const auto& Sample : Samples)
        {
            constexpr float TanHalf76 = frontrooms::migration::office_lod::ReferenceTanHalfFov;
            Scene.Tick({Center + FVector(0., Sample.Cm, 0.), TanHalf76, 1.f}, .5f,
                [](UMaterialInterface&, UMaterialInstanceDynamic&) {});
            const auto* BodyLod = VisibleSibling(*Body);
            const auto* CassetteLod = VisibleSibling(*Cassette);
            if (!TestTrue(FString::Printf(TEXT("Burst side %d at %.0f cm draws the original body and cassette L%d"), Sign, Sample.Cm, Sample.Tier),
                HasTier(BodyLod, BodyKit, TEXT("body"), Sample.Tier) &&
                HasTier(CassetteLod, *Motif, TEXT("cas_D2"), Sample.Tier))) return false;
            TestTrue(TEXT("Every TallP sibling keeps the real wired-glass slot and leaves the original collider alone"),
                BodyLod->GetMaterialByName(WiredSlot) == Wired &&
                BodyLod->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                CassetteLod->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                Collider == Door->FindComponentByClass<UBoxComponent>() && Collider->GetCollisionEnabled() == Collision &&
                Collider->GetCollisionProfileName() == CollisionProfile && Collider->GetUnscaledBoxExtent().Equals(Extent));
        }
        Scene.ResetLeaf();
        TestTrue(TEXT("Unbinding restores both original D2 renderers and retains the actual door stage"),
            Body->IsVisible() && Cassette->IsVisible() && !VisibleSibling(*Body) && !VisibleSibling(*Cassette) &&
            Door->GetRelayDamageStage() == 3);
    }
    return !HasAnyErrors();
}

#endif
