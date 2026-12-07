#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsAlarmZoneCardArt.h"
#include "FrontRoomsCampaign.h"
#include "FrontRoomsPhoneText.h"
#include "FrontRoomsStationAnnunciatorArt.h"
#include "FrontRoomsStationKeyPlateArt.h"
#include "FrontRoomsViewportAudit.h"
#include "FrontRoomsWaitingPrintArt.h"
#include "Containers/ArrayView.h"
#include "Algo/Find.h"
#include "Components/LocalLightComponent.h"
#include "Components/SpotLightComponent.h"
#include "Components/StaticMeshComponent.h"
#include "Dom/JsonObject.h"
#include "Engine/Engine.h"
#include "Engine/StaticMesh.h"
#include "Engine/Texture.h"
#include "Materials/MaterialInterface.h"
#include "SceneView.h"
#include "SceneViewExtension.h"
#include "Misc/FileHelper.h"
#include "Serialization/JsonSerializer.h"
#include "Engine/World.h"
#include "GameFramework/PlayerController.h"

namespace
{
    class FTitleAuditView final : public FSceneViewExtensionBase
    {
    public:
        FTitleAuditView(const FAutoRegister& Register, const FRenderTarget* InTarget)
            : FSceneViewExtensionBase(Register), Target(InTarget) {}

        void SetupViewFamily(FSceneViewFamily&) override {}
        void BeginRenderViewFamily(FSceneViewFamily&) override {}
        void SetupView(FSceneViewFamily& Family, FSceneView& View) override
        {
            if (Family.RenderTarget != Target || View.bIsSceneCapture) return;
            const auto& Projection = View.ViewMatrices.GetProjectionMatrix();
            if (Projection.M[0][0] <= 0. || Projection.M[1][1] <= 0.) return;
            Frame = GFrameCounter;
            Eye = View.ViewMatrices.GetViewOrigin();
            Facing = View.ViewRotation;
            HorizontalFov = FMath::RadiansToDegrees(2. * FMath::Atan(1. / Projection.M[0][0]));
            VerticalFov = FMath::RadiansToDegrees(2. * FMath::Atan(1. / Projection.M[1][1]));
            ExposureBias = View.FinalPostProcessSettings.AutoExposureBias;
            LastEyeAdaptation = View.GetLastEyeAdaptationExposure();
        }

        const FRenderTarget* Target;
        uint64 Frame = 0;
        FVector Eye = FVector::ZeroVector;
        FRotator Facing = FRotator::ZeroRotator;
        double HorizontalFov = 0., VerticalFov = 0.;
        float ExposureBias = 0.f, LastEyeAdaptation = 0.f;
    };

    TArray<TSharedPtr<FJsonValue>> SourceVector(FVector Vector, double Denominator)
    {
        return {MakeShared<FJsonValueNumber>(Vector.Y / Denominator),
            MakeShared<FJsonValueNumber>(Vector.Z / Denominator), MakeShared<FJsonValueNumber>(Vector.X / Denominator)};
    }
}

class FFrontRoomsTitleAuditFrameRun final : public IAutomationLatentCommand
{
public:
    explicit FFrontRoomsTitleAuditFrameRun(FAutomationTestBase& InTest) : Test(InTest),
        Deadline(FPlatformTime::Seconds() + 120.)
    {
        FString Families = TEXT("Lobby,Office,Run,RunTail,Waiting");
        FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditTitleFamilies="), Families);
        Families.ParseIntoArray(Wanted, TEXT(","), true);
        bAuditWaitingKeyPlate = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsAuditWaitingKeyPlate"));
        bAuditWaitingAnnunciator = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsAuditWaitingAnnunciator"));
        bAuditWaitingFlatPrints = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsAuditWaitingFlatPrints"));
        if ((bAuditWaitingKeyPlate || bAuditWaitingAnnunciator || bAuditWaitingFlatPrints) &&
            (!Audit.IsEnabled() || !Wanted.Contains(TEXT("Waiting"))))
        {
            Test.AddError(TEXT("The Waiting print audit requires FrontRoomsAuditFrames and the Waiting title family."));
            Wanted.Reset();
            return;
        }
        bAuditRunAlarmZoneCard = FParse::Param(FCommandLine::Get(), TEXT("FrontRoomsAuditRunAlarmZoneCard"));
        if (bAuditRunAlarmZoneCard && (!Audit.IsEnabled() || !Wanted.Contains(TEXT("Run"))))
        {
            Test.AddError(TEXT("The Run alarm card audit requires FrontRoomsAuditFrames and the Run title family."));
            Wanted.Reset();
            return;
        }
        bMatchDistances = FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditTitleMetres="), TargetMetres);
        if (bMatchDistances)
        {
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditTitleLobbySequence="), LobbySequence);
            FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsAuditFrames="), FrameDirectory);
            Callback = FScreenshotRequest::OnScreenshotRequestProcessed().AddRaw(this, &FFrontRoomsTitleAuditFrameRun::Record);
        }
    }

    ~FFrontRoomsTitleAuditFrameRun() override
    {
        if (Callback.IsValid()) FScreenshotRequest::OnScreenshotRequestProcessed().Remove(Callback);
    }

    bool Update() override
    {
        if (!Audit.IsEnabled() || Wanted.IsEmpty()) return true;
        if (FPlatformTime::Seconds() >= Deadline)
        {
            Test.AddError(FString::Printf(TEXT("Actual title stream did not present these requested families: %s"),
                *FString::Join(Wanted, TEXT(", "))));
            return true;
        }

        const auto* Viewport = GEngine ? GEngine->GameViewport.Get() : nullptr;
        const auto* World = Viewport ? Viewport->GetWorld() : nullptr;
        const auto* Player = World ? World->GetFirstPlayerController() : nullptr;
        const auto* Mode = World ? World->GetAuthGameMode<AFrontRoomsCampaignMode>() : nullptr;
        const auto* Camera = Player ? Cast<AFrontRoomsTitleCamera>(Player->GetViewTarget()) : nullptr;
        if (!Viewport || !Mode || !Mode->IsAtTitle() || !Camera || Camera->GetCurtainOpacity() > .01f)
            return false;

        if (bMatchDistances && !Rendered && Viewport->Viewport)
        {
            if (TargetMetres < 2.5f || TargetMetres > 7.38f || LobbySequence < 0 || LobbySequence > 1)
            {
                Test.AddError(TEXT("Title audit poses require 2.50 to 7.38 metres and Lobby sequence 0 or 1."));
                return true;
            }
            Rendered = FSceneViewExtensions::NewExtension<FTitleAuditView>(Viewport->Viewport);
        }
        const auto& Stream = Camera->Stream;
        const auto& Slots = Stream.Rooms();
        for (const auto& Slot : Slots)
        {
            if (Slot.sequence != Stream.CurrentRoom()) continue;
            const TCHAR* Family = Name(Slot.family);
            if (!Family || !Wanted.Contains(Family)) return false;
            const float Progress = Stream.Camera() - Slot.start;
            if (Progress < 2.50f || Progress > 7.50f) return false;
            if (Slot.family == frontrooms::migration::TitleFamily::Level0 && Camera->GetLogoOpacity() < .95f) return false;

            const int32 Seed = FCString::Atoi(World->URL.GetOption(TEXT("Seed="), TEXT("0")));
            if (Seed == 0)
            {
                Test.AddError(TEXT("The title visual audit expects a fixed ?Seed= in the actual map URL."));
                return true;
            }
            const FString Shot = FString(TEXT("title-")) + Family;
            if (bMatchDistances)
            {
                const bool bLobby = Slot.family == frontrooms::migration::TitleFamily::Level0;
                if (bLobby && Slot.sequence != LobbySequence) return false;
                const float Target = bLobby && LobbySequence == 0 ? FMath::Max(TargetMetres, 6.25f) : TargetMetres;
                if (Progress < Target || !Rendered) return false;
                if (Progress > Target + .12f)
                {
                    Test.AddError(FString::Printf(TEXT("Title pose for %s passed the %.2f m window at %.3f m."), Family, Target, Progress));
                    return true;
                }
                if (PendingShot.IsEmpty())
                {
                    PendingShot = Shot;
                    PendingCamera = Camera;
                    PendingSequence = Slot.sequence;
                    RequestedMetres = Target;
                }
            }
            if (!Audit.Ready(Test, *Viewport, *Shot, Seed, bMatchDistances ? 0 : 2)) return false;
            if (Slot.family == frontrooms::migration::TitleFamily::Waiting)
            {
                const FString Language = FrontRoomsPhoneText::Language();
                if (bAuditWaitingKeyPlate)
                    VerifyVignettePrint(*Camera, Slot.sequence, TEXT("Kit_KeySwitchPlate"), FrontRoomsStationKeyPlateArt::SlotName,
                        FrontRoomsStationKeyPlateArt::EnglishMaterialPath, FrontRoomsStationKeyPlateArt::MaterialPath(Language),
                        FrontRoomsStationKeyPlateArt::TexturePath(Language), 3, TEXT("Waiting night post:"));
                if (bAuditWaitingAnnunciator)
                    VerifyVignettePrint(*Camera, Slot.sequence, TEXT("Kit_FireAnnunciator"), FrontRoomsStationAnnunciatorArt::SlotName,
                        FrontRoomsStationAnnunciatorArt::EnglishMaterialPath, FrontRoomsStationAnnunciatorArt::MaterialPath(Language),
                        FrontRoomsStationAnnunciatorArt::TexturePath(Language), 2, TEXT("Waiting annunciator:"));
                if (bAuditWaitingFlatPrints)
                {
                    using namespace FrontRoomsWaitingPrintArt;
                    const FSoftObjectPath NormalAndMask[] = {
                        NoSmoking::TexturePath(Language, 1), NoSmoking::TexturePath(Language, 2)
                    };
                    VerifyVignettePrint(*Camera, Slot.sequence, TEXT("Kit_SignNoSmoking"), NoSmoking::SlotName,
                        NoSmoking::EnglishMaterialPath, NoSmoking::MaterialPath(Language),
                        NoSmoking::TexturePath(Language, 0), 3, TEXT("Waiting No Smoking:"), 0, NormalAndMask);
                    const FSoftObjectPath MacroWear(TEXT("/Game/FrontRooms/UnityImported/Textures/MacroWear_M.MacroWear_M"));
                    VerifyVignettePrint(*Camera, Slot.sequence, TEXT("Kit_MagazineRack"), Magazine::SlotName,
                        Magazine::EnglishMaterialPath, Magazine::MaterialPath(Language),
                        Magazine::TexturePath(Language, 0), 3, TEXT("Waiting magazine:"), 1, {}, MacroWear);
                }
            }
            if (Slot.family == frontrooms::migration::TitleFamily::Run && bAuditRunAlarmZoneCard)
            {
                using namespace FrontRoomsAlarmZoneCardArt;
                const FString Language = FrontRoomsPhoneText::Language();
                const FSoftObjectPath Glow[] = {TexturePath(Language, 1)};
                VerifyVignettePrint(*Camera, Slot.sequence, TEXT("Kit_AlarmZoneCard"), SlotName, EnglishMaterialPath,
                    MaterialPath(Language), TexturePath(Language, 0), 3, TEXT("Run ALARM ZONE:"), 1, Glow,
                    {}, frontrooms::migration::TitleFamily::Run);
            }
            if (bMatchDistances && !bRecorded)
                Test.AddError(FString::Printf(TEXT("The completed title screenshot %s has no same-frame view record."), *Shot));
            PendingShot.Reset();
            bRecorded = false;
            Wanted.Remove(Family);
            break;
        }
        return Wanted.IsEmpty();
    }

private:
    static const TCHAR* Name(frontrooms::migration::TitleFamily Kind)
    {
        using frontrooms::migration::TitleFamily;
        switch (Kind)
        {
        case TitleFamily::Level0: return TEXT("Lobby");
        case TitleFamily::Office: return TEXT("Office");
        case TitleFamily::Run: return TEXT("Run");
        case TitleFamily::RunTail: return TEXT("RunTail");
        case TitleFamily::Waiting: return TEXT("Waiting");
        case TitleFamily::Low: return TEXT("Low");
        case TitleFamily::Computer: return TEXT("Computer");
        case TitleFamily::Files: return TEXT("Files");
        case TitleFamily::Training: return TEXT("Training");
        case TitleFamily::Dock: return TEXT("Dock");
        case TitleFamily::Pool: return TEXT("Pool");
        case TitleFamily::DarkPool: return TEXT("DarkPool");
        case TitleFamily::Club: return TEXT("Club");
        }
        return nullptr;
    }

    void VerifyVignettePrint(const AFrontRoomsTitleCamera& Camera, int32 Sequence, const TCHAR* Kit, FName PrintSlot,
        const TCHAR* EnglishMaterialPath, const FSoftObjectPath& ExpectedMaterial, const FSoftObjectPath& ExpectedTexture,
        int32 PrintedLods, const TCHAR* EvidenceLabel, int32 ExactSlot = INDEX_NONE,
        TConstArrayView<FSoftObjectPath> ExtraSources = {}, const FSoftObjectPath& SharedTexture = {},
        frontrooms::migration::TitleFamily RoomFamily = frontrooms::migration::TitleFamily::Waiting)
    {
        const auto* Room = Algo::FindByPredicate(Camera.Rooms, [Sequence](const auto& Item) { return Item.Sequence == Sequence; });
        const auto* Root = Room ? Room->Root.Get() : nullptr;
        const TCHAR* FamilyName = Name(RoomFamily);
        if (!Test.TestTrue(FString::Printf(TEXT("The active %s room has its attached authored vignette"), FamilyName),
            Root && Root->IsRegistered() && Room->Family == RoomFamily && Room->Art.bHasVignette)) return;

        const FString Language = FrontRoomsPhoneText::Language();
        const FSoftObjectPath EnglishMaterial(EnglishMaterialPath);
        int32 VisibleLods = 0;
        bool bVisiblePrint = false;
        for (int32 Lod = 0; Lod < 3; ++Lod)
        {
            const FString Name = FString::Printf(TEXT("%s_%s_LOD%d"), Kit, Kit, Lod);
            const FString MeshPath = FString::Printf(TEXT("/Game/FrontRooms/UnityImported/Props/%s/%s.%s"), Kit, *Name, *Name);
            const auto* Entry = Algo::FindByPredicate(Room->Art.Parts, [&MeshPath](const auto& Item)
            {
                const auto* Part = Cast<UStaticMeshComponent>(Item.Get());
                const UStaticMesh* Mesh = Part ? Part->GetStaticMesh().Get() : nullptr;
                return Mesh && Mesh->GetPathName() == MeshPath;
            });
            const auto* Part = Entry ? Cast<UStaticMeshComponent>(Entry->Get()) : nullptr;
            if (!Test.TestTrue(FString::Printf(TEXT("%s LOD%d is the authored mesh attached to the %s room"), Kit, Lod, FamilyName),
                Part && Part->GetOwner() == &Camera && Part->IsRegistered() && Part->IsAttachedTo(Root))) continue;
            const bool bVisible = Part->ShouldRender();
            VisibleLods += bVisible;

            const int32 Slot = Part->GetMaterialIndex(PrintSlot);
            if (Lod >= PrintedLods)
            {
                Test.TestEqual(FString::Printf(TEXT("%s LOD%d keeps the authored omission of a print slot"), Kit, Lod),
                    Slot, INDEX_NONE);
                continue;
            }
            if (ExactSlot != INDEX_NONE)
                Test.TestEqual(FString::Printf(TEXT("%s LOD%d uses the authored print slot index"), Kit, Lod), Slot, ExactSlot);
            const auto& StockSlots = Part->GetStaticMesh()->GetStaticMaterials();
            const auto* Stock = StockSlots.IsValidIndex(Slot) ? StockSlots[Slot].MaterialInterface.Get() : nullptr;
            Test.TestTrue(FString::Printf(TEXT("%s LOD%d retains the stock English source slot"), Kit, Lod),
                Stock && FSoftObjectPath(Stock) == EnglishMaterial);

            const auto* Material = Part->GetMaterial(Slot);
            const FString Actual = Material ? Material->GetPathName() : FString(TEXT("<none>"));
            if (!Test.TestEqual(FString::Printf(TEXT("%s LOD%d uses the selected native material"), Kit, Lod),
                Actual, ExpectedMaterial.ToString())) continue;
            TArray<UTexture*> Textures;
            Material->GetUsedTextures(Textures);
            const bool bUsesSource = Textures.ContainsByPredicate([&ExpectedTexture](const UTexture* Texture)
            {
                return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == ExpectedTexture;
            });
            Test.TestTrue(FString::Printf(TEXT("%s LOD%d uses the selected original non-streamed texture %s"), Kit, Lod,
                *ExpectedTexture.ToString()), bUsesSource);
            for (const FSoftObjectPath& ExtraSource : ExtraSources)
                Test.TestTrue(FString::Printf(TEXT("%s LOD%d samples the original non-streamed texture %s"), Kit, Lod,
                    *ExtraSource.ToString()), Textures.ContainsByPredicate([&](const UTexture* Texture) {
                        return Texture && Texture->NeverStream && FSoftObjectPath(Texture) == ExtraSource;
                    }));
            if (SharedTexture.IsValid())
                Test.TestTrue(FString::Printf(TEXT("%s LOD%d retains the shared stock texture %s"), Kit, Lod,
                    *SharedTexture.ToString()), Textures.ContainsByPredicate([&](const UTexture* Texture) {
                        return Texture && FSoftObjectPath(Texture) == SharedTexture;
                    }));
            bVisiblePrint |= bVisible;
            Test.AddInfo(FString::Printf(TEXT("%s room %d, LOD%d, locale %s, material %s, renderable %d."),
                EvidenceLabel, Sequence, Lod, *Language, *Actual, bVisible ? 1 : 0));
        }
        Test.TestEqual(FString::Printf(TEXT("The current %s room draws one %s LOD"), FamilyName, Kit), VisibleLods, 1);
        Test.TestTrue(FString::Printf(TEXT("The audited %s view draws a %s LOD that has its original label"), FamilyName, Kit),
            bVisiblePrint);
    }

    void Record()
    {
        const auto* Camera = PendingCamera.Get();
        if (!Camera || PendingShot.IsEmpty() || !Rendered || Rendered->Frame != GFrameCounter) return;
        const auto& Stream = Camera->Stream;
        const auto* Slot = Algo::FindByPredicate(Stream.Rooms(), [this](const auto& Room) { return Room.sequence == PendingSequence; });
        const auto* Room = Algo::FindByPredicate(Camera->Rooms, [this](const auto& Item) { return Item.Sequence == PendingSequence; });
        const auto* Root = Room ? Room->Root.Get() : nullptr;
        if (!Slot || !Root) return;
        const FTransform Transform = Root->GetComponentTransform();
        const double Progress = Transform.InverseTransformPosition(Rendered->Eye).X / 100.;
        if (Progress < RequestedMetres - .02 || Progress > RequestedMetres + .12) return;

        const auto Json = MakeShared<FJsonObject>();
        Json->SetNumberField(TEXT("sequence"), PendingSequence);
        Json->SetNumberField(TEXT("targetMetres"), RequestedMetres);
        Json->SetNumberField(TEXT("progressMetres"), Progress);
        Json->SetNumberField(TEXT("frame"), static_cast<double>(Rendered->Frame));
        Json->SetStringField(TEXT("file"), PendingShot + TEXT(".png"));
        Json->SetArrayField(TEXT("eyeRoomMetres"), SourceVector(Transform.InverseTransformPosition(Rendered->Eye), 100.));
        const auto Basis = FRotationMatrix(Rendered->Facing);
        Json->SetArrayField(TEXT("forwardRoom"), SourceVector(Transform.InverseTransformVectorNoScale(Basis.GetUnitAxis(EAxis::X)), 1.));
        Json->SetArrayField(TEXT("upRoom"), SourceVector(Transform.InverseTransformVectorNoScale(Basis.GetUnitAxis(EAxis::Z)), 1.));
        Json->SetNumberField(TEXT("projectionVerticalFov"), Rendered->VerticalFov);
        Json->SetNumberField(TEXT("projectionHorizontalFov"), Rendered->HorizontalFov);
        Json->SetNumberField(TEXT("configuredExposureBiasEV"), Rendered->ExposureBias);
        Json->SetNumberField(TEXT("lastNativeEyeAdaptation"), Rendered->LastEyeAdaptation);
        Json->SetNumberField(TEXT("curtain"), Camera->GetCurtainOpacity());
        Json->SetNumberField(TEXT("logo"), Camera->GetLogoOpacity());
        Json->SetNumberField(TEXT("portalGain"), Room->LampPortalGain);

        int32 Active = 0;
        TArray<TSharedPtr<FJsonValue>> Lights;
        TSet<const ULocalLightComponent*> Seen;
        const auto Collect = [&](const auto& Sequence, const ULocalLightComponent* Light, const TCHAR* Binding)
        {
            if (!Light || Seen.Contains(Light)) return;
            Seen.Add(Light);
            const FVector At = Transform.InverseTransformPosition(Light->GetComponentLocation());
            if (At.X < 0. || At.X >= frontrooms::migration::TitleStream::Length * 100.) return;

            const auto Item = MakeShared<FJsonObject>();
            Item->SetNumberField(TEXT("ownerSequence"), Sequence);
            Item->SetStringField(TEXT("binding"), Binding);
            Item->SetStringField(TEXT("name"), Light->GetName());
            Item->SetArrayField(TEXT("positionRoomMetres"), SourceVector(At, 100.));
            Item->SetArrayField(TEXT("directionRoom"), SourceVector(Transform.InverseTransformVectorNoScale(Light->GetForwardVector()), 1.));
            Item->SetNumberField(TEXT("intensity"), Light->Intensity);
            Item->SetNumberField(TEXT("intensityUnit"), static_cast<int32>(Light->GetLightUnits()));
            Item->SetNumberField(TEXT("rangeMetres"), Light->AttenuationRadius / 100.);
            if (const auto* Spot = Cast<USpotLightComponent>(Light))
            {
                Item->SetNumberField(TEXT("innerSpotDegrees"), Spot->InnerConeAngle * 2.f);
                Item->SetNumberField(TEXT("outerSpotDegrees"), Spot->OuterConeAngle * 2.f);
            }
            const FLinearColor Color = Light->GetLightColor();
            Item->SetArrayField(TEXT("linearRgb"), {MakeShared<FJsonValueNumber>(Color.R),
                MakeShared<FJsonValueNumber>(Color.G), MakeShared<FJsonValueNumber>(Color.B)});
            Item->SetBoolField(TEXT("castShadows"), Light->CastShadows);
            const bool bActive = Light->IsVisible() && Light->Intensity > .0001f;
            Item->SetBoolField(TEXT("active"), bActive);
            Active += bActive;
            Lights.Add(MakeShared<FJsonValueObject>(Item));
        };
        for (const auto& Owner : Camera->Rooms)
        {
            for (const auto& Light : Owner.Lights) Collect(Owner.Sequence, Light.Get(), TEXT("slot"));
            for (const auto& Light : Owner.Art.Lights) Collect(Owner.Sequence, Light.Get(), TEXT("authored"));
        }
        Json->SetNumberField(TEXT("activeEmittersInSlice"), Active);
        Json->SetArrayField(TEXT("emittersInSlice"), Lights);
        FString Text;
        const auto Writer = TJsonWriterFactory<>::Create(&Text);
        if (!FJsonSerializer::Serialize(Json, Writer)) return;
        const FString Path = FrameDirectory / (PendingShot + TEXT(".json"));
        bRecorded = FFileHelper::SaveStringToFile(Text + TEXT("\n"), *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
    }

    TSharedPtr<FTitleAuditView> Rendered;
    FDelegateHandle Callback;
    TWeakObjectPtr<const AFrontRoomsTitleCamera> PendingCamera;
    FString FrameDirectory, PendingShot;
    int32 LobbySequence = 1, PendingSequence = INDEX_NONE;
    float TargetMetres = 5.f, RequestedMetres = 5.f;
    bool bMatchDistances = false, bRecorded = false, bAuditWaitingKeyPlate = false, bAuditWaitingAnnunciator = false;
    bool bAuditWaitingFlatPrints = false, bAuditRunAlarmZoneCard = false;
    FAutomationTestBase& Test;
    FrontRoomsViewportAudit::FFrame Audit;
    double Deadline;
    TArray<FString> Wanted;
};

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsTitleAuditFrameTest, "FrontRooms.Visual.Play.TitleSequence",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::ProductFilter)

bool FFrontRoomsTitleAuditFrameTest::RunTest(const FString&)
{
    ADD_LATENT_AUTOMATION_COMMAND(FFrontRoomsTitleAuditFrameRun(*this));
    return true;
}

#endif

