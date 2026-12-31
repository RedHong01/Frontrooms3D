#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "../../../UnrealCore/FrontRoomsSP1Night.hpp"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsTracedLight.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace FrontRoomsSP1HomeDipTests
{
    namespace Art = FrontRoomsStructuresSP1WallBoxes;
    namespace Gallery = FrontRoomsStructuresGallery;
    namespace Special = FrontRoomsLampSpecialMaterials;
    const FName GlowTag(TEXT("SP1NewWallBoxCeilingGlow"));
    const FName LensParam(TEXT("TitleLensEmission"));
    const FName GlowParam(TEXT("LampGlowDrive"));
    constexpr auto WallGlow = Special::EPart::WallBoxGlow;

    bool Close(FColor A, FColor B)
    {
        return FMath::Abs(int32(A.R)-int32(B.R))<=2 && FMath::Abs(int32(A.G)-int32(B.G))<=2 &&
            FMath::Abs(int32(A.B)-int32(B.B))<=2;
    }

    bool Reads(UMaterialInstanceDynamic* Material, FName Param, const FLinearColor& Expected)
    {
        FLinearColor Value = FLinearColor::Black;
        return Material && Material->GetVectorParameterValue(FMaterialParameterInfo(Param), Value) &&
            FMath::Abs(Value.R-Expected.R)<.035f && FMath::Abs(Value.G-Expected.G)<.035f &&
            FMath::Abs(Value.B-Expected.B)<.035f;
    }

    enum class EPhase { Ready, Shifted, PeriodBeforeHome, Dip, LineBack, Restrike, Warm, Full, Today, TodayHome };

    class FSP1HomeDip final : public IAutomationLatentCommand
    {
        const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
        FAutomationTestBase& Test;
        const bool bOldFixed = FApp::UseFixedTimeStep();
        const double OldDelta = FApp::GetFixedDeltaTime();
        const double Deadline = FPlatformTime::Seconds()+115.;
        EPhase Phase = EPhase::Ready;
        uint64 Settle = 0;
        float HomeAt = 0.f;
        struct FParts
        {
            TWeakObjectPtr<USpotLightComponent> Spot;
            TWeakObjectPtr<UMaterialInstanceDynamic> Lens, Glow;
            FTransform Pose;
            float Range = 0.f;
        };
        FParts Fixtures[Art::FixtureCount];

        static void Key(APlayerController& Player, FViewport& View, const FKey& Pressed, EInputEvent Event)
        {
            Player.InputKey(FInputKeyEventArgs(&View, FInputDeviceId::CreateFromInternalId(0),
                Pressed, Event, FPlatformTime::Cycles64()));
        }

        static void Tap(APlayerController& Player, FViewport& View, const FKey& Button)
        {
            Key(Player, View, Button, IE_Pressed);
            Key(Player, View, Button, IE_Released);
        }

        bool Bind(const FrontRoomsStructuresSP1::FScene& Scene)
        {
            const auto Draw = Scene.Shell();
            auto* Part = Draw.IsEmpty() ? nullptr : Draw[0].Lods[0].Get();
            if (!Test.TestNotNull(TEXT("Read the real SP1 source lamps from their district actor"), Part)) return false;
            TInlineComponentArray<USpotLightComponent*> Spots(Part->GetOwner());
            TInlineComponentArray<UStaticMeshComponent*> Meshes(Part->GetOwner());
            int32 RestoredGridEmitters = 0;
            for (const auto* Spot : Spots)
                for (const FName Tag : Spot->ComponentTags)
                    if (Tag.ToString().StartsWith(TEXT("SP1GridTroffer")) ||
                        Tag.ToString().StartsWith(TEXT("SP1GridBounce"))) ++RestoredGridEmitters;
            if (!Test.TestEqual(TEXT("The 26 SP1 source spots remain mounted"), Spots.Num() - RestoredGridEmitters, 26) ||
                !Test.TestEqual(TEXT("Only the original grid troffers and bounce sources were added"), RestoredGridEmitters,
                    frontrooms::migration::sp1_night::LiveTrofferCount +
                    int32(frontrooms::migration::sp1_night::BounceOrigins.size()))) return false;
            for (int32 I=0; I<Art::FixtureCount; ++I)
            {
                auto& Fixture = Fixtures[I];
                const FName Id(*FString::Printf(TEXT("SP1WallBox%d"), I));
                auto** Match = Spots.FindByPredicate([Id](const auto* Light)
                    { return Light->ComponentHasTag(Art::SpotFamily) && Light->ComponentHasTag(Id); });
                if (!Test.TestNotNull(TEXT("Bind the original spot in source order"), Match)) return false;
                Fixture.Spot = *Match;
                Fixture.Pose = (*Match)->GetComponentTransform();
                Fixture.Range = (*Match)->AttenuationRadius;
                for (auto* Mesh : Meshes)
                {
                    if (!Mesh->ComponentHasTag(Id)) continue;
                    if (Mesh->ComponentHasTag(Art::NewLens))
                        Fixture.Lens = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                    if (Mesh->ComponentHasTag(GlowTag))
                        Fixture.Glow = Cast<UMaterialInstanceDynamic>(Mesh->GetMaterial(0));
                }
                const bool bExpectedGlow = I==3 || I==8 || I==9;
                if (!Test.TestTrue(TEXT("Each original lens and the three original receivers use live shared material parameters"),
                    Fixture.Lens.IsValid() && Fixture.Glow.IsValid()==bExpectedGlow)) return false;
            }
            return true;
        }

        bool CheckOutputs(const Art::Source::State& State)
        {
            const FLinearColor White(.90f,.97f,1.f);
            for (int32 I=0; I<Art::FixtureCount; ++I)
            {
                const auto& Fixture = Fixtures[I];
                const auto* Spot = Fixture.Spot.Get();
                const float Stock = (I<8 ? 10.f : 4.f) * 2.984f;
                if (!Test.TestTrue(TEXT("The native original spot keeps its world pose, cone and range"),
                    Spot && Spot->GetComponentTransform().Equals(Fixture.Pose, .001) && !Spot->CastShadows &&
                    Spot->AttenuationRadius==Fixture.Range &&
                    FMath::IsNearlyEqual(Spot->InnerConeAngle,35.f) && FMath::IsNearlyEqual(Spot->OuterConeAngle,55.f))) return false;
                if (State.IsToday())
                {
                    if (!Test.TestTrue(TEXT("TODAY restores stock emitter color and intensity"),
                        FMath::IsNearlyEqual(Spot->Intensity,Stock) && Spot->GetVisibleFlag() &&
                        Spot->LightColor==FrontRoomsLampLens::LinearPropertyBlockEmission(White).ToFColor(true))) return false;
                    continue;
                }
                const auto& Out = State.Output(I);
                const FLinearColor Tint(Out.tint[0],Out.tint[1],Out.tint[2]);
                const auto LampColor = FrontRoomsLampLens::LinearPropertyBlockEmission(White*Tint);
                const auto Emission = FrontRoomsLampLens::LinearPropertyBlockEmission(White*Tint*(1.65f*Out.level));
                const auto Glow = Special::RelativeGlowDrive(WallGlow, Emission);
                if (!Test.TestTrue(TEXT("A single original arc sample drives its real spot, lens and present ceiling receiver"),
                    FMath::IsNearlyEqual(Spot->Intensity,Stock*Out.level,.17f) && Spot->GetVisibleFlag() &&
                    Close(Spot->LightColor,LampColor.ToFColor(true)) && Reads(Fixture.Lens.Get(),LensParam,Emission) &&
                    (!Fixture.Glow.IsValid() || Reads(Fixture.Glow.Get(),GlowParam,Glow)))) return false;
            }
            return true;
        }

    public:
        explicit FSP1HomeDip(FAutomationTestBase& InTest) : Test(InTest)
        {
            FApp::SetFixedDeltaTime(1./60.);
            FApp::SetUseFixedTimeStep(true);
        }

        ~FSP1HomeDip() override
        {
            FApp::SetUseFixedTimeStep(bOldFixed);
            FApp::SetFixedDeltaTime(OldDelta);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("Physical SP1 Home test stopped during phase %d."), static_cast<int32>(Phase)));
                return true;
            }
            auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Mode || !Player || !Player->GetPawn<AFrontRoomsStructuresSP1Walker>() || !Viewport->Viewport) return false;
            const auto& Scene = Mode->GetScene();
            const auto& State = Scene.ReadWallLampCircuit();
            const float Now = static_cast<float>(World->GetTimeSeconds());
            FViewport& View = *Viewport->Viewport;
            if (GFrameCounter<Settle) return false;
            switch (Phase)
            {
            case EPhase::Ready:
                if (!Scene.IsBuilt()) return false;
                if (!Test.TestFalse(TEXT("The real SP1 client enters NEW"), State.IsToday()) || !Bind(Scene) ||
                    !CheckOutputs(State)) return true;
                Key(*Player, View, EKeys::LeftShift, IE_Pressed);
                Tap(*Player, View, EKeys::Home);
                Settle=GFrameCounter+4;
                Phase=EPhase::Shifted;
                return false;
            case EPhase::Shifted:
                if (!Test.TestTrue(TEXT("Shift+Home leaves the source line and arc untouched"),
                    Mode->ReadPoolMains()==1.f && State.Arc(3).arc && State.Output(5).level==.6f)) return true;
                Key(*Player, View, EKeys::LeftShift, IE_Released);
                Tap(*Player, View, EKeys::Home);
                Tap(*Player, View, EKeys::Period);
                Settle=GFrameCounter+6;
                Phase=EPhase::PeriodBeforeHome;
                return false;
            case EPhase::PeriodBeforeHome:
                if (!Test.TestTrue(TEXT("Period wins over Home and the same aged box runs steady with normal mains"),
                    !Gallery::GameLampModes(*World) && Mode->ReadPoolMains()==1.f && State.Arc(5).arc &&
                    State.Output(5).level==1.f) || !CheckOutputs(State)) return true;
                Tap(*Player, View, EKeys::Home);
                HomeAt=Now;
                Settle=GFrameCounter+6;
                Phase=EPhase::Dip;
                return false;
            case EPhase::Dip:
                if (!Test.TestTrue(TEXT("Actual unmodified Home interrupts all ten arcs at line .60 in Steady"),
                    !Gallery::GameLampModes(*World) && Mode->ReadPoolMains()==.6f)) return true;
                for (int32 I=0; I<Art::FixtureCount; ++I)
                    if (!Test.TestTrue(TEXT("Every original wall box switches to its 15 percent quartz lamp"),
                        !State.Arc(I).arc && State.Output(I).level==.15f)) return true;
                if (!CheckOutputs(State)) return true;
                Tap(*Player, View, EKeys::Period);
                Phase=EPhase::LineBack;
                return false;
            case EPhase::LineBack:
                if (Now-HomeAt<1.4f) return false;
                if (!Test.TestTrue(TEXT("The source 1.2 second line returns while the hot arc still waits"),
                    Mode->ReadPoolMains()==1.f && !State.Arc(3).arc && State.Output(3).level==.15f)) return true;
                Phase=EPhase::Restrike;
                return false;
            case EPhase::Restrike:
                if (Now-HomeAt<8.45f) return false;
                if (!Test.TestTrue(TEXT("The original arc restrikes after 8 seconds and remains warm during its first blue-green transition"),
                    State.Arc(3).arc && State.Arc(3).warm>0.f && State.Arc(3).warm<.05f && State.Output(3).level==.15f) ||
                    !CheckOutputs(State)) return true;
                Phase=EPhase::Warm;
                return false;
            case EPhase::Warm:
                if (Now-HomeAt<24.1f) return false;
                if (!Test.TestTrue(TEXT("At 24 seconds the original wall boxes are three quarters restored"),
                    State.Arc(3).warm>.65f && State.Arc(3).warm<.70f &&
                    State.Output(3).level>.73f && State.Output(3).level<.80f) || !CheckOutputs(State)) return true;
                Phase=EPhase::Full;
                return false;
            case EPhase::Full:
                if (Now-HomeAt<32.45f) return false;
                if (!Test.TestTrue(TEXT("Home completes the warm-up and restores the original aged versus steady outputs"),
                    State.Arc(3).warm==1.f && State.Output(3).level==1.f && State.Output(5).level==.6f) ||
                    !CheckOutputs(State)) return true;
                Tap(*Player, View, EKeys::Semicolon);
                Settle=GFrameCounter+8;
                Phase=EPhase::Today;
                return false;
            case EPhase::Today:
                if (!Test.TestTrue(TEXT("Real semicolon selects TODAY without moving any spotlight"),
                    State.IsToday() && Gallery::AssetsToday(*World)) || !CheckOutputs(State)) return true;
                Tap(*Player, View, EKeys::Home);
                Settle=GFrameCounter+8;
                Phase=EPhase::TodayHome;
                return false;
            case EPhase::TodayHome:
                Test.TestTrue(TEXT("TODAY ignores actual Home and keeps normal mains"), State.IsToday() && Mode->ReadPoolMains()==1.f);
                CheckOutputs(State);
                return true;
            }
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1HomeDipPlayTest, "FrontRooms.Structures.SP1.HomeDip.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1HomeDipPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FrontRoomsSP1HomeDipTests::FSP1HomeDip(*this));
    return true;
}

#endif
