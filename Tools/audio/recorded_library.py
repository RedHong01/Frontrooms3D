"""FrontRooms recorded sound library: real recordings -> modular FMOD assets.

    python3 recorded_library.py ingest    # copy the downloaded originals into AudioSource/Recorded
    python3 recorded_library.py analyze   # onset / band / hum report for every source (build/library_analysis.json)
    python3 recorded_library.py build     # cut, clean, layer and level -> AudioSource/FMOD_Library + manifest
    python3 recorded_library.py credits   # rewrite the recorded-source table in Documentation/AUDIO_LICENSES.md

Originals are never edited. Every processed asset is mono 48 kHz / 24-bit,
starts within 5 ms of its transient, ends on a 20-50 ms fade, peaks at or
below -3 dBFS, and is named <owner>_<module>_<surface>_<gait>_<layer>_<nn>.wav.
"""
import array
import json
import math
import os
import random
import shutil
import subprocess
import sys
import wave
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))                 # Frontrooms3D
RAW = os.path.join(ROOT, "AudioSource", "Recorded")                     # untouched originals
LIB = os.path.join(ROOT, "AudioSource", "FMOD_Library")                 # processed, FMOD-ready
BUILD = os.path.join(HERE, "build")
DOWNLOADS = os.path.expanduser("~/Downloads")
SR = 48000

# id, Freesound user, file, licence, folder, what it becomes
CATALOG = [
    (148466, "conleec", "148466__conleec__foley_footsteps_carpet_001.wav", "CC0", "Footsteps",
     "Player carpet-tile steps (walk, stop)"),
    (256209, "hannagreen", "256209__hannagreen__foodsteps-sneakers-on-carpet_mono.wav", "CC0", "Footsteps",
     "Player carpet body (sneakers)"),
    (560477, "jeroberts92", "560477__jeroberts92__carpet-dress-shoes.wav", "CC0", "Footsteps",
     "Relay steps (hard sole on carpet)"),
    (575318, "taure", "575318__taure__run-carpet.wav", "CC0", "Footsteps", "Player carpet body (run)"),
    (575321, "taure", "575321__taure__walk-carpet.wav", "CC0", "Footsteps", "Player carpet body (walk)"),
    (187617, "bewagne", "187617__bewagne__wet_soggy_squishy_footsteps.wav", "CC-BY 3.0", "Wet",
     "Not used since 2026-10-22 (original kept for provenance only)"),
    (583287, "Profispiesser", "583287__profispiesser__fx-sasc-wet-water-rag-movement-squishy-soggy-movement-plants.wav",
     "CC0", "Wet", "Moisture, peel and soaked squelch layers"),
    (768656, "Nox_Sound", "768656__nox_sound__foley_door_wood_handle_metal_locked_sequence_stereo.wav", "CC0",
     "Doors", "Handle, locked rattle, blow rattle, stream-door seat"),
    (341176, "klangfabrik", "341176__klangfabrik__stairwell-door-panic-bar-and-slam.wav", "CC0", "Doors",
     "Stairwell EXIT door: crash bar and steel close; Relay blow hit (-4 st)"),
    (843829, "thaighaudio", "843829__thaighaudio__doorwood_community-centre-door-a-test_thaighaudio_2026.wav", "CC0",
     "Doors", "Stream-door swing and release, unlatch, latches, stops, Relay blow hit"),
    (160213, "qubodup", "160213__qubodup__kickingforcingbreaking-wooden-door.flac", "CC0", "Doors",
     "Door splitting, break-through"),
    (683823, "Kinoton", "683823__kinoton__wooden-door-old-mansion.wav", "CC0", "Doors",
     "Title double door: the open (latch and push) and the close (a heavy wooden thud)"),
    (347153, "Mediaman57", "347153__mediaman57__key-unlocking-door.wav", "CC0", "Locks",
     "Unlock shot: key in, turn, bolt drawn, key out"),
    (468937, "timothyd4y", "468937__timothyd4y__closet-doorknob-turn.wav", "CC0", "Locks",
     "Unlock shot: the knob turned and its spring-back"),
    (451139, "kyles", "451139__kyles__door-wood-residential-turn-knob-open-close-thud-with-spring-deadbolt-leftside-onmic-"
                      "right-side-offmic.flac", "CC0", "Locks", "Title door: the deadbolt thrown from the far side"),
    (454098, "kyles", "454098__kyles__neon-tube-fluorescent-light-hum-cu2.flac", "CC0", "Fluorescent",
     "Hum bed, fixture loop"),
    (125064, "EverydaySounds", "125064__everydaysounds__faulty-fluorescent-light-starter-hum.wav", "CC0",
     "Fluorescent", "Fixture strike / starter buzz"),
    (232447, "mmaruska", "232447__mmaruska__lights-flicker-on.wav", "CC0", "Fluorescent", "Fixture strike, tick"),
    (406508, "kyles", "406508__kyles__room-tone-hotel-hallway-quiet-carpeted-light-ventilation-distant-voices-and-"
                      "occasional-elevator-beeps-and-dish-cutlery-gaza-2016.wav", "CC0", "RoomTone",
     "Air beds (carpeted hallway; the large-space bed slowed to 0.84x)"),
    (341512, "klankbeeld", "341512__klankbeeld__roomtone-emptymall-indoors-04-160327_00.wav", "CC-BY 4.0",
     "RoomTone", "Not used since 2026-10-22 (original kept for provenance only)"),
    (376607, "Soundkrampf", "376607__soundkrampf__window-hit-without-breaking.wav", "CC0", "Glass",
     "Window crack"),
    (575283, "TRP", "575283__trp__various-window-breaks-smashes.flac", "CC0", "Glass", "Window crack and shatter"),
    (616835, "TRP", "616835__trp__keys-various-jingle-2012.wav", "CC0", "Keys", "Key pickup"),
    (611276, "xkeril", "611276__xkeril__clothes-rustling-when-running.wav", "CC0", "Cloth",
     "Cloth layer, cloth event"),
    (637479, "kyles", "637479__kyles__door-metal-institutional-push-bar-open-close.flac", "CC0", "Doors",
     "EXIT crash bar and close"),
    (557348, "launchsite", "557348__launchsite__hyacinthe_door-with-push-bar_edited.wav", "CC0", "Doors",
     "EXIT crash bar and close"),
    (637477, "kyles", "637477__kyles__door-metal-industrial-hockey-shack-open-close-latch.flac", "CC0", "Doors",
     "EXIT crash bar and close, the leaf behind the chain"),
    (453301, "kyles", "453301__kyles__chains-thick-drop-fall.flac", "CC0", "Chains",
     "EXIT chain: tug and drop"),
    (167913, "ani_music", "167913__ani_music__steel-chain-soft-drop.wav", "CC0", "Chains",
     "EXIT chain: drop on carpet"),
    (330635, "leonelmail", "330635__leonelmail__padlock-chain-lock-unlock.mp3", "CC0", "Chains",
     "EXIT chain: pulled through"),
    (733605, "C_Sander", "733605__c_sander__chains_shake.wav", "CC0", "Chains",
     "EXIT chain: rattle, pitched down"),
    (536414, "Rudmer_Rotteveel", "536414__rudmer_rotteveel__small-padlock-opening.wav", "CC0", "Locks",
     "EXIT padlock"),
    (632489, "ani_music", "632489__ani_music__opening-a-steel-padlock-shackle-take-c.wav", "CC0", "Locks",
     "EXIT padlock"),
    (844287, "randbsoundbites", "844287__randbsoundbites__heavy-breathing.wav", "CC0", "Body",
     "Breath, heavy"),
    (422342, "BehanSean", "422342__behansean__heavy-breathing.wav", "CC0", "Body",
     "Breath, calm"),
    (571204, "SamuelGremaud", "571204__samuelgremaud__heartbeat.wav", "CC0", "Body",
     "Heartbeat"),
    (407303, "kyles", "407303__kyles__door-wood-heavy-open-close-soft-slide-thuds-roomy.wav", "CC0", "Doors",
     "Relay steps: the landing layer"),
    (450791, "kyles", "450791__kyles__door-slam-distant-roomy-boom.wav", "CC0", "Doors",
     "Relay steps: the low tail"),
    (570004, "Sheyvan", "570004__sheyvan__metal-door-slam-heavy-reverb-1.wav", "CC0", "Doors",
     "Relay steps: the building's answer"),
    (155753, "klangfabrik", "155753__klangfabrik__stairwellloop.aiff", "CC0", "RoomTone",
     "Stairwell air"),
    (502180, "thaighaudio", "502180__thaighaudio__atrl-door-constant-low-ventilation-wind-tone-tk01.flac", "CC0", "RoomTone",
     "Air through the far door's gap"),
    (770282, "Sadiquecat", "770282__sadiquecat__wind-whistle-3.flac", "CC0", "RoomTone",
     "The far door's whistle"),
    (593939, "mincedbeats", "593939__mincedbeats__bathroom-door-handle.wav", "CC0", "Locks",
     "The far door's handle"),
    (571276, "gecop", "571276__gecop__deur_studio.wav", "CC0", "Doors",
     "The far door's pull"),
    (372901, "FairhavenCollection", "372901__fairhavencollection__reverberant-door-slamming.wav", "CC0", "Doors",
     "A door far below"),
    (106128, "j1987", "106128__j1987__halldoor.wav", "CC0", "Doors",
     "A door far below"),
    (148462, "conleec", "148462__conleec__foley_footsteps_metal_001.wav", "CC0", "Footsteps",
     "Player on steel stairs: walk, run, stop"),
    (698697, "IENBA", "698697__ienba__footsteps-on-metal.wav", "CC0", "Footsteps",
     "Player on steel stairs: walk"),
    (537740, "steeltowngaming", "537740__steeltowngaming__locking-metal-deadbolt-on-wood-door.wav", "CC0", "Locks",
     "Bolt, variations"),
    (218324, "SpliceSound", "218324__splicesound__julians-door-turn-doorknob-without-latch.wav", "CC0", "Locks",
     "Knob turn, variations"),
    (342873, "Pfannkuchn", "342873__pfannkuchn__wooden-door-1-opening-and-closing-with-different-speeds-and-articulations.wav", "CC0", "Doors",
     "Latch strike, variations"),
    (627768, "ahriik", "627768__ahriik__door-open-close-1-on-axis.wav", "CC0", "Doors",
     "Latch strike, variations"),
    (757195, "HenKonen", "757195__henkonen__door-light-with-latch-2.wav", "CC0", "Doors",
     "Unlatch, variations"),
    (402466, "LampEight", "402466__lampeight__door-close-heavy-wooden-slow-quiet-seal-theatre.wav", "CC0", "Doors",
     "Title door seat, variation"),
    (484157, "TemperMode", "484157__tempermode__fluorescent-light-flickering-1.wav", "CC0", "Fluorescent",
     "Fixture ticks, variations"),
    (637546, "kyles", "637546__kyles__fluorescent-light-turn-on-hum-buzz-various.flac", "CC0", "Fluorescent",
     "Fixture strikes, variations"),
    (203306, "mzui", "203306__mzui__room-tone-office-13.wav", "CC0", "RoomTone",
     "Office air"),
    (708021, "Soup_UnderScore", "708021__soup_underscore__empty-office-space-room-tone-with-aircon-sfx.wav", "CC0", "RoomTone",
     "Office air, raised to 60 Hz mains"),
    (804975, "Alpaca_Audio", "804975__alpaca_audio__footsteps-carpet-run.wav", "CC0", "Footsteps",
     "Player carpet run, variations"),
    (234855, "mlsulli", "234855__mlsulli__footsteps_carpet.wav", "CC0", "Footsteps",
     "Player carpet walk, variations"),
    (406261, "Anthousai", "406261__anthousai__hit-glass-window-01.wav", "CC0", "Glass",
     "Pane hit, variation"),
    (648134, "5plus5equalspatata", "648134__5plus5equalspatata__window-break.wav", "CC0", "Glass",
     "Pane gives way, variation"),
    (552161, "quantumriver", "552161__quantumriver__keys-jingling-and-dropping.wav", "CC0", "Keys",
     "Key pickup, variations"),
    (450357, "kyles", "450357__kyles__keys-handful-pickup-put-down-wood-table-with-cloth-rattly-jingle-various.flac", "CC0", "Keys",
     "Key pickup, variations"),
    (555307, "Nox_Sound", "555307__nox_sound__foley_cloth_movement_jacket_96khz.wav", "CC0", "Cloth",
     "Cloth, variations"),
    (429080, "leonelmail", "429080__leonelmail__shirt-clothing-movement.mp3", "CC0", "Cloth",
     "Cloth, variations"),
    (637870, "kyles", "637870__kyles__television-tv-on-off-crt-buzz-close.flac", "CC0", "Screen",
     "CRT whine and power"),
    (784207, "OverlookHotelRecords", "784207__overlookhotelrecords__13-inch-sharp-linytron-tv-circa-1970s.wav", "CC0", "Screen",
     "CRT power"),
    (427110, "buzzatsea", "427110__buzzatsea__door-fireproof-stairwell-squeaky-faint-walking-stairs.wav", "CC0", "Doors",
     "The EXIT door's closer"),
    (727367, "mrmonkeychunkey", "727367__mrmonkeychunkey__footsteps-on-concrete-with-shoes.wav", "CC0", "Footsteps",
     "Player on the station's hard floor: walk, run, stop"),
    # Red's mix of 2026-12-19 22:52 (the mixer page). Freesound's high-quality previews stand in for the originals, which need a
    # signed-in download each: swap the file and its name here, then run `gap_picks` again.
    (524908, "Engineer_815", "524908__engineer_815__starter-75hp__preview-hq.ogg", "CC0", "Electric",
     "The catch: a big contactor slamming in (A1)"),
    (453445, "kyles", "453445__kyles__hum-electric-transformer-in-large-room__preview-hq.ogg", "CC0", "Electric",
     "The Relay's low hum: its transformer (A2)"),
    (852144, "studiogreenhill", "852144__studiogreenhill__thin-metal-rattle__preview-hq.ogg", "CC0", "Metal",
     "The Relay's load scraping the ceiling grid (A3)"),
    (683717, "sweet_niche", "683717__sweet_niche__wood-door-creaks__preview-hq.ogg", "CC0", "Doors",
     "The Relay forcing through a door frame (A4)"),
    (698824, "Funky_Audio", "698824__funky_audio__floor-boards-creaking-slowly__preview-hq.ogg", "CC0", "Doors",
     "The Relay leaning on a door it listens at (A5)"),
    (452609, "kyles", "452609__kyles__door-wood-old-heavy-kick-open__preview-hq.ogg", "CC0", "Doors",
     "A door breaking in: the kick (A6)"),
    (669670, "vestibule-door", "669670__vestibule-door__grab-impact-with-clothing-rustle__preview-hq.ogg", "CC0", "Cloth",
     "The catch: the grab (B4)"),
    (556714, "NachtmahrTV", "556714__nachtmahrtv__bending-metal__preview-hq.ogg", "CC0", "Metal",
     "The Relay yanking a steel closet: the door bending (C2)"),
    (723974, "Saladsounds", "723974__saladsounds__wooden-door-breaks__preview-hq.ogg", "CC0", "Doors",
     "The Relay's blows: the wood splitting (C3)"),
    (438439, "craigsmith", "438439__craigsmith__metal-rattling-door__preview-hq.ogg", "CC0", "Doors",
     "A broken door's loose hardware (C6)"),
    (616850, "TRP", "616850__trp__tv-crt-turning-on-off-static-click__preview-hq.ogg", "CC0", "Screen",
     "The office terminal's tube coming on (D2)"),
    (419518, "14GPanska_Dollingerova_Nikol", "419518__14gpanska_dollingerova_nikol__chair-on-carpet__preview-hq.ogg", "CC0", "Chairs",
     "An office chair rolling on carpet (B1)"),
    (511838, "arms84", "511838__arms84__office-chair-rolls-01__preview-hq.ogg", "CC0", "Chairs",
     "Its casters swivelling (B2)"),
    (702165, "badbear904", "702165__badbear904__chair-bump__preview-hq.ogg", "CC0", "Chairs",
     "A chair running into something (B3)"),
    (507473, "Wallch503", "507473__wallch503__body-drag__preview-hq.ogg", "CC0", "Cloth",
     "Being pulled out of a hiding place (B5)"),
    (559681, "jakubp.jp", "559681__jakubp.jp__metal-desk-fist-punch__preview-hq.ogg", "CC0", "Metal",
     "A knee on the steel desk (B6)"),
    # The black and white round the Relay (Red 2026-12-20: 「甲 翻牌」): also previews, for the same reason.
    (339015, "ROBAMOS", "339015__robamos__index-card-flip-manipulation__preview-hq.ogg", "CC0", "Paper",
     "The black and white's flips: a pixel taking the place's own colour"),
    (319154, "cmorris035", "319154__cmorris035__index-card-flips__preview-hq.ogg", "CC0", "Paper",
     "The same: index cards"),
    (854140, "Oldome", "854140__oldome__ratchet-crank-small-clicking__preview-hq.ogg", "CC0", "Metal",
     "The flips: red, green and blue (one ratchet at three rates)"),
    (643563, "el_boss", "643563__el_boss__radial-knob-clicks__preview-hq.ogg", "CC0", "Metal",
     "The same: a dial's detents"),
    (807384, "tt_runscript", "807384__tt_runscript__contactor-overload-relay__preview-hq.ogg", "CC0", "Electric",
     "The flips: black or white (small relays)"),
    (174770, "Zott820", "174770__zott820__clicking-dial-on-toy__preview-hq.ogg", "CC0", "Metal",
     "The same: a plastic dial"),
    (877301, "loganzsound", "877301__loganzsound__rotary-selector-ticks__preview-hq.ogg", "CC0", "Metal",
     "The flips: a pixel coming to rest"),
    (154674, "crcavol", "154674__crcavol__tv-light-static__preview-hq.ogg", "CC0", "Screen",
     "The aged screen: its static at rest"),
    (541812, "hetanoyokozuki", "541812__hetanoyokozuki__60hz-tube-radio-hum__preview-hq.ogg", "CC0", "Screen",
     "The aged screen: what is left of a tube's hum over 320 Hz"),
    (174754, "sgarrison2127", "174754__sgarrison2127__glass-creaking__preview-hq.ogg", "CC0", "Glass",
     "The aged screen bulging: glass under load"),
    (176577, "sgarrison2127", "176577__sgarrison2127__creaking-glass-slowed-down__preview-hq.ogg", "CC0", "Glass",
     "The same: the long one"),
    # Red 2026-12-20 (the lamps step back, the air comes forward): the building's air. HQ previews for now; swap in the originals.
    (85716, "tmkappelt", "85716__tmkappelt__preview-hq.ogg", "CC0", "Ambience",
     "A ceiling diffuser, take B (Ambience/Vent)"),
    (366100, "leonelmail", "366100__leonelmail__preview-hq_decoded.flac", "CC0", "Ambience",
     "A ceiling diffuser, take C: office-building air conditioning (Ambience/Vent)"),
    (443868, "eardeer", "443868__eardeer__preview-hq.ogg", "CC0", "Ambience",
     "Water running in a pipe behind the wall (Ambience/Pipe)"),
]

# BigSoundBank originals (CC0, recorded by Joseph SARDIN): number, file, folder, page, what it becomes
BSB = [
    (616, "bsb_616_0616.wav", "Doors", "https://bigsoundbank.com/creaking-metallic-door-s0616.html",
     "The office wardrobe's hinge (the first floor's nudge)"),
    (1396, "bsb_1396_1396.wav", "Screen", "https://bigsoundbank.com/floppy-disk-3-5-reading-s1396.html",
     "The office terminal's disk (D1)"),
    (321, "bsb_321_0321.wav", "Screen", "https://bigsoundbank.com/switch-5-s0321.html",
     "The office terminal's power switch (D4)"),
    (3598, "bsb_3598_3598.wav", "Ambience", "https://bigsoundbank.com/ventilation-5-s3598.html",
     "A ceiling diffuser, take A (Ambience/Vent)"),
    (1233, "bsb_1233_1233.wav", "Ambience", "https://bigsoundbank.com/air-water-heat-pump-back-s1233.html",
     "The far air handler (Ambience/AirHandler)"),
]

TITLES = {  # Freesound titles, for attribution
    187617: "wet_soggy_squishy_footsteps.wav",
    341512: "roomtone emptymall indoors 04 160327_00.wav",
}
# CC-BY originals that stay in AudioSource/Recorded (the repo redistributes them, so they keep their credit
# lines) but feed nothing: no asset, no bank, no build since the 2026-10-22 licence fix. Every sound in the
# game is CC0 or made for FrontRooms.
UNUSED = {187617, 341512}
CHANGES = {  # what was done to each attributed source (CC-BY asks for it)
    187617: "Cut into single steps, band-limited, denoised and level-matched",
    341512: "Cut, 50 Hz mains hum notched out, filtered, looped and level-matched",
}


def url(sid, user):
    return "https://freesound.org/people/%s/sounds/%d/" % (user, sid)


def raw_path(entry):
    return os.path.join(RAW, entry[4], entry[2])


# ----------------------------------------------------------------- ingest
def ingest():
    copied = 0
    for e in CATALOG:
        dst = raw_path(e)
        if os.path.exists(dst):
            continue
        src = os.path.join(DOWNLOADS, e[2])
        if not os.path.exists(src):
            print("MISSING", e[2])
            continue
        os.makedirs(os.path.dirname(dst), exist_ok=True)
        shutil.copy2(src, dst)
        copied += 1
    with open(os.path.join(RAW, "SOURCES.json"), "w") as f:
        json.dump([dict(id=e[0], user=e[1], file=os.path.join(e[4], e[2]), license=e[3], url=url(e[0], e[1]),
                        use=e[5]) for e in CATALOG] +
                  [dict(id="bsb-%d" % e[0], user="Joseph SARDIN (BigSoundBank)", file=os.path.join(e[2], e[1]), license="CC0",
                        url=e[3], use=e[4]) for e in BSB], f, indent=1)
    print("ingested", copied, "new;", len(CATALOG), "catalogued in", RAW)


# ----------------------------------------------------------------- decode helpers
def decode(path, rate=SR, channel=None, start=None, dur=None, filters=None):
    """Decode to mono float list via ffmpeg (optionally one channel, a window, a filter chain)."""
    cmd = ["ffmpeg", "-v", "error"]
    if start is not None:
        cmd += ["-ss", "%.4f" % start]
    if dur is not None:
        cmd += ["-t", "%.4f" % dur]
    cmd += ["-i", path]
    af = []
    if channel is not None:
        af.append("pan=mono|c0=c%d" % channel)
    if filters:
        af.append(filters)
    if af:
        cmd += ["-af", ",".join(af)]
    cmd += ["-ac", "1", "-ar", str(rate), "-f", "f32le", "-"]
    data = subprocess.run(cmd, check=True, capture_output=True).stdout
    a = array.array("f")
    a.frombytes(data)
    return a


def envelope(sig, rate, hop_ms=5.0):
    hop = max(1, int(rate * hop_ms / 1000))
    out = []
    for i in range(0, len(sig) - hop + 1, hop):
        s = 0.0
        for v in sig[i:i + hop]:
            s += v * v
        out.append(math.sqrt(s / hop))
    return out


def db(x):
    return 20 * math.log10(max(x, 1e-9))


def onsets(env, hop_ms=5.0, rise_db=9.0, floor_db=-55.0, min_gap_ms=120.0):
    """Energy-rise onsets: frame level jumps rise_db above the recent minimum."""
    gap = int(min_gap_ms / hop_ms)
    found, last = [], -10 ** 9
    lv = [db(v) for v in env]
    for i in range(4, len(lv)):
        recent = min(lv[max(0, i - 12):i - 1])
        if lv[i] > floor_db and lv[i] - recent >= rise_db and i - last >= gap:
            j = i                                         # walk to the local peak
            while j + 1 < len(lv) and lv[j + 1] >= lv[j]:
                j += 1
            found.append(dict(t=round((i - 1) * hop_ms / 1000, 3), peak_t=round(j * hop_ms / 1000, 3),
                              peak_db=round(lv[j], 1)))
            last = i
    return found


def goertzel(sig, rate, f):
    w = 2 * math.pi * f / rate
    c = 2 * math.cos(w)
    s1 = s2 = 0.0
    for x in sig:
        s0 = x + c * s1 - s2
        s2, s1 = s1, s0
    p = s1 * s1 + s2 * s2 - c * s1 * s2
    return math.sqrt(max(p, 0.0)) / len(sig)


# ----------------------------------------------------------------- analyze
def analyze():
    report = {}
    for e in CATALOG:
        path = raw_path(e)
        info = dict(use=e[5])
        rate = 16000
        sig = decode(path, rate)
        info["seconds"] = round(len(sig) / rate, 2)
        env = envelope(sig, rate)
        lv = sorted(db(v) for v in env)
        info["floor_db"] = round(lv[int(len(lv) * .1)], 1)
        info["median_db"] = round(lv[len(lv) // 2], 1)
        info["peak_db"] = round(lv[-1], 1)
        info["onsets"] = onsets(env)
        low = envelope(decode(path, rate, filters="lowpass=f=250,lowpass=f=250"), rate, 20)
        high = envelope(decode(path, rate, filters="highpass=f=1500,highpass=f=1500"), rate, 20)
        info["low_vs_high_db"] = round(db(sum(low) / len(low)) - db(sum(high) / len(high)), 1)
        if e[4] in ("Fluorescent", "RoomTone"):
            hs = decode(path, 4000, start=2.0, dur=8.0)
            cand = {}
            for f in (50, 60, 100, 120, 150, 180, 200, 240, 300, 360):
                cand[str(f)] = round(db(goertzel(hs, 4000, f)), 1)
            info["hum_db"] = cand
            best, bestv = None, -1
            for f10 in range(900, 2600, 2):                # 90-260 Hz in 0.2 Hz steps
                v = goertzel(hs, 4000, f10 / 10)
                if v > bestv:
                    best, bestv = f10 / 10, v
            info["strongest_90_260_hz"] = best
        report[str(e[0])] = info
        print(e[0], e[1], info["seconds"], "s floor", info["floor_db"], "median", info["median_db"], "peak",
              info["peak_db"], "onsets", len(info["onsets"]), "low-high", info["low_vs_high_db"],
              ("hum %s best %s" % (info.get("hum_db"), info.get("strongest_90_260_hz"))) if "hum_db" in info else "")
    os.makedirs(BUILD, exist_ok=True)
    with open(os.path.join(BUILD, "library_analysis.json"), "w") as f:
        json.dump(report, f, indent=1)


# ================================================================= build
CACHE = os.path.join(BUILD, "lib_cache")
CREAK = os.path.join(ROOT, "Assets", "Resources", "Audio", "door-creak.wav")    # BigSoundBank 3205, CC0
MANIFEST = {}
CHANNEL = {}
TAU = 2 * math.pi

HUM_NOTCH = "equalizer=f=120:t=q:w=6:g=-5,equalizer=f=240:t=q:w=6:g=-4"      # keep bodies off the hum
MAINS_50 = ",".join("equalizer=f=%d:t=q:w=8:g=%d" % fg for fg in ((50, -12), (100, -16), (150, -10), (200, -14),
                                                                   (300, -10)))
BODY_CARPET = "highpass=f=45," + HUM_NOTCH + ",equalizer=f=180:t=q:w=1:g=2,highshelf=f=4500:g=-3,lowpass=f=12000"
BODY_TILE = "highpass=f=60," + HUM_NOTCH + ",equalizer=f=2800:t=q:w=1:g=2.5,lowpass=f=14000"
RELAY_BODY = "highpass=f=35,equalizer=f=90:t=q:w=1:g=3," + HUM_NOTCH + ",lowpass=f=3800,lowpass=f=3800"
THAIG = "highpass=f=50,equalizer=f=560:t=q:w=4:g=-14,afftdn=nr=10:nf=-62:tn=1"
KLANG = "highpass=f=50,afftdn=nr=14:nf=-54:tn=1"
# 843829 swing textures (+37..40 dB of make-up gain later): the hall's 10-60 Hz rumble and >9 kHz hiss out, the
# leaf's 550 Hz mode only trimmed (THAIG's -14 dB notch would take the wood out of a swing), light denoise.
# The hall floor stays ~12 dB (LUFS) under each swing: in the game it sits ~6 dB under the air/hum bed.
# anlmdn=s=0.0001 instead of afftdn takes it 6 dB further down but bares the chatter's 14 Hz ticks.
STREAM = "highpass=f=80,highpass=f=80,equalizer=f=556:t=q:w=4:g=-4,afftdn=nr=10:nf=-70:tn=1,lowpass=f=9000"
GROAN = ",equalizer=f=427:t=q:w=5:g=-5"            # 843829 @24.9-25.8 only: its 427 Hz groan sits +15 dB proud
SEAT = "highpass=f=50,lowpass=f=400,lowpass=f=400"   # 768656 leaf-in-frame thumps without the lever clicks
TITLE = "highpass=f=35,lowpass=f=12000"               # 683823: clean 24-bit takes in digital silence; keep the weight
KEY = "highpass=f=70,afftdn=nr=8:nf=-55:tn=1,lowpass=f=14000"   # 347153: a -53 dB floor under a close-miked key
KNOB = "highpass=f=80,adeclip,lowpass=f=14000"         # 468937: five clipped samples in the spring-back (0.88 s)


def entry(sid):
    return next(e for e in CATALOG if e[0] == sid)


def src(sid):
    return sid if isinstance(sid, str) else raw_path(entry(sid))


def bsb(num):
    """A BigSoundBank original's path (decode, prepared and cut take it as they take a Freesound id)."""
    e = next(e for e in BSB if e[0] == num)
    return os.path.join(RAW, e[2], e[1])


def st(semitones):
    return 2 ** (semitones / 12.0)


def varispeed(ratio):
    """Tape-style speed change: pitch and length move together (the classic Foley weight trick)."""
    return "aresample=%d,asetrate=%d,aresample=%d" % (SR, round(SR * ratio), SR)


def denoise(floor_db, nr=12):
    return "afftdn=nr=%d:nf=%d:tn=1" % (nr, max(-80, min(-20, int(floor_db))))


def channels(path):
    out = subprocess.run(["ffprobe", "-v", "error", "-select_streams", "a:0", "-show_entries", "stream=channels",
                          "-of", "csv=p=0", path], check=True, capture_output=True, text=True).stdout
    return int(out.strip().split(",")[0])


def best_channel(path):
    """Stereo recordings: keep the channel with the larger peak-to-floor ratio (no comb filtering from a fold-down)."""
    if channels(path) == 1:
        return None
    best, score = 0, -1e9
    for c in range(2):
        lv = sorted(db(v) for v in envelope(decode(path, 16000, channel=c, filters="highpass=f=40"), 16000, 10))
        snr = lv[int(len(lv) * .995)] - lv[int(len(lv) * .2)]
        if snr > score:
            best, score = c, snr
    return best


def prepared(sid, chain=""):
    """The whole source through an ffmpeg chain at 48 kHz mono, cached on disk."""
    path = src(sid)
    if path not in CHANNEL:
        CHANNEL[path] = best_channel(path)
    ch = CHANNEL[path]
    name = sid if isinstance(sid, int) else os.path.splitext(os.path.basename(path))[0]
    f = os.path.join(CACHE, "%s_%s_%08x.f32" % (name, ch, zlib.crc32(chain.encode())))
    if not os.path.exists(f):
        os.makedirs(CACHE, exist_ok=True)
        with open(f, "wb") as fh:
            decode(path, SR, channel=ch, filters=chain or None).tofile(fh)
    a = array.array("f")
    with open(f, "rb") as fh:
        a.frombytes(fh.read())
    return a


# ----------------------------------------------------------------- events and picks
def detect(sig, hop_ms=2.5, merge_ms=110, above_db=14, max_tail=.9):
    """Regions above floor+above_db, merged across short gaps (heel + toe = one step)."""
    env = envelope(sig, SR, hop_ms)
    lv = [db(v) for v in env]
    s = sorted(lv)
    floor = s[int(len(s) * .2)]
    thr = max(floor + above_db, s[-1] - 42)
    regs, i, n = [], 0, len(lv)
    while i < n:
        if lv[i] > thr:
            j = i
            while j < n and lv[j] > thr:
                j += 1
            if regs and (i - regs[-1][1]) * hop_ms <= merge_ms:
                regs[-1][1] = j
            else:
                regs.append([i, j])
            i = j
        else:
            i += 1
    out = []
    for a, b in regs:
        k = a
        while k > 0 and lv[k - 1] > floor + 6 and (a - k) * hop_ms < 40:
            k -= 1
        pk = max(range(a, b), key=lambda x: lv[x])
        e = b
        while e < n and lv[e] > floor + 4 and (e - k) * hop_ms < max_tail * 1000:
            e += 1
        out.append(dict(t=k * hop_ms / 1000, peak=lv[pk], end=e * hop_ms / 1000))
    return out, floor


def tilt(sig, i0, i1):
    """Brightness of the transient: first-difference energy over energy, in dB."""
    s = d = 0.0
    prev = sig[i0]
    for x in sig[i0 + 1:i1]:
        s += x * x
        d += (x - prev) * (x - prev)
        prev = x
    return db(math.sqrt(d / max(s, 1e-12)))


def refine(sig, t, length, max_delay=.12, min_snr=30.0, hop_ms=2.5):
    """One event per slice: the main hit early, the slice ends before the next onset, and the noise
    floor inside it is at least min_snr below the hit. Returns the usable length or None."""
    i0, i1 = int(t * SR), int((t + length) * SR)
    lv = [db(v) for v in envelope(sig[i0:i1], SR, hop_ms)]
    if len(lv) < 8:
        return None
    pk = max(range(len(lv)), key=lambda k: lv[k])
    if pk * hop_ms / 1000 > max_delay:
        return None
    start = pk + int(.12 / (hop_ms / 1000))               # look for a second contact after the first settles
    for k in range(start, len(lv)):
        recent = min(lv[max(0, k - 12):k])
        if lv[k] - recent >= 9 and lv[k] >= lv[pk] - 10:
            length = (k - 4) * hop_ms / 1000                # stop ~10 ms before it
            lv = lv[:k - 4]
            break
    w = int(20 / hop_ms)
    quiet = min(sum(lv[k:k + w]) / w for k in range(0, max(1, len(lv) - w)))
    if lv[pk] - quiet < min_snr:
        return None
    return length


def pick(sig, n, min_len, max_len, stops=False, region=None, window=(-6, 5), tilt_tol=5.0, merge_ms=110,
         above_db=14, loudest=False, max_delay=.12, min_snr=30.0):
    """Choose n clean, isolated, typical events. stops=True keeps only last steps before a pause."""
    ev, _ = detect(sig, merge_ms=merge_ms, above_db=above_db)
    total = len(sig) / SR
    cands = []
    for i, e in enumerate(ev):
        if region and not region[0] <= e["t"] <= region[1]:
            continue
        prev_end = ev[i - 1]["end"] if i else -1.0
        nxt = ev[i + 1]["t"] if i + 1 < len(ev) else total
        if e["t"] - prev_end < .03:
            continue
        gap = nxt - e["t"]
        if stops and gap < .95:
            continue
        length = min(max_len, gap - .015, max(min_len, e["end"] - e["t"] + .05))
        length = refine(sig, e["t"], length, max_delay, min_snr)
        if length is None or length < min_len:
            continue
        i0 = int(e["t"] * SR)
        cands.append(dict(t=e["t"], len=length, peak=e["peak"], tilt=tilt(sig, i0, i0 + int(.12 * SR))))
    if not cands:
        return []
    levels = sorted(c["peak"] for c in cands)
    ref = levels[int(len(levels) * .65)]
    tref = sorted(c["tilt"] for c in cands)[len(cands) // 2]
    good = [c for c in cands if window[0] <= c["peak"] - ref <= window[1] and abs(c["tilt"] - tref) <= tilt_tol]
    if loudest:
        good.sort(key=lambda c: -c["peak"])
    else:
        good.sort(key=lambda c: abs(c["peak"] - ref) + .5 * abs(c["tilt"] - tref))
    return sorted(good[:n], key=lambda c: c["t"])


# ----------------------------------------------------------------- sample ops
def cut(sig, t, length, pre=.004, fin=.0015, fout=.03, lead=0.0):
    """Slice with a short pre-roll (transient within 5 ms of the start) and a cosine tail fade."""
    i0 = max(0, int((t - pre) * SR))
    i1 = min(len(sig), int((t + length) * SR))
    out = [0.0] * int(lead * SR) + list(sig[i0:i1])
    a, b = int(fin * SR), min(int(fout * SR), (i1 - i0) // 2)
    head = int(lead * SR)
    for k in range(min(a, i1 - i0)):
        out[head + k] *= k / a
    for k in range(b):
        out[-1 - k] *= .5 - .5 * math.cos(math.pi * k / b)
    return out


def mix(*layers):
    """layers: (samples, offset_s, gain_db)."""
    n = max(int(o * SR) + len(x) for x, o, _ in layers)
    out = [0.0] * n
    for x, o, g in layers:
        k, j0 = 10 ** (g / 20), int(o * SR)
        for i, v in enumerate(x):
            out[j0 + i] += v * k
    return out


def peak_db(x):
    return db(max(abs(v) for v in x) if x else 0.0)


def rms_db(x):
    return db(math.sqrt(sum(v * v for v in x) / max(1, len(x))))


def loudness(x):
    """Short-term level: loudest 50 ms RMS after a 100 Hz high-pass (a rough K-weighting)."""
    a = math.exp(-TAU * 100 / SR)
    lp, hp = 0.0, []
    for v in x:
        lp = (1 - a) * v + a * lp
        hp.append(v - lp)
    w, best = int(.05 * SR), 0.0
    for i in range(0, max(1, len(hp) - w), int(.01 * SR)):
        seg = hp[i:i + w]
        best = max(best, sum(v * v for v in seg) / max(1, len(seg)))
    return db(math.sqrt(best))


def level_set(items, peak=-3.0):
    """Equal short-term loudness across a set, then the set's typical peak at `peak`, no file above -1 dBFS."""
    L = [loudness(x) for x in items]
    P = [peak_db(x) for x in items]
    med = sorted(L)[len(L) // 2]
    gains = [med - l for l in L]
    tops = sorted(p + g for p, g in zip(P, gains))
    shift = peak - tops[int(.8 * (len(tops) - 1))]
    out = []
    for x, p, g in zip(items, P, gains):
        total = min(g + shift, -1.0 - p)
        k = 10 ** (total / 20)
        out.append([v * k for v in x])
    return out


def momentary(x):
    """Rough EBU momentary max: loudest 400 ms RMS after the same 100 Hz one-pole, the file padded by 400 ms
    (ebur128 reads a short file that way). Within 0.2 dB of ffmpeg's M on mid-band swings, ~0.6 dB low on thumps."""
    a = math.exp(-TAU * 100 / SR)
    lp, acc, sq = 0.0, 0.0, [0.0]
    for v in list(x) + [0.0] * int(.4 * SR):
        lp = (1 - a) * v + a * lp
        acc += (v - lp) * (v - lp)
        sq.append(acc)
    w, best = int(.4 * SR), 0.0
    for i in range(0, len(sq) - w, int(.01 * SR)):
        best = max(best, (sq[i + w] - sq[i]) / w)
    return db(math.sqrt(best))


def level_momentary(items, target=-23.0, peak=-3.0):
    """Every item at the same momentary loudness (a texture's peak says little about how loud it is)."""
    out = []
    for x in items:
        k = 10 ** (min(target - momentary(x), peak - peak_db(x)) / 20)
        out.append([v * k for v in x])
    return out


def ride(x, depth=6.0, swing=.9):
    """Fader ride to picture: -depth dB with the leaf at rest, 0 dB at its fastest (the smoothstep's middle)."""
    out = []
    for i, v in enumerate(x):
        u = min(1.0, i / SR / swing)
        out.append(v * 10 ** (-depth * (1 - 4 * u * (1 - u)) / 20))
    return out


def level_rms(x, target, peak=-3.0):
    g = min(target - rms_db(x), peak - peak_db(x))
    k = 10 ** (g / 20)
    return [v * k for v in x]


def write24(rel, x):
    path = os.path.join(LIB, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    buf = bytearray()
    for v in x:
        buf += int(round(max(-1.0, min(1.0, v)) * 8388607)).to_bytes(3, "little", signed=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(3)
        w.setframerate(SR)
        w.writeframes(bytes(buf))


def tighten(x, below=30.0, pre=.004, fin=.0015):
    """Drop dead air so the first sample within `below` dB of the peak sits `pre` s from the start."""
    pk = max(abs(v) for v in x) or 1.0
    thr = pk * 10 ** (-below / 20)
    i = next(k for k, v in enumerate(x) if abs(v) >= thr)
    y = x[max(0, i - int(pre * SR)):]
    a = int(fin * SR)
    for k in range(min(a, len(y))):
        y[k] *= k / a
    return y


def emit(prefix, items, sources, note, level=True, peak=-3.0, tight=True):
    if tight:
        items = [tighten(x) for x in items]
    if level:
        items = level_set(items, peak)
    names = []
    for k, (x, s) in enumerate(zip(items, sources)):
        rel = "%s_%02d.wav" % (prefix, k + 1)
        write24(rel, x)
        MANIFEST[rel] = dict(seconds=round(len(x) / SR, 4), source=s, note=note)
        names.append(rel)
    print("  %-48s %2d  %s" % (prefix, len(names), note))
    return names


def emit_one(rel, x, source, note):
    write24(rel, x)
    MANIFEST[rel] = dict(seconds=round(len(x) / SR, 4), source=source, note=note)
    print("  %-48s  1  %s" % (rel, note))


def ref(sid, t):
    return "%s@%.2fs" % (sid if isinstance(sid, int) else os.path.basename(sid), t)


# ----------------------------------------------------------------- loops
def best_lag(sig, i0, lag0, search, probe=2400):
    """Loop length near lag0 whose seam is in phase (max normalised correlation)."""
    refw = sig[i0:i0 + probe]
    e0 = sum(a * a for a in refw)
    best, bestc = lag0, -2.0
    for lag in range(lag0 - search, lag0 + search + 1):
        seg = sig[i0 + lag:i0 + lag + probe]
        num = sum(a * b for a, b in zip(refw, seg))
        den = math.sqrt(e0 * sum(b * b for b in seg)) or 1.0
        if num / den > bestc:
            best, bestc = lag, num / den
    return best, bestc


def loop_from(sig, t0, seconds, xfade, f0=None, power=False):
    i0, L, X = int(t0 * SR), int(seconds * SR), int(xfade * SR)
    corr = None
    if f0:
        L, corr = best_lag(sig, i0, L, int(SR / f0) + 2)
    seg = sig[i0:i0 + L + X]
    y = list(seg[:L])
    for n in range(X):
        w = n / X
        a, b = (math.sqrt(w), math.sqrt(1 - w)) if power else (w, 1 - w)
        y[n] = seg[n] * a + seg[L + n] * b
    return y, corr


def calmest(path, seconds, chain="highpass=f=300,lowpass=f=3000", avoid=()):
    """Start of the window with the smallest level spike above its median (no voices, beeps or bumps).
    avoid: (start, end) second ranges the window must not overlap."""
    lv = [db(v) for v in envelope(decode(path, 16000, channel=CHANNEL.get(path), filters=chain), 16000, 100)]
    w = int(seconds / .1)
    best, bi = 1e9, 0
    for i in range(10, len(lv) - w - 10, 5):
        if any(i * .1 < a1 and i * .1 + seconds > a0 for a0, a1 in avoid):
            continue
        s = sorted(lv[i:i + w])
        score = s[-1] - s[len(s) // 2]
        if score < best:
            best, bi = score, i
    return bi * .1, best


def hum_f0(sig, t0, dur=4.0):
    """Fundamental of the 120 Hz ballast family from its strongest partial near 240 Hz."""
    x = sig[int(t0 * SR):int((t0 + dur) * SR):4]                 # 12 kHz is plenty for 240 Hz
    best, bf = -1, 240.0
    f = 236.0
    while f <= 244.0:
        v = goertzel(x, SR / 4, f)
        if v > best:
            best, bf = v, f
        f += .02
    return bf / 2


# ----------------------------------------------------------------- the library
def build_steps():
    print("player steps")
    tw = prepared(575321, BODY_CARPET)
    hg = prepared(256209, "highpass=f=45,volume=30dB," + denoise(-48) + "," + BODY_CARPET.split(",", 1)[1])
    hgp = pick(hg, 4, .26, .42)
    walk = [(tw, 575321, p) for p in pick(tw, 10 - len(hgp), .26, .42)] + [(hg, 256209, p) for p in hgp]
    emit("Foley/plr_step_carpet_walk_body", [cut(s, p["t"], p["len"]) for s, _, p in walk],
         [ref(i, p["t"]) for _, i, p in walk], "padded damp carpet, walk (sneakers)")
    tr = prepared(575318, BODY_CARPET)
    runs = pick(tr, 10, .2, .34, merge_ms=60)
    emit("Foley/plr_step_carpet_run_body", [cut(tr, p["t"], p["len"]) for p in runs],
         [ref(575318, p["t"]) for p in runs], "padded damp carpet, run")
    hgs = pick(hg, 2, .3, .5, stops=True, window=(-9, 4))
    stops = [(tw, 575321, p) for p in pick(tw, 5 - len(hgs), .3, .5, stops=True, window=(-9, 4))] + \
            [(hg, 256209, p) for p in hgs]
    emit("Foley/plr_step_carpet_stop_body", [cut(s, p["t"], p["len"], fout=.06) for s, _, p in stops],
         [ref(i, p["t"]) for _, i, p in stops], "last step before standing still")

    cl = prepared(148466, BODY_TILE)
    tile = pick(cl, 10, .26, .42, window=(-8, 5), tilt_tol=4)
    emit("Foley/plr_step_tile_walk_body", [cut(cl, p["t"], p["len"]) for p in tile],
         [ref(148466, p["t"]) for p in tile], "glue-down carpet tile, walk")
    trt = prepared(575318, BODY_TILE)
    used = [p["t"] for p in runs]
    tile_runs = [p for p in pick(trt, 18, .2, .34, merge_ms=60) if all(abs(p["t"] - u) > .05 for u in used)][:8]
    emit("Foley/plr_step_tile_run_body", [cut(trt, p["t"], p["len"]) for p in tile_runs],
         [ref(575318, p["t"]) for p in tile_runs], "glue-down carpet tile, run (brighter EQ, other takes)")
    twt = prepared(575321, BODY_TILE)
    cs = pick(cl, 4, .3, .5, stops=True, window=(-9, 4))
    tstops = [(cl, 148466, p) for p in cs] + [(twt, 575321, p) for p in pick(twt, 4 - len(cs), .3, .5, stops=True,
                                                                             window=(-9, 4))]
    emit("Foley/plr_step_tile_stop_body", [cut(x, p["t"], p["len"], fout=.06) for x, _, p in tstops],
         [ref(i, p["t"]) for _, i, p in tstops], "last step before standing still")

    print("damp layers")
    rag_lo = prepared(583287, "highpass=f=280,highpass=f=280,lowpass=f=2200,lowpass=f=2200," + denoise(-66, 10))
    moist = pick(rag_lo, 8, .1, .24, above_db=12, window=(-10, 8), tilt_tol=8, max_delay=.15, min_snr=18)
    emit("Foley/plr_step_damp_any_moist", [cut(rag_lo, p["t"], p["len"], fout=.05) for p in moist],
         [ref(583287, p["t"]) for p in moist], "wet pile compressing, 300 Hz-2 kHz (Dampness)")
    rag_hi = prepared(583287, "highpass=f=1800,highpass=f=1800,lowpass=f=6000," + denoise(-64, 8))
    peel = pick(rag_hi, 8, .05, .14, above_db=12, merge_ms=40, window=(-10, 8), tilt_tol=8, max_delay=.06, min_snr=18)
    leads = [.06, .11, .08, .14, .07, .12, .09, .13]                # sole lifts 50-150 ms after the heel
    emit("Foley/plr_step_damp_any_peel", [[0.0] * int(d * SR) + tighten(cut(rag_hi, p["t"], p["len"], fout=.03))
                                          for p, d in zip(peel, leads)],
         [ref(583287, p["t"]) for p in peel], "sticky release 2-5 kHz, delayed 50-150 ms (Dampness)",
         peak=-6.0, tight=False)
    # Waterlogged shoe (Dampness > .75): full-band squelches from the same CC0 rag recording, taken from moments
    # the moist and peel layers do not use, longest first (replaced the CC-BY 187617 squish on 2026-10-22).
    sq = prepared(583287, "highpass=f=110,lowpass=f=7500," + denoise(-68, 10))
    used = [p["t"] for p in moist + peel]
    free = [p for p in pick(sq, 24, .14, .32, above_db=12, window=(-12, 14), tilt_tol=12, loudest=True, max_delay=.15,
                            min_snr=16) if all(abs(p["t"] - u) > .3 for u in used)]
    squelch = sorted(sorted(free, key=lambda p: -p["len"])[:6], key=lambda p: p["t"])
    emit("Foley/plr_step_soaked_any_squelch", [cut(sq, p["t"], p["len"], fout=.06) for p in squelch],
         [ref(583287, p["t"]) for p in squelch], "waterlogged shoe (Dampness > .75 only)")

    print("cloth")
    cloth = prepared(611276, "highpass=f=220,lowpass=f=9500")
    crun = pick(cloth, 8, .16, .3, region=(25, 40.2), above_db=8, window=(-4, 8), max_delay=.1, min_snr=14)
    emit("Foley/plr_step_any_run_cloth", [cut(cloth, p["t"], p["len"], fout=.05) for p in crun],
         [ref(611276, p["t"]) for p in crun], "jacket swish per stride")
    cmove = pick(cloth, 6, .35, .6, region=(0, 25), above_db=8, window=(-5, 8), merge_ms=200, max_delay=.3, min_snr=12)
    emit("Foley/plr_cloth_move", [cut(cloth, p["t"], p["len"], fout=.12) for p in cmove],
         [ref(611276, p["t"]) for p in cmove], "body movement")


def build_relay():
    print("relay")
    rw = prepared(560477, varispeed(st(-3)) + "," + RELAY_BODY)
    walk = pick(rw, 10, .3, .55)
    emit("Relay/rly_step_carpet_walk_body", [cut(rw, p["t"], p["len"], fout=.06) for p in walk],
         [ref(560477, p["t"] * st(-3)) for p in walk], "hard soles on damp carpet, -3 st")
    rr = prepared(560477, varispeed(st(-2)) + "," + RELAY_BODY.replace("lowpass=f=3800,lowpass=f=3800", "lowpass=f=5000"))
    run = pick(rr, 8, .22, .38, window=(-2, 8), loudest=True, merge_ms=70)
    emit("Relay/rly_step_carpet_run_body", [cut(rr, p["t"], p["len"], fout=.05) for p in run],
         [ref(560477, p["t"] * st(-2)) for p in run], "hard soles, forceful, -2 st")
    rd = prepared(560477, varispeed(st(-4)) + "," + RELAY_BODY)
    drag_steps = pick(rd, 4, .3, .5)
    rub = prepared(611276, varispeed(st(-7)) + ",highpass=f=120,lowpass=f=1200")
    rubs = pick(rub, 4, .45, .7, above_db=8, window=(-4, 8), merge_ms=200, max_delay=.4, min_snr=12)
    drags = [mix((cut(rd, a["t"], a["len"]), 0, 0), (cut(rub, b["t"], b["len"], fout=.15), .08, -4))
             for a, b in zip(drag_steps, rubs)]
    emit("Relay/rly_step_carpet_drag_body", drags,
         ["%s + %s" % (ref(560477, a["t"] * st(-4)), ref(611276, b["t"] * st(-7))) for a, b in zip(drag_steps, rubs)],
         "slow step + dragged cloth on carpet")


def nox_pairs(sig):
    ev, _ = detect(sig, merge_ms=60, above_db=12)
    starts = [0.0, 1.37, 2.96, 4.37, 5.66, 6.99, 8.30, 9.85]
    out = []
    for s in starts:
        first = min(ev, key=lambda e: abs(e["t"] - s))["t"]
        later = [e for e in ev if first + .25 < e["t"] < first + .85]
        second = later[0] if later else None
        out.append((first, second["t"] if second else first + .5, second["end"] if second else first + .9))
    return out


def build_doors():
    print("doors")
    nox = prepared(768656, "highpass=f=60")
    pairs = nox_pairs(nox)
    emit("Door/door_handle_press", [cut(nox, a, min(.34, b - a - .02), fout=.05) for a, b, _ in pairs],
         [ref(768656, a) for a, _, _ in pairs], "lever handle pressed")
    emit("Door/door_locked_rattle", [cut(nox, a, min(1.05, max(e, b + .3) - a), fout=.08) for a, b, e in pairs],
         [ref(768656, a) for a, _, _ in pairs], "handle against a locked bolt, press + release")
    emit("Door/door_blow_rattle", [cut(nox, b, .3, fout=.08) for _, b, _ in pairs[1:3]],
         [ref(768656, b) for _, b, _ in pairs[1:3]], "hardware rattle after a blow")

    th = prepared(843829, THAIG)
    t_un = [.74, .96, 1.19, 1.55, 1.68]
    emit("Door/door_unlatch_bolt", [cut(th, t, .2, fout=.05) for t in t_un], [ref(843829, t) for t in t_un],
         "latch bolt and spring")
    t_soft = [19.50, 23.80]
    emit("Door/door_latch_soft", [cut(th, t, .45, fout=.12) for t in t_soft], [ref(843829, t) for t in t_soft],
         "door eased shut")
    body = prepared(843829, THAIG + ",lowpass=f=900")
    norms = [(19.50, 13.44), (23.80, 28.93), (19.50, 28.93)]
    emit("Door/door_latch_norm", [mix((cut(th, a, .45, fout=.12), 0, 0), (cut(body, b, .55, fout=.2), .002, -9))
                                  for a, b in norms],
         ["%s + %s" % (ref(843829, a), ref(843829, b)) for a, b in norms], "latch click over a softened body")
    kl = prepared(341176, KLANG)
    emit("Door/door_latch_slam", [cut(th, 13.44, .95, fout=.3), cut(th, 28.93, .95, fout=.3), cut(kl, .11, .8, fout=.35)],
         [ref(843829, 13.44), ref(843829, 28.93), ref(341176, .11)], "slammed shut (stairwell tail trimmed)")
    cr = prepared(CREAK, "highpass=f=50")
    emit("Door/door_stop_soft", [cut(th, 12.82, .35, fout=.1), cut(th, 28.30, .35, fout=.1), cut(cr, 1.80, .45, fout=.12)],
         [ref(843829, 12.82), ref(843829, 28.30), ref(CREAK, 1.80)], "leaf bumps the stop")
    thm = prepared(843829, varispeed(st(-2)) + "," + THAIG + ",lowpass=f=1800")
    emit("Door/door_stop_med", [cut(thm, 13.44 / st(-2), .45, fout=.15), cut(thm, 28.93 / st(-2), .45, fout=.15)],
         [ref(843829, 13.44), ref(843829, 28.93)], "leaf hits the stop, -2 st")
    thh = prepared(843829, varispeed(st(-1)) + "," + THAIG)
    emit("Door/door_stop_hard", [cut(kl, .11, .7, fout=.3), cut(kl, 6.21, .7, fout=.3), cut(thh, 13.44 / st(-1), .7, fout=.3)],
         [ref(341176, .11), ref(341176, 6.21), ref(843829, 13.44)], "leaf slams into the wall")
    t_mid = [18.68, .96, 1.19]
    emit("Door/door_stopmid_settle", [cut(th, t, .15, fout=.05) for t in t_mid], [ref(843829, t) for t in t_mid],
         "comes to rest mid-swing")
    tb = prepared(843829, varispeed(st(-5)) + "," + THAIG + ",lowpass=f=2200")
    kb = prepared(341176, varispeed(st(-4)) + "," + KLANG + ",lowpass=f=2600")
    emit("Door/door_blow_hit", [cut(tb, 13.44 / st(-5), 1.0, fout=.35), cut(tb, 28.93 / st(-5), 1.0, fout=.35),
                                cut(kb, .11 / st(-4), .9, fout=.35)],
         [ref(843829, 13.44), ref(843829, 28.93), ref(341176, .11)], "the Relay strikes the door, -4/-5 st")
    qb = prepared(160213, "highpass=f=200")
    emit("Door/door_blow_split", [cut(qb, .15, .4, fout=.1), cut(qb, .45, .5, fout=.15)],
         [ref(160213, .15), ref(160213, .45)], "wood splitting")
    qf = prepared(160213, "highpass=f=40")
    ql = prepared(160213, varispeed(st(-1)) + ",highpass=f=40")
    emit("Door/door_break_rip", [mix((cut(qf, .03, .97, fout=.25), 0, 0), (cut(th, 13.44, .9, fout=.3), .01, -6)),
                                 mix((cut(ql, .03 / st(-1), 1.0, fout=.25), 0, 0), (cut(th, 28.93, .9, fout=.3), .01, -6))],
         [ref(160213, .03) + " + " + ref(843829, 13.44), ref(160213, .03) + " + " + ref(843829, 28.93)],
         "door forced through")
    # The door break's stages (research/door_break/53_for_sound.md, S1, S2, S4, S5). 160213 is one crunch, but above 1.5 kHz it
    # holds three separate cracks (0.14, 0.19, 0.29 s); 341176 holds a third and fourth steel hit (14.2, 15.9 s).
    qc = prepared(160213, "highpass=f=500")
    qu = prepared(160213, varispeed(st(2)) + ",highpass=f=500")
    qd = prepared(160213, varispeed(st(-2)) + ",highpass=f=500")
    emit("Door/door_crack_wood", [cut(qc, .184, .12, fout=.05), cut(qc, .291, .11, fout=.05),
                                  cut(qu, .184 / st(2), .11, fout=.05), cut(qd, .136 / st(-2), .14, fout=.06)],
         [ref(160213, .184), ref(160213, .291), ref(160213, .184) + " +2 st", ref(160213, .136) + " -2 st"],
         "one wood crack on the picture's swap frame")
    tm = prepared(843829, varispeed(st(-2)) + "," + THAIG + ",highpass=f=900")

    def screws(a, b, c, d):
        tick = lambda t: cut(tm, t / st(-2), .07, fout=.03)
        return mix((tick(a), 0, 0), (tick(b), .04, -3), (tick(c), .09, -6), (tick(d), .15, -9))

    orders = [(.74, .96, 1.19, 1.55), (1.19, 1.68, .74, .96), (1.55, .74, 1.68, 1.19)]
    emit("Door/door_crack_screws", [screws(*o) for o in orders], [ref(843829, o[0]) + " ... -2 st" for o in orders],
         "hardware tearing out, four metal ticks in 0.15 s")
    km = prepared(341176, KLANG + ",highpass=f=900")
    emit("Door/door_break_shear", [mix((cut(km, .11, .32, fout=.14), 0, 0), (screws(*orders[0]), .02, -4)),
                                   mix((cut(km, 6.21, .32, fout=.14), 0, 0), (screws(*orders[1]), .03, -4))],
         [ref(341176, .11) + " + " + ref(843829, .74), ref(341176, 6.21) + " + " + ref(843829, 1.19)],
         "the pivots shear: the metal edge of a door hit, and hardware")
    ks = prepared(341176, varispeed(st(-2)) + "," + KLANG)
    emit("Door/door_blow_steel", [cut(ks, t / st(-2), 1.1, fout=.45) for t in (.11, 6.21, 14.20)],
         [ref(341176, t) + " -2 st" for t in (.11, 6.21, 14.20)], "the Relay strikes a steel door: boom and ring")
    ku = prepared(341176, varispeed(st(-5)) + "," + KLANG + ",highpass=f=120")
    emit("Door/door_crack_steel", [cut(ku, t / st(-5), .3, fout=.14) for t in (14.20, 15.88)],
         [ref(341176, t) + " -5 st" for t in (14.20, 15.88)], "a steel door gives on the swap frame (stand-in for a real buckle)")
    crb = prepared(CREAK, varispeed(st(-3)) + ",highpass=f=120,lowpass=f=6000")
    t_cr = [1.78, .48, .74]
    emit("Door/door_blow_creak", [cut(crb, t / st(-3), .55, fout=.24) for t in t_cr], [ref(CREAK, t) + " -3 st" for t in t_cr],
         "the hinges groan under a blow")
    grd = prepared(CREAK, varispeed(st(-6)) + ",highpass=f=70,lowpass=f=3800")
    grm = prepared(CREAK, varispeed(st(-4)) + ",highpass=f=90,lowpass=f=4200")
    emit("Door/door_broken_grind", [cut(grd, .30 / st(-6), .7, fout=.28), cut(grd, .70 / st(-6), .7, fout=.28),
                                    cut(grm, .46 / st(-4), .62, fout=.25)],
         [ref(CREAK, .30) + " -6 st", ref(CREAK, .70) + " -6 st", ref(CREAK, .46) + " -4 st"],
         "a hanging leaf grinds on its bottom pivot")
    creak = prepared(CREAK, "highpass=f=180,lowpass=f=7000")
    loop, _ = loop_from(creak, .30, .95, .2, power=True)
    emit_one("Door/door_swing_creak_loop.wav", level_rms(loop, -20), ref(CREAK, .30), "hinge stick-slip, looped")


def build_stream_doors():
    """Title-stream double doors (FrontRoomsDoorSound Mode.Stream): one whole recorded swing per leaf, 0.9 s.
    843829 is the only recording of a wooden leaf actually moving. It has four usable swing moments,
    A 2.40-3.36, B 9.24-10.21, C 24.93-25.85 and D 20.00-20.72 s; each gives two takes (another trim,
    +-0.6/0.7 st or a gentle time-stretch). Odd numbers (the Lead pool) are A/D, even (Follow) B/C, so the
    two leaves of a pair never play the same moment. Nothing here is synthesized."""
    print("stream doors")
    sw = prepared(843829, STREAM)
    sg = prepared(843829, STREAM + GROAN)
    up, dn, dg = st(.6), st(-.7), st(-.6)
    takes = [
        (cut(sw, 2.40, .96, pre=0, fin=.06, fout=.22), 2.40, "A"),
        (ride(cut(sw, 9.235, .97, pre=0, fin=.012, fout=.18)), 9.235, "B"),
        (cut(prepared(843829, STREAM + ",atempo=1.12"), 2.36 / 1.12, .929, pre=0, fin=.06, fout=.20), 2.36, "A x1.12"),
        (ride(cut(sg, 24.95, .90, pre=0, fin=.06, fout=.24)), 24.95, "C"),
        (ride(cut(prepared(843829, STREAM + ",atempo=0.8"), 20.00 / .8, .90, pre=0, fin=.15, fout=.16)), 20.00, "D x0.8"),
        (ride(cut(prepared(843829, varispeed(up) + "," + STREAM), 9.29 / up, .92 / up, pre=0, fin=.10, fout=.18)),
         9.29, "B +0.6 st"),
        (cut(prepared(843829, varispeed(dn) + "," + STREAM), 2.44 / dn, .89 / dn, pre=0, fin=.05, fout=.22), 2.44,
         "A -0.7 st"),
        (ride(cut(prepared(843829, varispeed(dg) + "," + STREAM + GROAN), 24.93 / dg, .87 / dg, pre=0, fin=.08,
                  fout=.26)), 24.93, "C -0.6 st"),
    ]
    emit("Door/door_stream_swing", level_momentary([x for x, _, _ in takes]),
         ["%s %s" % (ref(843829, t), k) for _, t, k in takes],
         "one leaf's whole 0.9 s swing, closer/hinge rub; odd = Lead pool, even = Follow pool", level=False, tight=False)
    t_rel = [12.795, 28.29]
    emit("Door/door_stream_release", level_momentary([cut(sw, t, .30, pre=0, fin=.002, fout=.14) for t in t_rel]),
         [ref(843829, t) for t in t_rel], "leaf leaves its stop (push start, hall tail cut)", level=False, tight=False)
    nx = prepared(768656, SEAT)
    t_seat = [3.623, 3.195, 8.502, 10.460]
    emit("Door/door_stream_seat", level_momentary([cut(nx, t - .006, .22, pre=0, fin=.002, fout=.10) for t in t_seat]),
         [ref(768656, t) for t in t_seat], "leaf settles into the frame, dry, below 400 Hz", level=False, tight=False)


def build_title_doors():
    """Title-stream double doors from 683823 (Kinoton, "Wooden Door, Old Mansion", CC0; Red 2026-10-22: "A"). It is six
    takes of one large wooden door, each cut apart by digital silence: four closes (a heavy low thud and the room;
    E2 at 2.20 s is the hardest) and two opens (the latch and the push, three quick transients each). There is no
    swing bed in it: a heavy, well-hung leaf is nearly silent while it moves, so the swing track stays muted and the
    door is heard leaving its stop and landing in its frame. Closes replace the 768656 seat; opens replace the 843829
    release. Odd files feed the Lead leaf, even the Follow leaf, and the two pools share no take."""
    print("title doors")
    x = prepared(683823, TITLE)
    up, dn = st(.5), st(-.5)
    xu, xd = prepared(683823, varispeed(up) + "," + TITLE), prepared(683823, varispeed(dn) + "," + TITLE)
    close = [  # (signal, start s, length s, label): Lead / Follow alternate
        (x, 11.380, .60, "E6"), (x, 7.130, .52, "E4"), (x, 0.410, .62, "E1"), (x, 2.200, .62, "E2"),
        (xu, 11.380 / up, .60 / up, "E6 +0.5 st"), (xd, 7.130 / dn, .52 / dn, "E4 -0.5 st"),
        (xd, 0.410 / dn, .62 / dn, "E1 -0.5 st"), (xu, 2.200 / up, .62 / up, "E2 +0.5 st")]
    emit("Door/door_title_close", level_momentary([cut(s, t, n, pre=.004, fin=.002, fout=.22) for s, t, n, _ in close]),
         ["%s %s" % (ref(683823, t * (up if "+" in k else dn if "-" in k else 1)), k) for _, t, _, k in close],
         "one leaf landing in its frame: a large wooden door's close; odd = Lead pool, even = Follow pool",
         level=False, tight=False)
    opens = [(x, 5.210, .50, "E3"), (x, 9.765, .54, "E5"), (xd, 5.210 / dn, .50 / dn, "E3 -0.5 st"),
             (xu, 9.765 / up, .54 / up, "E5 +0.5 st")]
    emit("Door/door_title_release", level_momentary([cut(s, t, n, pre=.004, fin=.002, fout=.16) for s, t, n, _ in opens]),
         ["%s %s" % (ref(683823, t * (up if "+" in k else dn if "-" in k else 1)), k) for _, t, _, k in opens],
         "the pair leaving its stop: latch and push of the same door (Lead only)", level=False, tight=False)


def build_locks():
    """The unlock shot's lock (FrontRoomsDoorShot.Beat) and the title door's deadbolt. 347153 (Mediaman57, "key unlocking
    door", CC0) is one key going into a wooden door's lock: in at 0.67/0.74 s, the turn at 0.93/0.995, the bolt drawn
    in two clunks at 1.095/1.17, the key out at 1.745. The shot fires each moving part as its own beat, so the take is
    cut into parts. 468937 (timothyd4y, CC0) gives the knob turn (0.145-0.37) and its spring-back (0.835). 451139
    (kyles, CC0; left channel on-mic) gives the deadbolt thrown at 10.0-10.4 s for StreamLock. Every part is the take
    plus two takes 0.5 st either side, so repeated unlocks never repeat exactly."""
    print("locks")
    up, dn = st(.5), st(-.5)

    def three(sid, chain, t, n, fout):
        out = []
        for ratio in (1.0, up, dn):
            x = prepared(sid, (varispeed(ratio) + "," if ratio != 1.0 else "") + chain)
            out.append(cut(x, t / ratio, n / ratio, pre=.004, fin=.0015, fout=fout))
        return out, [ref(sid, t) + k for k in ("", " +0.5 st", " -0.5 st")]

    for name, sid, chain, t, n, fout, note in (
            ("Lock/lock_key_insert", 347153, KEY, .665, .235, .05, "the key slid into the cylinder"),
            ("Lock/lock_key_turn", 347153, KEY, .925, .155, .04, "the key's turn against the pins"),
            ("Lock/lock_bolt_retract", 347153, KEY, 1.090, .31, .08, "the bolt drawn back: two clunks"),
            ("Lock/lock_key_withdraw", 347153, KEY, 1.735, .245, .06, "the key pulled out"),
            ("Lock/lock_knob_turn", 468937, KNOB, .135, .465, .08, "the knob turned"),
            ("Lock/lock_knob_return", 468937, KNOB, .825, .225, .06, "the knob springing back"),
            ("Door/door_title_deadbolt", 451139, KEY, 10.000, .60, .12, "a deadbolt thrown from the far side")):
        items, refs = three(sid, chain, t, n, fout)
        emit(name, items, refs, note)


def build_relay_heavy():
    """The Relay's steps, heavier and more dramatic (Red's note on the candidates page, 2026-10-30; he chose grade C of three by
    ear). The old takes sit 99 % below 120 Hz and last 0.3 to 0.5 s, so a laptop or a phone plays almost nothing of them. Each
    take keeps its recording and gains a deep landing (407303, 4 st down, 100-700 Hz), the building's answer (570004, 5 st
    down, under 700 Hz) and a low tail (450791, 3 st down, under 320 Hz). The run keeps these short, as its steps overlap."""
    print("relay, heavy")
    d3, d4, d5 = st(-3), st(-4), st(-5)
    landing = prepared(407303, "highpass=f=100,lowpass=f=700," + varispeed(d4))
    hall = prepared(570004, varispeed(d5) + ",lowpass=f=700")
    low = prepared(450791, varispeed(d3) + ",lowpass=f=320")
    lands, tails = [.32, 3.09, 9.34, 12.03], [.10, 3.55, 7.65, 10.6]

    def norm(x, target):
        k = 10 ** (target / 20) / (max(abs(v) for v in x) or 1.0)
        return [v * k for v in x]

    def heavier(gait, count, deep_s, hall_s, tail_s, hall_db, tail_db):
        items, sources = [], []
        for i in range(count):
            rel = "Relay/rly_step_carpet_%s_body_%02d.wav" % (gait, i + 1)
            t0 = lands[i % 4] - .012
            deep = cut(landing, t0 / d4, deep_s, fout=deep_s * .45)
            h = cut(hall, .07 / d5, hall_s, fout=hall_s * .66)
            t = cut(low, tails[i % 4] / d3, tail_s, fout=tail_s * .7)
            items.append(mix((decode(os.path.join(LIB, rel)), 0, 0), (norm(deep, -1), 0, 0), (norm(h, -3), .01, hall_db), (norm(t, -3), .02, tail_db)))
            sources.append("%s + %s + %s + %s" % (MANIFEST[rel]["source"], ref(407303, lands[i % 4]), ref(570004, .07), ref(450791, tails[i % 4])))
        emit("Relay/rly_step_heavy_%s_body" % gait, items, sources, "a Relay step with its landing, the building's answer and a low tail", tight=False)

    heavier("walk", 10, .36, 1.5, 1.0, -5, -8)
    heavier("drag", 4, .36, 1.5, 1.0, -5, -8)
    heavier("run", 8, .28, .9, .6, -8, -11)


def build_station_steps():
    """The station's hard floor (VCT). 727367, shoes on concrete, is dry and the nearest take we hold (Red's pick, 2026-10-30):
    seven steps at a low level, denoised and lifted. Walk is the seven plus the seven 0.7 st down; the run is 1 st up and shorter."""
    print("station steps")
    chain = "highpass=f=80," + denoise(-62, 12) + ",highshelf=f=1500:g=9"      # the denoiser takes the tick a hard floor needs
    t_steps = [1.33, 1.63, 2.73, 3.04, 4.02, 4.28, 5.01]
    x = prepared(727367, chain)
    down, up = st(-.7), st(1)
    xd = prepared(727367, varispeed(down) + "," + chain)
    xu = prepared(727367, varispeed(up) + "," + chain)
    emit("Foley/plr_step_vct_walk_body", [cut(x, t - .03, .28, fout=.12) for t in t_steps] + [cut(xd, (t - .03) / down, .28, fout=.12) for t in t_steps],
         [ref(727367, t) for t in t_steps] + [ref(727367, t) + " -0.7 st" for t in t_steps], "a hard sole on the station floor", peak=-1.5)
    emit("Foley/plr_step_vct_run_body", [cut(xu, (t - .03) / up, .20, fout=.08) for t in t_steps], [ref(727367, t) + " +1 st" for t in t_steps],
         "a running step on the station floor", peak=-1.5)
    emit("Foley/plr_step_vct_stop_body", [cut(x, t - .03, .24, fout=.1) for t in (2.73, 3.04, 4.02)], [ref(727367, t) for t in (2.73, 3.04, 4.02)],
         "the last step on the station floor", peak=-1.5)


def build_door_verbs():
    """Relay v2's door verbs (RELAY 10, V5), inert until the map raises them. EASE keeps today's 0.55 s swing and adds a soft latch
    click (843829's two clicks at 18.925 and 18.995 s, 757195's latch). BARGE and SLAM swing in 0.3 s: the fast swing is
    342873's hard opens. SLAM ends on a frame bang: the door slam, the old door's hardest shut (19.68 s) and, as
    DOOR_FOLEY_SEGMENTS asks of the slam tier, 843829's settle rattle (14.20-15.45 s), which nothing else uses."""
    print("door verbs")
    th = prepared(843829, THAIG)
    tick = prepared(757195, "highpass=f=400,lowpass=f=7000")
    emit("Door/door_ease_click", [cut(th, 18.92, .12, fout=.05), cut(th, 18.99, .12, fout=.05), cut(tick, .03, .14, fout=.06), cut(tick, .29, .14, fout=.06), cut(tick, .56, .14, fout=.06)],
         [ref(843829, 18.92), ref(843829, 18.99), ref(757195, .03), ref(757195, .29), ref(757195, .56)], "an eased door's latch, a soft click", peak=-9.0)
    door = prepared(342873, "highpass=f=70")
    opens = [1.14, 17.84, 21.94, 5.26, 13.76]
    emit("Door/door_fast_swing", [cut(door, t - .02, .34, fout=.14) for t in opens], [ref(342873, t) for t in opens], "a door thrown open or shut, 0.3 s")
    down = st(-1)
    th1 = prepared(843829, varispeed(down) + "," + THAIG)
    near = prepared(342873, "highpass=f=60")
    rattle = cut(th, 14.20, 1.25, fout=.5)
    bangs = [(th, 13.44, 1.0, 19.68), (th, 28.93, 1.0, 15.77), (th1, 13.44 / down, down, 19.68), (th1, 28.93 / down, down, 2.74)]
    emit("Door/door_slam_frame", [mix((cut(x, t, .7, fout=.3), 0, 0), (cut(near, c - .02, .6, fout=.25), .004, -4), (rattle, .18, 6)) for x, t, _, c in bangs],
         ["%s + %s + %s" % (ref(843829, 13.44 if k % 2 == 0 else 28.93), ref(342873, b[3]), ref(843829, 14.20)) for k, b in enumerate(bangs)],
         "a door slammed into its frame, the frame rattles and settles", peak=-1.5, tight=False)


def struck_bar(modes, seconds, rise=.018):
    """One damped strike on a steel bar: (Hz, level, seconds to -60 dB) per mode, raised over `rise` (RELAY 9.4: no sharper than 15 ms)."""
    n = int(seconds * SR)
    out = [0.0] * n
    for f, level, t60 in modes:
        w, k = TAU * f / SR, math.log(1000.0) / (t60 * SR)
        for i in range(n):
            out[i] += level * math.exp(-k * i) * math.sin(w * i)
    for i in range(int(rise * SR)):
        out[i] *= .5 - .5 * math.cos(math.pi * i / (rise * SR))
    return array.array("d", out)


def build_lockon():
    """RELAY 9.4's lock-on cue. The thunk is real: 407303's heavy thud and 342873's hard shut, softened to a 15 ms rise, a door-holder
    letting go. The chime is synthesized, because no recording in the library is one: the only tonal chime in the game, one damped
    strike on the modes measured on the struck steel of 167917 (1512, 2215, 3023, 3967, 5812 Hz), with a real latch tick for the contact."""
    print("lock-on cue")
    thud = prepared(407303, "highpass=f=160,highpass=f=160,lowpass=f=1500")
    shut = prepared(342873, "highpass=f=240,equalizer=f=900:t=q:w=1:g=5,lowpass=f=3600")
    thunk = mix((cut(thud, .30, .24, pre=.015, fin=.015, fout=.1), 0, 0), (cut(shut, 19.66, .2, pre=.015, fin=.015, fout=.1), .002, 3))
    emit_one("Relay/relay_lockon_thunk.wav", level_rms(thunk, -16.0), "%s + %s" % (ref(407303, .30), ref(342873, 19.66)), "a door-holder lets go")
    tick = prepared(757195, "highpass=f=900,lowpass=f=7000")
    ring = struck_bar([(1512, 1.0, .46), (3023, .3, .28), (2215, .1, .22), (3967, .2, .15), (5812, .05, .08)], .53)
    chime = mix((ring, 0, 0), (cut(tick, .04, .1, pre=.015, fin=.015, fout=.05), 0, -16))
    emit_one("Relay/relay_lockon_chime.wav", level_rms(chime, -18.0), "synthesized: one damped steel strike, modes measured on 167917 + %s" % ref(757195, .04), "the only chime in the game")


def build_exit_steel():
    """The stairwell's steel EXIT door (C22's Kit_DoorFrame_Steel + Kit_ExitDevice_Crossbar; Red 10-22 "钢门用真实声音").
    Red's picks of 2026-10-30 replace 341176 here. The bar: 637479, an institutional push bar (press, return, a third
    push), 557348's bar and 637477's latch takes. The close: the heaviest shut of each, each with two takes 0.5 st either
    side. Tails stop inside 0.8 s, as the game's Stair zone adds the room."""
    print("exit door (steel)")
    a, b, c = (prepared(sid, "highpass=f=50") for sid in (637479, 557348, 637477))
    bars = [(a, 637479, .05, .30), (a, 637479, .36, .30), (a, 637479, 2.03, .42), (b, 557348, 1.05, .45),
            (c, 637477, .04, .42), (c, 637477, 2.84, .40), (c, 637477, 3.78, .42)]
    emit("Door/door_exitbar", [cut(x, t, n, fout=.14) for x, _, t, n in bars], [ref(sid, t) for _, sid, t, _ in bars],
         "crash bar pushed: the touch bar clacks home and draws the latch")
    items, refs = [], []
    for sid, t, n in ((637477, 5.18, .80), (557348, 6.78, .72), (637479, 2.03, .72)):
        for ratio, label in ((1.0, ""), (st(.5), " +0.5 st"), (st(-.5), " -0.5 st")):
            x = prepared(sid, (varispeed(ratio) + "," if ratio != 1.0 else "") + "highpass=f=110")
            shut = cut(x, t / ratio, n / ratio, fout=.28)
            # 637477's shut is nearly all thud: its own latch click on top, so a small speaker hears the strike.
            items.append(mix((shut, 0, 0), (cut(c, 2.88, .14, fout=.06), .004, -6)) if sid == 637477 else shut)
            refs.append(ref(sid, t) + label)
    emit("Door/door_exitshut", items, refs, "steel door shuts on its closer: the latch into the strike, the leaf seats")
    # 427110 is a real stairwell fire door going home on its closer (Red's pick, 2026-10-30): the arm's clunk at 12.93 s, then
    # 0.42 s of hinge squeak up to the latch at 13.43 s. The EXIT shuts in 0.55 s, so this take runs up to the latch and stops.
    items, refs = [], []
    for ratio, label in ((1.0, ""), (st(.5), " +0.5 st"), (st(-.5), " -0.5 st")):
        x = prepared(427110, (varispeed(ratio) + "," if ratio != 1.0 else "") + "highpass=f=220")
        items.append(cut(x, 12.86 / ratio, .55 / ratio, pre=0, fin=.04, fout=.04))
        refs.append(ref(427110, 12.86) + label)
    emit("Door/door_exit_closer", items, refs, "the steel door's closer, the last of its way home", tight=False)


def build_exit_chain():
    """A13's chain and padlock on the EXIT (research/sound picks audit, sections 03, 04). The chains Red picked are light
    (733605 sits above 12 kHz), and the game draws a 1/2 in proof-coil chain, so the weight comes from 453301, the one
    thick chain (500 Hz-2 kHz), and the leaf's own stop (637477's heavy shut, low-passed); 733605, 6 st down, is the rattle
    after. The drop lands on the maze's carpet, so its floor layers stop at 6 kHz."""
    print("exit chain")
    thick = prepared(453301, "highpass=f=100")
    down = st(-6)
    thin = prepared(733605, varispeed(down) + ",highpass=f=250,lowpass=f=8000")
    leaf = prepared(637477, "highpass=f=90,lowpass=f=1100")
    tugs = [(.22, 2.22), (.50, 3.75), (.90, 5.34), (.66, 7.63)]
    emit("Door/door_exit_chain_tug",
         [mix((cut(leaf, 5.18, .30, fout=.16), 0, -8), (cut(thick, s, .36, fout=.14), .012, 0),
              (cut(thin, r / down, .55, fout=.18), .05, -9)) for s, r in tugs],
         ["%s + %s + %s -6 st" % (ref(637477, 5.18), ref(453301, s), ref(733605, r)) for s, r in tugs],
         "a push on the locked EXIT: the leaf stops on the chain, the chain snaps taut and rattles", tight=False)
    click = prepared(536414, "highpass=f=400,lowpass=f=15000")
    shackle = prepared(632489, "highpass=f=300,lowpass=f=15000")
    slide = prepared(330635, "highpass=f=200")
    floor = prepared(167913, "highpass=f=60,lowpass=f=6000")
    emit("Door/door_exit_chain_drop",
         [mix((cut(shackle, 0, .2, pre=0), 0, 0), (cut(slide, 43.4, .55, fout=.2), .10, -4),
              (cut(thick, .20, 1.10, fout=.3), .30, 0), (cut(floor, .10, 1.10, fout=.35), .62, -3)),
          mix((cut(click, 0, .24, pre=0), 0, 0), (cut(slide, 44.2, .50, fout=.2), .08, -4),
              (cut(thick, .20, 1.10, fout=.3), .26, -1), (cut(floor, .36, .90, fout=.3), .70, -3))],
         [" + ".join((ref(632489, 0), ref(330635, 43.4), ref(453301, .2), ref(167913, .1))),
          " + ".join((ref(536414, 0), ref(330635, 44.2), ref(453301, .2), ref(167913, .36)))],
         "the key turns: the padlock opens, the chain slides off the bar and drops on the carpet", tight=False)



AFFTDN_LAG = .025   # afftdn's FFT delays its output by 1200 samples at 48 kHz: a time read on the raw source is this much later after it


def build_exit_unlock():
    """The EXIT's unlock micro cut scene (游戏视觉 10-31; research/unlock/20_design.md §7): the c.1990 2 in laminated padlock
    joining a 3/8 in proof-coil chain round the crash bar, voiced on the cut's own sync points (FrontRoomsExitUnlockCut.Cue)
    in place of the door's lock beats and Door/ExitChainDrop. The key's five pin ticks are 347153's insert ticks set 20 ms
    apart as the cut draws them (one take from the first tick), the seat its shoulder stop. The release is the two padlock
    openings (632489, 536414) taken 2 and 4 st down for the laminated body's mass, a link of 453301 under each. The swivel,
    the slip and the sway are links of 733605 taken 5-6 st down (the light chain made 3/8 in); the run is 330635 hauled
    through its padlock with 453301's weight; the knock is a padlock opening 7 st down on 453301's heaviest link. The sway
    clinks on the pendulum's turning points (period 1.4 s, decay 0.8 s: 0.29, 0.99, 1.69 s after the jam, 7.7 dB apart);
    the tail lands on the carpet (167913 under 6 kHz, as Door/ExitChainDrop)."""
    print("exit unlock cut")

    def at_peak(x, p=-6.0):
        k = 10 ** ((p - peak_db(x)) / 20)
        return [v * k for v in x]

    key = prepared(347153, KEY)
    # (onset, peak, length): each cut stops short of the next tick in the source (two pairs are 10.5 and 11 ms apart)
    pins = ((.6698, .6703, .009), (.6803, .6813, .016), (.7425, .7459, .009), (.7535, .7590, .016), (.8540, .8583, .014))
    ticks = [(at_peak(cut(key, t + AFFTDN_LAG, n, pre=.002, fin=.001, fout=.005)), pk - t) for t, pk, n in pins]
    orders = ((0, 1, 2, 3, 4), (1, 3, 0, 4, 2), (2, 0, 4, 1, 3))
    shape = (0, -1.5, -.5, -2.5, -1)   # the deeper pins a little softer, unevenly
    # each tick's peak on the cut's 20 ms grid
    emit("Lock/padlock_key_in", [mix(*[(ticks[o[i]][0], .006 + .02 * i - ticks[o[i]][1], shape[i]) for i in range(5)]) for o in orders],
         ["347153 ticks %s, peaks 20 ms apart" % "/".join("%.4f" % pins[k][0] for k in o) for o in orders],
         "the key into the padlock: five pin ticks 20 ms apart (the cut's 0.57-0.65)")
    seats, refs = [], []
    for semis in (0, -1):
        r = st(semis)
        x = prepared(347153, (varispeed(r) + "," if semis else "") + KEY)
        seats.append(cut(x, .7885 / r + AFFTDN_LAG, .06 / r, pre=.003, fout=.03))
        refs.append(ref(347153, .7885) + (" %d st" % semis if semis else ""))
    emit("Lock/padlock_key_seat", seats, refs, "the key's shoulder seats on the padlock's face (0.68)")

    thick = prepared(453301, "highpass=f=100")
    openings = ((632489, "highpass=f=300,lowpass=f=15000", .0128, .19), (536414, "highpass=f=400,lowpass=f=15000", .0435, .17))
    rel, refs = [], []
    for sid, chain, t, n in openings:
        for semis in (-2, -4):
            r = st(semis)
            x = prepared(sid, varispeed(r) + "," + chain)
            rel.append(mix((cut(x, t / r, n / r, pre=.003, fout=.06), 0, 0), (cut(thick, .2695, .07, pre=.002, fout=.04), .004, -14)))
            refs.append("%s %d st + %s" % (ref(sid, t), semis, ref(453301, .2695)))
    emit("Lock/padlock_release", rel, refs, "the laminated padlock lets go: its body drops off the shackle (the commit, 0.86)")

    down5, down6 = st(-5), st(-6)
    lite5 = prepared(733605, varispeed(down5) + ",highpass=f=250,lowpass=f=8000")
    lite6 = prepared(733605, varispeed(down6) + ",highpass=f=250,lowpass=f=8000")
    emit("Lock/padlock_swivel", [cut(lite5, t / down5, .10 / down5, pre=.003, fout=.06) for t in (6.1994, 15.6206)],
         ["%s -5 st" % ref(733605, t) for t in (6.1994, 15.6206)],
         "the shackle swings out about its heel; the end link rides to its toe (0.88)")
    slips = ((6.1322, .2383), (16.2982, .4360))
    emit("Door/door_exit_chain_slip",
         [mix((cut(lite6, a / down6, .12 / down6, pre=.003, fout=.08), 0, 0), (cut(thick, b, .10, pre=.003, fout=.06), .03, -6))
          for a, b in slips],
         ["%s -6 st + %s" % (ref(733605, a), ref(453301, b)) for a, b in slips],
         "the end link slips off the shackle's toe and the free end falls (0.93)", tight=False)
    pulled = prepared(330635, "highpass=f=200")
    runs = ((43.278, .4763), (44.050, .5110), (44.877, .4360))
    emit("Door/door_exit_chain_run",
         [mix((cut(pulled, a, .16, pre=.004, fout=.05), 0, 0), (cut(thick, b, .12, pre=.003, fout=.05), .01, -5)) for a, b in runs],
         ["%s + %s" % (ref(330635, a), ref(453301, b)) for a, b in runs],
         "the chain runs: off the crash bar (0.95), then hauled through the staple (1.10)")

    down7 = st(-7)
    knocks, refs = [], []
    for (sid, chain, t, n), b in zip(openings, (.9360, .8790)):
        x = prepared(sid, varispeed(down7) + "," + chain)
        knocks.append(mix((cut(x, t / down7, .16 / down7, pre=.003, fout=.08), 0, -3), (cut(thick, b, .22, pre=.003, fout=.12), 0, 0)))
        refs.append("%s -7 st + %s" % (ref(sid, t), ref(453301, b)))
    emit("Lock/padlock_knock", knocks, refs, "the open padlock jams against the staple: its body knocks the steel plate (1.22)")

    soft = prepared(733605, varispeed(down6) + ",highpass=f=250,lowpass=f=6000")

    def clink(t):
        return at_peak(cut(soft, t / down6, .12 / down6, pre=.003, fout=.1))
    # U1 (§11.8, Red 11-01): the friction from the knock damps the sway in about 1 s (still by 3.5 on the cut clock), so the
    # clinks come 0.48 and 0.86 s after the first and die 8 and 17 dB (the old rigid swing: 0.70 and 1.40 s, 7.7 dB apart)
    sways = ((6.5122, 15.8420, 15.6206), (14.9460, 6.5360, 15.7910))
    emit("Door/door_exit_chain_sway_u1", [mix((clink(a), 0, 0), (clink(b), .48, -8), (clink(c), .86, -17)) for a, b, c in sways],
         ["%s, %s, %s -6 st" % (ref(733605, a), ref(733605, b), ref(733605, c)) for a, b, c in sways],
         "the hanging chain sways from the staple: a clink at each turning point, damped in about a second (from 0.25 s after the jam)")
    emit("Door/door_exit_chain_clink", [clink(t) for t in (6.5122, 15.8420, 14.9460)],
         ["%s -6 st" % ref(733605, t) for t in (6.5122, 15.8420, 14.9460)], "one link of the hanging chain knocks the wall")
    # U1: the tail's first link lands at the knock; the last five lie down along the wall's foot by about 2.5 (0.8 s later)
    floor = prepared(167913, "highpass=f=60,lowpass=f=6000")
    emit("Door/door_exit_chain_floor_u1",
         [mix((cut(floor, t, .5, pre=.004, fout=.22), 0, 0), (cut(floor, .62, .26, pre=.004, fout=.12), .34, -7),
              (cut(floor, .80, .22, pre=.004, fout=.12), .66, -12)) for t in (.0180, .2290)],
         ["%s + %s + %s" % (ref(167913, t), ref(167913, .62), ref(167913, .80)) for t in (.0180, .2290)],
         "the chain's tail lands on the carpet and its last links lie down along the wall's foot (U1: 1.67, settled by 2.5)", tight=False)
    # U1: the long side's weight runs the chain through the staple in 0.40 s (the second ChainRun, 1.27 to the knock at 1.67),
    # faster as it goes: 330635's chain hauled through its padlock, rising 12 dB, 453301's links coming closer, cut into the knock
    hauls = ((43.14, (.2695, .4763)), (44.66, (.5110, .9360)), (43.90, (.4360, .8790)))
    items = []
    for a, links in hauls:
        x = cut(pulled, a, .40, pre=.004, fin=.01, fout=.02)
        x = [v * 10 ** ((-12 + 12 * min(1.0, k / (.36 * SR))) / 20) for k, v in enumerate(x)]
        items.append(mix((x, 0, 0), (cut(thick, links[0], .09, pre=.002, fout=.05), .17, -12),
                         (cut(thick, links[1], .09, pre=.002, fout=.05), .30, -8)))
    emit("Door/door_exit_chain_haul", items, ["%s + %s, %s" % (ref(330635, a), ref(453301, l[0]), ref(453301, l[1])) for a, l in hauls],
         "the long side hauls the chain through the staple, faster and faster, up to the knock (U1: 1.27-1.67)", tight=False)
    # U1: the open padlock on its 0.24 m lower run taps the wall once, 0.38 s before it is hauled up to the knock: a padlock
    # opening 5 st down (lighter than the knock's 7: the body only grazes), over a link
    taps, refs = [], []
    for (sid, chain, t, n), b in zip(openings, (.2695, .4763)):
        r = st(-5)
        x = prepared(sid, varispeed(r) + "," + chain)
        taps.append(mix((cut(x, t / r, .09 / r, pre=.003, fout=.05), 0, 0), (cut(thick, b, .06, pre=.002, fout=.04), .003, -14)))
        refs.append("%s -5 st + %s" % (ref(sid, t), ref(453301, b)))
    emit("Lock/padlock_tap", taps, refs, "the open padlock swings on the lower run and taps the wall (U1: 1.28)")



def resonators(force, modes, seconds):
    """A struck steel body as a bank of damped resonators (Hz, gain, seconds to -60 dB), driven by `force` (one sample a value)."""
    n = int(seconds * SR)
    out = [0.0] * n
    for f, gain, t60 in modes:
        r = 10 ** (-3.0 / (t60 * SR))
        c1, c2 = 2 * r * math.cos(TAU * f / SR), -r * r
        g = gain * math.sin(TAU * f / SR)
        y1 = y2 = 0.0
        for i in range(n):
            y = c1 * y1 + c2 * y2 + (g * force[i] if i < len(force) else 0.0)
            out[i] += y
            y2, y1 = y1, y
    return out


def build_alarm_devices():
    """Relay v2's device sounds (RELAY 9.4, "the device's own sound"; 关卡设计's V7a foil, V7b alarm door; 游戏视觉's looks), inert
    until the profile's foil / alarmDoor. No bell or horn is in the library and nothing new is downloaded without Red, so both are
    built from physics with real contacts, as the lock-on chime was:
    - the foil's local bell: a c.1990 10 in vibrating alarm bell (the panel's local bell rings while the loop is open; here a short
      ring, 0.6 s of strokes, then the gong rings out). The gong is a bank of resonators on a shallow steel dome's partials
      (770 Hz and 1.82, 2.71, 3.96, 5.38, 6.93 x, the higher ones shorter), struck by its clapper 22-23 times a second, each stroke
      a 0.3 ms contact with a little spread in force and time; each stroke's click is a real latch tick (757195). Not a chime: the
      rapid strokes make the alarm bell's rattle, and it sits two octaves under the lock-on's steel.
    - the exit alarm's horn: a battery exit alarm of the period's piezo sounder: a square drive at about 3.1 kHz through the
      element's resonance (odd harmonics, a weak 2nd), the oscillator wandering 0.4 % and sagging 1.5 % as the battery takes the
      load, on in 8 ms with its relay's click (637870 4 st up), 1.4 s, off in 15 ms.
    - the foil's parts (游戏视觉's PartDropped): the reed magnet landing on the sill (a link of 733605, 5 st down, with its bounce),
      a takeoff block popping off the glass (757195's tick 3 st down)."""
    print("alarm devices")
    tick = prepared(757195, "highpass=f=900,lowpass=f=9000")
    contact = cut(tick, .04, .012, pre=.001, fin=.0005, fout=.006)
    bells, refs = [], []
    import random
    for f1, rate, strokes, seed in ((770.0, 22.6, 14, 3), (746.0, 21.8, 13, 7), (788.0, 23.1, 14, 11)):
        rnd = random.Random(seed)
        n = int(1.9 * SR)
        force = [0.0] * n
        clicks = [0.0] * n
        hit = int(.0003 * SR) + 1
        for k in range(strokes):
            at = int((k / rate + rnd.uniform(-.002, .002)) * SR) + int(.003 * SR)
            amp = 10 ** (rnd.uniform(-1.5, 1.0) / 20) * (.6 + .4 * min(1.0, k / 3.0))   # the armature takes a stroke or three to swing full
            for i in range(hit):
                if at + i < n: force[at + i] += amp * math.sin(math.pi * i / hit)
            for i, v in enumerate(contact):
                if at + i < n: clicks[at + i] += amp * v
        modes = [(f1, 1.0, 1.5), (f1 * 1.82, .55, 1.0), (f1 * 2.71, .45, .7), (f1 * 3.96, .3, .45), (f1 * 5.38, .18, .3), (f1 * 6.93, .1, .2)]
        ring = resonators(force, modes, 1.9)
        k = 1.0 / (max(abs(v) for v in ring) or 1.0)
        kc = 1.0 / (max(abs(v) for v in clicks) or 1.0)
        bells.append([k * a + .12 * kc * b for a, b in zip(ring, clicks)])
        refs.append("synthesized: a 10 in alarm bell gong at %.0f Hz, %d strokes at %.1f/s + %s" % (f1, strokes, rate, ref(757195, .04)))
    emit("Alarm/alarm_foil_bell", bells, refs, "a foiled window's local alarm bell: a short ring, then the gong rings out", tight=False)

    up4 = st(4)
    relay = prepared(637870, varispeed(up4) + ",highpass=f=1500")
    horns, refs = [], []
    for f0, seed in ((3100.0, 5), (3060.0, 9)):
        rnd = random.Random(seed)
        n = int(1.42 * SR)
        x = [0.0] * n
        ph = 0.0
        wander = 0.0
        for i in range(n):
            t = i / SR
            wander += (rnd.uniform(-1, 1) * .0004 - wander * .002)
            f = f0 * (1.0 - .015 * (1 - math.exp(-t / .25)) + wander)
            ph += TAU * f / SR
            env = min(1.0, t / .008) * (1.0 if t < 1.40 else max(0.0, 1 - (t - 1.40) / .015))
            # the element's resonance keeps the odd harmonics of the square drive, with a little 2nd from its asymmetry
            x[i] = env * (math.sin(ph) + .06 * math.sin(2 * ph + .4) + .22 * math.sin(3 * ph) + .07 * math.sin(5 * ph))
        click = cut(relay, 38.725 / up4, .02 / up4, pre=.002, fin=.001, fout=.01)
        horns.append(mix((x, 0, 0), (click, 0, -10)))
        refs.append("synthesized: a piezo exit-alarm horn at %.0f Hz, 1.4 s + %s +4 st" % (f0, ref(637870, 38.725)))
    emit("Alarm/alarm_door_horn", horns, refs, "the exit alarm's horn over the door: one 1.4 s blast", tight=False)

    down5 = st(-5)
    tink = prepared(733605, varispeed(down5) + ",highpass=f=400,lowpass=f=9000")
    emit("Window/foil_magnet_land",
         [mix((cut(tink, t / down5, .08, pre=.003, fout=.05), 0, 0), (cut(tink, t / down5, .04, pre=.003, fout=.03), .045, -14))
          for t in (6.5122, 15.8420)],
         ["%s -5 st, bounce" % ref(733605, t) for t in (6.5122, 15.8420)], "the sheared reed magnet lands on the sill")
    down3 = st(-3)
    pop = prepared(757195, varispeed(down3) + ",highpass=f=700,lowpass=f=8000")
    emit("Window/foil_block_pop", [cut(pop, t / down3, .05, pre=.002, fout=.03) for t in (.04, .30)],
         ["%s -3 st" % ref(757195, t) for t in (.04, .30)], "a takeoff block pops off the shattered glass")


def build_sash_pry():
    """C12's quiet sash pry (关卡设计's V6, 2026-10-31; RELAY §10 "HOLD E · PRY SASH (quiet)", 4 s, 8 m), inert until the profile's
    sashPry is on. The strain is CREAK's sustained creak (BigSoundBank 3205) 2 st up, looped, with the cam lock's fine rattle in
    its keeper (733605's shaking, 5 st up, above 2.5 kHz), both under Window/SashStrain's Progress. The give follows 游戏视觉's
    v6_sash_look: the keeper tears at 0 (537740's bolt, 2 st down) and lands on the hall-side sill at 0.44 s with an 8 mm bounce
    (a link of 733605, 5 st down); the sashes rise from 0.06 s on a cubic ease-out (407303's soft slide, fading as it slows) and
    are stowed at 0.76 s (407303's thud, far under)."""
    print("sash pry")
    up, down, up5, down5 = st(2), st(-2), st(5), st(-5)
    creak = prepared(CREAK, varispeed(up) + ",highpass=f=200,lowpass=f=8000")
    emit_one("Window/sash_strain_loop.wav", level_rms(loop_from(creak, .30 / up, 1.0, .12)[0], -20.0),
             ref(CREAK, .30) + " +2 st, looped", "a sash latch strains in its frame")
    shake = prepared(733605, varispeed(up5) + ",highpass=f=2500,lowpass=f=12000")
    emit_one("Window/sash_rattle_loop.wav", level_rms(loop_from(shake, 2.2 / up5, 1.0, .1)[0], -26.0),
             ref(733605, 2.2) + " +5 st, looped", "the cam lock rattles in its keeper")
    bolt = prepared(537740, varispeed(down) + ",highpass=f=300")
    slide = prepared(407303, "highpass=f=150")
    thud = prepared(407303, "highpass=f=120,lowpass=f=3000")
    tink = prepared(733605, varispeed(down5) + ",highpass=f=400,lowpass=f=9000")
    gives = ((3.035, 12.790, 6.5122), (4.037, 7.375, 15.8420))
    emit("Window/sash_give",
         [mix((cut(bolt, a / down, .16 / down, pre=.004, fout=.06), 0, 0), (cut(slide, b, .70, pre=.01, fout=.40), .06, -3),
              (cut(tink, c / down5, .08, pre=.003, fout=.05), .44, -10), (cut(tink, c / down5, .05, pre=.003, fout=.03), .475, -20),
              (cut(thud, .3150, .12, pre=.004, fout=.08), .76, -14)) for a, b, c in gives],
         ["%s -2 st + %s + %s -5 st + %s" % (ref(537740, a), ref(407303, b), ref(733605, c), ref(407303, .315)) for a, b, c in gives],
         "the keeper tears, lands on the sill; the sashes slide up and stow")


def build_run_room():
    """The Run! B room's devices (游戏视觉's FrontRoomsRunRig events, CR-S3, 2026-10-31; research/room_visuals/run_b_production/
    61_for_sound.md), inert until runRooms is on: the lighting contactor dropping out (MainsDropped), each emergency head's transfer
    relay pulling in (TransferRelay), and on a reset the contactor pulling in. All from 637870 (a CRT set's power relay and its
    degauss): the relay's click high-passed, 4 st down for the contactor and 4 st up for the heads' small relays; the return keeps
    the click's 60 Hz degauss burst, unpitched (the mains are 60 Hz). The tubes' hum and strikes are the fixture set's."""
    print("run room")
    clicks = (38.725, 41.490, 44.195, 46.727, .207)
    down, up = st(-4), st(4)
    clack = prepared(637870, varispeed(down) + ",highpass=f=400")
    emit("Run/run_mains_drop", [cut(clack, t / down, .09 / down, pre=.003, fout=.05) for t in clicks[:3]],
         ["%s -4 st" % ref(637870, t) for t in clicks[:3]], "the lighting contactor drops out")
    tick = prepared(637870, varispeed(up) + ",highpass=f=1500")
    emit("Run/run_relay_click", [cut(tick, t / up, .02 / up, pre=.002, fin=.001, fout=.01) for t in clicks],
         ["%s +4 st" % ref(637870, t) for t in clicks], "an emergency head's transfer relay")
    burst = prepared(637870, "highpass=f=40")
    emit("Run/run_mains_return", [cut(burst, t, .45, pre=.003, fout=.2) for t in (.207, 46.727)],
         [ref(637870, t) for t in (.207, 46.727)], "the contactor pulls in: the mains come back in a hum burst")


def build_stairwell():
    """Red's picks for the stairwell (the audit's sections 05 to 08). Its own air (155753, labelled loopable, but its wrap
    jumps, so the loop is remade). The far door: air through a door gap (502180), a real whistle at a gap (770282), a handle
    that moves (593939) and a heavy leaf pulled by hand (571276). A door far below: nine takes, low-passed; all are wet, so the
    event has no reverb send. Steps on the steel pans: 148462 and 698697, each cut short of its own room."""
    print("stairwell")
    air = prepared(155753, "highpass=f=35")
    loop, _ = loop_from(air, 2.0, 22.0, 3.0, power=True)
    emit_one("Ambience/amb_air_stair_loop.wav", level_rms(loop, -39.0), ref(155753, 2.0), "a high-rise stairwell's room tone")
    gap = prepared(502180, "highpass=f=60,equalizer=f=900:t=q:w=1:g=8")
    loop, _ = loop_from(gap, 30.0, 16.0, 1.5, power=True)
    emit_one("Ambience/amb_door_leak_loop.wav", level_rms(loop, -30.0), ref(502180, 30.0), "air through the far door's gap")
    whistles, refs = [], []
    for ratio, label in ((1.0, ""), (st(1), " +1 st"), (st(-1), " -1 st")):
        x = prepared(770282, (varispeed(ratio) + "," if ratio != 1.0 else "") + "highpass=f=180")
        whistles.append(cut(x, 1.05 / ratio, .95 / ratio, pre=0, fin=.15, fout=.3))
        refs.append(ref(770282, 1.05) + label)
    emit("Ambience/amb_door_whistle", whistles, refs, "the gap whistles for a moment", tight=False)
    handle = prepared(593939, "highpass=f=70")
    pull = prepared(571276, "highpass=f=80")
    pairs = [(.13, .26), (2.0, 4.85), (5.15, 9.04), (7.0, 13.86)]
    emit("Door/door_far_open", [mix((cut(handle, h - .03, .5, fout=.2), 0, 0), (cut(pull, p - .04, .7, fout=.3), .10, -2)) for h, p in pairs],
         ["%s + %s" % (ref(593939, h), ref(571276, p)) for h, p in pairs], "the far door: the handle moves, the heavy leaf is pulled", tight=False)
    a = prepared(450791, "lowpass=f=1800")
    b = prepared(372901, "lowpass=f=2200")
    c = prepared(570004, "lowpass=f=1800")
    d = prepared(106128, "lowpass=f=2200")
    takes = [(a, 450791, t, 1.6) for t in (.06, 3.52, 7.6, 10.58, 13.86, 18.38)] + [(b, 372901, .004, 3.4), (c, 570004, .05, 4.0), (d, 106128, .41, 1.4)]
    emit("Ambience/amb_far_door", [cut(x, t, n, fout=.8) for x, _, t, n in takes], [ref(sid, t) for _, sid, t, _ in takes], "a door shuts far below")
    print("stair steps")
    s = prepared(148462, "highpass=f=70")
    m = prepared(698697, "highpass=f=70")
    walk, run = [2.27, 4.92, 6.45, 9.85, 11.05, 14.47, 21.16, 25.02, 27.8, 31.49], [15.18, 15.58, 16.07, 18.49, 19.08, 19.7, 35.08, 35.59, 36.1, 36.58]
    tails = [.004, 1.5, 3.0, 4.5, 6.0, 7.5, 9.0]
    emit("Foley/plr_step_metal_walk_body", [cut(s, t - .04, .34, fout=.14) for t in walk] + [cut(m, t, .36, fout=.16) for t in tails],
         [ref(148462, t) for t in walk] + [ref(698697, t) for t in tails], "a step on a steel pan stair")
    emit("Foley/plr_step_metal_run_body", [cut(s, t - .04, .26, fout=.1) for t in run], [ref(148462, t) for t in run], "a running step on a steel pan stair")
    emit("Foley/plr_step_metal_stop_body", [cut(s, t - .04, .30, fout=.12) for t in (2.27, 9.85, 25.02)], [ref(148462, t) for t in (2.27, 9.85, 25.02)], "the last step on steel")


def rise_after(sig, t0, t1):
    """The first moment after t0 that the level comes up out of a gap (the takes of 637546 start from digital silence)."""
    lv = [db(v) for v in envelope(sig[int(t0 * SR):int(t1 * SR)], SR, 5)]
    return t0 + next(i for i, v in enumerate(lv) if v > -70) * .005


def build_variants():
    """Variations from Red's picks of 2026-10-30, the audit's third batch. Each set has its own "_b" prefix: the FMOD builder
    never re-imports a path, and leveling a longer set would move the old takes. Times come from the audit's measurements:
    342873 alternates a weak open and a strong close, and these are its six closes."""
    print("variants")
    bolt = prepared(537740, "highpass=f=90")
    t_bolt = [.06, 1.04, 2.01, 3.03, 4.05, 5.05]
    emit("Lock/lock_bolt_retract_b", [cut(bolt, t - .03, .30, fout=.1) for t in t_bolt], [ref(537740, t) for t in t_bolt], "a metal deadbolt thrown")
    knob = prepared(218324, "highpass=f=90")
    t_knob = [.28, 1.92, 4.01, 5.80, 8.20, 9.74]
    emit("Lock/lock_knob_turn_b", [cut(knob, t - .03, .42, fout=.14) for t in t_knob], [ref(218324, t) for t in t_knob], "a doorknob turned, no latch")
    door = prepared(342873, "highpass=f=60")
    near = prepared(627768, "highpass=f=60")
    t_close = [2.74, 6.87, 11.11, 15.77, 19.68, 23.70]
    body = prepared(843829, THAIG + ",lowpass=f=900")
    latches = [cut(door, t - .02, .50, fout=.2) for t in t_close] + [cut(near, 4.16, .60, fout=.24), cut(near, 10.06, .56, fout=.22)]
    emit("Door/door_latch_norm_b", [mix((x, 0, -2), (cut(body, 13.44 if k % 2 else 28.93, .55, fout=.2), .002, 0)) for k, x in enumerate(latches)],
         [ref(342873, t) for t in t_close] + [ref(627768, 4.16), ref(627768, 10.06)], "an old wooden door shut, over the maze door's own body")
    tick = prepared(757195, "highpass=f=400")
    t_tick = [.04, .30, .57]
    emit("Door/door_unlatch_bolt_b", [cut(tick, t - .01, .2, fout=.06) for t in t_tick], [ref(757195, t) for t in t_tick], "a metal latch")
    heavy = prepared(407303, "highpass=f=50")
    seal = prepared(402466, "highpass=f=50")
    t_heavy = [.32, 3.08, 12.0, 17.89]
    emit("Door/door_title_close_b", [cut(heavy, t - .02, .9, fout=.35) for t in t_heavy] + [cut(seal, .58, 1.0, fout=.4)],
         [ref(407303, t) for t in t_heavy] + [ref(402466, .58)], "a heavy wooden door shut, room tail kept")
    fl = prepared(484157, "highpass=f=200")
    t_fl = [.70, 1.00, 1.19, 1.62, 1.99, 2.44, 3.50, 4.45]
    emit("Ambience/amb_fixture_tick_b", [cut(fl, t - .02, .2, fout=.06) for t in t_fl], [ref(484157, t) for t in t_fl], "a tube flickers", peak=-6.0)
    st_tube = prepared(637546, "highpass=f=90")
    t_st = [rise_after(st_tube, 26.5, 31.0), rise_after(st_tube, 56.5, 59.5), rise_after(st_tube, 75.8, 78.5)]
    emit("Ambience/amb_fixture_strike_b", [cut(st_tube, t, 1.2, fout=.6) for t in t_st], [ref(637546, t) for t in t_st], "a tube strikes and settles to hum")
    a = prepared(203306, "highpass=f=35")
    b = prepared(708021, varispeed(1.2) + ",highpass=f=35")
    n = int(34 * SR)
    both = mix((level_rms(a[5 * SR:5 * SR + n], -34.0), 0, 0), (level_rms(b[10 * SR:10 * SR + n], -34.0), 0, -3))
    loop, _ = loop_from(both, 1.0, 30.0, 3.0, power=True)
    emit_one("Ambience/amb_air_office_loop.wav", level_rms(loop, -30.0), ref(203306, 5.0) + " + " + ref(708021, 10.0) + " up to 60 Hz mains", "an empty office's air")
    wk = prepared(234855, "highpass=f=40,equalizer=f=75:t=q:w=1.2:g=12,lowpass=f=700")
    t_wk = [5.09, 17.02, 19.30, 20.26, 21.15, 21.59]
    emit("Foley/plr_step_carpet_walk_body_b", [cut(wk, t - .03, .36, fout=.14) for t in t_wk], [ref(234855, t) for t in t_wk], "a step on carpet")
    rn = prepared(804975, denoise(-73, 10) + ",highpass=f=40,equalizer=f=80:t=q:w=1.2:g=12,lowpass=f=900")
    t_rn = [.10, 1.16, 2.18, 3.20, 4.23, 5.25, 6.28, 7.62, 8.63]
    emit("Foley/plr_step_carpet_run_body_b", [cut(rn, t - .03, .24, fout=.09) for t in t_rn], [ref(804975, t) for t in t_rn], "a running step on carpet")
    pane = prepared(406261, "highpass=f=120")
    emit("Window/win_crack_hit_b", [cut(pane, .004, .9, fout=.35)], [ref(406261, 0)], "a pane struck, its body rings", tight=False)
    br = prepared(648134, "highpass=f=60")
    hi = prepared(575283, "highpass=f=7000")
    emit("Window/win_shatter_b", [mix((cut(br, .004, 3.2, fout=1.0), 0, 0), (cut(hi, 40.18, 1.6, fout=.6), 0, -6))],
         [ref(648134, 0) + " + " + ref(575283, 40.18) + " above 7 kHz"], "pane gives way, the long fall of pieces", peak=-1.0, tight=False)
    ka = prepared(450357, "highpass=f=250")
    kb = prepared(552161, "highpass=f=250")
    keysets = [(ka, 450357, .29, .76), (ka, 450357, 2.37, .63), (ka, 450357, 6.03, .49), (ka, 450357, 7.25, .57), (kb, 552161, 1.06, .70)]
    emit("Foley/plr_key_pickup_b", [cut(x, t, n, fout=.22) for x, _, t, n in keysets], [ref(sid, t) for _, sid, t, _ in keysets], "keys taken up in the hand")
    ca = prepared(555307, "highpass=f=100")
    cb = prepared(429080, "highpass=f=100")
    cloth = [(ca, 555307, .01, .80), (ca, 555307, 1.72, .90), (ca, 555307, 3.38, .64), (ca, 555307, 4.57, .58), (ca, 555307, 12.83, .85),
             (cb, 429080, 2.12, .58), (cb, 429080, 14.90, .80), (cb, 429080, 26.29, .76)]
    emit("Foley/plr_cloth_move_b", [cut(x, t, n, fout=.22) for x, _, t, n in cloth], [ref(sid, t) for _, sid, t, _ in cloth], "a jacket or shirt moves")
    wh = prepared(637870, "highpass=f=9000")
    loop, _ = loop_from(wh, 6.0, 12.0, .5, power=True)
    emit_one("Screen/scr_whine_loop.wav", level_rms(loop, -23.0), ref(637870, 6.0), "a real CRT's line whine, 15,732 Hz")
    tv = prepared(637870, "highpass=f=60,lowpass=f=12000")
    sh = prepared(784207, "highpass=f=60,lowpass=f=12000")
    ons = [(tv, 637870, .12, .9), (tv, 637870, 41.42, .9), (tv, 637870, 46.63, .9), (sh, 784207, .30, 1.0)]
    offs = [(tv, 637870, 38.66, .9), (tv, 637870, 43.33, .9), (sh, 784207, 28.25, .9)]
    emit("Screen/scr_power_on", [cut(x, t, n, fout=.3) for x, _, t, n in ons], [ref(sid, t) for _, sid, t, _ in ons], "a CRT set switched on")
    emit("Screen/scr_power_off", [cut(x, t, n, fout=.3) for x, _, t, n in offs], [ref(sid, t) for _, sid, t, _ in offs], "a CRT set switched off")


def pad_to(x, seconds):
    """Exactly this long, for a loop built from placed takes."""
    n = int(seconds * SR)
    return (x + [0.0] * n)[:n]


def build_body():
    """The player's breath and heart, real recordings in place of the placeholders. Heavy breath: three cycles of 844287,
    denoised and looped. Calm: two quiet breaths of 422342, four seconds apart in the loop. Heart: single beats of 571204
    (76 bpm, nothing above 210 Hz) placed at each loop's rate, with a soft-clipped copy above 260 Hz so a phone speaker
    has something to carry; the silence between beats replaces the recording's constant low rumble."""
    print("breath and heart")
    br = prepared(844287, "highpass=f=90," + denoise(-72, 12))
    heavy, _ = loop_from(br, 2.30, 4.80, .25, power=True)
    emit_one("Subjective/sub_breath_heavy_loop.wav", level_rms(heavy, -20.4), ref(844287, 2.30), "three heavy breaths, looped")
    cb = prepared(422342, "highpass=f=130,lowpass=f=6000")
    calm = pad_to(mix((cut(cb, .12, .38, fout=.12), .20, 0), (cut(cb, 1.82, .40, fout=.14), 2.20, 0)), 4.0)
    emit_one("Subjective/sub_breath_calm_loop.wav", level_rms(calm, -29.2), ref(422342, .12), "two quiet breaths")
    lubs = [.21, .96, 1.75, 2.60, 3.46, 4.20]
    over = "volume=14dB,asoftclip=type=tanh,highpass=f=260,lowpass=f=1600,equalizer=f=800:t=q:w=1.2:g=12"

    def heart(period, count, tempo, length, target, name, note):
        lo = ("atempo=%g," % tempo if tempo != 1 else "") + "lowpass=f=420"
        low = prepared(571204, lo)
        high = prepared(571204, lo + "," + over)
        layers = []
        for k in range(count):
            t = (lubs[k % len(lubs)] - .03) / tempo
            layers.append((cut(low, t, length, pre=0, fin=.012, fout=.10), k * period, 0))
            layers.append((cut(high, t, length, pre=0, fin=.012, fout=.10), k * period, 5))
        x = pad_to(mix(*layers), period * count)
        emit_one(name, level_rms(x, target), ref(571204, lubs[0]), note)

    heart(.74, 4, 1, .60, -23.2, "Subjective/sub_heart_slow_loop.wav", "four real beats at 81 bpm, with an overtone layer")
    heart(.45, 6, 1.25, .40, -19.6, "Subjective/sub_heart_fast_loop.wav", "six real beats at 133 bpm, 1.25 x faster, with an overtone layer")


HUD_CUES = (("pickup_takeoff", "HUD B: the key leaves for the panel, a soft cloth swish (611276)"),
            ("pickup_land", "HUD B: the key lands in the panel, a small key-ring jingle (616835)"),
            ("lock_tug", "HUD B: the padlock tug, shackle clack at +50 ms and back at +150 ms (768656, +4/+5 st)"),
            ("lock_shake", "HUD B: the padlock rattle under the shake, dying away (768656, +5 st)"),
            ("unlock_drop", "HUD B: the open padlock drops and fades, a soft metallic tink (616835, -2 st)"),
            ("broken_build", "HUD B: the broken door's bottom hinge gives, a short wood groan (843829 @ 9.30 s)"),
            ("broken_knock", "HUD B: E on a broken door, a wooden knock then a groan (843829)"))


def build_hud():
    """HUD B's UI cues (reviewed with 平面视觉 and Red 2026-10-14). The masters in AudioSource/HUD are made by
    Tools/audio/hud/build_hud_sfx.py from library takes (all CC0); here they enter the library unchanged as UI/hud_*."""
    print("hud")
    for name, note in HUD_CUES:
        src_path = os.path.join(ROOT, "AudioSource", "HUD", name + ".wav")
        emit_one("UI/hud_%s.wav" % name, decode(src_path), "AudioSource/HUD/%s.wav" % name, note)


def build_ambience():
    print("ambience")
    hum = prepared(454098, "highpass=f=40,lowpass=f=7000")
    t0, spike = calmest(src(454098), 12, chain="highpass=f=60")
    f0 = hum_f0(hum, t0 + 1)
    loop, corr = loop_from(hum, t0 + 1, 9.6, .4, f0=f0)
    emit_one("Ambience/amb_hum_bed_loop.wav", level_rms(loop, -20), ref(454098, t0 + 1),
             "60 Hz-mains tube hum, 120/240/360 Hz family (f0 %.2f, seam corr %.3f)" % (f0, corr))
    beat = prepared(454098, varispeed(118.5 / 120) + ",highpass=f=40,lowpass=f=7000")
    tb = (t0 + 1) / (118.5 / 120)
    loop, corr = loop_from(beat, tb, 9.6, .4, f0=f0 * 118.5 / 120)
    emit_one("Ambience/amb_hum_beat_loop.wav", level_rms(loop, -20), ref(454098, t0 + 1),
             "same hum detuned to 118.5 Hz: beats against the bed (Tension)")
    fx = prepared(454098, "highpass=f=60")
    tf = (t0 + 20) % 60 + 5
    loop, corr = loop_from(fx, tf, 4.0, .25, f0=hum_f0(fx, tf))
    emit_one("Ambience/amb_fixture_close_loop.wav", level_rms(loop, -18), ref(454098, tf), "one fixture up close")

    st1 = prepared(125064, varispeed(1.2) + ",highpass=f=60")          # 50 Hz mains (100 Hz) -> 120 Hz
    mm = prepared(232447, "highpass=f=60")
    emit("Ambience/amb_fixture_strike", [cut(st1, .27 / 1.2, 1.3, fout=.2), cut(mm, .85, 1.9, fout=.3)],
         [ref(125064, .27) + " x1.2 speed", ref(232447, .85)], "starter flicker into hum")
    t_tick = [.91, 1.60, 10.09]
    emit("Ambience/amb_fixture_tick", [cut(mm, t, .08, fout=.03) for t in t_tick], [ref(232447, t) for t in t_tick],
         "starter / ballast tick")

    sig = prepared(406508, "highpass=f=30," + MAINS_50 + ",lowpass=f=9000")
    t, spike = calmest(src(406508), 24)
    loop, _ = loop_from(sig, t + 1, 20.0, 1.5, power=True)
    emit_one("Ambience/amb_air_hall_loop.wav", level_rms(loop, -30), ref(406508, t + 1),
             "carpeted hallway air, 50 Hz mains notched (window spike %.1f dB)" % spike)
    # Large space (Tall zones): another calm stretch of the same CC0 hallway tone, mains notched first, then slowed
    # to 0.84x so the ventilation sits lower and the room reads bigger. FMOD's Tall reverb adds the size. The
    # building rumble under 90 Hz is cut so the level goes to the audible air (band balance of the old bed).
    # Replaced the CC-BY 341512 mall tone on 2026-10-22.
    slow = .84
    big = prepared(406508, "highpass=f=30," + MAINS_50 + "," + varispeed(slow) +
                   ",highpass=f=90,highpass=f=90,lowpass=f=6500")
    t2, spike2 = calmest(src(406508), 20 * slow + 3, avoid=((t, t + 24),))
    loop, _ = loop_from(big, (t2 + 1) / slow, 20.0, 1.5, power=True)
    emit_one("Ambience/amb_air_large_loop.wav", level_rms(loop, -30), ref(406508, t2 + 1) + " x0.84 speed",
             "large empty interior air from the hallway tone, slowed 0.84x (window spike %.1f dB)" % spike2)


def build_glass_keys():
    print("glass, keys")
    sk = prepared(376607, "highpass=f=90")
    trp_hi = prepared(575283, "highpass=f=900")
    emit("Window/win_crack_hit", [cut(sk, .07, .9, fout=.3), cut(sk, 4.09, .9, fout=.3), cut(trp_hi, 50.38, .2, fout=.08)],
         [ref(376607, .07), ref(376607, 4.09), ref(575283, 50.38)], "pane flexes and cracks")
    trp = prepared(575283, "highpass=f=60")
    t_sh = [40.18, 43.26, 50.38]
    emit("Window/win_shatter", [cut(trp, t, 1.6, fout=.45) for t in t_sh], [ref(575283, t) for t in t_sh],
         "pane gives way", peak=-1.0)
    keys = prepared(616835, "highpass=f=250")
    t_k = [.54, 1.94, 9.76, 25.49, 27.20]
    emit("Foley/plr_key_pickup", [cut(keys, t, .8, fout=.25) for t in t_k], [ref(616835, t) for t in t_k],
         "key ring lifted")


# ----------------------------------------------------------------- the phone
# 声音设计 2026-12-03, Documentation/research/phone_sound/10_research.md (P1-P10). Nothing in the library is a cordless handset,
# its cradle or its charger, and nothing new is downloaded without Red, so the plastic, the springs, the piezo and the
# transformer are built from their physics, as the alarm devices were; the cloth is 429080 (CC0) and the charging contacts
# carry 757195's real latch tick (CC0).
PHONE_MAINS = 60.01      # the room's mains: amb_hum_bed_loop's 120 Hz family measures 120.02 Hz
PHONE_HUM_CYCLES = 240   # 240 mains cycles = 191968 samples (3.9993 s): the charger loop's seam falls on a whole cycle
PHONE_CLOTH = "highpass=f=250,highpass=f=250,lowpass=f=7500"   # a hand-sized movement: no body rumble
# (Hz, gain, seconds to -60 dB). ABS damps fast and its high modes faster; knock() splits every mode in two.
HANDSET_SEAT = [(210, .3, .05), (320, .4, .06), (1150, 1.0, .09), (1730, .8, .07), (2480, .75, .05), (3350, .55, .04),
                (4600, .35, .03), (6100, .2, .02)]    # the handset's shell in the cradle's, the cradle on the carpet
PLUG_BODY = [(150, .4, .04), (620, 1.0, .05), (940, .8, .04), (1500, .6, .03), (2300, .4, .02), (3400, .25, .015)]
CRADLE_CARPET = [(260, 1.0, .06), (480, .7, .05), (900, .45, .035), (1500, .2, .02)]
SPRING = [(5200, 1.0, .03), (7900, .6, .02), (11300, .35, .012)]           # a charging contact's bronze leaf
KEY_SHELL = [(880, .5, .04), (1420, .8, .035), (1950, 1.0, .028), (2700, .7, .02), (3900, .4, .014), (5300, .15, .009)]
TILT_BALL = [(7200, 1.0, .008), (9800, .6, .006), (12500, .3, .004)]       # the tilt switch's ball meeting its can
POCKET = [(180, 1.0, .05), (320, .6, .04), (700, .2, .02)]                 # the handset settling against the body


def peak1(x):
    k = 1.0 / (max(abs(v) for v in x) or 1.0)
    return [v * k for v in x]


def pulse(seconds):
    """A half-sine contact force: 0.05-0.2 ms is metal or hard ABS, 0.5-1 ms a rubber dome, 2-3 ms carpet or cloth."""
    n = max(2, int(round(seconds * SR)))
    return [math.sin(math.pi * (i + .5) / n) for i in range(n)]


def knock(hits, modes, seconds, rnd, jitter=.012, pair=.35):
    """A small part struck by hits [(t, force, contact seconds)] through its modes [(Hz, gain, t60)], each moved +-jitter and
    split in two (a shell is never one clean mode), peak 1. A short contact reaches the high modes, a long one only the low."""
    n = int(seconds * SR)
    force = [0.0] * n
    for t, amp, dur in hits:
        i0 = int(t * SR)
        for i, v in enumerate(pulse(dur)):
            if i0 + i < n:
                force[i0 + i] += amp * v
    ms = []
    for f, g, t60 in modes:
        f *= 1 + rnd.uniform(-jitter, jitter)
        ms += [(f, g, t60), (f * rnd.uniform(1.025, 1.06), g * pair, t60 * .8)]
    return peak1(resonators(force, ms, seconds))


def rub(seconds, lo, hi, rnd, shape, grain=0.0):
    """Dry friction, peak 1: noise between lo and hi Hz under shape(u) (u 0..1); `grain` is the share of stick-slip grains."""
    n = int(seconds * SR)
    ah, al = math.exp(-TAU * hi / SR), math.exp(-TAU * lo / SR)
    l1 = l2 = h = 0.0
    out = []
    for i in range(n):
        v = rnd.uniform(-1, 1) * (4.0 if rnd.random() < grain else 1.0)
        l1 = (1 - ah) * v + ah * l1
        l2 = (1 - ah) * l1 + ah * l2
        h = (1 - al) * l2 + al * h
        out.append((l2 - h) * shape(i / n))
    return peak1(out)


def contacts(rnd, tick, leaves=2):
    """The charging contacts meeting or leaving the handset: each leaf's own ring and the real latch tick (757195 +5 st)."""
    layers = [(cut(tick, .03, .012, pre=.001, fin=.0005, fout=.006), 0, -5)]
    for k in range(leaves):
        layers.append((knock([(0, 1, .00006)], SPRING, .05, rnd), k * rnd.uniform(.0015, .004), -2.0 * k))
    return peak1(mix(*layers))


def phone_beep():
    """P1, the phone's only tone: a piezo disc driven by a square at 2048 Hz (32.768 kHz / 16), so odd partials and a weak 2nd
    from the drive's asymmetry; on in 2 ms; the weak pack sags 1.5 dB across 0.22 s; then the drive stops and the disc rings
    out at its own mode (2.9 kHz), gone in about 6 ms. The crystal holds the pitch: nothing in it moves."""
    out = []
    for i in range(int(.236 * SR)):
        t = i / SR
        ph = TAU * 2048.0 * t
        if t < .22:
            env, ring = min(1.0, t / .002) * 10 ** (-1.5 * t / .22 / 20), 0.0
        else:
            env = 10 ** (-1.5 / 20) * math.exp(-(t - .22) / .0012)
            ring = .1 * math.exp(-(t - .22) / .002) * math.sin(TAU * 2900.0 * (t - .22))
        out.append(env * (math.sin(ph) + .05 * math.sin(2 * ph + .4) + .26 * math.sin(3 * ph) + .09 * math.sin(5 * ph)
                          + .035 * math.sin(7 * ph)) + ring)
    return out


def phone_hum(rnd):
    """P3, the charger's transformer under load, every partial a multiple of the room's mains so it never beats against the
    room's hum (the Tension cue): magnetostriction on the 120 Hz family, the half-wave rectifier's DC bias adding 60 Hz and its
    odd multiples, and loose laminations slapping at each flux peak, the biased half harder (the buzz, through the plates'
    modes). Built over two loops and the second kept, so the plates' ring crosses the seam as it does everywhere else."""
    n = int(round(PHONE_HUM_CYCLES * SR / PHONE_MAINS))
    w = TAU * PHONE_MAINS / SR
    partials = [(1, .12), (2, .55), (3, .18), (4, 1.0), (5, .1), (6, .62), (7, .05), (8, .42), (10, .24), (12, .17),
                (14, .09), (16, .07), (18, .04), (20, .03)]
    lines = [(k * w, a, rnd.uniform(0, TAU)) for k, a in partials]
    tone = [sum(a * math.sin(wk * i + p) for wk, a, p in lines) for i in range(n)]
    halves = 2 * PHONE_HUM_CYCLES
    amp = [(1.0 if h % 2 == 0 else .72) * (1 + rnd.uniform(-.15, .15)) for h in range(halves)]
    force = [0.0] * (2 * n + 16)
    for h in range(2 * halves):
        i0 = int(round(h * n / halves))
        for i, v in enumerate(pulse(.00015)):
            force[i0 + i] += amp[h % halves] * v
    plates = [(1250, .5, .02), (1850, 1.0, .016), (2600, .75, .012), (3900, .35, .008), (5200, .15, .005)]
    buzz = resonators(force, plates, len(force) / SR)[n:2 * n]
    kb = 10 ** (-5 / 20) * math.sqrt(sum(v * v for v in tone) / sum(v * v for v in buzz))
    return [a + kb * b for a, b in zip(tone, buzz)]


def phone_dock(rnd, tick):
    """P2: the plug's blades spread the receptacle's springs and its body meets the faceplate (t 0), the cradle is set on the
    carpet (0.2 s), the handset is dropped in (0.42 s): a hard ABS seat with the two charging contacts' give and a settle.
    The seat is the loud part: the click the Relay hears at 3 m."""
    slide = rub(.045 * rnd.uniform(.85, 1.15), 2500, 9000, rnd, lambda u: u ** 1.5, grain=.03)
    t_body = len(slide) / SR
    plug = knock([(0, 1, .00025)], PLUG_BODY, .12, rnd)
    cradle = knock([(0, 1, .002), (.014, .2, .003)], CRADLE_CARPET, .15, rnd)
    t_seat = .42 + rnd.uniform(-.025, .025)
    seat = knock([(0, 1, .00015), (rnd.uniform(.026, .04), rnd.uniform(.25, .4), .0002)], HANDSET_SEAT, .22, rnd)
    return mix((slide, 0, -20), (plug, t_body, -9), (cradle, .2 + rnd.uniform(-.02, .02), -11), (seat, t_seat, 0),
               (contacts(rnd, tick), t_seat + .002, -12))


def phone_unplug(rnd, tick):
    """P7, soft: the handset lifted out (the contacts let go, the shell slides past the cradle's lip), then the plug drawn
    (its blades slide out of the springs and leave them with a snick, the body knocking the faceplate's edge)."""
    lift = mix((contacts(rnd, tick), 0, 0), (rub(.05, 1000, 5000, rnd, lambda u: (1 - u) ** 2), .003, -12))
    t_pull = .2 + rnd.uniform(-.02, .03)
    slide = rub(.04 * rnd.uniform(.85, 1.15), 2500, 9000, rnd, lambda u: 1 - .6 * u ** 3, grain=.04)
    t_out = t_pull + len(slide) / SR
    return mix((lift, 0, -6), (slide, t_pull, -12), (contacts(rnd, tick, 1), t_out, -4),
               (knock([(0, 1, .0004)], PLUG_BODY, .08, rnd), t_out + .008, -14))


def phone_key(rnd, scale=1.0, contact=.0006, release_db=-8.5):
    """P5, a rubber-dome key: the dome buckles (a short snap) and the cap bottoms on the board, the handset's shell answering;
    the dome springs back on release. Soft and mechanical, never a beep. scale < 1 is a bigger key."""
    press = knock([(0, 1, contact * rnd.uniform(.85, 1.15))], [(f * scale, g, t) for f, g, t in KEY_SHELL], .08, rnd)
    snap = rub(.0012, 3000, 12000, rnd, lambda u: 1 - u)
    release = knock([(0, 1, .0004)], [(f * scale * 1.03, g, t * .8) for f, g, t in KEY_SHELL], .06, rnd)
    return mix((press, 0, 0), (snap, 0, -14), (release, rnd.uniform(.085, .12), release_db + rnd.uniform(-1.5, 1.5)))


def phone_raise(cloth, t, rnd):
    """P4: the handset drawn from the jacket (RaiseSeconds 0.35) and the tilt switch's ball rolling over as the screen wakes
    at 0.25 s (ReadableLift 0.72 of the raise; 97 §1.5)."""
    draw = peak1(cut(cloth, t, .36, pre=.03, fin=.02, fout=.12))
    return mix((draw, 0, 0), (knock([(0, 1, .00005)], TILT_BALL, .02, rnd), .25 + rnd.uniform(-.01, .01), -15))


def phone_lower(cloth, t, rnd):
    """P4: the ball rolls back as the handset tips (t 0), a quicker stow (LowerDrawSeconds 0.15), the handset settling."""
    stow = peak1(cut(cloth, t, .22, pre=.02, fin=.01, fout=.09))
    return mix((knock([(0, 1, .00005)], TILT_BALL, .02, rnd), 0, -15), (stow, .02, 0),
               (knock([(0, 1, .003)], POCKET, .1, rnd), .19 + rnd.uniform(-.015, .015), -15))


def build_phone():
    """The in-game phone's sounds (交互设计's FrontRoomsPhone; brief of 2026-12-03 in briefs/sound.md). The Relay hears three
    (关卡设计 posts them): the cradle's click, the charger's hum, the low-battery tone; the rest are the player's alone."""
    import random
    print("phone")
    tick = prepared(757195, varispeed(st(5)) + ",highpass=f=2500,lowpass=f=12000")
    cloth = prepared(429080, PHONE_CLOTH)
    rnd = random.Random(2048)
    contact_ref = ref(757195, .04) + " +5 st"
    emit_one("Phone/phone_lowbatt_beep.wav", level_rms(phone_beep(), -16.0), "synthesized: a piezo disc on 2048 Hz",
             "the low-battery tone: 0.22 s, the phone's only tone")
    emit_one("Phone/phone_charger_hum_loop.wav", level_rms(phone_hum(rnd), -26.0),
             "synthesized: %d cycles of %.2f Hz mains" % (PHONE_HUM_CYCLES, PHONE_MAINS),
             "the charger's transformer under load; every partial a multiple of the room's mains, so it never beats")
    emit("Phone/phone_dock", [phone_dock(rnd, tick) for _ in range(3)], ["synthesized + " + contact_ref] * 3,
         "plug in, cradle on the carpet, the handset dropped in (seat at 0.42 s)", tight=False)
    emit("Phone/phone_unplug", [phone_unplug(rnd, tick) for _ in range(3)], ["synthesized + " + contact_ref] * 3,
         "the handset lifted out, the plug drawn (0.2 s); soft", tight=False)
    t_up, t_down = (3.87, 28.89, 14.26), (23.45, 41.95, 30.20)
    emit("Phone/phone_raise", [phone_raise(cloth, t, rnd) for t in t_up],
         ["%s + a synthesized tilt-switch tick" % ref(429080, t) for t in t_up], "drawn from the jacket, the screen wakes",
         tight=False)
    emit("Phone/phone_lower", [phone_lower(cloth, t, rnd) for t in t_down],
         ["%s + a synthesized tilt-switch tick" % ref(429080, t) for t in t_down], "put away", tight=False)
    emit("Phone/phone_key", [phone_key(rnd) for _ in range(5)], ["synthesized: a rubber-dome key"] * 5,
         "a key: the screen changes")
    t_read = (16.37, 33.03)
    emit("Phone/phone_read_open",
         [mix((phone_key(rnd, .95, .00045, -9.0), 0, 0), (peak1(cut(cloth, t, .18, pre=.02, fin=.02, fout=.08)), .07, -17))
          for t in t_read], ["synthesized key + %s" % ref(429080, t) for t in t_read],
         "READ pressed firmly, the hand settling to read", tight=False)
    emit("Phone/phone_read_close", [phone_key(rnd, 1.02, .0007, -10.0) for _ in range(2)],
         ["synthesized: a rubber-dome key"] * 2, "the reader closed: a lighter key")


# ----------------------------------------------------------------- Red's 12-18 round (声音设计; A + B chosen 2026-12-19)
# Modes for the round's new sounds (Hz, gain, seconds to -60 dB). A heavy foot on a raised floor's joists: the weight a laptop
# or a phone can play, between the sub thump they lose and the step's click.
FLOOR_JOIST = [(150, 1.0, .14), (205, .85, .12), (265, .7, .10), (335, .55, .08), (410, .4, .06), (470, .3, .05)]
# A fluorescent fixture's sheet-steel body and lens frame, rung by a starving arc's re-strikes.
FIXTURE_BODY = [(820, .6, .02), (1480, 1.0, .016), (2550, .8, .012), (4100, .45, .008), (6200, .2, .005)]
# The supply closet (游戏视觉's FrontRoomsHideCloset): a 0.70 x 1.95 m hollow steel leaf, its louvre's thin slats, the stud
# walls in office finish, a 1990 steel desk's modesty panel, a knee on carpet.
STEEL_LEAF = [(118, .5, .25), (176, .8, .22), (247, .9, .18), (331, 1.0, .15), (455, .7, .12), (640, .5, .09), (910, .35, .07),
              (1380, .25, .05), (2100, .15, .03)]
LOUVRE = [(1850, 1.0, .05), (2330, .8, .04), (2960, .7, .035), (3700, .5, .03), (4650, .35, .02)]
GYPSUM = [(95, 1.0, .05), (160, .7, .04), (240, .45, .03), (390, .2, .02)]
STEEL_PANEL = [(180, .5, .12), (310, .9, .10), (520, 1.0, .08), (780, .7, .06), (1150, .5, .045), (1700, .3, .03), (2500, .15, .02)]
CARPET_KNEE = [(85, 1.0, .08), (140, .7, .06), (230, .4, .04)]
HIDE_CLOTH = "highpass=f=150,lowpass=f=7000"      # a whole body moving in a small space
RELAY_CLOTH = "highpass=f=90,lowpass=f=5000"      # a bigger body, duller


def build_relay_weight():
    """The Relay's steps with weight a laptop or a phone can play (Red 12-18: "steps 的声音它应该更重更 heavy"; A + B,
    2026-12-19). Each grade-C take (rly_step_heavy_*) keeps everything and gains a floor's answer at 150-470 Hz (a heavy foot
    on a raised floor's joists, as damped resonators) and its own weight under 150 Hz turned into harmonics a small speaker
    plays (soft-clipped, 180-600 Hz), as the heart loops carry theirs. New names: the FMOD builder never re-imports a path."""
    import random
    print("relay, weight")
    rnd = random.Random(1218)
    over_chain = ("lowpass=f=150,lowpass=f=150,volume=20dB,asoftclip=type=tanh,highpass=f=180,highpass=f=180,"
                  "lowpass=f=600,lowpass=f=600")
    for gait, count, decay, thump_db, over_db in (("walk", 10, 1.0, -3.5, -4.5), ("drag", 4, 1.0, -4.5, -5.5),
                                                   ("run", 8, .7, -3.5, -5.0)):
        items, sources = [], []
        for i in range(count):
            rel = "Relay/rly_step_heavy_%s_body_%02d.wav" % (gait, i + 1)
            path = os.path.join(LIB, rel)
            body = decode(path)
            over = decode(path, filters=over_chain)
            hits = [(0, 1.0, rnd.uniform(.006, .008)), (rnd.uniform(.012, .022), rnd.uniform(.25, .4), .009)]
            thump = knock(hits, FLOOR_JOIST, .6 * decay, rnd, jitter=.03)
            items.append(mix((body, 0, 0), (peak1(over), 0, over_db), (thump, .006, thump_db)))
            sources.append("%s + synthesized joists + its own sub as harmonics" % MANIFEST[rel]["source"])
        emit("Relay/rly_step_weight_%s_body" % gait, items, sources,
             "a Relay step with the floor's answer and its weight where small speakers play it", tight=False)


def build_relay_hit():
    """The Relay's steps with the foot's landing first (Red 2026-12-20: 「hunter的脚步声没有完全对上它的实际脚步动画」): seven of the
    weight takes had their loudest moment 35 to 120 ms after the start (a second landing, the building's answer), so the step was
    heard late or doubled against the boot. Each take keeps everything, but what comes after its first 25 ms is held at least 1.5 dB
    under the landing (a gain glide from 25 to 45 ms); takes that were right stay as they were. New names: the builder never
    re-imports a path."""
    print("relay, landing first")
    for gait, count in (("walk", 10), ("drag", 4), ("run", 8)):
        items, sources = [], []
        for i in range(count):
            rel = "Relay/rly_step_weight_%s_body_%02d.wav" % (gait, i + 1)
            x = list(decode(os.path.join(LIB, rel)))
            w = int(.005 * SR)
            sq = [0.0]
            for v in x:
                sq.append(sq[-1] + v * v)
            loud = [math.sqrt((sq[min(len(x), k + w)] - sq[k]) / w) for k in range(0, len(x), int(.001 * SR))]
            first = max(loud[:25] or [1e-9])
            late = max(loud[25:] or [0.0])
            over = 20 * math.log10(max(late, 1e-9) / first) + 1.5
            if over > 0:
                k = 10 ** (-over / 20)
                a, b = int(.025 * SR), int(.045 * SR)
                for n in range(a, len(x)):
                    g = 1 + (k - 1) * min(1.0, (n - a) / (b - a))
                    x[n] *= g
            items.append(x)
            sources.append(MANIFEST[rel]["source"] + ("; after 25 ms %.1f dB down" % over if over > 0 else ""))
        emit("Relay/rly_step_hit_%s_body" % gait, items, sources, "a Relay step, its landing the loudest moment", level=False, tight=False)


def ballast_starve(rnd):
    """A starved ballast: the tube's arc re-striking unevenly each half cycle of the room's 60.01 Hz mains (some half cycles
    barely), a rasp through the fixture's body, the arc's hiss while it conducts, the mains family under it, and the slow
    uneven wobble the lamps show (游戏视觉 12-18 2.1). 240 whole mains cycles, built over two loops and the second kept, so it
    loops without a seam. Every partial sits on the mains: against the room's hum sagging 150 cents (M6) it beats."""
    n = round(PHONE_HUM_CYCLES * SR / PHONE_MAINS)
    secs = n / SR
    halves = 2 * PHONE_HUM_CYCLES
    amps = []
    for k in range(halves):
        a = (1.0 if k % 2 == 0 else .78) * rnd.uniform(.7, 1.15)
        if rnd.random() < .06:
            a *= .12
        amps.append(a)
    force = [0.0] * (2 * n)
    gate = [0.0] * (2 * n)
    p = pulse(.0004)
    for rep in range(2):
        for k in range(halves):
            i0 = rep * n + int(round(k * n / halves))
            for j, v in enumerate(p):
                if i0 + j < 2 * n:
                    force[i0 + j] += amps[k] * v
            w = int(.6 * n / halves)
            for j in range(w):
                if i0 + j < 2 * n:
                    gate[i0 + j] = amps[k] * math.sin(math.pi * j / w)
    rasp = resonators(force, FIXTURE_BODY, 2 * n / SR)[n:2 * n]
    noise, lp, hp = [], 0.0, 0.0
    a_lp, a_hp = math.exp(-TAU * 8000 / SR), math.exp(-TAU * 3000 / SR)
    for i in range(2 * n):
        v = rnd.uniform(-1, 1)
        lp = (1 - a_lp) * v + a_lp * lp
        hp = (1 - a_hp) * lp + a_hp * hp
        noise.append((lp - hp) * gate[i])
    hiss = noise[n:2 * n]
    fam = [(2, .5), (4, .25), (6, .35), (8, .15), (10, .12), (12, .08), (1, .1), (3, .12), (5, .08)]
    phases = [rnd.uniform(0, TAU) for _ in fam]
    tone = [sum(g * math.sin(TAU * k * PHONE_MAINS * i / SR + ph) for (k, g), ph in zip(fam, phases)) for i in range(n)]
    f1, f2 = 2.0 / secs, 3.0 / secs
    q1, q2 = rnd.uniform(0, TAU), rnd.uniform(0, TAU)
    wob = [1 + .06 * math.sin(TAU * f1 * i / SR + q1) + .04 * math.sin(TAU * f2 * i / SR + q2) for i in range(n)]
    x = mix((peak1(rasp), 0, 0), (peak1(tone), 0, -6), (peak1(hiss), 0, -18))
    return [v * w for v, w in zip(x[:n], wob)]


def chatter(rnd, seconds=.12, hits=5):
    """The louvre's slats buzzing once after a knock: a few small impacts a few ms apart, dying."""
    hs = []
    t, a = 0.0, 1.0
    for _ in range(hits):
        hs.append((t, a, .0002))
        t += rnd.uniform(.004, .011)
        a *= rnd.uniform(.45, .7)
    return knock(hs, LOUVRE, seconds, rnd, jitter=.02)


def build_hide():
    """Hiding (交互设计's hide events; 游戏视觉's steel supply closet; 教程设计's 12-18 ask for the floor-1 lesson): the
    closet's latch going in, its knob and the latch letting go coming out, the Relay yanking the leaf to its stop, the body
    settling, a knee on a steel desk's modesty panel, the Relay crouching to look under a desk. Real latch, knob and steel-door
    contacts from the library (843829, 218324, 757195, 637477) and 429080's cloth, with synthesized steel, louvre and walls."""
    import random
    print("hide")
    rnd = random.Random(1219)
    lib = lambda rel: decode(os.path.join(LIB, rel))
    latch = [decode(os.path.join(LIB, "Door/door_latch_soft_%02d.wav" % k), filters="highpass=f=600,highpass=f=600") for k in (1, 2)]
    latch += [decode(os.path.join(LIB, "Door/door_latch_norm_b_%02d.wav" % k), filters="highpass=f=600,highpass=f=600") for k in (2, 5)]
    shut = [decode(os.path.join(LIB, "Door/door_exitshut_%02d.wav" % k), filters="highpass=f=200," + varispeed(st(4)))
            for k in (2, 4, 6, 8)]
    unl = [decode(os.path.join(LIB, "Door/door_unlatch_bolt_%02d.wav" % k), filters="highpass=f=600") for k in (1, 3, 5)]
    hard = [lib("Door/door_unlatch_bolt_b_%02d.wav" % k) for k in (1, 2, 3)]
    knob = [decode(os.path.join(LIB, "Lock/lock_knob_turn_b_%02d.wav" % k), filters="highpass=f=300") for k in (1, 3, 5)]
    cloth = prepared(429080, HIDE_CLOTH)
    big = prepared(429080, RELAY_CLOTH)

    def leaf(force, seconds=.7):
        return knock([(0, 1, force)], STEEL_LEAF, seconds, rnd, jitter=.02)

    items = []
    for k in range(4):
        items.append(mix((peak1(latch[k]), 0, 0), (leaf(.0005), .002, -9), (chatter(rnd), .004, -15),
                         (peak1(cut(shut[k], .0, .22, pre=0, fin=.002, fout=.12)), 0, -13)))
    emit("Foley/Hide/hide_closet_shut", items, ["843829 / 342873 latch, -600 Hz + 637477 +4 st + synthesized leaf and louvre"] * 4,
         "the closet's steel leaf pulled to, its latch into the strike, the louvre buzzing once", tight=False)
    emit("Foley/Hide/hide_closet_knob", [peak1(cut(x, 0, .3, pre=0, fin=.002, fout=.1)) for x in knob],
         ["218324 (lock_knob_turn_b), -300 Hz"] * 3, "the closet's knob turned from inside", tight=False)
    items = []
    for k in range(3):
        items.append(mix((peak1(unl[k]), 0, 0), (leaf(.001, .5), .004, -13), (chatter(rnd, .08, 3), .006, -19)))
    emit("Foley/Hide/hide_closet_unlatch", items, ["843829 (door_unlatch_bolt), -600 Hz + synthesized leaf and louvre"] * 3,
         "the closet's latch letting go as the leaf leaves the frame", tight=False)
    items = []
    for k in range(3):
        stop = rnd.uniform(.18, .22)
        items.append(mix((peak1(hard[k]), 0, 0), (leaf(.0003, .9), stop, 0), (chatter(rnd, .16, 7), stop + .002, -5),
                         (peak1(cut(shut[k], .0, .3, pre=0, fin=.002, fout=.15)), stop, -6)))
    emit("Relay/rly_hide_yank", items, ["757195 (door_unlatch_bolt_b) + 637477 +4 st + synthesized leaf and louvre"] * 3,
         "the Relay yanks the closet's leaf open to its stop", tight=False)
    t_body = (3.87, 14.26, 28.89, 41.95)
    items = []
    for t in t_body:
        wall = knock([(0, 1, .012)], GYPSUM, .25, rnd, jitter=.04)
        paper = rub(.18, 1200, 6000, rnd, lambda u: math.sin(math.pi * u) ** 2, grain=.04)
        items.append(mix((peak1(cut(cloth, t, .55, pre=.02, fin=.03, fout=.2)), 0, 0), (wall, .18, -8), (paper, .30, -16)))
    emit("Foley/Hide/hide_settle", items, ["%s + synthesized wall and paper" % ref(429080, t) for t in t_body],
         "the body settling in the closet: cloth, a shoulder on the wall, the cartons' paper above", tight=False)
    items = []
    for t in (16.37, 33.03, 23.45):
        panel = knock([(0, 1, .0025)], STEEL_PANEL, .45, rnd, jitter=.03)
        items.append(mix((peak1(cut(cloth, t, .45, pre=.02, fin=.03, fout=.18)), 0, -2), (panel, .12, 0)))
    emit("Foley/Hide/hide_desk_knock", items, ["%s + a synthesized steel modesty panel" % ref(429080, t) for t in (16.37, 33.03, 23.45)],
         "under a 1990 steel desk: a knee on its modesty panel, cloth", tight=False)
    items = []
    for t in (30.20, 41.95):
        knee = knock([(0, 1, .006)], CARPET_KNEE, .3, rnd, jitter=.05)
        items.append(mix((peak1(cut(big, t, .7, pre=.03, fin=.04, fout=.3)), 0, 0), (knee, .32, -3)))
    emit("Relay/rly_hide_crouch", items, ["%s, a bigger body + a synthesized knee on carpet" % ref(429080, t) for t in (30.20, 41.95)],
         "the Relay crouches to look under a desk", tight=False)


def build_round18():
    """Red's 12-18 round (声音设计, A + B): the Relay's weight, the starved ballast, hiding."""
    import random
    build_relay_weight()
    build_relay_hit()
    emit_one("Ambience/amb_ballast_starve_loop.wav", level_rms(ballast_starve(random.Random(1220)), -24.0),
             "synthesized: %d cycles of %.2f Hz mains" % (PHONE_HUM_CYCLES, PHONE_MAINS),
             "a starved ballast under a warning's first sag: uneven re-strikes, the fixture's rasp, a slow wobble")
    build_hide()


def round18_only():
    """Rebuild the 12-18 round's assets alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    for k in [k for k in MANIFEST if k.startswith(("Relay/rly_step_weight_", "Ambience/amb_ballast_starve", "Foley/Hide/",
                                                   "Relay/rly_hide_"))]:
        del MANIFEST[k]
        try:
            os.remove(os.path.join(LIB, k))
        except OSError:
            pass
    build_round18()
    write_manifest()
    print("rebuilt the 12-18 round;", len(MANIFEST), "assets in", LIB)


# ----------------------------------------------------------------- the steel wardrobe (声音设计, 2026-12-20)
# 游戏视觉's office closet is a 1990 steel two-door wardrobe now (H-A: 36 x 24 x 78 in, 0.76 mm sheet, three knuckle hinges, two
# wool coats and two bare wire hangers inside). A 0.42 x 1.84 m pan door with louvres, the cabinet's side sheet, a wire hanger.
WARDROBE_DOOR = [(131, .35, .16), (188, .6, .16), (262, .9, .14), (351, 1.0, .12), (474, .8, .10), (655, .55, .08), (902, .4, .06),
                 (1290, .28, .045), (1880, .16, .03)]
WARDROBE_SIDE = [(74, .4, .22), (109, .8, .2), (153, 1.0, .18), (214, .8, .15), (305, .5, .12), (432, .3, .08)]
WIRE_HANGER = [(1240, .5, .09), (2180, 1.0, .12), (3350, .8, .10), (4870, .55, .07), (6900, .3, .04)]
COAT_WOOL = "highpass=f=120,lowpass=f=3800"       # a heavy coat: the cloth without its crisp top
HINGE_UP = 4                                      # semitones: 616 is a full-height metal door, this leaf a third of its weight
HINGE_FAST = ((5.26, .85), (51.35, .74), (37.06, .68), (34.73, .65))       # seconds in 616: single dry creaks, one a swing
HINGE_SLOW = ((68.66, 1.33), (71.94, 1.36), (56.93, 1.34))                 # longer and softer, for Reduce Motion's slow swing


def hinge(raw, t, length, seconds, rnd):
    """One swing of the wardrobe's door: 616's creak, pitched up to a thin door, ringing that door's own sheet a little. It comes
    and goes with the swing (an eased turn is fastest in its middle) and stops with it, dry."""
    up = st(HINGE_UP)
    x = cut(raw, t / up, min(length / up, seconds), pre=.01, fin=.035, fout=.11)
    n = len(x)
    x = peak1([v * (.35 + .65 * math.sin(math.pi * min(1.0, (i + .5) / n)) ** .8) for i, v in enumerate(x)])
    modes = [(f * (1 + rnd.uniform(-.02, .02)), g, t60) for f, g, t60 in WARDROBE_DOOR]
    sheet = peak1(resonators(x, modes, n / SR + .12))
    return mix((x, 0, 0), (cut(sheet, 0, n / SR + .12, pre=0, fin=.002, fout=.09), 0, -13))


def build_wardrobe():
    """The office wardrobe's own sounds: its door creaking further open by itself (the first floor's nudge, once; a slower,
    softer set for Reduce Motion), and the body settling inside it: wool coats, two wire hangers ticking on the rod, a shoulder
    on the cabinet's thin side. New names: the FMOD builder never re-imports a path."""
    import random
    print("wardrobe")
    rnd = random.Random(1220)
    raw = prepared(bsb(616), "highpass=f=380,highpass=f=380," + varispeed(st(HINGE_UP)))
    for name, picks, secs, note in (
            ("hide_wardrobe_creak", HINGE_FAST, .62, "the wardrobe's steel door easing further open by itself, 10 degrees in 0.6 s"),
            ("hide_wardrobe_creak_slow", HINGE_SLOW, 1.02, "the same with Reduce Motion: 5 degrees in 1 s, softer")):
        emit("Foley/Hide/" + name, [hinge(raw, t, d, secs, rnd) for t, d in picks],
             ["BigSoundBank 616@%.2fs, +%d st + synthesized door sheet" % (t, HINGE_UP) for t, d in picks], note, tight=False)
    cloth = prepared(429080, HIDE_CLOTH)
    wool = prepared(429080, COAT_WOOL)
    items, sources = [], []
    for t, t2 in ((3.87, 30.20), (14.26, 41.95), (28.89, 16.37), (41.95, 33.03)):
        at, hits = rnd.uniform(.08, .12), []
        for k in range(rnd.choice((4, 5))):
            hits.append((at, .8 ** k * rnd.uniform(.6, 1), rnd.uniform(.0002, .0004)))
            at += rnd.uniform(.05, .13)
        ticks = knock(hits, WIRE_HANGER, .75, rnd, jitter=.03)
        side = knock([(0, 1, .011)], WARDROBE_SIDE, .4, rnd, jitter=.03)
        items.append(mix((peak1(cut(cloth, t, .55, pre=.02, fin=.03, fout=.2)), 0, 0),
                         (peak1(cut(wool, t2, .6, pre=.02, fin=.06, fout=.25)), .09, -4), (side, .17, -9), (ticks, .02, -17)))
        sources.append("%s + %s as wool + synthesized hangers and cabinet side" % (ref(429080, t), ref(429080, t2)))
    emit("Foley/Hide/hide_wardrobe_settle", items, sources,
         "the body settling in the wardrobe: the coats, two wire hangers on the rod, a shoulder on its side", tight=False)


def wardrobe_only():
    """Rebuild the wardrobe's assets alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    for k in [k for k in MANIFEST if k.startswith("Foley/Hide/hide_wardrobe_")]:
        del MANIFEST[k]
        try:
            os.remove(os.path.join(LIB, k))
        except OSError:
            pass
    build_wardrobe()
    write_manifest()
    print("rebuilt the wardrobe;", len(MANIFEST), "assets in", LIB)


# ----------------------------------------------------------------- Red's mix of 2026-12-19 22:52 (the gap round's picks)
def rounded(x):
    """As the mixer page played them: single spikes rounded 11.6 dB above the loudest 0.1 s, so a hit keeps its body at its level."""
    w, acc, sq = int(.1 * SR), 0.0, [0.0]
    for v in x:
        acc += v * v
        sq.append(acc)
    r = math.sqrt(max((sq[min(len(sq) - 1, i + w)] - sq[i]) / w for i in range(0, max(1, len(sq) - w), 240)))
    r = max(r, max(abs(v) for v in x) / 9)
    return [3.8 * r * math.tanh(v / r / 3.8) for v in x]


# asset: source, chain, [(second, length, semitones)], fade out, what it is. The seconds are the moments Red heard in the mixer
# (red_mix/windows.py); the semitones make takes out of a source that has only one.
GAP_PICKS = [
    ("Door/door_blow_splinter", 723974, "highpass=f=40", [(.05, .72, 0), (.05, .76, -2), (.05, .74, -1), (.05, .7, 1.5)], .12,
     "a wooden door splitting under one blow"),
    ("Door/door_break_kick", 452609, "highpass=f=35", [(.04, .9, 0), (2.17, .9, 0), (.04, .95, -1.5), (2.17, .95, -1.5)], .16,
     "the door kicked in: the heavy one"),
    ("Door/door_break_loose", 438439, "highpass=f=70", [(.08, 1.5, 0), (7.48, 1.55, 0), (5.94, 1.5, 0)], .4,
     "loose hardware rattling after the break"),
    ("Relay/rly_hide_bend", 556714, "highpass=f=40", [(1.02, 1.4, 0), (.36, 1.4, 0), (2.10, 1.2, -1)], .4,
     "the steel closet's door bending as it is yanked"),
    ("Relay/rly_ceiling_rattle", 852144, "highpass=f=150", [(14.87, 1.0, 0), (19.61, 1.05, 0), (22.64, .9, 0)], .25,
     "its load scraping the ceiling grid"),
    ("Relay/rly_door_squeeze", 683717, "highpass=f=60", [(36.66, 1.7, 0), (35.25, 1.45, 0), (40.07, 1.95, 0)], .35,
     "a door frame taking its weight as it forces through"),
    ("Relay/rly_door_lean", 698824, "highpass=f=60", [(11.38, 1.2, 0), (9.64, 1.7, 0), (44.51, 1.75, 0), (47.82, 1.9, 0)], .35,
     "wood creaking under its hand as it listens at a shut door"),
    ("Subjective/sbj_caught_grab", 669670, "highpass=f=40", [(.935, 1.9, 0), (.935, 2.0, -1)], .6,
     "the catch: a hand taking the coat, the cloth after it"),
    ("Subjective/sbj_caught_contactor", 524908, "highpass=f=28", [(1.035, .7, 0), (1.035, .75, -1.5), (1.035, .68, 1)], .2,
     "the catch: a 75 hp starter slamming in, felt more than heard"),
    ("Screen/scr_terminal_switch", "bsb321", "highpass=f=100", [(.22, .24, 0), (.77, .24, 0), (1.24, .24, 0), (1.74, .24, 0), (2.33, .24, 0)], .08,
     "the office terminal's power switch"),
    ("Screen/scr_terminal_tube", 616850, "highpass=f=35", [(.28, 1.45, 0), (.28, 1.5, -.7)], .5,
     "the office terminal's tube coming on"),
    ("Screen/scr_terminal_disk", "bsb1396", "highpass=f=90", [(4.60, 3.45, 0)], .25,
     "the office terminal's disk seeking as DOS loads"),
    ("Chair/chair_casters", 511838, "highpass=f=90", [(.64, .85, 0), (1.15, .8, 0), (.22, .8, 0), (8.61, .85, 0), (8.14, .8, 0)], .2,
     "an office chair's casters swivelling as it starts to move"),
    ("Chair/chair_bump", 702165, "highpass=f=45", [(2.62, .85, 0), (6.23, .7, 0), (7.00, .95, 0), (11.18, .6, 0)], .2,
     "an office chair running into something"),
    ("Chair/chair_bump_steel", 559681, "highpass=f=60", [(8.01, .45, 0), (10.01, .45, 0), (12.01, .45, 0)], .15,
     "the steel desk answering a bump, or a knee"),
    ("Relay/rly_chair_shove", 702165, "highpass=f=40", [(6.23, .75, -3), (7.00, 1.0, -3), (2.62, .9, -2.5)], .25,
     "its boot sweeping a chair out of the way"),
    ("Relay/rly_pull_drag", 507473, "highpass=f=45", [(1.19, .85, 0), (1.19, .9, -1.5), (1.19, .8, 1)], .25,
     "the player dragged out: a body over carpet"),
]


def build_gap_picks():
    """The sounds of Red's mixer page (12-19 22:52), cut where Red heard them."""
    print("Red's mix")
    for name, sid, chain, cuts, fout, note in GAP_PICKS:
        path = bsb(int(sid[3:])) if isinstance(sid, str) else sid
        items, sources = [], []
        for t, length, semis in cuts:
            x = list(prepared(path, chain)) if not semis else list(prepared(path, chain + "," + varispeed(st(semis))))
            k = st(semis)
            items.append(rounded(cut(x, t / k, length, pre=.012, fin=.005, fout=fout)))
            sources.append(("BigSoundBank " + sid[3:] if isinstance(sid, str) else str(sid)) + "@%.2fs" % t + (", %+g st" % semis if semis else ""))
        emit(name, items, sources, note, tight=False)
    y, corr = loop_from(prepared(453445, "highpass=f=40"), 5.0, 8.0, .6, f0=60, power=False)
    emit_one("Relay/rly_hum_coil_loop.wav", level_rms(y, -20.0), "453445@5.00s, 8 s loop on its 60 Hz period",
             "the Relay's low hum: a transformer in a large room")
    y, corr = loop_from(prepared(419518, "highpass=f=60"), 1.4, 4.0, .6, power=True)
    emit_one("Chair/chair_roll_loop.wav", level_rms(y, -20.0), "419518@1.40s, 4 s loop", "an office chair rolling on carpet")


def gap_picks_only():
    """Rebuild Red's mix alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    names = [g[0] + "_" for g in GAP_PICKS] + ["Relay/rly_hum_coil_loop", "Chair/chair_roll_loop"]
    for k in [k for k in MANIFEST if any(k.startswith(n) for n in names)]:
        del MANIFEST[k]
        try:
            os.remove(os.path.join(LIB, k))
        except OSError:
            pass
    build_gap_picks()
    write_manifest()
    print("rebuilt Red's mix;", len(MANIFEST), "assets in", LIB)


# ----------------------------------------------------------------- the black and white round the Relay (Red 2026-12-20: flips)
# Every pixel of the look changes four times: it takes the place's own colours (an index card), red, green or blue (one ratchet at three
# rates), black or white (a small relay at two), then it is still (a soft tap). The single ticks: source, [(second, milliseconds)].
TURN_TICKS = {
    "paper": [
        (339015, [(0.722, 45), (1.183, 70), (1.223, 8), (1.521, 37), (1.862, 20), (1.937, 11), (2.142, 30), (2.221, 19),
               (2.332, 8), (2.54, 43), (4.094, 19), (4.741, 38), (5.738, 57), (7.095, 22), (7.236, 24), (7.277, 9), (8.449, 8),
               (8.673, 46)]),
        (319154, [(0.526, 49), (2.158, 44), (2.502, 64), (4.216, 71), (6.205, 34), (11.243, 25), (13.433, 69), (14.79, 22),
               (14.826, 46)]),
    ],
    "colour": [
        (854140, [(0.077, 25), (0.516, 23), (1.261, 24), (2.2, 24), (2.996, 23), (3.649, 36), (4.06, 15), (5.001, 40),
               (5.524, 28), (6.109, 16), (6.478, 23), (6.891, 18), (7.255, 9), (8.264, 15), (8.757, 10), (9.092, 8),
               (9.588, 10), (9.903, 12), (11.08, 9), (11.616, 71), (11.846, 14), (12.305, 9), (12.864, 9), (13.708, 10),
               (14.568, 16), (16.605, 23)]),
        (643563, [(0.736, 31), (1.693, 17), (2.583, 25), (3.346, 24), (3.544, 24), (3.645, 34), (3.741, 27), (3.842, 14),
               (3.92, 14), (4.04, 20), (4.18, 25), (5.209, 21)]),
    ],
    "contact": [
        (807384, [(3.452, 30), (6.502, 35), (8.145, 41), (9.126, 34), (10.598, 43), (13.195, 19), (14.181, 26), (16.001, 21),
               (17.094, 22), (17.898, 70), (19.053, 17), (78.9, 28), (86.792, 47), (99.725, 27), (106.429, 36), (110.515, 30)]),
        (174770, [(0.134, 13), (0.706, 13), (1.769, 12), (3.056, 71), (3.966, 43), (4.987, 13), (6.058, 27), (7.622, 12),
               (8.864, 13), (9.56, 14), (12.818, 48), (13.762, 13), (15.031, 13), (15.954, 16), (17.272, 14), (18.52, 17),
               (20.29, 28), (21.104, 13), (22.185, 59), (23.459, 13), (24.611, 57), (25.239, 11), (26.908, 63), (27.829, 14)]),
    ],
    "still": [
        (877301, [(0.087, 35), (0.261, 23), (0.373, 34), (0.491, 33), (0.85, 34), (0.982, 34), (1.166, 35), (1.26, 24),
               (1.45, 21), (1.739, 23), (1.809, 35), (1.924, 34), (2.302, 36), (2.387, 36), (2.46, 36), (2.557, 34),
               (2.671, 34), (2.973, 32), (3.127, 19), (3.276, 20)]),
    ],
}
# the high-pass (nothing under 300 Hz: the Relay's steps live there), the rates, the level against a card (dB)
TURN_STEPS = {"paper": (460, (.85, 1.0, 1.2), 0), "colour": (900, (.42, .53, .67), -5), "contact": (700, (.62, 1.05), 0),
              "still": (260, (.8, 1.0), -6)}


def varied(x, r):
    """x played r times as fast (linear interpolation; these are ticks of a few milliseconds)."""
    n = max(1, int((len(x) - 2) / r))
    out = [0.0] * n
    for i in range(n):
        p = i * r
        k = int(p)
        out[i] = x[k] + (x[k + 1] - x[k]) * (p - k)
    return out


def turn_kit(step):
    """The step's ticks, each with the same energy and no lone spike."""
    low = TURN_STEPS[step][0]
    out = []
    for sid, ticks in TURN_TICKS[step]:
        sig = prepared(sid, "highpass=f=%d" % low)
        for t, ms in ticks:
            s = [float(v) for v in sig[int(t * SR):int(t * SR) + int(ms * SR / 1000)]]
            m = len(s) // 3
            for i in range(min(24, len(s))):
                s[i] *= i / 24
            for i in range(m):
                s[-1 - i] *= (i / m) ** 2
            e = math.sqrt(sum(v * v for v in s) / (.005 * SR)) or 1.0
            out.append([.3 * math.tanh(v / e * .4) for v in s])
    return out


def turn_run(step, kit, rnd):
    """One row of pixels going over one after another: 6 to 14 ticks, 15 to 30 ms apart, strongest in its middle."""
    _, rates, level = TURN_STEPS[step]
    count, gap = rnd.randint(6, 14), rnd.uniform(.015, .030)
    one, r0 = rnd.choice(kit), rnd.choice(rates)
    layers = []
    for j in range(count):
        s = one if rnd.random() < .55 else rnd.choice(kit)
        r = (rates[j % len(rates)] if step == "contact" else r0) * rnd.uniform(.97, 1.03)
        layers.append((varied(s, r), gap * j * (1 + .06 * rnd.uniform(-1, 1)), level - 4 * abs(2 * j / (count - 1) - 1) + rnd.uniform(-2, 0)))
    return mix(*layers)


def write24_stereo(rel, left, right):
    path = os.path.join(LIB, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    buf = bytearray()
    for a, b in zip(left, right):
        for v in (a, b):
            buf += int(round(max(-1.0, min(1.0, v)) * 8388607)).to_bytes(3, "little", signed=True)
    with wave.open(path, "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(3)
        w.setframerate(SR)
        w.writeframes(bytes(buf))


def hall(x, t60=.55, low=1700):
    """What is left of a sound that comes down a carpeted corridor: hardly any direct sound, no highs (a small Schroeder room)."""
    n = len(x) + int(t60 * SR)
    src = list(x) + [0.0] * (n - len(x))
    a, y = math.exp(-TAU * low / SR), 0.0
    for i, v in enumerate(src):
        y = (1 - a) * v + a * y
        src[i] = y
    out = [0.0] * n
    for d in (.0297, .0371, .0411, .0437):
        k, g = int(d * SR), 10 ** (-3 * d / t60)
        buf = [0.0] * n
        for i in range(n):
            buf[i] = src[i] + (g * buf[i - k] if i >= k else 0.0)
            out[i] += buf[i] * .25
    for d in (.005, .0017):
        k, g = int(d * SR), .7
        buf = [0.0] * n
        for i in range(n):
            z = buf[i - k] if i >= k else 0.0
            buf[i] = out[i] + g * z
            out[i] = z - g * buf[i]
    return out


def build_turning():
    """The black and white's takes. Patches: about a square metre of one step, half a second, at the place where it happens. Glass: the same
    ticks close to the ear, for the ageing screen. All from one gain, so the four steps keep their places against each other."""
    print("the black and white round the Relay")
    kits = {s: turn_kit(s) for s in TURN_STEPS}
    rnd = random.Random(20261220)
    k = 10 ** (4.0 / 20)
    for step in TURN_STEPS:
        items = []
        for _ in range(8):
            runs = [turn_run(step, kits[step], rnd) for _ in range(4)]
            at = sorted(min(.34, max(0.0, rnd.gauss(.17, .09))) for _ in runs)
            x = mix(*[(r, t - at[0], rnd.uniform(-7, 0)) for r, t in zip(runs, at)])
            items.append([v * k for v in fade_out(x, .05)])
        emit("Relay/rly_turn_" + step, items, [" + ".join(str(s) for s, _ in TURN_TICKS[step])] * len(items),
             "the black and white spreading, one patch of wall: " + step, level=False, tight=False)
    # far off: all four steps at once, a whole stretch of corridor, with the room on it and no highs
    n = int(7 * SR)
    far = [0.0] * n
    for i in range(110):
        step = rnd.choice(("paper", "contact", "contact", "colour", "still"))
        r, j0, g = turn_run(step, kits[step], rnd), rnd.randrange(n), 10 ** (rnd.uniform(-10, 0) / 20)
        for i2, v in enumerate(r):
            far[(j0 + i2) % n] += v * g
    wet = hall(far + far[:int(1.2 * SR)])
    loop = [wet[i + int(.6 * SR)] for i in range(n)]       # the room has settled; its end runs on into its start
    x = int(.3 * SR)
    for i in range(x):
        loop[i] = loop[i] * math.sqrt(i / x) + wet[i + int(.6 * SR) + n] * math.sqrt(1 - i / x)
    emit_one("Relay/rly_turn_far_loop.wav", level_rms(loop, -24.0), "the flips' ticks + synthesized room", "the black and white spreading, far off")
    items = []
    for _ in range(10):
        step = rnd.choice(("paper", "colour", "contact"))
        ticks, t, layers = rnd.randint(1, 4), 0.0, []
        for _ in range(ticks):
            layers.append((varied(rnd.choice(kits[step]), rnd.choice(TURN_STEPS[step][1])), t, TURN_STEPS[step][2] + rnd.uniform(-6, 0)))
            t += rnd.uniform(.016, .06)
        items.append([v * k for v in mix(*layers)])
    emit("Relay/rly_turn_edge", items, ["the flips' ticks"] * len(items), "the edge in a doorway, alive: a pixel or two going over", level=False, tight=False)
    # on the glass: the same ticks with nothing of a room, across the picture from left to right
    for step in TURN_STEPS:
        for take in range(3):
            n = int(2.6 * SR)
            left, right = [0.0] * n, [0.0] * n
            for _ in range(26):
                r = turn_run(step, kits[step], rnd)
                j0 = rnd.randrange(max(1, n - len(r)))
                p, q = rnd.uniform(-.85, .85), rnd.choice((-.35, .35))
                g = 10 ** (rnd.uniform(-10, 0) / 20)
                for i, v in enumerate(r):
                    w = (max(-.95, min(.95, p + q * i / len(r))) + 1) * math.pi / 4
                    left[j0 + i] += v * g * math.cos(w)
                    right[j0 + i] += v * g * math.sin(w)
            rel = "Screen/scr_turn_%s_%02d.wav" % (step, take + 1)
            write24_stereo(rel, left, right)
            MANIFEST[rel] = dict(seconds=round(n / SR, 4), source=" + ".join(str(s) for s, _ in TURN_TICKS[step]),
                                 note="the ageing screen, its pixels on the glass: %s (stereo)" % step)
        print("  %-48s  3  the ageing screen: %s" % ("Screen/scr_turn_" + step, step))
    y, _ = loop_from(prepared(154674, "highpass=f=500,lowpass=f=8000"), .25, 3.9, .5, power=True)
    emit_one("Screen/scr_old_static_loop.wav", level_rms(y, -26.0), "154674@0.25s, 3.9 s loop", "the old set at rest: its static")
    y, _ = loop_from(prepared(541812, "highpass=f=320,highpass=f=320,lowpass=f=1100"), 8.0, 5.0, .6, f0=60, power=False)
    emit_one("Screen/scr_old_hum_loop.wav", level_rms(y, -26.0), "541812@8.00s, 5 s loop on its 60 Hz period, over 320 Hz", "the old set at rest: what is left of its hum")
    glass = prepared(174754, "highpass=f=500")
    cuts = ((1.15, .75), (2.0, .7), (2.8, .7), (3.5, .62), (4.52, .64), (8.09, .8))
    emit("Screen/scr_pane_creak", [cut(glass, t, d, pre=.01, fin=.1, fout=.2) for t, d in cuts], ["174754@%.2fs" % t for t, _ in cuts],
         "the aged screen bulging: the pane creaks as it moves", tight=False)
    items = [cut(prepared(176577, "highpass=f=350" + c), 1.25 / s, 3.43 / s, pre=.02, fin=.5, fout=.7) for c, s in (("", 1.0), ("," + varispeed(st(-1.5)), st(-1.5)))]
    emit("Screen/scr_pane_groan", items, ["176577@1.25s", "176577@1.25s, -1.5 st"], "the aged screen bulging: the long one as the Relay is close", tight=False)
    # the caught TV's channel switch, made by the caught screen's own line from 784207's knob and filtered noise; taken as it is
    items = [list(decode(os.path.join(RAW, "Screen", "channel_change_0%d__784207_and_noise.wav" % i), SR)) for i in (1, 2, 3)]
    emit("Screen/scr_channel_change", items, ["784207's knob + filtered noise (the caught screen's line, 2026-12-20)"] * 3,
         "the caught TV's channel switch: the knob and a breath of snow", level=False, tight=False)


def relay_hit_only():
    """Rebuild the Relay's landing-first steps alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    for k in [k for k in MANIFEST if k.startswith("Relay/rly_step_hit_")]:
        del MANIFEST[k]
        try:
            os.remove(os.path.join(LIB, k))
        except OSError:
            pass
    build_relay_hit()
    write_manifest()
    print("rebuilt the Relay's landing-first steps;", len(MANIFEST), "assets in", LIB)


def turning_only():
    """Rebuild the black and white's takes alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    names = ("Relay/rly_turn_", "Screen/scr_turn_", "Screen/scr_old_", "Screen/scr_pane_", "Screen/scr_channel_change")
    for k in [k for k in MANIFEST if k.startswith(names)]:
        del MANIFEST[k]
        try:
            os.remove(os.path.join(LIB, k))
        except OSError:
            pass
    build_turning()
    write_manifest()
    print("rebuilt the black and white;", len(MANIFEST), "assets in", LIB)


# ----------------------------------------------------------------- B3: the chase's signals (2026-12-19)
# Red 12-19 09:00 「全部按推荐」 in the chase-signals chat (B3), 09:13 「暗电路交给 W1 的痕迹」, 09:28 「改，用 W1」
# (Documentation/Course/CHASE_SIGNALS_RESEARCH.md §4.3-4.4, §3.3). The Relay's body at a chase's start, the chase bed, and the
# wall giving way near it (W1). Everything electrical sits off the room's 60 Hz mains, so it never reads as a lamp.
CHASE_CLICKS = (38.725, 41.490, 44.195, 46.727, .207)         # 637870's power relay (the Run! rooms use it 4 st down / up)
CHASE_BURSTS = (.207, 46.727)                                 # 637870's degauss: a coil taking its inrush
CHASE_CABINET = [(58, .8, .55), (97, 1.0, .5), (141, .85, .42), (196, .65, .35), (262, .5, .28), (355, .35, .2), (480, .22, .14)]
ARC_CAN = [(2650, 1.0, .05), (3420, .8, .04), (4380, .6, .03), (5600, .35, .02), (7100, .2, .012)]
PLASTER = [(1180, .6, .03), (2050, .8, .025), (3300, 1.0, .02), (5100, .6, .014), (7400, .3, .009)]
PAPER_FLAP = [(210, 1.0, .04), (380, .6, .03), (720, .3, .02)]


def onepole(x, fc, high=False):
    a = math.exp(-TAU * fc / SR)
    y, out = 0.0, []
    for v in x:
        y = (1 - a) * v + a * y
        out.append(v - y if high else y)
    return out


def fade_in(x, seconds):
    n = int(seconds * SR)
    y = list(x)
    for i in range(min(n, len(y))):
        y[i] *= .5 - .5 * math.cos(math.pi * i / n)
    return y


def fade_out(x, seconds):
    n = int(seconds * SR)
    y = list(x)
    for i in range(min(n, len(y))):
        y[len(y) - 1 - i] *= .5 - .5 * math.cos(math.pi * i / n)
    return y


def sub_thump(f0, seconds, t60, drop=1.25, rise=0.0):
    """A coil's inrush felt through the floor: a sine falling from drop x f0 to f0 in about 60 ms, building over `rise`, dying
    over t60, with its own harmonics (soft-clipped, then 150-600 Hz) so a laptop plays it, as the Relay's steps carry their weight."""
    n = int(seconds * SR)
    k = math.log(1000.0) / (t60 * SR)
    ph, out = 0.0, []
    for i in range(n):
        f = f0 * (1 + (drop - 1) * math.exp(-i / SR / .02))
        ph += TAU * f / SR
        out.append(math.exp(-k * i) * math.sin(ph))
    if rise > 0:
        out = fade_in(out, rise)
    over = [math.tanh(3.0 * v) for v in out]
    over = onepole(onepole(onepole(onepole(over, 150, True), 150, True), 600), 600)
    return mix((peak1(out), 0, 0), (peak1(over), 0, -4))


def arc(seconds, rnd, f_hi, f_lo, rise=.008, crackle=.35):
    """An arc's short screech: the 60 Hz mains striking it each half cycle (noise bursts through a fixture can's modes), a
    whine falling from f_hi to f_lo, a crackle; up in `rise`, dying over the length."""
    n = int(seconds * SR)
    force = [0.0] * n
    half = SR / 120.0
    k = 0
    while k * half < n:
        i0 = int(k * half)
        a = rnd.uniform(.5, 1.0) * (.15 if rnd.random() < .12 else 1.0)
        for j in range(int(half * .35)):
            if i0 + j < n:
                force[i0 + j] += a * rnd.uniform(-1, 1)
        k += 1
    for _ in range(int(crackle * seconds * 120)):
        force[rnd.randrange(n)] += rnd.uniform(-3, 3)
    body = resonators(force, ARC_CAN, seconds)
    ph, whine = 0.0, []
    for i in range(n):
        f = f_hi * (f_lo / f_hi) ** (i / n)
        ph += TAU * f / SR
        whine.append(math.sin(ph) * (1 + .3 * math.sin(TAU * 120 * i / SR)))
    x = mix((peak1(body), 0, 0), (peak1(whine), 0, -9))
    return [v * min(1.0, i / SR / rise) * (1 - i / n) ** 1.6 for i, v in enumerate(x)]


def coil_hum(seconds, rnd, hold, t60_hold, t60_after, sag=.02):
    """A big coil taking its inrush: a 50.4 Hz family (the mains 3 st down, so never the room's 60 Hz), its 100-400 Hz
    harmonics leading (what a laptop plays), up in 15 ms, sagging `sag` in pitch over 0.3 s, held with t60_hold until `hold`,
    then dying with t60_after."""
    n = int(seconds * SR)
    fam = [(1, .45), (2, 1.0), (3, .8), (4, .7), (5, .5), (6, .42), (7, .25), (8, .2), (10, .12)]
    phs = [rnd.uniform(0, TAU) for _ in fam]
    k1, k2 = math.log(1000.0) / (t60_hold * SR), math.log(1000.0) / (t60_after * SR)
    out, ph = [], 0.0
    i_hold = int(hold * SR)
    for i in range(n):
        f0 = 50.4 * (1 - sag * min(1.0, i / SR / .3))
        ph += TAU * f0 / SR
        a = math.exp(-k1 * min(i, i_hold)) * math.exp(-k2 * max(0, i - i_hold)) * min(1.0, i / SR / .015)
        out.append(a * sum(g * math.sin(h * ph + q) for (h, g), q in zip(fam, phs)))
    return out


def chase_full(rnd, clack, slam_ratio, burst, burst_ratio, i):
    """The full body sound: a coil's thump, its inrush held about 0.55 s (synthesized, 50.4 Hz, under 637870's degauss 3 st
    down), the relay slamming in at about 22 ms (637870's click, 7 st down: the peak), a short arc and the building's answer.
    The rise to the slam is the attack (10-30 ms); the body lasts 0.5-0.8 s; the tail is gone by 1.5 s."""
    thump = sub_thump(rnd.uniform(43, 50), 1.0, rnd.uniform(.32, .42), rise=.018)
    hum = coil_hum(1.2, rnd, rnd.uniform(.52, .60), 2.4, .45)
    t = CHASE_CLICKS[i % len(CHASE_CLICKS)]
    slam = cut(clack, t / slam_ratio, .12 / slam_ratio, pre=.003, fout=.06)
    b = CHASE_BURSTS[i % len(CHASE_BURSTS)]
    coil = cut(burst, b / burst_ratio, .46 / burst_ratio, pre=.003, fout=.22)
    scream = arc(rnd.uniform(.26, .34), rnd, rnd.uniform(3800, 4600), rnd.uniform(2300, 2800))
    tail = knock([(0, 1.0, .004), (rnd.uniform(.02, .04), .4, .006)], CHASE_CABINET, 1.3, rnd, jitter=.03)
    at = rnd.uniform(.020, .024)
    x = mix((thump, 0, -3), (peak1(hum), 0, -6), (peak1(coil), 0, -9), (peak1(slam), at, 0),
            (scream, at + rnd.uniform(.02, .04), -7), (tail, at, -13))
    return fade_out(fade_in(x[:int(1.5 * SR)], .002), .3)


def chase_short(rnd, clack, slam_ratio, burst, burst_ratio, i):
    """The short one (a re-lock in the same encounter, or within 30 s of a full one): the thump, the slam at about 20 ms, a
    shorter breath of the coil, no arc, a shorter answer."""
    thump = sub_thump(rnd.uniform(44, 50), .55, rnd.uniform(.18, .24), rise=.016)
    hum = coil_hum(.6, rnd, .15, 1.2, .25)
    t = CHASE_CLICKS[(i + 2) % len(CHASE_CLICKS)]
    slam = cut(clack, t / slam_ratio, .10 / slam_ratio, pre=.003, fout=.05)
    tail = knock([(0, .8, .004)], CHASE_CABINET, .6, rnd, jitter=.03)
    at = .020
    x = mix((thump, 0, -3), (peak1(hum), 0, -8), (peak1(slam), at, 0), (tail, at, -15))
    return fade_out(fade_in(x[:int(.7 * SR)], .002), .15)


def chase_bed(rnd):
    """The 2D chase bed (RELAY §9.4, B3): a low pressure, not music and not the mains: a band of strained air at 180-700 Hz
    swelling twice a loop (it leads: what a laptop plays), a beating cluster at 41-46 Hz with its harmonics (82-131 Hz) 5 dB
    under it, and a few arcs' ticks. 5.999 s; every partial a whole number of cycles of the loop, the noise built over two loops with the seam crossfaded."""
    n = round(360 * SR / PHONE_MAINS)
    T = n / SR

    def fit(f):
        return round(f * T) / T
    parts = [(fit(41.2), 1.0), (fit(43.7), .8), (fit(46.3), .7), (fit(82.4), .45), (fit(87.4), .35), (fit(92.6), .3),
             (fit(123.6), .2), (fit(131.1), .15)]
    phases = [rnd.uniform(0, TAU) for _ in parts]
    drone = [sum(g * math.sin(TAU * f * i / SR + p) for (f, g), p in zip(parts, phases)) for i in range(n)]
    noise = [rnd.uniform(-1, 1) for _ in range(2 * n)]
    band = onepole(onepole(onepole(onepole(noise, 180, True), 180, True), 700), 700)
    xf = int(.08 * SR)
    air = band[n:2 * n]
    for j in range(xf):
        w = (j + .5) / xf
        i = n - xf + j
        air[i] = math.cos(.5 * math.pi * w) * band[n + i] + math.sin(.5 * math.pi * w) * band[i]
    swell = [.6 + .4 * math.sin(TAU * 2 * i / n - .5 * math.pi) ** 2 for i in range(n)]
    force = [0.0] * (2 * n)
    for _ in range(5):
        i0 = rnd.randrange(n)
        a = rnd.uniform(.4, 1.0)
        for rep in range(2):
            force[rep * n + i0] += a
    ticks = resonators(force, ARC_CAN, 2 * n / SR)[n:2 * n]
    x = mix((peak1(drone), 0, -5), (peak1([a * s for a, s in zip(air, swell)]), 0, 0), (peak1(ticks), 0, -22))
    return x


CHIP_CARPET = [(700, .5, .012), (1300, 1.0, .009), (2300, .7, .007), (3900, .35, .005)]   # a chip landing on carpet: short, damped


def wall_tear(rnd):
    """W1's live change, as 游戏视觉's painted peel draws it (wallpaper_motion/40_threat_marks.md Part 4): the wall's skin tearing,
    taped joints and face paper ripping dry and fibrous in a few pulls, paint flakes crackling off, now and then one faint
    hairline tick; 0.3-0.6 s."""
    secs = rnd.uniform(.3, .6)
    pulls = sorted(rnd.uniform(0, .85) for _ in range(rnd.randint(3, 5)))
    rip = rub(secs, 1100, 7000, rnd,
              lambda u: sum(math.exp(-((u - m) / .05) ** 2) * (1 - .3 * k / len(pulls)) for k, m in enumerate(pulls)) * (1 - .3 * u),
              grain=.45)
    hits = []
    for m in pulls:
        for _ in range(rnd.randint(2, 5)):
            hits.append((m * secs + rnd.uniform(0, .06), rnd.uniform(.2, .6), rnd.uniform(.00005, .0002)))
    parts = [(rip, 0, 0), (knock(hits, PLASTER, secs + .1, rnd, jitter=.05), 0, -10)]
    if rnd.random() < .5:
        parts.append((knock([(0, 1.0, .0001)], PLASTER, .15, rnd, jitter=.04), rnd.uniform(0, secs * .5), -14))
    return mix(*parts)


def wall_shed(rnd):
    """W1's trace: a strip of the wall's skin tearing away, the chips pattering down onto the carpet (soft, damped), then the
    strip's flap; about 1 s."""
    tear = wall_tear(rnd)
    land = len(tear) / SR * .6
    hits, t, a = [], land, .8
    while t < land + .7:
        hits.append((t, a * rnd.uniform(.3, 1.0), rnd.uniform(.0008, .002)))   # a carpet landing: a longer, softer contact
        t += rnd.uniform(.02, .09)
        a *= .9
    chips = knock(hits, CHIP_CARPET, land + .9, rnd, jitter=.08)
    flap = knock([(land + rnd.uniform(.5, .7), .5, .004)], PAPER_FLAP, land + 1.0, rnd)
    return mix((tear, 0, 0), (chips, 0, -6), (flap, 0, -12))


def build_chase():
    """B3 and W1's wall (2026-12-19): rly_chase_full (4), rly_chase_short (4), rly_chase_bed_loop, rly_wall_tear (5),
    rly_wall_shed (4). The relay and the coil are real (637870); the rest is synthesized."""
    import random
    print("chase signals (B3) and the wall (W1)")
    rnd = random.Random(1219)
    slam_ratio, burst_ratio = st(-7), st(-3)
    clack = prepared(637870, varispeed(slam_ratio) + ",highpass=f=250")
    burst = prepared(637870, varispeed(burst_ratio) + ",highpass=f=35")
    srcs = lambda i, k: "synthesized coil thump, arc and cabinet + %s -7 st (relay) + %s -3 st (coil)" % (
        ref(637870, CHASE_CLICKS[(i + k) % len(CHASE_CLICKS)]), ref(637870, CHASE_BURSTS[i % len(CHASE_BURSTS)]))
    emit("Relay/rly_chase_full", [chase_full(rnd, clack, slam_ratio, burst, burst_ratio, i) for i in range(4)],
         [srcs(i, 0) for i in range(4)], "the Relay's body as a chase starts: a coil's thump, a relay slamming in, an arc", tight=False)
    emit("Relay/rly_chase_short", [chase_short(rnd, clack, slam_ratio, burst, burst_ratio, i) for i in range(4)],
         [srcs(i, 2) for i in range(4)], "the short one: thump and slam", tight=False)
    emit_one("Relay/rly_chase_bed_loop.wav", level_rms(chase_bed(rnd), -20.0), "synthesized: a 5.999 s loop",
             "the 2D chase bed: a low beating pressure and strained air, off the mains")
    emit("Relay/rly_wall_tear", [wall_tear(rnd) for _ in range(5)], ["synthesized paper, tape and paint"] * 5,
         "W1: the wall's skin tearing near it (painted peel): tape and face paper ripping, paint flakes, a hairline now and then")
    emit("Relay/rly_wall_shed", [wall_shed(rnd) for _ in range(4)], ["synthesized paper, paint and carpet"] * 4,
         "W1: a trace left: a strip tears away, chips patter onto the carpet, the strip flaps")


def chase_only():
    """Rebuild B3's assets alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    for k in [k for k in MANIFEST if k.startswith(("Relay/rly_chase_", "Relay/rly_wall_"))]:
        del MANIFEST[k]
        try:
            os.remove(os.path.join(LIB, k))
        except OSError:
            pass
    build_chase()
    write_manifest()
    print("rebuilt B3;", len(MANIFEST), "assets in", LIB)


# ----------------------------------------------------------------- the building's air (2026-12-20)
# Red 2026-12-20 「目前在游戏里灯光的噪声有一点太重了，有点影响听力，我希望你能够适当的调低一些，这样玩家可以听到比如说通风管道等其他环境声」.
# The loops were made by the sound line from the CC0 originals beside them in Recorded/Ambience and are taken as they are (like the caught
# TV's channel switch): mono 48 kHz, an equal-power crossfaded loop point, 50 Hz mains notched where a source had it, the rumble lowpassed
# twice at 450 Hz (far off, under the Relay's step band), the pipe bandpassed 80-800 Hz (in the wall). Steady: no tick, knock or bubble.
VENTS = (
    ("amb_vent_diffuser_a_loop", "3598", "a ceiling diffuser, take A: a steady, even hiss (45 s, 2 s crossfade)"),
    ("amb_vent_diffuser_b_loop", "85716", "a ceiling diffuser, take B: lighter, a little brighter (45 s)"),
    ("amb_vent_diffuser_c_loop", "366100", "a ceiling diffuser, take C: office air conditioning, more 250-500 Hz body (45 s)"),
    ("amb_vent_rumble_loop", "1233", "the far air handler: forward then reversed (17.9 s source), lowpassed at 450 Hz twice (32 s)"),
    ("amb_pipe_flow_loop", "443868", "water running in a pipe behind the wall, 80-800 Hz (23 s)"),
)


def build_vents():
    for name, sid, note in VENTS:
        x = list(decode(os.path.join(RAW, "Ambience", "%s__from_%s.wav" % (name, sid)), SR))
        emit_one("Ambience/%s.wav" % name, level_rms(x, -30.0), "%s, made by the sound line (Recorded/Ambience)" % sid, note)


def vents_only():
    """Rebuild the building's air alone into the existing library."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    build_vents()
    write_manifest()
    print("rebuilt the building's air;", len(MANIFEST), "assets in", LIB)


def write_manifest():
    os.makedirs(BUILD, exist_ok=True)
    for path in (os.path.join(BUILD, "library_manifest.json"), os.path.join(LIB, "LIBRARY.json")):
        with open(path, "w") as f:
            json.dump(MANIFEST, f, indent=1, sort_keys=True)


def phone_only():
    """Rebuild Phone/ alone into the existing library (the whole build is long and needs every source)."""
    with open(os.path.join(LIB, "LIBRARY.json")) as f:
        MANIFEST.update(json.load(f))
    for k in [k for k in MANIFEST if k.startswith("Phone/")]:
        del MANIFEST[k]
    shutil.rmtree(os.path.join(LIB, "Phone"), ignore_errors=True)
    build_phone()
    write_manifest()
    print("rebuilt Phone/;", len(MANIFEST), "assets in", LIB)


def build():
    if os.path.isdir(LIB):
        shutil.rmtree(LIB)
    build_steps()
    build_relay()
    build_doors()
    build_stream_doors()
    build_title_doors()
    build_locks()
    build_exit_steel()
    build_door_verbs()
    build_lockon()
    build_relay_heavy()
    build_station_steps()
    build_exit_chain()
    build_exit_unlock()
    build_alarm_devices()
    build_sash_pry()
    build_run_room()
    build_stairwell()
    build_variants()
    build_body()
    build_hud()
    build_ambience()
    build_glass_keys()
    build_phone()
    build_round18()
    build_wardrobe()
    build_gap_picks()
    build_turning()
    build_chase()
    build_vents()
    write_manifest()
    print("built", len(MANIFEST), "assets into", LIB)


# ----------------------------------------------------------------- credits
def credits():
    path = os.path.join(ROOT, "Documentation", "AUDIO_LICENSES.md")
    text = open(path).read()
    marker = "\n## Recorded library (Freesound)\n"
    if marker in text:
        text = text[:text.index(marker)]
    lines = [marker.rstrip("\n"), "",
             "Originals live untouched in `AudioSource/Recorded/<folder>/`; processed FMOD assets are in "
             "`AudioSource/FMOD_Library/` (`LIBRARY.json` maps every asset to its source and second). "
             "Regenerate with `python3 Tools/audio/recorded_library.py build`.", "",
             "### Attribution required in the game credits", ""]
    shipped = [e for e in CATALOG if e[3].startswith("CC-BY") and e[0] not in UNUSED]
    for e in shipped:
        lines.append('- "%s" by %s, %s, licensed under %s (https://creativecommons.org/licenses/by/%s/). '
                     '%s for FrontRooms.' % (TITLES[e[0]], e[1], url(e[0], e[1]), e[3], e[3].split()[-1],
                                             CHANGES[e[0]]))
    if not shipped:
        lines.append("None. Every recorded sound in the banks comes from a CC0 source (licence fix of 2026-10-22).")
    lines += ["", "### CC-BY originals kept in this repository only", "",
              "These raw files stay in `AudioSource/Recorded/` for provenance. No asset, bank or build has used them "
              "since 2026-10-22. The repository redistributes them, so they keep their credit:", ""]
    for e in CATALOG:
        if e[3].startswith("CC-BY") and e[0] in UNUSED:
            lines.append('- "%s" by %s, %s, licensed under %s (https://creativecommons.org/licenses/by/%s/).'
                         % (TITLES[e[0]], e[1], url(e[0], e[1]), e[3], e[3].split()[-1]))
    lines += ["", "### All sources", "", "| Freesound ID | Author | Licence | Folder | Used for |", "| --- | --- | --- | --- | --- |"]
    for e in CATALOG:
        lines.append("| [%d](%s) | %s | %s | %s | %s |" % (e[0], url(e[0], e[1]), e[1], e[3], e[4], e[5]))
    lines += ["", "| BigSoundBank | Author | Licence | Folder | Used for |", "| --- | --- | --- | --- | --- |"]
    for e in BSB:
        lines.append("| [%d](%s) | Joseph SARDIN | CC0 | %s | %s |" % (e[0], e[3], e[2], e[4]))
    lines += ["", "The BigSoundBank creak above (CC0) also supplies `Door/door_swing_creak_loop` and "
                  "`Door/door_stop_soft_03`.", "",
              "CC0 sources need no credit; they are listed for provenance. Nothing here is from the BBC "
                  "Sound Effects library (non-commercial licence), the A24 film, or any game.", ""]
    with open(path, "w") as f:
        f.write(text.rstrip("\n") + "\n" + "\n".join(lines))
    print("updated", path)


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "build"
    {"ingest": ingest, "analyze": analyze, "build": build, "credits": credits, "phone": phone_only,
     "round18": round18_only, "wardrobe": wardrobe_only, "gap_picks": gap_picks_only,
     "turning": turning_only, "relay_hit": relay_hit_only, "chase": chase_only, "vents": vents_only}[cmd]()
