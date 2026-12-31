#include "FrontRoomsPanelLight.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsTracedLight.h"

#include "Components/RectLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureLightProfile.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ScopeExit.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsPanelLight, "FrontRooms.Lighting.PanelLight",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsPanelLight::RunTest(const FString&)
{
    if (!FrontRoomsTracedLight::IsLive())
    {
        AddInfo(TEXT("This machine does not trace light, so its lamps stay painted."));
        return true;
    }
    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Lamp test world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();
    const auto Add = [&]<typename T>(T* Lamp)
    {
        Lamp->SetupAttachment(Root);
        Lamp->SetMobility(EComponentMobility::Movable);
        Lamp->SetIntensityUnits(ELightUnits::Candelas);
        Lamp->SetIntensity(60.f);
        Lamp->SetCastShadows(false);
        return Lamp;
    };

    auto* Panel = Add(NewObject<UFrontRoomsPanelLightComponent>(Owner));
    Panel->SetRelativeLocationAndRotation(FVector(100., 200., 284.), FVector::DownVector.Rotation());
    Panel->SetInnerConeAngle(48.f);
    Panel->SetOuterConeAngle(81.f);
    Panel->SetLens(FBox(FVector(40., 170., 289.), FVector(160., 230., 291.)));
    Panel->RegisterComponent();
    auto* Fill = Add(NewObject<USpotLightComponent>(Owner));
    Fill->RegisterComponent();
    FrontRoomsPanelLight::StandIn(*Fill);
    auto* Bare = Add(NewObject<USpotLightComponent>(Owner));
    Bare->RegisterComponent();
    FrontRoomsPanelLight::Follow(*Bare);
    auto* Line = Add(NewObject<USpotLightComponent>(Owner));
    Line->RegisterComponent();
    FrontRoomsPanelLight::Share(*Line);
    auto* Glow = NewObject<USceneComponent>(Owner);
    Glow->SetupAttachment(Root);
    Glow->RegisterComponent();
    FrontRoomsPanelLight::StandIn(*Glow);

    const auto CheckTraced = [&]
    {
        const URectLightComponent* Area = Panel->TracedLight();
        if (!TestNotNull(TEXT("A traced lamp shines from its lens"), Area)) return;
        TestTrue(TEXT("Its light is as large as the lens and lies right below it"),
            FMath::IsNearlyEqual(FMath::Min(Area->SourceWidth, Area->SourceHeight), 60.f, .1f) &&
            FMath::IsNearlyEqual(FMath::Max(Area->SourceWidth, Area->SourceHeight), 120.f, .1f) &&
            Area->GetComponentLocation().Equals(FVector(100., 200., 288.), .1));
        TestTrue(TEXT("It throws a shadow and replaces the spot"), Area->CastShadows && !Panel->bAffectsWorld);
        const UTextureLightProfile* Profile = Area->IESTexture;
        if (!TestNotNull(TEXT("It has the spot's cone"), Profile)) return;
        auto& Mip = Profile->GetPlatformData()->Mips[0];
        const auto* Beam = static_cast<const FFloat16*>(Mip.BulkData.LockReadOnly());
        float Highest = 0.f;
        bool bSamePower = true;
        for (int32 Index = 0; Index < Mip.SizeX; ++Index)
        {
            Highest = FMath::Max(Highest, Beam[Index].GetFloat());
            const float Degrees = (Index + .5f) / Mip.SizeX * 180.f;
            // A rect light sends twice its candela, less the cosine of the angle.
            if (Degrees < 48.f) bSamePower &= FMath::IsNearlyEqual(
                2.f * Area->Intensity * Beam[Index].GetFloat() * FMath::Cos(FMath::DegreesToRadians(Degrees)), Panel->Intensity, .1f);
            else if (Degrees > 81.f) bSamePower &= Beam[Index].GetFloat() == 0.f;
        }
        Mip.BulkData.Unlock();
        TestTrue(TEXT("In every direction it sends what the spot sent"), bSamePower);
        TestTrue(TEXT("Lumen can hold its profile"), Highest <= 1.f);
        TestTrue(TEXT("What stands in for bounce is gone and a bare lamp throws a shadow"),
            !Fill->bAffectsWorld && Glow->bHiddenInGame && Bare->bAffectsWorld && Bare->CastShadows);
        const float Bounce = FrontRoomsPanelLight::Bounce(true);
        TestTrue(TEXT("A lamp bounces with or without a lens, and one that only bounces throws no shadow"), Bounce > 0.f &&
            Area->IndirectLightingIntensity == Bounce && Line->IndirectLightingIntensity == Bounce && !Line->CastShadows);
    };
    CheckTraced();
    if (!Panel->TracedLight()) return false;
    const float Full = Panel->TracedLight()->Intensity;
    Panel->SetIntensity(20.f);
    Panel->SetVisibility(false);
    TestTrue(TEXT("The scene's writes to the spot reach the lens"), Panel->TracedLight() &&
        FMath::IsNearlyEqual(Panel->TracedLight()->Intensity, Full / 3.f, .01f) && !Panel->TracedLight()->IsVisible());
    Panel->SetVisibility(true);
    {
        const FrontRoomsTracedLight::FPaintedForTest Painted;
        IConsoleManager::Get().CallAllConsoleVariableSinks();
        TestTrue(TEXT("The painted lighting has the source's spots, fills and glows back"),
            !Panel->TracedLight() && Panel->bAffectsWorld && !Panel->CastShadows && Fill->bAffectsWorld && !Glow->bHiddenInGame && !Bare->CastShadows);
        TestTrue(TEXT("Its bounce is painted, so no lamp has its own"),
            Panel->IndirectLightingIntensity == 0.f && Line->IndirectLightingIntensity == 0.f);
    }
    IConsoleManager::Get().CallAllConsoleVariableSinks();
    CheckTraced();
    return true;
}

#endif
