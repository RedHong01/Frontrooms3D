#include "FrontRoomsStairReceptacle.h"

#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/StaticMeshSocket.h"
#include "FrontRoomsPlayerPhone.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"

namespace
{
    UStaticMesh* FindKit(const TCHAR* Name)
    {
        const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Object, *Object);
        return LoadObject<UStaticMesh>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    UMaterialInterface* FindSurface(const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    }

    FVector Anchor(const UStaticMesh& Mesh, FName Name, FVector Fallback)
    {
        if (const auto* Socket = Mesh.FindSocket(Name)) return Socket->RelativeLocation;
        return Fallback;
    }

    UStaticMeshComponent* Mount(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, FName Tag,
        const FTransform& Pose, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        auto* Part = NewObject<UStaticMeshComponent>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Part);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(EComponentMobility::Movable);
        Part->SetStaticMesh(&Mesh);
        Part->SetRelativeTransform(Pose);
        Part->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Part->SetCanEverAffectNavigation(false);
        Part->SetLightingChannels(false, true, false);
        Part->ComponentTags.Add(Tag);
        Part->RegisterComponent();
        Parts.Add(Part);
        return Part;
    }

    void ApplyFinish(UStaticMeshComponent& Part, UMaterialInterface* Metal, UMaterialInterface* Device)
    {
        const auto& Slots = Part.GetStaticMesh()->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            FName Slot = Slots[Index].MaterialSlotName;
#if WITH_EDITORONLY_DATA
            if (!Slots[Index].ImportedMaterialSlotName.IsNone()) Slot = Slots[Index].ImportedMaterialSlotName;
#endif
            if (Metal && (Slot == TEXT("Prop_Aluminium") || Slot.ToString().StartsWith(TEXT("Prop_Thermoset"))))
                Part.SetMaterial(Index, Metal);
            if (Device && (Slot == TEXT("Prop_NylonIvory") || Slot == TEXT("Prop_PlasticOrange") ||
                Slot == TEXT("Prop_PlasticPutty")))
                Part.SetMaterial(Index, Device);
        }
    }

    void AddConduit(AActor& Owner, UStaticMeshComponent& Outlet, double CeilingCm,
        UMaterialInterface* Zinc, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
    {
        auto* Tile = FindKit(TEXT("Kit_ConduitEMT"));
        auto* Strap = FindKit(TEXT("Kit_ConduitStrap"));
        if (!Tile || !Strap) return;
        const FVector Base = Anchor(*Outlet.GetStaticMesh(), TEXT("conduit_base"), FVector(0., 0., 9.26));
        const double Length = CeilingCm - Outlet.GetRelativeLocation().Z - Base.Z;
        if (Length < 10.) return;

        const int32 Tiles = FMath::Max(1, FMath::CeilToInt((Length - 5.) / 100.));
        for (int32 Index = 0; Index < Tiles; ++Index)
        {
            const double Rise = 100. * Index;
            const double ScaleZ = Index == Tiles - 1 ? (Length - Rise) / 100. : 1.;
            auto* Part = Mount(Owner, Outlet, *Tile, TEXT("FrontRooms.Stair.Receptacle.Conduit"),
                FTransform(FQuat::Identity, Base + FVector(0., 0., Rise), FVector(1., 1., ScaleZ)), Parts);
            ApplyFinish(*Part, Zinc, nullptr);
        }
        for (double Rise = 25.; Rise < Length - 15.; Rise += 150.)
        {
            auto* Part = Mount(Owner, Outlet, *Strap, TEXT("FrontRooms.Stair.Receptacle.Strap"),
                FTransform(Base + FVector(0., 0., Rise)), Parts);
            ApplyFinish(*Part, Zinc, nullptr);
        }
    }
}

bool FFrontRoomsStairReceptacle::Build(AActor& Owner, USceneComponent& Parent, FVector Location, double CeilingCm,
    bool bDock, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
{
    auto* Mesh = FindKit(TEXT("Kit_OutletHandyBox"));
    bHandyBox = Mesh != nullptr;
    if (!Mesh) Mesh = FindKit(TEXT("Kit_OutletDuplex_Steel"));
    if (!Mesh) return false;

    auto* Device = bHandyBox ? FindSurface(TEXT("Prop_PlasticPutty_StairInside")) : nullptr;
    auto* Metal = FindSurface(bHandyBox ? TEXT("Stair_Emt") : TEXT("Stair_PlateInside"));
    auto* Face = Mount(Owner, Parent, *Mesh, TEXT("FrontRooms.Stair.Receptacle.Outlet"),
        FTransform(FRotator(0., -90., 0.), Location), Parts);
    ApplyFinish(*Face, Metal, Device);
    const FVector DefaultFace(bHandyBox ? 5.14 : .57, 0., 1.945);
    FaceTop = Anchor(*Mesh, TEXT("face_top"), DefaultFace);
    if (bHandyBox)
        AddConduit(Owner, *Face, CeilingCm, Metal, Parts);
    else if (auto* Screw = FindKit(TEXT("Kit_OutletScrew")))
    {
        const FVector At = Anchor(*Mesh, TEXT("screw_0"), FVector(.465, 0., 0.));
        auto* Part = Mount(Owner, *Face, *Screw, TEXT("FrontRooms.Stair.Receptacle.Screw"),
            FTransform(FRotator(0., 0., 23.), At), Parts);
        ApplyFinish(*Part, Metal, nullptr);
    }

    Outlet = Face;
    OutletKey = Face->GetFName();
    Phone = Owner.FindComponentByClass<UFrontRoomsPlayerPhoneComponent>();
    SetDocking(bDock);
    return true;
}

void FFrontRoomsStairReceptacle::SetDocking(bool bDock)
{
    auto* PlayerPhone = Phone.Get();
    if (!PlayerPhone) return;
    auto* Face = Outlet.Get();
    if (!bDock || !Face)
    {
        PlayerPhone->UnregisterOutlet(OutletKey);
        return;
    }

    const FTransform KitPose = Face->GetComponentTransform();
    const FTransform PlugPose = FTransform(FaceTop) * KitPose;
    PlayerPhone->RegisterOutlet(OutletKey, bHandyBox ? EFrontRoomsPhoneOutletKind::HandyBox : EFrontRoomsPhoneOutletKind::Plate,
        KitPose, PlugPose, Face, true);
}
