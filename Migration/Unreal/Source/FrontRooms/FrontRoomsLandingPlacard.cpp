#include "FrontRoomsLandingPlacard.h"
#include "FrontRoomsLandingPlacardAtlas.h"

#include "Components/BoxComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FrontRoomsLostSheetPaperMaterial.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsProceduralWorld.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace
{
    const TCHAR FramePath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_EvacPlacard/Kit_EvacPlacard.Kit_EvacPlacard");
    const TCHAR LensPath[] = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_EvacPlacardLens/Kit_EvacPlacardLens.Kit_EvacPlacardLens");

    UStaticMeshComponent* Mount(AActor& Owner, const FTransform& Pose, const TCHAR* Asset, const TCHAR* Tag)
    {
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, Asset, nullptr, LOAD_Quiet | LOAD_NoWarn);
        if (!Mesh) return nullptr;
        auto* Component = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Component->SetupAttachment(Owner.GetRootComponent());
        Component->SetStaticMesh(Mesh);
        Component->ComponentTags.Add(Tag);
        Component->SetCastShadow(false);
        Component->SetVisibility(false);
        Component->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Component->SetGenerateOverlapEvents(false);
        Owner.AddInstanceComponent(Component);
        Component->RegisterComponent();
        Component->SetWorldTransform(Pose);
        return Component;
    }
}

void FFrontRoomsLandingPlacard::SetMount(int32 InFloor, bool bWalkableStair, bool bLockedSheet,
    FIntPoint DoorCell, FVector DoorThreshold, const FTransform& Map)
{
    Floor = InFloor;
    bLocked = bLockedSheet;
    Door = DoorCell;
    const int32 Sign = bWalkableStair ? 1 : -1;
    Side = Door + FIntPoint(Sign, 0);
    Across = Side + FIntPoint(0, Sign);
    WallChunkCell = bWalkableStair ? Side : Across;
    OpeningChunkCell = bWalkableStair ? Door : Side;
    Pose = FrontRoomsLandingPlacard::Placement(DoorThreshold, Map, bWalkableStair);
}

void FFrontRoomsLandingPlacard::Refresh(AFrontRoomsProceduralWorld& World, TFunctionRef<bool(FIntPoint)> IsLoaded)
{
    using frontrooms::migration::EdgeKind;
    if (Floor < 2 || bRetired) return;
    if (!IsLoaded(WallChunkCell) || !IsLoaded(OpeningChunkCell))
    {
        SetShown(false);
        return;
    }
    if (World.TryRuntimeEdge(Door, Side).Get(EdgeKind::Wall) != EdgeKind::Open ||
        World.TryRuntimeEdge(Side, Across).Get(EdgeKind::Open) != EdgeKind::Wall)
    {
        Destroy(World);
        bRetired = true;
        return;
    }
    const FString NewLanguage = FrontRoomsPhoneText::Language();
    if (!Frame.IsValid() && !Build(World))
    {
        Destroy(World);
        bRetired = true;
        return;
    }
    if (Language != NewLanguage)
    {
        if (!ApplyPrint(World, NewLanguage))
            UE_LOG(LogTemp, Warning, TEXT("Could not bind the authored landing placard on floor %d for %s."), Floor, *NewLanguage);
        Language = NewLanguage;
    }
    SetShown(PrintTexture.IsValid());
}

bool FFrontRoomsLandingPlacard::Build(AFrontRoomsProceduralWorld& World)
{
    auto* Mounted = Mount(World, Pose, FramePath, TEXT("FrontRooms.StairLanding.Frame"));
    if (!Mounted) return false;
    Frame = Mounted;
    Lens = Mount(World, Pose, LensPath, TEXT("FrontRooms.StairLanding.Lens"));
    auto* Material = FrontRoomsLostSheetPaperMaterial::Load();
    if (!Material) return false;
    UMaterialInstanceDynamic* Paper = nullptr;
    for (int32 Slot = 0; Slot < Mounted->GetNumMaterials(); ++Slot)
    {
        auto* Previous = Mounted->GetMaterial(Slot);
        const auto* Base = Previous ? Previous->GetBaseMaterial() : nullptr;
        if (!Base || Base->GetFName() != TEXT("M_Prop_EvacPlan")) continue;
        if (!Paper) Paper = UMaterialInstanceDynamic::Create(Material, Mounted);
        Mounted->SetMaterial(Slot, Paper);
    }
    if (!Paper) return false;
    Glow.BindMaterial(*Paper, Side);

    const auto Bound = Mounted->GetStaticMesh()->GetBoundingBox();
    auto* Target = NewObject<UBoxComponent>(&World, NAME_None, RF_Transient);
    Target->SetupAttachment(Mounted);
    Target->ComponentTags.Add(TEXT("FrontRooms.StairLanding.Read"));
    Target->SetBoxExtent(Bound.GetExtent().ComponentMax(FVector(1., 1., 1.)));
    Target->SetRelativeLocation(Bound.GetCenter());
    Target->SetCollisionObjectType(ECC_WorldStatic);
    Target->SetCollisionResponseToAllChannels(ECR_Ignore);
    Target->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
    Target->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Target->SetGenerateOverlapEvents(false);
    World.AddInstanceComponent(Target);
    Target->RegisterComponent();
    Aim = Target;
    return true;
}

bool FFrontRoomsLandingPlacard::ApplyPrint(AFrontRoomsProceduralWorld& World, const FString& NewLanguage)
{
    auto* Paper = Glow.GetMaterial();
    if (!Paper) return false;
    auto Print = FrontRoomsLandingPlacard::ReadPrint(Floor, bLocked, NewLanguage);
    if (!Print) return false;
    auto* Image = FrontRoomsLandingPlacard::MountPrint(World, *Print, NewLanguage);
    auto* OriginalMask = FrontRoomsLandingPlacard::LoadTexture(Print->Glow, TEXTVIEW("en"));
    if (!Image || !OriginalMask || OriginalMask->SRGB) return false;
    auto* Mask = FrontRoomsLandingPlacardAtlas::Compose(World, *OriginalMask, NewLanguage, Print->Glow);
    Paper->SetTextureParameterValue(FrontRoomsLostSheetPaperMaterial::PrintParameter, Image);
    Paper->SetTextureParameterValue(FrontRoomsLostSheetPaperMaterial::GlowParameter, Mask);
    Paper->SetScalarParameterValue(FrontRoomsLostSheetPaperMaterial::FlipVParameter, 0.f);
    PrintTexture = Image;
    PrintData = MoveTemp(Print);
    return true;
}

void FFrontRoomsLandingPlacard::TickGlow(TFunctionRef<FrontRoomsPlacardPhosphor::FSample(FIntPoint)> Query,
    bool bCalm, bool bCaught, float Seconds)
{
    if (bShown) Glow.Tick(Query, bCalm, bCaught, Seconds);
}

bool FFrontRoomsLandingPlacard::AddReadTime(float Seconds)
{
    if (bStoredPlan || !FMath::IsFinite(Seconds) || Seconds <= 0.f) return false;
    ReadSeconds += Seconds;
    bStoredPlan = ReadSeconds >= 5.f;
    return bStoredPlan;
}

UTexture* FFrontRoomsLandingPlacard::GetPrint() const
{
    return PrintTexture.Get();
}

bool FFrontRoomsLandingPlacard::IsAimTarget(const UPrimitiveComponent* Hit) const
{
    return bShown && Hit && Hit == Aim.Get();
}

void FFrontRoomsLandingPlacard::SetShown(bool bShow)
{
    if (bShown == bShow) return;
    bShown = bShow;
    if (auto* Part = Frame.Get()) Part->SetVisibility(bShow);
    if (auto* Part = Lens.Get()) Part->SetVisibility(bShow);
    if (auto* Part = Aim.Get()) Part->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryOnly : ECollisionEnabled::NoCollision);
}

void FFrontRoomsLandingPlacard::Destroy(AActor& Owner)
{
    UActorComponent* Parts[] = {Aim.Get(), Lens.Get(), Frame.Get()};
    for (auto* Part : Parts)
        if (Part)
        {
            Owner.RemoveInstanceComponent(Part);
            Part->DestroyComponent();
        }
    *this = FFrontRoomsLandingPlacard{};
}
