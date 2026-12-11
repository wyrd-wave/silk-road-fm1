"""Replace factory programs 45-128 with Silk Road's own voices.
Every voice descends only from our own material: the 42 hand-built recipes
and the voices fitted to the uploaded single-note recordings. Each slot keeps
its shipped name and role (Pad, Plk, Bel, ...) so scenes stay the same; a short
genetic search shapes an own parent towards that role's envelope, keeps the
parent's harmonic balance (no sharp highs) and matches loudness.
python3 tools/voice_fit/own_voices.py factory.bin fitdir out.bin [first last]
factory.bin: current 128 voices (names and slots 43-44 are kept)."""
import sys,os,random,numpy as np
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import fit
ROLE={ # attack s, release s, sustain (0..1) for a held A4
 'Pad':(.5,.8,.85),'Drn':(.3,.7,.95),'Red':(.08,.3,.85),'Mlt':(.02,.5,.35),
 'Plk':(.0,.3,.08),'Bel':(.0,.9,.15),'Chm':(.0,1.0,.2),'Bas':(.0,.25,.4)}
FITTED={10:'oud',11:'setar',14:'kamancheh',17:'kanun',45:'ney'}  # extra slot -> fitted instrument
from own_carr import carriers
fac=open(sys.argv[1],'rb').read();fd=sys.argv[2];out=sys.argv[3]
V=[fac[i*128:(i+1)*128] for i in range(128)]
SLOTS=[int(x) for x in sys.argv[4:]] or range(2,86)
fits={n:open(os.path.join(fd,f'fit_{n}.bin'),'rb').read() for n in ('oud','setar','kamancheh','kanun','ney')}
own=V[:44]+list(fits.values())  # hand-built 1-42, duduk, bansuri, five new fits
M=[fit.metrics(a) for a in fit.render(own)]
def r1(a):return float(np.sqrt(np.mean(a[:13230]**2)))
tgt=float(np.median([r1(a) for a in fit.render(V[:42])]))
res=bytearray(open(out,'rb').read()) if os.path.exists(out) else bytearray(b''.join(V[42:]))
for s in SLOTS:
    name=V[42+s][118:128]
    if s in FITTED: v=bytearray(fits[FITTED[s]])
    else:
        role=name.decode().split()[-1];atk,rel,sus=ROLE[role]
        T0=dict(atk=atk,rel=rel,sus=sus)
        def envl(m):return 1e9 if m is None else fit.loss(dict(m,harm=np.zeros(12)),dict(T0,harm=np.zeros(12)))
        ranked=sorted(range(len(own)),key=lambda i:envl(M[i]))
        parent=ranked[(s*7+int(os.environ.get('PARENT_OFFSET','0')))%min(16,len(ranked))]  # spread slots over many own parents
        random.seed(s);tilt=random.uniform(-2.5,1.0)*np.arange(12)  # per-slot brightness, never brighter than +1 dB/harmonic
        T=dict(T0,harm=np.minimum((M[parent]['harm'] if M[parent] else np.zeros(12))+tilt,0),hf_w=0.6,pkmin=0.15)
        best=fit.fit([own[parent]]+[own[i] for i in ranked[:3] if i!=parent],T,gens=14,pop=24,name=f'{s}',log=lambda t:None,seed=s)
        v=bytearray(best[1]);print(s,name.decode().strip(),'parent',parent+1,'loss',round(best[0],1),flush=True)
    for it in range(3):  # loudness match to the hand-built median
        g=r1(fit.render([bytes(v)])[0])
        if g<1e-6:break
        d=round(20*np.log10(tgt/g)/0.75)
        if abs(d)<1:break
        for o in carriers(v):v[o+14]=max(0,min(99,v[o+14]+max(-15,min(15,d))))
    v[118:128]=name;res[s*128:(s+1)*128]=v
    open(out,'wb').write(res)
