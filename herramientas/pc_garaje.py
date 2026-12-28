"""Garaje, concesionario y entrega de los vehiculos de PC: lo que faltaba en los datos para que se puedan recibir, comprar y vender.
Se pasa el ultimo, despues de pc_duenos.py, sobre la base ya montada (se puede repetir: lo que ya esta no se toca):
  python pc_garaje.py ORIGEN.fat DESTINO.fat
1. Numeros de pieza: el servidor solo entrega coches cuyas piezas esten en la lista de piezas (RenderCarPartDB). Los colores
   propios que pc_duenos da a las preparaciones no estaban y la entrega de las 45 fallaba.
   Y el H1 de la policia llegaba sin interior: el suyo no tenia fila en la tabla de disenos.
2. Moneda: EconomicSettings dice, por coche y especialidad, si se paga con dinero. Sin su renglon el precio sale «ERROR».
3. Kits: las fichas de PC ofrecen especialidades (Calle, Drift, Monster...) que aqui no tienen kit con que montarse: las preparaciones y las
   motos salian en la coleccion con los cinco del coche normal, a la venta. Se quitan; y el del Camaro RS de 1969, que tampoco lo tiene.
4. Llantas: las motos y las Monster solo llevan las suyas (MustUseFullstockRims); si no, el tuneador les ofrece las 320 de coche. A ocho motos
   les faltaba ademas la lista de pegatinas que PC no les deja poner.
5. Precio: los coches de PC que en la tabla de la 360 estaban a 0 o a 1 toman el de PC."""
import os,struct,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import pc_tablas as Tb
ECONOMIA,DOLAR,NO_HAY=0x78517b4,0x78517b0,0x78517fd
SERIE=0x37568e; VESTIDOS=(0x375691,0x375693,0x375692,0x375690,0x37568f)
CAMARO=0x375699; SIN_KIT=VESTIDOS+(0x375695,0x7938315,0x7938316,0x7938317)
NUEVO=0x7e20000; FAMILIAS='MDGMDGMDGMDMMDGDGDDMDGDMMMDDDGDDDDGMDDDDGDGDM'  # las preparaciones, cada 16 (Monster, Drift, draGster); como en garaje.cpp
MOTOS=(0x7937fef,0x7937ff0,0x7938586,0x793aa4f,0x793e2fe,0x793ec06,0x79411e2,0x79422ac,0x7942447,0x7942c5e,0x79437a7,0x7943a46,0x7943d39,0x794a4f3,0x794b0c1,0x794be8c)
S1000,COLOR_S1000=0x794be8c,0x794beb7
PEGATINAS=0x79351b9; SIN_PEGATINAS=(0x7937fef,0x7937ff0,0x7938586,0x793aa4f,0x793e2fe,0x79411e2,0x7943a46,0x794be8c)
NADA=(0,2**64-1)
val=lambda f,i:struct.unpack_from('>Q',f,16*i+8)[0]
def leida(b):
    _,_,c,f=Tb.lee(b); return [x[0].lower() for x in c],f
def piezas(lista):
    k=struct.unpack_from('<I',lista,32)[0]; return [struct.unpack_from('<Q',lista,41+19*i+11)[0] for i in range(k)]
def numeros(saca,listas,pon,diga):
    tengo=set().union(*(piezas(saca(l)) for l in listas)); faltan=[]
    for t in('Item','Rim','Color','Sticker','CarInteriorPattern'):
        n=[val(f,0) for f in leida(saca(Tb.TABLAS[t][0]))[1]]; n=[i for i in n if i not in tengo and i not in NADA]; faltan+=n
        if n: diga('  %s: %d piezas sin numero'%(t,len(n)))
    diga('piezas anadidas a la lista:',len(faltan)); return {listas[0]:pon(saca(listas[0]),sorted(faltan))} if faltan else {}
def interiores(B,F,saca,pon,diga):
    """el interior de serie del kit, con su fila en la tabla de disenos de interior: sin ella el coche se entrega sin interior (el H1 de la policia)"""
    c,f=leida(saca(Tb.TABLAS['CarInteriorPattern'][0])); hay={val(x,0) for x in f}; k,h=leida(saca(Tb.TABLAS['VehicleConfig'][0])); m=k.index('carmodel'); mas=[]
    def busca(e): return next((int.from_bytes(b or b'\0','big') for n,_,b in e[1] if n=='InteriorConfigUID'),None) or next((q for q in map(busca,e[2]) if q),None)
    for x in h:
        if val(x,0)<0x7900000 or val(x,0) not in F: continue
        i=busca(B.elem(F[val(x,0)])[0])
        if i and i not in NADA and i not in hay and i in F: g=bytearray(f[-1]); [struct.pack_into('>Q',g,16*j+8,v) for j,v in((0,i),(2,val(x,m)))]; mas.append(bytes(g)); hay.add(i); diga('  %x: interior %x sin fila'%(val(x,m),i))
    n=[val(x,0) for x in f]; diga('interiores anadidos a la tabla:',len(mas),'' if n==sorted(n) else '(y estaba sin ordenar)'); return {Tb.TABLAS['CarInteriorPattern'][0]:pon(saca(Tb.TABLAS['CarInteriorPattern'][0]),mas)} if mas or n!=sorted(n) else {}  # pon deja la tabla ordenada por numero: el juego busca por mitades
def color_s1000(F,saca,diga):
    """la S1000RR no tiene color en la tabla de PC (se entregaba sin el); el suyo es el de su paquete oficial"""
    t=Tb.TABLAS['Color'][0]; b=saca(t); c,f=leida(b); m=c.index('modelid'); suyas=[val(x,0) for x in f if val(x,m)==S1000]
    if S1000 not in F or COLOR_S1000 not in F or suyas==[COLOR_S1000]: return {}
    if suyas: _,h,cc,ff=Tb.lee(b); p=64+h[5]; a=16*len(cc); o=bytearray(b); [struct.pack_into('>Q',o,p+a*k+8,COLOR_S1000) for k,x in enumerate(ff) if val(x,m)==S1000]; return {t:ordena(bytes(o))}
    g=bytearray(next(x for x in f if val(x,m)==0x794b0c1)); [struct.pack_into('>Q',g,16*j+8,v) for j,v in((0,COLOR_S1000),(m,S1000))]; diga('color de serie de la S1000RR anadido'); from pc_moto import filas
    return {t:ordena(filas(b,lambda c:False,lambda f,c:[bytes(g)]))}
def ordena(b):
    _,h,c,f=Tb.lee(b); return b[:64+h[5]]+b''.join(sorted(f,key=lambda x:val(x,0)))
def monedas(e,saca,diga):
    """e: la ficha de EconomicSettings"""
    c,f=leida(saca(Tb.TABLAS['VehicleConfig'][0])); m,v=c.index('carmodel'),c.index('cardress'); usa={}
    for x in f: usa.setdefault(val(x,m),set()).add(val(x,v))
    todos=[val(x,0) for x in leida(saca(Tb.TABLAS['Model'][0]))[1]]; n=0; num=lambda x:int.from_bytes(x or b'\0','big')
    def hijo(h):
        nonlocal n
        if h[0]!='ModelDressCurrencies': return h
        dato=lambda x:{k:num(b) for k,_,b in x[2][0][1]}; hay={(d['CarModel'],d['CarDress']) for d in map(dato,h[2])}; molde=h[2][-1]; mas=[]
        def renglon(d):
            y=molde[2][0]; return (molde[0],molde[1],[(y[0],[(k,t,d[k].to_bytes(len(b),'big')) if k in d else (k,t,b) for k,t,b in y[1]],y[2])]+molde[2][1:])
        for i in todos:
            if any((i,d) in hay for d in VESTIDOS): continue
            for d in VESTIDOS: mas.append(renglon({'CarModel':i,'CarDress':d,'Currency':DOLAR if d in usa.get(i,()) else NO_HAY}))
            n+=1
        return (h[0],h[1],h[2]+mas)
    r=(e[0],e[1],[hijo(h) for h in e[2]]); diga('coches con moneda nueva:',n); return r if n else None
CAMION=0x2316b5b       # el camion gigante, que se regala con los de PC: no tiene kit de ninguna especialidad
def ofertas(B,F,saca,diga):
    """fichas de coche sin las especialidades que no tienen kit"""
    c,f=leida(saca(Tb.TABLAS['VehicleConfig'][0])); m,v=c.index('carmodel'),c.index('cardress'); usa={}; r={}; num=lambda x:int.from_bytes(x or b'\0','big')
    for x in f: usa.setdefault(val(x,m),set()).add(val(x,v))
    def cual(h):
        for k,_,b in h[1]:
            if k in('DressesListValue','DressArcheID'): return num(b)
        return next((q for q in map(cual,h[2]) if q),None)
    for i in [val(x,0) for x in leida(saca(Tb.TABLAS['Model'][0]))[1]]:
        if i not in F or not(i>=0x7900000 or i in(CAMARO,CAMION)): continue
        e=B.elem(F[i])[0]; quita=set(); hijos=[]
        for h in e[2]:
            if h[0] in('DressesList','AvailableDressDesc'):
                q=[x for x in h[2] if cual(x) not in SIN_KIT or cual(x) in usa.get(i,())]; quita|={cual(x) for x in h[2]}-{cual(x) for x in q}; h=(h[0],h[1],q)
            hijos.append(h)
        if i==CAMION and not any(h[0]=='AvailableDressDesc' for h in hijos):       # sin la suya hereda las cinco del padre
            h=next(h for h in B.elem(F[0x7926061])[0][2] if h[0]=='AvailableDressDesc'); hijos.append((h[0],h[1],[x for x in h[2] if cual(x)==0x37568e])); quita.add(0)
        if quita: r[i]=(e[0],e[1],hijos)
    diga('coches que ofrecian especialidades sin kit:',len(r)); return r
def llantas(B,F,ya,diga):
    """las de serie, obligadas, en motos y Monster; y la lista negra de pegatinas de las motos"""
    r={}; e0=B.elem(F[0x79392d1])[0]; fija=next(y for y in e0[1] if y[0]=='MustUseFullstockRims'); negra=next((y for i in(0x793b2c6,) for y in B.elem(F[i])[0][1] if y[0]=='StickersBlackList'),None)
    for i in list(MOTOS)+[NUEVO+16*n for n,f in enumerate(FAMILIAS) if f=='M']:
        if i not in F: continue
        e=ya.get(i) or B.elem(F[i])[0]; a=[y for y in e[1] if y[0]!='MustUseFullstockRims']+[fija]; n=[y[0] for y in e[1]]
        if i in SIN_PEGATINAS and negra and 'StickersBlackList' not in n and PEGATINAS in F: a.append((negra[0],negra[1],PEGATINAS.to_bytes(len(negra[2]),'big')))
        if a!=e[1]: r[i]=(e[0],a,e[2])
    diga('motos y Monster con las llantas fijas:',len(r)); return r
def valores(B,F,saca,de_pc,diga,ya):
    """de_pc: {coche: precio de PC}; ya: fichas ya cambiadas"""
    b=saca(Tb.TABLAS['Model'][0]); _,h,c,f=Tb.lee(b); q=[x[0] for x in c].index('FullstockValue'); o=bytearray(b); p=64+h[5]; a=16*len(c); otras={}
    fichas={val(x,0):B.elem(F[val(x,0)])[0] for x in f if val(x,0) in F}; sin=[]; molde=next(y for e in fichas.values() for y in e[1] if y[0]=='FullstockBaseValue' and y[2] and len(y[2])==4)
    for k,x in enumerate(f):
        i=val(x,0); v=val(x,q); e=ya.get(i) or fichas.get(i); n=de_pc.get(i) or 0
        if v>1 or not e: continue
        if n<=1: sin.append(i); continue
        struct.pack_into('>Q',o,p+a*k+16*q+8,n); otras[i]=(e[0],[y for y in e[1] if y[0]!='FullstockBaseValue']+[(molde[0],molde[1],n.to_bytes(4,'big'))],e[2]); diga('  %x: %d -> %d'%(i,v,n))
    diga('sin precio tampoco en PC (trafico y policia, sobre todo): %d'%len(sin)); return otras,({Tb.TABLAS['Model'][0]:bytes(o)} if otras else {})
def precios_pc(modelos):
    """de la copia de PC: {coche: FullstockBaseValue}. Las preparaciones (7e2xxxx) valen lo que el coche del que salen"""
    import pc_monta as Mo; from pc_fichas import ficheros; from fcb import h32
    q=h32('FullstockBaseValue'); P=ficheros(Mo.PC); r={}
    for m in modelos:
        d=dict(P[m][1]).get(q) if m in P else None
        if d: r[m]=int.from_bytes(d,'little')
    return r
LISTAS_MAESTRAS={0x7842d9b:'fichas tecnicas',0x786dc22:'paquetes de pintura, llantas, pegatinas e interior',0x7847355:'tipos de llanta',0x784734d:'tipos de pegatina'}
def maestras(B,F,P,ya,diga):
    """lo que no esta en estas listas el juego no lo registra aunque tenga ficha: la potencia, el peso... de los coches nuevos salian con --"""
    r={}; num=lambda b:int.from_bytes(b or b'\0','big')
    def pc(e):
        for x in e[1]:
            if isinstance(x[-1],bytes) and len(x[-1]) in(4,8): yield int.from_bytes(x[-1],'little')
        for h in e[2]: yield from pc(h)
    for l,n in LISTAS_MAESTRAS.items():
        if l not in F or l not in P: continue
        e=ya.get(l) or B.elem(F[l])[0]; k=next(i for i,h in enumerate(e[2]) if h[0]=='Elements'); h=e[2][k]; hay={num(y[1][0][2]) for y in h[2] if y[1]}; m=next(y for y in h[2] if y[1]); c,t,_=m[1][0]
        mas=[v for v in dict.fromkeys(pc(P[l])) if v>0x100000 and v in F and v!=l and v not in hay and v!=num(next(y[2] for y in e[1] if y[0]=='FatherArchetypeID'))]
        diga('  %s: %d mas'%(n,len(mas)))
        if mas: r[l]=(e[0],e[1],e[2][:k]+[(h[0],h[1],h[2]+[(m[0],[(c,t,v.to_bytes(4,'big'))],[]) for v in mas])]+e[2][k+1:])
    return r
def transmision(B,F,ya,diga):
    """las motos dicen en su ficha tecnica «transmision 4», que la 360 no conoce (DESCONOCIDO): motor en el centro y traccion detras"""
    r={}
    for m in MOTOS:
        i=next((int.from_bytes(y[2],'big') for y in B.elem(F[m])[0][1] if y[0]=='CarInfos' and y[2]),0) if m in F else 0
        if i not in F or i in ya or i in r: continue
        e=B.elem(F[i])[0]; a=[(n,t,b'\x03') if n=='Drivetrain' and v==b'\x04' else (n,t,v) for n,t,v in e[1]]
        if a!=e[1]: r[i]=(e[0],a,e[2])
    diga('motos con su transmision:',len(r)); return r
HUECO=0x7e11000
def cambia_campos(e,m):
    """copia de una ficha con otros valores: {campo: valor}"""
    return (e[0],[(k,t,m.get(k,v)) for k,t,v in e[1]],[cambia_campos(h,m) for h in e[2] if h[0]!='CITEntityComponentMeshDeform'])
def taller_motos(B,F,saca,ya,diga):
    """en la sede, las motos ensenaban ademas el motor, el escape, los bujes, los discos y el vano del motor del coche del que salen (la ficha de taller 7903616). Una suya, con su
    chasis, el motor y el escape encogidos y 60 m bajo el suelo (sin piezas en esas ranuras, la sede no acaba de cargar) y un vano que pide un nodo que la malla no tiene: no se dibuja"""
    c,f=leida(saca(Tb.TABLAS['VehicleConfig'][0])); m=c.index('carmodel'); r={}; n={}; cuatro=lambda x:x.to_bytes(4,'big')
    def busca(e,k): return next((x for h in e[2] for x in [h if h[0]==k else busca(h,k)] if x),None)
    def tipo(i,k): return next(t for a,t,_ in B.elem(F[i])[0][1] if a==k)
    def ranura(c,q,i): return (c,[],[(q,[],[('ContainedItemsList',[],[('ContainedItemsListElement',[('ContainedItemsListValue',28,i)],[])])])])
    v=lambda *x:struct.pack('>3f',*x); lejos=v(0,0,-60)
    for i,x in enumerate(MOTOS):
        for kit in [val(y,0) for y in f if val(y,m)==x]:
            if kit not in F: continue
            e=ya.get(kit) or B.elem(F[kit])[0]; s=busca(e,'ChassisCoreSlot'); t=0x7e100c0+256*i; q=[k for k,y in enumerate(e[1]) if y[0]=='CarConfiguratorConfigUID']
            if t in F or not s or not q: continue
            n[t]=('Entity',[('ID',28,cuatro(t)),('FatherArchetypeID',28,cuatro(0x7903616)),('MotorScale',tipo(0x396c220,'MotorScale'),v(.01,.01,.01)),('MotorOffset',tipo(0x7903615,'MotorOffset'),lejos),('ExhaustSilencerOffset',tipo(0x7903615,'ExhaustSilencerOffset'),lejos)],
                [('Puzzle',[],[ranura('ChassisSection','ChassisCoreSlot',busca(s,'ContainedItemsListElement')[1][0][2]),ranura('CarDatasSection','BodySlot',cuatro(HUECO))])])
            a=list(e[1]); a[q[0]]=('CarConfiguratorConfigUID',28,cuatro(t)); r[kit]=(e[0],a,e[2])
    if n and HUECO not in F: n[HUECO]=cambia_campos(B.elem(F[0x7925fb0])[0],{'ID':cuatro(HUECO),'MotorCorePartsArcheIDValue':cuatro(HUECO+1)}); n[HUECO+1]=cambia_campos(B.elem(F[0x7925faf])[0],{'ID':cuatro(HUECO+1),'meshnameID':'NoSeDibuja'})
    diga('motos con su ficha de taller:',len(r)); return r,[n[k] for k in sorted(n)]
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime; from r2up import Biblio
    o,d=sys.argv[1:3]; R=Mo.R2[:16]; B=Biblio(c.lee(o,int(R,16))); F=B.fichas(); cache={}
    def saca(h):
        if h not in cache: cache[h]=c.lee(o,int(h,16))
        return cache[h]
    from pc_moto import filas
    nuevo=interiores(B,F,saca,lambda b,mas:ordena(filas(b,lambda c:False,lambda f,c:mas)),print); nuevo.update(color_s1000(F,saca,print)); cache.update(nuevo); nuevo.update(numeros(saca,list(Mo.LISTAS),Mo.lista,print)); fichas={}
    e=monedas(B.elem(F[ECONOMIA])[0],saca,print)
    if e: fichas[ECONOMIA]=e
    pc=precios_pc([val(x,0) for x in leida(saca(Tb.TABLAS['Model'][0]))[1]])
    # el 458 Speciale preparado para derrapar sale del 458 Speciale, que en la 360 no se vendia
    if 0x7e20260 not in pc and pc.get(0x7902e07,0)<=1 and 0x794c709 in F: pc[0x7e20260]=pc.get(0x794c709) or 945000
    fichas.update(ofertas(B,F,saca,print)); fichas.update(llantas(B,F,fichas,print)); f,t=valores(B,F,saca,pc,print,fichas); fichas.update(f); nuevo.update(t)
    from pc_fichas import ficheros
    fichas.update(maestras(B,F,ficheros(Mo.PC),fichas,print))
    fichas.update(transmision(B,F,fichas,print))
    g,mas=taller_motos(B,F,saca,fichas,print); fichas.update(g)
    if fichas: nuevo[R]=B.cambia(fichas,mas)
    if not nuevo: sys.exit('esta base ya estaba hecha')
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,nuevo,comprime=comprime); print('hecho ->',d)
