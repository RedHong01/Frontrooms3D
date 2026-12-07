#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsLampLensMaterial.h"

#include <initializer_list>
#include "../../../UnrealCore/FrontRoomsSP1Night.hpp"

#include "Components/DynamicMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Night = frontrooms::migration::sp1_night;
    namespace Wall = FrontRoomsStructuresSP1WallBoxes;
    namespace Gallery = FrontRoomsStructuresGallery;
    constexpr float CandelaPerUnityIntensity = 2.984f;
    const FName HallTag(TEXT("SP1NightHallEmitter"));

    struct FSpot
    {
        TWeakObjectPtr<USpotLightComponent> Part;
        FTransform SourcePose;
        float DayCandela;
        bool bHall;
    };

    class FSP1NightPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FSP1NightPlay(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds() > Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP1 night light test timed out in phase %d."), int32(Phase)));
                return true;
            }
            auto* Client = GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World = Client ? Client->GetWorld() : nullptr;
            auto* Player = World ? World->GetFirstPlayerController() : nullptr;
            if (!Player || !Player->IsLocalController() || !Client->Viewport || GFrameCounter < NextFrame) return false;
            const auto Send = [&](std::initializer_list<FKey> Keys)
            {
                for (const auto Event : {IE_Pressed, IE_Released})
                    for (const auto& Key : Keys)
                        Player->InputKey(FInputKeyEventArgs(Client->Viewport, FInputDeviceId::CreateFromInternalId(0),
                            Key, Event, FPlatformTime::Cycles64()));
                NextFrame = GFrameCounter + 4;
            };
            if (Phase == EPhase::Hub)
            {
                if (UWorld::RemovePIEPrefix(World->GetOutermost()->GetName()) != Gallery::HubPath || !Player->GetPawn())
                    return false;
                Send({EKeys::NumPadOne});
                Phase = EPhase::Back;
                return false;
            }
            auto* Mode = World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>();
            auto* Walker = Player->GetPawn<AFrontRoomsStructuresSP1Walker>();
            if (!Mode || !Walker || !Mode->GetScene().IsBuilt()) return false;
            const auto& Scene = Mode->GetScene();
            switch (Phase)
            {
            case EPhase::Ready:
                if (!Test.TestTrue(TEXT("The source gallery starts SP1 in NEW daylight"),
                    World->URL.HasOption(TEXT("StructuresGallery")) && !Scene.ReadWallLampCircuit().IsToday()) ||
                    !Bind(*Mode) || !Check(false, Scene)) return true;
                Send({EKeys::L});
                Phase = EPhase::NightL;
                return false;
            case EPhase::NightL:
                if (!Check(true, Scene)) return true;
                Send({EKeys::N, EKeys::L});
                Phase = EPhase::TwoEdges;
                return false;
            case EPhase::TwoEdges:
                if (!Check(true, Scene)) return true;
                Send({EKeys::R, EKeys::N});
                Phase = EPhase::SameStop;
                return false;
            case EPhase::SameStop:
                if (!Check(true, Scene)) return true;
                Send({EKeys::N});
                Phase = EPhase::DayN;
                return false;
            case EPhase::DayN:
                if (!Check(false, Scene)) return true;
                Send({EKeys::N});
                Phase = EPhase::NightN;
                return false;
            case EPhase::NightN:
                if (!Check(true, Scene)) return true;
                Send({EKeys::Home, EKeys::L});
                Phase = EPhase::Home;
                return false;
            case EPhase::Home:
                if (!Test.TestEqual(TEXT("Unshifted Home consumes simultaneous L and drops the original line"),
                    Mode->ReadPoolMains(), .6f) ||
                    !Check(true, Scene)) return true;
                Send({EKeys::Semicolon, EKeys::N});
                Phase = EPhase::TodayDay;
                return false;
            case EPhase::TodayDay:
                if (!Test.TestTrue(TEXT("The actual asset change resets night and consumes simultaneous N"),
                    Scene.ReadWallLampCircuit().IsToday()) || !Check(false, Scene)) return true;
                Send({EKeys::L});
                Phase = EPhase::TodayNight;
                return false;
            case EPhase::TodayNight:
                if (!Check(true, Scene)) return true;
                Send({EKeys::NumPadZero});
                Phase = EPhase::Hub;
                return false;
            case EPhase::Back:
                if (!Bind(*Mode)) return true;
                Check(false, Scene);
                return true;
            case EPhase::Hub:
                return false;
            }
            return true;
        }

    private:
        enum class EPhase { Ready, NightL, TwoEdges, SameStop, DayN, NightN, Home, TodayDay, TodayNight, Hub, Back };

        bool Bind(const AFrontRoomsStructuresSP1Mode& Mode)
        {
            const auto Shell = Mode.GetScene().Shell();
            const auto* Draw = Shell.IsEmpty() ? nullptr : Shell[0].Lods[0].Get();
            if (!Test.TestNotNull(TEXT("The real SP1 district retains its original shell"), Draw)) return false;
            AActor* Owner = Draw->GetOwner();
            const auto* Root = Owner->GetRootComponent();
            TInlineComponentArray<USceneComponent*> ShellParts(Owner);
            const auto Attached = [Root,&ShellParts](const TCHAR* Name)
            {
                const auto* Match = ShellParts.FindByPredicate([Name](const auto* Part)
                    { return Part->GetFName().ToString().StartsWith(Name); });
                return Match && (*Match)->IsRegistered() && (*Match)->IsAttachedTo(Root) &&
                    (*Match)->Mobility==EComponentMobility::Static;
            };
            if (!Test.TestTrue(TEXT("SP1 keeps its authored static east-court tile and collision attached after real map travel"),
                Root && Root->Mobility==EComponentMobility::Static &&
                Attached(TEXT("SP1EastCourtAuthoredTile")) && Attached(TEXT("SP1EastCourtDryCollision")))) return false;
            TInlineComponentArray<USpotLightComponent*> AllSpots(Owner);
            TInlineComponentArray<UPointLightComponent*> AllPoints(Owner);
            Spots.Reset();
            NightPoints.Reset();
            int32 HallCount = 0;
            int32 AddedCount = 0;
            for (auto* Spot : AllSpots)
            {
                const bool bHall = Spot->ComponentHasTag(HallTag);
                HallCount += int32(bHall);
                if (Spot->ComponentHasTag(Wall::SpotFamily)) continue;
                Spots.Add({Spot, Spot->GetComponentTransform(), Spot->Intensity, bHall});
            }
            const auto SpotAt = [&](const TCHAR* Prefix, int32 Index, Night::Vec3 Position, float Power, float Range,
                float Inner, float Outer, bool bUp, Night::Vec3 Tint)
            {
                const FName Id(*FString::Printf(TEXT("%s%d"), Prefix, Index));
                auto** Found = AllSpots.FindByPredicate([Id](const auto* Light) { return Light->ComponentHasTag(Id); });
                if (!Test.TestNotNull(*Id.ToString(), Found)) return false;
                const auto* Spot = *Found;
                const FVector Direction = FVector::UpVector * (bUp ? 1. : -1.);
                ++AddedCount;
                const auto Color = FLinearColor(Tint.x, Tint.y, Tint.z);
                return Test.TestTrue(TEXT("A live added hall spot matches its source index, pose, cone and photometry"),
                    Spot->GetRelativeLocation().Equals(FrontRoomsStructuresSP1::ToWorld(Position), .01) &&
                    Spot->GetRelativeRotation().Vector().Equals(Direction, .001) &&
                    FMath::IsNearlyEqual(Spot->Intensity, Power * CandelaPerUnityIntensity) &&
                    FMath::IsNearlyEqual(Spot->AttenuationRadius, Range * 100.f) &&
                    FMath::IsNearlyEqual(Spot->InnerConeAngle, Inner) && FMath::IsNearlyEqual(Spot->OuterConeAngle, Outer) &&
                    Spot->LightColor == FrontRoomsLampLens::LinearPropertyBlockEmission(Color).ToFColor(false) &&
                    Spot->ComponentHasTag(HallTag));
            };
            for (int32 I = 0; I < int32(Night::TrofferMounts.size()); ++I)
            {
                if (Night::IsLiveTroffer(I))
                {
                    if (!SpotAt(TEXT("SP1GridTroffer"), I, Night::TrofferEmitter(Night::TrofferMounts[I]),
                        Night::TrofferIntensity, Night::TrofferRange, 48.f, 81.f, false, Night::TrofferColor)) return false;
                }
                else
                {
                    const FName Id(*FString::Printf(TEXT("SP1GridTroffer%d"), I));
                    if (!Test.TestFalse(TEXT("Each source-dead troffer has no emitter"),
                        AllSpots.ContainsByPredicate([Id](const auto* Light) { return Light->ComponentHasTag(Id); }))) return false;
                }
            }
            for (int32 I = 0; I < int32(Night::BounceOrigins.size()); ++I)
                if (!SpotAt(TEXT("SP1GridBounce"), I, Night::BounceEmitter(Night::BounceOrigins[I]),
                    Night::BounceIntensity, Night::BounceRange, 55.f, 75.f, true, Night::BounceColor)) return false;

            for (int32 Index = 0; Index < Wall::FixtureCount; ++Index)
            {
                const FName Id(*FString::Printf(TEXT("SP1WallBox%d"), Index));
                auto** Match = AllSpots.FindByPredicate([Id](const auto* Light)
                    { return Light->ComponentHasTag(Wall::SpotFamily) && Light->ComponentHasTag(Id); });
                if (!Test.TestNotNull(*Id.ToString(), Match)) return false;
                WallSpots[Index] = *Match;
                WallPose[Index] = (*Match)->GetComponentTransform();
                if (!Test.TestEqual(TEXT("Only the eight hall wall boxes belong to the night group"),
                    (*Match)->ComponentHasTag(HallTag), Index < Night::HallWallCount)) return false;
            }
            bool bLines = true;
            Night::ForEachLine(Mode.GetPath(), [&](int32 Index, Night::Vec3 P)
            {
                const FName Id(*FString::Printf(TEXT("SP1SLANightLine%d"), Index));
                auto** Found = AllPoints.FindByPredicate([Id](const auto* Light)
                    { return Light->ComponentHasTag(Id); });
                const FLinearColor Tint(Night::LineColor.x, Night::LineColor.y, Night::LineColor.z);
                if (!Test.TestTrue(TEXT("Each real SL-A point matches its source mid-frame, aqua and radius"),
                    Found && (*Found)->GetRelativeLocation().Equals(FrontRoomsStructuresSP1::ToWorld(P), .01) &&
                    (*Found)->LightColor == FrontRoomsLampLens::LinearPropertyBlockEmission(Tint).ToFColor(false) &&
                    FMath::IsNearlyEqual((*Found)->AttenuationRadius, Night::LineRange * 100.f)))
                {
                    bLines = false;
                    return;
                }
                NightPoints.Add(*Found);
            });
            Test.AddInfo(FString::Printf(TEXT("SP1 night wiring has %d original spots, %d restored grid emitters, %d dimmed targets and %d SL-A points."),
                AllSpots.Num() - AddedCount, AddedCount, HallCount, NightPoints.Num()));
            return bLines && Test.TestEqual(TEXT("Exactly 26 prior source spots remain"), AllSpots.Num() - AddedCount, 26) &&
                Test.TestEqual(TEXT("All 25 and only the original hall emitters are tagged"), HallCount, Night::HallCount) &&
                Test.TestEqual(TEXT("The 12 real SL-A sections now have their source points"), NightPoints.Num(), Night::LineCount);
        }

        bool Check(bool bNight, const FrontRoomsStructuresSP1::FScene& Scene)
        {
            if (!Test.TestEqual(TEXT("The actual SP1 night state follows the physical key/travel"), Scene.IsNight(), bNight))
                return false;
            const auto& Circuit = Scene.ReadWallLampCircuit();
            const float Dim = bNight ? Night::HallNightScale : 1.f;
            for (int32 I = 0; I < Wall::FixtureCount; ++I)
            {
                const auto* Spot = WallSpots[I].Get();
                const bool bHall = I < Night::HallWallCount;
                const float Power = (bHall ? 10.f : 4.f) * CandelaPerUnityIntensity;
                const float Arc = Circuit.IsToday() ? 1.f : Circuit.Output(I).level;
                if (!Test.TestTrue(TEXT("Wall scale composes with independent Home/aging without moving any spot"),
                    Spot && Spot->GetComponentTransform().Equals(WallPose[I], .001) &&
                    FMath::IsNearlyEqual(Spot->Intensity, Power * Arc * (bHall ? Dim : 1.f), .17f))) return false;
            }
            for (const auto& Entry : Spots)
                if (!Test.TestTrue(TEXT("Only the hall down-fill/troffer/bounce group dims and all other spots stay put"),
                    Entry.Part.IsValid() && Entry.Part->GetComponentTransform().Equals(Entry.SourcePose, .001) &&
                    FMath::IsNearlyEqual(Entry.Part->Intensity, Entry.DayCandela * (Entry.bHall ? Dim : 1.f), .01f))) return false;
            for (const auto& Entry : NightPoints)
                if (!Test.TestTrue(TEXT("The real SL-A emitters switch with night while staying separate from the slide geometry"),
                    Entry.IsValid() && Entry->GetVisibleFlag() == bNight &&
                    FMath::IsNearlyEqual(Entry->Intensity, bNight ? Night::LineIntensity * CandelaPerUnityIntensity : 0.f))) return false;
            return true;
        }

        FAutomationTestBase& Test;
        const double Deadline = FPlatformTime::Seconds() + 125.;
        EPhase Phase = EPhase::Ready;
        uint64 NextFrame = 0;
        TArray<FSpot> Spots;
        TArray<TWeakObjectPtr<UPointLightComponent>> NightPoints;
        TStaticArray<TWeakObjectPtr<USpotLightComponent>, Wall::FixtureCount> WallSpots;
        TStaticArray<FTransform, Wall::FixtureCount> WallPose;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP1NightLightsPlay, "FrontRooms.Structures.SP1.NightLights.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP1NightLightsPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP1NightPlay(*this));
    return true;
}

#endif
