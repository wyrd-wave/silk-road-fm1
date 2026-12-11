import json
out=json.load(open('/tmp/scene_lines.json'))
p='/home/claude/src/fm1_open/app/presets.c';s=open(p).read()
a=s.index('static const struct scene scenes[GROOVE_FACTORY_PROJECTS] = {');b=s.index('};',a)
L=[]
for n,h,pl,notes in out:
    f=[x.strip() for x in h.split(',') if x.strip()!='']
    f[6]='8'
    L.append('    {"%s", %s, %d, {%s}}'%(n.replace('MARRAKECH','MARRAKESH'),','.join(f),notes,pl))
s=s[:a]+'static const struct scene scenes[GROOVE_FACTORY_PROJECTS] = {\n'+',\n'.join(L)+'\n'+s[b:]
open(p,'w').write(s)
