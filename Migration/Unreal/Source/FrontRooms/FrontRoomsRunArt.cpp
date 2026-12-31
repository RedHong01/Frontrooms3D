#include "FrontRoomsRunArt.h"
#include "FrontRoomsAlarmZoneCardArt.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsPanelLight.h"
#include "FrontRoomsPhotometry.h"

#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsRunDressing.h"
#include "FrontRoomsRunOverhead.h"
#include "FrontRoomsRunD9.h"
#include "FrontRoomsRunSideLite.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsTracedLight.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"

namespace FrontRoomsRunArt
{
    namespace Run = frontrooms::migration::run_rooms;

    namespace
    {
        constexpr float Centimetres = 100.f;

        FVector CentimetresOf(Run::AlarmPoint P) { return FVector(P.z, P.x, P.y) * Centimetres; }

        FLinearColor SideLiteAmbient(const Run::PlainAlarmLayout& Layout, const Run::PlainAlarmRig& Alarm)
        {
            constexpr FLinearColor ArmedSide(.25f*.93f,.25f*.97f,.25f);
            constexpr FLinearColor TrippedSide(.06f,.06f*.30f,.06f*.24f);
            if (Alarm.State() == Run::AlarmRigState::Armed) return ArmedSide;

            const float Clock = Alarm.DisplayTime(Layout);
            if (Alarm.State() == Run::AlarmRigState::Resetting)
            {
                const int32 MiddleCell = FMath::FloorToInt(Layout.Length() / 6.f);
                const float Emergency = Alarm.Reduced() ? Run::ClampUnit(1.f-Clock/.5f) : 0.f;
                return ArmedSide * Run::RestrikeAt(MiddleCell,Clock,Alarm.Reduced()) + TrippedSide * Emergency;
            }

            float WhiteTotal = 0.f;
            for (int32 I = 0; I < Layout.cells; ++I)
            {
                const float Elapsed = Alarm.Reduced() ? Clock : Clock-Layout.FrontAt(Layout.StripZ(I));
                WhiteTotal += Run::ClampUnit(1.f-Elapsed/(Alarm.Reduced() ? .5f : .06f));
            }

            float HeadTotal = 0.f;
            const int32 HeadCount = Layout.HeadCount();
            for (int32 I = 0; I < HeadCount; ++I)
            {
                const float Elapsed = Clock-Layout.HeadStart(I,Alarm.Reduced());
                HeadTotal += Alarm.Reduced() ? frontrooms::migration::run_study::Smooth(Elapsed/.5f)
                    : FMath::Square(Run::ClampUnit(Elapsed/.18f));
            }

            // Unity's low-band BounceSH evaluated on a vertical side wall, in its 1/32 trip steps.
            const float White = FMath::RoundHalfToEven(32.f * WhiteTotal / Layout.cells) / 32.f;
            const float Emergency = HeadCount ? FMath::RoundHalfToEven(32.f * HeadTotal / HeadCount) / 32.f : 1.f;
            return ArmedSide * White + TrippedSide * Emergency;
        }

        UStaticMesh* Mesh(const FString& Folder, const FString& Name)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), *Folder, *Name, *Name);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path));
        }

        UMaterialInterface* Material(const TCHAR* Name)
        {
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
            return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path));
        }

        template<class T>
        T* Part(AActor& Owner, USceneComponent& Parent, const FVector& At, const FRotator& Rotation,
            TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            auto* Component = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Component);
            Component->SetupAttachment(&Parent);
            Component->SetMobility(EComponentMobility::Movable);
            Component->SetRelativeLocationAndRotation(At, Rotation);
            Parts.Add(Component);
            return Component;
        }

        UStaticMeshComponent* Visual(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh, FVector At,
            FRotator Rotation, TArray<TWeakObjectPtr<USceneComponent>>& Parts)
        {
            auto* Component = Part<UStaticMeshComponent>(Owner, Parent, At, Rotation, Parts);
            Component->SetStaticMesh(&Mesh);
            Component->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
            Component->SetCanEverAffectNavigation(false);
            Component->SetCastShadow(false);
            const auto Bounds = Mesh.GetBounds();
            const float Bottom = float(At.Z + Bounds.Origin.Z - Bounds.BoxExtent.Z)*.01f;
            FrontRoomsRunD9::Mark(*Component,frontrooms::migration::run_d9::Classify(Bottom));
            Component->RegisterComponent();
            return Component;
        }

        int32 TellSlot(const UStaticMesh& Model, const TCHAR* Name)
        {
            const auto& Slots = Model.GetStaticMaterials();
            const FString AssetName = FString(TEXT("M_")) + Name;
            for (int32 Index = 0; Index < Slots.Num(); ++Index)
            {
                const auto& Slot = Slots[Index];
                if (Slot.MaterialSlotName.ToString().Contains(Name) ||
                    Slot.ImportedMaterialSlotName.ToString().Contains(Name) ||
                    (Slot.MaterialInterface && Slot.MaterialInterface->GetName() == AssetName))
                    return Index;
            }
            return INDEX_NONE;
        }
    }

    bool FRoom::Build(AActor& Owner, USceneComponent& Parent, const Run::PlainRoomFrame& Frame, int32 GoalLatchSide)
    {
        if (IsBuilt()) return true;
        const auto Mount = [&](Run::AlarmPoint Point) { return CentimetresOf(Frame.ToMap(Point)); };
        const FRotator Facing = FVector(Frame.axis.y, Frame.axis.x, 0.).Rotation();
        const FRotator Outward(0., Facing.Yaw + 180., 0.);
        const Run::PlainAlarmLayout Layout{Frame.cells};

        const FString StripFolder(TEXT("Lamps/Strip/Models/ZL_STRIP"));
        auto* Housing = Mesh(StripFolder, TEXT("ZL_STRIP_Housing_L0"));
        auto* White = Mesh(StripFolder, TEXT("ZL_STRIP_Lens"));
        auto* Red = Mesh(StripFolder, TEXT("ZL_STRIP_LensRed"));
        auto* WhiteMaterial = Material(TEXT("ZL_STRIP_Lens"));
        auto* RedMaterial = Material(TEXT("ZL_STRIP_Red"));
        auto* Led = Material(TEXT("Alarm_LED"));
        auto* Card = Material(TEXT("Alarm_CardFace"));
        if (!Housing || !White || !Red || !WhiteMaterial || !RedMaterial || !Led || !Card) return false;
        if (!FrontRoomsRunDressing::Mount(Owner, Parent, Frame, Parts, SideLocks)) return false;

        CardPrintLanguage = FrontRoomsPhoneText::Language();
        for (const bool bDetector : {false, true})
        for (const bool bGoal : {false, true})
        {
            FTell& Tell = Tells.AddDefaulted_GetRef();
            Tell.bDetector = bDetector;
            const FString Kit(bDetector ? TEXT("Kit_AlarmDetector") : TEXT("Kit_AlarmZoneCard"));
            for (int32 Index = 0; Index < 3; ++Index)
                Tell.Lods[Index] = Mesh(Kit, FString::Printf(TEXT("%s_%s_LOD%d"), *Kit, *Kit, Index));
            if (!Tell.Lods[0].IsValid() || !Tell.Lods[1].IsValid() || !Tell.Lods[2].IsValid())
            {
                Clear();
                return false;
            }
            const Run::AlarmPoint Position = bDetector ? Run::AlarmDetectorPoint(Layout, bGoal) :
                Run::AlarmCardPoint(bGoal ? 1.f : 1.4f, bGoal ? GoalLatchSide : -1, bGoal, Frame.Length());
            Tell.Model = Visual(Owner, Parent, *Tell.Lods[0].Get(), Mount(Position), bGoal ? Facing : Outward, Parts);
            const int32 Slot = TellSlot(*Tell.Lods[0].Get(), bDetector ? TEXT("Alarm_LED") : TEXT("Alarm_CardFace"));
            if (Slot == INDEX_NONE)
            {
                Clear();
                return false;
            }
            Tell.Model->SetMaterial(Slot, bDetector ? Led : Card);
            if (bDetector)
            {
                const FVector World = Tell.Model->GetComponentLocation() / Centimetres;
                Tell.Phase = Run::AlarmTellPhase({float(World.Y), float(World.Z), float(World.X)});
                Tell.Led = Tell.Model->CreateDynamicMaterialInstance(Slot, Led);
            }
            else FrontRoomsAlarmZoneCardArt::Apply(*Tell.Model, CardPrintLanguage);
        }

        if (!FrontRoomsRunOverhead::Mount(Owner,Parent,Frame,Parts,&OverheadLod))
            UE_LOG(LogTemp, Warning, TEXT("Run overhead source meshes or the junction ivory material are unavailable."));
        Emergency.Build(Owner,Parent,Frame,Parts);
        using namespace FrontRoomsRunEmergencyOptics;
        auto* HaloMaterial = Load(EOptic::Soffit);
        auto* HaloMesh = HaloMaterial ? CreateMesh(Owner,*HaloMaterial,EOptic::Soffit) : nullptr;
        Strips.Reserve(Frame.cells);
        for (int32 I = 0; I < Frame.cells; ++I)
        {
            const float Z = Layout.StripZ(I);
            const FVector At = Mount({0.f, Run::Ceiling, Z});
            Visual(Owner, Parent, *Housing, At, Facing, Parts);
            auto* WhiteTube = Visual(Owner, Parent, *White, At, Facing, Parts);
            auto* RedTube = Visual(Owner, Parent, *Red, At, Facing, Parts);
            auto* Spot = Part<USpotLightComponent>(Owner, Parent, Mount({0.f, Run::Ceiling - .092f, Z}),
                FRotator(-90., 0., 0.), Parts);
            Spot->SetAttenuationRadius(1000.f);
            Spot->SetInnerConeAngle(62.f);
            Spot->SetOuterConeAngle(86.f);
            Spot->SetIntensityUnits(ELightUnits::Lumens);
            Spot->SetCastShadows(true);
            Spot->SetIntensity(FrontRoomsPhotometry::SpotLumens(5.5f, Spot->OuterConeAngle));
            Spot->RegisterComponent();
            FrontRoomsPanelLight::Share(*Spot);
            const FHalo Halo = HaloMesh ? AttachHalo(Owner,Parent,*HaloMesh,*HaloMaterial,At,Facing,Parts) : FHalo{};
            Strips.Add({Spot, WhiteTube->CreateDynamicMaterialInstance(0, WhiteMaterial),
                RedTube->CreateDynamicMaterialInstance(0, RedMaterial), Halo});
        }
        return true;
    }

    void FRoom::Clear()
    {
        for (TWeakObjectPtr<USceneComponent> Part : Parts)
            if (Part.IsValid()) Part->DestroyComponent();
        Parts.Reset();
        Strips.Reset();
        Tells.Reset();
        CardPrintLanguage.Reset();
        SideLocks.Reset();
        Emergency.Reset();
        OverheadLod.Reset();
        Armed = {};
    }

    void FRoom::Update(const FTransform& MapTransform, const Run::PlainRoomFrame& Frame,
        const Run::PlainAlarmRig& Alarm, const std::optional<Run::AlarmPoint>& Viewer, float WorldClock, float DeltaSeconds,
        bool bReduceFlashing)
    {
        OverheadLod.Tick();
        const Run::PlainAlarmLayout Layout{Frame.cells};
        const bool bArmed = Alarm.State() == Run::AlarmRigState::Armed;
        if (!bArmed) Armed.CancelWarning();
        Armed.Advance(DeltaSeconds, bArmed);
        const Run::AlarmPoint Local = Viewer ? Frame.ToLocal(*Viewer) : Run::AlarmPoint{};
        constexpr FLinearColor WhiteTyped(.90f, .95f, 1.f);
        constexpr FLinearColor RedTyped(1.f, .06f, .07f);
        const FLinearColor WhiteLight = FrontRoomsLampLens::LinearPropertyBlockEmission(WhiteTyped);
        const FLinearColor RedLight = FrontRoomsLampLens::LinearPropertyBlockEmission(RedTyped);
        const FName Emission(EmissionParameter);
        TArray<FrontRoomsRunSideLite::FStripLight,TInlineAllocator<14>> LiteStripLights;
        // The halo on the soffit stands in for light that comes back up from the floor.
        const float PaintedHalo = FrontRoomsTracedLight::IsLive() ? 0.f : 1.f;
        for (int32 I = 0; I < Strips.Num(); ++I)
        {
            FStrip& Strip = Strips[I];
            const Run::StripDrive Drive = Run::RunStrip(Layout, Alarm, Armed, I, bReduceFlashing);
            Strip.Halo.Update(Drive.white * PaintedHalo,Drive.red * PaintedHalo);
            if (Strip.White.IsValid())
                Strip.White->SetVectorParameterValue(Emission, FrontRoomsLampLens::LinearPropertyBlockEmission(WhiteTyped * (2.6f * Drive.whiteLens)));
            if (Strip.Red.IsValid())
            {
                const FLinearColor RedDrive(
                    FMath::Max(.40f * Drive.whiteLens, FMath::Pow(3.f, 1.f / 2.2f) * Drive.red),
                    .045f * Drive.whiteLens,
                    FMath::Max(.05f * Drive.whiteLens, (1.055f * FMath::Pow(.012f, 1.f / 2.4f) - .055f) * Drive.red));
                Strip.Red->SetVectorParameterValue(Emission, FrontRoomsLampLens::LinearPropertyBlockEmission(RedDrive));
            }
            if (Strip.Light.IsValid())
            {
                const float W = 5.5f * Drive.white, R = 3.5f * Drive.red, Sum = W + R;
                const float Cull = Viewer ? Run::RunStripCull(Layout, Local, Layout.StripZ(I)) : 1.f;
                Strip.Light->SetVisibility((Drive.white > .0005f || Drive.red > .0005f) && Cull > 0.f);
                Strip.Light->SetIntensity(FrontRoomsPhotometry::SpotLumens(Sum * Cull, Strip.Light->OuterConeAngle));
                if (Sum > .0005f)
                {
                    const FLinearColor LinearSource = WhiteLight * W + RedLight * R;
                    Strip.Light->SetLightColor(LinearSource / Sum);
                    if (Cull > 0.f) LiteStripLights.Add({Strip.Light->GetComponentLocation(),LinearSource * Cull});
                }
            }
        }

        Emergency.Update(Layout,Alarm,Viewer ? std::optional<Run::AlarmPoint>(Local) : std::nullopt);
        FrontRoomsRunSideLite::UpdateCorridorLight(Parts,SideLiteAmbient(Layout,Alarm),LiteStripLights);

        FString Language = FrontRoomsPhoneText::Language();
        const bool bCardLanguageChanged = CardPrintLanguage != Language;
        for (FTell& Tell : Tells)
        {
            if (!Tell.Model.IsValid()) continue;
            bool bMeshChanged = false;
            if (Viewer)
            {
                const FVector At = MapTransform.TransformPosition(CentimetresOf(*Viewer));
                const double Distance = FVector::Distance(At, Tell.Model->GetComponentLocation()) / Centimetres;
                Tell.Model->SetVisibility(!Tell.bDetector || Distance < 30.);
                const int32 Level = Distance < (Tell.bDetector ? 9.1 : 5.) ? 0 : Distance < (Tell.bDetector ? 12. : 15.) ? 1 : 2;
                if (Tell.Model->GetStaticMesh() != Tell.Lods[Level].Get())
                {
                    Tell.Model->SetStaticMesh(Tell.Lods[Level].Get());
                    bMeshChanged = true;
                }
            }
            if (!Tell.bDetector && (bCardLanguageChanged || bMeshChanged))
                FrontRoomsAlarmZoneCardArt::Apply(*Tell.Model, Language);
            if (!Tell.Led.IsValid()) continue;
            const float Level = Run::AlarmTellLed(WorldClock, Tell.Phase, bReduceFlashing);
            if (Level != Tell.LastLevel)
            {
                Tell.Led->SetVectorParameterValue(Emission, FLinearColor(1.f, .055f, .033f) * Level);
                Tell.LastLevel = Level;
            }
        }
        if (bCardLanguageChanged) CardPrintLanguage = MoveTemp(Language);
    }
}
