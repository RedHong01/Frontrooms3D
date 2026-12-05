using System;
using System.Collections.Generic;
using System.Globalization;
using System.Reflection;
using FrontRooms.Map;
using UnityEditor;
using UnityEngine;
using F = FrontRoomsWallFixtures;
using R = FrontRoomsWallFixtureRenderer;

internal static class FrontRoomsUnrealWallFixturesExporter
{
    public static Snapshot Capture(FrontRoomsMapWorld world, string sourceCommit)
    {
        if (F.Suppressed || !R.Enabled)
            throw new InvalidOperationException("The production wall fixture planner and renderer must be enabled.");

        var snapshot = new Snapshot
        {
            sourceCommit = sourceCommit,
            unityVersion = Application.unityVersion,
            quality = QualitySettings.names[QualitySettings.GetQualityLevel()],
            platform = Application.platform.ToString(),
            profile = AssetDatabase.GetAssetPath(world.Profile),
            seed = world.Seed,
            floor = world.RunFloor,
            builtChunkCount = world.BuiltChunkCount,
            buildRadius = world.BuildRadius,
            stage2ReceptacleCounter = F.StatStage2,
            spawn = world.transform.InverseTransformPoint(world.SpawnWorldPosition),
            player = world.transform.InverseTransformPoint(world.Player.position)
        };
        var sets = new List<FrontRoomsWallFixtureSet>();
        foreach (var set in FrontRoomsWallFixtureSet.Registry)
            if (set != null && set.isActiveAndEnabled && !set.isLocal && set.transform.IsChildOf(world.transform))
                sets.Add(set);
        sets.Sort((a, b) => a.coord.x == b.coord.x ? a.coord.y.CompareTo(b.coord.y) : a.coord.x.CompareTo(b.coord.x));

        var coordinates = new HashSet<GridCoord>();
        foreach (var set in sets)
        {
            if (!coordinates.Add(set.coord) || set.seed != world.Seed || set.extraCount < 0 || set.extraCount > set.fixtures.Count
                || !world.Cache.TryGetGenerated(set.coord, out var data))
                throw new InvalidOperationException("Inconsistent built wall fixture set at " + set.coord + ".");
            var entry = CaptureChunk(world, set, data);
            snapshot.chunks.Add(entry);
            snapshot.faceCount += entry.faces.Count;
            snapshot.fixtureCount += entry.fixtures.Count;
            snapshot.extraCount += entry.extraCount;
            snapshot.keepOutCount += entry.keepOuts.Count;
            snapshot.occluderCount += entry.occluders.Count;
            for (var i = 0; i < entry.fixtures.Count; i++)
            {
                var fixture = entry.fixtures[i];
                var rendered = entry.render[i];
                snapshot.fixtureCountsByKit[(int)fixture.kit]++;
                snapshot.fixtureCountsByClass[(int)fixture.cls]++;
                if (entry.visibleMask[i]) snapshot.visibleCount++;
                if (rendered.eligible) snapshot.drawableCount++;
                if (rendered.hidden) snapshot.rendererHiddenCount++;
                if (rendered.eligible && (!rendered.hidden) != entry.visibleMask[i])
                    snapshot.occlusionMismatchCount++;
                snapshot.screwCount += rendered.screws.Count;
                snapshot.attachmentCount += rendered.attachments.Count;
                if (i >= entry.fixtures.Count - entry.extraCount)
                {
                    if (fixture.face >= 0) snapshot.stage2ReceptacleCount++;
                    else snapshot.extraFloorFeedCount++;
                }
            }
        }

        if (snapshot.chunks.Count == 0 || snapshot.chunks.Count > snapshot.builtChunkCount
            || (!world.HasPoolPlan && snapshot.chunks.Count != snapshot.builtChunkCount)
            || snapshot.faceCount == 0 || snapshot.fixtureCount == 0 || snapshot.drawableCount == 0
            || snapshot.stage2ReceptacleCount + snapshot.extraFloorFeedCount != snapshot.extraCount)
            throw new InvalidOperationException("The settled campaign did not contain consistent live wall fixture counts.");
        return snapshot;
    }

    static Chunk CaptureChunk(FrontRoomsMapWorld world, FrontRoomsWallFixtureSet set, MapChunk data)
    {
        var entry = new Chunk
        {
            coord = set.coord,
            seed = set.seed,
            revision = data.revision,
            tier = data.tier,
            root = new Pose(world.transform.worldToLocalMatrix * set.transform.localToWorldMatrix),
            wallMatchLevel0 = set.wallMatchLevel0 != null ? set.wallMatchLevel0.name : "",
            wallMatchOffice = set.wallMatchOffice != null ? set.wallMatchOffice.name : "",
            faces = set.faces,
            fixtures = set.fixtures,
            extraCount = set.extraCount
        };
        foreach (var face in entry.faces)
            entry.faceEdgeIdHex.Add(unchecked((ulong)face.edgeId).ToString("x16", CultureInfo.InvariantCulture));
        foreach (var keepOut in set.keepOut)
        {
            entry.keepOuts.Add(new Box
            {
                min = new Vector3(keepOut.xz.xMin, keepOut.y0, keepOut.xz.yMin),
                max = new Vector3(keepOut.xz.xMax, keepOut.y1, keepOut.xz.yMax)
            });
        }
        foreach (var box in set.occluders)
            entry.occluders.Add(new Box { min = box.min, max = box.max });
        if (entry.fixtures.Count == 0) return entry;

        // Prepare is the real renderer's per-set cache update; it creates no draw calls.
        // The reflection stays on the Editor side because these render batches are not gameplay API.
        const BindingFlags CacheFields = BindingFlags.Instance | BindingFlags.NonPublic;
        typeof(R).GetMethod("Prepare", BindingFlags.Static | BindingFlags.NonPublic).Invoke(null, new object[] { set });
        var type = typeof(FrontRoomsWallFixtureSet);
        T Read<T>(string name) => (T)type.GetField(name, CacheFields).GetValue(set);
        var matrices = Read<Matrix4x4[]>("localMatrix");
        var recipes = Read<int[]>("recipe");
        var hidden = Read<bool[]>("hidden");
        var screws = Read<Matrix4x4[]>("screwLocal");
        var screwFirst = Read<int[]>("screwFirst");
        var screwCount = Read<byte[]>("screwCount");
        var attachments = Read<Matrix4x4[]>("attachLocal");
        var attachmentPivots = Read<Vector3[]>("attachPivot");
        var attachmentFirst = Read<int[]>("attachFirst");
        var attachmentCount = Read<byte[]>("attachCount");

        for (var i = 0; i < entry.fixtures.Count; i++)
        {
            var fixture = entry.fixtures[i];
            if (fixture.face < -1 || fixture.face >= entry.faces.Count)
                throw new InvalidOperationException($"Invalid wall fixture index or pose: {set.coord}, fixture {i}.");
            var draw = new RenderFixture
            {
                resolvedKit = R.DrawnKit(fixture.kit) ?? "",
                rootPose = new Pose(matrices[i]),
                eligible = recipes[3 * i] >= 0 || recipes[3 * i + 1] >= 0 || recipes[3 * i + 2] >= 0,
                hidden = hidden[i]
            };
            for (var screw = screwFirst[i]; screw < screwFirst[i] + screwCount[i]; screw++)
                draw.screws.Add(new Pose(screws[screw]));
            for (var item = attachmentFirst[i]; item < attachmentFirst[i] + attachmentCount[i]; item++)
            {
                var pivot = attachmentPivots[item];
                draw.attachments.Add(new Attachment
                {
                    // The renderer caches the tile cull point half way up its own unit length, and the strap at its origin.
                    kit = pivot.y > 0 ? R.ConduitKitName : R.StrapKitName,
                    rootPose = new Pose(attachments[item]),
                    kitCullPivot = pivot
                });
            }
            entry.visibleMask.Add(!set.Occluded(i));
            entry.render.Add(draw);
        }
        return entry;
    }

    [Serializable]
    internal sealed class Snapshot
    {
        public string schema = "frontrooms.unreal.wall-fixtures-oracle";
        public int schemaVersion = 1;
        public string sourceScene = "Assets/Scenes/FrontRooms3D.unity";
        public string coordinateSystem = "Unity +Y up, metres; chunk roots in map space; faces, fixtures and render poses in chunk space";
        public string sourceCommit, unityVersion, quality, platform, profile;
        public int rulesVersion = F.RulesVersion;
        public int seed, floor, builtChunkCount, buildRadius, stage2ReceptacleCounter;
        public Vector3 spawn, player;
        public bool occlusionEnabled = F.OcclusionEnabled;
        public string[] kitNames = F.KitNames;
        public string[] finishNames = Enum.GetNames(typeof(F.Finish));
        public string[] classNames = Enum.GetNames(typeof(F.FixtureClass));
        public string[] flagNames = Enum.GetNames(typeof(F.FixtureFlags));
        public int[] fixtureCountsByKit = new int[F.KitNames.Length];
        public int[] fixtureCountsByClass = new int[Enum.GetValues(typeof(F.FixtureClass)).Length];
        public int faceCount, fixtureCount, visibleCount, drawableCount, rendererHiddenCount, occlusionMismatchCount;
        public int keepOutCount, occluderCount, extraCount, stage2ReceptacleCount, extraFloorFeedCount, screwCount, attachmentCount;
        public List<Chunk> chunks = new List<Chunk>();
    }

    [Serializable]
    internal sealed class Chunk
    {
        public GridCoord coord;
        public int seed, revision, tier, extraCount;
        public Pose root;
        public string wallMatchLevel0, wallMatchOffice;
        public List<F.WallFace> faces;
        public List<string> faceEdgeIdHex = new List<string>();
        public List<F.Fixture> fixtures;
        public List<bool> visibleMask = new List<bool>();
        public List<RenderFixture> render = new List<RenderFixture>();
        public List<Box> keepOuts = new List<Box>(), occluders = new List<Box>();
    }

    [Serializable]
    internal struct Pose
    {
        public Vector3 position, scale;
        public Quaternion rotation;

        public Pose(Matrix4x4 matrix)
        {
            position = matrix.GetColumn(3);
            rotation = matrix.rotation;
            scale = matrix.lossyScale;
        }
    }

    [Serializable]
    internal struct Box { public Vector3 min, max; }

    [Serializable]
    internal sealed class RenderFixture
    {
        public string resolvedKit;
        public bool eligible, hidden;
        public Pose rootPose;
        public List<Pose> screws = new List<Pose>();
        public List<Attachment> attachments = new List<Attachment>();
    }

    [Serializable]
    internal struct Attachment
    {
        public string kit;
        public Pose rootPose;
        public Vector3 kitCullPivot;
    }
}
