#include "FrontRoomsStructuresSP6DomeMode.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresDryHidSession.h"

#include "FrontRoomsLumenShell.h"
#include "FrontRoomsPoolLook.h"
#include "FrontRoomsRoomAmbient.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsStructuresSP6Approach.h"
#include "FrontRoomsStructuresSP6C8.h"
#include "FrontRoomsStructuresSP6Casbah.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6Casbah.hpp"
#include "../../../UnrealCore/FrontRoomsStructuresSP6C8.hpp"
#include "FrontRoomsStructuresSP6DomeVault.h"
#include "Kismet/GameplayStatics.h"
#include "../../../UnrealCore/FrontRoomsStructuresSP6Approach.hpp"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/DynamicMeshComponent.h"
#include "Components/InputComponent.h"
#include "Components/SphereComponent.h"
#include "DynamicMesh/DynamicMesh3.h"
#include "DynamicMesh/DynamicMeshAttributeSet.h"
#include "Engine/CollisionProfile.h"
#include "Engine/World.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

namespace FrontRoomsStructuresSP6
{
    FVector ToWorld(Source::Vec3 P) { return FVector(P.z,P.x,P.y)*100.; }
    Source::Vec3 ToLocal(const FVector& Position) { return {float(Position.Y*.01),float(Position.Z*.01),float(Position.X*.01)}; }

    namespace
    {
        using namespace UE::Geometry;
        using namespace Source;

        constexpr const TCHAR* Materials[] = {
            TEXT("M_Prop_PoolTile_FieldMesh"), TEXT("M_Prop_PoolTile_Cap"), TEXT("M_Prop_PoolTile_Coping"),
            TEXT("M_Prop_PoolTile_Tread"), TEXT("M_Prop_PoolTile_Riser"), TEXT("M_Prop_PoolTile_Nosing")
        };

        FVector Axis(Vec3 P) { return FVector(P.z,P.x,P.y); }

        template<class T>
        T& Attach(AActor& Owner,USceneComponent& Root,const TCHAR* Label)
        {
            auto* C=NewObject<T>(&Owner,MakeUniqueObjectName(&Owner,T::StaticClass(),FName(Label)),RF_Transient);
            Owner.AddInstanceComponent(C);
            C->SetupAttachment(&Root);
            C->SetMobility(EComponentMobility::Static);
            return *C;
        }

        UBoxComponent& Collision(AActor& Actor,USceneComponent& Root,const Box& Shape,const TCHAR* Label,bool bEnabled)
        {
            auto& C=Attach<UBoxComponent>(Actor,Root,Label);
            C.SetRelativeLocationAndRotation(ToWorld(Shape.centre),FRotationMatrix::MakeFromXZ(Axis(Shape.forward),Axis(Shape.up)).ToQuat());
            C.InitBoxExtent(ToWorld(Shape.size)*.5);
            C.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
            if (!bEnabled) C.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            C.SetGenerateOverlapEvents(false);
            C.SetCanEverAffectNavigation(false);
            C.RegisterComponent();
            return C;
        }

        FVector2f WorldMetres(Vec3 P,Vec3 Normal)
        {
            const auto W=P+Site;
            const float X=FMath::Abs(Normal.x),Y=FMath::Abs(Normal.y),Z=FMath::Abs(Normal.z);
            if (X>=Y && X>=Z) return FVector2f(W.z,W.y);
            if (Y>=X && Y>=Z) return FVector2f(W.x,W.z);
            return FVector2f(W.x,W.y);
        }

        struct FShell
        {
            FDynamicMesh3 Mesh;

            FShell()
            {
                Mesh.EnableAttributes();
                Mesh.Attributes()->EnableMaterialID();
            }

            void Face(const Quad& Q,Vec3 Normal,int32 FinishId)
            {
                auto& Attr=*Mesh.Attributes();
                auto& UV=*Attr.PrimaryUV();
                auto& Normals=*Attr.PrimaryNormals();
                int32 V[4],U[4],N[4];
                const auto& P=Q.corners;
                for (int32 I=0;I<4;++I)
                {
                    V[I]=Mesh.AppendVertex(ToWorld(P[I]));
                    U[I]=UV.AppendElement(WorldMetres(P[I],Normal));
                    N[I]=Normals.AppendElement(FVector3f(Axis(Normal)));
                }
                const bool bCW=Dot(Cross(P[1]-P[0],P[2]-P[0]),Normal)<0.f;
                auto Tri=[&](int32 B,int32 C)
                {
                    if (!bCW) Swap(B,C);
                    const int32 Id=Mesh.AppendTriangle(V[0],V[B],V[C]);
                    if (Id<0) return;
                    UV.SetTriangle(Id,FIndex3i(U[0],U[B],U[C]));
                    Normals.SetTriangle(Id,FIndex3i(N[0],N[B],N[C]));
                    Attr.GetMaterialID()->SetScalarValue(Id,FinishId);
                };
                Tri(1,2); Tri(2,3);
            }

            void Draw(const Source::DrawBox& BoxArt)
            {
                const auto& Box=BoxArt.shape;
                const auto Right=Source::Normal(Cross(Box.up,Box.forward));
                const Vec3 A=Right*(Box.size.x*.5f), B=Box.up*(Box.size.y*.5f), C=Box.forward*(Box.size.z*.5f);
                auto Side=[&](Vec3 P,Vec3 U,Vec3 V,Vec3 N,Finish F)
                {
                    Face({{P-U-V,P+U-V,P+U+V,P-U+V}},N,int32(F));
                };
                Side(Box.centre+A,C,B,Right,BoxArt.finish);
                Side(Box.centre-A,C,B,-Right,BoxArt.finish);
                Side(Box.centre+B,A,C,Box.up,BoxArt.top.value_or(BoxArt.finish));
                Side(Box.centre-B,A,C,-Box.up,BoxArt.finish);
                Side(Box.centre+C,A,B,Box.forward,BoxArt.finish);
                Side(Box.centre-C,A,B,-Box.forward,BoxArt.finish);
            }

        };

        constexpr const TCHAR* RelayMaterial=TEXT("/Game/FrontRooms/UnityImported/Structures/SP6/M_SP6RelayStandIn.M_SP6RelayStandIn");
        constexpr Vec3 RelayFloor{-2.4f,Gallery,46.2f};

        void DrawRelayStandIn(FShell& Shape)
        {
            // Unity's stock capsule mesh is 1 x 2 x 1, scaled by (.6, .875, .6), with the separate one-unit sphere at .30.
            constexpr float At=90.f, Rad=.30f, HalfTop=.875f;
            constexpr int32 Around=24, Rings=6;
            using Ring=std::array<Vec3,Around>;
            auto MakeRing=[](float Y,float R)
            {
                Ring Out{};
                for(int32 I=0;I<Around;++I) Out[I]=Polar(RelayFloor,R,At+float(I)*360.f/Around,Gallery+Y);
                return Out;
            };
            auto DrawSide=[&](const Ring& Lo,const Ring& Hi,Vec3 Origin)
            {
                for(int32 I=0;I<Around;++I)
                {
                    const int32 J=(I+1)%Around;
                    auto Normal=Source::Normal((Lo[I]+Lo[J]+Hi[I]+Hi[J])*.25f-Origin);
                    Shape.Face({{Lo[I],Lo[J],Hi[J],Hi[I]}},Normal,6);
                }
            };

            Ring Lo=MakeRing(0.f,0.f);
            for (int32 I=1;I<=Rings;++I)
            {
                const float Angle=float(I)*90.f/Rings*Degrees;
                auto Hi=MakeRing(HalfTop*.5f*(1.f-FMath::Cos(Angle)),Rad*FMath::Sin(Angle));
                DrawSide(Lo,Hi,RelayFloor+Up*(HalfTop*.5f));
                Lo=Hi;
            }
            auto Mid=MakeRing(HalfTop*1.5f,Rad);
            DrawSide(Lo,Mid,RelayFloor+Up*HalfTop);
            Lo=Mid;
            for (int32 I=1;I<=Rings;++I)
            {
                const float Angle=float(I)*90.f/Rings*Degrees;
                auto Hi=MakeRing(HalfTop*(1.5f+.5f*FMath::Sin(Angle)),Rad*FMath::Cos(Angle));
                DrawSide(Lo,Hi,RelayFloor+Up*(HalfTop*1.5f));
                Lo=Hi;
            }
            Lo=MakeRing(1.75f,0.f);
            for(int32 I=1;I<=Rings*2;++I)
            {
                const float Angle=float(I)*180.f/(Rings*2)*Degrees;
                auto Hi=MakeRing(1.90f-.15f*FMath::Cos(Angle),.15f*FMath::Sin(Angle));
                DrawSide(Lo,Hi,RelayFloor+Up*1.90f);
                Lo=Hi;
            }
        }

        Source::Stop ResolveStop(int32 Index)
        {
            if (Index<5) return frontrooms::migration::sp6_approach::Stops[Index];
            if (Index==9) return frontrooms::migration::sp6_casbah::OriginalStop();
            if (Index==10) return frontrooms::migration::sp6_c8::OriginalStop();
            return Source::Stops()[Index-5];
        }
        FRotator Rotation(const Source::Stop& Stop) { return FRotator(-Stop.pitch,Stop.yaw,0.); }

        int32 OffsetSourceStop(int32 Current,int32 Direction,bool bWithApproach)
        {
            static constexpr int32 TerrainStops[]={0,1,2,3,4,5,6,7,9,10};
            static constexpr int32 DomeStops[]={5,6,7};
            const TConstArrayView<int32> Stops=bWithApproach?MakeArrayView(TerrainStops):MakeArrayView(DomeStops);
            const int32 At=FMath::Max(0,Stops.Find(Current));
            return Stops[(At+Direction+Stops.Num())%Stops.Num()];
        }

        AFrontRoomsStructuresSP6DomeMode* FindDome(const AActor& Actor)
        {
            return Actor.GetWorld() ? Actor.GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>() : nullptr;
        }
    }

    bool FScene::Build(UWorld& World,bool bWithApproach,int32 FirstShadowOrdinal)
    {
        Reset();
        TArray<UMaterialInterface*> Palette;
        for (const TCHAR* Name:Materials)
        {
            const FString Path=FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"),Name,Name);
            auto* Material=FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
            if (!Material)
            {
                UE_LOG(LogTemp,Error,TEXT("SP6 is missing its original tile material %s"),*Path);
                return false;
            }
            Palette.Add(Material);
        }
        auto* Marker=LoadObject<UMaterialInterface>(nullptr,RelayMaterial);
        if (!Marker) return false;
        Palette.Add(FrontRoomsSurfaceBinding::PrepareForDraw(Marker));
        FActorSpawnParameters Spawn;
        Spawn.ObjectFlags|=RF_Transient;
        auto* Actor=World.SpawnActor<AActor>(FVector::ZeroVector,FRotator::ZeroRotator,Spawn);
        if (!Actor) return false;
        Owner=Actor;
        auto* Root=NewObject<USceneComponent>(Actor,TEXT("SP6DomeRoute"),RF_Transient);
        Root->SetMobility(EComponentMobility::Static);
        Actor->SetRootComponent(Root);
        Actor->AddInstanceComponent(Root);
        Root->RegisterComponent();
        constexpr double Std=2.9, Tall=5.4, DomeDeck=-1.8, DeepFloor=-3., WadeFloor=-1.2;
        const FrontRoomsPoolLook::FRoom Looks[]={
            {3.,-3.,6.,6.,0.,Std},
            {0.,6.,12.,21.,0.,Tall},
            {-6.,21.,9.,36.,0.,Tall},
            {3.,30.,6.,36.,0.,Std},
            {9.,24.,21.,42.,0.,Tall},
            {-3.,36.,9.,48.,DomeDeck,6.},
            {-3.,48.,3.,60.3,DeepFloor,-.6},
            {-18.,3.,0.,21.,WadeFloor,Tall},
            {6.,-3.,15.,3.,0.,Std},
        };
        for (const auto& Look:Looks) FrontRoomsPoolLook::Hang(*Actor,*Root,FrontRoomsGrade::EZone::PoolLevel,Look);
        FrontRoomsRoomAmbient::Want(&World,FrontRoomsRoomAmbient::ESet::DisplayPool);
        if(bWithApproach)
        {
            FrontRoomsStructuresSP6C8::FParts C8;
            FrontRoomsStructuresSP6Casbah::FParts Casbah;
            if (!FrontRoomsStructuresSP6Approach::Mount(*Actor,*Root) ||
                !FrontRoomsStructuresSP6C8::Mount(*Actor,*Root,C8) ||
                !FrontRoomsStructuresSP6Casbah::Mount(*Actor,*Root,Casbah))
            {
                UE_LOG(LogTemp,Error,TEXT("SP6 dry terrain could not mount: C8 %s, Casbah %s"),*C8.Error,*Casbah.Error);
                Reset();
                return false;
            }
        }

        const auto Plan=Source::Build(false);
        for (const auto& Shape:Plan.collisionBoxes) Collision(*Actor,*Root,Shape,TEXT("DomePhysical"),true);
        for (const auto& Shape:Plan.relay)
        {
            const Box Block{(Shape.first+Shape.second)*.5f,Shape.second-Shape.first};
            RelayBlockers.Add(&Collision(*Actor,*Root,Block,TEXT("SpiralRelayOnly"),false));
        }

        // The pinned district's static Relay measurements use the stock capsule and sphere at this B2 head pose.
        auto& Body=Attach<UCapsuleComponent>(*Actor,*Root,TEXT("RelayStandInBody"));
        Body.SetRelativeLocation(ToWorld({-2.4f,Gallery+.875f,46.2f}));
        Body.InitCapsuleSize(30.f,87.5f);
        Body.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Body.SetGenerateOverlapEvents(false);
        Body.SetCanEverAffectNavigation(false);
        Body.RegisterComponent();
        auto& Head=Attach<USphereComponent>(*Actor,*Root,TEXT("RelayStandInHead"));
        Head.SetRelativeLocation(ToWorld({-2.4f,Gallery+1.90f,46.2f}));
        Head.InitSphereRadius(15.f);
        Head.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Head.SetGenerateOverlapEvents(false);
        Head.SetCanEverAffectNavigation(false);
        Head.RegisterComponent();

        FShell Visible,Walk;
        for (const auto& Box:Plan.boxes) Visible.Draw(Box);
        for (const auto& Q:Plan.faces) Visible.Face(Q.shape,Q.normal,int32(Q.finish));
        DrawRelayStandIn(Visible);
        for (const auto& Quad:Plan.solidQuads) Walk.Face(Quad,Up,0);

        FrontRoomsLumenShell::Mount(*Root,Visible.Mesh,Palette,TEXT("DomeAuthoredTile"));

        auto& Ramp=Attach<UDynamicMeshComponent>(*Actor,*Root,TEXT("B4MWalkTop"));
        Ramp.SetVisibility(false);
        Ramp.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Ramp.SetGenerateOverlapEvents(false);
        Ramp.SetCanEverAffectNavigation(false);
        Ramp.SetComplexAsSimpleCollisionEnabled(true,false);
        Ramp.SetMesh(MoveTemp(Walk.Mesh));
        Ramp.RegisterComponent();
        Ramp.UpdateCollision(false);
        if (!FrontRoomsStructuresSP6B4M::Mount(*Actor,*Root,Spiral))
        {
            UE_LOG(LogTemp,Error,TEXT("SP6 could not mount the source B4-M flight geometry."));
            Reset();
            return false;
        }
        if(!FrontRoomsStructuresSP6DomeVault::Build(*Actor,*Root,Vault))
        {
            UE_LOG(LogTemp,Error,TEXT("SP6 authored dome and oculus: %s"),*Vault.Error);
            Reset();
            return false;
        }
        if(!DryFixtures.Build(*Actor,*Root,bWithApproach,FirstShadowOrdinal) ||
            !PoolFixtures.Build(*Actor,*Root,bWithApproach,FirstShadowOrdinal,bWithApproach) ||
            !DomeB.Build(*Actor,*Root,FirstShadowOrdinal))
        {
            const auto& Error=!DryFixtures.GetError().IsEmpty()?DryFixtures.GetError():
                !PoolFixtures.GetError().IsEmpty()?PoolFixtures.GetError():DomeB.GetError();
            UE_LOG(LogTemp,Error,TEXT("SP6 dry lamps: %s"),*Error);
            Reset();
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("SP6 built authored B2 and B4-M routes, %d boxes, %d walk faces and %d Relay-only blockers"),
            int32(Plan.collisionBoxes.size()),int32(Plan.solidQuads.size()),RelayBlockers.Num());
        return true;
    }

    void FScene::SetRelay(bool bEnabled)
    {
        for (const auto& Block:RelayBlockers)
            if (auto* Box=Block.Get()) Box->SetCollisionEnabled(bEnabled ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    }

    void FScene::SetAssetsToday(bool bToday)
    {
        Vault.SetAssetsToday(bToday);
        Spiral.SetAssetsToday(bToday);
    }

    void FScene::Reset()
    {
        DomeB.Reset();
        PoolFixtures.Reset();
        DryFixtures.Reset();
        if (auto* Actor=Owner.Get()) Actor->Destroy();
        Owner.Reset();
        RelayBlockers.Reset();
        Vault={};
        Spiral={};
    }
}

using namespace FrontRoomsStructuresSP6;

namespace
{
    constexpr float PoolDipLine=.6f, PoolDipSeconds=1.2f;
    constexpr auto PoolDistrict=FrontRoomsGalleryDryHid::District::PoolTerrain;

    bool StopInputRequested(const APlayerController& Player)
    {
        return FrontRoomsStructuresGallery::NumberedTravelRequested(Player) ||
            Player.WasInputKeyJustPressed(EKeys::R) || Player.WasInputKeyJustPressed(EKeys::LeftBracket) ||
            Player.WasInputKeyJustPressed(EKeys::RightBracket);
    }

    bool HomeRequested(const APlayerController& Player)
    {
        return Player.WasInputKeyJustPressed(EKeys::Home) && !Player.IsInputKeyDown(EKeys::LeftShift) &&
            !Player.IsInputKeyDown(EKeys::RightShift);
    }
}

AFrontRoomsStructuresSP6DomeWalker::AFrontRoomsStructuresSP6DomeWalker()
{
    BaseLook->SetLook(FrontRoomsGrade::EZone::DisplayPool);
}

void AFrontRoomsStructuresSP6DomeWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    Input->RemoveActionBinding(TEXT("Interact"),IE_Pressed);
    Input->BindKey(EKeys::R,IE_Pressed,this,&AFrontRoomsStructuresSP6DomeWalker::Repeat);
    Input->BindKey(EKeys::LeftBracket,IE_Pressed,this,&AFrontRoomsStructuresSP6DomeWalker::Previous);
    Input->BindKey(EKeys::RightBracket,IE_Pressed,this,&AFrontRoomsStructuresSP6DomeWalker::Next);
    Input->BindKey(EKeys::C,IE_Pressed,this,&AFrontRoomsStructuresSP6DomeWalker::ToggleRelay);
    Input->BindKey(EKeys::L,IE_Pressed,this,&AFrontRoomsStructuresSP6DomeWalker::ToggleDomeLighting);
}

FVector AFrontRoomsStructuresSP6DomeWalker::Feet() const
{
    return GetActorLocation()-FVector::UpVector*GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
}

void AFrontRoomsStructuresSP6DomeWalker::StopAt(int32 Stop)
{
    const auto* Mode=FindDome(*this);
    const int32 First=Mode ? Mode->FirstSourceStop() : 5;
    Index=(Mode && Mode->HasApproach() && (Stop==9 || Stop==10))?Stop:FMath::Clamp(Stop,First,7);
    const auto Pose=ResolveStop(Index);
    const auto Turn=Rotation(Pose);
    GetCharacterMovement()->StopMovementImmediately();
    SetActorLocationAndRotation(ToWorld(Pose.floor)+FVector::UpVector*(GetCapsuleComponent()->GetScaledCapsuleHalfHeight()+Source::TeleportLift*100.f),
        FRotator(0.,Turn.Yaw,0.),false,nullptr,ETeleportType::TeleportPhysics);
    if (auto* Driver=GetController()) Driver->SetControlRotation(Turn);
    GetCharacterMovement()->SetMovementMode(MOVE_Falling);
}

void AFrontRoomsStructuresSP6DomeWalker::Repeat() { StopAt(Index); }
void AFrontRoomsStructuresSP6DomeWalker::Previous()
{
    const auto* Mode=FindDome(*this);
    StopAt(OffsetSourceStop(Index,-1,Mode && Mode->HasApproach()));
}

void AFrontRoomsStructuresSP6DomeWalker::Next()
{
    const auto* Mode=FindDome(*this);
    StopAt(OffsetSourceStop(Index,1,Mode && Mode->HasApproach()));
}

void AFrontRoomsStructuresSP6DomeWalker::ToggleDomeLighting()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresSP6DomeMode>())
        Mode->ToggleDomeLighting();
}

void AFrontRoomsStructuresSP6DomeWalker::ToggleRelay()
{
    SetRelayBody(!bRelay);
}

void AFrontRoomsStructuresSP6DomeWalker::SetRelayBody(bool bEnabled)
{
    const FVector Floor=Feet();
    bRelay=bEnabled;
    const float Half=(bRelay?Source::RelayHeight:Source::PlayerHeight)*50.f;
    GetCapsuleComponent()->SetCapsuleHalfHeight(Half,false);
    FrontRoomsCamera->SetRelativeLocation(FVector(0.,0.,Source::Eye*100.f-Half));
    SetActorLocation(Floor+FVector::UpVector*Half,false,nullptr,ETeleportType::TeleportPhysics);
    GetCapsuleComponent()->UpdateOverlaps();
    if (auto* Mode=FindDome(*this)) Mode->ApplyRelay(bRelay);
}

void AFrontRoomsStructuresSP6DomeWalker::Tick(float Seconds)
{
    Super::Tick(Seconds);
    if (ToLocal(Feet()).y<Source::FailsafeY && GetController())
    {
        const auto* Mode=FindDome(*this);
        StopAt(Mode && Mode->HasApproach() ? 0 : 7);
    }
}

AFrontRoomsStructuresSP6DomeMode::AFrontRoomsStructuresSP6DomeMode()
{
    DefaultPawnClass=AFrontRoomsStructuresSP6DomeWalker::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}

void AFrontRoomsStructuresSP6DomeMode::InitGame(const FString& Name,const FString& Options,FString& Error)
{
    Super::InitGame(Name,Options,Error);
    bWithApproach=Name.EndsWith(TEXT("Structures_SP6_TerrainDry"));
    const int32 FirstOrdinal=FMath::Max(0,UGameplayStatics::GetIntOption(Options,TEXT("SP6FirstLampOrdinal"),40));
    if (!Error.IsEmpty()) return;
    if (!Scene.Build(*GetWorld(),bWithApproach,FirstOrdinal))
        Error=TEXT("SP6 requires its original dry shell and fixtures.");
    else
    {
        bPoolAssetsToday=FrontRoomsStructuresGallery::AssetsToday(*GetWorld());
        Scene.SetAssetsToday(bPoolAssetsToday);
        DryHid=FrontRoomsStructuresGallery::DryHidSession(*GetWorld(),PoolDistrict);
        if(auto* Session=DryHid.Get())
        {
            Session->SelectBuild(*GetWorld(),PoolDistrict,FrontRoomsGalleryDryHid::SourceSignature(!bPoolAssetsToday));
            Scene.PoolFixtures.RestoreWallArcs(*Session,*GetWorld());
        }
    }
}

void AFrontRoomsStructuresSP6DomeMode::RestartPlayer(AController* Player)
{
    if (!Player || !Scene.Owner.IsValid()) return;
    const int32 Initial=bWithApproach ? 0 : 7;
    const auto Entry=ResolveStop(Initial);
    const auto Turn=Rotation(Entry);
    // The player's capsule stays vertical while the controller carries the original downward view.
    RestartPlayerAtTransform(Player,FTransform(FRotator(0.,Turn.Yaw,0.),
        ToWorld(Entry.floor)+FVector::UpVector*(Source::PlayerHeight*50.f+Source::TeleportLift*100.f)));
    if (auto* Walker=Cast<AFrontRoomsStructuresSP6DomeWalker>(Player->GetPawn()))
    {
        Walker->SetArrivalStop(Initial);
        FrontRoomsStructuresGallery::RestoreRelayArrival(*Walker,[&]
        {
            Walker->SetRelayBody(true);
            return true;
        });
    }
    Player->SetControlRotation(Turn);
}

void AFrontRoomsStructuresSP6DomeMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Controller=GetWorld()->GetFirstPlayerController();
    if(!Controller || !Scene.Owner.IsValid())return;
    FVector ViewLocation;
    FRotator Facing;
    Controller->GetPlayerViewPoint(ViewLocation,Facing);
    const auto& World=*GetWorld();
    auto* Session=DryHid.Get();
    const bool bToday=FrontRoomsStructuresGallery::AssetsToday(World);
    const bool bAssetSwitch=bPoolAssetsToday!=bToday;
    if(bAssetSwitch)
    {
        bPoolAssetsToday=bToday;
        Scene.SetAssetsToday(bToday);
        Scene.PoolFixtures.RestartWallArcs();
        if(Session) Session->SelectBuild(World,PoolDistrict,FrontRoomsGalleryDryHid::SourceSignature(!bToday));
        if(Scene.DomeB.IsBEnabled())
            Scene.DomeB.HandleKey(EKeys::L,Scene.DryFixtures,Scene.PoolFixtures,ViewLocation);
    }
    const float Now=static_cast<float>(World.GetTimeSeconds());
    if(!bToday && !bAssetSwitch && !StopInputRequested(*Controller) &&
        !FrontRoomsStructuresGallery::LampModeRequested(*Controller) && HomeRequested(*Controller))
    {
        if(Session) Session->Home(World,PoolDistrict,false);
        else PoolDipUntil=Now+PoolDipSeconds;
    }
    Scene.DryFixtures.Tick(DeltaSeconds,ViewLocation);
    FrontRoomsStructuresSP6PoolFixtures::FDrive PoolDrive;
    PoolDrive.bGameModes=FrontRoomsStructuresGallery::GameLampModes(World);
    PoolDrive.PoolMains=!bToday && Now<PoolDipUntil ? PoolDipLine : 1.f;
    float ArcDelta=DeltaSeconds;
    if(Session)
        if(const auto Frame=Session->TickFor(World,PoolDistrict,DeltaSeconds))
        {
            PoolDrive.PoolMains=Frame->mains;
            ArcDelta=Frame->deltaSeconds;
        }
    Scene.PoolFixtures.Tick(ArcDelta,ViewLocation,PoolDrive);
    Scene.DomeB.Tick(DeltaSeconds,ViewLocation);
}

void AFrontRoomsStructuresSP6DomeMode::ToggleDomeLighting()
{
    auto* Controller=GetWorld()->GetFirstPlayerController();
    if(!Controller || !Scene.Owner.IsValid() || StopInputRequested(*Controller) || HomeRequested(*Controller) ||
        FrontRoomsStructuresGallery::LampModeRequested(*Controller) ||
        (GetWorld()->URL.HasOption(TEXT("StructuresGallery")) && Controller->WasInputKeyJustPressed(EKeys::Semicolon)))return;
    FVector ViewLocation;
    FRotator Facing;
    Controller->GetPlayerViewPoint(ViewLocation,Facing);
    Scene.DomeB.HandleKey(EKeys::L,Scene.DryFixtures,Scene.PoolFixtures,ViewLocation);
}

void AFrontRoomsStructuresSP6DomeMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(Reason==EEndPlayReason::LevelTransition)
        if(auto* Session=DryHid.Get()) Scene.PoolFixtures.SaveWallArcs(*Session,*GetWorld());
    Scene.Reset();
    Super::EndPlay(Reason);
}
