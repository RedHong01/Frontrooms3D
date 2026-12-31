#include "FrontRoomsCampaign.h"
#include "FrontRoomsDesktopKeyboardProfile.h"
#include "FrontRoomsDesktopPadBinding.h"
#include "FrontRoomsMobileHapticsSubsystem.h"
#include "FrontRoomsGrade.h"
#include "FrontRoomsPhotometry.h"
#include "FrontRoomsSoundSettings.h"
#include "FrontRoomsTouchDisplay.h"
#include "FrontRoomsPhoneCjkFace.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsTouchHud.h"
#include "Fonts/FontMeasure.h"
#include "Framework/Application/SlateApplication.h"
#include "Rendering/SlateRenderer.h"
#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsAmbientToneMaterial.h"
#include "FrontRoomsEnvironmentAudio.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "FrontRoomsRoomAssets.h"
#include "FrontRoomsSquareLamps.h"
#include "FrontRoomsStreamTimers.h"
#include "FrontRoomsTitleLightMaterial.h"

#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/PostProcessComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "InputCoreTypes.h"
#include "Kismet/GameplayStatics.h"
#include "Layout/Geometry.h"
#include "Materials/MaterialInterface.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/Parse.h"
#include "Styling/CoreStyle.h"
#include "Brushes/SlateColorBrush.h"
#include "Rendering/DrawElements.h"
#include "TimerManager.h"

namespace
{
    using frontrooms::migration::TitleStream;

    constexpr double M = 100.0;
    constexpr double CenterEast = 256.5 * M;
    constexpr double EyeHeight = 162.0;
    constexpr double Width = TitleStream::Width * M;
    constexpr double Height = TitleStream::Height * M;
    constexpr double RoomLengthCm = TitleStream::Length * M;
    constexpr double ReturnWidth = (Width - FFrontRoomsOpeningEntrance::Width) * 0.5;
    constexpr double ReturnCenter = FFrontRoomsOpeningEntrance::Width * 0.5 + ReturnWidth * 0.5;
    constexpr float TitleLightScale = FrontRoomsPhotometry::CandelaPerUnityIntensity;
    constexpr float TitleTrofferPeak = 1.8f;
    const FLinearColor TitleTrofferColor(1.f, .96f, .88f);

    /** The lamp's own light, without what a square pair's spot adds for its light function to take away. */
    float LampIntensity(const ULightComponent& Light) { return Light.Intensity / FrontRoomsSquareLamps::CandelaShare(Light); }

    using FTitleSlots = std::array<frontrooms::migration::TitleRoom, TitleStream::RoomCount>;

    FrontRoomsGrade::FLook TitleLook(const FTitleSlots& Slots, float EyeMetres)
    {
        using frontrooms::migration::TitleFamily;
        using FrontRoomsGrade::EZone;
        auto Look = FrontRoomsGrade::Look(EZone::Level0);
        for (const auto& Slot : Slots)
        {
            // The original title volumes are inset 15 cm at both ends, with a
            // one metre squared-distance blend. Run owns both slots' volume.
            float Length = TitleStream::Length;
            EZone Zone;
            switch (Slot.family)
            {
            case TitleFamily::Office: Zone = EZone::Office; break;
            case TitleFamily::Run: Length *= 2.f; Zone = EZone::Run; break;
            case TitleFamily::Dock: Zone = EZone::Run; break;
            case TitleFamily::Pool: Zone = EZone::PoolLevel; break;
            case TitleFamily::DarkPool: Zone = EZone::PoolDark; break;
            default: continue;
            }
            const float Outside = FMath::Max3(0.f, Slot.start + .15f - EyeMetres,
                EyeMetres - (Slot.start + Length - .15f));
            const float Weight = 1.f - FMath::Square(Outside);
            if (Weight > 0.f) Look = FrontRoomsGrade::Mix(Look, FrontRoomsGrade::Look(Zone), Weight);
        }
        return Look;
    }

    const frontrooms::migration::TitleRoom* FindSlot(const FTitleSlots& Slots, int32 Sequence)
    {
        const auto Found = std::find_if(Slots.begin(), Slots.end(), [Sequence](const auto& Slot) { return Slot.sequence == Sequence; });
        return Found == Slots.end() ? nullptr : &*Found;
    }

    bool TitleLiteReady(const frontrooms::migration::TitleRoom& Slot, const FTitleSlots& Slots)
    {
        if (Slot.opening || Slot.doorProgress > 0.f) return true;
        const auto* Next = FindSlot(Slots, Slot.sequence + 1);
        return Next && Next->connected && !Next->rearSealed;
    }

    TSet<int32> VisibleTitleRooms(const FTitleSlots& Slots, int32 Current, float CameraNorth, const TSet<int32>& ReadyLites)
    {
        const auto SightPast = [CameraNorth, &ReadyLites](const auto& Slot, bool bAhead)
        {
            const float Distance = Slot.start + TitleStream::Length - CameraNorth;
            return Slot.seam || Slot.opening || Slot.doorProgress > 0.f ||
                (bAhead && ReadyLites.Contains(Slot.sequence)) || (Distance < 4.75f && Distance > -1.75f);
        };

        TSet<int32> Visible;
        Visible.Add(Current);
        bool bPastFirstShutDoor = false;
        for (const auto* Slot = FindSlot(Slots, Current); Slot; )
        {
            const auto* Next = FindSlot(Slots, Slot->sequence + 1);
            if (!Next) break;
            if (!SightPast(*Slot, true))
            {
                if (bPastFirstShutDoor) break;
                bPastFirstShutDoor = true;
            }
            Visible.Add(Next->sequence);
            Slot = Next;
        }
        for (const auto* Behind = FindSlot(Slots, Current - 1); Behind && SightPast(*Behind, false);
             Behind = FindSlot(Slots, Behind->sequence - 1))
        {
            Visible.Add(Behind->sequence);
        }
        return Visible;
    }

    template <class T>
    T* AddPart(AActor& Owner, USceneComponent& Parent)
    {
        T* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
        Part->SetupAttachment(&Parent);
        Part->SetMobility(EComponentMobility::Movable);
        return Part;
    }

    UMaterialInterface* Surface(const TCHAR* Key)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Key, Key);
        return FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn));
    }
}

AFrontRoomsCampaignController::AFrontRoomsCampaignController()
{
    bShouldPerformFullTickWhenPaused = true;
}

void AFrontRoomsCampaignController::SetupInputComponent()
{
    Super::SetupInputComponent();
    FrontRoomsDesktopKeyboardProfile::Restore(*this);
    FrontRoomsDesktopPadBinding::Restore(*this);
    InputComponent->BindAction(TEXT("FrontRoomsKeyboardEndRun"), IE_Pressed, this,
        &AFrontRoomsCampaignController::RetryCampaign).bExecuteWhenPaused = true;
    for (const FKey& Key : {EKeys::Q, EKeys::Gamepad_LeftShoulder})
    {
        auto& Tab = InputComponent->BindKey(Key, IE_Pressed, this, &AFrontRoomsCampaignController::PreviousSettingsTab);
        Tab.bExecuteWhenPaused = true;
        Tab.bConsumeInput = false;
    }
    for (const FKey& Key : {EKeys::E, EKeys::Tab, EKeys::Gamepad_RightShoulder})
    {
        auto& Tab = InputComponent->BindKey(Key, IE_Pressed, this, &AFrontRoomsCampaignController::NextSettingsTab);
        Tab.bExecuteWhenPaused = true;
        Tab.bConsumeInput = false;
    }
    for (const FKey& Key : {EKeys::SpaceBar, EKeys::Enter, EKeys::Gamepad_Special_Right, EKeys::Gamepad_FaceButton_Bottom})
    {
        auto& Action = InputComponent->BindKey(Key, IE_Pressed, this, &AFrontRoomsCampaignController::StartCampaign);
        Action.bConsumeInput = false;
        Action.bExecuteWhenPaused = true;
    }
}

void AFrontRoomsCampaignController::StartCampaign()
{
    if (auto* Mode = GetWorld()->GetAuthGameMode<AFrontRoomsCampaignMode>())
        if (Mode->TryAgain(*this, true) || Mode->StartFromTitle(*this))
            FrontRoomsMobileHaptics::Play(GetWorld(), FrontRoomsMobileHaptics::FMoment::Confirm);
}

AFrontRoomsTitleCamera::AFrontRoomsTitleCamera()
{
    PrimaryActorTick.bCanEverTick = true;
    SetRootComponent(CreateDefaultSubobject<USceneComponent>(TEXT("Pool")));
    Camera = CreateDefaultSubobject<UCameraComponent>(TEXT("CrawlCamera"));
    Camera->SetupAttachment(GetRootComponent());
    Camera->SetFieldOfView(108.5f); // Unity's 76-degree vertical field of view at 16:9.
    Camera->SetRelativeLocation(FVector(0, CenterEast, EyeHeight));
    FrontRoomsGrade::Write(Camera->PostProcessSettings, FrontRoomsGrade::Look(FrontRoomsGrade::EZone::Level0));
}

bool AFrontRoomsTitleCamera::InitializeStream()
{
    if (bInitialized) return true;
    FR_STREAM_TIMER(InitializeTitle);
    Cube = LoadObject<UStaticMesh>(nullptr, TEXT("/Engine/BasicShapes/Cube.Cube"));
    if (!Cube) return false;
    if (FrontRoomsSquareLamps::Enabled())
    {
        const auto Kit = FrontRoomsSquareLamps::LoadKit();
        TrofferHousingL0 = Kit.HousingNear;
        TrofferHousingL1 = Kit.HousingFar;
    }
    else
    {
        TrofferHousingL0 = LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Housing_L0.Troffer_L03_Housing_L0"));
        TrofferHousingL1 = LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Housing_L1.Troffer_L03_Housing_L1"), nullptr,
            LOAD_NoWarn | LOAD_Quiet);
    }
    FFrontRoomsStreamSteps Steps("TitleCatalogs");
    SelectProgramme();
    if (!bCrawlBeforeHandoff)
        if (const auto Handoff = Stream.TryHandoff()) RetryRoom = Handoff->terminal;
    FString DoorCatalogError;
    TitleDoors = FrontRoomsRoomAssets::TakeTitleDoors();
    if (!TitleDoors) TitleDoors = FrontRoomsTitleDoor::FCatalog::Load(DoorCatalogError);
    if (!TitleDoors) UE_LOG(LogTemp, Warning, TEXT("FrontRooms title doors: %s"), *DoorCatalogError);
    Steps.Next("TitleRooms");
    for (size_t Index = 0; Index < Rooms.size(); ++Index)
    {
        const int32 Sequence = Stream.Rooms()[Index].sequence;
        if (RetryRoom != INDEX_NONE && Sequence > RetryRoom) continue;  // behind the door that is shut for good
        if (!MakeRoom(Rooms[Index], Sequence)) return false;
    }
    Steps.Next("TitleFirstUpdate");
    auto* ToneVolume = NewObject<UPostProcessComponent>(this, NAME_None, RF_Transient);
    AddInstanceComponent(ToneVolume);
    ToneVolume->SetupAttachment(GetRootComponent());
    ToneVolume->bUnbound = true;
    ToneVolume->RegisterComponent();
    AmbientTone = FrontRoomsAmbientToneMaterial::Bind(*ToneVolume, FrontRoomsAmbientToneMaterial::ERegion::Title);
    if (auto* Material = AmbientTone.Get()) TitleAir.SetAmbientTone(*ToneVolume, Material);
    else ToneVolume->bEnabled = false;
    bInitialized = true;
    UpdateRooms(0.0f);
    return true;
}

void AFrontRoomsTitleCamera::ShowOn(APlayerController& Player)
{
    if (!bInitialized || !Player.IsLocalController()) return;
    Viewer = &Player;
    Player.SetViewTarget(this);
    if (Player.GetLocalPlayer() && !Overlay)
    {
        Overlay = CreateWidget<UFrontRoomsTitleWidget>(&Player, UFrontRoomsTitleWidget::StaticClass());
        if (Overlay)
        {
            Overlay->Bind(*this);
            Overlay->SetVisibility(ESlateVisibility::HitTestInvisible);
            Overlay->AddToPlayerScreen(15);
        }
    }
}

FVector AFrontRoomsTitleCamera::GetCrawlEye() const
{
    return Camera->GetComponentLocation();
}

UStaticMeshComponent* AFrontRoomsTitleCamera::Box(USceneComponent& Parent, FVector Location, FVector Size,
    UMaterialInterface* Material, bool bSolid)
{
    auto* Part = AddPart<UStaticMeshComponent>(*this, Parent);
    Part->SetStaticMesh(Cube);
    Part->SetRelativeLocation(Location);
    Part->SetRelativeScale3D(Size / M);
    Part->SetMaterial(0, Material);
    Part->SetCollisionProfileName(bSolid ? UCollisionProfile::BlockAll_ProfileName : UCollisionProfile::NoCollision_ProfileName);
    Part->SetCanEverAffectNavigation(false);
    Part->RegisterComponent();
    return Part;
}

bool AFrontRoomsTitleCamera::MakeRoom(FRoom& Room, int32 InitialSequence)
{
    auto* Root = AddPart<USceneComponent>(*this, *GetRootComponent());
    Root->RegisterComponent();
    Room.Root = Root;
    auto* Floor = Surface(TEXT("L0_Carpet"));
    auto* Ceiling = Surface(TEXT("L0_Ceiling"));
    auto* Wall = Surface(TEXT("L0_Wallpaper"));
    auto* Trim = Surface(TEXT("Cove_Base"));
    if (!Floor || !Ceiling || !Wall || !Trim) return false;
    Room.WallFixtures.Build(*this, *Root, InitialSequence, *Wall);
    Room.Floor = Box(*Root, FVector(RoomLengthCm * 0.5, 0, -12), FVector(RoomLengthCm + 4, Width, 24), Floor, true);
    Room.Ceiling = Box(*Root, FVector(RoomLengthCm * 0.5, 0, Height + 10), FVector(RoomLengthCm + 4, Width, 20), Ceiling, true);
    for (const double Side : {-1.0, 1.0})
    {
        Room.SideWalls[Side > 0 ? 1 : 0] = Box(*Root, FVector(RoomLengthCm * 0.5, Side * Width * 0.5, Height * 0.5), FVector(RoomLengthCm, 26, Height), Wall, true);
        Room.Baseboards[Side > 0 ? 1 : 0] = Box(*Root, FVector(RoomLengthCm * 0.5, Side * (Width * 0.5 - 15), 18), FVector(RoomLengthCm, 8, 16), Trim, false);
        Room.Returns[Side > 0 ? 1 : 0] = Box(*Root, FVector(RoomLengthCm, Side * ReturnCenter, Height * 0.5),
            FVector(4, ReturnWidth, Height), Wall, true);
    }
    constexpr double Header = FFrontRoomsOpeningEntrance::Head;
    Room.Header = Box(*Root, FVector(RoomLengthCm, 0, (Height + Header) * 0.5),
        FVector(4, FFrontRoomsOpeningEntrance::Width, Height - Header), Wall, true);
    Room.RearSeal = Box(*Root, FVector(24, 0, Height * 0.5), FVector(18, Width, Height), Wall, true);
    if (!TitleDoors)
    {
        Room.bDoorBuilt = Room.Door.Build(*this, *Root, FVector(RoomLengthCm, 0, 0), false);
        if (!Room.bDoorBuilt) return false;
    }

    const bool bSquare = FrontRoomsSquareLamps::Enabled();
    auto* Lens = bSquare ? FrontRoomsSquareLamps::LoadKit().Lens : LoadObject<UStaticMesh>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Props/Troffer/Models/Troffer_L03/Troffer_L03_Lens.Troffer_L03_Lens"));
    auto* LensSurface = Surface(bSquare ? TEXT("Troffer_L11_Lens") : TEXT("Troffer_L03_Lens"));
    if (!Lens || !TrofferHousingL0 || !LensSurface) return false;

    using namespace FrontRoomsLampSpecialMaterials;
    const auto SoilPart = bSquare ? EPart::SquareSoil : EPart::TrofferSoil;
    auto* Soil = LoadMesh(SoilPart);
    auto* SoilMaterial = LoadMaterial(SoilPart);
    const int32 SoilSlot = Soil ? FindSlot(*Soil, SoilPart) : INDEX_NONE;
    const double Drop = Lens->GetBoundingBox().Max.Z + .1;
    auto* GateMaterial = FrontRoomsTitleLightMaterial::Load();
    Room.bHasLightGate = GateMaterial != nullptr;
    const auto Mount = [&](UStaticMesh& Mesh, const FVector& Location, UMaterialInterface* Material, int32 Slot)
    {
        auto* Piece = AddPart<UStaticMeshComponent>(*this, *Root);
        Piece->SetStaticMesh(&Mesh);
        Piece->SetRelativeLocation(Location);
        Piece->SetCollisionProfileName(UCollisionProfile::NoCollision_ProfileName);
        Piece->SetCanEverAffectNavigation(false);
        Piece->SetCastShadow(false);
        Piece->SetAffectDistanceFieldLighting(false);
        if (Material) Piece->SetMaterial(Slot, Material);
        return Piece;
    };
    const auto Hang = [&](TArray<FSlotTroffer>& Set, const FVector& CeilingMount)
    {
        const FVector Hung = CeilingMount - FVector::UpVector * Drop;
        auto& Fixture = Set.AddDefaulted_GetRef();
        auto* Housing = Mount(*TrofferHousingL0, Hung, nullptr, INDEX_NONE);
        auto* Diffuser = Mount(*Lens, Hung, LensSurface, 0);
        Fixture.Housing = Housing;
        Fixture.Lens = Diffuser;
        Fixture.LensDrive.Bind(*Diffuser);
        Housing->RegisterComponent();
        Diffuser->RegisterComponent();
        if (Soil && SoilMaterial && SoilSlot != INDEX_NONE)
        {
            auto* Stain = Mount(*Soil, CeilingMount, SoilMaterial, SoilSlot);
            Fixture.Soil = Stain;
            Stain->RegisterComponent();
        }
    };
    // Unity snaps the original 256.5 m room centre in float metres. The
    // quotient lies immediately below the grid boundary in that precision.
    constexpr float GridEastMetres = .6f;
    constexpr float CentreMetres = static_cast<float>(CenterEast / M);
    const float CellEast = (FMath::FloorToFloat((CentreMetres + GridEastMetres * .5f) / GridEastMetres) + .5f) * GridEastMetres;
    for (const int32 Column : {0, -6, 6})
    for (const double Along : {170.0, 455.0, 740.0, 1025.0})
    {
        const double East = static_cast<double>(CellEast + GridEastMetres * Column - CentreMetres) * M;
        const double North = (FMath::FloorToDouble(Along / 120) + 0.5) * 120 + (bSquare ? FrontRoomsSquareLamps::FromTrofferCm : 0.);
        const FVector CeilingMount(North, East, Height);
        if (bSquare)
        {
            const FVector Offset(FrontRoomsSquareLamps::HalfOffsetCm, 0., 0.);
            Hang(Room.Fixtures, CeilingMount - Offset);
            Hang(Room.NorthFixtures, CeilingMount + Offset);
        }
        else Hang(Room.Fixtures, CeilingMount);

        auto* Light = AddPart<USpotLightComponent>(*this, *Root);
        Light->SetRelativeLocation(CeilingMount - FVector::UpVector * 5.0);
        Light->SetRelativeRotation(FRotator(-90, 0, 0));
        Light->SetAttenuationRadius(1000.0f);
        Light->SetInnerConeAngle(48);
        Light->SetOuterConeAngle(81);
        Light->SetLightColor(TitleTrofferColor, false);
        Light->SetCastShadows(!GateMaterial || (Column == 0 && Stream.Programme() == frontrooms::migration::TitleProgramme::Today));
        Light->SetIndirectLightingIntensity(0.f);
        Light->SetIntensityUnits(ELightUnits::Candelas);
        FrontRoomsTitleLightMaterial::Bind(*Light, GateMaterial);
        if (bSquare) FrontRoomsSquareLamps::BindPair(*Light);
        Light->SetIntensity(0);
        Light->RegisterComponent();
        Room.Lights.Add(Light);
    }
    return true;
}

void AFrontRoomsTitleCamera::ShowRoom(FRoom& Room, bool bShow)
{
    if (USceneComponent* Root = Room.Root.Get())
    {
        if (Root->IsVisible() == bShow) return;
        Root->SetVisibility(bShow, true);
        TArray<USceneComponent*> RoomParts;
        Root->GetChildrenComponents(true, RoomParts);
        for (USceneComponent* Child : RoomParts)
        {
            if (auto* Part = Cast<UPrimitiveComponent>(Child); Part && !bShow)
                Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
        }
    }
}

void AFrontRoomsTitleCamera::UpdateSlotTrofferDetail(FRoom& Room, bool bReleased)
{
    const bool bDraw = !Room.Art.bOwnLamps || Room.Art.bKeepSlotFixtures;
    const FVector Eye = Camera->GetComponentLocation();
    // Unity holds the lamp groups for the entire title and restores the kit's levels after the entrance shuts.
    // The source Editor uses High (lodBias 1), and its standalone build defaults to Ultra (lodBias 2).
    const double DetailBias = GetWorld()->WorldType == EWorldType::PIE ? 1.0 : 2.0;
    constexpr double HousingL0 = 1600.0;
    constexpr double SoilDistance = FrontRoomsLampSpecialMaterials::TrofferSoilCullCm;
    for (auto* Set : {&Room.Fixtures, &Room.NorthFixtures})
    for (auto& Fixture : *Set)
    {
        if (auto* Housing = Fixture.Housing.Get())
        {
            const bool bUseL1 = bReleased && TrofferHousingL1 &&
                FVector::DistSquared(Eye, Housing->GetComponentLocation()) >= FMath::Square(HousingL0 * DetailBias);
            UStaticMesh* Chosen = bUseL1 ? TrofferHousingL1.Get() : TrofferHousingL0.Get();
            if (Chosen && Chosen != Housing->GetStaticMesh()) Housing->SetStaticMesh(Chosen);
            Housing->SetVisibility(bDraw);
        }
        if (auto* Lens = Fixture.Lens.Get()) Lens->SetVisibility(bDraw);
        if (auto* Soil = Fixture.Soil.Get())
            Soil->SetVisibility(bDraw && (!bReleased ||
                FVector::DistSquared(Eye, Soil->GetComponentLocation()) < FMath::Square(SoilDistance * DetailBias)));
    }
}

void AFrontRoomsTitleCamera::ApplySlotTrofferShadows(FRoom& Room)
{
    using frontrooms::migration::TitleFamily;
    using frontrooms::migration::TitleProgramme;
    const bool bProgramme = Stream.Programme() != TitleProgramme::Today;
    const bool bEmptyProgrammeRoom = bProgramme && Room.Family == TitleFamily::Level0;
    for (int32 Channel = 0; Channel < Room.Lights.Num(); ++Channel)
    {
        if (auto* Light = Room.Lights[Channel].Get())
        {
            // The exported family-owned lights already carry their authored shadow roles.
            // A missing light function keeps the existing native shadow fallback.
            const bool bUseConventionalShadow = !Room.Art.bOwnLamps &&
                (!Room.bHasLightGate || (!bEmptyProgrammeRoom && Channel < 4));
            if (Light->CastShadows != bUseConventionalShadow) Light->SetCastShadows(bUseConventionalShadow);
        }
    }
}

void AFrontRoomsTitleCamera::SelectProgramme()
{
    using namespace frontrooms::migration;
    FString Name;
    const bool bOverride = FParse::Value(FCommandLine::Get(), TEXT("TitleProgramme="), Name);
    if (!bOverride)
    {
        if (!PLATFORM_DESKTOP || !FApp::CanEverRender() || FParse::Param(FCommandLine::Get(), TEXT("nullrhi")) ||
            GetNetMode() == NM_DedicatedServer) return;
        Name = TEXT("Tour");
    }
    if (Name.Equals(TEXT("Today"), ESearchCase::IgnoreCase)) return;
    TitleProgrammeOptions Options;
    if (Name.Equals(TEXT("Tour"), ESearchCase::IgnoreCase)) Options.programme = TitleProgramme::Tour;
    else if (Name.Equals(TEXT("Drift"), ESearchCase::IgnoreCase)) Options.programme = TitleProgramme::Drift;
    else if (Name.Equals(TEXT("Descent"), ESearchCase::IgnoreCase)) Options.programme = TitleProgramme::Descent;
    else
    {
        UE_LOG(LogTemp, Warning, TEXT("Unknown FrontRooms title programme %s; keeping Today."), *Name);
        return;
    }
    FString Error;
    Vignettes = FrontRoomsRoomAssets::TakeTitleRooms();
    if (!Vignettes) Vignettes = FrontRoomsTitleVignetteArt::FCatalog::Load(Error);
    if (!Vignettes || (!bOverride && !Vignettes->VerifyDesktopTour(Error)))
    {
        UE_LOG(LogTemp, Warning, TEXT("%s Keeping the Today title."), *Error);
        Vignettes.Reset();
        return;
    }

    FParse::Value(FCommandLine::Get(), TEXT("TitleDriftSeed="), Options.driftSeed);
    const int32 LaunchTick = static_cast<int32>(FPlatformTime::Cycles64() & 0x7fffffff);
    Stream.ConfigureProgramme(Options, Vignettes->BuiltFamilies(), LaunchTick);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms title programme %s loaded authored vignette mask %u (%s)."),
        *Name, static_cast<uint32>(Vignettes->BuiltFamilies()), bOverride ? TEXT("override") : TEXT("desktop default"));
}

void AFrontRoomsTitleCamera::ApplyVignette(FRoom& Room, const frontrooms::migration::TitleRoom& Slot)
{
    using frontrooms::migration::TitleFamily;
    auto* Base = Room.Root.Get();
    if (!Base) return;
    Room.Family = Slot.family;
    Room.bLampProfileValid = false;
    if (Vignettes && !Vignettes->Attach(*this, *Base, Slot.family, FrontRoomsTitleLightMaterial::Load(), Room.Art))
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms title vignette failed to attach family %d in slot %d."),
            static_cast<int32>(Slot.family), Slot.sequence);
        Room.Family = TitleFamily::Level0;
    }
    if (Room.Art.DeferredMaterials > 0)
        UE_LOG(LogTemp, Display, TEXT("FrontRooms title family %d uses %d deferred material slots."),
            static_cast<int32>(Room.Family), Room.Art.DeferredMaterials);

    const auto Material = [](const TWeakObjectPtr<UStaticMeshComponent>& Part, UMaterialInterface* Requested, const TCHAR* Default)
    {
        if (auto* Component = Part.Get())
            Component->SetMaterial(0, Requested ? FrontRoomsSurfaceBinding::PrepareForDraw(Requested) : Surface(Default));
    };
    Material(Room.Floor, Room.Art.Floor, TEXT("L0_Carpet"));
    Material(Room.Ceiling, Room.Art.Ceiling, TEXT("L0_Ceiling"));
    Material(Room.RearSeal, Room.Art.Wall, TEXT("L0_Wallpaper"));
    Material(Room.Header, Room.Art.Wall, TEXT("L0_Wallpaper"));
    for (int Index = 0; Index < 2; ++Index)
    {
        Material(Room.SideWalls[Index], Room.Art.Wall, TEXT("L0_Wallpaper"));
        Material(Room.Returns[Index], Room.Art.Wall, TEXT("L0_Wallpaper"));
        if (auto* Rail = Room.Baseboards[Index].Get())
            Rail->SetVisibility(!Room.Art.bHideBaseboards && Room.Family != TitleFamily::Level0);
    }

    const auto SetSolid = [](const TWeakObjectPtr<UStaticMeshComponent>& Part, bool bShow)
    {
        if (auto* Component = Part.Get())
        {
            Component->SetVisibility(bShow);
            Component->SetCollisionEnabled(bShow ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        }
    };
    SetSolid(Room.Floor, !Room.Art.bHideFloor);
    SetSolid(Room.Header, !Slot.seam);
    for (const auto& Return : Room.Returns) SetSolid(Return, !Slot.seam);


    for (auto& Entry : Room.Lights)
        if (auto* Light = Entry.Get())
        {
            Light->SetLightColor(Room.Art.bHasVignette ? Room.Art.LampColor : TitleTrofferColor, false);
            Light->SetAttenuationRadius(Room.Art.SlotRange * M);
        }
    ApplySlotTrofferShadows(Room);
}

void AFrontRoomsTitleCamera::UpdateRoomDoor(FRoom& Room, const frontrooms::migration::TitleRoom& Slot)
{
    using namespace frontrooms::migration;
    auto* Root = Room.Root.Get();
    // The door out of the start room is the map's own.
    if (!Root || (Stream.InPlay() && Slot.sequence >= Terminal) || Slot.sequence == RetryRoom) return;
    const TitleDoorLook Look = Stream.DoorLook(Slot);
    const bool bSameLook = Room.DoorLook.zone == Look.zone &&
        (Look.zone != TitleDoorZone::NightPost || Room.DoorLook.side == Look.side);
    if (Room.bDoorBuilt && (Slot.seam || !bSameLook))
    {
        Room.AuthoredDoor.Destroy();
        Room.Door.Destroy(*this);
        Room.bDoorBuilt = false;
    }
    if (!Slot.seam && !Room.bDoorBuilt)
    {
        const FVector Centre(RoomLengthCm, 0., 0.);
        Room.DoorLook = Look;
        Room.bDoorBuilt = TitleDoors && TitleDoors->Attach(*this, *Root, Centre, Look, Room.AuthoredDoor);
        if (!Room.bDoorBuilt)
        {
            if (TitleDoors)
                UE_LOG(LogTemp, Error, TEXT("FrontRooms failed to attach authored title door zone %d."), static_cast<int32>(Look.zone));
            Room.bDoorBuilt = Room.Door.Build(*this, *Root, Centre, false);
        }
    }
}

void AFrontRoomsTitleCamera::ResetRoomLamps(FRoom& Room, const frontrooms::migration::TitleRoom& Slot, bool bPoolDoorReveal)
{
    using namespace frontrooms::migration;
    Room.bLampProfileValid = true;
    Room.bLampsCued = false;
    Room.LampClocks.Reset();
    TitleLampRoomProfile Profile;
    Profile.poolDoorReveal = bPoolDoorReveal;
    if (Room.Art.bHasVignette)
    {
        Profile.vignetteFamily = Room.Family;
        Profile.vignetteOdds = TitleLampOdds{Room.Art.DeadChance, Room.Art.UnstableChance};
        Profile.vignetteLightCount = Room.Art.Lamps.Num();
        Profile.ownLamps = Room.Art.bOwnLamps;
        Profile.chase = Room.Art.bChase;
    }
    const int32 Count = Profile.ownLamps ? FMath::Min(Room.Lights.Num(), Room.Art.Lamps.Num()) : Room.Lights.Num();
    Room.LampClocks.Reserve(Count);
    for (int32 Channel = 0; Channel < Count; ++Channel)
    {
        const bool bNiche = Profile.ownLamps && Room.Art.Lamps[Channel].bPoolNiche;
        Room.LampClocks.Emplace(MakeTitleLampProfile(Slot.sequence, Channel, Profile, bNiche));
    }
}

void AFrontRoomsTitleCamera::CaptureRetiringLights()
{
    bRetiringLights = true;
    const auto Capture = [this](ULocalLightComponent* Light)
    {
        if (Light) RetiringLights.Add(TWeakObjectPtr<ULocalLightComponent>(Light), LampIntensity(*Light));
    };
    for (const auto& Room : Rooms)
    {
        if (Room.Sequence > Terminal) continue;
        for (const auto& Light : Room.Lights) Capture(Light.Get());
        for (const auto& Light : Room.Art.Lights) Capture(Light.Get());
    }
}

bool AFrontRoomsTitleCamera::DisposeOneRetainedRoom()
{
    for (FRoom& Room : Rooms)
    {
        USceneComponent* Root = Room.Root.Get();
        if (!Root || Room.Sequence == Terminal) continue;
        Room.WallFixtures.Reset();
        Room.AuthoredDoor.Destroy();
        Room.Door.Destroy(*this);
        Room.Art.Destroy();
        TArray<USceneComponent*> RoomParts;
        Root->GetChildrenComponents(true, RoomParts);
        for (int32 Index = RoomParts.Num() - 1; Index >= 0; --Index)
            if (USceneComponent* Component = RoomParts[Index]; IsValid(Component) && Component->GetOwner() == this)
            {
                RemoveInstanceComponent(Component);
                Component->DestroyComponent();
            }
        RemoveInstanceComponent(Root);
        Root->DestroyComponent();
        Room = {};
        return true;
    }
    return false;
}

void AFrontRoomsTitleCamera::UpdateRooms(float DeltaSeconds)
{
    const bool bPlaying = Stream.InPlay();
    const auto& Slots = Stream.Rooms();
    using namespace frontrooms::migration;
    const int32 Current = Stream.CurrentRoom();
    TSet<int32> ReadyLites;
    for (size_t Index = 0; Index < Slots.size(); ++Index)
    {
        const auto& Slot = Slots[Index];
        FRoom& Room = Rooms[Index];
        UpdateRoomDoor(Room, Slot);
        const bool bLookAhead = !bPlaying && (Slot.sequence == Current || Slot.sequence == Current + 1);
        const bool bPaneDrawable = !bLookAhead || Room.AuthoredDoor.AreLiteProxiesReady();
        if (bPaneDrawable && Room.AuthoredDoor.HasLites() && TitleLiteReady(Slot, Slots))
            ReadyLites.Add(Slot.sequence);
    }
    const TSet<int32> PortalRooms = bPlaying ? TSet<int32>{} :
        VisibleTitleRooms(Slots, Current, Stream.Camera(), ReadyLites);
    const float Fade = StartStripRetirement.LampGain();
    TitleLampTiming FullLamp;
    FullLamp.ActivateImmediately();
    TitleGateFrame GateFrame;
    GateFrame.center = CenterEast / M;
    GateFrame.initialized = bInitialized;
    GateFrame.frozen = bPlaying;
    GateFrame.terminal = Terminal;
    if (const auto* World = Runtime.Get()) GateFrame.terminalLocked = World->IsEntranceSealed();
    FVector FixtureEye = Camera->GetComponentLocation();
    if (bPlaying)
        if (auto* Player = Viewer.Get(); Player && Player->GetPawn())
        {
            FRotator Unused;
            Player->GetPlayerViewPoint(FixtureEye, Unused);
        }
    const float FixtureLodBias = GetWorld()->WorldType == EWorldType::PIE ? 1.f : 2.f;
    std::array<TitleGateRoomInput, TitleStream::RoomCount> GateRooms;
    TArray<FFrontRoomsFixtureAudioSample, TInlineAllocator<24>> Fixtures;
    // The level now stands where the rooms after the start room were. The one behind the entrance goes at once, and those
    // behind the next door one by one in the frames after the start.
    int32 MayHide = HandoffFrame != GFrameCounter ? 1 : 0;
    for (size_t Index = 0; Index < Slots.size(); ++Index)
    {
        const auto& Slot = Slots[Index];
        FRoom& Room = Rooms[Index];
        if (!Room.Root.IsValid()) continue;
        const bool bShow = !bPlaying || Slot.sequence <= Terminal;
        auto& GateRoom = GateRooms[Index];
        GateRoom.sequence = Slot.sequence;
        GateRoom.start = Slot.start;
        GateRoom.end = Slot.start + TitleStream::Length;
        GateRoom.standing = bShow;
        GateRoom.farDoor = Slot.seam ? TitleGateDoor::Seam :
            Slot.opening || Slot.doorProgress > 0.f ? TitleGateDoor::Open : TitleGateDoor::Shut;
        if (!bShow && Slot.sequence > Terminal + 1 && Room.Root->IsVisible() && MayHide-- <= 0) continue;
        ShowRoom(Room, bShow);
        if (!bShow)
        {
            Room.WallFixtures.Refresh(*this, *Room.Root.Get(), Room.Art, false, false,
                FixtureEye, FixtureLodBias, !GateFrame.terminalLocked);
            continue;
        }
        const bool bFirstArt = Room.Sequence == INDEX_NONE && Vignettes.IsValid();
        if (Room.Sequence != Slot.sequence)
        {
            Room.Sequence = Slot.sequence;
            Room.bLampProfileValid = false;
            Room.bLampsDimmed = false;
            Room.bDoorWasOpen = false;
            Room.LampPortalGain = 1.f;
        }
        Room.Root->SetRelativeLocation(FVector(Slot.start * M, CenterEast, 0));
        if ((bFirstArt || Slot.family != Room.Family) && !(bPlaying && Slot.sequence == Terminal) && Slot.sequence != RetryRoom)
            ApplyVignette(Room, Slot);
        GateRoom.family = Room.Family;
        GateRoom.builtVignette = !Room.Art.Parts.IsEmpty();
        Room.Art.SelectDetail(Camera->GetComponentLocation(), 76.f);
        UpdateSlotTrofferDetail(Room, bPlaying && GateFrame.terminalLocked);
        if (auto* RearSeal = Room.RearSeal.Get())
        {
            const bool bSealRear = Slot.rearSealed || (bPlaying && Slot.sequence == Terminal && Fade <= 0.f);
            RearSeal->SetVisibility(bSealRear);
            RearSeal->SetCollisionEnabled(bSealRear ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
        }
        if (Room.AuthoredDoor.IsBuilt())
        {
            Room.AuthoredDoor.Pose(Slot.doorProgress, Slot.swing);
            Room.AuthoredDoor.TickLites(ReadyLites.Contains(Slot.sequence), DeltaSeconds);
            Room.AuthoredDoor.SelectDetail(Camera->GetComponentLocation(), 76.);
        }
        else Room.Door.PoseStreamDoor(Slot.doorProgress, Slot.swing);
        if (bPlaying && Slot.sequence == Terminal)
            if (const auto* World = Runtime.Get(); World && World->IsEntranceLightGateOpen()) GateRoom.farDoor = TitleGateDoor::Open;
        if (!Slot.seam && (!bPlaying || Slot.sequence < Terminal))
        {
            const FTransform RoomTransform = Room.Root->GetComponentTransform();
            const FTransform DoorFrame(RoomTransform.GetRotation(),
                RoomTransform.TransformPosition(FVector(RoomLengthCm, 0.0, 0.0)));
            UFrontRoomsEnvironmentAudioSubsystem::ObserveTitleDoor(*this, Slot.sequence,
                Slot.doorProgress, Slot.swing, DeltaSeconds, DoorFrame);
        }

        const auto* Previous = FindSlot(Slots, Slot.sequence - 1);
        const bool bAuthoredProgramme = Stream.Programme() != TitleProgramme::Today;
        if (!Room.bLampProfileValid)
        {
            const bool bPoolDoorReveal = bAuthoredProgramme && Room.Family == TitleFamily::Level0 &&
                Previous && Previous->doorZone == TitleDoorZone::Pool;
            ResetRoomLamps(Room, Slot, bPoolDoorReveal);
        }

        const bool bDoorOpen = Slot.seam || Slot.opening || Slot.doorProgress > 0.f;
        if (bPlaying) Room.bLampsDimmed = false;
        else if (bAuthoredProgramme && Room.bDoorWasOpen && !bDoorOpen && Slot.sequence < Stream.CurrentRoom())
            Room.bLampsDimmed = true;
        Room.bDoorWasOpen = bDoorOpen;

        // The portable retained-room streamer unlatches the rear seal after its door finishes.
        const bool bRetainedConnected = bPlaying && Previous && Previous->doorProgress >= 1.f && !Slot.rearSealed;
        const bool bConnected = Slot.connected || bRetainedConnected;
        if (bConnected && !Room.bLampsCued)
        {
            Room.bLampsCued = true;
            for (auto& Lamp : Room.LampClocks)
            {
                if (Slot.sequence == 0 || (!bPlaying && Slot.wake)) Lamp.ActivateImmediately();
                else Lamp.Schedule();
            }
        }

        const bool bPortalSeen = bPlaying || PortalRooms.Contains(Slot.sequence);
        Room.WallFixtures.Refresh(*this, *Room.Root.Get(), Room.Art, Room.Family == TitleFamily::Office, bPortalSeen,
            FixtureEye, FixtureLodBias, !GateFrame.terminalLocked);
        Room.LampPortalGain = AdvanceTitleLampPortalGain(Room.LampPortalGain, bPortalSeen, DeltaSeconds);
        Room.Art.SetWaterVisible(bPortalSeen && !Room.bLampsDimmed && (Slot.sequence == Stream.CurrentRoom() || bConnected));

        const auto Emit = [&](ULocalLightComponent& Light, float Requested)
        {
            float Intensity = Requested;
            if (bRetiringLights)
            {
                const float* Snapshot = RetiringLights.Find(TWeakObjectPtr<ULocalLightComponent>(&Light));
                Intensity = Snapshot ? *Snapshot * Fade : 0.f;
            }
            if (auto* Spot = Cast<USpotLightComponent>(&Light)) FrontRoomsSquareLamps::MatchCone(*Spot);
            Light.SetIntensity(Intensity * FrontRoomsSquareLamps::CandelaShare(Light));
            return Intensity;
        };
        const auto Observe = [&](ULocalLightComponent& Light, int32 Channel, float Base, float Intensity)
        {
            ++GateRoom.liveObjects;
            if (Base <= 0.f) return;
            const float Steady = MeasureTitleLampOutput(FullLamp, Base, true).directIntensity * TitleLightScale;
            if (FMath::Abs(Light.GetComponentLocation().Y - CenterEast) <= Width * .5)
            {
                GateRoom.steady += Steady;
                GateRoom.live += Intensity;
            }
            Fixtures.Add({FIntVector(Slot.sequence, Channel, Room.Art.bOwnLamps ? 1 : 0),
                Light.GetComponentLocation(), FMath::Clamp(Intensity / Steady, 0.f, 1.f)});
        };

        const FLinearColor SlotColor = Room.Art.bHasVignette ? Room.Art.LampColor : TitleTrofferColor;
        for (int32 Channel = 0; Channel < Room.Lights.Num(); ++Channel)
        {
            auto* Light = Room.Lights[Channel].Get();
            if (!Light) continue;
            TitleLampOutput Output;
            const float Base = Room.Art.SlotIntensity;
            if (!Room.Art.bOwnLamps && Room.LampClocks.IsValidIndex(Channel))
            {
                auto& Clock = Room.LampClocks[Channel];
                Clock.Tick(DeltaSeconds);
                Output = MeasureTitleLampOutput(Clock, Base, true, Room.LampPortalGain, Room.bLampsDimmed);
            }
            const float Emitted = Emit(*Light, Output.directEnabled ? Output.directIntensity * TitleLightScale : 0.f);
            if (!Room.Art.bOwnLamps) Observe(*Light, Channel, Base, Emitted);
            Room.Fixtures[Channel].LensDrive.Set(SlotColor, Output.lensLevel, TitleTrofferPeak, true);
            if (Room.NorthFixtures.IsValidIndex(Channel))
                Room.NorthFixtures[Channel].LensDrive.Set(SlotColor, Output.lensLevel, TitleTrofferPeak, true);
        }
        for (int32 Channel = 0; Channel < Room.Art.Lamps.Num(); ++Channel)
        {
            auto& Lamp = Room.Art.Lamps[Channel];
            auto* Direct = Lamp.Direct.Get();
            TitleLampOutput Output;
            if (Room.Art.bOwnLamps && Room.LampClocks.IsValidIndex(Channel))
            {
                auto& Clock = Room.LampClocks[Channel];
                Clock.Tick(DeltaSeconds);
                Output = MeasureTitleLampOutput(Clock, Lamp.Base, Direct != nullptr, Room.LampPortalGain, Room.bLampsDimmed);
            }
            if (Direct)
            {
                const float Emitted = Emit(*Direct, Output.directEnabled ? Output.directIntensity * TitleLightScale : 0.f);
                if (Room.Art.bOwnLamps) Observe(*Direct, Channel, Lamp.Base, Emitted);
            }
            if (auto* Follower = Lamp.Follower.Get())
            {
                const float Intensity = Direct && Output.directEnabled && Lamp.Base > 0.f
                    ? Lamp.FollowBase * Output.directIntensity / Lamp.Base * TitleLightScale : 0.f;
                Emit(*Follower, Intensity);
            }
            Lamp.UpdateVisuals(Output.lensLevel, bPortalSeen);
        }
    }

    UpdateWaterRipples(DeltaSeconds);
    LightGate = TitleLightGate::Build(GateFrame, GateRooms);
    if (auto* Tone = AmbientTone.Get()) FrontRoomsAmbientToneMaterial::UpdateTitle(*Tone, LightGate);
    if (auto* World = Runtime.Get()) World->SetTitleRoomToneMask(LightGate);
    PairStrip.Begin();
    const auto Shape = [this](ULocalLightComponent* Light)
    {
        if (!Light) return;
        FrontRoomsTitleLightMaterial::Update(*Light, LightGate);
        if (const auto* Spot = Cast<USpotLightComponent>(Light)) PairStrip.Add(*Spot, LampIntensity(*Spot), PairStrip.Num());
    };
    for (FRoom& Room : Rooms)
    {
        for (auto& Entry : Room.Lights) Shape(Entry.Get());
        for (auto& Entry : Room.Art.Lights) Shape(Entry.Get());
    }
    if (auto* Tone = AmbientTone.Get()) PairStrip.End(*Tone);
    TitleAir.BeginFrame(LightGate);
    for (int32 Index = 0; LightGate.gate && Index < LightGate.count; ++Index)
    {
        const int32 Sequence = LightGate.rooms[Index].sequence;
        const auto Found = std::find_if(Rooms.begin(), Rooms.end(), [Sequence](const FRoom& Room) { return Room.Sequence == Sequence; });
        if (Found == Rooms.end()) continue;
        const FRoom& Room = *Found;
        for (int32 Channel = 0; Channel < Room.Lights.Num(); ++Channel)
            if (auto* Light = Room.Lights[Channel].Get())
            {
                auto* Lens = Room.Fixtures.IsValidIndex(Channel) ? Room.Fixtures[Channel].Lens.Get() : nullptr;
                auto* NorthLens = Room.NorthFixtures.IsValidIndex(Channel) ? Room.NorthFixtures[Channel].Lens.Get() : nullptr;
                TitleAir.AddLamp(*this, Light, Lens, Lens != nullptr, LampIntensity(*Light) / TitleLightScale, NorthLens);
            }
        for (const auto& Entry : Room.Art.Lights)
            if (auto* Light = Entry.Get())
            {
                const auto* Lamp = Room.Art.Lamps.FindByPredicate([Light](const auto& Item) { return Item.Direct.Get() == Light; });
                TitleAir.AddLamp(*this, Light, Lamp ? Lamp->Lens.Get() : nullptr, false, LampIntensity(*Light) / TitleLightScale,
                    Lamp && Lamp->bSquarePair ? Lamp->Second.Get() : nullptr);
            }
    }
    auto* MapWorld = Runtime.Get();
    if (MapWorld) MapWorld->SetTitleAirFrame(TitleAir.Frame());
    TitleAir.FinishFrame(*GetRootComponent(), FixtureEye, MapWorld != nullptr);
    UFrontRoomsEnvironmentAudioSubsystem::Submit(*this, MakeArrayView(Fixtures));
}

void AFrontRoomsTitleCamera::UpdateWaterRipples(float DeltaSeconds)
{
    bool bHasVisibleWater = false;
    for (const FRoom& Room : Rooms)
        bHasVisibleWater |= Room.Art.HasVisibleWater();
    if (!bHasVisibleWater) return;

    const auto* Motion = IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Phone.CameraMotion"));
    if ((!Motion || Motion->GetFloat() > 0.f) && FMath::IsFinite(DeltaSeconds))
        TitleWaterSeconds += FMath::Max(0.f, DeltaSeconds);
    for (const FRoom& Room : Rooms)
        if (Room.Art.HasVisibleWater()) Room.Art.SetWaterRippleClock(static_cast<float>(TitleWaterSeconds));
}

void AFrontRoomsTitleCamera::FinishTitle(AFrontRoomsProceduralWorld& World)
{
    FR_STREAM_TIMER(FinishTitle);
    const auto Handoff = Stream.BeginPlay();
    if (!Handoff) return;
    LogoAtHandoff = Stream.LogoOpacity();
    LogoExitAt = FPlatformTime::Seconds();
    Warmup.Tick(0.f, false, false, false, false, true);
    ApplyCurtainAudio(1.f);
    Runtime = &World;
    Terminal = Handoff->terminal;
    constexpr double FacadeHalfWidth = 762.0;
    const double SideWidth = FacadeHalfWidth - FFrontRoomsOpeningEntrance::Width * 0.5;
    for (size_t Index = 0; Index < Rooms.size(); ++Index)
    {
        if (Stream.Rooms()[Index].sequence != Terminal) continue;
        FRoom& Room = Rooms[Index];
        if (Stream.Rooms()[Index].family != Room.Family || (Terminal == RetryRoom && Vignettes))
            ApplyVignette(Room, Stream.Rooms()[Index]);
        Room.AuthoredDoor.Destroy();
        Room.Door.Destroy(*this);
        Room.bDoorBuilt = false;
        for (int32 Side = 0; Side < 2; ++Side)
        {
            if (auto* Part = Room.Returns[Side].Get())
            {
                Part->SetRelativeScale3D(FVector(4, SideWidth, Height) / M);
                const double East = (FFrontRoomsOpeningEntrance::Width * 0.5 + SideWidth * 0.5) * (Side == 0 ? -1 : 1);
                Part->SetRelativeLocation(FVector(RoomLengthCm, East, Height * 0.5));
            }
        }
    }
    HandoffFrame = GFrameCounter;
    UpdateRooms(0.0f);
}

void AFrontRoomsTitleCamera::Tick(float DeltaSeconds)
{
    Super::Tick(DeltaSeconds);
    if (!bInitialized) return;
    TickWarmup(DeltaSeconds);
    if (bCrawlBeforeHandoff && Warmup.TitleRunning()) Stream.Tick(DeltaSeconds);
    if (!Stream.InPlay())
    {
        Camera->SetRelativeLocation(FVector(Stream.Camera() * M, CenterEast, EyeHeight));
        FrontRoomsGrade::Write(Camera->PostProcessSettings, TitleLook(Stream.Rooms(), Stream.Camera()));
    }
    else if (auto* World = Runtime.Get())
    {
        const APlayerController* Player = Viewer.Get();
        if (Player && Player->GetPawn())
            Stream.TickRetainedRooms(Player->GetPawn()->GetActorLocation().X / M, DeltaSeconds);
        if (World->GetOpeningFloor() > 1)
        {
            Destroy();
            return;
        }
        using frontrooms::title_start_strip::Event;
        const Event Phase = StartStripRetirement.Tick(World->IsEntranceSealed(), DeltaSeconds,
            [this] { return DisposeOneRetainedRoom(); }, [World] { return World->IsTitleStartAreaBuilt(); });
        if (Phase == Event::FadeStarted) CaptureRetiringLights();
        if (Phase == Event::ReturnArea)
        {
            World->ReturnTitleStartArea();
            Destroy();
            return;
        }
        if (GetLogoOpacity() <= 0.0f && Overlay)
        {
            Overlay->RemoveFromParent();
            Overlay = nullptr;
        }
    }
    UpdateRooms(DeltaSeconds);
}

void AFrontRoomsTitleCamera::EndPlay(const EEndPlayReason::Type Reason)
{
    for (auto& Room : Rooms) Room.WallFixtures.Reset();
    if (auto* World = Runtime.Get())
    {
        World->SetTitleRoomToneMask({});
        World->SetTitleAirFrame(nullptr);
    }
    TitleAir.Reset(*this);
    DiscardWarmupSlot();
    ApplyCurtainAudio(1.f);
    UFrontRoomsEnvironmentAudioSubsystem::Forget(*this);
    if (Overlay) Overlay->RemoveFromParent();
    Overlay = nullptr;
    Super::EndPlay(Reason);
}

AFrontRoomsCampaignMode::AFrontRoomsCampaignMode()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = true;
    PrimaryActorTick.bTickEvenWhenPaused = true; // Coming back to the window hands the open pause menu its keys again.
    PlayerControllerClass = AFrontRoomsCampaignController::StaticClass();
    bStartPlayersAsSpectators = true;
}

void AFrontRoomsCampaignMode::InitGame(const FString& MapName, const FString& Options, FString& ErrorMessage)
{
    Super::InitGame(MapName, Options, ErrorMessage);
    LoadCameraMotionPreference();
    FrontRoomsTouchDisplay::LoadControlPreferences();
    FrontRoomsSoundSettings::Load();
    int32 Parsed = 0;
    bHasFixedSeed = LexTryParseString(Parsed, *UGameplayStatics::ParseOption(Options, TEXT("Seed")));
    bRetryAfterStartup = UGameplayStatics::HasOption(Options, TEXT("Retry"));
}

void AFrontRoomsCampaignMode::StartPlay()
{
    FActorSpawnParameters Params;
    Params.ObjectFlags |= RF_Transient;
    Title = GetWorld()->SpawnActor<AFrontRoomsTitleCamera>(Params);
    if (!bHasFixedSeed) PreviewSeed = FMath::RandRange(1, MAX_int32 - 1);
    if (Title) Title->ConfigureWarmup(PreviewSeed, bRetryAfterStartup);
    if (Title && !Title->InitializeStream())
    {
        Title->Destroy();
        Title = nullptr;
        UE_LOG(LogTemp, Error, TEXT("FrontRooms Today title could not resolve its authored room assets."));
    }
    Super::StartPlay();
    if (Title)
        if (APlayerController* Player = GetWorld()->GetFirstPlayerController()) Title->ShowOn(*Player);
}

void AFrontRoomsCampaignMode::HandleStartingNewPlayer_Implementation(APlayerController* NewPlayer)
{
    if (!bStarted)
    {
        if (Title && NewPlayer) Title->ShowOn(*NewPlayer);
        if (bRetryAfterStartup && NewPlayer)
            GetWorld()->GetTimerManager().SetTimerForNextTick(FTimerDelegate::CreateWeakLambda(this,
                [this, WeakPlayer = TWeakObjectPtr<APlayerController>(NewPlayer)]
                {
                    if (WeakPlayer.IsValid()) StartFromTitle(*WeakPlayer);
                }));
        return;
    }
    if (NewPlayer) RestartPlayer(NewPlayer);
}

bool AFrontRoomsCampaignMode::StartFromTitle(APlayerController& Player)
{
    if (bStarted || !IsValid(Title) || !Title->CanAcceptStart()) return false;
    PendingHandoff = Title->FindHandoff();
    if (!PendingHandoff) return false;
    FR_STREAM_TIMER(StartFromTitle);
    FFrontRoomsStreamSteps Steps("StartTakeSlot");
    Title->StopWarmupForStart();
    if (auto* Prepared = Title->TakeWarmupSlot(*PendingHandoff)) AdoptPreparedTitleWorld(*Prepared);
    Steps.Next("StartWorld");
    if (!EnsureRuntimeWorld())
    {
        DiscardUnstartedRuntime();
        PendingHandoff.reset();
        return false;
    }

    AFrontRoomsProceduralWorld& Runtime = *GetRuntimeWorld();
    const FVector Start = Runtime.GetPreviewSpawnWorldLocation();
    const FTransform Pose(Runtime.GetActorRotation(), Start);
    Steps.Next("StartPlayer");
    // PIE can inject a PlayerStartPIE at the editor camera. The playing camera
    // instead belongs at the precise crawl position the player just saw.
    RestartPlayerAtTransform(&Player, Pose);
    auto* Pawn = Cast<AFrontRoomsProceduralPreviewCharacter>(Player.GetPawn());
    if (!Pawn)
    {
        UE_LOG(LogTemp, Error, TEXT("FrontRooms title handoff could not spawn the player at %s."), *Start.ToString());
        return false;
    }
    if (!Pawn->GetActorLocation().Equals(Start, 0.1))
        Pawn->SetActorLocation(Start, false, nullptr, ETeleportType::TeleportPhysics);
    Steps.Next("StartTitleParts");
    Runtime.RefreshStationPaperDateStamp(FDateTime::Now());
    Title->FinishTitle(Runtime);
    PendingHandoff.reset();
    bStarted = true;
    LoadPlayerPreferences();
    Player.SetViewTarget(Pawn);
    UE_LOG(LogTemp, Display, TEXT("FrontRooms title handoff: seed %d, expected %s, control at %s."),
        PreviewSeed, *Start.ToString(), *Pawn->GetActorLocation().ToString());
    return true;
}

void AFrontRoomsCampaignMode::ConfigureRuntimeWorld(AFrontRoomsProceduralWorld& World)
{
    World.ChunkRadius = 2;
    if (PendingHandoff && Title)
        World.ConfigureTitleHandoff(Title->GetCrawlEye(), PendingHandoff->doorLine * M, PendingHandoff->rearLine * M);
}
