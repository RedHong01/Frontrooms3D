using System;
using UnityEditor;
using UnityEngine;
using UnityEngine.Experimental.Rendering;
using UnityEngine.Rendering;
using Object = UnityEngine.Object;

/// <summary>
/// EditMode tests of the caught TV's stage (Scripts/Input/CaughtTv/FrontRoomsCaughtTvPlan.cs and FrontRoomsCaughtTvStage.cs): no game, no
/// run, no scene of its own, no sound.
/// Covered, for the three sets: every kit with its screen slot, every surface and both shaders are in Resources and the shaders compile;
/// in seven window shapes the raster's edge (the glass shader's own formula) lies outside the first frame, and what the stage draws of a
/// made-up world, as a wide frame of the field it asks for shows it, is pixel by pixel the frame the game camera had; the words' points
/// on the glass at the first and the last frame; Resize; the world's render settings and the two shader globals back as they were after
/// a frame; Build, Shoot, Resize, Warm and Dispose leave no object, mesh, material or texture behind.
/// Batch: -executeMethod FrontRoomsCaughtTvStageTests.RunBatch -quit (throws on FAIL). It draws, so with graphics:
/// fr test map FrontRoomsCaughtTvStageTests --graphics. Editor script: ASCII, no tuples.
/// </summary>
public static class FrontRoomsCaughtTvStageTests
{
    // 16:9, 16:10, 4:3, 21:9, 32:9, 5:4 and an upright window, small: only the shape counts.
    static readonly Vector2Int[] Shapes =
    {
        new Vector2Int(240, 135), new Vector2Int(240, 150), new Vector2Int(180, 135), new Vector2Int(320, 135), new Vector2Int(480, 135),
        new Vector2Int(175, 140), new Vector2Int(135, 240),
    };

    const float GameFov = 76f;

    static int checks;

    [MenuItem("FrontRooms/Map/Test caught TV stage")]
    public static void Run() => Execute();

    public static void RunBatch() => Execute();

    static void Execute()
    {
        if (SystemInfo.graphicsDeviceType == GraphicsDeviceType.Null)
            throw new Exception("[CaughtTvStageTests] FAIL: no graphics device (fr test map FrontRoomsCaughtTvStageTests --graphics)");
        var later = ShaderUtil.allowAsyncCompilation;
        ShaderUtil.allowAsyncCompilation = false;       // else the first pictures are the Editor's stand-in
        try { All(); }
        finally { ShaderUtil.allowAsyncCompilation = later; }
    }

    static void All()
    {
        checks = 0;
        var sets = (FrontRoomsCaughtTvSet[])Enum.GetValues(typeof(FrontRoomsCaughtTvSet));

        foreach (var name in new[] { "FrontRoomsCaughtTvGlass", "FrontRoomsCaughtTvDark" })
            Check("shader " + name + " is in Resources and compiles", () =>
            {
                var s = Resources.Load<Shader>("Input/CaughtTv/" + name);
                return s != null && s.isSupported && !ShaderUtil.ShaderHasError(s) && Shader.Find(s.name) == s;
            });

        foreach (var set in sets)
        {
            var p = FrontRoomsCaughtTvPlan.For(set);
            Check(set + ": the plan's kits, the screen slot and the surfaces are in Resources", () =>
            {
                var ok = p.Set == set && HasScreen(p.Tv.Kit);
                foreach (var k in p.Props) ok &= FrontRoomsKitLibrary.Has(k.Kit);
                foreach (var s in new[] { p.Wall, p.Floor, p.Ceiling, "Cove_Base" }) ok &= s == null || Resources.Load<Material>("Surfaces/" + s) != null;
                return ok;
            });
            Check(set + ": in every shape the raster's edge lies outside the first frame (within a pixel of 1080 lines)", () =>
            {
                var worst = float.MinValue;
                foreach (var shape in Shapes) worst = Mathf.Max(worst, EdgeInside(p, shape.x / (float)shape.y));
                Debug.Log("[CaughtTvStageTests] " + set + ": the raster's edge at most " + worst.ToString("0.00") + " px inside a frame of 1080 lines");
                return worst < 1f;
            });
        }

        // once round first, so what Unity and URP keep for themselves is there before anything is counted
        Check("Warm draws each set", () => { var ok = true; foreach (var set in sets) ok &= FrontRoomsCaughtTvStage.Warm(set); return ok; });
        var before = Left();
        var objects = Resources.FindObjectsOfTypeAll<Transform>().Length;
        foreach (var set in sets) OneSet(set);
        Check("Warm, Build, Shoot, Resize and Dispose leave nothing behind", () =>
        {
            foreach (var set in sets) FrontRoomsCaughtTvStage.Warm(set);
            return before == 0 && Left() == 0 && Resources.FindObjectsOfTypeAll<Transform>().Length == objects;
        });
        Debug.Log("[CaughtTvStageTests] PASS: " + checks + " checks");
    }

    static void OneSet(FrontRoomsCaughtTvSet set)
    {
        var parent = new GameObject("CAUGHT TV STAGE TEST") { hideFlags = HideFlags.HideAndDontSave };
        var p = FrontRoomsCaughtTvPlan.For(set);
        var stage = FrontRoomsCaughtTvStage.Build(parent.transform, p, Shapes[0]);
        try
        {
            Check(set + ": it builds, with the game camera's own formats at 4 samples", () => stage != null && stage.Plan == p && stage.Out.width == Shapes[0].x
                && stage.Out.graphicsFormat == GraphicsFormat.B10G11R11_UFloatPack32 && stage.Out.antiAliasing == 4);
            Check(set + ": Resize makes a new target of the new shape", () =>
            {
                var ok = stage.Resize(Shapes[2]) && stage.Out.width == Shapes[2].x && stage.Out.height == Shapes[2].y;
                return ok && stage.Resize(Shapes[0]);
            });
            Check(set + ": the first frame is the frame the game camera had, in every shape", () =>
            {
                var worst = 0f;
                parent.SetActive(false);        // a second stage stands in the same place meanwhile
                foreach (var shape in Shapes) worst = Mathf.Max(worst, FirstFrame(p, shape));
                parent.SetActive(true);
                Debug.Log("[CaughtTvStageTests] " + set + ": the first frame at most " + (worst * 255f).ToString("0.0") + " / 255 off the game's own");
                return worst < 5f / 255f;
            });
            Check(set + ": a frame gives the render settings and the two globals back as they were", () =>
            {
                Shader.SetGlobalVector("_FR_WayOrigin", new Vector4(6f, 9f, 3f, 1f));
                Shader.SetGlobalFloat("_FR_SubCount", 2f);
                var mode = RenderSettings.ambientMode; var probe = RenderSettings.ambientProbe; var sky = RenderSettings.ambientLight;
                float fog = RenderSettings.fogDensity, mirror = RenderSettings.reflectionIntensity; var on = RenderSettings.fog;
                stage.Shoot(2f, Texture2D.whiteTexture);
                var ok = RenderSettings.ambientMode == mode && RenderSettings.ambientProbe == probe && RenderSettings.ambientLight == sky && RenderSettings.fogDensity == fog
                    && RenderSettings.reflectionIntensity == mirror && RenderSettings.fog == on
                    && Shader.GetGlobalVector("_FR_WayOrigin") == new Vector4(6f, 9f, 3f, 1f) && Shader.GetGlobalFloat("_FR_SubCount") == 2f;
                Shader.SetGlobalVector("_FR_WayOrigin", Vector4.zero);
                Shader.SetGlobalFloat("_FR_SubCount", 0f);
                return ok;
            });
            Check(set + ": the glass's points stand where the first frame had them, and its middle where the plan ends it", () =>
            {
                var aspect = Shapes[0].x / (float)Shapes[0].y;
                stage.Shoot(0f, Texture2D.whiteTexture);
                var first = p.First(aspect);
                var uv = new Vector2(.3f, .4f);
                var want = new Vector2(.5f + .5f * ((uv.x * 2f - 1f) / .75f) * p.FaceAspect * first / aspect, .5f + .5f * (uv.y * 2f - 1f) * first);
                var ok = (stage.FromGlass(uv) - want).magnitude < .002f;
                stage.Still = true;
                stage.Shoot(0f, Texture2D.whiteTexture);
                return ok && (stage.FromGlass(new Vector2(.5f, .5f)) - new Vector2(.5f + p.EndAt.x / aspect, .5f + p.EndAt.y)).magnitude < .015f;
            });
        }
        finally
        {
            if (stage != null) stage.Dispose();
            Object.DestroyImmediate(parent);
        }
    }

    // The raster's edge as the glass shader draws it (SdTube), along the frame's border at since 0: the most it lies inside, in pixels of
    // 1080 lines (negative: outside).
    static float EdgeInside(FrontRoomsCaughtTvPlan p, float aspect)
    {
        const int steps = 64;
        var first = p.First(aspect);
        var worst = float.MinValue;
        for (var i = -steps; i <= steps; i++)
        {
            var a = i / (float)steps;
            worst = Mathf.Max(worst, Mathf.Max(Tube(p, a * aspect / first, 1f / first), Tube(p, aspect / first, a / first)));
        }
        return worst * first * 540f;
    }

    static float Tube(FrontRoomsCaughtTvPlan p, float x, float y)
    {
        float bx = p.FaceAspect - p.Margin - p.Bow, by = 1f - p.Margin - p.Bow;
        float tx = Mathf.Clamp01(Mathf.Abs(x) / bx), ty = Mathf.Clamp01(Mathf.Abs(y) / by);
        var q = new Vector2(Mathf.Abs(x) - bx - p.Bow * (1f - ty * ty) + p.Corner, Mathf.Abs(y) - by - p.Bow * (1f - tx * tx) + p.Corner);
        return Vector2.Max(q, Vector2.zero).magnitude + Mathf.Min(Mathf.Max(q.x, q.y), 0f) - p.Corner;
    }

    static bool HasScreen(string kit)
    {
        var model = FrontRoomsKitLibrary.Model(kit);
        if (model == null) return false;
        foreach (var r in model.GetComponentsInChildren<Renderer>(true))
            foreach (var m in r.sharedMaterials) if (m != null && m.name.Contains("ScreenCRT")) return true;
        return false;
    }

    // A made-up world, its light over the directions a camera sees (tangents from the middle of the view, x right, y up).
    static float World(float x, float y) { return .35f + .22f * Mathf.Sin(9f * x + 1f) * Mathf.Cos(7f * y) + .10f * Mathf.Sin(31f * x - 13f * y); }

    // The most any pixel of the first frame is off the game's own frame, as the glass shows that one (by eye: the root of the light, with the
    // old set's gain of .20 and its corners of .15).
    static float FirstFrame(FrontRoomsCaughtTvPlan plan, Vector2Int shape)
    {
        var stage = FrontRoomsCaughtTvStage.Build(null, plan, shape);
        var wide = new Texture2D(shape.x * 2, shape.y * 2, TextureFormat.RGBA32, false, false);
        try
        {
            float aspect = shape.x / (float)shape.y, game = Mathf.Tan(GameFov * .5f * Mathf.Deg2Rad), field = Mathf.Tan(stage.WideFov(GameFov) * .5f * Mathf.Deg2Rad);
            var px = new Color[wide.width * wide.height];
            for (var i = 0; i < px.Length; i++)
            {
                float x = (i % wide.width + .5f) / wide.width * 2f - 1f, y = (i / wide.width + .5f) / wide.height * 2f - 1f;
                var v = Mathf.LinearToGammaSpace(World(x * aspect * field, y * field));
                px[i] = new Color(v, v, v, 1f);
            }
            wide.SetPixels(px);
            wide.Apply(false);
            stage.Shoot(0f, wide);
            var got = Read(stage.Out);
            var worst = 0f;
            for (var i = 0; i < got.Length; i++)
            {
                float x = (i % shape.x + .5f) / shape.x * 2f - 1f, y = (i / shape.x + .5f) / shape.y * 2f - 1f;
                var want = Mathf.Min(1f, Mathf.Sqrt(World(x * aspect * game, y * game)) * 1.2f) * (1f - .15f * 1.6f * (x * x + y * y) * .25f);
                worst = Mathf.Max(worst, Mathf.Abs(Mathf.Sqrt(Mathf.Max(0f, got[i].g)) - want));
            }
            return worst;
        }
        finally { stage.Dispose(); Object.DestroyImmediate(wide); }
    }

    static Color[] Read(RenderTexture source)
    {
        var plain = RenderTexture.GetTemporary(source.width, source.height, 0, RenderTextureFormat.ARGBFloat, RenderTextureReadWrite.Linear);
        Graphics.Blit(source, plain);
        var active = RenderTexture.active;
        RenderTexture.active = plain;
        var t = new Texture2D(source.width, source.height, TextureFormat.RGBAFloat, false, true);
        t.ReadPixels(new Rect(0, 0, t.width, t.height), 0, 0);
        RenderTexture.active = active;
        RenderTexture.ReleaseTemporary(plain);
        var px = t.GetPixels();
        Object.DestroyImmediate(t);
        return px;
    }

    // our meshes, materials and textures that are still alive: every one is named "caught tv ..."
    static int Left()
    {
        var n = 0;
        foreach (var type in new[] { typeof(Mesh), typeof(Material), typeof(RenderTexture) })
            foreach (var o in Resources.FindObjectsOfTypeAll(type)) if (o.name.StartsWith("caught tv", StringComparison.Ordinal)) n++;
        return n;
    }

    static void Check(string name, Func<bool> test)
    {
        checks++;
        bool ok;
        try { ok = test(); }
        catch (Exception e) { throw new Exception("[CaughtTvStageTests] FAIL: " + name + " (" + e.GetType().Name + ": " + e.Message + ")\n" + e.StackTrace); }
        if (!ok) throw new Exception("[CaughtTvStageTests] FAIL: " + name);
        Debug.Log("[CaughtTvStageTests] ok: " + name);
    }
}
