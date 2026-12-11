"""Put voices fitted by fit_real.py into the factory bank and loudness-match them.
python3 tools/voice_fit/apply_real.py cur128.bin fitdir out128.bin
fitdir holds r_<program index>.bin (0-based). Programs 5 and 18 (DUDUK, BANSURI) take the
voices fitted to real duduk / bansuri recordings (until now programs 43 / 44); those two slots
then hold the new SHAKUHACHI / GUZHENG fits. Writes app/extra_voices.inc (hand_raw + extra_raw)
and app/extra_voices.h."""
import sys, os, glob, re, numpy as np
sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
import fit
from own_carr import carriers
cur = open(sys.argv[1], 'rb').read(); V = [bytearray(cur[i * 128:(i + 1) * 128]) for i in range(128)]
def named(v, n): v = bytearray(v); v[118:128] = n.ljust(10)[:10].encode(); return v
changed = set()
V[4] = named(V[42], 'DUDUK'); V[17] = named(V[43], 'BANSURI'); changed |= {4, 17}
for f in glob.glob(os.path.join(sys.argv[2], 'r_*.bin')):
    i = int(re.search(r'r_(\d+)\.bin', f).group(1)); V[i] = bytearray(open(f, 'rb').read()); changed.add(i)
L = lambda a: np.sqrt(np.mean(a[:61740] ** 2))
ref = [i for i in range(42) if i not in changed]
t = np.median([L(a) for a in fit.render([bytes(V[i]) for i in ref], 1400, 120)])
fixed = sorted(changed - {4, 17})                        # duduk / bansuri were levelled already
for it in range(6):
    A = fit.render([bytes(V[i]) for i in fixed], 1400, 120); n = 0
    for i, a in zip(fixed, A):
        d = 20 * np.log10(t / (L(a) + 1e-9))
        if abs(d) < 1.5: continue
        step = max(-15, min(15, round(d / 0.75)))
        for o in carriers(V[i]): V[i][o + 14] = max(0, min(99, V[i][o + 14] + step))
        n += 1
    print('level pass', it, 'adjusted', n, flush=True)
A = fit.render([bytes(V[i]) for i in fixed], 1400, 120)
for i, a in zip(fixed, A):
    print(i + 1, V[i][118:128].decode(), '%.1f dB' % (20 * np.log10(L(a) / t + 1e-9)), 'pk %.2f' % np.abs(a).max())
names = [bytes(v[118:128]).decode().strip() for v in V]
assert len(set(n.upper() for n in names)) == 128, 'duplicate names'
open(sys.argv[3], 'wb').write(b''.join(bytes(v) for v in V))
row = lambda v, n: '    {' + ','.join(map(str, v)) + '}, /* %s */' % n
old = open('app/extra_voices.inc').read()
head = old[:old.index('static const uint8_t extra_raw')]
mid = old[old.index('};', old.index('static const uint8_t extra_raw')) + 3:old.index('static const uint8_t hand_raw')]
tail = old[old.index('};', old.index('static const uint8_t hand_raw')) + 3:]
out = (head + 'static const uint8_t extra_raw[86][128] = {\n' + '\n'.join(row(V[i], names[i]) for i in range(42, 128)) + '\n};\n'
       + mid + 'static const uint8_t hand_raw[42][128] = {\n' + '\n'.join(row(V[i], names[i]) for i in range(42)) + '\n};\n' + tail)
open('app/extra_voices.inc', 'w').write(out)
macro = lambda n: 'X_' + n.upper().replace(' ', '_')
h = ['#ifndef EXTRA_VOICES_H', '#define EXTRA_VOICES_H', 'enum { EX_COUNT = 86 };'] + \
    [f'#define {macro(n)} (V_COUNT + {i})' for i, n in enumerate(names[42:])] + ['#endif', '']
open('app/extra_voices.h', 'w').write('\n'.join(h))
print('written; changed programs', [i + 1 for i in sorted(changed)])
