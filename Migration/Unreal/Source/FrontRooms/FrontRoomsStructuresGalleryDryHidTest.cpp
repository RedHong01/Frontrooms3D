#include "FrontRoomsStructuresDryHidSession.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresSP1Mode.h"
#include "FrontRoomsStructuresSP2Mode.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameInstance.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Dry = FrontRoomsGalleryDryHid;
    namespace Gallery = FrontRoomsStructuresGallery;
    namespace WellArt = FrontRoomsStructuresWellLowerFixtures;
    constexpr Dry::LampId SlideLamp{3};
    constexpr Dry::District SlideDistrict = Dry::District::Slide;
    constexpr Dry::District WellDistrict = Dry::District::Well;
    const FName LensEmission(TEXT("TitleLensEmission"));

    bool IsLensAt(const UMaterialInstanceDynamic* Lens, const FLinearColor& Authored, const Dry::hid::HidOutput& Out)
    {
        const auto& C=Out.tint;
        const auto Expected=FrontRoomsLampLens::LinearPropertyBlockEmission(Authored*FLinearColor(C[0],C[1],C[2])*Out.level);
        FLinearColor Value=FLinearColor::Black;
        return Lens && Lens->GetVectorParameterValue(FMaterialParameterInfo(LensEmission),Value) && Value.Equals(Expected,.004f);
    }

    const UMaterialInstanceDynamic* SlideLens(const FrontRoomsStructuresSP1::FScene& Scene)
    {
        const auto Shell=Scene.Shell();
        const auto* Rim=Shell.IsEmpty()?nullptr:Shell[0].Lods[0].Get();
        if (!Rim) return nullptr;
        TInlineComponentArray<UStaticMeshComponent*> Parts(Rim->GetOwner());
        for (const auto* Part:Parts)
            if (Part->ComponentHasTag(FrontRoomsStructuresSP1WallBoxes::NewLens) &&
                Part->ComponentHasTag(TEXT("SP1WallBox3")))
                return Cast<UMaterialInstanceDynamic>(Part->GetMaterial(0));
        return nullptr;
    }

    const WellArt::FFixture* SteadyWellLamp(TConstArrayView<WellArt::FFixture> Fixtures, Dry::LampId& Key)
    {
        Key={};
        for (const auto& Lamp:Fixtures)
        {
            if (Lamp.Fit!=WellArt::EFit::WallBox) continue;
            if (Lamp.ArcMode==frontrooms::migration::ModuleLamp::Steady) return &Lamp;
            ++Key.authored;
        }
        return nullptr;
    }

    class FGalleryDryHidPlay final : public IAutomationLatentCommand
    {
        enum class EStep { Hub, Slide, SlideDrop, Well, WellPeriod, WellDrop, WaitInHub, ReturnSlide, ReturnWell };
        FAutomationTestBase& Test;
        const bool bOldFixed=FApp::UseFixedTimeStep();
        const double OldDelta=FApp::GetFixedDeltaTime();
        const double Deadline=FPlatformTime::Seconds()+160.;
        EStep Step=EStep::Hub;
        uint64 ReadyFrame=0;
        float SlideCool=0.f;
        float WellCool=0.f;
        double HubAt=-1.;

        bool CheckRestored(const std::optional<Dry::LampSnapshot>& Saved, const Dry::hid::HidState& Live,
            const Dry::hid::HidOutput& Published, float BeforeTravel)
        {
            return Test.TestTrue(TEXT("Travel captures the exact warm tint and preserves the arc through inactive district time"),
                Saved && !Saved->arc.arc && Saved->arc.warm==0.f && Saved->arc.drift==Live.drift &&
                Saved->arc.cycle==Live.cycle && Saved->arc.cool<=BeforeTravel+.001f &&
                Saved->arc.cool>=BeforeTravel-.18f && !Live.arc && Live.warm==0.f &&
                Live.cool<=Saved->arc.cool+.001f && Live.cool>=Saved->arc.cool-.42f &&
                Saved->published.level==.15f && Published.level==Saved->published.level &&
                Saved->published.tint==Dry::hid::Color{1.f,.78f,.55f} && Published.tint==Saved->published.tint);
        }

    public:
        explicit FGalleryDryHidPlay(FAutomationTestBase& InTest):Test(InTest)
        {
            FApp::SetFixedDeltaTime(1./60.);
            FApp::SetUseFixedTimeStep(true);
        }
        ~FGalleryDryHidPlay() override
        {
            FApp::SetUseFixedTimeStep(bOldFixed);
            FApp::SetFixedDeltaTime(OldDelta);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The Gallery dry HID real travel stopped at phase %d."),int32(Step)));
                return true;
            }
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            if (!Player || !Player->GetPawn() || !Viewport->Viewport || GFrameCounter<ReadyFrame) return false;

            const auto Tap=[&](EStep Next,std::initializer_list<FKey> Keys)
            {
                for (const auto Event:{IE_Pressed,IE_Released})
                    for (const auto& Key:Keys)
                        Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                            Key,Event,FPlatformTime::Cycles64()));
                Step=Next;
                ReadyFrame=GFrameCounter+6;
                return false;
            };

            const auto Package=UWorld::RemovePIEPrefix(World->GetOutermost()->GetName());
            const auto* Slide=World->GetAuthGameMode<AFrontRoomsStructuresSP1Mode>();
            const auto* Well=World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>();
            auto* Session=World->GetGameInstance()->GetSubsystem<UFrontRoomsStructuresDryHidSession>();
            if (!Test.TestNotNull(TEXT("The real client owns the typed GameInstance subsystem"),Session)) return true;

            switch (Step)
            {
            case EStep::Hub:
                if (Package!=Gallery::HubPath) return false;
                if (!Test.TestTrue(TEXT("Start the real gallery with authored NEW and Game lamps"),
                    !Gallery::AssetsToday(*World) && Gallery::GameLampModes(*World))) return true;
                return Tap(EStep::Slide,{EKeys::NumPadOne});
            case EStep::Slide:
                if (!Slide) return false;
                if (!Test.TestTrue(TEXT("Fresh SP1 enters with a lit original dry HID"),
                    Slide->ReadPoolMains()==1.f && Slide->GetScene().ReadWallLampCircuit().Arc(SlideLamp.authored).arc))
                    return true;
                return Tap(EStep::SlideDrop,{EKeys::Home});
            case EStep::SlideDrop:
            {
                if (!Slide) return false;
                const auto& Scene=Slide->GetScene();
                const auto& Circuit=Scene.ReadWallLampCircuit();
                SlideCool=Circuit.Arc(SlideLamp.authored).cool;
                if (!Test.TestTrue(TEXT("Actual Home drops SP1 before the outgoing numbered travel"),
                    Slide->ReadPoolMains()==.6f && SlideCool>7.5f &&
                    IsLensAt(SlideLens(Scene),FLinearColor(.9f,.97f,1.f)*1.65f,Circuit.Output(SlideLamp.authored))))
                    return true;
                return Tap(EStep::Well,{EKeys::NumPadTwo});
            }
            case EStep::Well:
                if (!Well) return false;
                if (!Test.TestTrue(TEXT("The SP1 dip never affects another dry district's line"),
                    Well->ReadPoolMains()==1.f)) return true;
                return Tap(EStep::WellPeriod,{EKeys::Home,EKeys::Period});
            case EStep::WellPeriod:
                if (!Well) return false;
                if (!Test.TestTrue(TEXT("Actual SP2 Period still beats Home in the same frame"),
                    Well->ReadPoolMains()==1.f && !Gallery::GameLampModes(*World))) return true;
                return Tap(EStep::WellDrop,{EKeys::Home});
            case EStep::WellDrop:
            {
                if (!Well) return false;
                Dry::LampId LampId;
                const auto* Lamp=SteadyWellLamp(Well->GetLowerFixtures().GetFixtures(),LampId);
                if (!Test.TestTrue(TEXT("The real SP2 Home drops its own mounted spot and lens"),
                    Lamp && Well->ReadPoolMains()==.6f && Lamp->Arc.cool>7.5f &&
                    IsLensAt(Lamp->LensDrive.Get(),Lamp->AuthoredLens,Lamp->ArcSample))) return true;
                WellCool=Lamp->Arc.cool;
                return Tap(EStep::WaitInHub,{EKeys::NumPadZero});
            }
            case EStep::WaitInHub:
                if (Package!=Gallery::HubPath) return false;
                if (HubAt<0.) HubAt=World->GetTimeSeconds();
                if (World->GetTimeSeconds()-HubAt<1.45) return false;
                return Tap(EStep::ReturnSlide,{EKeys::NumPadOne});
            case EStep::ReturnSlide:
            {
                if (!Slide) return false;
                const auto& Scene=Slide->GetScene();
                const auto& Circuit=Scene.ReadWallLampCircuit();
                if (!Test.TestTrue(TEXT("The returned SP1 has normal mains and the gallery's selected Steady mode"),
                    Slide->ReadPoolMains()==1.f && !Gallery::GameLampModes(*World)) ||
                    !CheckRestored(Session->RestoreLamp(*World,SlideDistrict,SlideLamp),Circuit.Arc(SlideLamp.authored),
                        Circuit.Output(SlideLamp.authored),SlideCool) ||
                    !Test.TestTrue(TEXT("The restored SP1 output is published on the replacement real lens"),
                        IsLensAt(SlideLens(Scene),FLinearColor(.9f,.97f,1.f)*1.65f,Circuit.Output(SlideLamp.authored))))
                    return true;
                return Tap(EStep::ReturnWell,{EKeys::NumPadTwo});
            }
            case EStep::ReturnWell:
            {
                if (!Well) return false;
                const auto Fixtures=Well->GetLowerFixtures().GetFixtures();
                Dry::LampId LampId;
                const auto* Lamp=SteadyWellLamp(Fixtures,LampId);
                if (!Test.TestTrue(TEXT("The returned SP2 retains the selected mode and its absolute cutoff expired in Hub"),
                    Lamp && Well->ReadPoolMains()==1.f && !Gallery::GameLampModes(*World)) ||
                    !CheckRestored(Session->RestoreLamp(*World,WellDistrict,LampId),Lamp->Arc,Lamp->ArcSample,WellCool) ||
                    !Test.TestTrue(TEXT("The saved SP2 output is published on the replacement real lens"),
                        IsLensAt(Lamp->LensDrive.Get(),Lamp->AuthoredLens,Lamp->ArcSample)))
                    return true;
                const bool bAnyFollower=Fixtures.FindByPredicate([](const auto& Fixture)
                    {return Fixture.Fit==WellArt::EFit::Follow;})!=nullptr;
                bool bFollowersMatch=bAnyFollower;
                for (const auto& Fill:Fixtures)
                    if (Fill.Fit==WellArt::EFit::Follow)
                        bFollowersMatch&=Fixtures.IsValidIndex(Fill.Leader) &&
                            Fill.ArcSample.level==Fixtures[Fill.Leader].ArcSample.level &&
                            Fill.ArcSample.tint==Fixtures[Fill.Leader].ArcSample.tint;
                Test.TestTrue(TEXT("The native SP2 fill receivers derive all restored levels and tints from their original leaders"),
                    bFollowersMatch);
                return true;
            }
            }
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsGalleryDryHidPlayTest,"FrontRooms.Structures.Gallery.DryHid.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsGalleryDryHidPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FGalleryDryHidPlay(*this));
    return true;
}

#endif
