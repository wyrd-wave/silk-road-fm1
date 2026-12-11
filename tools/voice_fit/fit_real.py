"""Fit a Silk Road FM voice so it sounds like a real instrument.
python3 tools/voice_fit/fit_real.py NAME TRANSPOSE factory.bin out.bin GENS ref1 [ref2 ...]
TRANSPOSE (semitones, -24..+24) puts the voice in the instrument's natural octave: the voice is
rendered at A4 + TRANSPOSE and the references are single notes at that pitch. Only measurements
are taken from them (harmonics and third-octave bands at the strike and later in the note, the
loudness curve with its first 100 ms in detail, noise share); no audio is copied.
Seeds are Silk Road's own 128 voices, so every result derives from our own patches."""
import sys, os, random, numpy as np, subprocess
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fit, ana
SR = 44100
T_ENV = np.concatenate([np.arange(0.0, 0.1, 0.005), np.arange(0.1, 3.0, 0.05)])  # loudness curve (s after onset)
BANDS = 100 * 2 ** (np.arange(0, 19) / 3)  # third-octave centres 100 Hz .. 6.4 kHz

def load(path):
    if path.endswith('.f32'): return np.fromfile(path, dtype=np.float32)
    raw = subprocess.run(['ffmpeg', '-v', 'quiet', '-i', path, '-ac', '1', '-ar', str(SR), '-f', 'f32le', '-'],
                         capture_output=True).stdout
    return np.frombuffer(raw, dtype=np.float32).copy()

def harm(x, at, n, f0=440.0):
    seg = x[int(at * SR):int(at * SR) + n]
    if len(seg) < n: seg = np.pad(seg, (0, n - len(seg)))
    if np.sqrt(np.mean(seg ** 2)) < 1e-6: return np.full(12, -60.0)
    S = np.abs(np.fft.rfft(seg * np.hanning(n), n * 4)); fr = np.fft.rfftfreq(n * 4, 1 / SR)
    m = (fr > f0 * 0.94) & (fr < f0 * 1.06); f1 = fr[m][np.argmax(S[m])]   # follow the real pitch
    hs = []
    for h in range(1, 13):
        m = (fr > f1 * h * 0.97) & (fr < f1 * h * 1.03)
        hs.append(20 * np.log10(S[m].max() + 1e-9) if m.any() else -90)
    hs = np.array(hs); return np.clip(hs - hs[0], -60, 20)

def feat(x, f0=440.0):
    x = x / (np.abs(x).max() + 1e-9)
    hop = int(SR * 0.01); env = np.array([np.sqrt(np.mean(x[i:i + hop] ** 2)) for i in range(0, len(x) - hop, hop)])
    on = int(np.argmax(env > 0.05 * env.max())) * hop; x = x[on:]
    if len(x) < int(3.3 * SR): x = np.pad(x, (0, int(3.3 * SR) - len(x)))
    e = np.array([np.sqrt(np.mean(x[int(t * SR):int(t * SR) + (220 if t < 0.1 else 2205)] ** 2) + 1e-12) for t in T_ENV])
    e_db = np.clip(20 * np.log10(e / e.max()), -50, 0)
    resid = 0.0                                  # share of energy outside the harmonics (noise, breath, inharmonic)
    seg = x[int(0.3 * SR):int(0.3 * SR) + 8192]
    if len(seg) == 8192:
        S = np.abs(np.fft.rfft(seg * np.hanning(8192))) ** 2; fr = np.fft.rfftfreq(8192, 1 / SR)
        hm = np.zeros_like(S, bool)
        for h in range(1, 25): hm |= (fr > f0 * h * 0.97) & (fr < f0 * h * 1.03)
        resid = float(S[~hm & (fr < 6000)].sum() / (S[fr < 6000].sum() + 1e-12))
    return dict(early=harm(x, 0.03, 4096, f0), late=harm(x, 0.6, 8192, f0), env=e_db, resid=resid,
                bstrike=bands(x, 0.0, 2048), blate=bands(x, 0.4, 8192))

def bands(x, at, n):
    seg = x[int(at * SR):int(at * SR) + n]
    S = np.abs(np.fft.rfft(seg * np.hanning(n))) ** 2; fr = np.fft.rfftfreq(n, 1 / SR)
    b = np.array([S[(fr >= c / 2 ** (1 / 6)) & (fr < c * 2 ** (1 / 6))].sum() for c in BANDS]) + 1e-12
    b = 10 * np.log10(b / b.max()); return np.clip(b, -50, 0)

W = np.array([3, 2.5, 2, 1.5, 1.2, 1, 1, .8, .6, .5, .4, .3])
def loss(f, T):
    if f is None: return 1e9
    hw = max(0.15, 1 - 1.5 * T['resid'])         # inharmonic targets (stone, bells): bands count more
    L = hw * float(np.sum(W * (f['early'] - T['early']) ** 2) / W.sum()) / 12
    L += hw * float(np.sum(W * (f['late'] - T['late']) ** 2) / W.sum()) / 10
    L += float(np.mean((f['bstrike'] - T['bstrike']) ** 2)) / 6 + float(np.mean((f['blate'] - T['blate']) ** 2)) / 6
    L += float(np.mean((f['env'] - T['env']) ** 2)) / 4
    L += 80 * abs(f['resid'] - T['resid'])
    L += 200 * max(0, f['pk'] - 0.5) + 300 * max(0, 0.12 - f['pk'])
    return L

F0R = 440.0
def measure(a):
    pk = float(np.abs(a).max())
    if pk < 1e-4: return None
    f = feat(a, F0R); f['pk'] = pk; return f

def run(name, tr, factory, out, gens, refs, pop=32, seed=1):
    global F0R; F0R = 440.0 * 2 ** (tr / 12)
    put = lambda v: bytes(v[:117]) + bytes([24 + tr]) + bytes(v[118:])
    F = []
    for r in refs:
        x = load(r); on = int(np.argmax(np.abs(x) > 0.05 * np.abs(x).max()))
        f0 = F0R if r.endswith('.f32') else ana.f0est(x[on:] / (np.abs(x).max() + 1e-9), SR); print(' ref', os.path.basename(r), round(f0, 1), flush=True)
        F.append(feat(x, f0))
    T = {k: np.median([f[k] for f in F], axis=0) for k in ('early', 'late', 'env', 'bstrike', 'blate')}
    T['resid'] = float(np.median([f['resid'] for f in F]))
    print(name, len(F), 'refs; early', np.round(T['early'][:6], 1), 'late', np.round(T['late'][:6], 1), flush=True)
    fac = open(factory, 'rb').read(); own = [put(fac[i * 128:(i + 1) * 128]) for i in range(len(fac) // 128)]
    A = fit.render(own, 1400, 120)
    sc = sorted((loss(measure(A[i]), T), i) for i in range(len(own)))
    print('closest own', [(round(s, 1), i + 1) for s, i in sc[:6]], flush=True)
    seeds = [own[i] for _, i in sc[:8]]
    if os.path.exists(out): seeds = [put(open(out, 'rb').read())] + seeds
    random.seed(seed); P = list(seeds); best = None
    while len(P) < pop: P.append(fit.mutate(random.choice(seeds), 0.6, 1.0))
    for g in range(gens):
        A = fit.render(P, 1400, 120)
        S = sorted(((loss(measure(A[i]), T), P[i]) for i in range(len(P))), key=lambda t: t[0])
        if best is None or S[0][0] < best[0]: best = S[0]
        print(f'{name} gen{g} best {S[0][0]:.2f} median {S[len(S) // 2][0]:.1f}', flush=True)
        keep = S[:pop // 4]; sig = 1.0 if g < gens // 2 else 0.5; P = [k[1] for k in keep]
        while len(P) < pop: P.append(fit.mutate(random.choice(keep)[1], random.choice([.15, .3, .5]), sig))
    v = bytearray(best[1]); v[118:128] = name.upper().ljust(10)[:10].encode()
    open(out, 'wb').write(bytes(v)); print('final', round(best[0], 2), 'start', round(sc[0][0], 2), flush=True)

if __name__ == '__main__':
    run(sys.argv[1], int(sys.argv[2]), sys.argv[3], sys.argv[4], int(sys.argv[5]), sys.argv[6:])
