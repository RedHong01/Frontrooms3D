#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP6DomeBFixtures.h"
#include "FrontRoomsTracedLight.h"

#include "Components/LocalLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "EngineUtils.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    using namespace FrontRoomsStructuresSP6DomeBFixtures;

    struct FShared
    {
        TWeakObjectPtr<ULocalLightComponent> Light;
        bool bOn=false,bShadow=false;
        float Candela=0.f;
    };

    class FDomeBPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FDomeBPlay(FAutomationTestBase& TestOwner): Test(TestOwner),Deadline(FPlatformTime::Seconds()+45.) {}

        bool Update() override
        {
            auto* Viewport=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Viewport?Viewport->GetWorld():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP6 Dome B native L test waited for the named map or fixture set at step %d."),Step));
                return true;
            }
            if (!Player || !Player->GetPawn() || !Viewport->Viewport || !World->GetMapName().EndsWith(TEXT("Structures_SP6_Dome")))
                return false;
            if (World->GetTimeSeconds()<WaitUntil) return false;
            if (Step==0)
            {
                if (++Settle<8) return false;
                if (!FindParts(*World) || !Check(false)) return true;
                SendL(*Player,*Viewport);
                WaitUntil=World->GetTimeSeconds()+.2;
            }
            else if (Step==1)
            {
                if (!Check(true) || !SameShared()) return true;
                SendL(*Player,*Viewport);
                WaitUntil=World->GetTimeSeconds()+.2;
            }
            else
            {
                Check(false);
                SameShared();
                return true;
            }
            ++Step;
            return false;
        }

    private:
        static void SendL(APlayerController& Player,UGameViewportClient& Viewport)
        {
            for (const auto Event:{IE_Pressed,IE_Released})
                Player.InputKey(FInputKeyEventArgs(Viewport.Viewport,FInputDeviceId::CreateFromInternalId(0),
                    EKeys::L,Event,FPlatformTime::Cycles64()));
        }

        bool FindParts(UWorld& World)
        {
            for (TActorIterator<AActor> It(&World);It;++It)
            {
                TInlineComponentArray<ULocalLightComponent*> Lights(*It);
                for (auto* Light:Lights)
                {
                    if (Light->ComponentHasTag(ATag)) A.Add(Light);
                    if (Light->ComponentHasTag(BTag)) B.Add(Light);
                    if (Light->ComponentHasTag(SouthernTag)) South=Light;
                    if (Light->ComponentHasTag(SharedOculusTag)) OriginalOculus=Light;
                    if (Light->ComponentHasTag(SharedTag))
                        Shared.Add({Light,Light->IsVisible(),Light->CastShadows!=0,Light->Intensity});
                }
                TInlineComponentArray<UStaticMeshComponent*> Meshes(*It);
                for (auto* Part:Meshes)
                {
                    if (Part->ComponentHasTag(AArtTag)) AArt.Add(Part);
                    if (Part->ComponentHasTag(HardwareTag)) BArt.Add(Part);
                    if (Part->ComponentHasTag(DiffuserTag)) Diffuser=Part;
                }
            }
            return Test.TestTrue(TEXT("Real loaded map exposes exactly four replaced A lights, nine B lights and fourteen original shared lights"),
                A.Num()==4 && B.Num()==9 && Shared.Num()==14 && South.IsValid() && OriginalOculus.IsValid()) &&
                Test.TestTrue(TEXT("Real loaded hardware contains the original A lamps and B round lenses, four arms and oculus"),
                    AArt.Num()>=8 && BArt.Num()==21 && Diffuser.IsValid());
        }

        bool Check(bool bWanted) const
        {
            bool bOkay=true;
            for (const auto& Light:A)
                bOkay&=Light.IsValid() && Light->IsVisible()!=bWanted;
            for (const auto& Light:B)
                bOkay&=Light.IsValid() && Light->IsVisible()==bWanted;
            for (const auto& Part:AArt)
                bOkay&=Part.IsValid() && Part->IsVisible()!=bWanted;
            for (const auto& Part:BArt)
                bOkay&=Part.IsValid() && Part->IsVisible()==bWanted &&
                    Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision;
            bOkay&=South.IsValid() && South->CastShadows==bWanted;
            bOkay&=Diffuser.IsValid() && Diffuser->IsVisible()==bWanted &&
                Diffuser->GetRelativeLocation().Equals(FVector(4350.,150.,719.2),.05);
            if (Diffuser.IsValid() && Diffuser->GetStaticMesh())
                bOkay&=(Diffuser->GetStaticMesh()->GetBoundingBox().GetSize()*Diffuser->GetRelativeScale3D()).Equals(FVector(120.,120.,.4),.025);
            return Test.TestTrue(bWanted?TEXT("Native L atomically activates B hardware/direct lights and its forced south shadow"):
                TEXT("Default/returned A shows its four original fixtures with all B hardware disabled"),bOkay);
        }

        bool SameShared() const
        {
            bool bOkay=OriginalOculus.IsValid() && OriginalOculus->IsVisible();
            for (const auto& Original:Shared)
                bOkay&=Original.Light.IsValid() && Original.Light->IsVisible()==Original.bOn &&
                    Original.Light->CastShadows==Original.bShadow &&
                    FMath::IsNearlyEqual(Original.Light->Intensity,Original.Candela,.02f);
            return Test.TestTrue(TEXT("Original oculus, B2, and B4-M retain their own native power and shadow state throughout L"),bOkay);
        }

        const FrontRoomsTracedLight::FPaintedForTest Painted; // It reads the source's shadow turns.
        FAutomationTestBase& Test;
        double Deadline,WaitUntil=0.;
        int32 Step=0,Settle=0;
        TArray<TWeakObjectPtr<ULocalLightComponent>> A,B;
        TArray<TWeakObjectPtr<UStaticMeshComponent>> AArt,BArt;
        TArray<FShared> Shared;
        TWeakObjectPtr<ULocalLightComponent> South,OriginalOculus;
        TWeakObjectPtr<UStaticMeshComponent> Diffuser;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP6DomeBPlay,"FrontRooms.Structures.SP6.DomeB.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP6DomeBPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FDomeBPlay(*this));
    return true;
}
#endif
