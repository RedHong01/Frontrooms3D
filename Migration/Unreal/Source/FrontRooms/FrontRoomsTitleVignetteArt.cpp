#include "FrontRoomsTitleVignetteArt.h"
#include "FrontRoomsPropForms.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStationAnnunciatorArt.h"
#include "FrontRoomsStationKeyPlateArt.h"
#include "FrontRoomsStationPaperArt.h"
#include "FrontRoomsWaitingPrintArt.h"
#include "FrontRoomsAlarmZoneCardArt.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTitleLightMaterial.h"
#include "FrontRoomsTitleSquareLamps.h"

#include "Components/BoxComponent.h"
#include "Components/CapsuleComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SphereComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/Material.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "Serialization/JsonSerializer.h"

namespace FrontRoomsTitleVignetteArt
{
    namespace
    {
        using FObject = TSharedPtr<FJsonObject>;
        using FValues = TArray<TSharedPtr<FJsonValue>>;
        using frontrooms::migration::TitleFamily;
        static constexpr float CmPerMetre = 100.f;

        FObject Child(const FObject& Object, const TCHAR* Key)
        {
            const FObject* Out = nullptr;
            return Object && Object->TryGetObjectField(Key, Out) ? *Out : FObject();
        }

        const FValues& List(const FObject& Object, const TCHAR* Key)
        {
            static const FValues Empty;
            const FValues* Out = nullptr;
            return Object && Object->TryGetArrayField(Key, Out) ? *Out : Empty;
        }

        FString Text(const FObject& Object, const TCHAR* Key)
        {
            FString Out;
            if (Object) Object->TryGetStringField(Key, Out);
            return Out;
        }

        float Number(const FObject& Object, const TCHAR* Key, float Default = 0.f)
        {
            double Out;
            return Object && Object->TryGetNumberField(Key, Out) ? static_cast<float>(Out) : Default;
        }

        bool Flag(const FObject& Object, const TCHAR* Key, bool Default = false)
        {
            bool Out;
            return Object && Object->TryGetBoolField(Key, Out) ? Out : Default;
        }

        int32 Index(const FObject& Object, const TCHAR* Key)
        {
            return static_cast<int32>(Number(Object, Key, -1.f));
        }

        FVector Axes(const FObject& Vector, float Default = 0.f)
        {
            return FVector(Number(Vector, TEXT("z"), Default), Number(Vector, TEXT("x"), Default), Number(Vector, TEXT("y"), Default));
        }

        FLinearColor Color(const FObject& Object, const TCHAR* Key)
        {
            const auto Value = Child(Object, Key);
            return FLinearColor(Number(Value, TEXT("r"), 1.f), Number(Value, TEXT("g"), 1.f), Number(Value, TEXT("b"), 1.f),
                Number(Value, TEXT("a"), 1.f));
        }

        FTransform Pose(const FObject& Node)
        {
            const auto Rotation = Child(Node, TEXT("rotation"));
            const FVector Imaginary = Axes(Rotation);
            const FQuat Orientation(Imaginary.X, Imaginary.Y, Imaginary.Z, Number(Rotation, TEXT("w"), 1.f));
            return FTransform(Orientation.GetNormalized(), CmPerMetre * Axes(Child(Node, TEXT("position"))),
                Axes(Child(Node, TEXT("scale")), 1.f));
        }

        template<class T>
        T* AddPart(AActor& Owner, USceneComponent& Parent, FInstance& Instance)
        {
            auto* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Part->SetupAttachment(&Parent);
            Part->SetMobility(EComponentMobility::Movable);
            Instance.Parts.Add(Part);
            return Part;
        }

        template<class T>
        T* Package(const TArray<FString>& Paths, int32 Id)
        {
            return Paths.IsValidIndex(Id) && !Paths[Id].IsEmpty() ? LoadObject<T>(nullptr, *Paths[Id], nullptr, LOAD_NoWarn) : nullptr;
        }

        bool AddCollider(AActor& Owner, USceneComponent& Node, FInstance& Art,
            const FObject& Source, const TArray<FString>& Meshes)
        {
            if (!Flag(Source, TEXT("enabled"))) return true;
            const FString Type = Text(Source, TEXT("type"));
            UPrimitiveComponent* Part = nullptr;
            const float Radius = Number(Source, TEXT("radius")) * CmPerMetre;
            if (Type == TEXT("box"))
            {
                auto* Box = AddPart<UBoxComponent>(Owner, Node, Art);
                Box->InitBoxExtent(Axes(Child(Source, TEXT("size"))) * (CmPerMetre * .5f));
                Part = Box;
            }
            else if (Type == TEXT("mesh"))
            {
                auto* Mesh = Package<UStaticMesh>(Meshes, Index(Source, TEXT("mesh")));
                if (!Mesh) return false;
                auto* Collision = AddPart<UStaticMeshComponent>(Owner, Node, Art);
                Collision->SetStaticMesh(Mesh);
                Collision->SetVisibility(false);
                Collision->SetHiddenInGame(true);
                Collision->SetCastShadow(false);
                Part = Collision;
            }
            else if (Type == TEXT("capsule"))
            {
                auto* Capsule = AddPart<UCapsuleComponent>(Owner, Node, Art);
                Capsule->InitCapsuleSize(Radius, FMath::Max(Radius, Number(Source, TEXT("height")) * (CmPerMetre * .5f)));
                const int32 Axis = Index(Source, TEXT("axis"));
                Capsule->SetRelativeRotation(FQuat::FindBetweenNormals(FVector::UpVector,
                    Axis == 0 ? FVector::RightVector : Axis == 2 ? FVector::ForwardVector : FVector::UpVector));
                Part = Capsule;
            }
            else if (Type == TEXT("sphere"))
            {
                auto* Sphere = AddPart<USphereComponent>(Owner, Node, Art);
                Sphere->InitSphereRadius(Radius);
                Part = Sphere;
            }
            if (!Part) return false;
            const bool bTrigger = Flag(Source, TEXT("trigger"));
            Part->SetRelativeLocation(CmPerMetre * Axes(Child(Source, TEXT("center"))));
            Part->SetCollisionProfileName(bTrigger ? FName(TEXT("OverlapAll")) : UCollisionProfile::BlockAll_ProfileName);
            Part->SetGenerateOverlapEvents(bTrigger);
            Part->SetCanEverAffectNavigation(false);
            Part->RegisterComponent();
            return true;
        }

        ULocalLightComponent* AddLight(AActor& Owner, USceneComponent& Node, FInstance& Art,
            const FObject& Source, UMaterialInterface* LightFunction)
        {
            const FString Type = Text(Source, TEXT("type"));
            ULocalLightComponent* Light = nullptr;
            if (Type == TEXT("Spot"))
            {
                auto* Spot = AddPart<USpotLightComponent>(Owner, Node, Art);
                Spot->SetOuterConeAngle(Number(Source, TEXT("spotAngle")) * .5f);
                Spot->SetInnerConeAngle(Number(Source, TEXT("innerSpotAngle")) * .5f);
                Light = Spot;
            }
            else if (Type == TEXT("Point"))
            {
                Light = AddPart<UPointLightComponent>(Owner, Node, Art);
            }
            if (!Light) return nullptr;
            Light->SetAttenuationRadius(Number(Source, TEXT("range")) * CmPerMetre);
            Light->SetIntensityUnits(ELightUnits::Candelas);
            // The title manifest stores Unity's sRGB Light.color values.
            Light->SetLightColor(Color(Source, TEXT("color")), false);
            Light->SetCastShadows(Text(Source, TEXT("shadows")) != TEXT("None"));
            Light->SetIndirectLightingIntensity(0.f);
            Light->SetIntensity(0.f);
            FrontRoomsTitleLightMaterial::Bind(*Light, LightFunction);
            if (auto* Spot = Cast<USpotLightComponent>(Light); Spot && Flag(Source, FrontRoomsTitleSquareLamps::PairField))
                FrontRoomsSquareLamps::BindPair(*Spot);
            Light->RegisterComponent();
            Art.Lights.Add(Light);
            return Light;
        }

        bool ReadPackageList(const FObject& Data, const TCHAR* Field, TArray<FString>& Packages, bool bRequirePaths)
        {
            const auto& Rows = List(Data, Field);
            Packages.SetNum(Rows.Num());
            for (int32 At = 0; At < Rows.Num(); ++At)
            {
                const auto Row = Rows[At]->AsObject();
                if (Index(Row, TEXT("id")) != At) return false;
                Packages[At] = Text(Row, TEXT("package"));
                if (bRequirePaths && Packages[At].IsEmpty()) return false;
            }
            return !Packages.IsEmpty();
        }

        /**
         * The slots that a room's finishes belong in. A room counts them in the order of the source's own import, and the farther levels
         * of our models can have theirs in another one. Where the room names nothing but finishes of the model, the model knows where
         * they go. A model that it dresses in something else gets them by number.
         */
        TArray<int32> SlotsOf(const UStaticMesh& Mesh, TConstArrayView<UMaterialInterface*> Finishes)
        {
            TArray<int32> Own, ByNumber;
            for (int32 Index = 0; Index < Finishes.Num(); ++Index)
            {
                ByNumber.Add(Index);
                for (int32 Slot = 0; Slot < Mesh.GetStaticMaterials().Num() && Own.Num() == Index; ++Slot)
                    if (Finishes[Index] && Mesh.GetMaterial(Slot) == Finishes[Index] && !Own.Contains(Slot)) Own.Add(Slot);
            }
            return Own.Num() == Finishes.Num() ? Own : ByNumber;
        }
    }

    TSharedPtr<FCatalog> FCatalog::Load(FString& Error)
    {
        const FString Path = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/title-vignettes.json");
        FString Json;
        FObject Data;
        if (!FFileHelper::LoadFileToString(Json, *Path) ||
            !FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Json), Data) ||
            Text(Data, TEXT("schema")) != TEXT("frontrooms.unreal.title-vignettes") ||
            Number(Data, TEXT("version")) != 1.f)
        {
            Error = FString::Printf(TEXT("No baked title vignette catalog at %s."), *Path);
            return nullptr;
        }

        auto Catalog = MakeShared<FCatalog>();
        if (!ReadPackageList(Data, TEXT("meshes"), Catalog->Meshes, true) ||
            !ReadPackageList(Data, TEXT("materials"), Catalog->Materials, false))
        {
            Error = TEXT("Title vignette asset packages are incomplete.");
            return nullptr;
        }
        for (const auto& Entry : List(Data, TEXT("families")))
        {
            const auto Family = Entry->AsObject();
            const int32 Kind = Index(Family, TEXT("family"));
            if (Kind <= 0 || Kind > static_cast<int32>(TitleFamily::Dock) || List(Family, TEXT("nodes")).IsEmpty() ||
                Catalog->Families.Contains(Kind))
            {
                Error = TEXT("Title vignette catalog has an invalid or repeated family.");
                return nullptr;
            }
            if (FrontRoomsSquareLamps::Enabled()) FrontRoomsTitleSquareLamps::Rehang(*Family, Catalog->Meshes, Catalog->Materials);
            Catalog->Families.Add(Kind, Family);
            Catalog->Available |= frontrooms::migration::TitleBit(static_cast<TitleFamily>(Kind));
        }
        if (Catalog->Families.IsEmpty())
        {
            Error = TEXT("Title vignette catalog has no families.");
            return nullptr;
        }
        return Catalog;
    }

    bool FCatalog::VerifyDesktopTour(FString& Error) const
    {
        using namespace frontrooms::migration;
        const TitleProgrammeOptions Desktop;
        constexpr TitleFamilyMask Authored = TitleBit(TitleFamily::Office) | TitleBit(TitleFamily::Run) |
            TitleBit(TitleFamily::RunTail) | TitleBit(TitleFamily::Waiting) | TitleBit(TitleFamily::Pool) |
            TitleBit(TitleFamily::Computer) | TitleBit(TitleFamily::Files) | TitleBit(TitleFamily::Dock) |
            TitleBit(TitleFamily::Training);
        for (const auto Family : TitleProgrammeSchedule::Wanted(Desktop, Authored))
            if ((Available & TitleBit(Family)) == 0)
            {
                Error = FString::Printf(TEXT("The title cache lacks authored Tour family %d."), static_cast<int32>(Family));
                return false;
            }

        TSet<FString> Resolved;
        for (const auto* Records : {&Meshes, &Materials})
            for (const auto& Asset : *Records)
            {
                if (Resolved.Contains(Asset)) continue;
                const FString Package = FPackageName::ObjectPathToPackageName(Asset);
                if (!FPackageName::IsValidLongPackageName(Package) || !FPackageName::DoesPackageExist(Package))
                {
                    Error = FString::Printf(TEXT("A baked Tour package is unavailable (%s)."),
                        Asset.IsEmpty() ? TEXT("missing material binding") : *Asset);
                    return false;
                }
                Resolved.Add(Asset);
            }
        return true;
    }

    void FLamp::UpdateVisuals(float Level, bool bPortalSeen) const
    {
        LensDrive.Set(LensColor, Level, Peak);
        if (bRedTube) SecondLensDrive.Set(RedTubeColor, Level, 1.f, false, 0.f);
        else SecondLensDrive.Set(LensColor, Level, Peak);
        for (auto* Effect : {Second.Get(), Halo.Get()})
            if (Effect)
                if (auto* Drive = Cast<UMaterialInstanceDynamic>(Effect->GetMaterial(0)))
                    Drive->SetScalarParameterValue(TEXT("TitleLampLevel"), Level);
        if (auto* Effect = Halo.Get()) Effect->SetVisibility(bPortalSeen && Level > .0005f);
    }

    void FInstance::Destroy()
    {
        for (int32 At = Parts.Num() - 1; At >= 0; --At)
            if (auto* Part = Parts[At].Get())
            {
                if (auto* Owner = Part->GetOwner()) Owner->RemoveInstanceComponent(Part);
                Part->DestroyComponent();
            }
        *this = {};
    }

    void FInstance::RefreshPrintLanguage()
    {
        if (KeyPlates.IsEmpty() && Annunciators.IsEmpty() && WaitingPrints.IsEmpty() &&
            AlarmCards.IsEmpty() && PaperPrints.IsEmpty()) return;
        FString Language = FrontRoomsPhoneText::Language();
        if (PrintLanguage == Language) return;
        for (const auto& Entry : KeyPlates)
            if (auto* Plate = Entry.Get()) FrontRoomsStationKeyPlateArt::Apply(*Plate, Language);
        for (const auto& Entry : Annunciators)
            if (auto* Panel = Entry.Get()) FrontRoomsStationAnnunciatorArt::Apply(*Panel, Language);
        for (const auto& Entry : WaitingPrints)
            if (auto* Part = Entry.Get()) FrontRoomsWaitingPrintArt::Apply(*Part, Language);
        for (const auto& Entry : AlarmCards)
            if (auto* Card = Entry.Get()) FrontRoomsAlarmZoneCardArt::Apply(*Card, Language);
        for (const auto& Entry : PaperPrints)
            if (auto* Paper = Entry.Get()) FrontRoomsStationPaperArt::Apply(*Paper, Language);
        PrintLanguage = MoveTemp(Language);
    }

    void FInstance::SelectDetail(const FVector& Eye, float VerticalFovDegrees)
    {
        RefreshPrintLanguage();
        const double Projection = 2.0 * FMath::Tan(FMath::DegreesToRadians(VerticalFovDegrees) * .5);
        for (auto& Group : Lods)
        {
            const auto* Root = Group.Root.Get();
            if (!Root) continue;
            const FVector Position = Root->GetComponentTransform().TransformPosition(Group.Reference);
            const double Scale = Root->GetComponentScale().GetAbsMax();
            const double Distance = FVector::Distance(Eye, Position);
            const double Fraction = Group.Size * Scale / FMath::Max(Projection * Distance, 1.0);
            int32 At = 0;
            while (At < Group.Levels.Num() && Fraction < Group.Levels[At].Fraction) ++At;
            if (At == Group.Selected) continue;
            for (const auto& Level : Group.Levels)
                for (const auto& Entry : Level.Renderers)
                    if (auto* Mesh = Entry.Get()) Mesh->SetVisibility(false);
            if (Group.Levels.IsValidIndex(At))
                for (const auto& Entry : Group.Levels[At].Renderers)
                    if (auto* Mesh = Entry.Get()) Mesh->SetVisibility(true);
            Group.Selected = At;
        }
    }

    void FInstance::SetWaterVisible(bool bVisible)
    {
        if (auto* Mesh = Water.Get()) Mesh->SetVisibility(bVisible);
    }

    bool FInstance::HasVisibleWater() const
    {
        const auto* Mesh = Water.Get();
        return Mesh && Mesh->IsRegistered() && Mesh->IsVisible() && WaterRipple.IsValid();
    }

    void FInstance::SetWaterRippleClock(float Seconds) const
    {
        if (auto* Instance = WaterRipple.Get())
            Instance->SetScalarParameterValue(WaterRippleClockParameter, Seconds);
    }

    bool FCatalog::Attach(AActor& Owner, USceneComponent& Room, TitleFamily Family,
        UMaterialInterface* LightFunction, FInstance& Result) const
    {
        Result.Destroy();
        const auto* Definition = Families.Find(static_cast<int32>(Family));
        if (!Definition) return Family == TitleFamily::Level0;
        const auto& Data = *Definition;
        Result.Wall = Package<UMaterialInterface>(Materials, Index(Data, TEXT("wall")));
        Result.Floor = Package<UMaterialInterface>(Materials, Index(Data, TEXT("floor")));
        Result.Ceiling = Package<UMaterialInterface>(Materials, Index(Data, TEXT("ceiling")));
        Result.bHideFloor = Flag(Data, TEXT("hideShellFloor"));
        Result.bHideBaseboards = Flag(Data, TEXT("hideBaseboards"));
        Result.bOwnLamps = Flag(Data, TEXT("ownLamps"));
        Result.bKeepSlotFixtures = Flag(Data, TEXT("keepSlotFixtures"));
        Result.bHasVignette = true;
        Result.bChase = Flag(Data, TEXT("chase"));
        Result.SecondDrive = static_cast<int32>(Number(Data, TEXT("secondDrive")));
        Result.DeadChance = Number(Data, TEXT("deadChance"), .02f);
        Result.UnstableChance = Number(Data, TEXT("unstableChance"), .10f);
        Result.SlotIntensity = Number(Data, TEXT("slotIntensity"));
        Result.SlotRange = Number(Data, TEXT("slotRange"));
        Result.LampColor = Color(Data, TEXT("lampColor"));

        const auto& SourceNodes = List(Data, TEXT("nodes"));
        TArray<USceneComponent*> Nodes;
        TArray<UPrimitiveComponent*> Draws;
        TArray<ULocalLightComponent*> Lights;
        TSet<int32> DrivenLightNodes;
        for (const auto& Entry : List(Data, TEXT("lamps")))
        {
            const auto Row = Entry->AsObject();
            DrivenLightNodes.Add(Index(Row, TEXT("light")));
            DrivenLightNodes.Add(Index(Row, TEXT("follower")));
        }
        Nodes.SetNumZeroed(SourceNodes.Num());
        Draws.SetNumZeroed(SourceNodes.Num());
        Lights.SetNumZeroed(SourceNodes.Num());
        for (int32 At = 0; At < SourceNodes.Num(); ++At)
        {
            const auto Source = SourceNodes[At]->AsObject();
            const int32 Parent = Index(Source, TEXT("parent"));
            if (!Source || Parent >= At || (At > 0 && Parent < 0))
            {
                Result.Destroy();
                return false;
            }
            USceneComponent* AttachTo = Parent >= 0 ? Nodes[Parent] : &Room;
            if (!AttachTo || !Flag(Source, TEXT("active"))) continue;
            auto* Node = AddPart<USceneComponent>(Owner, *AttachTo, Result);
            Node->SetRelativeTransform(Pose(Source));
            Node->RegisterComponent();
            Nodes[At] = Node;
            const int32 MeshId = Index(Source, TEXT("mesh"));
            if (MeshId >= 0 && Flag(Source, TEXT("render")))
            {
                auto* Mesh = Package<UStaticMesh>(Meshes, MeshId);
                if (!Mesh)
                {
                    Result.Destroy();
                    return false;
                }
                Mesh = FrontRoomsPropForms::At(Mesh, Node->GetComponentLocation());
                auto* Render = AddPart<UStaticMeshComponent>(Owner, *Node, Result);
                Render->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
                Render->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
                Render->SetCanEverAffectNavigation(false);
                Render->SetCastShadow(Text(Source, TEXT("shadows")) != TEXT("Off"));
                const auto& SourceMaterials = List(Source, TEXT("materials"));
                int32 Unresolved = 0;
                TArray<UMaterialInterface*> Finishes;
                for (const auto& SourceMaterial : SourceMaterials)
                {
                    const int32 MaterialId = static_cast<int32>(SourceMaterial->AsNumber());
                    Finishes.Add(MaterialId < 0 ? nullptr : Package<UMaterialInterface>(Materials, MaterialId));
                    Unresolved += MaterialId >= 0 && !Finishes.Last();
                }
                const TArray<int32> Slots = SlotsOf(*Mesh, Finishes);
                // A model that was built anew knows its finishes: the room's numbers are those of Unity's model. What the title draws in its own way stays.
                const bool bAnew = Mesh->GetStaticMaterials().ContainsByPredicate([](const FStaticMaterial& Slot) { return FrontRoomsPropForms::WearsOwn(Slot.MaterialInterface); });
                for (int32 Index = 0; Index < Finishes.Num(); ++Index)
                {
                    UMaterialInterface* Own = Mesh->GetMaterial(Slots[Index]);
                    if (!Finishes[Index] || FrontRoomsPropForms::WearsOwn(Own)) continue;
                    if (bAnew && Own != Finishes[Index] && !(Own && Finishes[Index]->GetName().StartsWith(TEXT("M_TitleEffect_")))) continue;
                    Render->SetMaterial(Slots[Index], FrontRoomsSurfaceBinding::PrepareForDraw(Finishes[Index]));
                }
                if (Render->GetMaterialIndex(FrontRoomsStationKeyPlateArt::SlotName) != INDEX_NONE)
                    Result.KeyPlates.Add(Render);
                if (Render->GetMaterialIndex(FrontRoomsStationAnnunciatorArt::SlotName) != INDEX_NONE)
                    Result.Annunciators.Add(Render);
                if (FrontRoomsWaitingPrintArt::HasPrintedSlot(*Render)) Result.WaitingPrints.Add(Render);
                if (Render->GetMaterialIndex(FrontRoomsAlarmZoneCardArt::SlotName) != INDEX_NONE)
                    Result.AlarmCards.Add(Render);
                if (Render->GetMaterialIndex(FrontRoomsStationPaperArt::SlotName) != INDEX_NONE)
                    Result.PaperPrints.Add(Render);
                // Special shader families remain deferred until their Unreal materials are baked.
                Result.DeferredMaterials += Unresolved;
                if (Unresolved > 0 && Unresolved == SourceMaterials.Num()) Render->SetVisibility(false);
                Render->RegisterComponent();
                if (Render->IsVisible()) Draws[At] = Render;
                if (Text(Source, TEXT("name")) == TEXT("pool water") && Render->IsVisible())
                {
                    if (auto* WaterMaterial = Render->GetMaterial(0);
                        WaterMaterial && WaterMaterial->GetMaterial() &&
                        WaterMaterial->GetMaterial()->GetFName() == TEXT("M_TitlePoolWater"))
                    {
                        Result.Water = Render;
                        Result.WaterRipple = Render->CreateDynamicMaterialInstance(0);
                        Render->SetVisibility(false);
                    }
                }
            }
            for (const auto& SourceCollider : List(Source, TEXT("colliders")))
                if (!AddCollider(Owner, *Node, Result, SourceCollider->AsObject(), Meshes))
                {
                    Result.Destroy();
                    return false;
                }
            if (Flag(Source, TEXT("hasLight")))
            {
                const auto SourceLight = Child(Source, TEXT("light"));
                if (Flag(SourceLight, TEXT("enabled")) || DrivenLightNodes.Contains(At))
                    Lights[At] = AddLight(Owner, *Node, Result, SourceLight, LightFunction);
            }
        }

        TSet<int32> NicheNodes, LampNodes;
        for (const auto& Niche : List(Data, TEXT("niches"))) NicheNodes.Add(static_cast<int32>(Niche->AsNumber()));
        for (const auto& Entry : List(Data, TEXT("lamps")))
        {
            const auto Row = Entry->AsObject();
            const auto LightAt = [&Lights, &Row](const TCHAR* Key) { const int32 Id = Index(Row, Key); return Lights.IsValidIndex(Id) ? Lights[Id] : nullptr; };
            const auto DrawAt = [&Draws, &Row, &LampNodes](const TCHAR* Key) -> UPrimitiveComponent*
            {
                const int32 Id = Index(Row, Key);
                LampNodes.Add(Id);
                return Draws.IsValidIndex(Id) ? Draws[Id] : nullptr;
            };
            for (auto* Effect : {DrawAt(TEXT("second")), DrawAt(TEXT("halo"))})
                if (Effect)
                    if (auto* Parent = Effect->GetMaterial(0); Parent &&
                        (Parent->GetName().StartsWith(TEXT("M_TitleEffect_")) || Parent->GetName() == TEXT("M_TitleSoffitHalo")))
                        Effect->SetMaterial(0, UMaterialInstanceDynamic::Create(Parent, Effect));
            auto& Lamp = Result.Lamps.AddDefaulted_GetRef();
            Lamp.Direct = LightAt(TEXT("light"));
            Lamp.Follower = LightAt(TEXT("follower"));
            Lamp.Lens = DrawAt(TEXT("lens"));
            Lamp.Second = DrawAt(TEXT("second"));
            Lamp.Halo = DrawAt(TEXT("halo"));
            Lamp.Base = Number(Row, TEXT("baseIntensity"));
            Lamp.FollowBase = Number(Row, TEXT("followerBase"));
            Lamp.Peak = Number(Row, TEXT("peak"), 1.8f);
            Lamp.LensColor = Color(Row, TEXT("color"));
            Lamp.bPoolNiche = NicheNodes.Contains(Index(Row, TEXT("light")));
            Lamp.bSquarePair = Flag(Row, FrontRoomsTitleSquareLamps::PairField);
            Lamp.bRedTube = Result.SecondDrive == 2;
            if (Lamp.bRedTube) Lamp.RedTubeColor = Color(Data, TEXT("secondColor"));
            if (auto* Lens = Lamp.Lens.Get()) Lamp.LensDrive.Bind(*Lens);
            if (Result.SecondDrive != 0)
                if (auto* Second = Lamp.Second.Get()) Lamp.SecondLensDrive.Bind(*Second);
        }
        // A lens of no lamp is switched off. Its own surface would show it lit. The dark pool's boxes are dead, the troffers keep a glimmer.
        // Some housings share their lens's material, and the source leaves those alone.
        for (int32 At = 0; At < Draws.Num(); ++At)
        {
            const auto* Part = LampNodes.Contains(At) ? nullptr : Cast<UStaticMeshComponent>(Draws[At]);
            if (!Part || !Part->GetStaticMesh() || !Part->GetStaticMesh()->GetName().EndsWith(TEXT("_Lens"))) continue;
            FrontRoomsTitleLensDrive::FBinding Off;
            Off.Bind(*Draws[At]);
            Off.Set(Result.LampColor, 0.f, 0.f, false, Family == TitleFamily::DarkPool ? 0.f : .02f);
        }
        for (const auto& Entry : List(Data, TEXT("lods")))
        {
            const auto Row = Entry->AsObject();
            const int32 Id = Index(Row, TEXT("node"));
            if (!Nodes.IsValidIndex(Id) || !Nodes[Id]) continue;
            auto& Group = Result.Lods.AddDefaulted_GetRef();
            Group.Root = Nodes[Id];
            Group.Reference = CmPerMetre * Axes(Child(Row, TEXT("reference")));
            Group.Size = CmPerMetre * Number(Row, TEXT("size"));
            for (const auto& SourceLevel : List(Row, TEXT("levels")))
            {
                const auto Level = SourceLevel->AsObject();
                auto& Target = Group.Levels.AddDefaulted_GetRef();
                Target.Fraction = Number(Level, TEXT("height"));
                for (const auto& Renderer : List(Level, TEXT("renderers")))
                {
                    const int32 Mesh = static_cast<int32>(Renderer->AsNumber());
                    if (Draws.IsValidIndex(Mesh) && Draws[Mesh]) Target.Renderers.Add(Draws[Mesh]);
                }
            }
        }
        Result.RefreshPrintLanguage();
        return true;
    }
}
