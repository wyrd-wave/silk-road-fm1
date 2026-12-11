"""Reference notes made from physical descriptions (modal synthesis), for instruments
with no recordings at hand. Each is our own: partial ratios and decay times from
the physics of the object, a strike made of filtered noise.
python3 tools/voice_fit/model_refs.py outdir   -> outdir/<name>.f32 (mono, 44.1 kHz, 4 s)"""
import sys, os, numpy as np
SR = 44100; N = 4 * SR; t = np.arange(N) / SR
rng = np.random.default_rng(7)

def modes(f0, parts, strike=0.0, strike_ms=4.0, strike_hz=(2500, 7000)):
    """parts: (ratio, level, decay s). strike: level of a short noise burst (the mallet)."""
    x = np.zeros(N)
    for r, a, d in parts:
        if f0 * r < SR / 2 - 500: x += a * np.sin(2 * np.pi * f0 * r * t + rng.uniform(0, 6.28)) * np.exp(-t / d)
    if strike:
        n = int(strike_ms * SR / 1000) * 6
        b = rng.standard_normal(n) * np.exp(-np.arange(n) / (strike_ms * SR / 1000))
        F = np.fft.rfft(b); fr = np.fft.rfftfreq(n, 1 / SR)
        F[(fr < strike_hz[0]) | (fr > strike_hz[1])] *= 0.05
        b = np.fft.irfft(F, n); x[:n] += strike * b / np.abs(b).max()
    att = np.minimum(1, t / 0.0008); return x * att

def source_filter(f0, dur, formants, breath=0.0, sweep=None, vib=0.0, attack=0.05, release=0.3):
    """A pulse-rich source through resonances (didgeridoo, voice, jaw harp)."""
    ph = np.cumsum(f0 * (1 + vib * np.sin(2 * np.pi * 5 * t)) / SR)
    src = np.zeros(N)
    for h in range(1, int(6000 / f0)):
        src += np.sin(2 * np.pi * h * ph) / h ** 0.7
    src += breath * rng.standard_normal(N)
    S = np.fft.rfft(src); fr = np.fft.rfftfreq(N, 1 / SR)
    y = np.zeros(N)
    if sweep:                                       # a moving formant: render in 50 ms frames
        hop = 2205; win = np.hanning(2 * hop)
        for i in range(0, N - 2 * hop, hop):
            c = sweep(i / SR); seg = src[i:i + 2 * hop] * win
            F = np.fft.rfft(seg); f = np.fft.rfftfreq(2 * hop, 1 / SR)
            g = sum(a / (1 + ((f - fc) / bw) ** 2) for fc, bw, a in formants) + 3 / (1 + ((f - c) / 80) ** 2)
            y[i:i + 2 * hop] += np.fft.irfft(F * g, 2 * hop)
    else:
        g = sum(a / (1 + ((fr - fc) / bw) ** 2) for fc, bw, a in formants)
        y = np.fft.irfft(S * g, N)
    env = np.minimum(1, t / attack) * np.where(t < dur, 1, np.exp(-(t - dur) / release))
    return y * env

M = {
    # lithophone: a stone bar struck with a metal mallet - bright click, then a short stony ring
    'stone': modes(440, [(1, 1, .55), (2.76, .7, .3), (5.40, .45, .14), (8.93, .3, .07), (13.3, .2, .04)],
                   strike=.9, strike_ms=2.5, strike_hz=(3000, 9000)),
    # glazed ceramic tile: higher, drier, faster
    'tile': modes(880, [(1, 1, .35), (2.32, .6, .2), (4.25, .4, .1), (6.63, .25, .05)], strike=.5, strike_ms=2),
    # struck glass bowl: pure and long, slightly beating
    'glass': modes(880, [(1, 1, 2.8), (1.003, .5, 2.8), (2.32, .35, 1.2), (4.25, .15, .5)], strike=.15, strike_ms=1.5),
    # aluminium chime tube (free-free bar modes), long ring
    'chime': modes(880, [(1, .6, 3.5), (2.76, 1, 2.6), (5.40, .6, 1.4), (8.93, .3, .7)], strike=.35, strike_ms=1.5),
    # jaw harp: a buzzy reed drone with the mouth formant sweeping
    'jawharp': source_filter(220, 1.2, [(220, 60, .6)], sweep=lambda s: 700 + 600 * np.sin(2 * np.pi * 1.2 * s),
                             attack=.005, release=.5),
    # didgeridoo: low drone, strong formants, breath
    'didge': source_filter(110, 3.2, [(300, 90, 1), (1300, 220, .8), (2400, 300, .3)], breath=.02, attack=.12),
    # khoomei: low voice with a whistling overtone (8th harmonic)
    'khoomei': source_filter(110, 3.2, [(500, 120, .5), (880, 18, 3), (1700, 200, .2)], breath=.01, vib=.004,
                             attack=.15),
}
if __name__ == '__main__':
    os.makedirs(sys.argv[1], exist_ok=True)
    for k, x in M.items():
        (x / np.abs(x).max() * 0.8).astype(np.float32).tofile(os.path.join(sys.argv[1], k + '.f32'))
        print(k)
