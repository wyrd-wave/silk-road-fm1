import numpy as np,subprocess,json,sys,os,random,glob
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import ana
WASM=os.environ.get('FIT_WASM','build/preview/simulator.wasm');WORK=os.environ.get('FIT_WORK','/tmp')
SR=44100
def render(vs,hold=1400,tail=120):
    pb=os.path.join(WORK,'pop%d.bin'%os.getpid());pf=os.path.join(WORK,'pop%d.f32'%os.getpid())
    open(pb,'wb').write(b''.join(vs))
    r=subprocess.run(['node',os.path.join(os.path.dirname(os.path.abspath(__file__)),'rend.mjs'),WASM,pb,pf,str(hold),str(tail)],capture_output=True,text=True)
    m=json.loads(r.stdout);a=np.fromfile(pf,dtype=np.float32).reshape(m['n'],m['len']);return a
def f0of(x):
    N=1<<15;w=x[:N]*np.hanning(N);S=np.abs(np.fft.rfft(w,N*2));fr=np.fft.rfftfreq(N*2,1/SR)
    best=(0,0)
    for f in np.arange(60,1500,1.0):
        sc=sum(S[int(f*h/fr[1])-1:int(f*h/fr[1])+2].max() for h in range(1,7))
        if sc>best[0]:best=(sc,f)
    return best[1]
def metrics(x,hold=1400):
    hop=2205;env=np.array([np.sqrt(np.mean(x[i:i+hop]**2)) for i in range(0,len(x)-hop,hop)])
    pk=float(np.abs(x).max())
    if pk<1e-4:return None
    nh=hold*128/SR;i0=int(1.2*SR);seg=x[i0:i0+(1<<15)]
    if len(seg)<(1<<15) or np.sqrt(np.mean(seg**2))<1e-5:return None
    N=1<<15;S0=np.abs(np.fft.rfft(seg*np.hanning(N),N*4));fr0=np.fft.rfftfreq(N*4,1/SR);mm=(fr0>410)&(fr0<470);f0=float(fr0[mm][np.argmax(S0[mm])]);S=np.abs(np.fft.rfft(seg*np.hanning(N),N*4));fr=np.fft.rfftfreq(N*4,1/SR)
    hs=[]
    for h in range(1,13):
        c=f0*h
        if c>SR/2-500:hs.append(-90);continue
        m=(fr>c*0.97)&(fr<c*1.03);hs.append(20*np.log10(S[m].max()+1e-9))
    hs=np.array(hs);hs-=hs[0]
    tot=S**2;harm_e=0
    for h in range(1,25):
        m=(fr>f0*h*0.97)&(fr<f0*h*1.03);harm_e+=tot[m].sum()
    peak=env.max();atk=float(np.argmax(env>0.7*peak)*0.05)
    rel_env=env[int(nh/0.05):];rel=float(np.argmax(rel_env<0.03*peak)*0.05) if len(rel_env) else 9
    sus=float(env[int(1.5/0.05):int(nh/0.05)].mean()/peak)
    return dict(f0=f0,harm=hs,atk=atk,rel=rel,sus=sus,pk=pk,harmfrac=float(harm_e/tot.sum()))
def loss(m,T):
    if m is None:return 1e9
    w=np.array([3,2,2,1.5,1.2,1,1,.8,.6,.5,.4,.3]);d=np.clip(m['harm'],-60,20)-np.clip(T['harm'],-60,20)
    L=float(np.sum(w*d*d)/w.sum())/10
    L+=40*abs(np.log((m['atk']+.05)/(T['atk']+.05)))+20*abs(np.log((m['rel']+.05)/(T['rel']+.05)))
    L+=30*abs(m['sus']-T['sus'])+60*(1-m['harmfrac'])*T.get('hf_w',0)
    L+=200*max(0,m["pk"]-.5)+300*max(0,T.get("pkmin",0)-m["pk"])
    L+=50*(0 if T.get('f0') is None else abs(np.log(m['f0']/T['f0']))*0)  # pitch not matched; ratios only
    return L
# ---- DX7 voice mutation
LIM={}
def mutate(v,rate,sigma):
    b=bytearray(v)
    def mi(o,lo,hi,s):
        if random.random()<rate:b[o]=int(min(hi,max(lo,round(b[o]+random.gauss(0,s*sigma)))))
    for i in range(6):
        o=i*17
        for k in range(4):mi(o+k,0,99,12)
        for k in range(4,8):mi(o+k,0,99,12)
        mi(o+14,0,99,10)
        if random.random()<rate*.5:
            fc=(b[o+15]>>1)&31;m=b[o+15]&1
            if m==0:fc=int(min(31,max(0,fc+random.choice([-1,1,0]))));b[o+15]=(fc<<1)|m
        if random.random()<rate*.5 and (b[o+15]&1)==0:b[o+16]=int(min(99,max(0,b[o+16]+random.gauss(0,8*sigma))))
        if random.random()<rate*.4:
            rs=b[o+12]&7;det=b[o+12]>>3;det=int(min(14,max(0,det+random.choice([-1,1])*random.choice([1,2,3]))));b[o+12]=(det<<3)|rs
    for o,hi in [(111,None)]:
        if random.random()<rate*.4:
            fb=b[111]&7;b[111]=(b[111]&~7)|int(min(7,max(0,fb+random.choice([-1,1]))))
    if random.random()<rate*.15:b[110]=random.choice([0,1,4,5,13,14,21,22,23,30,31]) # algorithm change
    for k in (112,113,114):
        if random.random()<rate*.3:b[k]=int(min(99,max(0,b[k]+random.gauss(0,10*sigma))))
    return bytes(b)
def fit(seed_list,T,gens=30,pop=48,name='x',log=print,seed=1):
    random.seed(seed);P=list(seed_list)
    while len(P)<pop:P.append(mutate(random.choice(seed_list),0.6,1.0))
    best=None
    for g in range(gens):
        A=render(P);S=[(loss(metrics(A[i]),T),P[i]) for i in range(len(P))]
        S.sort(key=lambda t:t[0]);keep=S[:pop//4]
        if best is None or S[0][0]<best[0]:best=S[0]
        log(f'{name} gen{g} best {S[0][0]:.2f} median {S[len(S)//2][0]:.1f}')
        sig=1.0 if g<gens//2 else 0.5;P=[k[1] for k in keep]
        while len(P)<pop:P.append(mutate(random.choice(keep)[1],random.choice([.15,.3,.5]),sig))
    return best
