// Original FrontRoomsStructuresSigns.Panel replay at Unity source 2472238a.
// Positions and sizes use the source top-edge coordinate frame, in cm.

constexpr FLine Heading[] =
{
    {TEXT("SP5"), 2, -52.98, -5.8899995, 5.95, ETint::Paper},
    {TEXT("Run!：一路下坡到卸货间"), 1, -39.65, -6., 5.9999995, ETint::Paper},
};

constexpr FLine Description[] =
{
    {TEXT("游戏里的 Run!：设备走廊和它尽"), 0, -54., -19.500001, 3.3, ETint::Paper},
    {TEXT("头的目标门。走廊 27 米：先平"), 0, -54., -23.900001, 3.3, ETint::Paper},
    {TEXT("走一格，入口一边是铁丝网储物"), 0, -54., -28.3, 3.3, ETint::Paper},
    {TEXT("笼，一边是开着门的杂物间；后"), 0, -54., -32.700002, 3.3, ETint::Paper},
    {TEXT("24 米是 1:8 的坡道，一共下降"), 0, -54., -37.1, 3.3, ETint::Paper},
    {TEXT("3 米；每 9 米一道防火门墙，过"), 0, -54., -41.500002, 3.3, ETint::Paper},
    {TEXT("了门框再下两级小台阶（共"), 0, -54., -45.9, 3.3, ETint::Paper},
    {TEXT("0.3 米）。坡道中段头顶开着一"), 0, -54., -50.3, 3.3, ETint::Paper},
    {TEXT("口设备竖井，里面的爬梯够不着。"), 0, -54., -54.7, 3.3, ETint::Paper},
    {TEXT("走廊尽头那扇门后面是 5.4 米高"), 0, -54., -59.1, 3.3, ETint::Paper},
    {TEXT("的卸货间：平台比卡车位高"), 0, -54., -63.5, 3.3, ETint::Paper},
    {TEXT("1.2 米，边上拉着链条护栏；卷"), 0, -54., -67.9, 3.3, ETint::Paper},
    {TEXT("帘门只拉起一半，门下露出通往夜"), 0, -54., -72.3, 3.3, ETint::Paper},
    {TEXT("里街道的坡道，钠灯照得橘黄，是"), 0, -54., -76.7, 3.3, ETint::Paper},
    {TEXT("这里最亮的东西。按 T 停电，停"), 0, -54., -81.1, 3.3, ETint::Paper},
    {TEXT("电后只剩应急灯，再按一次恢复。"), 0, -54., -85.499996, 3.3, ETint::Paper},
    {TEXT("灰盒占位"), 1, -54., -92.899996, 3.3, ETint::Grey},
};

constexpr FLine Decisions[] =
{
    {TEXT("要你决定"), 1, 1.999998, -19.500001, 3.3, ETint::Accent},
    {TEXT("1"), 1, 1.999998, -23.900001, 3.3, ETint::Accent},
    {TEXT("走廊两侧的小房间能进还是只能"), 1, 5.599998, -23.900001, 3.3, ETint::Paper},
    {TEXT("看（63 Q1）？入口左边的杂物"), 1, 5.599998, -28.3, 3.3, ETint::Paper},
    {TEXT("间开着门，可以走进去试。"), 1, 5.599998, -32.700002, 3.3, ETint::Paper},
    {TEXT("2"), 1, 1.999998, -37.1, 3.3, ETint::Accent},
    {TEXT("卷帘门下面露出什么（63"), 1, 5.599998, -37.1, 3.3, ETint::Paper},
    {TEXT("Q3）？现在放的是钠灯下通往"), 1, 5.599998, -41.5, 3.3, ETint::Paper},
    {TEXT("街道的坡道。"), 1, 5.599998, -45.9, 3.3, ETint::Paper},
    {TEXT("3"), 1, 1.999998, -50.3, 3.3, ETint::Accent},
    {TEXT("装卸平台边：真实的开口边，还"), 1, 5.599998, -50.3, 3.3, ETint::Paper},
    {TEXT("是现在这种可拆的链条护栏加摆"), 1, 5.599998, -54.700005, 3.3, ETint::Paper},
    {TEXT("门（63 Q2）？"), 1, 5.599998, -59.1, 3.3, ETint::Paper},
    {TEXT("4"), 1, 1.999998, -63.5, 3.3, ETint::Accent},
    {TEXT("储物笼里站着一个替身：铁丝"), 1, 5.599998, -63.5, 3.3, ETint::Paper},
    {TEXT("网、龙骨架这类看得穿的隔断，"), 1, 5.599998, -67.9, 3.3, ETint::Paper},
    {TEXT("Relay 应该能隔着看见你，还"), 1, 5.599998, -72.3, 3.3, ETint::Paper},
    {TEXT("是像墙一样挡住（62 Q1）？"), 1, 5.599998, -76.699996, 3.3, ETint::Paper},
    {TEXT("5"), 1, 1.999998, -81.1, 3.3, ETint::Accent},
    {TEXT("竖井、储物笼、卸货间，各自放"), 1, 5.599998, -81.1, 3.3, ETint::Paper},
    {TEXT("进游戏吗？（坡道什么时候出"), 1, 5.599998, -85.5, 3.3, ETint::Paper},
    {TEXT("现、多长，你已经同意了：71"), 1, 5.599998, -89.9, 3.3, ETint::Paper},
    {TEXT("的决定 2，第 3 档起出现，"), 1, 5.599998, -94.299996, 3.3, ETint::Paper},
    {TEXT("1:8，最长 24 米，最多下降"), 1, 5.599998, -98.7, 3.3, ETint::Paper},
    {TEXT("3 米；它和别的新结构一样，"), 1, 5.599998, -103.1, 3.3, ETint::Paper},
    {TEXT("你走过、说可以，才进游戏。）"), 1, 5.599998, -107.5, 3.3, ETint::Paper},
};

constexpr FLine NewGreybox[] =
{
    {TEXT("卷帘门上的门号和打卡卡片上的字"), 0, -54., -97.299993, 3.3, ETint::LightGrey},
    {TEXT("（等平面视觉）；竖井的砌块控制"), 0, -55.65, -101.7, 3.3, ETint::LightGrey},
    {TEXT("缝。黑色人形是 Relay 的静态替"), 0, -54., -106.09999, 3.3, ETint::LightGrey},
    {TEXT("身（2.05 米），只用来检查视"), 0, -54., -110.49999, 3.3, ETint::LightGrey},
    {TEXT("线，不会动。"), 0, -54., -114.89999, 3.3, ETint::LightGrey},
};

constexpr double NewHeightCm = 125.29999;

constexpr FLine TodayGreybox[] =
{
    {TEXT("铁丝网储物笼；竖井里的管线和爬"), 0, -54., -97.299993, 3.3, ETint::LightGrey},
    {TEXT("梯；卸货间的混凝土地面和平台"), 0, -54., -101.7, 3.3, ETint::LightGrey},
    {TEXT("边；门外的坡道和钠灯；卷帘门、"), 0, -54., -106.09999, 3.3, ETint::LightGrey},
    {TEXT("卸货调节板、链条护栏、风管、消"), 0, -54., -110.49999, 3.3, ETint::LightGrey},
    {TEXT("防水带箱、打卡钟这些还没做的新"), 0, -54., -114.89999, 3.3, ETint::LightGrey},
    {TEXT("道具。黑色人形是 Relay 的静态"), 0, -54., -119.3, 3.3, ETint::LightGrey},
    {TEXT("替身（2.05 米），只用来检查视"), 0, -54., -123.7, 3.3, ETint::LightGrey},
    {TEXT("线，不会动。"), 0, -54., -128.09999, 3.3, ETint::LightGrey},
};

constexpr double TodayHeightCm = 138.49999;

constexpr FRule Rules[] =
{
    {-47.625002, -6.715, 12.750001, 0.12, false},
    {-47.625002, -12.785, 12.750001, 0.12, false},
    {-41.31, -9.75, 0.12, 6.1899997, false},
    {-53.940004, -9.75, 0.12, 6.1899997, false},
    {-0.10000188, -65.3, 0.6, 91.599995, true},
};
