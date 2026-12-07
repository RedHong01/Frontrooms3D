#include "FrontRoomsOfficeTerminal.h"

#include "Camera/CameraActor.h"
#include "Camera/CameraComponent.h"
#include "Components/InputComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Components/WidgetComponent.h"
#include "ConvexVolume.h"
#include "Engine/Texture2D.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "FrontRoomsPlayerPhone.h"
#include "FrontRoomsPhoneText.h"
#include "GameFramework/Pawn.h"
#include "GameFramework/PlayerController.h"
#include "InputCoreTypes.h"
#include "Math/RotationMatrix.h"
#include "Rendering/DrawElements.h"
#include "Misc/App.h"

namespace
{
    using namespace frontrooms::migration::terminal;
    constexpr double PictureWidth = 27.6, PictureHeight = 20.7;
    constexpr double ReadDistance = 25.1, ReadReach = 240., ReaderFill = .70;
    constexpr double ActiveRadius = 800., ActiveSlack = 50.;
    constexpr int32 TellWidth = 90, TellHeight = 50;
    const FName ScreenSocket(TEXT("screen"));

    bool Held(const APlayerController& Controller, const FKey& A, const FKey& B)
    {
        return Controller.IsInputKeyDown(A) || Controller.IsInputKeyDown(B);
    }

    Input ReadKeys(const APlayerController& Controller)
    {
        Input Keys;
        const float StickY = Controller.GetInputAnalogKeyState(EKeys::Gamepad_LeftY);
        const float StickX = Controller.GetInputAnalogKeyState(EKeys::Gamepad_LeftX);
        Keys.move = int(Held(Controller, EKeys::Down, EKeys::S) || Controller.IsInputKeyDown(EKeys::Gamepad_DPad_Down) || StickY < -.5f) -
            int(Held(Controller, EKeys::Up, EKeys::W) || Controller.IsInputKeyDown(EKeys::Gamepad_DPad_Up) || StickY > .5f);
        Keys.side = int(Held(Controller, EKeys::Right, EKeys::D) || Controller.IsInputKeyDown(EKeys::Gamepad_DPad_Right) || StickX > .5f) -
            int(Held(Controller, EKeys::Left, EKeys::A) || Controller.IsInputKeyDown(EKeys::Gamepad_DPad_Left) || StickX < -.5f);
        Keys.page = int(Held(Controller, EKeys::PageDown, EKeys::Gamepad_RightShoulder)) -
            int(Held(Controller, EKeys::PageUp, EKeys::Gamepad_LeftShoulder));
        Keys.jump = int(Controller.IsInputKeyDown(EKeys::End)) - int(Controller.IsInputKeyDown(EKeys::Home));
        Keys.select = Held(Controller, EKeys::Enter, EKeys::SpaceBar) || Controller.IsInputKeyDown(EKeys::Gamepad_FaceButton_Bottom);
        Keys.cancel = Held(Controller, EKeys::Escape, EKeys::BackSpace) || Controller.IsInputKeyDown(EKeys::Gamepad_FaceButton_Right);
        Keys.exit = Held(Controller, EKeys::F3, EKeys::E) || Controller.IsInputKeyDown(EKeys::Gamepad_Special_Right);
        Keys.help = Held(Controller, EKeys::F1, EKeys::Gamepad_FaceButton_Left);
        return Keys;
    }
}

void UFrontRoomsTerminalFaceWidget::Present(TConstArrayView<FColor> Pixels)
{
    constexpr int32 Width = FFrontRoomsOfficeTerminalProgram::Width, Height = FFrontRoomsOfficeTerminalProgram::Height;
    if (Pixels.Num() != Width * Height || !FApp::CanEverRender()) return;
    if (!Texture)
    {
        const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor));
        Texture = UTexture2D::CreateTransient(Width, Height, PF_B8G8R8A8, NAME_None, Bytes);
        if (!Texture) return;
        Texture->Filter = TF_Nearest;
        Texture->SRGB = true;
        Texture->UpdateResource();
        Brush.DrawAs = ESlateBrushDrawType::Image;
        Brush.SetResourceObject(Texture);
    }
    else
    {
        auto* Copy = new TArray<FColor>(Pixels);
        auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Width, Height);
        Texture->UpdateTextureRegions(0, 1, Region, Width * sizeof(FColor), sizeof(FColor),
            reinterpret_cast<uint8*>(Copy->GetData()), [Copy](uint8*, const FUpdateTextureRegion2D* Used)
            {
                delete Copy;
                delete Used;
            });
    }
    InvalidateLayoutAndVolatility();
}

void UFrontRoomsTerminalFaceWidget::PresentTell()
{
    static TWeakObjectPtr<UTexture2D> SharedTell;
    Texture = SharedTell.Get();
    if (!Texture)
    {
        TArray<FColor> Pixels;
        Pixels.Init(FColor(0, 0, 170), TellWidth * TellHeight);
        for (int32 Index = 0; Index < TellWidth * (TellHeight / FFrontRoomsOfficeTerminalProgram::Rows); ++Index)
            Pixels[Index] = FColor(0, 170, 170);
        const TConstArrayView64<uint8> Bytes(reinterpret_cast<const uint8*>(Pixels.GetData()), Pixels.Num() * sizeof(FColor));
        Texture = UTexture2D::CreateTransient(TellWidth, TellHeight, PF_B8G8R8A8, NAME_None, Bytes);
        if (!Texture) return;
        Texture->Filter = TF_Bilinear;
        Texture->SRGB = true;
        Texture->AddressX = TA_Clamp;
        Texture->AddressY = TA_Clamp;
        Texture->UpdateResource();
        SharedTell = Texture.Get();
    }
    Brush.DrawAs = ESlateBrushDrawType::Image;
    Brush.SetResourceObject(Texture.Get());
    InvalidateLayoutAndVolatility();
}

int32 UFrontRoomsTerminalFaceWidget::NativePaint(const FPaintArgs& Args, const FGeometry& Geometry, const FSlateRect& Culling,
    FSlateWindowElementList& Out, int32 Layer, const FWidgetStyle& Style, bool bParentEnabled) const
{
    if (Texture) FSlateDrawElement::MakeBox(Out, Layer, Geometry.ToPaintGeometry(Geometry.GetLocalSize(), FSlateLayoutTransform()), &Brush);
    return Layer;
}

UFrontRoomsOfficeTerminalComponent::UFrontRoomsOfficeTerminalComponent()
{
    PrimaryComponentTick.bCanEverTick = true;
    PrimaryComponentTick.bTickEvenWhenPaused = true;
}

UFrontRoomsOfficeTerminalComponent* UFrontRoomsOfficeTerminalComponent::Attach(
    UStaticMeshComponent& Part, int32 ContentKey, FString& Error)
{
    auto* Terminal = AttachMonitor(Part, Error);
    if (!Terminal) return nullptr;
    auto Loaded = FFrontRoomsOfficeTerminalProgram::Load(ContentKey, Error);
    if (!Loaded)
    {
        Terminal->Detach();
        return nullptr;
    }
    Terminal->MuseumState = MakeUnique<frontrooms::migration::terminal::State>(Loaded->GetShape(FDateTime::Now()));
    Terminal->State = Terminal->MuseumState.Get();
    Terminal->Program = MoveTemp(Loaded);
    Terminal->SetDisplayActive(true, Error);
    return Terminal;
}

UFrontRoomsOfficeTerminalComponent* UFrontRoomsOfficeTerminalComponent::AttachDeferred(UStaticMeshComponent& Part,
    const TSharedRef<Deck>& ContentDeck, ZoneKey Zone, FString& Error)
{
    auto* Terminal = AttachMonitor(Part, Error);
    if (!Terminal) return nullptr;
    if (!ContentDeck->Mount(Zone))
    {
        Terminal->Detach();
        Error = TEXT("This office zone already has a mounted terminal.");
        return nullptr;
    }
    Terminal->RunDeck = ContentDeck;
    Terminal->RunZone = Zone;
    Terminal->RebuildDisplay();
    return Terminal;
}

bool UFrontRoomsOfficeTerminalComponent::ActivateContent(FString& Error)
{
    return SetDisplayActive(true, Error);
}

bool UFrontRoomsOfficeTerminalComponent::WantsActive(FVector Eye, const FConvexVolume& ViewFrustum, double& Distance,
    double LodCullDistanceCm) const
{
    Distance = 0.;
    if (!Monitor.IsValid() || !Monitor->IsRegistered() || !Monitor->IsVisible()) return false;
    const FTransform Face = GetScreenPose();
    const FVector ToEye = Eye - Face.GetLocation();
    Distance = ToEye.Size();
    if (IsReading()) return true;
    const double Radius = LodCullDistanceCm > 0. ? FMath::Min(ActiveRadius, .9 * LodCullDistanceCm) : ActiveRadius;
    if (Distance > Radius + (bDisplayActive ? ActiveSlack : 0.)) return false;
    if (FVector::DotProduct(Face.GetUnitAxis(EAxis::X), ToEye) <= 0.) return false;
    return ViewFrustum.IntersectBox(Face.GetLocation(), FVector(17.5));
}

bool UFrontRoomsOfficeTerminalComponent::SetDisplayActive(bool bActive, FString& Error)
{
    Error.Reset();
    if (bDisplayActive == bActive || (!bActive && IsReading())) return true;
    if (bActive && !LoadContent(Error)) return false;
    bDisplayActive = bActive;
    if (!bDisplayActive) RasterPixels.Empty();
    RebuildDisplay();
    return true;
}

bool UFrontRoomsOfficeTerminalComponent::LoadContent(FString& Error)
{
    Error.Reset();
    if (!IsRegistered() || !Monitor.IsValid() || !Monitor->IsRegistered())
    {
        Error = TEXT("Cannot activate a terminal without its mounted CRT.");
        return false;
    }
    if (Program) return true;
    if (!RunDeck)
    {
        Error = TEXT("Cannot activate a terminal without a run deck.");
        return false;
    }

    TSharedPtr<FFrontRoomsOfficeTerminalProgram> Loaded;
    State = RunDeck->Activate(RunZone, [&](ContentSlot Slot) -> std::optional<Shape>
    {
        Loaded = FFrontRoomsOfficeTerminalProgram::Load(static_cast<int32>(Slot), Error);
        if (!Loaded) return std::nullopt;
        return Loaded->GetShape(FDateTime::Now());
    });
    if (!State)
    {
        if (Error.IsEmpty()) Error = TEXT("This terminal no longer holds its office zone.");
        return false;
    }
    Program = MoveTemp(Loaded);
    // A streamed office can remount a saved terminal at the language selected while it was absent.
    Program->SetDisplayLanguage(FrontRoomsPhoneText::Language());
    State->SetDisplayShape(Program->GetShape(FDateTime::Now()));
    return true;
}

void UFrontRoomsOfficeTerminalComponent::Detach()
{
    if (auto* Owner = GetOwner()) Owner->RemoveInstanceComponent(this);
    DestroyComponent();
}

UFrontRoomsOfficeTerminalComponent* UFrontRoomsOfficeTerminalComponent::AttachMonitor(UStaticMeshComponent& Part, FString& Error)
{
    Error.Reset();
    auto* Owner = Part.GetOwner();
    const UStaticMesh* Mesh = Part.GetStaticMesh();
    if (!Owner || !Part.IsRegistered() || !Mesh || !Mesh->GetName().StartsWith(TEXT("Kit_CRTMonitor_")) ||
        !Part.DoesSocketExist(ScreenSocket))
    {
        Error = TEXT("A terminal requires a registered authored Kit_CRTMonitor and its screen socket.");
        return nullptr;
    }
    TInlineComponentArray<UFrontRoomsOfficeTerminalComponent*> Existing(Owner);
    for (auto* Terminal : Existing)
        if (Terminal->Monitor.Get() == &Part)
        {
            Error = TEXT("This CRT already has a terminal program.");
            return nullptr;
        }
    auto* Terminal = NewObject<UFrontRoomsOfficeTerminalComponent>(Owner, NAME_None, RF_Transient);
    Terminal->Monitor = &Part;
    Owner->AddInstanceComponent(Terminal);
    Terminal->RegisterComponent();
    return Terminal;
}

void UFrontRoomsOfficeTerminalComponent::RebuildDisplay()
{
    RemoveDisplay();
    if (!FApp::CanEverRender() || !Monitor.IsValid() || !Monitor->IsRegistered()) return;

    auto* Owner = GetOwner();
    auto* Surface = NewObject<UWidgetComponent>(Owner, NAME_None, RF_Transient);
    const int32 Width = bDisplayActive ? FFrontRoomsOfficeTerminalProgram::Width : TellWidth;
    const int32 Height = bDisplayActive ? FFrontRoomsOfficeTerminalProgram::Height : TellHeight;
    Surface->SetupAttachment(Monitor.Get(), ScreenSocket);
    Surface->SetRelativeLocation(FVector(.4, 0., 0.));
    Surface->SetRelativeScale3D(FVector(1., PictureWidth / Width, PictureHeight / Height));
    Surface->SetWidgetClass(UFrontRoomsTerminalFaceWidget::StaticClass());
    Surface->SetWidgetSpace(EWidgetSpace::World);
    Surface->SetDrawSize(FVector2D(Width, Height));
    Surface->SetManuallyRedraw(true);
    Surface->SetPivot(FVector2D(.5, .5));
    Surface->SetBlendMode(EWidgetBlendMode::Opaque);
    Surface->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Surface->SetCanEverAffectNavigation(false);
    Surface->SetCastShadow(false);
    Owner->AddInstanceComponent(Surface);
    Surface->RegisterComponent();
    Surface->InitWidget();
    Screen = Surface;
    if (bDisplayActive) RefreshScreen();
    else if (auto* Widget = Cast<UFrontRoomsTerminalFaceWidget>(Surface->GetUserWidgetObject()))
    {
        Widget->PresentTell();
        Screen->RequestRedraw();
    }
}

void UFrontRoomsOfficeTerminalComponent::RemoveDisplay()
{
    if (!Screen) return;
    if (auto* Owner = GetOwner()) Owner->RemoveInstanceComponent(Screen);
    Screen->DestroyComponent();
    Screen = nullptr;
}

FTransform UFrontRoomsOfficeTerminalComponent::GetScreenPose() const
{
    if (!Monitor.IsValid()) return FTransform::Identity;
    FTransform Pose = Monitor->GetSocketTransform(ScreenSocket);
    Pose.AddToTranslation(Pose.TransformVector(FVector(.4, 0., 0.)));
    return Pose;
}

bool UFrontRoomsOfficeTerminalComponent::CanRead(FVector Eye, FVector Forward, const APawn* Viewer,
    const FFrontRoomsTerminalReadContext* ReadContext) const
{
    if (!bDisplayActive || !State || !Monitor.IsValid() || !Monitor->IsRegistered() || !GetWorld()) return false;
    const FTransform Pose = GetScreenPose();
    const FVector Normal = Pose.GetUnitAxis(EAxis::X);
    Forward.Normalize();
    const double Towards = FVector::DotProduct(Forward, Normal);
    const double Front = FVector::DotProduct(Eye - Pose.GetLocation(), Normal);
    if (Towards >= -UE_KINDA_SMALL_NUMBER || Front <= 0.) return false;
    const double Distance = -Front / Towards;
    if (Distance > ReadReach) return false;
    const FVector Hit = Eye + Forward * Distance;
    const FVector Local = Pose.InverseTransformPosition(Hit);
    if (FMath::Abs(Local.Y) > PictureWidth * .5 || FMath::Abs(Local.Z) > PictureHeight * .5) return false;
    FHitResult Block;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsTerminalAim), false, Viewer);
    if (GetWorld()->LineTraceSingleByChannel(Block, Eye, Hit, ECC_Visibility, Query) && Block.GetComponent() != Monitor.Get())
        return false;
    return !ReadContext || ReaderPathClear(Eye, Pose, Viewer, *ReadContext);
}

bool UFrontRoomsOfficeTerminalComponent::ReaderPathClear(FVector Eye, const FTransform& Face, const APawn* Viewer,
    const FFrontRoomsTerminalReadContext& Context) const
{
    const double Aspect = Context.AspectRatio > 0. ? Context.AspectRatio : 16. / 9.;
    const double Near = Context.NearPlaneCm > 0. ? Context.NearPlaneCm : 6.;
    const double Fov = FMath::Clamp(Context.HorizontalFovDegrees, 1., 179.);
    const double ReadTangent = PictureHeight * Aspect / (2. * ReadDistance * ReaderFill);
    const double HalfWidth = Near * FMath::Max(FMath::Tan(FMath::DegreesToRadians(Fov * .5)), ReadTangent);
    const double HalfHeight = HalfWidth / Aspect;
    const float Radius = static_cast<float>(FMath::Sqrt(Near * Near + HalfWidth * HalfWidth + HalfHeight * HalfHeight) + 1.);
    const FVector Destination = Face.GetLocation() + Face.GetUnitAxis(EAxis::X) * ReadDistance;
    const FCollisionQueryParams Query(SCENE_QUERY_STAT(FrontRoomsTerminalReadPath), false, Viewer);
    const FCollisionShape Sphere = FCollisionShape::MakeSphere(Radius);
    const UWorld& World = *GetWorld();
    const double Length = FVector::Dist(Eye, Destination);
    if (Length > .01)
    {
        if (World.OverlapBlockingTestByChannel(Eye, FQuat::Identity, ECC_Visibility, Sphere, Query)) return false;
        FHitResult Obstacle;
        if (World.SweepSingleByChannel(Obstacle, Eye, Destination, FQuat::Identity, ECC_Visibility, Sphere, Query) &&
            (Obstacle.bStartPenetrating || Obstacle.Distance < Length - .1))
            return false;
    }
    return !World.OverlapBlockingTestByChannel(Destination, FQuat::Identity, ECC_Visibility,
        FCollisionShape::MakeSphere(15.f), Query);
}

bool UFrontRoomsOfficeTerminalComponent::TryRead(UFrontRoomsPlayerPhoneComponent& Phone, int32 Floor, FVector Eye, FVector Forward,
    APlayerController* Controller, const FFrontRoomsTerminalReadContext* ReadContext)
{
    if (!State || State->IsOpen() || !CanRead(Eye, Forward, Controller ? Controller->GetPawn() : nullptr, ReadContext)) return false;
    if (Controller && !OpenReaderView(*Controller)) return false;
    ReaderPhone = &Phone;
    ReaderFloor = Floor;
    State->Open();
    RefreshScreen();
    return true;
}

bool UFrontRoomsOfficeTerminalComponent::OpenReaderView(APlayerController& Controller)
{
    UWorld* World = GetWorld();
    if (!World || World->IsPaused()) return false;
    const FTransform Picture = GetScreenPose();
    const FVector Normal = Picture.GetUnitAxis(EAxis::X);
    const FVector Centre = Picture.GetLocation();
    const FRotator Facing = FRotationMatrix::MakeFromXZ(-Normal, Picture.GetUnitAxis(EAxis::Z)).Rotator();
    auto* View = World->SpawnActor<ACameraActor>(Centre + Normal * ReadDistance, Facing);
    if (!View) return false;
    int32 W = 0, H = 0;
    Controller.GetViewportSize(W, H);
    const double Aspect = W > 0 && H > 0 ? static_cast<double>(W) / H : 16. / 9.;
    const double HorizontalFov = FMath::RadiansToDegrees(2. * FMath::Atan(PictureHeight * Aspect / (ReadDistance * 2. * ReaderFill)));
    View->GetCameraComponent()->SetFieldOfView(static_cast<float>(HorizontalFov));
    View->GetCameraComponent()->SetConstraintAspectRatio(false);
    PreviousView = Controller.GetViewTarget();
    ReaderView = View;
    ReaderController = &Controller;
    // The campaign controller already ticks input while paused. This reader only owns its input layer.
    ReaderInput = NewObject<UInputComponent>(&Controller, NAME_None, RF_Transient);
    ReaderInput->bBlockInput = true;
    ReaderInput->RegisterComponent();
    Controller.PushInputComponent(ReaderInput);
    Controller.SetIgnoreMoveInput(true);
    Controller.SetIgnoreLookInput(true);
    Controller.SetViewTarget(View);
    bReaderPausedWorld = Controller.SetPause(true);
    if (bReaderPausedWorld) return true;
    CloseReader();
    return false;
}

bool UFrontRoomsOfficeTerminalComponent::IsReading() const { return State && State->IsOpen(); }

void UFrontRoomsOfficeTerminalComponent::CloseReader()
{
    const bool bWasReading = IsReading();
    if (State) State->Close();
    if (auto* Controller = ReaderController.Get())
    {
        if (bReaderPausedWorld && GetWorld() && GetWorld()->IsPaused()) Controller->SetPause(false);
        if (Controller->GetViewTarget() == ReaderView.Get())
            Controller->SetViewTarget(PreviousView.IsValid() ? PreviousView.Get() : Controller->GetPawn());
        Controller->SetIgnoreMoveInput(false);
        Controller->SetIgnoreLookInput(false);
        if (ReaderInput) Controller->PopInputComponent(ReaderInput);
    }
    if (auto* View = ReaderView.Get()) View->Destroy();
    if (ReaderInput) ReaderInput->DestroyComponent();
    ReaderInput = nullptr;
    bReaderPausedWorld = false;
    ReaderView.Reset();
    PreviousView.Reset();
    ReaderController.Reset();
    ReaderPhone.Reset();
    if (bWasReading && IsRegistered()) RefreshScreen();
}

void UFrontRoomsOfficeTerminalComponent::FileOpenedMemo()
{
    const auto Opened = State->TakeOpenedMemo();
    auto* Phone = ReaderPhone.Get();
    if (!Opened || !Phone || !Phone->IsActive()) return;
    auto Document = Program->BuildPhoneMemo(*Opened, ReaderFloor, FDateTime::Now(), FrontRoomsPhoneText::Language());
    if (Document.Id.IsEmpty()) return;
    if (const auto* Old = Phone->GetRecords().FindDocument(Document.Id))
    {
        if (Old->Title.Equals(Document.Title, ESearchCase::CaseSensitive) &&
            Old->Body.Equals(Document.Body, ESearchCase::CaseSensitive) &&
            Old->Note.Equals(Document.Note, ESearchCase::CaseSensitive))
            return;
        Document.Floor = Old->Floor;
        Document.SourceRoom = Old->SourceRoom;
        Document.RoomName = Old->RoomName;
    }
    else if (const auto* Floor = Phone->GetRecords().Floor(ReaderFloor); Floor && Floor->CurrentRoom)
    {
        Document.SourceRoom = Floor->CurrentRoom;
        if (const auto* Name = Floor->RoomNames.Find(*Document.SourceRoom)) Document.RoomName = *Name;
        Phone->AddMapMark(ReaderFloor, EFrontRoomsPhoneMapMark::DocumentSource, *Document.SourceRoom);
    }
    Phone->FilePhoneDocument(MoveTemp(Document));
}

void UFrontRoomsOfficeTerminalComponent::ApplyReaderInput(const Input& Keys, float RealSeconds)
{
    if (!State || !State->IsOpen()) return;
    const auto Before = State->CurrentPanel();
    const auto Position = [this] { return FIntVector(State->Selected(), State->Memo(), State->Scroll()); };
    const auto OldPosition = Position();
    const auto OldHelp = State->HelpScroll();
    const auto OldList = State->ListSelected();
    const auto OldRefusal = State->CurrentRefusal();
    State->Apply(Keys, RealSeconds);
    FileOpenedMemo();
    if (State->WantsExit()) CloseReader();
    else if (Before != State->CurrentPanel() || OldPosition != Position() || OldHelp != State->HelpScroll() ||
        OldList != State->ListSelected() || OldRefusal != State->CurrentRefusal())
        RefreshScreen();
}

void UFrontRoomsOfficeTerminalComponent::RefreshScreen()
{
    auto* Widget = Screen ? Cast<UFrontRoomsTerminalFaceWidget>(Screen->GetUserWidgetObject()) : nullptr;
    if (!bDisplayActive || !Widget || !Program || !State) return;
    const FDateTime Now = FDateTime::Now();
    if (Program->SetDisplayLanguage(FrontRoomsPhoneText::Language()))
        State->SetDisplayShape(Program->GetShape(Now));
    Program->Raster(*State, Now, RasterPixels);
    Widget->Present(RasterPixels);
    Screen->RequestRedraw();
}

void UFrontRoomsOfficeTerminalComponent::TickComponent(float DeltaSeconds, ELevelTick TickType, FActorComponentTickFunction* Function)
{
    Super::TickComponent(DeltaSeconds, TickType, Function);
    if (!Monitor.IsValid() || !Monitor->IsRegistered())
    {
        Detach();
        return;
    }
    if (const auto* Controller = ReaderController.Get())
    {
        if (!ReaderView.IsValid() || Controller->GetViewTarget() != ReaderView.Get()) CloseReader();
        else ApplyReaderInput(ReadKeys(*Controller), static_cast<float>(FApp::GetDeltaTime()));
    }
    if (Screen && bDisplayActive)
    {
        const auto Now = FDateTime::Now();
        const int32 Minute = Now.GetHour() * 60 + Now.GetMinute();
        if (Minute != LastShownMinute || (Program && Program->NeedsDisplayLanguage(FrontRoomsPhoneText::Language())))
        {
            LastShownMinute = Minute;
            RefreshScreen();
        }
    }
}

void UFrontRoomsOfficeTerminalComponent::EndPlay(const EEndPlayReason::Type Reason)
{
    CloseReader();
    Super::EndPlay(Reason);
}

void UFrontRoomsOfficeTerminalComponent::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    CloseReader();
    RemoveDisplay();
    State = nullptr;
    if (RunDeck)
    {
        RunDeck->Unmount(RunZone);
        RunDeck.Reset();
    }
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}
