import numpy as np,soundfile as sf,glob,json,sys,os
from scipy.signal import stft
def yin(x,sr,fmin=70,fmax=1500):
    n=len(x);tmax=int(sr/fmin);tmin=int(sr/fmax);d=np.zeros(tmax)
    f=np.fft.rfft(x,2*n);ac=np.fft.irfft(f*np.conj(f))[:tmax]
    cs=np.cumsum(x*x);e=cs[n-1]-np.concatenate([[0],cs[:tmax-1]]) # approx
    for t in range(1,tmax): d[t]=np.sum(x[:n-t]**2)+np.sum(x[t:]**2)-2*ac[t] if False else 0
    return None
def f0est(x,sr):
    # harmonic-sum on spectrum
    N=1<<15;seg=x[:N]*np.hanning(min(len(x),N));S=np.abs(np.fft.rfft(seg,N*2));fr=np.fft.rfftfreq(N*2,1/sr)
    best=(0,0)
    for f in np.arange(80,1400,0.5):
        sc=0
        for h in range(1,9):
            i=int(f*h/(fr[1]));sc+=S[i-1:i+2].max()*(1.0/ h**0.3) if i+2<len(S) else 0
        if sc>best[0]:best=(sc,f)
    return best[1]
def feat(path):
    x,sr=sf.read(path);x=x.mean(1) if x.ndim>1 else x
    x=x/np.max(np.abs(x)+1e-9)
    hop=int(sr*0.05);env=np.array([np.sqrt(np.mean(x[i:i+hop]**2)) for i in range(0,len(x)-hop,hop)])
    on=np.argmax(env>0.1*env.max());
    seg=x[on*hop:]
    f0=f0est(seg[int(sr*0.1):int(sr*0.1)+1<<15] if False else seg[int(sr*.15):],sr)
    # refine f0 by peak of 1st-3rd harmonics
    N=1<<15;st=int(sr*.3);w=seg[st:st+N]
    if len(w)<N:w=np.pad(w,(0,N-len(w)))
    S=np.abs(np.fft.rfft(w*np.hanning(N),N*4));fr=np.fft.rfftfreq(N*4,1/sr)
    hs=[]
    for h in range(1,25):
        c=f0*h
        if c>sr/2-200:break
        m=(fr>c*0.97)&(fr<c*1.03);hs.append(20*np.log10(S[m].max()+1e-9))
    hs=np.array(hs);hs-=hs[0]
    # centroid/f0 over time
    cen=[]
    for i in range(0,min(len(seg)-2048,int(sr*3)),int(sr*0.1)):
        s=np.abs(np.fft.rfft(seg[i:i+4096]*np.hanning(4096)));f=np.fft.rfftfreq(4096,1/sr);cen.append(float((s*f).sum()/(s.sum()+1e-9))/f0)
    e=env[on:on+60]/env[on:].max()
    return dict(path=path,sr=sr,dur=len(x)/sr,f0=float(f0),harm=[round(float(h),1) for h in hs],env=[round(float(v),3) for v in e],cen=[round(c,2) for c in cen[:30]],atk=float(np.argmax(env[on:]>0.7*env[on:].max())*0.05))
if __name__=='__main__':
    for p in sys.argv[1:]:
        try:
            r=feat(p);print(os.path.basename(p),'dur%.1f f0 %.0f atk %.2f'%(r['dur'],r['f0'],r['atk']),'harm',r['harm'][:10],'cen',r['cen'][:3],r['cen'][-1:])
        except Exception as e:print(p,'ERR',e)
