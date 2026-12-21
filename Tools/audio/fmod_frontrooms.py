"""FrontRooms FMOD system: placeholder Foley + the project spec.

    python3 fmod_frontrooms.py render   # synthesize placeholder WAVs + manifest
    python3 fmod_frontrooms.py script   # write build/fmod_build_frontrooms.js from SPEC
    python3 fmod_frontrooms.py all

Then:
    fmodstudiocl -script build/fmod_build_frontrooms.js FMOD/FrontRooms/FrontRooms.fspro

Recorded sounds come from recorded_library.py (AudioSource/FMOD_Library). SPEC
refers to them as "Recorded/<path>" so they sit in their own FMOD asset folder;
every other file is a synthesized placeholder still waiting for a recording.

The placeholders are deliberately modular: every physical moment of an object
is its own small asset (handle, unlatch, swing loop, stop, latch strike ...),
so recorded takes can replace them one file at a time without touching the
FMOD event logic or the game code.
"""
import json
import math
import os
import random
import struct
import sys
import wave
import zlib

HERE = os.path.dirname(os.path.abspath(__file__))
ROOT = os.path.abspath(os.path.join(HERE, "..", ".."))            # Frontrooms3D
STAGE = os.path.join(ROOT, "AudioSource", "FMOD_Placeholders")    # rendered WAVs
BUILD = os.path.join(HERE, "build")
LIB = os.path.join(ROOT, "AudioSource", "FMOD_Library")         # recorded, processed (recorded_library.py)
REC = "Recorded/"
SCR = "Screen/"          # AudioSource/Screen: the sounding-screen loop and set sounds (Tools/audio/screen)
SR = 48000
TAU = 2 * math.pi
MANIFEST = {}


def seed_of(*parts):
    return zlib.crc32("|".join(str(p) for p in parts).encode()) & 0xFFFFFFFF


# ----------------------------------------------------------------- primitives
def silence(sec):
    return [0.0] * int(round(sec * SR))


def mix(dst, src, i0=0, gain=1.0):
    for i, v in enumerate(src):
        j = i0 + i
        if 0 <= j < len(dst):
            dst[j] += gain * v
    return dst


def modal(sec, modes, rng, transient=0.003, noise_gain=0.3):
    """Sum of exponentially decaying sinusoids (freq, decay_s, amp) + a click."""
    n = int(sec * SR)
    out = [0.0] * n
    for f, d, a in modes:
        ph = rng.random() * TAU
        w = TAU * f / SR
        k = math.exp(-1.0 / (max(1e-4, d) * SR))
        e = a
        for i in range(n):
            out[i] += e * math.sin(ph + w * i)
            e *= k
            if e < 1e-5:
                break
    m = int(transient * SR)
    for i in range(min(m, n)):
        out[i] += noise_gain * (rng.random() * 2 - 1) * (1 - i / m)
    return out


class Reson:
    def __init__(self, f, q, gain=1.0):
        w = TAU * f / SR
        r = math.exp(-math.pi * (f / q) / SR)
        self.a1, self.a2, self.g = -2 * r * math.cos(w), r * r, (1 - r) * gain
        self.y1 = self.y2 = 0.0

    def __call__(self, x):
        y = self.g * x - self.a1 * self.y1 - self.a2 * self.y2
        self.y2, self.y1 = self.y1, y
        return y


def noise(n, rng):
    return [rng.random() * 2 - 1 for _ in range(n)]


def onepole_lp(sig, fc):
    a = math.exp(-TAU * fc / SR)
    y = 0.0
    out = []
    for x in sig:
        y = (1 - a) * x + a * y
        out.append(y)
    return out


def onepole_hp(sig, fc):
    lp = onepole_lp(sig, fc)
    return [x - l for x, l in zip(sig, lp)]


def band(sig, lo, hi, passes=2):
    for _ in range(passes):
        sig = onepole_hp(sig, lo)
        sig = onepole_lp(sig, hi)
    return sig


def env(sig, attack, decay, hold=0.0):
    out = []
    for i, x in enumerate(sig):
        t = i / SR
        if t < attack:
            g = t / attack if attack > 0 else 1.0
        elif t < attack + hold:
            g = 1.0
        else:
            g = math.exp(-(t - attack - hold) / decay)
        out.append(x * g)
    return out


def fade(sig, fin=0.002, fout=0.01):
    n = len(sig)
    a, b = int(fin * SR), int(fout * SR)
    for i in range(min(a, n)):
        sig[i] *= i / a
    for i in range(min(b, n)):
        sig[n - 1 - i] *= i / b
    return sig


def wrap_loop(sig, xfade_sec):
    """Fold the tail into the head so the file loops without a seam."""
    x = int(xfade_sec * SR)
    body = sig[:-x]
    for i in range(x):
        w = i / x
        body[i] = body[i] * w + sig[len(sig) - x + i] * (1 - w)
    return body


def resonate(sig, resonators):
    out = []
    for x in sig:
        out.append(sum(r(x) for r in resonators))
    return out


def write(rel, sig, peak_db=-3.0):
    path = os.path.join(STAGE, rel)
    os.makedirs(os.path.dirname(path), exist_ok=True)
    m = max(abs(v) for v in sig) or 1.0
    s = (10 ** (peak_db / 20.0)) / m
    with wave.open(path, "wb") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v * s)) * 32767)) for v in sig))
    MANIFEST[rel] = round(len(sig) / SR, 4)


# ----------------------------------------------------------------- ambience
HUM_PARTIALS = {1: 1.0, 2: .55, 3: .42, 4: .30, 5: .22, 6: .20, 7: .12, 8: .10, 9: .08, 10: .05,
                11: .06, 12: .03, 13: .025, 14: .02, 15: .018, 16: .012}


def hum_loop(sec, f0, partials, drive=0.9, seed=1, air=0.0):
    """Seamless ballast hum: every partial completes whole cycles in `sec`."""
    n = int(round(sec * SR))
    f = round(f0 * sec) / sec
    rng = random.Random(seed)
    phases = {h: rng.random() * TAU for h in partials}
    out = []
    am = 2.0 / sec
    for i in range(n):
        t = i / SR
        x = sum(a * math.sin(TAU * h * f * t + phases[h]) for h, a in partials.items())
        out.append(math.tanh(drive * x) * (1 + .05 * math.sin(TAU * am * t)))
    if air:
        tail = int(.3 * SR)
        nz = onepole_lp(noise(n + tail, rng), 900)
        nz = wrap_loop(nz, .3)
        out = [o + air * z for o, z in zip(out, nz)]
    return out


def render_ambience():
    write("Ambience/amb_hum_bed_loop.wav", hum_loop(7.3, 120.0, HUM_PARTIALS, seed=11, air=.25), -9)
    write("Ambience/amb_hum_beat_loop.wav", hum_loop(7.3, 118.5, HUM_PARTIALS, seed=12), -9)
    rng = random.Random(21)
    n = int(11.1 * SR)
    a = onepole_lp(noise(n + int(.5 * SR), rng), 420)
    b = band(noise(n + int(.5 * SR), rng), 900, 3200)
    air = wrap_loop([x + .25 * y for x, y in zip(a, b)], .5)
    write("Ambience/amb_air_loop.wav", air, -12)
    bright = dict(HUM_PARTIALS)
    for h in range(17, 26):
        bright[h] = .02 if h % 2 else .012
    write("Ambience/amb_fixture_loop.wav", hum_loop(2.0, 120.0, bright, drive=1.4, seed=13, air=.08), -9)
    for v in range(3):
        rng = random.Random(100 + v)
        sig = silence(.7)
        mix(sig, modal(.08, [(2400 + 300 * v, .02, .6), (4100, .012, .4)], rng, noise_gain=.5))
        buzz = hum_loop(.5, 120.0, bright, drive=2.2, seed=200 + v)
        gate = []
        for i in range(len(buzz)):
            t = i / SR
            on = 1.0 if math.sin(TAU * (9 + 4 * v) * t + v) > -.2 else .15
            gate.append(buzz[i] * on * math.exp(-t / .35))
        mix(sig, gate, int(.03 * SR), .6)
        write("Ambience/amb_fixture_strike_%02d.wav" % (v + 1), fade(sig), -4)
    for v in range(3):
        rng = random.Random(300 + v)
        write("Ambience/amb_fixture_tick_%02d.wav" % (v + 1),
              fade(modal(.06, [(3000 + 500 * v, .008, .7), (5200, .005, .4), (900, .02, .3)], rng, noise_gain=.4)), -8)
    for v in range(2):
        rng = random.Random(400 + v)
        sig = modal(.5, [(70 + 10 * v, .09, .8), (190, .05, .3), (6200, .03, .25)], rng, transient=.006, noise_gain=.6)
        write("Ambience/amb_fixture_pop_%02d.wav" % (v + 1), fade(sig), -4)


# ----------------------------------------------------------------- doors
def door_body(level, rng):
    """Laminate slab on a steel frame: low body modes + panel modes."""
    return [(78 * (1 + .03 * rng.random()), .09 + .05 * level, .9),
            (156, .06, .45), (310, .04, .3), (620 + 60 * rng.random(), .025, .18 * (1 + level)),
            (1250, .015, .1 * (1 + 2 * level))]


def hardware_rattle(sec, rng, hits=5, gain=.3):
    sig = silence(sec)
    t = .0
    for h in range(hits):
        t += rng.uniform(.012, .045)
        mix(sig, modal(.05, [(rng.uniform(2200, 4800), .01, 1.0), (rng.uniform(5000, 7500), .006, .5)], rng,
                       noise_gain=.2), int(t * SR), gain * (1 - h / (hits + 1)))
    return sig


def render_doors():
    for v in range(3):                                   # lever handle: spring + tick
        rng = random.Random(1000 + v)
        sig = silence(.25)
        spring = env(band(noise(int(.07 * SR), rng), 1800, 4200), .004, .025)
        mix(sig, spring, 0, .5)
        mix(sig, modal(.08, [(2800 + 200 * v, .012, .8), (4600, .008, .5)], rng, noise_gain=.3), int(.05 * SR))
        mix(sig, modal(.1, [(620, .02, .4), (1300, .01, .2)], rng, noise_gain=.1), int(.09 * SR), .6)
        write("Door/door_handle_%02d.wav" % (v + 1), fade(sig), -4)
    for v in range(4):                                   # latch bolt retracts
        rng = random.Random(1100 + v)
        sig = modal(.18, [(1900 + 150 * v, .014, .9), (3100, .01, .6), (5200, .006, .3), (140, .04, .5)], rng,
                    noise_gain=.5)
        mix(sig, hardware_rattle(.18, rng, 2, .2), int(.01 * SR))
        write("Door/door_unlatch_%02d.wav" % (v + 1), fade(sig), -3)
    # (no closer loop: map doors have no closer, Red 10-03; removed 10-22 with the A12 door Foley cleanup)
    rng = random.Random(1300)                            # stick-slip hinge creak (loop)
    n = int(2.3 * SR)
    imp = [0.0] * n
    ph = 0.0
    for i in range(n):
        rate = 160 * (1 + .06 * math.sin(TAU * .7 * i / SR)) * (1 + rng.uniform(-.05, .05))
        ph += rate / SR
        if ph >= 1:
            ph -= 1
            imp[i] = .6 + .6 * rng.random()
    creak = resonate(imp, [Reson(1650, 14), Reson(2870, 11, .6), Reson(640, 6, .8), Reson(4300, 18, .25)])
    write("Door/door_creak_loop.wav", wrap_loop(creak, .3), -6)
    for name, level, count in (("soft", .15, 2), ("med", .5, 2), ("hard", 1.0, 3)):   # hits the open stop
        for v in range(count):
            rng = random.Random(1400 + int(level * 100) + v)
            sig = modal(.6 + .3 * level, door_body(level, rng), rng, transient=.004, noise_gain=.3 + .5 * level)
            if level > .4:
                mix(sig, hardware_rattle(.4, rng, 3 + int(4 * level), .25 * level), int(.02 * SR))
            if level < .3:
                sig = onepole_lp(sig, 1800)
            write("Door/door_stop_%s_%02d.wav" % (name, v + 1), fade(sig), -3)
    for v in range(2):                                   # comes to rest mid-swing
        rng = random.Random(1500 + v)
        write("Door/door_stopmid_%02d.wav" % (v + 1),
              fade(modal(.07, [(3400 + 300 * v, .01, .6), (1700, .015, .3)], rng, noise_gain=.15)), -14)
    for name, level, count in (("soft", .2, 3), ("norm", .55, 3), ("slam", 1.0, 3)):   # latch strike
        for v in range(count):
            rng = random.Random(1600 + int(level * 100) + v)
            sig = silence(.9)
            mix(sig, modal(.12, [(2200 + 120 * v, .012, .9), (3800, .008, .6), (6100, .005, .3)], rng,
                           noise_gain=.4))
            mix(sig, modal(.8, door_body(level, rng), rng, transient=.005, noise_gain=.4 + .4 * level),
                int(.004 * SR), .4 + .8 * level)
            if level > .8:
                mix(sig, hardware_rattle(.5, rng, 7, .35), int(.03 * SR))
            write("Door/door_latch_%s_%02d.wav" % (name, v + 1), fade(sig), -3)
    # (no air whump: an open-plan floor builds no pressure on a close; removed 10-22)
    for v in range(3):                                   # locked: handle rattles against the bolt
        rng = random.Random(1800 + v)
        sig = silence(.5)
        for h in range(3):
            mix(sig, modal(.12, [(2600 + 200 * h, .012, .8), (900, .02, .4), (180, .03, .5)], rng,
                           noise_gain=.4), int((.02 + .09 * h + .01 * v) * SR), 1 - .2 * h)
        write("Door/door_locked_%02d.wav" % (v + 1), fade(sig), -4)
    for v in range(3):                                   # the Relay hits the door
        rng = random.Random(1900 + v)
        sig = modal(.9, [(58 + 6 * v, .14, 1.0), (118, .09, .6), (240, .06, .4), (470, .04, .25), (930, .02, .15)],
                    rng, transient=.008, noise_gain=.8)
        write("Door/door_blow_%02d.wav" % (v + 1), fade(sig), -2)
    for v in range(2):
        rng = random.Random(2000 + v)
        write("Door/door_rattle_%02d.wav" % (v + 1), fade(hardware_rattle(.7, rng, 9, .5)), -6)
    for v in range(2):                                   # laminate / frame splitting
        rng = random.Random(2100 + v)
        sig = silence(.6)
        t = 0.0
        for h in range(14):
            t += rng.uniform(.005, .04)
            burst = env(band(noise(int(.03 * SR), rng), 1200, 7000), .0005, .006)
            mix(sig, burst, int(t * SR), rng.uniform(.4, 1.0))
        mix(sig, modal(.4, [(300, .05, .5), (780, .03, .3)], rng, noise_gain=.2), 0, .5)
        write("Door/door_split_%02d.wav" % (v + 1), fade(sig), -4)
    for v in range(2):                                   # latch rips out
        rng = random.Random(2200 + v)
        sig = silence(1.4)
        scrape = env(band(noise(int(.25 * SR), rng), 1500, 6000), .005, .08)
        mix(sig, scrape, 0, .7)
        mix(sig, modal(1.2, door_body(1.0, rng), rng, transient=.01, noise_gain=1.0), int(.03 * SR))
        mix(sig, hardware_rattle(.9, rng, 11, .5), int(.05 * SR))
        write("Door/door_break_%02d.wav" % (v + 1), fade(sig), -2)
    # (no automatic operator motor: every FrontRooms door is a normal wooden door, Red 10-02; removed 10-22)


# ----------------------------------------------------------------- window
def render_window():
    rng = random.Random(3000)
    n = int(2.3 * SR)
    imp = [0.0] * n
    for i in range(n):
        if rng.random() < 40.0 / SR:
            imp[i] = rng.uniform(.3, 1.0)
    groan = resonate(imp, [Reson(2500, 40), Reson(3700, 35, .7), Reson(5100, 30, .5)])
    low = onepole_lp(noise(n, rng), 180)
    write("Window/window_stress_loop.wav", wrap_loop([g + .6 * l for g, l in zip(groan, low)], .3), -6)
    for v in range(3):
        rng = random.Random(3100 + v)
        sig = modal(.4, [(5200 + 400 * v, .05, .9), (7400, .03, .6), (3100, .06, .4), (9100, .02, .3)], rng,
                    transient=.002, noise_gain=1.0)
        write("Window/window_crack_%02d.wav" % (v + 1), fade(sig), -3)
    for v in range(2):
        rng = random.Random(3200 + v)
        sig = silence(2.2)
        mix(sig, env(noise(int(.5 * SR), rng), .001, .06), 0, .9)
        mix(sig, modal(.3, [(90, .06, .6), (200, .04, .3)], rng, noise_gain=.2))
        for _ in range(60):
            t = .02 + rng.random() ** 1.7 * 1.9
            mix(sig, modal(.06, [(rng.uniform(2800, 9000), rng.uniform(.006, .03), 1.0)], rng, noise_gain=.1),
                int(t * SR), rng.uniform(.05, .35))
        write("Window/window_shatter_%02d.wav" % (v + 1), fade(sig, fout=.2), -1)


# ----------------------------------------------------------------- foley
SURFACES = {
    # carpet: dull, low, damp fibre; tile: thinner pile, a little heel; metal: aluminium threshold strip
    "carpet": dict(lp=1100, click=.08, ring=[], fibre=.5),
    "tile": dict(lp=2600, click=.25, ring=[], fibre=.3),
    "metal": dict(lp=5000, click=.35, ring=[(2900, .05, .5), (4700, .04, .35), (6800, .025, .2)], fibre=.15),
}


def footstep(surface, gait, rng, heavy=False):
    s = SURFACES[surface]
    run = gait == "run"
    sec = .45 if heavy else .3
    sig = silence(sec)
    body_f = (55 if heavy else 120) * rng.uniform(.93, 1.07)
    heel = modal(sec, [(body_f, .05 if heavy else .03, 1.0), (body_f * 2.1, .02, .4),
                       (700, .01, s["click"]), (1600, .006, s["click"] * .6)], rng,
                 transient=.003, noise_gain=.3 + s["click"])
    mix(sig, heel, 0, 1.0 if run else .8)
    toe_t = .05 if run else .09
    mix(sig, modal(.15, [(body_f * 1.4, .02, .5), (900, .008, s["click"] * .7)], rng, noise_gain=.2),
        int(toe_t * SR), .45)
    fibre = env(onepole_lp(noise(int(.2 * SR), rng), s["lp"]), .002, .03 if not heavy else .06)
    mix(sig, fibre, int(.004 * SR), s["fibre"])
    for f, d, a in s["ring"]:
        mix(sig, modal(.15, [(f * rng.uniform(.98, 1.02), d, a)], rng, noise_gain=0), int(.002 * SR), .6)
    cloth = env(band(noise(int(.15 * SR), rng), 1800, 6000), .01, .04)
    mix(sig, cloth, int(.01 * SR), .06 if not heavy else .1)
    if heavy:
        sig = onepole_lp(sig, 2400)
    return fade(sig)


def scuff(surface, rng):
    s = SURFACES[surface]
    sig = env(band(noise(int(.25 * SR), rng), 300, s["lp"]), .02, .06)
    return fade(sig)


def render_foley():
    for surface in SURFACES:
        for gait in ("walk", "run"):
            for v in range(6):
                rng = random.Random(seed_of(surface, gait, v))
                write("Foley/step_%s_%s_%02d.wav" % (surface, gait, v + 1), footstep(surface, gait, rng), -3)
        for v in range(3):
            rng = random.Random(seed_of(surface, "stop", v))
            write("Foley/step_%s_stop_%02d.wav" % (surface, v + 1), scuff(surface, rng), -6)
    for v in range(4):
        rng = random.Random(4000 + v)
        sig = env(band(noise(int(.35 * SR), rng), 1500, 7000), .03, .09)
        write("Foley/cloth_%02d.wav" % (v + 1), fade(sig), -10)
    for v in range(4):
        rng = random.Random(4100 + v)
        sig = silence(.5)
        t = 0.0
        for h in range(5 + v % 2):
            t += rng.uniform(.02, .06)
            mix(sig, modal(.18, [(rng.uniform(2300, 6200), rng.uniform(.03, .07), 1.0) for _ in range(4)], rng,
                           noise_gain=.1), int(t * SR), .8 - h * .1)
        write("Foley/key_jingle_%02d.wav" % (v + 1), fade(sig), -4)


# ----------------------------------------------------------------- relay
def render_relay():
    for gait in ("walk", "run"):
        for v in range(6):
            rng = random.Random(seed_of("relay", gait, v))
            write("Relay/relay_step_%s_%02d.wav" % (gait, v + 1), footstep("carpet", gait, rng, heavy=True), -2)
    for v in range(4):
        rng = random.Random(5000 + v)
        sig = silence(.8)
        mix(sig, footstep("carpet", "walk", rng, heavy=True), 0, .8)
        drag = env(band(noise(int(.55 * SR), rng), 250, 1400), .06, .2)
        wob = [d * (1 + .5 * math.sin(TAU * 11 * i / SR)) for i, d in enumerate(drag)]
        mix(sig, wob, int(.1 * SR), .6)
        write("Relay/relay_drag_%02d.wav" % (v + 1), fade(sig), -3)
    sec = 4.0
    n = int(sec * SR)
    rng = random.Random(5100)
    out = []
    pairs = [(60.0, 1.0), (61.25, .9), (120.0, .5), (121.75, .45), (183.0, .2)]
    pairs = [(round(f * sec) / sec, a) for f, a in pairs]
    for i in range(n):
        t = i / SR
        out.append(sum(a * math.sin(TAU * f * t) for f, a in pairs))
    nz = wrap_loop(onepole_lp(noise(n + int(.3 * SR), rng), 300), .3)
    write("Relay/relay_presence_loop.wav", [o + .3 * z for o, z in zip(out, nz)], -8)
    for v in range(4):
        rng = random.Random(5200 + v)
        sig = silence(.6)
        for k, dt in enumerate((0, .21, .29)[: 2 + v % 2]):
            mix(sig, modal(.06, [(2100 + 80 * k, .01, .9), (70, .02, .5)], rng, noise_gain=.6),
                int((dt + .01 * v) * SR))
        write("Relay/relay_clicks_%02d.wav" % (v + 1), fade(sig), -4)
    # B3 (2026-12-19): the four Relay/Stinger placeholders (hunt, search, chase, lost) are retired with the event.


# ----------------------------------------------------------------- subjective
def breath(sec, cycles, rng, heavy=False):
    n = int(sec * SR)
    base = noise(n, rng)
    formants = [Reson(600, 6), Reson(1400, 7, .7), Reson(2600, 8, .4)] if heavy else \
        [Reson(500, 5), Reson(1500, 6, .6), Reson(2800, 8, .3)]
    shaped = resonate(base, formants)
    out = []
    period = sec / cycles
    for i in range(n):
        t = (i / SR) % period
        u = t / period
        inhale = .38
        if u < inhale:
            g = math.sin(math.pi * u / inhale) * (.7 if heavy else .5)
        else:
            g = math.sin(math.pi * (u - inhale) / (1 - inhale)) * (1.0 if heavy else .8)
        out.append(shaped[i] * g)
    return out


def heart(sec, bpm, rng):
    n = int(sec * SR)
    sig = [0.0] * n
    beat = 60.0 / bpm
    t = 0.0
    while t < sec - .01:
        mix(sig, modal(.25, [(48, .05, 1.0), (96, .03, .3)], rng, noise_gain=.05), int(t * SR))
        mix(sig, modal(.25, [(56, .04, .7), (112, .025, .2)], rng, noise_gain=.05), int((t + .28) * SR))
        t += beat
    return sig


def render_subjective():
    rng = random.Random(6000)
    write("Subjective/breath_calm_loop.wav", breath(4.0, 1, rng), -14)
    write("Subjective/breath_heavy_loop.wav", breath(2.6, 2, rng, heavy=True), -6)
    write("Subjective/heartbeat_slow_loop.wav", heart(2.0, 60, rng), -4)
    write("Subjective/heartbeat_fast_loop.wav", heart(1.0, 120, rng), -4)
    tin = [math.sin(TAU * 4186 * i / SR) * min(1.0, i / (.4 * SR)) * math.exp(-(i / SR) / 1.6)
           for i in range(int(4.0 * SR))]
    write("Subjective/tinnitus.wav", fade(tin, fout=.3), -16)


def render():
    render_ambience()
    render_doors()
    render_window()
    render_foley()
    render_relay()
    render_subjective()
    os.makedirs(BUILD, exist_ok=True)
    with open(os.path.join(BUILD, "placeholder_manifest.json"), "w") as f:
        json.dump(MANIFEST, f, indent=1, sort_keys=True)
    print("rendered", len(MANIFEST), "files to", STAGE)


# ================================================================= SPEC
def files(prefix, count, start=1):
    return ["%s_%02d.wav" % (prefix, i) for i in range(start, start + count)]


def _library():
    # The tracked LIBRARY.json first: Tools/audio/build/ is git-ignored, so a clone or a fresh checkout can carry a
    # stale or missing build manifest (10-22: a clone of main still listed the pre-licence-fix files).
    for path in (os.path.join(LIB, "LIBRARY.json"), os.path.join(BUILD, "library_manifest.json")):
        if os.path.exists(path):
            return json.load(open(path))
    return {}


LIBRARY = _library()


def lib(prefix):
    """Every recorded variation of a set, e.g. lib("Foley/plr_step_carpet_walk_body")."""
    names = sorted(k for k in LIBRARY if k.startswith(prefix + "_") and k[len(prefix) + 1:-4].isdigit())
    return [REC + k for k in names] or [REC + prefix + "_MISSING.wav"]


def rec(rel):
    return REC + rel


def scr(name):
    return SCR + name


# Red 2026-12-20 「目前在游戏里灯光的噪声有一点太重了…这样玩家可以听到比如说通风管道等其他环境声」: the lamps step back, the air comes forward.
# Levels set by non-real-time renders against main's banks (W/ambience): the lamp layers 4-6 dB under the air and vent bed, the whole
# ambience no louder than before, the Relay's steps at least 10 dB over it in 150-2000 Hz at a 12 m path and behind one shut door.
HUM_DB, FIXTURE_DB = -27, -34                      # were -17 and -28; -27 from Red's ambience console (12-20 17:1x)
VENT_DB, VENT_SHELF = -7, -14                      # the diffuser loops are levelled to -30 dBFS RMS; the shelf at 1 kHz keeps them dark; -7 from Red's ambience console
VENT_TAKE = {"a": 0, "b": 0, "c": 0}               # per take, to even out their weight
HANDLER_DB, PIPE_DB = -16, -10  # -16 from Red's ambience console

OCCLUSION_DB = [[0, 0], [.55, -6], [.85, -10], [1, -12]]   # walls cost level, not only top end
# S2: BeaconGain / BeaconCutoff carry dB and Hz as computed by FrontRoomsScreenSound. FMOD interpolates an automation
# curve in the property's own display scale (log frequency, fader taper), not in these units, so a two-point line from
# 100 to 22000 Hz put a 2.5 kHz request near 180 Hz (beacon renders 10-29). Dense points keep the map within a fraction
# of a dB and a few percent of the requested cut-off whichever scale FMOD uses between them.
BEACON_GAIN_POINTS = [[db, db] for db in range(-80, 1, 2)]
BEACON_CUTOFF_POINTS = [[round(100 * 220 ** (i / 23.0)), round(100 * 220 ** (i / 23.0))] for i in range(24)]
# W2 (RELAY §9.3, C10): the Relay's steps and presence take their level from the path, not the straight line. The
# game passes PathGain = 0.55 + 0.45 (1 - F/18) at warning stage 2 (fading to 0 over the 18-24 m exit; 0.55 * 18/F in
# sight past 18 m) and the muffle (shut openings on the path + a distance low-pass) as Occlusion, which only filters.
# PathGain is a control, not a linear gain: measured on FMOD renders (fmod_check relay_w2, 50 ms RMS step peaks,
# room tone -41 dB, the player's own walk -29 dB) the steps land at about -31 dB at the stage-2 entry through a
# shut door (F 18), -26 dB at F 10 on an open path and -21 dB at F 5 in sight (the old close level), so the first
# warning is clearly heard when you stop to listen and never louder than your own steps.
# Red's 12-18 round (A + B, 2026-12-19): the steps start at warning stage 1 (W 30 m, PathGain 0.2, far and muffled) and
# grow faster as it comes (stage-2 entry 0.55 unchanged here; the weight takes and the event's +3 dB carry the rest).
# The top: within 3 m the weight takes and +3 dB hit full scale (comparison renders 12-19); what still passes -4 dBFS there is
# the master compressor's to hold (fmod_builder.js masterCeiling, 2026-12-20).
PATH_GAIN_STEP_DB = [[0, -80], [.05, -38], [.2, -27], [.35, -24.5], [.55, -21.7], [.75, -14.5], [.875, -9], [.95, -8],
                     [1, -7.5]]
# The low hum sits about 2 dB over the room tone at the stage-2 entry (-39 dB RMS against -41) and -31 dB at F 5 in
# sight: a faint continuous layer, so a still Relay stays audible between steps.
PATH_GAIN_HUM_DB = [[0, -80], [.05, -46], [.2, -32], [.55, -18], [.75, -13], [1, -6]]
# W1 ballast groan (RELAY §9.2): the room-tone hum sags under a warning burst, driven by WarnBurst only.
# 50_lamp_territory.md 2.8, M6 (Red's 12-18 round, A + B; numbers 游戏视觉's to sign): each sag drops the hum 15 dB and
# 150 cents, held with it (Groan 1); a warning episode's first burst cuts it out for its dropout (Groan 2, about -30 dB,
# WarnPhase). Was -5 dB / -70 cents.
GROAN_PITCH = [[0, 0], [1, -1.5], [2, -1.5]]      # semitones
GROAN_DB = [[0, 0], [1, -15], [2, -30]]

DAMP = {  # Dampness 0-1 on the player's step layers; 0.4 = ordinary Level 0 carpet
    "moist": [[0, -80], [.15, -40], [.4, -14], [.7, -6], [1, -3]],
    "peel": [[0, -80], [.3, -40], [.5, -16], [.8, -8], [1, -6]],
    "squish": [[0, -80], [.7, -80], [.8, -20], [.9, -8], [1, -3]],
}


DOOR3D = dict(spatial=True, min=1.0, max=26.0, extent=130, bus="Mechanism", bank="SFX")
LOCK3D = dict(spatial=True, min=.4, max=14.0, extent=100, bus="Mechanism", bank="SFX")   # a keyhole heard up close
# The steel EXIT door (C22), from the NRT renders (2026-10-22, fmod_check exit_door): the bar 0.8 m from the ears is about
# 3 dB over the wooden lever handle there; the close 1.5 m behind in the Stair zone about 8 dB over the steps, 2.5 dB
# over the wooden latch it replaces.
EXIT_BAR_DB, EXIT_CLOSE_DB = 0.0, 0.0
# HUD B's UI cues, per master, from the NRT renders (2026-10-22, fmod_check hud): the 10-14 masters keep the review's
# order (knock and tug loudest, land between, flight swish and padlock drop softest) and are lifted to sit under the
# player's steps: knock -3, tug -4, land -8, build -12, drop -15, flight -17 dB against a step's loudest 50 ms.
HUD_DB = dict(pickup_takeoff=6.0, pickup_land=4.0, lock_tug=0.0, lock_shake=0.0, unlock_drop=10.0, broken_build=2.0,
              broken_knock=-2.0)
LOCK_DB = -18.0   # the keyhole is 0.45 m from the shot camera: about 3 dB over the player's steps (NRT 2026-10-22)
PADLOCK_DB = LOCK_DB   # the EXIT's unlock cut: its padlock hangs where the door's lock beats were, 0.45 m from the shot camera
EXIT_CUT_DB = -8.0     # the cut's chain: one part at a time on its own frame, 4-8 dB under Door/ExitChainDrop's chain layers
SASH_DB = -10.0        # C12's pry is the quiet way through a window (8 m against the pane's 40 m)
RUN3D = dict(spatial=True, min=1.5, max=30.0, extent=60, bus="Mechanism", bank="SFX")   # extent 60: its side reads (audit space-5)   # a Run! room's devices, at RunDevicePoint
RUN_DB = -4.0
# The in-game phone (声音设计 2026-12-03, Documentation/research/phone_sound/10_research.md). The handset's sounds play at the
# hand (2D) on the Phone bus, which the reading pause leaves live; the cradle and charger sit at the outlet on Mechanism.
# Levels from the NRT renders (fmod_check phone): see PHONE_DB's note in the research file, section 6.
PHONE3D = dict(spatial=True, min=.5, extent=40, bus="Mechanism", bank="SFX")   # a small thing on the floor by the outlet
# Red's 12-18 round (A + B): hiding's sounds at the spot (the listener sits half a metre inside a closet) and the starved ballast.
HIDE3D = dict(spatial=True, min=.4, max=16.0, extent=60, bus="Foley", bank="SFX")
HIDE_DB = dict(shut=1.0, knob=-14.0, unlatch=-6.0, settle=-13.0, desk=0.0, yank=0.0, crouch=-6.0, creak=0.0, coats=-13.0)
# The wardrobe's door moving by itself (2026-12-20) is meant to be noticed from across the reception: heard to about 12 m, and
# never a warning of the Relay (dry, small, once).
CREAK3D = dict(spatial=True, min=1.2, max=20.0, extent=60, bus="Foley", bank="SFX")
BALLAST_DB = -9.0
# Red's mix of 2026-12-19 22:52 (the mixer page), per layer; measured on NRT against the mix's own levels (red_mix/levels.py).
# Door layers against the hit and the rip they join (+3, +3, -4 dB, loudest 0.1 s), the body's against its walking step (-6, -2, -3),
# the yank's bend +3 over the yank; the hum keeps its old loudness, half of it now a real transformer.
GAP_DB = dict(splinter=1.0, kick=.5, loose=-5.0, bend=-5.0, drone=-8.5, coil=-3.5, rattle=6.0, squeeze=7.0, lean=7.0,
              contactor=8.5, grab=7.5, switch=-8.0, tube=-7.5, disk=-19.5,
              roll=0.0, casters=0.0, bump=0.0, steel=-6.0, shove=0.0, pullgrab=0.0, drag=0.0, knee=0.0)
# The black and white round the Relay (Red 2026-12-20: 「甲 翻牌」; FrontRoomsWarnSound): per layer, set on NRT against the sketch Red chose
# (FrontRoomsSoundWork/warn_sound: the front passing over the player about -29 LUFS, the screen turning about -30, the old set at rest about
# -39, the room tone -39, the Relay's steps 6 dB or more over them in 150-600 Hz).
WARN_DB = dict(patch=-15.0, far=-22.0, edge=-15.0, glass=-7.0, static=-15.5, hum=-15.5, whine=-15.5, creak=-11.0, groan=-9.0, channel=-9.0)
# Patch, Far: a level the game works out from the walking distance and the doors (0..1 = -80..0 dB on the curve below). Screen: the flips
# on the glass (0..1 each step) and the height of the row now turning (0 bottom, low and dull .. 1 top, high and bright).
TURN_DB = [[0, -80], [0.02, -34], [0.05, -26], [0.1, -20], [0.2, -14], [0.35, -9.1], [0.5, -6], [0.7, -3.1], [1, 0]]
TURN_HEIGHT_PITCH = [[0, -8], [1, 5]]
# The spreading's doors (NRC Canada, 1990s office walls: a door as operated, with its undercut, takes about 20 dB, nearly flat; two doors about 34;
# an open doorway or a corner about 6; concrete walls pass nothing above 250 Hz, so the flips are never heard through one). W/spread3d/research/walls_1990.md
TURN_OCCLUSION_DB = [[0, 0], [.3, -6], [.55, -20], [.85, -34], [1, -40]]
TURN_HP = 1000      # Hz, 24 dB (甲 层层: 520 let the far steps lose their 6 dB, measured in spread3d): the flips stay out of the Relay's steps (150-600 Hz keeps 6 dB or more for the steps)
TURN_HEIGHT_CUTOFF = [[0.0, 1100], [0.0833, 1346], [0.1667, 1648], [0.25, 2017], [0.3333, 2469], [0.4167, 3023], [0.5, 3700], [0.5833, 4502], [0.6667, 5477], [0.75, 6663], [0.8333, 8107], [0.9167, 9863], [1, 12000]]
# The aged screen (FrontRoomsWarnLook.AgeClock / AgeSeconds): the room heard through an old set's small speaker as the picture's rows age,
# the low end going first (the bottom rows), the highs later (the top), as the sketch's band-by-band ageing did. On the AMB and Foley buses
# only: the Relay, the doors, the screens and the menus stay whole. Global, so every frame of it renders in FMOD.
OLD_TUBE = dict(param="OldTube", buses=["AMB", "Foley"], highpass=[[0.0, 20], [0.0267, 20], [0.0533, 20], [0.08, 20], [0.1067, 20], [0.1333, 20], [0.16, 20], [0.1733, 27], [0.1867, 35], [0.2, 47], [0.2133, 62], [0.2267, 83], [0.24, 110], [0.2533, 132], [0.2667, 159], [0.28, 191], [0.2933, 229], [0.3067, 275], [0.32, 330], [0.3333, 351], [0.3467, 374], [0.36, 398], [0.3733, 424], [0.3867, 451], [0.4, 480], [0.5, 480], [0.6, 480], [0.7, 480], [0.8, 480], [0.9, 480], [1, 480]], lowpass=[[0.0, 22000], [0.0667, 22000], [0.1333, 22000], [0.2, 22000], [0.2667, 22000], [0.3333, 22000], [0.4, 22000], [0.4167, 19291], [0.4333, 16915], [0.45, 14832], [0.4667, 13006], [0.4833, 11404], [0.5, 10000], [0.5167, 8967], [0.5333, 8041], [0.55, 7211], [0.5667, 6466], [0.5833, 5799], [0.6, 5200], [0.6133, 4957], [0.6267, 4725], [0.64, 4503], [0.6533, 4293], [0.6667, 4092], [0.68, 3900], [0.7333, 3900], [0.7867, 3900], [0.84, 3900], [0.8933, 3900], [0.9467, 3900], [1, 3900]])
# An office chair: how far a push carries, and how loud a speed is (Speed and Impact are 1 at 1.6 m/s; BumpMinSpeed is 0.1).
CHAIR3D = dict(spatial=True, min=1.0, max=14.0, extent=60, bus="Mechanism", bank="SFX")
CHAIR_SPEED_DB = [[0, -80], [.04, -34], [.15, -20], [.4, -9], [.7, -3], [1, 0]]
CHAIR_HIT_DB = [[0, -30], [.1, -22], [.3, -11], [.6, -4], [1, 0]]
# The stereo panner already drops a source straight behind the ears about 7 dB (NRT probe 2026-12-18): Rita's "it was behind
# you". Behind, the steps get those dB back and turn darker instead (the shelf on Relay/Footstep): behind reads, never quieter.
BEHIND_BACK = [dict(prop="volume", param="Behind", points=[[0, 0], [1, 6.5]])]
# Voices (audit mix-1, cost-1, pkg-3, 2026-12-20): player builds mix 64 real voices (FMODStudioSettings.asset, Default platform).
# FMOD Studio's event macros as its scripting model names them (EventAutomatableProperties, probed 2026-12-20): priority, an int
# 0..4 with Medium 2 the default; maxVoices (Max Instances, 65 = infinite); voiceStealing. Measured on NRT with 2 real voices
# (audit_fix/probe/prio.py): an event at 0 never takes a voice from the default's, so 0 is Lowest and 4 Highest (the UI's order).
# The Relay's own sounds are never the voices FMOD drops (the black and white's Turn* events keep the default: the 3D spread's).
PRIORITY = dict(Lowest=0, Low=1, Medium=2, High=3, Highest=4)
RELAY_VOICE = dict(priority=PRIORITY["Highest"])
# What the Relay's body does besides walking (the ceiling, a door frame, a shut door it leans on): heard exactly as its steps are
# (PathGain from the path, Occlusion the muffle, Behind darker), so it never says "near" through a wall.
RELAY_BODY3D = dict(spatial=True, min=1.5, max=60.0, rolloff=4, extent=60, bus="Relay", bank="SFX", **RELAY_VOICE,
                    params=["Occlusion", "PathGain", "Behind"], occlusion=True,
                    shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]),
                    masterAuto=[dict(prop="volume", param="PathGain", points=PATH_GAIN_STEP_DB)])
TERMINAL3D = dict(spatial=True, min=.8, max=14.0, extent=60, bus="ScreenSet", bank="SFX")
PHONE_DB = dict(raise_=-24.0, lower=-25.5, key=-18.0, read_open=-15.0, read_close=-20.5, beep=-11.5, dock=-4.5, hum=-3.5,
                unplug=-11.0)

# Stream double doors (FrontRoomsDoorSound Mode.Stream): one instance per leaf, Leaf = Lead (left hinge) or
# Follow (right). The two pools are disjoint recorded moments (recorded_library.build_stream_doors), so a pair
# never plays one take twice, and the Follow starts 28 ms late: two leaves of one push, not one sound doubled.
FOLLOW_DELAY = .028


# RELAY 9.4's lock-on cue: was -32 / -33.5 (3-6 dB over the room tone); B3 (Red 12-19 09:00) asks at least +6 dB over the room
# in the laptop band (150 Hz high-pass), measured once on NRT (c10/chase/checks): +7 dB.
LOCKON_THUNK_DB, LOCKON_CHIME_DB = -25, -26.5
# B3 (2026-12-19): the chase's start from the Relay's body, the 2D bed, W1's wall; measured on NRT (c10/chase/checks).
CHASE_FULL_DB, CHASE_SHORT_DB, CHASE_BED_DB = 11.0, 10.0, -3.2
# 12-19 10:5x, the wall as painted peel (tearing, chips on carpet): the shed is brighter than the gypsum settle was, so -2 (was +4)
# keeps the trace's reach: +15 within 6 m, about 0 at 12 m, nothing by 14 m (laptop band, c10/chase/checks).
WALL_CRACK_DB, WALL_SETTLE_DB = 0.0, -2.0
# The body's own path curve: the steps' below PathGain 0.55, 1 dB more at 0.55 (so 12-15 m in sight keep +6 dB over the
# player's sprint with a margin), flatter above 0.75 (F 6 m), so a start within 3 m peaks near -4 dBFS, not at full scale
# (NRT, c10/chase/checks/check3.txt: -1.4 dBFS at 3 m on the steps' curve).
CHASE_PATH_DB = [[0, -80], [.05, -38], [.2, -27], [.35, -24.5], [.55, -20.7], [.75, -14.5], [.875, -11.5], [.95, -10.5], [1, -10]]
# PathGain = the wall's own reach, 0 by 15 m of path; flat near the top, so a settle 3 m away peaks near -5 dBFS, not at full scale
# (the demo's first pass, c10/chase/demos: a settle at 3 m reached 0 dBFS on [.75, -4], [1, 0]).
WALL_PATH_DB = [[0, -80], [.05, -34], [.25, -20], [.5, -11], [.75, -6], [1, -5]]


def leaf_tracks(name, takes, start=0.0, volume=0.0, follow_db=-2.0, **kw):
    """Odd-numbered takes (_01, _03 ...) on a Lead track, even on a Follow track 28 ms later and follow_db quieter.
    Two tracks, not two overlapping instruments on one, so FMOD never crossfades them."""
    lead, follow = takes[0::2], takes[1::2] or takes
    return [dict(name=name + " Lead", sounds=[dict(files=lead, cond=[["Leaf", "Lead"]], start=start, volume=volume,
                                                   **kw)]),
            dict(name=name + " Follow", sounds=[dict(files=follow, cond=[["Leaf", "Follow"]], start=start + FOLLOW_DELAY,
                                                     volume=volume + follow_db, **kw)])]


SPEC = {
    "eventRoots": ["Ambience", "Mechanism", "Foley", "Relay", "Subjective", "Music", "UI", "Screen", "Phone"],
    "params": {
        # global
        "Tension": dict(min=0, max=1, isGlobal=True),
        "Zone": dict(labels=["Low", "Standard", "Tall", "Office", "Stair", "Corridor"], isGlobal=True, initial=1),   # append-only
        "Tier": dict(min=0, max=4, discrete=True, isGlobal=True),
        # local, reused across events
        "Openness": dict(min=0, max=1),
        "AngularVelocity": dict(min=0, max=1),
        "Impact": dict(min=0, max=1),
        "Damage": dict(min=0, max=1),
        "Stage": dict(min=0, max=4, discrete=True),
        "DoorType": dict(labels=["Wood", "Steel"]),
        "Progress": dict(min=0, max=1),
        "Level": dict(min=0, max=1, initial=1),
        "Stamina": dict(min=0, max=1, initial=1),
        "Proximity": dict(min=0, max=1),
        "PathGain": dict(min=0, max=1, initial=1),
        "Groan": dict(min=0, max=2),
        "Arousal": dict(min=0, max=1),
        "Occlusion": dict(min=0, max=1),
        "Behind": dict(min=0, max=1),
        "Dampness": dict(min=0, max=1, initial=.4),
        "Surface": dict(labels=["Carpet", "CarpetTile", "Metal", "VCT"]),
        "Gait": dict(labels=["Walk", "Run", "Stop"]),
        "RelayGait": dict(labels=["Walk", "Run", "Drag"]),
        "ChaseCue": dict(labels=["Full", "Short"]),
        "WallKind": dict(labels=["Crack", "Settle"]),
        "Swing": dict(labels=["Quick", "Slow"]),
        "Speed": dict(min=0, max=1),
        "ChairHit": dict(labels=["Soft", "Steel"]),
        "Spot": dict(labels=["Closet", "Desk"]),
        "Pulled": dict(labels=["No", "Yes"]),
        "TurnStep": dict(labels=["Paper", "Colour", "Contact", "Still"]),   # a pixel: its own colour, red green blue, black or white, still
        "Amount": dict(min=0, max=1),
        "Paper": dict(min=0, max=1), "Colour": dict(min=0, max=1), "Contact": dict(min=0, max=1), "Still": dict(min=0, max=1),
        "Height": dict(min=0, max=1),
        "Age": dict(min=0, max=1),
        "Bulge": dict(min=0, max=1),
        "OldTube": dict(min=0, max=1, isGlobal=True),
        "FixtureEvent": dict(labels=["Strike", "Tick", "Pop"]),
        "Leaf": dict(labels=["Lead", "Follow"]),
        # Red 2026-12-20 (the lamps step back, the air comes forward): a ceiling diffuser's own strength (0.6-1, from the cell) and its recording
        "Flow": dict(min=0, max=1, initial=1),
        "VentTake": dict(labels=["A", "B", "C"]),
        # S2: the station TV's level and top end from the path to the set (FrontRoomsScreenSound), in dB and Hz
        "BeaconGain": dict(min=-80, max=0, initial=0),
        "BeaconCutoff": dict(min=100, max=22000, initial=22000),
    },
    "buses": [
        dict(name="AMB", volume=-2), dict(name="Hum", parent="AMB"), dict(name="Air", parent="AMB", volume=-4),
        dict(name="SFX"), dict(name="Foley", parent="SFX", volume=-2), dict(name="Mechanism", parent="SFX"),
        dict(name="Relay", parent="SFX"), dict(name="Subjective", volume=-2), dict(name="Music", volume=-3),
        dict(name="UI", volume=0),   # only HUD B's cues use it (their levels are per event)
        dict(name="Screen", parent="SFX"),
        dict(name="ScreenSet", parent="Screen"),   # the sets in the room (TV, terminal): a reverb send; the 2D look sounds stay dry on Screen (audit space-6)
        dict(name="Phone", parent="SFX"),   # the handset in the hand: live through the reading pause (EXAMINE holds Foley)
    ],
    "reverb": dict(name="Room Reverb", sends={"Foley": -14, "Mechanism": -10, "Relay": -8, "Phone": -14, "ScreenSet": -12},
                   # decay (ms) / wet (dB) per Zone label: Low, Standard, Tall, Office, Stair (painted block and steel
                   # pan stairs, a two-storey shaft: a long, bright, wet tail; C22 / look A, 2026-10-22), Corridor (a Run!
                   # room: painted block, service VCT, a painted soffit at 2.9 m; CR-S2, 2026-10-31)
                   decay=[[0, 430], [1, 500], [2, 1400], [3, 380], [4, 1700], [5, 1000]],
                   wet=[[0, -12], [1, -10], [2, -6], [3, -15], [4, -3], [5, -6]]),
    "vcas": {"VCA Music": ["Music"], "VCA SFX": ["SFX", "Subjective", "UI"], "VCA Ambience": ["AMB"]},
    "banks": ["Ambience", "SFX", "Music"],
    "oldTube": OLD_TUBE,
    "events": [
        # ---------------------------------------------------------- ambience
        dict(path="Ambience/HumBed", bus="Hum", bank="Ambience", params=["Tension", "Groan", "Zone"], ahdsr=[1500, 2000],
             note="Room-tone hum. Global Tension fades in a detuned layer (120 vs 118.5 Hz) whose beating is the danger cue. "
                  "Groan (0-1, from WarnBurst only) is the ballast brown-out under a warning burst: -5 dB, -70 cents. "
                  "Red 2026-12-20 「灯光的噪声有一点太重了，有点影响听力」: the Hum layer -7 dB (-17 to -24), a further -6 dB in the stairwell, "
                  "and a fixed -8 dB high shelf at 3.5 kHz on the event for its 5.2 / 7.1 kHz whine. The Beat and its Tension curve are untouched.",
             masterAuto=[dict(prop="volume", param="Groan", points=GROAN_DB)],
             shelf=dict(param="Groan", freq=3500, points=[[0, -8], [2, -8]]),
             tracks=[dict(name="Hum", sounds=[dict(files=[rec("Ambience/amb_hum_bed_loop.wav")], loop=True, volume=HUM_DB,
                                                   auto=[dict(prop="pitch", param="Groan", points=GROAN_PITCH)])],
                          auto=[dict(prop="volume", param="Zone", points=[[0, 0], [3, 0], [4, -6], [5, 0]])]),
                     dict(name="Beat", sounds=[dict(files=[rec("Ambience/amb_hum_beat_loop.wav")], loop=True, volume=-17,
                                                    auto=[dict(prop="pitch", param="Groan", points=GROAN_PITCH)])],
                          auto=[dict(prop="volume", param="Tension", points=[[0, -60], [.35, -20], [1, -1]])])]),
        dict(path="Ambience/AirBed", bus="Air", bank="Ambience", params=["Zone"], ahdsr=[2000, 2000],
             note="Recorded room tone (50 Hz mains notched out so it never beats against the 120 Hz hum). "
                  "Hallway air everywhere; the large-space air (the same CC0 tone, slowed) takes over in Tall zones. "
                  "The stairwell (Stair) is quieter: no carpet hall, a little of the slow large air for the shaft.",
             tracks=[dict(name="Hall", sounds=[dict(files=[rec("Ambience/amb_air_hall_loop.wav")], loop=True, volume=-6)],
                          auto=[dict(prop="volume", param="Zone", points=[[0, 0], [1, 0], [2, -14], [3, -80], [4, -80], [5, -2]])]),
                     dict(name="Large", sounds=[dict(files=[rec("Ambience/amb_air_large_loop.wav")], loop=True, volume=-6)],
                          auto=[dict(prop="volume", param="Zone", points=[[0, -40], [1, -24], [2, 0], [3, -40], [4, -80], [5, -40]])]),
                     dict(name="Office", sounds=[dict(files=[rec("Ambience/amb_air_office_loop.wav")], loop=True, volume=-8)],
                          auto=[dict(prop="volume", param="Zone", points=[[0, -80], [2, -80], [3, 0], [4, -80], [5, -80]])]),
                     dict(name="Stair", sounds=[dict(files=[rec("Ambience/amb_air_stair_loop.wav")], loop=True, volume=-6)],
                          auto=[dict(prop="volume", param="Zone", points=[[0, -80], [3, -80], [4, 0], [5, -80]])])]),
        dict(path="Ambience/NorthDoorLeak", spatial=True, min=1.0, max=9.0, bus="Air", bank="Ambience", ahdsr=[1500, 1500],
             note="Air through the gap of the stairwell's far door, while the listener is in X and the door is not locked: "
                  "the door reads as one that leads somewhere, not a locked one.",
             tracks=[dict(name="Leak", sounds=[dict(files=[rec("Ambience/amb_door_leak_loop.wav")], loop=True, volume=-4)])]),
        dict(path="Ambience/NorthDoorWhistle", spatial=True, min=1.0, max=12.0, bus="Air", bank="Ambience",
             note="The gap whistles for a moment, every 9 to 20 s of the leak.",
             tracks=[dict(name="Whistle", sounds=[dict(files=lib("Ambience/amb_door_whistle"), volume=-10, randVol=2)])]),
        dict(path="Ambience/FarDoorSlam", bus="Air", bank="Ambience",
             note="A door shuts far below, at most once per stairwell (FrontRoomsSoundDirector.UpdateStairwell). The takes are wet: "
                  "the Air bus has no reverb send, so the Stair zone does not add a second room.",
             tracks=[dict(name="Slam", sounds=[dict(files=lib("Ambience/amb_far_door"), volume=-12, randPitch=1)])]),
        dict(path="Ambience/Fixture", spatial=True, min=.5, max=9.0, rolloff=0, extent=140, bus="Hum", bank="Ambience", params=["Level"],
             ahdsr=[40, 120], note="One per lit fixture near the listener (4 voices, started 0.53 s apart so the same loop never sums in phase). "
                  "Level = the lamp's brightness this frame. -28 dB: measured in-game 2026-10-02, 6 lamps at -16 were louder than the footsteps. "
                  "-34 dB and a fixed -8 dB shelf at 3.5 kHz since Red's 2026-12-20 round (the lamps step back, the air comes forward).",
             shelf=dict(param="Level", freq=3500, points=[[0, -8], [1, -8]]),
             tracks=[dict(name="Hum", sounds=[dict(files=[rec("Ambience/amb_fixture_close_loop.wav")], loop=True, volume=FIXTURE_DB)],
                          auto=[dict(prop="volume", param="Level", points=[[0, -60], [.05, -30], [1, 0]])])]),
        dict(path="Ambience/FixtureEvent", spatial=True, min=.5, max=14.0, rolloff=0, extent=100, bus="Hum", bank="Ambience",
             params=["FixtureEvent"],
             tracks=[dict(name="Strike", sounds=[dict(files=lib("Ambience/amb_fixture_strike") + lib("Ambience/amb_fixture_strike_b"), randPitch=.6, volume=-4,
                                                      cond=[["FixtureEvent", "Strike"]])]),
                     dict(name="Tick", sounds=[dict(files=lib("Ambience/amb_fixture_tick") + lib("Ambience/amb_fixture_tick_b"), randPitch=1,
                                                    cond=[["FixtureEvent", "Tick"]], volume=-6)]),
                     dict(name="Pop", sounds=[dict(files=files("Ambience/amb_fixture_pop", 2),
                                                   cond=[["FixtureEvent", "Pop"]])])]),
        dict(path="Ambience/BallastStarve", spatial=True, min=.5, max=12.0, rolloff=0, extent=140, bus="Hum", bank="Ambience",
             ahdsr=[150, 600], note="Red's 12-18 round (游戏视觉's lamp proposal 2.1/2.3): a starved ballast buzzing at the room set's lamps "
                  "through a warning episode's first sag (WarnPhase sag to home); never 2D. Synthesized on the room's mains.",
             tracks=[dict(name="Buzz", sounds=[dict(files=[rec("Ambience/amb_ballast_starve_loop.wav")], loop=True, volume=BALLAST_DB)])]),
        # Red 2026-12-20 「这样玩家可以听到比如说通风管道等其他环境声」: the building's air. Ceiling diffusers placed by the map's own cells
        # (FrontRoomsVentSound.Diffusers: one built cell in five), a far air handler under everything, water in a pipe behind the wall now and
        # then. All CC0 recordings, steady, no ticks or knocks (nothing that could pass for a cue). Never in the stairwell.
        dict(path="Ambience/Vent", spatial=True, min=1.0, max=10.0, rolloff=0, extent=120, bus="Air", bank="Ambience",
             params=["Zone", "Flow", "VentTake"], ahdsr=[2500, 2500],
             note="A ceiling diffuser's airflow (FrontRoomsVentSound: the nearest 2, 3 in Tall zones, in the listener's room set, started out of phase). "
                  "Flow (0.6-1 from the cell) sets its level and pitch; VentTake picks one of three CC0 vents. Darkened above 1 kHz: the hall air brings the hiss.",
             shelf=dict(param="Flow", freq=1000, points=[[0, VENT_SHELF], [1, VENT_SHELF]]),
             tracks=[dict(name="Air", sounds=[dict(files=[rec("Ambience/amb_vent_diffuser_%s_loop.wav" % k)], loop=True, volume=VENT_DB + VENT_TAKE[k],
                                                   cond=[["VentTake", k.upper()]],
                                                   auto=[dict(prop="pitch", param="Flow", points=[[0, -1], [1, 1]])]) for k in "abc"],
                          auto=[dict(prop="volume", param="Flow", points=[[0, -4], [1, 0]]),
                                dict(prop="volume", param="Zone", points=[[0, 0], [1, 0], [2, -2], [3, 0], [4, -80], [5, -3]])])]),
        dict(path="Ambience/AirHandler", bus="Air", bank="Ambience", params=["Zone"], ahdsr=[3000, 3000],
             note="The building's air handler, far off: a low, steady machine weight under the halls (2D, under 500 Hz). Off in the stairwell.",
             tracks=[dict(name="Rumble", sounds=[dict(files=[rec("Ambience/amb_vent_rumble_loop.wav")], loop=True, volume=HANDLER_DB)],
                          auto=[dict(prop="volume", param="Zone", points=[[0, 0], [1, 0], [2, 2], [3, -2], [4, -80], [5, -3]])])]),
        dict(path="Ambience/Pipe", spatial=True, min=1.0, max=7.0, extent=90, bus="Air", bank="Ambience", params=["Zone"], ahdsr=[3000, 3000],
             note="Water running in a pipe behind a wall, muffled, at a few of the map's cells (FrontRoomsVentSound.Pipes; the nearest one, in the room set).",
             tracks=[dict(name="Flow", sounds=[dict(files=[rec("Ambience/amb_pipe_flow_loop.wav")], loop=True, volume=PIPE_DB)],
                          auto=[dict(prop="volume", param="Zone", points=[[0, 0], [3, 0], [4, -80], [5, 0]])])]),
        # ---------------------------------------------------------- door modules
        dict(path="Mechanism/Door/Handle", **DOOR3D, max_=20.0,
             tracks=[dict(name="Handle", sounds=[dict(files=lib("Door/door_handle_press"), randPitch=1, randVol=1.5)])]),
        dict(path="Mechanism/Door/Unlatch", **DOOR3D,
             tracks=[dict(name="Latch", sounds=[dict(files=lib("Door/door_unlatch_bolt") + lib("Door/door_unlatch_bolt_b"), randPitch=1, volume=-4)])]),
        dict(path="Mechanism/Door/Swing", **DOOR3D, params=["AngularVelocity", "Openness"], ahdsr=[15, 120],
             note="The map door's swing bed: silent for now. The synthetic closer hiss and the BigSoundBank creak loop "
                  "are gone (Red: wooden doors, no closer, no cliche creak; DOOR_FOLEY_SEGMENTS §3.5). The real swing "
                  "bed is cut from Freesound 683823 once it is downloaded (approved 10-22).",
             tracks=[]),
        dict(path="Mechanism/Door/StopLimit", **DOOR3D, params=["Impact"],
             note="Only a real impact at the open limit: a door broken or driven into the wall. A12 doors ease into their "
                  "stop at zero speed, so the code never fires this on an ordinary open. All wooden (843829); the steel "
                  "341176 hits and the creak-file bump are gone.",
             masterAuto=[dict(prop="volume", param="Impact", points=[[0, -4], [1, 0]])],
             tracks=[dict(name="Soft", sounds=[dict(files=[rec(f) for f in files("Door/door_stop_soft", 2)],
                                                    cond=[["Impact", 0, .5]], volume=-10,
                                                    auto=[dict(prop="pitch", param="Impact", points=[[0, -1.5], [1, 1.5]])])]),
                     dict(name="Hard", sounds=[dict(files=lib("Door/door_stop_med"), cond=[["Impact", .5, 1]], volume=-2,
                                                    auto=[dict(prop="pitch", param="Impact", points=[[0, -1.5], [1, 1.5]])])])]),
        dict(path="Mechanism/Door/LatchStrike", **DOOR3D, params=["Impact"],
             note="A shut leaf lands and latches: fired on MapWorld.DoorLatched (or the stairwell's NorthDoorLatched), "
                  "never at a push-through crossing. Impact from the leaf's speed just before contact. Wooden only "
                  "(843829): no air whump, no steel slam, no mislabelled 'soft' takes.",
             masterAuto=[dict(prop="volume", param="Impact", points=[[0, -4], [1, 0]])],
             tracks=[dict(name="Normal", sounds=[dict(files=lib("Door/door_latch_norm") + lib("Door/door_latch_norm_b"), cond=[["Impact", 0, .66]],
                                                      volume=-4, randPitch=1)]),
                     dict(name="Slam", sounds=[dict(files=[rec(f) for f in files("Door/door_latch_slam", 2)],
                                                    cond=[["Impact", .66, 1]], randPitch=1)])]),
        dict(path="Mechanism/Door/ExitBar", **DOOR3D, max_=24.0,
             note="The stairwell EXIT door's crash bar (C22 Kit_ExitDevice_Crossbar; Red 10-22: real steel-door Foley), "
                  "on DoorHandleTurned from the maze side: the touch bar clacks home and draws the latch itself, so no "
                  "Unlatch follows. 341176 (klangfabrik, CC0).",
             tracks=[dict(name="Bar", sounds=[dict(files=lib("Door/door_exitbar"), randPitch=.5, volume=EXIT_BAR_DB)])]),
        dict(path="Mechanism/Door/ExitClose", **DOOR3D, params=["Impact"],
             note="The steel EXIT door shuts behind the player on its closer and latches (DoorLatched on map.ExitDoor, "
                  "SealExit): the latch bolt into the steel strike, then the leaf seats. 341176's two closer-speed shuts, "
                  "their stairwell tail cut 0.6 s in (the Stair zone adds the room). Impact from the leaf's speed.",
             masterAuto=[dict(prop="volume", param="Impact", points=[[0, -2], [1, 0]])],
             tracks=[dict(name="Close", sounds=[dict(files=lib("Door/door_exitshut"), randPitch=.5, volume=EXIT_CLOSE_DB)])]),
        dict(path="Mechanism/Door/ExitCloser", **DOOR3D, max_=18.0,
             note="A steel stairwell door going home on its closer, from the start of its shut up to the latch (ExitClose). 427110.",
             tracks=[dict(name="Closer", sounds=[dict(files=lib("Door/door_exit_closer"), volume=-5, randPitch=.3)])]),
        dict(path="Mechanism/Door/EaseClick", **DOOR3D, max_=14.0,
             note="RELAY 10, V5: the soft latch click of an EASE. Inert until the map raises the verb.",
             tracks=[dict(name="Click", sounds=[dict(files=lib("Door/door_ease_click"), randPitch=.5, randVol=1)])]),
        dict(path="Mechanism/Door/FastSwing", **DOOR3D, max_=30.0,
             note="RELAY 10, V5: BARGE and SLAM swing in 0.3 s. Inert until the map raises the verb.",
             tracks=[dict(name="Swing", sounds=[dict(files=lib("Door/door_fast_swing"), randPitch=.6, randVol=1)])]),
        dict(path="Mechanism/Door/SlamBang", **DOOR3D, max_=40.0,
             note="RELAY 10, V5: SLAM's frame bang and its settle rattle. Inert until the map raises the verb.",
             tracks=[dict(name="Bang", sounds=[dict(files=lib("Door/door_slam_frame"), volume=2, randPitch=.5)])]),
        dict(path="Mechanism/Door/NorthOpen", **DOOR3D, max_=24.0,
             note="The stairwell's far door leaves its frame: the handle moves, the heavy leaf is pulled.",
             tracks=[dict(name="Open", sounds=[dict(files=lib("Door/door_far_open"), randPitch=.5)])]),
        dict(path="Mechanism/Door/ExitChainTug", **DOOR3D, max_=24.0,
             note="A push on the locked EXIT (A13): the leaf stops on the chain round the crossbar, instead of Door/Locked.",
             tracks=[dict(name="Tug", sounds=[dict(files=lib("Door/door_exit_chain_tug"), randPitch=.5, randVol=1)])]),
        dict(path="Mechanism/Door/ExitChainDrop", **DOOR3D, max_=24.0,
             note="The floor key turns (map.ExitLockChanged, 0.87 s into the unlock shot): padlock, chain off the bar, down on the carpet.",
             tracks=[dict(name="Drop", sounds=[dict(files=lib("Door/door_exit_chain_drop"), randPitch=.5)])]),
        dict(path="Mechanism/Door/ExitChainSlip", **DOOR3D, max_=24.0,
             note="The EXIT's unlock micro cut scene (FrontRoomsExitUnlockCut.Cue Exit.ChainSlip, 0.93 s): the end link slips off "
                  "the shackle's toe and the free end falls. While the cut plays, ExitChainDrop stays silent.",
             tracks=[dict(name="Slip", sounds=[dict(files=lib("Door/door_exit_chain_slip"), volume=EXIT_CUT_DB - 4, randPitch=.5)])]),
        dict(path="Mechanism/Door/ExitChainRun", **DOOR3D, max_=24.0,
             note="The cut's Exit.ChainRun, twice: the chain off the crash bar (0.95 s, at the padlock), then hauled through the "
                  "staple (1.10 s) until the open padlock jams.",
             tracks=[dict(name="Run", sounds=[dict(files=lib("Door/door_exit_chain_run"), volume=EXIT_CUT_DB, randPitch=.5, randVol=1)])]),
        dict(path="Mechanism/Door/ExitChainSway", **DOOR3D, max_=18.0,
             note="The cut's Exit.ChainSway (U1 fall, 1.67 s, with the knock): the chain hanging from the staple sways along the "
                  "wall, damped in about a second by the knock's friction; clinks 0.25, 0.73 and 1.11 s after the cue, dying.",
             tracks=[dict(name="Sway", sounds=[dict(files=lib("Door/door_exit_chain_sway_u1"), start=.25, volume=EXIT_CUT_DB - 8,
                                                    randPitch=.3)])]),
        dict(path="Mechanism/Door/ExitChainFloor", **DOOR3D, max_=24.0,
             note="The cut's Exit.ChainFloor (U1 fall, 1.67 s): the tail's first link on the carpet, the last links lying down "
                  "along the wall's foot by about 2.5 s.",
             tracks=[dict(name="Floor", sounds=[dict(files=lib("Door/door_exit_chain_floor_u1"), volume=EXIT_CUT_DB - 2, randPitch=.5)])]),
        dict(path="Mechanism/Door/ExitChainHaul", **DOOR3D, max_=24.0,
             note="The U1 fall's second Exit.ChainRun (1.27 s, at the staple): the long side's weight runs the chain through the "
                  "staple for 0.40 s, faster and faster, into the padlock's knock.",
             tracks=[dict(name="Haul", sounds=[dict(files=lib("Door/door_exit_chain_haul"), volume=EXIT_CUT_DB, randPitch=.4)])]),
        dict(path="Mechanism/Door/ExitChainClink", **DOOR3D, max_=16.0,
             note="The U1 fall's Exit.ChainClink: a link of the hanging chain knocks the wall in the sway (at most 6; none in "
                  "the landed fall).",
             tracks=[dict(name="Clink", sounds=[dict(files=lib("Door/door_exit_chain_clink"), volume=EXIT_CUT_DB - 10, randPitch=.6,
                                                     randVol=1.5)])]),
        dict(path="Mechanism/Door/Locked", **DOOR3D,
             tracks=[dict(name="Rattle", sounds=[dict(files=lib("Door/door_locked_rattle"), randPitch=1, randVol=1.5)])]),
        dict(path="Mechanism/Door/Blow", spatial=True, min=1.0, max=36.0, extent=60, bus="Mechanism", bank="SFX", occlusion=True,
             shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]),
             params=["Damage", "Stage", "DoorType", "Occlusion", "Behind"],
             note="One Relay blow. Stage = the picture's stage (0 E .. 4 FINAL), DoorType = Wood or Steel, Damage = blow index / blows needed. "
                  "Heard by the Relay's path (FrontRoomsRelaySound.HeardWorld): Occlusion the shut openings on it but the struck leaf, "
                  "Behind darker, the path's extra length as volume; extent 60 so its side reads (audit space-2, space-5, space-9).",
             tracks=[dict(name="Impact", sounds=[dict(files=lib("Door/door_blow_hit"), cond=[["DoorType", "Wood"]], randPitch=1.5)]),
                     dict(name="ImpactSteel", sounds=[dict(files=lib("Door/door_blow_steel"), cond=[["DoorType", "Steel"]], volume=3, randPitch=1)]),
                     dict(name="Rattle", sounds=[dict(files=lib("Door/door_blow_rattle"), cond=[["Stage", 1, 4]], volume=-4, randPitch=1)]),
                     dict(name="Creak", sounds=[dict(files=lib("Door/door_blow_creak"), cond=[["Stage", 1, 4], ["DoorType", "Wood"]], volume=-5, randPitch=1)]),
                     dict(name="Wood", sounds=[dict(files=lib("Door/door_blow_splinter"), cond=[["DoorType", "Wood"]], volume=GAP_DB["splinter"], randPitch=1)])],
             trackAuto=BEHIND_BACK),
        dict(path="Mechanism/Door/BlowCrack", spatial=True, min=1.0, max=36.0, extent=60, bus="Mechanism", bank="SFX", occlusion=True,
             shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]), trackAuto=BEHIND_BACK,
             params=["Stage", "DoorType", "Occlusion", "Behind"],
             note="A new damage stage, on the picture's swap frame (D1, D2, FINAL). Crack, then the splinter tail (D2), then the screws (FINAL).",
             tracks=[dict(name="Crack", sounds=[dict(files=lib("Door/door_crack_wood"), cond=[["DoorType", "Wood"]], randPitch=1.5)]),
                     dict(name="Splinter", sounds=[dict(files=lib("Door/door_blow_split"), cond=[["Stage", 3, 4], ["DoorType", "Wood"]], volume=-2, randPitch=1)]),
                     dict(name="Screws", sounds=[dict(files=lib("Door/door_crack_screws"), cond=[["Stage", 4, 4], ["DoorType", "Wood"]], volume=-4, randPitch=1)]),
                     dict(name="Steel", sounds=[dict(files=lib("Door/door_crack_steel"), cond=[["DoorType", "Steel"]], randPitch=1)])]),
        dict(path="Mechanism/Door/Break", spatial=True, min=1.0, max=40.0, extent=60, bus="Mechanism", bank="SFX", occlusion=True,
             shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]), trackAuto=BEHIND_BACK,
             params=["Occlusion", "Behind"],
             note="Latch rips out and the pivots shear. The game fires StopLimit at Impact 1 when the leaf hits the wall, ThrowSeconds later.",
             tracks=[dict(name="Break", sounds=[dict(files=lib("Door/door_break_rip"), randPitch=1)]),
                     dict(name="Shear", sounds=[dict(files=lib("Door/door_break_shear"), volume=-2, randPitch=1)]),
                     dict(name="Kick", sounds=[dict(files=lib("Door/door_break_kick"), volume=GAP_DB["kick"], randPitch=.8)]),
                     dict(name="Loose", sounds=[dict(files=lib("Door/door_break_loose"), start=.45, volume=GAP_DB["loose"], randPitch=.8)])]),
        dict(path="Mechanism/Door/BrokenGrind", spatial=True, min=1.0, max=14.0, extent=60, bus="Mechanism", bank="SFX",
             note="A try at a broken door: the hanging leaf grinds on its bottom pivot.",
             tracks=[dict(name="Grind", sounds=[dict(files=lib("Door/door_broken_grind"), volume=-6, randPitch=1.5)])]),
        dict(path="Mechanism/Door/StreamOpen", **DOOR3D, params=["Leaf"],
             note="One leaf of the stream's flush wooden double door swinging open, 0 -> 88 deg in 0.9 s on a "
                  "smoothstep (still at both ends, fastest at 0.45 s). One instance per leaf at the leaf's centre. "
                  "Swing = a whole recorded swing (843829), Lead / Follow from disjoint pools, Follow 28 ms "
                  "late and 2 dB down: still muted, since 683823 (the door Red chose, 2026-10-22) has no swing bed "
                  "and a heavy leaf is nearly silent while it moves. Release = the pair leaving its stop, the latch "
                  "and push of 683823, once per pair (Lead only). No motor, "
                  "no creak loop, nothing at rest. A pair renders about -42 LUFS (momentary max) at 3 m (FMOD NRT, "
                  "2026-10-22), about 4 dB under the player's damp carpet walk (-38).",
             # Swing muted 2026-10-03 (Red: "sounds like a strong electrical current": the only moving-door takes needed
             # +37-40 dB of gain, so the hall noise came up with them). Restore once cleaner recordings replace them.
             tracks=leaf_tracks("Swing", lib("Door/door_stream_swing"), volume=-80, randPitch=.5, randVol=1.5) + [
                     dict(name="Release", sounds=[dict(files=lib("Door/door_title_release"), cond=[["Leaf", "Lead"]],
                                                       volume=-9, randPitch=.5)])]),   # carries the open (swing muted)
        dict(path="Mechanism/Door/StreamClose", **DOOR3D, params=["Leaf"],
             note="The terminal door: each leaf swings 88 -> 0 deg in 0.9 s and seats with no speed left. Same "
                  "swing pools as StreamOpen half a semitone down (muted), then the leaf landing in its frame at "
                  "0.876 s (Lead) / 0.904 s (Follow): the close of 683823, a large wooden door, from disjoint Lead / "
                  "Follow pools. No latch: StreamLock follows.",
             tracks=leaf_tracks("Swing", lib("Door/door_stream_swing"), volume=-80, pitch=-.5, randPitch=.5,
                                randVol=1.5) +
                    leaf_tracks("Seat", lib("Door/door_title_close") + lib("Door/door_title_close_b"), start=.876, volume=-8, randPitch=.5)),
        dict(path="Mechanism/Door/StreamLock", **DOOR3D, max_=30.0,
             note="Once per pair, after the terminal door's leaves come to rest and the game has shut it for good "
                  "(RoomStream.TerminalDoorShut): a held silence, then the lock from the far side at 0.55 s "
                  "(DOOR_FOLEY_SEGMENTS T-C4/T-C5): a deadbolt thrown (451139, kyles, CC0). The way back is gone.",
             tracks=[dict(name="Lock", sounds=[dict(files=lib("Door/door_title_deadbolt"), start=.55, volume=-4,
                                                    randPitch=.5)])]),
        # ---------------------------------------------------------- the unlock shot's lock (FrontRoomsDoorShot.Beat)
        dict(path="Mechanism/Lock/KeyInsert", **LOCK3D, note="The unlock shot: the key slid into the cylinder at 0.55 s, "
             "at the keyhole (347153, one take cut into its parts).",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Lock/lock_key_insert"), volume=LOCK_DB, randPitch=.3,
                                                   randVol=1)])]),
        dict(path="Mechanism/Lock/KeyTurn", **LOCK3D, note="The key's turn against the pins at 0.68 s.",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Lock/lock_key_turn"), volume=LOCK_DB, randPitch=.3,
                                                   randVol=1)])]),
        dict(path="Mechanism/Lock/BoltRetract", **LOCK3D, note="The bolt drawn back at 0.86 s: the commit, DoorUnlocked's "
             "frame, the bolt's jolt on screen.",
             tracks=[dict(name="Bolt", sounds=[dict(files=lib("Lock/lock_bolt_retract") + lib("Lock/lock_bolt_retract_b"), volume=LOCK_DB, randPitch=.3,
                                                    randVol=1)])]),
        dict(path="Mechanism/Lock/KeyWithdraw", **LOCK3D, note="The key pulled out at 0.90 s, or on a cancel.",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Lock/lock_key_withdraw"), volume=LOCK_DB - 3, randPitch=.3,
                                                   randVol=1)])]),
        dict(path="Mechanism/Lock/KnobTurn", **LOCK3D, note="A push-side door's knob turned at 0.92 s (468937).",
             tracks=[dict(name="Knob", sounds=[dict(files=lib("Lock/lock_knob_turn") + lib("Lock/lock_knob_turn_b"), volume=LOCK_DB, randPitch=.3,
                                                    randVol=1)])]),
        dict(path="Mechanism/Lock/KnobReturn", **LOCK3D, note="The knob springing back at 1.20 s (push side only).",
             tracks=[dict(name="Knob", sounds=[dict(files=lib("Lock/lock_knob_return"), volume=LOCK_DB - 3, randPitch=.3,
                                                    randVol=1)])]),
        # ---------------------------------------------------------- the EXIT's unlock micro cut scene (FrontRoomsExitUnlockCut.Cue)
        dict(path="Mechanism/Lock/PadlockKeyIn", **LOCK3D, note="The EXIT's 2 in laminated padlock (A13; 游戏视觉's unlock cut, "
             "research/unlock/20_design.md §7): the key in, five pin ticks 20 ms apart, one take from the first Unlock.PinTick "
             "(0.57 s). On the dressed EXIT the cut's events replace the door's lock beats.",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Lock/padlock_key_in"), volume=PADLOCK_DB, randPitch=.3, randVol=1)])]),
        dict(path="Mechanism/Lock/PadlockKeySeat", **LOCK3D, note="Unlock.KeySeat (0.68 s): the key's shoulder on the padlock's face.",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Lock/padlock_key_seat"), volume=PADLOCK_DB - 1, randPitch=.3,
                                                   randVol=1)])]),
        dict(path="Mechanism/Lock/PadlockKeyTurn", **LOCK3D, note="Unlock.KeyTurn (0.68 s, with the seat): the plug turns against "
             "the pins, 20 ms after the seat (Lock/KeyTurn's takes).",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Lock/lock_key_turn"), start=.02, volume=PADLOCK_DB - 3, randPitch=.3,
                                                   randVol=1)])]),
        dict(path="Mechanism/Lock/PadlockRelease", **LOCK3D, note="Unlock.ShackleRelease (0.86 s), the EXIT's commit: the laminated "
             "body drops off the shackle.",
             tracks=[dict(name="Release", sounds=[dict(files=lib("Lock/padlock_release"), volume=PADLOCK_DB + 6, randPitch=.3)])]),
        dict(path="Mechanism/Lock/PadlockSwivel", **LOCK3D, note="Exit.ShackleSwivel (0.88 s): the shackle swings out about its "
             "heel, the end link rides to its toe.",
             tracks=[dict(name="Swivel", sounds=[dict(files=lib("Lock/padlock_swivel"), volume=PADLOCK_DB - 4, randPitch=.5)])]),
        dict(path="Mechanism/Lock/PadlockKnock", **DOOR3D, max_=24.0, note="Exit.PadlockKnock (1.22 s): the open padlock jams "
             "against the staple, its body on the steel plate.",
             tracks=[dict(name="Knock", sounds=[dict(files=lib("Lock/padlock_knock"), volume=EXIT_CUT_DB + 2, randPitch=.5)])]),
        dict(path="Mechanism/Lock/PadlockTap", **DOOR3D, max_=18.0, note="Exit.PadlockTap (U1 fall, 1.28 s): the open padlock "
             "swings on the lower run and taps the wall, before it is hauled up to the knock.",
             tracks=[dict(name="Tap", sounds=[dict(files=lib("Lock/padlock_tap"), volume=EXIT_CUT_DB - 4, randPitch=.5)])]),
        # ---------------------------------------------------------- alarm devices (Relay v2 V7a / V7b; RELAY 9.4's Device row)
        dict(path="Mechanism/Alarm/FoilBell", spatial=True, min=2.0, max=40.0, extent=60, bus="Mechanism", bank="SFX",
             note="map.DeviceTripped with a foil: id (V7a, once per window and floor, inert until the profile's foil): the panel's "
                  "local bell at the window, a short ring and the gong's ring-out. Caption [WINDOW ALARM]. Synthesized gong + 757195.",
             tracks=[dict(name="Bell", sounds=[dict(files=lib("Alarm/alarm_foil_bell"), volume=-5, randPitch=.3)])]),
        dict(path="Mechanism/Alarm/DoorHorn", spatial=True, min=2.0, max=45.0, extent=40, bus="Mechanism", bank="SFX",
             note="map.DeviceTripped with an alarmdoor: id (V7b, once per door and floor, before the open; inert until the profile's "
                  "alarmDoor): the exit alarm's piezo horn, one 1.4 s blast at the horn over the door (2.242 m). Caption [DOOR ALARM].",
             tracks=[dict(name="Horn", sounds=[dict(files=lib("Alarm/alarm_door_horn"), volume=-9, randPitch=.2)])]),
        # ---------------------------------------------------------- Run! rooms (关卡设计's CR-2; research/room_visuals/20_run_emergency_power.md §4)
        # ---------------------------------------------------------- office chairs (游戏视觉's caster chair; Red 12-19 19:38)
        dict(path="Mechanism/Chair/Roll", **CHAIR3D, params=["Speed"], ahdsr=[40, 180], note="One voice a rolling chair (FrontRoomsChairSound), Speed from its own velocity.",
             tracks=[dict(name="Roll", sounds=[dict(files=[rec("Chair/chair_roll_loop.wav")], loop=True, volume=GAP_DB["roll"],
                                                    auto=[dict(prop="volume", param="Speed", points=CHAIR_SPEED_DB)])])]),
        dict(path="Mechanism/Chair/Casters", **CHAIR3D, params=["Impact"], note="Pushed: the casters swivelling as a push begins.",
             tracks=[dict(name="Casters", sounds=[dict(files=lib("Chair/chair_casters"), randPitch=1, randVol=1.5, volume=GAP_DB["casters"],
                                                       auto=[dict(prop="volume", param="Impact", points=CHAIR_HIT_DB)])])]),
        dict(path="Mechanism/Chair/Bump", **CHAIR3D, params=["Impact", "ChairHit"], note="Bumped: Impact the closing speed, Steel for a desk.",
             tracks=[dict(name="Bump", sounds=[dict(files=lib("Chair/chair_bump"), randPitch=1, randVol=1, volume=GAP_DB["bump"],
                                                    auto=[dict(prop="volume", param="Impact", points=CHAIR_HIT_DB)])]),
                     dict(name="Steel", sounds=[dict(files=lib("Chair/chair_bump_steel"), cond=[["ChairHit", "Steel"]], randPitch=1, volume=GAP_DB["steel"],
                                                     auto=[dict(prop="volume", param="Impact", points=CHAIR_HIT_DB)])])]),
        dict(path="Mechanism/Run/MainsDrop", **RUN3D, note="A Run! B room trips (游戏视觉's FrontRoomsRunRig.MainsDropped, CR-S3, "
             "at the room's centre), inert until runRooms is on: the lighting contactor drops out and every wraparound goes dark in "
             "0.06 s (their hum stops with them: the director hums `run b wrap light`). The bell stays silent (EGRESS, C07).",
             tracks=[dict(name="Mains", sounds=[dict(files=lib("Run/run_mains_drop"), volume=RUN_DB, randPitch=.3)])]),
        dict(path="Mechanism/Run/TransferRelay", spatial=True, min=1.0, max=18.0, bus="Mechanism", bank="SFX",
             note="FrontRoomsRunRig.TransferRelay: one emergency head's transfer relay pulls in, at the head (8 heads, staggered).",
             tracks=[dict(name="Relay", sounds=[dict(files=lib("Run/run_relay_click"), volume=RUN_DB - 10, randPitch=.6, randVol=1)])]),
        dict(path="Mechanism/Run/Reset", **RUN3D, note="FrontRoomsRunRig.ResetStarted (the zone reset, viewer within 30 m): the "
             "contactor pulls in with the mains' hum burst and the heads' relays drop out; each wraparound's strike is its own "
             "(the director's lamp events).",
             tracks=[dict(name="Mains", sounds=[dict(files=lib("Run/run_mains_return"), volume=RUN_DB - 2, randPitch=.2)])] +
                    [dict(name="Head %d" % (k + 1), sounds=[dict(files=lib("Run/run_relay_click"), start=.06 + .022 * k,
                                                                 volume=RUN_DB - 14 - .6 * k, randPitch=.6)]) for k in range(8)]),
        # ---------------------------------------------------------- window
        dict(path="Mechanism/Window/Stress", spatial=True, min=1.0, max=22.0, bus="Mechanism", bank="SFX",
             params=["Progress"], ahdsr=[50, 150], note="While the player holds E on glass. Progress = hold 0-1.",
             tracks=[dict(name="Stress", sounds=[dict(files=["Window/window_stress_loop.wav"], loop=True, volume=-4,
                                                      auto=[dict(prop="pitch", param="Progress", points=[[0, -2], [1, 3]])])],
                          auto=[dict(prop="volume", param="Progress", points=[[0, -40], [.2, -18], [1, 0]])])]),
        dict(path="Mechanism/Window/SashStrain", spatial=True, min=1.0, max=14.0, bus="Mechanism", bank="SFX",
             params=["Progress"], ahdsr=[60, 200], note="C12 (关卡设计's V6, inert until the profile's sashPry is on): while E is "
             "held on a sash latch (map.SashPryProgress); Progress = the pry 0-1. Fades on SashPryReleased, cut by SashPried. Quiet: "
             "the game's own noise is 8 m.",
             tracks=[dict(name="Strain", sounds=[dict(files=[rec("Window/sash_strain_loop.wav")], loop=True, volume=SASH_DB,
                                                      auto=[dict(prop="pitch", param="Progress", points=[[0, -3], [1, 2]])])],
                          auto=[dict(prop="volume", param="Progress", points=[[0, -30], [.25, -12], [1, 0]])]),
                     dict(name="Rattle", sounds=[dict(files=[rec("Window/sash_rattle_loop.wav")], loop=True, volume=SASH_DB - 6)],
                          auto=[dict(prop="volume", param="Progress", points=[[0, -24], [.5, -8], [1, 0]])])]),
        dict(path="Mechanism/Window/SashGive", spatial=True, min=1.0, max=16.0, bus="Mechanism", bank="SFX",
             note="The sash gives (map.SashPried): the lock forced past its keeper, the sash up in its frame. Caption [SASH SLIDES UP].",
             tracks=[dict(name="Give", sounds=[dict(files=lib("Window/sash_give"), volume=SASH_DB + 4, randPitch=.5)])]),
        dict(path="Mechanism/Window/SashRailLand", spatial=True, min=1.0, max=20.0, bus="Mechanism", bank="SFX",
             note="游戏视觉's FrontRoomsWindowSash.RailsDropped (sashPry on): a shatter broke the meeting rails out; each rail lands on "
                  "the sill at its own time (the director plays this at both) and bounces once 0.1 s later. 843829's settle knocks, 3 st up.",
             tracks=[dict(name="Land", sounds=[dict(files=lib("Door/door_stopmid_settle"), pitch=3, volume=SASH_DB, randPitch=1)]),
                     dict(name="Bounce", sounds=[dict(files=lib("Door/door_stopmid_settle"), start=.1, pitch=4, volume=SASH_DB - 18,
                                                      randPitch=1)])]),
        dict(path="Mechanism/Window/FoilMagnet", spatial=True, min=.5, max=12.0, bus="Mechanism", bank="SFX",
             note="游戏视觉's FrontRoomsWindowFoil.PartDropped \"magnet\" (V7a): the reed magnet sheared off by the pry lands on the "
                  "room's sill (the director plays it at the landing time).",
             tracks=[dict(name="Land", sounds=[dict(files=lib("Window/foil_magnet_land"), volume=SASH_DB - 4, randPitch=.8)])]),
        dict(path="Mechanism/Window/FoilBlock", spatial=True, min=.5, max=10.0, bus="Mechanism", bank="SFX",
             note="PartDropped \"block\" (V7a): a takeoff block pops off the shattered glass and swings on its lead.",
             tracks=[dict(name="Pop", sounds=[dict(files=lib("Window/foil_block_pop"), volume=SASH_DB - 8, randPitch=.8)])]),
        dict(path="Mechanism/Window/Crack", spatial=True, min=1.0, max=28.0, bus="Mechanism", bank="SFX",
             tracks=[dict(name="Crack", sounds=[dict(files=lib("Window/win_crack_hit") + lib("Window/win_crack_hit_b"), randPitch=1)])]),
        dict(path="Mechanism/Window/Shatter", spatial=True, min=2.0, max=50.0, bus="Mechanism", bank="SFX",
             note="The loudest noise in the game (Relay hearing radius 40 m).",
             tracks=[dict(name="Shatter", sounds=[dict(files=lib("Window/win_shatter") + lib("Window/win_shatter_b"), randPitch=.6)])]),
        # ---------------------------------------------------------- player foley
        dict(path="Foley/Player/Footstep", spatial=True, min=.5, max=16.0, size=4.0, bus="Foley", bank="SFX",   # size 4: the ears inside, no pan with pitch (audit space-10)
             params=["Surface", "Gait", "Dampness"],
             note="Fire on each foot contact (stride distance), not on a timer. Body = recorded step for the "
                  "surface and gait; Moist / Peel / Squish are the damp-carpet layers, scaled by Dampness "
                  "(0.4 = ordinary Level 0 carpet, >0.75 = waterlogged). Metal = the stairwell's steel pans, VCT = the station's hard floor.",
             tracks=[dict(name="%s %s" % (s, g), sounds=[dict(
                 files=(lib("Foley/plr_step_%s_%s_body" % ({"Carpet": "carpet", "CarpetTile": "tile", "Metal": "metal", "VCT": "vct"}[s], g.lower()))
                        + (lib("Foley/plr_step_carpet_%s_body_b" % g.lower()) if s == "Carpet" and g != "Stop" else [])),
                 cond=[["Surface", s], ["Gait", g]], randPitch=1, randVol=1.5,
                 volume={"Walk": -6, "Run": -2, "Stop": -8}[g] + (4 if s == "VCT" else 0))])
                 for s in ("Carpet", "CarpetTile", "Metal", "VCT") for g in ("Walk", "Run", "Stop")] + [
                 dict(name="Moist", sounds=[dict(files=lib("Foley/plr_step_damp_any_moist"), volume=-12, randPitch=1.5,
                                                 randVol=2, auto=[dict(prop="volume", param="Dampness", points=DAMP["moist"])])],
                      auto=[dict(prop="volume", param="Surface", points=[[0, 0], [1, -4], [2, -80]])]),
                 dict(name="Peel", sounds=[dict(files=lib("Foley/plr_step_damp_any_peel"), volume=-16, randPitch=2,
                                                randVol=2, auto=[dict(prop="volume", param="Dampness", points=DAMP["peel"])])],
                      auto=[dict(prop="volume", param="Surface", points=[[0, 0], [1, -6], [2, -80]])]),
                 dict(name="Squish", sounds=[dict(files=lib("Foley/plr_step_soaked_any_squelch"), volume=-8, randPitch=1,
                                                  auto=[dict(prop="volume", param="Dampness", points=DAMP["squish"])])],
                      auto=[dict(prop="volume", param="Surface", points=[[0, 0], [1, -3], [2, -80]])]),
                 dict(name="Cloth", sounds=[dict(files=lib("Foley/plr_step_any_run_cloth"), volume=-16, randVol=2)],
                      auto=[dict(prop="volume", param="Gait", points=[[0, -10], [1, 0], [2, -14]])])]),
        dict(path="Foley/Player/Cloth", spatial=True, min=.5, max=8.0, bus="Foley", bank="SFX",
             tracks=[dict(name="Cloth", sounds=[dict(files=lib("Foley/plr_cloth_move") + lib("Foley/plr_cloth_move_b"), volume=-6, randPitch=1)])]),
        dict(path="Foley/Player/KeyPickup", bus="Foley", bank="SFX",
             note="Diegetic key ring. The motif hook (first two notes) gets layered here once the motif is chosen.",
             tracks=[dict(name="Keys", sounds=[dict(files=lib("Foley/plr_key_pickup") + lib("Foley/plr_key_pickup_b"), volume=1, randPitch=.6)])]),
        # ---------------------------------------------------------- the in-game phone (交互设计's FrontRoomsPhone events; FrontRoomsPhoneSound)
        dict(path="Phone/Raise", bus="Phone", bank="SFX",
             note="RaiseStarted: drawn from the jacket; the tilt switch ticks as the screen wakes (0.25 s). The player's alone.",
             tracks=[dict(name="Raise", sounds=[dict(files=lib("Phone/phone_raise"), volume=PHONE_DB["raise_"], randPitch=.5, randVol=1)])]),
        dict(path="Phone/Lower", bus="Phone", bank="SFX",
             note="Lowered, not at a catch or a run's end: the tilt ball rolls back, the stow, the handset settling.",
             tracks=[dict(name="Lower", sounds=[dict(files=lib("Phone/phone_lower"), volume=PHONE_DB["lower"], randPitch=.5, randVol=1)])]),
        dict(path="Phone/Key", bus="Phone", bank="SFX",
             note="ScreenChanged while raised: a rubber-dome key, press and release. Never a beep: the phone has one tone.",
             tracks=[dict(name="Key", sounds=[dict(files=lib("Phone/phone_key"), volume=PHONE_DB["key"], randPitch=.4, randVol=1)])]),
        dict(path="Phone/ReadOpen", bus="Phone", bank="SFX",
             note="ReaderChanged(true): READ pressed firmly, the hand settling to read. No paper: it is an LCD.",
             tracks=[dict(name="Open", sounds=[dict(files=lib("Phone/phone_read_open"), volume=PHONE_DB["read_open"], randPitch=.3)])]),
        dict(path="Phone/ReadClose", bus="Phone", bank="SFX",
             note="ReaderChanged(false) with the phone still up: a lighter key.",
             tracks=[dict(name="Close", sounds=[dict(files=lib("Phone/phone_read_close"), volume=PHONE_DB["read_close"], randPitch=.3)])]),
        dict(path="Phone/LowBattery", bus="Phone", bank="SFX",
             note="LowWarning: the phone's only tone, 0.22 s at 2048 Hz, the same every time (no random pitch or level: a crystal "
                  "holds it), at the hand. The Relay hears it at 6 m, +1, as easing a door (关卡设计 posts it). Caption [LOW-BATTERY TONE].",
             tracks=[dict(name="Tone", sounds=[dict(files=[rec("Phone/phone_lowbatt_beep.wav")], volume=PHONE_DB["beep"])])]),
        dict(path="Phone/Dock", **PHONE3D, max=10.0,
             note="DockedAt(point, normal), at the outlet: the plug in, the cradle on the carpet, the handset dropped in (the seat "
                  "at 0.42 s is the loud part). The Relay hears it at 3 m, +1. Caption [CRADLE CLICKS].",
             tracks=[dict(name="Dock", sounds=[dict(files=lib("Phone/phone_dock"), volume=PHONE_DB["dock"], randPitch=.3)])]),
        dict(path="Phone/ChargerHum", **PHONE3D, max=6.0, ahdsr=[350, 40],
             note="While docked, from the seat (0.4 s after DockedAt) to the plug's draw: the charger's transformer. Every partial is "
                  "a multiple of the room's 60.01 Hz mains, so it never beats against the room tone (the Tension cue): no random "
                  "pitch, no doppler, no change at 75 %. The Relay hears it at 3 m. Caption [CHARGER HUMS].",
             tracks=[dict(name="Hum", sounds=[dict(files=[rec("Phone/phone_charger_hum_loop.wav")], loop=True, volume=PHONE_DB["hum"])])]),
        dict(path="Phone/Unplug", **PHONE3D, max=8.0,
             note="Undocked: the handset lifted out, the plug drawn at 0.2 s (the hum stops there). At the outlet, or beside the "
                  "player when they walked away with it. Silent to the Relay.",
             tracks=[dict(name="Unplug", sounds=[dict(files=lib("Phone/phone_unplug"), volume=PHONE_DB["unplug"], randPitch=.4)])]),
        # ---------------------------------------------------------- the Relay
        dict(path="Relay/WindowStep", **RELAY_BODY3D,
             note="RELAY 5 / C12: the Relay's 0.6 s frame step over a broken or pried window (relay.WindowStepped, at the crossing), "
                  "heard as its steps are (FrontRoomsRelaySound.WindowStep: PathGain, Occlusion, Behind, its path's entry; audit space-2): "
                  "the body through the frame, the lead boot landing at 0.35 s and the trail boot at 0.58 s as the rig puts them down "
                  "(audit relay-2). Caption [IT CLIMBS THROUGH A WINDOW] in the near half only.",
             tracks=[dict(name="Brush", sounds=[dict(files=lib("Foley/plr_cloth_move"), start=.12, pitch=-5, volume=-6, randPitch=1)], auto=BEHIND_BACK),
                     dict(name="Lead", sounds=[dict(files=lib("Relay/rly_step_hit_walk_body"), start=.35, volume=2, randPitch=1)], auto=BEHIND_BACK),
                     dict(name="Trail", sounds=[dict(files=lib("Relay/rly_step_hit_walk_body"), start=.58, volume=4, randPitch=1)], auto=BEHIND_BACK)]),
        dict(path="Relay/Footstep", spatial=True, min=1.5, max=60.0, rolloff=4, extent=60, bus="Relay", bank="SFX", **RELAY_VOICE,
             params=["RelayGait", "Occlusion", "Dampness", "PathGain", "Behind"], occlusion=True,
             shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]),
             note="Driven by the rig's foot contacts, heard only at warning stage 2 or in sight (W2). No straight-line "
                  "distance attenuation (rolloff Custom): PathGain carries the level from the path, Occlusion the muffle "
                  "(low-pass only). Hard soles on damp carpet, slowed 2-4 st, with a deep landing, the building's answer and a low tail "
                  "(Red 10-30, grade C), and since Red's 12-18 round (A + B) the floor's answer and its weight at 150-600 Hz for small "
                  "speakers, +3 dB, min extent 60 (was 140) so 45 degrees reads; heard from warning stage 1. The player's damp layers follow Dampness.",
             masterAuto=[dict(prop="volume", param="PathGain", points=PATH_GAIN_STEP_DB)],
             tracks=[dict(name="Walk", sounds=[dict(files=lib("Relay/rly_step_hit_walk_body"), cond=[["RelayGait", "Walk"]],
                                                    randPitch=1, randVol=1.5, volume=8)], auto=BEHIND_BACK),
                     dict(name="Run", sounds=[dict(files=lib("Relay/rly_step_hit_run_body"), cond=[["RelayGait", "Run"]],
                                                   randPitch=1, randVol=1.5, volume=9)], auto=BEHIND_BACK),
                     dict(name="Drag", sounds=[dict(files=lib("Relay/rly_step_hit_drag_body"), cond=[["RelayGait", "Drag"]],
                                                    volume=8, randPitch=1)], auto=BEHIND_BACK),
                     dict(name="Moist", sounds=[dict(files=lib("Foley/plr_step_damp_any_moist"), pitch=-5, volume=1,
                                                     randPitch=1.5, auto=[dict(prop="volume", param="Dampness",
                                                                               points=DAMP["moist"])])]),
                     dict(name="Squish", sounds=[dict(files=lib("Foley/plr_step_soaked_any_squelch"), pitch=-4, volume=3,
                                                      auto=[dict(prop="volume", param="Dampness", points=DAMP["squish"])])])]),
        dict(path="Relay/Presence", spatial=True, min=2.0, max=30.0, extent=140, bus="Relay", bank="SFX",
             params=["Proximity", "Occlusion"], occlusion=True, ahdsr=[800, 1500],
             masterAuto=[dict(prop="volume", param="Occlusion", points=OCCLUSION_DB)],
             tracks=[dict(name="Drone", sounds=[dict(files=["Relay/relay_presence_loop.wav"], loop=True, volume=-6)],
                          auto=[dict(prop="volume", param="Proximity", points=[[0, -4], [1, 0]])])]),
        dict(path="Relay/Hum", spatial=True, min=2.0, max=60.0, rolloff=4, extent=140, bus="Relay", bank="SFX", **RELAY_VOICE,
             params=["Occlusion", "PathGain", "Behind"], occlusion=True, ahdsr=[800, 1500],
             shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]),
             note="C06/C30: its low hum, only at warning stage 2 or in sight (W2: so a still Relay stays audible); played instead of Relay/Presence when FrontRoomsSoundDirector.HumByStage is on. Level from the "
                  "path (PathGain), muffle as Occlusion (low-pass only), no straight-line attenuation.",
             masterAuto=[dict(prop="volume", param="PathGain", points=PATH_GAIN_HUM_DB)],
             tracks=[dict(name="Drone", sounds=[dict(files=["Relay/relay_presence_loop.wav"], loop=True, volume=GAP_DB["drone"])], auto=BEHIND_BACK),
                     dict(name="Coil", sounds=[dict(files=[rec("Relay/rly_hum_coil_loop.wav")], loop=True, volume=GAP_DB["coil"])], auto=BEHIND_BACK)]),
        dict(path="Relay/CeilingBrush", **RELAY_BODY3D, note="The rig's CeilingBrush: the load on its back scraping the ceiling grid as it "
                  "walks stooped; at most one in 3 s (FrontRoomsRelaySound).",
             tracks=[dict(name="Rattle", sounds=[dict(files=lib("Relay/rly_ceiling_rattle"), randPitch=1, randVol=1.5, volume=GAP_DB["rattle"])], auto=BEHIND_BACK)]),
        dict(path="Relay/DoorSqueeze", **RELAY_BODY3D, note="The rig's Squeeze: the body forcing through a door frame, once a crossing.",
             tracks=[dict(name="Frame", sounds=[dict(files=lib("Relay/rly_door_squeeze"), randPitch=.8, randVol=1, volume=GAP_DB["squeeze"])], auto=BEHIND_BACK)]),
        dict(path="Relay/DoorLean", **RELAY_BODY3D, note="FrontRoomsMapHunter.DoorWalled: it stands at a shut door and listens (2 s); the wood creaks "
                  "under its hand. What someone hiding behind that door hears.",
             tracks=[dict(name="Lean", sounds=[dict(files=lib("Relay/rly_door_lean"), randPitch=.6, randVol=1, volume=GAP_DB["lean"])], auto=BEHIND_BACK)]),
        dict(path="Relay/ChairShove", **RELAY_BODY3D, note="FrontRoomsCasterChair.Pushed RelayShove: its boot sweeping a chair away before it reaches under a desk.",
             tracks=[dict(name="Boot", sounds=[dict(files=lib("Relay/rly_chair_shove"), randPitch=.6, randVol=1, volume=GAP_DB["shove"])], auto=BEHIND_BACK),
                     dict(name="Casters", sounds=[dict(files=lib("Chair/chair_casters"), start=.06, randPitch=.8, volume=GAP_DB["shove"] - 5)], auto=BEHIND_BACK)]),
        dict(path="Relay/PullGrab", spatial=True, min=.8, max=14.0, extent=100, bus="Relay", bank="SFX",
             note="FrontRoomsRelayBody.PullBeatReached Grab: its hands close on the player in the closet, the corner or under the desk.",
             tracks=[dict(name="Grab", sounds=[dict(files=lib("Subjective/sbj_caught_grab"), randPitch=.5, volume=GAP_DB["pullgrab"])])]),
        dict(path="Relay/PullHaul", spatial=True, min=.8, max=14.0, extent=100, bus="Relay", bank="SFX", params=["Spot"],
             note="PullBeatReached Haul: the player dragged out over the carpet; under a desk a knee meets the steel 0.35 s in.",
             tracks=[dict(name="Drag", sounds=[dict(files=lib("Relay/rly_pull_drag"), randPitch=.5, volume=GAP_DB["drag"])]),
                     dict(name="Knee", sounds=[dict(files=lib("Chair/chair_bump_steel"), cond=[["Spot", "Desk"]], start=.35, randPitch=.6, volume=GAP_DB["knee"])])]),
        # ---------------------------------------------------------- the black and white round the Relay (FrontRoomsWarnSound)
        dict(path="Relay/TurnPatch", spatial=True, min=1.5, max=28.0, extent=50, bus="Relay", bank="SFX", params=["TurnStep", "Occlusion"], occlusion=True, highpass=TURN_HP, maxInstances=8,
             masterAuto=[dict(prop="volume", param="Occlusion", points=TURN_OCCLUSION_DB)],
             note="About a square metre of wall, floor or ceiling taking one step of its turn to black and white (or back), half a second of small "
                  "relays and cards, where it happens. Many at once as the front runs over the squares near the player.",
             tracks=[dict(name=n, sounds=[dict(files=lib("Relay/rly_turn_" + n.lower()), cond=[["TurnStep", n]], randPitch=.6, randVol=1.5,
                                               volume=WARN_DB["patch"])]) for n in ("Paper", "Colour", "Contact", "Still")]),
        dict(path="Relay/TurnFar", spatial=True, min=1.5, max=60.0, rolloff=4, extent=90, bus="Relay", bank="SFX", params=["Amount", "Occlusion"], highpass=TURN_HP, priority=PRIORITY["Low"],
             occlusion=True, ahdsr=[300, 900], note="The black and white running over the squares farther off: one dull, roomy loop per direction it "
                  "comes from; Amount is the game's level for it (the walking distance, the doors).",
             masterAuto=[dict(prop="volume", param="Amount", points=TURN_DB)],
             tracks=[dict(name="Far", sounds=[dict(files=[rec("Relay/rly_turn_far_loop.wav")], loop=True, volume=WARN_DB["far"])])]),
        dict(path="Relay/TurnEdge", spatial=True, min=2.5, max=11.0, extent=40, bus="Relay", bank="SFX", params=["Occlusion"], occlusion=True, highpass=TURN_HP, maxInstances=2,
             masterAuto=[dict(prop="volume", param="Occlusion", points=TURN_OCCLUSION_DB)],
             note="The resting edge in a doorway stays alive: now and then a pixel or two goes over.",
             tracks=[dict(name="Edge", sounds=[dict(files=lib("Relay/rly_turn_edge"), randPitch=1, randVol=3, volume=WARN_DB["edge"])])]),
        # ---------------------------------------------------------- hiding (交互设计's hide events; 教程设计 12-18; A + B)
        dict(path="Foley/Hide/ClosetShut", **HIDE3D, note="Going into the supply closet: the steel leaf pulled to, the latch into the "
                  "strike (FrontRoomsHideCloset.Open01 reaching 0), the louvre buzzing once. A 6 m noise to the Relay, so as loud as easing a door.",
             tracks=[dict(name="Shut", sounds=[dict(files=lib("Foley/Hide/hide_closet_shut"), randPitch=.5, randVol=1, volume=HIDE_DB["shut"])])]),
        dict(path="Foley/Hide/ClosetKnob", **HIDE3D, note="Coming out: the knob turned from inside.",
             tracks=[dict(name="Knob", sounds=[dict(files=lib("Foley/Hide/hide_closet_knob"), randPitch=.5, volume=HIDE_DB["knob"])])]),
        dict(path="Foley/Hide/ClosetUnlatch", **HIDE3D, note="Coming out: the latch letting go as the leaf leaves the frame.",
             tracks=[dict(name="Unlatch", sounds=[dict(files=lib("Foley/Hide/hide_closet_unlatch"), randPitch=.5, volume=HIDE_DB["unlatch"])])]),
        dict(path="Foley/Hide/ClosetCreak", **CREAK3D, params=["Swing"],
             note="FrontRoomsHideCloset.Nudged: the wardrobe's steel door easing further open by itself, once (the first floor's walk-in). "
                  "Quick is 10 degrees in 0.6 s, Slow the Reduce Motion swing (5 degrees in 1 s). A dry knuckle hinge and its thin door.",
             tracks=[dict(name="Quick", sounds=[dict(files=lib("Foley/Hide/hide_wardrobe_creak"), cond=[["Swing", "Quick"]],
                                                     randPitch=.4, volume=HIDE_DB["creak"])]),
                     dict(name="Slow", sounds=[dict(files=lib("Foley/Hide/hide_wardrobe_creak_slow"), cond=[["Swing", "Slow"]],
                                                    randPitch=.4, volume=HIDE_DB["creak"] - 2)])]),
        dict(path="Foley/Hide/ClosetSettle", **HIDE3D, note="The body settling in the steel wardrobe: the coats, two wire hangers "
                  "ticking on the rod, a shoulder on the cabinet's thin side.",
             tracks=[dict(name="Settle", sounds=[dict(files=lib("Foley/Hide/hide_wardrobe_settle"), randPitch=.5, volume=HIDE_DB["coats"])])]),
        dict(path="Foley/Hide/Settle", **HIDE3D, note="The body settling under a desk or in a storage corner: cloth, a shoulder on the wall, paper above.",
             tracks=[dict(name="Settle", sounds=[dict(files=lib("Foley/Hide/hide_settle"), randPitch=.5, volume=HIDE_DB["settle"])])]),
        dict(path="Foley/Hide/DeskKnock", **HIDE3D, note="Under a desk, going in or out: a knee on the steel modesty panel, cloth. A 6 m noise.",
             tracks=[dict(name="Knock", sounds=[dict(files=lib("Foley/Hide/hide_desk_knock"), randPitch=.6, randVol=1, volume=HIDE_DB["desk"])])]),
        dict(path="Relay/HideYank", spatial=True, min=1.0, max=25.0, extent=100, bus="Relay", bank="SFX",
             note="The Relay's look at a closet: the latch snapped and the leaf yanked to its stop (HideDoorYankSeconds 0.2 s).",
             tracks=[dict(name="Yank", sounds=[dict(files=lib("Relay/rly_hide_yank"), randPitch=.5, volume=HIDE_DB["yank"])]),
                     dict(name="Bend", sounds=[dict(files=lib("Relay/rly_hide_bend"), start=.04, randPitch=.6, volume=GAP_DB["bend"])])]),
        dict(path="Relay/HideCrouch", spatial=True, min=1.0, max=20.0, extent=100, bus="Relay", bank="SFX",
             note="The Relay's look under a desk: a big body crouching, a knee on the carpet.",
             tracks=[dict(name="Crouch", sounds=[dict(files=lib("Relay/rly_hide_crouch"), randPitch=.5, volume=HIDE_DB["crouch"])])]),
        dict(path="Relay/LockOn", spatial=True, min=2.0, max=14.0, extent=140, bus="Relay", bank="SFX", **RELAY_VOICE,
             note="RELAY 9.4: the lock-on cue from the ceiling over the player, the door-holder's thunk, then the only chime in the game. "
                  "0.6 s, no attack under 15 ms, at least 6 dB over the room tone in the laptop band (B3, 12-19). Never from OnRelayState.",
             tracks=[dict(name="Thunk", sounds=[dict(files=[rec("Relay/relay_lockon_thunk.wav")], volume=LOCKON_THUNK_DB)]),
                     dict(name="Chime", sounds=[dict(files=[rec("Relay/relay_lockon_chime.wav")], start=.07, volume=LOCKON_CHIME_DB)])]),
        dict(path="Relay/LockOnShort", spatial=True, min=2.0, max=14.0, extent=140, bus="Relay", bank="SFX", **RELAY_VOICE,
             note="RELAY 8: a re-acquisition in the same encounter gets the thunk alone, 0.25 s.",
             tracks=[dict(name="Thunk", sounds=[dict(files=[rec("Relay/relay_lockon_thunk.wav")], volume=LOCKON_THUNK_DB)])]),
        dict(path="Relay/Clicks", spatial=True, min=1.0, max=30.0, bus="Relay", bank="SFX", **RELAY_VOICE,
             tracks=[dict(name="Clicks", sounds=[dict(files=files("Relay/relay_clicks", 4))])]),
        dict(path="Relay/ChaseStart", spatial=True, min=1.5, max=60.0, rolloff=4, extent=60, bus="Relay", bank="SFX", **RELAY_VOICE,
             params=["ChaseCue", "Occlusion", "PathGain", "Behind"], occlusion=True,
             shelf=dict(param="Behind", freq=2500, points=[[0, 0], [1, -14]]),
             note="B3 (Red 12-19 09:00; Documentation/Course/CHASE_SIGNALS_RESEARCH.md 4.3-4.4): the Relay's own body as a chase "
                  "starts (StateChanged(Chase)), from it, heard as its steps are: PathGain from the path, Occlusion the muffle, "
                  "Behind darker. Full: a coil's thump, a relay slamming in, an arc; up in 10-30 ms, the body 0.5-0.6 s, gone by "
                  "1.5 s. Short (a re-lock in the same encounter, or within 30 s of a full one): the thump and the slam. Four "
                  "takes each, +-1 st, +-1.5 dB. Replaces Relay/Stinger (C10's 2D state stings, retired).",
             masterAuto=[dict(prop="volume", param="PathGain", points=CHASE_PATH_DB)],
             tracks=[dict(name="Full", sounds=[dict(files=lib("Relay/rly_chase_full"), cond=[["ChaseCue", "Full"]],
                                                    randPitch=1, randVol=1.5, volume=CHASE_FULL_DB)], auto=BEHIND_BACK),
                     dict(name="Short", sounds=[dict(files=lib("Relay/rly_chase_short"), cond=[["ChaseCue", "Short"]],
                                                     randPitch=1, randVol=1.5, volume=CHASE_SHORT_DB)], auto=BEHIND_BACK)]),
        dict(path="Relay/ChaseBed", bus="Music", bank="SFX", ahdsr=[500, 3000],
             note="B3: the 2D chase bed (RELAY 9.4's plan): in over 0.5 s as a chase starts, a 6 s loop, out over 3 s as it "
                  "ends, with the fast heartbeat; nothing plays for losing it. A low beating pressure and strained air, off the "
                  "mains, at least 6 dB under the Relay's steps in the laptop band, so the steps keep the direction.",
             tracks=[dict(name="Bed", sounds=[dict(files=[rec("Relay/rly_chase_bed_loop.wav")], loop=True, volume=CHASE_BED_DB)])]),
        dict(path="Relay/WallDamage", spatial=True, min=1.5, max=60.0, rolloff=4, extent=100, bus="Relay", bank="SFX",
             params=["WallKind", "Occlusion", "PathGain"], occlusion=True,
             note="W1 (Red 12-19 08:51 / 09:13; CHASE_SIGNALS_RESEARCH.md 3.2-3.3): the wall giving way near the Relay, 3D, "
                  "heard only near: PathGain is the wall's own reach (1 within 3 m of path, 0 by 15 m), Occlusion the steps' "
                  "muffle. As 游戏视觉's painted peel draws it: Crack, the live change near it, the wall's skin tearing; Settle, a "
                  "trace left, a strip torn away and the chips falling on the carpet. Replaces §9.7's relay clack (not built).",
             masterAuto=[dict(prop="volume", param="PathGain", points=WALL_PATH_DB)],
             tracks=[dict(name="Crack", sounds=[dict(files=lib("Relay/rly_wall_tear"), cond=[["WallKind", "Crack"]],
                                                     randPitch=1, randVol=2, volume=WALL_CRACK_DB)]),
                     dict(name="Settle", sounds=[dict(files=lib("Relay/rly_wall_shed"), cond=[["WallKind", "Settle"]],
                                                      randPitch=1, randVol=1.5, volume=WALL_SETTLE_DB)])]),
        # ---------------------------------------------------------- subjective
        dict(path="Subjective/Breath", bus="Subjective", bank="SFX", params=["Stamina"], ahdsr=[300, 600],
             tracks=[dict(name="Calm", sounds=[dict(files=[rec("Subjective/sub_breath_calm_loop.wav")], loop=True, volume=-8)],
                          auto=[dict(prop="volume", param="Stamina", points=[[0, -60], [.5, -18], [1, -8]])]),
                     dict(name="Heavy", sounds=[dict(files=[rec("Subjective/sub_breath_heavy_loop.wav")], loop=True, volume=-4)],
                          auto=[dict(prop="volume", param="Stamina", points=[[0, 0], [.4, -10], [.7, -60], [1, -80]])])]),
        dict(path="Subjective/Heartbeat", bus="Subjective", bank="SFX", params=["Arousal"], ahdsr=[500, 800],
             note="Arousal: exertion (winded, out of stamina) gives the slow beat, a chase the fast one, fading over 3 s "
                  "after it. Never from distance to the Relay (RELAY §9.4, C10).",
             tracks=[dict(name="Slow", sounds=[dict(files=[rec("Subjective/sub_heart_slow_loop.wav")], loop=True, volume=-6)],
                          auto=[dict(prop="volume", param="Arousal",
                                     points=[[0, -80], [.3, -18], [.6, -12], [.8, -40], [1, -80]])]),
                     dict(name="Fast", sounds=[dict(files=[rec("Subjective/sub_heart_fast_loop.wav")], loop=True, volume=-4)],
                          auto=[dict(prop="volume", param="Arousal", points=[[0, -80], [.55, -40], [.8, -8], [1, -2]])])]),
        # ---------------------------------------------------------- HUD B (FrontRoomsKeyHud.SoundCue; 2D, the UI bus)
        # The masters (AudioSource/HUD, Tools/audio/hud/build_hud_sfx.py) were reviewed with 平面视觉 and Red on 10-14.
        # Each event starts at its motion's beat; the offsets inside them are the review's.
        dict(path="UI/HudKeyFlight", bus="UI", bank="SFX", note="The key leaves for the panel (P4): a soft cloth swish.",
             tracks=[dict(name="Swish", sounds=[dict(files=[rec("UI/hud_pickup_takeoff.wav")], volume=HUD_DB["pickup_takeoff"])])]),
        dict(path="UI/HudKeyLand", bus="UI", bank="SFX", note="The key lands in the panel: a small key-ring jingle.",
             tracks=[dict(name="Jingle", sounds=[dict(files=[rec("UI/hud_pickup_land.wav")], volume=HUD_DB["pickup_land"])])]),
        dict(path="UI/HudLockTug", bus="UI", bank="SFX",
             note="E on a locked door without its key (D3): the padlock tug, then its rattle under the shake from +140 ms.",
             tracks=[dict(name="Tug", sounds=[dict(files=[rec("UI/hud_lock_tug.wav")], volume=HUD_DB["lock_tug"])]),
                     dict(name="Shake", sounds=[dict(files=[rec("UI/hud_lock_shake.wav")], start=.14, volume=HUD_DB["lock_shake"])])]),
        dict(path="UI/HudUnlockDrop", bus="UI", bank="SFX", note="The open padlock drops and fades (U3).",
             tracks=[dict(name="Drop", sounds=[dict(files=[rec("UI/hud_unlock_drop.wav")], volume=HUD_DB["unlock_drop"])])]),
        dict(path="UI/HudBrokenBuild", bus="UI", bank="SFX",
             note="The broken-door icon builds (B4): its bottom hinge gives at +440 ms with a short wood groan.",
             tracks=[dict(name="Hinge", sounds=[dict(files=[rec("UI/hud_broken_build.wav")], start=.44, volume=HUD_DB["broken_build"])])]),
        dict(path="UI/HudBrokenKnock", bus="UI", bank="SFX", note="E on a broken door: a wooden knock, then a groan.",
             tracks=[dict(name="Knock", sounds=[dict(files=[rec("UI/hud_broken_knock.wav")], volume=HUD_DB["broken_knock"])])]),
        dict(path="Subjective/Caught", bus="Subjective", bank="SFX", params=["Pulled"],
             note="The catch, under the ring: a contactor slamming in and a hand taking the coat. 2D, on the one bus the hard cut leaves. "
                  "Not for a broken door thrown at the player (CaughtHow DoorThrown).",
             tracks=[dict(name="Contactor", sounds=[dict(files=lib("Subjective/sbj_caught_contactor"), randPitch=.5, volume=GAP_DB["contactor"])]),
                     dict(name="Grab", sounds=[dict(files=lib("Subjective/sbj_caught_grab"), cond=[["Pulled", "No"]], start=.02, randPitch=.5, volume=GAP_DB["grab"])])]),
        dict(path="Subjective/Tinnitus", bus="Subjective", bank="SFX",
             tracks=[dict(name="Ring", sounds=[dict(files=["Subjective/tinnitus.wav"], volume=-6)])]),
        # ---------------------------------------------------------- music
        # ---------------------------------------------------------- sounding screens (tutorial T6 / S1-S5)
        # FrontRoomsScreenSound plays these for a FrontRoomsScreenVideo whose SoundRole is not None. The broadcast is the
        # clock: the shared ad player seeks to FrontRoomsScreenSound.LoopTime when a sounding screen comes into view.
        dict(path="Screen/TitleTV", spatial=True, min=1.0, max=25.0, extent=90, bus="ScreenSet", bank="SFX",
             params=["BeaconGain", "BeaconCutoff"],
             masterAuto=[dict(prop="volume", param="BeaconGain", points=BEACON_GAIN_POINTS)],
             lowpass=dict(param="BeaconCutoff", points=BEACON_CUTOFF_POINTS),
             note="T6 / S1: the WTCZ station loop (Tools/audio/screen/wtcz_loop.py; 16 s, 120 BPM, cut to Ad_02/03) "
                  "from a sounding TV, clear at the set. Starts at timeline 0 when the set comes on; loops forever. "
                  "S2: for a Beacon set out of sight the game moves it to the doorway the sound leaks through, "
                  "overrides the distance range and drives BeaconGain (dB) and BeaconCutoff (Hz) from the path.",
             tracks=[dict(name="Broadcast", sounds=[dict(files=[scr("wtcz_loop.wav")], loop=True, volume=-4)])]),
        dict(path="Screen/Whine", spatial=True, min=.3, max=2.0, rolloff=0, extent=60, bus="ScreenSet", bank="SFX",
             note="The set's 15.7 kHz flyback whine while it is on, heard only within 2 m.",
             tracks=[dict(name="Whine", sounds=[dict(files=[rec("Screen/scr_whine_loop.wav")], loop=True, volume=-10)])]),
        dict(path="Screen/PowerOn", spatial=True, min=.8, max=14.0, extent=90, bus="ScreenSet", bank="SFX",
             note="E turns the set on: relay click, degauss thunk.",
             tracks=[dict(name="On", sounds=[dict(files=lib("Screen/scr_power_on"), volume=-6, randPitch=.5)])]),
        dict(path="Screen/PowerOff", spatial=True, min=.8, max=14.0, extent=90, bus="ScreenSet", bank="SFX",
             note="The set goes off (E, or the station take S4): the flyback zip, relay click, discharge crackle.",
             tracks=[dict(name="Off", sounds=[dict(files=lib("Screen/scr_power_off"), volume=-6, randPitch=.5)])]),
        dict(path="Screen/TerminalPowerOn", **TERMINAL3D, note="FrontRoomsTerminalScreen.BootSound TerminalPowerOn: the office PC's switch, then its tube coming on.",
             tracks=[dict(name="Switch", sounds=[dict(files=lib("Screen/scr_terminal_switch"), randPitch=.4, volume=GAP_DB["switch"])]),
                     dict(name="Tube", sounds=[dict(files=lib("Screen/scr_terminal_tube"), start=.07, randPitch=.3, volume=GAP_DB["tube"])])]),
        dict(path="Screen/TerminalDisk", **TERMINAL3D, ahdsr=[5, 250], note="BootSound TerminalDiskSeek (2.55 s in): the disk as DOS loads; let go if a key skips the boot.",
             tracks=[dict(name="Disk", sounds=[dict(files=lib("Screen/scr_terminal_disk"), volume=GAP_DB["disk"])])]),
        dict(path="Screen/PictureTurns", bus="Screen", bank="SFX", params=["Paper", "Colour", "Contact", "Still", "Height"], ahdsr=[60, 300],
             lowpass=dict(param="Height", points=TURN_HEIGHT_CUTOFF),
             note="The player's picture ageing into an old tube from the bottom up (FrontRoomsWarnLook.AgeClock): the same flips close to the ear, "
                  "low and dull while the bottom rows turn, high and bright at the top; back down when it goes back.",
             tracks=[dict(name=n, sounds=[dict(files=lib("Screen/scr_turn_" + n.lower()), loop=True, volume=WARN_DB["glass"],
                                               auto=[dict(prop="pitch", param="Height", points=TURN_HEIGHT_PITCH)])],
                          auto=[dict(prop="volume", param=n, points=TURN_DB)]) for n in ("Paper", "Colour", "Contact", "Still")]),
        dict(path="Screen/OldSet", bus="Screen", bank="SFX", params=["Age"], ahdsr=[200, 600],
             note="The aged screen at rest: an old set's light static, what is left of its hum over 320 Hz, and its line whine, as the picture is old.",
             tracks=[dict(name="Static", sounds=[dict(files=[rec("Screen/scr_old_static_loop.wav")], loop=True, volume=WARN_DB["static"])],
                          auto=[dict(prop="volume", param="Age", points=[[0, -80], [.25, -40], [.6, -8], [.95, 0], [1, 0]])]),
                     dict(name="Hum", sounds=[dict(files=[rec("Screen/scr_old_hum_loop.wav")], loop=True, volume=WARN_DB["hum"])],
                          auto=[dict(prop="volume", param="Age", points=[[0, -80], [.45, -40], [.75, -8], [1, 0]])]),
                     dict(name="Whine", sounds=[dict(files=[rec("Screen/scr_whine_loop.wav")], loop=True, volume=WARN_DB["whine"])],
                          auto=[dict(prop="volume", param="Age", points=[[0, -80], [.6, -40], [.85, -8], [1, 0]])])]),
        dict(path="Screen/PaneCreak", bus="Screen", bank="SFX", params=["Bulge"],
             note="The aged screen bulging toward the player as the Relay comes near (FrontRoomsWarnLook.Tube): the pane creaks while it moves.",
             masterAuto=[dict(prop="volume", param="Bulge", points=[[0, -30], [.3, -11], [.6, -4], [1, 0]])],
             tracks=[dict(name="Creak", sounds=[dict(files=lib("Screen/scr_pane_creak"), randPitch=1.5, randVol=3, volume=WARN_DB["creak"])])]),
        dict(path="Screen/PaneGroan", bus="Screen", bank="SFX", params=["Bulge"], note="Once as the bulge passes halfway: the long creak.",
             masterAuto=[dict(prop="volume", param="Bulge", points=[[0, -20], [.5, -4], [1, 0]])],
             tracks=[dict(name="Groan", sounds=[dict(files=lib("Screen/scr_pane_groan"), randPitch=.6, volume=WARN_DB["groan"])])]),
        dict(path="Screen/ChannelChange", bus="Screen", bank="SFX",
             note="The caught TV's channel switch (FrontRoomsCaughtTvReturn, asked 2026-12-20): the knob and a breath of snow, after the hard cut.",
             tracks=[dict(name="Change", sounds=[dict(files=lib("Screen/scr_channel_change"), randPitch=.5, volume=WARN_DB["channel"])])]),
        dict(path="Music/Title", bus="Music", bank="Music",
             markers=dict(region=[0, 20.8696, "Title loop (2 rooms, 8 bars @ 92 BPM)"],
                          named=[["Room A", 0], ["Room B", 10.4348]], tempo=92),
             note="92 BPM, 4/4, one title room = 4 bars = 10.4348 s. Drop the chosen motif stems "
                  "(AudioSource/Logic) on tracks here; doors land on bar lines."),
    ],
}


def write_script():
    with open(os.path.join(BUILD, "placeholder_manifest.json")) as f:
        manifest = json.load(f)
    for e in SPEC["events"]:                                    # normalise the DOOR3D override helper
        if "max_" in e:
            e["max"] = e.pop("max_")
    durations, sources = {}, {}
    for e in SPEC["events"]:
        for t in e.get("tracks", []):
            for s in t["sounds"]:
                for fn in s["files"]:
                    if fn.startswith(SCR):
                        path = os.path.join(ROOT, "AudioSource", "Screen", fn[len(SCR):])
                        if not os.path.exists(path):
                            raise SystemExit("screen file missing (run Tools/audio/screen/*.py): " + path)
                        with wave.open(path) as w:
                            durations[fn], sources[fn] = w.getnframes() / w.getframerate(), path
                    elif fn.startswith(REC):
                        rel = fn[len(REC):]
                        if rel not in LIBRARY:
                            raise SystemExit("recorded file missing (run recorded_library.py build): " + rel)
                        durations[fn], sources[fn] = LIBRARY[rel]["seconds"], os.path.join(LIB, rel)
                    else:
                        if fn not in manifest:
                            raise SystemExit("spec references a placeholder that was not rendered: " + fn)
                        durations[fn], sources[fn] = manifest[fn], os.path.join(STAGE, fn)
    spec = dict(SPEC, durations=durations, sources={k: v.replace("\\", "/") for k, v in sources.items()})
    placeholders = sorted(k for k in sources if not k.startswith(REC) and not k.startswith(SCR))
    print("recorded files: %d, placeholders still in use: %d" % (len(sources) - len(placeholders), len(placeholders)))
    with open(os.path.join(HERE, "fmod_builder.js")) as f:
        builder = f.read()
    out = os.path.join(BUILD, "fmod_build_frontrooms.js")
    with open(out, "w") as f:
        f.write("// GENERATED by fmod_frontrooms.py - edit SPEC there, not here.\n")
        f.write("var SPEC = " + json.dumps(spec) + ";\n")
        f.write(builder)
    print("wrote", out, "with", len(SPEC["events"]), "events")


if __name__ == "__main__":
    cmd = sys.argv[1] if len(sys.argv) > 1 else "all"
    if cmd in ("render", "all"):
        render()
    if cmd in ("script", "all"):
        write_script()
