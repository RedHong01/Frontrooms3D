using UnityEngine;

/// <summary>The set the player finds themselves on: A the TV on its cart (Level 0), B the guard's wall TV, C the desk monitor (Office).</summary>
internal enum FrontRoomsCaughtTvSet { Cart, Station, Office }

/// <summary>
/// One set's numbers: metres, seconds on the director's clock, frame heights. Never written after For made it. They are the numbers of the
/// films Red approved (2026-12-20), from a frame by frame study of how games and films back out of a screen: none of them morphs a flat
/// picture in place. The glass is there from the first frame, larger than the frame, and one slow camera move brings its corners, its rim
/// and the room in from outside.
/// </summary>
internal sealed class FrontRoomsCaughtTvPlan
{
    /// <summary>A kit of Resources/Props/Models and where it stands in the room (metres, Euler degrees).</summary>
    internal struct Prop
    {
        internal string Kit;
        internal Vector3 At, Turn;

        internal Prop(string kit, Vector3 at, Vector3 turn) { Kit = kit; At = at; Turn = turn; }
    }

    /// <summary>The stage camera's vertical field, degrees, in a 16:9 frame and a wider one.</summary>
    internal const float Field = 38f;

    internal FrontRoomsCaughtTvSet Set;

    /// <summary>When the words start: 4.25 (A), 5.4 (B), 3.1 (C).</summary>
    internal float WordsAt;

    // The room: its floor at y 0, the wall behind the set at WallZ, the set's glass toward +Z. Surfaces of Resources/Surfaces; no ceiling
    // where none comes into view.
    internal string Wall, Floor, Ceiling;
    internal float WallZ;
    internal Prop Tv;
    internal Prop[] Props;

    // The glass in the set's own axes: its middle's height, its rim's plane, its half size, how far the middle swells (by the sides' bow, by
    // the top's); how far forward of the rim the dark recess round it reaches, inside the bezel's face.
    internal float FaceY, FaceZ, HalfW, HalfH, SagX, SagY, Recess = .026f;

    // The move. Sizes are the glass's height in heights of a 16:9 frame: the first frame's (and its one below 16:9, in A and B), the dolly's
    // end; then a creep (ln size a second). The sideways part starts a little later, on its own ease. EndAt: where the glass's middle ends
    // (frame heights from the frame's middle, x right, y up); the angles: how far the camera has moved round the set by then (+ = the
    // viewer's right, up).
    internal float G0 = 1.42f, G0Narrow = 1.6f, G1, DollyAt, Dolly, Creep, ArcFrom = .10f, Azimuth, Elevation;
    internal Vector2 EndAt;

    // The cues, each on its own clock: the swell, the glass's grey, its falloff, the room's reflection, the raster's edge, the stripes
    // leaving, the snow, the signal (the picture sinking toward Lost, down to SigEnd of itself), the hum bar.
    internal float BulgeAt = .35f, BulgeDur = 2.2f, GreyAt = .20f, GreyDur = 2.0f, VigAt = .30f, VigDur = 2.2f, ReflAt = .50f, ReflDur = 2.4f;
    internal float EdgeAt = .30f, EdgeDur = .9f, StripeAt = .9f, StripeDur = 1.3f, SnowAt = .8f, SnowDur = 2f;
    internal float SigAt, SigDur, SigEnd, HumAt = 3f, HumDur = 3f;

    // How much of each: perceptual levels (the root of the light); the raster's corner, bow and dark margin in glass half heights.
    internal float Grey = .13f, Vig = .20f, Refl = 1.2f, Rim = .30f, Corner = .20f, Bow = .030f, Margin = .050f;
    internal float Snow = .05f, Hum = .02f, Lost = .20f;

    /// <summary>The screen's light and the room's own lamp, against the cart's set.</summary>
    internal float Screen = 1f, Lamp = 1f;

    internal static FrontRoomsCaughtTvPlan For(FrontRoomsCaughtTvSet set)
    {
        switch (set)
        {
            case FrontRoomsCaughtTvSet.Station:
            {
                // The reception's set on its wall bracket, seen from below (Red 10-30: the station TV keeps its old angle); slow. Its back
                // bottom edge sits on the bracket's hinge.
                var tilt = new Vector3(20f, 0f, 0f);
                return new FrontRoomsCaughtTvPlan
                {
                    Set = set, WordsAt = 5.4f, Wall = "Office_Wall", Floor = "Office_Carpet", Ceiling = "Office_Ceiling", WallZ = 0f,
                    Tv = new Prop("Kit_CRTTV_Station", new Vector3(0f, 2.36f, .05f) - Quaternion.Euler(tilt) * new Vector3(0f, 0f, -.241f), tilt),
                    Props = new[] { new Prop("Kit_TVWallBracket", Vector3.zero, Vector3.zero), new Prop("Kit_TVCords", Vector3.zero, Vector3.zero) },
                    FaceY = .284f, FaceZ = .218f, HalfW = .2255f, HalfH = .171f, SagX = .014f, SagY = .008f, Recess = .030f,
                    G1 = .36f, DollyAt = 1.05f, Dolly = 5.3f, Creep = .010f, EndAt = new Vector2(-.05f, .15f), Azimuth = -9f, Elevation = -10f,
                    SigAt = 2.6f, SigDur = 3.6f, SigEnd = .40f, Refl = .8f, Screen = .70f,
                };
            }
            case FrontRoomsCaughtTvSet.Office:
                // A desk monitor, a short pull, the words on its glass.
                return new FrontRoomsCaughtTvPlan
                {
                    Set = set, WordsAt = 3.1f, Wall = "Office_Wall", Floor = "Office_Carpet", WallZ = -1.05f,
                    Tv = new Prop("Kit_CRTMonitor", new Vector3(0f, .741f, 0f), Vector3.zero),
                    Props = new[]
                    {
                        new Prop("Kit_OfficeDesk", new Vector3(-.2f, 0f, .08f), Vector3.zero),
                        new Prop("Kit_Keyboard", new Vector3(0f, .741f, .30f), Vector3.zero),
                        new Prop("Kit_DeskPhone_Corded", new Vector3(-.52f, .741f, .12f), new Vector3(0f, -14f, 0f)),
                        new Prop("Kit_Binders", new Vector3(.40f, .741f, -.10f), new Vector3(0f, 6f, 0f)),
                    },
                    FaceY = .248f, FaceZ = .186f, HalfW = .149f, HalfH = .113f, SagX = .011f, SagY = .006f, Recess = .012f,
                    G1 = .72f, DollyAt = .85f, Dolly = 3.4f, Creep = .008f, EndAt = new Vector2(0f, .03f), Azimuth = 7f, Elevation = 5f,
                    SigAt = 1.5f, SigDur = 2.2f, SigEnd = .22f, Corner = .16f, Screen = .30f, Lamp = .50f,
                };
            default:
                // The training room's set on its cart; the words beside it.
                return new FrontRoomsCaughtTvPlan
                {
                    Set = set, WordsAt = 4.25f, Wall = "L0_Wallpaper", Floor = "L0_Carpet", WallZ = -.95f,
                    Tv = new Prop("Kit_CRTTV", new Vector3(0f, 1.0682f, 0f), Vector3.zero),
                    Props = new[] { new Prop("Kit_AVCart_TallCord", Vector3.zero, Vector3.zero) },
                    FaceY = .284f, FaceZ = .206f, HalfW = .2255f, HalfH = .171f, SagX = .019f, SagY = .011f,
                    G1 = .46f, DollyAt = .95f, Dolly = 4.8f, Creep = .012f, EndAt = new Vector2(-.34f, .02f), Azimuth = 14f, Elevation = 7f,
                    SigAt = 3.2f, SigDur = 3.4f, SigEnd = .75f,
                };
        }
    }

    /// <summary>The glass's width over its height.</summary>
    internal float FaceAspect { get { return HalfW / HalfH; } }

    /// <summary>How many times taller than a 16:9 frame the stage camera sees in this shape. Below 16:9 A and B keep 16:9's width (else A's
    /// set touches the frame's edge at 16:10); C keeps its height: its glass fits 4:3 and its type stays large.</summary>
    internal float Taller(float aspect) { return Set == FrontRoomsCaughtTvSet.Office ? 1f : Mathf.Max(1f, 16f / 9f / aspect); }

    /// <summary>The glass's height in the first frame, in heights of that frame: in every shape the raster's edge then lies outside it, and
    /// what shows is the game's own frame.</summary>
    internal float First(float aspect)
    {
        var wide = aspect * 9f / 16f;
        if (wide > .999f) return G0 * wide;
        // upright windows: the frame's height decides
        return Set == FrontRoomsCaughtTvSet.Office ? G0 : Mathf.Max(1.11f, G0Narrow * wide);
    }
}
