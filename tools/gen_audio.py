"""Generate the game's sound effects and music with a small numpy synth.

Run:  python tools/gen_audio.py [--only <id>[,<id>...]]
Writes audio/export/SW_<id>.wav (48 kHz, 16-bit) for every entry in the `audio:` section of
art/manifest.yaml, which gives each sound's length, channels and peak level. The recipes below are
deterministic (fixed seeds): the same script always gives the same files. Music loops are rendered
circularly (tails wrap to the start), so they repeat without a seam.

Replace any WAV with your own of the same name and re-import (tools/import_to_unreal.py --audio).
"""
import argparse
import os
import wave

import numpy as np
import yaml
from scipy import signal

ROOT = os.path.dirname(os.path.dirname(os.path.abspath(__file__)))
OUT = os.path.join(ROOT, "audio", "export")
SR = 48000


# ---------------------------------------------------------------- helpers
def n_of(sec):
    return int(round(sec * SR))


def tt(n):
    return np.arange(n) / SR


def midi(m):
    return 440.0 * 2.0 ** ((m - 69) / 12.0)


def sweep_phase(f0, f1, n, glide_s=None):
    """Phase of an exponential pitch sweep f0 -> f1 over glide_s (default: the whole length), then held."""
    g = n if glide_s is None else max(1, min(n, n_of(glide_s)))
    f = np.full(n, float(f1))
    f[:g] = f0 * (f1 / f0) ** np.linspace(0.0, 1.0, g)
    return 2 * np.pi * np.cumsum(f) / SR


def saw_phase(ph):
    return 2.0 * ((ph / (2 * np.pi)) % 1.0) - 1.0


def saw(freq, n, phase0=0.0):
    return saw_phase(2 * np.pi * freq * tt(n) + phase0)


def pulse(freq, n, duty=0.5):
    return np.where(((freq * tt(n)) % 1.0) < duty, 1.0, -1.0)


def decay(n, tau):
    return np.exp(-tt(n) / tau)


def attack(n, a_s):
    return np.clip(tt(n) / max(a_s, 1e-6), 0.0, 1.0)


def filt(x, kind, fc, order=2):
    sos = signal.butter(order, fc, kind, fs=SR, output="sos")
    return signal.sosfilt(sos, x, axis=0)


def lp_sweep(x, f0, f1, blocks=96):
    """Low-pass whose cutoff glides exponentially f0 -> f1 (block-wise, filter state carried over)."""
    out = np.zeros_like(x)
    edges = np.linspace(0, len(x), blocks + 1).astype(int)
    zi = None
    for b in range(blocks):
        fc = f0 * (f1 / f0) ** (b / max(1, blocks - 1))
        sos = signal.butter(2, fc, "low", fs=SR, output="sos")
        if zi is None:
            zi = np.zeros((sos.shape[0], 2))
        out[edges[b]:edges[b + 1]], zi = signal.sosfilt(sos, x[edges[b]:edges[b + 1]], zi=zi)
    return out


def fade(x, in_s=0.0, out_s=0.0):
    x = x.copy()
    if in_s > 0:
        k = min(len(x), n_of(in_s))
        x[:k] *= np.linspace(0, 1, k)[:, None] if x.ndim == 2 else np.linspace(0, 1, k)
    if out_s > 0:
        k = min(len(x), n_of(out_s))
        x[-k:] *= np.linspace(1, 0, k)[:, None] if x.ndim == 2 else np.linspace(1, 0, k)
    return x


def normalize(x, peak_db):
    p = np.max(np.abs(x))
    return x if p == 0 else x / p * 10 ** (peak_db / 20.0)


def add_wrap(buf, start, sig):
    """Add sig into the circular buffer buf at sample start (wraps past the end: seamless loops)."""
    L = len(buf)
    start %= L
    pos = 0
    while pos < len(sig):
        k = min(len(sig) - pos, L - start)
        buf[start:start + k] += sig[pos:pos + k]
        pos += k
        start = 0


def reverb_wrap(x, rt60, wet, seed):
    """Stereo convolution reverb with an exponentially decaying noise IR; the tail wraps (loops)."""
    rng = np.random.default_rng(seed)
    n = n_of(rt60)
    env = np.exp(-tt(n) * 6.9 / rt60)
    out = x.copy() * (1 - wet)
    for c in range(2):
        ir = rng.standard_normal(n) * env
        ir = filt(ir, "low", 6000)
        ir /= np.sqrt(np.sum(ir ** 2))
        y = signal.fftconvolve(x[:, c], ir)
        w = y[:len(x)].copy()
        w[:len(y) - len(x)] += y[len(x):]
        out[:, c] += wet * w
    return out


def pingpong_wrap(x, delay_s, feedback, taps=6):
    """Circular ping-pong echo of a stereo signal (np.roll wraps, so loops stay seamless)."""
    d = n_of(delay_s)
    out = x.copy()
    for k in range(1, taps + 1):
        src = np.roll(x, k * d, axis=0) * feedback ** k
        if k % 2:
            src = src[:, ::-1]
        out += src
    return out


def soft_clip(x, drive):
    return np.tanh(drive * x) / np.tanh(drive)


# ---------------------------------------------------------------- sound effects
def sfx_shoot(n, rng):
    t = tt(n)
    ph = sweep_phase(1800, 600, n)
    tone = np.sin(ph) + 0.3 * np.sin(2 * ph) + 0.12 * np.sin(3 * ph)
    hiss = filt(rng.standard_normal(n), "high", 4000) * decay(n, 0.008) * 0.3
    x = (tone * decay(n, 0.025) + hiss) * attack(n, 0.002)
    return fade(filt(x, "low", 7000), out_s=0.01)


def sfx_player_hit(n, rng):
    crunch = filt(rng.standard_normal(n), "low", 3000) * decay(n, 0.06)
    growl = filt(saw_phase(sweep_phase(320, 70, n)), "low", 1500) * decay(n, 0.12) * 0.9
    body = soft_clip(crunch + growl, 3.0)
    alarm = np.zeros(n)
    for start, length, f in ((0.05, 0.08, 1175.0), (0.15, 0.12, 880.0)):
        k = n_of(length)
        blip = pulse(f, k) * attack(k, 0.004) * np.linspace(1, 0.3, k)
        alarm[n_of(start):n_of(start) + k] += filt(blip, "low", 3500) * 0.35
    return fade(body + alarm, out_s=0.05)


def sfx_enemy_explode(n, rng):
    roar = lp_sweep(rng.standard_normal(n), 5000, 250) * decay(n, 0.22) * attack(n, 0.003)
    boom = np.sin(sweep_phase(120, 38, n, glide_s=0.4)) * decay(n, 0.25) * 0.9
    crack = filt(rng.standard_normal(n), "high", 2000) * decay(n, 0.015) * 0.5
    return fade(soft_clip(roar + boom + crack, 1.5), out_s=0.08)


def sfx_orb(n, rng):
    t = tt(n)
    f = 1568.0  # G6
    x = np.sin(2 * np.pi * f * t) + 0.3 * np.sin(2 * np.pi * 2 * f * t) * decay(n, 0.02)
    return fade(x * attack(n, 0.001) * decay(n, 0.045), out_s=0.01)


def sfx_trophy(n, rng):
    out = np.zeros(n)
    for start, f in ((0.0, 1318.5), (0.08, 1760.0), (0.16, 2637.0)):   # E6, A6, E7
        k = n - n_of(start)
        t = tt(k)
        bell = (np.sin(2 * np.pi * f * t) + 0.4 * np.sin(2 * np.pi * 2 * f * t) * decay(k, 0.08)
                + 0.2 * np.sin(2 * np.pi * 2.76 * f * t) * decay(k, 0.04))
        out[n_of(start):] += bell * attack(k, 0.002) * decay(k, 0.25)
    shimmer = filt(rng.standard_normal(n), "high", 6000) * decay(n, 0.3) * 0.05
    return fade(out + shimmer, out_s=0.1)


def sfx_bomb(n, rng):
    crack = filt(rng.standard_normal(n), "high", 1500) * decay(n, 0.03)
    sub = np.sin(sweep_phase(70, 26, n, glide_s=1.2)) * attack(n, 0.005) * decay(n, 0.6) * 1.2
    roar = lp_sweep(rng.standard_normal(n), 3000, 120) * attack(n, 0.01) * decay(n, 0.7)
    rumble = filt(rng.standard_normal(n), "low", 150) * decay(n, 1.2) * 1.5
    return fade(soft_clip(crack + sub + roar + rumble, 2.0), out_s=0.3)


# ---------------------------------------------------------------- music
def bgm_space(L, rng):
    """Ambient space loop: 8 chords x 8 s in D minor; pads, sub drone, sparse echoing bells, wind."""
    chord_s = L / SR / 8
    chords = [
        [50, 53, 57, 60, 64],   # Dm9
        [46, 50, 53, 57],       # Bbmaj7
        [43, 46, 50, 53, 57],   # Gm9
        [45, 50, 52, 55],       # Asus4(7)
        [50, 53, 57, 60, 64],   # Dm9
        [46, 50, 53, 57, 62],   # Bbmaj7(add D)
        [43, 46, 50, 53, 57],   # Gm9
        [45, 49, 52, 55],       # A7
    ]
    pad = np.zeros((L, 2))
    sub = np.zeros((L, 2))
    bells = np.zeros((L, 2))
    release = 3.0
    for ci, notes in enumerate(chords):
        start = n_of(ci * chord_s)
        k = n_of(chord_s + release)
        env = np.minimum(attack(k, 2.5), np.clip((chord_s + release - tt(k)) / release, 0, 1))
        for m in notes:
            f = midi(m + 12)
            det = 2 ** (7 / 1200)
            left = saw(f, k, rng.uniform(0, 6.28)) + saw(f / det, k, rng.uniform(0, 6.28))
            right = saw(f, k, rng.uniform(0, 6.28)) + saw(f * det, k, rng.uniform(0, 6.28))
            v = filt(np.stack([left, right], 1), "low", 1100) * env[:, None] * 0.12
            add_wrap(pad, start, v)
        f0 = midi(notes[0] - 12)
        drone = np.sin(2 * np.pi * f0 * tt(k)) * env * 0.5
        add_wrap(sub, start, np.stack([drone, drone], 1))
        # Bells: chord tones two octaves up on a sparse half-second grid.
        for step in range(int(chord_s / 0.5)):
            if rng.random() < 0.45:
                m = rng.choice(notes) + 24 + 12 * (rng.random() < 0.3)
                kb = n_of(2.0)
                tb = tt(kb)
                f = midi(m)
                b = (np.sin(2 * np.pi * f * tb) + 0.25 * np.sin(2 * np.pi * 2.01 * f * tb) * decay(kb, 0.3)) \
                    * attack(kb, 0.004) * decay(kb, 0.6) * 0.18
                pan = rng.uniform(0.25, 0.75)
                add_wrap(bells, start + n_of(step * 0.5), np.stack([b * (1 - pan), b * pan], 1))
    bells = pingpong_wrap(bells, 0.75, 0.45)
    # Space wind: band-passed noise, swelling twice per loop (LFO period divides the loop).
    lfo = 0.5 + 0.5 * np.sin(2 * np.pi * 2 * np.arange(L) / L)
    wind = np.stack([filt(rng.standard_normal(L), "bandpass", [300, 1200]) for _ in range(2)], 1) * lfo[:, None] * 0.05
    mix = pad + sub * 0.6 + bells + wind
    return reverb_wrap(mix, 3.5, 0.35, seed=11)


def bgm_boss(L, rng, bpm):
    """Tense boss loop at bpm: kick, snare, hats, 16th bass, ostinato lead, dissonant strings, risers."""
    beat = 60.0 / bpm
    bars = int(round(L / SR / (4 * beat)))
    at = lambda b: n_of(b * beat)   # sample index of beat b
    drums = np.zeros((L, 2))
    music = np.zeros((L, 2))

    k = n_of(0.3)
    kick = np.sin(sweep_phase(160, 42, k, glide_s=0.12)) * decay(k, 0.16)
    kick[:n_of(0.004)] += np.random.default_rng(1).standard_normal(n_of(0.004)) * 0.3
    k = n_of(0.25)
    snare = filt(rng.standard_normal(k), "bandpass", [1000, 6000]) * decay(k, 0.12) * 0.8 \
        + np.sin(2 * np.pi * 190 * tt(k)) * decay(k, 0.06) * 0.6
    k = n_of(0.06)
    hat = filt(rng.standard_normal(k), "high", 7000) * decay(k, 0.02)
    k = n_of(1.6)
    crash = filt(rng.standard_normal(k), "high", 3000) * decay(k, 0.6) * 0.35

    roots = [40, 40, 41, 40, 36, 36, 38, 35]   # E E F E | C C D B  (E Phrygian)
    for bar in range(bars):
        root = roots[bar % 8]
        b0 = bar * 4
        phrase_end = bar % 8 == 7
        for q in range(4):
            add_wrap(drums, at(b0 + q), np.stack([kick, kick], 1) * 0.9)
            if q in (1, 3):
                add_wrap(drums, at(b0 + q), np.stack([snare * 0.9, snare], 1) * 0.5)
        for s in range(16):
            amp = 0.22 if s % 4 == 2 else 0.1
            if phrase_end and s >= 12:
                add_wrap(drums, at(b0 + s / 4), np.stack([snare, snare], 1) * 0.25 * (s - 11) / 4)   # fill
            add_wrap(drums, at(b0 + s / 4), np.stack([hat * 0.8, hat], 1) * amp)
        if bar % 8 == 0:
            add_wrap(drums, at(b0), np.stack([crash, crash * 0.9], 1))

        # Bass: 16th notes on the root, octave pops, sub sine underneath.
        for s in range(16):
            m = root + (12 if s in (6, 14) else 0)
            kn = n_of(beat / 4)
            f = midi(m)
            v = filt(saw(f, kn) + 0.6 * np.sin(2 * np.pi * f / 2 * tt(kn)), "low", 900) \
                * decay(kn, 0.09) * (1.0 if s % 4 == 0 else 0.7) * 0.32
            add_wrap(music, at(b0 + s / 4), np.stack([v, v], 1))
        # Ostinato: 8th notes high up, minor-sixth tension note at the end of the figure.
        for e, iv in enumerate([0, 7, 3, 7, 0, 7, 3, 8]):
            kn = n_of(beat / 2)
            v = filt(pulse(midi(root + 36 + iv), kn, 0.25), "low", 2500) * decay(kn, 0.12) * 0.11
            add_wrap(music, at(b0 + e / 2), np.stack([v * 0.7, v], 1))
        # Strings every 2 bars: root, fifth and the flat ninth (tension), slow swell.
        if bar % 2 == 0:
            kn = n_of(8 * beat + 0.4)
            env = attack(kn, 0.6) * np.clip((8 * beat + 0.4 - tt(kn)) / 0.6, 0, 1)
            for iv, pan in ((12, 0.3), (19, 0.7), (25, 0.5)):
                f = midi(root + iv + 12)
                v = filt(saw(f, kn, 0.3 * iv) + saw(f * 1.004, kn, 0.7 * iv), "low", 1500) * env * 0.06
                add_wrap(music, at(b0), np.stack([v * (1 - pan), v * pan], 1))
        # Riser over the last bar of each 8-bar phrase.
        if phrase_end:
            kn = at(4)
            ramp = np.linspace(0, 1, kn) ** 2
            noise = lp_sweep(rng.standard_normal(kn), 400, 9000, blocks=48) * ramp * 0.18
            tone = np.sin(sweep_phase(200, 1200, kn)) * ramp * 0.06
            add_wrap(music, at(b0), np.stack([noise + tone, noise + tone], 1))

    # Pump the music under the kick (sidechain feel), echo the lead a dotted eighth, small room.
    tb = (np.arange(L) / SR) % beat
    duck = 1.0 - 0.35 * np.exp(-tb / 0.12) * np.minimum(1.0, tb / 0.005)   # 5 ms dip, no click
    music = music * duck[:, None]
    music = music + 0.25 * (pingpong_wrap(music, 0.75 * beat, 0.35, taps=3) - music)
    return reverb_wrap(drums + music, 1.2, 0.15, seed=12)


# ---------------------------------------------------------------- main
RECIPES = {
    "sfx_shoot": sfx_shoot,
    "sfx_player_hit": sfx_player_hit,
    "sfx_enemy_explode": sfx_enemy_explode,
    "sfx_orb": sfx_orb,
    "sfx_trophy": sfx_trophy,
    "sfx_bomb": sfx_bomb,
}


def render(entry):
    rng = np.random.default_rng(sum(map(ord, entry["id"])))   # fixed per sound: same file every run
    if entry["id"] == "bgm_space":
        x = bgm_space(n_of(entry["seconds"]), rng)
    elif entry["id"] == "bgm_boss":
        L = n_of(entry["bars"] * 4 * 60.0 / entry["bpm"])
        x = bgm_boss(L, rng, entry["bpm"])
    else:
        x = RECIPES[entry["id"]](n_of(entry["seconds"]), rng)
    if entry.get("channels", 1) == 2 and x.ndim == 1:
        x = np.stack([x, x], 1)
    x = soft_clip(normalize(x, 0.0) * 0.98, 1.2) if entry.get("loop") else x
    return normalize(x, entry["peak_db"])


def write_wav(path, x):
    pcm = np.clip(np.round(x * 32767), -32768, 32767).astype("<i2")
    with wave.open(path, "wb") as w:
        w.setnchannels(1 if x.ndim == 1 else x.shape[1])
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--only", default="", help="comma-separated ids")
    args = ap.parse_args()
    with open(os.path.join(ROOT, "art", "manifest.yaml"), encoding="utf-8") as f:
        entries = yaml.safe_load(f)["audio"]
    only = {s for s in args.only.split(",") if s}
    os.makedirs(OUT, exist_ok=True)
    for e in entries:
        if only and e["id"] not in only:
            continue
        x = render(e)
        path = os.path.join(OUT, f"SW_{e['id']}.wav")
        write_wav(path, x)
        mono = x if x.ndim == 1 else x.mean(1)
        rms_db = 20 * np.log10(np.sqrt(np.mean(mono ** 2)) + 1e-12)
        seam = ""
        if e.get("loop"):
            # A seamless loop jumps no more from its last to its first sample than inside the file
            # (a drum hit on the downbeat makes a step, as it does on every other downbeat).
            seam = f", loop seam step {abs(mono[0] - mono[-1]):.3f} (largest step inside {np.abs(np.diff(mono)).max():.3f})"
        print(f"{e['id']}: {len(x) / SR:.2f} s, {1 if x.ndim == 1 else x.shape[1]} ch, "
              f"peak {20 * np.log10(np.max(np.abs(x))):.1f} dB, RMS {rms_db:.1f} dB{seam} -> {os.path.relpath(path, ROOT)}")


if __name__ == "__main__":
    main()
