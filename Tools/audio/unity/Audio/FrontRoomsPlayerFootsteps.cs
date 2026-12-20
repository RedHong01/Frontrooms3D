using System;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// Player foot contacts from distance travelled, not a timer: the cadence
    /// follows the real speed (wall slides, stamina drop, stopping). Sprinting
    /// and stamina are read from the game's own rule (FrontRooms3DGame.PlayerSprinting /
    /// PlayerStamina01 / PlayerWinded), so the breath and the run gait never drift from it.
    /// Shoes carry wetness: after a soaked patch the damp layers fade over
    /// ~30 s instead of switching off at the zone border.
    /// </summary>
    public sealed class FrontRoomsPlayerFootsteps : MonoBehaviour
    {
        const float WalkSpeed = 3.2f, RunSpeed = 5.5f;
        const float WalkStride = 1.45f, RunStride = 1.72f;
        // Below walk speed the stride shortens (0.75 m at the touch slow walk, 1.44 m/s), so the cadence stays a gait's (audit sync-1).
        const float SlowSpeed = 1.44f, SlowStride = .75f;
        // The stop step from the body's own speed, held this long (the smoothed speed came about 0.2 s late; audit player-1).
        const float StopHold = .05f;
        const float DefaultDampness = .4f, ShoeDryTime = 30f;
        const float SlowStepDb = -15f;      // Red 2026-10-08: slow walk is almost silent

        public Func<Vector3, SoundIds.Surface> surfaceAt;
        public Func<Vector3, float> dampnessAt;

        CharacterController body;
        Vector3 last;
        float distance, speed, shoe, stillFor, stride = WalkStride, stepSpeed;
        bool wasMoving, firstStep;
        Vector3 stepHeading;
        readonly System.Random weight = new System.Random();   // a private generator: a sound never moves the game's random sequence

        /// <summary>Each foot contact of the player, on the footsteps' own clock (Walk, Run or Stop): for the held phone's bob to lock
        /// to (audit sync-1).</summary>
        public static event Action<SoundIds.Gait> FootContact;

        /// <summary>0 at a contact .. 1 at the next, through the current stride.</summary>
        public static float StridePhase { get; private set; }

        public float Speed => speed;
        public float Stamina01 => FrontRooms3DGame.PlayerStamina01;
        public bool Winded => FrontRooms3DGame.PlayerWinded;
        public bool Sprinting => FrontRooms3DGame.PlayerSprinting;

        void Awake()
        {
            body = GetComponent<CharacterController>();
            last = transform.position;
        }

        void Update()
        {
            var dt = Time.deltaTime;
            if (dt <= 0f) return;
            var p = transform.position;
            var delta = p - last;
            delta.y = 0f;
            last = p;
            var step = delta.magnitude;
            if (step > 2f) { distance = 0f; return; }                // respawn / teleport

            var raw = step / dt;
            speed = Mathf.Lerp(speed, raw, 1f - Mathf.Exp(-dt * 12f));
            shoe *= Mathf.Exp(-dt / ShoeDryTime);
            stillFor = raw < .25f ? stillFor + dt : 0f;

            var grounded = body == null || body.isGrounded;
            var moving = grounded && speed > .4f && stillFor < StopHold;
            if (moving)
            {
                stride = speed < WalkSpeed
                    ? Mathf.Lerp(SlowStride, WalkStride, Mathf.InverseLerp(SlowSpeed, WalkSpeed, speed))
                    : Mathf.Lerp(WalkStride, RunStride, Mathf.InverseLerp(WalkSpeed, RunSpeed, speed));
                if (!wasMoving) { distance = stride * .6f; firstStep = true; }   // the first step lands soon after starting
                distance += step;
                if (distance >= stride)
                {
                    distance -= stride;
                    Contact(Sprinting ? SoundIds.Gait.Run : SoundIds.Gait.Walk, StepWeightDb(raw, delta));
                }
                wasMoving = true;
            }
            else if (wasMoving && (stillFor >= StopHold || speed < .25f))
            {
                Contact(SoundIds.Gait.Stop, 0f);
                wasMoving = false;
                distance = 0f;
            }
            StridePhase = wasMoving ? Mathf.Clamp01(distance / Mathf.Max(.1f, stride)) : 0f;
        }

        Vector3 Feet()
        {
            if (body == null) return transform.position;
            return transform.TransformPoint(body.center) - Vector3.up * (body.height * .5f);
        }

        /// <summary>A small weight per step (audit player-1): +-1.5 dB at random, the first step 2 dB lighter, 1.5 dB heavier on a sharp
        /// slow-down or turn.</summary>
        float StepWeightDb(float raw, Vector3 delta)
        {
            var db = ((float)weight.NextDouble() * 2f - 1f) * 1.5f;
            if (firstStep) db -= 2f;
            else if (raw < stepSpeed * .6f || (stepHeading.sqrMagnitude > 0f && delta.sqrMagnitude > 1e-8f && Vector3.Angle(stepHeading, delta) > 45f)) db += 1.5f;
            firstStep = false;
            stepSpeed = raw;
            if (delta.sqrMagnitude > 1e-8f) stepHeading = delta;
            return db;
        }

        void Contact(SoundIds.Gait gait, float weightDb)
        {
            var feet = Feet();
            var surface = surfaceAt != null ? surfaceAt(feet) : SoundIds.Surface.Carpet;
            shoe = Mathf.Max(shoe, dampnessAt != null ? dampnessAt(feet) : DefaultDampness);
            // Touch slow walk (inner part of the stick, 1.44 m/s): the same walk step, barely audible. Its slower
            // cadence comes from the distance-based stride. Desktop only ever reports Walk / Run.
            var quiet = FrontRooms3DGame.PlayerGait == FrontRoomsGait.Slow ? SlowStepDb : 0f;
            FrontRoomsFmod.OneShot(SoundIds.Footstep, feet,
                SoundIds.Param.Surface, (float)surface, SoundIds.Param.Gait, (float)gait, SoundIds.Param.Dampness, shoe, quiet + weightDb);
            FootContact?.Invoke(gait);
        }
    }
}
