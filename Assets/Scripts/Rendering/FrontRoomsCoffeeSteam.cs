using UnityEngine;
using UnityEngine.Rendering;

/// <summary>
/// Hot coffee (the 12-17 round; 一楼遭遇's floor-1 set piece: someone was just here). On a Kit_CoffeeCup (the 8 oz foam cup of
/// Tools/Blender/frontrooms_kit/assets/station_desk_small.py: its coffee 59.5 mm up, Ø 62 mm, the rim at 96.5 mm), a slow steam
/// wisp rises from the coffee, out over the rim and about 0.22 m up, thinning as it goes: three soft curls on one camera-facing
/// card, advected noise in FrontRooms/CoffeeSteam, lit only by the room's ambient light (never brighter than the room: nothing
/// here glows, A24's spirit). <see cref="Heat"/> 0..1 scales its density and height; <see cref="CoolOver"/> lets it fade (a cup going
/// cold). Game time: a paused world holds the wisp still. Cost: one 4-vertex card and one transparent draw; WebGL and phones the same.
/// </summary>
[DisallowMultipleComponent]
public sealed class FrontRoomsCoffeeSteam : MonoBehaviour
{
    /// <summary>Where the coffee is in the cup kit (local), and the wisp card's width and height (m).</summary>
    public static readonly Vector3 CoffeeSurface = new Vector3(0f, .0595f, 0f);
    public const float CardWidth = .16f, CardHeight = .26f;
    const string ShaderPath = "Rendering/FrontRoomsCoffeeSteam";

    /// <summary>0 cold (no steam) .. 1 fresh.</summary>
    public float Heat { get; private set; } = 1f;

    static Material shared;
    static Mesh card;
    static readonly int HeatId = Shader.PropertyToID("_Heat"), ClockId = Shader.PropertyToID("_SteamClock"), SeedId = Shader.PropertyToID("_Seed");

    MeshRenderer wisp;
    MaterialPropertyBlock block;
    float clock, coolFrom, coolSeconds, coolT;
    bool cooling;

    /// <summary>Hot coffee on a cup kit (idempotent): the wisp at heat01.</summary>
    public static FrontRoomsCoffeeSteam Attach(GameObject coffeeCupKit, float heat01 = 1f)
    {
        if (coffeeCupKit == null) return null;
        var s = coffeeCupKit.GetComponent<FrontRoomsCoffeeSteam>();
        if (s == null) s = coffeeCupKit.AddComponent<FrontRoomsCoffeeSteam>();
        s.Make();
        s.SetHeat(heat01);
        return s;
    }

    /// <summary>The heat now (0..1); stops a cooling under way.</summary>
    public void SetHeat(float heat01)
    {
        cooling = false;
        Heat = Mathf.Clamp01(heat01);
        Apply();
    }

    /// <summary>Cool from the heat now to 0 over this many seconds (the wisp thins and stops).</summary>
    public void CoolOver(float seconds)
    {
        coolFrom = Heat;
        coolSeconds = Mathf.Max(.01f, seconds);
        coolT = 0f;
        cooling = true;
    }

    void Make()
    {
        if (wisp != null) return;
        if (shared == null)
        {
            var shader = Resources.Load<Shader>(ShaderPath);
            if (shader == null) { Debug.LogWarning("[FrontRoomsCoffeeSteam] Resources/" + ShaderPath + " is missing: no steam."); return; }
            shared = new Material(shader) { name = "FrontRooms coffee steam" };
        }
        var go = new GameObject("coffee steam");
        go.layer = gameObject.layer;
        go.transform.SetParent(transform, false);
        go.transform.localPosition = CoffeeSurface;
        go.AddComponent<MeshFilter>().sharedMesh = Card();
        wisp = go.AddComponent<MeshRenderer>();
        wisp.sharedMaterial = shared;
        wisp.shadowCastingMode = ShadowCastingMode.Off;
        wisp.receiveShadows = false;
        wisp.lightProbeUsage = LightProbeUsage.BlendProbes;
        wisp.reflectionProbeUsage = ReflectionProbeUsage.Off;
        wisp.motionVectorGenerationMode = MotionVectorGenerationMode.ForceNoMotion;
        block = new MaterialPropertyBlock();
        var p = transform.position;
        block.SetFloat(SeedId, Mathf.Repeat(p.x * 1.37f + p.z * 2.11f, 17f));
        Apply();
    }

    // A card standing on the coffee: x across (-w/2..w/2), y up (0..h); the shader turns it to the camera about its vertical
    // axis. Its bounds reach a little past the card so a turned card is never culled early.
    static Mesh Card()
    {
        if (card != null) return card;
        card = new Mesh { name = "FrontRooms coffee steam card" };
        var w = CardWidth * .5f;
        card.vertices = new[] { new Vector3(-w, 0f, 0f), new Vector3(w, 0f, 0f), new Vector3(w, CardHeight, 0f), new Vector3(-w, CardHeight, 0f) };
        card.uv = new[] { new Vector2(0f, 0f), new Vector2(1f, 0f), new Vector2(1f, 1f), new Vector2(0f, 1f) };
        card.triangles = new[] { 0, 1, 2, 0, 2, 3 };
        card.RecalculateNormals();
        card.bounds = new Bounds(new Vector3(0f, CardHeight * .5f, 0f), new Vector3(CardWidth, CardHeight, CardWidth));
        return card;
    }

    void Apply()
    {
        if (wisp == null) return;
        wisp.enabled = Heat > .002f;
        block.SetFloat(HeatId, Heat);
        block.SetFloat(ClockId, clock);
        wisp.SetPropertyBlock(block);
    }

    void Update()
    {
        var dt = Time.deltaTime;
        if (dt <= 0f || wisp == null) return;
        clock = (clock + dt) % 600f;
        if (cooling)
        {
            coolT += dt;
            var k = Mathf.Clamp01(coolT / coolSeconds);
            Heat = coolFrom * (1f - k * k * (3f - 2f * k));
            if (k >= 1f) cooling = false;
        }
        Apply();
    }
}
