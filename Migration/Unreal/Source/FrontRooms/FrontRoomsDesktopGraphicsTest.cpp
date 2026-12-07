#if PLATFORM_WINDOWS && WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsProceduralAir.h"
#include "Camera/CameraTypes.h"
#include "Engine/Engine.h"
#include "Engine/GameViewportClient.h"
#include "Engine/World.h"
#include "Framework/Application/SlateApplication.h"
#include "GameFramework/GameUserSettings.h"
#include "Misc/CommandLine.h"
#include "HAL/IConsoleManager.h"
#include "Misc/AutomationTest.h"
#include "Misc/ConfigCacheIni.h"
#include "Misc/Parse.h"
#include "Misc/Paths.h"
#include "Misc/ScopeExit.h"
#include "Scalability.h"
#include "SceneTypes.h"
#include "SceneView.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"
#include "Widgets/Input/SSlider.h"
#include "Widgets/SBoxPanel.h"
#include "Widgets/Text/STextBlock.h"

namespace
{
    TSharedPtr<SWidget> VisibleTagged(const TSharedRef<SWidget>& Widget,FName Tag)
    {
        if (!Widget->GetVisibility().IsVisible()) return nullptr;
        if (Widget->GetTag()==Tag) return Widget;
        if (auto* Children = Widget->GetChildren())
            for (int32 I=0; I<Children->Num(); ++I)
                if (auto Result = VisibleTagged(Children->GetChildAt(I),Tag)) return Result;
        return nullptr;
    }

    struct FScopedConsole
    {
        IConsoleVariable& Variable;
        EConsoleVariableFlags Priority = ECVF_Default;
        FString Original;

        explicit FScopedConsole(IConsoleVariable& In) : Variable(In),
            Priority(static_cast<EConsoleVariableFlags>(In.GetFlags()&ECVF_SetByMask)),
            Original(In.GetString()) {}
        void Restore()
        {
            if (Priority<ECVF_SetByGameSetting) Variable.Unset(ECVF_SetByGameSetting);
            if (Priority<ECVF_SetByScalability) Variable.Unset(ECVF_SetByScalability);
            Variable.Set(*Original,Priority);
        }
    };
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowsGraphicsSlate,"FrontRooms.Graphics.Windows.SlateControls",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

bool FFrontRoomsWindowsGraphicsSlate::RunTest(const FString&)
{
    if (!TestTrue(TEXT("Slate and game settings are initialized for the actual controls"),FSlateApplication::IsInitialized() && GEngine && GConfig))
        return false;
    auto& Console=IConsoleManager::Get();
    auto* VSync=Console.FindConsoleVariable(TEXT("r.VSync"));
    auto* FPS=Console.FindConsoleVariable(TEXT("t.MaxFPS"));
    auto* Screen=Console.FindConsoleVariable(TEXT("r.ScreenPercentage"));
    auto* AntiAliasing=Console.FindConsoleVariable(TEXT("r.AntiAliasingMethod"));
    auto* Temporal=Console.FindConsoleVariable(TEXT("r.TemporalAA.Upsampling"));
    auto* Upscale=Console.FindConsoleVariable(TEXT("r.Upscale.Quality"));
    if (!TestNotNull(TEXT("Desktop AA method"),AntiAliasing) || !TestNotNull(TEXT("Desktop TAA upsampling"),Temporal) ||
        !TestNotNull(TEXT("Desktop spatial upscaler"),Upscale)) return false;
    FSceneViewStateReference ViewState;
    ViewState.Allocate(GMaxRHIFeatureLevel);
    if (!TestNotNull(TEXT("Desktop temporal AA history allocation"),ViewState.GetReference())) return false;
    if (!TestNotNull(TEXT("Engine sync CVar"),VSync) || !TestNotNull(TEXT("Engine frame-cap CVar"),FPS) ||
        !TestNotNull(TEXT("Engine render-scale CVar"),Screen)) return false;
    FScopedConsole RestoreSync(*VSync),RestoreCap(*FPS),RestoreScreen(*Screen);
    const auto OriginalLevels=Scalability::GetQualityLevels();
    const auto OriginalDynamic=GEngine->GetDynamicResolutionUserSetting();
    const auto OriginalAir=FrontRoomsProceduralAir::GetQuality();
    constexpr TCHAR AO[] = TEXT("r.Lumen.ScreenProbeGather.ShortRangeAO.DownsampleFactor");
    constexpr TCHAR LocalBias[] = TEXT("r.Shadow.Virtual.ResolutionLodBiasLocal");
    constexpr TCHAR ShadowRays[] = TEXT("r.Shadow.Virtual.SMRT.RayCountLocal");
    constexpr TCHAR Bloom[] = TEXT("r.BloomQuality");
    const auto HasValue = [&Console](const TCHAR* Key,int32 Value)
    {
        const auto* CVar=Console.FindConsoleVariable(Key);
        return CVar && CVar->GetInt()==Value;
    };
    const FString NativeConfigKey=GGameUserSettingsIni;
    FString UserDir;
    const auto* Branch=GConfig->FindBranch(TEXT("GameUserSettings"),NativeConfigKey);
    if (!TestTrue(TEXT("The client test requires -FrontRoomsGraphicsFixture and an isolated -UserDir"),
        FParse::Param(FCommandLine::Get(),TEXT("FrontRoomsGraphicsFixture")) &&
        FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir) && !UserDir.IsEmpty() && Branch &&
        !Branch->IniPath.IsEmpty() && FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Branch->IniPath),
            FPaths::ConvertRelativePathToFull(UserDir)))) return false;
    const FString NativeIni=Branch->IniPath;
    constexpr TCHAR GraphicsSection[]=TEXT("FrontRooms.Graphics");
    constexpr TCHAR ManualKey[]=TEXT("FixedRenderScalePercent");
    constexpr TCHAR ModeKey[]=TEXT("FixedResolution");
    int32 PreviousStop=INDEX_NONE;
    bool bPreviousMode=false;
    if (!TestTrue(TEXT("The isolated config starts with no Front Rooms resolution preferences"),
        !GConfig->GetInt(GraphicsSection,ManualKey,PreviousStop,NativeConfigKey) &&
        !GConfig->GetBool(GraphicsSection,ModeKey,bPreviousMode,NativeConfigKey))) return false;
    AddInfo(FString::Printf(TEXT("Graphics fixture native INI key '%s', disk file '%s'"),*NativeConfigKey,*NativeIni));
    ON_SCOPE_EXIT
    {
        const FName OpticsTag(TEXT("FrontRooms.DesktopGraphics"));
        for (auto* Variable : {AntiAliasing,Temporal,Upscale})
            Variable->Unset(ECVF_SetByGameSetting,OpticsTag);
        for (const TCHAR* Name : {AO,LocalBias,ShadowRays,Bloom,TEXT("r.Shadow.Virtual.ResolutionLodBiasLocalMoving"),
            TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectional"),TEXT("r.Shadow.Virtual.ResolutionLodBiasDirectionalMoving"),
            TEXT("r.Shadow.Virtual.SMRT.RayCountDirectional")})
            if (auto* Variable=Console.FindConsoleVariable(Name)) Variable->Unset(ECVF_SetByGameSetting,OpticsTag);
        FrontRoomsProceduralAir::SetQuality(OriginalAir,false);
        Scalability::SetQualityLevels(OriginalLevels);
        GEngine->SetDynamicResolutionUserSetting(OriginalDynamic);
        RestoreSync.Restore();
        RestoreCap.Restore();
        RestoreScreen.Restore();
        // This process uses a fresh profile and is stopped after the automation reports.
        Console.CallAllConsoleVariableSinks();
    };

    TStrongObjectPtr<UGameUserSettings> Fixture(NewObject<UGameUserSettings>());
    Fixture->SetToDefaults();
    Fixture->SetScreenResolution(FIntPoint(1546,873));
    Fixture->SetFullscreenMode(EWindowMode::Windowed);
    Fixture->ConfirmVideoMode();
    Fixture->SetFrameRateLimit(75.5f);
    Fixture->SetVSyncEnabled(true);
    Fixture->SetDynamicResolutionEnabled(true);
    Fixture->SetOverallScalabilityLevel(2);
    Fixture->SetResolutionScaleValueEx(85.f);
    Fixture->SetShadowQuality(1);
    Fixture->SetReflectionQuality(0);
    Scalability::SetQualityLevels(Fixture->ScalabilityQuality);
    GEngine->SetDynamicResolutionUserSetting(true);
    const auto SavedViewport=Fixture->GetScreenResolution();
    const auto ConfirmedViewport=Fixture->GetLastConfirmedScreenResolution();
    FViewport* Viewport = GEngine->GameViewport ? GEngine->GameViewport->Viewport : nullptr;
    const UWorld* ViewWorld = GEngine->GameViewport ? GEngine->GameViewport->GetWorld() : nullptr;
    if (!TestTrue(TEXT("The Slate test samples the running client's viewport scene and world clock"),
        Viewport && ViewWorld && ViewWorld->Scene)) return false;
    const FIntPoint WindowSize = Viewport->GetSizeXY();
    const float HDRPaperWhite=Fixture->GetHDRPaperWhiteNits();
    const bool HDR=Fixture->IsHDREnabled();

    TArray<TSharedRef<SWidget>> Rows;
    const auto Label = [](const FText& Text)->TSharedRef<SWidget> { return SNew(STextBlock).Text(Text); };
    FrontRoomsDesktopGraphics::AppendQualityRows(*Fixture,Rows,Label);
    FrontRoomsDesktopGraphics::AppendPresentationRows(*Fixture,Rows,Label);
    const auto Panel=SNew(SVerticalBox);
    for (const auto& Row : Rows) Panel->AddSlot().AutoHeight()[Row];

    const auto Find=[&](FName Tag) { Panel->SlatePrepass(); return VisibleTagged(Panel,Tag); };
    const auto Click=[&](FName Tag)
    {
        const auto Widget=Find(Tag);
        if (!Widget || !Widget->IsEnabled()) return false;
        const FKeyEvent Enter(EKeys::Enter,FModifierKeysState(),0,false,0,0);
        const auto Down=Widget->OnKeyDown(Widget->GetCachedGeometry(),Enter);
        const auto Up=Widget->OnKeyUp(Widget->GetCachedGeometry(),Enter);
        return Down.IsEventHandled() && Up.IsEventHandled();
    };
    const auto ExpectScale=[&](int32 Percent)
    {
        const bool NativeScale=RestoreScreen.Priority <= ECVF_SetByScalability
            ? FMath::IsNearlyEqual(Screen->GetFloat(),float(Percent))
            : FMath::IsNearlyEqual(Screen->GetFloat(),FCString::Atof(*RestoreScreen.Original));
        return NativeScale && Fixture->ScalabilityQuality.ResolutionQuality==Percent &&
            Scalability::GetQualityLevels().ResolutionQuality==Percent;
    };
    const auto ExpectCap=[&](int32 Cap)
    {
        const float EngineLimit=RestoreCap.Priority <= ECVF_SetByGameSetting ? float(Cap) : FCString::Atof(*RestoreCap.Original);
        return Fixture->GetFrameRateLimit()==Cap && FMath::IsNearlyEqual(FPS->GetFloat(),EngineLimit);
    };
    constexpr TCHAR ScaleTag[]=TEXT("FrontRooms.Graphics.Resolution.Scale");
    TestTrue(TEXT("Opening the real Slate controls keeps an existing unusual frame cap and resolution"),
        Fixture->GetFrameRateLimit()==75.5f && Fixture->IsVSyncEnabled() && ExpectScale(85) && Find(FName(ScaleTag)));


    constexpr TCHAR SharpTag[]=TEXT("FrontRooms.Graphics.Upscale.0");
    constexpr TCHAR SoftTag[]=TEXT("FrontRooms.Graphics.Upscale.1");
    constexpr TCHAR AAOffTag[]=TEXT("FrontRooms.Graphics.AA.0");
    constexpr TCHAR AALowTag[]=TEXT("FrontRooms.Graphics.AA.1");
    constexpr TCHAR AAHighTag[]=TEXT("FrontRooms.Graphics.AA.2");
    const auto ViewOptics = [&]()
    {
        FSceneViewFamilyContext Family(FSceneViewFamily::ConstructionValues(Viewport,ViewWorld->Scene,FEngineShowFlags(ESFIM_Game))
            .SetRealtimeUpdate(true).SetTime(ViewWorld->GetTime()));
        FSceneViewInitOptions ViewInit;
        ViewInit.ViewFamily = &Family;
        ViewInit.SceneViewStateInterface = ViewState.GetReference();
        ViewInit.SetViewRectangle(FIntRect(0,0,640,360));
        ViewInit.ProjectionMatrix = FMinimalViewInfo().CalculateProjectionMatrix();
        const FSceneView View(ViewInit);
        return TPair<EAntiAliasingMethod,EPrimaryScreenPercentageMethod>(View.AntiAliasingMethod,View.PrimaryScreenPercentageMethod);
    };
    const auto ExpectView = [&](EAntiAliasingMethod ExpectedAA,EPrimaryScreenPercentageMethod ExpectedMethod)
    {
        const auto View = ViewOptics();
        return View.Key==ExpectedAA && View.Value==ExpectedMethod;
    };
    const auto StockView = ViewOptics();
    const int32 StockTemporal = Temporal->GetInt();
    const auto ScaledAA = StockView.Key==AAM_TSR ? AAM_TemporalAA : StockView.Key;
    if (!TestTrue(TEXT("The real scaled Slate option activates bilinear and runs the actual spatial primary pass"),
        Find(SharpTag) && Click(SoftTag) && Upscale->GetInt()==1 && Temporal->GetInt()==0 &&
        ExpectView(ScaledAA,EPrimaryScreenPercentageMethod::SpatialUpscale))) return false;
    int32 StoredAA=123;
    TestTrue(TEXT("Choosing only a spatial filter keeps the saved legacy AA preference unset"),
        GConfig->GetInt(TEXT("FrontRooms.Graphics"),TEXT("AntiAliasing"),StoredAA,GGameUserSettingsIni) && StoredAA==INDEX_NONE);

    if (!TestTrue(TEXT("Selecting native resolution through Slate"),Click(TEXT("FrontRooms.Graphics.Resolution.Auto")))) return false;
    TestTrue(TEXT("Native resolution restores 100% and hides the manual steps"),ExpectScale(100) && !Find(FName(ScaleTag)) &&
        !Fixture->IsDynamicResolutionEnabled() && !GEngine->GetDynamicResolutionUserSetting());
    TestTrue(TEXT("Native 100 percent hides spatial choices and restores original AA"),
        !Find(SoftTag) && Temporal->GetInt()==StockTemporal && ExpectView(StockView.Key,StockView.Value));
    TestTrue(TEXT("Scale-only changes keep the existing cap, sync and per-group quality overrides"),
        Fixture->GetFrameRateLimit()==75.5f && Fixture->IsVSyncEnabled() &&
        Fixture->GetShadowQuality()==1 && Fixture->GetReflectionQuality()==0 &&
        Scalability::GetQualityLevels().ShadowQuality==1 && Scalability::GetQualityLevels().ReflectionQuality==0);

    int32 StoredManual=INDEX_NONE,DiskManual=INDEX_NONE;
    bool bStoredMode=true,bDiskMode=true;
    FConfigFile SavedOnDisk;
    SavedOnDisk.Read(NativeIni);
    const bool bReadSaved=GConfig->GetInt(GraphicsSection,ManualKey,StoredManual,NativeConfigKey) &&
        GConfig->GetBool(GraphicsSection,ModeKey,bStoredMode,NativeConfigKey);
    const bool bReadDisk=SavedOnDisk.GetInt(GraphicsSection,ManualKey,DiskManual) &&
        SavedOnDisk.GetBool(GraphicsSection,ModeKey,bDiskMode);
    AddInfo(FString::Printf(TEXT("Graphics AUTO active key '%s', native scale %.1f, cached stop %d (fixed %d), disk stop %d (fixed %d)"),
        *GGameUserSettingsIni,Fixture->ScalabilityQuality.ResolutionQuality,StoredManual,int32(bStoredMode),DiskManual,int32(bDiskMode)));
    if (!TestTrue(TEXT("The native SaveSettings path retains both AUTO and the remembered 85% in the actual INI"),
        GGameUserSettingsIni==NativeConfigKey && bReadSaved && !bStoredMode && StoredManual==85 &&
        bReadDisk && !bDiskMode && DiskManual==85)) return false;
    if (!TestTrue(TEXT("Returning to fixed restores the original manual stop"),
        Click(TEXT("FrontRooms.Graphics.Resolution.Fixed")) && ExpectScale(85))) return false;
    TestTrue(TEXT("Returning below native reactivates the saved Soft setting"),
        Find(SoftTag) && !Find(SoftTag)->IsEnabled() && Upscale->GetInt()==1 &&
        ExpectView(ScaledAA,EPrimaryScreenPercentageMethod::SpatialUpscale));
    TestTrue(TEXT("The other spatial choice selects the real UE bicubic filter"),
        Click(SharpTag) && Upscale->GetInt()==3 && ExpectView(ScaledAA,EPrimaryScreenPercentageMethod::SpatialUpscale));
    const auto Step=[&](EUINavigation Direction,int32 Target)
    {
        const auto Slider=Find(FName(ScaleTag));
        if (!Slider) return false;
        const FNavigationEvent Input(FModifierKeysState(),0,Direction,ENavigationGenesis::User);
        Slider->OnNavigation(Slider->GetCachedGeometry(),Input);
        return ExpectScale(Target);
    };
    for (int32 Percent=80; Percent>=50; Percent-=5)
        if (!TestTrue(FString::Printf(TEXT("Slate left selects %d percent"),Percent),Step(EUINavigation::Left,Percent))) return false;
    for (int32 Percent=55; Percent<=100; Percent+=5)
        if (!TestTrue(FString::Printf(TEXT("Slate right selects %d percent"),Percent),Step(EUINavigation::Right,Percent))) return false;
    TestTrue(TEXT("Fixed 100% remains a visible manual setting distinct from AUTO"),Find(FName(ScaleTag)).IsValid());

    const auto Spatial = EPrimaryScreenPercentageMethod::SpatialUpscale;
    TestTrue(TEXT("AA OFF and LOW pick the deferred renderer's None and FXAA"),
        Click(AAOffTag) && ExpectView(AAM_None,Spatial) && Click(AALowTag) && ExpectView(AAM_FXAA,Spatial));
    TestTrue(TEXT("AA HIGH at native scale keeps UE's TSR"),
        Click(AAHighTag) && ExpectView(AAM_TSR,EPrimaryScreenPercentageMethod::TemporalUpscale));
    TestTrue(TEXT("The same HIGH preference below native uses real TAA before the selected spatial upscaler"),
        Step(EUINavigation::Left,95) && ExpectView(AAM_TemporalAA,Spatial) && Temporal->GetInt()==0 && Upscale->GetInt()==3);
    TestTrue(TEXT("Returning to native full scale keeps HIGH and restores TSR"),
        Step(EUINavigation::Right,100) && ExpectView(AAM_TSR,EPrimaryScreenPercentageMethod::TemporalUpscale));

    for (const int32 Cap : {30,60,120,0})
    {
        const FName Choice(*FString::Printf(TEXT("FrontRooms.Graphics.Rate.%d"),Cap));
        if (!TestTrue(FString::Printf(TEXT("Slate frame-rate choice %d keeps its signed policy"),Cap),
            Click(Choice) && ExpectCap(Cap) && !Fixture->IsVSyncEnabled())) return false;
    }
    TestTrue(TEXT("VSYNC selects display timing without a software frame cap"),
        Click(TEXT("FrontRooms.Graphics.Rate.VSync")) && ExpectCap(0) && Fixture->IsVSyncEnabled());

    constexpr int32 PresetScale[] = {70,85,100,100};
    for (int32 Index=0; Index<UE_ARRAY_COUNT(PresetScale); ++Index)
    {
        const FName Preset(*FString::Printf(TEXT("FrontRooms.Graphics.Quality.%d"),Index));
        if (!TestTrue(TEXT("A deliberate preset restores the authored VSync and screen percentage"),
            Click(TEXT("FrontRooms.Graphics.Rate.30")) && Click(Preset) && ExpectScale(PresetScale[Index]) &&
            Fixture->GetFrameRateLimit()==0.f && Fixture->IsVSyncEnabled() && Fixture->GetShadowQuality()==3 &&
            Fixture->GetGlobalIlluminationQuality()>=2 &&
            Find(FName(ScaleTag)).IsValid()==(Index<2))) return false;
        const EAntiAliasingMethod Expected[] = {AAM_None,AAM_FXAA,AAM_TSR,AAM_TSR};
        TestTrue(TEXT("A deliberate preset applies its AA level and only shows spatial choices when scaled"),
            ExpectView(Expected[Index],Index<2?Spatial:EPrimaryScreenPercentageMethod::TemporalUpscale) &&
            Find(SharpTag).IsValid()==(Index<2) && (Index>=2 || Upscale->GetInt()==3));
        TestTrue(TEXT("The preset changes true AO, VSM and bloom quality while preserving visible lighting features"),
            HasValue(AO,Index<2?2:1) && HasValue(LocalBias,2-FMath::Min(Index,2)) &&
            HasValue(ShadowRays,2<<FMath::Min(Index,2)) && HasValue(Bloom,Index<2?4:5) &&
            HasValue(TEXT("r.LightFunctionQuality"),1) && HasValue(TEXT("r.VolumetricFog"),1) &&
            FrontRoomsProceduralAir::GetQuality()==FrontRoomsProceduralAir::EQuality::High &&
            !Find(TEXT("FrontRooms.Graphics.Custom")));
    }

    const auto Meter=Find(TEXT("FrontRooms.Graphics.Meter"));
    TestTrue(TEXT("The measured FPS and current display target are present in the real game UI"),
        Meter && FCString::Atoi(*StaticCastSharedPtr<STextBlock>(Meter)->GetText().ToString())>0);
    const auto OtherQuality=Fixture->ScalabilityQuality;
    TestTrue(TEXT("AO, shadow and bloom controls apply only their intended quality overrides"),
        Click(TEXT("FrontRooms.Graphics.AO.0")) && Click(TEXT("FrontRooms.Graphics.Shadows.0")) &&
        Click(TEXT("FrontRooms.Graphics.Bloom.0")) && HasValue(AO,2) && HasValue(LocalBias,2) && HasValue(Bloom,4) &&
        OtherQuality==Fixture->ScalabilityQuality && HasValue(TEXT("r.LightFunctionQuality"),1) &&
        HasValue(TEXT("r.VolumetricFog"),1) && Find(TEXT("FrontRooms.Graphics.Custom")));
    const FName Reset(TEXT("FrontRooms.Graphics.Reset"));
    TestTrue(TEXT("One reset press arms confirmation and leaves the renderer at its current detail"),
        Click(Reset) && HasValue(AO,2) && HasValue(LocalBias,2) && HasValue(Bloom,4));
    TestTrue(TEXT("A confirming reset selects the original desktop Ultra profile"),
        Click(Reset) && HasValue(AO,1) && HasValue(LocalBias,0) && HasValue(Bloom,5) &&
        ExpectScale(100) && ExpectCap(0) && Fixture->IsVSyncEnabled() && !Find(TEXT("FrontRooms.Graphics.Custom")));

    bool bStoredVSync=false,bStoredFixed=true;
    float StoredCap=-1.f;
    int32 Remembered=0;
    constexpr TCHAR NativeSection[]=TEXT("/Script/Engine.GameUserSettings");
    TestTrue(TEXT("The real widget committed the frame and render mode values into its isolated ini"),
        GConfig->GetBool(NativeSection,TEXT("bUseVSync"),bStoredVSync,GGameUserSettingsIni) && bStoredVSync &&
        GConfig->GetFloat(NativeSection,TEXT("FrameRateLimit"),StoredCap,GGameUserSettingsIni) && StoredCap==0.f &&
        GConfig->GetBool(TEXT("FrontRooms.Graphics"),TEXT("FixedResolution"),bStoredFixed,GGameUserSettingsIni) && !bStoredFixed &&
        GConfig->GetInt(TEXT("FrontRooms.Graphics"),TEXT("FixedRenderScalePercent"),Remembered,GGameUserSettingsIni) && Remembered==100);
    TestTrue(TEXT("No change to native window/framebuffer size, confirmed mode, or HDR preferences"),
        Fixture->GetScreenResolution()==SavedViewport && Fixture->GetLastConfirmedScreenResolution()==ConfirmedViewport &&
        Fixture->GetFullscreenMode()==EWindowMode::Windowed && Fixture->IsHDREnabled()==HDR &&
        Fixture->GetHDRPaperWhiteNits()==HDRPaperWhite && (!Viewport || Viewport->GetSizeXY()==WindowSize));
    return true;
}
#endif
