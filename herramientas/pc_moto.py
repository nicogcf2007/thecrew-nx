"""Las 16 motos de Wild Run y Calling All Units (PC) montadas como coches de la 360, que no tiene fisica de dos ruedas.
Sus mallas, rigidas y ya colocadas (pc_rigido.py), van en los huecos de carroceria de un coche (el Nissan 240Z hace de plantilla), con un chasis sin
brazos ni frenos. Las ruedas van dos a dos: la izquierda con la malla corrida hasta el centro y la derecha vacia. Las usa pc_todo.py; sola, monta motos y coches sueltos:
  python -X utf8 herramientas/pc_moto.py ORIGEN DESTINO [--motos MODELO,MODELO...] [--ancho METROS] [--alto METROS] [--cg ALTURA] [--suelo CENTIMETROS] [coche:MODELO:KIT ...]     (como pc_monta.py)"""
import os,sys,struct; sys.path.insert(0,'herramientas')
import numpy as np
import pc_tablas as Tb, pc_monta as Mo, nombres as N
from pc_rigido import rigido,matriz
from fcb import h32
# modelo, kit, carenado fijo (no gira con el manillar) y lo que no se puede medir: la palanca de cambios (y,z) y la cadera
MOTOS=((0x7937fef,0x7937ef7,0),(0x7937ff0,0x7937efb,1),(0x7938586,0x79385bc,0),(0x793aa4f,0x793aa57,0),(0x793e2fe,0x793e306,1),(0x793ec06,0x793ec16,0),(0x79411e2,0x79411fb,0),(0x79422ac,0x79422c6,0),
  (0x7942447,0x7942463,1),(0x7942c5e,0x7942c79,0),(0x79437a7,0x79437c4,0),(0x7943a46,0x7943a60,1),(0x7943d39,0x7943d53,0),(0x794a4f3,0x794a50e,0),(0x794b0c1,0x794b0db,1),(0x794be8c,0x794bea8,1))
PALANCA={0x793aa4f:(.28,.10),0x793e2fe:(-.29,.22),0x794be8c:(-.29,.22),0x79411e2:(-.21,.18),0x7942447:(-.27,.22),0x7943a46:(-.27,.22),0x794a4f3:(-.15,.16),0x794b0c1:(-.25,.16)}
# la cabeza del piloto y los punos del manillar (y, z), como los deja pc_piloto.py: de ahi salen las camaras de cada moto (en PC las hace otra parte del juego)
CABEZA={0x7937fef:(.08,1.26,.372,.836),0x7937ff0:(.17,1.10,.395,.670),0x7938586:(0,1.44,.281,1.016),0x793aa4f:(-.14,1.18,.205,.808),0x793e2fe:(.17,1.16,.413,.715),0x793ec06:(-.05,1.22,.284,.911),0x79411e2:(.02,1.32,.330,.872),
  0x79422ac:(-.08,1.22,.255,.962),0x7942447:(.21,1.06,.461,.692),0x7942c5e:(-.12,1.45,.213,1.041),0x79437a7:(.05,1.16,.312,.821),0x7943a46:(.17,1.04,.453,.737),0x7943d39:(-.21,1.25,.201,.921),0x794a4f3:(-.02,1.38,.295,.929),
  0x794b0c1:(-.01,1.18,.305,.761),0x794be8c:(.17,1.16,.413,.715)}
Z_CAMARA=0x7903606
Z_MODELO,Z_KIT=0x79036a1,0x7911238; NUEVO=0x7e10000      # cada moto, 256 numeros: huecos, ruedas (+0x50), fisica (+0x60), brazos (+0x80) y piezas (+0xE0)
# las piezas, por el hueco de PC en el que van
PAPEL=[(h32('BodySlot'),h32('ArchetypeID')),(0x6930C57F,h32('ArchetypeID')),(h32('FrontFenderSlot'),h32('ArchetypeID')),(0xC92B6168,h32('ArchetypeID')),(0x6C18E473,0x2652B53C),(0xC030D41D,h32('ArchetypeID')),
  (h32('SideMirrorSlot'),h32('ArchetypeID')),(0x725E92DC,0xFAC634C2),(0x725E92DC,0x2DBF7522),(0x5F503018,h32('ArchetypeID')),(0x858782BB,h32('ArchetypeID')),(0x725E92DC,0x8C077AF9),(0x6C18E473,0x2FA13A3A)]
BASTIDOR,FARO,GUARDABARROS,PILOTO,BASCULANTE,DEPOSITO,RETROVISORES,MANILLAR,HORQUILLA,MOTOR,ASIENTO,DISCO_D,DISCO_T=range(13)
FISICA=(0x79035ed,0x79035ee,0x79035ef,0x79035f0)      # la del 240Z, de lo general a lo particular
# lo que se le pasa de la fisica de la moto en PC. Se quedan como estan los brazos, los muelles, el modelo de goma y el centro de masas: con cuatro ruedas tan juntas volcaria
COPIA={'Aero':None,'Engine':None,'Gearbox':None,'DrivingHelps':None,'SteeringHelps':None,'Differentials':None,'Brakes':('BrakePower','BrakeBalance'),'Tires':('UseTireGrip',),
  'Mass':('InertiaFactorFrontRear','InertiaFactorLeftRight','InertiaFactorVertical'),
  'CarDatas':('BumpCoef','AntiDiveValue','HelpRearDeccelForce','LowSpeedGroundTorqueRatio','LowSpeedSpeedMax','NitroTorqueOffsetSpeedMax','SteerGeomAckerman','SteerGeomMaxLock',
    'TireTorqueFactorAccel','TireTorqueFactorBrake','VehExtraBoxRadius')}
CHASIS,GOMAS=0xc6d478,0xc6c76e; CUBO=.18; ANCHO_GOMA=190.     # a cuanto del centro pone el juego los cubos con una via de 0,4 m (medido en su memoria), y ancho con el que no estira la goma
# pieza del 240Z -> {malla suya: malla de la moto}
HUECOS={0x7933489:{0x7903574:GUARDABARROS,0x7903576:FARO},0x793348d:{0x7903578:BASCULANTE,0x790357a:PILOTO},0x7933493:{0x790365b:MOTOR},
  0x7933491:{0x790357c:HORQUILLA,0x790357d:MANILLAR},0x7933497:{0x790357b:RETROVISORES},0x7933495:{0x7903577:DEPOSITO},0x793348f:{0x7903579:ASIENTO},
  0x793348b:{0x7903575:DISCO_D}}
def cambia_ids(o,m):
    """copia de un nodo FCB con otros ids"""
    r=[]
    for c,d in o[1]:
        if len(d)==8: d=m.get(int.from_bytes(d,'little'),d)
        r.append((c,d if isinstance(d,bytes) else struct.pack('<Q',d)))
    return (o[0],r,[cambia_ids(h,m) for h in o[2]])
def busca(o,n):
    if o[0]==n: yield o
    for h in o[2]: yield from busca(h,n)
GANCHOS={h32('D_HOOKSPRINGDAMPER_'+x) for x in('FL1','FL2','FR1','FR2','RL1','RL2','RR1','RR2')}
def pasa_fisica(P,destino,origen,diga=print):
    """los valores de COPIA de una ficha de fisica a otra; las listas por ruedas van dos a dos (la moto tiene dos y el coche cuatro)"""
    n=[0]
    def valores(o,d,solo):
        m=dict(d[1])
        for i,(c,v) in enumerate(o[1]):
            if c in m and len(m[c])==len(v) and c not in(CLASE,h32('Type')) and (solo is None or c in solo) and m[c]!=v: o[1][i]=(c,m[c]); n[0]+=1
    def arbol(o,d,solo):
        valores(o,d,solo); h=[x for x in o[2]]; g={}
        for x in d[2]: g.setdefault(x[0],[]).append(x)
        for t in g:
            mios=[x for x in h if x[0]==t]
            if o[0]==h32('GearboxRatios'):       # la primera es la marcha atras, que la moto no tiene, y la segunda el punto muerto
                mios+=[(t,list(mios[-1][1]),[]) for _ in range(len(g[t])-len(mios))]; o[2][:]=mios; [valores(x,y,solo) for x,y in list(zip(mios,g[t]))[2:]]; continue
            if o[0]==h32('Keys') and len(mios)>len(g[t]): del mios[len(g[t]):]; o[2][:]=mios          # la curva del motor
            for i,x in enumerate(mios):
                y=g[t][i//2] if o[0]==h32('Tires') and len(mios)==4 and len(g[t])==2 else g[t][i] if i<len(g[t]) else None
                if y: arbol(x,y,solo)
    a,b,c=(next(busca(x,h32('GlobalPhysPart'))) for x in(fundida(P,destino),fundida(P,origen),P[destino]))      # con lo que heredan
    for g,solo in COPIA.items():
        for x in a[2]:
            for y in b[2]:
                if x[0]==y[0]==h32(g): arbol(x,y,None if solo is None else {h32(q) for q in solo}); c[2][:]=[z for z in c[2] if z[0]!=x[0]]+[x]
    return n[0]
def fundida(P,i):
    """una ficha con lo que hereda de sus padres, campo a campo; en las listas, elemento a elemento por orden"""
    e=cambia_ids(P[i],{}); f=next((int.from_bytes(d,'little') for c,d in e[1] if c==h32('FatherArchetypeID')),0)
    def pon(o,d):
        m=dict(d[1]); ya={c for c,_ in o[1]}; o[1][:]=[(c,m.get(c,v)) for c,v in o[1]]+[(c,v) for c,v in d[1] if c not in ya]; k={}
        for x in d[2]:
            j=k[x[0]]=k.get(x[0],-1)+1; g=[y for y in o[2] if y[0]==x[0]]
            if j<len(g): pon(g[j],x)
            else: o[2].append(x)
    if f not in P: return e
    r=fundida(P,f); pon(r,e); return r
CLASE=h32('hid_DTCTH_ClassName')
def dato(o,campo): return next(d for c,d in o[1] if c==h32(campo))
def pone(o,**k):
    m={h32(c):d for c,d in k.items()}; o[1][:]=[(c,m.get(c,d)) for c,d in o[1]]
ruta=lambda n:'graphics\\vehicles\\wildrun\\%016x.xbg'%n
def filas(b,quita,pon):
    """tabla de PC sin las filas que diga quita(celdas) y con otras mas"""
    n,h,c,f=Tb.lee(b); k=len(c); cel=lambda x:[Tb.valor(x[16*i:16*i+16]) for i in range(k)]; f=[x for x in f if not quita(cel(x))]+pon(f,[x[0] for x in c])
    g=bytearray(b[:64+h[5]]); struct.pack_into('>I',g,16,len(f)); struct.pack_into('>I',g,24,len(f)*16*k); return bytes(g)+b''.join(f)
entero=lambda d:int.from_bytes(d,'little')
VACIO=2**64-1
class Moto:
    """lo que se saca de las fichas de una moto de PC"""
    def __init__(o,P,i,modelo,kit,fija):
        o.modelo,o.kit,o.fija=modelo,kit,fija; o.base=NUEVO+256*i; o.huecos={}; o.piezas=[VACIO]*13; o.ruedas={}
        def anda(e,q):
            for c,v in e[1]:
                if c==h32('ContainedItemsListValue') and len(v)==8 and entero(v) in P: o.huecos[q]=entero(v)
            for h in e[2]: anda(h,q if h[0] in(h32('ContainedItemsList'),h32('ContainedItemsListElement')) else h[0])
        anda(P[kit],0)
        for q,k in o.huecos.items():
            for x in busca(P[k],h32('RenderPart')):
                for c,v in x[1]:
                    if (q,c) in PAPEL and entero(v) in P: o.piezas[PAPEL.index((q,c))]=entero(v)
            w=[entero(dato(x,'WheelsArchetypeIDsValue')) for x in busca(P[k],h32('WheelsArchetypeIDsElement'))]
            if w: o.ruedas[q]=w
        o.llantas,o.gomas=o.ruedas[h32('RimStyleSlot')],o.ruedas[0x213B10A7]; f=fundida(P,kit); g=lambda c:next(entero(d) for x in[f]+list(todos(f)) for a,d in x[1] if a==h32(c)); o.puntas=g('PhysParamMin'),g('PhysParamMax'); o.fisica=entero(dato(P[o.puntas[0]],'FatherArchetypeID'))
        f=fundida(P,o.puntas[0]); fl=lambda x,c:struct.unpack('<f',dato(x,c))[0]; o.goma=[[fl(x,c) for c in('TireDimRim','TireDimWidth','TireDimDepth')] for x in busca(f,h32('TireDimValue'))]; o.goma=[ancho_real(P,o.gomas[-i],g) for i,g in enumerate(o.goma)]; o.masa=fl(next(busca(f,h32('Mass'))),'Mass'); o.radio=[(r*25.4/2+w*d/100)/1000 for r,w,d in o.goma]
        o.sitio=[sitio(P,j) if j!=VACIO else None for j in o.piezas]; d,t=o.sitio[DISCO_D][0],o.sitio[DISCO_T][0]; o.batalla=float(d[1]-t[1]); o.malla={}; o.palanca=palanca(P,o)
        # la moto se centra entre sus ruedas y se baja o sube para que los ejes queden a la altura de las del juego
        o.corre=np.array([0,-(d[1]+t[1])/2,sum(o.radio)/2-(d[2]+t[2])/2-.1935]); o.buje=(d+o.corre).round(3); q=o.sitio[HORQUILLA][1]; o.giro=2*np.arctan2(q[0],q[3])
def ancho_real(P,z,g):
    """las gomas propias (cross, Scout...) vienen hechas a su ancho y PC no las estira; la 360 estira todas segun su medida: se le dice la que no estira, con el mismo radio"""
    import pc_coche as K; from pc_trozos import tr
    b=K.saca(entero(dato(next(busca(fundida(P,z),h32('CITEntityComponentGraphicWheel'))),'Resource'))); t=next(q for q in tr(b,'<')[0] if q[0]=='BBOX'); w=2000*struct.unpack_from('<f',b,t[5]+32)[0]
    return g if w>ANCHO_GOMA*.95 else [g[0],ANCHO_GOMA,g[1]*g[2]/ANCHO_GOMA]
def todos(e):
    for h in e[2]: yield h; yield from todos(h)
def sitio(P,i):
    """donde va una pieza: lo dice su ficha o, si no, el nodo por el que se deforma"""
    f=fundida(P,i); t=next(busca(f,h32('CarRefTransform')),None); c={a for a,_ in t[1]} if t else ()
    if h32('Pos') in c and h32('Rot') in c: return np.array(struct.unpack('<3f',dato(t,'Pos')[:12]),float),struct.unpack('<4f',dato(t,'Rot'))
    for m in busca(f,h32('MeshDeform')):
        for x in(z for k in m[2] if k[0]==h32('Children') for y in k[2] for z in y[2]):
            d=dict(x[1])
            if d.get(h32('NodeName'),b'').rstrip(b'\0')==b'BFrameDeform':
                p=np.array(struct.unpack('<3f',d[h32('InvPos')][:12]) if h32('InvPos') in d else (0,0,0),float); q=struct.unpack('<4f',d[h32('InvRot')]) if h32('InvRot') in d else (0,0,0,1); return -(matriz(q).T@p),(-q[0],-q[1],-q[2],q[3])
    return np.zeros(3),(0,0,0,1)
def prepara(op,hechas,motos):
    """motos: lista que se llena con las Moto que se montan"""
    ancho=op['--ancho']; solo=op.get('--motos')
    def antes(P,T):
        rutas={}
        for i,(m,k,fija) in enumerate(MOTOS):
            if solo is None or m in solo: x=Moto(P,i,m,k,fija); motos.append(x); print('moto %x:'%m,una(P,T,x,op,hechas,rutas),'valores de fisica; ruedas a',x.buje.tolist(),'radios',[round(r,3) for r in x.radio])
        return rutas
    return antes
def una(P,T,o,op,hechas,rutas):
    ancho=op['--ancho']; NUEVO,MODELO,KIT=o.base,o.modelo,o.kit; ANCHOS=[g[1] for g in o.goma]
    def clona(z,n,m={}):
        assert n not in P,'%x'%n; P[n]=cambia_ids(P[z],{**m,z:n})
        for h in Mo.LISTAS:
            if struct.pack('<Q',z) in T[h]: T[h]+=struct.pack('<Q',n)
        return P[n]
    suyo=[NUEVO+0xe0+i if j!=VACIO else VACIO for i,j in enumerate(o.piezas)]
    nuevos={o.huecos[h32('BodySlot')]:NUEVO+0x20-1}; m={Z_MODELO:MODELO,Z_KIT:KIT,0x792ba31:o.huecos[h32('CarColorSlot')],0x79035b0:NUEVO+0x20-1,0x79035b3:VACIO,0x79035b5:VACIO,0x79035b7:VACIO}; clona(o.huecos[h32('BodySlot')],NUEVO+0x20-1,{o.piezas[BASTIDOR]:suyo[BASTIDOR]})
    for i,(z,cam) in enumerate(HUECOS.items()):
        if z not in P: continue
        n=NUEVO+i; clona(z,n,{**{a:suyo[b] for a,b in cam.items()},Z_MODELO:MODELO}); m[z]=n; nuevos[z]=n
    # ruedas: izquierda corrida y derecha vacia, cada una con su ficha y su archivo
    def rueda(z,n,cubo=CUBO):
        for i in(0,1):
            e=clona(z,n+i); g=next(busca(e,h32('CITEntityComponentGraphicWheel'))); v=entero(dato(g,'Resource')); q=(0x7e1<<52)+n+i
            x=[(-1 if j<4 else 1)*(abs(y)+ancho) for j,y in enumerate(struct.unpack('<8f',dato(g,'BBox')))]; pone(g,Resource=struct.pack('<Q',q),BBox=struct.pack('<8f',*x)); rutas[q]=ruta(q); hechas.append((v,q,dict(pos=(-cubo,0,0) if i==0 else (0,0,0),escala=1. if i==0 else 0.,rueda=True)))
        return n,n+1
    def juego(n,l):
        e=list(busca(P[n],h32('WheelsArchetypeIDsElement'))); assert len(e)==4
        for x,i in zip(e,l): pone(x,WheelsArchetypeIDsValue=struct.pack('<Q',i))
    n=llanta=NUEVO+32; z=0x79334cc; clona(z,n,{Z_MODELO:MODELO}); m[z]=n; nuevos[z]=n; juego(n,rueda(o.llantas[0],NUEVO+0x50)+rueda(o.llantas[-1],NUEVO+0x52))
    n=NUEVO+0x41; clona(GOMAS,n); m[GOMAS]=n; juego(n,rueda(o.gomas[0],NUEVO+0x54,CUBO*ANCHO_GOMA/ANCHOS[0])+rueda(o.gomas[-1],NUEVO+0x56,CUBO*ANCHO_GOMA/ANCHOS[1]))
    # chasis: los mismos brazos (de sus enganches cuelgan las ruedas), todos con una malla encogida a un punto
    n=NUEVO+0x40; e=clona(CHASIS,n); m[CHASIS]=n; r=next(busca(e,h32('RenderPart'))); k={}; q=(0x7e1<<52)+NUEVO+0x80; rutas[q]=ruta(q)
    for c,d in r[1]:
        v=entero(d)
        if len(d)==8 and v in P and v not in k:
            k[v]=i=NUEVO+0x80+len(k); assert len(k)<=96; g=next(busca(clona(v,i),h32('CITEntityComponentMechaPartDesc'))); w=entero(dato(g,'Resource')); pone(g,Resource=struct.pack('<Q',q))
            if len(k)==1: hechas.append((w,q,dict(escala=0.,rueda=True)))
    P[n]=cambia_ids(P[n],k)
    # fisica del coche con las medidas de la moto y, de la suya, lo que dice COPIA
    for i,z in enumerate(FISICA): clona(z,NUEVO+0x60+i,{y:NUEVO+0x60+j for j,y in enumerate(FISICA)}); m[z]=NUEVO+0x60+i
    valores=pasa_fisica(P,NUEVO+0x60,o.fisica)
    for i,x in zip((2,3),o.puntas): d=P[x]; e=P[NUEVO+0x60+i]; P[NUEVO+0x60+i]=(e[0],e[1],[cambia_ids(h,{}) for h in d[2]])       # las dos puntas son iguales campo por campo
    f=P[NUEVO+0x60]; un=lambda c:next(busca(f,h32(c)))
    fl=lambda x:struct.pack('<f',x)
    def cambia(o,**k):
        for c,x in k.items():
            d=dato(o,c); pone(o,**{c:fl(x) if len(d)==4 else struct.pack({1:'<B',2:'<H'}[len(d)],int(x))})
    cambia(un('Mass'),Mass=o.masa,CGOffsetHeight=op['--cg']); cambia(un('CarDatas'),DimWidth=.73,DimHeight=1.05,DimLength=o.batalla+.59); cambia(un('WheelBaseElement'),WheelBaseValue=o.batalla)
    for x in busca(f,h32('TrackWidthValue')): cambia(x,TrackWidth=ancho)
    for i,x in enumerate(busca(f,h32('TireDimValue'))): cambia(x,TireDimRim=o.goma[i//2][0],TireDimWidth=o.goma[i//2][1],TireDimDepth=o.goma[i//2][2])
    for x in busca(f,h32('SuspGeomValue')): cambia(x,SuspGeomDeportSide=.02,SuspGeomSpringDeportSide=.01,SuspGeomSpringDeportLength=.01,SuspGeomArmLen=ancho/4,SuspGeomSpringTrackWidth=ancho/2,SuspGeomCamber=0,SuspGeomToeIn=0,SteerGeomCamber=0)      # los brazos del coche no caben en una via tan estrecha
    cambia(un('FakeSuspension'),RideHeight=op['--suelo'],RideHeightRearOffset=op['--atras'])
    # piezas rigidas: sin deformacion, un solo objeto y cada una en su sitio (el de reposo que trae su ficha)
    largo=o.batalla/2+.6; mallas=o.malla
    for r,(j,i) in enumerate(zip(o.piezas,suyo)):
        if j==VACIO: continue
        e=clona(j,i); g=next(busca(e,h32('CGraphicComponent'))); v=entero(dato(g,'Resource'))
        if v==VACIO: suyo[r]=VACIO; del P[i]; [P.__setitem__(n,cambia_ids(P[n],{i:VACIO})) for n in list(nuevos.values())]; continue
        q=(0x7e1<<52)+i; rutas[q]=ruta(q); mallas[r]=(v,q); hechas.append((v,q,dict(pos=o.sitio[r][0]+o.corre+[0,0,op['--alto']],giro=o.sitio[r][1]))); pone(g,Resource=struct.pack('<Q',q))
        for t in busca(e,h32('CarRefTransform')): pone(t,Pos=bytes(16),Rot=struct.pack('<4f',0,0,0,1))
        c=next(busca(e,h32('Components'))); c[2][:]=[h for h in c[2] if h[0]!=h32('CITEntityComponentMeshDeform')]; b=next(busca(g,h32('Objects'))); del b[2][1:]
        for h in busca(e,h32('MechaDummies')): h[2].clear()
        x=next(busca(e,h32('CITEntityComponentDummyExtractor'))); x[1][:]=[(k,bytes(16) if k in GANCHOS else d) for k,d in x[1]]
        pone(next(busca(b,h32('ObjectsValue'))),BBox=struct.pack('<8f',-.65,-largo,-.25,0,.65,largo,1.7 if r==ASIENTO else 1.35,0))
    # camaras: los ojos, en los del piloto y mirando algo hacia abajo; la del capo, por encima del manillar
    y,z,py,pz=CABEZA[MODELO]; n=NUEVO+0x70; e=clona(Z_CAMARA,n); m[Z_CAMARA]=n; v=lambda *x:struct.pack('<4f',*x,0)
    e[1].extend([(h32('HoodViewPos'),v(0,py+.12,pz+.3)),(h32('BumperViewPos'),v(0,1,.75)),(h32('InteriorViewPos'),v(0,py-.55,pz+.34)),(h32('HoodPitch'),fl(-4)),(h32('InteriorPitch'),fl(-13)),(h32('CameraInteriorOffset'),bytes(16))])      # en este orden: el juego los busca seguidos y se salta los que van antes de su sitio
    d=lambda k:entero(dato(P[k],'SoundConfigUID')); m[d(Z_KIT)]=d(KIT)      # el sonido, el suyo
    P[KIT]=cambia_ids(P[Z_KIT],m)
    # el modelo, sin listas negras y con esas llantas nada mas
    q={h32(x) for x in('RimsBlackList','StickersBlackList')}; x=P[MODELO]; pack=entero(dato(x,'OfficialRimPack')); P[MODELO]=(x[0],[y for y in x[1] if y[0] not in q],[h for h in x[2] if h[0]!=h32('RimsBlackLists')])
    x=P[pack]; r=h32('Rims'); P[pack]=(x[0],x[1],[(h[0],h[1],[cambia_ids(h[2][0],{entero(h[2][0][1][0][1]):llanta})]) if h[0]==r else h for h in x[2]])
    # medidas: extremos, y borde de fuera y de dentro de las ruedas de delante y de detras (izquierda)
    a,d,t=ancho/2,ANCHOS[0]/2000,ANCHOS[1]/2000; y=o.batalla/2; pos=[(-.44,y+.315,0),(.44,-y-.315,1.05),(-a-d,y,.5),(-a+d,y,.52),(-a-t,-y,.6),(-a+t,-y,.55)]
    b=next(busca(P[suyo[BASTIDOR]],h32('CITEntityComponentMIBodyDimension'))); e=list(busca(b,h32('PhysPositionsElement'))); assert len(e)==6
    for x,y in zip(e,pos): x[1][:]=[(c,struct.pack('<4f',*y,0)) for c,_ in x[1]]
    def pieza(f,col):
        r=[]; im=col.index('ModelID' if 'ModelID' in col else 'ModelId')
        for x in f:
            y=nuevos.get(Tb.valor(x))
            if y: x=bytearray(x); struct.pack_into('>Q',x,8,y); struct.pack_into('>Q',x,16*im+8,MODELO); r.append(bytes(x))
        return r
    nada=lambda f,c:[]
    for t,im in(('Item',2),('Rim',2)): h=Tb.TABLAS[t][0]; T[h]=filas(T[h],lambda c:c[im]==MODELO,pieza)
    h=Tb.TABLAS['VehicleConfig'][0]; T[h]=filas(T[h],lambda c:c[1]==MODELO and c[0]!=KIT,nada)
    h=Tb.TABLAS['CarInteriorPattern'][0]; T[h]=filas(T[h],lambda c:c[2]==MODELO,nada)
    h=Tb.TABLAS['DressList'][0]; T[h]=filas(T[h],lambda c:c[0]==MODELO and c[1]!=0x37568e,nada)
    return valores
def vertices(d):
    """los del nivel mas fino de un modelo rigido de la 360"""
    from pc_malla import lods
    from pc_pieles import clus
    from pc_trozos import tr
    T={t[0]:t for t in tr(d,'>')[0]}; pc=struct.unpack_from('>2f',d,T['PCMP'][5]+20); G,_,_=clus(d,'>'); l=lods(d,'>')[0][0]; r=[]
    for vb,p,c,i0,vm,of in l['dib']:
        g=G[p][c]; med=g[6]>>5&1; V=np.frombuffer(d,'u1',g[5]*g[4],l['v'][0]+of).reshape(g[5],g[4])[:,:6].copy().view('>f2' if med else '>i2').astype(float); r.append(V*(1 if med else pc[1])+(0 if med else pc[0]))
    return np.concatenate(r)
def postura(o,abre):
    """sitio de las manos, los pies y la cadera del piloto, medido en las mallas ya colocadas de la moto"""
    m=vertices(abre(MANILLAR)); mx=abs(m[:,0]).max(); z=m[(abs(m[:,0])>mx-.15)&(abs(m[:,0])<mx-.03)]; z=z if len(z)>20 else m[abs(m[:,0])>mx-.2]
    s=vertices(abre(ASIENTO)); c=s[abs(s[:,0])<.06]; t=[(y,c[(c[:,1]>=y-.04)&(c[:,1]<y+.04)][:,2].max()) for y in np.arange(-.52,-.06,.04) if ((c[:,1]>=y-.04)&(c[:,1]<y+.04)).sum()>2]; y0=min(t,key=lambda x:x[1]+.05*abs(x[0]+.3))[0]
    y=y0-.08; h=min(t,key=lambda x:abs(x[0]-y))[1]
    p=o.palanca+o.corre; r=dict(cadera=(0,round(float(y),3),round(float(h)+.06,3)),puno=(round(float(min(mx-.085,.36)),3),round(float(z[:,1].mean())+.007,3),round(float(z[:,2].mean())+.011,3)),estribo=(.225,round(float(p[1])-.12,3),round(float(p[2])+.13,3)))
    return r
def palanca(P,o):
    """el eje de la palanca de cambios (o del freno), en las medidas de PC"""
    if o.modelo in PALANCA: return np.array([0,*PALANCA[o.modelo]])
    r=[]
    for x in busca(fundida(P,o.piezas[BASTIDOR]),h32('ChildrenValue')):
        if dict(x[1]).get(h32('NodeName'),b'').rstrip(b'\0') in(b'D_BGear_00',b'D_BRearBrake_00'):
            for z in busca(x,h32('ChildrenValue')):
                d=dict(z[1])
                if d.get(h32('NodeName'),b'').rstrip(b'\0')==b'BFrameDeform' and h32('InvPos') in d: q=struct.unpack('<4f',d[h32('InvRot')]) if h32('InvRot') in d else (0,0,0,1); r.append(-(matriz(q).T @ np.array(struct.unpack('<3f',d[h32('InvPos')][:12]))))
    return np.mean(r,0)*[0,1,1]
def acaba(destino,hechas,motos,diga=print):
    """las mallas, cuando monta() ya ha terminado"""
    import pc_coche as K, pc_piloto as Pi, pc_materiales as Ma, pc_texturas as Tx; from pc_rigido import une
    f=lambda n:'%s/vehiculos/%016X.bin'%(destino,N.clave(ruta(n))); abre=lambda x:open(x,'rb').read()
    x,av=K.convierte({ruta(v):v for v,_,_ in hechas}); diga('  mallas de motos: %d archivos'%len(x),av); d={v:x['%016X'%N.clave(ruta(v))][1] for v,_,_ in hechas}
    base={'%016X'%N.clave(ruta(v)) for v in d}
    for h,(_,b) in x.items():
        if h not in base: open('%s/vehiculos/%s.bin'%(destino,h),'wb').write(b)
    for v,q,k in hechas: open(f(q),'wb').write(rigido(d[v],**k)[0])
    for v in d:
        if os.path.exists(f(v)): os.remove(f(v))
    # el juego solo pone una malla en esos huecos: el disco de atras va con el basculante y el piloto (pc_piloto.py) con el asiento
    for o in motos:
        g=lambda r:f(o.malla[r][1]); p=postura(o,lambda r:abre(g(r))); p['inclina']=Pi.inclina(**p); p['cabeza']=.9*p['inclina']; diga('  piloto %x'%o.modelo,p)
        for x,y in((g(BASCULANTE),abre(g(DISCO_T))),(g(ASIENTO),Pi.pieza(**p))): z=une(abre(x),y); open(x,'wb').write(z)
        diga('    {%.3f, {0, %.3f, %.3f}, %.3f, %d},'%(o.giro,o.buje[1],o.buje[2],sum(o.radio)/2,o.fija))
    for x,y in Pi.materiales().items(): open('%s/vehiculos/%016X.bin'%(destino,N.clave(x)),'wb').write(y)
    # el cuero de los asientos es de interior: a pleno sol reflejaba el cielo entero
    BRILLO=struct.pack('<I',0xacc49935)
    for x in sorted({x for o in motos for x in K.rmtl(d[o.malla[ASIENTO][0]],'>')}):
        q='%s/vehiculos/%016X.bin'%(destino,N.clave(x)); b=open(q,'rb').read() if os.path.exists(q) else b''
        if b and Ma.plantilla(b) in(0x2fd9f000,0x870a9c99):
            t,_=Ma.lee(b[20:])
            for h in t[2]:
                if (Ma.CAMPO,BRILLO) in h[1]: h[1][:]=[(c,struct.pack('<4f',.03,30,.04,0) if len(y)==16 else y) for c,y in h[1]]
            open(q,'wb').write(b[:20]+Ma.escribe(t))
    # los espejos ensenan una imagen que el juego solo prepara con un interior de coche: sin el salen blancos, asi que van de negro brillante (con el cromo de las llantas no se dibujan)
    ESPEJO,CROMO=b'HUGUESPONCET-M-101120095583288','graphics\\_materials\\MAXIMEREA-M-2504201641951601.material.bin'
    for _,q,_ in hechas:
        b=abre(f(q))
        if ESPEJO+b'9' in b: open(f(q),'wb').write(b.replace(ESPEJO+b'9',ESPEJO+b'0'))
    b=Ma.material(K.depc(CROMO),K.tabla()); open('%s/vehiculos/%016X.bin'%(destino,N.clave('graphics\\_materials\\'+ESPEJO.decode()+'0.material.bin')),'wb').write(b)
    # el cristal del cuadro queda tumbado ante los ojos y reflejaba el cielo entero (blanco): en esas piezas, uno que casi no refleja
    CRISTAL=b'HUGUESPONCET-M-011220083933670'
    for o in motos:
        for r in(BASTIDOR,RETROVISORES,MANILLAR):
            if r in o.malla:
                q=f(o.malla[r][1]); b=abre(q)
                if CRISTAL+b'5' in b: open(q,'wb').write(b.replace(CRISTAL+b'5',CRISTAL+b'0'))
    n='graphics\\_materials\\'+CRISTAL.decode(); b=K.dex(n+'5.material.bin'); t,_=Ma.lee(b[20:])
    for h in t[2]:
        for k,v in((BRILLO,(0,1,.03,.12)),(struct.pack('<I',h32('GlassColor')),(.03,.03,.03,.4))):
            if (Ma.CAMPO,k) in h[1]: h[1][:]=[(c,struct.pack('<4f',*v) if len(y)==16 else y) for c,y in h[1]]
    open('%s/vehiculos/%016X.bin'%(destino,N.clave(n+'0.material.bin')),'wb').write(b[:20]+Ma.escribe(t))
    # la goma: su textura de sombra de PC va en el sitio de la de brillo
    for x in('tire_bike_ao','tire_bike_ao_b'):
        q='%s/vehiculos/%016X.bin'%(destino,N.clave('graphics\\vehicles\\common_meca\\wheel\\i_tire\\maps\\'+x+'.xbt'))
        if os.path.exists(q): b=Tx.goma(open(q,'rb').read()); open(q,'wb').write(b); diga('  goma mate:',x)
OPCIONES={'--ancho':.4,'--alto':0.,'--cg':5.,'--suelo':14.,'--atras':-4.}
if __name__=='__main__':
    a=sys.argv[1:]; o=dict(OPCIONES); hechas=[]; motos=[]
    for k in list(o)+['--motos']:
        if k in a: i=a.index(k); o[k]=[int(x,16) for x in a[i+1].split(',')] if k=='--motos' else float(a[i+1]); del a[i:i+2]
    c=[(x.lower(),int(m,16),[int(k,16) for k in ks.split('+')]) for x,m,ks in (y.split(':') for y in a[2:])]
    Mo.monta(a[0],a[1],c+[('nuevo\\%x'%m,m,[k]) for m,k,_ in MOTOS if m in o.get('--motos',[m])],antes=prepara(o,hechas,motos)); acaba(a[1],hechas,motos)
