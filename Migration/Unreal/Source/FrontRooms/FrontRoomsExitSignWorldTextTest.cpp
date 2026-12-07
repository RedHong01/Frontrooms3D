#include "FrontRoomsExitEnvironment.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Components/StaticMeshComponent.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/EngineBaseTypes.h"
#include "Engine/World.h"
#include "FrontRoomsPhoneText.h"
#include "GameFramework/PlayerState.h"
#include "GameFramework/WorldSettings.h"
#include "Materials/Material.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"

namespace
{
    UMaterialInterface* SignSlot(UStaticMeshComponent& Sign, FName MaterialName)
    {
        for (int32 Index = 0; Index < Sign.GetNumMaterials(); ++Index)
        {
            auto* Material = Sign.GetMaterial(Index);
            if (Material && Material->GetBaseMaterial() && Material->GetBaseMaterial()->GetFName() == MaterialName)
                return Material;
        }
        return nullptr;
    }

    struct FMountedExitSign
    {
        FFrontRoomsExitEnvironment Art;
        FTransform Pose;
        UMaterialInterface* Housing = nullptr;
        const TCHAR* Kit = nullptr;
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsExitSignWorldTextTest, "FrontRooms.Exit.SignWorldText",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsExitSignWorldTextTest::RunTest(const FString&)
{
    FString UserDir;
    auto* Branch = GConfig ? GConfig->FindBranch(FName(TEXT("GameUserSettings")), GGameUserSettingsIni) : nullptr;
    FString Explicit;
    if (!TestTrue(TEXT("Live language proof uses a disposable user profile and no immutable language switch"),
        FParse::Value(FCommandLine::Get(), TEXT("UserDir="), UserDir) && Branch &&
        FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Branch->IniPath), FPaths::ConvertRelativePathToFull(UserDir)) &&
        !FParse::Value(FCommandLine::Get(), TEXT("frLanguage="), Explicit) &&
        !FParse::Param(FCommandLine::Get(), TEXT("frLanguage")))) return false;

    auto& Settings = Branch->InMemoryFile;
    const bool bPreviousNoSave = Settings.NoSave, bPreviousDirty = Settings.Dirty;
    FString Previous;
    const bool bHadLocale = GConfig->GetString(TEXT("FrontRooms"), TEXT("Language"), Previous, GGameUserSettingsIni);
    Settings.NoSave = true;
    ON_SCOPE_EXIT
    {
        if (bHadLocale) GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), *Previous, GGameUserSettingsIni);
        else GConfig->RemoveKey(TEXT("FrontRooms"), TEXT("Language"), GGameUserSettingsIni);
        Settings.NoSave = bPreviousNoSave;
        Settings.Dirty = bPreviousDirty;
    };
    GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), TEXT("en"), GGameUserSettingsIni);

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Created isolated EXIT WorldText world"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    auto* SettingsActor = World->GetWorldSettings();
    if (!TestNotNull(TEXT("The isolated world has gameplay settings"), SettingsActor)) return false;
    World->InitializeActorsForPlay(FURL());
    SettingsActor->NotifyBeginPlay();

    auto* Owner = World->SpawnActor<AActor>();
    if (!TestTrue(TEXT("The sign mount owner has entered gameplay"), Owner && Owner->HasActorBegunPlay())) return false;
    auto* Root = NewObject<USceneComponent>(Owner);
    Owner->SetRootComponent(Root);
    Root->RegisterComponent();

    FMountedExitSign Mounts[2];
    for (int32 Variant = 0; Variant < UE_ARRAY_COUNT(Mounts); ++Variant)
    {
        auto& Mount = Mounts[Variant];
        Mount.Kit = Variant == 0 ? TEXT("Kit_ExitSign") : TEXT("Kit_ExitSign_End");
        const FTransform Threshold(FRotator(0, 90, 0), FVector(40, 30 + Variant * 600, 0));
        if (!TestTrue(TEXT("The production exit environment mounts the actual sign"),
            BuildFrontRoomsExitEnvironment(*Owner, *Root, {}, Threshold, Variant != 0, Mount.Art))) return false;
        auto* Sign = Mount.Art.ExitSign.Get();
        if (!TestTrue(TEXT("Sign refresh is registered by gameplay and eligible to run while the world is paused"),
            Sign && Sign->IsRegistered() && Sign->HasBegunPlay() && Sign->IsComponentTickEnabled() &&
            Sign->PrimaryComponentTick.IsTickFunctionRegistered() && Sign->PrimaryComponentTick.bTickEvenWhenPaused)) return false;
        Mount.Pose = Sign->GetRelativeTransform();
        Mount.Housing = SignSlot(*Sign, TEXT("M_ExitSign_Housing"));
        if (!TestNotNull(TEXT("Original authored housing material is present"), Mount.Housing)) return false;
    }

    auto* Pauser = World->SpawnActor<APlayerState>();
    if (!TestNotNull(TEXT("Created isolated pause owner"), Pauser)) return false;
    SettingsActor->SetPauserPlayerState(Pauser);
    ON_SCOPE_EXIT { SettingsActor->SetPauserPlayerState(nullptr); };
    if (!TestTrue(TEXT("The engine recognizes the fixture world as paused"), World->IsPaused())) return false;
    const double FrozenWorldTime = World->GetTimeSeconds();

    const TCHAR* Codes[] = {
        TEXT("en"), TEXT("de"), TEXT("es"), TEXT("fr"), TEXT("ja"), TEXT("ko"),
        TEXT("pt-BR"), TEXT("ru"), TEXT("zh-Hans"), TEXT("zh-Hant"), TEXT("invalid"), TEXT("en")
    };
    for (const TCHAR* Code : Codes)
    {
        GConfig->SetString(TEXT("FrontRooms"), TEXT("Language"), Code, GGameUserSettingsIni);
        const FString ExpectedLanguage = FCString::Strcmp(Code, TEXT("invalid")) == 0 ? TEXT("en") : Code;
        if (!TestEqual(TEXT("The mounted sign resolves the current saved Settings language"), FrontRoomsPhoneText::Language(), ExpectedLanguage))
            return false;
        const FString Locale = ExpectedLanguage.Replace(TEXT("-"), TEXT("_"));
        const FString MaterialRoot = FString::Printf(TEXT("/Game/FrontRooms/RuntimeMaterials/Print/ExitSign/%s/"), *Locale);
        World->Tick(LEVELTICK_All, 1.f / 60.f);
        if (!TestTrue(TEXT("The real world pause phase leaves simulation time frozen"), World->GetTimeSeconds() == FrozenWorldTime))
            return false;
        for (auto& Mount : Mounts)
        {
            auto* Sign = Mount.Art.ExitSign.Get();
            const FString MeshRoot = Locale == TEXT("en")
                ? TEXT("/Game/FrontRooms/UnityImported/Props/")
                : FString::Printf(TEXT("/Game/FrontRooms/UnityImported/WorldText/%s/Props/Models/"), *Locale);
            const FString MeshPath = FString::Printf(TEXT("%s%s/%s_%s_LOD0.%s_%s_LOD0"),
                *MeshRoot, Mount.Kit, Mount.Kit, Mount.Kit, Mount.Kit, Mount.Kit);
            const UStaticMesh* Mesh = Sign->GetStaticMesh();
            auto* Face = SignSlot(*Sign, TEXT("M_ExitSign_Face"));
            auto* Diffuser = Cast<UMaterialInstanceDynamic>(SignSlot(*Sign, TEXT("M_ExitSign_Diffuser")));
            FLinearColor Weights;
            float Transmission = 0.f;
            const FString Label = FString::Printf(TEXT("%s %s"), Mount.Kit, Code);
            TestTrue(Label + TEXT(" uses the exact authored localized FBX import"), Mesh && Mesh->GetPathName() == MeshPath);
            TestTrue(Label + TEXT(" binds the exact authored print master and lamp field graph"),
                Face && Face->GetOutermost()->GetName() == MaterialRoot + TEXT("M_ExitSign_Face") &&
                Diffuser && Diffuser->GetBaseMaterial()->GetOutermost()->GetName() == MaterialRoot + TEXT("M_ExitSign_Diffuser"));
            TestTrue(Label + TEXT(" preserves locked dual mains and Unity's transmission field"),
                Diffuser && Diffuser->GetVectorParameterValue(FMaterialParameterInfo(FrontRoomsExitSign::LampWeights), Weights) &&
                Weights.Equals(FLinearColor(2, 2, 0, 0)) &&
                Diffuser->GetScalarParameterValue(FMaterialParameterInfo(FName(TEXT("ExitSignTransmissionStrength"))), Transmission) &&
                Transmission == 1.f);
            TestTrue(Label + TEXT(" preserves mounted geometry policy and its original housing"),
                Sign->GetRelativeTransform().Equals(Mount.Pose) && SignSlot(*Sign, TEXT("M_ExitSign_Housing")) == Mount.Housing &&
                Sign->GetCollisionEnabled() == ECollisionEnabled::NoCollision && !Sign->CastShadow && !Sign->CanEverAffectNavigation());
        }
    }
    return true;
}

#endif
