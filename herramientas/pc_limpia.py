"""Los limpiaparabrisas de PC, que los coches de la 360 no tienen (ni hueco donde ponerlos): los dibuja el motor (fh1_dk_limpia.cpp) cuando llueve.
  python -X utf8 herramientas/pc_limpia.py BASE.fat LIMPIA.BIN      BASE: global_db.fat ya convertida, para saber que carroceria lleva cada coche
Formato, little: 'LIMP', version, carrocerias, limpias; por carroceria (ordenadas) ficha y limpia; por limpia 32 numeros (ver limpia()) y donde empiezan sus vertices y cuantos;
los vertices, tres por triangulo y 8 bytes cada uno: x y z en enteros de 1/8192 m, y normal (6+6 bits, oblicua) con el brazo (bits 12-13: 0 izquierdo, 1 derecho, 2 quieto)"""
import sys,struct,os; sys.path.insert(0,'herramientas')
import numpy as np
import pc_coche as K, pc_fichas as N, pc_coches as C, pc_monta as Mo
from pc_moto import h32
from pc_trozos import tr
from pc_malla import lods
from pc_pieles import skid,clus
from pc_a_360 import orden
from pc_rigido import matriz
from r2up import Biblio
IZQ,DER=0xad68bab6,0x1dae9a1a        # el nodo del eje de cada brazo
FUERA,DENTRO=0x5CBAE841,0xE6661536   # la pieza que se ve desde fuera y la de la vista interior (la mitad de triangulos)
E=8192.; ent=lambda v:int.from_bytes(v,'little')
def todos(e):
    for x in e[2]: yield x; yield from todos(x)
def dato(x,c): return next((v for a,v in x[1] if a==c),None)
def malla(d):
    """triangulos (n,3,3), normales, brazo de cada vertice y ejes {brazo: (sitio, giro)}"""
    T={t[0]:t for t in tr(d,'<')[0]}; pc=struct.unpack_from('<2f',d,T['PCMP'][5]+20); G,_,_=clus(d,'<'); l=lods(d,'<')[0][0]
    o=T['NODE'][5]+24; n,=struct.unpack_from('<I',d,o-4); nod=[d[o+84*i:o+84*i+84] for i in range(n)]; padre=[struct.unpack_from('<i',x,12)[0] for x in nod]; hueso={}
    ejes={}
    for i,x in enumerate(nod):
        m,=struct.unpack_from('<i',x,64)
        if m>=0: hueso[m]=i
        if ent(x[:4]) in(IZQ,DER):
            R,t=np.eye(3),np.zeros(3); j=i
            while j>0: q=matriz(struct.unpack_from('<4f',nod[j],16)); R,t=q@R,q@t+np.array(struct.unpack_from('<3f',nod[j],32)); j=padre[j]
            ejes[0 if ent(x[:4])==IZQ else 1]=(t,R)
    def brazo(i):
        while i>0:
            h=ent(nod[i][:4])
            if h in(IZQ,DER): return 0 if h==IZQ else 1
            i=padre[i]
        return 2
    P,Q,B=[],[],[]; I=np.frombuffer(d,'<u2',l['i'][1],l['i'][0])
    for vb,p,c,i0,vm,of in l['dib']:
        g=G[p][c]; f=g[6]; paso=l['vb'][vb][1]; V=np.frombuffer(d,'u1',(vm+1)*paso,l['v'][0]+of).reshape(-1,paso); med=f>>5&1
        v=V[:,:6].copy().view('<f2' if med else '<i2').astype(float); v=v*(1 if med else pc[1])+(0 if med else pc[0]); k=orden(f); q=8+4*k.index('normal'); z=V[:,q:q+3].astype(float)/127.5-1
        b=np.array([brazo(hueso.get(int(x),0)) for x in V[:,8+4*k.index('hueso')]]) if 'hueso' in k else np.full(len(v),2)
        t=I[i0:i0+3*g[3]] if len(l['dib'])>1 else I; t=t[:len(t)//3*3]; P.append(v[t].reshape(-1,3,3)); Q.append(z[t].reshape(-1,3,3)); B.append(b[t].reshape(-1,3))
    return np.concatenate(P),np.concatenate(Q),np.concatenate(B),ejes
def octa(n):
    n=n/np.maximum(np.abs(n).sum(-1,keepdims=True),1e-9); a=n[:,:2].copy(); s=n[:,2]<0; a[s]=(1-np.abs(n[s][:,1::-1]))*np.where(n[s][:,:2]<0,-1,1); return np.clip(np.round((a+1)*31.5),0,63).astype(int)
def limpia(P,Q,B,ejes):
    """por brazo, sitio (3) y si lo hay (1), hacia donde apunta en reposo (3) y lo que barre en radianes, con signo (1), radios de la goma (2) y dos de sobra; luego la normal del cristal (3) y uno de sobra"""
    c=np.zeros(32,'<f4'); v=P.reshape(-1,3); b=B.reshape(-1); nn=[]
    for k in(0,1):
        if k not in ejes or (b==k).sum()<30: continue
        t,R=ejes[k]; n=R[:,2]*np.sign(R[2,2] or 1); m=v[b==k]-t; m=m-np.outer(m@n,n); r=np.linalg.norm(m,axis=1); punta=m[r>r.max()*.93].mean(0); r0=r.max(); d=punta/np.linalg.norm(punta)
        sube=np.array([0,0,1.])-n[2]*n; sube/=np.linalg.norm(sube); lado=np.cross(n,d); g=np.sign(lado@sube) or 1.
        a=np.arctan2(d@sube,np.linalg.norm(d-(d@sube)*sube)); barre=max(np.pi/2-a+.17,.6) if a<1.2 else 1.2      # en PC pasan un poco de estar a lo largo del cristal, hasta casi el marco
        if len(ejes)==1 and abs(t[0])<.2 and a<1.3: barre=max(np.pi-2*a,.9)       # uno solo en el centro (los de carreras): de un lado al otro
        if d@sube<-.09: g,barre=-g if a>-1 else 1.,max(np.pi+2*a,1.1)       # colgados de arriba (Humvee, Hot Rod): barren por abajo, de un lado al otro
        c[12*k:12*k+12]=[*t,1,*d,g*barre,r.min(),r0,0,0]; nn.append(n)
    if not nn: return None
    n=np.mean(nn,0); c[24:27]=n/np.linalg.norm(n); return c
def carrocerias(P,F,B):
    """carroceria -> limpia, por los kits de PC (con lo que heredan) y los que hay en la base"""
    LIM,CUE,PAD,LISTA=h32('WipersSlot'),h32('BodySlot'),h32('FatherArchetypeID'),0xB7F8C275
    def suyo(e,hueco):
        for x in todos(e):
            if x[0]==hueco:
                for y in [x]+list(todos(x)):
                    for a,v in y[1]:
                        if a==LISTA and len(v)==8 and ent(v)!=2**64-1: return ent(v)
    M={}
    def hereda(i,hueco,n=0):
        if i not in P or n>12: return None
        if (i,hueco) not in M: M[i,hueco]=suyo(P[i],hueco) or hereda(ent(dato(P[i],PAD) or b'\0'),hueco,n+1)
        return M[i,hueco]
    r={}
    for i in P:
        l=hereda(i,LIM)
        if not l or l not in P: continue
        c=hereda(i,CUE)
        if c: r.setdefault(c,l)
        if i in F:
            for x in todos(B.elem(F[i])[0]):
                if x[0]=='BodySlot':
                    for y in todos(x):
                        for a,t,v in y[1]:
                            if a=='ContainedItemsListValue' and isinstance(v,bytes) and v: r.setdefault(int.from_bytes(v,'big'),l)
    return r
if __name__=='__main__':
    base,sal=sys.argv[1:3]; P=N.ficheros(Mo.PC); B=Biblio(C.lee(base,int(Mo.R2[:16],16))); F=B.fichas(); r=carrocerias(P,F,B); print(len(r),'carrocerias,',len(set(r.values())),'limpias')
    num={}; cab=[]; ver=[]; tot=0
    for l in sorted(set(r.values())):
        m={c:ent(v) for x in todos(P[l]) if x[0]==0xE1550D35 for c in(FUERA,DENTRO) for v in[dato(x,c)] if v and ent(v) in P}
        i=m.get(DENTRO) or m.get(FUERA)
        if not i: print('%x sin pieza'%l); continue
        x=next((ent(dato(y,0x45E79640)) for y in todos(P[i]) if dato(y,0x45E79640)),None)
        try: p,q,b,ej=malla(K.saca(x))
        except Exception as e: print('%x'%l,repr(e)[:80]); continue
        c=limpia(p,q,b,ej)
        if c is None: print('%x sin ejes'%l,list(ej)); continue
        o=octa(q.reshape(-1,3)); v=np.round(p.reshape(-1,3)*E)
        if np.abs(v).max()>32767: print('%x se sale'%l,np.abs(p).max()); continue
        y=np.zeros((len(v),4),'<i2'); y[:,:3]=v; y[:,3]=(o[:,0]|o[:,1]<<6|b.reshape(-1)<<12).astype('<i2')
        num[l]=len(cab); cab.append(c.tobytes()+struct.pack('<2I',tot,len(y))); ver.append(y.tobytes()); tot+=len(y)
    pares=sorted((c,num[l]) for c,l in r.items() if l in num)
    with open(sal,'wb') as f: f.write(b'LIMP'+struct.pack('<3I',1,len(pares),len(cab))+b''.join(struct.pack('<2I',*x) for x in pares)+b''.join(cab)+b''.join(ver))
    print(len(pares),'carrocerias',len(cab),'limpias',tot//3,'triangulos',os.path.getsize(sal),'bytes ->',sal)
