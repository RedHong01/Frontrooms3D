using FMOD.Studio;
using FMODUnity;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// Thin, allocation-free helpers over FMOD for Unity. Every call is a no-op
    /// until FMOD has initialised and its banks really resolve events, and no
    /// call can throw into gameplay code: an FMOD error switches the layer off
    /// and the sound stays off (Unity's own audio is disabled in AudioManager).
    /// One missing event is logged once and skipped, never the whole session's
    /// sound (audit robust-1).
    /// </summary>
    public static class FrontRoomsFmod
    {
        static bool failed;
        public static bool Failed => failed;

        /// <summary>
        /// Verification only (-audioTrace on the command line): every sound request is
        /// recorded with its time and parameters, whether or not FMOD could start, so
        /// a batch playtest can prove which gameplay moments reach the audio layer.
        /// </summary>
        public static bool Tracing;
        static readonly System.Collections.Generic.List<string> trace = new System.Collections.Generic.List<string>(512);

        static void Trace(string kind, string path, string p1 = null, float v1 = 0f, string p2 = null, float v2 = 0f, string p3 = null, float v3 = 0f,
            string p4 = null, float v4 = 0f, string p5 = null, float v5 = 0f)
        {
            if (!Tracing) return;
            var sb = new System.Text.StringBuilder(96);
            sb.Append(Time.time.ToString("0.00", System.Globalization.CultureInfo.InvariantCulture)).Append('\t').Append(kind).Append('\t').Append(path);
            if (p1 != null) sb.Append('\t').Append(p1).Append('=').Append(v1.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture));
            if (p2 != null) sb.Append('\t').Append(p2).Append('=').Append(v2.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture));
            if (p3 != null) sb.Append('\t').Append(p3).Append('=').Append(v3.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture));
            if (p4 != null) sb.Append('\t').Append(p4).Append('=').Append(v4.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture));
            if (p5 != null) sb.Append('\t').Append(p5).Append('=').Append(v5.ToString("0.###", System.Globalization.CultureInfo.InvariantCulture));
            trace.Add(sb.ToString());
        }

        public static void Note(string what) => Trace("note", what);

        /// <summary>
        /// Caption for a sound that is really playing (FMOD ready). The HUD shows it only when Settings ->
        /// CAPTIONS is on, and adds the direction from the player's view when a source is given.
        /// </summary>
        public static void Caption(string text, Vector3? source = null, float seconds = 2.5f)
        {
            if (Ready) global::FrontRoomsCaptions.Post(text, source, seconds);
        }

        /// <summary>Bumped with every change to the audio scripts, so a console line says which code is running.</summary>
        public const string CodeVersion = "2026-12-20.41";

        /// <summary>
        /// Which sound set is loaded: the audio code version plus the bank build time and short checksums of the
        /// SFX and Ambience banks FMOD reads (the Studio build folder in the editor, StreamingAssets in a desktop
        /// player). Printed when FMOD becomes ready, in the editor and in test runs alike, so two sessions can be
        /// compared at a glance: same stamp, same sounds.
        /// </summary>
        public static string SoundSetStamp()
        {
#if UNITY_WEBGL && !UNITY_EDITOR
            return "code " + CodeVersion + ", banks from the web build";
#else
            try
            {
                var folder = Application.isEditor
                    ? System.IO.Path.Combine(System.IO.Directory.GetParent(Application.dataPath).FullName, Settings.Instance.SourceBankPath, "Desktop")
                    : System.IO.Path.Combine(Application.streamingAssetsPath, "FMOD");
                var sfx = System.IO.Path.Combine(folder, "SFX.bank");
                var amb = System.IO.Path.Combine(folder, "Ambience.bank");
                return "code " + CodeVersion + ", banks built " + System.IO.File.GetLastWriteTime(sfx).ToString("yyyy-MM-dd HH:mm:ss") +
                       " (SFX " + Md5(sfx) + ", Ambience " + Md5(amb) + ")";
            }
            catch (System.Exception e) { return "code " + CodeVersion + ", banks unknown (" + e.Message + ")"; }
#endif
        }

        static string Md5(string path)
        {
            using (var md5 = System.Security.Cryptography.MD5.Create())
            using (var stream = System.IO.File.OpenRead(path))
                return System.BitConverter.ToString(md5.ComputeHash(stream)).Replace("-", "").Substring(0, 8).ToLowerInvariant();
        }

        static float nextStartAttempt;

        /// <summary>
        /// FMOD for Unity creates its runtime on first use, and nothing in the scenes
        /// uses it (no emitters or listeners are placed by hand), so the director
        /// starts it. Banks then load per the FMOD settings (all banks).
        /// </summary>
        public static void EnsureStarted()
        {
            if (failed || RuntimeManager.IsInitialized || Time.unscaledTime < nextStartAttempt) return;
            nextStartAttempt = Time.unscaledTime + 1f;
            try
            {
                RuntimeManager.StudioSystem.isValid();
                Note("fmod started");
            }
            catch (System.Exception e)
            {
                failed = true;
                Note("fmod failed: " + e.Message);
                Debug.LogWarning("[FrontRoomsAudio] FMOD failed to start, the sound is off: " + e.Message);
            }
        }

        public static void WriteTrace(string file)
        {
            if (!Tracing) return;
            System.IO.Directory.CreateDirectory(System.IO.Path.GetDirectoryName(file));
            System.IO.File.WriteAllLines(file, trace);
            Debug.Log("[FrontRoomsAudio] audio trace: " + trace.Count + " requests -> " + file);
        }

        static bool probed;

        /// <summary>
        /// FMOD is usable: initialised, banks loaded, and a known event really resolves
        /// (a runtime with no banks configured reports "all loaded" but finds nothing).
        /// </summary>
        public static bool Ready
        {
            get
            {
                if (failed) return false;
                try
                {
                    if (!RuntimeManager.IsInitialized || !RuntimeManager.HaveAllBanksLoaded) return false;
                    if (probed) return true;
                    if (RuntimeManager.StudioSystem.getEvent(SoundIds.HumBed, out _) != FMOD.RESULT.OK)
                    {
                        Fail("FMOD started but no FrontRooms banks are loaded (FMOD settings list no banks; run FrontRooms/Audio/Configure FMOD).");
                        return false;
                    }
                    // One event per bank (audit robust-1): a bank that failed to load is named once; the rest still sounds.
                    foreach (var probe in BankProbes)
                        if (RuntimeManager.StudioSystem.getEvent(probe, out _) != FMOD.RESULT.OK)
                            Debug.LogWarning("[FrontRoomsAudio] " + probe + " does not resolve: its bank did not load; its sounds are off.");
                    return probed = true;
                }
                catch (System.Exception e)
                {
                    Fail("FMOD unavailable: " + e.Message);
                    return false;
                }
            }
        }

        static readonly string[] BankProbes = { SoundIds.RelayFootstep, SoundIds.MusicTitle };

        /// <summary>Audio must never throw into gameplay code: any FMOD error turns the layer off for the session, and what was
        /// playing stops (no loop left frozen; audit robust-1).</summary>
        static void Fail(string why)
        {
            if (failed) return;
            failed = true;
            Note("fmod failed: " + why);
            Debug.LogWarning("[FrontRoomsAudio] " + why + " The sound is off.");
            try { if (RuntimeManager.IsInitialized) RuntimeManager.GetBus(SoundIds.BusMaster).stopAllEvents(STOP_MODE.IMMEDIATE); }
            catch (System.Exception) { }
        }

        static readonly System.Collections.Generic.HashSet<string> missing = new System.Collections.Generic.HashSet<string>();

        /// <summary>An event path the banks do not have: logged once, skipped; the rest of the sound goes on (audit robust-1).</summary>
        static void Missing(string path)
        {
            if (!missing.Add(path)) return;
            Note("missing event " + path);
            Debug.LogWarning("[FrontRoomsAudio] " + path + " is not in the loaded banks; skipped.");
        }

        public static EventInstance Create(string path, Vector3 position)
        {
            Trace("start", path);
            if (!Ready) return default;
            try
            {
                var instance = NewInstance(path);
                instance.set3DAttributes(RuntimeUtils.To3DAttributes(position));
                return instance;
            }
            catch (EventNotFoundException) { Missing(path); return default; }
            catch (System.Exception e) { Fail(e.Message); return default; }
        }

        public static EventInstance Create2D(string path)
        {
            Trace("start", path);
            if (!Ready) return default;
            try { return NewInstance(path); }
            catch (EventNotFoundException) { Missing(path); return default; }
            catch (System.Exception e) { Fail(e.Message); return default; }
        }

        /// <summary>Fire-and-forget one-shot with up to three parameters.</summary>
        public static void OneShot(string path, Vector3 position, string p1 = null, float v1 = 0f, string p2 = null, float v2 = 0f,
            string p3 = null, float v3 = 0f, float volumeDb = 0f, string p4 = null, float v4 = 0f, string p5 = null, float v5 = 0f,
            float semitones = 0f)
        {
            Trace("oneshot", path, p1, v1, p2, v2, p3, v3, p4, v4, p5, v5);
            if (!Ready) return;
            try
            {
                var instance = NewInstance(path);
                instance.set3DAttributes(RuntimeUtils.To3DAttributes(position));
                if (p1 != null) instance.setParameterByName(p1, v1);
                if (p2 != null) instance.setParameterByName(p2, v2);
                if (p3 != null) instance.setParameterByName(p3, v3);
                if (p4 != null) instance.setParameterByName(p4, v4);
                if (p5 != null) instance.setParameterByName(p5, v5);
                if (volumeDb != 0f) instance.setVolume(Mathf.Pow(10f, volumeDb / 20f));
                if (semitones != 0f) instance.setPitch(Mathf.Pow(2f, semitones / 12f));
                instance.start();
                instance.release();
            }
            catch (EventNotFoundException) { Missing(path); }
            catch (System.Exception e) { Fail(e.Message); }
        }

        public static void OneShot2D(string path, string p1 = null, float v1 = 0f)
        {
            Trace("oneshot", path, p1, v1);
            if (!Ready) return;
            try
            {
                var instance = NewInstance(path);
                if (p1 != null) instance.setParameterByName(p1, v1);
                instance.start();
                instance.release();
            }
            catch (EventNotFoundException) { Missing(path); }
            catch (System.Exception e) { Fail(e.Message); }
        }

        /// <summary>
        /// True when a loop the game still wants is gone: never created, or FMOD finished it by itself
        /// (STOPPED with a still-valid handle). A finished instance is released so the caller re-creates it.
        /// Only call this on instances that were started.
        /// </summary>
        public static bool Finished(ref EventInstance instance)
        {
            if (!instance.isValid()) return true;
            if (instance.getPlaybackState(out var state) != FMOD.RESULT.OK || state != PLAYBACK_STATE.STOPPED) return false;
            Note("loop finished by itself, restarting");
            instance.release();
            instance = default;
            return true;
        }

        public static void Stop(ref EventInstance instance, bool immediate = false)
        {
            if (!instance.isValid()) return;
            instance.stop(immediate ? STOP_MODE.IMMEDIATE : STOP_MODE.ALLOWFADEOUT);
            instance.release();
            instance = default;
        }

        static readonly System.Collections.Generic.Dictionary<string, EventDescription> descriptions =
            new System.Collections.Generic.Dictionary<string, EventDescription>();

        /// <summary>A new instance from the event's description, looked up by path once (audit cost-3). Throws EventNotFoundException
        /// for a path the banks do not have, as RuntimeManager.CreateInstance does.</summary>
        static EventInstance NewInstance(string path)
        {
            if (!descriptions.TryGetValue(path, out var description) || !description.isValid())
            {
                description = RuntimeManager.GetEventDescription(path);
                descriptions[path] = description;
            }
            description.createInstance(out var instance);
            return instance;
        }

        static readonly System.Collections.Generic.Dictionary<string, PARAMETER_ID> globalIds =
            new System.Collections.Generic.Dictionary<string, PARAMETER_ID>();
        static readonly System.Collections.Generic.Dictionary<string, float> globalSent = new System.Collections.Generic.Dictionary<string, float>();

        /// <summary>A global parameter, by an id looked up once and only when its value changes (audit cost-3).</summary>
        public static void SetGlobal(string name, float value)
        {
            if (!Ready) return;
            try
            {
                if (globalSent.TryGetValue(name, out var sent) && Mathf.Abs(sent - value) <= 1e-3f) return;
                if (!globalIds.TryGetValue(name, out var id))
                {
                    if (RuntimeManager.StudioSystem.getParameterDescriptionByName(name, out PARAMETER_DESCRIPTION info) != FMOD.RESULT.OK) return;
                    id = info.id;
                    globalIds[name] = id;
                }
                RuntimeManager.StudioSystem.setParameterByID(id, value);
                globalSent[name] = value;
            }
            catch (System.Exception e) { Fail(e.Message); }
        }

        /// <summary>Looks up a parameter id once so per-frame updates can use setParameterByID.</summary>
        public static FMOD.Studio.PARAMETER_ID ParameterId(string eventPath, string parameter)
        {
            if (!Ready) return default;
            try
            {
                var description = RuntimeManager.GetEventDescription(eventPath);
                description.getParameterDescriptionByName(parameter, out PARAMETER_DESCRIPTION info);
                return info.id;
            }
            catch (EventNotFoundException) { Missing(eventPath); return default; }
            catch (System.Exception e) { Fail(e.Message); return default; }
        }

        public static void Move(EventInstance instance, Vector3 position)
        {
            if (instance.isValid()) instance.set3DAttributes(RuntimeUtils.To3DAttributes(position));
        }
    }
}
