#include "FrontRoomsRunStudyEmergency.h"

#include "FrontRoomsLampLensMaterial.h"
#include "FrontRoomsSurfaceBinding.h"
#include "../../../UnrealCore/FrontRoomsRunStudyLamps.hpp"
#include "../../../UnrealCore/FrontRoomsRunEndFarShoreAlarm.hpp"
#include "Components/LocalLightComponent.h"
#include "Components/SceneComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Engine/StaticMesh.h"
#include "GameFramework/Actor.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Materials/MaterialInterface.h"
#include "Math/RotationMatrix.h"

#if WITH_EDITOR
#include "AssetRegistry/AssetRegistryModule.h"
#include "Engine/Texture2D.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionMultiply.h"
#include "Materials/MaterialExpressionTextureSample.h"
#include "Materials/MaterialExpressionVectorParameter.h"
#include "Misc/PackageName.h"
#include "UObject/MetaData.h"
#include "UObject/SavePackage.h"
#endif

namespace FrontRoomsRunStudyEmergency
{
    namespace
    {
        namespace Source = frontrooms::migration::run_study;

        constexpr TCHAR Folder[] = TEXT("/Game/FrontRooms/RuntimeMaterials/RunStudy/");
        constexpr TCHAR LensName[] = TEXT("M_RunStudy_SealedBeamLens");
        constexpr TCHAR PilotName[] = TEXT("M_RunStudy_NeonPilot");
        constexpr TCHAR CookieName[] = TEXT("M_RunStudy_SealedBeamCookie");
        const FName DriveName(TEXT("RunEmergencyEmission"));

        FString MaterialPath(const TCHAR* Name)
        {
            return FString::Printf(TEXT("%s%s.%s"), Folder, Name, Name);
        }

        UStaticMesh* LoadKit(const TCHAR* Name)
        {
            const FString Object = FString::Printf(TEXT("%s_%s_LOD0"), Name, Name);
            const FString Path = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Name, *Object, *Object);
            return FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr, *Path));
        }

        FVector Cm(Source::RunPoint Point)
        {
            return FVector(Point.travel, Point.across, Point.up) * 100.;
        }

        template <typename T>
        T* Attach(AActor& Owner, USceneComponent& Parent, const FVector& Location, const FQuat& Rotation = FQuat::Identity)
        {
            auto* Part = NewObject<T>(&Owner, NAME_None, RF_Transient);
            Owner.AddInstanceComponent(Part);
            Part->SetupAttachment(&Parent);
            Part->SetMobility(EComponentMobility::Movable);
            Part->SetRelativeLocationAndRotation(Location, Rotation);
            return Part;
        }

        UStaticMeshComponent* AttachMesh(AActor& Owner, USceneComponent& Parent, UStaticMesh& Mesh,
            const FVector& Location, const FQuat& Rotation = FQuat::Identity)
        {
            auto* Part = Attach<UStaticMeshComponent>(Owner, Parent, Location, Rotation);
            Part->SetStaticMesh(&Mesh);
            Part->SetCollisionEnabled(ECollisionEnabled::NoCollision);
            Part->SetGenerateOverlapEvents(false);
            Part->SetCanEverAffectNavigation(false);
            Part->SetCastShadow(false);
            Part->SetAffectDistanceFieldLighting(false);
            Part->RegisterComponent();
            return Part;
        }

        UMaterialInstanceDynamic* BindEmission(UStaticMeshComponent& Mesh, const TCHAR* SlotName, UMaterialInterface& Material)
        {
            const auto& Slots = Mesh.GetStaticMesh()->GetStaticMaterials();
            const FName Wanted(SlotName);
            const int32 Index = Slots.IndexOfByPredicate([Wanted](const FStaticMaterial& Slot)
            {
#if WITH_EDITORONLY_DATA
                if (Slot.ImportedMaterialSlotName == Wanted) return true;
#endif
                return Slot.MaterialSlotName == Wanted;
            });
            return Index == INDEX_NONE ? nullptr : Mesh.CreateDynamicMaterialInstance(Index, &Material);
        }

        float CandelaPerSourceIntensity()
        {
            // Common project reference is 350 lm per Unity intensity in an 81 degree half cone.
            // Match peak candela so the different authored goal cone widths keep the source ratio.
            static const float Scale = 350.f * ULocalLightComponent::GetUnitsConversionFactor(
                ELightUnits::Lumens, ELightUnits::Candelas, FMath::Cos(FMath::DegreesToRadians(81.f)));
            return Scale;
        }
    }

    bool FState::Build(AActor& Owner, USceneComponent& RunRoot, USceneComponent& MovingHead)
    {
        if (!Units.IsEmpty()) return true;
        auto* Cabinet = LoadKit(TEXT("Kit_EmergencyTwinHead"));
        auto* Yoke = LoadKit(TEXT("Kit_EmergencyTwinHead_Yoke"));
        auto* Lamp = LoadKit(TEXT("Kit_EmergencyTwinHead_Lamp"));
        auto* Remote = FrontRoomsSurfaceBinding::PrepareMeshForDraw(LoadObject<UStaticMesh>(nullptr,
            TEXT("/Game/FrontRooms/UnityImported/Props/Lamps/RemotePlate/Models/ZL_RPLATE/ZL_RPLATE_Housing_L0.ZL_RPLATE_Housing_L0")));
        auto* LensMaterial = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *MaterialPath(LensName)));
        auto* PilotMaterial = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *MaterialPath(PilotName)));
        auto* CookieMaterial = FrontRoomsSurfaceBinding::PrepareForDraw(LoadObject<UMaterialInterface>(nullptr, *MaterialPath(CookieName)));
        if (!Cabinet || !Yoke || !Lamp || !Remote || !LensMaterial || !PilotMaterial || !CookieMaterial) return false;

        for (float& Time : RevealTimes) Time = -1.f;
        const auto Flood = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f, .84f, .64f));
        bool bBoundAll = true;
        for (int32 Index = 0; Index < Source::EmergencyUnits; ++Index)
        {
            const Source::EmergencyUnit Unit = Source::EmergencyPlacement(Index);
            auto& Parent = Unit.carried ? MovingHead : RunRoot;
            const auto UnitRotation = FRotator(0., Unit.yaw, 0.).Quaternion();
            auto* UnitRoot = Attach<USceneComponent>(Owner, Parent, Cm(Unit.origin), UnitRotation);
            UnitRoot->RegisterComponent();
            auto& Added = Units.AddDefaulted_GetRef();
            Added.Root = UnitRoot;
            Added.Cell = Unit.cell;

            auto* Housing = AttachMesh(Owner, *UnitRoot, Unit.remote ? *Remote : *Cabinet, FVector::ZeroVector);
            if (!Unit.remote)
            {
                Added.Pilot = BindEmission(*Housing, TEXT("Run_NeonPilot"), *PilotMaterial);
                bBoundAll &= Added.Pilot.IsValid();
            }
            for (int32 Number = 0; Number < 2; ++Number)
            {
                const auto Optic = Source::EmergencyHead(Index, Number);
                const FVector Direction = (Cm(Optic.target) - Cm(Optic.pivot)).GetSafeNormal();
                const FVector Planar(Direction.X, Direction.Y, 0.);
                const FQuat YokeRotation = FRotationMatrix::MakeFromXZ(Planar.GetSafeNormal(), FVector::UpVector).ToQuat();
                const FQuat LampRotation = FRotationMatrix::MakeFromXZ(Direction, FVector::UpVector).ToQuat();
                auto* YokeMesh = AttachMesh(Owner, *UnitRoot, *Yoke, FVector(5.928, Number == 0 ? 11.2 : -11.2, 20.1),
                    UnitRotation.Inverse() * YokeRotation);
                auto* Head = AttachMesh(Owner, *YokeMesh, *Lamp, FVector(0., 0., 8.5), YokeRotation.Inverse() * LampRotation);
                auto& Part = Added.Heads[Number];
                Part.Lens = BindEmission(*Head, TEXT("Run_SealedBeamLens"), *LensMaterial);
                bBoundAll &= Part.Lens.IsValid();
                Part.DistanceMeters = Optic.pivot.travel;
                Part.SourceIntensity = Optic.intensity;
                auto* Light = Attach<USpotLightComponent>(Owner, *Head, FVector(6.6, 0., 0.));
                Light->SetAttenuationRadius(Optic.range * 100.f);
                Light->SetOuterConeAngle(Optic.outerFull * .5f);
                Light->SetInnerConeAngle(Optic.innerFull * .5f);
                Light->SetIntensityUnits(ELightUnits::Candelas);
                Light->SetUseInverseSquaredFalloff(true);
                Light->SetIntensity(0.f);
                Light->SetLightColor(Flood);
                Light->SetIndirectLightingIntensity(0.f);
                Light->SetCastShadows(false);
                Light->SetVisibility(false);
                if (!Unit.carried)
                {
                    Light->SetLightFunctionMaterial(CookieMaterial);
                    Light->SetLightFunctionDisabledBrightness(1.f);
                }
                Light->RegisterComponent();
                Part.Light = Light;
            }
        }
        Update(-1.f, 27.f, 9, 9, false);
        return bBoundAll;
    }

    void FState::StrikeCell(int32 Cell, float Clock)
    {
        if (Cell >= 0 && Cell < RevealTimes.Num() && RevealTimes[Cell] < 0.f)
            RevealTimes[Cell] = FMath::Max(0.f, Clock);
    }

    void FState::Update(float Clock, float HeadLineMeters, int32 ShownCells, int32 OpenCells, bool bReduceFlashing,
        TOptional<FVector> Eye, const frontrooms::migration::run_recede::far_shore::IslandAlarm* IslandAlarm,
        const FHeadDrive& Drive)
    {
        struct FCandidate { USpotLightComponent* Light; double DistanceSquared; };
        TArray<FCandidate, TInlineAllocator<14>> CandidateShadows;
        const auto PilotColor = FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(2.6f, .20f, .10f));
        int32 Index=0;
        for (const FUnit& Unit : Units)
        {
            const bool bCarried = Unit.Cell == INDEX_NONE;
            const bool bShown = bCarried || Unit.Cell < ShownCells;
            const bool bOpen = bCarried || Unit.Cell < OpenCells;
            if (auto* Root = Unit.Root.Get(); Root && Root->GetVisibleFlag() != bShown)
                Root->SetVisibility(bShown, true);
            if (auto* Pilot = Unit.Pilot.Get())
                Pilot->SetVectorParameterValue(DriveName,
                    bOpen && (IslandAlarm?IslandAlarm->PilotOn(Clock):Clock<0.f) ? PilotColor : FLinearColor::Black);
            int32 HeadIndex=0;
            for (const FHead& Head : Unit.Heads)
            {
                const float Reveal = bCarried ? -1.f : RevealTimes[Unit.Cell];
                const float Today = IslandAlarm
                    ? IslandAlarm->Head(Unit.Cell, HeadIndex, Head.DistanceMeters, bCarried, HeadLineMeters)
                    : Source::EmergencyHeadLevel(bCarried, bOpen, bReduceFlashing, Clock, Head.DistanceMeters, HeadLineMeters, Reveal);
                const float Level = Drive ? Drive(Index, Unit, Head, Today) : Today;
                ++HeadIndex;
                ++Index;
                if (auto* Lens = Head.Lens.Get())
                    Lens->SetVectorParameterValue(DriveName,
                        FrontRoomsLampLens::LinearPropertyBlockEmission(FLinearColor(1.f, .84f, .64f) * (8.f * Level)));
                if (auto* Light = Head.Light.Get())
                {
                    const float Intensity = Head.SourceIntensity * Level;
                    const bool bOn = Intensity > .0005f;
                    Light->SetIntensity(Intensity * CandelaPerSourceIntensity());
                    Light->SetVisibility(bOn);
                    if (!bCarried && bOn && Eye.IsSet())
                        CandidateShadows.Add({Light, FVector::DistSquared(Light->GetComponentLocation(), Eye.GetValue())});
                    else if (Light->CastShadows != (bCarried && bOn))
                        Light->SetCastShadows(bCarried && bOn);
                }
            }
        }
        CandidateShadows.StableSort([](const FCandidate& A, const FCandidate& B) { return A.DistanceSquared < B.DistanceSquared; });
        for (int32 I = 0; I < CandidateShadows.Num(); ++I)
        {
            auto* Light = CandidateShadows[I].Light;
            if (Light->CastShadows != (I < 3)) Light->SetCastShadows(I < 3);
        }
    }

#if WITH_EDITOR
    namespace
    {
        const FName VersionKey(TEXT("FrontRooms.RunStudyEmergencyVersion"));
        constexpr TCHAR LensMask[] = TEXT("/Game/FrontRooms/UnityImported/Textures/Run_SealedBeamLens_E.Run_SealedBeamLens_E");
        constexpr TCHAR CookieMask[] = TEXT("/Game/FrontRooms/UnityImported/Textures/Cookie_SealedBeam_S.Cookie_SealedBeam_S");

        template <typename T>
        T* Expression(UMaterial& Material, int32 X, int32 Y)
        {
            auto* Node = NewObject<T>(&Material);
            Node->Material = &Material;
            Node->MaterialExpressionEditorX = X;
            Node->MaterialExpressionEditorY = Y;
            Material.GetExpressionCollection().AddExpression(Node);
            return Node;
        }

        bool Bake(const TCHAR* Name, const TCHAR* SourceName, const TCHAR* Mask)
        {
            const FString PackageName = FString(Folder) + Name;
            auto* Existing = LoadObject<UMaterial>(nullptr, *MaterialPath(Name), nullptr, LOAD_Quiet | LOAD_NoWarn);
            auto* Package = Existing ? Existing->GetOutermost() : CreatePackage(*PackageName);
            UMaterial* Parent = nullptr;
            if (SourceName)
            {
                const FString SourcePath = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Materials/M_%s.M_%s"), SourceName, SourceName);
                Parent = LoadObject<UMaterial>(nullptr, *SourcePath);
                if (!Parent) return false;
            }
            auto* Texture = Mask ? LoadObject<UTexture2D>(nullptr, Mask) : nullptr;
            if (Mask && !Texture) return false;

            const FString Version = FString(TEXT("1")) + (Parent ? Parent->GetLightingGuid().ToString() : FString());
            if (Existing && Version == Package->GetMetaData().GetValue(Existing, VersionKey)) return true;
            if (Existing)
            {
                const FName Retired = MakeUniqueObjectName(GetTransientPackage(), UMaterial::StaticClass(), FName(TEXT("PreviousRunEmergency")));
                if (!Existing->Rename(*Retired.ToString(), GetTransientPackage(), REN_DontCreateRedirectors | REN_NonTransactional))
                    return false;
                Existing->ClearFlags(RF_Public | RF_Standalone);
            }
            auto* Material = Parent ? Cast<UMaterial>(StaticDuplicateObject(Parent, Package, FName(Name)))
                : NewObject<UMaterial>(Package, FName(Name), RF_Public | RF_Standalone);
            if (!Material) return false;
            Material->SetFlags(RF_Public | RF_Standalone);
            Material->PreEditChange(nullptr);
            auto& Output = Material->GetEditorOnlyData()->EmissiveColor;
            Output.UseConstant = false;
            UMaterialExpressionTextureSample* Sample = nullptr;
            if (Texture)
            {
                Sample = Expression<UMaterialExpressionTextureSample>(*Material, -480, 1550);
                Sample->Texture = Texture;
                Sample->AutoSetSampleType();
            }
            if (!Parent)
            {
                Material->MaterialDomain = MD_LightFunction;
                // Unreal's stock spot light-function coordinates project over the cone exactly as
                // the source URP spot cookie. This authored image has no directional motif.
                Output.Connect(1, Sample);
            }
            else
            {
                auto* Drive = Expression<UMaterialExpressionVectorParameter>(*Material, -430, 1780);
                Drive->ParameterName = DriveName;
                Drive->DefaultValue = FLinearColor::Black;
                if (Sample)
                {
                    auto* Multiply = Expression<UMaterialExpressionMultiply>(*Material, -175, 1550);
                    Multiply->A.Connect(0, Sample);
                    Multiply->B.Connect(0, Drive);
                    Output.Connect(0, Multiply);
                }
                else Output.Connect(0, Drive);
            }
            Material->PostEditChange();
            if (!Existing) FAssetRegistryModule::AssetCreated(Material);
            Package->GetMetaData().SetValue(Material, VersionKey, *Version);
            Package->MarkPackageDirty();
            const FString Filename = FPackageName::LongPackageNameToFilename(PackageName, FPackageName::GetAssetPackageExtension());
            FSavePackageArgs Args;
            Args.TopLevelFlags = RF_Public | RF_Standalone;
            return UPackage::SavePackage(Package, Material, *Filename, Args);
        }
    }

    bool GenerateMaterials()
    {
        return Bake(LensName, TEXT("Run_SealedBeamLens"), LensMask)
            && Bake(PilotName, TEXT("Run_NeonPilot"), nullptr)
            && Bake(CookieName, nullptr, CookieMask);
    }
#endif
}
