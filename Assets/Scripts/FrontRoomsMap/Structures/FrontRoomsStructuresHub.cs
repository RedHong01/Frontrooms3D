using System.Text;
using FrontRooms.Map;
using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Scene 4's hub (key 0; PLAN 2.4, showcase_scenes/10 section 4): a Level 0 hall in the game's own finish (L0_Wallpaper,
/// L0_Carpet, L0_Ceiling on its 0.6 m grid, the game's square lamps at its lens drive, two L11 a cell), 8 x 5 cells at Standard
/// 2.9 m. The walker spawns on its south side facing an arc of nine pads, one per district in key order (SP1-SP6, the
/// pool route, the kit row, SP7), each under a placard with its key, name and one line on what to try. Beside the spawn: the
/// keys, and what is not in this scene. No picture: no render of the new districts exists yet.
/// </summary>
public sealed class FrontRoomsStructuresHub : FrontRoomsStructuresDistrict
{
    const float Width = 24f, Depth = 15f, Ceiling = ModuleUnits.StandardCeiling;
    static readonly Vector3 Spawn = new Vector3(0f, 0f, 1.5f);

    public FrontRoomsStructuresHub(Vector3 site) : base(0, "HUB", "大厅 · 场景 4：所有新结构", "每个编号的踏板通往一个区域；走上去按 E，或者直接按数字键。", site) { }

    public override void Build(FrontRoomsStructures host)
    {
        var root = Root;
        var mesh = new FrontRoomsStructuresMesh(root) { Ceiling = Site.y + Ceiling, Bevels = FrontRoomsStructuresAssets.NewFor(Key) };
        var wall = FrontRoomsPoolMaterials.Surface("L0_Wallpaper", new Color(.80f, .74f, .48f));
        var floor = FrontRoomsPoolMaterials.Surface("L0_Carpet", new Color(.55f, .49f, .30f));
        var ceiling = FrontRoomsPoolMaterials.Surface("L0_Ceiling", new Color(.86f, .83f, .70f));
        var hx = Width * .5f;
        var t = ModuleUnits.WallThickness;
        mesh.Box(new Vector3(0f, -ModuleUnits.FloorSlab * .5f, Depth * .5f), new Vector3(Width + t, ModuleUnits.FloorSlab, Depth + t), floor);
        mesh.Box(new Vector3(0f, Ceiling + ModuleUnits.CeilingSlab * .5f, Depth * .5f), new Vector3(Width + t, ModuleUnits.CeilingSlab, Depth + t), ceiling);
        mesh.Box(new Vector3(-hx, Ceiling * .5f, Depth * .5f), new Vector3(t, Ceiling, Depth + t), wall);
        mesh.Box(new Vector3(hx, Ceiling * .5f, Depth * .5f), new Vector3(t, Ceiling, Depth + t), wall);
        mesh.Box(new Vector3(0f, Ceiling * .5f, 0f), new Vector3(Width + t, Ceiling, t), wall);
        mesh.Box(new Vector3(0f, Ceiling * .5f, Depth), new Vector3(Width + t, Ceiling, t), wall);
        mesh.Finish("Hub", Meshes);

        // The game's square lamps, one lamp per cell (Q2, A111: two L11 on the cell's centre column's 2nd and 4th tiles, cell
        // z 0.9 and 2.1, as the map hangs them), on L03's point 0.3 m north of the cell centre, the spot 0.06 m under it (scene 4's
        // Light stays there: FrontRoomsStructuresKit.SquarePair); L03 there while Q2 is off or L11's kit is missing.
        for (var j = 0; j < 5; j++)
        for (var i = 0; i < 8; i++)
        {
            var c = new Vector3(-hx + (i + .5f) * MapGrid.CellSize, Ceiling, (j + .5f) * MapGrid.CellSize + ModuleUnits.TrofferOffsetZ);
            SquarePair(host, root, c, Key, false);
        }

        // The pads: an arc of radius 7 round the spawn, from 45 degrees west to 45 degrees east, in key order: inside the
        // spawn's +-54 degree view (review HUB missed 2: at +-70 SP1 and SP7 stood outside the arrival frame).
        var keys = new[] { 1, 2, 3, 4, 5, 6, 7, 8, 9 };
        for (var k = 0; k < keys.Length; k++)
        {
            var a = Mathf.Deg2Rad * (-45f + 90f * k / (keys.Length - 1));
            var dir = new Vector3(Mathf.Sin(a), 0f, Mathf.Cos(a));
            var padLocal = Spawn + dir * 7f;
            var d = host.District(keys[k]);
            if (d == null) continue;
            var ready = d.Available;
            var label = (d.Key == 8 ? "8" : d.Key.ToString()) + "  ·  " + d.Title + (ready ? "" : "（尚未搭建）");
            FrontRoomsStructuresSigns.MakePad(root, root.TransformPoint(padLocal), d.Key, label, ready ? new Color(.957f, .875f, .231f) * 1.6f : new Color(.35f, .35f, .35f));
            var body = d.Line + (ready ? "\n走上踏板按 E，或按 " + d.Key + "。" : "\n这一区还没有搭建（下一阶段：Spaces）。按 " + d.Key + " 会提示。");
            FrontRoomsStructuresSigns.Placard(root, root.TransformPoint(padLocal + dir * .9f + Vector3.up * 1.5f), root.TransformPoint(Spawn), d.Key + " · " + d.Code, d.Title + "\n" + body, Site.y);
        }

        // Beside the spawn, one each side, outside its view (74-101 degrees off it), each face's centre 2.50 m from the spawn's
        // eye (20_placard_type.md v2.4, E's FAR; was x 3.6, 3.61 m). The pads' placards are read standing on their pads (0.9 m).
        FrontRoomsStructuresSigns.Placard(root, root.TransformPoint(new Vector3(2.493f, 1.5f, 1.6f)), root.TransformPoint(Spawn), "按键",
            "数字键 1-6：六个区域（SP1-SP6）。7：泳池路线（游戏自己的地图代码）。8：模组件。9：SP7 会往后退的门（Run!）。0：回到大厅。\n"
            + "R：回到这一区的当前站点。[ 和 ]：上一个、下一个站点。L：这一区的灯光（夜景、停电）。V：变体。F：滑道里的水。\n"
            + "SP7 里另有 B、H、O、Y 四个键，见那里的牌子。C：换成 Relay 的体型（2.05 米），检查 Relay 能走的路。M：尺寸标记。G：说明面板。\n"
            + "走路、跑、慢走、E 都和游戏一样：WASD，左 Ctrl 跑，Shift 慢走。点击屏幕控制视角，Esc 放开鼠标。\n"
            + "要你决定的问题都有编号（比如 SP1-2），在对话里按编号告诉总控就行。"
            + (FrontRoomsStructuresAssets.New ? "\n; ：新旧结构资产对比（默认新的）。, . ：护栏竖条、灯会不会坏，按推荐做好。' / ：池边、弯墙瓷砖，泳池组做好才有变化。" : ""), Site.y);
        FrontRoomsStructuresSigns.Placard(root, root.TransformPoint(new Vector3(-2.493f, 1.5f, 1.6f)), root.TransformPoint(Spawn), "这里没有的东西",
            "V7（需要地图的回访变化，只在深层）；Run! 的猫道 G1、G2（你已否决）；r4t 和 LS12（10-31 已撤回）；滑梯的 B、C 两种支撑（你选了 A）；"
            + "61 §5 的其他滑梯样式（只有文字）；62、63 的家具方案（不是结构）；泳池的玩家水中动作（P2）和 Relay 进泳池（P3）还没做，"
            + "所以泳池路线里没有 Relay。", Site.y);

        Box = new Bounds(Site + new Vector3(0f, 1.5f, Depth * .5f), new Vector3(Width + 4f, 7f, Depth + 4f));
        LowestFloor = Site.y;
        Stops.Clear();
        Stops.Add(FrontRoomsStructuresStop.Facing("出生点", Site + Spawn, Site + Spawn + new Vector3(0f, 1.62f, 7f)));
    }

    /// <summary>
    /// The game's L03 troffer at a ceiling point (local), its lens at the map's Level 0 drive and the map's spot under it
    /// (162 / 96 degrees, Level 0's colour and intensity, range 10, shadows by the budget). Without the kit: a flat lens.
    /// </summary>
    public static void Troffer(FrontRoomsStructures host, Transform parent, Vector3 ceilingLocal, int district, bool view)
    {
        var root = new GameObject("Fixture (L03)");
        root.transform.SetParent(parent, false);
        root.transform.localPosition = ceilingLocal;
        var lensMaterial = FrontRoomsSurfaces.TryGet("Troffer_Lens");
        Renderer lens = null;
        var drive = Color.white * 2f;
        try
        {
            lens = FrontRoomsTrofferKit.Build(root.transform);
            if (lens != null) drive = FrontRoomsTrofferKit.LensDrive(lensMaterial);
        }
        catch (System.Exception e) { FrontRoomsPoolMaterials.LogOnce("troffer", "the troffer kit failed: " + e.Message); lens = null; }
        if (lens == null)
        {
            FrontRoomsPoolMaterials.LogOnce("troffer missing", "the L03 troffer kit is missing: a flat lens stands in.");
            var flat = GameObject.CreatePrimitive(PrimitiveType.Cube);
            flat.name = "Lens (flat stand-in)";
            Object.Destroy(flat.GetComponent<Collider>());
            flat.transform.SetParent(root.transform, false);
            flat.transform.localPosition = new Vector3(0f, -ModuleUnits.TrofferDrop, 0f);
            flat.transform.localScale = new Vector3(ModuleUnits.TrofferShort, ModuleUnits.TrofferLens, ModuleUnits.TrofferLong);
            lens = flat.GetComponent<MeshRenderer>();
            if (lensMaterial != null) lens.sharedMaterial = lensMaterial;
            lens.shadowCastingMode = ShadowCastingMode.Off;
            drive = lensMaterial != null && lensMaterial.HasProperty("_EmissionColor") ? lensMaterial.GetColor("_EmissionColor") : new Color(2.2f, 2.1f, 1.8f);
        }
        var light = HubLight(root.transform);
        host.Look.AddLamp(district, light, lens, drive, view);
    }

    /// <summary>
    /// Q2 (A111): the game's square lamps on the same ceiling point as Troffer (local; L03's point, the cell centre +
    /// TrofferOffsetZ): FrontRoomsStructuresKit.SquarePairRoot's two L11 (cell z 0.9 and 2.1), both at the map's Level 0 lens
    /// drive (L11's is L03's), and the same spot under the point (scene 4's Light stays there, FrontRoomsStructuresKit.SquarePair):
    /// one lamp in the Look with both lenses. Q2 off or L11's kit missing: Troffer, as before.
    /// </summary>
    public static void SquarePair(FrontRoomsStructures host, Transform parent, Vector3 ceilingLocal, int district, bool view)
    {
        var fixture = FrontRoomsStructuresKit.SquarePairRoot(parent, ceilingLocal, out var south, out var north);
        if (fixture == null)
        {
            Troffer(host, parent, ceilingLocal, district, view);
            return;
        }
        var drive = FrontRoomsTrofferKit.LensDrive(FrontRoomsSurfaces.TryGet("Troffer_Lens"));
        var light = HubLight(fixture.transform);
        host.Look.AddLamp(district, light, south, drive, view, north);
    }

    // The map's spot under a hub lamp's root, L03's and Q2's alike: 0.06 m under the ceiling point, straight down, 162 / 96
    // degrees, Level 0's colour and intensity, range 10, shadows by the budget.
    static Light HubLight(Transform root)
    {
        var lightGo = new GameObject("Light");
        lightGo.transform.SetParent(root, false);
        lightGo.transform.localPosition = new Vector3(0f, -ModuleUnits.LampDrop, 0f);
        lightGo.transform.localRotation = Quaternion.Euler(90f, 0f, 0f);
        var light = lightGo.AddComponent<Light>();
        FrontRoomsMapWorld.ShippedShadowFilter(light);
        light.type = LightType.Spot;
        light.spotAngle = 162f;
        light.innerSpotAngle = 96f;
        light.color = FrontRoomsTransitionLightLead.Level0Color;
        light.intensity = FrontRoomsTransitionLightLead.Level0Intensity;
        light.range = 10f;
        light.shadows = LightShadows.None;
        light.shadowStrength = .92f;
        light.shadowNearPlane = .1f;
        return light;
    }

    public override FrontRoomsStructuresLook.Preset PresetAt(Vector3 world) => FrontRoomsStructuresLook.Preset.Level0;

    public override void Guide(FrontRoomsStructures host, StringBuilder sb)
    {
        sb.AppendLine("大厅 · 场景 4：所有新结构");
        sb.AppendLine("这里的每一块地方都是能走进去的空间，不是图片。走一遍，然后在对话里告诉总控哪些放进游戏。");
        sb.AppendLine();
        foreach (var d in host.Districts)
        {
            if (d == this) continue;
            sb.Append(d.Key).Append("  ").Append(d.Title);
            if (!d.Available) sb.Append("（尚未搭建）");
            else if (d.Failed) sb.Append("（构建失败：").Append(d.Error).Append("）");
            sb.AppendLine();
        }
        sb.AppendLine();
        sb.AppendLine("每个区域的问题都有编号（比如 P-3、SP1-2），按编号回答即可。G 关掉这个面板。");
    }
}
