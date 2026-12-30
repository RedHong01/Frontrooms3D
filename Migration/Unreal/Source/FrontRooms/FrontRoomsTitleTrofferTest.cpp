#include "FrontRoomsCampaign.h"

#if WITH_DEV_AUTOMATION_TESTS && WITH_EDITOR

#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsPhotometry.h"
#include "Camera/CameraComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleTrofferFixtureTest, "FrontRooms.Title.TrofferFixture",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsTitleTrofferFixtureTest::RunTest(const FString&)
{
    using frontrooms::migration::TitleProgramme;
    using frontrooms::migration::TitleStream;
    using namespace FrontRoomsLampSpecialMaterials;

    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("The title fixture test world exists"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Title = World->SpawnActor<AFrontRoomsTitleCamera>();
    if (!TestNotNull(TEXT("The normal campaign title spawns"), Title) ||
        !TestTrue(TEXT("The normal title room pool initializes"), Title->InitializeStream())) return false;

    constexpr double CeilingCm = TitleStream::Height * 100.0;
    auto& Room = Title->Rooms[0];
    if (!TestEqual(TEXT("The first lobby contains all twelve conventional fixtures"), Room.Fixtures.Num(), 12) ||
        !TestEqual(TEXT("Each first-room fixture owns one downlight"), Room.Lights.Num(), 12)) return false;
    auto* SoilMaterial = LoadMaterial(EPart::TrofferSoil);
    if (!TestNotNull(TEXT("The baked source soil material is available"), SoilMaterial) ||
        !TestNotNull(TEXT("The imported secondary housing is available for released rooms"), Title->TrofferHousingL1.Get())) return false;

    using namespace frontrooms::migration;
    if (!TestTrue(TEXT("The sequence-zero lobby drives conventional lamps"), Room.Sequence == 0 && !Room.Art.bOwnLamps))
        return false;
    TitleLampRoomProfile Profile;
    if (Room.Art.bHasVignette)
    {
        Profile.vignetteFamily = Room.Family;
        Profile.vignetteOdds = TitleLampOdds{Room.Art.DeadChance, Room.Art.UnstableChance};
        Profile.vignetteLightCount = Room.Art.Lamps.Num();
        Profile.chase = Room.Art.bChase;
    }
    const FLinearColor Tint = Room.Art.bHasVignette ? Room.Art.LampColor : FLinearColor(1.f, .96f, .88f);
    int32 Shadowed = 0;
    for (int32 Channel = 0; Channel < Room.Fixtures.Num(); ++Channel)
    {
        const auto& Fixture = Room.Fixtures[Channel];
        auto* Housing = Fixture.Housing.Get();
        auto* Lens = Fixture.Lens.Get();
        auto* Soil = Fixture.Soil.Get();
        auto* Light = Room.Lights[Channel].Get();
        if (!TestTrue(TEXT("Housing, driven lens, soil and downlight are live in the title actor"),
            Housing && Lens && Soil && Light && Housing->GetStaticMesh() && Lens->GetStaticMesh() && Soil->GetStaticMesh())) return false;
        Shadowed += Light->CastShadows ? 1 : 0;
        const FVector Mount = Lens->GetRelativeLocation();
        const int32 SoilSlot = FindSlot(*Soil->GetStaticMesh(), EPart::TrofferSoil);
        const auto* LensDrive = Cast<UMaterialInstanceDynamic>(Lens->GetMaterial(0));
        TestTrue(TEXT("The visible diffuser clears the ceiling by 1 mm and its housing shares the mount"),
            FMath::IsNearlyEqual(Mount.Z + Lens->GetStaticMesh()->GetBoundingBox().Max.Z, CeilingCm - .1, .005) &&
            Housing->GetRelativeLocation().Equals(Mount, .005) && Lens->IsVisible());
        TestTrue(TEXT("The source soil sits on the ceiling plane with its own material"),
            FMath::IsNearlyEqual(Soil->GetRelativeLocation().Z, CeilingCm, .005) &&
            SoilSlot != INDEX_NONE && Soil->GetMaterial(SoilSlot) == SoilMaterial);
        TestTrue(TEXT("Fixture pieces have no collision or shadow casting"),
            !Housing->CastShadow && !Lens->CastShadow && !Soil->CastShadow &&
            Housing->GetCollisionEnabled() == ECollisionEnabled::NoCollision &&
            Lens->GetCollisionEnabled() == ECollisionEnabled::NoCollision && Soil->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
        TestTrue(TEXT("The opening downlight is 5 cm below the ceiling, centered on its lens"),
            Light->GetRelativeLocation().Equals(FVector(Mount.X, Mount.Y, CeilingCm - 5.), .005));
        TitleLampTiming Ballast(MakeTitleLampProfile(0, Channel, Profile));
        Ballast.ActivateImmediately();
        Ballast.Tick(0.f);
        const auto Expected = MeasureTitleLampOutput(Ballast, Room.Art.SlotIntensity, true);
        const FLinearColor ExpectedEmission = Tint * FMath::Lerp(.02f, 1.8f, Expected.lensLevel);
        const float ExpectedIntensity = Expected.directEnabled ? Expected.directIntensity * FrontRoomsPhotometry::CandelaPerUnityIntensity : 0.f;
        FLinearColor Emission;
        TestTrue(FString::Printf(TEXT("Opening troffer %d binds its authored lens at the scheduled emission"), Channel),
            LensDrive && LensDrive->GetVectorParameterValue(FMaterialParameterInfo(TEXT("TitleLensEmission")), Emission) &&
            Emission.Equals(ExpectedEmission, .001f));
        TestTrue(FString::Printf(TEXT("Opening troffer %d uses the matching scheduled downlight intensity"), Channel),
            FMath::IsNearlyEqual(Light->Intensity, ExpectedIntensity, .005f));
    }
    const int32 ExpectedShadows = !Room.bHasLightGate ? 12 : Title->Stream.Programme() == TitleProgramme::Today ? 4 : 0;
    TestEqual(TEXT("The first lobby uses its source programme shadow eligibility"), Shadowed, ExpectedShadows);

    auto& First = Room.Fixtures[0];
    Title->Camera->SetWorldLocation(First.Housing->GetComponentLocation() + FVector(5000., 0., 0.));
    Title->UpdateSlotTrofferDetail(Room, false);
    TestTrue(TEXT("The title holds L0 and the soil at any visible distance"),
        First.Housing->GetStaticMesh() == Title->TrofferHousingL0.Get() && First.Soil->IsVisible());
    Title->UpdateSlotTrofferDetail(Room, true);
    TestTrue(TEXT("Released distant rooms take the imported L1 and ordinary soil cull"),
        First.Housing->GetStaticMesh() == Title->TrofferHousingL1.Get() && !First.Soil->IsVisible());
    Title->Camera->SetWorldLocation(First.Housing->GetComponentLocation() + FVector(0., 0., -150.));
    Title->UpdateSlotTrofferDetail(Room, true);
    TestTrue(TEXT("Released nearby fixtures return to L0 with soil"),
        First.Housing->GetStaticMesh() == Title->TrofferHousingL0.Get() && First.Soil->IsVisible());
    return true;
}

#endif
