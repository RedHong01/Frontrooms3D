#include "FrontRoomsRunDreamRunScene.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "FrontRoomsRunDreamRunMaterials.h"
#include "FrontRoomsRunFarShoreScene.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/Character.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/Controller.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "../../../UnrealCore/FrontRoomsRunDreamRunHardware.hpp"

namespace FrontRoomsRunDreamRun
{
    namespace
    {
        FVector Native(const Source::Point& Point) { return 100.*FVector(Point[2],Point[0],Point[1]); }

        UMaterialInterface* ReadFinish(const TCHAR* Root,const TCHAR* Name)
        {
            const FString Path=FString::Printf(TEXT("%s/M_%s.M_%s"),Root,Name,Name);
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
        }

        UMaterialInterface* Stock(const TCHAR* Name)
        {
            return ReadFinish(TEXT("/Game/FrontRooms/UnityImported/Materials"),Name);
        }

        template<class T>
        T& AddPart(USceneComponent& Parent,TArray<TWeakObjectPtr<USceneComponent>>& Owned,const FName Name)
        {
            auto* Owner=Parent.GetOwner();
            check(Owner);
            T* Part=NewObject<T>(Owner,MakeUniqueObjectName(Owner,T::StaticClass(),Name),RF_Transient);
            Owner->AddInstanceComponent(Part);
            Part->SetupAttachment(&Parent);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetCanEverAffectNavigation(false);
            Owned.Add(Part);
            return *Part;
        }

        class FHardwareSink
        {
        public:
            FHardwareSink(USceneComponent& Root,UStaticMesh& Cube,TArray<TWeakObjectPtr<USceneComponent>>& Owned,
                TConstArrayView<UMaterialInterface*> Palette)
                : CubeMesh(Cube),Components(Owned),Materials(Palette)
            {
                const FName Names[]={TEXT("DreamRunFixedVCT"),TEXT("DreamRunPitTrim"),TEXT("DreamRunNearPlate"),
                    TEXT("DreamRunFarPlate"),TEXT("DreamRunNearComb"),TEXT("DreamRunFarComb")};
                for (int32 I=0; I<UE_ARRAY_COUNT(Names); ++I)
                {
                    auto& Item=Parts[I];
                    Item.Parent=&AddPart<USceneComponent>(Root,Components,Names[I]);
                    Item.Parent->RegisterComponent();
                    Item.Panels.EnableAttributes();
                    Item.Panels.Attributes()->EnableMaterialID();
                }
            }

            void Pivot(Source::Piece Piece,Source::Point At)
            {
                auto& Item=Parts[static_cast<int32>(Piece)];
                Item.Pivot=Native(At);
                Item.Parent->SetRelativeLocation(Item.Pivot);
            }

            void Box(Source::Piece Piece,Source::Finish Finish,Source::Point A,Source::Point B)
            {
                auto& Item=Parts[static_cast<int32>(Piece)];
                const int32 Material=static_cast<int32>(Finish);
                auto*& Batch=Item.Boxes[Material];
                if (!Batch)
                {
                    Batch=&AddPart<UInstancedStaticMeshComponent>(*Item.Parent,Components,TEXT("DreamRunBoxFinish"));
                    Batch->SetStaticMesh(&CubeMesh);
                    Batch->SetMaterial(0,Materials[Material]);
                    Batch->SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    Batch->SetCastShadow(Piece!=Source::Piece::Trim);
                }
                const FVector Min=Native(A),Max=Native(B);
                Batch->AddInstance(FTransform(FQuat::Identity,(Min+Max)*.5-Item.Pivot,(Max-Min)/100.));
            }

            void Quad(Source::Piece Piece,Source::Finish Finish,std::array<Source::Point,4> Points,Source::Point Face)
            {
                auto& Item=Parts[static_cast<int32>(Piece)];
                auto& Mesh=Item.Panels;
                auto& Attr=*Mesh.Attributes();
                const FVector Normal=Native(Face).GetSafeNormal();
                FVector Corners[]{Native(Points[0])-Item.Pivot,Native(Points[1])-Item.Pivot,
                    Native(Points[2])-Item.Pivot,Native(Points[3])-Item.Pivot};
                if (FVector::DotProduct(FVector::CrossProduct(Corners[1]-Corners[0],Corners[3]-Corners[0]),Normal)>0.)
                    Swap(Corners[1],Corners[3]);
                int32 P[4],UV[4],N[4];
                FVector T=FVector::RightVector;
                if (FMath::Abs(Normal.Z)<.5)
                    T=FVector::CrossProduct(FVector::UpVector,Normal).GetSafeNormal();
                const FVector B=FVector::CrossProduct(Normal,T);
                for (int32 I=0;I<4;++I)
                {
                    P[I]=Mesh.AppendVertex(Corners[I]);
                    N[I]=Attr.PrimaryNormals()->AppendElement(FVector3f(Normal));
                    const FVector Position=(Corners[I]+Item.Pivot)/100.;
                    UV[I]=Attr.PrimaryUV()->AppendElement(FVector2f(
                        FVector::DotProduct(Position,T),1.-FVector::DotProduct(Position,B)));
                }
                for (int32 I=1;I<3;++I)
                {
                    if (FVector::CrossProduct(Corners[I]-Corners[0],Corners[I+1]-Corners[0]).IsNearlyZero()) continue;
                    const int32 FaceId=Mesh.AppendTriangle(P[0],P[I],P[I+1]);
                    check(FaceId>=0);
                    Attr.PrimaryNormals()->SetTriangle(FaceId,{N[0],N[I],N[I+1]});
                    Attr.PrimaryUV()->SetTriangle(FaceId,{UV[0],UV[I],UV[I+1]});
                    Attr.GetMaterialID()->SetValue(FaceId,static_cast<int32>(Finish));
                }
            }

            void Collision(Source::Piece Piece,Source::Point Centre,Source::Point Size)
            {
                auto& Item=Parts[static_cast<int32>(Piece)];
                auto& Collision=AddPart<UBoxComponent>(*Item.Parent,Components,TEXT("DreamRunLandingCollision"));
                Collision.InitBoxExtent(Native(Size)*.5);
                Collision.SetRelativeLocation(Native(Centre)-Item.Pivot);
                Collision.SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
                Collision.RegisterComponent();
            }

            void BuildWax(UMaterialInterface& Wax)
            {
                auto& Floor=Parts[static_cast<int32>(Source::Piece::Floor)];
                auto& Batch=AddPart<UInstancedStaticMeshComponent>(*Floor.Parent,Components,TEXT("DreamRunWaxBorder"));
                Batch.SetStaticMesh(&CubeMesh);
                Batch.SetMaterial(0,&Wax);
                Batch.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                const auto Add=[&](Source::Point Centre,Source::Point Size)
                {
                    Batch.AddInstance(FTransform(FQuat::Identity,Native(Centre),Native(Size)/100.));
                };
                constexpr float Half=Source::HalfWidth, WaxWidth=.15f, Length=Source::CorridorEnd;
                Add({-Half+WaxWidth*.5f,-.01f,Length*.5f},{WaxWidth,.02f,Length});
                Add({Half-WaxWidth*.5f,-.01f,Length*.5f},{WaxWidth,.02f,Length});
                Add({0.f,-.01f,WaxWidth*.5f},{2.f*Half-2.f*WaxWidth,.02f,WaxWidth});
                Add({0.f,-.01f,Length-WaxWidth*.5f},{2.f*Half-2.f*WaxWidth,.02f,WaxWidth});
                Batch.RegisterComponent();
            }

            void Finish(TWeakObjectPtr<USceneComponent>& Near,TWeakObjectPtr<USceneComponent>& Far)
            {
                for (auto& Item : Parts)
                {
                    for (auto* Batch : Item.Boxes)
                        if (Batch) Batch->RegisterComponent();
                    if (!Item.Panels.TriangleCount()) continue;
                    auto& Panels=AddPart<UDynamicMeshComponent>(*Item.Parent,Components,TEXT("DreamRunPlatePanels"));
                    Panels.SetMesh(MoveTemp(Item.Panels));
                    Panels.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
                    Panels.SetCollisionEnabled(ECollisionEnabled::NoCollision);
                    for (int32 I=0; I<Materials.Num(); ++I) Panels.SetMaterial(I,Materials[I]);
                    Panels.RegisterComponent();
                }
                Near=Parts[static_cast<int32>(Source::Piece::NearComb)].Parent;
                Far=Parts[static_cast<int32>(Source::Piece::FarComb)].Parent;
            }

        private:
            struct FPiece
            {
                USceneComponent* Parent=nullptr;
                FVector Pivot=FVector::ZeroVector;
                UInstancedStaticMeshComponent* Boxes[7]={};
                UE::Geometry::FDynamicMesh3 Panels;
            };
            UStaticMesh& CubeMesh;
            TArray<TWeakObjectPtr<USceneComponent>>& Components;
            TConstArrayView<UMaterialInterface*> Materials;
            FPiece Parts[6];
        };
    }

    bool FScene::Build(USceneComponent& Corridor,UStaticMesh& Cube,Source::Variant InRange,Lighting::Look InLook)
    {
        Shutdown();
        auto* Owner=Corridor.GetOwner();
        if (!Owner) return false;

        constexpr const TCHAR* Names[]={TEXT("RunB_Floor"),TEXT("RunB_FloorLane"),TEXT("RunB_FloorAccent"),TEXT("RunB_FloorWax")};
        const FVector Datum=FVector(Source::SiteZ*100.,Source::SiteX*100.,0.)-Corridor.GetComponentLocation();
        const auto Vct=[&](const TCHAR* Name,bool bMoves) -> UMaterialInterface*
        {
            const FString Variant=FString(Name)+(bMoves?TEXT("_DreamRunMoving"):TEXT("_DreamRunFixed"));
            auto* Finish=ReadFinish(MaterialRoot,*Variant);
            if (!Finish) return nullptr;
            auto* Dynamic=UMaterialInstanceDynamic::Create(Finish,Owner);
            Dynamic->SetVectorParameterValue(ProjectionDatum,FLinearColor(Datum.X,Datum.Y,Datum.Z,0.f));
            return Dynamic;
        };
        auto* Galv=Stock(TEXT("RunB_GalvSteel"));
        auto* Stainless=Stock(TEXT("Prop_StainlessSatin"));
        UMaterialInterface* Finishes[]={Vct(Names[0],false),Vct(Names[1],false),Vct(Names[2],false),
            Galv,Stock(TEXT("RunB_BucketYellow")),Stock(TEXT("Plenum_Dark")),Stainless};
        UMaterialInterface* Moving[]={Vct(Names[0],true),Vct(Names[1],true),Vct(Names[2],true),Galv};
        auto* Wax=Vct(Names[3],false);
        auto* Upper=Stock(TEXT("RunB_BlockUpper"));
        auto* Lower=Stock(TEXT("RunB_BlockLower"));
        auto* Bronze=Stock(TEXT("Prop_SteelBrown"));
        auto* Enamel=Stock(TEXT("Door_Enamel"));
        if (MakeArrayView(Finishes).Contains(nullptr) || MakeArrayView(Moving).Contains(nullptr) ||
            !Wax || !Upper || !Lower || !Bronze || !Enamel || !Deck.Build(Corridor,Moving))
            return false;

        Root=&Corridor;
        Range=InRange;
        Look=InLook;
        FHardwareSink Hardware(Corridor,Cube,Owned,Finishes);
        Source::Hardware::Generate(Source::AuthoredBands,Source::FloorStart,Source::FloorEnd,true,Hardware);
        Hardware.BuildWax(*Wax);
        Hardware.Finish(Combs[0],Combs[1]);

        using FrontRoomsRunFarShore::BuildFireFrame;
        Frames[0]=&BuildFireFrame(*Owner,Corridor,Cube,TEXT("DreamRunFD1"),Source::FD1,
            *Upper,*Lower,*Bronze,*Enamel,*Stainless,Owned);
        Frames[1]=&BuildFireFrame(*Owner,Corridor,Cube,TEXT("DreamRunFD2"),Source::FD2,
            *Upper,*Lower,*Bronze,*Enamel,*Stainless,Owned);
        Lamps.UseFixedLining();
        Lamps.Reset();
        Belt.Enter();
        ForceReadyPose();
        return true;
    }

    FVector FScene::ReadFeet(const ACharacter& Walker) const
    {
        return Root->GetComponentTransform().InverseTransformPosition(
            Walker.GetActorLocation()-FVector::UpVector*Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight())/100.;
    }

    void FScene::Rebase(const ACharacter& Walker)
    {
        if (!Root.IsValid()) return;
        PreviousFeet=ReadFeet(Walker);
        PreviousPush=0.f;
        bHasFeet=true;
    }

    void FScene::Tick(ACharacter& Walker,float Delta,bool bReduce)
    {
        if (!IsReady()) return;
        bLastReduced=bReduce;
        const FVector Feet=ReadFeet(Walker);
        if (bHasFeet && Alarm==Source::Alarm::Armed && PreviousFeet.X<Source::FD1 && Feet.X>=Source::FD1 &&
            Feet.X<Source::CorridorEnd && FMath::Abs(Feet.Y)<1.5)
            PressAlarm(bReduce);
        if (Alarm!=Source::Alarm::Armed) Clock+=Delta;
        float Own=0.f;
        if (bHasFeet && Delta>1.e-5f)
        {
            const FVector Displacement=Feet-PreviousFeet;
            if (Displacement.SizeSquared()<400.*Delta*Delta)
                Own=static_cast<float>((Displacement.X-PreviousPush)/Delta);
        }
        PreviousFeet=Feet;
        bHasFeet=true;
        PreviousPush=0.f;
        auto* Movement=Walker.GetCharacterMovement();
        const auto Step=Belt.Tick({Delta,Clock,static_cast<float>(Feet.Y),static_cast<float>(Feet.Z),
            static_cast<float>(Feet.X),Own,Movement && Movement->IsMovingOnGround(),Alarm});
        if (Step.push!=0.f && Movement && Movement->IsActive() && Movement->MovementMode!=MOVE_None &&
            Movement->MovementMode!=MOVE_Custom && Walker.GetController() && !Walker.GetController()->IsMoveInputIgnored())
        {
            const auto Push=Root->GetComponentTransform().TransformVectorNoScale({100.*Step.push,0.,-.2});
            FHitResult Hit;
            Movement->SafeMoveUpdatedComponent(Push,Walker.GetActorQuat(),true,Hit);
            PreviousPush=Step.push;
        }
        const bool bRearm=Alarm==Source::Alarm::Resetting && Clock>=Rig.ResetEnd(bReduce);
        if (bRearm)
        {
            Alarm=Source::Alarm::Armed;
            Clock=0.f;
            Belt.Rearmed();
        }
        Deck.Update(Belt,Clock,bReduce,bRearm);
        for (int32 End=0;End<2;++End)
            if (auto* Comb=Combs[End].Get())
                Comb->SetRelativeRotation(FRotator(Belt.CombAngle(End==1,Clock)*(End==0?-1.f:1.f),0.,0.));

        using Phase=Lighting::Alarm;
        const Phase LampsPhase=Alarm==Source::Alarm::Armed?Phase::Armed:
            Alarm==Source::Alarm::Tripped?Phase::Tripped:Phase::Resetting;
        Lamps.Update({LampsPhase,Look,Delta,Clock,0.f,0.f,-1.f,false,bReduce});
    }

    void FScene::PressAlarm(bool bReduce)
    {
        if (!IsReady()) return;
        if (Alarm==Source::Alarm::Armed)
        {
            Alarm=Source::Alarm::Tripped;
            Clock=0.f;
            Belt.Trip(Range);
        }
        else if (Alarm==Source::Alarm::Tripped)
        {
            Alarm=Source::Alarm::Resetting;
            Clock=0.f;
            Belt.StartReset(Rig,bReduce);
        }
    }

    void FScene::ForceReadyPose()
    {
        Alarm=Source::Alarm::Armed;
        Clock=0.f;
        Belt.Reset();
        Deck.Update(Belt,0.f,bLastReduced,true);
        if (auto* Near=Combs[0].Get()) Near->SetRelativeRotation(FRotator(-4.,0.,0.));
        if (auto* Far=Combs[1].Get()) Far->SetRelativeRotation(FRotator(4.,0.,0.));
    }

    void FScene::ResetRoom(ACharacter& Walker)
    {
        if (!IsReady()) return;
        const FVector Local=ReadFeet(Walker);
        if (Local.X>Source::Rest-.45f && Local.X<42.1f)
        {
            Walker.GetCharacterMovement()->StopMovementImmediately();
            const FTransform Transform=Root->GetComponentTransform();
            const FVector Start=Transform.TransformPosition({-200.,0.,
                Walker.GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+.2});
            Walker.SetActorLocation(Start,false,nullptr,ETeleportType::TeleportPhysics);
            const auto Rotation=Transform.Rotator();
            if (auto* Controller=Walker.GetController()) Controller->SetControlRotation(Rotation);
        }
        Rebase(Walker);
        ForceReadyPose();
    }

    void FScene::Shutdown()
    {
        Deck.Reset();
        for (int32 I=Owned.Num()-1; I>=0; --I)
        {
            if (auto* Part=Owned[I].Get())
            {
                if (auto* Actor=Part->GetOwner()) Actor->RemoveInstanceComponent(Part);
                Part->DestroyComponent();
            }
        }
        Owned.Reset();
        Root.Reset();
        for (auto& Frame : Frames) Frame.Reset();
        for (auto& Comb : Combs) Comb.Reset();
        PreviousPush=0.f;
        bHasFeet=false;
        bLastReduced=false;
    }

    const USceneComponent* FScene::GetFireFrame(int32 Index) const { return Index>=0&&Index<2?Frames[Index].Get():nullptr; }
    const USceneComponent* FScene::GetComb(int32 Index) const { return Index>=0&&Index<2?Combs[Index].Get():nullptr; }
}
