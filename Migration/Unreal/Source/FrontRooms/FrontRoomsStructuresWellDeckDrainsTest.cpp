#include "FrontRoomsStructuresSP2Mode.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "../../../UnrealCore/FrontRoomsStructuresWellStops.hpp"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "Components/CapsuleComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/StaticMeshComponent.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "GameFramework/Actor.h"
#include "HAL/FileManager.h"
#include "ImageUtils.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/ScopeExit.h"

namespace
{
    namespace Source=frontrooms::migration::structures_well::view;
    namespace Drains=FrontRoomsStructuresWellDeckDrains;
    namespace Gallery=FrontRoomsStructuresGallery;
    constexpr int32 DrainCapturePixels=168;

    // Real original report from new + today SP2, position order eastward.
    const FVector OriginalAnchors[]={
        FVector(1357.4951171875,277.496337890625,0.),
        FVector(1972.49755859375,907.4951171875,0.)
    };
    const FVector Site(Source::Site.north*100.,Source::Site.east*100.,Source::Site.up*100.);

    bool SaveProbe(int32 Index, bool bToday, const TArray<FLinearColor>& Pixels)
    {
        FString Folder;
        if (!FParse::Value(FCommandLine::Get(),TEXT("SP2DeckDrainsPngFolder="),Folder)) return true;
        IFileManager::Get().MakeDirectory(*Folder,true);
        TArray64<FColor> Image;
        Image.Reserve(Pixels.Num());
        for (const FLinearColor& Pixel:Pixels)
        {
            FColor Color=Pixel.ToFColor(true);
            Color.A=255;
            Image.Add(Color);
        }
        TArray64<uint8> Png;
        FImageUtils::PNGCompressImageArray(DrainCapturePixels,DrainCapturePixels,Image,Png);
        return FFileHelper::SaveArrayToFile(Png,*(Folder/FString::Printf(TEXT("drain-%d-%s.png"),Index,bToday ? TEXT("today") : TEXT("new"))));
    }

    bool CaptureDeck(UWorld& World, const FVector& Centre, TArray<FLinearColor>& Pixels)
    {
        auto* Owner=World.SpawnActor<AActor>();
        if (!Owner) return false;
        ON_SCOPE_EXIT { Owner->Destroy(); };
        auto* Sensor=NewObject<USceneCaptureComponent2D>(Owner);
        Owner->AddInstanceComponent(Sensor);
        Owner->SetRootComponent(Sensor);
        const FVector Eye=Centre+FVector(-8.,-14.,60.);
        Sensor->SetWorldLocationAndRotation(Eye,(Centre-Eye).Rotation());
        Sensor->CaptureSource=SCS_BaseColor;
        Sensor->FOVAngle=42.f;
        Sensor->ShowFlags.SetAntiAliasing(false);
        Sensor->ShowFlags.SetScreenPercentage(false);
        Sensor->ShowFlags.SetPostProcessing(false);
        Sensor->bCaptureEveryFrame=false;
        Sensor->bCaptureOnMovement=false;
        Sensor->bAlwaysPersistRenderingState=true;
        Sensor->TextureTarget=NewObject<UTextureRenderTarget2D>(Sensor);
        Sensor->TextureTarget->InitCustomFormat(DrainCapturePixels,DrainCapturePixels,PF_FloatRGBA,true);
        Sensor->TextureTarget->UpdateResourceImmediate(true);
        Sensor->RegisterComponent();
        auto* Resource=Sensor->TextureTarget->GameThread_GetRenderTargetResource();
        if (!Resource) return false;
        FReadSurfaceDataFlags Flags(RCM_MinMax);
        Flags.SetLinearToGamma(false);
        for (int32 I=0;I<7;++I)
        {
            Sensor->CaptureScene();
            if (!Resource->ReadLinearColorPixels(Pixels,Flags)) return false;
        }
        return Pixels.Num()==DrainCapturePixels*DrainCapturePixels;
    }

    class FSP2DeckDraw final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+85.;
        uint64 WaitFrame=0;
        int32 Next=0;
        bool bToday=false;
        TArray<FLinearColor> WithDrain[Drains::Count];

        bool VerifyPhysical(const Drains::FFixture& Fixture, const AFrontRoomsSP2Walker& Walker, int32 Index, bool bOld)
        {
            const FVector Centre=Site+OriginalAnchors[Index];
            const auto* Visible=Fixture.Draws[0].Get();
            if (!Test.TestTrue(TEXT("The exact authored lattice point mounts all three LOD packages upright at unit scale"),
                Fixture.LocalFloor.Equals(OriginalAnchors[Index],.02) && Visible &&
                Visible->GetComponentLocation().Equals(Centre,.02))) return false;
            const double LatticeX=FMath::Frac((Centre.X/100.)/.15+.5);
            const double LatticeY=FMath::Frac((Centre.Y/100.)/.15+.5);
            const auto CloseToInteger=[](double Fraction) { return FMath::Min(FMath::Abs(Fraction),1.-FMath::Abs(Fraction)) < .0005; };
            if (!Test.TestTrue(TEXT("The actual SP2 position is on Unity's 15 cm world tile-centre lattice"),
                CloseToInteger(LatticeX) && CloseToInteger(LatticeY))) return false;
            for (int32 Level=0;Level<Drains::DetailLevels;++Level)
            {
                const auto* Part=Fixture.Draws[Level].Get();
                const UStaticMesh* Mesh=Part ? ToRawPtr(Part->GetStaticMesh()) : nullptr;
                const int32 Chrome=Mesh ? Mesh->GetMaterialIndex(TEXT("Prop_ChromeSatin")) : INDEX_NONE;
                const int32 Dark=Mesh ? Mesh->GetMaterialIndex(TEXT("Plenum_Dark")) : INDEX_NONE;
                if (!Test.TestTrue(TEXT("Each detail keeps both imported slot materials and has no shadow or pawn contact"),
                    Part && Part->IsRegistered() && Part->GetRelativeRotation().IsNearlyZero() &&
                    Part->GetRelativeScale3D().Equals(FVector::OneVector,.001) && Part->GetRelativeLocation().Equals(OriginalAnchors[Index],.02) &&
                    Mesh && Mesh->GetName()==FString::Printf(TEXT("Kit_FloorDrain_Kit_FloorDrain_LOD%d"),Level) &&
                    Chrome!=INDEX_NONE && Dark!=INDEX_NONE && Part->GetMaterial(Chrome) && Part->GetMaterial(Dark) &&
                    Part->GetMaterial(Chrome)->GetFName()==TEXT("M_Prop_ChromeSatin") &&
                    Part->GetMaterial(Dark)->GetFName()==TEXT("M_Plenum_Dark") &&
                    !Part->CastShadow && Part->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                    (!bOld || !Part->IsVisible()))) return false;
            }
            auto* World=Walker.GetWorld();
            const auto Query=FCollisionQueryParams(SCENE_QUERY_STAT(FrontRoomsSP2DeckDrainSupport),false,&Walker);
            for (const FVector& Offset : {FVector::ZeroVector,FVector(10.,0.,0.),FVector(-10.,0.,0.),
                FVector(0.,10.,0.),FVector(0.,-10.,0.)})
            {
                FHitResult Hit;
                if (!Test.TestTrue(TEXT("Centred and four-side source probes keep the real level deck support"),
                    World->LineTraceSingleByChannel(Hit,Centre+Offset+FVector(0.,0.,25.),
                        Centre+Offset-FVector(0.,0.,25.),ECC_Pawn,Query) &&
                    Hit.GetActor()==Visible->GetOwner() && Hit.GetComponent()!=Visible &&
                    FMath::IsNearlyEqual(Hit.ImpactPoint.Z,Centre.Z,.08))) return false;
            }
            const auto* Capsule=Walker.GetCapsuleComponent();
            const FVector Base=Centre+FVector(0.,0.,Capsule->GetScaledCapsuleHalfHeight()+2.);
            const FCollisionShape Shape=FCollisionShape::MakeCapsule(Capsule->GetScaledCapsuleRadius(),Capsule->GetScaledCapsuleHalfHeight());
            for (const FVector& Offset : {FVector(55.,0.,0.),FVector(-55.,0.,0.)})
            {
                FHitResult Hit;
                if (!Test.TestFalse(TEXT("A full source player capsule crosses in both directions without a new floor obstacle"),
                    World->SweepSingleByProfile(Hit,Base-Offset,Base+Offset,FQuat::Identity,Capsule->GetCollisionProfileName(),Shape,Query)))
                    return false;
            }
            return true;
        }

        bool ComparePixels(int32 Index, const TArray<FLinearColor>& Without)
        {
            int32 Inner=0,Outer=0;
            for (int32 Y=0;Y<DrainCapturePixels;++Y)
                for (int32 X=0;X<DrainCapturePixels;++X)
                {
                    const FLinearColor New=WithDrain[Index][Y*DrainCapturePixels+X];
                    const FLinearColor Old=Without[Y*DrainCapturePixels+X];
                    if (FMath::Max3(FMath::Abs(New.R-Old.R),FMath::Abs(New.G-Old.G),FMath::Abs(New.B-Old.B))<.014f) continue;
                    if (FMath::Abs(X-DrainCapturePixels/2)<43 && FMath::Abs(Y-DrainCapturePixels/2)<43) ++Inner;
                    else ++Outer;
                }
            return Test.TestTrue(FString::Printf(TEXT("Actual native source drain %d shows a localized dry-deck raster difference (%d inner, %d outer)"),
                Index,Inner,Outer),Inner>=75 && Outer<24);
        }

        static void PlaceNear(AFrontRoomsSP2Walker& Walker, APlayerController& Player,int32 Index)
        {
            const FVector Point=Site+OriginalAnchors[Index];
            Walker.ConsumeMovementInputVector();
            Walker.GetCharacterMovement()->StopMovementImmediately();
            Walker.SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
            const FVector NewFeet=Point-FVector(55.,0.,0.);
            Walker.SetActorLocation(NewFeet+FVector(0.,0.,Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.),
                false,nullptr,ETeleportType::TeleportPhysics);
            Player.SetControlRotation((Point-(NewFeet+FVector(0.,0.,162.))).Rotation());
        }

    public:
        explicit FSP2DeckDraw(FAutomationTestBase& InTest):Test(InTest) {}

        bool Update() override
        {
            if (FPlatformTime::Seconds()>Deadline)
            {
                Test.AddError(FString::Printf(TEXT("SP2 dry drain visual audit stopped at %d, TODAY %d."),Next,bToday));
                return true;
            }
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>() : nullptr;
            auto* Walker=Player ? Player->GetPawn<AFrontRoomsSP2Walker>() : nullptr;
            if (!Mode || !Walker || !Viewport->Viewport) return false;
            if (Next==0 && WaitFrame==0)
            {
                if (!Test.TestFalse(TEXT("The draw test enters the real district's NEW mode"),Gallery::AssetsToday(*World))) return true;
                PlaceNear(*Walker,*Player,0);
                WaitFrame=GFrameCounter+12;
                return false;
            }
            if (GFrameCounter<WaitFrame) return false;
            const auto& Fixtures=Mode->GetDeckDrains().Fixtures();
            if (!Test.TestEqual(TEXT("The authored NEW survey contributes exactly two dry drains"),Fixtures.Num(),Drains::Count)) return true;
            if (bToday && !Test.TestTrue(TEXT("The actual semicolon selects the original TODAY deck variant"),Gallery::AssetsToday(*World))) return true;
            if (!VerifyPhysical(Fixtures[Next],*Walker,Next,bToday)) return true;
            const bool bRhi=GDynamicRHI && RHIGetInterfaceType()==ERHIInterfaceType::D3D12;
            if (!bToday)
            {
                if (!Test.TestEqual(TEXT("The close production view actually draws authored LOD0"),Fixtures[Next].ActiveDetail,0)) return true;
                if (bRhi)
                {
                    if (!Test.TestTrue(TEXT("Capture the real NEW deck and its original drain"),
                        CaptureDeck(*World,Site+OriginalAnchors[Next],WithDrain[Next]))) return true;
                    if (!Test.TestTrue(TEXT("Save the requested NEW drain capture"),SaveProbe(Next,false,WithDrain[Next]))) return true;
                }
                if (++Next<Drains::Count)
                {
                    PlaceNear(*Walker,*Player,Next);
                    WaitFrame=GFrameCounter+10;
                    return false;
                }
                for (const EInputEvent Event : {IE_Pressed,IE_Released})
                    Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                        EKeys::Semicolon,Event,FPlatformTime::Cycles64()));
                bToday=true;
                Next=0;
                WaitFrame=GFrameCounter+12;
                return false;
            }
            if (bRhi)
            {
                TArray<FLinearColor> Without;
                if (!Test.TestTrue(TEXT("Capture the exact same view with TODAY's uninterrupted deck"),
                    CaptureDeck(*World,Site+OriginalAnchors[Next],Without))) return true;
                if (!Test.TestTrue(TEXT("Save the requested TODAY deck capture"),SaveProbe(Next,true,Without))) return true;
                if (!ComparePixels(Next,Without)) return true;
            }
            return ++Next==Drains::Count;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2DeckDrainsDraw,"FrontRooms.Structures.SP2.DeckDrains.Draw",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP2DeckDrainsDraw::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FSP2DeckDraw(*this));
    return true;
}

#endif
