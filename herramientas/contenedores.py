# Busca contenedores de shaders de Direct3D (Xbox 360) en un archivo. Uso: contenedores.py archivo [carpeta de salida]
import sys,mmap,struct,hashlib,collections,os
def busca(b):
    p=0
    while (p:=b.find(b'\x10\x2A\x11',p))>=0:
        q=p; p+=4
        if q+36>len(b): break
        fl,virt,fis,_,ct,dt,sh=struct.unpack('>7I',b[q:q+28])
        if fl&~0x1FF!=0x102A1000 or not 0<virt<0x40000 or fis>0x40000 or fis&3 or sh>=virt+fis: continue
        if q+virt+fis>len(b): continue
        yield q,fl,virt,fis,bytes(b[q:q+virt+fis])
if __name__=='__main__':
    f=open(sys.argv[1],'rb'); b=mmap.mmap(f.fileno(),0,access=mmap.ACCESS_READ); u={}; n=collections.Counter()
    for q,fl,v,fi,d in busca(b):
        n['pixel' if fl&1==0 else 'vertice',fi>0]+=1; u.setdefault(hashlib.sha1(d).hexdigest(),(q,fl,v,fi,d))
    print(sys.argv[1],dict(n),'distintos',len(u)); print([(hex(x[0]),hex(x[1]),x[2],x[3]) for x in list(u.values())[:6]])
    if len(sys.argv)>2:
        os.makedirs(sys.argv[2],exist_ok=True)
        for h,x in u.items(): open(f'{sys.argv[2]}/{h}.bin','wb').write(x[4])
