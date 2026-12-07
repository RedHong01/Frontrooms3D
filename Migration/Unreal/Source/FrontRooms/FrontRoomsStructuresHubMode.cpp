#include "FrontRoomsStructuresHubMode.h"

#include "Camera/CameraComponent.h"
#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/InstancedStaticMeshComponent.h"
#include "Components/InputComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "ConvexVolume.h"
#include "Engine/CollisionProfile.h"
#include "Engine/GameViewportClient.h"
#include "Engine/LocalPlayer.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsProceduralLighting.h"
#include "FrontRoomsStructuresGalleryTravel.h"
#include "FrontRoomsStructuresHubSigns.h"
#include "FrontRoomsSurfaceBinding.h"
#include "GameFramework/CharacterMovementComponent.h"
#include "GameFramework/PlayerController.h"
#include "Materials/MaterialInterface.h"
#include "Misc/Paths.h"
#include "SceneView.h"
#include "Widgets/Layout/SBorder.h"
#include "Widgets/SOverlay.h"
#include "Widgets/Text/STextBlock.h"
#include "../../../UnrealCore/FrontRoomsStructuresHub.hpp"

namespace
{
    namespace Source=frontrooms::migration::structures_hub;
    namespace Gallery=FrontRoomsStructuresGallery;
    namespace Signs=FrontRoomsStructuresHubSigns;

    constexpr TCHAR HubMaterials[]=TEXT("/Game/FrontRooms/Structures/Hub/Materials/");
    constexpr TCHAR Surfaces[]=TEXT("/Game/FrontRooms/UnityImported/Materials/");
    constexpr TCHAR L03[]=TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/");

    FVector Cm(Source::Point Point) { return FVector(Point.z,Point.x,Point.y)*100.; }
    Source::Point Metres(FVector Centimetres)
    {
        return {float(Centimetres.Y*.01),float(Centimetres.Z*.01),float(Centimetres.X*.01)};
    }

    UMaterialInterface* Material(const TCHAR* Folder,const TCHAR* Name)
    {
        const FString Path=FString::Printf(TEXT("%s%s.%s"),Folder,Name,Name);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr,*Path));
    }

    UStaticMesh* Mesh(const TCHAR* Folder,const TCHAR* Name)
    {
        const FString Path=FString::Printf(TEXT("%s%s.%s"),Folder,Name,Name);
        return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,*Path));
    }

    template<typename T> T& Part(AActor& Owner,USceneComponent* Parent,FName Tag)
    {
        auto* Component=NewObject<T>(&Owner,NAME_None,RF_Transient);
        Owner.AddInstanceComponent(Component);
        if(Parent)Component->SetupAttachment(Parent);
        Component->SetMobility(EComponentMobility::Movable);
        Component->ComponentTags.Add(Tag);
        return *Component;
    }

    UStaticMeshComponent& Shape(AActor& Owner,USceneComponent& Root,UStaticMesh& MeshAsset,UMaterialInterface& Finish,
        FName Tag,FVector Centre,FVector Size,bool bSolid,bool bShadow=true,FQuat Rotation=FQuat::Identity)
    {
        auto& Part=::Part<UStaticMeshComponent>(Owner,&Root,Tag);
        const FBox Bounds=MeshAsset.GetBoundingBox();
        const FVector Scale=Size/Bounds.GetSize();
        Part.SetStaticMesh(&MeshAsset);
        Part.SetRelativeTransform(FTransform(Rotation,Centre-Rotation.RotateVector(Scale*Bounds.GetCenter()),Scale));
        Part.SetMaterial(0,&Finish);
        Part.SetCollisionProfileName(bSolid?UCollisionProfile::BlockAll_ProfileName:UCollisionProfile::NoCollision_ProfileName);
        Part.SetCastShadow(bShadow);
        Part.RegisterComponent();
        return Part;
    }

    void Sight(AFrontRoomsStructuresHubWalker& Pawn,FVector& Eye,FRotator& Facing)
    {
        FMinimalViewInfo View;
        Pawn.CalcCamera(0.f,View);
        Eye=View.Location;
        Facing=View.Rotation;
    }

    void Sign(AActor& Owner,USceneComponent& Root,UStaticMesh& Cube,UMaterialInterface& Panel,UMaterialInterface& Post,
        Source::Point At,const FString& Chip,const FString& Title,const FString& Body)
    {
        const FVector Top=Cm({At.x,2.05f,At.z});
        const FQuat Rotation=(Cm({Source::Spawn.x,2.05f,Source::Spawn.z})-Top).Rotation().Quaternion();
        const auto Position=[&](FVector Local){return Top+Rotation.RotateVector(Local);};
        float H=0;
        const auto Widget=Signs::Placard(Chip,Title,Body,H);
        Shape(Owner,Root,Cube,Panel,TEXT("StructuresHubPlacard"),Position({-2.,0.,-H*.5}),{3.,120.,H},true,false,Rotation);
        const float Foot=205.f-H;
        if(Foot>20.f && Foot<300.f)
            for(float Across:{-52.f,52.f})
                Shape(Owner,Root,Cube,Post,TEXT("StructuresHubPlacardPost"),Position({-3.,Across,-H-Foot*.5}),{4.,4.,Foot},
                    false,true,Rotation);

        auto& Ink=Part<UWidgetComponent>(Owner,&Root,TEXT("StructuresHubPlacardText"));
        Ink.SetRelativeTransform(FTransform(Rotation,Position({.2,0,0}),FVector(1.f/Signs::PixelsPerCm)));
        Ink.SetWidgetSpace(EWidgetSpace::World);
        Ink.SetPivot(FVector2D(.5,0.));
        Ink.SetDrawSize(FVector2D(120.f*Signs::PixelsPerCm,H*Signs::PixelsPerCm));
        Ink.SetBlendMode(EWidgetBlendMode::Transparent);
        Ink.SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Ink.SetCastShadow(false);
        Ink.SetWindowFocusable(false);
        Ink.SetTwoSided(false);
        Ink.SetSlateWidget(Widget);
        Ink.RegisterComponent();
    }
}

AFrontRoomsStructuresHubWalker::AFrontRoomsStructuresHubWalker()
{
    auto& Post=FrontRoomsCamera->PostProcessSettings;
    Post.bOverride_AutoExposureMethod=true;
    Post.AutoExposureMethod=AEM_Manual;
    Post.bOverride_AutoExposureApplyPhysicalCameraExposure=true;
    Post.AutoExposureApplyPhysicalCameraExposure=false;
    Post.bOverride_AutoExposureBias=true;
    Post.AutoExposureBias=.15f;
}

void AFrontRoomsStructuresHubWalker::UsePad()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresHubMode>())Mode->Use(*this);
}

void AFrontRoomsStructuresHubWalker::ResetToSpawn()
{
    if(auto* Mode=GetWorld()->GetAuthGameMode<AFrontRoomsStructuresHubMode>())Mode->RestartAtGallerySpawn(*this);
}

bool AFrontRoomsStructuresHubWalker::SetRelayBody(bool bEnabled)
{
    if (bEnabled && !Gallery::CanFitRelayBody(*this)) return false;
    auto& Capsule=*GetCapsuleComponent();
    const float Half=bEnabled?102.5f:87.5f;
    const FVector Center=GetActorLocation()+FVector::UpVector*(Half-Capsule.GetUnscaledCapsuleHalfHeight());
    SetActorLocation(Center,false,nullptr,ETeleportType::TeleportPhysics);
    Capsule.SetCapsuleHalfHeight(Half,true);
    FrontRoomsCamera->SetRelativeLocation(FVector(0.,0.,162.f-Half));
    return true;
}

void AFrontRoomsStructuresHubWalker::SetupPlayerInputComponent(UInputComponent* Input)
{
    Super::SetupPlayerInputComponent(Input);
    FInputKeyBinding RelayToggle(FInputChord(EKeys::C),IE_Pressed);
    RelayToggle.KeyDelegate.GetDelegateForManualSet().BindWeakLambda(this,[this]
    {
        SetRelayBody(!Gallery::IsRelayBody(*this));
    });
    Input->KeyBindings.Add(MoveTemp(RelayToggle));
    Input->BindKey(EKeys::R,IE_Pressed,this,&AFrontRoomsStructuresHubWalker::ResetToSpawn);
    for(int32 Index=Input->GetNumActionBindings()-1;Index>=0;--Index)
        if(Input->GetActionBinding(Index).GetActionName()==TEXT("Interact"))Input->RemoveActionBinding(Index);
    Input->BindAction(TEXT("Interact"),IE_Pressed,this,&AFrontRoomsStructuresHubWalker::UsePad);
}

AFrontRoomsStructuresHubMode::AFrontRoomsStructuresHubMode()
{
    DefaultPawnClass=AFrontRoomsStructuresHubWalker::StaticClass();
    PrimaryActorTick.bCanEverTick=true;
}

void AFrontRoomsStructuresHubMode::InitGame(const FString& MapName,const FString& Options,FString& ErrorMessage)
{
    Super::InitGame(MapName,Options,ErrorMessage);
    if(ErrorMessage.IsEmpty() && !Build())ErrorMessage=TEXT("Structures Hub requires its baked finishes and original L03 and placard assets.");
}

bool AFrontRoomsStructuresHubMode::Build()
{
    auto* Cube=Mesh(TEXT("/Engine/BasicShapes/"),TEXT("Cube"));
    auto* Cylinder=Mesh(TEXT("/Engine/BasicShapes/"),TEXT("Cylinder"));
    auto* Housing=Mesh(L03,TEXT("Troffer_L03_Housing_L0"));
    auto* Lens=Mesh(L03,TEXT("Troffer_L03_Lens"));
    auto* LensMaterial=Material(Surfaces,TEXT("M_Troffer_L03_Lens"));
    UMaterialInterface* Room[]={
        Material(Surfaces,TEXT("M_L0_Carpet")),Material(Surfaces,TEXT("M_L0_Ceiling")),Material(Surfaces,TEXT("M_L0_Wallpaper"))
    };
    auto* Plate=Material(HubMaterials,TEXT("M_HubPlate"));
    auto* AvailableRim=Material(HubMaterials,TEXT("M_HubRimReady"));
    auto* PendingRim=Material(HubMaterials,TEXT("M_HubRimPending"));
    auto* Panel=Material(HubMaterials,TEXT("M_HubPanel"));
    auto* Post=Material(HubMaterials,TEXT("M_HubPost"));
    if(!Cube || !Cylinder || !Housing || !Lens || !LensMaterial || !Room[0] || !Room[1] || !Room[2] ||
        !Plate || !AvailableRim || !PendingRim || !Panel || !Post)return false;
    for(int32 Face=0;Face<3;++Face)
        if(!FPaths::FileExists(FPaths::ProjectContentDir()/TEXT("FrontRooms/RuntimeData/Fonts")/Signs::FontPath(Face)))
            return false;
    Hall=GetWorld()->SpawnActor<AActor>();
    if(!Hall)return false;
    auto& Root=Part<USceneComponent>(*Hall,nullptr,TEXT("StructuresHub"));
    Hall->SetRootComponent(&Root);
    Root.RegisterComponent();

    for(const auto& Slab:Source::Shell)
        Shape(*Hall,Root,*Cube,*Room[static_cast<int32>(Slab.finish)],TEXT("StructuresHubShell"),Cm(Slab.center),Cm(Slab.size),true);
    auto& HousingBatch=Part<UInstancedStaticMeshComponent>(*Hall,&Root,TEXT("StructuresHubTrofferHousing"));
    auto& LensBatch=Part<UInstancedStaticMeshComponent>(*Hall,&Root,TEXT("StructuresHubTrofferLens"));
    HousingBatch.SetStaticMesh(Housing);
    LensBatch.SetStaticMesh(Lens);
    LensBatch.SetMaterial(0,LensMaterial);
    LensBatch.NumCustomDataFloats=FrontRoomsLampLens::ColorChannels;
    for(auto* Batch:{&HousingBatch,&LensBatch})
    {
        Batch->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Batch->SetCastShadow(false);
        Batch->RegisterComponent();
    }
    const float Hang=float(Lens->GetBoundingBox().Max.Z)+.1f;
    for(int32 Ordinal=0;Ordinal<Source::Columns*Source::Rows;++Ordinal)
    {
        const FVector At=Cm(Source::LampMount(Ordinal));
        const FTransform Hung(At-FVector(0,0,Hang));
        HousingBatch.AddInstance(Hung);
        const int32 Index=LensBatch.AddInstance(Hung);
        auto& Lamp=Part<USpotLightComponent>(*Hall,&Root,TEXT("StructuresHubL03"));
        Lamp.SetRelativeLocation(At-FVector(0,0,Source::EmitterDrop*100.f));
        Lamp.SetRelativeRotation(FVector::DownVector.Rotation());
        Lamp.SetIntensityUnits(ELightUnits::Candelas);
        Lamp.SetIntensity(5.f*2.984f);
        Lamp.SetLightColor(FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f,.96f,.88f)),false);
        Lamp.SetAttenuationRadius(1000.f);
        Lamp.SetInnerConeAngle(48.f);
        Lamp.SetOuterConeAngle(81.f);
        Lamp.SetCastShadows(false);
        Lamp.RegisterComponent();
        Lighting.Add(Lamp,Lamp.GetRelativeLocation(),{},&LensBatch,Index);
    }
    for(int32 Key=1;Key<=9;++Key)
    {
        const auto Plan=Source::PadAt(Key);
        const FVector Centre=Cm(Plan.at);
        const bool bReady=Gallery::HasDistrict(Key);
        Shape(*Hall,Root,*Cylinder,*Plate,TEXT("StructuresHubPlate"),Centre+FVector(0,0,1.),{90.,90.,2.},false);
        Shape(*Hall,Root,*Cylinder,bReady?*AvailableRim:*PendingRim,TEXT("StructuresHubRim"),Centre+FVector(0,0,1.2),
            {96.,96.,.8},false,false);

        auto& Pad=Part<UBoxComponent>(*Hall,&Root,TEXT("StructuresHubPad"));
        Pad.SetRelativeLocation(Centre+FVector(0,0,1.));
        Pad.SetBoxExtent({45.,45.,1.});
        Pad.SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        Pad.RegisterComponent();
        Pads[Key-1]=&Pad;

        const auto& District=Signs::District(Key);
        Sign(*Hall,Root,*Cube,*Panel,*Post,Plan.sign,FString::FromInt(Key),District.Code,Signs::DistrictBody(Key,bReady));
    }
    Sign(*Hall,Root,*Cube,*Panel,*Post,{2.493f,1.5f,1.6f},TEXT(""),TEXT("按键"),Signs::Keys());
    Sign(*Hall,Root,*Cube,*Panel,*Post,{-2.493f,1.5f,1.6f},TEXT(""),TEXT("这里没有的东西"),Signs::Exclusions());
    return true;
}

void AFrontRoomsStructuresHubMode::RestartPlayer(AController* Player)
{
    if (!Hall || !Player) return;
    RestartPlayerAtTransform(Player,FTransform(FRotator::ZeroRotator,Cm(Source::Spawn)+FVector(0,0,89.5)));
    if (auto* Walker=Cast<AFrontRoomsStructuresHubWalker>(Player->GetPawn()))
        Gallery::RestoreRelayArrival(*Walker,[&]{return Walker->SetRelayBody(true);},true);
}

void AFrontRoomsStructuresHubMode::RestartAtGallerySpawn(AFrontRoomsStructuresHubWalker& Pawn)
{
    Pawn.GetCharacterMovement()->StopMovementImmediately();
    const float Half=Pawn.GetCapsuleComponent()->GetScaledCapsuleHalfHeight();
    Pawn.SetActorLocationAndRotation(Cm(Source::Spawn)+FVector(0,0,Half+2.f),FRotator::ZeroRotator,false,nullptr,ETeleportType::TeleportPhysics);
    if(auto* Player=Pawn.GetController())Player->SetControlRotation(FRotator::ZeroRotator);
    Notice.Reset();
}

int32 AFrontRoomsStructuresHubMode::CurrentPad(AFrontRoomsStructuresHubWalker& Pawn) const
{
    FVector Eye;
    FRotator Facing;
    Sight(Pawn,Eye,Facing);
    FHitResult Hit;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(StructuresHubPad),false,&Pawn);
    if(GetWorld()->LineTraceSingleByChannel(Hit,Eye,Eye+Facing.Vector()*(Source::PadReach*100.f),ECC_Visibility,Query))
        for(int32 Index=0;Index<Pads.Num();++Index)
            if(Pads[Index].Get()==Hit.GetComponent())return Index+1;
    const FVector Feet=Pawn.GetActorLocation()-FVector::UpVector*Pawn.GetSimpleCollisionHalfHeight();
    return Source::PadUnder(Metres(Feet));
}

void AFrontRoomsStructuresHubMode::Use(AFrontRoomsStructuresHubWalker& Pawn)
{
    if(const int32 Key=CurrentPad(Pawn))Select(Key);
}

void AFrontRoomsStructuresHubMode::Select(int32 Key,bool bNumberedEntry)
{
    if(Key<1 || Key>9 || Gallery::Open(*GetWorld(),Key,bNumberedEntry))return;
    Notice=FString::Printf(TEXT("%s（尚未移植到 Unreal）"),Signs::District(Key).Title);
    NoticeUntil=GetWorld()->GetTimeSeconds()+3.;
    SetPrompt(Notice);
}

void AFrontRoomsStructuresHubMode::SetPrompt(const FString& Value)
{
    if(!Prompt.IsValid())
    {
        auto* Viewport=GetWorld()->GetGameViewport();
        if(!Viewport || Value.IsEmpty())return;
        const FSlateFontInfo Font=Signs::Font(0,16);
        PromptRoot=SNew(SOverlay).Visibility(EVisibility::HitTestInvisible)
            +SOverlay::Slot().HAlign(HAlign_Center).VAlign(VAlign_Bottom).Padding(0,0,0,54)
            [SAssignNew(Prompt,STextBlock).Font(Font).ColorAndOpacity(FLinearColor(.957f,.945f,.91f))];
        Viewport->AddViewportWidgetContent(PromptRoot.ToSharedRef(),5);
        PromptViewport=Viewport;
    }
    Prompt->SetText(FText::FromString(Value));
}

void AFrontRoomsStructuresHubMode::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    auto* Player=GetWorld()->GetFirstPlayerController();
    auto* Pawn=Player?Player->GetPawn<AFrontRoomsStructuresHubWalker>():nullptr;
    if(!Pawn)return;
    FVector Eye;
    FRotator Facing;
    Sight(*Pawn,Eye,Facing);
    FSceneViewProjectionData Projection;
    FConvexVolume Frustum;
    const auto* Local=Player->GetLocalPlayer();
    const bool bProjection=Local && Local->ViewportClient && Local->ViewportClient->Viewport &&
        Local->GetProjectionData(Local->ViewportClient->Viewport,Projection);
    if(bProjection)GetViewFrustumBounds(Frustum,Projection.ComputeViewProjectionMatrix(),true,true);
    Lighting.Tick(DeltaSeconds,Eye,true,false,FrontRoomsProceduralLighting::GetReduceFlashing(),
        Gallery::GameLampModes(*GetWorld()),
        [&](FVector Lamp){return !bProjection || Frustum.IntersectSphere(Lamp,70.f);});
    if(!Notice.IsEmpty() && GetWorld()->GetTimeSeconds()<NoticeUntil)
    {
        SetPrompt(Notice);
        return;
    }
    const int32 Key=CurrentPad(*Pawn);
    SetPrompt(Key?FString(TEXT("E  ·  "))+Signs::PadLabel(Key,Gallery::HasDistrict(Key)):FString());
}

void AFrontRoomsStructuresHubMode::EndPlay(const EEndPlayReason::Type Reason)
{
    if(PromptRoot.IsValid())
        if(auto* Viewport=PromptViewport.Get())Viewport->RemoveViewportWidgetContent(PromptRoot.ToSharedRef());
    Prompt.Reset();
    PromptRoot.Reset();
    Super::EndPlay(Reason);
}
