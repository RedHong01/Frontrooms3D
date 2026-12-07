#if WITH_DEV_AUTOMATION_TESTS

#include "FrontRoomsLandingPlacardAtlas.h"

#include "Dom/JsonObject.h"
#include "DynamicRHI.h"
#include "Engine/Engine.h"
#include "Engine/Texture2D.h"
#include "Engine/TextureRenderTarget2D.h"
#include "Engine/World.h"
#include "GameFramework/Actor.h"
#include "GlobalShader.h"
#include "HAL/FileManager.h"
#include "Math/Float16Color.h"
#include "Misc/AutomationTest.h"
#include "Misc/CommandLine.h"
#include "Misc/FileHelper.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "RenderGraphBuilder.h"
#include "RenderGraphUtils.h"
#include "RenderingThread.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"
#include "TextureResource.h"
#include "UObject/SoftObjectPath.h"
#include "UObject/StrongObjectPtr.h"

#if PLATFORM_WINDOWS
#include "Windows/AllowWindowsPlatformTypes.h"
#include <d3d12.h>
#include "Windows/HideWindowsPlatformTypes.h"
#endif

namespace
{
    struct FPixelExpectation
    {
        const TCHAR* Kind;
        int32 Mip;
        int32 SourceMip;
        FIntPoint At;
        FIntPoint SourceAt;
        FColor Png;
        const TCHAR* SourceObject;
    };

    struct FCase
    {
        const TCHAR* Language;
        const TCHAR* Level;
        const TCHAR* Kind;
        const TCHAR* Entry;
        const TCHAR* BaseObject;
        bool bSRGB;
        TConstArrayView<FPixelExpectation> Samples;
    };

    // Generated from pinned original PNGs. Atlas and sample coordinates are all measured from the top-left.
    const FPixelExpectation Case0[] = {
        { TEXT("atlas"), 0, 0, {1877,1701}, {981,677}, FColor(199,15,46), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/zh_Hans/Surfaces/Textures/Prop_EvacPlan_A_Landing_patch0.Prop_EvacPlan_A_Landing_patch0") },
        { TEXT("atlas"), 0, 0, {317,1557}, {189,533}, FColor(244,242,233), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/zh_Hans/Surfaces/Textures/Prop_EvacPlan_A_Landing_patch0.Prop_EvacPlan_A_Landing_patch0") },
        { TEXT("untouched"), 0, 0, {9,9}, {9,9}, FColor(244,241,232), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Landing.Prop_EvacPlan_A_Landing") },
        { TEXT("tail"), 6, 0, {29,3}, {29,3}, FColor(244,241,232), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/zh_Hans/Surfaces/Textures/Prop_EvacPlan_A_Landing_patchtail.Prop_EvacPlan_A_Landing_patchtail") },
    };
    const FPixelExpectation Case1[] = {
        { TEXT("atlas"), 0, 0, {2605,821}, {109,181}, FColor(0,0,0), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/zh_Hans/Surfaces/Textures/Prop_EvacPlan_Locked_E_patch1.Prop_EvacPlan_Locked_E_patch1") },
        { TEXT("atlas"), 0, 0, {2485,813}, {373,173}, FColor(255,255,255), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/zh_Hans/Surfaces/Textures/Prop_EvacPlan_Locked_E_patch0.Prop_EvacPlan_Locked_E_patch0") },
        { TEXT("untouched"), 0, 0, {1041,501}, {1041,501}, FColor(255,255,255), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_Locked_E.Prop_EvacPlan_Locked_E") },
        { TEXT("tail"), 5, 0, {76,35}, {76,35}, FColor(220,220,220), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/zh_Hans/Surfaces/Textures/Prop_EvacPlan_Locked_E_patchtail.Prop_EvacPlan_Locked_E_patchtail") },
    };
    const FPixelExpectation Case2[] = {
        { TEXT("atlas"), 0, 0, {1877,1709}, {1109,685}, FColor(199,15,46), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/de/Surfaces/Textures/Prop_EvacPlan_A_Landing_patch0.Prop_EvacPlan_A_Landing_patch0") },
        { TEXT("atlas"), 0, 0, {2477,1797}, {173,773}, FColor(244,242,232), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/de/Surfaces/Textures/Prop_EvacPlan_A_Landing_patch0.Prop_EvacPlan_A_Landing_patch0") },
        { TEXT("untouched"), 0, 0, {9,9}, {9,9}, FColor(244,241,232), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Landing.Prop_EvacPlan_A_Landing") },
        { TEXT("tail"), 6, 0, {34,26}, {34,26}, FColor(217,150,148), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/de/Surfaces/Textures/Prop_EvacPlan_A_Landing_patchtail.Prop_EvacPlan_A_Landing_patchtail") },
    };
    const FPixelExpectation Case3[] = {
        { TEXT("atlas"), 0, 0, {2629,829}, {133,189}, FColor(255,255,255), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/de/Surfaces/Textures/Prop_EvacPlan_Locked_E_patch1.Prop_EvacPlan_Locked_E_patch1") },
        { TEXT("untouched"), 0, 0, {1041,501}, {1041,501}, FColor(255,255,255), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_Locked_E.Prop_EvacPlan_Locked_E") },
        { TEXT("tail"), 5, 0, {83,26}, {83,26}, FColor(155,155,155), TEXT("/Game/FrontRooms/UnityImported/Textures/WorldText/de/Surfaces/Textures/Prop_EvacPlan_Locked_E_patchtail.Prop_EvacPlan_Locked_E_patchtail") },
    };
    const FCase Cases[] = {
        { TEXT("zh-Hans"), TEXT("B2"), TEXT("print"), TEXT("Surfaces/Textures/Prop_EvacPlan_A_Landing"), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Landing.Prop_EvacPlan_A_Landing"), true, Case0 },
        { TEXT("zh-Hans"), TEXT("B2"), TEXT("glow"), TEXT("Surfaces/Textures/Prop_EvacPlan_Locked_E"), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_Locked_E.Prop_EvacPlan_Locked_E"), false, Case1 },
        { TEXT("de"), TEXT("B10+"), TEXT("print"), TEXT("Surfaces/Textures/Prop_EvacPlan_A_Landing"), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_A_Landing.Prop_EvacPlan_A_Landing"), true, Case2 },
        { TEXT("de"), TEXT("B10+"), TEXT("glow"), TEXT("Surfaces/Textures/Prop_EvacPlan_Locked_E"), TEXT("/Game/FrontRooms/UnityImported/Textures/Prop_EvacPlan_Locked_E.Prop_EvacPlan_Locked_E"), false, Case3 },
    };


    struct FRead
    {
        UTexture2D* Texture;
        FIntPoint Pixel;
        int32 Mip;
    };

    struct FDiagnostics
    {
        int32 PlatformDxgi = INDEX_NONE;
        int32 ResourceDxgi = INDEX_NONE;
        int32 Mips = 0;
        FIntPoint Size = FIntPoint::ZeroValue;
        FString Format;
        bool bSRGB = false;
    };

    TArray<TSharedPtr<FJsonValue>> Pair(FIntPoint Point)
    {
        return {MakeShared<FJsonValueNumber>(Point.X), MakeShared<FJsonValueNumber>(Point.Y)};
    }

    TArray<TSharedPtr<FJsonValue>> RgbBytes(FColor Color)
    {
        return {MakeShared<FJsonValueNumber>(Color.R), MakeShared<FJsonValueNumber>(Color.G), MakeShared<FJsonValueNumber>(Color.B)};
    }

    TArray<TSharedPtr<FJsonValue>> RGBHalf(const FFloat16Color& Half)
    {
        const FLinearColor Light = Half.GetFloats();
        return {MakeShared<FJsonValueNumber>(Light.R), MakeShared<FJsonValueNumber>(Light.G), MakeShared<FJsonValueNumber>(Light.B)};
    }

    int32 MaxGap(FColor A, FColor B)
    {
        return FMath::Max3(FMath::Abs(int32(A.R) - B.R), FMath::Abs(int32(A.G) - B.G), FMath::Abs(int32(A.B) - B.B));
    }

    FRHITexture* ResolveRHI(const UTexture2D* Texture)
    {
        const FTextureResource* Resource = Texture ? Texture->GetResource() : nullptr;
        return Resource ? Resource->GetTexture2DRHI() : nullptr;
    }

    void SaveJson(const FString& Path, const TSharedRef<FJsonObject>& Root)
    {
        FString Text;
        const auto Writer = TJsonWriterFactory<>::Create(&Text);
        if (FJsonSerializer::Serialize(Root, Writer))
        {
            IFileManager::Get().MakeDirectory(*FPaths::GetPath(Path), true);
            FFileHelper::SaveStringToFile(Text, *Path, FFileHelper::EEncodingOptions::ForceUTF8WithoutBOM);
        }
    }

    void Admission(const FCase& Case, const FJsonObject& Plans, TArray<FString>& Sources)
    {
        const TSharedPtr<FJsonObject>* Locales = nullptr;
        const TSharedPtr<FJsonObject>* Language = nullptr;
        const TSharedPtr<FJsonObject>* Plan = nullptr;
        const TArray<TSharedPtr<FJsonValue>>* Atlases = nullptr;
        Sources.Add(Case.BaseObject);
        if (Plans.TryGetObjectField(TEXT("locales"), Locales) &&
            (*Locales)->TryGetObjectField(Case.Language, Language) &&
            (*Language)->TryGetObjectField(Case.Entry, Plan) &&
            (*Plan)->TryGetArrayField(TEXT("atlasObjects"), Atlases))
        {
            for (const auto& Object : *Atlases)
            {
                FString Texture;
                if (Object->TryGetString(Texture)) Sources.AddUnique(Texture);
            }
            FString Tail;
            if ((*Plan)->TryGetStringField(TEXT("tailObject"), Tail)) Sources.AddUnique(Tail);
        }
    }

    TArray<TSharedPtr<FJsonValue>> Describe(const TArray<FString>& Names, const TArray<UTexture2D*>& Textures)
    {
        check(Names.Num() == Textures.Num());
        TArray<FDiagnostics> Captures;
        Captures.SetNum(Names.Num());
        ENQUEUE_RENDER_COMMAND(FrontRoomsLandingAtlasAdmission)(
            [&Textures, &Captures](FRHICommandListImmediate&)
            {
                for (int32 Index = 0; Index < Textures.Num(); ++Index)
                {
                    auto* Texture = ResolveRHI(Textures[Index]);
                    if (!Texture) continue;
                    FDiagnostics& C = Captures[Index];
                    const auto& Desc = Texture->GetDesc();
                    C.Format = GPixelFormats[Desc.Format].Name;
                    C.PlatformDxgi = GPixelFormats[Desc.Format].PlatformFormat;
                    C.Size = Desc.Extent;
                    C.Mips = Desc.NumMips;
                    C.bSRGB = EnumHasAnyFlags(Desc.Flags, TexCreate_SRGB);
#if PLATFORM_WINDOWS
                    if (auto* Native = static_cast<ID3D12Resource*>(Texture->GetNativeResource()))
                        C.ResourceDxgi = static_cast<int32>(Native->GetDesc().Format);
#endif
                }
            });
        FlushRenderingCommands();

        TArray<TSharedPtr<FJsonValue>> Output;
        for (int32 Index = 0; Index < Names.Num(); ++Index)
        {
            const FDiagnostics& C = Captures[Index];
            const UTexture2D* Image = Textures[Index];
            auto Item = MakeShared<FJsonObject>();
            Item->SetStringField(TEXT("object"), Names[Index]);
            Item->SetBoolField(TEXT("loaded"), Image != nullptr);
            Item->SetStringField(TEXT("rhiFormat"), C.Format);
            Item->SetNumberField(TEXT("rhiPlatformDxgi"), C.PlatformDxgi);
            Item->SetNumberField(TEXT("resourceDxgi"), C.ResourceDxgi);
            Item->SetNumberField(TEXT("resourceMips"), C.Mips);
            Item->SetArrayField(TEXT("resourceSize"), Pair(C.Size));
            Item->SetBoolField(TEXT("resourceSRGB"), C.bSRGB);
            if (Image)
            {
                Item->SetArrayField(TEXT("assetSize"), Pair(FIntPoint(Image->GetSizeX(), Image->GetSizeY())));
                Item->SetNumberField(TEXT("packageMips"), Image->GetNumMips());
                Item->SetBoolField(TEXT("assetSRGB"), Image->SRGB);
                Item->SetBoolField(TEXT("virtualTexture"), Image->IsCurrentlyVirtualTextured());
                Item->SetNumberField(TEXT("compressionSettings"), static_cast<int32>(Image->CompressionSettings));
            }
            Output.Add(MakeShared<FJsonValueObject>(Item));
        }
        return Output;
    }

    bool Capture(const TArray<FRead>& Reads, FTextureRenderTargetResource& RT, TArray<FFloat16Color>& Values, FString& Error)
    {
        ENQUEUE_RENDER_COMMAND(FrontRoomsLandingAtlasPixels)(
            [&Reads, &RT, &Values, &Error](FRHICommandListImmediate& Commands)
            {
                for (const FRead& Read : Reads)
                {
                    const auto* Texture = ResolveRHI(Read.Texture);
                    const int32 NumMips = Texture ? Texture->GetDesc().NumMips : 0;
                    if (Read.Mip >= NumMips || Read.Pixel.X < 0 || Read.Pixel.Y < 0 ||
                        (Texture->GetDesc().Extent.X >> Read.Mip) <= Read.Pixel.X ||
                        (Texture->GetDesc().Extent.Y >> Read.Mip) <= Read.Pixel.Y)
                    {
                        Error = FString::Printf(TEXT("Missing texture resource or resident mip %d for (%d,%d), %s."),
                            Read.Mip, Read.Pixel.X, Read.Pixel.Y, *GetPathNameSafe(Read.Texture));
                        return;
                    }
                }
                FRHITexture* Target = RT.GetRenderTargetTexture().GetReference();
                FRDGBuilder Graph(Commands);
                auto* Row = RegisterExternalTexture(Graph, Target, TEXT("LandingPlacardGpuReadbackRow"));
                const auto Desc = FRDGTextureDesc::Create2D(FIntPoint(1, 1), PF_FloatRGBA, FClearValueBinding::None,
                    TexCreate_ShaderResource | TexCreate_RenderTargetable);
                TMap<FRHITexture*, FRDGTextureRef> SourceViews;
                for (int32 Index = 0; Index < Reads.Num(); ++Index)
                {
                    const FRead& Read = Reads[Index];
                    FRHITexture* Resolved = ResolveRHI(Read.Texture);
                    FRDGTextureRef& View = SourceViews.FindOrAdd(Resolved);
                    if (!View) View = RegisterExternalTexture(Graph, Resolved, TEXT("LandingPlacardGpuSource"));
                    // FDrawTexturePS uses integer Load, not a filtered material, camera, tonemapper or output transform.
                    auto* Pixel = Graph.CreateTexture(Desc, TEXT("LandingPlacardGpuPixel"));
                    FRDGDrawTextureInfo Draw;
                    Draw.SourceMipIndex = Read.Mip;
                    Draw.SourcePosition = Read.Pixel;
                    Draw.Size = {1, 1};
                    AddDrawTexturePass(Graph, GetGlobalShaderMap(GMaxRHIFeatureLevel), View, Pixel, Draw);
                    FRHICopyTextureInfo Copy;
                    Copy.DestPosition.X = Index;
                    Copy.Size = {1, 1, 1};
                    AddCopyTexturePass(Graph, Pixel, Row, Copy);
                }
                Graph.SetTextureAccessFinal(Row, ERHIAccess::CopySrc);
                Graph.Execute();
                Commands.ReadSurfaceFloatData(Target, FIntRect(0, 0, Reads.Num(), 1), Values, CubeFace_PosX, 0, 0);
            });
        FlushRenderingCommands();
        return Error.IsEmpty() && Values.Num() == Reads.Num();
    }

    UTexture2D* LoadExact(const FString& Name)
    {
        auto* Texture = Cast<UTexture2D>(FSoftObjectPath(Name).TryLoad());
        if (Texture) Texture->WaitForPendingInitOrStreaming();
        return Texture;
    }

    void SaveExpected(TSharedRef<FJsonObject> Record, const FPixelExpectation& Point)
    {
        Record->SetStringField(TEXT("kind"), Point.Kind);
        Record->SetArrayField(TEXT("destinationTopLeft"), Pair(Point.At));
        Record->SetArrayField(TEXT("sourceTopLeft"), Pair(Point.SourceAt));
        Record->SetNumberField(TEXT("destinationMip"), Point.Mip);
        Record->SetNumberField(TEXT("sourceMip"), Point.SourceMip);
        Record->SetArrayField(TEXT("expectedPngRGB"), RgbBytes(Point.Png));
        Record->SetStringField(TEXT("expectedNativeObject"), Point.SourceObject);
    }
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsLandingAtlasPixels, "FrontRooms.Stair.LandingAtlasPixels",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsLandingAtlasPixels::RunTest(const FString&)
{
    FString ReportPath;
    const bool bExplicit = FParse::Value(FCommandLine::Get(), TEXT("FrontRoomsLandingAtlasProof="), ReportPath);
    if (!GDynamicRHI || RHIGetInterfaceType() != ERHIInterfaceType::D3D12)
    {
        if (bExplicit)
        {
            AddError(TEXT("The requested landing atlas proof requires a real DX12 client."));
            return false;
        }
        AddInfo(TEXT("Landing atlas GPU proof only executes on Direct3D 12."));
        return true;
    }
    if (ReportPath.IsEmpty()) ReportPath = FPaths::ProjectSavedDir() / TEXT("Automation/landing-atlas-pixels.json");
    ReportPath = FPaths::ConvertRelativePathToFull(ReportPath);
    const FString AdmissionPath = FPaths::ChangeExtension(ReportPath, FString()) + TEXT("-admission.json");

    auto Report = MakeShared<FJsonObject>();
    auto Admissions = MakeShared<FJsonObject>();
    TArray<TSharedPtr<FJsonValue>> CasesOut, AdmissionsOut;
    ON_SCOPE_EXIT
    {
        Report->SetStringField(TEXT("rhi"), TEXT("D3D12"));
        Report->SetStringField(TEXT("sourceCommit"), TEXT("2472238a264878a0605becb3e54d2cc5e88e6bca"));
        Report->SetBoolField(TEXT("passed"), CasesOut.Num() == UE_ARRAY_COUNT(Cases) && !HasAnyErrors());
        Report->SetArrayField(TEXT("cases"), MoveTemp(CasesOut));
        Admissions->SetStringField(TEXT("rhi"), TEXT("D3D12"));
        Admissions->SetArrayField(TEXT("cases"), MoveTemp(AdmissionsOut));
        SaveJson(ReportPath, Report);
        SaveJson(AdmissionPath, Admissions);
        AddInfo(FString::Printf(TEXT("Landing atlas pixel and admission evidence: %s, %s"), *ReportPath, *AdmissionPath));
    };

    FString PlansText;
    TSharedPtr<FJsonObject> Plans;
    const FString PlansPath = FPaths::ProjectContentDir() / TEXT("FrontRooms/RuntimeData/LandingPlacards/atlas-plans.json");
    if (!TestTrue(TEXT("The actual cooked-path atlas manifest is present and readable"),
        FFileHelper::LoadFileToString(PlansText, *PlansPath) &&
        FJsonSerializer::Deserialize(TJsonReaderFactory<>::Create(PlansText), Plans) && Plans.IsValid()))
        return false;
    UWorld* World = UWorld::CreateWorld(EWorldType::Game, false);
    if (!TestNotNull(TEXT("Isolated owner world for atlas textures"), World)) return false;
    GEngine->CreateNewWorldContext(EWorldType::Game).SetCurrentWorld(World);
    ON_SCOPE_EXIT
    {
        World->DestroyWorld(false);
        GEngine->DestroyWorldContext(World);
    };
    AActor* Owner = World->SpawnActor<AActor>();
    if (!TestNotNull(TEXT("Transient owner used by production Compose"), Owner)) return false;

    for (const FCase& Case : Cases)
    {
        auto CaseResult = MakeShared<FJsonObject>();
        CaseResult->SetStringField(TEXT("locale"), Case.Language);
        CaseResult->SetStringField(TEXT("level"), Case.Level);
        CaseResult->SetStringField(TEXT("channel"), Case.Kind);
        CaseResult->SetStringField(TEXT("entry"), Case.Entry);
        CaseResult->SetBoolField(TEXT("sRGB"), Case.bSRGB);
        CasesOut.Add(MakeShared<FJsonValueObject>(CaseResult));

        TArray<FString> Names;
        Admission(Case, *Plans, Names);
        TArray<UTexture2D*> Inputs;
        TArray<TStrongObjectPtr<UTexture2D>> KeepAlive;
        auto Retain = [&](UTexture2D* Image)
        {
            if (Image) KeepAlive.Emplace(Image);
            Inputs.Add(Image);
        };
        UTexture2D* Base = LoadExact(Names[0]);
        Retain(Base);
        UTexture2D* Composed = Base ? Cast<UTexture2D>(FrontRoomsLandingPlacardAtlas::Compose(*Owner, *Base,
            Case.Language, Case.Entry)) : nullptr;
        if (Composed) KeepAlive.Emplace(Composed);
        for (int32 Index = 1; Index < Names.Num(); ++Index) Retain(LoadExact(Names[Index]));
        Names.Add(TEXT("Compose return"));
        Inputs.Add(Composed);
        auto AdmissionCase = MakeShared<FJsonObject>();
        AdmissionCase->SetStringField(TEXT("locale"), Case.Language);
        AdmissionCase->SetStringField(TEXT("entry"), Case.Entry);
        AdmissionCase->SetArrayField(TEXT("textures"), Describe(Names, Inputs));
        AdmissionsOut.Add(MakeShared<FJsonValueObject>(AdmissionCase));

        const FString Label = FString::Printf(TEXT("%s %s %s"), Case.Language, Case.Level, Case.Kind);
        const bool bComposed = Composed && Composed != Base;
        CaseResult->SetBoolField(TEXT("privateLocalizedTexture"), bComposed);
        TestTrue(*FString::Printf(TEXT("%s used a private localized texture"), *Label), bComposed);
        TArray<FRead> Reads;
        TArray<TSharedRef<FJsonObject>> Samples;
        TArray<TSharedPtr<FJsonValue>> SampleItems;
        for (const FPixelExpectation& Sample : Case.Samples)
        {
            auto Item = MakeShared<FJsonObject>();
            Samples.Add(Item);
            SampleItems.Add(MakeShared<FJsonValueObject>(Item));
            SaveExpected(Item, Sample);
            const int32 SourceIndex = Names.IndexOfByKey(FString(Sample.SourceObject));
            Reads.Add({Composed, Sample.At, Sample.Mip});
            Reads.Add({Inputs.IsValidIndex(SourceIndex) ? Inputs[SourceIndex] : nullptr, Sample.SourceAt, Sample.SourceMip});
            Reads.Add({Base, Sample.At, Sample.Mip});
        }
        CaseResult->SetArrayField(TEXT("pixels"), MoveTemp(SampleItems));

        auto* Target = NewObject<UTextureRenderTarget2D>(Owner, NAME_None, RF_Transient);
        Target->InitCustomFormat(Reads.Num(), 1, PF_FloatRGBA, true);
        Target->UpdateResourceImmediate(false);
        TArray<FFloat16Color> Readback;
        FString Error;
        if (!Capture(Reads, *Target->GameThread_GetRenderTargetResource(), Readback, Error))
        {
            CaseResult->SetStringField(TEXT("captureError"), Error);
            AddError(FString::Printf(TEXT("%s GPU capture failed: %s (%d pixels)"), *Label, *Error, Readback.Num()));
            continue;
        }

        for (int32 N = 0; N < Samples.Num(); ++N)
        {
            const auto& Point = Case.Samples[N];
            const auto& Output = Readback[3 * N];
            const auto& Input = Readback[3 * N + 1];
            const auto& English = Readback[3 * N + 2];
            const FColor Actual = Output.GetFloats().ToFColor(Case.bSRGB);
            const FColor MatchedSource = Input.GetFloats().ToFColor(Case.bSRGB);
            const FColor EnglishColor = English.GetFloats().ToFColor(Case.bSRGB);
            const int32 RawError = MaxGap(Actual, Point.Png);
            const int32 DeltaEnglish = MaxGap(Actual, EnglishColor);
            const bool bExactlySource = Output == Input;
            const bool bUntouched = FCString::Strcmp(Point.Kind, TEXT("untouched")) == 0;
            const int32 CompressionAllowance = Point.Mip == 0 ? 8 : 20;
            auto& Item = Samples[N];
            Item->SetArrayField(TEXT("actualRGB"), RgbBytes(Actual));
            Item->SetArrayField(TEXT("nativeReferenceRGB"), RgbBytes(MatchedSource));
            Item->SetArrayField(TEXT("unlocalizedEnglishRGB"), RgbBytes(EnglishColor));
            Item->SetArrayField(TEXT("actualLinearHalf"), RGBHalf(Output));
            Item->SetArrayField(TEXT("nativeReferenceLinearHalf"), RGBHalf(Input));
            Item->SetBoolField(TEXT("exactNativeTexel"), bExactlySource);
            Item->SetNumberField(TEXT("maxRgbErrorVsPng"), RawError);
            Item->SetNumberField(TEXT("maxRgbDeltaFromEnglish"), DeltaEnglish);
            const FString Where = FString::Printf(TEXT("%s %s mip %d at (%d,%d)"), *Label, Point.Kind,
                Point.Mip, Point.At.X, Point.At.Y);
            TestTrue(*FString::Printf(TEXT("%s exactly matches the real native source"), *Where), bExactlySource);
            TestTrue(*FString::Printf(TEXT("%s matches original PNG (%d-byte compression allowance, measured %d)"),
                *Where, CompressionAllowance, RawError), RawError <= CompressionAllowance);
            TestTrue(*FString::Printf(TEXT("%s distinguishes localized and original untouched pixels"), *Where),
                bUntouched ? Output == English : DeltaEnglish >= (Point.Mip == 0 ? 32 : 6));
        }
    }
    return !HasAnyErrors();
}

#endif
