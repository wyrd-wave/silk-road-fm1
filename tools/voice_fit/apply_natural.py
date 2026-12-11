"""Natural octaves: put voices refitted by fit_real.py (with their transpose) into the bank,
give every other voice the octave its kind lives in, loudness-match, write app/extra_voices.*
python3 tools/voice_fit/apply_natural.py base128.bin fitdir out128.bin
fitdir holds r_<program index>.bin (0-based)."""
import sys, os, glob, re, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fit
from own_carr import carriers
base = open(sys.argv[1], 'rb').read(); V = [bytearray(base[i * 128:(i + 1) * 128]) for i in range(128)]
L = lambda a: np.sqrt(np.mean(a[:61740] ** 2))
t = np.median([L(a) for a in fit.render([bytes(V[i]) for i in range(42)], 1400, 120)])   # loudness before
HAND = {4: 0, 17: 0, 23: -24, 25: -24, 26: -24, 33: -12, 34: -12, 35: -12, 39: -12, 40: -12, 41: -12}
SUFFIX = {'BAS': -24, 'DRN': -12, 'PAD': -12, 'BEL': 12, 'CHM': 12}
fitted = {}
for f in glob.glob(os.path.join(sys.argv[2], 'r_*.bin')):
    i = int(re.search(r'r_(\d+)\.bin', f).group(1)); V[i] = bytearray(open(f, 'rb').read()); fitted[i] = 1
for i in range(128):
    if i in fitted: continue
    name = bytes(V[i][118:128]).decode().strip().upper()
    tr = HAND.get(i, 0) if i < 42 else SUFFIX.get(name.split()[-1], 0) if i > 43 else 0
    V[i][117] = 24 + tr
idx = list(range(128))
for it in range(6):
    A = fit.render([bytes(V[i]) for i in idx], 1400, 120); n = 0
    for i, a in zip(idx, A):
        d = 20 * np.log10(t / (L(a) + 1e-9))
        if abs(d) < 1.5: continue
        step = max(-15, min(15, round(d / 0.75)))
        for o in carriers(V[i]): V[i][o + 14] = max(0, min(99, V[i][o + 14] + step))
        n += 1
    print('level pass', it, 'adjusted', n, flush=True)
A = fit.render([bytes(V[i]) for i in idx], 1400, 120)
for i, a in zip(idx, A):
    d = 20 * np.log10(L(a) / t + 1e-9)
    if abs(d) > 3 or np.abs(a).max() > 0.6:
        print('off', i + 1, bytes(V[i][118:128]).decode(), '%.1f dB' % d, 'pk %.2f' % np.abs(a).max())
names = [bytes(v[118:128]).decode().strip() for v in V]
assert len(set(n.upper() for n in names)) == 128, 'duplicate names'
open(sys.argv[3], 'wb').write(b''.join(bytes(v) for v in V))
row = lambda v, n: '    {' + ','.join(map(str, v)) + '}, /* %s */' % n
old = open('app/extra_voices.inc').read()
head = old[:old.index('static const uint8_t extra_raw')]
mid = old[old.index('};', old.index('static const uint8_t extra_raw')) + 3:old.index('static const uint8_t hand_raw')]
tail = old[old.index('};', old.index('static const uint8_t hand_raw')) + 3:]
open('app/extra_voices.inc', 'w').write(
    head + 'static const uint8_t extra_raw[86][128] = {\n' + '\n'.join(row(V[i], names[i]) for i in range(42, 128)) + '\n};\n'
    + mid + 'static const uint8_t hand_raw[42][128] = {\n' + '\n'.join(row(V[i], names[i]) for i in range(42)) + '\n};\n' + tail)
macro = lambda n: 'X_' + n.upper().replace(' ', '_')
open('app/extra_voices.h', 'w').write('\n'.join(['#ifndef EXTRA_VOICES_H', '#define EXTRA_VOICES_H', 'enum { EX_COUNT = 86 };'] +
    [f'#define {macro(n)} (V_COUNT + {i})' for i, n in enumerate(names[42:])] + ['#endif', '']))
print('written; refitted', sorted(i + 1 for i in fitted))
