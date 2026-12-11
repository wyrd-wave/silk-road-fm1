import sys,json,glob,numpy as np;sys.path.insert(0,'/home/claude/samples')
import fit,ana
def target(files,atk,rel,sus):
    H=[];
    for f in files:
        r=ana.feat(f)
        h=np.array(r['harm']+[-90]*(12-len(r['harm'])))[:12]
        H.append(h)
    return dict(harm=np.median(H,axis=0),atk=atk,rel=rel,sus=sus,hf_w=0.6)
fac=open('/home/claude/samples/factory.bin','rb').read()
def seed(i):return fac[i*128:(i+1)*128]
name=sys.argv[1]
D="/home/claude/samples/duduk/Armenian Duduk Vol.1/DRY/"
cfg={'duduk':(glob.glob(D+'D DRY/*.wav')+glob.glob(D+'F DRY/*.wav'),.25,.25,.85,[4,3,17,6]),
     'bansuri':(glob.glob('/home/claude/samples/bansuri/Free Bansuri Samples/BANSURI_DEEP_EMIN_[1-5].wav'),.25,.25,.85,[17,3,4,6])}[name]
T=target(cfg[0],*cfg[1:4]);print(name,'target harm',np.round(T['harm'],1))
import os
seeds=[seed(i) for i in cfg[4]]
if os.path.exists(f'/home/claude/samples/fit_{name}.bin'):seeds=[open(f'/home/claude/samples/fit_{name}.bin','rb').read()]+seeds
best=fit.fit(seeds,T,gens=int(sys.argv[2]),pop=48,name=name,log=lambda s:print(s,flush=True))
open(f'/home/claude/samples/fit_{name}.bin','wb').write(best[1]);print('final',best[0])
