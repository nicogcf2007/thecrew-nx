"""Mete en la 360 coches que solo tiene la version de PC (Wild Run): fichas, tablas y listas de piezas de global_db.
  python -X utf8 herramientas/pc_monta.py ORIGEN DESTINO marca\\coche:MODELO:KIT[+KIT...] ...     (carpetas data_xenon con global_db; numeros en hexadecimal)
Los modelos van aparte, con pc_coche.py; los que solo se conocen por su numero quedan en DESTINO/vehiculos. Un MODELO que ya tiene ficha en la 360 (p. ej. mazda\\rx7) solo recibe sus tablas."""
import sys,os,re,struct,pickle,zlib,time
sys.path.insert(0,'herramientas')
import nombres as N, pc_tablas as Tb, pc_coche as K, pc_sonidos as S, choques
from pc_coches import depc
from pc_fichas import Trad,cita,ficheros,X,R2
from r2up import Biblio
from fat_cambia import cambia,indice; from lzo1x import comprime; from fcb import h32
PC='pc-origen/ext/global_db_patch_1/'; LISTAS=('E635C4913170C07A','988D5615B7C00CFA')     # RenderCarPartDB y PhysCarPartDB
MODELOS,MARCAS=0x786dc20,0xe237ea      # fichas con la lista de todos los modelos (BDD_CarModel_InterProject) y de todas las marcas (BDD_Brands_Arche)
# sonidos de motor que la 360 no trae -> el mas parecido que si trae
SONIDO_PC=True       # los de la copia de PC (pc_sonidos.py)
SONIDO={'sound\\vehicle_engine_il6_tvr_speed_six.fev':('sound\\vehicle_engine_il6_tvr_tuscan_r.fev',{'Engine_IL6_TVR_Speed_Six/Player':'Engine_IL6_TVR_Tuscan_R/Fullstock',
  'OPP_Engine_IL6_TVR_Speed_Six/':'OPP_Engine_IL6_TVR_Tuscan_R/','OPP_Engine_IL6_TVR_Speed_Six/Opponent':'OPP_Engine_IL6_TVR_Tuscan_R/OPP_Fullstock'})}
# coche nuevo -> modelo de la 360 del que toma los sonidos (el juego trae uno por preparacion), si el suyo no esta en la copia de PC o pesa mas de TOPE
# (el banco mayor de la 360 son 1,5 MB y su memoria de sonido no crece)
TOPE=int(os.environ.get('TOPE',8<<20))
TEXTOS={}      # textos propios: numero -> (texto de PC o de la 360, lo que se le anade)
PROPIOS=re.compile(r'engine|bike_common_(subbass|transmission)|exotic_common_subbass|police')      # del sonido de un coche nuevo, lo que se trae; lluvia, limpiaparabrisas y demas no
SUENA_COMO={'mini\\countryman':0x6a50a22,'mercedes\\300slr':0x3756a1,'mercedes\\slr722':0x6c83abb,'ruf\\rt35':0x3756a4,'aston-martin\\vanquish':0x78ff2e1,
  'bmw\\x6m':0x786dcb3,'lotus\\exige_s':0x37569c,'lotus\\evora_gte':0x37569c,'ducati\\monster':0x003756a0}
# piezas de motor del taller con animaciones sin convertir -> las del Ruf 3400K: bloque, escape, turbo y caja
PIEZA=dict(zip((0x79038b9,0x79038bb,0x79038b8,0x79038ba,0x79037bc,0x79037be,0x79037bb,0x79037bd),(0x7842cf7,0x78daa1b,0x7842cf8,0x784455a)*2))
# iconos de nombre irregular; el ultimo no se sabe y se le da uno
ICONOS={0x9e4cbd242badd914:'ui\\textures\\cars_icons\\astonmartin_vanquish.xbt',0xe97d6b25259655c0:'ui\\textures\\cars_icons\\lotus_exiges.xbt',
  0x561756247a0f932b:'ui\\textures\\brand_logos\\logo_lotus.xbt',0xce34a419130f55c9:'ui\\textures\\cars_icons\\lotus_evora_gte.xbt'}
# de lo que solo se sabe el numero del archivo: se le inventa una ruta (el juego busca por el resumen de la ruta, vale cualquiera)
INVENTA={'Resource':'xbg','MovieFile':'bac','StickerFileName':'xbt','StickerHRFileName':'xbt','IconPath':'xbt','ParamValue':'xbt','PhysResourcePath':'hkx','FilePathID':'hkx','ShapePathID':'xbt','BrandLogoRsc':'xbt','FlashMovieName':'bwf','ProjectorTexturePath':'xbt'}
# cambian con levas en el volante y su ficha les deja la animacion de la palanca
SONIDO_UID=zlib.crc32(b'SoundConfigUID')
CON_LEVAS={0x7926653,0x7926061,0x794ba55}; CON_LEVAS_360=(0x786feff,)      # Vanquish, X6 M y GLC 250, con todos sus kits; y de la 360, el Touareg (su AvatarDrivingConfig)
PADRE={0x794c536:0x6a50a65}      # fichas de PC mal colgadas: la de conducir del Mini de policia no hereda del Cooper S el ajuste de las manos y el volante gira solo
GEOMETRIA={0x794cc4a:0x794cc47}  # el Hot Rod de policia lleva eje rigido en la ficha minima y trapecios en la maxima: el juego mezcla las dos y las ruedas se van al centro. La maxima toma la geometria de la minima
def geometria(e,o):
    g=lambda x:next(h for h in x[2] if h[0]=='GlobalPhysPart'); s=next(h for h in g(o)[2] if h[0]=='SuspGeom')
    return e[0],e[1],[(h[0],h[1],[s if q[0]=='SuspGeom' else q for q in h[2]]) if h[0]=='GlobalPhysPart' else h for h in e[2]]
def cuelga(e,p): return e[0],[('FatherArchetypeID',t,p.to_bytes(4,'big')) if n=='FatherArchetypeID' else (n,t,v) for n,t,v in e[1]],e[2]
def levas(e):
    k=('AnimChangeGearUpPathId','AnimChangeGearDownPathId'); r='graphics\\characters\\player\\alex\\anim\\alex_drive02_shift_%sgear_r.mab'
    return e[0],[x for x in e[1] if x[0] not in k]+[(k[0],0x12,r%'r'),(k[1],0x12,r%'l')],e[2]
def forja(q,n=9):
    """un nombre cuyo crc32 es q: el juego solo compara el resumen. Letras 0x60-0x6f: cuatro bits libres cada una, y el crc32 es lineal"""
    b=bytearray(b'`'*n); r=zlib.crc32(b)^q; base=[]
    for i in range(4*n):
        c=bytearray(b); c[i//4]|=1<<i%4; v=zlib.crc32(c)^zlib.crc32(b); m=1<<i
        for w,k in base:
            if v^w<v: v^=w; m^=k
        if v: base.append((v,m))
    x=0
    for w,k in base:
        if r^w<r: r^=w; x^=k
    assert not r
    for i in range(4*n):
        if x>>i&1: b[i//4]|=1<<i%4
    return b.decode()
class Traduce(Trad):
    def __init__(s,*a): super().__init__(*a); s.inventadas={}; s.iconos={}; s.peliculas={}
    def cadena(s,n,d):
        if len(d)==8 and n in INVENTA:
            v=int.from_bytes(d,'little')
            if v not in s.d64 and v in K.pc: r='graphics\\vehicles\\wildrun\\%016x.%s'%(v,INVENTA[n]); s.inventadas[r]=v; return 0x12,r
            if v not in s.d64 and v and v+1<2**64 and n in('ShapePathID','BrandLogoRsc'): r='ui\\textures\\wildrun\\%016x.xbt'%v; s.iconos[r]=v; return 0x12,r
            if v not in s.d64 and n=='FlashMovieName' and v+1<2**64: r='ui\\it\\_3d\\dashboard\\%016x.bwf'%v; s.peliculas[r]=v; return 0x12,r      # los tableros de las motos: las trae pc_hud.py
        r=super().cadena(n,d)
        if len(d)==4 and r and r[0] not in(0,0x12) and int.from_bytes(d,'little')>=0x100000: x=forja(int.from_bytes(d,'little')); assert zlib.crc32(x.encode())==int.from_bytes(d,'little'); return 0x12,x
        return r
def sonidos360(B,F,modelo,db='juego/ext/global_db'):
    """{preparacion (CarDress): SoundConfigUID} de un modelo de la 360"""
    h,_=Tb.TABLAS['VehicleConfig']; _,_,c,f=Tb.lee(open('%s/%s.bin'%(db,h),'rb').read()); q=[x[0] for x in c].index('CarModel'); r={}
    for x in f:
        if Tb.valor(x[16*q:16*q+16])==modelo and Tb.valor(x) in F:
            a={n:v for n,t,v in B.elem(F[Tb.valor(x)])[0][1]}
            if a.get('CarDress') and a.get('SoundConfigUID'): r.setdefault(int.from_bytes(a['CarDress'],'big'),a['SoundConfigUID'])
    return r
BASE,AO=0xc00cf3,0xc00e80       # ArchePlayerVehicle y su sombra
def bases(P,F):
    """los kits de los ultimos coches de PC no dicen de que vehiculo parten (alli se da por sabido); sin eso la 360 no monta nada y se queda esperando al coche"""
    v,a,m,d,z=(h32(x) for x in('VehicleBaseUID','AOProjectorConfigUID','CarModelUID','CarDress','Puzzle')); q=lambda x,n:x.to_bytes(n,'little')
    for i,(n,l,h) in list(P.items()):
        t={k for k,_ in l}
        if i in F or not {m,d}<=t or v in t or all(x[0]!=z for x in h): continue
        l=list(l); l.insert([k for k,_ in l].index(m),(v,q(BASE,8)))
        if a not in t: l.append((a,q(AO,8)))
        P[i]=(n,l+[(h32(k),x) for k,x in(('IsAValidCar',b'\1'),('RandSeed',q(i&0xffff,4))) if h32(k) not in t],h)
NADA=2**64-1; COLOR,ACABADO=31,42    # huecos del kit: el color y como acaba (brillo). De serie, el acabado c71f44
def pintura(P,F):
    """hay kits de PC sin color puesto (alli lo elige el juego) y la 360 no los entrega: se les pone el que lleva otro kit del mismo coche o el primero que tenga"""
    v,m,c,z=(h32(x) for x in('ContainedItemsListValue','CarModelUID','ColorsValue','Puzzle')); u=lambda d:int.from_bytes(d,'little')
    def pon(e,o,n):
        """la misma ficha con los articulos de n puestos en su sitio; en o quedan los que tenia"""
        a=[]
        for k,d in e[1]:
            if k==v: o.append(u(d)); d=n.get(len(o)-1,u(d)).to_bytes(len(d),'little')
            a.append((k,d))
        return (e[0],a,[pon(h,o,n) for h in e[2]])
    def busca(e,k): return [u(d) for q,d in e[1] if q==k]+[x for h in e[2] for x in busca(h,k)]
    kits={}; ya={}
    for i,e in P.items():
        x=next((u(d) for k,d in e[1] if k==m),0)
        if x and any(h[0]==z for h in e[2]): o=[]; pon(e,o,{}); kits[i]=(x,o)
    for i,(x,o) in kits.items():
        if len(o)>COLOR and o[COLOR]!=NADA and o[COLOR] in F: ya.setdefault(x,o[COLOR])
    for i,(x,o) in kits.items():
        if i in F or len(o)<=ACABADO or o[COLOR]!=NADA: continue
        s=busca(P[x],c) if x in P else []; q=ya.get(x) or next((y for y in s if y in F),None) or next((y for y in s if y in P),None)
        if q: P[i]=pon(P[i],[],{COLOR:q,ACABADO:o[ACABADO] if o[ACABADO]!=NADA else 0xc71f44})
def interiores(P,T,kits):
    """los ultimos coches de PC (el H1 de la policia) no tienen fila en la tabla de disenos de interior y la 360 pinta la mascara de colores tal cual: se les pone una como las demas"""
    h=Tb.TABLAS['CarInteriorPattern'][0]; n,_,c,fs=Tb.lee(T[h]); u=h32('InteriorConfigUID'); ya={Tb.valor(x[:16]) for x in fs}; m=h32('CarModelUID'); nuevas=[]
    vale=next(x for x in fs if Tb.valor(x[64:80])==0x784754e)
    for k in kits:
        d=dict(P[k][1]) if k in P else {}; i,q=(int.from_bytes(d.get(x,b''),'little') for x in(u,m))
        if i and q and i not in ya: g=bytearray(vale); [struct.pack_into('>Q',g,16*j+8,v) for j,v in((0,i),(2,q),(3,0xffffffff))]; nuevas.append(bytes(g)); ya.add(i)
    if nuevas: from pc_moto import filas; T[h]=filas(T[h],lambda c:False,lambda f,c:nuevas)
    return len(nuevas)
def camaras(P,F):
    """los ajustes de camara de PC (ArcheSettingsID) son de clases que la 360 no conoce y el coche no termina de cargar: se queda con los que hereda"""
    c=h32('ArcheSettingsID')
    for i,(n,a,h) in list(P.items()):
        if i not in F and any(k==c and int.from_bytes(d,'little') not in F for k,d in a): P[i]=(n,[x for x in a if x[0]!=c or int.from_bytes(x[1],'little') in F],h)
def fev(e):
    """los proyectos de sonido que nombra una ficha"""
    for n,t,v in e[1]:
        if isinstance(v,str) and v.endswith('.fev'): yield v
    for h in e[2]: yield from fev(h)
def suyo(P,i,vis):
    """los proyectos de sonido de PC, que no estan en la 360, a los que lleva una ficha de PC"""
    if i in vis or i not in P or i<65536: return
    vis.add(i)
    def anda(o):
        for c,d in o[1]:
            if len(d)==8: yield int.from_bytes(d,'little')
        for h in o[2]: yield from anda(h)
    for x in anda(P[i]):
        if x in S.proyectos():
            if x not in K.en360: yield S.proyectos()[x][0]
        else: yield from suyo(P,x,vis)
def sin_ajenos(B,F,R,diga):
    """quita de los sonidos nuevos los sucesos de proyectos que la 360 no trae y no hacen falta; una parte que se queda vacia hereda la de los coches de la 360"""
    c={}
    def proyecto(i):
        if i in c: return c[i]
        e=R[i] if i in R else B.elem(F[i])[0] if i in F else None; a={n:v for n,t,v in e[1]} if e else {}; v=a.get('ProjectPathId')
        c[i]=v if isinstance(v,str) and v else proyecto(int.from_bytes(a.get('FatherArchetypeID') or b'','big')) if e else None; return c[i]
    q=set()
    for e in R.values():
        for s in e[2]:
            if s[0]!='Slots': continue
            for p in list(s[2]):
                for g in p[2]:
                    n=len(g[2])
                    def vale(x):
                        i=next((int.from_bytes(v,'big') for y in x[2] for a,t,v in y[1] if a=='AudioVehicleEvent' and v),0); f=proyecto(i)
                        if f and (N.clave(f) in K.en360 or PROPIOS.search(f)): return True
                        q.add(f); return False
                    g[2][:]=[x for x in g[2] if vale(x)]
                    if n and not g[2]: s[2].remove(p); break
    if q: diga('  sonidos que no se traen:',sorted(x or '?' for x in q))
def arregla(e,son):
    """sonido y piezas de motor de la 360 en lugar de los que no trae"""
    if son:
        d=next((int.from_bytes(v,'big') for n,t,v in e[1] if n=='CarDress' and v),0x37568e)
        for i,(n,t,v) in enumerate(e[1]):
            if n=='SoundConfigUID' and v: x=son.get(d,son[0x37568e]); e[1][i]=(n,{1:0x1a,2:0x1b,4:0x1c}[len(x)],x)
    def baja(h):
        for i,(n,t,v) in enumerate(h[1]):
            if n=='ContainedItemsListValue' and t==0x1c and int.from_bytes(v,'big') in PIEZA: h[1][i]=(n,t,PIEZA[int.from_bytes(v,'big')].to_bytes(4,'big'))
        for x in h[2]: baja(x)
    baja(e)
def cadenas(B,cache='herramientas/.cadenas-360.pkl'):
    """todos los textos de la biblioteca de la 360"""
    if os.path.exists(cache): return pickle.load(open(cache,'rb'))
    from r2up import leb
    c=set(n.decode('latin1') for n in B.nd); p=B.S[1]+1; b=B.b
    while p<B.S[2]: c.add(B.comp(p-B.S[1])); _,p=leb(b,p); _,p=leb(b,p)
    p=B.S[2]+1
    while p<B.S[3]:
        a,p=B.atr(p)
        if a[1] in(17,18,19,20): c.add(a[2])
    c|=set(x.decode() for x in re.findall(rb'\x12([\x20-\x7e]{2,120})\0',b[B.S[3]:]))
    for m in re.finditer(rb'\x14([\x80-\xff]{0,3}[\0-\x7f])([\x20-\x7e]{1,80})\0',b[B.S[3]:]):
        try: c.add(B.comp(leb(m[1],0)[0])+m[2].decode())
        except Exception: pass
    pickle.dump(c,open(cache,'wb')); return c
def diccionarios(B,coches):
    d={zlib.crc32(x.encode('latin1')):x for x in cadenas(B)}; r={N.clave(k):k.lower() for k in N.nombres()}; nod=set()
    for a in SONIDO: r[N.clave(a)]=a
    r.update(ICONOS); r.update({k:n for k,(n,_) in S.proyectos().items() if k not in r})
    for c in coches:
        m=c.replace('\\','').replace('_',''); r[N.clave('ui\\textures\\cars_icons\\%s.xbt'%m)]='ui\\textures\\cars_icons\\%s.xbt'%m
        for k in K.rutas(c):
            r[N.clave(k)]=k
            if k.endswith('.xbg'): nod|=set(x.decode() for x in re.findall(rb'[A-Za-z_][\x21-\x7e]{2,60}',depc(k) or b''))
    nod|={x for x in cadenas(B) if re.fullmatch(r'N_[A-Za-z_]+(T\d)?',x)}
    for x in sorted(nod):
        d.setdefault(zlib.crc32(x.encode()),x)
        for n in range(90): d.setdefault(zlib.crc32(b'%s_BodyDeform_%d'%(x.encode(),n)),'%s_BodyDeform_%d'%(x,n))
    return d,r
def suena(e):
    """cambia los sonidos de motor que no hay por el mas parecido"""
    for i,(n,t,v) in enumerate(e[1]):
        for a,(z,ev) in SONIDO.items() if not SONIDO_PC else ():
            if v==a: e[1][i]=(n,t,z)
            elif isinstance(v,str) and v in ev: e[1][i]=(n,t,ev[v])
    for h in e[2]: suena(h)
def lista(b,ids):
    """anade ids al final de una lista de piezas (FCB: raiz con un dato, un hijo y dentro un nodo de 19 bytes por pieza)"""
    p=31; o,d,k=struct.unpack_from('<2I',b,8)+struct.unpack_from('<I',b,p+1); assert b[16]==1 and b[p]==255 and len(b)==p+10+19*k and o==k+2
    return b[:8]+struct.pack('<2I',o+len(ids),d+len(ids))+b[16:p+1]+struct.pack('<I',k+len(ids))+b[p+5:]+b''.join(b[-19:-8]+struct.pack('<Q',i) for i in ids)
def monta(origen,destino,coches,diga=print,antes=None):
    """antes(P,T): retoca lo leido de PC (fichas {id: nodo} y tablas y listas {HASH16: bytes}) antes de pasarlo. Puede devolver {numero de 64 bits: ruta}"""
    t0=time.time(); B=Biblio(open(X+R2,'rb').read()); F=B.fichas(); P=ficheros(PC); camaras(P,F); bases(P,F); pintura(P,F); T={h:open(PC+h+'.bin','rb').read() for h in [x[0] for x in Tb.TABLAS.values()]+list(LISTAS)}; rutas=antes(P,T) if antes else {}; diga('interiores sin fila:',interiores(P,T,[k for _,_,l in coches for k in l])); diga('leido %.0f s'%(time.time()-t0)); d32,d64=diccionarios(B,[c for c,_,_ in coches]); d64.update(rutas or {})
    while 1:
        tr=Traduce(d32,d64); R={}
        for c,m,kits in coches:
            if m in F: diga(c,'ya tiene ficha en la 360'); continue
            pend=[m]+kits; son=sonidos360(B,F,SUENA_COMO.get(c) or int(os.environ.get('SUENA','0'),16)) if c in SUENA_COMO or 'SUENA' in os.environ else None
            if son:
                z={n for k in kits if k in P for x,d in P[k][1] if x==SONIDO_UID for n in suyo(P,int.from_bytes(d,'little'),set())}; q=max([sum(len(b) for _,b in S.archivos(n).values()) for n in z if 'engine' in n] or [0])
                if 0<q<=TOPE: son=None
                diga('%s: sonido %s, %d KB'%(c,'de la 360' if son else 'suyo',q//1024))
            for t in('Item','Rim','Color','CarInteriorPattern','VehicleConfig'):
                h,col=Tb.TABLAS[t]; _,_,cs,fs=Tb.lee(T[h]); q=[x[0] for x in cs].index(col)
                pend+=[Tb.valor(f[16*i:16*i+16]) for f in fs if Tb.valor(f[16*q:16*q+16])==m for i in range(len(cs)) if cs[i][0].lower()=='id' or t=='VehicleConfig']
            n=len(R)
            while pend:
                i=pend.pop()
                if i in F or i in R or i not in P or i<65536: continue
                e=tr(P[i]); suena(e); arregla(e,son); R[i]=e; pend+=list(cita(e))
            diga('%s: %d fichas nuevas'%(c,len(R)-n))
        # los nombres de huesos de los modelos sin nombre salen de los propios modelos: con ellos, otra vuelta
        x=set(y.decode() for r,v in tr.inventadas.items() if r.endswith('.xbg') for y in re.findall(rb'[A-Za-z_][\x21-\x7e]{2,60}',K.saca(v))); n=len(d32)
        for y in x:
            d32.setdefault(zlib.crc32(y.encode()),y)
            for k in range(90): d32.setdefault(zlib.crc32(b'%s_BodyDeform_%d'%(y.encode(),k)),'%s_BodyDeform_%d'%(y,k))
        if len(d32)==n: break
    if SONIDO_PC: sin_ajenos(B,F,R,diga)
    if tr.sin: diga('sin nombre:',{k:len(v) for k,v in tr.sin.items()})
    # SOLO_BASE: los modelos ya estan en DESTINO de otra vez
    v=os.path.join(destino,'vehiculos'); os.makedirs(v,exist_ok=True); x,av=({},[]) if 'SOLO_BASE' in os.environ else K.convierte(tr.inventadas); x.update(iconos(tr,R)); [x.update(S.archivos(n)) for n in {n for e in R.values() for n in fev(e)} if N.clave(n) not in K.en360]; [open(os.path.join(v,h+'.bin'),'wb').write(b) for h,(_,b) in x.items()]
    diga('peliculas:',sorted(tr.peliculas))
    diga('archivos sin nombre: %d, %.1f MB'%(len(x),sum(len(b) for _,b in x.values())/1e6)); [diga('  aviso',a) for a in av]
    db='juego/ext/global_db'; nuevo={}
    if R:
        con=lambda i:next((int.from_bytes(v,'big') for n,t,v in R[i][1] if n=='AvatarDrivingConfigUID' and v),0) if i in R else 0
        for i in {con(k) for k in R if any(n=='CarModelUID' and v and int.from_bytes(v,'big') in CON_LEVAS for n,t,v in R[k][1])}:
            if i in R: R[i]=levas(R[i]); diga('  con levas: %x'%i)
        for i,p in PADRE.items():
            if i in R: R[i]=cuelga(R[i],p)
        for i,o in GEOMETRIA.items():
            if i in R: R[i]=geometria(R[i],R[o])
        # sin estar en estas dos listas el juego no conoce ni el modelo ni la marca: el garaje dejaba la fila con el texto de otro coche
        dato=lambda e,c: next((int.from_bytes(v,'big') for n,t,v in e[1] if n==c and v),0); mod=[m for _,m,_ in coches if m in R]; otras={i:levas(B.elem(F[i])[0]) for i in CON_LEVAS_360}; otras.update(choques.todas(B,F,diga)); [diga('  choques: %x'%i,k) for i in R for k in [choques.ablanda(R[i])] if k!=[1,1]]
        for l,ids in((MODELOS,mod),(MARCAS,sorted({dato(R[m],'Brand') for m in mod}))):
            e=B.elem(F[l])[0]; h=next(x for x in e[2] if x[0]=='Elements')[2]; ya={dato(x,'ElementsValue') for x in h}; n=[i for i in ids if i in R and i not in ya]; h+=[('ElementsElement',[('ElementsValue',0x1c,i.to_bytes(4,'big'))],[]) for i in n]; otras[l]=e; diga('  en la lista %x: %d mas'%(l,len(n)))
        nuevo[R2[:16]]=B.cambia(otras,[R[i] for i in sorted(R)])
    mod={m for _,m,_ in coches}
    for t,(h,c) in Tb.TABLAS.items():
        b=open('%s/%s.bin'%(db,h),'rb').read(); x,n=Tb.anade(b,T[h],c,mod,lambda i:i in F or i in R)
        if t not in('Model','VehicleConfig','DressList','Rim'): x,k=Tb.anade(x,T[h],c,{NADA},lambda i:i in R); n+=k      # las piezas nuevas que valen para cualquier coche
        if t=='Model' and n: x=precios(x,{i:R[i] for i in mod if i in R})
        if n: nuevo[h]=x
        diga('  tabla',t,n)
    for h in LISTAS:
        b=open('%s/%s.bin'%(db,h),'rb').read(); a=T[h]; ids=[i for i in sorted(R) if struct.pack('<Q',i) in a]
        if ids: nuevo[h]=lista(b,ids)
        diga('  lista',h,len(ids))
    pon_textos(origen,destino,R,diga)
    t=os.path.join(destino,'nuevo-db'); os.makedirs(t,exist_ok=True)
    cambia(os.path.join(origen,'global_db.fat'),os.path.join(t,'global_db.fat'),nuevo,comprime=comprime)
    for f in('global_db.dat','global_db.fat'): os.replace(os.path.join(t,f),os.path.join(destino,f))
    os.rmdir(t); diga('%.0f s'%(time.time()-t0)); return R,nuevo
def pon_textos(origen,destino,R,diga):
    """nombres de los coches nuevos, en todos los idiomas (X360_WW/localization)"""
    from pc_coches import lee,D; import pc_textos as Tx
    q=set()
    def busca(e):
        q.update(int.from_bytes(v,'big') for n,t,v in e[1] if 'TextID' in n and t in(0x1a,0x1b,0x1c)); [busca(h) for h in e[2]]
    for e in R.values(): busca(e)
    o=os.path.join(origen,'X360_WW','localization.fat'); _,I=indice(o); n={}
    for h,(_,es,tam,g,_) in I.items():
        if (tam if es else g)<300000: continue
        b=lee(o,int(h,16))
        if b[:4]!=b'nbCF': continue
        try: ya=Tx.textos(b); a=Tx.textos(lee(D+'pc_ww/localization_patch_1.fat',int(h,16)))
        except (KeyError,TypeError): continue
        m={i:a[i] for i in q if i in a and i not in ya}; m.update({i:(ya.get(v) or a[v])[:-2]+(x+'\0').encode('utf-16le') for i,(v,x) in TEXTOS.items() if i in q})
        if m: n[h]=Tx.anade(b,m); diga('  textos',h,len(m)) if h=='8A2E9BE442300740' else None
    if n:
        t=os.path.join(destino,'X360_WW','nuevo'); os.makedirs(t,exist_ok=True); cambia(o,os.path.join(t,'localization.fat'),n,comprime=comprime)
        for f in('localization.dat','localization.fat'): os.replace(os.path.join(t,f),os.path.join(destino,'X360_WW',f))
        os.rmdir(t)
def nombres_pc(h='8A2E9BE442300740'):
    """{numero: texto} de PC en un idioma (ingles)"""
    from pc_coches import lee,D; import pc_textos as Tx
    return {i:x.decode('utf-16le')[:-1] for i,x in Tx.textos(lee(D+'pc_ww/localization_patch_1.fat',int(h,16))).items()}
def iconos(tr,R):
    """iconos de coche y marcas que la 360 no trae (gui_patch de PC, si esta)"""
    q=dict(tr.iconos); r={}
    def baja(e):
        for n,t,v in e[1]:
            if isinstance(v,str) and v.startswith('ui\\textures\\') and v not in q: q[v]=next((k for k,w in ICONOS.items() if w==v),N.clave(v))
        for h in e[2]: baja(h)
    for e in R.values(): baja(e)
    ya=set(indice('juego/disco2/data_xenon/gui.fat')[1])
    for v,h in q.items():
        a=next((a for a in(K.lee(K.D+f+'.fat',h) for f in('gui_patch_1','gui_patch') if os.path.exists(K.D+f+'.dat')) if a),None)
        if a and '%016X'%N.clave(v) not in ya: r['%016X'%N.clave(v)]=(v,K.T.xbt(a,0))
    return r
def precios(b,R):
    """la columna FullstockValue no esta en la tabla de PC: sale de la ficha del modelo"""
    n,h,c,f=Tb.lee(b); q=[x[0] for x in c].index('FullstockValue'); o=bytearray(b); p=64+h[5]; a=16*len(c)
    for k,x in enumerate(f):
        e=R.get(Tb.valor(x))
        if e: v={y[0]:y[2] for y in e[1]}.get('FullstockBaseValue'); struct.pack_into('>Q',o,p+a*k+16*q+8,int.from_bytes(v or b'\0','big'))
    return bytes(o)
if __name__=='__main__':
    c=[(a.lower(),int(m,16),[int(k,16) for k in ks.split('+')]) for a,m,ks in (x.split(':') for x in sys.argv[3:])]; monta(sys.argv[1],sys.argv[2],c)
