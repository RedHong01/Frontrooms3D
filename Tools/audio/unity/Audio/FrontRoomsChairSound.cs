using FMOD.Studio;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// Office chairs on casters and the pull-out (声音设计; Red 2026-12-19: a pushed chair rolls, and its casters must be heard; the
    /// takes are Red's mix of that night). 游戏视觉's FrontRoomsCasterChair says when a push begins (Pushed) and when a chair meets
    /// something (Bumped); a rolling chair has one voice of its own, its level from its measured speed. A chair the Relay's boot
    /// shoves is the Relay's sound (FrontRoomsRelaySound.ChairShove). FrontRoomsRelayBody's pull-out gives the grab and the haul.
    /// Chairs are heard from where they are, within HearWithin, and nothing here says where the Relay is.
    /// The director adds this to itself.
    /// </summary>
    public sealed class FrontRoomsChairSound : MonoBehaviour
    {
        const int Voices = 4;
        const float FullSpeed = 1.6f, HearWithin = 14f, RestFor = .2f, PulledWithin = 3f;

        readonly FrontRoomsCasterChair[] rolling = new FrontRoomsCasterChair[Voices];
        readonly EventInstance[] voice = new EventInstance[Voices];
        readonly float[] heard = new float[Voices], restAt = new float[Voices];
        FrontRoomsSoundDirector director;
        float grabbedAt = float.NegativeInfinity;

        /// <summary>The pull-out's grab has just sounded: the catch that ends it does not play a second one.</summary>
        public bool JustPulled => Time.time - grabbedAt < PulledWithin;

        void Awake() => director = GetComponent<FrontRoomsSoundDirector>();

        void OnEnable()
        {
            FrontRoomsCasterChair.Pushed += OnPushed;
            FrontRoomsCasterChair.Bumped += OnBumped;
            FrontRoomsRelayBody.PullBeatReached += OnPullBeat;
        }

        void OnDisable()
        {
            FrontRoomsCasterChair.Pushed -= OnPushed;
            FrontRoomsCasterChair.Bumped -= OnBumped;
            FrontRoomsRelayBody.PullBeatReached -= OnPullBeat;
            StopAll();
        }

        bool Near(Vector3 at)
        {
            var ears = director != null ? director.Ears : null;
            return ears != null && (at - ears.position).sqrMagnitude < HearWithin * HearWithin;
        }

        bool Silent => !FrontRoomsFmod.Ready || (director != null && director.Caught);

        void OnPushed(FrontRoomsCasterChair chair, FrontRoomsChairPush cause, Vector3 at)
        {
            if (Silent || chair == null || !Near(at)) return;
            if (cause == FrontRoomsChairPush.RelayShove)
            {
                if (director != null && director.RelayBody != null) director.RelayBody.ChairShove(at);
            }
            else
            {
                // a chair the Relay's leg moved is heard only as its steps are, and as muffled: never "near" through a wall
                if (cause == FrontRoomsChairPush.RelayLeg && !RelayHeard(out var down)) return;
                var speed = Mathf.Max(chair.Velocity.magnitude, chair.RollVelocity.magnitude);
                FrontRoomsFmod.OneShot(SoundIds.ChairCasters, chair.CasterPoint, SoundIds.Param.Impact, Mathf.Clamp(speed / FullSpeed, .2f, 1f),
                    volumeDb: cause == FrontRoomsChairPush.RelayLeg ? RelayDb() : 0f);
            }
            if (cause == FrontRoomsChairPush.RelayShove || cause == FrontRoomsChairPush.RelayLeg) { if (RelayHeard(out _)) Roll(chair); }
            else Roll(chair);
        }

        void OnBumped(FrontRoomsCasterChair chair, FrontRoomsChairHit hit, Vector3 at, float closing)
        {
            if (Silent || !Near(at)) return;
            if (hit == FrontRoomsChairHit.Relay && !RelayHeard(out _)) return;
            var steel = hit == FrontRoomsChairHit.Desk ? SoundIds.ChairHit.Steel : SoundIds.ChairHit.Soft;
            // A body gives way: half as hard as a wall at the same speed.
            var impact = Mathf.Clamp01(closing / FullSpeed) * (hit == FrontRoomsChairHit.Player || hit == FrontRoomsChairHit.Relay ? .5f : 1f);
            FrontRoomsFmod.OneShot(SoundIds.ChairBump, at, SoundIds.Param.Impact, impact, SoundIds.Param.ChairHit, (float)steel,
                volumeDb: hit == FrontRoomsChairHit.Relay ? RelayDb() : 0f);
        }

        // the Relay's own steps decide whether a chair it moves is heard, and how muffled (FrontRoomsRelaySound's Occlusion: 0 clear .. 0.85)
        bool RelayHeard(out float muffle)
        {
            var body = director != null ? director.RelayBody : null;
            muffle = body != null ? body.Occlusion : 1f;
            return body != null && body.Audible;
        }

        float RelayDb() => director != null && director.RelayBody != null ? -14f * director.RelayBody.Occlusion : 0f;

        void OnPullBeat(FrontRoomsRelayBody body, FrontRoomsRelayBody.PullBeat beat, Vector3 hands, bool desk)
        {
            if (Silent) return;
            if (beat == FrontRoomsRelayBody.PullBeat.Grab)
            {
                grabbedAt = Time.time;
                FrontRoomsFmod.OneShot(SoundIds.RelayPullGrab, hands);
            }
            else if (beat == FrontRoomsRelayBody.PullBeat.Haul)
                FrontRoomsFmod.OneShot(SoundIds.RelayPullHaul, hands, SoundIds.Param.Spot, (float)(desk ? SoundIds.Spot.Desk : SoundIds.Spot.Closet));
        }

        /// <summary>Gives a chair its rolling voice: the one it has, a free one, or the quietest.</summary>
        void Roll(FrontRoomsCasterChair chair)
        {
            var slot = -1;
            for (var i = 0; i < Voices; i++)
            {
                if (rolling[i] == chair) { restAt[i] = 0f; return; }
                if (rolling[i] == null) slot = i;
            }
            if (slot < 0)
            {
                slot = 0;
                for (var i = 1; i < Voices; i++) if (heard[i] < heard[slot]) slot = i;
                Stop(slot);
            }
            voice[slot] = FrontRoomsFmod.Create(SoundIds.ChairRoll, chair.CasterPoint);
            if (!voice[slot].isValid()) return;
            voice[slot].setParameterByName(SoundIds.Param.Speed, 0f);
            voice[slot].start();
            rolling[slot] = chair;
            heard[slot] = restAt[slot] = 0f;
        }

        void Update()
        {
            for (var i = 0; i < Voices; i++)
            {
                if (!voice[i].isValid()) { rolling[i] = null; continue; }
                var chair = rolling[i];
                if (chair == null || Silent) { Stop(i); continue; }
                var speed = chair.Velocity.magnitude;
                if (chair.Settled)
                {
                    if (restAt[i] <= 0f) restAt[i] = Time.time + RestFor;
                    else if (Time.time >= restAt[i]) { Stop(i); continue; }
                    speed = 0f;
                }
                else restAt[i] = 0f;
                // A chair the player walks along starts and stops every few frames: the level glides over it.
                heard[i] = Mathf.MoveTowards(heard[i], Mathf.Clamp01(speed / FullSpeed), Time.deltaTime * (speed > heard[i] * FullSpeed ? 8f : 4f));
                voice[i].setParameterByName(SoundIds.Param.Speed, heard[i]);
                FrontRoomsFmod.Move(voice[i], chair.CasterPoint);
            }
        }

        void Stop(int i)
        {
            FrontRoomsFmod.Stop(ref voice[i]);
            rolling[i] = null;
            heard[i] = 0f;
        }

        void StopAll()
        {
            for (var i = 0; i < Voices; i++) Stop(i);
        }
    }
}
