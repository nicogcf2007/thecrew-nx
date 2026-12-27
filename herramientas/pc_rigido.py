"""Deja rigido un modelo .xbg ya convertido a la 360: sin huesos de deformacion, con cada objeto en su sitio y movido como se le pida.
Los huesos de las motos de Wild Run cuelgan de un nodo (BFrameDeform) que los coches de la 360 no tienen: sin el, la pieza no se ve.
  rigido(datos,pos=(0,0,0),giro=(0,0,0,1),escala=1) -> (datos nuevos, (minimos, maximos))
  python -X utf8 herramientas/pc_rigido.py ARCHIVO...   comprueba que sin mover nada la geometria es la misma"""
import sys,struct
import numpy as np
from pc_trozos import tr
from pc_malla import lods
from pc_pieles import skid,clus
from pc_a_360 import orden,seccion
ESCALA=struct.unpack('>f',bytes.fromhex('38800100'))[0]      # 2 metros a cada lado
def matriz(q):
    x,y,z,w=q; return np.array([[1-2*(y*y+z*z),2*(x*y-z*w),2*(x*z+y*w)],[2*(x*y+z*w),1-2*(x*x+z*z),2*(y*z-x*w)],[2*(x*z-y*w),2*(y*z+x*w),1-2*(x*x+y*y)]])
def nodos(d,t):
    """nombre del nodo -> (giro, posicion). El nombre va al final de su registro de 84 bytes; delante, el giro y la posicion"""
    o=t[5]+20; n,=struct.unpack_from('>I',d,o); r={}; l=[]
    for i in range(n):
        x=d[o+4+84*i:o+88+84*i]; r[x[80:84]]=(matriz(struct.unpack('>4f',x[16:32])),np.array(struct.unpack('>3f',x[32:44]))); l.append(x)
    return r,l
def rigido(d,pos=(0,0,0),giro=(0,0,0,1),escala=1.,rueda=False):
    """rueda=True: solo mueve los vertices; nodos y objetos quedan como estan (el juego los busca por su nombre).
    escala=0: malla invisible que conserva sus cajas (el juego coloca y estira los brazos con ellas)"""
    T={t[0]:t for t in tr(d,'>')[0]}; S=skid(d,'>'); G,ns,q=clus(d,'>'); L=lods(d,'>')[0]; pc=struct.unpack_from('>2f',d,T['PCMP'][5]+20); N,reg=nodos(d,T['NODE']); raiz=reg[0][80:84]
    A=matriz(giro); p0=np.array(pos,float); tope=[np.full(3,9.),np.full(3,-9.)]; caja={}; niveles=[]; clases=[[None]*len(g) for g in G]
    def mueve(piel):
        n=d[q+100*S_de[piel][1]+96:q+100*S_de[piel][1]+100]
        if rueda or n==raiz or n not in N: return A,p0
        m,p=N[n]; return A@m,A@p*escala+p0
    S_de={s[1]:s for s in S}
    for l in L:
        bufs={}; dibs=[]
        for vb,p,c,i0,vm,of in l['dib']:
            g=G[p][c]; f=g[6]; paso=g[4]; nv=g[5]; o=orden(f); m,t=mueve(p); V=np.frombuffer(d,'u1',nv*paso,l['v'][0]+of).reshape(nv,paso); med=f>>5&1; h=V[:,:8].copy().view('>f2' if med else '>i2').astype(float)   # bit 5: posicion en medias precisiones
            x=(h[:,:3]*(1 if med else pc[1])+(0 if med else pc[0]))@m.T*escala+t; k=caja.setdefault(p,[np.full(3,9.),np.full(3,-9.)]); k[0]=np.minimum(k[0],x.min(0)); k[1]=np.maximum(k[1],x.max(0))
            y=x if med else np.round(x/ESCALA); assert abs(y).max()<32768; h[:,:3]=y; col=[h.astype('>f2' if med else '>i2').view('u1').reshape(nv,8)]; mal=np.linalg.det(m)<0
            for j,n in enumerate(o):
                z=V[:,8+4*j:12+4*j]
                if n in('peso','hueso'): assert not rueda; continue
                if n in('normal','tang','binor'): z=np.hstack([z[:,:1],np.clip(np.round(((z[:,1:]/127.5-1)@m.T+1)*127.5),0,255).astype('u1')])   # sobrante, x, y, z
                col.append(z)
            W=np.hstack(col).tobytes(); f2=f&~0x10; k=(f2,len(W)//nv); I=np.frombuffer(d,'>u2',g[3],l['i'][0]+2*i0).astype(int)-(vm-nv+1)
            b=bufs.setdefault(k,[bytearray(),0]); dibs.append([k,p,c,I+b[1],b[1]+nv-1,len(b[0])]); b[0]+=W; b[1]+=nv; clases[p][c]=(g[0],g[1],g[2],g[3],k[1],nv,f2)
        fl=sorted(bufs); ini={}; vbs=[]; o=0; datos=b''
        for k in fl: ini[k]=o; vbs.append((*k,bufs[k][1],o)); o+=len(bufs[k][0]); datos+=bytes(bufs[k][0])
        idx=[]; dd=[]
        for k,p,c,I,vm,of in sorted(dibs,key=lambda x:(fl.index(x[0]),x[1])): dd.append((fl.index(k),p,c,len(idx),vm,of+ini[k])); idx+=list(I)
        niveles.append((l['dist'],vbs,dd,datos,idx))
    for k in caja.values(): tope=[np.minimum(tope[0],k[0]),np.maximum(tope[1],k[1])]
    sal=[]; cen=(tope[0]+tope[1])/2; rad=float(np.linalg.norm(tope[1]-tope[0])/2)
    for t in tr(d,'>')[0]:
        n=t[0]; x=d[t[5]+20+t[2]-20-t[3]:t[5]+t[2]] if n=='SKND' else d[t[5]+20:t[5]+t[2]]
        if n=='O2BM' and not rueda: continue
        if n=='NODE' and not rueda: x=struct.pack('>I',1)+reg[0][:4]+b'\xff'*12+reg[0][16:]; x=seccion(n,x+d[T['NODE'][5]+24+84*len(reg):t[5]+t[2]])
        elif n=='SKID': x=seccion(n,struct.pack('>I',len(S))+b''.join(struct.pack('>I2H',s[0],s[1],s[2] if rueda else 0xffff) for s in S))
        elif n=='SKND':
            c=b''.join(struct.pack('>I',len(g))+b''.join(struct.pack('>2H3I3H48HH',m,0,a1,a2,ni,paso,nv,f,*[0xffff]*48,0) for m,a1,a2,ni,paso,nv,f in g) for g in clases); y=struct.pack('>I',len(S))
            for i in range(len(S)):
                w=bytearray(d[q+100*i:q+100*i+100])
                if not escala: y+=bytes(w); continue
                a,b=caja[i]; m=(a+b)/2; w[16:32]=struct.pack('>4f',*m,0); w[32:36]=struct.pack('>f',float(np.linalg.norm(b-a)/2)); w[48:64]=struct.pack('>4f',*a,0); w[64:80]=struct.pack('>4f',*b,0); w[96:100]=w[96:100] if rueda else raiz; y+=bytes(w)
            x=seccion(n,y,seccion('CLUS',c),1)
        elif n=='LODS':
            z=32+sum(map(len,sal))+20; y=struct.pack('>I',len(niveles))
            for dist,vbs,dd,vd,idx in niveles:
                y+=struct.pack('>fI',dist,len(vbs))+b''.join(struct.pack('>4I',*v) for v in vbs)+struct.pack('>I',len(dd))+b''.join(struct.pack('>6I',*e) for e in dd)+struct.pack('>I',len(vd)); y+=bytes(-(z+len(y))%16)+vd
                y+=struct.pack('>I',len(idx)); y+=bytes(-(z+len(y))%16)+struct.pack('>%dH'%len(idx),*idx)
            x=seccion(n,y)
        elif n=='BBOX' and escala: x=seccion(n,struct.pack('>6f',*tope[0],*tope[1]))
        elif n=='BSPH' and escala: x=seccion(n,struct.pack('>4f',*cen,rad))
        elif n=='PCMP': x=seccion(n,struct.pack('>2f',0,ESCALA)+x[8:])
        else: x=seccion(n,x,n=t[4])
        sal.append(x)
    r=b''.join(sal); return d[:20]+struct.pack('>3I',32+len(r)-12,0,len(sal))+r,(tope[0].tolist(),tope[1].tolist())
def _puntos(d):
    T={t[0]:t for t in tr(d,'>')[0]}; G,_,q=clus(d,'>'); pc=struct.unpack_from('>2f',d,T['PCMP'][5]+20); r=[]
    for l in lods(d,'>')[0]:
        for vb,p,c,i0,vm,of in l['dib']: g=G[p][c]; r.append((g[0],g[3],np.array([struct.unpack_from('>3h',d,l['v'][0]+of+g[4]*i) for i in range(g[5])])*pc[1]))
    return r
if __name__=='__main__':
    for a in sys.argv[1:]:
        d=open(a,'rb').read(); n,c=rigido(d); A,B=_puntos(d),_puntos(n); e=[float(abs(x[2]-y[2]).max()) for x in A for y in B if x[:2]==y[:2] and x[2].shape==y[2].shape]
        print(a[-20:],len(d),len(n),'caja',np.round(c,3).tolist(),'trozos',len(A),len(B),'diferencia maxima en los que casan %.5f'%max(e)); assert [t[0] for t in tr(n,'>')[0]]==[t[0] for t in tr(d,'>')[0] if t[0]!='O2BM']
