#include "FrontRoomsOfficeKitLod.h"

#if WITH_EDITOR && WITH_DEV_AUTOMATION_TESTS
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/CollisionProfile.h"
#include "Engine/StaticMesh.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "MaterialShared.h"
#include "Materials/Material.h"
#include "Materials/MaterialExpressionCustom.h"
#include "Materials/MaterialInstanceDynamic.h"
#include "Misc/App.h"
#include "Misc/AutomationTest.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeKitLodTest, "FrontRooms.Office.KitLod",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeKitLodTest::RunTest(const FString&)
{
    using namespace FrontRoomsOfficeKitLod;
    using frontrooms::migration::office_lod::ReferenceTanHalfFov;
    const TCHAR* DeskPath =
        TEXT("/Game/FrontRooms/UnityImported/Props/Kit_OfficeDesk/Kit_OfficeDesk_Kit_OfficeDesk_LOD0.Kit_OfficeDesk_Kit_OfficeDesk_LOD0");
    auto* Base = LoadObject<UStaticMesh>(nullptr, DeskPath);
    if (!TestNotNull(TEXT("The authored desktop LOD0 asset"), Base)) return false;
    const auto Levels = Siblings(*Base);
    if (!TestTrue(TEXT("The authored LOD1 is a separate sibling asset"), Levels.Num() == 2 &&
        Levels[1].GetAssetName() == TEXT("Kit_OfficeDesk_Kit_OfficeDesk_LOD1"))) return false;

    FString Text;
    TSharedPtr<FJsonObject> Authored;
    if (!TestTrue(TEXT("Read the original runtime OfficeDesk sidecar"), FFileHelper::LoadFileToString(Text,
        *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Office/Kit_OfficeDesk.json"))) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Authored) && Authored.IsValid())) return false;
    const auto Read = [&](const TCHAR* Field)
    {
        const auto& Vector = Authored->GetArrayField(Field);
        return FVector(Vector[2]->AsNumber(), Vector[0]->AsNumber(), Vector[1]->AsNumber()) * 100.;
    };

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Office fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Lod = World->GetSubsystem<UFrontRoomsOfficeKitLodSubsystem>();
    if (!TestTrue(TEXT("Office render LOD is available in a game world"), Owner && Lod)) return false;
    auto* Source = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Source);
    Owner->SetRootComponent(Source);
    Source->SetStaticMesh(Base);
    Source->SetCollisionProfileName(UCollisionProfile::BlockAllDynamic_ProfileName);
    Source->RegisterComponent();

    const FVector Centre = (Read(TEXT("boundsMin")) + Read(TEXT("boundsMax"))) * .5;
    const FVector RayStart(0., 0., Read(TEXT("boundsMax")).Z + 50.);
    const FVector RayEnd(0., 0., Read(TEXT("boundsMin")).Z - 10.);
    const FName Sockets[] = { TEXT("monitor"), TEXT("keyboard"), TEXT("chair") };
    TArray<FTransform> Original;
    for (FName Socket : Sockets)
    {
        if (!TestTrue(Socket.ToString(), Source->DoesSocketExist(Socket))) return false;
        Original.Add(Source->GetSocketTransform(Socket));
    }

    TArray<TObjectPtr<UStaticMeshComponent>> Draws;
    Lod->Track(*Source, *Authored, Draws);
    if (!TestTrue(TEXT("The runtime builds two independent visual draws"), Draws.Num() == 2)) return false;

    const auto Advance = [&](float DistanceCm, float Seconds)
    {
        Lod->UpdateForView(Centre + FVector(DistanceCm, 0., 0.), ReferenceTanHalfFov, 1.f, Seconds);
    };
    const auto CheckInteraction = [&]()
    {
        TestTrue(TEXT("The original collision and socket mesh is retained"), Source->GetStaticMesh() == Base &&
            Source->GetCollisionEnabled() != ECollisionEnabled::NoCollision);
        for (int32 Index = 0; Index < Original.Num(); ++Index)
            TestTrue(Sockets[Index].ToString(), Source->GetSocketTransform(Sockets[Index]).Equals(Original[Index]));
        FHitResult Hit;
        TestTrue(TEXT("A real collision ray still reaches the original desk component"),
            World->LineTraceSingleByChannel(Hit, RayStart, RayEnd, ECC_Visibility) && Hit.Component.Get() == Source);
        for (const UStaticMeshComponent* Draw : Draws)
            TestTrue(TEXT("Only the original component participates in gameplay collision"),
                Draw->GetCollisionEnabled() == ECollisionEnabled::NoCollision);
    };

    Advance(4599.f, .5f);
    TestTrue(TEXT("Just inside 46 m uses the actual full mesh"), Draws[0]->IsVisible() && Draws[0]->GetStaticMesh() == Base);
    CheckInteraction();

    Advance(4601.f, .25f);
    TestTrue(TEXT("The midpoint draws both original siblings"),
        Draws[0]->IsVisible() && Draws[1]->IsVisible() && Draws[0]->GetStaticMesh() == Base &&
        FSoftObjectPath(Draws[1]->GetStaticMesh()) == Levels[1]);
    for (int32 Index = 0; Index < Draws.Num(); ++Index)
    {
        auto* Material = Cast<UMaterialInstanceDynamic>(Draws[Index]->GetMaterial(0));
        float Progress = -1.f, Incoming = -1.f;
        TestTrue(TEXT("The production draw has the baked complementary masked material"), Material &&
            Material->GetBlendMode() == BLEND_Masked &&
            Material->GetScalarParameterValue(FMaterialParameterInfo(FadeProgress), Progress) &&
            Material->GetScalarParameterValue(FMaterialParameterInfo(FadeIncoming), Incoming) &&
            Progress == .5f && Incoming == static_cast<float>(Index));
    }

    Advance(4879.f, .25f);
    TestTrue(TEXT("Just inside 48.8 m uses only the source lower tier"),
        Draws[0]->IsVisible() && !Draws[1]->IsVisible() && FSoftObjectPath(Draws[0]->GetStaticMesh()) == Levels[1]);
    CheckInteraction();

    Advance(4881.f, .5f);
    TestTrue(TEXT("Just beyond 48.8 m neither visual renders"), !Draws[0]->IsVisible() && !Draws[1]->IsVisible());
    CheckInteraction();
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsOfficeGlassLodTest, "FrontRooms.Office.GlassLod",
    EAutomationTestFlags::EditorContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsOfficeGlassLodTest::RunTest(const FString&)
{
    using namespace FrontRoomsOfficeKitLod;
    using frontrooms::migration::office_lod::ReferenceTanHalfFov;
    const auto* Glass = LoadObject<UMaterial>(nullptr, TEXT("/Game/FrontRooms/UnityImported/Materials/M_Prop_Glass.M_Prop_Glass"));
    if (!TestNotNull(TEXT("The imported original kit glass material"), Glass)) return false;
    auto* Fade = Cast<UMaterial>(FadeMaterialPath(*Glass).TryLoad());
    if (!TestNotNull(TEXT("The Office import generates the translucent glass coverage material"), Fade)) return false;
    if (FApp::CanEverRender())
    {
        Fade->CacheShaders(EMaterialShaderPrecompileMode::Synchronous);
        auto* Resource = Fade->GetMaterialResource(GMaxRHIShaderPlatform);
        if (Resource) Resource->FinishCompilation();
        if (!TestTrue(TEXT("The baked glass has a valid compiled shader map without material fallback"),
            Resource && Resource->GetGameThreadShaderMap() && Resource->GetCompileErrors().IsEmpty())) return false;
    }
    TestTrue(TEXT("The fade keeps the source glass blending and cull mode"),
        IsTranslucentBlendMode(Glass->GetBlendMode()) && Fade->GetBlendMode() == Glass->GetBlendMode() &&
        Fade->IsTwoSided() == Glass->IsTwoSided());
    const auto* Coverage = Cast<UMaterialExpressionCustom>(Fade->GetEditorOnlyData()->Opacity.Expression);
    TestTrue(TEXT("Authored glass uses binary fragment discard and retains the original connected opacity"),
        Coverage && Coverage->Code.Contains(TEXT("clip(keep - 0.5)")) && Coverage->Code.Contains(TEXT("return SourceMask")) &&
        Coverage->Inputs.ContainsByPredicate([](const auto& Pin){ return Pin.InputName == TEXT("SourceMask") && Pin.Input.IsConnected(); }));

    const TCHAR* VendingMachine = TEXT("/Game/FrontRooms/UnityImported/Props/Kit_VendingMachine/Kit_VendingMachine_Kit_VendingMachine_LOD0.Kit_VendingMachine_Kit_VendingMachine_LOD0");
    auto* Mesh = LoadObject<UStaticMesh>(nullptr, VendingMachine);
    FString Text;
    TSharedPtr<FJsonObject> Authored;
    if (!TestTrue(TEXT("The actual glass-front vending kit has its authored sidecar and mesh siblings"), Mesh && Siblings(*Mesh).Num() == 2 &&
        FFileHelper::LoadFileToString(Text, *(FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/Office/Kit_VendingMachine.json"))) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(Text), Authored) && Authored.IsValid())) return false;
    const auto Read = [&](const TCHAR* Field)
    {
        const auto& Vector = Authored->GetArrayField(Field);
        return FVector(Vector[2]->AsNumber(), Vector[0]->AsNumber(), Vector[1]->AsNumber()) * 100.;
    };
    const FVector BoundsMin = Read(TEXT("boundsMin")), BoundsMax = Read(TEXT("boundsMax"));
    const float SizeCm = static_cast<float>((BoundsMax - BoundsMin).GetMax());
    const float FirstDistanceCm = SizeCm / (.20f * ReferenceTanHalfFov);

    auto* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Office glass fixture world"), World)) return false;
    ON_SCOPE_EXIT { World->DestroyWorld(false); };
    auto* Owner = World->SpawnActor<AActor>();
    auto* Lod = World->GetSubsystem<UFrontRoomsOfficeKitLodSubsystem>();
    if (!Owner || !Lod) return false;
    auto* Source = NewObject<UStaticMeshComponent>(Owner);
    Owner->AddInstanceComponent(Source);
    Owner->SetRootComponent(Source);
    Source->SetStaticMesh(Mesh);
    Source->RegisterComponent();
    TArray<TObjectPtr<UStaticMeshComponent>> Draws;
    Lod->Track(*Source, *Authored, Draws);
    if (!TestTrue(TEXT("Both authored visual siblings are represented"), Draws.Num() == 2)) return false;

    const FVector Centre = (BoundsMin + BoundsMax) * .5;
    Lod->UpdateForView(Centre + FVector(FirstDistanceCm - 1.f, 0., 0.), ReferenceTanHalfFov, 1.f, .5f);
    Lod->UpdateForView(Centre + FVector(FirstDistanceCm + 1.f, 0., 0.), ReferenceTanHalfFov, 1.f, .25f);
    TestTrue(TEXT("The actual glass kit transitions with both sibling draws visible"), Draws[0]->IsVisible() && Draws[1]->IsVisible());
    int32 GlassSlots = 0;
    for (int32 DrawIndex = 0; DrawIndex < Draws.Num(); ++DrawIndex)
    {
        auto* Draw = Draws[DrawIndex].Get();
        const auto& Slots = Draw->GetStaticMesh()->GetStaticMaterials();
        for (int32 SlotIndex = 0; SlotIndex < Slots.Num(); ++SlotIndex)
        {
            if (Slots[SlotIndex].MaterialInterface.Get() != Glass) continue;
            ++GlassSlots;
            auto* Mid = Cast<UMaterialInstanceDynamic>(Draw->GetMaterial(SlotIndex));
            float Progress = -1.f, Incoming = -1.f;
            TestTrue(TEXT("The live vending glass slot binds its authored translucency and source-signed fade midpoint"),
                Mid && Mid->Parent == Fade && Mid->GetScalarParameterValue(FMaterialParameterInfo(FadeProgress), Progress) &&
                Mid->GetScalarParameterValue(FMaterialParameterInfo(FadeIncoming), Incoming) &&
                Progress == .5f && Incoming == static_cast<float>(DrawIndex));
        }
    }
    return TestTrue(TEXT("At least one real Office LOD sibling uses the original Prop_Glass"), GlassSlots > 0);
}
#endif
