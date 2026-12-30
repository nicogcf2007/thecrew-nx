"""Pasa misiones de la copia de PC (Wild Run, paquetes de coches) a los datos de la 360.
  python -X utf8 herramientas/pc_misiones.py --lista                         las que hay, y que le falta a cada una
  python -X utf8 herramientas/pc_misiones.py ORIGEN DESTINO --todas
  python -X utf8 herramientas/pc_misiones.py ORIGEN DESTINO --todas --mapa    y lo que Wild Run puso en el mapa libre (rampas, pistas, vallas, sitios nuevos)
  python -X utf8 herramientas/pc_misiones.py ORIGEN DESTINO NOMBRE...        ORIGEN y DESTINO: carpeta 00000002 de la 360 instalada (DESTINO: otra, no la original)

Cada mision son dos cosas: su sitio en el mapa (tabla 376B8853C08650E1, global_db) y su guion (common.fat, Project\\Road66\\generated\\Zones\\<zona>.entities.bin):
bloques CMissionAtom... unidos por enlaces, el recorrido, los rivales y los objetos. Las dos versiones usan el mismo formato (FCB); la de PC quito los
nombres escritos de las clases y dejo solo su resumen."""
import sys,os,struct,glob,re,json,collections,shutil
sys.path.insert(0,'herramientas')
import nombres as N
from fcb import Fcb,h32,fichas
from fat_cambia import cambia
T='376B8853C08650E1'; X='juego/ext/global_db/'; PC='pc-origen/ext/global_db_patch_1/'; W='pc-origen/The Crew (Worldwide)/data_win32/'
CL,TX,PADRE,ENT=h32('hid_DTCTH_ClassName'),0xB8B29C27,h32('FatherArchetypeID'),h32('Entity')
OBJETO=h32('ObjectType'); MARCAS='5E876A9F906E34CC'; ONLINE,TIPO,JUEGO,VISTA,QUIEN=h32('OnlineMissionType'),h32('Type'),0x3AE4B300,0x6252FDFF,0xC4C34AAF; NUEVOS={0x49BC0501,0xE9A6BF01}
U=lambda d:struct.unpack_from('<I',d)[0]
clave_zona=lambda q:N.clave('Project\\Road66\\generated\\Zones\\'+q+'.entities.bin')
ASISTENTE,CARRERA=h32('missionWizardType'),h32('missionRaceType'); DE_PADRE={0x2F05B61:1,0x2F05C64:2,0x2F05C63:3,0x2F05B62:4,0x3248EB6:6,0x4C294D1:8,0x568E88A:9,0x7844511:0xA}   # el que llevan en la 360 las que cuelgan de cada ficha
LISTA=N.clave('Project\\Road66\\generated\\Zones\\zones.filelist.bin')
def num(v): return bytes([v]) if v<254 else b'\xff'+struct.pack('<I',v)
def escribe(r):
    """arbol -> FCB, sin referencias a lo ya escrito"""
    o=bytearray(); c=[0]
    def nodo(x):
        nonlocal o
        c[0]+=1; o+=num(len(x[2]))+struct.pack('<I',x[0])+num(len(x[1]))
        for k,d in x[1]: o+=struct.pack('<I',k)+num(len(d))+d
        for h in x[2]: nodo(h)
    nodo(r); return b'nbCF'+struct.pack('<2H2I',2,0,c[0],c[0]-1)+bytes(o)
def anda(o):
    yield o
    for h in o[2]: yield from anda(h)
def cad(x,k):
    for q,d in x[1]:
        if q==h32(k): return d.rstrip(b'\0').decode('latin1')
def hijo(x,k): return next((y for y in x[2] if y[0]==h32(k)),None)
def zona(x): y=hijo(x,'Zone'); return y and cad(y,'Id')
def nombre(x):
    y=hijo(x,'Components')
    for w in y[2] if y else ():
        if cad(w,'Name'): return cad(w,'Name')
def lee(fs,k):
    from pc_coches import lee as uno
    for f in fs:
        if os.path.exists(f[:-3]+'dat'):
            b=uno(f,k)
            if b: return b
FPC=[W+f+'.fat' for f in('common_patch_1','startchunk_patch_1','common_patch','startchunk_patch')]
def clases():
    """{resumen: nombre} de las clases del ejecutable de la 360"""
    r={}
    for v in json.load(open('juego/disco2/clases.json')).values():
        v=re.sub(r'^(class |struct )','',v); r[h32(v)]=v
    return r
def mapa(d):
    """{id: sitio}. Varias pueden compartir guion (la de verdad y la de practica)"""
    return {U(dict(x[1])[h32('ID')]):x for x in Fcb(open(d+T+'.bin','rb').read()).raiz[2] if zona(x)}
def nombres_campos():
    """{resumen: nombre} de lo escrito en el ejecutable de la 360 y en su biblioteca"""
    r={}
    for f in ('herramientas/zword/muestras/juego.elf',X+'E26D62BE1730A8AA.bin'):
        for m in re.finditer(rb'[A-Za-z_][A-Za-z0-9_]{2,60}',open(f,'rb').read()): r.setdefault(h32(m[0].decode()),m[0].decode())
    return r
def bloques(r): return {U(d) for o in anda(r) for k,d in o[1] if k==CL}
def sin_listas(x):
    """sin las listas de numeros que la mision le cambia a su plantilla: la 360 no tiene ese bloque"""
    h=h32('CMissionAtomVariableListNumber'); mala=lambda y:any(k==CL and U(d)==h for e in y[2] for k,d in e[1])
    return x[0],x[1],[sin_listas(y) for y in x[2] if not mala(y)]
def citas(r,P):
    """fichas de PC que nombra un arbol: padres y numeros de 64 bits que son de una ficha"""
    for o in anda(r):
        for k,d in o[1]:
            if len(d)==8 and d[4:]==b'\0\0\0\0' and U(d)>0xFFFF and U(d) in P: yield U(d)
def con_texto(x,C):
    v=x[1]; q=dict(v)
    if CL in q and TX not in q and U(q[CL]) in C: i=[k for k,_ in v].index(CL); v=v[:i]+[(TX,C[U(q[CL])].encode()+b'\0')]+v[i:]
    return x[0],v,[con_texto(h,C) for h in x[2]]
def pone(v,k,d):
    """el campo k de una lista de campos, cambiado o puesto al final"""
    return [(q,d if q==k else e) for q,e in v]+([] if any(q==k for q,_ in v) else [(k,d)])
def de_faccion(x):
    """la 360 no conoce las clases de mision 7 a 12 (Summit, practicas, policia): entran como las de faccion de los DLC (4), que funcionan sin servidores"""
    v=pone(x[1],ONLINE,struct.pack('<I',4)); q=dict(v); t=q.get(ASISTENTE)
    if t and (U(t)>0xA or U(t)==7): v=pone(v,ASISTENTE,struct.pack('<I',DE_PADRE.get(struct.unpack('<Q',q[PADRE])[0],0)))
    # la carrera 0xC es la ultima que la 360 usa en sus misiones: derrape, radares y contrarreloj (0xE a 0x12) entran con ella
    h=[(b[0],[(k,struct.pack('<I',0xC) if k==CARRERA and len(d)==4 and U(d)>0xC else d) for k,d in b[1]],b[2]) for b in x[2]]
    return x[0],[(k,b'\0' if k==h32('AutoLaunch') else d) for k,d in v],h      # los tutoriales de Wild Run se lanzan solos nada mas cargar la partida: aqui se eligen en el mapa
ANTES,LLAMADA=0xAC08071B,0x0F5EFFB1
def suelta(x,A):
    """quita a una mision (o a su ficha) lo que en la 360 no se puede cumplir: haber acabado otra mision nueva (la cadena de la policia empieza en un prologo sin guion) y la llamada de radio"""
    vale=lambda z:all(U(d) in A for k,d in z[1] if k==0x5AF04B47)
    h=[(b[0],b[1],[z for z in b[2] if vale(z)]) if b[0]==ANTES else (b[0],b[1],[z for z in b[2] if z[0]!=LLAMADA]) if b[0]==h32('missionHudData') else b for b in x[2]]
    return x[0],x[1],[b for b in h if b[0]!=ANTES or b[2]]
def marca(m):
    """la del mapa: tipo 41 (mision de faccion), siempre a la vista, y sin los campos ni los modos de juego que la 360 no tiene"""
    t=m[2][0]; v=[(k,d) for k,d in t[1] if k not in NUEVOS]; j=U(dict(v)[JUEGO])
    for k,d in((TIPO,41),(JUEGO,j if j<9 else 0)): v=pone(v,k,struct.pack('<I',d))
    return m[0],m[1],[(t[0],pone(v,VISTA,b'\0'),t[2])]+m[2][1:]
MUNDO,SITIO=0xb6c65665,0x9729027c
def donde(e):
    """de que ficha es un objeto del mapa y donde esta"""
    t=next((h for h in e[2] if h[0]==SITIO),None); q=dict(t[1]) if t else {}; d=q.get(0x5a0fab0b) or next((d for d in q.values() if len(d)>=12),None)
    return U(dict(e[1]).get(PADRE,b'\0'*4)),struct.unpack_from('<3f',d) if d else (0,0,0)
def casa(viejos,nuevos):
    """(quitados, puestos): los objetos que solo estan en una de las dos versiones de una zona (el mismo, a menos de medio metro)"""
    l=collections.defaultdict(list); puestos=[]
    for e in viejos: f,p=donde(e); l[f].append((p,e))
    for e in nuevos:
        f,p=donde(e); k=next((i for i,(q,_) in enumerate(l[f]) if all(abs(a-b)<.5 for a,b in zip(p,q))),None)
        if k is None: puestos.append(e)
        else: l[f].pop(k)
    return [e for v in l.values() for _,e in v],puestos
PEATONES=0x30521B6      # ficha madre de los que hacen aparecer gente
def cuatro(a):
    """las cuatro primeras letras de un archivo comprimido (LZO), sin descomprimirlo"""
    if a[0]: return a[1:5]
    i=1
    while i<20 and not a[i]: i+=1
    return a[i+1:i+5]
def mundo(origen,C,P,sabe,diga=print):
    """{fat de la 360: {HASH16: (arbol, puestos)}} de las zonas del mapa libre a las que la copia de PC les pone algo; lo de la 360 se queda, menos lo que PC cambia por otra
    cosa en el mismo sitio. La gente no: la de PC es otra"""
    from pc_coches import lee as uno; from fat_cambia import indice
    r={}; raras=0; vistas=set(); ids=set(); ident=h32('ID'); W2='pc-origen/mapa/The Crew (Worldwide)/data_win32/'; en={}
    for o in glob.glob(origen+'/**/*.fat',recursive=True):
        if re.search('startchunk.fat|common.fat|zone_',o.replace('\\','/')):
            for h in indice(o)[1]: en.setdefault(h,o)
    def gente(x):
        k=donde(x)[0]; v=0
        while k in P and k!=PEATONES and v<9: k=U(dict(P[k][1]).get(PADRE,b'\0'*4)); v+=1
        return k==PEATONES
    for w in [w for w in FPC if 'startchunk' in w]+sorted(glob.glob(W2+'zone_*_patch*.fat'),reverse=True):
        if not os.path.exists(w[:-3]+'dat'): continue
        z0=re.search(r'startchunk|zone_[0-9_]+[0-9]',os.path.basename(w))[0].replace('_patch',''); suyo=next((o for o in glob.glob(origen+'/**/%s.fat'%z0,recursive=True)),None)
        with open(w[:-3]+'dat','rb') as g:
            I=indice(w)[1]; cual=[]
            for h,(_,esq,_t,_n,pos) in I.items(): g.seek(pos); a=g.read(24); (cuatro(a) if esq else a[:4])==b'nbCF' and cual.append(h)
        for h in cual:
            if h in vistas: continue
            b=uno(w,int(h,16))
            if not b or b[:4]!=b'nbCF': continue
            try: z=Fcb(b).raiz
            except Exception: continue
            if z[0]!=MUNDO: continue
            raras+=sin_raras(z,P,sabe)
            vistas.add(h); sc=en.get(h,suyo)
            if not sc: continue
            a=Fcb(uno(sc,int(h,16))).raiz if h in en else (z[0],z[1],[x for x in z[2] if x[0]==0x70a1ea5f])
            q,n=casa([x for x in a[2] if x[0]==ENT],[x for x in z[2] if x[0]==ENT]); n=[x for x in n if bloques(x)<=set(C) and not gente(x)]
            if not n: continue
            sitios=[donde(x)[1] for x in n]; fuera={id(x) for x in q if any(sum((i-j)**2 for i,j in zip(donde(x)[1],p))<9 for p in sitios)}
            ya={dict(x[1]).get(ident) for x in a[2]}; m=[]
            for x in n:
                d=dict(x[1]).get(ident)
                while d in ya or d in ids: d=struct.pack('<Q',(struct.unpack('<Q',d)[0]+0x100000)&(2**64-1))
                ids.add(d); m.append((x[0],pone(x[1],ident,d),x[2]))
            r.setdefault(sc,{})[h]=((a[0],a[1],[x for x in a[2] if id(x) not in fuera]+m),m)
    diga('mapa:',raras,'objetos de tipos que la 360 no tiene')
    for o,v in r.items(): diga('mapa %s: %d zonas (%d que la 360 no tiene), %d objetos'%(os.path.basename(o),len(v),sum(h not in en for h in v),sum(len(m) for _,m in v.values())))
    return r
FICHAS={0x2062:100,0x2060:500,0x205E:1000,0x106C2:5000}      # las cuatro listas de fichas de las arenas (plantilla 79363CA), con lo que vale cada una
SOLO_GRAFICO=0x23263; NODOS={}; ADORNOS={}; FIJAS={}      # la ficha vacia de CITEntitySimpleGraphic; {malla nueva: malla de PC}
def adorno(h,P):
    """la malla de una ficha de PC (rota: 16 trozos que cuelgan de su choque, y la 360 no la dibuja asi) como un objeto que solo se ve: una pieza, rigida y sin choque"""
    n=0x7e40000+(h&0xffff)
    if n in P: return n
    g=next(o for o in anda(P[h]) if o[0]==h32('CGraphicComponent')); v=int.from_bytes(dict(g[1])[h32('Resource')],'little'); q=next(o for o in g[2] if o[0]==h32('Objects'))[2]
    m='graphics\\vehicles\\wildrun\\ficha_%x.xbg'%h; ADORNOS[m]=v; NODOS[m]=U(dict(q[0][2][0][1])[h32('meshnameID')]); c=h32('BBox'); t=[struct.unpack('<8f',dict(e[2][0][1])[c]) for e in q]; t=struct.pack('<8f',*[(min if i<4 else max)(x[i] for x in t) for i in range(8)])
    e=(q[0][0],q[0][1],[(q[0][2][0][0],[(k,t if k==c else d) for k,d in q[0][2][0][1]],[])])
    P[n]=(ENT,[(h32('ID'),struct.pack('<Q',n)),(PADRE,struct.pack('<Q',SOLO_GRAFICO)),(h32('SpawnPolicy'),struct.pack('<I',6))],[(h32('Components'),[],[(g[0],[(h32('Resource'),struct.pack('<Q',N.clave(m)))],[(h32('Objects'),[],[e])])])]); return n
def fichas_de_arena(r,P):
    """en PC cada ficha es un punto de paso con un adorno (HudArchetype); la 360 no lo ensena: se pone el adorno como un objeto mas y los puntos en su numero
    (0x20000000 7Epppnnn) para que los cuente switch/app/src/retos.cpp"""
    p=lambda y:U(dict(y[1]).get(PADRE,b'\0'*8)); ident=h32('ID'); L=struct.pack('<I',h32('CMissionAtomVariableListEnt'))
    if not {0x2062,0x2060,0x205E}<={U(dict(o[1])[ident]) for o in anda(r) if dict(o[1]).get(CL)==L}: return 0
    hud=h32('HudArchetype'); e={dict(y[1]).get(ident):y for y in r[2] if y[0]==ENT}; n=0
    for o in list(anda(r)):
        d=dict(o[1])
        if d.get(CL)!=L or U(d.get(ident,b'\0'*4)) not in FICHAS: continue
        for q in anda(o):
            y=next((e[v] for _,v in q[1] if len(v)==8 and v in e),None)
            if not y: continue
            h=next((v for v in(dict(P[p(y)][1]).get(hud),) if v),None) if p(y) in P else None
            if not h or U(h) not in P: continue
            nuevo={ident:struct.pack('<2I',0x7E000000|FICHAS[U(d[ident])]//100<<12|n,0x20000000),PADRE:struct.pack('<Q',adorno(U(h),P))}
            r[2].append((ENT,[(k,nuevo.get(k,v)) for k,v in y[1]],[z for z in y[2] if z[0]==h32('WorldPosition')])); n+=1
            t=donde(y)[1]; g=dict(y[1]).get(h32('Angles')); FIJAS[tuple(round(c) for c in t)]=('graphics\\vehicles\\wildrun\\ficha_%x.xbg'%U(h),)+t+(struct.unpack_from('<3f',g) if g else (0,0,0))
    return n
def tipo(e,P):
    """ObjectType de una entidad: el suyo o el de la ficha de la que cuelga"""
    for _ in range(12):
        d=dict(e[1])
        if d.get(OBJETO): return U(d[OBJETO])
        e=P.get(U(d.get(PADRE,b'\0'*8)))
        if not e: return
def sin_raras(r,P,sabe):
    """quita las entidades de un tipo que la 360 no tiene: no se crean, y con una sola el juego da por fallida la carga de la zona y no entra en la mision a la primera"""
    q=[e for e in r[2] if e[0]==ENT and (t:=tipo(e,P)) is not None and t not in sabe]
    r[2][:]=[e for e in r[2] if not any(e is x for x in q)]; return len(q)
def monta(origen,destino,cuales,diga=print):
    import pc_monta as M, pc_coche as K, pc_guiones; from r2up import Biblio; from lzo1x import comprime
    libre='--mapa' in cuales; cuales=cuales-{'--mapa'}; otros={}; A=mapa(X); B=mapa(PC); C=clases(); L=Biblio(open(X+M.R2,'rb').read())
    g=os.path.join(origen,'555308CB00000000/data_xenon/global_db.fat'); c=os.path.join(origen,'555308CB00000002/data_xenon/common.fat')
    from pc_coches import lee as uno
    L=Biblio(uno(g,int(M.R2[:16],16))); F=L.fichas(); P=M.ficheros(PC); P.update({f:suelta(P[f],A) for f in P if any(b[0]==ANTES for b in P[f][2])}); pc_guiones.adapta(P,F,C,diga); d32,d64=M.diccionarios(L,[]); tr=M.Traduce(d32,d64); R={}; ids=set()
    sitio=Fcb(uno(g,int(T,16))).raiz; ya={U(dict(x[1]).get(h32('ID'),b'\0'*4)) for x in sitio[2]}; lista=Fcb(uno(g,LISTA)).raiz; marcas=Fcb(uno(g,int(MARCAS,16))).raiz; zonas={}
    suyas={U(dict(m[2][0][1])[QUIEN]):m for m in Fcb(open(PC+MARCAS+'.bin','rb').read()).raiz[2][0][2] if m[2] and QUIEN in dict(m[2][0][1])}; no=set()
    for i,x in B.items():
        q=zona(x)
        if cuales!={'--todas'} and nombre(x) not in cuales and q not in cuales or i in A: continue
        if i in ya: diga(nombre(x),'ya esta'); continue
        b=lee(FPC,clave_zona(q))
        if not b: diga(nombre(x),q,'sin guion'); continue
        r=sin_listas(Fcb(b).raiz); pc_guiones.llegada(r); f={('%08X'%k) for k in bloques(r) if k not in C}
        if f: diga(nombre(x),'usa bloques que la 360 no tiene:',f); continue
        fi=fichas_de_arena(r,P)
        if fi: diga(nombre(x),fi,'fichas'); tr.d64.update({N.clave(m):m for m in ADORNOS})
        ra=sin_raras(r,P,d32)
        if ra: diga(nombre(x),ra,'entidades de tipos que la 360 no tiene')
        m=suyas.get(i); pend=list(citas(x,P))+list(citas(r,P))+(list(citas(m,P)) if m else []); n=len(R)
        while pend:
            f=pend.pop()
            if f in F or f in R or f in no or f<65536: continue
            e=tr(P[f])
            if e is None: no.add(f); continue
            R[f]=e; pend+=[k for k in M.cita(e) if k in P]
        for o in anda(r):      # secuencias de camara y demas archivos que nombra el guion
            for _,d in o[1]:
                if len(d)==8 and (v:=int.from_bytes(d,'little')) in K.pc and v not in K.en360 and v not in otros:
                    y=K.saca(v)
                    if y[:4]==b'nbCF': otros[v]=escribe(con_texto(Fcb(y).raiz,C))
                    else: diga(nombre(x),'nombra un archivo sin convertir',hex(v),y[:4])
        nz='%016X'%clave_zona(q); k=max(j for j,y in enumerate(sitio[2]) if y[0]==ENT)+1
        sitio[2].insert(k,con_texto(suelta(de_faccion(x),A),C))
        if m: marcas[2][0][2].append(marca(m))
        else: diga(nombre(x),'no tiene marca en el mapa')
        y=lista[2][0][2][-1]
        if nz not in zonas: lista[2][0][2].append((y[0],[(y[1][0][0],q.encode()+b'\0')],[]))
        ids|=numeros(r)|numeros(x)|(numeros(m) if m else set())
        zonas[nz]=escribe(con_texto(r,C)); diga(nombre(x),q,'guion de %d bytes, %d fichas nuevas'%(len(b),len(R)-n))
    mapas={}
    for sc,h,(z,m) in [(sc,h,v) for sc,q in (mundo(origen,C,P,d32,diga) if libre else {}).items() for h,v in q.items()]:
        pend=[f for x in m for f in citas(x,P)]; n=len(R)
        while pend:
            f=pend.pop()
            if f in F or f in R or f in no or f<65536: continue
            e=tr(P[f])
            if e is None: no.add(f); continue
            R[f]=e; pend+=[k for k in M.cita(e) if k in P]
        mapas.setdefault(sc,{})[h]=escribe((z[0],z[1],[con_texto(x,C) if any(x is y for y in m) else x for x in z[2]]))
    if libre: diga('mapa: %d fichas, %.1f MB'%(len(R),sum(len(b) for v in mapas.values() for b in v.values())/1e6))
    diga('no traducidas:',['%X'%i for i in no]); diga('fuera:',tr.fuera.most_common(20)); diga('sin nombre:',{k:len(v) for k,v in tr.sin.items()}); decorado(tr.inventadas,otros,destino,diga)
    n={T:escribe(sitio),MARCAS:escribe(marcas),'%016X'%LISTA:escribe(lista)}
    if R: n[M.R2[:16]]=L.cambia({},[R[i] for i in sorted(R)])
    mapas={os.path.normpath(o):m for o,m in mapas.items()}; assert os.path.normpath(g) not in mapas
    for o,m in [(g,n),(c,{**zonas,**mapas.pop(os.path.normpath(c),{})})]+list(mapas.items()):
        if not m: continue
        d=os.path.join(destino,os.path.relpath(o,origen)); os.makedirs(os.path.dirname(d)+'/nuevo',exist_ok=True); t=os.path.dirname(d)+'/nuevo/'+os.path.basename(d)
        cambia(o,t,m,anade=True,comprime=comprime)
        for e in('dat','fat'): os.replace(t[:-3]+e,d[:-3]+e)      # quita el enlace duro, no escribe en el original
        os.rmdir(os.path.dirname(t))
    for f in R: ids|=numeros(P[f]) if f in P else set()      # los titulos y avisos comunes estan en las plantillas
    textos(origen,destino,ids,diga); return R,zonas
def decorado(q,otros,destino,diga=print):
    """los modelos, choques, materiales y texturas de los objetos que la 360 no tiene (arenas, rampas, puentes, carteles...), en DESTINO/decorado: van en vehicles.fat, con los de los coches"""
    import pc_coche as K
    s,av=K.convierte({**q,**ADORNOS},mundo=True); from pc_rigido import rigido,una_pieza
    for m in ADORNOS: k='%016X'%N.clave(m); s[k]=(m,una_pieza(rigido(s[k][1])[0],NODOS[m]))
    # las fichas son de un color (ITSimple, vertices sin tangente) y pasan a ITGeneric: con_tangente
    import pc_materiales as Ma; from pc_mapa import materiales; from pc_rigido import con_tangente
    lisos={k for k,(n,b) in s.items() if n.endswith('.material.bin') and Ma.plantilla(b)==Ma.GENERICO}
    for k,(n,b) in s.items():
        if n.endswith('.xbg'): s[k]=(n,con_tangente(b,{i for i,m in enumerate(materiales(b,'>')) if '%016X'%N.clave(m) in lisos}))
    d=os.path.join(destino,'decorado'); os.makedirs(d,exist_ok=True)
    for h,(n,b) in s.items(): open(os.path.join(d,h+'.bin'),'wb').write(b)
    for v,b in otros.items(): open(os.path.join(d,'%016X.bin'%v),'wb').write(b)
    # la 360 no dibuja los objetos de las fichas: ademas van como piezas fijas del mapa, que pone pc_junta.py
    open(os.path.join(d,'fichas.txt'),'w').write(''.join('%s %r %r %r %r %r %r\n'%f for f in FIJAS.values()))
    diga('decorado: %d objetos citados, %d secuencias, %d archivos, %.1f MB'%(len(q),len(otros),len(s),sum(len(b) for _,b in s.values())/1e6),collections.Counter(n.rsplit('.',2)[-2 if n.endswith('.material.bin') else -1] for n,_ in s.values())); diga('avisos:',len(av),av[:12])
def numeros(r):
    """los numeros de 32 bits de un arbol que pueden ser textos nuevos"""
    return {U(d) for o in anda(r) for _,d in o[1] if len(d)==4 and 0x934B<U(d)<0xA000}
def sin_color(i,b):
    """los avisos del Drag van en un cartel que no entiende las etiquetas de color y las ensena escritas"""
    return re.sub('<[^>]*>','',b.decode('utf-16-le')).encode('utf-16-le') if 38593<=i<=38595 or 39015<=i<=39020 else b
def textos(origen,destino,ids,diga=print):
    """los textos que usan las misiones, en todos los idiomas y en orden de numero"""
    from pc_coches import lee as uno; from pc_monta import indice; import pc_textos as Tx; from lzo1x import comprime
    n={}; cuantos=[]; o=next(os.path.join(a,'localization.fat') for a,_,f in os.walk(origen) if 'localization.fat' in f); _,I=indice(o)
    for h,(_,es,tam,g,_) in I.items():
        if (tam if es else g)<300000: continue
        b=uno(o,int(h,16))
        if b[:4]!=b'nbCF': continue
        try: ya=Tx.textos(b); a={i:v for p in('','_1') for i,v in Tx.textos(uno(W+'pc_ww/localization_patch%s.fat'%p,int(h,16))).items()}
        except (KeyError,TypeError): continue
        m={i:sin_color(i,a[i]) for i in ids if i in a and i not in ya}
        if not m: continue
        cuantos.append(len(m)); r=Fcb(b).raiz; t=r[2][0][0]; q=sorted({**ya,**m}.items()); n[h]=escribe((r[0],r[1],[(t,[(Tx.TX,v),(Tx.NU,struct.pack('<I',i))],[]) for i,v in q])); assert Tx.textos(n[h])=={**ya,**m}
    if n:
        d=os.path.join(destino,os.path.relpath(o,origen)); t=os.path.dirname(d)+'/nuevo/localization.fat'; os.makedirs(os.path.dirname(t),exist_ok=True); cambia(o,t,n,comprime=comprime)
        for e in('dat','fat'): os.replace(t[:-3]+e,d[:-3]+e)
        os.rmdir(os.path.dirname(t))
    diga('textos nuevos en %d idiomas:'%len(n),max(u for u in cuantos) if cuantos else 0)
def lista():
    A=mapa(X); C=clases(); F=fichas(Fcb(open(X+'734E9B272C67528F.bin','rb').read())); P=fichas(Fcb(open(PC+'734E9B272C67528F.bin','rb').read())); tipos=set()
    for i,x in sorted(mapa(PC).items(),key=lambda a:str(nombre(a[1]))):
        if i in A: continue
        q=zona(x)
        b=lee(FPC,clave_zona(q))
        if b: r=Fcb(b).raiz; print('%-48s %-48s %6d'%(nombre(x),q,len(b)),'bloques:',' '.join('%08X'%k for k in bloques(r) if k not in C) or 'bien','fichas:',len({i for i in list(citas(x,P))+list(citas(r,P)) if i not in F}))
if __name__=='__main__':
    if sys.argv[1:]==['--lista']: sys.argv=sys.argv[:1]; lista()
    elif len(sys.argv)>3: a=sys.argv[1:]; sys.argv=sys.argv[:1]; monta(a[0],a[1],set(a[2:]))
    else: print(__doc__)
