#include "FrontRoomsStructuresSP2Mode.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsStructuresGalleryTravel.h"
#include "../../../UnrealCore/FrontRoomsStructuresWellStops.hpp"

#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "InputKeyEventArgs.h"
#include "Materials/MaterialInterface.h"
#include "Misc/AutomationTest.h"
#include "Misc/SecureHash.h"
#include "UObject/ObjectKey.h"

namespace
{
    namespace Well = frontrooms::migration::structures_well;
    namespace Source = Well::view;

    FVector F3FloorStart()
    {
        return FVector(Source::Site.north + 13.0,Source::Site.east + 16.5,Source::Site.up + Source::F3)*100.;
    }

    FVector Feet(const AFrontRoomsSP2Walker& Walker)
    {
        return Walker.GetActorLocation()-FVector::UpVector*Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    }

    FString Fingerprint(const UE::Geometry::FDynamicMesh3& Mesh)
    {
        if (!Mesh.HasAttributes()) return {};
        const auto& Attributes=*Mesh.Attributes();
        FSHA1 Hash;
        const auto Append=[&](const auto& Value)
        {
            Hash.Update(reinterpret_cast<const uint8*>(&Value),sizeof(Value));
        };
        for (const int32 Triangle:Mesh.TriangleIndicesItr())
        {
            const int32 Group=Mesh.GetTriangleGroup(Triangle);
            const int32 Slot=Attributes.GetMaterialID()->GetValue(Triangle);
            Append(Group);
            Append(Slot);
            const auto Vertices=Mesh.GetTriangle(Triangle);
            const auto Normals=Attributes.PrimaryNormals()->GetTriangle(Triangle);
            const auto Uvs=Attributes.PrimaryUV()->GetTriangle(Triangle);
            for (int32 K=0;K<3;++K)
            {
                const FVector Position=Mesh.GetVertex(Vertices[K]);
                const FVector3f Normal=Attributes.PrimaryNormals()->GetElement(Normals[K]);
                const FVector2f Uv=Attributes.PrimaryUV()->GetElement(Uvs[K]);
                Append(Position.X); Append(Position.Y); Append(Position.Z);
                Append(Normal.X); Append(Normal.Y); Append(Normal.Z);
                Append(Uv.X); Append(Uv.Y);
            }
        }
        FSHAHash Digest;
        Hash.Final();
        Hash.GetHash(Digest.Hash);
        return Digest.ToString();
    }

    class FF3FloorPlay final : public IAutomationLatentCommand
    {
        FAutomationTestBase& Test;
        const double Deadline=FPlatformTime::Seconds()+85.;
        uint64 Ready=0;
        int32 Phase=0;
        FObjectKey Support, Render;
        FVector FixedFeet=FVector::ZeroVector;

        bool Check(const AFrontRoomsStructuresSP2Mode& Mode,const AFrontRoomsSP2Walker& Walker,bool bToday)
        {
            const auto& Art=Mode.GetF3Glass();
            const auto* Draw=Art.Draw.Get();
            const auto* Glass=Draw ? Draw->GetMaterial(0) : nullptr;
            const auto* Grid=Draw ? Draw->GetMaterial(1) : nullptr;
            const auto* Mesh=Draw ? Draw->GetMesh() : nullptr;
            const auto* Move=Walker.GetCharacterMovement();
            const auto& Hit=Move->CurrentFloor.HitResult;
            const FVector Foot=Feet(Walker);
            const double ExpectedZ=F3FloorStart().Z;
            const bool bSourceParts=Art.bToday==bToday && FrontRoomsStructuresGallery::AssetsToday(*Mode.GetWorld())==bToday &&
                Draw && Render==FObjectKey(Draw) && Draw->GetCollisionEnabled()==ECollisionEnabled::NoCollision &&
                (Draw->CastShadow!=0)==bToday && Glass && Grid && Mesh &&
                Glass->GetFName()==(bToday ? TEXT("M_SP2_F3E7Today") : TEXT("M_Prop_GlassBlock")) &&
                Grid->GetFName()==(bToday ? TEXT("M_Prop_StainlessSatin") : TEXT("M_Trans_AluminiumSatin")) &&
                Mesh->TriangleCount()==(bToday ? 168 : 10572);
            if (!Test.TestTrue(TEXT("The player has the selected native E7 geometry, slots and source shadow behavior"),bSourceParts))
                return false;
            if (bToday)
            {
                if (!Test.TestTrue(TEXT("The actual TODAY boxes match the original converted positions, normals, UVs and slots"),
                    Fingerprint(*Mesh).Equals(TEXT("E2A90FA877AEF0DAD48C95E1D408775305F9AA66"),ESearchCase::IgnoreCase))) return false;
                FLinearColor Base=FLinearColor::Black;
                FLinearColor Emission=FLinearColor::Black;
                const auto Linear=[](float V) { return FMath::Pow((V+.055f)/1.055f,2.4f); };
                float Roughness=0.f;
                if (!Test.TestTrue(TEXT("The old E7 glass uses its original opaque Default Lit base, emission and smoothness"),
                    Glass->GetBlendMode()==BLEND_Opaque && Glass->GetShadingModels().HasOnlyShadingModel(MSM_DefaultLit) &&
                    Glass->GetVectorParameterValue(FMaterialParameterInfo(TEXT("E7SourceBase")),Base) &&
                    Base.Equals(FLinearColor(Linear(.80f),Linear(.86f),Linear(.84f)),1.e-6f) &&
                    Glass->GetVectorParameterValue(FMaterialParameterInfo(TEXT("E7SourceEmission")),Emission) &&
                    Emission.Equals(FLinearColor(.95f*1.3f,.97f*1.3f,.9f*1.3f),1.e-6f) &&
                    Glass->GetScalarParameterValue(FMaterialParameterInfo(TEXT("E7SourceRoughness")),Roughness) &&
                    FMath::IsNearlyEqual(Roughness,.30f,1.e-6f))) return false;
            }
            return Test.TestTrue(FString::Printf(TEXT("The same original F3 support holds feet at 16.8 m (feet %.3f cm, floor %.3f cm)"),
                    Foot.Z,Hit.ImpactPoint.Z),
                Move->IsMovingOnGround() && Hit.GetComponent() && Support==FObjectKey(Hit.GetComponent()) &&
                Hit.GetComponent()!=Draw && FMath::IsNearlyEqual(Hit.ImpactPoint.Z,ExpectedZ,.15) &&
                FMath::Abs(Foot.Z-ExpectedZ)<5.);
        }

    public:
        explicit FF3FloorPlay(FAutomationTestBase& InTest) : Test(InTest) {}

        bool Update() override
        {
            auto* Viewport=GEngine ? GEngine->GameViewport.Get() : nullptr;
            auto* World=Viewport ? Viewport->GetWorld() : nullptr;
            auto* Player=World ? World->GetFirstPlayerController() : nullptr;
            auto* Mode=World ? World->GetAuthGameMode<AFrontRoomsStructuresSP2Mode>() : nullptr;
            auto* Walker=Player ? Player->GetPawn<AFrontRoomsSP2Walker>() : nullptr;
            const auto Send=[&](FKey Key,EInputEvent Event)
            {
                Player->InputKey(FInputKeyEventArgs(Viewport->Viewport,FInputDeviceId::CreateFromInternalId(0),
                    Key,Event,FPlatformTime::Cycles64()));
            };
            const auto Switch=[&]
            {
                Send(EKeys::Semicolon,IE_Pressed);
                Send(EKeys::Semicolon,IE_Released);
                Ready=GFrameCounter+12;
            };
            if (FPlatformTime::Seconds()>Deadline)
            {
                if (Player && Viewport->Viewport) Send(EKeys::W,IE_Released);
                Test.AddError(FString::Printf(TEXT("F3 E7 optical and physical comparison stopped in phase %d."),Phase));
                return true;
            }
            if (!Walker || !Mode || !Viewport->Viewport || Player->GetViewTarget()!=Walker || GFrameCounter<Ready) return false;
            auto* Move=Walker->GetCharacterMovement();

            switch (Phase)
            {
                case 0:
                    if (!Move->IsMovingOnGround()) return false;
                    Move->StopMovementImmediately();
                    Walker->ConsumeMovementInputVector();
                    Walker->SetBase(static_cast<FMovementBaseInterfaceData*>(nullptr));
                    Walker->SetActorLocation(F3FloorStart()+FVector::UpVector*(Walker->GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+2.),
                        false,nullptr,ETeleportType::TeleportPhysics);
                    Player->SetControlRotation(FRotator::ZeroRotator);
                    Ready=GFrameCounter+12;
                    break;
                case 1:
                    if (!Move->IsMovingOnGround()) return false;
                    Render=FObjectKey(Mode->GetF3Glass().Draw.Get());
                    Support=FObjectKey(Move->CurrentFloor.HitResult.GetComponent());
                    if (!Check(*Mode,*Walker,false)) return true;
                    FixedFeet=Feet(*Walker);
                    Switch();
                    break;
                case 2:
                    if (!Check(*Mode,*Walker,true) ||
                        !Test.TestTrue(TEXT("Changing NEW to TODAY keeps the exact standing point"),FixedFeet.Equals(Feet(*Walker),.25))) return true;
                    Send(EKeys::W,IE_Pressed);
                    break;
                case 3:
                    if (Feet(*Walker).X-FixedFeet.X<100.) return false;
                    Send(EKeys::W,IE_Released);
                    Ready=GFrameCounter+15;
                    break;
                case 4:
                    if (Move->Velocity.SizeSquared2D()>.01) return false;
                    if (!Check(*Mode,*Walker,true)) return true;
                    if (!Test.TestTrue(TEXT("The real player walks past the raised steel grid without changing support or floor height"),
                        Feet(*Walker).X-FixedFeet.X>=100. && FMath::Abs(Feet(*Walker).Y-FixedFeet.Y)<.35)) return true;
                    FixedFeet=Feet(*Walker);
                    Switch();
                    break;
                default:
                    Check(*Mode,*Walker,false);
                    Test.TestTrue(TEXT("Restoring the original layered pavers also preserves the new standing point"),
                        FixedFeet.Equals(Feet(*Walker),.25));
                    return true;
            }
            ++Phase;
            return false;
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsSP2F3FloorPlay,"FrontRooms.Structures.SP2.F3FloorAssets.Play",
    EAutomationTestFlags::ClientContext|EAutomationTestFlags::EngineFilter)

bool FFrontRoomsSP2F3FloorPlay::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FF3FloorPlay(*this));
    return true;
}

#endif
