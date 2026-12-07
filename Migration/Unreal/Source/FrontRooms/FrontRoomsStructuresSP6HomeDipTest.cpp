#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "Algo/Find.h"
#include "Components/LocalLightComponent.h"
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

namespace FrontRoomsSP6HomeDip
{
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Pool=FrontRoomsStructuresSP6PoolFixtures;
    namespace Dome=FrontRoomsStructuresSP6DomeBFixtures;
    namespace Special=FrontRoomsLampSpecialMaterials;
    constexpr auto GlowPart=Special::EPart::WallBoxGlow;

    enum class EPhase { Ready, BWithShiftedHome, Dip, LineBack, Restrike, Warm, Full, Today, TodayHome, NewWhileLineLow };

    void Key(APlayerController& Player,FViewport& View,FKey Button,EInputEvent Event)
    {
        Player.InputKey(FInputKeyEventArgs(&View,FInputDeviceId::CreateFromInternalId(0),Button,Event,FPlatformTime::Cycles64()));
    }

    void Tap(APlayerController& Player,FViewport& View,FKey Button)
    {
        Key(Player,View,Button,IE_Pressed);
        Key(Player,View,Button,IE_Released);
    }

    const Pool::FFixture* Find(TConstArrayView<Pool::FFixture> Fixtures,int32 Ordinal)
    {
        return Algo::FindByPredicate(Fixtures,[Ordinal](const auto& Fixture){ return Fixture.SourceOrdinal==Ordinal; });
    }

    bool Reads(UMaterialInstanceDynamic* Material,FName Parameter,const FLinearColor& Expected)
    {
        FLinearColor Actual;
        return Material && Material->GetVectorParameterValue(FMaterialParameterInfo(Parameter),Actual) && Actual.Equals(Expected,.05f);
    }

    class FPlayback final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const bool bOldFixed=FApp::UseFixedTimeStep();
        const double OldDelta=FApp::GetFixedDeltaTime();
        const double Deadline=FPlatformTime::Seconds()+135.;
        EPhase Phase=EPhase::Ready;
        uint64 NextFrame=0;
        float Start=0.f;
        float BIntensity=0.f;
        TWeakObjectPtr<ULocalLightComponent> BLight;

        bool Quartz(const FrontRoomsStructuresSP6::FScene& Scene)
        {
            const auto Rig=Scene.PoolFixtures.Fixtures();
            int32 WallCount=0,FollowCount=0;
            bool bOk=true;
            for(const auto& Lamp:Rig)
            {
                if(Lamp.Leader!=INDEX_NONE)
                {
                    ++FollowCount;
                    const auto& Leader=Rig[Lamp.Leader];
                    bOk &= Lamp.Light.IsValid() && Lamp.Output.level==Leader.Output.level && Lamp.Output.tint==Leader.Output.tint &&
                        (!Lamp.Light->IsVisible() || FMath::IsNearlyEqual(Lamp.Light->Intensity,Lamp.Peak*Lamp.Budget*Lamp.Output.level,.02f));
                    continue;
                }
                if(!Lamp.bWallBox) continue;
                ++WallCount;
                const bool bDead=Lamp.Mode==frontrooms::migration::ModuleLamp::Dead;
                const bool bDome=Dome::Source::AWallBox(Lamp.SourceOrdinal);
                const FLinearColor Tint(Lamp.Output.tint[0],Lamp.Output.tint[1],Lamp.Output.tint[2]);
                const auto Emission=FrontRoomsLampLens::LinearPropertyBlockEmission(Lamp.Tint*Tint*(1.65f*Lamp.Output.level));
                bOk &= Lamp.Light.IsValid() && Lamp.Lens.IsValid() && Lamp.Lens->IsRegistered() &&
                    (bDead ? Lamp.Output.level==0.f :
                        !Lamp.Arc.arc && Lamp.Output.level==.15f && Tint.Equals(FLinearColor(1.f,.78f,.55f),.001f)) &&
                    Reads(Lamp.LensDrive.Get(),TEXT("TitleLensEmission"),Emission) &&
                    (!Lamp.Glow.IsValid() || Reads(Lamp.GlowDrive.Get(),TEXT("LampGlowDrive"),Special::RelativeGlowDrive(GlowPart,Emission))) &&
                    (!bDome || (!Lamp.Light->IsVisible() && !Lamp.Lens->IsVisible()));
            }
            Test.AddInfo(FString::Printf(TEXT("SP6 native Home: %d P1-A wall arcs and %d registered dry followers sampled."),WallCount,FollowCount));
            return Test.TestEqual(TEXT("Original travel map includes the 14 core and seven Casbah wall fixtures"),WallCount,21) &&
                Test.TestTrue(TEXT("Registered dry wall, lens, ceiling and follower remain on the original circuit"),FollowCount==15 && bOk);
        }

        void Wait(EPhase Next)
        {
            Phase=Next;
            NextFrame=GFrameCounter+8;
        }

    public:
        explicit FPlayback(FAutomationTestBase& InTest):Test(InTest)
        {
            FApp::SetFixedDeltaTime(1./60.);
            FApp::SetUseFixedTimeStep(true);
        }

        ~FPlayback() override
        {
            FApp::SetUseFixedTimeStep(bOldFixed);
            FApp::SetFixedDeltaTime(OldDelta);
        }

        bool Update() override
        {
            if(FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("The real SP6 client timed out during phase %d."),int32(Phase)));
                return true;
            }
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            if(!Mode || !Player || !Player->GetPawn<AFrontRoomsStructuresSP6DomeWalker>() || !Viewport->Viewport || GFrameCounter<NextFrame)
                return false;
            const auto& Scene=Mode->GetDome();
            if(!Scene.Owner.IsValid()) return false;
            const auto Rig=Scene.PoolFixtures.Fixtures();
            const auto* A=Find(Rig,36);
            const auto* Follow=Find(Rig,7);
            if(!Test.TestTrue(TEXT("The dry SP6 travel map owns the steady dome wall lamp and first original dry follower"),
                Mode->HasApproach() && A && A->bWallBox && Follow && Follow->Leader!=INDEX_NONE)) return true;
            const auto& Leader=Rig[Follow->Leader];
            auto& View=*Viewport->Viewport;
            const float Now=static_cast<float>(World->GetTimeSeconds());
            switch(Phase)
            {
            case EPhase::Ready:
                if(!Test.TestTrue(TEXT("SP6 starts as NEW, Dome A, with an intact original arc"),
                    !Gallery::AssetsToday(*World) && !Scene.DomeB.IsBEnabled() && A->Arc.arc && A->Output.level==1.f)) return true;
                Key(*Player,View,EKeys::LeftShift,IE_Pressed);
                Tap(*Player,View,EKeys::Home);
                Tap(*Player,View,EKeys::L);
                Wait(EPhase::BWithShiftedHome);
                return false;
            case EPhase::BWithShiftedHome:
                if(!Test.TestTrue(TEXT("Shift+Home leaves the arc lit and allows the simultaneous L to select Dome B"),
                    Scene.DomeB.IsBEnabled() && A->Arc.arc && A->Output.level==1.f)) return true;
                for(const auto& Fixture:Scene.DomeB.Fixtures())
                    if(auto* Light=Fixture.Light.Get(); Light && Light->IsVisible())
                    {
                        BLight=Light;
                        BIntensity=Light->Intensity;
                        break;
                    }
                if(!Test.TestTrue(TEXT("Dome B has an independent actual emitter"),BLight.IsValid() && BIntensity>0.f)) return true;
                Key(*Player,View,EKeys::LeftShift,IE_Released);
                Tap(*Player,View,EKeys::Home);
                Tap(*Player,View,EKeys::L);
                Start=Now;
                Wait(EPhase::Dip);
                return false;
            case EPhase::Dip:
                if(!Test.TestTrue(TEXT("Home wins over the simultaneous L and keeps the separate Dome B emitter intact"),
                    Scene.DomeB.IsBEnabled() && BLight.IsValid() && BLight->IsVisible() && BLight->Intensity==BIntensity) ||
                    !Quartz(Scene)) return true;
                Phase=EPhase::LineBack;
                return false;
            case EPhase::LineBack:
                if(Now-Start<1.45f) return false;
                Tap(*Player,View,EKeys::L);
                Wait(EPhase::Restrike);
                return false;
            case EPhase::Restrike:
                if(!Test.TestTrue(TEXT("Returning to Dome A restores the visible box at its current arc output"),
                    !Scene.DomeB.IsBEnabled() && A->Lens->IsVisible())) return true;
                if(Now-Start<8.45f) return false;
                if(!Test.TestTrue(TEXT("The hidden arc continued to cool and restrikes after eight seconds"),
                    A->Arc.arc && A->Arc.warm>0.f && A->Arc.warm<.05f && A->Output.level==.15f && Follow->Output.level==Leader.Output.level))
                    return true;
                Phase=EPhase::Warm;
                return false;
            case EPhase::Warm:
                if(Now-Start<24.1f) return false;
                if(!Test.TestTrue(TEXT("Warm-up uses the original blue-green ramp and dry follower output"),
                    A->Arc.warm>.64f && A->Arc.warm<.71f && A->Output.level>.73f && A->Output.level<.80f &&
                    Follow->Output.tint==Leader.Output.tint)) return true;
                Phase=EPhase::Full;
                return false;
            case EPhase::Full:
                if(Now-Start<32.45f) return false;
                Test.AddInfo(FString::Printf(TEXT("SP6 at full restrike: arc %.6f, last published intensity %.6f."),
                    A->Arc.warm,A->Output.level));
                if(!Test.TestTrue(TEXT("The dry SP6 arc completes its source 24-second warm-up and writes within the source output threshold"),
                    A->Arc.warm==1.f && FMath::IsNearlyEqual(A->Output.level,1.f,.004f))) return true;
                Tap(*Player,View,EKeys::L);
                Tap(*Player,View,EKeys::Home);
                Start=Now;
                Wait(EPhase::Today);
                return false;
            case EPhase::Today:
                if(!Test.TestTrue(TEXT("A second dip is active before the real same-district variant rebuild"),
                    !Scene.DomeB.IsBEnabled() && !A->Arc.arc && A->Output.level==.15f)) return true;
                Tap(*Player,View,EKeys::Semicolon);
                Wait(EPhase::TodayHome);
                Tap(*Player,View,EKeys::Home);
                return false;
            case EPhase::TodayHome:
                if(!Test.TestTrue(TEXT("Same-frame semicolon switches to TODAY and the new instance stays at normal mains"),
                    Gallery::AssetsToday(*World) && A->Arc.arc && A->Output.level==1.f)) return true;
                Tap(*Player,View,EKeys::Home);
                Tap(*Player,View,EKeys::L);
                Phase=EPhase::NewWhileLineLow;
                NextFrame=GFrameCounter+5;
                return false;
            case EPhase::NewWhileLineLow:
                if(Gallery::AssetsToday(*World))
                {
                    if(!Test.TestTrue(TEXT("TODAY rejects Home and still blocks the simultaneous L"),
                        A->Arc.arc && A->Output.level==1.f && !Scene.DomeB.IsBEnabled())) return true;
                    Tap(*Player,View,EKeys::Semicolon);
                    NextFrame=GFrameCounter+5;
                    return false;
                }
                Test.TestTrue(TEXT("Returning to NEW before the cutoff reuses the in-district dip line"),
                    Now-Start<1.2f && A->Output.level==.15f && !A->Arc.arc);
                return true;
            }
            return true;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6HomeDipPlayTest,"FrontRooms.Structures.SP6.HomeDip.Play",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP6HomeDipPlayTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FrontRoomsSP6HomeDip::FPlayback(*this));
    return true;
}

#endif
