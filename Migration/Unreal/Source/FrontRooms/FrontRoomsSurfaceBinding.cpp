#include "FrontRoomsSurfaceBinding.h"
#include "FrontRoomsPropForms.h"
#include "FrontRoomsPlacardPhosphor.h"
#include "FrontRoomsTitleDoorMaterials.h"
#include "FrontRoomsGlassMaterial.h"
#include "FrontRoomsDeskFob.h"
#include "FrontRoomsExitEnvironment.h"
#include "FrontRoomsRunArtMaterials.h"
#include "FrontRoomsRunFarShorePresentation.h"
#include "FrontRoomsRunDreamRunMaterials.h"

#if WITH_EDITOR
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "MaterialShaderPrecompileMode.h"
#include "MaterialShared.h"
#include "ShaderCompiler.h"
#include "Materials/MaterialInterface.h"
#include "Misc/App.h"
#endif

UMaterialInterface* FrontRoomsSurfaceBinding::PrepareForDraw(UMaterialInterface* Material)
{
#if WITH_EDITOR
    if (Material && FApp::CanEverRender())
    {
        const auto* Resource = Material->GetMaterialResource(GMaxRHIShaderPlatform);
        if (!Resource || !Resource->IsGameThreadShaderMapComplete())
        {
            // In the background, and then wait. Asked for at once, a shader map that nobody had wanted before compiles, but an editor
            // that builds shaders on demand never marks it as done and drops it without a word: the surface then draws black.
            Material->CacheShaders(EMaterialShaderPrecompileMode::Default);
            if (auto* Pending = Material->GetMaterialResource(GMaxRHIShaderPlatform);
                Pending && !Pending->IsGameThreadShaderMapComplete())
            {
                Pending->SubmitCompileJobs_GameThread(EShaderCompileJobPriority::High);
                Pending->FinishCompilation();
            }
        }

        TArray<UTexture*> Textures;
        Material->GetUsedTextures(Textures, {}, GMaxRHIShaderPlatform);
        for (UTexture* Texture : Textures)
        {
            // A complete shader can still sample the editor's two-by-two texture proxy.
            if (Texture && Texture->IsDefaultTexture()) Texture->BlockOnAnyAsyncBuild();
        }
    }
#endif
    return Material;
}

UStaticMesh* FrontRoomsSurfaceBinding::PrepareMeshForDraw(UStaticMesh* Mesh)
{
#if WITH_EDITOR
    if (Mesh && FApp::CanEverRender())
        for (const auto& Slot : Mesh->GetStaticMaterials())
            PrepareForDraw(Slot.MaterialInterface.Get());
#endif
    return Mesh;
}

#if WITH_EDITOR
#include "FrontRoomsDoorDamageMaterial.h"
#include "FrontRoomsDoorLeakMaterial.h"
#include "FrontRoomsDrySurfaceDetailShader.h"
#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsSquareLensMaterial.h"
#include "FrontRoomsWallEdgeShader.h"
#include "FrontRoomsCounterUse.h"
#include "FrontRoomsCartonShader.h"
#include "FrontRoomsPropUse.h"
#include "FrontRoomsDoorUse.h"
#include "FrontRoomsPoolTileMaterial.h"
#include "FrontRoomsLampSpecialMaterials.h"
#include "AssetRegistry/ARFilter.h"
#include "AssetRegistry/AssetRegistryModule.h"
#include "Dom/JsonObject.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture2D.h"
#include "Engine/Texture2DArray.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionAdd.h"
#include "Materials/MaterialExpressionCameraPositionWS.h"
#include "Materials/MaterialExpressionCameraVectorWS.h"
#include "Materials/MaterialExpressionComponentMask.h"
#include "Materials/MaterialExpressionConstant.h"
#include "Materials/MaterialExpressionConstant2Vector.h"
#include "Materials/MaterialExpressionConstant3Vector.h"
#include "Materials/MaterialExpressionConstant4Vector.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialExpressionIsOrthographic.h"
#include "Materials/MaterialExpressionLinearInterpolate.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionNormalize.h"
#include "Materials/MaterialExpressionOneMinus.h"
#include "Materials/MaterialExpressionPixelNormalWS.h"
#include "Materials/MaterialExpressionSaturate.h"
#include "Materials/MaterialExpressionScalarParameter.h"
#include "Materials/MaterialExpressionTextureCoordinate.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionTextureSampleParameter2D.h"
#include "Materials/MaterialExpressionTextureObject.h"
#include "Materials/MaterialExpressionTextureObjectParameter.h"
#include "Materials/MaterialExpressionTransform.h"
#include "Materials/MaterialExpressionObjectPositionWS.h"
#include "Materials/MaterialExpressionTransformPosition.h"
#include "Materials/MaterialExpressionUtils.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Materials/MaterialExpressionVertexInterpolator.h"
#include "Materials/MaterialExpressionVertexNormalWS.h"
#include "Materials/MaterialExpressionWorldPosition.h"
#include "Materials/MaterialInterface.h"
#include "Misc/PackageName.h"
#include "Misc/SecureHash.h"
#include "Serialization/JsonSerializer.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#include "UObject/UnrealType.h"

namespace FrontRoomsSurfaceBinding
{
namespace
{
    constexpr TCHAR MaterialRoot[] = TEXT("/Game/FrontRooms/UnityImported/Materials");
    constexpr TCHAR GeneratedTag[] = TEXT("FrontRooms.SurfaceProfile");
    constexpr TCHAR FingerprintTag[] = TEXT("FrontRooms.SurfaceFingerprint");

    // Matches the authored Unity wall-fixture defaults. Prefer an exact
    // profile once it exists and keep other unknown slots explicitly unmapped.
    const TMap<FName, FName> SlotAliases
    {
        { FName(TEXT("Prop_NylonIvory")), FName(TEXT("Prop_PlasticPutty")) },
        { FName(TEXT("Prop_ThermosetIvory")), FName(TEXT("Prop_PlasticBeige")) },
        { FName(TEXT("LampOpt_Trim")), FName(TEXT("Troffer_Trim")) },
        { FName(TEXT("LampOpt_L03_Lens")), FName(TEXT("Troffer_L03_Lens")) },
        { FName(TEXT("LampOpt_L11_Lens")), FName(TEXT("Troffer_L11_Lens")) }
    };

    struct FTextureInput
    {
        UTexture2D* Texture = nullptr;
        FVector2D Scale = FVector2D::UnitVector;
        FVector2D Offset = FVector2D::ZeroVector;
        bool bSupplied = false;
    };

    struct FMacroWearSettings
    {
        FTextureInput Map;
        FLinearColor StainColor = FLinearColor::White;
        float Tone = .35f;
        float Dirt = .25f;
        float Stain = 0.f;
        float Wet = 0.f;
        float FloorGrime = 0.f;
        float CeilingGrime = 0.f;
        float FloorGrimeHeight = .35f;
        float CeilingHeight = 2.9f;

        bool IsEnabled() const
        {
            return Tone != 0.f || Dirt != 0.f || Stain != 0.f || Wet != 0.f ||
                FloorGrime != 0.f || CeilingGrime != 0.f;
        }
    };

    struct FDryDetailSettings
    {
        static constexpr float HandledMetal = 100.f;
        FTextureInput Relief;
        FTextureInput Marks;
        FLinearColor Kind = FLinearColor::Transparent;
        FLinearColor A = FLinearColor::Transparent;
        FLinearColor B = FLinearColor::Transparent;
        FLinearColor C = FLinearColor::Transparent;

        bool IsDrywallOrVct() const { return Kind.R == 1.f || Kind.R == 10.f; }
        bool IsCarpetOrCeiling() const { return Kind.R == 2.f || Kind.R == 3.f || Kind.R == 8.f; }
        bool IsPaintedBlock() const { return Kind.R == 9.f; }
        bool IsFabric() const { return Kind.R == 4.f; }
        bool IsCove() const { return Kind.R == 7.f; }
        bool IsPropFinish() const { return IsFabric() || Kind.R == 5.f || Kind.R == 6.f; }
        bool IsFineOnly() const { return Kind.R == 99.f && Kind.B > 0.f; }
        // Not a Unity kind: bare metal, which is one flat value there.
        bool IsHandledMetal() const { return Kind.R == HandledMetal; }
        bool UsesReliefMap() const
        {
            return IsDrywallOrVct() || IsPaintedBlock() || IsFineOnly() || IsHandledMetal() || ((Kind.R == 5.f || IsCove()) && Kind.B > 0.f);
        }
        bool UsesWearMap() const { return IsEnabled() && !IsFineOnly() && !IsFabric() && !IsHandledMetal(); }
        bool IsEnabled() const
        {
            return IsDrywallOrVct() || IsCarpetOrCeiling() || IsPropFinish() || IsPaintedBlock() || IsCove() || IsFineOnly() || IsHandledMetal();
        }
    };

    constexpr TCHAR StationRail[] = TEXT("Station_CrashRail");
    constexpr TCHAR RunRail[] = TEXT("RunB_BumperVinyl");

    struct FLeafWearSettings
    {
        FTextureInput Map;
        FLinearColor Rect = FLinearColor(0.f, 0.f, .8364701f, .3789314f);
        FLinearColor Chip = FLinearColor::Black;
        bool bEnabled = false;
    };

    struct FDoorDamageSettings
    {
        FTextureInput Onset;
        FTextureInput Normal;
        FLinearColor Rect = FLinearColor(.595f, .8f, 2.5f, 1.6666667f);
        FLinearColor Fines = FLinearColor(.38f, .25f, .13f);
        float Stage = 0.f;
        bool bEnabled = false;
    };

    struct FProfileInputs
    {
        FString Name;
        FString Identity;
        FString Fingerprint;
        FMacroWearSettings MacroWear;
        FLeafWearSettings LeafWear;
        FDoorDamageSettings Damage;
        FDryDetailSettings DryDetail;
        FrontRoomsPoolTileMaterial::FSettings PoolTile;
        FTextureInput PoolTileFace;
        bool bFixtureLens = false;
        bool bRelayLens = false;
        bool bPlacard = false;
        bool bPlacardLens = false;
        bool bGlass = false;
        TSharedPtr<FJsonObject> GlassProfile;
        FTextureInput GlassGrime;
        bool bMasked = false;
        bool bPackedCavity = false;
        bool bPackedMetallic = false;
        bool bThinLaminate = false;
        FLinearColor Transmission = FLinearColor::Black;
        bool bPrintedPaper = false;
        bool bMeshUv = false;
        bool bDreamRunDatum = false;
        bool bFarShoreProjection = false;
        bool bFarShoreDrive = false;
        bool bPlanarSnap = false;
        bool bWallEdge = false;
        bool bWallBaseStrip = false;
        bool bKickPlate = false;
        UTexture2D* HandMarks = nullptr;
        UTexture2D* PrintMarks = nullptr;
        bool bCeilingTiles = false;
        FrontRoomsDoorUse::EFinish DoorUse = FrontRoomsDoorUse::EFinish::None;
        UTexture2DArray* PrintFrames = nullptr;
        UTexture2DArray* CueFrames = nullptr;
        FLinearColor BaseColor = FLinearColor::White;
        FLinearColor Emission = FLinearColor::Black;
        FLinearColor InkGround = FLinearColor(0.8235f, 0.7608f, 0.4863f);
        FLinearColor InkMid = FLinearColor(0.6745f, 0.6039f, 0.3216f);
        FLinearColor InkDeep = FLinearColor(0.4627f, 0.4157f, 0.2039f);
        FLinearColor InkCream = FLinearColor(0.8902f, 0.8353f, 0.5804f);
        FLinearColor TileSize = FLinearColor(1.0f, 1.0f, 0.0f);
        FLinearColor PrintSheet = FLinearColor(0.35f, 4.0f, 13.0f);
        FLinearColor PrintStrip = FLinearColor(0.035f, 0.04f, 0.05f);
        FLinearColor PrintSeam = FLinearColor(10.f, .6f, .8f, .1f);
        FLinearColor PrintSheen = FLinearColor(.12f, .12f, .12f, .03f);
        FLinearColor PrintRelief = FLinearColor(2.f, .8f, 1.5f, 0.f);
        float PrintWeight = 0.0f;
        float Metallic = 0.0f;
        float Smoothness = 0.5f;
        float NormalStrength = 1.0f;
        float CavityStrength = 0.0f;
        float Opacity = 1.0f;
        float Cutoff = 0.5f;
        FTextureInput LampField;
        FLinearColor LampWeights = FLinearColor(1.f, 1.f, 0.f, 0.f);
        bool bLampField = false;
        FTextureInput Albedo;
        FTextureInput Normal;
        FTextureInput SmoothnessMap;
        FTextureInput Emissive;
        FTextureInput PlacardRoomAlbedo;
        FTextureInput PlacardRoomMask;
        FTextureInput PlacardPhase0Albedo;
        FTextureInput PlacardPhase0Mask;
        FTextureInput Print;
        FTextureInput Paper;
        FTextureInput Substrate;

        bool UsesWallMatchParameters() const
        {
            return bPackedCavity && !bMeshUv &&
                (Name.StartsWith(TEXT("L0_Wallpaper")) || Name.StartsWith(TEXT("Office_Wall")));
        }
        TArray<FString> DeferredTextureProperties;
    };

    TSharedPtr<FJsonObject> ObjectField(const FJsonObject& Value, const TCHAR* Key)
    {
        const TSharedPtr<FJsonObject>* Entry = nullptr;
        return Value.TryGetObjectField(Key, Entry) && Entry != nullptr ? *Entry : nullptr;
    }

    float Number(const TSharedPtr<FJsonObject>& Value, const TCHAR* Key, float Fallback)
    {
        double Result = 0.0;
        return Value.IsValid() && Value->TryGetNumberField(Key, Result) && FMath::IsFinite(Result)
            ? static_cast<float>(Result) : Fallback;
    }

    FLinearColor Color(const TSharedPtr<FJsonObject>& Value, const TCHAR* Key, const FLinearColor& Fallback)
    {
        const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
        if (!Value.IsValid() || !Value->TryGetArrayField(Key, Entries) || Entries == nullptr || Entries->Num() != 4)
        {
            return Fallback;
        }
        float Components[4];
        for (int32 Index = 0; Index < 4; ++Index)
        {
            if (!(*Entries)[Index]->TryGetNumber(Components[Index]) || !FMath::IsFinite(Components[Index])) return Fallback;
        }
        return FLinearColor(Components[0], Components[1], Components[2], Components[3]);
    }

    FVector2D Pair(const FJsonObject& Value, const TCHAR* Key, const FVector2D& Fallback)
    {
        const TArray<TSharedPtr<FJsonValue>>* Entries = nullptr;
        double X, Y;
        return Value.TryGetArrayField(Key, Entries) && Entries != nullptr && Entries->Num() == 2
            && (*Entries)[0]->TryGetNumber(X) && (*Entries)[1]->TryGetNumber(Y) && FMath::IsFinite(X) && FMath::IsFinite(Y)
            ? FVector2D(X, Y) : Fallback;
    }

    FLinearColor LinearSurfaceColor(FLinearColor Value)
    {
        const auto Decode = [](float Channel)
        {
            return Channel <= 0.04045f ? Channel / 12.92f : FMath::Pow((Channel + 0.055f) / 1.055f, 2.4f);
        };
        return FLinearColor(Decode(Value.R), Decode(Value.G), Decode(Value.B), Value.A);
    }

    void ReadMacroWear(const TSharedPtr<FJsonObject>& Scalars, const TSharedPtr<FJsonObject>& Colors,
        FMacroWearSettings& Wear)
    {
        Wear.Tone = Number(Scalars, TEXT("_MacroTone"), Wear.Tone);
        Wear.Dirt = Number(Scalars, TEXT("_MacroDirt"), Wear.Dirt);
        Wear.Stain = Number(Scalars, TEXT("_StainStrength"), Wear.Stain);
        Wear.Wet = Number(Scalars, TEXT("_WetStrength"), Wear.Wet);
        Wear.FloorGrime = Number(Scalars, TEXT("_FloorGrime"), Wear.FloorGrime);
        Wear.CeilingGrime = Number(Scalars, TEXT("_CeilingGrime"), Wear.CeilingGrime);
        Wear.FloorGrimeHeight = Number(Scalars, TEXT("_FloorGrimeHeight"), Wear.FloorGrimeHeight);
        Wear.CeilingHeight = Number(Scalars, TEXT("_CeilingHeight"), Wear.CeilingHeight);
        const FLinearColor RawStain = Color(Colors, TEXT("_StainColor"), FLinearColor(.42f, .31f, .16f, 1.f));
        Wear.StainColor = LinearSurfaceColor(RawStain);
    }

    constexpr const TCHAR* ReceptionDamageProfiles[]={TEXT("Prop_SteelBrown_Damage_M"),
        TEXT("Prop_SteelBrown_Damage_D1"),TEXT("Prop_SteelBrown_Damage_D2"),TEXT("Prop_SteelBrown_Damage_TORN")};

    int32 ReceptionDamageIndex(const FString& Name)
    {
        for (int32 Index=0;Index<UE_ARRAY_COUNT(ReceptionDamageProfiles);++Index)
            if (Name==ReceptionDamageProfiles[Index]) return Index;
        return INDEX_NONE;
    }

    bool ReadInputs(const TSharedRef<FJsonObject>& Value, FProfileInputs& Profile, FString& Error)
    {
        if (!Value->TryGetStringField(TEXT("name"), Profile.Name) || Profile.Name.IsEmpty() ||
            !Value->TryGetStringField(TEXT("source"), Profile.Identity) || Profile.Identity.IsEmpty())
        {
            Error = TEXT("material profile is missing name or source");
            return false;
        }

        Profile.bFixtureLens = FrontRoomsLampLens::IsFixtureProfile(Profile.Name);
        Profile.bRelayLens = Profile.Name == TEXT("Creature_LensOpal");
        Profile.bPlacard = Profile.Name == TEXT("Prop_EvacPlan");
        FString SourceShader;
        Value->TryGetStringField(TEXT("shaderGuid"), SourceShader);
        Profile.bGlass = SourceShader == TEXT("13d6ede322bfb428b87e9878b8586c28");
        if (Profile.bGlass) Profile.GlassProfile = Value;
        Profile.bPackedCavity = SourceShader == TEXT("38dd6d7df75f84369b8237ac8848106c");
        const TSharedPtr<FJsonObject> Scalars = ObjectField(*Value, TEXT("scalarParameters"));
        const TSharedPtr<FJsonObject> Colors = ObjectField(*Value, TEXT("colorParameters"));
        const TSharedPtr<FJsonObject> Parameters = ObjectField(*Value, TEXT("ueParameters"));
        Profile.bPlacardLens = Profile.Name == TEXT("Prop_LensNonGlare");
        if (Profile.bPlacardLens &&
            (SourceShader != TEXT("933532a4fcc9baf4fa0491de14d08ed7") ||
                Number(Scalars, TEXT("_Surface"), 0.f) != 1.f || Number(Scalars, TEXT("_ZWrite"), 1.f) != 0.f ||
                Number(Scalars, TEXT("_SrcBlend"), 0.f) != 1.f || Number(Scalars, TEXT("_DstBlend"), 0.f) != 10.f))
        {
            Error = TEXT("Prop_LensNonGlare requires the original one-sided premultiplied lens surface");
            return false;
        }
        Profile.BaseColor = Color(Parameters, TEXT("BaseColor"), Color(Colors, TEXT("_Color"), FLinearColor::White));
        Profile.Emission = Color(Parameters, TEXT("EmissiveColor"), Color(Colors, TEXT("_EmissionColor"), FLinearColor::Black));
        Profile.Metallic = FMath::Clamp(Number(Parameters, TEXT("Metallic"), 0.0f), 0.0f, 1.0f);
        Profile.Smoothness = Number(Scalars, TEXT("_Smoothness"), 1.0f - Number(Parameters, TEXT("Roughness"), 0.5f));
        Profile.NormalStrength = FMath::Max(0.0f, Number(Scalars, TEXT("_BumpScale"), 1.0f));
        Profile.CavityStrength = FMath::Clamp(Number(Scalars, TEXT("_OcclusionStrength"), 0.0f), 0.0f, 1.0f);
        Profile.bMasked = !Profile.bGlass && Number(Scalars, TEXT("_AlphaClip"), 0.0f) > 0.5f;
        Profile.Cutoff = FMath::Clamp(Number(Parameters, TEXT("OpacityMaskClipValue"), 0.5f), 0.0f, 1.0f);
        Profile.Opacity = FMath::Clamp(Profile.bGlass ? Number(Scalars, TEXT("_AlphaFace"), 0.2f) : Profile.BaseColor.A, 0.0f, 1.0f);
        if (Number(Scalars, TEXT("_UseEmission"), 1.0f) < 0.5f) Profile.Emission = FLinearColor::Black;
        const bool bBrokenGlass = Profile.Name == TEXT("Glass_Edge") || Profile.Name == TEXT("Glass_Shard");
        if (bBrokenGlass) Profile.BaseColor = LinearSurfaceColor(Profile.BaseColor);
        if (Profile.bPackedCavity)
        {
            // ShaderLab Color swatches are authored in sRGB; tile vectors are in metres.
            Profile.BaseColor = LinearSurfaceColor(Profile.BaseColor);
            ReadMacroWear(Scalars, Colors, Profile.MacroWear);
            Profile.bLampField = Number(Scalars, TEXT("_UseLampField"), 0.f) > .5f;
            if (Profile.bLampField) Profile.LampWeights = Color(Colors, TEXT("_LampField"), Profile.LampWeights);
            Profile.bPackedMetallic = Profile.Metallic > 0.f && Number(Scalars, TEXT("_UseSheen"), 0.f) > .5f;
            Profile.bThinLaminate = Number(Scalars, TEXT("_UseTranslucent"), 0.f) > .5f;
            if (Profile.bThinLaminate)
            {
                // Light from straight behind leaves the source's sheet as amount * (1 + 2 * glow / (power + 2)) of the tint.
                // Unreal's two-sided lobe passes on two thirds of its subsurface colour there.
                const FLinearColor Sheet = Color(Colors, TEXT("_TransParams"), FLinearColor(.6f, .35f, .25f, 4.f));
                Profile.Transmission = LinearSurfaceColor(Color(Colors, TEXT("_TransTint"), FLinearColor(.55f, .85f, .82f))) *
                    (1.5f * Sheet.R * (1.f + 2.f * Sheet.B / (Sheet.A + 2.f)));
                Profile.Transmission.A = 1.f;
            }
            Profile.TileSize = Color(Colors, TEXT("_TileSize"), Profile.TileSize);
            Profile.bMeshUv = Number(Scalars, TEXT("_MeshUV"), 0.0f) > 0.5f;
            auto& Tile = Profile.PoolTile;
            Tile.bEnabled = Number(Scalars, TEXT("_UseTile"), 0.f) > .5f;
            if (Tile.bEnabled)
            {
                Tile.Grid = Color(Colors, TEXT("_TileGrid"), Tile.Grid);
                Tile.Joint = Color(Colors, TEXT("_TileEdge"), Tile.Joint);
                Tile.Form = Color(Colors, TEXT("_TileForm"), Tile.Form);
                Tile.Form2 = Color(Colors, TEXT("_TileForm2"), Tile.Form2);
                Tile.Lot = Color(Colors, TEXT("_TileLot"), Tile.Lot);
                Tile.Edge = LinearSurfaceColor(Color(Colors, TEXT("_EdgeColor"), FLinearColor(.80f, .81f, .80f)));
                Tile.Grout = LinearSurfaceColor(Color(Colors, TEXT("_GroutColor"), FLinearColor(.66f, .70f, .67f)));
                Tile.Dirt = LinearSurfaceColor(Color(Colors, TEXT("_DirtColor"), FLinearColor(.36f, .33f, .27f)));
                Tile.Wear = Number(Scalars, TEXT("_TileWear"), Tile.Wear);
                Tile.Shade = Number(Scalars, TEXT("_TileShade"), Tile.Shade);
            }
            Profile.LeafWear.bEnabled = Profile.bMeshUv && Number(Scalars, TEXT("_UseLeafWear"), 0.f) > .5f;
            if (Profile.LeafWear.bEnabled)
            {
                Profile.LeafWear.Rect = Color(Colors, TEXT("_FR_LeafWearRect"), Profile.LeafWear.Rect);
                Profile.LeafWear.Chip = LinearSurfaceColor(Color(Colors, TEXT("_FR_LeafWearChip"),
                    FLinearColor(.27f, .181f, .117f)));
            }
            auto& Damage = Profile.Damage;
            Damage.bEnabled = Number(Scalars, TEXT("_UseDamage"), 0.f) > .5f;
            if (Damage.bEnabled)
            {
                Damage.Stage = Number(Scalars, TEXT("_FR_DamageStage"), 0.f);
                Damage.Rect = Color(Colors, TEXT("_FR_DamageRect"), Damage.Rect);
                Damage.Fines = Color(Colors, TEXT("_FR_DamageFines"), Damage.Fines);
                // RG7 A8 records its shop-primer swatch in sRGB before ShaderLab uploads it.
                if (ReceptionDamageIndex(Profile.Name)!=INDEX_NONE) Damage.Fines=LinearSurfaceColor(Damage.Fines);
            }
            Profile.bPlanarSnap = Number(Scalars, TEXT("_FR_PlanarSnap"), 0.0f) > 0.5f;
            if (Number(Scalars, TEXT("_UseDetail"), 0.f) > .5f)
            {
                auto& Dry = Profile.DryDetail;
                Dry.Kind = Color(Colors, TEXT("_DetailKind"), Dry.Kind);
                if (Dry.IsEnabled())
                {
                    Dry.A = Color(Colors, TEXT("_DetailA"), Dry.A);
                    Dry.B = Color(Colors, TEXT("_DetailB"), Dry.B);
                    Dry.C = Color(Colors, TEXT("_DetailC"), Dry.C);
                }
                else if (Dry.Kind.R != 99.f)
                {
                    Error = FString::Printf(TEXT("surface detail kind %g has no Unreal counterpart"), Dry.Kind.R);
                    return false;
                }
            }
        }
        Profile.bPrintedPaper = Profile.bPackedCavity && Number(Scalars, TEXT("_UsePrint"), 0.0f) > 0.5f;
        if (Profile.bPrintedPaper)
        {
            Profile.InkGround = LinearSurfaceColor(Color(Colors, TEXT("_InkGround"), Profile.InkGround));
            Profile.InkMid = LinearSurfaceColor(Color(Colors, TEXT("_InkMid"), Profile.InkMid));
            Profile.InkDeep = LinearSurfaceColor(Color(Colors, TEXT("_InkDeep"), Profile.InkDeep));
            Profile.InkCream = LinearSurfaceColor(Color(Colors, TEXT("_InkCream"), Profile.InkCream));
            Profile.PrintSheet = Color(Colors, TEXT("_SheetParams"), Profile.PrintSheet);
            Profile.PrintStrip = Color(Colors, TEXT("_StripVar"), Profile.PrintStrip);
            Profile.PrintWeight = Number(Scalars, TEXT("_PrintAmount"), 1.0f);
            Profile.PrintSeam = Color(Colors, TEXT("_SeamParams"), Profile.PrintSeam);
            Profile.PrintSheen = Color(Colors, TEXT("_WearSheen"), Profile.PrintSheen);
            Profile.PrintRelief = FLinearColor(Number(Scalars, TEXT("_EmbossShade"), Profile.PrintRelief.R),
                Number(Scalars, TEXT("_SubstrateScale"), Profile.PrintRelief.G),
                Number(Scalars, TEXT("_SubstrateShade"), Profile.PrintRelief.B), 0.f);
            Profile.PrintFrames = LoadObject<UTexture2DArray>(nullptr,
                TEXT("/Game/FrontRooms/RuntimeMaterials/Print/FR_Print_HardEdge.FR_Print_HardEdge"),
                nullptr, LOAD_NoWarn | LOAD_Quiet);
            Profile.CueFrames = LoadObject<UTexture2DArray>(nullptr,
                TEXT("/Game/FrontRooms/RuntimeMaterials/Print/FR_Cue_HardEdge.FR_Cue_HardEdge"),
                nullptr, LOAD_NoWarn | LOAD_Quiet);
        }

        const TArray<TSharedPtr<FJsonValue>>* Textures = nullptr;
        if (Value->TryGetArrayField(TEXT("textures"), Textures) && Textures != nullptr)
        {
            for (const TSharedPtr<FJsonValue>& TextureValue : *Textures)
            {
                const TSharedPtr<FJsonObject>* Entry = nullptr;
                FString Property, Channel;
                if (!TextureValue->TryGetObject(Entry) || Entry == nullptr || !Entry->IsValid() ||
                    !(*Entry)->TryGetStringField(TEXT("property"), Property))
                {
                    Error = TEXT("texture property record is invalid");
                    return false;
                }
                (*Entry)->TryGetStringField(TEXT("channel"), Channel);

                FTextureInput* Input = nullptr;
                if (Profile.LeafWear.bEnabled && Property == TEXT("_FR_LeafWearMap")) Input = &Profile.LeafWear.Map;
                else if (Profile.Damage.bEnabled && Property == TEXT("_FR_DamageMap")) Input = &Profile.Damage.Onset;
                else if (Profile.Damage.bEnabled && Property == TEXT("_FR_DamageNormal")) Input = &Profile.Damage.Normal;
                else if (Profile.bLampField && Property == TEXT("_LampFieldMap")) Input = &Profile.LampField;
                else if (Profile.PoolTile.bEnabled && Profile.PoolTile.UsesFaceMap() && Property == TEXT("_TileFaceMap"))
                    Input = &Profile.PoolTileFace;
                else if (Profile.bPackedCavity && Property == TEXT("_MacroMap")) Input = &Profile.MacroWear.Map;
                else if (Profile.DryDetail.UsesReliefMap() && Property == TEXT("_DetailMap")) Input = &Profile.DryDetail.Relief;
                else if (Profile.DryDetail.UsesWearMap() && Property == TEXT("_WearMap")) Input = &Profile.DryDetail.Marks;
                else if (Profile.bPrintedPaper && Property == TEXT("_BaseMap") && Channel == TEXT("M")) Input = &Profile.Paper;
                else if (Profile.bPrintedPaper && Property == TEXT("_SubstrateMap")) Input = &Profile.Substrate;
                else if (!Profile.bPrintedPaper && (Property == TEXT("_BaseMap") || Property == TEXT("_MainTex"))) Input = &Profile.Albedo;
                else if (Property == TEXT("_BumpMap") || Property == TEXT("_NormalMap") || (Profile.bGlass && Property == TEXT("_SmearNormal"))) Input = &Profile.Normal;
                else if (Profile.bGlass && Property == TEXT("_GrimeMap")) Input = &Profile.GlassGrime;
                else if ((Profile.bPackedCavity && Property == TEXT("_MaskMap")) || (Property == TEXT("_SmoothnessMap") && Channel == TEXT("S"))) Input = &Profile.SmoothnessMap;
                else if (Property == TEXT("_EmissionMap") && (Profile.bFixtureLens || Profile.bRelayLens || Profile.bPlacard ||
                    FrontRoomsRunArt::HasFixtureEmissionDrive(Profile.Name) || !Profile.Emission.Equals(FLinearColor::Black))) Input = &Profile.Emissive;
                else if (Profile.bPrintedPaper && Property == TEXT("_PrintTex") && Channel == TEXT("P")) Input = &Profile.Print;

                if (Input == nullptr || Input->bSupplied)
                {
                    Profile.DeferredTextureProperties.Add(Property);
                    continue;
                }
                FString Package;
                if (!(*Entry)->TryGetStringField(TEXT("ueAsset"), Package) ||
                    !Package.StartsWith(TEXT("/Game/FrontRooms/UnityImported/Textures/")) ||
                    (Input->Texture = LoadObject<UTexture2D>(nullptr, *Package)) == nullptr)
                {
                    Error = FString::Printf(TEXT("could not load mapped texture for %s: %s"), *Property, *Package);
                    return false;
                }
                Input->bSupplied = true;
                Input->Scale = Pair(**Entry, TEXT("scale"), FVector2D::UnitVector);
                Input->Offset = Pair(**Entry, TEXT("offset"), FVector2D::ZeroVector);
            }
        }

        if (Profile.bPlacard)
        {
            // The two station masks are authored sRGB, so sampling decodes them to linear.
            // The generic mask already stores linear values and keeps its separate sampler.
            const auto LoadStationImage = [](FTextureInput& Input, const TCHAR* Name)
            {
                const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Textures/%s.%s"), Name, Name);
                Input.Texture = LoadObject<UTexture2D>(nullptr, *Path);
                return Input.Texture && Input.Texture->SRGB && !Input.Texture->IsNormalMap();
            };
            if (!Profile.Albedo.Texture || !Profile.Emissive.Texture || Profile.Emissive.Texture->SRGB ||
                !LoadStationImage(Profile.PlacardRoomAlbedo, TEXT("Prop_EvacPlan_A_Room")) ||
                !LoadStationImage(Profile.PlacardRoomMask, TEXT("Prop_EvacPlan_E_Room")) ||
                !LoadStationImage(Profile.PlacardPhase0Albedo, TEXT("Prop_EvacPlan_A_RoomPhase0")) ||
                !LoadStationImage(Profile.PlacardPhase0Mask, TEXT("Prop_EvacPlan_E_RoomPhase0")))
            {
                Error = TEXT("the original placard needs a linear generic mask and both sRGB station prints and masks");
                return false;
            }
        }

        // Hands, cloths and keys have been over every bare metal: hairlines, finger grease and a little tarnish. The map averages
        // to nothing, so colour and gloss stay the material's own. A metal with a map of its own keeps that one.
        if (Profile.bPackedCavity && Profile.bMeshUv && !Profile.bGlass && !Profile.bMasked && Profile.Metallic >= .45f &&
            !Profile.Albedo.Texture && !Profile.Normal.Texture && !Profile.SmoothnessMap.Texture &&
            !Profile.PoolTile.bEnabled && !Profile.LeafWear.bEnabled && !Profile.DryDetail.IsEnabled())
        {
            Profile.DryDetail.Kind = FLinearColor(FDryDetailSettings::HandledMetal, .5f, 1.f, 0.f);
            Profile.DryDetail.Relief.Texture = LoadObject<UTexture2D>(nullptr,
                TEXT("/Game/FrontRooms/UnityImported/Textures/Metal_Handled_D.Metal_Handled_D"));
        }

        if (Profile.DryDetail.IsEnabled())
        {
            const auto HasLinearChannels = [](const FTextureInput& Input)
            {
                return Input.Texture && !Input.Texture->SRGB && !Input.Texture->IsNormalMap()
                    && !Input.Texture->CompressionNoAlpha;
            };
            if ((Profile.DryDetail.UsesWearMap() && !HasLinearChannels(Profile.DryDetail.Marks)) ||
                (Profile.DryDetail.UsesReliefMap() && !HasLinearChannels(Profile.DryDetail.Relief)))
            {
                if (Profile.DryDetail.IsPropFinish())
                    Error = TEXT("the authored prop finish requires its packed linear wear and any active relief texture");
                else if (Profile.DryDetail.IsPaintedBlock())
                    Error = TEXT("painted concrete block requires the original relief and foot-wear maps in linear space");
                else if (Profile.DryDetail.IsDrywallOrVct())
                    Error = TEXT("the authored drywall or VCT detail requires both linear packed relief and wear textures");
                else if (Profile.DryDetail.IsFineOnly())
                    Error = TEXT("the prismatic diffuser requires its linear RGBA fine-relief texture");
                else if (Profile.DryDetail.IsHandledMetal())
                    Error = TEXT("bare metal requires Metal_Handled_D: import Migration/Unreal/SourceArt and apply the texture settings first");
                else
                    Error = TEXT("the authored carpet or ceiling detail requires its linear packed stains texture");
                return false;
            }
        }
        if (Profile.PoolTile.bEnabled)
        {
            const auto LinearData = [](const UTexture2D* Texture)
            {
                return Texture && !Texture->SRGB && !Texture->IsNormalMap();
            };
            const auto& Tile = Profile.PoolTile;
            if (!LinearData(Profile.Albedo.Texture) || !LinearData(Profile.SmoothnessMap.Texture) ||
                Profile.SmoothnessMap.Texture->CompressionNoAlpha ||
                (Tile.UsesFaceMap() && (!LinearData(Profile.PoolTileFace.Texture) || Profile.PoolTileFace.Texture->CompressionNoAlpha)) ||
                (!Tile.UsesFaceMap() && (!Profile.Normal.Texture || !Profile.Normal.Texture->IsNormalMap() || Profile.Normal.Texture->SRGB)) ||
                Tile.Grid.R < 1.f || Tile.Grid.G < 1.f || Profile.TileSize.R <= 0.f || Profile.TileSize.G <= 0.f ||
                (Tile.UsesFaceMap() && (Tile.Joint.G <= 0.f || Tile.Joint.B <= 0.f || Tile.Joint.A <= 0.f)))
            {
                Error = TEXT("authored pool tile requires metric dimensions, linear packed data/mask, and its original face or normal map");
                return false;
            }
        }
        if (Profile.bLampField && (!Profile.LampField.Texture || Profile.LampField.Texture->SRGB ||
            Profile.LampField.Texture->CompressionNoAlpha || Profile.LampField.Texture->IsNormalMap()))
        {
            Error = TEXT("the exit sign requires its linear RGBA lamp field and transmission channel");
            return false;
        }
        if (Profile.LeafWear.bEnabled &&
            (!Profile.LeafWear.Map.Texture || Profile.LeafWear.Map.Texture->SRGB || Profile.LeafWear.Map.Texture->CompressionNoAlpha))
        {
            Error = TEXT("door leaf wear requires its authored linear RGBA mask");
            return false;
        }
        if (Profile.Damage.bEnabled)
        {
            const auto& Damage = Profile.Damage;
            const UTexture2D* Onset = Damage.Onset.Texture;
            const UTexture2D* Relief = Damage.Normal.Texture;
            if (Damage.Stage < .25f || Damage.Stage > 1.f || Damage.Rect.B <= 0.f || Damage.Rect.A <= 0.f ||
                !Onset || Onset->SRGB || Onset->IsNormalMap() || Onset->CompressionNoAlpha ||
                !Relief || Relief->SRGB || !Relief->IsNormalMap())
            {
                Error = TEXT("door damage requires its authored stage, leaf rect, linear RGBA onset and linear normal");
                return false;
            }
        }
        if (Profile.bPrintedPaper && (!Profile.Paper.Texture || !Profile.Print.Texture))
        {
            Error = TEXT("printed surface requires its packed paper and ink textures");
            return false;
        }
        if (Profile.bPrintedPaper && (!Profile.Normal.Texture || !Profile.Normal.Texture->IsNormalMap() ||
            !Profile.Substrate.Texture || !Profile.Substrate.Texture->IsNormalMap()))
        {
            Error = TEXT("hung paper requires its emboss normal and the normal of the wall under it");
            return false;
        }
        // Include bindings in the fingerprint as well as the Unity source material.
        // A changed asset path must refresh the graph even for an unchanged .mat.
        FString Serialized = TEXT("FrontRooms native PBR graph version 1\n");
        if (Profile.Name == TEXT("Prop_WireMesh") &&
            SourceShader == TEXT("933532a4fcc9baf4fa0491de14d08ed7") &&
            Profile.Albedo.Texture && Profile.Normal.Texture)
        {
            // URP Lit passes BaseMap UVs to SampleNormal. The serialized BumpMap ST is unused there.
            Profile.Normal.Scale = Profile.Albedo.Scale;
            Profile.Normal.Offset = Profile.Albedo.Offset;
            Serialized += TEXT("Wire mesh shared URP Lit base-map UVs version 1\n");
        }
        if (Profile.Name == TEXT("Prop_KeyTagNo")) Serialized += TEXT("Key tag atlas transform version 1\n");
        if (Profile.GlassProfile) Serialized += FrontRoomsGlassMaterial::Version();
        if (bBrokenGlass) Serialized += TEXT("Decoded fracture glass colour version 1\n");
        if (Profile.bFixtureLens) Serialized += TEXT("Fixture lens instance RGB version 1\n");
        if (Profile.bRelayLens) Serialized += TEXT("Relay lens material parameter version 1\n");
        if (FrontRoomsRunArt::HasFixtureEmissionDrive(Profile.Name)) Serialized += TEXT("Run corridor per-fixture emission version 1\n");
        if (Profile.bPlacard) Serialized += TEXT("Evacuation room sheet and phosphor sampler settings version 2\n");
        if (Profile.bPackedCavity) Serialized += TEXT("Shared metre UV, surface normal and macro wear version 2\n");
        if (Profile.UsesWallMatchParameters()) Serialized += TEXT("Per-plate wall match projection and bump version 1\n");
        if (Profile.PoolTile.bEnabled) Serialized += TEXT("Authored pool ceramic DishDeep and moulded trim version 1\n");
        if (Profile.LeafWear.bEnabled) Serialized += TEXT("Authored door leaf wear version 1\n");
        if (Profile.Damage.bEnabled) Serialized += TEXT("Authored door damage onset version 1\n");
        if (const auto Used = FrontRoomsCounterUse::FinishOf(Profile.Name); Used != FrontRoomsCounterUse::EFinish::None)
            Serialized += FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsCounterUse::Code(Used);
        if (Profile.Name == StationRail || Profile.Name == RunRail) Serialized += FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsWallEdgeShader::Rail;
        if (Profile.Name == RunRail) Serialized += TEXT("Lengths by the place in the world version 1\n");
        Profile.DoorUse = Profile.bPackedCavity ? FrontRoomsDoorUse::FinishOf(Profile.Name) : FrontRoomsDoorUse::EFinish::None;
        if (Profile.DoorUse != FrontRoomsDoorUse::EFinish::None)
            Serialized += FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsDoorUse::Code() + FrontRoomsDoorUse::Grain;
        if (ReceptionDamageIndex(Profile.Name)!=INDEX_NONE) Serialized += TEXT("RG7 A8 linear bronze primer version 1\n");
        if (Profile.bLampField) Serialized += TEXT("Exit sign two mains lamps and battery transmission version 2\n");
        if (Profile.bPlacardLens) Serialized += TEXT("Non-glare placard lens premultiplied transmission version 1\n");
        if (Profile.bPackedMetallic) Serialized += TEXT("Authored masked metallic version 1\n");
        if (Profile.bThinLaminate) Serialized += TEXT("Thin laminate transmission version 1\n");
        if (Profile.DryDetail.IsPaintedBlock()) Serialized += TEXT("Painted concrete block detail version 1\n");
        if (Profile.DryDetail.IsDrywallOrVct()) Serialized += TEXT("Drywall and VCT detail version 1\n");
        if (Profile.DryDetail.IsCarpetOrCeiling()) Serialized += TEXT("Carpet and suspended ceiling detail version 1\n");
        if (Profile.DryDetail.IsFabric()) Serialized += TEXT("Panel fabric dye lot and sheen version 1\n");
        else if (Profile.DryDetail.IsPropFinish()) Serialized += TEXT("Laminate and painted steel prop detail version 1\n");
        if (Profile.DryDetail.IsCove()) Serialized += TEXT("Vinyl cove base version 1\n");
        if (Profile.DryDetail.IsFineOnly()) Serialized += TEXT("Prismatic diffuser relief version 1\n");
        if (Profile.DryDetail.IsHandledMetal()) Serialized += TEXT("Handled bare metal version 1\n");
        if (Profile.bPrintedPaper) Serialized += TEXT("Printed paper projection and ink decode version 1\n");
        if (Profile.bPlacard) Serialized += TEXT("Reception prints and glow by parameter version 2\n");
        if (Profile.bPrintedPaper) Serialized += TEXT("Hung sheet seams, emboss tone and wall relief version 1\n");
        if (Profile.PrintFrames && Profile.CueFrames) Serialized += TEXT("Animated room ink version 1\n");
        if (Profile.Name == FrontRoomsSquareLensMaterial::Profile) Serialized += TEXT("Square lamp inside at two depths version 1\n");
        FString InputJson;
        if (!FJsonSerializer::Serialize(Value, TJsonWriterFactory<>::Create(&InputJson)))
        {
            Error = TEXT("could not serialize material profile");
            return false;
        }
        Serialized += InputJson;
        FTCHARToUTF8 Utf8(*Serialized);
        uint8 Digest[FSHA1::DigestSize];
        FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), Digest);
        Profile.Fingerprint = BytesToHex(Digest, UE_ARRAY_COUNT(Digest));
        return true;
    }

    bool SaveAsset(UObject& Asset)
    {
        UPackage* Package = Asset.GetOutermost();
        const FString Filename = FPackageName::LongPackageNameToFilename(Package->GetName(), FPackageName::GetAssetPackageExtension());
        FSavePackageArgs Args;
        Args.TopLevelFlags = RF_Public | RF_Standalone;
        return UPackage::SavePackage(Package, &Asset, *Filename, Args);
    }

    template <typename T>
    T* Node(UMaterial& Material, int32 X, int32 Y)
    {
        T* Result = NewObject<T>(&Material);
        Result->Material = &Material;
        Result->MaterialExpressionEditorX = X;
        Result->MaterialExpressionEditorY = Y;
        Material.GetExpressionCollection().AddExpression(Result);
        return Result;
    }

    UMaterialExpression* Constant(UMaterial& Material, float Value, int32 X, int32 Y)
    {
        auto* Result = Node<UMaterialExpressionConstant>(Material, X, Y);
        Result->R = Value;
        return Result;
    }

    UMaterialExpression* Constant(UMaterial& Material, const FLinearColor& Value, int32 X, int32 Y)
    {
        auto* Result = Node<UMaterialExpressionConstant3Vector>(Material, X, Y);
        Result->Constant = Value;
        return Result;
    }

    UMaterialExpression* Constant4(UMaterial& Material, const FLinearColor& Value, int32 X, int32 Y)
    {
        auto* Result = Node<UMaterialExpressionConstant4Vector>(Material, X, Y);
        Result->Constant = Value;
        return Result;
    }

    UMaterialExpressionTextureSample* Sample(UMaterial& Material, const FTextureInput& Input, int32 Y,
        UMaterialExpressionCustom* PrintedUvs = nullptr, bool bInk = false, UMaterialExpression* SurfaceUv = nullptr, FName Parameter = NAME_None)
    {
        UMaterialExpressionTextureSample* Result;
        if (Parameter.IsNone()) Result = Node<UMaterialExpressionTextureSample>(Material, -1050, Y);
        else
        {
            auto* Named = Node<UMaterialExpressionTextureSampleParameter2D>(Material, -1050, Y);
            Named->ParameterName = Parameter;
            Result = Named;
        }
        Result->Texture = Input.Texture;
        Result->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Input.Texture);
        if (PrintedUvs)
        {
            Result->Coordinates.Connect(bInk ? 1 : 0, PrintedUvs);
            Result->MipValueMode = TMVM_Derivative;
            Result->CoordinatesDX.Connect(bInk ? 5 : 3, PrintedUvs);
            Result->CoordinatesDY.Connect(bInk ? 6 : 4, PrintedUvs);
            return Result;
        }
        if (SurfaceUv)
        {
            Result->Coordinates.Connect(0, SurfaceUv);
            return Result;
        }
        // UE's FBX importer converts V to 1-V. Keep Unity's scale and offset in that convention.
        const FVector2D FlippedOffset(Input.Offset.X, 1.0 - Input.Scale.Y - Input.Offset.Y);
        if (!Input.Scale.Equals(FVector2D::UnitVector) || !FlippedOffset.IsNearlyZero())
        {
            auto* Coordinates = Node<UMaterialExpressionTextureCoordinate>(Material, -1550, Y);
            Coordinates->UTiling = Input.Scale.X;
            Coordinates->VTiling = Input.Scale.Y;
            if (!FlippedOffset.IsNearlyZero())
            {
                auto* Offset = Node<UMaterialExpressionConstant2Vector>(Material, -1550, Y + 100);
                Offset->R = FlippedOffset.X;
                Offset->G = FlippedOffset.Y;
                auto* Add = Node<UMaterialExpressionAdd>(Material, -1300, Y);
                Add->A.Connect(0, Coordinates);
                Add->B.Connect(0, Offset);
                Result->Coordinates.Connect(0, Add);
            }
            else
            {
                Result->Coordinates.Connect(0, Coordinates);
            }
        }
        return Result;
    }

    UMaterialExpression* Multiply(UMaterial& Material, UMaterialExpression* Left, UMaterialExpression* Right, int32 X, int32 Y, int32 LeftOutput = 0)
    {
        auto* Result = Node<UMaterialExpressionMultiply>(Material, X, Y);
        Result->A.Connect(LeftOutput, Left);
        Result->B.Connect(0, Right);
        return Result;
    }

    void ConnectCustom(UMaterialExpressionCustom& Custom, FName Name, UMaterialExpression* Source, int32 Output = 0)
    {
        FCustomInput& Input = Custom.Inputs.AddDefaulted_GetRef();
        Input.InputName = Name;
        Input.Input.Connect(Output, Source);
    }

    /** FrontRoomsCeilingCells keeps in the second UV how clean a tile is: 1 like the surface, 0 yellowed, a little above 1 new. */
    constexpr TCHAR TileTone[] = TEXT("return Color * lerp(float3(0.76, 0.71, 0.60), float3(1.03, 1.03, 1.03), Lot.x);");

    /** The number that FrontRoomsDoorUse::Dress gave the part, 0 on everything that is not a door of the map. */
    UMaterialExpression* DoorUse(UMaterial& Material, int32 X, int32 Y)
    {
        auto* Use = Node<UMaterialExpressionScalarParameter>(Material, X, Y);
        Use->ParameterName = FrontRoomsDoorUse::Parameter;
        Use->DefaultValue = 0.f;
        Use->bUseCustomPrimitiveData = true;
        Use->PrimitiveDataIndex = FrontRoomsDoorUse::DataSlot;
        return Use;
    }

    UMaterialExpressionCustom* BuildSurfaceUv(UMaterial& Material, const FProfileInputs& Profile,
        UMaterialExpression* PlanarSnap)
    {
        auto* World = Node<UMaterialExpressionWorldPosition>(Material, -2500, -1250);
        World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
        auto* Normal = Node<UMaterialExpressionVertexInterpolator>(Material, -2500, -1140);
        Normal->Input.Connect(0, Node<UMaterialExpressionVertexNormalWS>(Material, -2700, -1140));
        auto* Uv = Node<UMaterialExpressionCustom>(Material, -1850, -1100);
        Uv->Description = TEXT("FrontRooms surface projection in metres");
        Uv->OutputType = CMOT_Float2;
        const auto Output = [Uv](const TCHAR* Name, ECustomMaterialOutputType Type)
        {
            FCustomOutput& Slot = Uv->AdditionalOutputs.AddDefaulted_GetRef();
            Slot.OutputName = FName(Name);
            Slot.OutputType = Type;
        };
        Output(TEXT("WearMetres"), CMOT_Float2);
        Output(TEXT("WorldTangent"), CMOT_Float3);
        Output(TEXT("WorldBitangent"), CMOT_Float3);
        Output(TEXT("WorldNormal"), CMOT_Float3);
        Output(TEXT("HeightMetres"), CMOT_Float1);
        if (Profile.DryDetail.IsEnabled()) Output(TEXT("DetailMetres"), CMOT_Float2);
        if (Profile.bWallEdge) Output(TEXT("FaceNormal"), CMOT_Float3);
        ConnectCustom(*Uv, TEXT("WorldCm"), World);
        ConnectCustom(*Uv, TEXT("NormalWS"), Normal);
        ConnectCustom(*Uv, TEXT("MeshUV"), Node<UMaterialExpressionTextureCoordinate>(Material, -2500, -1020));
        ConnectCustom(*Uv, TEXT("UseMeshUV"), Constant(Material, Profile.bMeshUv ? 1.f : 0.f, -2500, -900));
        ConnectCustom(*Uv, TEXT("SnapNormal"), PlanarSnap ? PlanarSnap :
            Constant(Material, Profile.bPlanarSnap ? 1.f : 0.f, -2500, -790));
        ConnectCustom(*Uv, TEXT("TileSize"), Constant(Material, Profile.TileSize, -2500, -680));
        const FTextureInput& BaseTexture = Profile.bPrintedPaper ? Profile.Paper : Profile.Albedo;
        const auto AddPair = [&](const TCHAR* Name, FVector2D Value, int32 Y)
        {
            auto* Pair = Node<UMaterialExpressionConstant2Vector>(Material, -2500, Y);
            Pair->R = Value.X;
            Pair->G = Value.Y;
            ConnectCustom(*Uv, Name, Pair);
        };
        if (Profile.Name == TEXT("Prop_KeyTagNo"))
        {
            auto* Transform = Node<UMaterialExpressionVectorParameter>(Material, -2750, -570);
            Transform->ParameterName = FrontRoomsDeskFob::TagTransform;
            Transform->DefaultValue = FLinearColor(BaseTexture.Scale.X, BaseTexture.Scale.Y, BaseTexture.Offset.X, BaseTexture.Offset.Y);
            ConnectCustom(*Uv, TEXT("KeyTagST"), Transform, 5);
        }
        else
        {
            AddPair(TEXT("BaseScale"), BaseTexture.Scale, -570);
            AddPair(TEXT("BaseOffset"), BaseTexture.Offset, -460);
        }
        Uv->Code = TEXT(R"(
float3 p = LWCToFloat(WorldCm).yzx * 0.01;
float3 n = normalize(NormalWS.yzx);
float3 t = abs(n.y) > 0.5 ? float3(1, 0, 0) : normalize(cross(float3(0, 1, 0), n));
float3 b = cross(n, t);
WorldTangent = t.zxy;
WorldBitangent = b.zxy;
WorldNormal = n.zxy;
HeightMetres = p.y;
float3 face = n;
if (SnapNormal > 0.5)
{
    float3 a = abs(n);
    if (a.y >= a.x && a.y >= a.z) face = float3(0, n.y >= 0 ? 1 : -1, 0);
    else if (a.x >= a.z) face = float3(n.x >= 0 ? 1 : -1, 0, 0);
    else face = float3(0, 0, n.z >= 0 ? 1 : -1);
}
float3 faceT = abs(face.y) > 0.5 ? float3(1, 0, 0) : normalize(cross(float3(0, 1, 0), face));
WearMetres = float2(dot(p, faceT), dot(p, cross(face, faceT)));
float2 metres = UseMeshUV > 0.5 ? float2(MeshUV.x, 1.0 - MeshUV.y) : WearMetres;
)");
        if (Profile.Name.EndsWith(TEXT("_LivingHead")) || Profile.Name.EndsWith(TEXT("_LivingCavity")))
        {
            // Scene 4's translated Unreal preview retains the source site's world-space macro wear phase.
            ConnectCustom(*Uv,TEXT("LivingSourceSite"),Constant(Material,FLinearColor(1921.5f,0.f,-768.f),-2440,-1010));
            Uv->Code.ReplaceInline(TEXT("LWCToFloat(WorldCm).yzx * 0.01;"),
                TEXT("LWCToFloat(WorldCm).yzx * 0.01 + LivingSourceSite;"));
        }
        if (Profile.DoorUse == FrontRoomsDoorUse::EFinish::Wood && Profile.Name != TEXT("Door_Frame"))
        {
            ConnectCustom(*Uv, TEXT("DoorUse"), DoorUse(Material, -2500, -350));
            Uv->Code += FrontRoomsDoorUse::Grain;
        }
        if (Profile.DryDetail.IsEnabled()) Uv->Code += TEXT("DetailMetres = metres;\n");
        if (Profile.bWallEdge) Uv->Code += TEXT("FaceNormal = face.zxy;\n");
        if (Profile.Name == TEXT("Prop_KeyTagNo"))
            Uv->Code += TEXT("float2 uv = metres / max(TileSize.xy, 0.001) * KeyTagST.xy + KeyTagST.zw;\n");
        else
            Uv->Code += TEXT("float2 uv = metres / max(TileSize.xy, 0.001) * BaseScale + BaseOffset;\n");
        if (Profile.bFarShoreProjection || Profile.bDreamRunDatum)
        {
            auto* Datum = Node<UMaterialExpressionVectorParameter>(Material, -2500, -350);
            Datum->ParameterName = Profile.bDreamRunDatum ? FrontRoomsRunDreamRun::ProjectionDatum
                                                        : FrontRoomsRunFarShore::ProjectOffset;
            Datum->DefaultValue = FLinearColor::Transparent;
            ConnectCustom(*Uv, TEXT("FarShoreDatumCm"), Datum, 5);
            Uv->Code.ReplaceInline(TEXT("LWCToFloat(WorldCm).yzx * 0.01"),
                TEXT("(LWCToFloat(WorldCm).yzx * 0.01 + FarShoreDatumCm.yzx * 0.01)"));
        }
        Uv->Code += TEXT("return float2(uv.x, 1.0 - uv.y);\n");
        Uv->RebuildOutputs();
        return Uv;
    }

    UMaterialExpression* ProjectSurfaceNormal(UMaterial& Material, UMaterialExpression& Normal,
        UMaterialExpressionCustom& Uv, bool bFlippedGreen, int32 NormalOutput = 0)
    {
        auto* WorldNormal = Node<UMaterialExpressionCustom>(Material, -90, 650);
        WorldNormal->Description = TEXT("Project normal through the geometric surface frame");
        WorldNormal->OutputType = CMOT_Float3;
        ConnectCustom(*WorldNormal, TEXT("Normal"), &Normal, NormalOutput);
        ConnectCustom(*WorldNormal, TEXT("Tangent"), &Uv, 2);
        ConnectCustom(*WorldNormal, TEXT("Bitangent"), &Uv, 3);
        ConnectCustom(*WorldNormal, TEXT("Geometric"), &Uv, 4);
        ConnectCustom(*WorldNormal, TEXT("GreenSign"), Constant(Material, bFlippedGreen ? -1.f : 1.f, -350, 790));
        WorldNormal->Code = TEXT("return normalize(Tangent * Normal.x + Bitangent * Normal.y * GreenSign + Geometric * Normal.z);");
        return WorldNormal;
    }

    /** The output of BuildSurfaceUv with the wall's own normal, which does not turn with the round of an edge. */
    int32 FaceNormalPin(const FProfileInputs& Profile) { return !Profile.bWallEdge ? 4 : Profile.DryDetail.IsEnabled() ? 7 : 6; }

    /** Where the piece of an edge stands and how it is turned. */
    void ConnectWallEdge(UMaterial& Material, UMaterialExpressionCustom& Custom, const TCHAR* Pivot, bool bAxes, int32 X, int32 Y)
    {
        auto* Origin = Node<UMaterialExpressionTransformPosition>(Material, X, Y);
        Origin->TransformSourceType = TRANSFORMPOSSOURCE_Instance;
        Origin->TransformType = TRANSFORMPOSSOURCE_World;
        Origin->Input.Connect(0, Constant(Material, FLinearColor::Black, X - 250, Y));
        ConnectCustom(Custom, Pivot, Origin);
        auto* Aux = Node<UMaterialExpressionTextureCoordinate>(Material, X, Y + 90);
        Aux->CoordinateIndex = 1;
        ConnectCustom(Custom, TEXT("EdgeAux"), Aux);
        if (!bAxes) return;
        for (const auto& [Name, Axis] : {TPair<const TCHAR*, FVector3f>(TEXT("EdgeX"), FVector3f::XAxisVector), {TEXT("EdgeY"), FVector3f::YAxisVector}})
        {
            auto* Own = Node<UMaterialExpressionTransform>(Material, X, Y += 180);
            Own->TransformSourceType = TRANSFORMSOURCE_Instance;
            Own->TransformType = TRANSFORM_World;
            Own->Input.Connect(0, Constant(Material, FLinearColor(Axis), X - 250, Y));
            ConnectCustom(Custom, Name, Own);
        }
    }

    /** Outputs of BuildPrintedUvs that say where on its sheet a pixel lies. */
    namespace PrintedPins
    {
        constexpr int32 SheetEdge = 10;
        constexpr int32 WallIndex = 11;
    }

    UMaterialExpressionCustom* BuildPrintedUvs(UMaterial& Material, const FProfileInputs& Profile,
        UMaterialExpression* PlanarSnap)
    {
        auto* World = Node<UMaterialExpressionWorldPosition>(Material, -2500, -80);
        World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
        auto* Normal = Node<UMaterialExpressionVertexInterpolator>(Material, -2500, 100);
        Normal->Input.Connect(0, Node<UMaterialExpressionVertexNormalWS>(Material, -2700, 100));
        auto* MeshUv = Node<UMaterialExpressionTextureCoordinate>(Material, -2500, 260);
        auto* Coordinates = Node<UMaterialExpressionCustom>(Material, -1900, 120);
        Coordinates->Description = TEXT("FrontRooms hung paper projection");
        Coordinates->OutputType = CMOT_Float2;
        const auto AddOutput = [Coordinates](FName Name, ECustomMaterialOutputType Type)
        {
            FCustomOutput& Output = Coordinates->AdditionalOutputs.AddDefaulted_GetRef();
            Output.OutputName = Name;
            Output.OutputType = Type;
        };
        AddOutput(TEXT("InkUV"), CMOT_Float2);
        AddOutput(TEXT("SheetTone"), CMOT_Float1);
        AddOutput(TEXT("PaperDX"), CMOT_Float2);
        AddOutput(TEXT("PaperDY"), CMOT_Float2);
        AddOutput(TEXT("InkDX"), CMOT_Float2);
        AddOutput(TEXT("InkDY"), CMOT_Float2);
        AddOutput(TEXT("WallPosition"), CMOT_Float3);
        AddOutput(TEXT("WallNormal"), CMOT_Float3);
        AddOutput(TEXT("RollStrip"), CMOT_Float1);
        AddOutput(TEXT("SheetEdge"), CMOT_Float4);
        AddOutput(TEXT("WallIndex"), CMOT_Float1);

        ConnectCustom(*Coordinates, TEXT("WorldCm"), World);
        ConnectCustom(*Coordinates, TEXT("GeometricNormal"), Normal);
        ConnectCustom(*Coordinates, TEXT("MeshUV"), MeshUv);
        ConnectCustom(*Coordinates, TEXT("UseMeshUV"), Constant(Material, Profile.bMeshUv ? 1.0f : 0.0f, -2500, 460));
        ConnectCustom(*Coordinates, TEXT("SnapNormal"), PlanarSnap ? PlanarSnap :
            Constant(Material, Profile.bPlanarSnap ? 1.0f : 0.0f, -2500, 590));
        ConnectCustom(*Coordinates, TEXT("Tile"), Constant(Material, Profile.TileSize, -2500, 730));
        ConnectCustom(*Coordinates, TEXT("Sheet"), Constant(Material, Profile.PrintSheet, -2500, 860));
        ConnectCustom(*Coordinates, TEXT("Strip"), Constant(Material, Profile.PrintStrip, -2500, 990));
        const auto AddTransform = [&](FName Name, const FVector2D& Value, int32 Y)
        {
            auto* PairValue = Node<UMaterialExpressionConstant2Vector>(Material, -2500, Y);
            PairValue->R = Value.X;
            PairValue->G = Value.Y;
            ConnectCustom(*Coordinates, Name, PairValue);
        };
        AddTransform(TEXT("PaperScale"), Profile.Paper.Scale, 1120);
        AddTransform(TEXT("PaperOffset"), Profile.Paper.Offset, 1250);
        AddTransform(TEXT("InkScale"), Profile.Print.Scale, 1380);
        AddTransform(TEXT("InkOffset"), Profile.Print.Offset, 1510);

        Coordinates->Code = TEXT(R"(
struct FPaperHash
{
    float Hash(uint x)
    {
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return (x & 0xffffu) / 65535.0;
    }
};
FPaperHash paper;
float3 p = LWCToFloat(WorldCm).yzx * 0.01;
float3 n = normalize(GeometricNormal.yzx);
if (SnapNormal > 0.5)
{
    float3 a = abs(n);
    if (a.y >= a.x && a.y >= a.z) n = float3(0, n.y >= 0 ? 1 : -1, 0);
    else if (a.x >= a.z) n = float3(n.x >= 0 ? 1 : -1, 0, 0);
    else n = float3(0, 0, n.z >= 0 ? 1 : -1);
}
float3 t = abs(n.y) > 0.5 ? float3(1, 0, 0) : normalize(cross(float3(0, 1, 0), n));
float2 metres = UseMeshUV > 0.5 ? float2(MeshUV.x, 1 - MeshUV.y) : float2(dot(p, t), dot(p, cross(n, t)));
float2 uv = metres / max(Tile.xy, 0.001) * PaperScale + PaperOffset;
float2 ink = uv * InkScale + InkOffset;
float2 paperUv = float2(uv.x, 1 - uv.y);
float2 inkUv = float2(ink.x, 1 - ink.y);
PaperDX = ddx(paperUv);
PaperDY = ddy(paperUv);
InkDX = ddx(inkUv);
InkDY = ddy(inkUv);
bool xAxis = abs(n.x) >= abs(n.z);
uint axis = xAxis ? 0u : 1u;
uint wallSign = (xAxis ? n.x : n.z) >= 0.0 ? 1u : 0u;
int plane = (int)round(dot(p, n) * 4.0);
uint wall = (uint)(((plane % 768) + 768) % 768) * 4u + axis * 2u + wallSign;
float across = uv.x - Sheet.x;
uint sheet = (uint)(int)floor(across) & 255u;
float wallTone = paper.Hash(wall * 2654435761u + 7u);
float stripTone = paper.Hash(sheet * 257u + wall * 65537u + 1u);
float lotTone = paper.Hash((sheet / 6u) * 1031u + wall * 65537u + 3u);
SheetTone = 1.0 + Strip.x * (frac(across) * 2.0 - 1.0)
    + Strip.y * ((lotTone - 0.5) * 2.0 + (stripTone - 0.5) + (wallTone - 0.5));
float2 size = Tile.xy / max(PaperScale, 0.001);
float2 shift = float2(paper.Hash(sheet * 577u + wall * 65537u + 4u) - 0.5,
    paper.Hash(sheet * 691u + wall * 65537u + 8u) - 0.5) * float2(0.6, 2.0) * Sheet.y * 0.001 / size;
InkUV = inkUv + shift * float2(1, -1);
WallPosition = p;
WallNormal = n;
RollStrip = floor(ink.x);
// Metres to the nearest seam (positive on the sheet that lies on top), metres per pixel, the sheet's own number and the seam.
float seamDistance = min(frac(across), 1.0 - frac(across)) * size.x;
SheetEdge = float4(frac(across) < 0.5 ? seamDistance : -seamDistance, max((abs(PaperDX.x) + abs(PaperDY.x)) * size.x, 1e-5),
    stripTone, (float)((uint)(int)round(across) & 255u));
WallIndex = (float)wall;
return paperUv - float2(0, paper.Hash(sheet * 769u + wall * 65537u + 2u));
)");
        if (Profile.bWallEdge)
        {
            ConnectWallEdge(Material, *Coordinates, TEXT("EdgePivot"), true, -2500, 1700);
            const auto Turn = [Coordinates](const TCHAR* From, const FString& To)
            {
                verify(Coordinates->Code.ReplaceInline(From, *To) == 1);
            };
            Turn(TEXT("float2 uv = metres / max(Tile.xy, 0.001) * PaperScale + PaperOffset;"), FString(FrontRoomsWallEdgeShader::PaperTurn) +
                TEXT("float2 uv = metres / max(Tile.xy, 0.001) * PaperScale + PaperOffset;"));
            Turn(TEXT("bool xAxis = abs(n.x) >= abs(n.z);"), TEXT("bool xAxis = abs(hung.x) >= abs(hung.z);"));
            Turn(TEXT("(xAxis ? n.x : n.z) >= 0.0"), TEXT("(xAxis ? hung.x : hung.z) >= 0.0"));
            Turn(TEXT("int plane = (int)round(dot(p, n) * 4.0);"), TEXT("int plane = (int)round(dot(at, hung) * 4.0);"));
            Turn(TEXT("WallPosition = p;"), TEXT("WallPosition = at;"));
            Turn(TEXT("WallNormal = n;"), TEXT("WallNormal = hung;"));
            // The seam itself must not blur the paper beside it.
            Turn(TEXT("PaperDX = ddx(paperUv);"), TEXT("float2 flatUv = ownMetres / max(Tile.xy, 0.001) * PaperScale;\nPaperDX = ddx(float2(flatUv.x, -flatUv.y));"));
            Turn(TEXT("PaperDY = ddy(paperUv);"), TEXT("PaperDY = ddy(float2(flatUv.x, -flatUv.y));"));
            Turn(TEXT("InkDX = ddx(inkUv);"), TEXT("InkDX = PaperDX * InkScale;"));
            Turn(TEXT("InkDY = ddy(inkUv);"), TEXT("InkDY = PaperDY * InkScale;"));
            Turn(TEXT("WallIndex = (float)wall;"), TEXT("if (abs(turnSeam) < seamDistance) SheetEdge = float4(turnSeam, SheetEdge.y, stripTone, 211.0);\nWallIndex = (float)wall;"));
        }
        Coordinates->RebuildOutputs();
        return Coordinates;
    }

    UMaterialExpression* BuildAnimatedInk(UMaterial& Material, const FProfileInputs& Profile,
        UMaterialExpressionCustom& Coordinates, UMaterialExpressionTextureSample& BaseInk)
    {
        if (!Profile.PrintFrames || !Profile.CueFrames) return &BaseInk;

        auto* Ink = Node<UMaterialExpressionCustom>(Material, -760, 130);
        Ink->Description = TEXT("FrontRooms ambient print and directional wall cue");
        Ink->OutputType = CMOT_Float2;
        auto* Print = Node<UMaterialExpressionTextureObject>(Material, -1040, 1660);
        Print->Texture = Profile.PrintFrames;
        Print->SamplerType = SAMPLERTYPE_LinearColor;
        auto* Cue = Node<UMaterialExpressionTextureObject>(Material, -1040, 1820);
        Cue->Texture = Profile.CueFrames;
        Cue->SamplerType = SAMPLERTYPE_LinearColor;
        auto* Cells = Node<UMaterialExpressionTextureObjectParameter>(Material, -1040, 1980);
        Cells->ParameterName = TEXT("WayCueCells");
        Cells->Texture = Profile.Print.Texture;
        Cells->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Profile.Print.Texture);
        const auto AddParameter = [&](const TCHAR* Name, int32 Y)
        {
            auto* Parameter = Node<UMaterialExpressionVectorParameter>(Material, -1040, Y);
            Parameter->ParameterName = FName(Name);
            Parameter->DefaultValue = FLinearColor::Transparent;
            ConnectCustom(*Ink, FName(Name), Parameter, 5);
        };
        AddParameter(TEXT("PrintClock"), 2150);
        AddParameter(TEXT("WayCueOrigin"), 2300);
        ConnectCustom(*Ink, TEXT("Baseline"), &BaseInk);
        ConnectCustom(*Ink, TEXT("PrintFrames"), Print);
        ConnectCustom(*Ink, TEXT("CueFrames"), Cue);
        ConnectCustom(*Ink, TEXT("WayCells"), Cells);
        ConnectCustom(*Ink, TEXT("UV"), &Coordinates, 1);
        ConnectCustom(*Ink, TEXT("GradX"), &Coordinates, 5);
        ConnectCustom(*Ink, TEXT("GradY"), &Coordinates, 6);
        ConnectCustom(*Ink, TEXT("PositionM"), &Coordinates, 7);
        ConnectCustom(*Ink, TEXT("FaceNormal"), &Coordinates, 8);
        ConnectCustom(*Ink, TEXT("Strip"), &Coordinates, 9);
        Ink->Code = TEXT(R"(
float2 ink = Baseline.rg;
[branch]
if (PrintClock.w > 0.0)
{
    const float count = max(floor(PrintClock.y), 1.0);
    uint key = (uint)(int)Strip & 3u;
    key ^= key >> 16; key *= 0x7feb352du; key ^= key >> 15; key *= 0x846ca68bu; key ^= key >> 16;
    float frame = PrintClock.x + (key & 0xffffu) / 65535.0 * PrintClock.z;
    frame -= floor(frame / count) * count;
    const float first = min(floor(frame), count - 1.0);
    const float next = first + 1.0 >= count ? 0.0 : first + 1.0;
    const float2 a = Texture2DArraySampleGrad(PrintFrames, PrintFramesSampler, float3(UV, first), GradX, GradY).rg;
    const float2 b = Texture2DArraySampleGrad(PrintFrames, PrintFramesSampler, float3(UV, next), GradX, GradY).rg;
    ink = lerp(ink, lerp(a, b, saturate(frame - first)), saturate(PrintClock.w));
}
[branch]
if (WayCueOrigin.w < 0.5 || abs(FaceNormal.y) > 0.5) return ink;
const float2 p = PositionM.xz + FaceNormal.xz * 0.5 - WayCueOrigin.yx * 0.01;
const int2 cell = (int2)floor(p / 3.0) & 63;
const float4 transition = WayCells.Load(int3(cell, 0));
const uint code = (uint)round(transition.a * 255.0);
if ((code >> 2) == 0u) return ink;
const uint dir = code & 3u;
const float2 guide = dir == 0u ? float2(1, 0) : dir == 1u ? float2(0, 1) : dir == 2u ? float2(-1, 0) : float2(0, -1);
const float along = dot(guide, float2(FaceNormal.z, -FaceNormal.x));
if (abs(along) < 0.5) return ink;
const float set = along < 0.0 ? 7.0 : -1.0;
const float from = round(transition.r * 255.0);
const float to = round(transition.g * 255.0);
float2 start = ink;
if (from > 0.5)
    start = Texture2DArraySampleGrad(CueFrames, CueFramesSampler, float3(UV, from + set), GradX, GradY).rg;
[branch]
if (transition.b <= 0.002 || from == to) return start;
float2 finish = ink;
if (to > 0.5)
    finish = Texture2DArraySampleGrad(CueFrames, CueFramesSampler, float3(UV, to + set), GradX, GradY).rg;
return lerp(start, finish, transition.b);
)");
        return Ink;
    }

    UMaterialExpression* BuildPrintedBase(UMaterial& Material, const FProfileInputs& Profile,
        UMaterialExpressionCustom* Coordinates)
    {
        auto* PaperColor = Node<UMaterialExpressionCustom>(Material, -430, 220);
        PaperColor->Description = TEXT("FrontRooms ink density, cream and paper coefficients");
        PaperColor->OutputType = CMOT_Float3;
        ConnectCustom(*PaperColor, TEXT("Paper"), Sample(Material, Profile.Paper, 150, Coordinates));
        auto* StaticInk = Sample(Material, Profile.Print, 350, Coordinates, true);
        ConnectCustom(*PaperColor, TEXT("Ink"), BuildAnimatedInk(Material, Profile, *Coordinates, *StaticInk));
        ConnectCustom(*PaperColor, TEXT("Tone"), Coordinates, 2);
        ConnectCustom(*PaperColor, TEXT("Amount"), Constant(Material, Profile.PrintWeight, -850, 500));
        ConnectCustom(*PaperColor, TEXT("Ground"), Constant(Material, Profile.InkGround, -850, 620));
        ConnectCustom(*PaperColor, TEXT("Mid"), Constant(Material, Profile.InkMid, -850, 740));
        ConnectCustom(*PaperColor, TEXT("Deep"), Constant(Material, Profile.InkDeep, -850, 860));
        ConnectCustom(*PaperColor, TEXT("Cream"), Constant(Material, Profile.InkCream, -850, 980));
        PaperColor->Code = TEXT(R"(
float3 coefficients = Paper * float3(0.70, 0.14, 0.02) + float3(0.46, -0.001, -0.004);
float2 coverage = Ink.rg * Amount;
float3 pigment = coverage.r < 0.5 ? lerp(Ground, Mid, coverage.r * 2)
    : lerp(Mid, Deep, coverage.r * 2 - 1);
pigment = lerp(pigment, Cream, coverage.g * 0.55);
const float3 tobacco = float3(0.194618, 0.104616, 0.023153);
return (pigment * coefficients.x + tobacco * coefficients.y + coefficients.z) * Tone;
)");
        return PaperColor;
    }
    UMaterialExpressionCustom* BuildMacroWear(UMaterial& Material, const FProfileInputs& Profile,
        UMaterialExpression& Base, UMaterialExpression& Smoothness, UMaterialExpression* Normal,
        UMaterialExpression* Cavity, UMaterialExpressionCustom& SurfaceUv, int32 SmoothnessPin,
        UMaterialExpressionCustom* PrintedUvs)
    {
        const auto& Wear = Profile.MacroWear;
        const auto& Dry = Profile.DryDetail;
        const bool bDry = Dry.IsEnabled();
        const bool bCarpetOrCeiling = Dry.IsCarpetOrCeiling();
        const bool bPropFinish = Dry.IsPropFinish();
        if (!Wear.IsEnabled() && !bDry && !PrintedUvs) return nullptr;

        auto* Graph = Node<UMaterialExpressionCustom>(Material, 60, -380);
        Graph->Description = TEXT("FrontRooms world-planar surface wear");
        Graph->OutputType = CMOT_Float3;
        auto& AdjustedSmoothness = Graph->AdditionalOutputs.AddDefaulted_GetRef();
        AdjustedSmoothness.OutputName = TEXT("WearSmoothness");
        AdjustedSmoothness.OutputType = CMOT_Float1;
        auto& NormalFlatten = Graph->AdditionalOutputs.AddDefaulted_GetRef();
        NormalFlatten.OutputName = TEXT("NormalFlatten");
        NormalFlatten.OutputType = CMOT_Float1;

        ConnectCustom(*Graph, TEXT("SourceColor"), &Base);
        ConnectCustom(*Graph, TEXT("SourceSmoothness"), &Smoothness, SmoothnessPin);
        ConnectCustom(*Graph, TEXT("WearMetres"), &SurfaceUv, 1);
        ConnectCustom(*Graph, TEXT("GeometricNormal"), &SurfaceUv, FaceNormalPin(Profile));
        ConnectCustom(*Graph, TEXT("HeightUnityMetres"), &SurfaceUv, 5);

        // The graph's Constant helper is RGB only. Retain all four scalar values with native Constant4Vector.
        const auto VectorInput = [&](const TCHAR* Name, FLinearColor Values, int32 Y)
        {
            auto* Value = Node<UMaterialExpressionConstant4Vector>(Material, -620, Y);
            Value->Constant = Values;
            ConnectCustom(*Graph, FName(Name), Value);
        };
        VectorInput(TEXT("MacroAmounts"), FLinearColor(Wear.Tone, Wear.Dirt, Wear.Stain, Wear.Wet), -570);
        VectorInput(TEXT("WallAmounts"), FLinearColor(Wear.FloorGrime, Wear.CeilingGrime,
            Wear.FloorGrimeHeight, Wear.CeilingHeight), -450);
        ConnectCustom(*Graph, TEXT("StainColor"), Constant(Material, Wear.StainColor, -620, -330));

        if (bDry)
        {
            FCustomOutput& AdjustedNormal = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            AdjustedNormal.OutputName = TEXT("DetailedNormal");
            AdjustedNormal.OutputType = CMOT_Float3;
            FCustomOutput& AdjustedCavity = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            AdjustedCavity.OutputName = TEXT("DetailedCavity");
            AdjustedCavity.OutputType = CMOT_Float1;

            auto* Position = Node<UMaterialExpressionWorldPosition>(Material, -620, -180);
            Position->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
            ConnectCustom(*Graph, TEXT("DryWorldCm"), Position);
            ConnectCustom(*Graph, TEXT("DryCameraCm"), Node<UMaterialExpressionCameraPositionWS>(Material, -620, -65));
            ConnectCustom(*Graph, TEXT("DryMetres"), &SurfaceUv, 6);
            if (bCarpetOrCeiling)
            {
                ConnectCustom(*Graph, TEXT("DryTangent"), &SurfaceUv, 2);
                ConnectCustom(*Graph, TEXT("DryBitangent"), &SurfaceUv, 3);
            }
            if (Dry.IsHandledMetal())
            {
                int32 Y = 1240;
                for (const auto& [Name, Axis] : {TPair<const TCHAR*, FVector3f>(TEXT("OwnX"), FVector3f::XAxisVector),
                    {TEXT("OwnY"), FVector3f::YAxisVector}, {TEXT("OwnZ"), FVector3f::ZAxisVector}})
                {
                    auto* Own = Node<UMaterialExpressionTransform>(Material, -620, Y);
                    Own->TransformSourceType = TRANSFORMSOURCE_Instance;
                    Own->TransformType = TRANSFORM_World;
                    Own->Input.Connect(0, Constant(Material, FLinearColor(Axis), -1000, Y));
                    ConnectCustom(*Graph, Name, Own);
                    Y += 90;
                }
            }
            if (bPropFinish || Dry.IsHandledMetal())
            {
                // Unity hashes the translation of UNITY_MATRIX_M. Transforming the instance pivot also works for ordinary meshes.
                auto* Pivot = Node<UMaterialExpressionTransformPosition>(Material, -620, 1150);
                Pivot->TransformSourceType = TRANSFORMPOSSOURCE_Instance;
                Pivot->TransformType = TRANSFORMPOSSOURCE_World;
                Pivot->Input.Connect(0, Constant(Material, FLinearColor::Black, -1000, 1150));
                ConnectCustom(*Graph, TEXT("DryPivot"), Pivot);
            }

            auto* Enabled = Node<UMaterialExpressionScalarParameter>(Material, -620, 40);
            Enabled->ParameterName = FrontRoomsDrySurfaceDetail::EnabledParameter;
            Enabled->DefaultValue = 1.f;
            ConnectCustom(*Graph, TEXT("UseDryDetail"), Enabled);
            VectorInput(TEXT("DryKind"), Dry.Kind, 140);
            VectorInput(TEXT("DryA"), Dry.A, 250);
            VectorInput(TEXT("DryB"), Dry.B, 360);
            VectorInput(TEXT("DryC"), Dry.C, 470);

            const auto Packed = [&](const TCHAR* Name, UTexture2D* Map, int32 Y)
            {
                auto* Texture = Node<UMaterialExpressionTextureObject>(Material, -620, Y);
                Texture->Texture = Map;
                Texture->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Map);
                ConnectCustom(*Graph, Name, Texture);
            };
            if (Dry.UsesReliefMap()) Packed(TEXT("DryRelief"), Dry.Relief.Texture, 590);
            if (Dry.UsesWearMap()) Packed(TEXT("DryWear"), Dry.Marks.Texture, 710);
            auto* NormalValue = Normal ? Normal : Constant(Material, FLinearColor(0.f, 0.f, 1.f), -620, 830);
            auto* CavityValue = Cavity ? Cavity : Constant(Material, 1.f, -620, 940);
            ConnectCustom(*Graph, TEXT("InitialNormal"), NormalValue);
            ConnectCustom(*Graph, TEXT("InitialCavity"), CavityValue);
            const bool bFlipGreen = Profile.Normal.Texture && Profile.Normal.Texture->bFlipGreenChannel;
            ConnectCustom(*Graph, TEXT("DryGreenSign"), Constant(Material, bFlipGreen ? -1.f : 1.f, -620, 1040));
        }

        if (PrintedUvs)
        {
            FCustomOutput& PaperWear = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            PaperWear.OutputName = TEXT("PaperWear");
            PaperWear.OutputType = CMOT_Float3;
            ConnectCustom(*Graph, TEXT("SheetEdge"), PrintedUvs, PrintedPins::SheetEdge);
            ConnectCustom(*Graph, TEXT("GrimeJitter"), Constant(Material, Profile.PrintSheen.A, -620, -780));
        }

        if (Wear.Map.Texture)
        {
            auto* Texture = Node<UMaterialExpressionTextureObject>(Material, -620, -690);
            Texture->Texture = Wear.Map.Texture;
            Texture->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Wear.Map.Texture);
            ConnectCustom(*Graph, TEXT("MacroTexture"), Texture);
            Graph->Code = TEXT(R"FRMACROTEX(
float2 firstUV = WearMetres / 8.0;
float2 secondUV = float2(WearMetres.y, -WearMetres.x) / 12.8;
float4 m1 = Texture2DSample(MacroTexture, MacroTextureSampler, float2(firstUV.x, 1.0 - firstUV.y));
float4 m2 = Texture2DSample(MacroTexture, MacroTextureSampler, float2(secondUV.x, 1.0 - secondUV.y));
)FRMACROTEX");
        }
        else
        {
            Graph->Code = TEXT(R"FRMACROGRAY(
float4 m1 = float4(0.5, 0.5, 0.5, 1.0);
float4 m2 = m1;
)FRMACROGRAY");
        }
        Graph->Code += TEXT(R"FRMACRO(
float tone = lerp(1.0, 0.84 + 0.30 * m1.r * m2.r, MacroAmounts.x);
float dirt = 1.0 - MacroAmounts.y * smoothstep(0.55, 0.95, m1.g * 0.6 + m2.g * 0.4);
float3 color = SourceColor * tone * dirt;

float ring = smoothstep(0.70, 0.73, m2.r) * (1.0 - smoothstep(0.73, 0.80, m2.r));
float pool = smoothstep(0.74, 0.88, m2.r);
color = lerp(color, color * StainColor * 1.6, saturate((ring * 0.9 + pool * 0.35) * MacroAmounts.z));
float smoothness = SourceSmoothness;
)FRMACRO");
        if (bDry)
        {
            FString DetailCode(FrontRoomsDrySurfaceDetail::Shader);
            if (Dry.IsPaintedBlock()) DetailCode += FrontRoomsDrySurfaceDetail::PaintedBlockShader;
            if (bCarpetOrCeiling) DetailCode += FrontRoomsDrySurfaceDetail::CarpetAndCeilingShader;
            if (bPropFinish) DetailCode += FrontRoomsDrySurfaceDetail::PropShader;
            if (Dry.IsCove()) DetailCode += FrontRoomsDrySurfaceDetail::CoveShader;
            Graph->Code = MoveTemp(DetailCode) + Graph->Code;
            Graph->Code += TEXT(R"FRDRYSTAGE(
DetailedNormal = InitialNormal;
DetailedCavity = InitialCavity;
if (UseDryDetail > 0.5)
{
    FRDrySurface dry;
    float3 p = LWCToFloat(DryWorldCm).yzx * 0.01;
    float3 camera = LWCToFloat(DryCameraCm).yzx * 0.01;
    float3 n = normalize(GeometricNormal.yzx);
    float projectionY = ResolvedView.ViewToClip[1][1];
    float viewHeight = ResolvedView.ViewSizeAndInvSize.y;
    float footprint = dry.Footprint(p, n, camera, projectionY, viewHeight);
    if (IsOrthoProjection(ResolvedView))
    {
        float facing = max(abs(dot(n, ResolvedView.ViewForward.yzx)), 0.2);
        footprint = max(0.02 / (abs(projectionY) * max(viewHeight, 1.0) * facing), 1e-5);
    }
    float3 normalFrame = float3(1.0, DryGreenSign, 1.0);
    FRDryMaterial detail;
    detail.Color = color;
    detail.TangentNormal = InitialNormal * normalFrame;
    detail.Smoothness = smoothness;
    detail.Cavity = InitialCavity;
)FRDRYSTAGE");
            if (bCarpetOrCeiling)
            {
                Graph->Code += TEXT(R"FRDRYSTAGE(
    FRDryCarpetAndCeiling finish;
    float3 viewDirection = IsOrthoProjection(ResolvedView) ? -ResolvedView.ViewForward.yzx : normalize(camera - p);
    float2 viewAlongSurface = float2(dot(viewDirection, DryTangent.yzx), dot(viewDirection, DryBitangent.yzx));
    detail = finish.Apply(DryWear, DryWearSampler, DryMetres, footprint, viewAlongSurface,
        m1, m2, DryKind.x, DryA, DryB, DryC, detail);
    DetailedNormal = detail.TangentNormal * normalFrame;
)FRDRYSTAGE");
            }
            else if (Dry.IsPaintedBlock())
            {
                Graph->Code += TEXT(R"FRDRYSTAGE(
    FRPaintedBlock finish;
    float originalNormalY = detail.TangentNormal.y;
    dry.PaintRelief(DryRelief, DryReliefSampler, DryMetres, footprint, DryKind.y, DryKind.z, detail);
    detail = finish.Apply(DryWear, DryReliefSampler, p, n, DryMetres, footprint, DryA, DryB, DryC, originalNormalY, detail);
    DetailedNormal = normalize(detail.TangentNormal * normalFrame);
)FRDRYSTAGE");
            }
            else if (Dry.IsFineOnly())
            {
                Graph->Code += TEXT(R"FRDRYSTAGE(
    dry.PaintRelief(DryRelief, DryReliefSampler, DryMetres, footprint, DryKind.y, DryKind.z, detail);
    DetailedNormal = normalize(detail.TangentNormal * normalFrame);
)FRDRYSTAGE");
            }
            else if (Dry.IsHandledMetal())
            {
                Graph->Code += TEXT(R"FRDRYSTAGE(
    dry.HandledMetal(DryRelief, DryReliefSampler, (LWCToFloat(DryWorldCm) - LWCToFloat(DryPivot)) * 0.01, GeometricNormal,
        float3x3(OwnX, OwnY, OwnZ), Parameters.TangentToWorld, footprint, DryKind.y, DryKind.z, detail);
    DetailedNormal = normalize(detail.TangentNormal * normalFrame);
)FRDRYSTAGE");
            }
            else if (Dry.IsFabric())
            {
                Graph->Code += TEXT(R"FRDRYSTAGE(
    FRDryPropSurface finish;
    detail = finish.Fabric(p, LWCToFloat(DryPivot).yzx * 0.01, DryMetres, footprint, DryA, DryB, detail);
    DetailedNormal = detail.TangentNormal * normalFrame;
)FRDRYSTAGE");
            }
            else if (Dry.IsCove())
            {
                if (Dry.UsesReliefMap())
                    Graph->Code += TEXT("    dry.PaintRelief(DryRelief, DryReliefSampler, DryMetres, footprint, DryKind.y, DryKind.z, detail);\n");
                Graph->Code += TEXT(R"FRDRYSTAGE(
    FRDryCoveBase finish;
    detail = finish.Apply(DryWear, DryWearSampler, p, n, DryMetres, footprint, DryA, DryB, detail);
    DetailedNormal = normalize(detail.TangentNormal * normalFrame);
)FRDRYSTAGE");
            }
            else if (bPropFinish)
            {
                if (Dry.UsesReliefMap())
                    Graph->Code += TEXT("    dry.PaintRelief(DryRelief, DryReliefSampler, DryMetres, footprint, DryKind.y, DryKind.z, detail);\n");
                Graph->Code += TEXT(R"FRDRYSTAGE(
    FRDryPropSurface finish;
    float3 origin = LWCToFloat(DryPivot).yzx * 0.01;
)FRDRYSTAGE");
                const TCHAR* Sampler = Dry.UsesReliefMap() ? TEXT("DryReliefSampler") : TEXT("DryWearSampler");
                Graph->Code += FString::Printf(TEXT(R"FRDRYSTAGE(
    detail = finish.Apply(DryWear, %s, DryMetres, footprint, p, n, origin, DryKind.x, DryA, DryB, detail);
    DetailedNormal = detail.TangentNormal * normalFrame;
)FRDRYSTAGE"), Sampler);
            }
            else
            {
                Graph->Code += TEXT(R"FRDRYSTAGE(
    detail = dry.Apply(DryRelief, DryWear, DryReliefSampler, DryReliefSampler,
        p, n, DryMetres, footprint, DryKind, DryA, DryB, DryC, WallAmounts.y, false, detail);
    DetailedNormal = normalize(detail.TangentNormal * normalFrame);
)FRDRYSTAGE");
            }
            Graph->Code += TEXT(R"FRDRYSTAGE(
    color = detail.Color;
    smoothness = detail.Smoothness;
    DetailedCavity = detail.Cavity;
}
)FRDRYSTAGE");
        }
        Graph->Code += TEXT(R"FRMACRO(
float wet = smoothstep(0.35, 0.85, m1.b * 0.7 + m2.b * 0.5) * MacroAmounts.w;
color *= 1.0 - 0.32 * wet;
WearSmoothness = lerp(smoothness, 0.62, wet);
NormalFlatten = wet * 0.7;

float wall = 1.0 - saturate(abs(GeometricNormal.z) * 2.0);
float grimeHeight = HeightUnityMetres;
)FRMACRO");
        // Each sheet took the floor's dirt its own way.
        if (PrintedUvs) Graph->Code += TEXT("grimeHeight += (SheetEdge.z * 2.0 - 1.0) * GrimeJitter;\n");
        Graph->Code += TEXT(R"FRMACRO(
float floorBand = 1.0 - smoothstep(0.0, WallAmounts.z, grimeHeight);
float ceilBand = smoothstep(WallAmounts.w - 1.6, WallAmounts.w, grimeHeight);
float streak = m1.a * ceilBand;
color *= 1.0 - wall * (WallAmounts.x * 0.35 * floorBand * (0.6 + 0.4 * m1.g));
color = lerp(color, color * StainColor * 1.5, wall * saturate(WallAmounts.y * (streak * 0.8 + ceilBand * 0.15)));
)FRMACRO");
        if (PrintedUvs)
        {
            // Where wear took the paper's sheen: dirt, damp and how damp the wall is.
            Graph->Code += TEXT(R"FRMACRO(
float damp = smoothstep(0.45, 0.80, m1.b * 0.7 + m2.b * 0.5);
PaperWear = float3(saturate((1.0 - dirt) * 3.0 + floorBand * (0.6 + 0.4 * m1.g) * WallAmounts.x
    + streak * WallAmounts.y + ring * MacroAmounts.z * 3.0), damp * (0.5 + 0.5 * m2.g), damp);
)FRMACRO");
        }
        Graph->Code += TEXT("return color;\n");
        if (Profile.bFarShoreProjection && bDry)
        {
            auto* Datum = Node<UMaterialExpressionVectorParameter>(Material, -620, -360);
            Datum->ParameterName = FrontRoomsRunFarShore::ProjectOffset;
            Datum->DefaultValue = FLinearColor::Transparent;
            ConnectCustom(*Graph, TEXT("FarShoreDryDatumCm"), Datum, 5);
            Graph->Code.ReplaceInline(TEXT("LWCToFloat(DryWorldCm).yzx * 0.01"),
                TEXT("(LWCToFloat(DryWorldCm).yzx * 0.01 + FarShoreDryDatumCm.yzx * 0.01)"));
            Graph->Code.ReplaceInline(TEXT("LWCToFloat(DryCameraCm).yzx * 0.01"),
                TEXT("(LWCToFloat(DryCameraCm).yzx * 0.01 + FarShoreDryDatumCm.yzx * 0.01)"));
        }
        if (Profile.bFarShoreDrive)
        {
            auto* Scale = Node<UMaterialExpressionScalarParameter>(Material, -620, -500);
            Scale->ParameterName = FrontRoomsRunFarShore::MacroScale;
            Scale->DefaultValue = 1.f;
            ConnectCustom(*Graph, TEXT("FarShoreMacroScale"), Scale);
            Graph->Code.ReplaceInline(TEXT("MacroAmounts.x);"), TEXT("MacroAmounts.x * FarShoreMacroScale);"));
            Graph->Code.ReplaceInline(TEXT("MacroAmounts.y * smoothstep"), TEXT("MacroAmounts.y * FarShoreMacroScale * smoothstep"));
        }
        Graph->RebuildOutputs();
        return Graph;
    }

    /**
     * What makes a wall read as hung sheets (FrontRoomsSurface.shader, HungSeam and the substrate): the emboss in the tone,
     * each seam's lap, dirt and shadow, the uneven wall under the paper and the wear in its sheen.
     * It runs after the macro wear, which only multiplies the colour, so the order does not change the result.
     */
    UMaterialExpressionCustom* BuildHungPaper(UMaterial& Material, const FProfileInputs& Profile,
        UMaterialExpressionCustom& Sheet, UMaterialExpressionCustom& Wear, UMaterialExpression& Normal, int32 NormalPin,
        UMaterialExpression* Cavity, UMaterialExpressionCustom& SurfaceUv)
    {
        auto* WallUv = Node<UMaterialExpressionCustom>(Material, -1300, 2620);
        WallUv->Description = TEXT("Wall under the paper, 6 by 3 metres");
        WallUv->OutputType = CMOT_Float2;
        WallUv->Code = TEXT("return float2(Metres.x / 6.0, 1.0 - Metres.y / 3.0);");
        ConnectCustom(*WallUv, TEXT("Metres"), &SurfaceUv, 1);
        WallUv->RebuildOutputs();

        auto* Graph = Node<UMaterialExpressionCustom>(Material, 420, -120);
        Graph->Description = TEXT("FrontRooms hung sheets, seams and wall relief");
        Graph->OutputType = CMOT_Float3;
        const auto Output = [Graph](const TCHAR* Name, ECustomMaterialOutputType Type)
        {
            FCustomOutput& Pin = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = Type;
        };
        Output(TEXT("HungSmoothness"), CMOT_Float1);
        Output(TEXT("HungNormal"), CMOT_Float3);
        Output(TEXT("HungCavity"), CMOT_Float1);

        ConnectCustom(*Graph, TEXT("Color"), &Wear);
        ConnectCustom(*Graph, TEXT("Smoothness"), &Wear, 1);
        ConnectCustom(*Graph, TEXT("PaperWear"), &Wear, 3);
        ConnectCustom(*Graph, TEXT("Bump"), &Normal, NormalPin);
        ConnectCustom(*Graph, TEXT("Cavity"), Cavity ? Cavity : Constant(Material, 1.f, 100, 40));
        ConnectCustom(*Graph, TEXT("SheetEdge"), &Sheet, PrintedPins::SheetEdge);
        ConnectCustom(*Graph, TEXT("WallIndex"), &Sheet, PrintedPins::WallIndex);
        ConnectCustom(*Graph, TEXT("Height"), &SurfaceUv, 5);
        ConnectCustom(*Graph, TEXT("Under"), Sample(Material, Profile.Substrate, 2620, nullptr, false, WallUv));
        ConnectCustom(*Graph, TEXT("Sheet"), Constant4(Material, Profile.PrintSheet, 100, 140));
        ConnectCustom(*Graph, TEXT("Seam"), Constant4(Material, Profile.PrintSeam, 100, 260));
        ConnectCustom(*Graph, TEXT("Strip"), Constant4(Material, Profile.PrintStrip, 100, 380));
        ConnectCustom(*Graph, TEXT("Sheen"), Constant4(Material, Profile.PrintSheen, 100, 500));
        ConnectCustom(*Graph, TEXT("Relief"), Constant(Material, Profile.PrintRelief, 100, 620));
        // The importer turned the green of both normal maps over.
        const auto Green = [](const FTextureInput& Map) { return Map.Texture->bFlipGreenChannel ? -1.f : 1.f; };
        ConnectCustom(*Graph, TEXT("Greens"), Constant(Material,
            FLinearColor(Green(Profile.Normal), Green(Profile.Substrate), 0.f), 100, 740));

        Graph->Code = TEXT(R"FRHUNG(
struct FHungSeam
{
    float Hash(uint x)
    {
        x ^= x >> 16; x *= 0x7feb352du; x ^= x >> 15; x *= 0x846ca68bu; x ^= x >> 16;
        return (x & 0xffffu) / 65535.0;
    }
    float Noise(float x, uint seed)
    {
        float i = floor(x), f = x - i;
        f = f * f * (3.0 - 2.0 * f);
        uint k = (uint)(int)i;
        return lerp(Hash(k * 2654435761u + seed), Hash((k + 1u) * 2654435761u + seed), f);
    }
};
FHungSeam paper;
float gloss = SheetEdge.z * 2.0 - 1.0;
float3 n = Bump * float3(1.0, Greens.x, 1.0);
n.xy *= 1.0 + Strip.w * gloss;
// The lamps are overhead and most of a wall's light is soft, so the relief also goes into the tone.
float tone = 1.0 + Relief.x * n.y;
float smoothness = Smoothness + Strip.z * gloss - Sheen.x * PaperWear.x - Sheen.y * PaperWear.y;
float cavity = Cavity;

// Millimetre terms fade to their area mean once they are under a pixel.
float d = abs(SheetEdge.x), w = SheetEdge.y, lap = Sheet.z * 0.001;
[branch]
if (d <= max(Seam.x * 0.002, lap + 0.008) + w * 2.0)
{
    uint seed = (uint)round(SheetEdge.w) * 1543u + (uint)round(WallIndex) * 65537u + 5u;
    float random = paper.Hash(seed);
    float damp = PaperWear.z;
    float along = paper.Noise(Height * 3.1 + random * 37.0, seed) * 0.65 + paper.Noise(Height * 9.7 + random * 11.0, seed + 1u) * 0.35;
    float open = 0.0;
    if (random > 1.0 - Seam.w || damp > 0.55)
        open = smoothstep(0.62, 0.74, paper.Noise(Height * 1.7 + random * 53.0, seed + 2u));
    // Adhesive left along the joint is dull and gathers dirt.
    float halfBand = Seam.x * 0.001;
    float band = smoothstep(halfBand + 0.5 * w, halfBand - 0.5 * w + 1e-5, d) * saturate(2.0 * halfBand / w);
    smoothness -= Sheen.z * band * (0.5 + along);
    tone *= 1.0 - 0.10 * Sheet.w * band * (0.4 + along);
    // The top sheet's edge rises to the joint, more where it is damp.
    float sigma = max(halfBand * 0.55, 1e-4);
    float ridge = Seam.y * 0.001 * (0.35 + 1.1 * along) * (1.0 + 1.4 * damp);
    float slope = 2.0 * d / (sigma * sigma) * ridge * exp(-(d * d) / (sigma * sigma));
    float keep = saturate(sigma / w);
    smoothness -= saturate(abs(slope) * 8.0) * (1.0 - keep) * 0.03;
    // The hairline, wider where the joint has opened.
    float hair = Seam.z * 0.001 + open * 0.0022;
    float joint = saturate((hair * 0.5 + 0.5 * w - d) / w) * saturate(hair / w);
    tone *= 1.0 - joint * (0.45 + 0.4 * open);
    cavity *= 1.0 - 0.5 * joint;
    // The lap: a double layer on the top sheet, its shadow on the sheet below.
    float side = SheetEdge.x >= 0.0 ? 1.0 : -1.0;
    if (side > 0.0)
    {
        float doubled = smoothstep(lap + 0.5 * w, lap - 0.5 * w + 1e-5, d);
        tone *= 1.0 - 0.055 * doubled;
        float rise = smoothstep(0.0, 0.0025, d) * (1.0 - smoothstep(lap - 0.002, lap + 0.002, d));
        slope += 0.05 * (1.0 - rise) * doubled;
    }
    else
    {
        float shadow = exp(-d / max(0.0028, 0.5 * w)) * saturate(0.0028 / w * 2.0);
        tone *= 1.0 - 0.42 * shadow;
        cavity *= 1.0 - 0.5 * shadow;
    }
    n.x += side * slope * keep;
}

float3 under = Under * float3(Relief.y, Relief.y * Greens.y, 1.0);
tone *= 1.0 + Relief.z * under.y;
n = normalize(n);
float3 t = n + float3(0.0, 0.0, 1.0);
float3 u = under * float3(-1.0, -1.0, 1.0);
n = normalize(t * (dot(t, u) / t.z) - u);
HungNormal = n * float3(1.0, Greens.x, 1.0);
HungSmoothness = smoothness;
HungCavity = cavity;
return Color * max(tone, 0.0);
)FRHUNG");
        Graph->RebuildOutputs();
        return Graph;
    }

    /** What use did to the outside edge of a wall: thinner spray over the bead, chips, the film of hands, worn paper. */
    UMaterialExpressionCustom* BuildWallEdge(UMaterial& Material, const FProfileInputs& Profile, UMaterialExpression& Color,
        UMaterialExpression& Smoothness, int32 SmoothnessPin, UMaterialExpression& Normal, int32 NormalPin,
        UMaterialExpression* Cavity, int32 CavityPin, UMaterialExpressionCustom& SurfaceUv)
    {
        auto* Graph = Node<UMaterialExpressionCustom>(Material, 760, -120);
        Graph->Description = TEXT("FrontRooms worn wall edge");
        Graph->OutputType = CMOT_Float3;
        const auto Output = [Graph](const TCHAR* Name, ECustomMaterialOutputType Type)
        {
            FCustomOutput& Pin = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = Type;
        };
        Output(TEXT("EdgeSmoothness"), CMOT_Float1);
        Output(TEXT("EdgeNormal"), CMOT_Float3);
        Output(TEXT("EdgeCavity"), CMOT_Float1);
        ConnectCustom(*Graph, TEXT("Color"), &Color);
        ConnectCustom(*Graph, TEXT("Smoothness"), &Smoothness, SmoothnessPin);
        ConnectCustom(*Graph, TEXT("Bump"), &Normal, NormalPin);
        ConnectCustom(*Graph, TEXT("Cavity"), Cavity ? Cavity : Constant(Material, 1.f, 500, 40), CavityPin);
        ConnectCustom(*Graph, TEXT("EdgeUV"), Node<UMaterialExpressionTextureCoordinate>(Material, 500, 140));
        ConnectCustom(*Graph, TEXT("Metres"), &SurfaceUv, 1);
        ConnectCustom(*Graph, TEXT("Height"), &SurfaceUv, 5);
        ConnectCustom(*Graph, TEXT("FaceNormal"), &SurfaceUv, FaceNormalPin(Profile));
        auto* World = Node<UMaterialExpressionWorldPosition>(Material, 500, 240);
        World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
        ConnectCustom(*Graph, TEXT("PointCm"), World);
        ConnectCustom(*Graph, TEXT("CameraCm"), Node<UMaterialExpressionCameraPositionWS>(Material, 500, 330));
        ConnectWallEdge(Material, *Graph, TEXT("PivotCm"), false, 500, 420);
        auto* Wear = Node<UMaterialExpressionScalarParameter>(Material, 500, 620);
        Wear->ParameterName = FrontRoomsWallEdgeShader::WearParameter;
        Wear->DefaultValue = 1.f;
        Wear->bUseCustomPrimitiveData = true;
        Wear->PrimitiveDataIndex = FrontRoomsWallEdgeShader::WearSlot(Profile.bPrintedPaper);
        ConnectCustom(*Graph, TEXT("Wear"), Wear);
        ConnectCustom(*Graph, TEXT("Paper"), Constant(Material, Profile.bPrintedPaper ? 1.f : 0.f, 500, 700));
        const bool bFlipGreen = Profile.Normal.Texture && Profile.Normal.Texture->bFlipGreenChannel;
        ConnectCustom(*Graph, TEXT("GreenSign"), Constant(Material, bFlipGreen ? -1.f : 1.f, 500, 780));
        Graph->Code = FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsWallEdgeShader::Wear;
        Graph->RebuildOutputs();
        return Graph;
    }

    /** The marks of hands, shoes and carts on the doors of the map. */
    UMaterialExpressionCustom* BuildDoorUse(UMaterial& Material, const FProfileInputs& Profile, UMaterialExpression& Color,
        UMaterialExpression& Smoothness, int32 SmoothnessPin, UMaterialExpression* Cavity, int32 CavityPin, UMaterialExpressionCustom& SurfaceUv)
    {
        auto* Graph = Node<UMaterialExpressionCustom>(Material, 420, -260);
        Graph->Description = TEXT("FrontRooms door in use");
        Graph->OutputType = CMOT_Float3;
        for (const TCHAR* Name : {TEXT("UseSmoothness"), TEXT("UseCavity")})
        {
            FCustomOutput& Pin = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = CMOT_Float1;
        }
        ConnectCustom(*Graph, TEXT("Color"), &Color);
        ConnectCustom(*Graph, TEXT("Smoothness"), &Smoothness, SmoothnessPin);
        ConnectCustom(*Graph, TEXT("Cavity"), Cavity ? Cavity : Constant(Material, 1.f, 160, 40), CavityPin);
        ConnectCustom(*Graph, TEXT("FaceNormal"), &SurfaceUv, 4);
        auto* World = Node<UMaterialExpressionWorldPosition>(Material, -140, 140);
        World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
        ConnectCustom(*Graph, TEXT("PointCm"), World);
        ConnectCustom(*Graph, TEXT("CameraCm"), Node<UMaterialExpressionCameraPositionWS>(Material, 160, 230));
        auto* Local = Node<UMaterialExpressionTransformPosition>(Material, 160, 320);
        Local->TransformSourceType = TRANSFORMPOSSOURCE_World;
        Local->TransformType = TRANSFORMPOSSOURCE_Local;
        Local->Input.Connect(0, World);
        ConnectCustom(*Graph, TEXT("LocalCm"), Local);
        ConnectCustom(*Graph, TEXT("Use"), DoorUse(Material, 160, 410));
        ConnectCustom(*Graph, TEXT("Finish"), Constant(Material, float(Profile.DoorUse), 160, 500));
        Graph->Code = FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsDoorUse::Code();
        Graph->RebuildOutputs();
        return Graph;
    }

    /** The soft rim of cloth at a grazing view. The source adds it to the diffuse of every light, so it goes into the colour. */
    UMaterialExpression* BuildClothSheen(UMaterial& Material, float Amount, UMaterialExpression& Base)
    {
        auto* Enabled = Node<UMaterialExpressionScalarParameter>(Material, 20, -80);
        Enabled->ParameterName = FrontRoomsDrySurfaceDetail::EnabledParameter;
        Enabled->DefaultValue = 1.f;
        auto* Sheen = Node<UMaterialExpressionCustom>(Material, 260, -380);
        Sheen->Description = TEXT("FrontRooms cloth sheen");
        Sheen->OutputType = CMOT_Float3;
        ConnectCustom(*Sheen, TEXT("Color"), &Base);
        ConnectCustom(*Sheen, TEXT("Amount"), Constant(Material, Amount, 20, -260));
        ConnectCustom(*Sheen, TEXT("Enabled"), Enabled);
        ConnectCustom(*Sheen, TEXT("Normal"), Node<UMaterialExpressionPixelNormalWS>(Material, 20, -200));
        ConnectCustom(*Sheen, TEXT("ToEye"), Node<UMaterialExpressionCameraVectorWS>(Material, 20, -140));
        Sheen->Code = TEXT(R"(
#if LUMEN_CARD_CAPTURE
return Color;
#else
float grazing = 1.0 - saturate(dot(Normal, ToEye));
float3 cloth = lerp(Color, dot(Color, float3(0.2126, 0.7152, 0.0722)), 0.4) * 1.8 + 0.015;
return Color + cloth * (Amount * saturate(Enabled) * grazing * grazing * grazing);
#endif
)");
        Sheen->RebuildOutputs();
        return Sheen;
    }

    // The original branch uses raw mesh UVs in metres, before any base-map tiling.
    // Use the asset sampler: Repeat for pairs, Mirror-U/Repeat-V for DoorWear_*Map.
    UMaterialExpressionCustom* BuildLeafWear(UMaterial& Material, const FLeafWearSettings& Wear,
        UMaterialExpression& Base, UMaterialExpression& Smoothness)
    {
        if (!Wear.bEnabled || !Wear.Map.Texture) return nullptr;

        auto* Graph = Node<UMaterialExpressionCustom>(Material, -160, -485);
        Graph->Description = TEXT("FrontRooms authored door leaf wear");
        Graph->OutputType = CMOT_Float3;
        auto& WornSmoothness = Graph->AdditionalOutputs.AddDefaulted_GetRef();
        WornSmoothness.OutputName = TEXT("WornSmoothness");
        WornSmoothness.OutputType = CMOT_Float1;

        auto* Uv = Node<UMaterialExpressionTextureCoordinate>(Material, -620, -675);
        auto* Rect = Node<UMaterialExpressionConstant4Vector>(Material, -620, -765);
        Rect->Constant = Wear.Rect;
        auto* Mask = Node<UMaterialExpressionTextureObject>(Material, -620, -565);
        Mask->Texture = Wear.Map.Texture;
        Mask->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Wear.Map.Texture);
        ConnectCustom(*Graph, TEXT("SourceColor"), &Base);
        ConnectCustom(*Graph, TEXT("SourceSmoothness"), &Smoothness);
        ConnectCustom(*Graph, TEXT("MeshUv"), Uv);
        ConnectCustom(*Graph, TEXT("WearRect"), Rect);
        ConnectCustom(*Graph, TEXT("ChipColor"), Constant(Material, Wear.Chip, -620, -460));
        ConnectCustom(*Graph, TEXT("WearMask"), Mask);

        Graph->Code = TEXT(R"FRLEAFWEAR(
float2 metres = float2(MeshUv.x, 1.0 - MeshUv.y);
float2 uv = (metres - WearRect.xy) * WearRect.zw;
float4 wear = Texture2DSample(WearMask, WearMaskSampler, float2(uv.x, 1.0 - uv.y));
WornSmoothness = SourceSmoothness * (1.0 - 0.5 * wear.g) * (1.0 - 0.3 * wear.a) + 0.20 * wear.b;
return lerp(SourceColor * (1.0 - 0.35 * wear.r), ChipColor, wear.a);
)FRLEAFWEAR");
        Graph->RebuildOutputs();
        return Graph;
    }

    UMaterialExpressionCustom* BuildDoorDamage(UMaterial& Material, const FDoorDamageSettings& Settings,
        UMaterialExpressionCustom& SurfaceUv, UMaterialExpression& Base, UMaterialExpression& Smoothness, int32 SmoothnessPin,
        UMaterialExpression* Cavity, int32 CavityPin, UMaterialExpression* Normal, int32 NormalPin, bool bWorldNormal)
    {
        auto* World = Node<UMaterialExpressionWorldPosition>(Material, -1280, 1520);
        World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
        auto* Local = Node<UMaterialExpressionTransformPosition>(Material, -1090, 1520);
        Local->TransformSourceType = TRANSFORMPOSSOURCE_World;
        Local->TransformType = TRANSFORMPOSSOURCE_Local;
        Local->Input.Connect(0, World);

        auto* LocalNormal = Node<UMaterialExpressionTransform>(Material, -1090, 1640);
        LocalNormal->TransformSourceType = TRANSFORMSOURCE_World;
        LocalNormal->TransformType = TRANSFORM_Local;
        LocalNormal->Input.Connect(4, &SurfaceUv);
        auto* Rect = Node<UMaterialExpressionConstant4Vector>(Material, -1090, 1760);
        Rect->Constant = Settings.Rect;

        auto* Uv = Node<UMaterialExpressionCustom>(Material, -840, 1520);
        Uv->Description = TEXT("Door damage coordinates and face selection");
        Uv->OutputType = CMOT_Float2;
        auto& InRect = Uv->AdditionalOutputs.AddDefaulted_GetRef();
        InRect.OutputName = TEXT("Inside");
        InRect.OutputType = CMOT_Float1;
        ConnectCustom(*Uv, TEXT("LocalCm"), Local);
        ConnectCustom(*Uv, TEXT("LocalDirection"), LocalNormal);
        ConnectCustom(*Uv, TEXT("DamageRect"), Rect);
        Uv->Code = FrontRoomsDoorDamage::Coordinates;
        Uv->RebuildOutputs();

        const auto SampleDamage = [&](UTexture2D* Texture, int32 Y)
        {
            auto* SampleNode = Node<UMaterialExpressionTextureSample>(Material, -580, Y);
            SampleNode->Texture = Texture;
            SampleNode->SamplerType = MaterialExpressionUtils::GetSamplerTypeForTexture(Texture);
            SampleNode->SamplerSource = SSM_Clamp_WorldGroupSettings;
            SampleNode->Coordinates.Connect(0, Uv);
            return SampleNode;
        };
        auto* Stage = Node<UMaterialExpressionScalarParameter>(Material, -580, 1910);
        Stage->ParameterName = FrontRoomsDoorDamage::StageParameter;
        Stage->DefaultValue = Settings.Stage;

        if (Normal && !bWorldNormal)
        {
            auto* Transform = Node<UMaterialExpressionTransform>(Material, -580, 2020);
            Transform->Input.Connect(NormalPin, Normal);
            Normal = Transform;
            NormalPin = 0;
        }
        const auto LocalAxisToWorld = [&](FLinearColor Axis, int32 Y)
        {
            auto* Transform = Node<UMaterialExpressionTransform>(Material, -580, Y);
            Transform->TransformSourceType = TRANSFORMSOURCE_Local;
            Transform->Input.Connect(0, Constant(Material, Axis, -780, Y));
            return Transform;
        };

        auto* Graph = Node<UMaterialExpressionCustom>(Material, -120, 1520);
        Graph->Description = TEXT("Authored leaf damage onset, fibre, fines and relief");
        Graph->OutputType = CMOT_Float3;
        const auto Output = [&](FName Name, ECustomMaterialOutputType Type)
        {
            auto& Pin = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = Type;
        };
        Output(TEXT("DamageSmoothness"), CMOT_Float1);
        Output(TEXT("DamageNormal"), CMOT_Float3);
        Output(TEXT("DamageCavity"), CMOT_Float1);

        ConnectCustom(*Graph, TEXT("SourceColor"), &Base);
        ConnectCustom(*Graph, TEXT("SourceSmoothness"), &Smoothness, SmoothnessPin);
        ConnectCustom(*Graph, TEXT("SourceCavity"), Cavity ? Cavity : Constant(Material, 1.f, -580, 2130), CavityPin);
        ConnectCustom(*Graph, TEXT("SourceNormalWS"), Normal ? Normal : &SurfaceUv, Normal ? NormalPin : 4);
        ConnectCustom(*Graph, TEXT("LocalCm"), Local);
        ConnectCustom(*Graph, TEXT("Inside"), Uv, 1);
        ConnectCustom(*Graph, TEXT("Onset"), SampleDamage(Settings.Onset.Texture, 1520), 5);
        ConnectCustom(*Graph, TEXT("Relief"), SampleDamage(Settings.Normal.Texture, 1730));
        ConnectCustom(*Graph, TEXT("Stage"), Stage);
        ConnectCustom(*Graph, TEXT("FinesColor"), Constant(Material, Settings.Fines, -580, 2240));
        ConnectCustom(*Graph, TEXT("DamageWorldU"), LocalAxisToWorld(FLinearColor(1.f, 0.f, 0.f), 2350));
        ConnectCustom(*Graph, TEXT("DamageWorldV"), LocalAxisToWorld(FLinearColor(0.f, 0.f, 1.f), 2470));
        const float GreenSign = Settings.Normal.Texture->bFlipGreenChannel ? -1.f : 1.f;
        ConnectCustom(*Graph, TEXT("NormalGreenSign"), Constant(Material, GreenSign, -580, 2580));
        Graph->Code = FrontRoomsDoorDamage::Response;
        Graph->RebuildOutputs();
        return Graph;
    }

    /** The skirting in lengths. Its relief is in the mesh, so that it needs no maps. */
    void BuildWallBaseStrip(UMaterial& Material, const FProfileInputs& Profile)
    {
        auto* Graph = Node<UMaterialExpressionCustom>(Material, -300, 0);
        Graph->Description = TEXT("FrontRooms skirting lengths");
        Graph->OutputType = CMOT_Float3;
        for (const TCHAR* Name : {TEXT("StripSmoothness"), TEXT("StripCavity")})
        {
            FCustomOutput& Pin = Graph->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = Name;
            Pin.OutputType = CMOT_Float1;
        }
        ConnectCustom(*Graph, TEXT("Color"), Constant(Material, Profile.BaseColor, -700, -200));
        ConnectCustom(*Graph, TEXT("Smoothness"), Constant(Material, Profile.Smoothness, -700, -100));
        ConnectCustom(*Graph, TEXT("StripUV"), Node<UMaterialExpressionTextureCoordinate>(Material, -700, 0));
        auto* Aux = Node<UMaterialExpressionTextureCoordinate>(Material, -700, 100);
        Aux->CoordinateIndex = 1;
        ConnectCustom(*Graph, TEXT("StripAux"), Aux);
        auto* Origin = Node<UMaterialExpressionTransformPosition>(Material, -700, 200);
        Origin->TransformSourceType = TRANSFORMPOSSOURCE_Instance;
        Origin->TransformType = TRANSFORMPOSSOURCE_World;
        Origin->Input.Connect(0, Constant(Material, FLinearColor::Black, -950, 200));
        ConnectCustom(*Graph, TEXT("PivotCm"), Origin);
        auto* Wear = Node<UMaterialExpressionScalarParameter>(Material, -700, 320);
        Wear->ParameterName = FrontRoomsWallEdgeShader::WearParameter;
        Wear->DefaultValue = 1.f;
        ConnectCustom(*Graph, TEXT("Wear"), Wear);
        Graph->Code = FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsWallEdgeShader::Strip;
        Graph->RebuildOutputs();
        auto* Clamp = Node<UMaterialExpressionSaturate>(Material, 0, 100);
        Clamp->Input.Connect(1, Graph);
        auto* Roughness = Node<UMaterialExpressionOneMinus>(Material, 150, 100);
        Roughness->Input.Connect(0, Clamp);
        UMaterialEditorOnlyData* Data = Material.GetEditorOnlyData();
        Data->BaseColor.Connect(0, Graph);
        Data->Roughness.Connect(0, Roughness);
        Data->AmbientOcclusion.Connect(2, Graph);
        Material.bTangentSpaceNormal = true;
    }

    void BuildGraph(UMaterial& Material, const FProfileInputs& Profile)
    {
        Material.PreEditChange(nullptr);
        Material.GetExpressionCollection().Empty();
        UMaterialEditorOnlyData* Data = Material.GetEditorOnlyData();
        Data->BaseColor = FColorMaterialInput();
        Data->Normal = FVectorMaterialInput();
        Data->Roughness = FScalarMaterialInput();
        Data->Metallic = FScalarMaterialInput();
        Data->AmbientOcclusion = FScalarMaterialInput();
        Data->EmissiveColor = FColorMaterialInput();
        Data->Opacity = FScalarMaterialInput();
        Data->OpacityMask = FScalarMaterialInput();
        Data->SubsurfaceColor = FColorMaterialInput();
        Material.MaterialDomain = MD_Surface;
        Material.BlendMode = Profile.bGlass ? BLEND_Translucent : (Profile.bMasked ? BLEND_Masked : BLEND_Opaque);
        Material.SetShadingModel(Profile.bThinLaminate ? MSM_TwoSidedFoliage : MSM_DefaultLit);
        Material.TranslucencyLightingMode = TLM_SurfacePerPixelLighting;
        Material.OpacityMaskClipValue = Profile.Cutoff;
        Material.TwoSided = Profile.bGlass;
        if (Profile.bPlacardLens)
        {
            // Prop_LensNonGlare.mat: One / OneMinusSrcAlpha, depth test on and no depth write.
            Material.BlendMode = BLEND_AlphaComposite;
            Material.bDisableDepthTest = false;
        }
        if (Profile.GlassProfile)
        {
            const bool bDoorLite = Profile.Name.StartsWith(TEXT("Glass_Wired")) || Profile.Name.StartsWith(TEXT("Glass_Tempered"));
            if (bDoorLite) FrontRoomsTitleDoorMaterials::BuildDoorLite(Material, Profile.GlassProfile);
            else
            {
                const auto Scalars = ObjectField(*Profile.GlassProfile, TEXT("scalarParameters"));
                const auto Colors = ObjectField(*Profile.GlassProfile, TEXT("colorParameters"));
                FrontRoomsGlassMaterial::FBuild Pane;
                Pane.Grime = Profile.GlassGrime.Texture;
                Pane.Relief = Profile.Normal.Texture;
                FrontRoomsGlassMaterial::Build(Material,
                    [&](const TCHAR* Property, float Default) { return Number(Scalars, Property, Default); },
                    [&](const TCHAR* Property, FLinearColor Default) { return Color(Colors, Property, Default); }, Pane);
            }
            Material.PostEditChange();
            Material.MarkPackageDirty();
            return;
        }
        if (Profile.bWallBaseStrip)
        {
            BuildWallBaseStrip(Material, Profile);
            Material.PostEditChange();
            Material.MarkPackageDirty();
            return;
        }
        UMaterialExpressionScalarParameter* PlanarSnap = nullptr;
        if (Profile.UsesWallMatchParameters())
        {
            PlanarSnap = Node<UMaterialExpressionScalarParameter>(Material, -2500, -790);
            PlanarSnap->ParameterName = TEXT("FrontRoomsPlanarSnap");
            PlanarSnap->DefaultValue = Profile.bPlanarSnap ? 1.f : 0.f;
        }
        auto* SurfaceUv = Profile.bPackedCavity ? BuildSurfaceUv(Material, Profile, PlanarSnap) : nullptr;
        const bool bDryDetail = SurfaceUv && Profile.DryDetail.IsEnabled();
        auto* Tile = Profile.PoolTile.bEnabled ? FrontRoomsPoolTileMaterial::Build(Material, Profile.PoolTile,
            { *Profile.Albedo.Texture, *Profile.SmoothnessMap.Texture, Profile.Normal.Texture,
                Profile.PoolTileFace.Texture, Profile.BaseColor, Profile.TileSize, Profile.Smoothness,
                Profile.CavityStrength, Profile.NormalStrength, Profile.bMeshUv }, *SurfaceUv) : nullptr;
        const bool bProjectNormal = !Tile && SurfaceUv && !Profile.bMeshUv && (Profile.Normal.Texture || bDryDetail);
        Material.bTangentSpaceNormal = !Tile && !bProjectNormal;

        UMaterialExpressionTextureSample* Albedo = !Tile && Profile.Albedo.Texture
            ? Sample(Material, Profile.Albedo, 0, nullptr, false, SurfaceUv) : nullptr;
        UMaterialExpressionScalarParameter* RoomSheet = nullptr;
        UMaterialExpressionScalarParameter* LockedSheet = nullptr;
        if (Profile.bPlacard)
        {
            RoomSheet = Node<UMaterialExpressionScalarParameter>(Material, -1800, -30);
            RoomSheet->ParameterName = FrontRoomsPlacardPhosphor::RoomSheet;
            RoomSheet->DefaultValue = 0.f;
            LockedSheet = Node<UMaterialExpressionScalarParameter>(Material, -1800, 120);
            LockedSheet->ParameterName = FrontRoomsPlacardPhosphor::LockedSheet;
            LockedSheet->DefaultValue = 1.f;
        }
        const auto SelectPlacardSheet = [&](UMaterialExpression* Source, const FTextureInput& Room,
            const FTextureInput& Phase0, int32 Y, FName RoomName, FName Phase0Name) -> UMaterialExpression*
        {
            auto* Station = Node<UMaterialExpressionLinearInterpolate>(Material, -820, Y);
            Station->A.Connect(0, Sample(Material, Phase0, Y - 160, nullptr, false, SurfaceUv, Phase0Name));
            Station->B.Connect(0, Sample(Material, Room, Y + 160, nullptr, false, SurfaceUv, RoomName));
            Station->Alpha.Connect(0, LockedSheet);
            auto* Selected = Node<UMaterialExpressionLinearInterpolate>(Material, -610, Y);
            Selected->A.Connect(0, Source);
            Selected->B.Connect(0, Station);
            Selected->Alpha.Connect(0, RoomSheet);
            return Selected;
        };
        UMaterialExpression* Base = Tile ? Tile : Constant(Material, Profile.BaseColor, -1050, -140);
        if (Albedo)
        {
            auto* Color = Profile.bPlacard
                ? SelectPlacardSheet(Albedo, Profile.PlacardRoomAlbedo, Profile.PlacardPhase0Albedo, 140,
                    FrontRoomsPlacardPhosphor::RoomPrint, FrontRoomsPlacardPhosphor::PhaseZeroPrint) : Albedo;
            Base = Multiply(Material, Color, Base, -730, -130);
        }
        UMaterialExpressionCustom* PrintedUvs = nullptr;
        if (Profile.bPrintedPaper)
        {
            PrintedUvs = BuildPrintedUvs(Material, Profile, PlanarSnap);
            Base = Multiply(Material, BuildPrintedBase(Material, Profile, PrintedUvs), Base, -100, -130);
        }
        UMaterialExpression* Normal = Tile;
        if (!Tile && Profile.Normal.Texture)
        {
            Normal = Sample(Material, Profile.Normal, 650, PrintedUvs, false, SurfaceUv);
            if (Profile.UsesWallMatchParameters())
            {
                auto* Strength = Node<UMaterialExpressionScalarParameter>(Material, -1050, 790);
                Strength->ParameterName = TEXT("FrontRoomsBumpScale");
                Strength->DefaultValue = Profile.NormalStrength;
                auto* Scaled = Node<UMaterialExpressionCustom>(Material, -350, 650);
                Scaled->OutputType = CMOT_Float3;
                Scaled->Description = TEXT("Wall finish bump scale");
                Scaled->Code = TEXT("return Strength == 1.0 ? Bump : normalize(Bump * float3(Strength, Strength, 1.0));");
                ConnectCustom(*Scaled, TEXT("Strength"), Strength);
                ConnectCustom(*Scaled, TEXT("Bump"), Normal);
                Scaled->RebuildOutputs();
                Normal = Scaled;
            }
            else if (!FMath::IsNearlyEqual(Profile.NormalStrength, 1.0f))
            {
                auto* Normalize = Node<UMaterialExpressionNormalize>(Material, -350, 650);
                const FLinearColor Strength(Profile.NormalStrength, Profile.NormalStrength, 1.0f);
                Normalize->VectorInput.Connect(0, Multiply(Material, Normal, Constant(Material, Strength, -1050, 790), -700, 650));
                Normal = Normalize;
            }

        }

        UMaterialExpressionTextureSample* Mask = !Tile && Profile.SmoothnessMap.Texture
            ? Sample(Material, Profile.SmoothnessMap, 920, PrintedUvs, false, SurfaceUv) : nullptr;
        UMaterialExpression* Smoothness = Tile ? Tile : Constant(Material, Profile.Smoothness, -1010, 1100);
        UMaterialExpression* Cavity = Tile;
        if (Mask)
        {
            Smoothness = Multiply(Material, Mask, Smoothness, -690, 920, 1);
            if (Profile.bPackedCavity && Profile.CavityStrength > 0.0f)
            {
                auto* Occlusion = Node<UMaterialExpressionLinearInterpolate>(Material, -410, 1060);
                Occlusion->ConstA = 1.0f;
                Occlusion->ConstAlpha = Profile.CavityStrength;
                Occlusion->B.Connect(2, Mask);
                Cavity = Occlusion;
            }
        }
        auto* LeafWear = BuildLeafWear(Material, Profile.LeafWear, *Base, *Smoothness);
        UMaterialExpression* WornColor = LeafWear ? LeafWear : Base;
        UMaterialExpression* WornSmoothness = LeafWear ? LeafWear : Smoothness;
        const int32 WornSmoothnessPin = LeafWear ? 1 : Tile ? FrontRoomsPoolTileMaterial::Pins::Smoothness : 0;
        auto* Macro = SurfaceUv ? BuildMacroWear(Material, Profile, *WornColor, *WornSmoothness,
            Normal, Cavity, *SurfaceUv, WornSmoothnessPin, PrintedUvs) : nullptr;
        UMaterialExpression* FinalColor = Macro ? Macro : WornColor;
        UMaterialExpression* FinalSmoothness = Macro ? Macro : WornSmoothness;
        int32 SmoothnessOutput = Macro ? 1 : WornSmoothnessPin;
        int32 NormalOutput = Tile ? FrontRoomsPoolTileMaterial::Pins::Normal : 0;
        int32 CavityOutput = Tile ? FrontRoomsPoolTileMaterial::Pins::Cavity : 0;
        if (bDryDetail && (Profile.DryDetail.UsesReliefMap() || Profile.DryDetail.IsCarpetOrCeiling() || Profile.DryDetail.IsFabric()))
        {
            Normal = Macro;
            NormalOutput = 3;
        }
        if (bDryDetail && !Profile.DryDetail.IsPropFinish() && !Profile.DryDetail.IsFineOnly())
        {
            Cavity = Macro;
            CavityOutput = 4;
        }
        if (Normal)
        {
            if (Macro && Profile.MacroWear.Wet > 0.f)
            {
                auto* Flatten = Node<UMaterialExpressionLinearInterpolate>(Material, -320, 710);
                Flatten->A.Connect(NormalOutput, Normal);
                if (Tile) Flatten->B.Connect(4, SurfaceUv);
                else Flatten->B.Connect(0, Constant(Material, FLinearColor(0.f, 0.f, 1.f), -600, 820));
                Flatten->Alpha.Connect(2, Macro);
                auto* Normalize = Node<UMaterialExpressionNormalize>(Material, -160, 710);
                Normalize->VectorInput.Connect(0, Flatten);
                Normal = Normalize;
                NormalOutput = 0;
            }
            if (PrintedUvs && Macro)
            {
                auto* Hung = BuildHungPaper(Material, Profile, *PrintedUvs, *Macro, *Normal, NormalOutput, Cavity, *SurfaceUv);
                FinalColor = FinalSmoothness = Normal = Cavity = Hung;
                SmoothnessOutput = 1;
                NormalOutput = 2;
                CavityOutput = 3;
            }
            if (Profile.bWallEdge)
            {
                auto* Edge = BuildWallEdge(Material, Profile, *FinalColor, *FinalSmoothness, SmoothnessOutput, *Normal, NormalOutput,
                    Cavity, CavityOutput, *SurfaceUv);
                FinalColor = FinalSmoothness = Normal = Cavity = Edge;
                SmoothnessOutput = 1;
                NormalOutput = 2;
                CavityOutput = 3;
            }
            if (bProjectNormal)
            {
                const bool bFlipGreen = Profile.Normal.Texture && Profile.Normal.Texture->bFlipGreenChannel;
                Normal = ProjectSurfaceNormal(Material, *Normal, *SurfaceUv, bFlipGreen, NormalOutput);
                NormalOutput = 0;
            }
        }
        if (Profile.DoorUse != FrontRoomsDoorUse::EFinish::None && SurfaceUv)
        {
            auto* Used = BuildDoorUse(Material, Profile, *FinalColor, *FinalSmoothness, SmoothnessOutput, Cavity, CavityOutput, *SurfaceUv);
            FinalColor = FinalSmoothness = Cavity = Used;
            SmoothnessOutput = 1;
            CavityOutput = 2;
        }
        if (Macro && Profile.DryDetail.IsFabric())
        {
            FinalColor = BuildClothSheen(Material, Profile.DryDetail.A.R, *FinalColor);
        }
        if (Profile.Damage.bEnabled)
        {
            auto* Damage = BuildDoorDamage(Material, Profile.Damage, *SurfaceUv, *FinalColor, *FinalSmoothness,
                SmoothnessOutput, Cavity, CavityOutput, Normal, NormalOutput, bProjectNormal);
            FinalColor = FinalSmoothness = Cavity = Normal = Damage;
            SmoothnessOutput = 1;
            NormalOutput = 2;
            CavityOutput = 3;
            Material.bTangentSpaceNormal = false;
        }
        if (const auto Finish = FrontRoomsCounterUse::FinishOf(Profile.Name); Finish != FrontRoomsCounterUse::EFinish::None)
        {
            auto* Used = Node<UMaterialExpressionCustom>(Material, 420, -260);
            Used->Description = TEXT("FrontRooms counter in use");
            Used->OutputType = CMOT_Float3;
            FCustomOutput& Pin = Used->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = TEXT("UseSmoothness");
            Pin.OutputType = CMOT_Float1;
            ConnectCustom(*Used, TEXT("Color"), FinalColor);
            ConnectCustom(*Used, TEXT("Smoothness"), FinalSmoothness, SmoothnessOutput);
            auto* World = Node<UMaterialExpressionWorldPosition>(Material, -140, 140);
            World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
            auto* Local = Node<UMaterialExpressionTransformPosition>(Material, 160, 320);
            Local->TransformSourceType = TRANSFORMPOSSOURCE_World;
            Local->TransformType = TRANSFORMPOSSOURCE_Local;
            Local->Input.Connect(0, World);
            auto* Normal_ = Node<UMaterialExpressionVertexNormalWS>(Material, -140, 230);
            auto* Turned = Node<UMaterialExpressionTransform>(Material, 160, 410);
            Turned->TransformSourceType = TRANSFORMSOURCE_World;
            Turned->TransformType = TRANSFORM_Local;
            Turned->Input.Connect(0, Normal_);
            ConnectCustom(*Used, TEXT("LocalCm"), Local);
            ConnectCustom(*Used, TEXT("LocalNormal"), Turned);
            ConnectCustom(*Used, TEXT("FaceNormal"), Normal_);
            ConnectCustom(*Used, TEXT("PointCm"), World);
            ConnectCustom(*Used, TEXT("CameraCm"), Node<UMaterialExpressionCameraPositionWS>(Material, 160, 230));
            ConnectCustom(*Used, TEXT("Where"), Node<UMaterialExpressionObjectPositionWS>(Material, 160, 500));
            Used->Code = FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsCounterUse::Code(Finish);
            Used->RebuildOutputs();
            FinalColor = FinalSmoothness = Used;
            SmoothnessOutput = 1;
        }
        const auto Stuff = FrontRoomsPropUse::StuffOf(Profile.Name);
        if (const bool bBox = Profile.Name == FrontRoomsCartonShader::Finish; bBox || Stuff != FrontRoomsPropUse::EStuff::None)
        {
            auto* Box = Node<UMaterialExpressionCustom>(Material, 420, -260);
            Box->Description = bBox ? TEXT("FrontRooms records boxes") : TEXT("FrontRooms things in use");
            Box->OutputType = CMOT_Float3;
            FCustomOutput& Pin = Box->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = TEXT("UseSmoothness");
            Pin.OutputType = CMOT_Float1;
            ConnectCustom(*Box, TEXT("Color"), FinalColor);
            ConnectCustom(*Box, TEXT("Smoothness"), FinalSmoothness, SmoothnessOutput);
            const TCHAR* const Channels[] = {TEXT("BoardUV"), bBox ? TEXT("Box") : TEXT("Wear"), bBox ? TEXT("Wear") : TEXT("Part")};
            for (int32 Channel = 0; Channel < UE_ARRAY_COUNT(Channels); ++Channel)
            {
                auto* Coordinate = Node<UMaterialExpressionTextureCoordinate>(Material, 160, -560 + Channel * 90);
                Coordinate->CoordinateIndex = Channel;
                ConnectCustom(*Box, Channels[Channel], Coordinate);
            }
            auto* World = Node<UMaterialExpressionWorldPosition>(Material, -140, 140);
            World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
            auto* Local = Node<UMaterialExpressionTransformPosition>(Material, 160, 320);
            Local->TransformSourceType = TRANSFORMPOSSOURCE_World;
            // Rooms that draw one model many times at once give each its own place.
            Local->TransformType = bBox ? TRANSFORMPOSSOURCE_Local : TRANSFORMPOSSOURCE_Instance;
            Local->Input.Connect(0, World);
            auto* Pivot = Node<UMaterialExpressionTransformPosition>(Material, 160, 500);
            Pivot->TransformSourceType = bBox ? TRANSFORMPOSSOURCE_Local : TRANSFORMPOSSOURCE_Instance;
            Pivot->TransformType = TRANSFORMPOSSOURCE_World;
            auto* Origin = Node<UMaterialExpressionConstant3Vector>(Material, -140, 500);
            Origin->Constant = FLinearColor(0.f, 0.f, 0.f);
            Pivot->Input.Connect(0, Origin);
            auto* FaceNormal = Node<UMaterialExpressionVertexNormalWS>(Material, -140, 230);
            const auto Sheet = [&](const TCHAR* Input, UTexture2D* Texture, int32 Y)
            {
                if (!Texture) return;
                auto* Words = Node<UMaterialExpressionTextureObject>(Material, 160, Y);
                Words->Texture = Texture;
                Words->AutoSetSampleType();
                ConnectCustom(*Box, Input, Words);
            };
            ConnectCustom(*Box, TEXT("LocalCm"), Local);
            ConnectCustom(*Box, TEXT("FaceNormal"), FaceNormal);
            if (!bBox)
            {
                auto* Turned = Node<UMaterialExpressionTransform>(Material, 160, 410);
                Turned->TransformSourceType = TRANSFORMSOURCE_World;
                Turned->TransformType = TRANSFORM_Instance;
                Turned->Input.Connect(0, FaceNormal);
                ConnectCustom(*Box, TEXT("LocalNormal"), Turned);
                auto* Own = Node<UMaterialExpressionVectorParameter>(Material, 160, 770);
                Own->ParameterName = TEXT("FrontRoomsPropPlace");
                Own->DefaultValue = FLinearColor(0.f, 0.f, 0.f, 0.f);
                Own->bUseCustomPrimitiveData = true;
                Own->PrimitiveDataIndex = FrontRoomsPropUse::PlaceSlot;
                ConnectCustom(*Box, TEXT("OwnPlace"), Own, 5);
            }
            ConnectCustom(*Box, TEXT("PointCm"), World);
            ConnectCustom(*Box, TEXT("CameraCm"), Node<UMaterialExpressionCameraPositionWS>(Material, 160, 230));
            ConnectCustom(*Box, TEXT("PivotCm"), Pivot);
            Sheet(TEXT("Marks"), Profile.HandMarks, 590);
            Sheet(TEXT("Print"), Profile.PrintMarks, 680);
            Box->Code = FString(FrontRoomsWallEdgeShader::Noise) + (bBox ? FrontRoomsCartonShader::Code() : FrontRoomsPropUse::Code(Stuff));
            Box->RebuildOutputs();
            FinalColor = FinalSmoothness = Box;
            SmoothnessOutput = 1;
        }
        if ((Profile.Name == StationRail && SurfaceUv) || Profile.Name == RunRail)
        {
            auto* Rail = Node<UMaterialExpressionCustom>(Material, 420, -260);
            Rail->Description = TEXT("FrontRooms rail in use");
            Rail->OutputType = CMOT_Float3;
            FCustomOutput& Pin = Rail->AdditionalOutputs.AddDefaulted_GetRef();
            Pin.OutputName = TEXT("RailSmoothness");
            Pin.OutputType = CMOT_Float1;
            ConnectCustom(*Rail, TEXT("Color"), FinalColor);
            ConnectCustom(*Rail, TEXT("Smoothness"), FinalSmoothness, SmoothnessOutput);
            auto* World = Node<UMaterialExpressionWorldPosition>(Material, 160, 140);
            World->WorldPositionShaderOffset = WPT_ExcludeAllShaderOffsets;
            if (Profile.Name == RunRail)
            {
                // Its tiles are alike, so the lengths it was fitted in and their marks come from the wall and not from the tile.
                auto* Normal_ = Node<UMaterialExpressionVertexNormalWS>(Material, -140, 140);
                const auto Measure = [&](const TCHAR* Input, const TCHAR* Code, ECustomMaterialOutputType Type, int32 Y)
                {
                    auto* Value = Node<UMaterialExpressionCustom>(Material, 160, Y);
                    Value->Description = TEXT("FrontRooms place along a wall");
                    Value->OutputType = Type;
                    ConnectCustom(*Value, TEXT("World"), World);
                    ConnectCustom(*Value, TEXT("Normal"), Normal_);
                    Value->Code = Code;
                    Value->RebuildOutputs();
                    ConnectCustom(*Rail, Input, Value);
                };
                Measure(TEXT("Metres"), TEXT("float3 p = LWCToFloat(World) * 0.01; return float2(abs(Normal.x) > abs(Normal.y) ? p.y : p.x, p.z);"), CMOT_Float2, 320);
                Measure(TEXT("Height"), TEXT("return LWCToFloat(World).z * 0.01;"), CMOT_Float1, 410);
                ConnectCustom(*Rail, TEXT("FaceNormal"), Normal_);
            }
            else
            {
                ConnectCustom(*Rail, TEXT("Metres"), SurfaceUv, 1);
                ConnectCustom(*Rail, TEXT("Height"), SurfaceUv, 5);
                ConnectCustom(*Rail, TEXT("FaceNormal"), SurfaceUv, 4);
            }
            ConnectCustom(*Rail, TEXT("PointCm"), World);
            ConnectCustom(*Rail, TEXT("CameraCm"), Node<UMaterialExpressionCameraPositionWS>(Material, 160, 230));
            Rail->Code = FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsWallEdgeShader::Rail;
            Rail->RebuildOutputs();
            FinalColor = FinalSmoothness = Rail;
            SmoothnessOutput = 1;
        }
        if (Profile.bCeilingTiles)
        {
            auto* Tone = Node<UMaterialExpressionCustom>(Material, 420, -260);
            Tone->Description = TEXT("FrontRooms ceiling tile's own tone");
            Tone->OutputType = CMOT_Float3;
            ConnectCustom(*Tone, TEXT("Color"), FinalColor);
            auto* Lot = Node<UMaterialExpressionTextureCoordinate>(Material, 160, -160);
            Lot->CoordinateIndex = 1;
            ConnectCustom(*Tone, TEXT("Lot"), Lot);
            Tone->Code = TileTone;
            Tone->RebuildOutputs();
            FinalColor = Tone;
        }
        Data->BaseColor.Connect(0, FinalColor);
        if (Normal) Data->Normal.Connect(NormalOutput, Normal);
        if (Cavity) Data->AmbientOcclusion.Connect(CavityOutput, Cavity);
        if (Tile)
        {
            auto* Roughness = FrontRoomsPoolTileMaterial::FilterRoughness(Material, Profile.PoolTile,
                *Tile, *FinalSmoothness, SmoothnessOutput, *Normal, NormalOutput);
            Data->Roughness.Connect(0, Roughness);
        }
        else
        {
            auto* Clamp = Node<UMaterialExpressionSaturate>(Material, -440, 920);
            Clamp->Input.Connect(SmoothnessOutput, FinalSmoothness);
            auto* Roughness = Node<UMaterialExpressionOneMinus>(Material, -210, 920);
            Roughness->Input.Connect(0, Clamp);
            Data->Roughness.Connect(0, Roughness);
        }
        auto* Metallic = Constant(Material, Profile.Metallic, -690, 1230);
        if (Profile.bPackedMetallic && Mask)
            Metallic = Multiply(Material, Mask, Metallic, -350, 1230, 3);
        Data->Metallic.Connect(0, Metallic);
        if (Profile.bThinLaminate)
        {
            // Lumen records a surface through a parallel camera and adds its transmission to what it reflects. Together they
            // send back more light than arrives, so there the sheet only reflects.
            auto* Eye = Node<UMaterialExpressionOneMinus>(Material, -690, 1370);
            Eye->Input.Connect(0, Node<UMaterialExpressionIsOrthographic>(Material, -870, 1370));
            Data->SubsurfaceColor.Connect(0, Multiply(Material, Constant(Material, Profile.Transmission, -690, 1290), Eye, -510, 1290));
        }

        if (Profile.bFixtureLens || Profile.bRelayLens || Profile.bPlacard ||
            FrontRoomsRunArt::HasFixtureEmissionDrive(Profile.Name) || !Profile.Emission.Equals(FLinearColor::Black))
        {
            UMaterialExpression* Emission = nullptr;
            if (Profile.bPlacard)
            {
                auto* Parameter = Node<UMaterialExpressionVectorParameter>(Material, -1020, 1350);
                Parameter->ParameterName = FrontRoomsPlacardPhosphor::Emission;
                Parameter->DefaultValue = FLinearColor::Black;
                Emission = Parameter;
            }
            else if (Profile.bRelayLens)
            {
                auto* Parameter = Node<UMaterialExpressionVectorParameter>(Material, -1020, 1350);
                Parameter->ParameterName = TEXT("RelayLensEmission");
                Parameter->DefaultValue = Profile.Emission;
                Emission = Parameter;
            }
            else if (FrontRoomsRunArt::HasFixtureEmissionDrive(Profile.Name))
            {
                auto* Parameter = Node<UMaterialExpressionVectorParameter>(Material, -1020, 1350);
                Parameter->ParameterName = FrontRoomsRunArt::EmissionParameter;
                Parameter->DefaultValue = Profile.Emission;
                Emission = Parameter;
            }
            else
            {
                Emission = Profile.bFixtureLens ? FrontRoomsLampLens::AddEmissiveDrive(Material, Profile.Emission)
                    : Constant(Material, Profile.Emission, -1020, 1350);
            }
            if (Profile.bLampField)
            {
                auto* Field = Sample(Material, Profile.LampField, 1500, nullptr, false, SurfaceUv);
                auto* Weights = Node<UMaterialExpressionVectorParameter>(Material, -1000, 1680);
                Weights->ParameterName = FrontRoomsExitSign::LampWeights;
                Weights->DefaultValue = Profile.LampWeights;
                auto* Power = Node<UMaterialExpressionCustom>(Material, -480, 1480);
                Power->OutputType = CMOT_Float1;
                Power->Description = TEXT("Exit sign lamp transmission");
                ConnectCustom(*Power, TEXT("Lamps"), Field);
                ConnectCustom(*Power, TEXT("Transmission"), Field, 4);
                ConnectCustom(*Power, TEXT("Weights"), Weights);
                auto* TransmissionStrength = Node<UMaterialExpressionScalarParameter>(Material, -1000, 1820);
                TransmissionStrength->ParameterName = TEXT("ExitSignTransmissionStrength");
                TransmissionStrength->DefaultValue = 1.f;
                ConnectCustom(*Power, TEXT("TransmissionStrength"), TransmissionStrength);
                Power->Code = TEXT("return dot(Lamps.rgb, Weights.rgb) * lerp(1.0, Transmission, TransmissionStrength);");
                Emission = Multiply(Material, Emission, Power, -240, 1350);
            }
            else if (Profile.Emissive.Texture)
            {
                auto* MaskSample = Sample(Material, Profile.Emissive, 1470, nullptr, false, SurfaceUv);
                auto* MaskColor = Profile.bPlacard
                    ? SelectPlacardSheet(MaskSample, Profile.PlacardRoomMask, Profile.PlacardPhase0Mask, 1700,
                        FrontRoomsPlacardPhosphor::RoomGlow, FrontRoomsPlacardPhosphor::PhaseZeroGlow)
                    : Profile.Name == FrontRoomsSquareLensMaterial::Profile
                    ? FrontRoomsSquareLensMaterial::AddDepth(Material, *MaskSample) : MaskSample;
                Emission = Multiply(Material, MaskColor, Emission, -650, 1360);
            }
            Data->EmissiveColor.Connect(0, Emission);
        }
        if (Profile.bPlacardLens)
        {
            auto* LensOpacity = Node<UMaterialExpressionScalarParameter>(Material, -680, 1590);
            LensOpacity->ParameterName = TEXT("FrontRoomsPlacardLensOpacity");
            LensOpacity->DefaultValue = Profile.Opacity;
            Data->Opacity.Connect(0, LensOpacity);
        }
        else if (Profile.bGlass || Profile.bMasked)
        {
            UMaterialExpression* Opacity = Constant(Material, Profile.Opacity, -680, 1590);
            if (Profile.bMasked && Albedo)
            {
                Opacity = Multiply(Material, Albedo, Opacity, -450, 1570, 4);
            }
            (Profile.bGlass ? Data->Opacity : Data->OpacityMask).Connect(0, Opacity);
        }

        Material.PostEditChange();
        Material.MarkPackageDirty();
    }

    /**
     * The same finish on the pieces that need more: _Edge for FrontRoomsWallEdges, _Strip for FrontRoomsWallBasePieces. _Snap only keeps
     * the pattern in its place on things that lean a little, like the tiles of FrontRoomsCeilingCells. _Kick is a steel on the plate that
     * shoes meet (FrontRoomsCounterUse), _Box is the cardboard of the records boxes (FrontRoomsCartonShader),
     * _Worn a finish on a model that knows its edges (FrontRoomsPropUse).
     */
    void MakeShellPiece(FProfileInputs& Profile, const FString& Name)
    {
        Profile.bWallBaseStrip = Name.EndsWith(TEXT("_Strip"));
        Profile.bWallEdge = Name.EndsWith(TEXT("_Edge"));
        Profile.bKickPlate = Name.EndsWith(FrontRoomsCounterUse::PlateSuffix);
        const bool bBox = Name == FrontRoomsCartonShader::Finish;
        const auto Stuff = FrontRoomsPropUse::StuffOf(Name);
        const bool bWorn = Stuff != FrontRoomsPropUse::EStuff::None;
        Profile.bPlanarSnap = !Profile.bWallBaseStrip && !Profile.bKickPlate && !bBox && !bWorn;
        if (bBox || Stuff == FrontRoomsPropUse::EStuff::Paper) Profile.HandMarks = LoadObject<UTexture2D>(nullptr, FrontRoomsCartonShader::Marks);
        if (Stuff == FrontRoomsPropUse::EStuff::Paper) Profile.PrintMarks = LoadObject<UTexture2D>(nullptr, FrontRoomsPropUse::Print);
        Profile.bCeilingTiles = Name.EndsWith(TEXT("Ceiling_Snap"));
        Profile.Identity += TEXT("#") + Name.RightChop(Profile.Name.Len() + 1);
        Profile.Name = Name;
        const FString Text = Profile.Fingerprint + (Profile.bKickPlate ? FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsCounterUse::Code(FrontRoomsCounterUse::EFinish::Plate) :
            bBox ? FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsCartonShader::Code() :
            bWorn ? FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsPropUse::Code(Stuff) + TEXT("Each instance in its place") :
            Profile.bWallBaseStrip ? FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsWallEdgeShader::Strip :
            Profile.bWallEdge ? FString(FrontRoomsWallEdgeShader::Noise) + FrontRoomsWallEdgeShader::PaperTurn + FrontRoomsWallEdgeShader::Wear + TEXT("Wear of the part") :
            FString(TEXT("Snap")) + (Profile.bCeilingTiles ? TileTone : TEXT("")));
        FTCHARToUTF8 Utf8(*Text);
        uint8 Digest[FSHA1::DigestSize];
        FSHA1::HashBuffer(Utf8.Get(), Utf8.Length(), Digest);
        Profile.Fingerprint = BytesToHex(Digest, UE_ARRAY_COUNT(Digest));
    }

    UMaterial* CreateMaterial(const FProfileInputs& Profile, bool& bChanged, FString& Error,
        const TCHAR* Destination = MaterialRoot)
    {
        const FString Name = FString(TEXT("M_")) + Profile.Name;
        const FString PackageName = FString(Destination) / Name;
        const FString ObjectPath = PackageName + TEXT(".") + Name;
        if (!FPackageName::IsValidObjectPath(ObjectPath))
        {
            Error = FString::Printf(TEXT("invalid generated material package: %s"), *ObjectPath);
            return nullptr;
        }

        UPackage* Package = FPackageName::DoesPackageExist(PackageName) ? LoadPackage(nullptr, *PackageName, LOAD_None)
                                                                      : CreatePackage(*PackageName);
        if (Package == nullptr)
        {
            Error = TEXT("could not load or create material package");
            return nullptr;
        }
        FMetaData& Metadata = Package->GetMetaData();
        UObject* Existing = FindObject<UObject>(Package, *Name);
        UMaterial* Material = Existing ? Cast<UMaterial>(Existing) : nullptr;
        if (Existing && (!Material || Metadata.GetValue(Existing, GeneratedTag) != Profile.Identity))
        {
            Error = TEXT("existing asset is not managed by this surface profile");
            return nullptr;
        }
        const bool bNeedsChargerSpline = FCString::Strcmp(Destination, MaterialRoot) == 0 &&
            (Profile.Name == TEXT("Prop_PlasticBlack") || Profile.Name == TEXT("Prop_PlasticBlack_StairInside"));
        const bool bSameProfile = Material && Metadata.GetValue(Material, FingerprintTag) == Profile.Fingerprint;
        if (bSameProfile && Material->GetUsageByFlag(MATUSAGE_InstancedStaticMeshes) &&
            (!bNeedsChargerSpline || Material->GetUsageByFlag(MATUSAGE_SplineMesh))) return Material;

        const bool bNew = Material == nullptr;
        if (bNew) Material = NewObject<UMaterial>(Package, FName(*Name), RF_Public | RF_Standalone);
        Material->SetUsageByFlag(MATUSAGE_InstancedStaticMeshes, true);
        if (bNeedsChargerSpline) Material->SetUsageByFlag(MATUSAGE_SplineMesh, true);
        if (bSameProfile)
        {
            Material->PostEditChange();
            Material->MarkPackageDirty();
        }
        else BuildGraph(*Material, Profile);
        Metadata.SetValue(Material, GeneratedTag, *Profile.Identity);
        Metadata.SetValue(Material, FingerprintTag, *Profile.Fingerprint);
        if (!SaveAsset(*Material))
        {
            Error = TEXT("could not save generated material");
            return nullptr;
        }
        if (bNew) FAssetRegistryModule::AssetCreated(Material);
        bChanged = true;
        return Material;
    }

    bool IsManaged(const UMaterialInterface* Material)
    {
        return Material == nullptr || Material == UMaterial::GetDefaultMaterial(MD_Surface) ||
            Material->GetOutermost()->GetName().StartsWith(FString(MaterialRoot) + TEXT("/"));
    }
}

bool GeneratePlacardLens(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    TSharedPtr<FJsonObject> Selected;
    for (const auto& Value : Profiles)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        FString Name;
        if (!Value || !Value->TryGetObject(Object) || !Object || !Object->IsValid() ||
            !(*Object)->TryGetStringField(TEXT("name"), Name) || Name != TEXT("Prop_LensNonGlare")) continue;
        if (Selected)
        {
            UE_LOG(LogTemp, Error, TEXT("The material manifest contains more than one Prop_LensNonGlare."));
            return false;
        }
        Selected = *Object;
    }
    FProfileInputs Profile;
    FString Error;
    if (!Selected || !ReadInputs(Selected.ToSharedRef(), Profile, Error) || !Profile.bPlacardLens ||
        !FMath::IsNearlyEqual(Profile.Opacity, .04f))
    {
        UE_LOG(LogTemp, Error, TEXT("The authored Prop_LensNonGlare .04 alpha profile is required: %s"), *Error);
        return false;
    }

    bool bChanged = false;
    const auto* Material = CreateMaterial(Profile, bChanged, Error);
    if (!Material || Material->GetBlendMode() != BLEND_AlphaComposite)
    {
        UE_LOG(LogTemp, Error, TEXT("Prop_LensNonGlare premultiplied material was not saved: %s"), *Error);
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("Prop_LensNonGlare premultiplied material validated at %s (updated=%s)."),
        *Material->GetPathName(), bChanged ? TEXT("yes") : TEXT("no"));
    return true;
}

bool GenerateGlass(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    int32 Written = 0, Kept = 0;
    bool bValid = true;
    for (const auto& Value : Profiles)
    {
        const TSharedPtr<FJsonObject>* Record = nullptr;
        FString Name, SourceShader, Error;
        if (!Value || !Value->TryGetObject(Record) || !Record || !(*Record)->TryGetStringField(TEXT("name"), Name) ||
            !(*Record)->TryGetStringField(TEXT("shaderGuid"), SourceShader)) continue;
        if (SourceShader != TEXT("13d6ede322bfb428b87e9878b8586c28") && Name != TEXT("Glass_Edge") && Name != TEXT("Glass_Shard")) continue;
        FProfileInputs Profile;
        bool bChanged = false;
        if (!ReadInputs(Record->ToSharedRef(), Profile, Error) || !CreateMaterial(Profile, bChanged, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("Glass %s was not saved: %s"), *Name, *Error);
            bValid = false;
        }
        else ++(bChanged ? Written : Kept);
    }
    UE_LOG(LogTemp, Display, TEXT("Glass from the source manifest: %d written, %d already current."), Written, Kept);
    return bValid && Written + Kept > 0;
}

bool GenerateSP4Laylight(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    const TSharedPtr<FJsonObject>* Selected=nullptr;
    for (const auto& Value:Profiles)
    {
        const TSharedPtr<FJsonObject>* Entry=nullptr;
        FString Name;
        if (!Value || !Value->TryGetObject(Entry) || !Entry || !Entry->IsValid() ||
            !(*Entry)->TryGetStringField(TEXT("name"),Name) || Name!=TEXT("Prop_LaylightDiffuser")) continue;
        if (Selected)
        {
            UE_LOG(LogTemp, Error, TEXT("Multiple source Prop_LaylightDiffuser profiles in the SP4 laylight bake."));
            return false;
        }
        Selected=Entry;
    }
    FProfileInputs Profile;
    FString Error;
    if (!Selected || !ReadInputs(Selected->ToSharedRef(),Profile,Error) || !Profile.bMeshUv || !Profile.Emissive.Texture)
    {
        UE_LOG(LogTemp, Error, TEXT("SP4 laylight requires the original mesh-UV prismatic diffuser and emission atlas: %s"),*Error);
        return false;
    }
    Profile.Name+=TEXT("_SP4Live");
    Profile.Identity+=TEXT("_SP4Live");
    Profile.Fingerprint+=TEXT("_SP4Live_RGB_v1");
    Profile.bFixtureLens=true;
    bool bChanged=false;
    if (!CreateMaterial(Profile,bChanged,Error))
    {
        UE_LOG(LogTemp, Error, TEXT("SP4 live laylight diffuser could not be saved: %s"),*Error);
        return false;
    }
    UE_LOG(LogTemp, Display, TEXT("SP4 live laylight diffuser material validated (updated=%s)."),bChanged?TEXT("yes"):TEXT("no"));
    return true;
}

bool GenerateThinLaminates(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    int32 Found = 0, Changed = 0;
    for (const auto& Value : Profiles)
    {
        const TSharedPtr<FJsonObject>* Record = nullptr;
        if (!Value || !Value->TryGetObject(Record) || !Record || !Record->IsValid() ||
            Number(ObjectField(**Record, TEXT("scalarParameters")), TEXT("_UseTranslucent"), 0.f) <= .5f) continue;
        FProfileInputs Profile;
        FString Error;
        bool bChanged = false;
        if (!ReadInputs(Record->ToSharedRef(), Profile, Error) || !CreateMaterial(Profile, bChanged, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("Thin laminate %s was not saved: %s"), *Profile.Name, *Error);
            return false;
        }
        ++Found;
        Changed += bChanged;
    }
    UE_LOG(LogTemp, Display, TEXT("Thin laminates that pass light: %d, updated: %d."), Found, Changed);
    return Found > 0;
}

bool GenerateReceptionDamage(const TArray<TSharedPtr<FJsonValue>>& Profiles, TArray<UMaterialInterface*>& Out)
{
    FProfileInputs Selected[UE_ARRAY_COUNT(ReceptionDamageProfiles)];
    TBitArray<> Seen(false,UE_ARRAY_COUNT(ReceptionDamageProfiles));
    for (const auto& Value:Profiles)
    {
        if (!Value || Value->Type!=EJson::Object) continue;
        const auto Object=Value->AsObject();
        FString Name;
        if (!Object || !Object->TryGetStringField(TEXT("name"),Name)) continue;
        const int32 Index=ReceptionDamageIndex(Name);
        if (Index==INDEX_NONE) continue;
        auto& Profile=Selected[Index];
        FString Error;
        if (Seen[Index] || !ReadInputs(Object.ToSharedRef(),Profile,Error) || !Profile.Damage.bEnabled ||
            !Profile.bMeshUv || !FMath::IsNearlyEqual(Profile.Damage.Stage,.25f*(Index+1)))
        {
            UE_LOG(LogTemp,Error,TEXT("Invalid 8-foot reception bronze damage material %s: %s"),*Name,*Error);
            return false;
        }
        Seen[Index]=true;
    }
    if (Seen.CountSetBits()!=UE_ARRAY_COUNT(ReceptionDamageProfiles))
    {
        UE_LOG(LogTemp,Error,TEXT("Reception bronze damage needs four distinct original stage materials."));
        return false;
    }
    TArray<UMaterialInterface*> Ready;
    for (const auto& Profile:Selected)
    {
        bool bChanged=false;
        FString Error;
        auto* Asset=CreateMaterial(Profile,bChanged,Error);
        if (!Asset)
        {
            UE_LOG(LogTemp,Error,TEXT("Could not bake reception bronze damage %s: %s"),*Profile.Name,*Error);
            return false;
        }
        Ready.Add(Asset);
        UE_LOG(LogTemp,Display,TEXT("Validated reception bronze damage stage %s (updated=%s)."),
            *Profile.Name,bChanged?TEXT("yes"):TEXT("no"));
    }
    Out=MoveTemp(Ready);
    return true;
}

bool GeneratePrinted(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    int32 Count = 0;
    for (const auto& Value : Profiles)
    {
        if (!Value.IsValid() || Value->Type != EJson::Object) continue;
        const auto Object = Value->AsObject();
        if (!Object || Number(ObjectField(*Object, TEXT("scalarParameters")), TEXT("_UsePrint"), 0.f) <= .5f) continue;
        FProfileInputs Profile;
        FString Error;
        bool bChanged = false;
        if (!ReadInputs(Object.ToSharedRef(), Profile, Error) || !Profile.PrintFrames || !Profile.CueFrames ||
            !CreateMaterial(Profile, bChanged, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("Could not build printed surface %s: %s"), *Profile.Name, *Error);
            return false;
        }
        UE_LOG(LogTemp, Display, TEXT("Validated native printed material %s (updated=%s)."),
            *Profile.Name, bChanged ? TEXT("yes") : TEXT("no"));
        ++Count;
    }
    return Count > 0;
}

bool GenerateNamed(const TArray<TSharedPtr<FJsonValue>>& Profiles, const TArray<FString>& Names, TArray<UMaterialInterface*>& Out)
{
    TSet<FString> Missing(Names);
    int32 Changed = 0;
    const auto Bake = [&](const TSharedPtr<FJsonObject>& Object, const FString& Name)
    {
        FProfileInputs Profile;
        FString Error;
        bool bChanged = false;
        bool bRead = ReadInputs(Object.ToSharedRef(), Profile, Error);
        if (bRead && Name != Profile.Name) MakeShellPiece(Profile, Name);
        const bool bPaper = FrontRoomsPropUse::StuffOf(Name) == FrontRoomsPropUse::EStuff::Paper;
        if (bRead && ((Name == FrontRoomsCartonShader::Finish || bPaper) && !Profile.HandMarks || bPaper && !Profile.PrintMarks))
        {
            Error = TEXT("boxes, notes and keys need Carton_Marks_M and Device_Marks_M: import Migration/Unreal/SourceArt first");
            bRead = false;
        }
        auto* Material = bRead ? CreateMaterial(Profile, bChanged, Error) : nullptr;
        if (!Material)
        {
            UE_LOG(LogTemp, Error, TEXT("Surface %s was not baked: %s"), *Name, *Error);
            return false;
        }
        Changed += bChanged;
        Out.Add(Material);
        return true;
    };
    for (const auto& Value : Profiles)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        FString Name;
        if (!Value || !Value->TryGetObject(Object) || !Object || !Object->IsValid() ||
            !(*Object)->TryGetStringField(TEXT("name"), Name)) continue;
        for (const FString& Wanted : {Name, Name + TEXT("_Edge"), Name + TEXT("_Strip"), Name + TEXT("_Snap"), Name + FrontRoomsCounterUse::PlateSuffix, Name + FrontRoomsCartonShader::Suffix, Name + FrontRoomsPropUse::Suffix})
            if (Missing.Remove(Wanted) != 0 && !Bake(*Object, Wanted)) return false;
    }
    if (!Missing.IsEmpty()) UE_LOG(LogTemp, Error, TEXT("The material manifest has no profile named %s."), *FString::Join(Missing, TEXT(", ")));
    UE_LOG(LogTemp, Display, TEXT("Baked %d of %d named surfaces, %d of them changed."), Out.Num(), Names.Num(), Changed);
    return Missing.IsEmpty();
}

bool GenerateRunEmissives(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    TSet<FString> Found;
    for (const auto& Value : Profiles)
    {
        if (!Value.IsValid() || Value->Type != EJson::Object) continue;
        const auto Object = Value->AsObject();
        FString Name;
        if (!Object || !Object->TryGetStringField(TEXT("name"), Name) || !FrontRoomsRunArt::HasFixtureEmissionDrive(Name)) continue;
        FProfileInputs Profile;
        FString Error;
        bool bChanged = false;
        if (Found.Contains(Name) || !ReadInputs(Object.ToSharedRef(), Profile, Error) || !CreateMaterial(Profile, bChanged, Error))
        {
            UE_LOG(LogTemp, Error, TEXT("Could not build Run! emission material %s: %s"), *Name, *Error);
            return false;
        }
        Found.Add(Name);
        UE_LOG(LogTemp, Display, TEXT("Validated native Run! emission %s (updated=%s)."),
            *Name, bChanged ? TEXT("yes") : TEXT("no"));
    }
    if (Found.Num() == 3) return true;
    UE_LOG(LogTemp, Error, TEXT("Run! emission requires ZL_STRIP_Lens, ZL_STRIP_Red and Alarm_LED profiles, found %d."), Found.Num());
    return false;
}

bool GenerateFarShore(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    static const TSet<FString> Lining = {TEXT("RunB_Floor"), TEXT("RunB_FloorLane"), TEXT("RunB_FloorAccent"),
        TEXT("RunB_BlockLower"), TEXT("RunB_BlockUpper"), TEXT("RunB_Soffit")};
    const auto Write = [](FProfileInputs Variant, const TCHAR* Role, bool bMoving)
    {
        const FString Tail = FString(TEXT("_FarShore")) + Role;
        Variant.Name += Tail;
        Variant.Identity += Tail;
        Variant.Fingerprint += Tail + TEXT("_58356626_v1");
        Variant.bFarShoreProjection = true;
        Variant.bFarShoreDrive = bMoving;
        if (bMoving) Variant.bMeshUv = true;
        FString Error;
        bool bChanged = false;
        if (CreateMaterial(Variant, bChanged, Error, FrontRoomsRunFarShore::MaterialRoot)) return true;
        UE_LOG(LogTemp, Error, TEXT("Far Shore material %s could not be saved: %s"), *Variant.Name, *Error);
        return false;
    };
    TSet<FString> Found;
    for (const auto& Value : Profiles)
    {
        if (!Value || Value->Type!=EJson::Object) continue;
        const auto Object=Value->AsObject();
        FString Name;
        if (!Object || !Object->TryGetStringField(TEXT("name"),Name)) continue;
        const bool bLining=Lining.Contains(Name);
        if (!bLining && Name!=TEXT("RunB_BlockCore") && Name!=TEXT("RunB_BlockMortar") && Name!=TEXT("Stair_Slab")) continue;
        FProfileInputs Profile;
        FString Error;
        if (Found.Contains(Name) || !ReadInputs(Object.ToSharedRef(),Profile,Error) || !Profile.bPackedCavity)
        {
            UE_LOG(LogTemp, Error, TEXT("Far Shore source profile %s invalid: %s"),*Name,*Error);
            return false;
        }
        Found.Add(Name);
        if (bLining)
        {
            if (Profile.bMeshUv || !Write(Profile,TEXT("Fixed"),false) || !Write(Profile,TEXT("Moving"),true)) return false;
        }
        else if (Name==TEXT("RunB_BlockCore"))
        {
            const FLinearColor Tones[]={FLinearColor(.97f,.96f,.93f),FLinearColor(.90f,.89f,.86f),FLinearColor(1.f,.99f,.95f)};
            const TCHAR* Roles[]={TEXT("Block0"),TEXT("Block1"),TEXT("Block2")};
            for (int32 I=0; I<3; ++I)
            {
                const float Size=.71f+.13f*I;
                Profile.TileSize=FLinearColor(Size,Size,0.f);
                Profile.BaseColor=LinearSurfaceColor(Tones[I]);
                Profile.Smoothness=.55f;
                Profile.MacroWear.Tone=.30f;
                Profile.MacroWear.Dirt=.28f;
                Profile.MacroWear.FloorGrime=.55f;
                Profile.MacroWear.FloorGrimeHeight=.45f;
                if (!Write(Profile,Roles[I],false)) return false;
            }
            // Slab clones the original block profile, so its floor-grime terms
            // must come from that asset rather than the block-face overrides.
            FProfileInputs Slab;
            if (!ReadInputs(Object.ToSharedRef(),Slab,Error)) return false;
            Slab.TileSize=FLinearColor(1.1f,1.1f,0.f);
            Slab.BaseColor=LinearSurfaceColor(FLinearColor(.85f,.83f,.79f));
            Slab.Smoothness=.7f;
            Slab.MacroWear.Tone=.35f;
            Slab.MacroWear.Dirt=.40f;
            if (!Write(Slab,TEXT("Slab"),false)) return false;
        }
        else if (Name==TEXT("RunB_BlockMortar"))
        {
            Profile.BaseColor=LinearSurfaceColor(FLinearColor(.86f,.84f,.80f));
            Profile.Smoothness=.4f;
            if (!Write(Profile,TEXT("Raw"),false)) return false;
        }
        else
        {
            Profile.BaseColor=LinearSurfaceColor(FLinearColor(.82f,.81f,.78f));
            Profile.MacroWear.Dirt=.30f;
            if (!Write(Profile,TEXT("Deck"),false)) return false;
        }
    }
    return Found.Num()==Lining.Num()+3;
}

bool GenerateRunLightLeavesLivingHead(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    TSet<FString> Found;
    for (const auto& Value : Profiles)
    {
        if (!Value.IsValid() || Value->Type!=EJson::Object) continue;
        const auto Object=Value->AsObject();
        FString Name;
        if (!Object || !Object->TryGetStringField(TEXT("name"),Name)) continue;
        const bool bCore=Name==TEXT("RunB_BlockCore");
        if (!bCore && Name!=TEXT("RunB_BlockLower") && Name!=TEXT("RunB_BlockUpper")) continue;
        FProfileInputs Profile;
        FString Error;
        if (Found.Contains(Name) || !ReadInputs(Object.ToSharedRef(),Profile,Error))
        {
            UE_LOG(LogTemp,Error,TEXT("Could not read the original Living Head material %s: %s"),*Name,*Error);
            return false;
        }
        Profile.Name+=TEXT("_LivingHead");
        Profile.Identity+=TEXT("#Scene4LivingHead");
        Profile.Fingerprint+=TEXT("-Scene4LivingHead-2");
        Profile.bMeshUv=true;
        if (bCore)
        {
            Profile.BaseColor=LinearSurfaceColor(FLinearColor(.92f,.91f,.88f));
            Profile.TileSize=FLinearColor(.71f,.71f,0.f,0.f);
        }
        bool bChanged=false;
        if (!CreateMaterial(Profile,bChanged,Error))
        {
            UE_LOG(LogTemp,Error,TEXT("Could not build the native Living Head material %s: %s"),*Profile.Name,*Error);
            return false;
        }
        Found.Add(Name);
        UE_LOG(LogTemp,Display,TEXT("Validated native Living Head %s (updated=%s)."),*Profile.Name,bChanged?TEXT("yes"):TEXT("no"));
    }
    if (Found.Num()==3) return true;
    UE_LOG(LogTemp,Error,TEXT("Living Head requires original RunB block lower, upper and core materials, found %d."),Found.Num());
    return false;
}

bool GenerateRunLightLeavesLivingSide(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    for (const auto& Value : Profiles)
    {
        if (!Value.IsValid() || Value->Type!=EJson::Object) continue;
        const auto Object=Value->AsObject();
        FString Name;
        if (!Object || !Object->TryGetStringField(TEXT("name"),Name) || Name!=TEXT("RunB_BlockCore")) continue;
        FProfileInputs Profile;
        FString Error;
        if (!ReadInputs(Object.ToSharedRef(),Profile,Error))
        {
            UE_LOG(LogTemp,Error,TEXT("Could not read the original RunB block core for Living Side cavity: %s"),*Error);
            return false;
        }
        Profile.Name+=TEXT("_LivingCavity");
        Profile.Identity+=TEXT("#Scene4LivingSideCavity");
        Profile.Fingerprint+=TEXT("-Scene4LivingSideCavity-1");
        Profile.bMeshUv=true;
        Profile.BaseColor=LinearSurfaceColor(FLinearColor(.30f,.29f,.28f));
        Profile.Smoothness=.20f;
        bool bChanged=false;
        if (!CreateMaterial(Profile,bChanged,Error))
        {
            UE_LOG(LogTemp,Error,TEXT("Could not bake SP7 Living Side cavity: %s"),*Error);
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("SP7 Living Side cavity: original RunB_BlockCore maps, RGB .30/.29/.28, smoothness .20, tile %.3fx%.3f (updated=%s)."),
            Profile.TileSize.R,Profile.TileSize.G,bChanged?TEXT("yes"):TEXT("no"));
        return true;
    }
    UE_LOG(LogTemp,Error,TEXT("SP7 Living Side cavity requires the original RunB_BlockCore material profile."));
    return false;
}

bool GenerateDreamRun(const TArray<TSharedPtr<FJsonValue>>& Profiles)
{
    static const TSet<FString> Required={TEXT("RunB_Floor"),TEXT("RunB_FloorLane"),
        TEXT("RunB_FloorAccent"),TEXT("RunB_FloorWax")};
    const auto Save=[](FProfileInputs Candidate,bool bTravelling)
    {
        const TCHAR* Suffix=bTravelling?TEXT("_DreamRunMoving"):TEXT("_DreamRunFixed");
        Candidate.Name+=Suffix;
        Candidate.Identity+=Suffix;
        Candidate.Fingerprint+=FString(Suffix)+TEXT("_58356626_v1");
        Candidate.bDreamRunDatum=true;
        if (bTravelling)
        {
            Candidate.bMeshUv=true;
            Candidate.MacroWear.Dirt=0.f;
        }
        bool bChanged=false;
        FString Error;
        if (!CreateMaterial(Candidate,bChanged,Error,FrontRoomsRunDreamRun::MaterialRoot))
        {
            UE_LOG(LogTemp,Error,TEXT("SP7 Dream Run material %s failed: %s"),*Candidate.Name,*Error);
            return false;
        }
        UE_LOG(LogTemp,Display,TEXT("SP7 Dream Run exact VCT material %s (MeshUV=%d, MacroDirt=%.5f, updated=%d)."),
            *Candidate.Name,Candidate.bMeshUv,Candidate.MacroWear.Dirt,bChanged);
        return true;
    };

    TMap<FString,FProfileInputs> Inputs;
    for (const auto& Value : Profiles)
    {
        if (!Value || Value->Type!=EJson::Object) continue;
        const auto Object=Value->AsObject();
        FString Name;
        if (!Object || !Object->TryGetStringField(TEXT("name"),Name) || !Required.Contains(Name)) continue;
        FProfileInputs Profile;
        FString Error;
        if (Inputs.Contains(Name) || !ReadInputs(Object.ToSharedRef(),Profile,Error) ||
            !Profile.bPackedCavity || Profile.bMeshUv || !Profile.Albedo.Texture)
        {
            UE_LOG(LogTemp,Error,TEXT("SP7 Dream Run source VCT %s is invalid: %s"),*Name,*Error);
            return false;
        }
        Inputs.Add(Name,MoveTemp(Profile));
    }
    if (Inputs.Num()!=Required.Num())
    {
        UE_LOG(LogTemp,Error,TEXT("SP7 Dream Run requires all four source VCT materials, found %d."),Inputs.Num());
        return false;
    }
    for (const TCHAR* Name : {TEXT("RunB_Floor"),TEXT("RunB_FloorLane"),TEXT("RunB_FloorAccent"),TEXT("RunB_FloorWax")})
    {
        const auto& Profile=Inputs.FindChecked(Name);
        if (!Save(Profile,false) || (Profile.Name!=TEXT("RunB_FloorWax") && !Save(Profile,true))) return false;
    }
    return true;
}

int32 GenerateAndBind(const TArray<TSharedPtr<FJsonValue>>& Profiles, const FString& MeshRoot, bool bRequireAllSlots,
    const TSharedRef<FJsonObject>& Report)
{
    int32 Errors = 0;
    int32 MaterialChanges = 0;
    TMap<FName, UMaterial*> Materials;
    TSet<FName> SeenProfiles;
    TArray<TSharedPtr<FJsonValue>> ProfileResults;
    for (const TSharedPtr<FJsonValue>& Value : Profiles)
    {
        const TSharedPtr<FJsonObject>* Object = nullptr;
        const TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();
        FProfileInputs Profile;
        FString Error;
        UMaterial* Asset = nullptr;
        bool bChanged = false;
        if (!Value.IsValid() || !Value->TryGetObject(Object) || Object == nullptr || !Object->IsValid())
        {
            Error = TEXT("material entry is not an object");
        }
        else if (ReadInputs(Object->ToSharedRef(), Profile, Error))
        {
            const FName Slot(*Profile.Name);
            if (SeenProfiles.Contains(Slot))
            {
                Error = TEXT("material profile names must be unique");
            }
            else
            {
                SeenProfiles.Add(Slot);
                Asset = CreateMaterial(Profile, bChanged, Error);
                if (Asset) Materials.Add(Slot, Asset);
            }
        }

        Item->SetStringField(TEXT("name"), Profile.Name);
        Item->SetStringField(TEXT("asset"), Asset ? Asset->GetPathName() : FString());
        Item->SetBoolField(TEXT("changed"), bChanged);
        TArray<TSharedPtr<FJsonValue>> Deferred;
        for (const FString& Property : Profile.DeferredTextureProperties)
        {
            Deferred.Add(MakeShared<FJsonValueString>(Property));
        }
        Item->SetArrayField(TEXT("deferredTextureProperties"), MoveTemp(Deferred));
        if (bChanged) ++MaterialChanges;
        if (!Error.IsEmpty())
        {
            ++Errors;
            Item->SetStringField(TEXT("error"), Error);
        }
        ProfileResults.Add(MakeShared<FJsonValueObject>(Item));
    }
    Report->SetNumberField(TEXT("passedMaterials"), Materials.Num());
    Report->SetNumberField(TEXT("changedMaterials"), MaterialChanges);
    Report->SetArrayField(TEXT("materials"), MoveTemp(ProfileResults));

    using FrontRoomsLampSpecialMaterials::EPart;
    const TMap<FName, UMaterialInterface*> NativeSlots
    {
        {FName(TEXT("Door_LeakCard")), LoadObject<UMaterialInterface>(nullptr, FrontRoomsDoorLeakMaterial::ObjectPath)},
        {FName(TEXT("ZL_PEND_Glow")), FrontRoomsLampSpecialMaterials::LoadMaterial(EPart::PendantGlow)},
        {FName(TEXT("ZL_WALLBOX_Glow")), FrontRoomsLampSpecialMaterials::LoadMaterial(EPart::WallBoxGlow)},
        {FName(TEXT("LampOpt_L03_Soil")), FrontRoomsLampSpecialMaterials::LoadMaterial(EPart::TrofferSoil)},
        {FName(TEXT("LampOpt_L11_Soil")), FrontRoomsLampSpecialMaterials::LoadMaterial(EPart::SquareSoil)}
    };
    int32 Bound = 0;
    int32 NativeBound = 0;
    int32 Preserved = 0;
    int32 ChangedMeshes = 0;
    TMap<FName, int32> AliasCounts;
    TArray<TSharedPtr<FJsonValue>> Unmapped;
    TArray<FAssetData> Meshes;
    if (!MeshRoot.StartsWith(TEXT("/Game/FrontRooms/")) || !FPackageName::IsValidLongPackageName(MeshRoot))
    {
        ++Errors;
        Report->SetStringField(TEXT("bindingError"), TEXT("mesh root must be a FrontRooms game package path"));
    }
    else
    {
        IAssetRegistry& Registry = FAssetRegistryModule::GetRegistry();
        Registry.ScanPathsSynchronous({ MeshRoot });
        FARFilter Filter;
        Filter.bRecursivePaths = true;
        Filter.PackagePaths.Add(FName(*MeshRoot));
        Filter.ClassPaths.Add(UStaticMesh::StaticClass()->GetClassPathName());
        Registry.GetAssets(Filter, Meshes);
        Meshes.Sort([](const FAssetData& A, const FAssetData& B) { return A.PackageName.LexicalLess(B.PackageName); });
    }

    TArray<TSharedPtr<FJsonValue>> MeshErrors;
    for (const FAssetData& Entry : Meshes)
    {
        UStaticMesh* Mesh = Cast<UStaticMesh>(Entry.GetAsset());
        if (Mesh == nullptr)
        {
            ++Errors;
            MeshErrors.Add(MakeShared<FJsonValueString>(TEXT("could not load ") + Entry.PackageName.ToString()));
            continue;
        }
        TArray<TPair<int32, UMaterialInterface*>> Updates;
        const TArray<FStaticMaterial>& Slots = Mesh->GetStaticMaterials();
        for (int32 Index = 0; Index < Slots.Num(); ++Index)
        {
            const FStaticMaterial& Slot = Slots[Index];
            const FName Name = Slot.ImportedMaterialSlotName.IsNone() ? Slot.MaterialSlotName : Slot.ImportedMaterialSlotName;
            UMaterialInterface* const Native = NativeSlots.FindRef(Name);
            if (!IsManaged(Slot.MaterialInterface) && Slot.MaterialInterface.Get() != Native)
            {
                ++Preserved;
                continue;
            }
            // What is derived from a finish (-Profiles) is not in the manifest: what wears already stays, what is missing is looked up.
            if (FrontRoomsPropForms::WearsOwn(Slot.MaterialInterface)) { ++Bound; continue; }
            UMaterialInterface* Material = Native ? Native : Materials.FindRef(Name);
            if (!Material && (Name.ToString().EndsWith(FrontRoomsPropUse::Suffix) || Name == FName(FrontRoomsCartonShader::Finish)))
                Material = LoadObject<UMaterialInterface>(nullptr, *FString::Printf(TEXT("%s/M_%s.M_%s"), MaterialRoot, *Name.ToString(), *Name.ToString()), nullptr, LOAD_NoWarn);
            if (!Material)
            {
                if (const FName* Alias = SlotAliases.Find(Name))
                {
                    Material = Materials.FindRef(*Alias);
                    if (Material) ++AliasCounts.FindOrAdd(Name);
                }
            }
            if (Material == nullptr)
            {
                const TSharedRef<FJsonObject> Missing = MakeShared<FJsonObject>();
                Missing->SetStringField(TEXT("mesh"), Mesh->GetPathName());
                Missing->SetStringField(TEXT("slot"), Name.ToString());
                Unmapped.Add(MakeShared<FJsonValueObject>(Missing));
                continue;
            }

            if (Slot.MaterialInterface.Get() != Material)
            {
                Updates.Emplace(Index, Material);
            }
            NativeBound += Native ? 1 : 0;
            ++Bound;
        }

        if (!Updates.IsEmpty())
        {
            // SetMaterial would fill an empty imported slot name from the UE asset
            // name. Preserve FBX identity and notify the editor once for the batch.
            FProperty* Property = FindFProperty<FProperty>(UStaticMesh::StaticClass(), UStaticMesh::GetStaticMaterialsName());
            Mesh->Modify();
            Mesh->PreEditChange(Property);
            for (const TPair<int32, UMaterialInterface*>& Update : Updates)
            {
                Mesh->GetStaticMaterials()[Update.Key].MaterialInterface = Update.Value;
            }
            if (Property)
            {
                FPropertyChangedEvent Event(Property);
                Mesh->PostEditChangeProperty(Event);
            }
            else
            {
                Mesh->PostEditChange();
            }
            Mesh->MarkPackageDirty();
            if (SaveAsset(*Mesh)) ++ChangedMeshes;
            else
            {
                ++Errors;
                MeshErrors.Add(MakeShared<FJsonValueString>(TEXT("could not save ") + Mesh->GetPathName()));
            }
        }
    }

    if (bRequireAllSlots)
    {
        Errors += Unmapped.Num();
        if (Meshes.IsEmpty())
        {
            ++Errors;
            Report->SetStringField(TEXT("bindingError"), TEXT("no imported static mesh packages were found"));
        }
    }
    Report->SetStringField(TEXT("meshRoot"), MeshRoot);
    Report->SetNumberField(TEXT("scannedMeshes"), Meshes.Num());
    Report->SetNumberField(TEXT("boundSlots"), Bound);
    Report->SetNumberField(TEXT("boundNativeSlots"), NativeBound);
    Report->SetNumberField(TEXT("preservedUnmanagedSlots"), Preserved);
    Report->SetNumberField(TEXT("changedMeshes"), ChangedMeshes);
    TArray<FName> AliasedNames;
    AliasCounts.GetKeys(AliasedNames);
    AliasedNames.Sort(FNameLexicalLess());
    TArray<TSharedPtr<FJsonValue>> AliasedSlots;
    for (const FName Name : AliasedNames)
    {
        const TSharedRef<FJsonObject> Alias = MakeShared<FJsonObject>();
        Alias->SetStringField(TEXT("slot"), Name.ToString());
        Alias->SetStringField(TEXT("profile"), SlotAliases.FindChecked(Name).ToString());
        Alias->SetNumberField(TEXT("count"), AliasCounts.FindChecked(Name));
        AliasedSlots.Add(MakeShared<FJsonValueObject>(Alias));
    }
    Report->SetArrayField(TEXT("slotAliases"), MoveTemp(AliasedSlots));
    Report->SetNumberField(TEXT("unmappedSlotCount"), Unmapped.Num());
    Report->SetArrayField(TEXT("unmappedSlots"), MoveTemp(Unmapped));
    Report->SetArrayField(TEXT("meshErrors"), MoveTemp(MeshErrors));
    Report->SetNumberField(TEXT("errors"), Errors);
    return Errors;
}
}
#endif
