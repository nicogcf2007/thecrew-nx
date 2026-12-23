import json,struct,re,collections
P,N=json.load(open('switch/out/dif_funciones_fh1.json'))
s=open('switch/app/generated/thecrew_init.cpp',encoding='utf8').read()
nx=sorted(int(m,16) for m in re.findall(r'\{\s*0x([0-9A-Fa-f]{8})\s*,',s))
img=open('switch/out/thecrew_image.bin','rb').read(); base=0x82000000
w=struct.unpack('>%dI'%(len(img)//4),img[:len(img)//4*4]); g=lambda a:w[(a-base)//4]
S=set(P); refs=collections.defaultdict(list)
code0=min(nx)
for i,v in enumerate(w):
    if v in S: refs[v].append(base+4*i)
c=collections.Counter(); ej=collections.defaultdict(list)
import bisect
for a in P:
    prev=g(a-4); op=prev>>26
    t='blr' if prev==0x4E800020 else 'b' if op==18 and not prev&1 else 'cero' if prev==0 else 'bctr' if prev==0x4E800420 else 'otro'
    pr='mflr' if g(a)==0x7D8802A6 else 'otra'
    r='ptr' if refs[a] else 'sinptr'
    c[t,pr,r]+=1; ej[t,pr,r].append(hex(a))
for k,v in c.most_common(): print(v,k,ej[k][:6])
print(len(img),hex(code0),hex(max(nx)))
