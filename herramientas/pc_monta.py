"""Mete en la 360 coches que solo tiene la version de PC (Wild Run): fichas, tablas y listas de piezas de global_db.
  python -X utf8 herramientas/pc_monta.py ORIGEN DESTINO marca\\coche:MODELO:KIT[+KIT...] ...     (carpetas data_xenon con global_db; numeros en hexadecimal)
Los modelos van aparte, con pc_coche.py; los que solo se conocen por su numero quedan en DESTINO/vehiculos. Un MODELO que ya tiene ficha en la 360 (p. ej. mazda\\rx7) solo recibe sus tablas."""
import sys,os,re,struct,pickle,zlib,time
sys.path.insert(0,'herramientas')
import nombres as N, pc_tablas as Tb, pc_coche as K
from pc_coches import depc
from pc_fichas import Trad,cita,ficheros,X,R2
from r2up import Biblio
from fat_cambia import cambia,indice; from lzo1x import comprime
PC='pc-origen/ext/global_db_patch/'; LISTAS=('E635C4913170C07A','988D5615B7C00CFA')     # RenderCarPartDB y PhysCarPartDB
MODELOS,MARCAS=0x786dc20,0xe237ea      # fichas con la lista de todos los modelos (BDD_CarModel_InterProject) y de todas las marcas (BDD_Brands_Arche)
# sonidos de motor que la 360 no trae -> el mas parecido que si trae
SONIDO={'sound\\vehicle_engine_il6_tvr_speed_six.fev':('sound\\vehicle_engine_il6_tvr_tuscan_r.fev',{'Engine_IL6_TVR_Speed_Six/Player':'Engine_IL6_TVR_Tuscan_R/Fullstock',
  'OPP_Engine_IL6_TVR_Speed_Six/':'OPP_Engine_IL6_TVR_Tuscan_R/','OPP_Engine_IL6_TVR_Speed_Six/Opponent':'OPP_Engine_IL6_TVR_Tuscan_R/OPP_Fullstock'})}
# coche nuevo -> modelo de la 360 del que toma los sonidos (el juego trae uno por preparacion)
SUENA_COMO={'mini\\countryman':0x6a50a22,'mercedes\\300slr':0x3756a1,'mercedes\\slr722':0x6c83abb,'ruf\\rt35':0x3756a4,'aston-martin\\vanquish':0x78ff2e1,
  'bmw\\x6m':0x786dcb3,'lotus\\exige_s':0x37569c,'lotus\\evora_gte':0x37569c,'ducati\\monster':0x003756a0}
# piezas de motor del taller con animaciones sin convertir -> las del Ruf 3400K: bloque, escape, turbo y caja
PIEZA=dict(zip((0x79038b9,0x79038bb,0x79038b8,0x79038ba,0x79037bc,0x79037be,0x79037bb,0x79037bd),(0x7842cf7,0x78daa1b,0x7842cf8,0x784455a)*2))
# iconos de nombre irregular; el ultimo no se sabe y se le da uno
ICONOS={0x9e4cbd242badd914:'ui\\textures\\cars_icons\\astonmartin_vanquish.xbt',0xe97d6b25259655c0:'ui\\textures\\cars_icons\\lotus_exiges.xbt',
  0x561756247a0f932b:'ui\\textures\\brand_logos\\logo_lotus.xbt',0xce34a419130f55c9:'ui\\textures\\cars_icons\\lotus_evora_gte.xbt'}
# de lo que solo se sabe el numero del archivo: se le inventa una ruta (el juego busca por el resumen de la ruta, vale cualquiera)
INVENTA={'Resource':'xbg','MovieFile':'bac','StickerFileName':'xbt','StickerHRFileName':'xbt','IconPath':'xbt','ParamValue':'xbt','PhysResourcePath':'hkx','ShapePathID':'xbt','BrandLogoRsc':'xbt'}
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
    def __init__(s,*a): super().__init__(*a); s.inventadas={}; s.iconos={}
    def cadena(s,n,d):
        if len(d)==8 and n in INVENTA:
            v=int.from_bytes(d,'little')
            if v not in s.d64 and v in K.pc: r='graphics\\vehicles\\wildrun\\%016x.%s'%(v,INVENTA[n]); s.inventadas[r]=v; return 0x12,r
            if v not in s.d64 and v and v+1<2**64 and n in('ShapePathID','BrandLogoRsc'): r='ui\\textures\\wildrun\\%016x.xbt'%v; s.iconos[r]=v; return 0x12,r
        r=super().cadena(n,d)
        if len(d)==4 and r and r[0] not in(0,0x12): x=forja(int.from_bytes(d,'little')); assert zlib.crc32(x.encode())==int.from_bytes(d,'little'); return 0x12,x
        return r
def sonidos360(B,F,modelo,db='juego/ext/global_db'):
    """{preparacion (CarDress): SoundConfigUID} de un modelo de la 360"""
    h,_=Tb.TABLAS['VehicleConfig']; _,_,c,f=Tb.lee(open('%s/%s.bin'%(db,h),'rb').read()); q=[x[0] for x in c].index('CarModel'); r={}
    for x in f:
        if Tb.valor(x[16*q:16*q+16])==modelo and Tb.valor(x) in F:
            a={n:v for n,t,v in B.elem(F[Tb.valor(x)])[0][1]}
            if a.get('CarDress') and a.get('SoundConfigUID'): r.setdefault(int.from_bytes(a['CarDress'],'big'),a['SoundConfigUID'])
    return r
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
    r.update(ICONOS)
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
        for a,(z,ev) in SONIDO.items():
            if v==a: e[1][i]=(n,t,z)
            elif isinstance(v,str) and v in ev: e[1][i]=(n,t,ev[v])
    for h in e[2]: suena(h)
def lista(b,ids):
    """anade ids al final de una lista de piezas (FCB: raiz con un dato, un hijo y dentro un nodo de 19 bytes por pieza)"""
    p=31; o,d,k=struct.unpack_from('<2I',b,8)+struct.unpack_from('<I',b,p+1); assert b[16]==1 and b[p]==255 and len(b)==p+10+19*k and o==k+2
    return b[:8]+struct.pack('<2I',o+len(ids),d+len(ids))+b[16:p+1]+struct.pack('<I',k+len(ids))+b[p+5:]+b''.join(b[-19:-8]+struct.pack('<Q',i) for i in ids)
def monta(origen,destino,coches,diga=print,antes=None):
    """antes(P,T): retoca lo leido de PC (fichas {id: nodo} y tablas y listas {HASH16: bytes}) antes de pasarlo. Puede devolver {numero de 64 bits: ruta}"""
    t0=time.time(); B=Biblio(open(X+R2,'rb').read()); F=B.fichas(); P=ficheros(PC); T={h:open(PC+h+'.bin','rb').read() for h in [x[0] for x in Tb.TABLAS.values()]+list(LISTAS)}; rutas=antes(P,T) if antes else {}; diga('leido %.0f s'%(time.time()-t0)); d32,d64=diccionarios(B,[c for c,_,_ in coches]); d64.update(rutas or {})
    while 1:
        tr=Traduce(d32,d64); R={}
        for c,m,kits in coches:
            if m in F: diga(c,'ya tiene ficha en la 360'); continue
            pend=[m]+kits; son=sonidos360(B,F,SUENA_COMO[c]) if c in SUENA_COMO else None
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
    if tr.sin: diga('sin nombre:',{k:len(v) for k,v in tr.sin.items()})
    v=os.path.join(destino,'vehiculos'); os.makedirs(v,exist_ok=True); x,av=K.convierte(tr.inventadas); x.update(iconos(tr,R)); [open(os.path.join(v,h+'.bin'),'wb').write(b) for h,(_,b) in x.items()]
    diga('archivos sin nombre: %d, %.1f MB'%(len(x),sum(len(b) for _,b in x.values())/1e6)); [diga('  aviso',a) for a in av]
    db='juego/ext/global_db'; nuevo={}
    if R:
        # sin estar en estas dos listas el juego no conoce ni el modelo ni la marca: el garaje dejaba la fila con el texto de otro coche
        dato=lambda e,c: next((int.from_bytes(v,'big') for n,t,v in e[1] if n==c and v),0); mod=[m for _,m,_ in coches if m in R]; otras={}
        for l,ids in((MODELOS,mod),(MARCAS,sorted({dato(R[m],'Brand') for m in mod}))):
            e=B.elem(F[l])[0]; h=next(x for x in e[2] if x[0]=='Elements')[2]; ya={dato(x,'ElementsValue') for x in h}; n=[i for i in ids if i in R and i not in ya]; h+=[('ElementsElement',[('ElementsValue',0x1c,i.to_bytes(4,'big'))],[]) for i in n]; otras[l]=e; diga('  en la lista %x: %d mas'%(l,len(n)))
        nuevo[R2[:16]]=B.cambia(otras,[R[i] for i in sorted(R)])
    mod={m for _,m,_ in coches}
    for t,(h,c) in Tb.TABLAS.items():
        b=open('%s/%s.bin'%(db,h),'rb').read(); x,n=Tb.anade(b,T[h],c,mod,lambda i:i in F or i in R)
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
        try: ya=Tx.textos(b); a=Tx.textos(lee(D+'pc_ww/localization_patch.fat',int(h,16)))
        except (KeyError,TypeError): continue
        m={i:a[i] for i in q if i in a and i not in ya}
        if m: n[h]=Tx.anade(b,m); diga('  textos',h,len(m)) if h=='8A2E9BE442300740' else None
    if n:
        t=os.path.join(destino,'X360_WW','nuevo'); os.makedirs(t,exist_ok=True); cambia(o,os.path.join(t,'localization.fat'),n,comprime=comprime)
        for f in('localization.dat','localization.fat'): os.replace(os.path.join(t,f),os.path.join(destino,'X360_WW',f))
        os.rmdir(t)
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
