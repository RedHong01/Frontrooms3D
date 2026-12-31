#include "FrontRoomsCaughtTvStage.h"

#include "FrontRoomsSurfaceBinding.h"

#include "Components/DynamicMeshComponent.h"
#include "Components/PointLightComponent.h"
#include "Components/SceneCaptureComponent2D.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInterface.h"
#include "PreviewScene.h"
#include "UDynamicMesh.h"

namespace
{
    using namespace frontrooms::migration::caughtTv;

    TAutoConsoleVariable<int32> CVarBounce(TEXT("FrontRooms.Caught.TvBounce"), 1,
        TEXT("Bounced light and reflections in the caught television's room."));

    // The target's most: 2560 x 1440 whole, 4K at half its lines. The glass itself is drawn at the display's own resolution.
    constexpr int64 MostPixels = 4 << 20;

    // Half the room's width, half its depth, its height: the set on its wall bracket hangs at 2.4 to 2.9 m.
    constexpr float HalfWidth = 3.2f, HalfDepth = 2.6f, Height = 3.05f;

    struct FProp { const TCHAR* Kit; Point At; float Yaw = 0.f; };

    FString Kit(const TCHAR* Name)
    {
        const FString Asset = FCString::Strcmp(Name, TEXT("Kit_Binders")) == 0 ? FString(Name) : FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
        return FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Asset, *Asset);
    }

    FString Surface(const TCHAR* Name) { return FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/%s.%s"), Name, Name); }

    const TCHAR* TvKit(Set Place)
    {
        return Place == Set::Station ? TEXT("Kit_CRTTV_Station") : Place == Set::Office ? TEXT("Kit_CRTMonitor") : TEXT("Kit_CRTTV");
    }

    TArray<FProp> Props(Set Place)
    {
        if (Place == Set::Station) return {{TEXT("Kit_TVWallBracket"), {}}, {TEXT("Kit_TVCords"), {}}};
        if (Place == Set::Office)
            return {{TEXT("Kit_OfficeDesk"), {-.2f, 0.f, .08f}}, {TEXT("Kit_Keyboard"), {0.f, .741f, .30f}},
                {TEXT("Kit_DeskPhone_Corded"), {-.52f, .741f, .12f}, -14.f}, {TEXT("Kit_Binders"), {.40f, .741f, -.10f}, 6.f}};
        return {{TEXT("Kit_AVCart_TallCord"), {}}};
    }

    const TCHAR* Wall(Set Place) { return Place == Set::Cart ? TEXT("M_L0_Wallpaper") : TEXT("M_Office_Wall"); }
    const TCHAR* Floor(Set Place) { return Place == Set::Cart ? TEXT("M_L0_Carpet") : TEXT("M_Office_Carpet"); }

    // Metres in the source's axes to the engine's.
    FVector Place(const Point& P) { return FVector(P.z, P.x, P.y) * 100.; }
    FVector Direction(const Point& P) { return FVector(P.z, P.x, P.y).GetSafeNormal(); }

    template<class T>
    T* Make(FPreviewScene& Room, const FTransform& At, TFunctionRef<void(T&)> Ready)
    {
        auto* Part = NewObject<T>(GetTransientPackage(), NAME_None, RF_Transient);
        Ready(*Part);
        Room.AddComponent(Part, At);
        return Part;
    }

    // A flat piece round At, its half axes U and V in metres; it faces V x U, and its texture runs in metres from its first corner.
    bool Flat(FPreviewScene& Room, const Point& At, const Point& U, const Point& V, const TCHAR* Material)
    {
        auto* Skin = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *Surface(Material), nullptr, LOAD_NoWarn));
        if (!Skin) return false;
        const FVector Middle = Place(At), Across = Place(U), Up = Place(V), Facing = FVector::CrossProduct(Up, Across).GetSafeNormal();
        UE::Geometry::FDynamicMesh3 Mesh;
        Mesh.EnableAttributes();
        auto* Normals = Mesh.Attributes()->PrimaryNormals();
        auto* Coordinates = Mesh.Attributes()->PrimaryUV();
        // Whole tiles would do, but the light is better read by more than four corners.
        constexpr int32 Cells = 12;
        for (int32 Row = 0; Row <= Cells; ++Row)
            for (int32 Column = 0; Column <= Cells; ++Column)
            {
                const double A = double(Column) / Cells, B = double(Row) / Cells;
                Mesh.AppendVertex(Middle + Across * (2. * A - 1.) + Up * (2. * B - 1.));
                Normals->AppendElement(FVector3f(Facing));
                Coordinates->AppendElement(FVector2f(A * Across.Length() * .02, 1. - B * Up.Length() * .02));
            }
        const auto Triangle = [&](int32 A, int32 B, int32 C)
        {
            const FVector First = Mesh.GetVertex(A), Second = Mesh.GetVertex(B), Third = Mesh.GetVertex(C);
            if (FVector::DotProduct(FVector::CrossProduct(Third - First, Second - First), Facing) < 0.) Swap(B, C);
            const UE::Geometry::FIndex3i Corners(A, B, C);
            const int32 Id = Mesh.AppendTriangle(Corners);
            if (Id < 0) return;
            Normals->SetTriangle(Id, Corners);
            Coordinates->SetTriangle(Id, Corners);
        };
        for (int32 Row = 0; Row < Cells; ++Row)
            for (int32 Column = 0; Column < Cells; ++Column)
            {
                const int32 First = Row * (Cells + 1) + Column;
                Triangle(First, First + Cells + 1, First + 1);
                Triangle(First + 1, First + Cells + 1, First + Cells + 2);
            }
        Make<UDynamicMeshComponent>(Room, FTransform::Identity, [&](UDynamicMeshComponent& Part)
        {
            Part.SetMaterial(0, Skin);
            Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part.SetTangentsType(EDynamicMeshComponentTangentsMode::AutoCalculated);
            Part.GetDynamicMesh()->SetMesh(MoveTemp(Mesh));
        });
        return true;
    }

    bool Stand(FPreviewScene& Room, const TCHAR* Name, const FTransform& At)
    {
        auto* Mesh = LoadObject<UStaticMesh>(nullptr, *Kit(Name), nullptr, LOAD_NoWarn);
        if (!Mesh) return false;
        Make<UStaticMeshComponent>(Room, At, [&](UStaticMeshComponent& Part)
        {
            Part.SetStaticMesh(FrontRoomsSurfaceBinding::PrepareMeshForDraw(Mesh));
            Part.SetForcedLodModel(1);
            Part.SetCollisionEnabled(ECollisionEnabled::NoCollision);
        });
        return true;
    }
}

TArray<FSoftObjectPath> FFrontRoomsCaughtTvStage::Assets()
{
    TArray<FSoftObjectPath> All;
    for (const enum Set Place : {Set::Cart, Set::Station, Set::Office})
    {
        All.AddUnique(FSoftObjectPath(Kit(TvKit(Place))));
        for (const FProp& Prop : Props(Place)) All.AddUnique(FSoftObjectPath(Kit(Prop.Kit)));
        All.AddUnique(FSoftObjectPath(Surface(Wall(Place))));
        All.AddUnique(FSoftObjectPath(Surface(Floor(Place))));
    }
    All.Add(FSoftObjectPath(Surface(TEXT("M_Office_Ceiling"))));
    All.Add(FSoftObjectPath(Surface(TEXT("M_Cove_Base"))));
    return All;
}

FFrontRoomsCaughtTvStage::FFrontRoomsCaughtTvStage(const FPlan& Plan) : Set(Plan)
{
    const float Tilt = FMath::DegreesToRadians(Set.tiltDegrees) * .5f;
    SetToRoom = FTransform(FQuat(0., FMath::Sin(Tilt), 0., FMath::Cos(Tilt)), Place(Set.tv));
}

FFrontRoomsCaughtTvStage::~FFrontRoomsCaughtTvStage()
{
    // Not the collection the scene asks for when it goes: the run's own next one takes it.
    static auto* Collect = IConsoleManager::Get().FindConsoleVariable(TEXT("r.ForceGCOnPreviewSceneExit"));
    const bool bCollects = Collect && Collect->GetBool();
    if (bCollects) Collect->Set(0, ECVF_SetByCode);
    Room.Reset();
    if (bCollects) Collect->Set(1, ECVF_SetByCode);
}

TUniquePtr<FFrontRoomsCaughtTvStage> FFrontRoomsCaughtTvStage::Build(const FPlan& Plan, FIntPoint Frame)
{
    TUniquePtr<FFrontRoomsCaughtTvStage> Stage(new FFrontRoomsCaughtTvStage(Plan));
    if (!Stage->Resize(Frame)) return nullptr;
    Stage->Room = MakeUnique<FPreviewScene>(FPreviewScene::ConstructionValues().SetEditor(false).SetCreateDefaultLighting(false)
        .SetCreatePhysicsScene(false).SetTransactional(false).AllowLumenPrimitiveTrackingInPreviewWorld(true));
    if (!Stage->Room->GetWorld() || !Stage->BuildRoom() || !Stage->BuildKits()) return nullptr;
    Stage->BuildLights();
    Stage->BuildCamera();
    return Stage;
}

bool FFrontRoomsCaughtTvStage::BuildRoom()
{
    const float W = HalfWidth, D = HalfDepth, H = Height, Z = Set.wallZ;
    // Seen from the room: across to the viewer's right, deep toward the wall.
    const Point Across{-W, 0.f, 0.f}, Deep{0.f, 0.f, -D};
    return Flat(*Room, {0.f, H * .5f, Z}, Across, {0.f, H * .5f, 0.f}, Wall(Set.set)) &&
        Flat(*Room, {0.f, 0.f, Z + D}, Across, Deep, Floor(Set.set)) &&
        (!Set.ceiling || Flat(*Room, {0.f, H, Z + D}, {W, 0.f, 0.f}, Deep, TEXT("M_Office_Ceiling"))) &&
        Flat(*Room, {0.f, .05f, Z + .012f}, Across, {0.f, .05f, 0.f}, TEXT("M_Cove_Base")) &&
        Flat(*Room, {0.f, .10f, Z + .006f}, Across, {0.f, 0.f, -.006f}, TEXT("M_Cove_Base"));
}

bool FFrontRoomsCaughtTvStage::BuildKits()
{
    for (const FProp& Prop : Props(Set.set))
        if (!Stand(*Room, Prop.Kit, FTransform(FRotator(0., Prop.Yaw, 0.), Place(Prop.At)))) return false;
    return Stand(*Room, TvKit(Set.set), SetToRoom);
}

void FFrontRoomsCaughtTvStage::BuildLights()
{
    const auto Lamp = [this](int32 Index, const FTransform& At, float RangeMetres, float OuterDegrees, float InnerDegrees, float SourceCm, bool bShadow)
    {
        const auto Common = [&](UPointLightComponent& Light)
        {
            Light.SetMobility(EComponentMobility::Movable);
            Light.SetIntensityUnits(ELightUnits::Candelas);
            Light.SetIntensity(0.f);
            Light.SetAttenuationRadius(RangeMetres * 100.f);
            Light.SetSourceRadius(SourceCm);
            Light.SetCastShadows(bShadow);
        };
        if (OuterDegrees > 0.f)
            Lamps[Index] = Make<USpotLightComponent>(*Room, At, [&](USpotLightComponent& Light)
            {
                Common(Light);
                Light.SetOuterConeAngle(FMath::Min(80.f, OuterDegrees * .5f));
                Light.SetInnerConeAngle(InnerDegrees * .5f);
            });
        else Lamps[Index] = Make<UPointLightComponent>(*Room, At, [&](UPointLightComponent& Light) { Common(Light); });
    };
    const auto Aim = [](const Point& At, const Point& Toward) { return FTransform(FRotationMatrix::MakeFromX(Direction(Toward)).ToQuat(), Place(At)); };

    // The screen lights what is before it and beside it, its own bezel most of all.
    Lamp(0, Aim({0.f, Set.faceY, Set.faceZ + .06f}, {0.f, 0.f, 1.f}) * SetToRoom, 4.5f, 165.f, 70.f, 0.f, false);
    Lamp(1, Aim({0.f, Set.faceY, Set.faceZ + .13f}, {0.f, 0.f, 1.f}) * SetToRoom, .55f, 0.f, 0.f, 0.f, false);
    // A far lamp of the room's own gives the set its shape and its shadow; another lifts its edge from the wall.
    const Point Middle{Set.tv.x, Set.tv.y + Set.faceY, Set.tv.z};
    Lamp(2, Aim({Middle.x + 1.15f, Middle.y + 1.35f, Middle.z + .95f}, {-1.15f, -1.45f, -1.05f}), 6.f, 62.f, 20.f, 6.f, true);
    Lamp(3, Aim({Middle.x - 1.1f, Middle.y + .85f, Middle.z - .55f}, {1.1f, -.75f, .6f}), 4.f, 70.f, 25.f, 0.f, false);
}

void FFrontRoomsCaughtTvStage::BuildCamera()
{
    Camera = Make<USceneCaptureComponent2D>(*Room, FTransform::Identity, [this](USceneCaptureComponent2D& Eye)
    {
        Eye.bCaptureEveryFrame = false;
        Eye.bCaptureOnMovement = false;
        Eye.bAlwaysPersistRenderingState = true;            // its smoothing and its bounced light build up over the move
        Eye.CaptureSource = ESceneCaptureSource::SCS_FinalColorHDR;
        Eye.CompositeMode = ESceneCaptureCompositeMode::SCCM_Overwrite;
        Eye.TextureTarget = Target.Get();
        Eye.bUseCustomProjectionMatrix = true;
        Eye.bUseRayTracingIfEnabled = true;
        Eye.MaxViewDistanceOverride = 1400.f;
        Eye.ProfilingEventName = TEXT("Caught television");
        auto& Show = Eye.ShowFlags;
        Show.SetAntiAliasing(true);
        Show.SetTemporalAA(true);
        Show.SetMotionBlur(false);
        Show.SetFog(false);
        Show.SetVolumetricFog(false);
        Show.SetAtmosphere(false);
        Show.SetBloom(false);
        Show.SetLensFlares(false);
        Show.SetGrain(false);
        Show.SetVignette(false);
        Show.SetSceneColorFringe(false);

        const bool bBounce = CVarBounce.GetValueOnGameThread() != 0;
        auto& Look = Eye.PostProcessSettings;
#define SET(Field, ...) Look.bOverride_##Field = true; Look.Field = __VA_ARGS__
        SET(AutoExposureMethod, AEM_Manual);
        SET(AutoExposureApplyPhysicalCameraExposure, false);
        SET(AutoExposureBias, 0.f);
        SET(BloomIntensity, 0.f);
        SET(VignetteIntensity, 0.f);
        SET(FilmGrainIntensity, 0.f);
        SET(MotionBlurAmount, 0.f);
        SET(DynamicGlobalIlluminationMethod, bBounce ? EDynamicGlobalIlluminationMethod::Lumen : EDynamicGlobalIlluminationMethod::None);
        SET(ReflectionMethod, bBounce ? EReflectionMethod::Lumen : EReflectionMethod::None);
#undef SET
    });
}

bool FFrontRoomsCaughtTvStage::Resize(FIntPoint Frame)
{
    if (Frame.X <= 0 || Frame.Y <= 0) return false;
    int32 Part = 1;
    while (int64(Frame.X / Part) * (Frame.Y / Part) > MostPixels) ++Part;
    const FIntPoint Size(FMath::Max(16, Frame.X / Part), FMath::Max(16, Frame.Y / Part));
    Shape = float(Frame.X) / Frame.Y;
    if (Target && Target->SizeX == Size.X && Target->SizeY == Size.Y) return true;
    auto* Next = NewObject<UTextureRenderTarget2D>(GetTransientPackage(), NAME_None, RF_Transient);
    Next->RenderTargetFormat = RTF_RGBA16f;
    Next->ClearColor = FLinearColor::Black;
    Next->Filter = TF_Bilinear;
    Next->AddressX = Next->AddressY = TA_Clamp;
    Next->InitCustomFormat(Size.X, Size.Y, PF_FloatRGBA, true);
    Next->UpdateResourceImmediate(true);
    if (!Next->GameThread_GetRenderTargetResource()) return false;
    Target.Reset(Next);
    if (Camera)
    {
        Camera->TextureTarget = Next;
        Camera->bCameraCutThisFrame = true;
    }
    return true;
}

void FFrontRoomsCaughtTvStage::Shoot(const Framing& Framing, const Lights& Light, float Seconds)
{
    if (!Camera || !Target) return;
    const Pose At = PoseOf(Set, Shape, Framing);
    const FVector Centre(Set.faceZ * 100., 0., Set.faceY * 100.);
    const FVector Eye = SetToRoom.TransformPosition(Centre + Place(At.eye));
    const FVector Middle = SetToRoom.TransformPosition(Centre);
    const FVector Up = FMath::Lerp(SetToRoom.GetUnitAxis(EAxis::Z), FVector::UpVector, double(Framing.arc)).GetSafeNormal();
    const FQuat Look = FRotationMatrix::MakeFromXZ(Middle - Eye, Up).ToQuat() *
        FRotator(FMath::RadiansToDegrees(At.turnUp), FMath::RadiansToDegrees(At.turnRight), 0.).Quaternion();
    Camera->SetRelativeLocationAndRotation(Eye, Look);
    const float High = At.fieldTangent, Wide = High * Shape;
    constexpr double Near = 2.;
    Camera->FOVAngle = FMath::RadiansToDegrees(2.f * FMath::Atan(Wide));
    Camera->CustomProjectionMatrix = FReversedZPerspectiveMatrix(FMath::Atan(Wide), FMath::Atan(High), 1.f, 1.f, Near, Near);

    // The same camera for the glass, which the screen's material draws.
    const auto InGlass = [this](const FVector& Axis, float Length)
    {
        const FVector Local = SetToRoom.InverseTransformVectorNoScale(Axis) * Length;
        return FVector3f(-Local.Y, Local.Z, Local.X);
    };
    Seen.Eye = FVector3f(-At.eye.x, At.eye.y, At.eye.z);
    Seen.Forward = InGlass(Look.GetForwardVector(), 1.f);
    Seen.Right = InGlass(Look.GetRightVector(), Wide);
    Seen.Up = InGlass(Look.GetUpVector(), High);
    Seen.FloorBelow = Middle.Z * .01;

    // One of the source's units on a white surface is pi candelas at the exposure this camera has.
    const float Units[]{Light.screen, Light.bezel, Light.lamp, Light.back};
    for (int32 Index = 0; Index < Lamps.Num(); ++Index)
        if (Lamps[Index]) Lamps[Index]->SetIntensity(Units[Index] * UE_PI);

    // Nothing ticks this world: its clock goes by hand, or the renderer takes every frame for its first.
    UWorld* World = Room->GetWorld();
    World->DeltaTimeSeconds = World->DeltaRealTimeSeconds = Seconds;
    World->TimeSeconds += Seconds;
    World->UnpausedTimeSeconds += Seconds;
    World->RealTimeSeconds += FMath::Max(Seconds, .001f);
    World->AudioTimeSeconds += Seconds;
    Camera->CaptureScene();
}

FVector2D FFrontRoomsCaughtTvStage::OnScreen(FVector2D Glass, float Swell) const
{
    const FVector3f Point(Glass.X * Set.halfW, Glass.Y * Set.halfH,
        Swell * (Set.sagX * (1. - Glass.X * Glass.X) + Set.sagY * (1. - Glass.Y * Glass.Y)));
    const FVector3f Way = Point - Seen.Eye;
    const float Deep = Way.Dot(Seen.Forward);
    if (Deep <= UE_KINDA_SMALL_NUMBER) return FVector2D(-1.);
    return FVector2D(.5 + .5 * Way.Dot(Seen.Right) / (Seen.Right.SizeSquared() * Deep), .5 - .5 * Way.Dot(Seen.Up) / (Seen.Up.SizeSquared() * Deep));
}
