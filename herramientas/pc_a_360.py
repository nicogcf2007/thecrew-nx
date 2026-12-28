"""Convierte modelos .xbg de The Crew de PC al formato de Xbox 360.
  python -X utf8 herramientas/pc_a_360.py --prueba RUTA...   convierte piezas que hay en las dos versiones y las compara con la buena
PC little y listas de triangulos; 360 big, tiras, sin el nivel de detalle mas alto y con 48 huesos por grupo como mucho."""
import sys,struct,zlib
from pc_trozos import tr
from pc_malla import lods
from pc_pieles import skid,clus
def v32(b): return b''.join(b[i:i+4][::-1] for i in range(0,len(b)//4*4,4))
def v16(b): return b''.join(b[i:i+2][::-1] for i in range(0,len(b)//2*2,2))
CRC=[0]*256
for i in range(256):
    c=i
    for _ in range(8): c=(c>>1)^(0xEDB88320 if c&1 else 0)
    CRC[i]=c
def renombra(h,de,a): return h^CRC[ord(str(de))^ord(str(a))]   # el nombre acaba en el numero del nivel
CAMPOS=((3,'uv'),(11,'uv1'),(4,'peso'),(4,'hueso'),(6,'normal'),(7,'color'),(8,'tang'),(9,'binor'),(15,'esquina'))      # esquina: lo que se aparta cada vertice de un halo (ITLightFake), dos enteros en milimetros
def orden(f): return [n for b,n in CAMPOS if f>>b&1]
def tira(t):
    """triangulos -> una tira con enlaces degenerados; conserva el sentido de giro"""
    t=[x for x in t if len(set(x))==3]
    ar={}
    for i,(a,b,c) in enumerate(t):
        for p,q,r in((a,b,c),(b,c,a),(c,a,b)): ar.setdefault((p,q),[]).append((i,r))
    usado=[False]*len(t); sal=[]
    def sigue(s,marca):
        while True:
            p,q=s[-2],s[-1]; k=(p,q) if len(s)%2==0 else (q,p)   # triangulo par: (p,q,x); impar: (q,p,x)
            x=next((v for v in ar.get(k,()) if not usado[v[0]] and v[0] not in marca),None)
            if not x: return s
            marca.add(x[0]); s.append(x[1])
    for i in range(len(t)):
        if usado[i]: continue
        m=None
        a,b,c=t[i]
        for s in([a,b,c],[b,c,a],[c,a,b]):
            k={i}; r=sigue(s,k)
            if m is None or len(r)>len(m[0]): m=(r,k)
        for j in m[1]: usado[j]=True
        s=m[0]
        if sal:
            sal+=[sal[-1],s[0]]
            if len(sal)%2: sal.append(s[0])
        sal+=s
    return sal
def destira(s): return [((s[i],s[i+1],s[i+2]) if i%2==0 else (s[i+1],s[i],s[i+2])) for i in range(len(s)-2) if len({s[i],s[i+1],s[i+2]})==3]
def cuerpo(t): return t[5]+20
def seccion(tag,dat,hijos=b'',n=0): return struct.pack('>4s4I',tag.encode('latin1'),1,20+len(dat)+len(hijos),len(dat),n)+hijos+dat
CAMBIOS={}         # ruta: lo que se le hace a cada parte (cambia), para quien no llama a xbg directamente
HALOS=False        # los halos de las luces de policia (ITLightFake): la 360 solo los pone en coches de la calle; en uno del jugador el juego se cierra (8392A320), aunque la malla no los use y solo los nombre
ENTERAS=set()      # las que conservan tambien el nivel mas fino, el que quita la 360 (lo que se ve de cerca en primera persona)
def xbg(a,ruta='',material=lambda m:m,cambia=None):
    """cambia(nivel,piel,material,vertices,triangulos,formato) -> las partes que quedan: [(vertices,triangulos,formato,material)]"""
    cambia=cambia or CAMBIOS.get(ruta); T={t[0]:t for t in tr(a,'<')[0]}; S=skid(a,'<'); G,ns,q=clus(a,'<'); L=lods(a,'<')[0]
    piel=[a[q+100*k:q+100*(k+1)] for k in range(ns)]
    nd=cuerpo(T['NODE'])+4; nodo={}                      # en PC el hueso es el numero de matriz; en 360, el del nodo (el nodo guarda su matriz en el byte 64)
    for i in range(struct.unpack_from('<I',a,nd-4)[0]):
        m,=struct.unpack_from('<i',a,nd+84*i+64)
        if m>=0: nodo[m]=i
    # niveles: fuera el 0 si hay mas; las pieles que solo estan en el 0 se quedan
    plan=[]                                              # por nivel de 360: lista de (nivel PC, dib, piel PC, hash nuevo)
    nom={s[0]:i for i,s in enumerate(S)}
    todos=len(L)==1 or ruta in ENTERAS or any(x in ruta for x in('i_rim','i_tire','11-rims'))   # de llantas y neumaticos la 360 conserva todos los niveles
    if todos: plan=[[(k,d,d[1],S[d[1]][0]) for d in l['dib']] for k,l in enumerate(L)]
    else:
        for k in range(1,len(L)):
            p=[(k,d,d[1],renombra(S[d[1]][0],k,k-1)) for d in L[k]['dib']]
            if k==1:
                hay={x[3] for x in p}; p=[(0,d,d[1],S[d[1]][0]) for d in L[0]['dib'] if S[d[1]][0] not in hay]+p
            plan.append(p)
    pieles=[]; ind={}
    for p in plan:
        for x in sorted(p,key=lambda x:(nom.get(x[3],x[2]),x[1][2])):
            if (x[3],x[2]) not in ind: ind[x[3],x[2]]=len(pieles); pieles.append((x[2],x[3]))
    halo=lambda s,d: not HALOS and G[s][d[2]][6]>>15&1; con=set(); usa=[set(),set()]
    for p in plan:
        for k,d,s,h in p: z=halo(s,d); usa[z].add(G[s][d[2]][0]); z or con.add(ind[h,s])
    solo=usa[1]-usa[0]                                   # materiales que solo usan los halos
    grupos=[[] for _ in pieles]; salL=[]
    for p in plan:
        vb={}; pend=[]
        for k,d,s,h in sorted(p,key=lambda x:(ind[x[3],x[2]],x[1][2])):
            c=G[s][d[2]]; f=c[6]; paso=c[4]; q=L[k]; base=q['v'][0]+q['vb'][d[0]][3]*0+d[5]
            V=[a[base+paso*i:base+paso*(i+1)] for i in range(c[5])]
            m0=d[4]-c[5]+1; I=[i-m0 for i in struct.unpack_from('<%dH'%c[3],a,q['i'][0]+2*d[3])]; assert 0<=min(I) and max(I)<len(V),(min(I),max(I),len(V))
            t=[I[i:i+3] for i in range(0,len(I),3)]; mt=c[0]
            if halo(s,d):
                if ind[h,s] in con: continue
                con.add(ind[h,s]); V=[x[:-4] for x in V[:3]]; t=[[0,0,0]]; f&=0x7fff     # la piel no puede quedarse sin partes: un triangulo vacio
            for V,t,f,mt in cambia(k,s,mt,V,t,f&0xffff) if cambia else [(V,t,f,mt)]:
                paso=len(V[0])
                o=orden(f&0xffff); hw=8+4*o.index('hueso') if 'hueso' in o else None
                partes=[]
                if hw is None: partes=[(t,None)]
                else:
                    hu=[{nodo[v[hw+i]] for i in range(4) if v[hw-4+i] or i==0} for v in V]
                    for x in t:
                        n=hu[x[0]]|hu[x[1]]|hu[x[2]]
                        for r in partes:
                            if len(r[1]|n)<=48: r[0].append(x); r[1].update(n); break
                        else: partes.append(([x],set(n)))
                for tt,pal in partes:
                    us=sorted({i for x in tt for i in x}); re={v:i for i,v in enumerate(us)}; pal=sorted(pal) if pal else []
                    W=bytearray()
                    for i in us:
                        v=V[i]; W+=v16(v[:8])
                        for j,n in enumerate(o):
                            y=v[8+4*j:12+4*j]
                            if n=='hueso': y=bytes(pal.index(nodo[y[m]]) if nodo.get(y[m]) in pal else 0 for m in range(4))
                            W+=v16(y) if n in('uv','uv1','esquina') else y[::-1]
                    s2=tira([tuple(re[i] for i in x) for x in tt]) or [0]; s2=[s2[0]]*2+s2+[s2[-1]]; s2+=[s2[-1]]*(len(s2)%2)   # como las de 360: empieza y acaba repetida, y par, para poder unirlas
                    pend.append((f&0xffff,paso,bytes(W),len(us),s2,ind[h,s],mt,len(tt),pal))
        fl=sorted({(x[0],x[1]) for x in pend}); bufs={k:bytearray() for k in fl}; cu={k:0 for k in fl}; idx=[]; dib=[]
        pend.sort(key=lambda x:(fl.index((x[0],x[1])),x[5]))
        for f,paso,W,nv,s2,pi,mat,nt,pal in pend:
            k=(f,paso); ci=len(grupos[pi]); grupos[pi].append((mat,len(s2)-2,nt,len(s2),paso,nv,f,pal))
            dib.append([fl.index(k),pi,ci,len(idx),cu[k]+nv-1,len(bufs[k])]); bufs[k]+=W; idx+=[i+cu[k] for i in s2]; cu[k]+=nv
        o=0; vbs=[]; ini=[]
        for k in fl: vbs.append((*k,cu[k],o)); ini.append(o); o+=len(bufs[k])
        for d in dib: d[5]+=ini[d[0]]
        salL.append((L[len(salL)]['dist'],vbs,dib,b''.join(bufs[k] for k in fl),idx))
    # secciones
    sal=[]; p0=32; lejos=lambda k:123456. if k==0 and not todos else salL[k][0]
    for t in tr(a,'<')[0]:
        n=t[0]; x=a[cuerpo(t):t[5]+t[2]]
        if n=='RMTL':
            c,=struct.unpack_from('<I',x); y=struct.pack('>I',c); i=4; ms=[]
            for _ in range(c): l,=struct.unpack_from('<I',x,i); ms.append(x[i+4:i+4+l].decode()); i+=5+l
            for j in range(c): m=material(ms[min(usa[0]) if j in solo and usa[0] else j]).encode(); y+=struct.pack('>I',len(m))+m+b'\0'
            z=seccion(n,y)
        elif n=='SKID': z=seccion(n,struct.pack('>I',len(pieles))+b''.join(struct.pack('>I2H',h,i,S[s][2]) for i,(s,h) in enumerate(pieles)))
        elif n=='SKND':
            c=b''
            for g in grupos:
                c+=struct.pack('>I',len(g))
                for mat,pr,nt,ni,paso,nv,f,pal in g:
                    pl=(pal+[pal[0]]*(48-len(pal))) if pal else [0xffff]*48
                    c+=struct.pack('>2H3I3H48HH',mat,0,pr,nt,ni,paso,nv,f,*pl,0)
            y=struct.pack('>I',len(pieles))
            for i,(s,h) in enumerate(pieles):                # cada piel lleva la distancia y el numero de su nivel, y un 1 que en PC es 0
                w=bytearray(v32(piel[s])); w[88:92]=piel[s][88:92]; nv=next(k for k,l in enumerate(salL) if any(d[1]==i for d in l[2]))
                w[:4]=struct.pack('>f',lejos(nv)); w[80:88]=struct.pack('>2I',nv,1); y+=bytes(w)
            z=seccion(n,y,seccion('CLUS',c),1)
        elif n=='LODS':
            # los datos van alineados a 16 contando desde el principio del archivo
            q=p0+sum(map(len,sal))+20; y=struct.pack('>I',len(salL))
            for k,(dist,vbs,dib,vd,idx) in enumerate(salL):
                y+=struct.pack('>f',lejos(k))+struct.pack('>I',len(vbs))+b''.join(struct.pack('>4I',*v) for v in vbs)
                y+=struct.pack('>I',len(dib))+b''.join(struct.pack('>6I',*d) for d in dib)+struct.pack('>I',len(vd)); y+=bytes(-(q+len(y))%16)+vd
                y+=struct.pack('>I',len(idx)); y+=bytes(-(q+len(y))%16)+struct.pack('>%dH'%len(idx),*idx)
            z=seccion(n,y)
        elif n=='NODE':
            w=bytearray(v32(x)); c,=struct.unpack_from('<I',x)
            for i in range(76,len(x)-3,84): w[i:i+4]=x[i:i+4]
            z=seccion(n,bytes(w)+x[len(w):])
        elif n=='\0LOD': z=seccion(n,struct.pack('>I',len(salL)))   # cuantos niveles hay: el juego los recorre con este numero
        else: z=seccion(n,v32(x)+x[len(x)//4*4:],n=t[4])
        sal.append(z)
    sal.append(seccion('CSHA',struct.pack('>I','light_' not in ruta)))   # da sombra; los faros y pilotos de la 360, nunca
    r=b''.join(sal)
    return a[:12]+bytes(8)+struct.pack('>3I',32+len(r)-12,0,len(sal))+r
if __name__=='__main__':
    import collections
    from pc_coches import depc,dex
    def resumen(d):
        S=skid(d,'>'); G,ns,_=clus(d,'>'); L=lods(d,'>')[0]; o=collections.defaultdict(lambda:[0,collections.Counter()])
        for k,l in enumerate(L):
            for vb,p,c,i0,vm,of in l['dib']:
                g=G[p][c]; I=[i-(vm-g[5]+1) for i in struct.unpack_from('>%dH'%g[3],d,l['i'][0]+2*i0)]; f=g[6]; hw=orden(f); q=o[k,'%08X'%S[p][0],f]
                P=[d[l['v'][0]+of+g[4]*i:][:g[4]] for i in range(g[5])]
                def pos(v):
                    r=v[:6]
                    if 'hueso' in hw:
                        w=8+4*hw.index('hueso'); r+=bytes(sorted(g[7][v[w+j]]&255 for j in range(4) if v[w-4+j]))
                    return r
                for t in destira(I):
                    if vm: q[0]+=1; e=[pos(P[x]) for x in t]; m=e.index(min(e)); q[1][tuple(e[m:]+e[:m])]+=1
        return o,[s for s in S],[t[:5] for t in tr(d,'>')[0]]
    for n in sys.argv[2:]:
        c=xbg(depc(n),n); b=dex(n); A,sa,ta=resumen(c); B,sb,tb=resumen(b); print('##',n[18:],'convertido',len(c),'original',len(b))
        W=[[d[t[5]+20:t[5]+t[2]] for t in tr(d,'>')[0] if t[0] in('\0LOD','SIEM','BOTH','PCMP','CSHA','BBOX','BSPH')] for d in(c,b)]; print('   apartados pequenos','iguales' if W[0]==W[1] else W)
        z=[{s[0]:tuple(d[q+100*s[1]+i:q+100*s[1]+i+4].hex() for i in(0,80,84,88,92)) for s in skid(d,'>')} for d in(c,b) for q in[clus(d,'>')[2]]]; print('   datos de piel','iguales' if all(z[0][h]==z[1][h] for h in z[0].keys()&z[1].keys()) else z)
        print('   pieles',len(sa),len(sb),'en comun',len({x[0] for x in sa}&{x[0] for x in sb}))
        for k in sorted(set(A)|set(B)): print('   ',k,'triangulos',A[k][0],B[k][0],'identicos',sum((A[k][1]&B[k][1]).values()))
