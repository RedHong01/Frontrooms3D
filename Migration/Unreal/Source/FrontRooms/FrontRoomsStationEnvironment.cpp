#include "FrontRoomsStationEnvironment.h"
#include "FrontRoomsPropForms.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStationAnnunciatorArt.h"
#include "FrontRoomsStationKeyPlateArt.h"
#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsStationPaperDateOverlay.h"
#include "FrontRoomsWaitingPrintArt.h"
#include "FrontRoomsDeskFob.h"
#include "FrontRoomsPhoneCardPrint.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsStationTv.h"
#include "FrontRoomsStationTvLightMaterial.h"
#include "Engine/StaticMeshSocket.h"

#include "../../../UnrealCore/FrontRoomsFirstRoom.hpp"
#include "../../../UnrealCore/FrontRoomsFloorStation.hpp"
#include "FrontRoomsPhoneOutletBinding.h"

#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInterface.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
    using frontrooms::migration::MapConstants;
    using frontrooms::migration::ModuleMarker;
    using frontrooms::migration::ModuleMarkerKind;
    using frontrooms::migration::ModuleProp;

    using FObject = TSharedPtr<FJsonObject>;

    FObject Child(const FObject& Parent, const TCHAR* Name)
    {
        const FObject* Object = nullptr;
        return Parent && Parent->TryGetObjectField(Name, Object) && Object ? *Object : nullptr;
    }

    double Number(const FObject& Object, const TCHAR* Name)
    {
        double Value = 0.0;
        return Object && Object->TryGetNumberField(Name, Value) && FMath::IsFinite(Value) ? Value : 0.0;
    }

    FString Text(const FObject& Object, const TCHAR* Name)
    {
        FString Value;
        if (Object) Object->TryGetStringField(Name, Value);
        return Value;
    }

    FVector Vector(const FObject& Object, const TCHAR* Name)
    {
        const FObject V = Child(Object, Name);
        return FVector(Number(V, TEXT("x")), Number(V, TEXT("y")), Number(V, TEXT("z")));
    }

    FVector ArrayVector(const FObject& Object, const TCHAR* Name)
    {
        const TArray<TSharedPtr<FJsonValue>>* Values = nullptr;
        if (!Object || !Object->TryGetArrayField(Name, Values) || Values->Num() != 3) return FVector::ZeroVector;
        return FVector((*Values)[0]->AsNumber(), (*Values)[1]->AsNumber(), (*Values)[2]->AsNumber());
    }

    FVector ToAxes(const FVector& Unity)
    {
        return FVector(Unity.Z, Unity.X, Unity.Y);
    }

    FVector ToCentimeters(const FVector& Unity)
    {
        return 100.0 * ToAxes(Unity);
    }

    FTransform LocalPose(const FVector& Position, double Yaw)
    {
        // Unity +Z forward and Y up become UE +X forward and Z up.
        return FTransform(FRotator(0.0, Yaw, 0.0), ToCentimeters(Position));
    }

    FTransform ReadPartPose(const FObject& Part)
    {
        const FObject Rotation = Child(Part, TEXT("rotation"));
        const FVector Axis = ToAxes(Vector(Part, TEXT("rotation")));
        const FQuat Q(Axis.X, Axis.Y, Axis.Z, Number(Rotation, TEXT("w")));
        return FTransform(Q.GetNormalized(), ToCentimeters(Vector(Part, TEXT("position"))),
            ToAxes(Vector(Part, TEXT("scale"))));
    }

    template <typename T>
    T* MakeComponent(AActor& Owner, USceneComponent& Parent, FFrontRoomsStationEnvironment& State, const FTransform& Pose)
    {
        T* Component = NewObject<T>(&Owner, NAME_None, RF_Transient);
        Owner.AddInstanceComponent(Component);
        Component->SetupAttachment(&Parent);
        Component->SetMobility(EComponentMobility::Movable);
        Component->SetRelativeTransform(Pose);
        State.Components.Add(Component);
        return Component;
    }

    UStaticMeshComponent* MountMesh(AActor& Owner, USceneComponent& Parent, FFrontRoomsStationEnvironment& State,
        UStaticMesh* Mesh, const FTransform& Pose, bool bSolid = false)
    {
        if (!Mesh) return nullptr;
        UStaticMeshComponent* Part = MakeComponent<UStaticMeshComponent>(Owner, Parent, State, Pose);
        Part->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
        Part->SetLightingChannels(true, false, true);
        Part->SetCanEverAffectNavigation(false);
        Part->SetCollisionProfileName(bSolid ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
        Part->RegisterComponent();
        return Part;
    }

    UBoxComponent* Box(AActor& Owner, USceneComponent& Parent, FFrontRoomsStationEnvironment& State, const FTransform& Pose,
        FVector SizeCm, bool bVisibilityOnly)
    {
        if (SizeCm.GetMin() <= 0.0 || SizeCm.ContainsNaN()) return nullptr;
        UBoxComponent* Result = MakeComponent<UBoxComponent>(Owner, Parent, State, Pose);
        Result->SetBoxExtent(SizeCm * 0.5, false);
        Result->SetCanEverAffectNavigation(false);
        if (bVisibilityOnly)
        {
            Result->SetCollisionEnabled(ECollisionEnabled::QueryOnly);
            Result->SetCollisionResponseToAllChannels(ECR_Ignore);
            Result->SetCollisionResponseToChannel(ECC_Visibility, ECR_Block);
        }
        else
        {
            Result->SetCollisionProfileName(UCollisionProfile::BlockAll_ProfileName);
        }
        Result->SetGenerateOverlapEvents(false);
        Result->SetHiddenInGame(true);
        Result->RegisterComponent();
        return Result;
    }

    UStaticMesh* KitMesh(const FFrontRoomsStationEnvironmentData& Data, const FString& Kit)
    {
        const FFrontRoomsModulePropKit* Record = Data.Catalog.PropKits.Find(Kit);
        return Record ? Cast<UStaticMesh>(Record->Mesh.TryLoad()) : nullptr;
    }

    bool Overlap(const FBox2D& A, const FBox2D& B)
    {
        return A.bIsValid && B.bIsValid && A.Max.X > B.Min.X && B.Max.X > A.Min.X &&
            A.Max.Y > B.Min.Y && B.Max.Y > A.Min.Y;
    }

    FBox2D PropBounds(const ModuleProp& Prop, const FBox2D& Shape)
    {
        FBox2D Result(ForceInit);
        if (!Shape.bIsValid) return Result;
        const double Angle = FMath::DegreesToRadians(static_cast<double>(Prop.yaw));
        const float C = FMath::Cos(Angle);
        const float S = FMath::Sin(Angle);
        for (const float X : {static_cast<float>(Shape.Min.X), static_cast<float>(Shape.Max.X)})
        for (const float Z : {static_cast<float>(Shape.Min.Y), static_cast<float>(Shape.Max.Y)})
        {
            Result += FVector2D(Prop.x + X * C + Z * S, Prop.z - X * S + Z * C);
        }
        return Result;
    }

    const ModuleMarker* Marker(const FFrontRoomsStationEnvironmentData& Data, ModuleMarkerKind Kind)
    {
        for (const ModuleMarker& Marker : Data.Catalog.Modules.front().markers)
        {
            if (Marker.kind == Kind) return &Marker;
        }
        return nullptr;
    }

    void AddAuthoredBoxes(AActor& Owner, USceneComponent& Mesh, const FObject& Record, FFrontRoomsStationEnvironment& State)
    {
        const TArray<TSharedPtr<FJsonValue>>* Colliders = nullptr;
        if (!Record || !Record->TryGetArrayField(TEXT("colliders"), Colliders)) return;
        for (const TSharedPtr<FJsonValue>& Value : *Colliders)
        {
            const FObject Collider = Value->AsObject();
            Box(Owner, Mesh, State, LocalPose(ArrayVector(Collider, TEXT("centre")), 0.0),
                ToCentimeters(ArrayVector(Collider, TEXT("size"))), false);
        }
    }

    FBox2D InsideOpening(const frontrooms::migration::FloorStationPlan& Plan, frontrooms::migration::GridCoord In,
        frontrooms::migration::GridCoord Out, const FObject& Art)
    {
        using namespace frontrooms::migration;
        constexpr double Tile = MapConstants::CellSizeMeters;
        MapCarveArch Arch;
        const bool bArch = Plan.carve.TryArch(In, Out, Arch);
        const double Half = bArch ? Arch.width * 0.5 : 0.5;
        const double Center = bArch ? Arch.center : 0.5 * Tile;
        const double Depth = Number(Art, bArch ? TEXT("entryClearDepth") : TEXT("doorClearDepth")) + Number(Art, TEXT("wallHalf"));
        const double X = (In.x - Plan.layout.station.x) * Tile;
        const double Y = (In.y - Plan.layout.station.y) * Tile;
        if (In.x != Out.x)
        {
            const double Start = Out.x < In.x ? X : X + Tile - Depth;
            return FBox2D(FVector2D(Start, Y + Center - Half), FVector2D(Start + Depth, Y + Center + Half));
        }
        const double Start = Out.y < In.y ? Y : Y + Tile - Depth;
        return FBox2D(FVector2D(X + Center - Half, Start), FVector2D(X + Center + Half, Start + Depth));
    }

    void BuildProps(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data, const FVector& SW,
        const frontrooms::migration::RoomModuleData& Module, FFrontRoomsStationEnvironment& State,
        const frontrooms::migration::FloorStationPlan* FloorPlan = nullptr)
    {
        constexpr double Tile = MapConstants::CellSizeMeters;
        FBox2D E1Clear(ForceInit), E2Clear(ForceInit), DoorSweep(ForceInit), AxisStrip(ForceInit);
        if (FloorPlan)
        {
            const auto& Layout = FloorPlan->layout;
            E1Clear = InsideOpening(*FloorPlan, Layout.e1In, Layout.e1Out, Data.Art);
            E2Clear = InsideOpening(*FloorPlan, Layout.e2In, Layout.e2Out, Data.Art);
        }
        else
        {
            const double North = Module.depth * Tile;
            const double Entrance = Number(Data.Template, TEXT("entrance"));
            const double Axis = (Entrance + .5) * Tile;
            const double E2 = (Number(Data.Template, TEXT("e2Row")) + .5) * Tile;
            const double E1Half = Number(Data.Template, TEXT("e1Width")) * .5;
            const double E2Half = Number(Data.Template, TEXT("e2Width")) * .5;
            const double WallHalf = Number(Data.Art, TEXT("wallHalf"));
            const double ArchDepth = WallHalf + Number(Data.Art, TEXT("entryClearDepth"));
            const double DoorDepth = WallHalf + Number(Data.Art, TEXT("doorClearDepth"));
            const double AxisHalf = Number(Data.Art, TEXT("axisHalfWidth"));
            E1Clear = FBox2D(FVector2D(Axis - E1Half, North - ArchDepth), FVector2D(Axis + E1Half, North));
            E2Clear = FBox2D(FVector2D(0.0, E2 - E2Half), FVector2D(ArchDepth, E2 + E2Half));
            DoorSweep = FBox2D(FVector2D(Entrance * Tile, 0.0), FVector2D((Entrance + 1) * Tile, DoorDepth));
            AxisStrip = FBox2D(FVector2D(Axis - AxisHalf, 0.0), FVector2D(Axis + AxisHalf, North));
        }
        const double AxisHeight = Number(Data.Art, TEXT("axisMaxHeight"));
        const double RelayHeight = Number(Data.Art, TEXT("relayHeight"));
        auto* Phone = Owner.FindComponentByClass<UFrontRoomsPlayerPhoneComponent>();

        struct FProp
        {
            FString Kit;
            FBox2D Bounds = FBox2D(ForceInit);
            FObject Record;
            bool bOmitted = false;
        };
        const int32 Count = static_cast<int32>(Module.props.size());
        TArray<FProp> Props;
        Props.SetNum(Count);
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const ModuleProp& Authored = Module.props[Index];
            FProp& Prop = Props[Index];
            Prop.Kit = UTF8_TO_TCHAR(Authored.kit.c_str());
            const FFrontRoomsModulePropKit* Kit = Data.Catalog.PropKits.Find(Prop.Kit);
            if (!Kit) continue;
            Prop.Record = Data.KitRecords.FindRef(Prop.Kit);
            Prop.Bounds = PropBounds(Authored, Kit->Footprint);
            Prop.bOmitted = Overlap(Prop.Bounds, DoorSweep) ||
                (!Authored.noCollider && Authored.y <= RelayHeight &&
                    (Overlap(Prop.Bounds, E1Clear) || Overlap(Prop.Bounds, E2Clear))) ||
                (Authored.y + Number(Prop.Record, TEXT("height")) > AxisHeight && Overlap(Prop.Bounds, AxisStrip));
        }

        UStaticMeshComponent* Television = nullptr;
        UStaticMeshComponent* Bracket = nullptr;
        for (int32 Index = 0; Index < Count; ++Index)
        {
            const ModuleProp& Authored = Module.props[Index];
            const FProp& Prop = Props[Index];
            bool bOmitted = Prop.bOmitted;
            if (!bOmitted && Authored.y > .01f && Authored.y <= RelayHeight)
            {
                for (int32 Other = 0; Other < Count; ++Other)
                {
                    if (Other != Index && Props[Other].bOmitted && Module.props[Other].y <= .01f &&
                        Overlap(Prop.Bounds, Props[Other].Bounds))
                    {
                        bOmitted = true;
                        break;
                    }
                }
            }
            if (bOmitted)
            {
                ++State.PropsOmitted;
                continue;
            }
            const bool bChargerSet = Prop.Kit == TEXT("Kit_PhoneChargeSet");
            if (bChargerSet && (!FloorPlan || (Phone && Phone->HasCharger()) || State.ChargerPresentation.IsValid())) continue;

            const FTransform Placement = LocalPose(SW + FVector(Authored.x, Authored.y, Authored.z), Authored.yaw);
            UStaticMeshComponent* Mesh = MountMesh(Owner, Root, State,
                FrontRoomsPropForms::At(KitMesh(Data, Prop.Kit), FrontRoomsPropForms::InMap(Root, Placement.GetLocation())), Placement);
            if (!Mesh)
            {
                ++State.PropsMissing;
                continue;
            }
            if (Prop.Kit == TEXT("Kit_KeySwitchPlate")) State.KeyPlates.Add(Mesh);
            if (Prop.Kit == TEXT("Kit_FireAnnunciator") &&
                Mesh->GetMaterialIndex(FrontRoomsStationAnnunciatorArt::SlotName) != INDEX_NONE)
                State.Annunciators.Add(Mesh);
            if (FrontRoomsWaitingPrintArt::HasPrintedSlot(*Mesh)) State.WaitingPrints.Add(Mesh);
            if (Mesh->GetMaterialIndex(FrontRoomsStationPaperArt::SlotName) != INDEX_NONE) State.PaperPrints.Add(Mesh);
            // Unity kits add only their authored box colliders, and skip them for NoCollider props.
            if (!Authored.noCollider) AddAuthoredBoxes(Owner, *Mesh, Prop.Record, State);
            RegisterFrontRoomsPhoneOutlet(Phone, FName(*Prop.Kit), *Mesh);
            if (Prop.Kit == TEXT("Kit_CRTTV_Station")) Television = Mesh;
            if (Prop.Kit == TEXT("Kit_TVWallBracket")) Bracket = Mesh;
            if (bChargerSet)
            {
                State.ChargerPresentation = Mesh;
                FBox Bounds = Mesh->Bounds.GetBox();
                UStaticMesh* Card = LoadObject<UStaticMesh>(nullptr,
                    TEXT("/Game/FrontRooms/UnityImported/Props/Kit_PhoneChargeSet/Kit_PhoneChargeSet_card_LOD0.Kit_PhoneChargeSet_card_LOD0"),
                    nullptr, LOAD_NoWarn);
                if (auto* CardPart = MountMesh(Owner, *Mesh, State, Card, FTransform::Identity))
                {
                    State.ChargerCard = CardPart;
                    FrontRoomsPhoneCardPrint::Follow(*CardPart, State.ChargerCardLanguage);
                    Bounds += CardPart->Bounds.GetBox();
                }
                State.ChargerAimPoint = Bounds.GetCenter();
            }
            ++State.AuthoredPropsBuilt;
        }
        RefreshFrontRoomsStationPrints(State);
        if (Television)
        {
            if (Bracket && Bracket->GetStaticMesh())
            {
                const UStaticMeshSocket* Socket = Bracket->GetStaticMesh()->FindSocket(TEXT("set_mount"));
                const FVector Mount = Socket ? Socket->RelativeLocation : FVector(5., 0., 236.);
                const FTransform BracketPose = Bracket->GetRelativeTransform();
                const FQuat Tilt = BracketPose.GetRotation() * FRotator(-20., 0., 0.).Quaternion();
                const FVector Min = Television->GetStaticMesh()->GetBoundingBox().Min;
                const FVector RearBottom(Min.X, 0., Min.Z);
                Television->SetRelativeLocationAndRotation(BracketPose.TransformPosition(Mount) - Tilt.RotateVector(RearBottom), Tilt);
            }
            auto* Tv = NewObject<UFrontRoomsStationTvComponent>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Tv);
            Tv->RegisterComponent();
            if (Tv->Configure(*Television))
            {
                State.Television = Tv;
                State.TelevisionSet = Television;
            }
            else
            {
                Owner.RemoveInstanceComponent(Tv);
                Tv->DestroyComponent();
            }
        }
    }

    bool BuildPlacard(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data, const FVector& SW,
        FFrontRoomsStationEnvironment& State)
    {
        const ModuleMarker* Mount = Marker(Data, ModuleMarkerKind::Placard);
        if (!Mount) return false;
        FTransform Pose = LocalPose(SW + FVector(Mount->x, Mount->y, Mount->z), Mount->yaw);
        State.PlacardAnchor = Pose * Root.GetComponentTransform();
        const FVector Proud(Number(Data.Art, TEXT("placardMountProud")) * 100.0, 0.0, 0.0);
        Pose.AddToTranslation(Pose.TransformVectorNoScale(Proud));
        UStaticMeshComponent* Frame = MountMesh(Owner, Root, State,
            KitMesh(Data, Text(Data.Art, TEXT("placardKit"))), Pose);
        if (!Frame) return false;
        Frame->SetCastShadow(false);
        constexpr double CellMetres = MapConstants::CellSizeMeters;
        const FIntPoint GlowCell(FMath::FloorToInt32((SW.X + Mount->x) / CellMetres),
            FMath::FloorToInt32((SW.Z + Mount->z) / CellMetres));
        State.PlacardGlow.Bind(*Frame, GlowCell);
        State.PlacardGlow.ShowLanguage(FrontRoomsPhoneText::Language());
        if (UStaticMeshComponent* Lens = MountMesh(Owner, Root, State,
            KitMesh(Data, Text(Data.Art, TEXT("placardLensKit"))), Pose))
        {
            Lens->SetCastShadow(false);
        }
        const FVector Min = Vector(Data.Art, TEXT("placardBoundsMin"));
        const FVector Max = Vector(Data.Art, TEXT("placardBoundsMax"));
        FTransform FrameBox = Pose;
        FrameBox.SetTranslation(Pose.TransformPosition(ToCentimeters((Min + Max) * .5)));
        State.PlacardTarget = Box(Owner, Root, State, FrameBox, ToCentimeters(Max - Min), true);
        FTransform Face = Pose;
        Face.SetTranslation(Pose.TransformPosition(ToCentimeters(Vector(Data.Art, TEXT("placardFace")))));
        State.PlacardPose = Face * Root.GetComponentTransform();
        return State.PlacardTarget.IsValid();
    }

    /** The terminal on the guard's desk, and the last guard's phone beside its keyboard: face up, its top to the terminal. */
    bool BuildDesk(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data, const FVector& SW,
        FFrontRoomsStationEnvironment& State)
    {
        namespace Desk = frontrooms::migration::first_room;
        const auto At = [&SW](const Desk::Place& Spot) { return SW + FVector(Spot.x, Spot.y, Spot.z); };
        // Its own box stops the look, so that the screen behind the bezel can still be read.
        State.DeskMonitor = MountMesh(Owner, Root, State, KitMesh(Data, TEXT("Kit_CRTMonitor")), LocalPose(At(Desk::TerminalAt), 0.), true);
        const FQuat FaceUp = FRotationMatrix::MakeFromXZ(FVector::UpVector, FVector::BackwardVector).ToQuat();
        State.DeskPhone = MountMesh(Owner, Root, State, KitMesh(Data, TEXT("Kit_Phone_Handset")),
            FTransform(FaceUp, ToCentimeters(At(Desk::PhoneAt) + FVector(0., Desk::PhoneBack, 0.))));
        // Nothing drives it yet: until the take its glass is as dark as the case, as in the original.
        if (auto* Handset = State.DeskPhone.Get())
        {
            const int32 Glass = Handset->GetMaterialIndex(TEXT("Prop_PhoneLCD")), Case = Handset->GetMaterialIndex(TEXT("Prop_PhonePlastic"));
            if (Glass != INDEX_NONE && Case != INDEX_NONE) Handset->SetMaterial(Glass, Handset->GetMaterial(Case));
        }
        return State.DeskMonitor.IsValid() && State.DeskPhone.IsValid();
    }

    bool BuildStationKey(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data,
        const FTransform& Pose, FFrontRoomsStationEnvironment& State, bool bDeskFob)
    {
        const TArray<TSharedPtr<FJsonValue>>* Parts = nullptr;
        if (!Data.Art->TryGetArrayField(TEXT("doorKeyParts"), Parts) || Parts->Num() != 3) return false;
        USceneComponent* Key = MakeComponent<USceneComponent>(Owner, Root, State, Pose);
        Key->RegisterComponent();
        State.KeyPresentation = Key;
        for (const TSharedPtr<FJsonValue>& Value : *Parts)
        {
            const FObject Part = Value->AsObject();
            const FString Kit = Text(Part, TEXT("kit"));
            UStaticMeshComponent* Mesh = MountMesh(Owner, *Key, State, KitMesh(Data, Kit), ReadPartPose(Part));
            if (!Mesh) return false;
            if (bDeskFob && Kit == TEXT("Kit_Key_Zone_Nickel")) FrontRoomsDeskFob::DressKey(*Mesh, true);
            if (!bDeskFob && Kit == TEXT("Kit_Key_RoundBow")) FrontRoomsDeskFob::DressKey(*Mesh, false);
            if (bDeskFob && Kit == TEXT("Kit_KeyTag_Long_White")) FrontRoomsDeskFob::DressTag(*Mesh);
        }
        const FVector Center = Vector(Data.Art, TEXT("doorKeyBoundsCenter"));
        const FVector Size = Vector(Data.Art, TEXT("doorKeyBoundsSize")) + FVector(.02);
        // The original look+use trigger pads posed bounds by 2 cm, with a 0.16 x 0.12 x 0.08 m minimum.
        const FVector MinSize(.16, .12, .08);
        State.KeyTarget = Box(Owner, *Key, State, LocalPose(Center, 0.0), ToCentimeters(Size.ComponentMax(MinSize)), true);
        return State.KeyTarget.IsValid();
    }
}

FString FFrontRoomsStationEnvironmentData::DefaultPath()
{
    return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontRooms/RuntimeData/station-art.json"));
}

FString FFrontRoomsStationEnvironmentData::FirstRoomPath()
{
    return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontRooms/RuntimeData/first-room-art.json"));
}

FString FFrontRoomsStationEnvironmentData::LowerPath()
{
    return FPaths::Combine(FPaths::ProjectContentDir(), TEXT("FrontRooms/RuntimeData/lower-station-art.json"));
}

bool FFrontRoomsStationEnvironmentData::Load(const FString& Path, FFrontRoomsStationEnvironmentData& Data, FString& Error,
    bool bLowerFloor)
{
    FFrontRoomsStationEnvironmentData Loaded;
    if (!FFrontRoomsModuleCatalog::Load(Path, Loaded.Catalog, Error)) return false;

    FString TextValue;
    FObject Document;
    if (!FFileHelper::LoadFileToString(TextValue, *Path) ||
        !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(TextValue), Document) || !Document)
    {
        Error = FString::Printf(TEXT("Cannot read station art in %s"), *Path);
        return false;
    }
    Loaded.Art = Child(Document, TEXT("stationArt"));
    Loaded.Template = Child(Document, TEXT("template"));
    const TArray<TSharedPtr<FJsonValue>>* Kits = nullptr;
    if (!Loaded.Art || !Document->TryGetArrayField(TEXT("propKits"), Kits) ||
        (bLowerFloor ? (Loaded.Catalog.Modules.size() > 2 ||
            !Loaded.Art->TryGetBoolField(TEXT("floorBands"), Loaded.bFloorBands) ||
            !Loaded.Art->TryGetBoolField(TEXT("floorBandStation"), Loaded.bFloorBandStation)) :
            (!Loaded.Template || Loaded.Catalog.Modules.size() != 1 ||
            !Loaded.Art->TryGetBoolField(TEXT("receptionDoors"), Loaded.bReceptionDoors) ||
            !Loaded.Art->TryGetBoolField(TEXT("receptionReadGate"), Loaded.bReceptionReadGate))))
    {
        Error = FString::Printf(TEXT("Station template, art or reception flags are missing in %s"), *Path);
        return false;
    }
    if (bLowerFloor) Loaded.FloorBandStrength = static_cast<uint8>(FMath::Clamp(Number(Loaded.Art, TEXT("floorBandStrength")), 0.0, 3.0));
    Loaded.ReceptionReadMode = static_cast<int32>(Number(Loaded.Art, TEXT("receptionReadMode")));
    Loaded.ReceptionReadRepeat = static_cast<int32>(Number(Loaded.Art, TEXT("receptionReadRepeat")));
    for (const TSharedPtr<FJsonValue>& Value : *Kits)
    {
        const FObject Record = Value->AsObject();
        const FString Kit = Text(Record, TEXT("kit"));
        if (!Kit.IsEmpty()) Loaded.KitRecords.Add(Kit, Record);
    }
    Data = MoveTemp(Loaded);
    return true;
}

bool BuildFrontRoomsStationEnvironment(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data,
    FIntPoint StationSouthWestCell, FFrontRoomsStationEnvironment& State, bool bStartWithLiner, TOptional<FIntPoint> GlassCell,
    bool bOneDoor, bool bDeskTerminal)
{
    DestroyFrontRoomsStationEnvironment(Owner, State);
    if (!Data.Art || !Data.Template || Data.Catalog.Modules.size() != 1) return false;

    const auto& Module = Data.Catalog.Modules.front();
    const FVector SW(StationSouthWestCell.X * MapConstants::CellSizeMeters, 0.0, StationSouthWestCell.Y * MapConstants::CellSizeMeters);

    // The riser is the authored north-east station chase, separate from the streamed shell.
    const double Width = Number(Data.Art, TEXT("riserWidth"));
    const double Depth = Number(Data.Art, TEXT("riserDepth"));
    const double Ceiling = Number(Data.Art, TEXT("ceiling"));
    const double Height = Ceiling + .5 * Number(Data.Art, TEXT("ceilingSlab"));
    const FVector Center = SW + FVector(Module.width * MapConstants::CellSizeMeters - Width * .5, Height * .5,
        Module.depth * MapConstants::CellSizeMeters - Depth * .5);
    const auto LoadStationSurface = [&Data](const TCHAR* ArtField) -> UMaterialInterface*
    {
        const FString Surface = Text(Data.Art, ArtField);
        if (Surface.IsEmpty()) return nullptr;
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), *Surface, *Surface);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn));
    };
    UMaterialInterface* StationWall = nullptr;
    FTransform Riser = LocalPose(Center, 0.0);
    Riser.SetScale3D(ToAxes(FVector(Width, Height, Depth))); // Unreal's engine cube is 100 cm.
    if (UStaticMeshComponent* Mesh = MountMesh(Owner, Root, State,
        LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube")), Riser, true))
    {
        StationWall = LoadStationSurface(TEXT("wallSurface"));
        if (StationWall) Mesh->SetMaterial(0, StationWall);
    }
    else
    {
        return false;
    }

    constexpr float Tile = MapConstants::CellSizeMeters;
    const float West = static_cast<float>(StationSouthWestCell.X) * Tile;
    const float East = static_cast<float>(StationSouthWestCell.X + Module.width) * Tile;
    const float South = static_cast<float>(StationSouthWestCell.Y) * Tile;
    const float North = static_cast<float>(StationSouthWestCell.Y + Module.depth) * Tile;
    const float E1Axis = (static_cast<float>(StationSouthWestCell.X) + static_cast<float>(Number(Data.Template, TEXT("entrance"))) + .5f) * Tile;
    const float E2Axis = (static_cast<float>(StationSouthWestCell.Y) + static_cast<float>(Number(Data.Template, TEXT("e2Row"))) + .5f) * Tile;
    const float SouthDoorHalf = .5f * static_cast<float>(Number(Data.Art, TEXT("streamDoorWidth")));
    const float E1Half = Data.bReceptionDoors ? .5f : .5f * static_cast<float>(Number(Data.Template, TEXT("e1Width")));
    const float E2Half = Data.bReceptionDoors ? .5f : .5f * static_cast<float>(Number(Data.Template, TEXT("e2Width")));
    const float WallHalf = static_cast<float>(Number(Data.Art, TEXT("wallHalf")));
    frontrooms::station_room_trim::Room Trim{
        West, East, South, North, East - static_cast<float>(Width), North - static_cast<float>(Depth),
        E1Axis - SouthDoorHalf, E1Axis + SouthDoorHalf,
        E1Axis - E1Half, E1Axis + E1Half, E2Axis - E2Half, E2Axis + E2Half, WallHalf, Data.bReceptionDoors
    };
    Trim.oneDoor = bOneDoor;
    if (GlassCell)
        Trim.glass = frontrooms::station_room_trim::Glass{
            GlassCell->X == StationSouthWestCell.X ? West + WallHalf : East - WallHalf, (static_cast<float>(GlassCell->Y) + .5f) * Tile};
    const FrontRoomsStationRoomTrim::FLiner Liner{
        static_cast<float>(Ceiling),
        static_cast<float>(Number(Data.Art, TEXT("facadeFace"))),
        static_cast<float>(Number(Data.Art, TEXT("linerProud")))
    };
    FrontRoomsStationRoomTrim::FEntranceArt EntranceArt;
    if (bStartWithLiner)
    {
        EntranceArt.Dimensions = {
            E1Axis, SouthDoorHalf * 2.f,
            static_cast<float>(Number(Data.Art, TEXT("streamHeaderBottom"))),
            static_cast<float>(Number(Data.Art, TEXT("entranceLeafWidth"))),
            static_cast<float>(Number(Data.Art, TEXT("entranceLeafHeight"))),
            static_cast<float>(Number(Data.Art, TEXT("entranceLeafDepth"))),
            static_cast<float>(Number(Data.Art, TEXT("trimFace"))),
            static_cast<float>(Number(Data.Art, TEXT("trimProud")))
        };
        EntranceArt.Leaf = LoadStationSurface(TEXT("entranceLeafSurface"));
        EntranceArt.Trim = LoadStationSurface(TEXT("entranceTrimSurface"));
    }
    State.RoomTrim.Mount(Owner, Root, Trim, Liner, StationWall, EntranceArt, bStartWithLiner, State.Components);

    if (Data.bReceptionDoors)
    {
        // Original RG7 trim uses just the door casing and its overhead band.
        constexpr double BandWidth = 0.30;
        constexpr double BandDepth = 0.06;
        constexpr double CeilingGap = 0.001;
        constexpr double Cell = MapConstants::CellSizeMeters;
        const double Y = Number(Data.Art, TEXT("ceiling")) - (BandDepth + CeilingGap) * 0.5;
        UStaticMesh* Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
        UMaterialInterface* Finish = LoadObject<UMaterialInterface>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Materials/M_Station_CeilingBand.M_Station_CeilingBand"), nullptr, LOAD_NoWarn);
        const auto AddBand = [&](FVector At, FVector Size)
        {
            FTransform Pose = LocalPose(SW + At, 0.0);
            Pose.SetScale3D(ToAxes(Size));
            if (UStaticMeshComponent* Mesh = MountMesh(Owner, Root, State, Cube, Pose))
                if (Finish) Mesh->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(Finish));
        };
        AddBand(FVector((Number(Data.Template, TEXT("entrance")) + 0.5) * Cell, Y, Module.depth * Cell),
            FVector(Cell, BandDepth - CeilingGap, BandWidth));
        if (!bOneDoor) AddBand(FVector(0.0, Y, (Number(Data.Template, TEXT("e2Row")) + 0.5) * Cell),
            FVector(BandWidth, BandDepth - CeilingGap, Cell));
    }

    BuildProps(Owner, Root, Data, SW, Module, State);
    if (const ModuleMarker* Key = Marker(Data, ModuleMarkerKind::KeySpot))
        State.FloorKeyPose = LocalPose(SW + FVector(Key->x, Key->y, Key->z), Key->yaw) * Root.GetComponentTransform();

    const FTransform ReceptionKeyPose = LocalPose(SW + Vector(Data.Art, TEXT("doorKeyPosition")), Number(Data.Art, TEXT("doorKeyYaw")));
    if (!BuildPlacard(Owner, Root, Data, SW, State) ||
        (Data.bReceptionDoors && !(bDeskTerminal ? BuildDesk(Owner, Root, Data, SW, State) :
            BuildStationKey(Owner, Root, Data, ReceptionKeyPose, State, false))))
    {
        DestroyFrontRoomsStationEnvironment(Owner, State);
        return false;
    }
    return true;
}

bool BuildFrontRoomsLowerStationEnvironment(AActor& Owner, USceneComponent& Root, const FFrontRoomsStationEnvironmentData& Data,
    const frontrooms::migration::FloorStationPlan& Plan, FFrontRoomsStationEnvironment& State)
{
    DestroyFrontRoomsStationEnvironment(Owner, State);
    const auto& Station = Plan.layout.station;
    const auto Key = std::find_if(Plan.module.markers.begin(), Plan.module.markers.end(),
        [](const ModuleMarker& Marker) { return Marker.kind == ModuleMarkerKind::KeySpot; });
    if (!Data.Art || Key == Plan.module.markers.end()) return false;
    constexpr double Tile = MapConstants::CellSizeMeters;
    const FVector SW(Station.x * Tile, 0.0, Station.y * Tile);
    BuildProps(Owner, Root, Data, SW, Plan.module, State, &Plan);
    const FTransform Pose = LocalPose(SW + FVector(Key->x, Key->y, Key->z), Key->yaw);
    State.FloorKeyPose = Pose * Root.GetComponentTransform();
    if (BuildStationKey(Owner, Root, Data, Pose, State, true)) return true;
    DestroyFrontRoomsStationEnvironment(Owner, State);
    return false;
}

void ShiftFrontRoomsStationEnvironment(FFrontRoomsStationEnvironment& State, FVector Shift)
{
    for (FTransform* Pose : {&State.PlacardPose, &State.PlacardAnchor, &State.FloorKeyPose}) Pose->AddToTranslation(Shift);
    if (State.ChargerPresentation.IsValid()) State.ChargerAimPoint += Shift;
    // The television's mask is measured from its lamp's place in the world. Measured from the old one, the set lights nothing.
    if (const auto* Set = State.TelevisionSet.Get())
        for (USceneComponent* Part : Set->GetAttachChildren())
            if (auto* Lamp = Cast<USpotLightComponent>(Part)) FrontRoomsStationTvLightMaterial::Bind(*Lamp);
}

void RefreshFrontRoomsStationPrints(FFrontRoomsStationEnvironment& State)
{
    FrontRoomsStationPaperDateOverlay::RefreshVisibility(State);
    auto& Entrance = State.RoomTrim.GetEntranceDress();
    if (State.KeyPlates.IsEmpty() && State.Annunciators.IsEmpty() && State.WaitingPrints.IsEmpty() &&
        State.PaperPrints.IsEmpty() && !Entrance.IsMounted()) return;
    FString Language = FrontRoomsPhoneText::Language();
    if (State.PrintLanguage == Language) return;

    Entrance.RefreshBusinessHours(Language);
    State.PlacardGlow.ShowLanguage(Language);

    for (const auto& Entry : State.KeyPlates)
        if (auto* Plate = Entry.Get()) FrontRoomsStationKeyPlateArt::Apply(*Plate, Language);
    for (const auto& Entry : State.Annunciators)
        if (auto* Panel = Entry.Get()) FrontRoomsStationAnnunciatorArt::Apply(*Panel, Language);

    for (const auto& Entry : State.WaitingPrints)
        if (auto* Part = Entry.Get()) FrontRoomsWaitingPrintArt::Apply(*Part, Language);

    for (const auto& Entry : State.PaperPrints)
        if (auto* Paper = Entry.Get()) FrontRoomsStationPaperArt::Apply(*Paper, Language);

    State.PrintLanguage = MoveTemp(Language);
}

void DestroyFrontRoomsStationEnvironment(AActor& Owner, FFrontRoomsStationEnvironment& State)
{
    if (auto* Tv = State.Television.Get())
    {
        Tv->Shutdown();
        Owner.RemoveInstanceComponent(Tv);
        Tv->DestroyComponent();
    }
    for (int32 Index = State.Components.Num() - 1; Index >= 0; --Index)
    {
        if (USceneComponent* Component = State.Components[Index].Get())
        {
            Owner.RemoveInstanceComponent(Component);
            Component->DestroyComponent();
        }
    }
    State = {};
}
