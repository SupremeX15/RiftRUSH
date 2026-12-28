"""Synthesizes all original RIFT RUSH sound effects and music (python scripts/generate_audio.py).

Requirements: Python 3.10+, numpy, and ffmpeg on PATH (for OGG encoding).
All sounds are generated from math/noise, so the project ships with 100% original audio.
"""
from __future__ import annotations

import math
import shutil
import subprocess
import tempfile
import wave
from pathlib import Path

import numpy as np

ROOT = Path(__file__).resolve().parent.parent
OUT = ROOT / "assets" / "audio"
OUT.mkdir(parents=True, exist_ok=True)
SR = 44100
RNG = np.random.default_rng(20261228)


# ---------------------------------------------------------------------------
# Basic helpers
# ---------------------------------------------------------------------------
def write_wav(path: Path, data: np.ndarray) -> None:
    data = np.asarray(data, dtype=np.float64)
    if data.ndim == 1:
        data = np.stack([data, data], axis=1)
    peak = np.max(np.abs(data)) + 1e-9
    if peak > 0.98:
        data = data * (0.98 / peak)
    pcm = np.int16(np.clip(data, -1, 1) * 32767)
    with wave.open(str(path), "wb") as w:
        w.setnchannels(2)
        w.setsampwidth(2)
        w.setframerate(SR)
        w.writeframes(pcm.tobytes())


def t_axis(dur: float) -> np.ndarray:
    return np.arange(int(dur * SR), dtype=np.float64) / SR


def env_exp(dur: float, decay: float, attack: float = 0.004) -> np.ndarray:
    t = t_axis(dur)
    a = np.clip(t / max(attack, 1e-4), 0, 1)
    return a * np.exp(-t / decay)


def env_adsr(dur: float, a: float, d: float, s: float, r: float) -> np.ndarray:
    n = int(dur * SR)
    t = np.arange(n) / SR
    e = np.zeros(n)
    for i in range(n):
        x = t[i]
        if x < a:
            e[i] = x / max(a, 1e-5)
        elif x < a + d:
            e[i] = 1 - (1 - s) * ((x - a) / max(d, 1e-5))
        elif x < dur - r:
            e[i] = s
        else:
            e[i] = s * max(0.0, (dur - x) / max(r, 1e-5))
    return e


def midi(note: float) -> float:
    return 440.0 * (2.0 ** ((note - 69) / 12.0))


def sine(freq, dur: float, phase: float = 0.0) -> np.ndarray:
    t = t_axis(dur)
    if np.isscalar(freq):
        return np.sin(2 * np.pi * freq * t + phase)
    f = np.asarray(freq)
    return np.sin(2 * np.pi * np.cumsum(f) / SR + phase)


def sweep(f0: float, f1: float, dur: float, curve: float = 1.0) -> np.ndarray:
    t = t_axis(dur)
    k = (t / max(dur, 1e-5)) ** curve
    return f0 + (f1 - f0) * k


def polyblep_saw(freq, dur: float, detune: float = 0.0) -> np.ndarray:
    t = t_axis(dur)
    f = (freq * (1.0 + detune)) if np.isscalar(freq) else freq
    if np.isscalar(f):
        ph = (t * f) % 1.0
        dt = f / SR
    else:
        ph = (np.cumsum(f) / SR) % 1.0
        dt = f / SR
    y = 2.0 * ph - 1.0
    # polyBLEP correction around wrap
    m = ph < dt
    x = ph[m] / dt[m] if not np.isscalar(dt) else ph[m] / dt
    y[m] -= x + x - x * x - 1.0
    m2 = ph > 1.0 - (dt if np.isscalar(dt) else dt)
    x2 = (ph[m2] - 1.0) / (dt if np.isscalar(dt) else dt[m2])
    y[m2] -= x2 * x2 + x2 + x2 + 1.0
    return y


def square(freq, dur: float, duty: float = 0.5) -> np.ndarray:
    t = t_axis(dur)
    if np.isscalar(freq):
        ph = (t * freq) % 1.0
    else:
        ph = (np.cumsum(freq) / SR) % 1.0
    return np.where(ph < duty, 1.0, -1.0)


def triangle(freq, dur: float) -> np.ndarray:
    t = t_axis(dur)
    if np.isscalar(freq):
        ph = (t * freq) % 1.0
    else:
        ph = (np.cumsum(freq) / SR) % 1.0
    return 4.0 * np.abs(ph - 0.5) - 1.0


def noise(dur: float) -> np.ndarray:
    return RNG.uniform(-1.0, 1.0, int(dur * SR))


def lowpass(x: np.ndarray, cutoff: float, order: int = 2) -> np.ndarray:
    # FFT brick-ish low-pass with soft rolloff; fine for short effects and offline rendering.
    n = len(x)
    if n < 8:
        return x
    spec = np.fft.rfft(x)
    freqs = np.fft.rfftfreq(n, 1.0 / SR)
    resp = 1.0 / np.sqrt(1.0 + (freqs / cutoff) ** (2 * order))
    return np.fft.irfft(spec * resp, n)


def highpass(x: np.ndarray, cutoff: float, order: int = 2) -> np.ndarray:
    return x - lowpass(x, cutoff, order)


def add(buf: np.ndarray, start: int, sig: np.ndarray, gain: float = 1.0, pan: float = 0.0) -> None:
    """Mix a mono signal into a stereo buffer at a sample offset (no wrap)."""
    n = buf.shape[0]
    if start >= n:
        return
    sig = sig[: n - start]
    l = math.cos((pan + 1.0) * math.pi / 4.0)
    r = math.sin((pan + 1.0) * math.pi / 4.0)
    buf[start:start + len(sig), 0] += sig * gain * l * 1.4142
    buf[start:start + len(sig), 1] += sig * gain * r * 1.4142


def add_wrap(buf: np.ndarray, start_sec: float, sig: np.ndarray, gain: float = 1.0, pan: float = 0.0) -> None:
    """Mix into a loop buffer with wrap-around so loop tails stay seamless."""
    n = buf.shape[0]
    idx = (int(start_sec * SR) + np.arange(len(sig))) % n
    l = math.cos((pan + 1.0) * math.pi / 4.0)
    r = math.sin((pan + 1.0) * math.pi / 4.0)
    np.add.at(buf[:, 0], idx, sig * gain * l * 1.4142)
    np.add.at(buf[:, 1], idx, sig * gain * r * 1.4142)


# ---------------------------------------------------------------------------
# Sound effects
# ---------------------------------------------------------------------------
def make_sfx() -> None:
    def out(name: str, data: np.ndarray, gain: float = 0.85) -> None:
        data = np.asarray(data, dtype=np.float64)
        if data.ndim == 1:
            data = np.stack([data, data], axis=1)
        peak = np.max(np.abs(data)) + 1e-9
        data = data / peak * 0.92
        path = OUT / f"{name}.wav"
        with wave.open(str(path), "wb") as w:
            w.setnchannels(2)
            w.setsampwidth(2)
            w.setframerate(SR)
            w.writeframes(np.int16(np.clip(data, -1, 1) * 32767).tobytes())

    # UI hover: tiny soft glass tick
    t = t_axis(0.055)
    sig = np.sin(2 * np.pi * 1250 * t) * np.exp(-t / 0.012) * 0.5 + np.sin(2 * np.pi * 1870 * t) * np.exp(-t / 0.008) * 0.2
    out("ui_hover", sig)

    # UI click: two-tone blip
    dur = 0.11
    t = t_axis(dur)
    f = sweep(640, 980, dur)
    sig = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.035)
    sig[: int(0.003 * SR)] *= np.linspace(0, 1, int(0.003 * SR))
    sig += noise(dur) * np.exp(-t / 0.004) * 0.15
    out("ui_click", sig)

    # Back / cancel
    dur = 0.14
    t = t_axis(dur)
    f = sweep(620, 320, dur, 0.7)
    out("ui_back", np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.05) + noise(dur) * np.exp(-t / 0.006) * 0.08)

    # Jump: snappy upward whoosh with pluck
    dur = 0.22
    t = t_axis(dur)
    f = sweep(240, 760, dur, 0.6)
    sig = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.085) * 0.75
    sig += np.sin(2 * np.pi * np.cumsum(f * 2.0) / SR) * np.exp(-t / 0.035) * 0.22
    air = highpass(noise(dur), 2400) * np.sin(np.pi * np.clip(t / dur, 0, 1)) ** 2 * 0.22
    out("jump", sig + air)

    # Slide: airy downward friction sweep
    dur = 0.3
    t = t_axis(dur)
    n = noise(dur)
    sw = sweep(2200, 520, dur, 0.8)
    # crude moving resonance by ring-mod + lowpass
    air = highpass(n, 700) * np.sin(np.pi * t / dur) ** 1.3 * 0.55
    tone = np.sin(2 * np.pi * np.cumsum(sw) / SR) * np.exp(-t / 0.14) * 0.22
    out("slide", air + tone)

    # Land: low soft thump
    dur = 0.13
    t = t_axis(dur)
    f = sweep(130, 52, dur, 0.5)
    out("land", np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.045) + noise(dur) * np.exp(-t / 0.012) * 0.15)

    # Coin: bright two-partial chime
    dur = 0.28
    t = t_axis(dur)
    sig = np.zeros_like(t)
    for start, f0 in ((0.0, 1318.5), (0.055, 1975.5)):
        tt = np.clip(t - start, 0, None)
        on = (t >= start).astype(float)
        sig += on * (np.sin(2 * np.pi * f0 * tt) + 0.3 * np.sin(2 * np.pi * f0 * 2.01 * tt)) * np.exp(-tt / 0.075) * 0.55
    out("coin", sig)

    # Energy fragment: glassy rising arpeggio
    dur = 0.36
    buf = np.zeros(int(dur * SR))
    for i, f0 in enumerate((880, 1174.7, 1568, 2349.3)):
        tt = t_axis(0.18)
        seg = (np.sin(2 * np.pi * f0 * tt) + 0.25 * np.sin(2 * np.pi * f0 * 2 * tt)) * np.exp(-tt / 0.055)
        st = int(i * 0.045 * SR)
        buf[st:st + len(seg)] += seg * 0.6
    out("energy", buf)

    # Shadow prism: mysterious shimmering chord
    dur = 0.65
    t = t_axis(dur)
    sig = np.zeros_like(t)
    for k, f0 in enumerate((523.25, 659.25, 987.77, 1318.5, 1567.98)):
        delay = 0.035 * k
        tt = np.clip(t - delay, 0, None)
        on = (t >= delay).astype(float)
        sig += on * np.sin(2 * np.pi * f0 * tt + 0.4 * np.sin(2 * np.pi * 6 * tt)) * np.exp(-tt / 0.22) * 0.32
    out("prism", sig)

    # Power-up: major arpeggio fanfare
    notes = (523.25, 659.25, 783.99, 1046.5, 1318.5)
    buf = np.zeros(int(0.62 * SR))
    for i, f0 in enumerate(notes):
        tt = t_axis(0.34)
        seg = (np.sin(2 * np.pi * f0 * tt) + 0.35 * np.sin(2 * np.pi * f0 * 2 * tt) + 0.15 * square(f0, 0.34)) * np.exp(-tt / 0.11) * env_adsr(0.34, 0.004, 0.05, 0.6, 0.1)
        st = int(i * 0.062 * SR)
        buf[st:st + len(seg)] += seg * 0.5
    out("powerup", buf)

    # Shield break: glassy crash + downward metal
    dur = 0.5
    t = t_axis(dur)
    n = highpass(noise(dur), 1400) * np.exp(-t / 0.075) * 0.75
    metal = np.zeros_like(t)
    for f0 in (1900, 2430, 3120):
        metal += np.sin(2 * np.pi * f0 * t) * np.exp(-t / 0.11) * 0.2
    thump = np.sin(2 * np.pi * np.cumsum(sweep(240, 70, dur, 0.5)) / SR) * np.exp(-t / 0.09) * 0.5
    out("shield_break", n + metal + thump)

    # Reality shift: rising/falling sci-fi sweep with glitchy tail
    dur = 0.62
    t = t_axis(dur)
    up = sweep(160, 1100, dur, 0.55)
    down = sweep(1500, 300, dur, 0.7)
    sig = np.sin(2 * np.pi * np.cumsum(up) / SR) * np.exp(-t / 0.19) * 0.4
    sig += np.sin(2 * np.pi * np.cumsum(down) / SR) * np.exp(-t / 0.13) * 0.25
    sig += highpass(noise(dur), 900) * np.sin(np.pi * t / dur) ** 1.4 * 0.35
    glitch = np.sign(np.sin(2 * np.pi * 55 * t)) * 0.09 * np.exp(-((t - 0.32) ** 2) / 0.004)
    sig += glitch
    for k in range(3):
        tick_t = 0.05 + k * 0.07
        sig += np.sin(2 * np.pi * (1800 + 300 * k) * np.clip(t - tick_t, 0, None)) * (t >= tick_t) * np.exp(-np.clip(t - tick_t, 0, None) / 0.012) * 0.16
    out("shift", sig)

    # Shift denied: muted double buzz
    dur = 0.2
    t = t_axis(dur)
    gate = ((t < 0.075) | ((t > 0.105) & (t < 0.18))).astype(float)
    sig = (square(155, dur, 0.5) + 0.3 * np.sin(2 * np.pi * 77.5 * t)) * gate * 0.35
    out("shift_denied", lowpass(sig, 900))

    # Near miss: short whoosh + bright satisfying sparkle tick
    dur = 0.27
    t = t_axis(dur)
    wh = highpass(noise(dur), 700) * np.exp(-((t - 0.055) ** 2) / 0.0022) * 0.55
    ping = np.sin(2 * np.pi * 1975 * t) * np.exp(-t / 0.045) * 0.34
    ping += np.sin(2 * np.pi * 2637 * t) * np.exp(-np.clip(t - 0.03, 0, None) / 0.06) * (t >= 0.03) * 0.25
    out("near_miss", wh + ping)

    # Dash: quick forward burst
    dur = 0.3
    t = t_axis(dur)
    whoosh = highpass(noise(dur), 500) * np.sin(np.pi * t / dur) ** 1.1 * 0.6
    zap = np.sin(2 * np.pi * np.cumsum(sweep(320, 1400, dur, 0.5)) / SR) * np.exp(-t / 0.09) * 0.35
    out("dash", whoosh + zap)

    # Hit: crunch + low impact
    dur = 0.65
    t = t_axis(dur)
    crunch = lowpass(noise(dur), 3800) * np.exp(-t / 0.085) * 0.85
    boom = np.sin(2 * np.pi * np.cumsum(sweep(160, 42, dur, 0.45)) / SR) * np.exp(-t / 0.18) * 0.85
    crack = highpass(noise(dur), 2500) * np.exp(-t / 0.02) * 0.5
    out("hit", crunch + boom + crack)

    # Game over: descending minor motif
    dur = 1.9
    buf = np.zeros(int(dur * SR))
    seq = ((0.0, 440.0), (0.24, 349.23), (0.48, 293.66), (0.72, 220.0), (1.02, 164.81))
    for start, f0 in seq:
        tt = t_axis(0.8)
        env = env_adsr(0.8, 0.01, 0.12, 0.55, 0.5)
        seg = (0.55 * polyblep_saw(f0, 0.8) + 0.35 * np.sin(2 * np.pi * f0 * tt) + 0.2 * np.sin(2 * np.pi * f0 * 0.5 * tt)) * env
        st = int(start * SR)
        s = seg[: len(buf) - st]
        buf[st:st + len(s)] += s * 0.45
    out("game_over", lowpass(buf, 2400))

    # Unlock: celebratory arpeggio
    buf = np.zeros(int(0.9 * SR))
    for i, (f0, st) in enumerate(((523.25, 0.0), (659.25, 0.08), (783.99, 0.16), (1046.5, 0.24), (1318.5, 0.34))):
        tt = t_axis(0.55)
        seg = (np.sin(2 * np.pi * f0 * tt) + 0.3 * np.sin(2 * np.pi * f0 * 2 * tt)) * np.exp(-tt / 0.2) * env_adsr(0.55, 0.005, 0.08, 0.55, 0.25)
        st_i = int(st * SR)
        buf[st_i:st_i + len(seg)] += seg * 0.42
    out("unlock", buf)

    # Achievement: short brass-like fanfare
    buf = np.zeros(int(1.1 * SR))
    for i, (f0, st, ln) in enumerate(((392.0, 0.0, 0.18), (523.25, 0.13, 0.18), (659.25, 0.26, 0.25), (783.99, 0.42, 0.62))):
        tt = t_axis(ln + 0.25)
        env = env_adsr(ln + 0.25, 0.012, 0.08, 0.65, 0.22)
        seg = (polyblep_saw(f0, ln + 0.25) * 0.5 + square(f0, ln + 0.25, 0.5) * 0.16 + np.sin(2 * np.pi * f0 * tt) * 0.4) * env
        st_i = int(st * SR)
        s = seg[: len(buf) - st_i]
        buf[st_i:st_i + len(s)] += s * 0.38
    out("achievement", lowpass(buf, 3200))

    # Mission claim: coin cascade
    buf = np.zeros(int(0.6 * SR))
    for i in range(8):
        base = 1046.5 * (1.12246 ** (i % 5)) * (2.0 if i > 4 else 1.0)
        tt = t_axis(0.2)
        seg = (np.sin(2 * np.pi * base * tt) + 0.3 * np.sin(2 * np.pi * base * 2 * tt)) * np.exp(-tt / 0.055)
        st_i = int((0.005 + i * 0.046) * SR)
        buf[st_i:st_i + len(seg)] += seg * 0.36
    out("mission_claim", buf)

    # Combo up
    dur = 0.2
    t = t_axis(dur)
    f = sweep(740, 1560, dur, 0.5)
    out("combo_up", np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / 0.065) + 0.25 * np.sin(2 * np.pi * 2 * np.cumsum(f) / SR) * np.exp(-t / 0.04))

    print(f"  generated {len(list(OUT.glob('*.wav')))} sound effects")


# ---------------------------------------------------------------------------
# Music
# ---------------------------------------------------------------------------
def kick(amp: float = 1.0, long: bool = False) -> np.ndarray:
    dur = 0.5 if long else 0.34
    t = t_axis(dur)
    f = sweep(155, 43, dur, 0.38)
    body = np.sin(2 * np.pi * np.cumsum(f) / SR) * np.exp(-t / (0.2 if long else 0.14))
    click = highpass(noise(dur), 3000) * np.exp(-t / 0.004) * 0.2
    return (body + click) * amp


def snare(amp: float = 1.0) -> np.ndarray:
    dur = 0.24
    t = t_axis(dur)
    n = highpass(noise(dur), 1200) * np.exp(-t / 0.075) * 0.8
    tone = np.sin(2 * np.pi * np.cumsum(sweep(230, 150, dur, 0.5)) / SR) * np.exp(-t / 0.045) * 0.45
    return (n + tone) * amp


def clap(amp: float = 1.0) -> np.ndarray:
    dur = 0.26
    n = highpass(noise(dur), 900)
    t = t_axis(dur)
    env = np.zeros_like(t)
    for c in (0.0, 0.012, 0.026):
        env += (t >= c) * np.exp(-np.clip(t - c, 0, None) / 0.025)
    env += (t >= 0.038) * np.exp(-np.clip(t - 0.038, 0, None) / 0.07) * 0.7
    return n * env * 0.5 * amp


def hat(amp: float = 1.0, open_hat: bool = False) -> np.ndarray:
    dur = 0.28 if open_hat else 0.06
    t = t_axis(dur)
    n = highpass(highpass(noise(dur), 6000), 3500)
    return n * np.exp(-t / (0.11 if open_hat else 0.017)) * 0.4 * amp


def pad_note(freq: float, dur: float, gain: float = 0.18) -> np.ndarray:
    t = t_axis(dur)
    lfo = 1.0 + 0.12 * np.sin(2 * np.pi * 0.27 * t)
    y = np.zeros_like(t)
    for k, det in enumerate((-0.006, 0.0, 0.007)):
        y += polyblep_saw(freq, dur, det + (k - 1) * 0.0008)
    y = lowpass(y, min(2800.0, freq * 5.0 + 300.0), 2) / 3.0
    env = env_adsr(dur, 0.35, 0.4, 0.8, 0.45)
    return y * env * lfo * gain


def pluck(freq: float, dur: float, wave_kind: str = "saw", gain: float = 0.16) -> np.ndarray:
    if wave_kind == "square":
        y = square(freq, dur, 0.35) * 0.6 + triangle(freq, dur) * 0.3
    elif wave_kind == "bell":
        y = np.sin(2 * np.pi * freq * t_axis(dur)) + 0.35 * np.sin(2 * np.pi * freq * 2.0 * t_axis(dur)) + 0.15 * np.sin(2 * np.pi * freq * 3.01 * t_axis(dur))
    else:
        y = polyblep_saw(freq, dur) * 0.55 + np.sin(2 * np.pi * freq * t_axis(dur)) * 0.35
    t = t_axis(dur)
    env = np.clip(t / 0.006, 0, 1) * np.exp(-t / (dur * 0.32))
    # quick release at the very end
    rel = np.clip((dur - t) / 0.02, 0, 1)
    return y * env * rel * gain


def bass_note(freq: float, dur: float, gain: float = 0.32, drive: float = 0.0) -> np.ndarray:
    t = t_axis(dur)
    y = polyblep_saw(freq, dur) * 0.55 + square(freq, dur, 0.5) * 0.25 + np.sin(2 * np.pi * freq * t) * 0.45
    y = lowpass(y, 380.0 + 650.0 * (1.0 - min(1.0, dur / 0.5)), 2)
    if drive > 0:
        y = np.tanh(y * (1.0 + drive * 3.0)) * 0.8
    env = env_adsr(dur, 0.006, 0.08, 0.72, 0.04)
    return y * env * gain


def echo(buf: np.ndarray, delay_sec: float, feedback: float = 0.38, mix: float = 0.3, taps: int = 4) -> np.ndarray:
    """Circular ping-pong delay that respects loop phase."""
    n = buf.shape[0]
    wet = np.zeros_like(buf)
    d = int(delay_sec * SR)
    for k in range(1, taps + 1):
        src = np.roll(buf, d * k, axis=0)
        g = mix * (feedback ** (k - 1))
        if k % 2 == 1:
            wet[:, 0] += src[:, 1] * g
            wet[:, 1] += src[:, 0] * g * 0.65
        else:
            wet[:, 0] += src[:, 0] * g * 0.65
            wet[:, 1] += src[:, 1] * g
    return buf + wet


def soft_limit(buf: np.ndarray, drive: float = 1.15) -> np.ndarray:
    peak = np.max(np.abs(buf)) + 1e-9
    return np.tanh(buf / peak * drive) / np.tanh(drive) * 0.94


def compose_track(name: str, bpm: float, bars: int, progression: list[list[int]], style: str) -> np.ndarray:
    beat = 60.0 / bpm
    bar = beat * 4.0
    total = bars * bar
    n = int(round(total * SR))
    mix = np.zeros((n, 2))
    drums = np.zeros((n, 2))
    bass = np.zeros((n, 2))
    pads = np.zeros((n, 2))
    arp = np.zeros((n, 2))
    lead = np.zeros((n, 2))
    fx = np.zeros((n, 2))

    def sec(x: float) -> float:
        return x * beat

    for b in range(bars):
        chord = progression[b % len(progression)]
        t0 = b * bar
        root = chord[0]

        # ---------------- drums -----------------
        if style == "menu":
            add_wrap(drums, sec(b * 4 + 0), kick(0.55), 0.8)
            add_wrap(drums, sec(b * 4 + 2.5), kick(0.35), 0.8)
            for e in range(8):
                add_wrap(drums, sec(b * 4 + e * 0.5), hat(0.35 + 0.15 * (e % 2 == 1)), 0.6, pan=0.25 if e % 2 else -0.25)
            if b % 4 == 3:
                add_wrap(drums, sec(b * 4 + 3.5), snare(0.4), 0.7)
        elif style == "normal":
            add_wrap(drums, sec(b * 4 + 0), kick(1.0), 0.95)
            add_wrap(drums, sec(b * 4 + 1), kick(0.85), 0.95)
            add_wrap(drums, sec(b * 4 + 2), kick(1.0), 0.95)
            add_wrap(drums, sec(b * 4 + 3), kick(0.85), 0.95)
            if b % 2 == 0 or b >= 16:
                add_wrap(drums, sec(b * 4 + 1), snare(0.85), 0.9, pan=0.05)
                add_wrap(drums, sec(b * 4 + 3), snare(0.85), 0.9, pan=-0.05)
            if b % 8 == 7:
                for s16 in range(4):
                    add_wrap(drums, sec(b * 4 + 3.5 + s16 * 0.125), snare(0.45 + 0.1 * s16), 0.8)
            for e in range(16):
                vel = 0.5 if e % 4 == 0 else (0.85 if e % 4 == 2 else 0.32)
                add_wrap(drums, sec(b * 4 + e * 0.25), hat(vel, open_hat=(e % 8 == 6)), 0.6, pan=0.3 * (1 if e % 2 else -1))
            if b % 4 == 0:
                add_wrap(drums, sec(b * 4 + 0), clap(0.5), 0.6, pan=-0.2)
        else:  # shadow: driving, broken beat
            for e in range(8):
                add_wrap(drums, sec(b * 4 + e * 0.5), kick(0.95 if e % 2 == 0 else 0.6), 0.95)
            add_wrap(drums, sec(b * 4 + 1), snare(0.95), 0.95)
            add_wrap(drums, sec(b * 4 + 3), snare(0.95), 0.95)
            add_wrap(drums, sec(b * 4 + 2.75), snare(0.45), 0.8, pan=0.2)
            if b % 4 == 3:
                add_wrap(drums, sec(b * 4 + 3.5), clap(0.8), 0.8, pan=-0.2)
                for s16 in range(4):
                    add_wrap(drums, sec(b * 4 + 3.5 + s16 * 0.125), kick(0.5), 0.85)
            for e in range(16):
                vel = 0.55 if e % 2 == 0 else 0.3
                add_wrap(drums, sec(b * 4 + e * 0.25), hat(vel, open_hat=(e in (3, 11))), 0.6, pan=0.28 * (1 if e % 4 < 2 else -1))
            add_wrap(drums, sec(b * 4 + 1.75), hat(0.5, True), 0.6, pan=0.35)

        # ---------------- bass -----------------
        if style == "menu":
            for k in range(2):
                note = root - 12
                add_wrap(bass, t0 + k * bar * 0.5, bass_note(midi(note), bar * 0.48, 0.28) * env_adsr(bar * 0.48, 0.03, 0.25, 0.65, 0.2), 0.9)
        elif style == "normal":
            for e in range(8):
                note = root - 12 + (12 if e in (3, 7) else 0) + (7 if e == 5 and b % 2 == 1 else 0)
                add_wrap(bass, sec(b * 4 + e * 0.5), bass_note(midi(note), sec(0.42), 0.34), 1.0)
        else:
            for s16 in range(16):
                note = root - 12 + (12 if s16 in (2, 6, 10, 14) else 0) + (-2 if s16 in (7, 15) else 0)
                dur = sec(0.22) if s16 % 4 != 3 else sec(0.3)
                add_wrap(bass, sec(b * 4 + s16 * 0.25), bass_note(midi(note), dur, 0.33, drive=0.7), 0.95)

        # ---------------- pads -----------------
        for k, note in enumerate(chord[1:]):
            dur = bar + 0.25
            p = pad_note(midi(note), dur, 0.16 if style != "shadow" else 0.13)
            add_wrap(pads, t0, p, 1.0, pan=-0.35 + 0.35 * k)
        # octave shimmer for menu/shadow
        if style in ("menu", "shadow"):
            add_wrap(pads, t0, pad_note(midi(chord[1] + 12), bar + 0.2, 0.07), 1.0, pan=0.3)

        # ---------------- arpeggio -----------------
        if style == "menu":
            tones = [chord[0] + 12, chord[1], chord[2], chord[3], chord[2], chord[1], chord[2], chord[0] + 24]
            for e in range(16):
                if e % 2 == 1 and b % 2 == 1:
                    continue
                note = tones[e % len(tones)]
                vol = 0.82 if e % 4 == 0 else 0.58
                add_wrap(arp, sec(b * 4 + e * 0.25), pluck(midi(note), sec(0.7), "bell", 0.15) * vol, 1.0, pan=0.4 * math.sin(e * 0.9 + b))
        elif style == "normal":
            tones = [chord[0] + 12, chord[1], chord[2], chord[3], chord[2], chord[1], chord[2], chord[0] + 12]
            for e in range(16):
                note = tones[e % len(tones)] + (12 if (e % 8) in (3, 6) else 0)
                vol = 0.95 if e % 4 == 0 else 0.6
                add_wrap(arp, sec(b * 4 + e * 0.25), pluck(midi(note), sec(0.34), "saw", 0.11) * vol, 1.0, pan=0.45 * math.sin(e * 1.1 + b * 0.4))
            if b >= 16:
                for e in (0, 3, 6, 8, 11, 14):
                    note = chord[2] + 12 + (12 if e in (6, 14) else 0)
                    add_wrap(arp, sec(b * 4 + e * 0.25), pluck(midi(note), sec(0.7), "bell", 0.12), 1.0, pan=0.25)
        else:
            for e in range(16):
                note = chord[(e * 3 + b) % len(chord)] + 12 + (12 if e % 5 == 0 else 0)
                g = 0.065 + 0.025 * (1 if e % 4 == 0 else 0)
                sig = pluck(midi(note), sec(0.2), "square", g)
                # bitcrushed sting on some hits
                if e in (2, 7, 10, 13):
                    sig = np.round(sig * 10) / 10
                add_wrap(arp, sec(b * 4 + e * 0.25), sig, 1.0, pan=0.55 * math.sin(e * 2.1 + b * 0.7))
            if b % 2 == 0:
                add_wrap(arp, sec(b * 4 + 3.75), pluck(midi(chord[0] + 24), sec(0.35), "bell", 0.12), 1.0, pan=-0.3)

        # ---------------- lead / motif -----------------
        if style == "menu":
            if b % 8 in (4, 5, 6, 7):
                motif = [(0.0, chord[2] + 12, 1.5), (1.5, chord[3] + 12, 0.75), (2.25, chord[2] + 12, 1.0), (3.25, chord[1] + 12, 0.75)]
                for off, note, ln in motif:
                    add_wrap(lead, sec(b * 4 + off), pluck(midi(note), sec(ln + 0.4), "bell", 0.13), 1.0, pan=-0.2)
        elif style == "normal":
            if b % 8 in (4, 5, 6, 7) or b >= 24:
                motif = [(0.0, chord[2] + 12, 0.75), (0.75, chord[3] + 12, 0.75), (1.5, chord[2] + 12, 1.0),
                         (2.5, chord[1] + 12, 0.5), (3.0, chord[2] + 12, 0.5), (3.5, chord[0] + 24, 0.5)]
                for off, note, ln in motif:
                    add_wrap(lead, sec(b * 4 + off), pluck(midi(note), sec(ln + 0.35), "saw", 0.13), 1.0, pan=0.12)
        else:
            if b % 8 in (2, 3, 6, 7) or b >= 24:
                motif = [(0.0, chord[1] + 12, 0.5), (0.5, chord[1] + 13, 0.5), (1.0, chord[2] + 12, 1.0),
                         (2.0, chord[1] + 12, 0.75), (2.75, chord[0] + 24, 1.0)]
                for off, note, ln in motif:
                    add_wrap(lead, sec(b * 4 + off), pluck(midi(note), sec(ln + 0.3), "square", 0.11), 1.0, pan=-0.15)

        # FX: risers into each 8-bar phrase
        if b % 8 == 7:
            dur = bar
            tt = t_axis(dur)
            nz = highpass(noise(dur), 1800) * (tt / dur) ** 2.2 * (0.13 if style != "shadow" else 0.16)
            bend = np.sin(2 * np.pi * np.cumsum(sweep(300, 1400 if style != "shadow" else 2400, dur, 1.3)) / SR) * (tt / dur) ** 2 * 0.06
            add_wrap(fx, t0, nz + bend, 1.0, pan=0.0)

    # Processing
    arp = echo(arp, beat * 0.75, 0.36, 0.26, 4)
    lead = echo(lead, beat * 0.5, 0.32, 0.25, 4)
    pads = echo(pads, bar * 0.5, 0.25, 0.16, 2)
    if style == "shadow":
        # subtle sidechain pump: duck pads/arp on kicks via repeating envelope
        nbeats = int(round(total / beat))
        env = np.ones(n)
        for bb in range(nbeats):
            s = int(bb * beat * SR)
            ln = min(int(beat * 0.45 * SR), n - s)
            if ln > 0:
                env[s:s + ln] *= 1.0 - 0.35 * np.exp(-np.arange(ln) / (0.12 * beat * SR))
        pads *= env[:, None]
        arp *= (0.6 + 0.4 * env)[:, None]
    elif style == "normal":
        env = np.ones(n)
        for bb in range(int(round(total / beat))):
            s = int(bb * beat * SR)
            ln = min(int(beat * 0.4 * SR), n - s)
            if ln > 0:
                env[s:s + ln] *= 1.0 - 0.22 * np.exp(-np.arange(ln) / (0.1 * beat * SR))
        pads *= env[:, None]
        bass *= (0.7 + 0.3 * env)[:, None]

    mix = drums * 0.8 + bass * 1.0 + pads * (1.15 if style == "menu" else 0.95) + arp * (1.05 if style != "shadow" else 0.9) + lead * 0.95 + fx * 0.9
    mix = soft_limit(mix, 1.2 if style != "menu" else 1.0)
    print(f"  composed {name}: {total:.1f}s @ {bpm:g} BPM, {bars} bars")
    return mix


def write_ogg(name: str, data: np.ndarray) -> None:
    ffmpeg = shutil.which("ffmpeg")
    if not ffmpeg:
        raise RuntimeError("ffmpeg is required to encode OGG music")
    with tempfile.TemporaryDirectory() as td:
        wav_path = Path(td) / f"{name}.wav"
        write_wav(wav_path, data)
        ogg_path = OUT / f"{name}.ogg"
        subprocess.run([ffmpeg, "-y", "-loglevel", "error", "-i", str(wav_path), "-c:a", "libvorbis", "-q:a", "5", str(ogg_path)], check=True)
    print(f"  wrote {name}.ogg ({(OUT / (name + '.ogg')).stat().st_size / 1024:.0f} KB)")


def make_music() -> None:
    # MIDI numbers. A minor-ish / D minor palettes.
    # Am = A2(45) root, C4(60) E4(64) A4(69); F = F2(41), A3(57) C4(60) F4(65); C=48, E4? keep close voicings
    menu_prog = [
        [45, 57, 60, 64],  # Am
        [41, 57, 60, 65],  # F
        [48, 55, 60, 64],  # C
        [43, 55, 59, 62],  # G
        [45, 57, 60, 64],  # Am
        [41, 57, 60, 65],  # F
        [50, 57, 62, 65],  # Dm
        [40, 55, 59, 64],  # Em
    ]
    menu = compose_track("menu_theme", 90.0, 16, menu_prog, "menu")
    write_ogg("menu_theme", menu)

    normal_prog = [
        [45, 57, 60, 64],  # Am
        [41, 57, 60, 65],  # F
        [48, 55, 60, 64],  # C
        [43, 55, 59, 62],  # G
    ]
    normal = compose_track("run_normal", 118.0, 32, normal_prog, "normal")
    write_ogg("run_normal", normal)

    shadow_prog = [
        [38, 57, 62, 65],  # Dm
        [34, 53, 58, 62],  # Bb
        [43, 55, 58, 62],  # Gm
        [33, 52, 57, 61],  # A
    ]
    shadow = compose_track("run_shadow", 132.0, 32, shadow_prog, "shadow")
    write_ogg("run_shadow", shadow)


def main() -> None:
    print("Synthesizing RIFT RUSH audio...")
    make_sfx()
    make_music()
    print("Done.")


if __name__ == "__main__":
    main()
