import re,random,sys,json,numpy as np
sys.path.insert(0,'/home/claude/scripts');sys.path.insert(0,'/home/claude/samples')
import importlib.util
src=open('/home/claude/scripts/mkfactory3.py').read().replace('\nrun()\n','\n')
ns={};exec(src,ns)
fac=open('/home/claude/samples/factory.bin','rb').read()
V=[fac[i*128:(i+1)*128] for i in range(128)]
M=ns['meas'](V)
names=[v[118:128].decode('ascii','replace').strip() for v in V]
cats=[ns['cat'](m) for m in M]
# check uniqueness of first 8 chars
from collections import Counter
dup=[n for n,c in Counter(n[:8].upper() for n in names).items() if c>1];print('dup names:',dup)
print({c:cats.count(c) for c in set(cats)})
src=open('/home/claude/silk-road-fm1/app/presets.c').read()
lines=[l for l in src.split('\n') if l.startswith('    {"') and 'FM(' in l or l.startswith('    {"') and 'SA(' in l]
sc={}
for l in lines:
    m=re.match(r'    \{"([A-Z ]+)",(.*?)\{(.*)\}\}',l);hdr,parts=m.group(2),m.group(3)
    sa=re.findall(r'SA\([^)]*\)',parts);sc[m.group(1)]=(hdr.rstrip(),sa,re.findall(r'FM\(([A-Za-z0-9_]+),',parts))
order=["GRANADA","TANGIER","MARRAKECH","FEZ MEDINA","ISTANBUL","CAIRO NIGHT","PETRA DAWN","DAMASCUS","ISFAHAN","BUKHARA","SAMARKAND","KASHGAR","ALTAI","BAIKAL ICE","DUNHUANG","GOBI GALLOP"]
enum=open('/home/claude/src/fm1_open/app/extra_voices.h').read();cv=open('/home/claude/src/fm1_open/app/caravan_voices.h').read()
def idx(tok):
    if tok.startswith('X_'):
        m=re.search(r'#define '+tok+r' \(V_COUNT \+ (\d+)\)',enum);return 42+int(m.group(1))
    m=re.search(r'\bV_'+tok[2:]+r'\b',cv)
    return ns['__builtins__'] and V_IDX[tok]
# V_ enum order
vnames=re.findall(r'\b(V_[A-Z0-9_]+)\b',re.search(r'enum\s*\{\s*V_OUD(.*?)\}',cv,re.S).group(0));V_IDX={n:i for i,n in enumerate(vnames)}
for t_ in re.findall(r'FM\(([A-Za-z0-9_]+),BASS',src):
    cats[idx(t_)]='Bas'
tang=[idx(t) for t in sc['TANGIER'][2]];print('tangier',tang)
pool=[i for i in range(128) if i not in tang]
random.seed(20261126)
bas=[i for i in pool if cats[i]=='Bas'];pad=[i for i in pool if cats[i] in('Pad','Drn')]
random.shuffle(bas);random.shuffle(pad)
alloc={};used=set(tang)
others=[n for n in order if n!='TANGIER']
for n in others:
    a=[]
    b=next((x for x in bas if x not in used),None)
    if b is not None:a.append(b);used.add(b)
    p=next((x for x in pad if x not in used),None)
    if p is not None:a.append(p);used.add(p)
    alloc[n]=a
rest=[i for i in range(128) if i not in used];random.shuffle(rest)
for n in others:
    while len(alloc[n])<7:alloc[n].append(rest.pop())
t=[]
while len(t)<4:t.append(rest.pop())
alloc['TANGIER']=t
ROLE={'Bas':'BASS','Pad':'PAD','Drn':'PAD','Red':'LEAD','Bel':'ARP','Chm':'ARP','Plk':'ARP','Mlt':'LEAD'}
SEND={'Bas':(0,0),'Pad':(5,0),'Drn':(5,0),'Red':(4,2),'Bel':(6,3),'Chm':(6,3),'Plk':(5,2),'Mlt':(5,2)}
def part(i,fixed=None):
    c=cats[i];r,d=SEND[c];return f'FM({fixed or i},{ROLE[c]},96,{r},{d})'
out=[]
for n in order:
    hdr,sa,toks=sc[n]
    hdr=re.sub(r'^(.*?),(\d),?(\s*[^,]*)$',lambda m:m.group(0),hdr)
    if n=='TANGIER':
        # original four parts keep their order; fix levels to 96; then 4 extras
        orig=re.search(r'\{"TANGIER".*?\{(.*)\}\}',src).group(1)
        orig=re.sub(r'(FM\([A-Za-z0-9_]+,[A-Z]+,)\d+',r'\g<1>96',orig);orig=re.sub(r'(SA\([A-Z]+,)\d+',r'\g<1>96',orig)
        plist=orig+', '+', '.join(part(i) for i in alloc[n]);notes=4
    else:
        sa=[re.sub(r'(SA\([A-Z]+,)\d+',r'\g<1>96',x) for x in sa]
        plist=', '.join(sa+[part(i) for i in alloc[n]]);notes=0
    hdr=re.sub(r'(\d+,\d+,\d+,\d+, )(\d+),(\d+),(\d+),(\d+),',lambda m:m.group(0),hdr)
    hdr=re.sub(r'^(.*?,\s*)(\d+)(,\s*\d+,\s*\d+,\s*\d+,\s*\d+,\s*\d+,\s*\d+,\s*)(\w+,\s*)$',lambda m:m.group(0),hdr)
    out.append((n,hdr,plist,notes))
json.dump({n:[names[i] for i in alloc[n]] for n in order},open('/home/claude/syx/scene_alloc.json','w'),indent=0)
open('/tmp/scene_lines.json','w').write(json.dumps(out))
for n,h,p,no in out[:3]:print(n,'|',h,'|',p[:150])
