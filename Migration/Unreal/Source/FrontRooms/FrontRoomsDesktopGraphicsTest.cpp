#if PLATFORM_WINDOWS && WITH_DEV_AUTOMATION_TESTS
#include "FrontRoomsDesktopGraphics.h"
#include "FrontRoomsDesktopSettingsRows.h"
#include "FrontRoomsDisplayRules.h"
#include "FrontRoomsGraphicsLevels.h"
#include "FrontRoomsProceduralAir.h"
#include "FrontRoomsTracedLight.h"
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
#include "RHIGlobals.h"
#include "Scalability.h"
#include "SceneTypes.h"
#include "SceneView.h"
#include "UObject/StrongObjectPtr.h"
#include "UnrealClient.h"
#include "Widgets/SBoxPanel.h"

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

    constexpr TCHAR GraphicsSection[]=TEXT("FrontRooms.Graphics");

    /** The settings file on the disk, or nothing unless this run may write one: -FrontRoomsGraphicsFixture and a -UserDir of its own. */
    FString IsolatedSettings()
    {
        FString UserDir;
        const auto* Branch=GConfig ? GConfig->FindBranch(TEXT("GameUserSettings"),GGameUserSettingsIni) : nullptr;
        const bool bIsolated=FParse::Param(FCommandLine::Get(),TEXT("FrontRoomsGraphicsFixture")) &&
            FParse::Value(FCommandLine::Get(),TEXT("UserDir="),UserDir) && !UserDir.IsEmpty() && Branch && !Branch->IniPath.IsEmpty() &&
            FPaths::IsUnderDirectory(FPaths::ConvertRelativePathToFull(Branch->IniPath),FPaths::ConvertRelativePathToFull(UserDir));
        return bIsolated ? Branch->IniPath : FString();
    }

    TOptional<int32> StoredInt(const TCHAR* Key)
    {
        int32 Value=0;
        return GConfig->GetInt(GraphicsSection,Key,Value,GGameUserSettingsIni) ? TOptional<int32>(Value) : TOptional<int32>();
    }

    bool HasValue(const TCHAR* Key,int32 Value)
    {
        const auto* CVar=IConsoleManager::Get().FindConsoleVariable(Key);
        return CVar && CVar->GetInt()==Value;
    }

    /** Whether the renderer has the lamps a level asks for. */
    bool HasLight(bool bTraced,int32 Shadows)
    {
        bool bAll=FrontRoomsTracedLight::IsLive()==bTraced;
        FrontRoomsGraphicsLevels::ApplyLight(bTraced,Shadows,[&bAll](const TCHAR* Key,TOptional<float> Value)
        {
            bAll&=!Value.IsSet() || HasValue(Key,FMath::RoundToInt(Value.GetValue()));
        });
        return bAll;
    }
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
    constexpr TCHAR Bloom[] = TEXT("r.BloomQuality");
    const FString NativeConfigKey=GGameUserSettingsIni;
    const FString NativeIni=IsolatedSettings();
    if (!TestFalse(TEXT("The client test requires -FrontRoomsGraphicsFixture and an isolated -UserDir"),NativeIni.IsEmpty())) return false;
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
        for (const TCHAR* Name : {AO,Bloom,TEXT("r.MegaLights.Allowed"),TEXT("r.MegaLights.NumSamplesPerPixel"),
            TEXT("r.MegaLights.DownsampleMode"),TEXT("r.Shadow.MaxResolution"),TEXT("rhi.SyncInterval")})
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
    FrontRoomsDesktopGraphics::AppendDesktopRows(*Fixture,Rows);
    const auto Panel=SNew(SVerticalBox);
    for (const auto& Row : Rows) Panel->AddSlot().AutoHeight()[Row];

    const auto Find=[&](FName Tag) { Panel->SlatePrepass(); return VisibleTagged(Panel,Tag); };
    const auto FindRow=[&](FName Tag)
    {
        auto Row=Find(Tag);
        while (Row && Row->GetTag()!=FName(TEXT("FrontRooms.Pause.Row.Setting"))) Row=Row->GetParentWidget();
        return Row;
    };
    const auto Selected=[&](FName Tag)
    {
        const auto Row=FindRow(Tag);
        return Row ? FrontRoomsDesktopSettingsRows::SelectedChoice(*Row) : INDEX_NONE;
    };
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
        Selected(SoftTag)==1 && Upscale->GetInt()==1 && ExpectView(ScaledAA,EPrimaryScreenPercentageMethod::SpatialUpscale));
    // The source scales with an edge filter because Unity has no temporal upscaler on every device. This renderer has one.
    TestTrue(TEXT("SHARP builds the full picture from several smaller ones"),
        Click(SharpTag) && Temporal->GetInt()==StockTemporal && ExpectView(StockView.Key,StockView.Value));
    const auto Step=[&](FKey Key,int32 Target)
    {
        const auto Row=FindRow(FName(ScaleTag));
        return Row && Row->OnPreviewKeyDown(Row->GetCachedGeometry(),FKeyEvent(Key,FModifierKeysState(),0,false,0,0)).IsEventHandled() &&
            ExpectScale(Target);
    };
    for (int32 Percent=80; Percent>=50; Percent-=5)
        if (!TestTrue(FString::Printf(TEXT("Slate left selects %d percent"),Percent),Step(EKeys::Left,Percent))) return false;
    for (int32 Percent=55; Percent<=100; Percent+=5)
        if (!TestTrue(FString::Printf(TEXT("Slate right selects %d percent"),Percent),Step(EKeys::Right,Percent))) return false;
    TestTrue(TEXT("Fixed 100% remains a visible manual setting distinct from AUTO, and the window leaves it alone"),
        Find(FName(ScaleTag)).IsValid() && StoredInt(TEXT("ScaleFollowsLevel"))==0);

    constexpr auto Spatial = EPrimaryScreenPercentageMethod::SpatialUpscale;
    constexpr auto Rebuilt = EPrimaryScreenPercentageMethod::TemporalUpscale;
    TestTrue(TEXT("AA OFF and LOW pick the deferred renderer's None and FXAA"),
        Click(AAOffTag) && ExpectView(AAM_None,Spatial) && Click(AALowTag) && ExpectView(AAM_FXAA,Spatial));
    TestTrue(TEXT("Below native the two plain kinds are stretched by the bicubic filter SHARP stands for"),
        Step(EKeys::Left,95) && ExpectView(AAM_FXAA,Spatial) && Upscale->GetInt()==3 && Step(EKeys::Right,100));
    TestTrue(TEXT("AA HIGH at native scale keeps UE's TSR"),Click(AAHighTag) && ExpectView(AAM_TSR,Rebuilt));
    TestTrue(TEXT("The same HIGH preference below native stays TSR under SHARP"),
        Step(EKeys::Left,95) && ExpectView(AAM_TSR,Rebuilt) && Temporal->GetInt()==StockTemporal);
    TestTrue(TEXT("Under SOFT it is TAA before a plain bilinear stretch"),
        Click(SoftTag) && ExpectView(AAM_TemporalAA,Spatial) && Temporal->GetInt()==0 && Upscale->GetInt()==1);
    TestTrue(TEXT("Returning to native full scale keeps HIGH and restores TSR"),
        Click(SharpTag) && Step(EKeys::Right,100) && ExpectView(AAM_TSR,Rebuilt));

    // VSYNC and FRAME RATE are two rows now, as in the source: a rate no longer turns VSYNC off.
    constexpr TCHAR SyncTag[]=TEXT("FrontRooms.Graphics.VSync");
    constexpr TCHAR RateDisplay[]=TEXT("FrontRooms.Graphics.Rate.Display");
    if (!TestTrue(TEXT("VSYNC has its own row, and without it DISPLAY caps at the screen's refresh"),
        Fixture->IsVSyncEnabled() && Click(SyncTag) && !Fixture->IsVSyncEnabled() && Click(RateDisplay) &&
        Fixture->GetFrameRateLimit()>=30.f)) return false;
    const int32 Refresh=FMath::RoundToInt(Fixture->GetFrameRateLimit());
    const TPair<const TCHAR*,int32> RateChoices[] = {{TEXT("30"),30},{TEXT("60"),60},{TEXT("120"),120},
        {TEXT("Max"),FrontRoomsDisplayRules::NoCap},{TEXT("Display"),FrontRoomsDisplayRules::FollowDisplay}};
    for (const bool bSync : {false,true})
    {
        if (bSync && !TestTrue(TEXT("VSYNC comes back on"),Click(SyncTag) && Fixture->IsVSyncEnabled())) return false;
        for (const auto& [Name,Rate] : RateChoices)
        {
            const auto Pacing=FrontRoomsDisplayRules::Pace(bSync,Rate,Refresh);
            const FName Choice(*FString::Printf(TEXT("FrontRooms.Graphics.Rate.%s"),Name));
            if (!TestTrue(FString::Printf(TEXT("FRAME RATE %s with VSYNC %d paces a %d Hz screen as the rules say"),Name,int32(bSync),Refresh),
                Click(Choice) && ExpectCap(Pacing.Limit) && Fixture->IsVSyncEnabled()==bSync &&
                HasValue(TEXT("rhi.SyncInterval"),Pacing.Interval) && StoredInt(TEXT("FrameRate"))==Rate)) return false;
        }
    }

    namespace Levels=FrontRoomsGraphicsLevels;
    constexpr TCHAR QualityTag[]=TEXT("FrontRooms.Graphics.Quality.0");
    constexpr TCHAR TracingTag[]=TEXT("FrontRooms.Graphics.RayTracing");
    constexpr int32 Custom=4;
    const bool bCanTrace=Levels::CanTrace();
    for (int32 Index=Levels::Low; Index<Levels::Count; ++Index)
    {
        const auto& Row=Levels::Rows(Index);
        const FName Preset(*FString::Printf(TEXT("FrontRooms.Graphics.Quality.%d"),Index));
        auto Groups=Levels::Groups(Index,bCanTrace);
        Groups.ResolutionQuality=Row.Scale;
        if (!TestTrue(TEXT("A deliberate level sets its screen percentage and engine groups, follows the display and leaves VSYNC alone"),
            Click(TEXT("FrontRooms.Graphics.Rate.30")) && Click(Preset) && ExpectScale(Row.Scale) && Selected(RateDisplay)==0 &&
            ExpectCap(0) && Fixture->IsVSyncEnabled() && Fixture->ScalabilityQuality==Groups && StoredInt(TEXT("ScaleFollowsLevel"))==1 &&
            Scalability::GetQualityLevels()==Groups && Find(FName(ScaleTag)).IsValid()==(Row.Scale<100))) return false;
        TestTrue(TEXT("Every level smooths and scales with TSR, and only shows the upscaling row when scaled"),
            ExpectView(AAM_TSR,Rebuilt) && Find(SharpTag).IsValid()==(Row.Scale<100));
        const auto ShowsFeatures=[&]
        {
            return HasValue(Bloom,Row.Bloom==0?4:5) && HasValue(TEXT("r.LightFunctionQuality"),1) && HasValue(TEXT("r.VolumetricFog"),1) &&
                FrontRoomsProceduralAir::GetQuality()==(Row.bDriftingAir?FrontRoomsProceduralAir::EQuality::High:FrontRoomsProceduralAir::EQuality::Low);
        };
        TestTrue(TEXT("The level changes occlusion, lamps, bloom and air, and preserves the visible lighting features"),
            HasValue(AO,Row.AmbientOcclusion==0?2:1) && HasLight(bCanTrace,Row.Shadows) && ShowsFeatures() && Selected(QualityTag)==Index);
        if (!bCanTrace) continue;
        TestTrue(TEXT("RAY TRACING OFF paints the light of the same level, without Lumen, and reads CUSTOM"),
            Click(TracingTag) && HasLight(false,Row.Shadows) && ShowsFeatures() && Selected(QualityTag)==Custom &&
            Fixture->ScalabilityQuality.GlobalIlluminationQuality==0 && HasValue(TEXT("r.Lumen.DiffuseIndirect.Allow"),0) &&
            !Find(TEXT("FrontRooms.Graphics.AO.0")) && StoredInt(TEXT("RayTracing"))==0);
        TestTrue(TEXT("ON traces it again"),
            Click(TracingTag) && HasLight(true,Row.Shadows) && Selected(QualityTag)==Index && Fixture->ScalabilityQuality==Groups);
    }
    const auto Follows=[&](int32 Expected) { return StoredInt(TEXT("ScaleFollowsLevel"))==Expected; };
    TestTrue(TEXT("AUTO, where the level is at AUTO anyway, leaves the level as it was; FIXED does not, and AUTO comes back to it"),
        Click(TEXT("FrontRooms.Graphics.Resolution.Auto")) && Follows(1) && Click(TEXT("FrontRooms.Graphics.Resolution.Fixed")) && Follows(0) &&
        Selected(QualityTag)==Custom && Click(TEXT("FrontRooms.Graphics.Resolution.Auto")) && Follows(1) && Selected(QualityTag)==Levels::Ultra);
    const auto Tracing=FindRow(TracingTag);
    if (!TestTrue(TEXT("Every card shows the RAY TRACING row"),Tracing.IsValid())) return false;
    if (!bCanTrace)
    {
        // The lock is the row's own: it swallows the keys before the switch in it sees them.
        const auto Saved=StoredInt(TEXT("RayTracing"));
        Tracing->OnPreviewKeyDown(Tracing->GetCachedGeometry(),FKeyEvent(EKeys::Right,FModifierKeysState(),0,false,0,0));
        TestTrue(TEXT("Where the card does not trace, the row does not turn"),
            StoredInt(TEXT("RayTracing"))==Saved && HasLight(false,Levels::Rows(Levels::Ultra).Shadows));
    }

    const auto Rate=FrontRoomsDesktopGraphics::ReadFrameRate();
    TestTrue(TEXT("The running game measures its frames for the page's meter"),Rate.Measured>0. && Rate.Target>=30);
    const auto OtherQuality=Fixture->ScalabilityQuality;
    TestTrue(TEXT("Shadow and bloom controls apply only their intended quality overrides"),
        Click(TEXT("FrontRooms.Graphics.Shadows.0")) && Click(TEXT("FrontRooms.Graphics.Bloom.0")) &&
        HasLight(bCanTrace,0) && HasValue(Bloom,4) && OtherQuality==Fixture->ScalabilityQuality &&
        HasValue(TEXT("r.LightFunctionQuality"),1) && HasValue(TEXT("r.VolumetricFog"),1) && Selected(QualityTag)==Custom);
    if (bCanTrace)
        TestTrue(TEXT("So does ambient occlusion where Lumen draws it"),
            Click(TEXT("FrontRooms.Graphics.AO.0")) && HasValue(AO,2) && OtherQuality==Fixture->ScalabilityQuality);
    const FName Reset(TEXT("FrontRooms.Graphics.Reset"));
    TestTrue(TEXT("One reset press arms confirmation and leaves the renderer at its current detail"),
        Click(SyncTag) && Click(Reset) && HasLight(bCanTrace,0) && HasValue(Bloom,4) && !Fixture->IsVSyncEnabled());
    const int32 Standard=Levels::Default();
    TestEqual(TEXT("An unattended run has not measured its card, and stands at the full look"),Standard,Levels::Ultra);
    TestTrue(TEXT("A confirming reset selects this computer's level, VSYNC and the display's rate"),
        Click(Reset) && HasLight(bCanTrace,Levels::Rows(Standard).Shadows) && HasValue(Bloom,5) &&
        ExpectScale(Levels::Rows(Standard).Scale) && ExpectCap(0) && Fixture->IsVSyncEnabled() && Selected(QualityTag)==Standard);

    bool bStoredVSync=false,bStoredFixed=true;
    float StoredCap=-1.f;
    int32 Remembered=0;
    constexpr TCHAR NativeSection[]=TEXT("/Script/Engine.GameUserSettings");
    TestTrue(TEXT("The real widget committed the frame and render mode values into its isolated ini"),
        GConfig->GetBool(NativeSection,TEXT("bUseVSync"),bStoredVSync,GGameUserSettingsIni) && bStoredVSync &&
        GConfig->GetFloat(NativeSection,TEXT("FrameRateLimit"),StoredCap,GGameUserSettingsIni) && StoredCap==0.f &&
        GConfig->GetBool(TEXT("FrontRooms.Graphics"),TEXT("FixedResolution"),bStoredFixed,GGameUserSettingsIni) && !bStoredFixed &&
        GConfig->GetInt(TEXT("FrontRooms.Graphics"),TEXT("FixedRenderScalePercent"),Remembered,GGameUserSettingsIni) && Remembered==100 &&
        StoredInt(TEXT("Preset"))==Standard && StoredInt(TEXT("RayTracing"))==INDEX_NONE &&
        StoredInt(TEXT("FrameRate"))==FrontRoomsDisplayRules::FollowDisplay);
    TestTrue(TEXT("No change to native window/framebuffer size, confirmed mode, or HDR preferences"),
        Fixture->GetScreenResolution()==SavedViewport && Fixture->GetLastConfirmedScreenResolution()==ConfirmedViewport &&
        Fixture->GetFullscreenMode()==EWindowMode::Windowed && Fixture->IsHDREnabled()==HDR &&
        Fixture->GetHDRPaperWhiteNits()==HDRPaperWhite && (!Viewport || Viewport->GetSizeXY()==WindowSize));
    return true;
}

IMPLEMENT_SIMPLE_AUTOMATION_TEST(FFrontRoomsWindowsSavedLevels,"FrontRooms.Graphics.Windows.SavedLevels",
    EAutomationTestFlags::ClientContext | EAutomationTestFlags::EngineFilter)

/** What a start of the game does with the saved graphics: the first one, one on another card, and one after an older version. */
bool FFrontRoomsWindowsSavedLevels::RunTest(const FString&)
{
    namespace Levels=FrontRoomsGraphicsLevels;
    using EAir=FrontRoomsProceduralAir::EQuality;
    if (!TestFalse(TEXT("The client test requires -FrontRoomsGraphicsFixture and an isolated -UserDir"),IsolatedSettings().IsEmpty())) return false;
    auto* Settings=UGameUserSettings::GetGameUserSettings();
    auto* Choose=IConsoleManager::Get().FindConsoleVariable(TEXT("FrontRooms.Graphics.ChooseFirstLevel"));
    if (!TestNotNull(TEXT("The game's own settings"),Settings) || !TestNotNull(TEXT("The switch for the first choice"),Choose)) return false;

    const auto Start=[&](TConstArrayView<TPair<const TCHAR*,int32>> Saved)
    {
        GConfig->EmptySection(GraphicsSection,GGameUserSettingsIni);
        for (const auto& [Key,Value] : Saved) GConfig->SetInt(GraphicsSection,Key,Value,GGameUserSettingsIni);
        FrontRoomsProceduralAir::SetQuality(EAir::High);
        FrontRoomsDesktopGraphics::ApplySavedSettings();
    };
    const auto HasGroups=[&](int32 Level)
    {
        auto Groups=Levels::Groups(Level,Levels::CanTrace());
        Groups.ResolutionQuality=Settings->ScalabilityQuality.ResolutionQuality;
        return Settings->ScalabilityQuality==Groups;
    };
    const auto HasRows=[&](int32 Level)
    {
        const auto& Rows=Levels::Rows(Level);
        return StoredInt(TEXT("Preset"))==Level && StoredInt(TEXT("AntiAliasing"))==Rows.AntiAliasing &&
            StoredInt(TEXT("AmbientOcclusion"))==Rows.AmbientOcclusion && StoredInt(TEXT("Shadows"))==Rows.Shadows &&
            StoredInt(TEXT("Bloom"))==Rows.Bloom && StoredInt(TEXT("FixedRenderScalePercent"))==Rows.Scale &&
            (FrontRoomsProceduralAir::GetQuality()==EAir::High)==Rows.bDriftingAir && HasGroups(Level) &&
            HasLight(Levels::TracesByDefault(),Rows.Shadows);
    };

    Start({});
    TestTrue(TEXT("A first start that may not measure shows ULTRA and saves nothing"),
        HasGroups(Levels::Ultra) && HasLight(Levels::TracesByDefault(),Levels::Rows(Levels::Ultra).Shadows) && !StoredInt(TEXT("Preset")));

    Choose->Set(1,ECVF_SetByCode);
    ON_SCOPE_EXIT { Choose->Set(-1,ECVF_SetByCode); };
    const double Began=FPlatformTime::Seconds();
    Start({});
    float Speed=0.f;
    FString Card;
    GConfig->GetFloat(GraphicsSection,TEXT("MeasuredSpeed"),Speed,GGameUserSettingsIni);
    GConfig->GetString(GraphicsSection,TEXT("MeasuredCard"),Card,GGameUserSettingsIni);
    const int32 Standard=Levels::Default();
    AddInfo(FString::Printf(TEXT("%s: the benchmark says %.0f in %.2f s, which is level %d."),*Card,Speed,FPlatformTime::Seconds()-Began,Standard));
    TestTrue(TEXT("A first start measures the card and saves the level it can hold"),
        Speed>0.f && Card==GRHIAdapterName && HasRows(Standard) && StoredInt(TEXT("PresetChosenByGame"))==1);

    // Nothing is known of the card in these, so it is another one than the time before.
    const auto SavedMedium=[](bool bByGame,int32 Shadows)
    {
        const auto& Rows=Levels::Rows(Levels::Medium);
        return TArray<TPair<const TCHAR*,int32>>{{TEXT("Preset"),Levels::Medium},{TEXT("PresetEdition"),2},{TEXT("PresetChosenByGame"),int32(bByGame)},
            {TEXT("ScaleFollowsLevel"),1},{TEXT("FixedResolution"),1},{TEXT("FixedRenderScalePercent"),Rows.Scale},{TEXT("SpatialUpscaling"),0},
            {TEXT("AntiAliasing"),Rows.AntiAliasing},{TEXT("AmbientOcclusion"),Rows.AmbientOcclusion},{TEXT("Shadows"),Shadows},{TEXT("Bloom"),Rows.Bloom}};
    };
    const int32 Shadows=Levels::Rows(Levels::Medium).Shadows;
    Start(SavedMedium(true,Shadows));
    TestTrue(TEXT("On another card the game chooses again what it had chosen itself"),
        HasRows(Levels::Default()) && StoredInt(TEXT("PresetChosenByGame"))==1);
    Start(SavedMedium(true,0));
    TestTrue(TEXT("Not once the player has changed a row"),
        StoredInt(TEXT("Preset"))==Levels::Medium && StoredInt(TEXT("Shadows"))==0 && HasGroups(Levels::Medium) && HasLight(Levels::TracesByDefault(),0));
    Start(SavedMedium(false,Shadows));
    TestTrue(TEXT("It leaves a level alone that the player had chosen"),HasRows(Levels::Medium));

    struct FOld
    {
        int32 Fixed;
        int32 Scale;
        int32 AntiAliasing;
        int32 AmbientOcclusion;
        int32 Shadows;
        int32 Bloom;
    };
    const FOld Olds[]={{1,70,0,0,0,0},{1,85,1,0,1,0},{0,100,2,1,2,1},{0,100,2,1,2,1}};
    for (int32 Level=Levels::Low; Level<Levels::Count; ++Level)
    {
        const FOld& Old=Olds[Level];
        Start({{TEXT("Preset"),Level},{TEXT("FixedResolution"),Old.Fixed},{TEXT("FixedRenderScalePercent"),Old.Scale},
            {TEXT("SpatialUpscaling"),0},{TEXT("AntiAliasing"),Old.AntiAliasing},{TEXT("AmbientOcclusion"),Old.AmbientOcclusion},
            {TEXT("Shadows"),Old.Shadows},{TEXT("Bloom"),Old.Bloom}});
        TestTrue(FString::Printf(TEXT("Level %d saved by an older version gets the rows the level has now"),Level),HasRows(Level));
    }
    ON_SCOPE_EXIT { FrontRoomsDesktopGraphics::SetWindowForTest({}); };
    const auto DrawsIn=[&](FIntPoint Window,int32 Percent)
    {
        FrontRoomsDesktopGraphics::SetWindowForTest(Window);
        FrontRoomsDesktopGraphics::SampleFrameTiming();
        bool bFixed=false;
        GConfig->GetBool(GraphicsSection,TEXT("FixedResolution"),bFixed,GGameUserSettingsIni);
        return StoredInt(TEXT("FixedRenderScalePercent"))==Percent && bFixed==(Percent<100) &&
            Settings->ScalabilityQuality.ResolutionQuality==Percent;
    };
    const FIntPoint Usual(1920,1080), Large(3840,2160);
    Start({{TEXT("Preset"),Levels::High},{TEXT("FixedResolution"),0},{TEXT("FixedRenderScalePercent"),100},{TEXT("SpatialUpscaling"),0},
        {TEXT("AntiAliasing"),2},{TEXT("AmbientOcclusion"),1},{TEXT("Shadows"),2},{TEXT("Bloom"),1}});
    TestTrue(TEXT("The scale of a level goes with the window, there and back"),
        DrawsIn(Usual,100) && DrawsIn(Large,70) && HasGroups(Levels::High) && DrawsIn(Usual,100));
    GConfig->SetInt(GraphicsSection,TEXT("ScaleFollowsLevel"),0,GGameUserSettingsIni);
    TestTrue(TEXT("One that the player picked stays"),DrawsIn(Large,100) && DrawsIn(Usual,100));
    FrontRoomsDesktopGraphics::SetWindowForTest({});

    Start({{TEXT("Preset"),Levels::Medium},{TEXT("FixedResolution"),1},{TEXT("FixedRenderScalePercent"),85},{TEXT("SpatialUpscaling"),0},
        {TEXT("AntiAliasing"),0},{TEXT("AmbientOcclusion"),0},{TEXT("Shadows"),1},{TEXT("Bloom"),0}});
    TestTrue(TEXT("A mix of the player's own stays as it was, on the level it was mixed from"),
        StoredInt(TEXT("AntiAliasing"))==0 && StoredInt(TEXT("Bloom"))==0 && HasGroups(Levels::Medium) && HasLight(Levels::TracesByDefault(),1));
    TestTrue(TEXT("It has been looked at now"),StoredInt(TEXT("PresetEdition"))==2);
    Start({{TEXT("Preset"),Levels::Medium},{TEXT("PresetEdition"),2},{TEXT("FixedResolution"),1},{TEXT("FixedRenderScalePercent"),85},
        {TEXT("SpatialUpscaling"),0},{TEXT("AntiAliasing"),1},{TEXT("AmbientOcclusion"),0},{TEXT("Shadows"),1},{TEXT("Bloom"),0}});
    TestTrue(TEXT("So it stays the player's, even when a later change makes it look like the old level"),
        StoredInt(TEXT("AntiAliasing"))==1 && StoredInt(TEXT("Bloom"))==0);
    Start({{TEXT("Shadows"),0}});
    TestTrue(TEXT("Rows without a level stand on ULTRA, and are no first start"),
        !StoredInt(TEXT("Preset")) && StoredInt(TEXT("Shadows"))==0 && HasGroups(Levels::Ultra) && HasLight(Levels::TracesByDefault(),0));

    Settings->SetVSyncEnabled(false);
    Settings->SetFrameRateLimit(60.f);
    Start({{TEXT("Preset"),Levels::Ultra},{TEXT("PresetEdition"),2}});
    TestTrue(TEXT("A frame rate saved before VSYNC had its row still caps the game, without VSYNC"),
        !Settings->IsVSyncEnabled() && Settings->GetFrameRateLimit()==60.f);
    return true;
}
#endif
