#include "FrontRoomsStructuresHubSigns.h"

#include "Fonts/SlateFontInfo.h"
#include "Fonts/CompositeFont.h"
#include "Misc/Paths.h"
#include "Widgets/Colors/SColorBlock.h"
#include "Widgets/SCanvas.h"
#include "Widgets/Text/STextBlock.h"

namespace FrontRoomsStructuresHubSigns
{
    namespace
    {
        const FDistrict Districts[]={
            {TEXT("SP1"),TEXT("SP1 · 滑梯：瓷砖墙在下面托着（你选的 A）"),TEXT("泳池骨架里的滑梯 A：双层高的瓷砖大厅、塔和起滑间，可以滑一次。")},
            {TEXT("SP2"),TEXT("SP2 · 井：穿过整栋楼的一口竖井"),TEXT("四层叠起来的竖井：从 Level 0 的玻璃栏板往下看到泳池。")},
            {TEXT("SP3"),TEXT("SP3 · Level 0：原样的场地和几处断点"),TEXT("Level 0 的走廊，和几处可以放进去的变化。")},
            {TEXT("SP4"),TEXT("SP4 · 办公层：三层中庭，底下是下沉工位区"),TEXT("三层办公中庭和下沉工位区。")},
            {TEXT("SP5"),TEXT("SP5 · Run!：一路下坡到卸货间"),TEXT("Run! 的坡道走廊和卸货间。")},
            {TEXT("SP6"),TEXT("SP6 · 泳池层：深处的地形和大螺旋楼梯"),TEXT("泳池层深处的地形和大螺旋楼梯。")},
            {TEXT("P"),TEXT("P · 泳池俱乐部和泳池层（游戏自己的地图代码）"),TEXT("从 B2 的走廊走进泳池俱乐部，再一路走到下面一层的暗区。")},
            {TEXT("KIT"),TEXT("KIT · 模组件：每种高差的边怎么接"),TEXT("高 1 到 6 级的台子一字排开，办公 / Level 0 版和瓷砖版各一套。")},
            {TEXT("SP7"),TEXT("SP7 · Run!：会往后退的门"),TEXT("Run! B 的走廊做到 14 格，尽头的墙和门会往后退。")}
        };
        const TCHAR* Opening=TEXT("（「『《(");
        const TCHAR* Closing=TEXT("，。、；：！？）」』》)");
        const TCHAR* Units=TEXT("米级层度格秒次倍");
        constexpr float Width=120.f,Margin=6.f,TitleEm=6.f,TitlePitch=7.5f,TitleGap=6.f;
        constexpr float BodyEm=3.3f,BodyPitch=4.4f,SectionGap=3.f;
        constexpr float ChipEm=5.95f,ChipCap=4.15f,ChipPad=.9f,Keyline=.12f;

        bool In(TCHAR Ch,const TCHAR* List) { return Ch!=0 && FCString::Strchr(List,Ch)!=nullptr; }
        bool WordChar(TCHAR Ch) { return Ch<0x2e80 && Ch!=TEXT(' ') && Ch!=TEXT('"') && !In(Ch,Opening) && !In(Ch,Closing); }
        float Ems(const FString& Text)
        {
            float WidthInEms=0;
            for(TCHAR Ch:Text)WidthInEms+=Ch<0x2e80?.55f:1.f;
            return WidthInEms;
        }

        TArray<FString> Wrap(const FString& Paragraph,float Allowed)
        {
            const int32 Limit=FMath::Max(4,FMath::FloorToInt(Allowed));
            TArray<TArray<FString>> Lines;
            auto* Line=&Lines.AddDefaulted_GetRef();
            float Used=0;
            int32 Quotes=0;
            for(int32 At=0;At<Paragraph.Len();)
            {
                const int32 Start=At;
                if(Paragraph[At]==TEXT(' '))++At;
                else
                {
                    while(At<Paragraph.Len() && (In(Paragraph[At],Opening) || (Paragraph[At]==TEXT('"') && Quotes%2==0)))
                    {
                        Quotes+=Paragraph[At]==TEXT('"');
                        ++At;
                    }
                    if(At<Paragraph.Len())
                    {
                        if(WordChar(Paragraph[At]))
                        {
                            while(At<Paragraph.Len() && WordChar(Paragraph[At]))++At;
                            if(At<Paragraph.Len() && In(Paragraph[At],Units) && FChar::IsDigit(Paragraph[At-1]))++At;
                            else if(At+1<Paragraph.Len() && Paragraph[At]==TEXT(' ') &&
                                In(Paragraph[At+1],Units) && FChar::IsDigit(Paragraph[At-1]))At+=2;
                        }
                        else if(Paragraph[At]!=TEXT(' '))
                        {
                            Quotes+=Paragraph[At]==TEXT('"');
                            ++At;
                        }
                    }
                    while(At<Paragraph.Len() && (In(Paragraph[At],Closing) || (Paragraph[At]==TEXT('"') && Quotes%2==1)))
                    {
                        Quotes+=Paragraph[At]==TEXT('"');
                        ++At;
                    }
                    if(At==Start)++At;
                }
                FString Word=Paragraph.Mid(Start,At-Start);
                const float Take=Ems(Word);
                if(Word==TEXT(" ") && (Line->IsEmpty() || Used+Take>Limit))continue;
                if(Used+Take>Limit && !Line->IsEmpty())
                {
                    Line=&Lines.AddDefaulted_GetRef();
                    Used=0;
                }
                Line->Add(MoveTemp(Word));
                Used+=Take;
            }
            if(Lines.Num()>=2)
            {
                auto& Last=Lines.Last();
                auto& Previous=Lines[Lines.Num()-2];
                while(!Previous.IsEmpty() && Previous.Last()==TEXT(" "))Previous.Pop();
                const float LastEms=Ems(FString::Join(Last,TEXT("")));
                if(LastEms<=2.01f && Previous.Num()>1 && LastEms+Ems(Previous.Last())<=Limit)
                    Last.Insert(Previous.Pop(),0);
            }
            TArray<FString> Output;
            for(const auto& Parts:Lines)Output.Add(FString::Join(Parts,TEXT("")).TrimStartAndEnd());
            return Output;
        }

        const FLinearColor Ink(.957f,.945f,.91f);
        FVector2D Px(float X,float Y) { return FVector2D(X,Y)*PixelsPerCm; }
    }

    const FDistrict& District(int32 Key)
    {
        check(Key>=1 && Key<=UE_ARRAY_COUNT(Districts));
        return Districts[Key-1];
    }

    FString PadLabel(int32 Key,bool bAvailable)
    {
        return FString::Printf(TEXT("%d  ·  %s%s"),Key,District(Key).Title,bAvailable?TEXT(""):TEXT("（尚未移植）"));
    }

    FString DistrictBody(int32 Key,bool bAvailable)
    {
        const auto& Entry=District(Key);
        const FString Next=bAvailable?FString::Printf(TEXT("走上踏板按 E，或按 %d。"),Key):
            FString::Printf(TEXT("这一区还没有移植到 Unreal。按 %d 会提示。"),Key);
        return FString::Printf(TEXT("%s\n%s\n%s"),Entry.Title,Entry.Try,*Next);
    }

    const TCHAR* Keys()
    {
        return TEXT("数字键 1-6：六个区域（SP1-SP6）。7：泳池路线（游戏自己的地图代码）。8：模组件。9：SP7 会往后退的门（Run!）。0：回到大厅。\n")
            TEXT("R：回到这一区的当前站点。[ 和 ]：上一个、下一个站点。L：这一区的灯光（夜景、停电）。V：变体。F：滑道里的水。\n")
            TEXT("SP7 里另有 B、H、O、Y 四个键，见那里的牌子。C：换成 Relay 的体型（2.05 米），检查 Relay 能走的路。M：尺寸标记。G：说明面板。\n")
            TEXT("走路、跑、慢走、E 都和游戏一样：WASD，左 Ctrl 跑，Shift 慢走。点击屏幕控制视角，Esc 放开鼠标。\n")
            TEXT("要你决定的问题都有编号（比如 SP1-2），在对话里按编号告诉总控就行。\n")
            TEXT("; ：新旧结构资产对比（默认新的）。, . ：护栏竖条、灯会不会坏，按推荐做好。' / ：池边、弯墙瓷砖，泳池组做好才有变化。");
    }

    const TCHAR* Exclusions()
    {
        return TEXT("V7（需要地图的回访变化，只在深层）；Run! 的猫道 G1、G2（你已否决）；r4t 和 LS12（10-31 已撤回）；滑梯的 B、C 两种支撑（你选了 A）；")
            TEXT("61 §5 的其他滑梯样式（只有文字）；62、63 的家具方案（不是结构）；泳池的玩家水中动作（P2）和 Relay 进泳池（P3）还没做，")
            TEXT("所以泳池路线里没有 Relay。");
    }

    const TCHAR* FontPath(int32 Face)
    {
        static const TCHAR* const FontFiles[]={TEXT("NotoSansSC-Regular.ttf"),TEXT("NotoSansSC-Bold.ttf"),TEXT("IBMPlexMono-Medium.otf")};
        check(Face>=0 && Face<UE_ARRAY_COUNT(FontFiles));
        return FontFiles[Face];
    }

    FSlateFontInfo Font(int32 Face,float PointSize)
    {
        static const auto Faces=[]
        {
            TStaticArray<TSharedPtr<const FCompositeFont>,3> Result;
            for(int32 I=0;I<Result.Num();++I)
            {
                const FString File=FPaths::ConvertRelativePathToFull(FPaths::ProjectContentDir()/TEXT("FrontRooms/RuntimeData/Fonts")/FontPath(I));
                Result[I]=MakeShared<FCompositeFont>(NAME_None,File,EFontHinting::Default,EFontLoadingPolicy::LazyLoad);
            }
            return Result;
        }();
        return FSlateFontInfo(Faces[Face],PointSize);
    }

    TSharedRef<SWidget> Placard(const FString& Chip,const FString& Name,const FString& Body,float& HeightCm)
    {
        const auto Canvas=SNew(SCanvas).Visibility(EVisibility::HitTestInvisible);
        float Y=Margin,TitleX=Margin;
        const auto Rule=[&](float X,float Top,float W,float H)
        {
            Canvas->AddSlot().Position(Px(X,Top)).Size(Px(W,H))
                [SNew(SColorBlock).Color(Ink)];
        };
        const auto Text=[&](int32 Face,const FString& Value,float X,float Top,float Em)
        {
            if(Value.IsEmpty())return;
            const float Hang=In(Value[0],TEXT("（「『《"))?.5f*Em:0.f;
            const FSlateFontInfo TextFont=Font(Face,Em*PixelsPerCm*.75f);
            Canvas->AddSlot().Position(Px(X-Hang,Top)).Size(Px(Width-Margin-X+Hang,Em*1.35f))
                [SNew(STextBlock).Font(TextFont).Text(FText::FromString(Value)).ColorAndOpacity(Ink)];
        };
        if(!Chip.IsEmpty())
        {
            const float W=Chip.Len()*.6f*ChipEm+2.f*(ChipPad+Keyline),H=ChipCap+2.f*(ChipPad+Keyline);
            const float Top=Y+(TitlePitch-H)*.5f;
            Rule(Margin,Top,W,Keyline);
            Rule(Margin,Top+H-Keyline,W,Keyline);
            Rule(Margin,Top,Keyline,H);
            Rule(Margin+W-Keyline,Top,Keyline,H);
            Text(2,Chip,Margin+ChipPad+Keyline,Y,ChipEm);
            TitleX+=W+1.6f;
        }
        const auto Titles=Wrap(Name,(Width-Margin-TitleX)/TitleEm);
        for(int32 Index=0;Index<Titles.Num();++Index)Text(1,Titles[Index],TitleX,Y+TitlePitch*Index,TitleEm);
        Y+=FMath::Max(1,Titles.Num())*TitlePitch+TitleGap;
        TArray<FString> Paragraphs;
        Body.ParseIntoArray(Paragraphs,TEXT("\n"),true);
        bool bFirst=true;
        for(const FString& Paragraph:Paragraphs)
        {
            if(!bFirst)Y+=SectionGap;
            bFirst=false;
            for(const auto& Line:Wrap(Paragraph,(Width-2.f*Margin)/BodyEm))
            {
                Text(0,Line,Margin,Y,BodyEm);
                Y+=BodyPitch;
            }
        }
        HeightCm=FMath::Max(80.f,Y+Margin);
        return Canvas;
    }
}
