"""Deja rigido un modelo .xbg ya convertido a la 360: sin huesos de deformacion, con cada objeto en su sitio y movido como se le pida.
Los huesos de las motos de Wild Run cuelgan de un nodo (BFrameDeform) que los coches de la 360 no tienen: sin el, la pieza no se ve.
  rigido(datos,pos=(0,0,0),giro=(0,0,0,1),escala=1) -> (datos nuevos, (minimos, maximos))
  une(a,b) -> los dos en un solo modelo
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
def escribe_niveles(niveles,z):
    """el contenido de LODS; z: donde va a quedar en el archivo (los datos van alineados a 16)"""
    y=struct.pack('>I',len(niveles))
    for dist,vbs,dd,vd,idx in niveles:
        y+=struct.pack('>fI',dist,len(vbs))+b''.join(struct.pack('>4I',*v) for v in vbs)+struct.pack('>I',len(dd))+b''.join(struct.pack('>6I',*e) for e in dd)+struct.pack('>I',len(vd)); y+=bytes(-(z+len(y))%16)+vd
        y+=struct.pack('>I',len(idx)); y+=bytes(-(z+len(y))%16)+struct.pack('>%dH'%len(idx),*idx)
    return y
def rigido(*a,**k):
    """con 2 metros a cada lado basta casi siempre; las motos largas necesitan 4"""
    try: return _rigido(*a,**k)
    except OverflowError: return _rigido(*a,ESCALA=2*ESCALA,**k)
def _rigido(d,pos=(0,0,0),giro=(0,0,0,1),escala=1.,rueda=False,ESCALA=ESCALA):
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
            y=x if med else np.round(x/ESCALA)
            if abs(y).max()>=32768: raise OverflowError
            h[:,:3]=y; col=[h.astype('>f2' if med else '>i2').view('u1').reshape(nv,8)]; mal=np.linalg.det(m)<0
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
            x=seccion(n,escribe_niveles(niveles,32+sum(map(len,sal))+20))
        elif n=='BBOX' and escala: x=seccion(n,struct.pack('>6f',*tope[0],*tope[1]))
        elif n=='BSPH' and escala: x=seccion(n,struct.pack('>4f',*cen,rad))
        elif n=='PCMP': x=seccion(n,struct.pack('>2f',0,ESCALA)+x[8:])
        else: x=seccion(n,x,n=t[4])
        sal.append(x)
    r=b''.join(sal); return d[:20]+struct.pack('>3I',32+len(r)-12,0,len(sal))+r,(tope[0].tolist(),tope[1].tolist())
def une(a,b):
    """dos modelos ya rigidos en uno solo, el primero con los materiales y las mallas del otro detras. Si uno tiene menos niveles, repite el ultimo"""
    from pc_a_360 import renombra
    from pc_coche import rmtl
    R=[]; esc=lambda d:struct.unpack_from('>f',d,next(t for t in tr(d,'>')[0] if t[0]=='PCMP')[5]+24)[0]; ES=max(esc(a),esc(b)); a,b=(d if esc(d)==ES else _rigido(d,ESCALA=ES) for d in(a,b))
    for d in(a,b):
        T={t[0]:t for t in tr(d,'>')[0]}; G,_,q=clus(d,'>'); S=skid(d,'>'); L=lods(d,'>')[0]; x=lambda n:d[T[n][5]+20:T[n][5]+T[n][2]]; assert struct.unpack_from('>2f',x('PCMP'))==(0,ES)
        R.append(dict(d=d,T=T,G=G,S=S,L=L,q=q,m=rmtl(d,'>'),nodo=x('NODE')[4:88][80:84],bbox=struct.unpack('>6f',x('BBOX'))))
    n=max(len(r['L']) for r in R); mat=R[0]['m']+R[1]['m']; pieles=[]; clases=[]; reg=[]; niveles=[]
    for k in range(n):
        vbs=[]; dibs=[]; vd=b''; idx=[]; lejos=0.
        for j,r in enumerate(R):
            d=r['d']; z=min(k,len(r['L'])-1); l=r['L'][z]; lejos=max(lejos,l['dist']); otra={}
            for vb,p,c,i0,vm,of in l['dib']:
                if p not in otra:
                    otra[p]=len(pieles); h,_,t=r['S'][p]; w=bytearray(d[r['q']+100*p:r['q']+100*p+100]); w[96:100]=R[0]['nodo']; w[80:84]=struct.pack('>I',k); pieles.append((renombra(h,z,k) if z!=k else h,t)); reg.append(w); clases.append([(g[0]+(len(R[0]['m']) if j else 0),)+tuple(g[1:7]) for g in r['G'][p]])
            f=len(vbs); y=len(vd); u=len(idx); vbs+=[(e[0],e[1],e[2],e[3]+y) for e in l['vb']]; dibs+=[(e[0]+f,otra[e[1]],e[2],e[3]+u,e[4],e[5]+y) for e in l['dib']]; vd+=d[l['v'][0]:l['v'][0]+l['v'][1]]; vd+=bytes(-len(vd)%16); idx+=struct.unpack_from('>%dH'%l['i'][1],d,l['i'][0])
        niveles.append((lejos,vbs,dibs,vd,idx))
    for w in reg: w[:4]=struct.pack('>f',niveles[struct.unpack('>I',w[80:84])[0]][0])
    m=np.array([r['bbox'] for r in R]); lo,hi=m[:,:3].min(0),m[:,3:].max(0); d=a; sal=[]
    for t in tr(a,'>')[0]:
        k=t[0]; x=d[t[5]+20:t[5]+t[2]]
        if k=='RMTL': x=seccion(k,struct.pack('>I',len(mat))+b''.join(struct.pack('>I',len(e))+e.encode()+b'\0' for e in mat))
        elif k=='SKID': x=seccion(k,struct.pack('>I',len(pieles))+b''.join(struct.pack('>I2H',h,i,t) for i,(h,t) in enumerate(pieles)))
        elif k=='SKND': c=b''.join(struct.pack('>I',len(g))+b''.join(struct.pack('>2H3I3H48HH',e[0],0,*e[1:7],*[0xffff]*48,0) for e in g) for g in clases); x=seccion(k,struct.pack('>I',len(reg))+b''.join(reg),seccion('CLUS',c),1)
        elif k=='LODS': x=seccion(k,escribe_niveles(niveles,32+sum(map(len,sal))+20))
        elif k=='BBOX': x=seccion(k,struct.pack('>6f',*lo,*hi))
        elif k=='BSPH': x=seccion(k,struct.pack('>4f',*(lo+hi)/2,float(np.linalg.norm(hi-lo)/2)))
        elif k=='\0LOD': x=seccion(k,struct.pack('>I',n))
        else: x=seccion(k,x,n=t[4])
        sal.append(x)
    r=b''.join(sal); return a[:20]+struct.pack('>3I',32+len(r)-12,0,len(sal))+r
def una_pieza(d,nodo):
    """un modelo ya rigido, de un solo material y un nivel, con todas sus piezas en la primera (un dibujo en vez de uno por pieza).
    nodo: el nombre (crc32) que lleva la ficha en meshnameID; el juego busca por el el nodo de la malla, y sin el no la dibuja"""
    T={t[0]:t for t in tr(d,'>')[0]}; G,_,q=clus(d,'>'); S=skid(d,'>'); l,=lods(d,'>')[0]; vb,=l['vb']; x=lambda n:d[T[n][5]+20:T[n][5]+T[n][2]]; I=[]; g0=G[0][0]
    for _,p,c,i0,vm,of in l['dib']:
        g=G[p][c]; assert (g[0],g[4],g[6])==(g0[0],g0[4],g0[6]); k=list(struct.unpack_from('>%dH'%g[3],d,l['i'][0]+2*i0))
        if I: I+=[I[-1],k[0]]+([k[0]] if len(I)%2 else [])      # tiras: el empalme no se dibuja y conserva el sentido
        I+=k
    nv=vb[2]; b=struct.unpack('>6f',x('BBOX')); e=struct.unpack('>4f',x('BSPH')); w=bytearray(d[q:q+100]); w[16:36]=struct.pack('>5f',*e[:3],0,e[3]); w[48:80]=struct.pack('>8f',*b[:3],0,*b[3:],0); w[96:100]=struct.pack('>I',nodo); sal=[]
    for t in tr(d,'>')[0]:
        k=t[0]; y=d[t[5]+20:t[5]+t[2]]
        if k=='NODE': y=seccion(k,y[:84]+struct.pack('>I',nodo)+y[88:])
        elif k=='SKID': y=seccion(k,struct.pack('>2I2H',1,*S[0]))
        elif k=='SKND': y=seccion(k,struct.pack('>I',1)+w,seccion('CLUS',struct.pack('>I2H3I3H48HH',1,g0[0],0,len(I)-2,sum(h[2] for g in G for h in g),len(I),g0[4],nv,g0[6],*[0xffff]*48,0)),1)
        elif k=='LODS': y=seccion(k,escribe_niveles([(l['dist'],[vb],[(0,0,0,0,nv-1,0)],d[l['v'][0]:l['v'][0]+l['v'][1]],I)],32+sum(map(len,sal))+20))
        else: y=seccion(k,y,n=t[4])
        sal.append(y)
    r=b''.join(sal); return d[:20]+struct.pack('>3I',32+len(r)-12,0,len(sal))+r
def con_tangente(d,materiales):
    """el material ITGeneric de la 360 solo tiene sombreador para vertices con tangente (formato 1e8). A los trozos sin ella (e8) de esos materiales (sus numeros en la malla) se les pone una:
    sin eso el juego espera el dibujo para siempre, y con el la carga de la mision"""
    T={t[0]:t for t in tr(d,'>')[0]}; G,_,q=clus(d,'>'); L=lods(d,'>')[0]; S=skid(d,'>'); niveles=[]; clases=[[tuple(g[:7]) for g in x] for x in G]
    toca=lambda g:g[6]==0xe8 and g[0] in materiales
    if not any(toca(g) for x in G for g in x): return d
    for l in L:
        bufs={}; dibs=[]
        for vb,p,c,i0,vm,of in l['dib']:
            g=G[p][c]; nv,paso,f=g[5],g[4],g[6]; V=np.frombuffer(d,'u1',nv*paso,l['v'][0]+of).reshape(nv,paso)
            if toca(g):
                n=V[:,13:16]/127.5-1; t=np.cross(n,np.where(abs(n[:,2:3])<.9,[[0,0,1.]],[[1.,0,0]])); t/=np.maximum(np.linalg.norm(t,axis=1,keepdims=True),1e-6)
                V=np.hstack([V,np.full((nv,1),255,'u1'),np.clip(np.round((t+1)*127.5),0,255).astype('u1')]); f,paso=0x1e8,paso+4; clases[p][c]=(*g[:4],paso,nv,f)
            I=np.frombuffer(d,'>u2',g[3],l['i'][0]+2*i0).astype(int)-(vm-nv+1); b=bufs.setdefault((f,paso),[bytearray(),0]); dibs.append([(f,paso),p,c,I+b[1],b[1]+nv-1,len(b[0])]); b[0]+=V.tobytes(); b[1]+=nv
        fl=sorted(bufs); ini={}; vbs=[]; datos=b''; idx=[]; dd=[]
        for k in fl: ini[k]=len(datos); vbs.append((*k,bufs[k][1],len(datos))); datos+=bytes(bufs[k][0])
        for k,p,c,I,vm,of in sorted(dibs,key=lambda x:(fl.index(x[0]),x[1])): dd.append((fl.index(k),p,c,len(idx),vm,of+ini[k])); idx+=list(I)
        niveles.append((l['dist'],vbs,dd,datos,idx))
    sal=[]
    for t in tr(d,'>')[0]:
        k=t[0]
        if k=='SKND': c=b''.join(struct.pack('>I',len(g))+b''.join(struct.pack('>2H3I3H48HH',e[0],0,*e[1:7],*[0xffff]*48,0) for e in g) for g in clases); x=seccion(k,d[q-4:q+100*len(S)],seccion('CLUS',c),1)
        elif k=='LODS': x=seccion(k,escribe_niveles(niveles,32+sum(map(len,sal))+20))
        else: x=seccion(k,d[t[5]+20:t[5]+t[2]],n=t[4])
        sal.append(x)
    r=b''.join(sal); return d[:20]+struct.pack('>3I',32+len(r)-12,0,len(sal))+r
def _puntos(d):
    T={t[0]:t for t in tr(d,'>')[0]}; G,_,q=clus(d,'>'); pc=struct.unpack_from('>2f',d,T['PCMP'][5]+20); r=[]
    for l in lods(d,'>')[0]:
        for vb,p,c,i0,vm,of in l['dib']: g=G[p][c]; r.append((g[0],g[3],np.array([struct.unpack_from('>3h',d,l['v'][0]+of+g[4]*i) for i in range(g[5])])*pc[1]))
    return r
if __name__=='__main__':
    for a in sys.argv[1:]:
        d=open(a,'rb').read(); n,c=rigido(d); A,B=_puntos(d),_puntos(n); e=[float(abs(x[2]-y[2]).max()) for x in A for y in B if x[:2]==y[:2] and x[2].shape==y[2].shape]
        print(a[-20:],len(d),len(n),'caja',np.round(c,3).tolist(),'trozos',len(A),len(B),'diferencia maxima en los que casan %.5f'%max(e)); assert [t[0] for t in tr(n,'>')[0]]==[t[0] for t in tr(d,'>')[0] if t[0]!='O2BM']
