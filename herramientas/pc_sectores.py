"""Sectores del mapa (Secteur_AA_BB_CC_DD.bse, 'SCTR') de PC en el formato de la 360: las piezas fijas que Wild Run anade al mapa.

El mapa son 19 x 11 areas de 6144 m, cada una con 8 x 8 sectores de 768 m. Un sector es una lista de trozos:
  MIGM  muchos ejemplares de una malla: paquete, malla, grupos {esfera, ejemplares de 28 bytes}
  MIPH  muchos ejemplares de una forma de choque: igual, de 16 bytes
  MIEN  muchos ejemplares de un objeto que se rompe: numero, paquete, objeto, grupos {esfera, ejemplares de 28 + 16 bytes}
  SIGM  ejemplares sueltos: malla y choque (archivos; 0, sin choque), ejemplares de 20 bytes
x, y de los ejemplares: enteros de 16 bits con signo, desde el centro del sector (32767 = 384 m).
  HFGD  materiales del suelo, bytes; igual en las dos
y al final alturas minima y maxima (las z de los ejemplares, de 16 bits, se cuentan desde su mitad), cuentas para reservar memoria y 16 x 16 marcas.
Cuentas (u16): trozos MIGM, sus grupos, trozos MIEN, sus grupos, ejemplares SIGM, trozos SMIG, trozos OCCL, 0, y por cada una de las 85 celdas (8x8 + 4x4 + 2x2 + 1; es
el primer byte extra del grupo) grupos MIPH, 0, grupos MIEN, 0.
Se parte del sector de la 360, que lleva menos vegetacion, y se le ponen los ejemplares que la version de PC con Wild Run tiene y la de antes no;
los que quita, se quitan."""
import struct,collections
FIN=b'FIN '
NOMBRE='Project\\Road66\\generated\\Area\\Area_%02d\\Area_%02d_%02d\\Secteur_%02d_%02d_%02d_%02d\\Secteur_%02d_%02d_%02d_%02d.bse'
def nombre(a,b,c,d): return NOMBRE%(a,a,b,a,b,c,d,a,b,c,d)
def trozos(d,e):
    """[(etiqueta, version, contenido)] y el final"""
    fin,n=struct.unpack_from(e+'2I',d,12); o=0x14; r=[]
    for _ in range(n):
        t=d[o:o+4]; v,s,k,_x=struct.unpack_from(e+'4I',d,o+4); r.append((t[::-1] if e=='<' else t,v,d[o+20:o+20+k],s-20-k)); o+=s
    assert o+fin==len(d); return r,d[o:]
ALCANCE={0x291:1000,0x292:550}      # metros a cada lado de la mitad entre la altura minima y la maxima
W={b'MIGM':(8,28),b'MIPH':(8,16),b'MIEN':(16,44)}
class Sector:
    """los ejemplares de un sector, con la z en metros"""
    def __init__(s,d):
        s.e=e='<' if d[:4]==b'RTCS' else '>'; s.trozos,s.fin=trozos(d,e); s.v=struct.unpack_from(e+'I',d,4)[0]
        s.min,s.max=struct.unpack_from(e+'2f',s.fin); s.cuentas=list(struct.unpack_from(e+'348H',s.fin,12)); s.marcas=s.fin[708:]
        s.cola={}; s.g=collections.OrderedDict()      # (trozo, cual) -> [(esfera, extra, ejemplares)]
        for t,v,p,_ in s.trozos:
            if t in W: s.g[(t,)+s.cual(t,p)]=s.grupos(t,p)
            elif t==b'SIGM': s.g[(t,)+struct.unpack_from(e+'2Q',p)]=s.sueltos(p)
        s.antes=None; s.cuenta(s.trozos)
    def z(s,q): return (s.min+s.max)/2+q*ALCANCE[s.v]/32767
    def cual(s,t,p): return struct.unpack_from(s.e+('2I' if t!=b'MIEN' else 'Q2I'),p)
    def grupos(s,t,p):
        e=s.e; c,w=W[t]; n=struct.unpack_from(e+'H',p,c)[0]; o=c+(4 if t!=b'MIEN' else 8); r=[]
        for _ in range(n):
            x,y,z,rad,m=struct.unpack_from(e+'2Hh2H',p,o); extra=p[o+10:o+12]; o+=12; l=[]
            if t==b'MIEN': l=[struct.unpack_from(e+'2Hh9HI',p,o+28*i)+struct.unpack_from(e+'4HQ',p,o+28*m+16*i) for i in range(m)]
            elif t==b'MIGM': l=[struct.unpack_from(e+'2Hh9HI',p,o+28*i) for i in range(m)]
            else: l=[(q[4],q[5],q[6])+q[:4]+(q[7],) for q in(struct.unpack_from(e+'6HhH',p,o+16*i) for i in range(m))]
            r.append(((x,y,s.z(z),rad),extra,[(q[0],q[1],s.z(q[2]))+q[3:] for q in l])); o+=w*m
        assert o==len(p),(t,o,len(p)); return r
    def sueltos(s,p):
        e=s.e; n,*c=struct.unpack_from(e+'HHI',p,16); s.cola[(b'SIGM',)+struct.unpack_from(e+'2Q',p)]=c; o=24; r=[]
        for _ in range(n):
            q=struct.unpack_from(e+'7Hh',p,o); m=p[o+16:o+20]; o+=20; k=m[2]; mas=struct.unpack_from(e+'%dI'%(10*k),p,o); o+=40*k
            r.append((q[5],q[6],s.z(q[7]))+q[:5]+(m,mas))
        assert o==len(p),(o,len(p)); return [(None,b'',r)]
    # guardar, siempre como en la 360
    def q(s,z): return max(-32767,min(32767,round((z-(s.min+s.max)/2)*32767/ALCANCE[0x291])))
    def grupo(s,t,g):
        (x,y,z,r),extra,l=g; o=struct.pack('>2Hh2H',x,y,s.q(z),r,len(l))+extra
        if t==b'MIPH': return o+b''.join(struct.pack('>6Hh',*q[3:7],q[0],q[1],s.q(q[2]))+s.pareja(q[7]) for q in l)
        o+=b''.join(struct.pack('>2Hh9HI',q[0],q[1],s.q(q[2]),*q[3:13]) for q in l)
        return o+b''.join(struct.pack('>4HQ',*q[13:18]) for q in l) if t==b'MIEN' else o
    def pareja(s,v): return struct.pack('>H',v)
    def trozo(s,k,g):
        t=k[0]
        if t==b'SIGM':
            l=g[0][2]; o=struct.pack('>2QHHI',*k[1:],len(l),*s.cola.get(k,(0,0)))
            return o+b''.join(struct.pack('>7Hh',*q[3:8],q[0],q[1],s.q(q[2]))+q[8]+struct.pack('>%dI'%len(q[9]),*q[9]) for q in l)
        return struct.pack('>2I' if t!=b'MIEN' else '>Q2I',*k[1:])+struct.pack('>2H',len(g),0)+(b'\0\0\0\0' if t==b'MIEN' else b'')+b''.join(s.grupo(t,x) for x in g)
    def cuenta(s,T):
        c=[0]*348; n=collections.Counter(t[0] for t in T); c[0]=n[b'MIGM']; c[2]=n[b'MIEN']; c[5]=n[b'SMIG']; c[6]=n[b'OCCL']
        for k,g in s.g.items():
            if k[0]==b'SIGM': c[4]+=len(g[0][2]); continue
            if k[0]!=b'MIPH': c[1 if k[0]==b'MIGM' else 3]+=len(g)
            if k[0]!=b'MIGM':
                for _,x,_ in g: c[8+4*x[0]+2*(k[0]==b'MIEN')]+=1
        if s.antes is None: s.antes=c; return c
        for i in range(8,348,2): c[i]=s.cuentas[i]+c[i]-s.antes[i]      # de MIPH hay unos pocos grupos que se cuentan aparte (el 0 de al lado)
        for i in range(8,348,2):
            if c[i]<0: c[i+1]+=c[i]; c[i]=0
        for i in range(9,348,2): c[i]=max(0,c[i]+s.cuentas[i])
        return c
    def escribe(s,ORDEN=(b'HFGD',b'DLLI',b'MIGM',b'SMIG',b'MIPH',b'MIEN',b'SIGM',b'OCCL',b'ROAD',b'PTCH',b'HVEN',b'LZLI',b'MILI')):
        """los bytes del sector para la 360, con los ejemplares de s.g"""
        assert s.e=='>'; T=[]; hechos=set()
        for t,v,p,_ in s.trozos:
            k=(t,)+s.cual(t,p) if t in W else (t,)+struct.unpack_from('>2Q',p) if t==b'SIGM' else None
            if k is None: T.append((t,v,p))
            elif k in s.g and k not in hechos: hechos.add(k); T.append((t,v,s.trozo(k,s.g[k])))
        for k,g in s.g.items():
            if k in hechos: continue
            i=max([j+1 for j,x in enumerate(T) if x[0]==k[0]] or [j+1 for j,x in enumerate(T) if x[0] in ORDEN[:ORDEN.index(k[0])]] or [0]); T.insert(i,(k[0],s.v,s.trozo(k,g)))
        fin=struct.pack('>2f',s.min,s.max)+s.fin[8:12]+struct.pack('>348H',*s.cuenta(T))+s.marcas
        o=b''.join(t+struct.pack('>4I',v,20+len(p),len(p),0)+p for t,v,p in T); return b'SCTR'+struct.pack('>4I',s.v,20+len(o)+len(fin),len(fin),len(T))+o+fin
CERCA=3      # x, y: 65536 en 768 m
def _busca(l):
    m=collections.defaultdict(list)
    for q in l: m[q[0]>>3].append(q)
    return lambda q,z=.15:next((r for j in(-1,0,1) for r in m.get((q[0]>>3)+j,()) if abs(q[0]-r[0])<=CERCA and abs(q[1]-r[1])<=CERCA and abs(q[2]-r[2])<z),None)
def _todos(s,k): return [q for _,_,l in s.g.get(k,()) for q in l]
def mezcla(x,b,w,hay,otra,numero):
    """pone en el sector X de la 360 lo que Wild Run (W, PC) cambio respecto al de antes (B, PC). HAY(trozo, paquete, numero): si la pieza esta o se ha convertido;
    OTRA(paquete, numero): si la 360 ya la tenia y la PC de antes no (choques que en la 360 ya estan puestos); NUMERO(): identificador nuevo. Devuelve las cuentas de lo hecho"""
    n=collections.Counter(); quitados=collections.defaultdict(list)
    for k in b.g:
        d=_busca(_todos(w,k)); quitados[k]=[q for q in _todos(b,k) if not d(q)]
    rotos={t:_busca([q for k,l in quitados.items() if k[0]==t for q in l]) for t in(b'MIGM',b'MIPH',b'MIEN')}; nuevos=collections.defaultdict(list)

    pone=collections.OrderedDict()
    for k,g in w.g.items():
        t=k[0].decode(); d=_busca(_todos(b,k)); m=[(e,c,[q for q in l if not d(q)]) for e,c,l in g]; m=[z for z in m if z[2]]
        if not m: continue
        if t!='SIGM':      # piezas cambiadas por otra version de lo mismo en el mismo sitio (arboles, farolas): se queda la de la 360
            cambia=[q for e,c,l in m for q in l if rotos[k[0]](q,1)]; nuevos[k[0]]+=cambia; v=set(map(id,cambia)); n[t,'otra version']+=len(v)
            m=[(e,c,[q for q in l if id(q) not in v]) for e,c,l in m]; m=[z for z in m if z[2]]
            if not m: continue
            if otra(*k[-2:]): continue
        if not hay(*k): n[t,'sin pieza']+=sum(len(z[2]) for z in m); continue
        if k in b.g and len(_todos(x,k))*2<len(_todos(b,k)): n[t,'adorno solo de PC']+=sum(len(z[2]) for z in m); continue      # la 360 lleva menos vegetacion
        ya=_busca(_todos(x,k)); m=[(e,c,[q for q in l if not ya(q)]) for e,c,l in m]; m=[z for z in m if z[2]]
        if m: pone[k]=m
    nuevos={t:_busca(l) for t,l in nuevos.items()}
    for k,l in quitados.items():
        if k not in x.g or not l: continue
        if k[0] in nuevos: l=[q for q in l if not nuevos[k[0]](q,1)]
        d=_busca(l); g=[(e,c,[q for q in z if not d(q,.5)]) for e,c,z in x.g[k]]; n[k[0].decode(),'fuera']+=len(_todos(x,k))-sum(len(z[2]) for z in g); g=[z for z in g if z[2]]
        if g: x.g[k]=g
        else: del x.g[k]
    zz=[z for m in pone.values() for e,_,l in m for z in ([e[2]] if e else [])+[q[2] for q in l]]
    if zz:
        if x.max<x.min: x.min,x.max=w.min,w.max      # sector vacio
        elif w.min<x.min-1 or w.max>x.max+1: d=max(x.min-w.min,w.max-x.max,0); x.min-=d; x.max+=d      # la mitad no se mueve: las z de lo que habia siguen valiendo
    for k,m in pone.items():
        t=k[0].decode(); n[t,'puestos']+=sum(len(z[2]) for z in m)
        if t=='MIPH': m=[(e,c,[q[:7]+(int.from_bytes(struct.pack(w.e+'H',q[7]),'big'),) for q in l]) for e,c,l in m]
        if t=='MIEN': m=[(e,c,[q[:17]+(numero(),) for q in l]) for e,c,l in m]
        if t=='SIGM':
            if k in x.g: x.g[k]=[(None,b'',_todos(x,k)+m[0][2])]
            else: x.g[k]=m; x.cola[k]=w.cola[k]
        else: x.g.setdefault(k,[]).extend(m)
    return n
