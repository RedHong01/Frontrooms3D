#if FRONTROOMS_RELAY_V2
using System;
using System.Collections.Generic;
using System.IO;
using System.Reflection;
using FrontRooms.Map;
using UnityEngine;

public static class FrontRoomsUnrealRelayPursuitOracle
{
    const float Dt = 1f / 60f;
    const int FrameCount = 360, CaseCount = 12;
    const BindingFlags PrivateInstance = BindingFlags.Instance | BindingFlags.NonPublic;
    static readonly Type Hunter = typeof(FrontRoomsMapHunter);

    static readonly MethodInfo TickSight = Method("TickSightV2");
    static readonly MethodInfo TickChase = Method("TickChaseV2");
    static readonly MethodInfo ChaseField = Method("ChaseFieldMetresV2");
    static readonly MethodInfo CanTouch = Method("TouchesV2");
    static readonly MethodInfo EnsureField = Method("EnsurePlayerField");
    static readonly MethodInfo SetState = Method("SetState");
    static readonly MethodInfo BeginSafeDoor = Method("BeginSafeDoor");
    static readonly FieldInfo Clock = Field("clock"), Position = Field("position"), LastSeen = Field("lastSeen"), LastSeenTime = Field("lastSeenTime");
    static readonly FieldInfo Fading = Field("fadingV2"), HardEnd = Field("hardEndV2"), LoseCap = Field("chaseLoseCapV2");
    static readonly FieldInfo FarUnseen = Field("farUnseenV2"), ReplanLeft = Field("replanTimer");
    static readonly FieldInfo CautiousUsed = Field("cautiousUsedV2"), SightSearch = Field("sightSearchV2"), CautiousLook = Field("cautiousLookV2");
    static readonly FieldInfo SafeDoor = Field("safeDoor");
    static readonly PropertyInfo Sees = Hunter.GetProperty("SeesPlayer");
    static readonly PropertyInfo PathDistance = Hunter.GetProperty("PathDistanceToPlayer");
    static readonly PropertyInfo OpeningCost = Hunter.GetProperty("PathOpeningCost");
    static readonly object SafeDoorNone = Enum.Parse(SafeDoor.FieldType, "None");

    public static void Export()
    {
        var args = Environment.GetCommandLineArgs();
        var outIndex = Array.IndexOf(args, "-frontroomsRelayPursuitOut");
        if (outIndex < 0 || outIndex + 1 >= args.Length)
            throw new ArgumentException("Pass -frontroomsRelayPursuitOut <directory>.");
        var output = Path.GetFullPath(args[outIndex + 1]);
        Directory.CreateDirectory(output);
        var roots = new List<GameObject>();
        try
        {
            var makeWorld = typeof(FrontRoomsMapInteractionTests).GetMethod("World", BindingFlags.Static | BindingFlags.NonPublic);
            var world = (FrontRoomsMapWorld)makeWorld.Invoke(null, new object[] { roots, FrontRoomsLevelProfiles.Resolve(), -91f, "Relay pursuit differential" });
            world.BuildForCapture();
            var plan = FrontRoomsExitPlanner.ChooseExit(world.Cache, new CellRect(0, 0, 0, 0), world.CellOf(world.SpawnWorldPosition),
                world.Seed, FrontRoomsExitPlanner.Floor1BandMin, FrontRoomsExitPlanner.Floor1BandMax);
            if (!plan.found) throw new InvalidOperationException("An authentic EXIT approach is required for the pursuit fixture.");
            world.SetExitArea(plan.exitCell);
            var anchor = FindOpenCentre(world);
            using var writer = new BinaryWriter(File.Create(Path.Combine(output, "relay-pursuit.bin")));
            // 0x46525031 was the revision before the encounter pace: a longer gate and no learning window.
            writer.Write(0x46525032u);
            writer.Write(CaseCount);
            writer.Write(FrameCount);
            for (var row = 0; row < CaseCount; row++)
                Drive(world, anchor, row, writer);
            Debug.Log("[RelayPursuitOracle] wrote " + (CaseCount * FrameCount) + " source hunter frames to " + output);
        }
        finally
        {
            foreach (var root in roots)
                if (root != null) UnityEngine.Object.DestroyImmediate(root);
        }
    }

    static MethodInfo Method(string method) => Hunter.GetMethod(method, PrivateInstance)
        ?? throw new MissingMethodException(Hunter.Name, method);

    static FieldInfo Field(string field) => Hunter.GetField(field, PrivateInstance)
        ?? throw new MissingFieldException(Hunter.Name, field);

    static Vector3 FindOpenCentre(FrontRoomsMapWorld world)
    {
        var spawn = world.CellOf(world.SpawnWorldPosition);
        for (var y = spawn.y - 12; y <= spawn.y + 12; y++)
        for (var x = spawn.x - 12; x <= spawn.x + 12; x++)
        {
            var cell = new GridCoord(x, y);
            if (!world.IsBuilt(cell) || world.InStartArea(cell) || world.InStairwell(cell)) continue;
            var point = world.CellCenter(cell);
            var h = new FrontRoomsMapHunter(world, null, null, null, 13);
            h.DebugPlace(point);
            if ((bool)CanTouch.Invoke(h, new object[] { cell, cell, point + Vector3.forward * 1.2f })) return point;
        }
        throw new InvalidOperationException("A clear authored cell for the touch case is required.");
    }

    static int Motion(object state)
    {
        return state.ToString() switch
        {
            "Dormant" => 0, "Away" => 1, "Arrive" => 2, "Listen" => 3, "Hunt" => 4, "Search" => 5,
            "Wander" => 6, "Chase" => 7, "BreakDoor" => 8, "Withdraw" => 9,
            _ => throw new InvalidOperationException("Unknown hunter state: " + state)
        };
    }

    static void Drive(FrontRoomsMapWorld world, Vector3 anchor, int row, BinaryWriter writer)
    {
        var h = new FrontRoomsMapHunter(world, null, null, null, 31 + row);
        var tiers = FrontRoomsTierRules.DefaultsV2();
        var tier = row % tiers.Length;
        h.TierV2 = tiers[tier];
        h.DebugPlace(anchor);
        if (row == 3)
            SetState.Invoke(h, new[] { Enum.Parse(h.State.GetType(), "Withdraw") });
        var calls = 0;
        var starts = 0;
        var almost = 0;
        h.TargetAcquired += _ => calls++;
        h.ChaseStarted += _ => starts++;
        h.AlmostSeen += _ => almost++;
        var clock = 0f;
        for (var frame = 0; frame < FrameCount; frame++)
        {
            clock += Dt;
            Clock.SetValue(h, clock);
            Position.SetValue(h, anchor);
            var motion = Motion(h.State);
            var distance = row switch
            {
                0 => 5f, 1 => 10.5f, 2 => 1.2f,
                3 => frame < 155 ? 8f : 5f,
                4 => 10f,
                5 => 150f,
                6 => 8f,
                8 => frame < 200 ? 10.5f : 8f,
                9 => 9.5f,
                10 => frame < 90 ? 8.5f : frame < 200 ? 12f : 8.9f,
                11 => 14f,
                _ => 5f
            };
            var feet = anchor + Vector3.forward * distance;
            var eye = feet + Vector3.up * 1.6f;
            var sanctuary = row == 2 && frame >= 180 && frame < 250;
            var exit = row == 7 && frame >= 170 && frame < 190;
            sanctuary |= exit;
            var fading = row == 3;
            var hard = row == 3 && frame >= 280;
            var sees = row switch
            {
                0 => frame < 310,
                1 => frame < 100 || frame >= 200,
                2 => false,
                3 => frame < 280,
                4 => frame < 30 || (frame >= 95 && frame < 129) || (frame >= 170 && frame < 206),
                5 => false,
                6 => frame < 105 || frame >= 200,
                _ => true
            };
            var gateOverride = row != 0 && row != 5 && row != 8 && row != 10;
            // Until the player has learned the warnings the meter stops short beyond the near lock-on.
            var learning = row switch { 8 => true, 9 => frame < 150, 10 => frame >= 60, 11 => frame < 240, _ => false };
            var path = row == 5 ? (frame < 120 ? 16f : frame < 220 ? 27f : frame < 319 ? 38f : float.PositiveInfinity)
                : row == 6 && frame >= 105 && frame < 200 ? 27f : 15f;
            var loseCap = row == 1 && frame >= 120 && frame < 140 ? 1f : -1f;
            Fading.SetValue(h, fading);
            HardEnd.SetValue(h, hard);
            LoseCap.SetValue(h, loseCap);
            h.GateOpenForTools = gateOverride;
            h.LearningWindow = learning;
            var myCell = world.CellOf(anchor);
            var playerCell = world.CellOf(feet);

            // Set the metric at the game's warning boundary and drive the actual source stage updater.
            var straight = Vector3.Distance(anchor, feet);
            h.DebugWarnSample(Mathf.Min(path, 3f * straight), Dt);
            PathDistance.SetValue(h, path);
            OpeningCost.SetValue(h, 0f);
            EnsureField.Invoke(h, new object[] { playerCell });
            var beforeCalls = calls;
            var beforeStarts = starts;
            var beforeAlmost = almost;
            var touch = (bool)CanTouch.Invoke(h, new object[] { myCell, playerCell, feet });
            var hadSafeDoor = !SafeDoorNone.Equals(SafeDoor.GetValue(h));
            var used = (bool)CautiousUsed.GetValue(h);
            var fullSightSearch = (bool)SightSearch.GetValue(h) && !(bool)CautiousLook.GetValue(h);
            var exitStarted = exit && motion == 7;
            if (exitStarted) BeginSafeDoor.Invoke(h, null);
            Sees.SetValue(h, sees && !sanctuary);
            if ((sees && !sanctuary) || (touch && !sanctuary))
            {
                LastSeen.SetValue(h, feet);
                LastSeenTime.SetValue(h, clock);
            }
            TickSight.Invoke(h, new object[] { Dt, myCell, playerCell, feet, eye, sanctuary });

            var sightMotion = Motion(h.State);
            var chaseField = (float)ChaseField.Invoke(h, new object[] { myCell });
            var stepChase = sightMotion == 7 && !h.LockingOn && !h.AlmostStopped;
            var shouldPlan = stepChase && (float)ReplanLeft.GetValue(h) - Dt <= 0f;
            if (stepChase)
                TickChase.Invoke(h, new object[] { Dt, myCell, playerCell, feet });
            var finalMotion = Motion(h.State);
            var flat = feet - anchor;
            flat.y = 0f;
            var flatAfter = feet - h.Position;
            flatAfter.y = 0f;
            var resumedChase = stepChase && finalMotion != 8;
            var lost = stepChase && finalMotion != 7 && finalMotion != 8;

            writer.Write(motion);
            writer.Write(tier + 1);
            writer.Write(feet.x);
            writer.Write(feet.y);
            writer.Write(feet.z);
            writer.Write(Vector3.Distance(anchor + Vector3.up * 1.6f, eye));
            writer.Write(straight);
            writer.Write(flat.magnitude);
            writer.Write(path);
            writer.Write(chaseField);
            writer.Write(loseCap);
            writer.Write(flatAfter.magnitude);
            var flags = (sees ? 1 : 0) | (touch ? 2 : 0) | (sanctuary ? 4 : 0) | (exit ? 8 : 0)
                | (hadSafeDoor ? 16 : 0) | (fading ? 32 : 0) | (hard ? 64 : 0) | (gateOverride ? 128 : 0)
                | (fullSightSearch ? 256 : 0) | (used ? 512 : 0) | (resumedChase ? 1024 : 0) | (learning ? 2048 : 0);
            writer.Write(flags);
            writer.Write(h.WarnStage);
            writer.Write(h.WarnRunSeconds);
            writer.Write(h.WarnStage2RunSeconds);
            writer.Write(h.Spotting);
            writer.Write(h.LockHoldLeft);
            writer.Write(h.LoseMeter);
            writer.Write((float)FarUnseen.GetValue(h));
            writer.Write(h.LastGateHoldSeconds);
            writer.Write(h.LastLockOnHoldSeconds);
            writer.Write(h.LastChaseStartMetres);
            writer.Write(h.GateHolds);
            writer.Write(finalMotion);
            var events = (h.LockedOn ? 1 : 0) | (h.AlmostStopped ? 2 : 0) | (calls > beforeCalls ? 4 : 0)
                | (starts > beforeStarts ? 8 : 0) | (almost > beforeAlmost ? 16 : 0) | (shouldPlan ? 32 : 0) | (lost ? 64 : 0)
                | (exitStarted ? 128 : 0);
            writer.Write(events);
        }
    }
}
#endif
