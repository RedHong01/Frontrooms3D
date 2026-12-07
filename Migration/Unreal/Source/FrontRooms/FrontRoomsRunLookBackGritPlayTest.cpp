#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsRunStudy.h"
#include "FrontRoomsRecedingRun.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/WorldSettings.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "RHI.h"

namespace
{
    namespace Look = frontrooms::migration::run_recede::look_back;
    using FSample = FrontRoomsRunGrit::FPixelSample;
    const FVector PlateCenter(3180.,-36.,218.);
    const FVector PlateExtent(2.5,37.,44.);

    struct FDelta
    {
        int32 Inside = 0;
        int32 Outside = 0;
        float Peak = 0.f;
        float PeakBefore = 0.f;
        bool bFinite = true;
    };

    FDelta Compare(const FSample& Sample)
    {
        FDelta Out;
        for (int32 Y=0; Y<Sample.PrimarySize.Y; ++Y)
            for (int32 X=0; X<Sample.PrimarySize.X; ++X)
            {
                const int32 I=Y*Sample.PrimarySize.X+X;
                const FLinearColor& A=Sample.Before[I];
                const FLinearColor& B=Sample.After[I];
                Out.bFinite &= FMath::IsFinite(A.R) && FMath::IsFinite(A.G) && FMath::IsFinite(A.B) &&
                    FMath::IsFinite(B.R) && FMath::IsFinite(B.G) && FMath::IsFinite(B.B);
                const float Difference=FMath::Max3(FMath::Abs(B.R-A.R),FMath::Abs(B.G-A.G),FMath::Abs(B.B-A.B));
                Out.Peak=FMath::Max(Out.Peak,Difference);
                Out.PeakBefore=FMath::Max(Out.PeakBefore,FMath::Max3(A.R,A.G,A.B));
                if (Difference<=.00008f) continue;
                if (Sample.ControlRect.Contains(FIntPoint(X,Y))) ++Out.Inside;
                else ++Out.Outside;
            }
        return Out;
    }

    class FGritViewport final : public IAutomationLatentCommand
    {
    public:
        FGritViewport(FAutomationTestBase& InTest,float InScale)
            : Test(InTest), Scale(InScale), Deadline(FPlatformTime::Seconds()+70.)
        {}

        ~FGritViewport() override
        {
            if (AWorldSettings* Settings=ThrottledWorld.Get()) Settings->SetTimeDilation(OldDilation);
            if (AActor* Owner=SlabOwner.Get()) Owner->Destroy();
            if (ScaleVariable) ScaleVariable->SetWithCurrentPriority(OldScale);
        }

        bool Update() override
        {
            const auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsRunStudyMode>() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            auto* Pawn=Player ? Cast<AFrontRoomsRunStudyWalker>(Player->GetPawn()) : nullptr;
            const auto* Mechanism=Mode ? Mode->GetMechanism() : nullptr;
            const auto* State=Mechanism ? Mechanism->GetLookBack() : nullptr;
            const auto* Grit=Mode ? Mode->GetLookBackGrit() : nullptr;
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP7 grit live viewport timed out at %d, emitted %d, active %d, scale %.1f."),
                    Step,Grit?Grit->GetEmitted():-1,Grit?Grit->GetAlive():-1,Scale));
                return true;
            }
            if (!Pawn || !Mechanism || !Viewport->Viewport) return false;
            if (!Test.TestNotNull(TEXT("Look Back live world"),State) ||
                !Test.TestNotNull(TEXT("Real DX12 grit host and atlas loaded"),Grit)) return true;

            const auto PutWalker=[&](double X,double Pitch,double Yaw)
            {
                Pawn->GetCharacterMovement()->StopMovementImmediately();
                Pawn->SetActorLocation(FVector(X,0.,90.),false,nullptr,ETeleportType::TeleportPhysics);
                Player->SetControlRotation(FRotator(Pitch,Yaw,0.));
            };
            const auto Request=[&]()
            {
                Sample=MakeShared<FSample,ESPMode::ThreadSafe>(FBox::BuildAABB(PlateCenter,PlateExtent));
                Grit->RequestPixelSample(Sample.ToSharedRef());
            };
            switch (Step)
            {
            case 0:
                if (!Test.TestTrue(TEXT("The authoritative run starts at the 27 m line with an empty emitter"),
                    State->HeadLine()==27.f && State->Steps()==0 && Grit->GetEmitted()==0)) return true;
                ScaleVariable=IConsoleManager::Get().FindConsoleVariable(TEXT("r.ScreenPercentage"));
                if (!Test.TestNotNull(TEXT("Native viewport render percentage"),ScaleVariable)) return true;
                OldScale=ScaleVariable->GetFloat();
                ScaleVariable->SetWithCurrentPriority(Scale);
                PutWalker(1450.,0.,0.);
                ++Step;
                return false;

            case 1:
                if (Mechanism->GetLookBackClock()<.25f) return false;
                Request();
                ++Step;
                return false;

            case 2:
                if (!Sample->Ready.Load()) return false;
                if (!AssertSample(TEXT("Before the first unseen step"),false) ||
                    !Test.TestTrue(TEXT("The empty native draw changes zero scene pixels"),
                        Metrics.Peak==0.f && Grit->GetEmitted()==0)) return true;
                Player->SetControlRotation(FRotator(0.,180.,0.));
                ++Step;
                return false;

            case 3:
                if (State->Steps()==0) return false;
                if (!Test.TestTrue(TEXT("The real rear view moves the head and leaves it hanging at 33 m"),
                    State->TailState()==Look::TailPhase::Hanging && State->HeadLine()==33.f && Grit->GetEmitted()==0)) return true;
                PutWalker(3080.,18.,0.);
                ++Step;
                return false;

            case 4:
                if (Grit->GetEmitted()<640 || State->TailClock()<State->Geometry().LastLand()+.18f) return false;
                if (!Test.TestTrue(TEXT("The authored 17 landings and one sill emit exactly 640 grains"),
                    Grit->GetEmitted()==640 && Grit->GetAlive()==640)) return true;
                BeginSlow(*World);
                Request();
                ++Step;
                return false;

            case 5:
                if (!Sample->Ready.Load()) return false;
                if (!AssertSample(TEXT("All beds and the sill in the actual player view"),true) ||
                    !Test.TestTrue(TEXT("Renderer changes pixels both inside and outside the staged slab area"),
                        Metrics.Inside>=2 && Metrics.Outside>=3 && Metrics.Peak>.00012f)) return true;
                if (!MountSlab(*World)) return true;
                StagedAt=GFrameCounter;
                ++Step;
                return false;

            case 6:
                if (GFrameCounter<StagedAt+3) return false;
                Request();
                ++Step;
                return false;

            case 7:
                if (!Sample->Ready.Load()) return false;
                if (!AssertSample(TEXT("Same view with a real foreground depth writer"),true) ||
                    !Test.TestTrue(TEXT("The opaque slab blocks grit within its interior while nearby unblocked pixels still show it"),
                        Metrics.Inside==0 && Metrics.Outside>=3 && Metrics.Peak>.00012f)) return true;
                EndSlow();
                if (auto* Slab=SlabOwner.Get()) Slab->Destroy();
                SlabOwner.Reset();
                ++Step;
                return false;

            case 8:
                if (Grit->GetAlive()>0) return false;
                if (!Test.TestTrue(TEXT("All 640 were retained as emitted and expired under the live game clock"),
                    Grit->GetEmitted()==640 && Mechanism->GetLookBackGritClock()>LastActiveClock+2.f)) return true;
                Request();
                ++Step;
                return false;

            default:
                if (!Sample->Ready.Load()) return false;
                if (AssertSample(TEXT("Same player view after the restored lifetime has expired"),false))
                    Test.TestTrue(TEXT("Expired ring produces no change to any raw scene pixel"),Metrics.Peak==0.f);
                return true;
            }
        }

    private:
        bool AssertSample(const TCHAR* Name,bool bLive)
        {
            const auto Size=Sample->PrimarySize;
            if (!Test.TestTrue(Name,Sample->bReadSucceeded && Size.X>0 && Size.Y>0 &&
                Sample->Before.Num()==Size.X*Size.Y && Sample->After.Num()==Sample->Before.Num() &&
                Sample->OutputSize.X>0 && Sample->OutputSize.Y>0)) return false;
            Metrics=Compare(*Sample);
            const double ReadScale=100.*Size.X/Sample->OutputSize.X;
            const double ReadScaleY=100.*Size.Y/Sample->OutputSize.Y;
            Test.AddInfo(FString::Printf(TEXT("%s | %.2f%% x %.2f%% | primary %dx%d | clock %.4f | live %d | lights %d | atlas %d | inside %d | outside %d | max %.8f"),
                Name,ReadScale,ReadScaleY,Size.X,Size.Y,Sample->Clock,Sample->Count,Sample->NumLights,
                Sample->bAtlasIsReady,Metrics.Inside,Metrics.Outside,Metrics.Peak));
            if (bLive) LastActiveClock=Sample->Clock;
            return Test.TestTrue(TEXT("Same-frame native raw color and primary percentage match the requested DX12 viewport"),
                Metrics.bFinite && Metrics.PeakBefore>.00001f && FMath::Abs(ReadScale-Scale)<2.1 &&
                FMath::Abs(ReadScaleY-Scale)<2.1 &&
                (bLive ? Sample->Count==640 && Sample->NumLights>0 && Sample->bAtlasIsReady &&
                    Sample->ControlRect.Width()>10 && Sample->ControlRect.Height()>10 : Sample->Count==0));
        }

        bool MountSlab(UWorld& World)
        {
            auto* Mesh=LoadObject<UStaticMesh>(nullptr,TEXT("/Engine/BasicShapes/Cube.Cube"));
            auto* Material=LoadObject<UMaterialInterface>(nullptr,TEXT("/Engine/BasicShapes/BasicShapeMaterial.BasicShapeMaterial"));
            if (!Test.TestTrue(TEXT("Load the real opaque control geometry"),Mesh && Material)) return false;
            auto* Owner=World.SpawnActor<AActor>();
            if (!Test.TestNotNull(TEXT("Control actor in the live test world"),Owner)) return false;
            SlabOwner=Owner;
            auto* Slab=NewObject<UStaticMeshComponent>(Owner);
            Owner->SetRootComponent(Slab);
            Owner->AddInstanceComponent(Slab);
            Slab->SetMobility(EComponentMobility::Movable);
            Slab->SetStaticMesh(Mesh);
            Slab->SetMaterial(0,Material);
            Slab->SetWorldTransform(FTransform(FRotator::ZeroRotator,PlateCenter,PlateExtent*.02));
            Slab->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Slab->SetCanEverAffectNavigation(false);
            Slab->SetCastShadow(false);
            Slab->SetAffectDistanceFieldLighting(false);
            Slab->RegisterComponent();
            return Test.TestTrue(TEXT("The control is a rendered opaque primitive in this world"),
                Slab->IsRegistered() && Slab->GetVisibleFlag() && Slab->GetWorld()==&World);
        }

        void BeginSlow(UWorld& World)
        {
            auto* Settings=World.GetWorldSettings();
            OldDilation=Settings->TimeDilation;
            ThrottledWorld=Settings;
            Settings->SetTimeDilation(.005f);
        }

        void EndSlow()
        {
            if (AWorldSettings* Settings=ThrottledWorld.Get()) Settings->SetTimeDilation(OldDilation);
            ThrottledWorld.Reset();
        }

        FAutomationTestBase& Test;
        const float Scale;
        const double Deadline;
        TSharedPtr<FSample,ESPMode::ThreadSafe> Sample;
        TWeakObjectPtr<AActor> SlabOwner;
        TWeakObjectPtr<AWorldSettings> ThrottledWorld;
        IConsoleVariable* ScaleVariable=nullptr;
        FDelta Metrics;
        uint64 StagedAt=0;
        float OldScale=100.f;
        float OldDilation=1.f;
        float LastActiveClock=0.f;
        int32 Step=0;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsRunLookBackGritPlayTest,"FrontRooms.Run.LookBackGrit.PlayPixels",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsRunLookBackGritPlayTest::RunTest(const FString&)
{
    float Scale=100.f;
    FParse::Value(FCommandLine::Get(),TEXT("RunGritScale="),Scale);
    if (!TestTrue(TEXT("Grit pixel oracle requires the real D3D12 client at 100% or 85%"),
        RHIGetInterfaceType()==ERHIInterfaceType::D3D12 && (Scale==100.f || Scale==85.f))) return false;
    ADD_LATENT_AUTOMATION_COMMAND(FGritViewport(*this,Scale));
    return true;
}

#endif
