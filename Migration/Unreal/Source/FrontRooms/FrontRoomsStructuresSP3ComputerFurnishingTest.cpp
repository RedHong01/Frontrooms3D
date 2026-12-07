#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresSP3Mode.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP3ComputerFurnishing.hpp"

#include "FrontRoomsViewportAudit.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/OverlapResult.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "InputKeyEventArgs.h"
#include "Misc/AutomationTest.h"

namespace
{
    namespace Source=frontrooms::migration::sp3_computer_furnishing;
    FVector Cm(Source::Vector V) { return FVector(V.north,V.east,V.up)*100.; }
    constexpr int32 ComputerDoorStop=6;

    class FComputerFurnishingPlay final : public IAutomationLatentCommand
    {
    public:
        explicit FComputerFurnishingPlay(FAutomationTestBase& InTest) : Test(InTest) {}
        ~FComputerFurnishingPlay() override
        {
            if (bWalking && Local.IsValid() && Viewport.IsValid() && Viewport->Viewport)
                Key(EKeys::W,IE_Released);
        }

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP3 computer play timed out in phase %d at local feet %s."),
                    int32(Phase),*LastFeet.ToString()));
                return true;
            }
            auto* Client=GEngine?GEngine->GameViewport.Get():nullptr;
            auto* World=Client?Client->GetWorld():nullptr;
            auto* Mode=World?World->GetAuthGameMode<AFrontRoomsStructuresSP3Mode>():nullptr;
            auto* Player=World?World->GetFirstPlayerController():nullptr;
            auto* Walker=Player?Player->GetPawn<AFrontRoomsSP3Walker>():nullptr;
            if (!Mode || !Walker || !Player->IsLocalController() || Player->GetViewTarget()!=Walker ||
                !Client->Viewport || NextFrame>GFrameCounter) return false;

            Local=Player;
            Viewport=Client;
            if (!bValidated)
            {
                if (!Test.TestTrue(TEXT("The real SP3 room owns all 36 source kits and 27 working Chaos boxes"),
                    Validate(*World,*Mode,*Walker))) return true;
                bValidated=true;
            }

            const auto* Movement=Walker->GetCharacterMovement();
            const FVector WorldFeet=Walker->GetActorLocation()-FVector::UpVector*Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
            LastFeet=District.InverseTransformPosition(WorldFeet);
            switch (Phase)
            {
            case EPhase::Approach:
                if (!Movement->IsMovingOnGround()) return false;
                if (Mode->GetStop()!=ComputerDoorStop)
                {
                    Key(EKeys::RightBracket,IE_Pressed);
                    Key(EKeys::RightBracket,IE_Released);
                    NextFrame=GFrameCounter+3;
                    return false;
                }
                if (!Test.TestTrue(TEXT("The original computer doorway stop remains clear and on its original low floor"),
                    FVector::Dist2D(LastFeet,FVector(660,1160,0))<4. && FMath::Abs(LastFeet.Z)<5.)) return true;
                Walk(180.);
                Phase=EPhase::ToAisle;
                return false;

            case EPhase::ToAisle:
                if (LastFeet.X>550.) return false;
                Stop();
                Phase=EPhase::Turn;
                NextFrame=GFrameCounter+4;
                return false;

            case EPhase::Turn:
                if (!Movement->IsMovingOnGround()) return false;
                if (!Test.TestTrue(TEXT("The walker lines up with the original two-rise computer aisle approach"),
                    LastFeet.X>510. && LastFeet.X<=550.)) return true;
                Walk(-90.);
                Phase=EPhase::ColdAisle;
                return false;

            case EPhase::ColdAisle:
                if (LastFeet.Y>445.) return false;
                Stop();
                Phase=EPhase::Capture;
                return false;

            case EPhase::Capture:
                if (!Movement->IsMovingOnGround()) return false;
                if (!Test.TestTrue(TEXT("Normal W input climbs the real 30 cm deck and passes three cabinet fronts in the cold aisle"),
                    LastFeet.Y<450. && LastFeet.X>510. && LastFeet.X<=550. && FMath::Abs(LastFeet.Z-30.)<5.))
                    return true;
                return Audit.Ready(Test,*Client,TEXT("sp3-computer-cold-aisle"),0,3);
            }
            return true;
        }

    private:
        enum class EPhase : uint8 { Approach, ToAisle, Turn, ColdAisle, Capture };

        void Key(FKey Input,EInputEvent Action)
        {
            Local->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                Input,Action,FPlatformTime::Cycles64()));
        }

        void Walk(double Yaw)
        {
            Local->SetControlRotation(FRotator(0.,Yaw,0.));
            Key(EKeys::W,IE_Pressed);
            bWalking=true;
        }

        void Stop()
        {
            Key(EKeys::W,IE_Released);
            bWalking=false;
        }

        bool Validate(const UWorld& World,const AFrontRoomsStructuresSP3Mode& Mode,const APawn& Walker)
        {
            TMap<FName,const UInstancedStaticMeshComponent*> Models;
            TArray<const UBoxComponent*> Boxes;
            for (const auto& Part:Mode.GetDistrict().Components)
            {
                if (const auto* Mesh=Cast<UInstancedStaticMeshComponent>(Part.Get());
                    Mesh && Mesh->GetStaticMesh() && Mesh->IsRegistered()) Models.Add(Mesh->GetStaticMesh()->GetFName(),Mesh);
                if (const auto* Box=Cast<UBoxComponent>(Part.Get()); Box && Box->IsRegistered()) Boxes.Add(Box);
            }
            TMap<FName,int32> UsedInstances;
            TSet<const UBoxComponent*> UsedBoxes;
            const FCollisionQueryParams Query(SCENE_QUERY_STAT(SP3ComputerFurniture),false,&Walker);
            for (const auto& Part:Source::Furniture)
            {
                const auto& Asset=Source::Assets[Part.asset];
                const FName Name(UTF8_TO_TCHAR(Asset.importedObject));
                const auto* Mesh=Models.FindRef(Name);
                const int32 Instance=UsedInstances.FindOrAdd(Name)++;
                const FTransform Expected(FRotator(0.,Part.yaw,0.),Cm(Part.origin));
                FTransform Actual;
                const FString Caption=UTF8_TO_TCHAR(Asset.name);
                if (!Test.TestTrue(FString::Printf(TEXT("%s has the source mount, draw and shadow ownership"),*Caption),
                    Mesh && Mesh->GetAttachParent() && Mesh->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    Mesh->CastShadow==Asset.castsShadow && Mesh->GetInstanceTransform(Instance,Actual) &&
                    Actual.Equals(Expected,.02))) return false;
                District=Mesh->GetAttachParent()->GetComponentTransform();
                if (!Part.useSidecarBoxes) continue;
                for (std::size_t I=0;I<Asset.boxCount;++I)
                {
                    const auto& Shape=Source::Bodies[Asset.firstBox+I];
                    const FVector Centre=Expected.TransformPosition(Cm(Shape.offset));
                    const auto* Body=Boxes.FindByPredicate([&](const UBoxComponent* Box)
                    {
                        return Box->GetRelativeLocation().Equals(Centre,.03) &&
                            Box->GetRelativeRotation().Quaternion().Equals(Expected.GetRotation(),.0001) &&
                            (Box->GetUnscaledBoxExtent()*2.).Equals(Cm(Shape.size),.03);
                    });
                    TArray<FOverlapResult> Overlaps;
                    World.OverlapMultiByChannel(Overlaps,District.TransformPosition(Centre),FQuat::Identity,
                        ECC_Pawn,FCollisionShape::MakeSphere(1.5),Query);
                    if (!Test.TestTrue(FString::Printf(TEXT("%s has its own active source collider"),*Caption),
                        Body && Overlaps.ContainsByPredicate([&](const FOverlapResult& Hit){ return Hit.GetComponent()==*Body; })))
                        return false;
                    UsedBoxes.Add(*Body);
                }
            }
            for (const auto& Count:UsedInstances)
                if (Models.FindChecked(Count.Key)->GetInstanceCount()!=Count.Value) return false;
            return UsedBoxes.Num()==int32(Source::MountedBoxCount);
        }

        FAutomationTestBase& Test;
        FrontRoomsViewportAudit::FFrame Audit;
        const double Deadline=FPlatformTime::Seconds()+70.;
        TWeakObjectPtr<APlayerController> Local;
        TWeakObjectPtr<UGameViewportClient> Viewport;
        FTransform District=FTransform::Identity;
        FVector LastFeet=FVector::ZeroVector;
        uint64 NextFrame=0;
        EPhase Phase=EPhase::Approach;
        bool bValidated=false;
        bool bWalking=false;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP3ComputerFurnishingTest,"FrontRooms.Structures.SP3.ComputerFurnishing.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::ProductFilter)

bool FFrontRoomsSP3ComputerFurnishingTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FComputerFurnishingPlay(*this));
    return true;
}

#endif
