// Every number of the black and white round the Relay (FrontRoomsWarnLook) that may be tuned. MADE BY Tools/warn_look/params.py FROM ITS TABLE: change the table, not this file.
// Red 2026-12-20 01:4x: leave the matching parameters and interfaces, so that later another AI only has to assign them. Three ways to do that:
//   1. one value, at any moment:     FrontRoomsWarnTuning.Active.squareSeconds = 3.4f;
//   2. a whole set from JSON:        FrontRoomsWarnTuning.Active.Apply("{\"squareSeconds\":3.4,\"spreadSpeed\":4.5}");   names left out stay as they are
//   3. for good, in the build:       Assets/Resources/Rendering/WarnLook/WarnTuning.json holding such a set (in the Editor also SS_TUNING=<path to a .json>, for films and tests)
// The tuning console (a page with a timeline over four places of the game; Red has the link, the line lighting_zones' state file too) copies a set out as exactly this JSON and keeps the saved ones.
// Everything reads Active each frame: a change shows at once. Reset() goes back to the defaults.
using System;
using UnityEngine;

[Serializable]
public sealed class FrontRoomsWarnTuning
{
    [Header("the spreading")]
    [Range(0.4f, 6f), Tooltip("how long one 3 m square takes from colour to black and white, its pixels one after another (s)")] public float squareSeconds = 1.9f;
    [Range(1.5f, 30f), Tooltip("how fast the turning runs on from square to square (m/s)")] public float spreadSpeed = 8.4f;
    [Range(0.1f, 8f), Tooltip("how long the strip takes to run out of an opening, pixel by pixel, and come to rest there; leaving, it draws back first, as long (s)")] public float settleSeconds = 1.6f;
    [Range(0.4f, 6f), Tooltip("how long a square takes back to colour once the hunter has gone (s)")] public float leaveSeconds = 1.9f;
    [Range(1f, 12f), Tooltip("the hunter must have gone this far before any square changes (m)")] public float roomStep = 3f;
    [Range(0f, 12f), Tooltip("a square stays grey this long after it was last reached (s)")] public float holdSeconds = 4f;
    [Range(6f, 27f), Tooltip("metres of walking from the hunter that are grey (m)")] public float reach = 15.6f;
    [Header("the strip between the real place and the black and white one")]
    [Range(0.12f, 3f), Tooltip("the three zones together, at rest (m)")] public float stripWidth = 1.04f;
    [Range(0f, 1.2f), Tooltip("how far the edges of the resting strip wander (m)")] public float wander = 0.32f;
    [Range(0f, 2.2f), Tooltip("the same while a whole square turns (its own time, in metres of the strip) (m)")] public float turnWander = 1.05f;
    [Range(0.2f, 4f), Tooltip("the largest bays of the edge; two finer sizes follow it (m)")] public float coastSize = 1.15f;
    [Range(0.02f, 0.9f), Tooltip("the part of the strip in the place's own colours (nearest the real place)")] public float ownShare = 0.34f;
    [Range(0.02f, 0.9f), Tooltip("the part in red, green and blue; what is left is black and white")] public float colourShare = 0.33f;
    [Range(0f, 4f), Tooltip("how often a pixel at an edge draws anew (1: every 1.3 to 3 s; 0: never) (times)")] public float redraw = 1f;
    [Header("the pixels on the surfaces")]
    [Range(20f, 100f), Tooltip("one fixed size on every surface; 20, 25, 30, 40, 50, 60, 75 and 100 fit the 3 m squares exactly (mm)")] public float pixelSize = 40f;
    [Range(0f, 5f), Tooltip("how strongly the wall's print is read in the pixels (times)")] public float printContrast = 2f;
    [Range(0f, 1f), Tooltip("how far apart the white and the black pixels are")] public float bwContrast = 0.68f;
    [Range(0f, 2.5f), Tooltip("the step from a lamp to the black between the lamps (times)")] public float grille = 1f;
    [Range(0f, 0.5f), Tooltip("how far the glass stands out (seen from near)")] public float relief = 0.2f;
    [Range(0f, 4f), Tooltip("the glints on the glass (times)")] public float shine = 1f;
    [Range(0f, 0.1f), Tooltip("the lamps' own light, so that the strip reads in the dark")] public float glow = 0.02f;
    [Range(0f, 4f), Tooltip("the small unrest of every lamp and the soft bar of light that climbs (times)")] public float breath = 1f;
    [Header("the screen growing old")]
    [Range(0f, 3f), Tooltip("a moment of rest after the grey has gone over the player (s)")] public float ageDelay = 0.4f;
    [Range(0f, 8f), Tooltip("how much later the top of the screen begins than the bottom (s)")] public float ageClimb = 2f;
    [Range(0.3f, 8f), Tooltip("one pixel of the screen, from the picture through the three steps to the tube (s)")] public float ageLife = 2.2f;
    [Range(0f, 1.2f), Tooltip("how far the climbing edge wanders (s)")] public float ageWander = 0.28f;
    [Range(5f, 30f), Tooltip("a triad's width on a picture of 1080 rows (px at 1080 rows)")] public float agePixel = 11f;
    [Range(0f, 1f), Tooltip("how deep the grille is on the screen")] public float ageStrength = 1f;
    [Range(0f, 1f), Tooltip("the strength of red, green and blue")] public float ageColour = 0.95f;
    [Range(0f, 1.5f), Tooltip("the glass of the screen's lamps")] public float ageRelief = 0.9f;
    [Range(0f, 1f), Tooltip("1: a pixel shows one light; 0: the picture runs through it")] public float ageOne = 0.9f;
    [Range(0f, 1f), Tooltip("how far apart the white and the black pixels of the screen are")] public float ageBw = 0.42f;
    [Range(0.01f, 0.5f), Tooltip("the greatest step from a lamp to the grille (linear light)")] public float ageGrille = 0.15f;
    [Range(0f, 0.2f), Tooltip("the lines of the tube at rest")] public float ageRest = 0.045f;
    [Range(2f, 8f), Tooltip("their period on a picture of 1080 rows (px at 1080 rows)")] public float ageLine = 3f;
    [Range(0f, 0.05f), Tooltip("the share of pixels that stay dark")] public float ageDead = 0.001f;
    [Range(0f, 1f), Tooltip("how much colour seen beyond the grey stays on the old screen")] public float ageKeep = 0f;
    [Range(0.25f, 6f), Tooltip("the screen turns new again this much faster (times)")] public float ageBack = 2f;
    [Header("the black and white picture")]
    [Range(0f, 0.2f), Tooltip("the set's snow on the black and white surfaces")] public float snow = 0.05f;
    [Range(0f, 1f), Tooltip("where the wallpaper has come off, in the black and white: 1 pure black, 0 the bare board in grey; never the print or an arrow")] public float bareBlack = 1f;
    [Range(0f, 0.05f), Tooltip("the faint upright lines there")] public float lines = 0.01f;
    [Header("the hunter coming near")]
    [Range(0f, 1f), Tooltip("the bulge with the hunter at bulgeNear; 1 is the caught television itself")] public float bulgeMax = 0.8f;
    [Range(6f, 30f), Tooltip("metres of walking (m)")] public float bulgeFar = 18f;
    [Range(1f, 10f), Tooltip("metres of walking (m)")] public float bulgeNear = 3f;

    static FrontRoomsWarnTuning active;
    /// <summary>The values the game goes by now.</summary>
    public static FrontRoomsWarnTuning Active { get => active ??= FromStart(); set => active = value; }
    public void Apply(string json) { if (!string.IsNullOrEmpty(json)) JsonUtility.FromJsonOverwrite(json, this); }
    public string ToJson() => JsonUtility.ToJson(this, true);
    public static void Reset() { active = null; }

    /// <summary>named parts of a set, as JSON for Apply: spread.slow, spread.mid, spread.fast, screen.a, screen.b, screen.c</summary>
    public static string Preset(string name)
    {
        switch (name)
        {
            case "spread.slow": return "{\"squareSeconds\": 3.4, \"spreadSpeed\": 4.5, \"settleSeconds\": 2.8, \"leaveSeconds\": 3.4}";
            case "spread.mid": return "{\"squareSeconds\": 1.9, \"spreadSpeed\": 8.4, \"settleSeconds\": 1.6, \"leaveSeconds\": 1.9}";
            case "spread.fast": return "{\"squareSeconds\": 1, \"spreadSpeed\": 16, \"settleSeconds\": 0.8, \"leaveSeconds\": 1}";
            case "screen.a": return "{\"agePixel\": 14, \"ageClimb\": 2.5, \"ageLife\": 2.7, \"ageWander\": 0.38, \"ageStrength\": 1, \"ageColour\": 1, \"ageRelief\": 1, \"ageDead\": 0.003, \"ageRest\": 0.07, \"ageKeep\": 0, \"ageGrille\": 0.2, \"ageLine\": 4, \"ageOne\": 1, \"ageBw\": 0.6}";
            case "screen.b": return "{\"agePixel\": 11, \"ageClimb\": 2, \"ageLife\": 2.2, \"ageWander\": 0.28, \"ageStrength\": 1, \"ageColour\": 0.95, \"ageRelief\": 0.9, \"ageDead\": 0.001, \"ageRest\": 0.045, \"ageKeep\": 0, \"ageGrille\": 0.15, \"ageLine\": 3, \"ageOne\": 0.9, \"ageBw\": 0.42}";
            case "screen.c": return "{\"agePixel\": 8, \"ageClimb\": 1.6, \"ageLife\": 1.7, \"ageWander\": 0.22, \"ageStrength\": 0.75, \"ageColour\": 0.65, \"ageRelief\": 0.5, \"ageDead\": 0, \"ageRest\": 0.025, \"ageKeep\": 1, \"ageGrille\": 0.08, \"ageLine\": 3, \"ageOne\": 0.6, \"ageBw\": 0.22}";
            default: return null;
        }
    }

    static FrontRoomsWarnTuning FromStart()
    {
        var t = new FrontRoomsWarnTuning();
        try
        {
            var asset = Resources.Load<TextAsset>("Rendering/WarnLook/WarnTuning");
            if (asset != null) t.Apply(asset.text);
#if UNITY_EDITOR
            var path = Environment.GetEnvironmentVariable("SS_TUNING");
            if (!string.IsNullOrEmpty(path) && System.IO.File.Exists(path)) t.Apply(System.IO.File.ReadAllText(path));
#endif
        }
        catch (Exception e) { Debug.LogWarning("[FrontRoomsWarnTuning] " + e.Message); }
        return t;
    }
}
