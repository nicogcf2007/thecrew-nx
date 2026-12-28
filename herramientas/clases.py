"""Crea juego/disco2/clases.json: tabla de metodos -> clase (el metodo +4 devuelve la descripcion con el nombre)"""
import sys,os,json,re;sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import ppc,numpy as np
d=ppc.d;B=0x82000000;w=np.frombuffer(d,'>u4').astype(np.int64);R={}
F={}
k=np.arange(0x2C0000//4,0x1A19400//4);c=w[k]
for i in k[(c>>26==14)&((c>>16&31)!=0)&((c>>16&31)!=1)]:
    r=w[i]>>16&31
    for j in range(i-1,i-14,-1):
        if w[j]>>26==15 and w[j]>>21&31==r:
            if w[j]>>16&31==0:
                s=int(w[i]&0xFFFF);s-=65536 if s&32768 else 0;t=((int(w[j]&0xFFFF)<<16)+s)
                if B+0x600<=t<0x822C0000 and d[t-B:t-B+1] in(b'C',b'S') :
                    m=re.match(rb'[CS][A-Z][A-Za-z0-9_]{3,70}\0',d[t-B:t-B+80])
                    if m:
                        f=ppc.func(B+int(i)*4)
                        if f and f[1]<0x200:F.setdefault(f[0],m.group()[:-1].decode())
            break
Z=np.concatenate([np.arange(0x600//4,0x2C0000//4),np.arange(0x1A20000//4,len(w))]) 
for i in Z[np.isin(w[Z],list(F))]:R['%08X'%(B+int(i)*4-4)]=F[int(w[i])]
json.dump(R,open('juego/disco2/clases.json','w'));print(len(F),len(R),R.get('820C3C20'),sum(v.startswith('CMissionAtom') for v in R.values()))
