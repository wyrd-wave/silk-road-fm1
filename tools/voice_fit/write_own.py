"""Write app/extra_voices.inc/.h from own voice bins (output of own_voices.py).
python3 tools/voice_fit/write_own.py factory.bin own_a.bin [own_b.bin ...]
Each own bin is 86x128 bytes; a slot is taken from the first bin that changed it."""
import sys
fac=open(sys.argv[1],'rb').read();base=fac[42*128:]
slots=[base[i*128:(i+1)*128] for i in range(86)]
for p in sys.argv[2:]:
    b=open(p,'rb').read()
    for i in range(86):
        v=b[i*128:(i+1)*128]
        if v!=base[i*128:(i+1)*128]:slots[i]=v
names=[s[118:128].decode().strip() for s in slots]
assert len(set(names))==86,'duplicate names'
assert len(set(s[:118] for s in slots))==86,'duplicate voices'
old=open('app/extra_voices.inc').read();hand=old[old.index('static const uint8_t hand_raw'):]
open('app/extra_voices.inc','w').write('/* Factory programs 43-128 (DX7 VMEM): Silk Road\'s own voices, made by\n * tools/voice_fit from the hand-built recipes and voices fitted to\n * single-note recordings. See CREDITS.md. */\nstatic const uint8_t extra_raw[86][128] = {\n'
  +'\n'.join('    {'+','.join(map(str,s))+'}, /* %s */'%n for s,n in zip(slots,names))+'\n};\n'+hand)
macro=lambda n:'X_'+n.upper().replace(' ','_')
h=open('app/extra_voices.h').read().split('\n')
out=['#ifndef EXTRA_VOICES_H','#define EXTRA_VOICES_H','enum { EX_COUNT = 86 };']+[f'#define {macro(n)} (V_COUNT + {i})' for i,n in enumerate(names)]+['#endif','']
open('app/extra_voices.h','w').write('\n'.join(out))
print('\n'.join(f'{i+43} {n}' for i,n in enumerate(names)))
