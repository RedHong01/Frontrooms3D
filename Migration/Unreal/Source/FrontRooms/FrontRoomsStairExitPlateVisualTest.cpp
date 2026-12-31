#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsPhoneText.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsStairExitPlateData.h"
#include "FrontRoomsStairExitPlateVisual.h"
#include "FrontRoomsStreamedDoor.h"
#include "FrontRoomsVestibuleScene.h"
#include "FrontRoomsWalkableStairScene.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/PlatformTime.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source = frontrooms::migration::stair_exit_plate;
    using EPlate = FrontRoomsStairExitPlateData::EPlate;

    UStaticMeshComponent* PlateOf(const AActor& Actor)
    {
        const TInlineComponentArray<UStaticMeshComponent*> Parts(&Actor);
        const auto Found = Parts.FindByPredicate([](const UStaticMeshComponent* Part)
            { return Part->ComponentHasTag(FrontRoomsStairExitPlateVisual::Tag); });
        return Found ? *Found : nullptr;
    }

    // The sign that faces this way at this height above the shell's upper landing.
    UStaticMeshComponent* SignAt(const AActor& Actor, const FVector& Centre, double Facing)
    {
        const TInlineComponentArray<UStaticMeshComponent*> Parts(&Actor);
        const auto Found = Parts.FindByPredicate([&](const UStaticMeshComponent* Part)
        {
            return Part->ComponentHasTag(FrontRoomsStairExitPlateVisual::LandingTag) &&
                Part->GetComponentLocation().Equals(Centre, .002) && Part->GetForwardVector().X * Facing > .999;
        });
        return Found ? *Found : nullptr;
    }

    struct FPlanned
    {
        UStaticMeshComponent* Part;
        EPlate Plate;
        int32 Floor;
    };

    struct FFixture
    {
        UWorld* World = nullptr;
        AFrontRoomsProceduralWorld* Runtime = nullptr;
        AActor* UpperOwner = nullptr;
        AActor* VestibuleOwner = nullptr;
        FFrontRoomsWalkableStairScene Upper;
        FFrontRoomsVestibuleScene Vestibule;
        UStaticMeshComponent* StreamedPlate = nullptr;
        UStaticMeshComponent* UpperPlate = nullptr;
        UStaticMeshComponent* VestibulePlate = nullptr;
        TArray<FPlanned> Signs;
        ~FFixture()
        {
            if (!World) return;
            if (UpperOwner) Upper.Destroy(*UpperOwner);
            if (VestibuleOwner) Vestibule.Destroy(*VestibuleOwner);
            World->DestroyWorld(false);
            if (GEngine) GEngine->DestroyWorldContext(World);
        }
    };

    USceneComponent& TestRoot(AActor& Owner)
    {
        auto* Root = NewObject<USceneComponent>(&Owner);
        Owner.SetRootComponent(Root);
        Root->RegisterComponent();
        return *Root;
    }

    bool TextureMatches(UTexture2D& Texture, const std::vector<Source::Rgba>& Original,
        int32 Width, int32 Height, int32 Channel)
    {
        auto* Data = Texture.GetPlatformData();
        if (!Data || Data->Mips.Num() < 2 || Data->PixelFormat != PF_B8G8R8A8 ||
            Texture.GetSizeX() != Width || Texture.GetSizeY() != Height || Texture.SRGB != (Channel == 0))
            return false;
        auto& Bulk = Data->Mips[0].BulkData;
        const auto* Bytes = static_cast<const FColor*>(Bulk.LockReadOnly());
        ON_SCOPE_EXIT { Bulk.Unlock(); };
        if (!Bytes || Bulk.GetBulkDataSize() != static_cast<int64>(Original.size() * sizeof(FColor))) return false;
        for (int32 Y = 0; Y < Height; ++Y)
            for (int32 X = 0; X < Width; ++X)
            {
                const auto& S = Original[static_cast<std::size_t>(Height - 1 - Y) * Width + X];
                const FColor Expected(S[0], Channel == 1 ? 255 - S[1] : S[1], S[2], S[3]);
                if (Bytes[Y * Width + X] != Expected) return false;
            }
        return true;
    }

    class FCheckVisual final : public IAutomationLatentCommand
    {
    public:
        FCheckVisual(FAutomationTestBase& InTest, TUniquePtr<FFixture>&& InFixture)
            : Test(InTest), Fixture(MoveTemp(InFixture)), Limit(FPlatformTime::Seconds() + 30.) {}

        bool Update() override
        {
            TArray<FPlanned> Planned{{Fixture->StreamedPlate, EPlate::ExitDoor, 1}, {Fixture->UpperPlate, EPlate::ExitDoor, 13},
                {Fixture->VestibulePlate, EPlate::ExitDoor, 2}};
            Planned.Append(Fixture->Signs);
            for (const FPlanned& Plate : Planned)
                if (!Plate.Part->IsVisible())
                {
                    if (FPlatformTime::Seconds() < Limit) return false;
                    Test.AddError(TEXT("Stair plates did not receive the original asynchronous map set."));
                    return true;
                }

            const FString Language = FrontRoomsPhoneText::Language();
            const FName Parameters[]{TEXT("PlateAlbedo"), TEXT("PlateNormal"), TEXT("PlateMask")};
            for (const FPlanned& Plate : Planned)
            {
                FString Error;
                const auto Inputs = FrontRoomsStairExitPlateData::FSource::Load(
                    FrontRoomsStairExitPlateData::DefaultRoot(), Language, Plate.Plate, Error);
                if (!Test.TestTrue(FString::Printf(TEXT("Original plate artwork available for %s: %s"), *Language, *Error),
                    Inputs.IsSet())) return true;
                const auto* MID = Cast<UMaterialInstanceDynamic>(Plate.Part->GetMaterial(0));
                if (!Test.TestNotNull(TEXT("A live stair plate uses the actual generated MID"), MID)) continue;
                const auto Expected = Source::Bake(Inputs->View(), Plate.Floor, Plate.Plate == EPlate::IdSignFar, 2);
                if (!Test.TestTrue(TEXT("A native glyph bake exists at the actual departing floor"), Expected.has_value()))
                    continue;
                const std::vector<Source::Rgba>* Maps[]{&Expected->albedo, &Expected->normal, &Expected->mask};
                for (int32 Channel = 0; Channel < UE_ARRAY_COUNT(Parameters); ++Channel)
                {
                    UTexture* Texture = nullptr;
                    const bool bAssigned = MID->GetTextureParameterValue(FMaterialParameterInfo(Parameters[Channel]), Texture);
                    auto* Native = Cast<UTexture2D>(Texture);
                    Test.TestTrue(FString::Printf(TEXT("Plate %d of the stair to B%d is actually bound in %s (including native orientation)"),
                        static_cast<int32>(Plate.Plate), Plate.Floor, *Parameters[Channel].ToString()), bAssigned && Native &&
                        TextureMatches(*Native, *Maps[Channel], Expected->width, Expected->height, Channel));
                }
                Test.TestTrue(TEXT("The prepared visual is visible inside and adds no collision, navigation, or shadow"),
                    !Plate.Part->bHiddenInGame && Plate.Part->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
                    !Plate.Part->CanEverAffectNavigation() && !Plate.Part->CastShadow &&
                    !Plate.Part->LightingChannels.bChannel0 && Plate.Part->LightingChannels.bChannel1);
            }
            return true;
        }

    private:
        FAutomationTestBase& Test;
        TUniquePtr<FFixture> Fixture;
        double Limit;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsStairExitPlateVisualTest, "FrontRooms.Stair.ExitPlateVisual",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsStairExitPlateVisualTest::RunTest(const FString&)
{
    auto State = MakeUnique<FFixture>();
    State->World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!GEngine || !TestNotNull(TEXT("Real gameplay world for EXIT plate mounts"), State->World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(State->World);
    State->Runtime = State->World->SpawnActor<AFrontRoomsProceduralWorld>();
    if (!State->Runtime) return false;
    State->Runtime->Seed = 20656951;
    State->Runtime->bFollowPlayer = false;
    State->Runtime->bUseAuthoredModules = true;
    State->Runtime->bUseReceptionOpening = true;
    State->Runtime->bUseExitSequence = true;
    if (!TestTrue(TEXT("Normal streamed campaign creates its authored floor-one EXIT"),
        State->Runtime->PrepareOpening() &&
        State->Runtime->RefreshAtWorldLocation(State->Runtime->GetPreviewSpawnWorldLocation()))) return false;
    auto* Door = State->Runtime->FindLoadedDoor(State->Runtime->GetExitDoorEdge());
    const auto* Original = State->Runtime->GetWalkableStair();
    if (!TestNotNull(TEXT("The active maze EXIT"), Door) ||
        !TestNotNull(TEXT("The original upper landing"), Original)) return false;
    State->StreamedPlate = PlateOf(*Door);
    if (!TestNotNull(TEXT("Production streaming mounted the dynamic EXIT plate"), State->StreamedPlate)) return false;
    auto* Collision = Door->FindComponentByClass<UBoxComponent>();
    if (!TestNotNull(TEXT("Existing streamed door collider"), Collision)) return false;
    const FVector Inside = (Original->ToWorld({0, 0, 1}) - Original->ToWorld({0, 0, 0})).GetSafeNormal();
    TestTrue(TEXT("The plate is attached to the same moving hinge and faces the actual stair interior"),
        State->StreamedPlate->GetAttachParent() == Collision->GetAttachParent() &&
        FVector::DotProduct(State->StreamedPlate->GetForwardVector(), Inside) > .999 &&
        FMath::IsNearlyEqual(State->StreamedPlate->GetRelativeLocation().X, 50., .001) &&
        FMath::IsNearlyEqual(FMath::Abs(State->StreamedPlate->GetRelativeLocation().Y), 2.6, .001) &&
        FMath::IsNearlyEqual(State->StreamedPlate->GetRelativeLocation().Z, 152.4, .001));
    const FVector BeforeSwing = State->StreamedPlate->GetComponentLocation();
    Door->SetOpeningLock(false, true);
    Door->CrackAfterKeyTurn(Door->GetActorTransform().TransformPosition({50., -80., 100.}), true);
    TestTrue(TEXT("The streamed plate follows the real door body unlock motion"),
        !State->StreamedPlate->GetComponentLocation().Equals(BeforeSwing, .01) &&
        Collision->GetCollisionEnabled() != ECollisionEnabled::NoCollision);

    auto* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    State->UpperOwner = State->World->SpawnActor<AActor>();
    State->VestibuleOwner = State->World->SpawnActor<AActor>();
    if (!Cube || !State->UpperOwner || !State->VestibuleOwner) return false;
    const FTransform UpperPose(FVector(45000., 0., 0.)), VestibulePose(FVector(60000., 0., 0.));
    if (!TestTrue(TEXT("Original walkable and C22 shells are constructed using their actual runtime entry points"),
        State->Upper.Build(*State->UpperOwner, TestRoot(*State->UpperOwner), *Cube, UpperPose, 2.9f, 13) &&
        State->Vestibule.Build(*State->VestibuleOwner, TestRoot(*State->VestibuleOwner), *Cube, VestibulePose, 2))) return false;
    State->UpperPlate = PlateOf(*State->UpperOwner);
    State->VestibulePlate = PlateOf(*State->VestibuleOwner);
    if (!TestNotNull(TEXT("The retained walkable upper leaf has its plate"), State->UpperPlate) ||
        !TestNotNull(TEXT("The C22 sealed south leaf has its plate"), State->VestibulePlate)) return false;
    TestTrue(TEXT("Sealed-leaf plate centres match their authored hinge coordinates at five feet above the floor"),
        State->UpperPlate->GetComponentLocation().Equals(UpperPose.GetLocation() + FVector(16.6, -6., 152.4), .002) &&
        State->VestibulePlate->GetComponentLocation().Equals(VestibulePose.GetLocation() + FVector(16.5, -6., 152.4), .002));
    TestTrue(TEXT("Both static leaf plates start hidden while the real EXIT door can swing"),
        State->UpperPlate->bHiddenInGame && State->VestibulePlate->bHiddenInGame);

    // The stair's own signs: beside the door of each landing, five feet up, with the floor of that landing.
    const FVector Upper = UpperPose.GetLocation(), Lobby = VestibulePose.GetLocation() + FVector(150., 0., 0.);
    State->Signs = {
        {SignAt(*State->UpperOwner, Upper + FVector(17., 88., 152.4), 1.), EPlate::IdSign, 13},
        {SignAt(*State->UpperOwner, Upper + FVector(17., -88., 152.4 - 350.), 1.), EPlate::IdSignFar, 13},
        {SignAt(*State->VestibuleOwner, Lobby + FVector(-133., 88., 152.4), 1.), EPlate::IdSign, 2},
        {SignAt(*State->VestibuleOwner, Lobby + FVector(133., 88., 152.4), -1.), EPlate::IdSignFar, 2},
    };
    for (const FPlanned& Sign : State->Signs)
        if (!TestNotNull(TEXT("A landing sign hangs on the block beside its door and faces the landing"), Sign.Part)) return false;

    State->Upper.SealUpperExit(*State->UpperOwner);
    TestTrue(TEXT("Sealing the entry collision does not show the replacement leaf before rebase"), State->UpperPlate->bHiddenInGame);
    const FVector BeforeRebase = State->UpperPlate->GetComponentLocation();
    const FVector Rebase = State->Upper.Rebase();
    State->Vestibule.SealSouth();
    TestTrue(TEXT("The original 3.50m rebase moves the retained plate and each replacement visibility follows its real transition"),
        Rebase.Equals(FVector(0., 0., 350.), .01) &&
        State->UpperPlate->GetComponentLocation().Equals(BeforeRebase + Rebase, .01) &&
        !State->UpperPlate->bHiddenInGame && !State->VestibulePlate->bHiddenInGame);
    ADD_LATENT_AUTOMATION_COMMAND(FCheckVisual(*this, MoveTemp(State)));
    return true;
}
#endif
