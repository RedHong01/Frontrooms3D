#include "FrontRoomsStreamedWindow.h"
#include "FrontRoomsSurfaceBinding.h"

#include "FrontRoomsAudioBridge.h"
#include "FrontRoomsProceduralWorld.h"
#include "FrontRoomsWindowFrameFallback.h"

#include "Async/Async.h"
#include "Components/BoxComponent.h"
#include "Components/SceneComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Materials/MaterialInterface.h"
#include "UObject/ConstructorHelpers.h"
#include "UObject/Package.h"

namespace
{
    using frontrooms::migration::WindowUnits;

    constexpr float Cm = 100.f;
    constexpr float RiseDuration = .70f;
    constexpr float RiseDelay = .06f;
    constexpr float SashTravel = 166.f;

    void ConfigureWindowCollision(UBoxComponent& Box)
    {
        Box.SetCollisionProfileName(TEXT("BlockAllDynamic"));
        Box.SetGenerateOverlapEvents(false);
    }

    void ConfigureWindowMesh(UStaticMeshComponent& Mesh)
    {
        Mesh.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        Mesh.SetGenerateOverlapEvents(false);
        Mesh.SetCanEverAffectNavigation(false);
    }
}

FVector FFrontRoomsWindowVault::FeetAt(float ElapsedSeconds) const
{
    const auto Pose = frontrooms::migration::SampleWindowVault(ElapsedSeconds);
    return FMath::Lerp(Start, End, Pose.blend) + Up * (Pose.lift * Cm);
}

float FFrontRoomsWindowVault::EyeDropCm(float ElapsedSeconds) const
{
    return frontrooms::migration::SampleWindowVault(ElapsedSeconds).duck * Cm;
}

AFrontRoomsStreamedWindow::AFrontRoomsStreamedWindow()
{
    PrimaryActorTick.bCanEverTick = true;
    PrimaryActorTick.bStartWithTickEnabled = false;

    USceneComponent* Root = CreateDefaultSubobject<USceneComponent>(TEXT("OpeningCenter"));
    SetRootComponent(Root);
    FrameMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("AuthoredWindowFrame"));
    FrameMesh->SetupAttachment(Root);
    ConfigureWindowMesh(*FrameMesh);

    PaneCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("GlassPaneCollision"));
    PaneCollision->SetupAttachment(Root);
    PaneCollision->SetRelativeLocation(FVector(0.f, 0.f, WindowUnits::PaneCenterHeight * Cm));
    PaneCollision->InitBoxExtent(FVector(WindowUnits::PaneDepth, WindowUnits::Width,
        WindowUnits::Top - WindowUnits::Sill) * (Cm * .5f));
    ConfigureWindowCollision(*PaneCollision);

    LatchCollision = CreateDefaultSubobject<UBoxComponent>(TEXT("SashLatchCollision"));
    LatchCollision->SetupAttachment(Root);
    LatchCollision->SetRelativeLocation(FVector(0.f, 0.f, WindowUnits::PaneCenterHeight * Cm));
    LatchCollision->InitBoxExtent(FVector(WindowUnits::LatchDepth, WindowUnits::LatchWidth,
        WindowUnits::LatchHeight) * (Cm * .5f));
    ConfigureWindowCollision(*LatchCollision);
    LatchCollision->SetCollisionEnabled(ECollisionEnabled::NoCollision);

    GlassMesh = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("GlassSlab"));
    GlassMesh->SetupAttachment(Root);
    GlassMesh->SetRelativeLocation(PaneCollision->GetRelativeLocation());
    GlassMesh->SetRelativeScale3D(FVector(WindowUnits::SlabDepth, WindowUnits::SlabWidth, WindowUnits::SlabHeight));
    GlassMesh->SetCastShadow(false);
    ConfigureWindowMesh(*GlassMesh);

    FractureFins = CreateDefaultSubobject<UStaticMeshComponent>(TEXT("FirstCrackFins"));
    FractureFins->SetupAttachment(Root);
    FractureFins->SetRelativeLocation(PaneCollision->GetRelativeLocation());
    FractureFins->SetCastShadow(false);
    FractureFins->SetVisibility(false);
    ConfigureWindowMesh(*FractureFins);

    FoilPivot = CreateDefaultSubobject<USceneComponent>(TEXT("WindowFoilFrame"));
    FoilPivot->SetupAttachment(Root);
    FoilMoving = CreateDefaultSubobject<USceneComponent>(TEXT("WindowFoilPane"));
    FoilMoving->SetupAttachment(FoilPivot);
    FoilTape = CreateDefaultSubobject<USceneComponent>(TEXT("WindowFoilTape"));
    FoilTape->SetupAttachment(FoilMoving);

    SashStack = CreateDefaultSubobject<USceneComponent>(TEXT("Sashes"));
    SashStack->SetupAttachment(Root);
    LowerSash = CreateDefaultSubobject<USceneComponent>(TEXT("RoomSash"));
    LowerSash->SetupAttachment(SashStack);
    UpperSash = CreateDefaultSubobject<USceneComponent>(TEXT("HallSash"));
    UpperSash->SetupAttachment(SashStack);

    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Wood(
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_WindowFrame_Wood/Kit_WindowFrame_Wood_Kit_WindowFrame_Wood_LOD0.Kit_WindowFrame_Wood_Kit_WindowFrame_Wood_LOD0"));
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Steel(
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_WindowFrame_Steel/Kit_WindowFrame_Steel_Kit_WindowFrame_Steel_LOD0.Kit_WindowFrame_Steel_Kit_WindowFrame_Steel_LOD0"));
    static const ConstructorHelpers::FObjectFinder<UStaticMesh> Box(TEXT("/Engine/BasicShapes/Cube.Cube"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> Glass(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Glass_Window.M_Glass_Window"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> WoodSash(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_WoodWalnut.M_Prop_WoodWalnut"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> SteelSash(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_SteelBrown.M_Prop_SteelBrown"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> BrassSash(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_Brass.M_Prop_Brass"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> SatinBrassSash(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_BrassSatin.M_Prop_BrassSatin"));
    static const ConstructorHelpers::FObjectFinder<UMaterialInterface> FractureEdge(
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Glass_Edge.M_Glass_Edge"));
    GlassEdge = FractureEdge.Object;
    WoodFrame = Wood.Object;
    SteelFrame = Steel.Object;
    Cube = Box.Object;
    GlassSurface = Glass.Object;
    Walnut = WoodSash.Object;
    BrownSteel = SteelSash.Object;
    Brass = BrassSash.Object;
    SatinBrass = SatinBrassSash.Object;
}

FFrontRoomsWindowRest AFrontRoomsStreamedWindow::InitialRest(int32 Seed, const FFrontRoomsDoorEdgeKey& Key)
{
    const frontrooms::migration::GridCoord A{Key.Cell.X, Key.Cell.Y};
    const frontrooms::migration::GridCoord B{A.x + (Key.bNorth ? 0 : 1), A.y + (Key.bNorth ? 1 : 0)};
    return frontrooms::migration::InitialWindowRest(Seed, A, B);
}

void AFrontRoomsStreamedWindow::InitializeWindow(FFrontRoomsDoorEdgeKey Key, FFrontRoomsWindowRest WindowRest,
    bool bRoomOnPositiveSide, bool bOffice, bool bSashPry, bool bFoiled)
{
    // A streamed actor is initialized once. Persisted panes retain their last
    // crack stage even when an individual frame summed slightly short of it.
    EdgeKey = Key;
    Rest = WindowRest;
    if (Rest.stage == 1) Rest.paneHold = FMath::Max(Rest.paneHold, WindowUnits::Crack1);
    if (Rest.stage == 2) Rest.paneHold = FMath::Max(Rest.paneHold, WindowUnits::Crack2);
    bSashPryEnabled = bSashPry;
    bFoiledWindow = bFoiled;

    const float RoomFace = bRoomOnPositiveSide ? 0.f : 180.f;
    FoilPivot->SetRelativeRotation(FRotator(0.f, RoomFace, 0.f));
    UStaticMesh* AuthoredFrame = bOffice ? SteelFrame.Get() : WoodFrame.Get();
    // Unity replaces the rubber gasket if the project has registered a putty surface.
    UMaterialInterface* Putty = bOffice ? nullptr : LoadObject<UMaterialInterface>(nullptr,
        TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_Putty.M_Prop_Putty"), nullptr, LOAD_NoWarn);
    UStaticMesh* Frame = AuthoredFrame;
    if (!Frame)
    {
        static TWeakObjectPtr<UStaticMesh> WalnutFallback, SteelFallback;
        auto& Cached = bOffice ? SteelFallback : WalnutFallback;
        if (!Cached.IsValid())
        {
            UMaterialInterface* Gasket = Putty ? Putty : LoadObject<UMaterialInterface>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_Rubber.M_Prop_Rubber"), nullptr, LOAD_NoWarn);
            Cached = BuildFrontRoomsWindowFrameFallback(GetTransientPackage(), bOffice,
                bOffice ? BrownSteel.Get() : Walnut.Get(), Gasket);
        }
        Frame = Cached.Get();
    }
    FrameMesh->SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Frame));
    FrameMesh->SetRelativeRotation(FRotator(0.f, RoomFace, 0.f));
    if (AuthoredFrame && Putty)
    {
        const TArray<FStaticMaterial>& Slots = AuthoredFrame->GetStaticMaterials();
        const FName Rubber(TEXT("Prop_Rubber"));
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
            if (Slots[Index].MaterialSlotName == Rubber || Slots[Index].ImportedMaterialSlotName == Rubber)
                FrameMesh->SetMaterial(Index, FrontRoomsSurfaceBinding::PrepareForDraw(Putty));
    }

    GlassMesh->SetStaticMesh(Cube);
    if (GlassSurface) GlassMesh->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(GlassSurface));
    if (bSashPryEnabled && Cube)
        BuildSashes(bOffice ? BrownSteel : Walnut, bOffice ? SatinBrass : Brass, bRoomOnPositiveSide);

    if (bFoiledWindow) BuildFoilLook(bRoomOnPositiveSide);
    ApplyCollision();
    if (Rest.IsOpen())
    {
        DropSashParts(false, !Rest.pried);
        SetFoilHardwareRest(false);
        OpenVisuals(false);
    }
    else ApplySashStrain();
    if (Rest.stage > 0 && !Rest.pried) RequestFracture();
}

bool AFrontRoomsStreamedWindow::HasAuthoredFrame() const
{
    UStaticMesh* Displayed = FrameMesh ? FrameMesh->GetStaticMesh() : nullptr;
    return Displayed && (Displayed == WoodFrame.Get() || Displayed == SteelFrame.Get());
}

FVector AFrontRoomsStreamedWindow::OpeningCenterWorld() const
{
    return GetActorTransform().TransformPosition(PaneCollision->GetRelativeLocation());
}

FVector AFrontRoomsStreamedWindow::GlassImpactWorld() const
{
    return GetActorTransform().TransformPosition(FVector(0.f, Rest.impactAcross * Cm, Rest.impactUp * Cm));
}

EFrontRoomsWindowTarget AFrontRoomsStreamedWindow::AimTarget(const UPrimitiveComponent* Hit) const
{
    if (!Hit || Rest.IsOpen()) return EFrontRoomsWindowTarget::None;
    if (Hit == PaneCollision.Get()) return EFrontRoomsWindowTarget::Pane;
    if (Hit == LatchCollision.Get() && bSashPryEnabled)
        return bFoiledWindow ? EFrontRoomsWindowTarget::FoiledLatch : EFrontRoomsWindowTarget::Latch;
    return EFrontRoomsWindowTarget::None;
}

bool AFrontRoomsStreamedWindow::BeginInteraction(EFrontRoomsWindowTarget Target, FVector WorldHit, FVector Eye,
    FVector Strike)
{
    if (Target == EFrontRoomsWindowTarget::None || Rest.IsOpen()) return false;
    if (Target != EFrontRoomsWindowTarget::Pane && !bSashPryEnabled) return false;
    if (TargetHeld == Target) return true;
    TargetHeld = Target;
    if (Target == EFrontRoomsWindowTarget::Pane)
    {
        const FTransform& Root = GetActorTransform();
        const FVector LocalHit = Root.InverseTransformPosition(WorldHit);
        const FVector LocalEye = Root.InverseTransformPosition(Eye);
        frontrooms::migration::BeginWindowStrike(Rest, LocalHit.Y / Cm, LocalHit.Z / Cm, LocalEye.X / Cm);
        StrikeDirection = Strike.GetSafeNormal();
        if (StrikeDirection.IsNearlyZero()) StrikeDirection = GetActorForwardVector() * Rest.strikeSide;
        RequestFracture();
    }
    return true;
}

FFrontRoomsWindowAdvance AFrontRoomsStreamedWindow::AdvanceInteraction(EFrontRoomsWindowTarget Target, float Seconds)
{
    if (TargetHeld != Target) return {};
    const int32 PriorStage = Rest.stage;
    FFrontRoomsWindowAdvance Result = frontrooms::migration::AdvanceWindow(Rest, Target, Seconds, bSashPryEnabled, bFoiledWindow);
    if (Rest.stage != PriorStage) ApplyGlassLook();
    if (Rest.IsOpen())
    {
        ApplyCollision();
        DropSashParts(true, !Rest.pried);
        SetFoilHardwareRest(true);
        if (!Rest.pried)
        {
            bShatteredLive = true;
            BeginShardFlight();
        }
        OpenVisuals(Rest.pried);
        ReleaseInteraction();
    }
    else if (Target != EFrontRoomsWindowTarget::Pane)
    {
        ApplySashStrain();
    }
    return Result;
}

void AFrontRoomsStreamedWindow::ReleaseInteraction()
{
    TargetHeld = EFrontRoomsWindowTarget::None;
}

TOptional<FFrontRoomsWindowVault> AFrontRoomsStreamedWindow::TryStartVault(FVector Feet, FVector Move) const
{
    const FTransform& Root = GetActorTransform();
    const FVector LocalFeet = Root.InverseTransformPosition(Feet);
    const FVector LocalMove = Root.InverseTransformVectorNoScale(Move);
    const auto End = frontrooms::migration::WindowVaultEnd(Rest.IsOpen(), LocalFeet.X >= 0.0,
        LocalFeet.X / Cm, LocalFeet.Y / Cm, LocalMove.X, LocalMove.Y);
    if (!End) return {};
    return FFrontRoomsWindowVault{Feet, Root.TransformPosition(FVector(*End * Cm, 0.0, LocalFeet.Z)),
        GetActorUpVector(), Root.GetLocation()};
}

void AFrontRoomsStreamedWindow::RequestFracture()
{
    const FVector Center = OpeningCenterWorld();
    const float X = FMath::FloorToFloat(Center.Y / 10.0);
    const float Y = FMath::FloorToFloat(Center.Z / 10.0);
    const float Z = FMath::FloorToFloat(Center.X / 10.0);
    const FFrontRoomsWindowFractureInput Input{Rest.seed, FVector2d(Rest.impactAcross, Rest.impactUp),
        Rest.rotation, Rest.strikeSide, X + Y * 57.f + Z * 113.f, X * 7.f + Y * 3.f + Z * 29.f};
    if (PendingFracture && *PendingFracture == Input) return;
    PendingFracture = Input;
    const uint32 Generation = ++FractureGeneration;
    const TWeakObjectPtr<AFrontRoomsStreamedWindow> Window(this);
    Async(EAsyncExecution::ThreadPool, [Window, Input, Generation]
    {
        const auto Result = GenerateFrontRoomsWindowFracture(Input);
        if (!Result) return;
        AsyncTask(ENamedThreads::GameThread, [Window, Result, Generation]
        {
            AFrontRoomsStreamedWindow* Target = Window.Get();
            if (!Target || Target->FractureGeneration != Generation) return;
            if (Target->Rest.pried && Target->RiseSeconds < 0.f) return;
            Target->Fracture = Result;
            Target->FractureFinsAsset = nullptr;
            Target->FracturePaneAsset = nullptr;
            Target->FractureTeethAsset = nullptr;
            if (!Target->Rest.IsOpen() || Target->bShatteredLive) Target->ResetPreparedShards();
            Target->ApplyGlassLook();
            if (!Target->Rest.settledShards.empty()) Target->MergeSettledShards();
        });
    });
}

void AFrontRoomsStreamedWindow::ApplyGlassLook()
{
    if (Rest.pried && RiseSeconds < 0.f)
    {
        GlassMesh->SetVisibility(false);
        FractureFins->SetVisibility(false);
        return;
    }

    if (Rest.stage == 1 && Fracture && !FractureFinsAsset)
        FractureFinsAsset = BuildFrontRoomsGlassStage(this, Fracture->CrackFins, GlassSurface, GlassEdge);
    FractureFins->SetStaticMesh(FractureFinsAsset);
    FractureFins->SetVisibility(Rest.stage == 1 && FractureFinsAsset);

    UStaticMesh* Desired = Cube;
    if (Rest.stage == 2)
    {
        if (Fracture && !FracturePaneAsset)
        {
            if (bFoiledWindow && FoilMaterial)
            {
                auto Posed = Fracture->SeparatedPane;
                AddFrontRoomsGlassFoil(Posed, FoilLayout);
                FracturePaneAsset = BuildFrontRoomsGlassStage(this, Posed, GlassSurface, GlassEdge, FoilMaterial);
            }
            else FracturePaneAsset = BuildFrontRoomsGlassStage(this, Fracture->SeparatedPane, GlassSurface, GlassEdge);
        }
        if (FracturePaneAsset) Desired = FracturePaneAsset;
    }
    if (Rest.stage == 3)
    {
        if (Fracture && !FractureTeethAsset)
        {
            if (bFoiledWindow && FoilMaterial)
            {
                auto Teeth = Fracture->FrameTeeth;
                AddFrontRoomsGlassFoil(Teeth, FoilLayout);
                FractureTeethAsset = BuildFrontRoomsGlassStage(this, Teeth, GlassSurface, GlassEdge, FoilMaterial);
            }
            else FractureTeethAsset = BuildFrontRoomsGlassStage(this, Fracture->FrameTeeth, GlassSurface, GlassEdge);
        }
        Desired = FractureTeethAsset;
    }
    if (GlassMesh->GetStaticMesh() != Desired)
    {
        GlassMesh->EmptyOverrideMaterials();
        GlassMesh->SetStaticMesh(Desired);
        if (Desired == Cube && GlassSurface) GlassMesh->SetMaterial(0, FrontRoomsSurfaceBinding::PrepareForDraw(GlassSurface));
        GlassMesh->SetRelativeScale3D(Desired == Cube
            ? FVector(WindowUnits::SlabDepth, WindowUnits::SlabWidth, WindowUnits::SlabHeight) : FVector::OneVector);
    }
    GlassMesh->SetVisibility(Desired != nullptr);
    FoilTape->SetVisibility(Rest.stage < 2 || (Rest.stage == 2 && !FracturePaneAsset), true);
}

void AFrontRoomsStreamedWindow::ApplyCollision()
{
    const bool bIntact = !Rest.IsOpen();
    PaneCollision->SetCollisionEnabled(bIntact ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
    LatchCollision->SetCollisionEnabled(bIntact && bSashPryEnabled ? ECollisionEnabled::QueryAndPhysics : ECollisionEnabled::NoCollision);
}

UStaticMeshComponent* AFrontRoomsStreamedWindow::AddSashPiece(USceneComponent& Parent, FVector Minimum, FVector Maximum,
    UMaterialInterface* Material)
{
    UStaticMeshComponent* Piece = NewObject<UStaticMeshComponent>(this);
    Piece->SetupAttachment(&Parent);
    Piece->SetStaticMesh(Cube);
    Piece->SetRelativeLocation((Minimum + Maximum) * .5f);
    Piece->SetRelativeScale3D((Maximum - Minimum) / Cm);
    if (Material) Piece->SetMaterial(0, Material);
    ConfigureWindowMesh(*Piece);
    AddInstanceComponent(Piece);
    Piece->RegisterComponent();
    return Piece;
}

void AFrontRoomsStreamedWindow::BuildSashes(UMaterialInterface* Material, UMaterialInterface* Hardware,
    bool bRoomOnPositiveSide)
{
    // The source generates these members in FrontRoomsWindowSash; the portal
    // remains clear outside their exact section and the frames stay render-only.
    SashStack->SetRelativeRotation(FRotator(0.f, bRoomOnPositiveSide ? 0.f : 180.f, 0.f));
    constexpr double Stop = 68.35, Rail = 63.85, Sill = 36.65, Head = 198.35;
    constexpr double MeetLow = 116.0, MeetHigh = 119.55;
    for (const double Side : {-1.0, 1.0})
    {
        const double Low = Side < 0.0 ? -Stop : Rail;
        const double High = Side < 0.0 ? -Rail : Stop;
        AddSashPiece(*LowerSash, FVector(-1.05, Low, Sill), FVector(2.05, High, MeetHigh), Material);
        AddSashPiece(*UpperSash, FVector(-2.05, Low, MeetLow), FVector(1.05, High, Head), Material);
    }
    AddSashPiece(*LowerSash, FVector(-1.05, -Rail, Sill), FVector(2.05, Rail, 43.65), Material);
    AddSashPiece(*UpperSash, FVector(-2.05, -Rail, 193.85), FVector(1.05, Rail, Head), Material);
    LowerMeetingRail = AddSashPiece(*LowerSash, FVector(.05, -Rail, MeetLow), FVector(2.05, Rail, MeetHigh), Material);
    UpperMeetingRail = AddSashPiece(*UpperSash, FVector(-2.05, -Rail, MeetLow), FVector(-.05, Rail, MeetHigh), Material);
    AddSashPiece(*LowerSash, FVector(.1, -4.0, MeetHigh), FVector(2.9, 4.0, 121.5), Hardware);
    SashKeeper = AddSashPiece(*UpperSash, FVector(-2.5, -3.8, MeetHigh), FVector(-.1, 3.8, 121.05), Hardware);
}

void AFrontRoomsStreamedWindow::BuildFoilLook(bool bRoomOnPositiveSide)
{
    if (!Cube) return;
    FoilPivot->SetRelativeRotation(FRotator(0.f, bRoomOnPositiveSide ? 0.f : 180.f, 0.f));
    const auto LoadedMaterial = [](const TCHAR* Name)
    {
        const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), Name, Name);
        return LoadObject<UMaterialInterface>(nullptr, *Path, nullptr, LOAD_NoWarn);
    };
    UMaterialInterface* Tape = LoadedMaterial(TEXT("Prop_Aluminium"));
    FoilMaterial = Tape;
    UMaterialInterface* Plastic = LoadedMaterial(TEXT("Prop_PlasticPutty"));
    UMaterialInterface* Terminal = LoadedMaterial(TEXT("Prop_ChromeSatin"));

    // FrontRoomsWindowFoil: a 3/8-inch tape loop, one inch inside each lite,
    // on the room-side face, with the alarm terminal on the surrounding frame.
    constexpr double Width = .9525, Margin = 2.54, TapeDepth = .02;
    constexpr double ContactY = 112.5, StopMid = 69.15, StopFace = 2.2;
    const uint64 Edge = (uint64(uint32(EdgeKey.Cell.X)) << 33) |
        (uint64(uint32(EdgeKey.Cell.Y) & 0x7fffffffu) << 1) | uint64(!EdgeKey.bNorth);
    uint64 Mix = Edge * 0x9E3779B97F4A7C15ull + 31ull * 0xBF58476D1CE4E5B9ull;
    Mix = (Mix ^ (Mix >> 31)) * 0x94D049BB133111EBull;
    Mix ^= Mix >> 29;
    const double Side = (Mix >> 40) < (1ull << 23) ? -1.0 : 1.0;
    FoilLayout = {bSashPryEnabled, bRoomOnPositiveSide ? 1.f : -1.f, static_cast<float>(bRoomOnPositiveSide ? Side : -Side)};

    const auto Box = [this](USceneComponent& Parent, FVector Center, FVector Size, UMaterialInterface* Material)
    {
        const FVector Half = Size * .5;
        AddSashPiece(Parent, Center - Half, Center + Half, Material);
    };
    const auto Loop = [&](double Depth, double HalfWidth, double Bottom, double Head)
    {
        for (const double EdgeSide : {-1.0, 1.0})
            Box(*FoilTape, FVector(Depth, EdgeSide * (HalfWidth - Width * .5), (Bottom + Head) * .5),
                FVector(TapeDepth, Width, Head - Bottom), Tape);
        Box(*FoilTape, FVector(Depth, 0.0, Bottom + Width * .5), FVector(TapeDepth, 2.0 * (HalfWidth - Width), Width), Tape);
        Box(*FoilTape, FVector(Depth, 0.0, Head - Width * .5), FVector(TapeDepth, 2.0 * (HalfWidth - Width), Width), Tape);
    };

    if (bSashPryEnabled)
    {
        if (!Rest.IsOpen())
        {
            Loop(.31, 63.85 - Margin, 43.65 + Margin, 116.0 - Margin);
            Loop(.31, 63.85 - Margin, 119.55 + Margin, 193.85 - Margin);
        }
        Box(*FoilPivot, FVector(StopFace + .55, Side * StopMid, ContactY), FVector(1.1, 1.27, 4.4), Plastic);
    }
    else
    {
        if (!Rest.IsOpen())
        {
            Loop(.31, 68.35 - Margin, 36.65 + Margin, 198.35 - Margin);
        }
        Box(*FoilPivot, FVector(StopFace + .4, Side * StopMid, ContactY), FVector(.8, 1.27, 2.6), Plastic);
    }
    for (const double TerminalSide : {-1.0, 1.0})
        Box(*FoilPivot, FVector(StopFace + 1.1, Side * StopMid, ContactY + TerminalSide * .65),
            FVector(.15, .34, .34), Terminal);
    BuildFoilHardware(static_cast<float>(Side), Plastic, Terminal);
}

void AFrontRoomsStreamedWindow::ApplySashStrain()
{
    if (!bSashPryEnabled || !SashKeeper) return;
    const float Strain = FMath::Clamp(Rest.latchHold / WindowUnits::PryHold, 0.f, 1.f);
    LowerSash->SetRelativeLocation(FVector(0.f, 0.f, .4f * FMath::SmoothStep(0.f, 1.f, Strain)));
    SashKeeper->SetRelativeRotation(FRotator(7.f * FMath::SmoothStep(.35f, 1.f, Strain), 0.f, 0.f));
    TickFoilHardware(0.f, 0.f);
}

void AFrontRoomsStreamedWindow::OpenVisuals(bool bAnimatePry)
{
    if (bAnimatePry && bSashPryEnabled)
    {
        RiseSeconds = 0.f;
        SetActorTickEnabled(true);
        return;
    }
    if (Rest.pried)
    {
        FoilMoving->SetVisibility(false, true);
        SashStack->SetVisibility(false, true);
        GlassMesh->SetVisibility(false);
        FractureFins->SetVisibility(false);
    }
    else
    {
        ApplyGlassLook();
    }
}

void AFrontRoomsStreamedWindow::EmitHardwareCue(EHardwareCue Cue, FVector At)
{
    if (const auto* Map = Cast<AFrontRoomsProceduralWorld>(GetOwner()); Map && Map->IsRelayCaught()) return;
    const TCHAR* Event = nullptr;
    switch (Cue)
    {
    case EHardwareCue::FoilBlock:
        Event = TEXT("event:/Mechanism/Window/FoilBlock");
        break;
    case EHardwareCue::FoilMagnet:
        Event = TEXT("event:/Mechanism/Window/FoilMagnet");
        break;
    case EHardwareCue::SashRailLand:
        Event = TEXT("event:/Mechanism/Window/SashRailLand");
        break;
    }
    FrontRoomsAudioBridge::EmitAt(GetWorld(), Event, At);
    OnHardwareCue.Broadcast(Cue, At);
}

void AFrontRoomsStreamedWindow::Tick(float Seconds)
{
    Super::Tick(Seconds);
    const bool bShardsBusy = TickShards(Seconds);
    const bool bHardwareBusy = TickSashParts(Seconds);
    if (RiseSeconds < 0.f)
    {
        const bool bFoilBusy = TickFoilHardware(Seconds, 0.f);
        if (!bShardsBusy && !bHardwareBusy && !bFoilBusy) SetActorTickEnabled(false);
        return;
    }
    RiseSeconds += Seconds;
    const float Time = FMath::Clamp((RiseSeconds - RiseDelay) / RiseDuration, 0.f, 1.f);
    const float Left = 1.f - Time;
    const float Lift = SashTravel * (1.f - Left * Left * Left);
    SashStack->SetRelativeLocation(FVector(0.f, 0.f, Lift));
    GlassMesh->SetRelativeLocation(PaneCollision->GetRelativeLocation() + FVector(0.f, 0.f, Lift));
    FractureFins->SetRelativeLocation(GlassMesh->GetRelativeLocation());
    FoilMoving->SetRelativeLocation(FVector(0.f, 0.f, Lift));
    const bool bFoilBusy = TickFoilHardware(Seconds, Lift);
    if (Time < 1.f) return;
    OpenVisuals(false);
    RiseSeconds = -1.f;
    if (!bShardsBusy && !bHardwareBusy && !bFoilBusy) SetActorTickEnabled(false);
}
