using FMOD.Studio;
using UnityEngine;

namespace FrontRooms.Audio
{
    /// <summary>
    /// The office terminals' power-on (声音设计, Red's mix of 2026-12-19; 游戏视觉's FrontRoomsTerminalScreen.BootSound names the moments,
    /// power_on 20_design section 4): the PC's switch and its tube at TerminalPowerOn, the disk as DOS loads at TerminalDiskSeek
    /// (2.55 s in; it fades if a key skips the boot). TerminalPostBeep (2.45 s) stays silent: no beep has been picked. The Screen bus
    /// stays live in the close-up, where most boots are watched. The director adds this to itself.
    /// </summary>
    public sealed class FrontRoomsTerminalSound : MonoBehaviour
    {
        EventInstance disk;
        FrontRoomsTerminalScreen diskAt;

        void OnEnable()
        {
            FrontRoomsTerminalScreen.BootSound += OnBootSound;
            FrontRoomsTerminalScreen.BootDone += OnBootDone;
        }

        void OnDisable()
        {
            FrontRoomsTerminalScreen.BootSound -= OnBootSound;
            FrontRoomsTerminalScreen.BootDone -= OnBootDone;
            FrontRoomsFmod.Stop(ref disk, true);
            diskAt = null;
        }

        void OnBootSound(FrontRoomsTerminalScreen terminal, string sound)
        {
            if (terminal == null || !FrontRoomsFmod.Ready) return;
            var at = terminal.transform.position;
            if (sound == "TerminalPowerOn") FrontRoomsFmod.OneShot(SoundIds.TerminalPowerOn, at);
            else if (sound == "TerminalDiskSeek")
            {
                FrontRoomsFmod.Stop(ref disk);
                disk = FrontRoomsFmod.Create(SoundIds.TerminalDisk, at);
                if (!disk.isValid()) return;
                disk.start();
                diskAt = terminal;
            }
        }

        void OnBootDone(FrontRoomsTerminalScreen terminal, TerminalBootKind kind, bool skipped)
        {
            if (terminal != diskAt) return;
            if (skipped) FrontRoomsFmod.Stop(ref disk);
            else if (disk.isValid()) { disk.release(); disk = default; }   // it plays its last second out by itself
            diskAt = null;
        }
    }
}
