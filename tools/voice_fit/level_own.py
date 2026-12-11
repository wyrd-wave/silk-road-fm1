"""Loudness-match own voices (86x128 bin) to the hand-built median, RMS over the held 1.4 s.
python3 tools/voice_fit/level_own.py factory.bin in.bin out.bin"""
import sys,os,numpy as np
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import fit
from own_carr import carriers
fac=open(sys.argv[1],'rb').read();b=bytearray(open(sys.argv[2],'rb').read())
L=lambda a:np.sqrt(np.mean(a[:61740]**2))
t=np.median([L(a) for a in fit.render([fac[i*128:(i+1)*128] for i in range(42)],1400,120)])
for it in range(5):
    A=fit.render([bytes(b[i*128:(i+1)*128]) for i in range(86)],1400,120);ch=0
    for i,a in enumerate(A):
        d=20*np.log10(t/(L(a)+1e-9))
        if abs(d)<2:continue
        v=b[i*128:(i+1)*128];step=max(-15,min(15,round(d/0.75)))
        for o in carriers(v):v[o+14]=max(0,min(99,v[o+14]+step))
        b[i*128:(i+1)*128]=v;ch+=1
    print('pass',it,'adjusted',ch,flush=True)
A=fit.render([bytes(b[i*128:(i+1)*128]) for i in range(86)],1400,120)
for i,a in enumerate(A):
    d=20*np.log10(L(a)/t+1e-9);pk=np.abs(a).max()
    if abs(d)>3 or pk>0.6:print('still',i+43,b[i*128+118:i*128+128].decode(),'%.1f dB pk %.2f'%(d,pk))
open(sys.argv[3],'wb').write(b)
