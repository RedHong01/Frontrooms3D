using FrontRooms.Map;
using UnityEngine;

// The whole screen, in two steps (FrontRoomsWarnScreen.shader draws it):
// 1. The player stands wholly in the black and white: the screen grows old from the bottom up, pixel by pixel, and stays a black and white tube (Red 2026-12-19 23:5x: 「每一个像素都在老化变旧，然后变成那个时代的那种
//    显像管」). Leaving it, the clock runs back, faster: the top turns new first.
// 2. Nearer the Relay the picture lies more and more on the pane of the caught TV, so that the catch is its last step: its own way to the player, 18 m to 3 m, only in the black and white and only
//    once the screen is old.
// A little of it before both: from about 20 m straight the lines bend at the picture's sides. One value for the whole screen each: it never says where the Relay is (RULES 11).
// While the phone is in hand the picture lies flat (no pane, no bend, by the phone's own raise): its screen is a layer of its own over the finished picture and would slide against its frame.
// Reduce Flashing: no lamps and no grille, the colour goes evenly; no bend. Reduce Motion: no bend, and the pane stays flat.
public sealed partial class FrontRoomsWarnLook
{
    struct Age
    {
        public float pixel, climb, life, wander, strength, colour, relief, dead, rest, keep, grille, line, one, bw;
        public float Total => .15f + climb + 1.15f * life + 1.34f * wander + .35f;
    }

    static readonly Age Calm = new Age { pixel = 9f, climb = .6f, life = 1.6f, wander = .10f, strength = .001f, rest = .015f, grille = .02f, line = 3f };

    static Age Tuned()
    {
        var t = FrontRoomsWarnTuning.Active;
        return new Age
        {
            pixel = t.agePixel, climb = t.ageClimb, life = t.ageLife, wander = t.ageWander, strength = Mathf.Max(.001f, t.ageStrength), colour = t.ageColour, relief = t.ageRelief, dead = t.ageDead,
            rest = t.ageRest, keep = t.ageKeep, grille = t.ageGrille, line = t.ageLine, one = t.ageOne, bw = t.ageBw,
        };
    }

    /// <summary>The ageing's clock (s): 0 the screen is new, its length (AgeSeconds) and all of it is a black and white tube.</summary>
    public float AgeClock { get; private set; }
    public float AgeSeconds => age.Total;
    /// <summary>How far the picture lies on the caught TV's pane now (0 flat .. 1 the caught TV itself): the catch starts from here.</summary>
    public float Tube { get; private set; }

    Age age = Calm;
    bool ageIn;
    float inFor, outFor, bend, severity, severityHold;

    void ClearScreen()
    {
        age = Tuned();
        AgeClock = Tube = 0f;
        ageIn = false;
        inFor = outFor = bend = severity = severityHold = 0f;
    }

    void ScreenTick(bool on, Vector3 rp, Vector3 feet, float dt)
    {
        var tune = FrontRoomsWarnTuning.Active;
        var calm = FrontRoomsSettings.ReduceFlashing;
        var still = FrontRoomsHandheld.ReduceMotion;
        var p0 = P0;
        var d = NumberAt(feet);
        age = calm ? Calm : Tuned();
        inFor = d < p0 - 1f ? inFor + dt : 0f;
        outFor = d > p0 + .5f ? outFor + dt : 0f;
        if (!ageIn && inFor >= tune.ageDelay) ageIn = true;        // a moment of rest after the grey has gone over them
        else if (ageIn && outFor >= .5f) ageIn = false;
        var beat = calm ? dt : Mathf.Lerp(dt, marched, tune.beatScreen);                   // the squares' halts and bursts, as far as it takes them
        if (ageIn) AgeClock = Mathf.Min(age.Total, AgeClock + beat);
        else if (Tube < .05f) AgeClock = Mathf.Max(0f, AgeClock - tune.ageBack * beat);      // the glass lies flat first
        var b = on ? BodyAt(feet) : Far;
        var want = still ? 0f : tune.bulgeMax * Step(0f, 1f, (tune.bulgeFar - b) / Mathf.Max(.5f, tune.bulgeFar - tune.bulgeNear)) * (1f - Step(p0 - 1.5f, p0 + .5f, d)) * Step(.72f, 1f, AgeClock / age.Total);
        Tube = Mathf.MoveTowards(Tube, want, (want > Tube ? .5f : .9f) * dt);
        if (Tube < 1e-4f) Tube = 0f;
        // the bend: by the straight distance, held 3 s at its highest, its amplitude never faster than the whole of it in 4 s
        var near = on ? Step(0f, 1f, (34f - Flat(rp, feet)) / 31f) : 0f;
        if (near > severity) { severity += (near - severity) * (1f - Mathf.Exp(-dt / .6f)); severityHold = clock + 3f; }
        else if (clock >= severityHold) { severity += (near - severity) * (1f - Mathf.Exp(-dt / 1.2f)); if (near <= 0f && severity < 1e-3f) severity = 0f; }
        var bendTo = calm || still ? 0f : tune.bend * Step(.45f, 1f, severity);
        bend = calm || still ? 0f : Mathf.MoveTowards(bend, bendTo, Mathf.Max(tune.bend, .002f) / 4f * dt);
        PushScreen();
    }

    static readonly int ScreenId = Shader.PropertyToID("_Screen"), AgeWId = Shader.PropertyToID("_AgeW"), AgeAId = Shader.PropertyToID("_AgeA"), AgeBId = Shader.PropertyToID("_AgeB"), AgeCId = Shader.PropertyToID("_AgeC"),
        TubeId = Shader.PropertyToID("_Tube"), TubeUId = Shader.PropertyToID("_TubeU"), TubeVId = Shader.PropertyToID("_TubeV"), TubeXId = Shader.PropertyToID("_TubeX");
    static readonly int[] AgeLId = { Shader.PropertyToID("_AgeL0"), Shader.PropertyToID("_AgeL1"), Shader.PropertyToID("_AgeL2"), Shader.PropertyToID("_AgeL3") };
    readonly Vector4[] near4 = new Vector4[4];

    /// <summary>Something of it is on the screen: else the screen pass is not drawn at all.</summary>
    bool ScreenOn => AgeClock > 0f || Tube > 0f || bend > 0f;

    static float Flatter => 1f - Mathf.SmoothStep(0f, 1f, FrontRoomsPhone.Lift);

    void PushScreen()
    {
        var mat = ScreenMaterial;
        if (mat == null || !ScreenOn) return;
        var flat = Flatter;
        var tune = FrontRoomsWarnTuning.Active;
        mat.SetVector(ScreenId, new Vector4(tune.tubeNoise, 0f, bend * flat, Mathf.Repeat(clock, 600f)));
        mat.SetVector(AgeWId, new Vector4(AgeClock > 0f ? AgeClock : -1f, age.climb, age.life, age.wander));
        mat.SetVector(AgeAId, new Vector4(age.pixel, age.strength, age.colour, age.relief));
        mat.SetVector(AgeBId, new Vector4(age.dead, age.rest, age.keep, age.grille));
        mat.SetVector(AgeCId, new Vector4(age.line, age.Total, age.one, age.bw));
        // the caught TV's own pane (its option d v2): the defaults are its numbers; a set that moves far from them makes the catch a small jump
        mat.SetVector(TubeId, new Vector4(Tube * flat, 0f, 0f, 0f));
        mat.SetVector(TubeUId, new Vector4(.985f, tune.paneCorner, tune.paneBow, tune.paneMargin));   // PaneSize, Corner, Bow, Margin
        mat.SetVector(TubeVId, new Vector4(tune.paneVig, tune.paneGlass, .050f, tune.paneRim));       // Vig, Glass, RimGlass, RimLight
        mat.SetVector(TubeXId, new Vector4(tune.paneMirror, .05f, tune.paneShadow, 0f));              // Refl, Halo, EdgeShadow
        // the lamps near the player as the glass of the screen sees them: where in the picture, always from in front of it, so that a lamp up on the left lights every pixel from up on the left
        var n = cam != null && AgeClock > 0f && AgeClock < age.Total ? LampsNear(cam.transform.position) : 0;
        for (var i = 0; i < 4; i++)
        {
            var l = Vector4.zero;
            if (i < n)
            {
                var v = cam.transform.InverseTransformPoint(new Vector3(near4[i].x, near4[i].y, near4[i].z));
                v.z = .30f * v.magnitude + .20f * Mathf.Abs(v.z);
                v.Normalize();
                l = new Vector4(v.x, v.y, v.z, near4[i].w);
            }
            mat.SetVector(AgeLId[i], l);
        }
    }

    // the lamps near a place, the strongest first: where they hang, and how strong they are there now (their own level, flicker and all, less with the distance)
    int LampsNear(Vector3 at)
    {
        var c0 = map.CellOf(at);
        var n = 0;
        for (var y = -3; y <= 3; y++)
            for (var x = -3; x <= 3; x++)
            {
                var c = new GridCoord(c0.x + x, c0.y + y);
                var l = map.LampLevel(c);
                if (l <= .01f) continue;
                var p = map.CellCenter(c);
                p.y += MapGrid.CeilingHeight(map.ZoneOf(c).height) - .05f;
                var d = Vector3.Distance(p, at);
                var w = Mathf.Clamp01(l) * Mathf.Clamp01(1f - d / 10f) / (1f + d * d / 9f);
                if (w > .004f) n = Put(n, new Vector4(p.x, p.y, p.z, w));
            }
        if (!RelayLight(out var rp, out var rl)) return n;
        var rd = Vector3.Distance(rp, at);
        return rd < 12f ? Put(n, new Vector4(rp.x, rp.y, rp.z, rl * (1f - rd / 12f) / (1f + rd * rd / 16f))) : n;
    }

    int Put(int n, Vector4 v)
    {
        var i = n < 4 ? n : 3;
        if (n >= 4 && near4[3].w >= v.w) return n;
        while (i > 0 && near4[i - 1].w < v.w) { near4[i] = near4[i - 1]; i--; }
        near4[i] = v;
        return Mathf.Min(n + 1, 4);
    }
}
