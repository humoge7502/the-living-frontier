"""Generate the original audio set for The Living Frontier.

Pure standard-library synthesis: every sound is built from sine partials, noise
and envelopes defined in this file. No samples, no third-party libraries, so
provenance is unambiguous - these are original assets produced by the project's
own pipeline (same philosophy as generate_assets.py for meshes).

Run:    python Art/Source/generate_audio.py
Output: Art/Source/wav/*.wav  (44.1 kHz mono 16-bit PCM)
"""

import math
import os
import random
import struct
import wave

SR = 44100
SCRIPT_DIR = os.path.dirname(os.path.abspath(__file__))
OUT_DIR = os.path.join(SCRIPT_DIR, "wav")


def write_wav(name, samples):
    os.makedirs(OUT_DIR, exist_ok=True)
    path = os.path.join(OUT_DIR, name)
    with wave.open(path, "w") as w:
        w.setnchannels(1)
        w.setsampwidth(2)
        w.setframerate(SR)
        frames = b"".join(
            struct.pack("<h", max(-32767, min(32767, int(s * 32767))))
            for s in samples
        )
        w.writeframes(frames)
    print(f"wrote {path} ({len(samples) / SR:.2f}s)")
    return path


def sine_tone(freq, dur, amp=0.5, attack=0.008, decay=6.0, phase=0.0):
    """Decaying sine: quick attack then exponential decay."""
    n = int(SR * dur)
    out = []
    w = 2.0 * math.pi * freq
    for i in range(n):
        t = i / SR
        env = min(1.0, t / attack) if attack > 0 else 1.0
        out.append(amp * env * math.exp(-decay * t) * math.sin(w * t + phase))
    return out


def sweep(f0, f1, dur, amp=0.45, attack=0.01, decay=10.0):
    """Linear frequency sweep with a decaying envelope (the scan ping)."""
    n = int(SR * dur)
    out = []
    phase = 0.0
    for i in range(n):
        t = i / SR
        f = f0 + (f1 - f0) * (t / dur)
        phase += 2.0 * math.pi * f / SR
        env = min(1.0, t / attack) if attack > 0 else 1.0
        out.append(amp * env * math.exp(-decay * t) * math.sin(phase))
    return out


def noise_burst(dur, amp=0.35, decay=18.0, lowpass=0.25):
    """Short filtered noise burst, used for the harvest tick."""
    n = int(SR * dur)
    rnd = random.Random(1337)
    out = []
    prev = 0.0
    for i in range(n):
        t = i / SR
        white = rnd.uniform(-1.0, 1.0)
        prev = prev + lowpass * (white - prev)  # one-pole low-pass
        out.append(amp * math.exp(-decay * t) * prev)
    return out


def mix(*layers):
    """Sum layers of differing lengths; result length is the longest."""
    n = max(len(x) for x in layers)
    out = [0.0] * n
    for layer in layers:
        for i, v in enumerate(layer):
            out[i] += v
    return out


def add_at(base, samples, offset_sec):
    out = list(base)
    start = int(offset_sec * SR)
    if len(out) < start + len(samples):
        out.extend([0.0] * (start + len(samples) - len(out)))
    for i, v in enumerate(samples):
        out[start + i] += v
    return out


def scan_ping():
    return sweep(760.0, 1680.0, 0.20, amp=0.40, decay=13.0)


def discovery_chime():
    # E5, G5, B5 arpeggio: bright but not shrill.
    notes = [(659.25, 0.0), (783.99, 0.13), (987.77, 0.26)]
    layers = []
    for freq, start in notes:
        layer = sine_tone(freq, 0.75, amp=0.32, decay=5.0)
        layers.append(add_at([0.0] * int(SR * start), layer, 0.0))
    return mix(*layers)


def denied():
    # Low, soft double-tick: "not available" without being harsh.
    a = sine_tone(138.0, 0.16, amp=0.30, decay=16.0)
    return add_at(a, sine_tone(138.0, 0.16, amp=0.24, decay=16.0), 0.16)


def harvest_tick():
    return noise_burst(0.14, amp=0.4, decay=22.0, lowpass=0.2)


def build_thud():
    low = sine_tone(84.0, 0.55, amp=0.45, decay=7.0)
    mid = sine_tone(140.0, 0.35, amp=0.22, decay=11.0)
    return mix(low, mid)


def hurt_thud():
    # Dull low thump with a short noise scrape: reads as damage, not as a UI error.
    low = sine_tone(70.0, 0.32, amp=0.5, decay=12.0)
    scrape = noise_burst(0.10, amp=0.28, decay=30.0, lowpass=0.12)
    return mix(low, scrape)


def craft_chime():
    # Two rising notes (G5, D6): a short "done" accent, brighter than the denied tick.
    a = sine_tone(783.99, 0.30, amp=0.32, decay=9.0)
    b = sine_tone(1174.66, 0.45, amp=0.30, decay=7.0)
    return add_at(a, b, 0.12)


def footstep():
    # Soft low thud with a short filtered scuff: a boot on alien soil. Quiet on purpose - it
    # repeats every ~0.3-0.6 s while walking, so it must never dominate the mix.
    low = sine_tone(96.0, 0.16, amp=0.30, decay=26.0)
    scuff = noise_burst(0.11, amp=0.22, decay=34.0, lowpass=0.10)
    return mix(low, scuff)


def grazer_call():
    # Two quick rising chirps: a small herd animal calling. ~0.37 s total.
    first = sweep(520.0, 700.0, 0.16, amp=0.30, decay=14.0)
    second = sweep(600.0, 820.0, 0.20, amp=0.26, decay=12.0)
    return add_at(first, second, 0.17)


def predator_growl():
    # Low pulsed growl: a 72 Hz tone with a harmonic and a 9 Hz amplitude wobble plus noise.
    dur = 0.55
    n = int(SR * dur)
    out = []
    for i in range(n):
        t = i / SR
        env = min(1.0, t / 0.04) * math.exp(-3.0 * t)
        wobble = 0.6 + 0.4 * math.sin(2.0 * math.pi * 9.0 * t)
        tone = math.sin(2.0 * math.pi * 72.0 * t) + 0.4 * math.sin(2.0 * math.pi * 144.0 * t)
        out.append(0.35 * env * wobble * tone)
    noise = noise_burst(dur, amp=0.18, decay=2.5, lowpass=0.05)
    return mix(out, noise)


def ui_click():
    # Short soft tick for panel open/close and button feedback: a quick ~1.25 kHz blip with a
    # tiny high-passed transient. ~0.05 s - must be unobtrusive.
    blip = sine_tone(1250.0, 0.05, amp=0.20, decay=60.0)
    tick = noise_burst(0.02, amp=0.08, decay=90.0, lowpass=0.5)
    return mix(blip, tick)


def music_loop(dur=32.0):
    """Slow four-chord pad loop (A minor - F - C - G), one 8 s chord each. Every chord fades in
    from and out to zero, so the wrap point is silent and the 32 s loop repeats seamlessly."""
    chord_seconds = dur / 4.0
    chords = [
        (110.0, 130.81, 164.81),   # A2 C3 E3  (A minor)
        (87.31, 110.0, 130.81),    # F2 A2 C3  (F major)
        (130.81, 164.81, 196.0),   # C3 E3 G3  (C major)
        (98.0, 123.47, 146.83),    # G2 B2 D3  (G major)
    ]
    out = []
    n = int(SR * dur)
    for i in range(n):
        t = i / SR
        seg = min(int(t / chord_seconds), 3)
        local = t - seg * chord_seconds
        env = min(1.0, local / 1.6) * min(1.0, (chord_seconds - local) / 2.2)
        v = 0.0
        for k, freq in enumerate(chords[seg]):
            w = 2.0 * math.pi * freq * t
            # fundamental + soft octave: a pad-like colour without harshness
            v += math.sin(w) * (0.10 - 0.02 * k) + math.sin(2.0 * w) * (0.04 - 0.01 * k)
        out.append(v * max(0.0, env))
    return out


def ambience_loop(dur=12.0):
    """Slow drifting drone that loops cleanly: LFOs complete whole cycles."""
    n = int(SR * dur)
    partials = [(55.0, 0.16, 2), (82.5, 0.11, 3), (110.0, 0.09, 5), (165.0, 0.05, 7)]
    out = []
    for i in range(n):
        t = i / SR
        v = 0.0
        for freq, amp, lfo_cycles in partials:
            # whole-number LFO cycles over the loop length => seamless wrap
            lfo = 0.55 + 0.45 * math.sin(2.0 * math.pi * lfo_cycles * t / dur)
            v += amp * lfo * math.sin(2.0 * math.pi * freq * t)
        out.append(v)
    return out


def main():
    write_wav("S_ScanPing.wav", scan_ping())
    write_wav("S_DiscoveryChime.wav", discovery_chime())
    write_wav("S_Denied.wav", denied())
    write_wav("S_Harvest.wav", harvest_tick())
    write_wav("S_Build.wav", build_thud())
    write_wav("S_Hurt.wav", hurt_thud())
    write_wav("S_Craft.wav", craft_chime())
    write_wav("S_Footstep.wav", footstep())
    write_wav("S_GrazerCall.wav", grazer_call())
    write_wav("S_PredatorGrowl.wav", predator_growl())
    write_wav("S_UI.wav", ui_click())
    write_wav("S_Music.wav", music_loop())
    write_wav("S_Ambience.wav", ambience_loop())
    print("audio generation complete")


if __name__ == "__main__":
    main()
