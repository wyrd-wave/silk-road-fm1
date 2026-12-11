"""Fit an FM voice to single-note recordings, starting only from Silk Road's
own hand-built voices (programs 1-42), so the result derives from nothing else.
python3 tools/voice_fit/fit_recordings.py NAME factory.bin out.bin GENS wav1 [wav2 ...]
factory.bin: the 128 factory voices, 128 bytes each (programs 1-42 are seeds).
Measures harmonic balance only; no audio is copied into the firmware."""
import sys,os,numpy as np
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import fit,ana
ENV={ # attack s, release s, sustain level (key held ~4 s)
 'kanun':(.0,.30,.10),'oud':(.0,.25,.07),'setar':(.0,.25,.06),
 'ney':(.15,.25,.85),'kamancheh':(.30,.30,.80)}
name,factory,out,gens=sys.argv[1],sys.argv[2],sys.argv[3],int(sys.argv[4])
H=[]
for f in sys.argv[5:]:
    try:
        h=ana.feat(f)['harm'];H.append(np.array((h+[-90]*12)[:12]))
    except Exception as e: print('skip',f,e)
atk,rel,sus=ENV[name]
T=dict(harm=np.median(H,axis=0),atk=atk,rel=rel,sus=sus,hf_w=0.6)
print(name,len(H),'recordings; target harmonics',np.round(T['harm'],1),flush=True)
fac=open(factory,'rb').read();own=[fac[i*128:(i+1)*128] for i in range(42)]
A=fit.render(own,1400,120);sc=sorted((fit.loss(fit.metrics(A[i]),T),i) for i in range(42))
print('closest own voices',[(round(s,1),i+1) for s,i in sc[:6]],flush=True)
seeds=[own[i] for _,i in sc[:8]]
if os.path.exists(out): seeds=[open(out,'rb').read()]+seeds  # continue a previous run (still our own lineage)
best=fit.fit(seeds,T,gens=gens,pop=40,name=name,log=lambda s:print(s,flush=True))
v=bytearray(best[1]);v[118:128]=name.upper().ljust(10)[:10].encode()
open(out,'wb').write(bytes(v));print('final',round(best[0],2),flush=True)
