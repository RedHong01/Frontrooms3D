#include "FrontRoomsBreakDust.h"

#include "Components/DecalComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "FrontRoomsTracedLight.h"
#include "GameFramework/Actor.h"
#include "HAL/IConsoleManager.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Scalability.h"
#include "TextureResource.h"
#include "UObject/UObjectIterator.h"

namespace
{
    // Also for what lies or flies already, so the same moment can be seen with and without.
    void SwitchDust(IConsoleVariable*)
    {
        for (TObjectIterator<UFrontRoomsBreakDust> It; It; ++It) It->Reveal();
    }

    TAutoConsoleVariable<int32> CVarBreakDust(TEXT("FrontRooms.BreakDust"), 1,
        TEXT("Dust, grit, crumbs and glass bits from broken doors and windows. 0 draws none of them."),
        FConsoleVariableDelegate::CreateStatic(&SwitchDust));

    struct FLayerAsset
    {
        const TCHAR* Mesh;
        int32 Bodies;
    };
    constexpr FLayerAsset LayerAssets[] = {{TEXT("SM_BreakGrains"), 6144}, {TEXT("SM_BreakCrumbs"), 640},
        {TEXT("SM_BreakSlivers"), 192}, {TEXT("SM_BreakGlass"), 384}, {TEXT("SM_BreakHaze"), 64}};
    static_assert(UE_ARRAY_COUNT(LayerAssets) == static_cast<int32>(UFrontRoomsBreakDust::ELayer::Count));

    FString AssetPath(const TCHAR* Name)
    {
        return FString::Printf(TEXT("%s%s.%s"), UFrontRoomsBreakDust::Folder, Name, Name);
    }

    template<class T>
    T* Load(const TCHAR* Name)
    {
        auto* Asset = LoadObject<T>(nullptr, *AssetPath(Name), nullptr, LOAD_NoWarn | LOAD_Quiet);
        if (!Asset) UE_LOG(LogTemp, Warning, TEXT("Broken doors and windows shed no dust: %s is not baked."), Name);
        return Asset;
    }

    UTexture2D* Blank(FIntPoint Size, EPixelFormat Format, TextureFilter Filter)
    {
        auto* Texture = UTexture2D::CreateTransient(Size.X, Size.Y, Format);
        if (!Texture) return nullptr;
        Texture->SRGB = false;
        Texture->Filter = Filter;
        Texture->AddressX = Texture->AddressY = TA_Clamp;
        Texture->NeverStream = true;
        auto& Bulk = Texture->GetPlatformData()->Mips[0].BulkData;
        if (void* Mip = Bulk.Lock(LOCK_READ_WRITE)) FMemory::Memzero(Mip, Bulk.GetBulkDataSize());
        Bulk.Unlock();
        Texture->UpdateResource();
        return Texture;
    }

    void Write(UTexture2D& Texture, uint8* Pixels, int32 Rows, int32 TexelBytes)
    {
        const int32 Width = Texture.GetSizeX();
        auto* Region = new FUpdateTextureRegion2D(0, 0, 0, 0, Width, Rows);
        Texture.UpdateTextureRegions(0, 1, Region, Width * TexelBytes, TexelBytes, Pixels,
            [](uint8* Done, const FUpdateTextureRegion2D* Area)
            {
                delete[] Done;
                delete Area;
            });
    }
}

bool UFrontRoomsBreakDust::IsWanted()
{
    return CVarBreakDust.GetValueOnGameThread() != 0 && FApp::CanEverRender();
}

bool UFrontRoomsBreakDust::IsSmallDevice()
{
    return PLATFORM_ANDROID || PLATFORM_IOS || Scalability::GetQualityLevels().EffectsQuality == 0;
}

int32 UFrontRoomsBreakDust::Capacity(ELayer Layer)
{
    return LayerAssets[static_cast<int32>(Layer)].Bodies;
}

const TCHAR* UFrontRoomsBreakDust::MeshName(ELayer Layer)
{
    return LayerAssets[static_cast<int32>(Layer)].Mesh;
}

void UFrontRoomsBreakDust::ListAssets(TArray<FSoftObjectPath>& Paths)
{
    for (const auto& Asset : LayerAssets) Paths.Emplace(AssetPath(Asset.Mesh));
    Paths.Emplace(AssetPath(TEXT("M_BreakFloorDust")));
}

UStaticMeshComponent* UFrontRoomsBreakDust::Layer(ELayer Which)
{
    const int32 Index = static_cast<int32>(Which);
    Meshes.SetNum(static_cast<int32>(ELayer::Count));
    Bodies.SetNum(static_cast<int32>(ELayer::Count));
    if (Meshes[Index]) return Meshes[Index];

    auto* Mesh = Load<UStaticMesh>(MeshName(Which));
    auto* Texture = Mesh ? Blank(FIntPoint(RowBodies * BodyTexels, FMath::DivideAndRoundUp(Capacity(Which), RowBodies)),
        PF_A32B32G32R32F, TF_Nearest) : nullptr;
    if (!Texture) return nullptr;
    auto* Part = NewObject<UStaticMeshComponent>(GetOwner(), NAME_None, RF_Transient);
    Part->SetupAttachment(this);
    Part->SetMobility(EComponentMobility::Movable);
    Part->SetStaticMesh(Mesh);
    Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
    Part->SetGenerateOverlapEvents(false);
    Part->SetCanEverAffectNavigation(false);
    // Small and short-lived: they take light and throw none back.
    Part->SetCastShadow(false);
    Part->SetAffectDistanceFieldLighting(false);
    Part->SetAffectDynamicIndirectLighting(false);
    Part->SetVisibleInRayTracing(false);
    Part->SetReceivesDecals(false);
    // Farther away the largest crumb is a third of a pixel.
    if (Which != ELayer::Haze) Part->SetCullDistance(1500.f);
    auto* Surface = UMaterialInstanceDynamic::Create(Mesh->GetMaterial(0), Part);
    Surface->SetTextureParameterValue(TEXT("BreakBodies"), Texture);
    // Crumbs of glass lose next to no light: half of it scatters on the broken sides, half is thrown back as from a mirror.
    Surface->SetScalarParameterValue(TEXT("BreakMetal"), Which == ELayer::Glass ? .5f : 0.f);
    // Dust on a phone's small screen is drawn a little larger, as in the original.
    Surface->SetScalarParameterValue(TEXT("BreakFar"), IsSmallDevice() ? 2.f : 1.5f);
    Part->SetMaterial(0, Surface);
    Part->SetVisibility(false);
    Part->RegisterComponent();
    Meshes[Index] = Part;
    Bodies[Index] = Texture;
    return Part;
}

void UFrontRoomsBreakDust::Show(ELayer Which, TConstArrayView<FBody> List)
{
    const int32 Index = static_cast<int32>(Which);
    const int32 Count = FMath::Min(List.Num(), Capacity(Which));
    if (!Count && !Shown[Index]) return;
    auto* Part = Layer(Which);
    if (!Part) return;

    static_assert(sizeof(FBody) == BodyTexels * sizeof(FVector4f));
    const int32 Rows = FMath::DivideAndRoundUp(FMath::Max(Count, Shown[Index]), RowBodies);
    const int32 Bytes = Rows * RowBodies * sizeof(FBody), Used = Count * sizeof(FBody);
    auto* Pixels = new uint8[Bytes];
    FMemory::Memcpy(Pixels, List.GetData(), Used);
    FMemory::Memzero(Pixels + Used, Bytes - Used);
    Write(*Bodies[Index], Pixels, Rows, sizeof(FVector4f));
    const bool bFirst = Shown[Index] == 0;
    Shown[Index] = Count;
#if WITH_DEV_AUTOMATION_TESTS
    if (Which != ELayer::Grains) Kept[Index] = List.Left(Count);
#endif

    // Each level of detail holds the first quarter of the bodies of the one before.
    int32 Level = 0;
    while (Level + 1 < Part->GetStaticMesh()->GetNumLODs() && Count <= Capacity(Which) >> (2 * (Level + 1))) ++Level;
    if (Part->ForcedLodModel != Level + 1) Part->SetForcedLodModel(Level + 1);
    if (const bool bSeen = Count > 0 && IsWanted(); Part->IsVisible() != bSeen) Part->SetVisibility(bSeen);
    if (Which == ELayer::Haze) LightHaze(*CastChecked<UMaterialInstanceDynamic>(Part->GetMaterial(0)), List.Left(Count), bFirst);
}

// The painted tier's bounce is laid over solid surfaces only, so there the haze carries its own share. Its square lamps stay out of the
// engine's light volume, so what they send into the middle of the haze is worked out here.
void UFrontRoomsBreakDust::LightHaze(UMaterialInstanceDynamic& Surface, TConstArrayView<FBody> Wisps, bool bFirst)
{
    const bool bPainted = !FrontRoomsTracedLight::IsLive();
    FrontRoomsSquareLamps::FReach Now;
    if (bPainted && !Wisps.IsEmpty() && GetWorld())
    {
        FVector4f Middle(ForceInitToZero);
        for (const FBody& Wisp : Wisps) Middle += FVector4f(FVector3f(Wisp.A) * Wisp.A.W, Wisp.A.W);
        if (Middle.W > 0.f)
            Now = FrontRoomsSquareLamps::PaintedLight(*GetWorld(), GetComponentTransform().TransformPosition(
                FVector(FVector3f(Middle) / Middle.W)), GetOwner());
    }
    // Eased, because the haze loses a lamp at once when it drifts behind a corner.
    const float Turn = bFirst ? 1.f : .15f;
    PaintedLamps.Sum += (Now.Sum - PaintedLamps.Sum) * Turn;
    PaintedLamps.Pull += (Now.Pull - PaintedLamps.Pull) * Turn;
    Surface.SetScalarParameterValue(TEXT("BreakAmbient"), bPainted ? .5f : 0.f);
    Surface.SetVectorParameterValue(TEXT("BreakLamps"), PaintedLamps.Sum);
    Surface.SetVectorParameterValue(TEXT("BreakLampsPull"), PaintedLamps.Pull);
}

void UFrontRoomsBreakDust::Reveal()
{
    for (int32 Index = 0; Index < Meshes.Num(); ++Index)
        if (Meshes[Index]) Meshes[Index]->SetVisibility(Shown[Index] > 0 && IsWanted());
    if (Floor) Floor->SetVisibility(IsWanted());
}

void UFrontRoomsBreakDust::Drop(ELayer Which)
{
    const int32 Index = static_cast<int32>(Which);
    if (!Meshes.IsValidIndex(Index) || !Meshes[Index]) return;
    Meshes[Index]->DestroyComponent();
    Meshes[Index] = nullptr;
    Bodies[Index] = nullptr;
    Shown[Index] = 0;
}

void UFrontRoomsBreakDust::Rest()
{
    Drop(ELayer::Grains);
    Drop(ELayer::Haze);
}

void UFrontRoomsBreakDust::OnComponentDestroyed(bool bDestroyingHierarchy)
{
    for (int32 Which = 0; Which < static_cast<int32>(ELayer::Count); ++Which) Drop(static_cast<ELayer>(Which));
    if (Floor) Floor->DestroyComponent();
    Floor = nullptr;
    FloorDensity = nullptr;
    Super::OnComponentDestroyed(bDestroyingHierarchy);
}

void UFrontRoomsBreakDust::ShowFloor(TConstArrayView<float> Density, FIntPoint Size, const FBox2D& Area, FLinearColor Colour,
    bool bHardFloor)
{
    if (Density.Num() != Size.X * Size.Y) return;
    if (!Floor)
    {
        auto* Surface = Load<UMaterialInterface>(TEXT("M_BreakFloorDust"));
        FloorDensity = Surface ? Blank(Size, PF_G8, TF_Bilinear) : nullptr;
        if (!FloorDensity) return;
        auto* Look = UMaterialInstanceDynamic::Create(Surface, this);
        Look->SetTextureParameterValue(TEXT("BreakFloor"), FloorDensity);
        Look->SetVectorParameterValue(TEXT("BreakFloorColour"), Colour);
        Look->SetScalarParameterValue(TEXT("BreakFloorHard"), bHardFloor ? 1.f : 0.f);
        Floor = NewObject<UDecalComponent>(GetOwner(), NAME_None, RF_Transient);
        Floor->SetupAttachment(this);
        // It looks straight down; the box is thin, so the dust stays off the walls and the leaf.
        const FVector2D Half = Area.GetExtent();
        Floor->DecalSize = FVector(3., Half.Y, Half.X);
        Floor->SetRelativeLocationAndRotation(FVector(Area.GetCenter(), 0.), FRotator(-90., 0., 0.));
        Floor->SetFadeScreenSize(0.f);
        Floor->SetDecalMaterial(Look);
        Floor->RegisterComponent();
    }
    auto* Pixels = new uint8[Density.Num()];
    for (int32 Index = 0; Index < Density.Num(); ++Index)
        Pixels[Index] = static_cast<uint8>(FMath::RoundToInt(FMath::Clamp(Density[Index], 0.f, 1.f) * 255.f));
    Write(*FloorDensity, Pixels, Size.Y, 1);
}
