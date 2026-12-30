"""Las 16 motos de Wild Run y Calling All Units (PC) montadas como coches de la 360, que no tiene fisica de dos ruedas.
Sus mallas, rigidas y ya colocadas (pc_rigido.py), van en los huecos de carroceria de un coche (el Nissan 240Z hace de plantilla), con un chasis sin
brazos ni frenos. Las ruedas van dos a dos: la izquierda con la malla corrida hasta el centro y la derecha vacia. Las usa pc_todo.py; sola, monta motos y coches sueltos:
  python -X utf8 herramientas/pc_moto.py ORIGEN DESTINO [--motos MODELO,MODELO...] [--ancho METROS] [--alto METROS] [--cg ALTURA] [--suelo CENTIMETROS] [coche:MODELO:KIT ...]     (como pc_monta.py)"""
import os,sys,struct; sys.path.insert(0,'herramientas')
import numpy as np
import pc_tablas as Tb, pc_monta as Mo, nombres as N
from pc_rigido import rigido,matriz,cuaternio
from fcb import h32
# modelo, kit, carenado fijo (no gira con el manillar) y lo que no se puede medir: la palanca de cambios (y,z) y la cadera
MOTOS=((0x7937fef,0x7937ef7,0),(0x7937ff0,0x7937efb,1),(0x7938586,0x79385bc,0),(0x793aa4f,0x793aa57,0),(0x793e2fe,0x793e306,1),(0x793ec06,0x793ec16,0),(0x79411e2,0x79411fb,0),(0x79422ac,0x79422c6,0),
  (0x7942447,0x7942463,1),(0x7942c5e,0x7942c79,0),(0x79437a7,0x79437c4,0),(0x7943a46,0x7943a60,1),(0x7943d39,0x7943d53,0),(0x794a4f3,0x794a50e,0),(0x794b0c1,0x794b0db,1),(0x794be8c,0x794bea8,1))
PALANCA={0x793aa4f:(.28,.10),0x793e2fe:(-.29,.22),0x794be8c:(-.29,.22),0x79411e2:(-.21,.18),0x7942447:(-.27,.22),0x7943a46:(-.27,.22),0x794a4f3:(-.15,.16),0x794b0c1:(-.25,.16)}
# la cabeza del piloto y los punos del manillar (y, z), como los deja pc_piloto.py: de ahi salen las camaras de cada moto (en PC las hace otra parte del juego)
CABEZA={0x7937fef:(.08,1.26,.372,.836),0x7937ff0:(.17,1.10,.395,.670),0x7938586:(0,1.44,.281,1.016),0x793aa4f:(-.14,1.18,.205,.808),0x793e2fe:(.17,1.16,.413,.715),0x793ec06:(-.05,1.22,.284,.911),0x79411e2:(.02,1.32,.330,.872),
  0x79422ac:(-.08,1.22,.255,.962),0x7942447:(.21,1.06,.461,.692),0x7942c5e:(-.12,1.45,.213,1.041),0x79437a7:(.05,1.16,.312,.821),0x7943a46:(.17,1.04,.453,.737),0x7943d39:(-.21,1.25,.201,.921),0x794a4f3:(-.02,1.38,.295,.929),
  0x794b0c1:(-.01,1.18,.305,.761),0x794be8c:(.17,1.16,.413,.715)}
Z_CAMARA=0x7903606; INTERIOR=0x79035b3; TABLERO=0x9fca3735      # el nodo del que cuelga el tablero en las mallas de PC
Z_MODELO,Z_KIT=0x79036a1,0x7911238; NUEVO=0x7e10000      # cada moto, 256 numeros: huecos, ruedas (+0x50), fisica (+0x60), brazos (+0x80) y piezas (+0xE0)
# las piezas, por el hueco de PC en el que van
PAPEL=[(h32('BodySlot'),h32('ArchetypeID')),(0x6930C57F,h32('ArchetypeID')),(h32('FrontFenderSlot'),h32('ArchetypeID')),(0xC92B6168,h32('ArchetypeID')),(0x6C18E473,0x2652B53C),(0xC030D41D,h32('ArchetypeID')),
  (h32('SideMirrorSlot'),h32('ArchetypeID')),(0x725E92DC,0xFAC634C2),(0x725E92DC,0x2DBF7522),(0x5F503018,h32('ArchetypeID')),(0x858782BB,h32('ArchetypeID')),(0x725E92DC,0x8C077AF9),(0x6C18E473,0x2FA13A3A)]
BASTIDOR,FARO,GUARDABARROS,PILOTO,BASCULANTE,DEPOSITO,RETROVISORES,MANILLAR,HORQUILLA,MOTOR,ASIENTO,DISCO_D,DISCO_T=range(13)
FISICA=(0x79035ed,0x79035ee,0x79035ef,0x79035f0)      # la del 240Z, de lo general a lo particular
# lo que se le pasa de la fisica de la moto en PC. Se quedan como estan los brazos, los muelles y el modelo de goma (el centro de masas, --cg, es el de PC: que no vuelque es cosa de manejo.cpp)
COPIA={'Aero':None,'Engine':None,'Gearbox':None,'DrivingHelps':None,'SteeringHelps':None,'Differentials':None,'Brakes':('BrakePower','BrakeBalance'),'Tires':('UseTireGrip',),
  'Mass':('InertiaFactorFrontRear','InertiaFactorLeftRight','InertiaFactorVertical'),
  'CarDatas':('BumpCoef','AntiDiveValue','HelpRearDeccelForce','LowSpeedGroundTorqueRatio','LowSpeedwheelTorqueRatio','LowSpeedSpeedMax','NitroTorqueOffsetSpeedMax','SteerGeomAckerman','SteerGeomMaxLock',
    'TireTorqueFactorAccel','TireTorqueFactorBrake','VehExtraBoxRadius')}
CHASIS,GOMAS=0xc6d478,0xc6c76e; ANCHO_GOMA=190.; BORDE=2.     # el ancho de goma con el que PC no estira las suyas, y el RimEdgeSize del 240Z
# pieza del 240Z -> {malla suya: malla de la moto}
HUECOS={0x7933489:{0x7903574:GUARDABARROS,0x7903576:FARO},0x793348d:{0x7903578:BASCULANTE,0x790357a:PILOTO},0x7933493:{0x790365b:MOTOR},
  0x7933491:{0x790357c:HORQUILLA,0x790357d:MANILLAR},0x7933497:{0x790357b:RETROVISORES},0x7933495:{0x7903577:DEPOSITO},0x793348f:{0x7903579:ASIENTO},
  0x793348b:{0x7903575:DISCO_D}}
def redonda(ancho,perfil):
    """las medidas de goma de la 360 son enteras y de 5 en 5 (124/70 lo toma por 120/70): el ancho mas parecido que, con su perfil, deja la misma altura"""
    h=ancho*perfil/100; q=ancho if ancho>=115 else ANCHO_GOMA; return min(((w,p) for w in range(120,250,5) for p in range(30,95,5)),key=lambda x:(max(abs(x[0]*x[1]/100-h)-.8,0),abs(x[0]-q),abs(x[0]*x[1]/100-h)))
def sin_estirar(goma,ancho=1.,de=None,a=None):
    """el sombreador de las ruedas de la 360 estira la goma y tambien la llanta segun la medida de la goma (WheelScales, 8277AD18): de lado, ancho/235; en el radio, del borde de la llanta
    (menos de 0,2325 m) al de la goma (0,325 m) pasa de una escala a otra. En PC la llanta no se estira. -> forma para rigido() que lo deshace; ancho: lo que la estira PC de lado;
    de, a: (borde de dentro, de fuera) en la malla y en la moto"""
    r,w,p=goma; sx,sy,sz=(r+BORDE*2/2.54)/18,(r*12.7+w*p/100)/334.35,w/235; x=np.linspace(0,.6,6001); y=x*(sx+(sy-sx)*np.clip((x-.2325)/.0925,0,1)); assert (np.diff(y)>0).all()
    def forma(v):
        q=np.hypot(v[:,1],v[:,2]); quiere=q if de is None else np.interp(q,[0,*de],[0,*a])+np.maximum(q-de[1],0); k=np.interp(quiere,y,x)/np.maximum(q,1e-6); return np.stack([v[:,0]*ancho/sz,v[:,1]*k,v[:,2]*k],1)
    return forma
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
        f=fundida(P,o.puntas[0]); fl=lambda x,c:struct.unpack('<f',dato(x,c))[0]; o.goma_pc=[[fl(x,c) for c in('TireDimRim','TireDimWidth','TireDimDepth','TireDimRimEdgeSize')] for x in busca(f,h32('TireDimValue'))]; o.goma=[(r,*redonda(w,p)) for r,w,p,_ in o.goma_pc]; o.masa=fl(next(busca(f,h32('Mass'))),'Mass'); o.radio=[(r*25.4/2+w*d/100)/1000 for r,w,d in o.goma]
        o.sitio=[sitio(P,j) if j!=VACIO else None for j in o.piezas]; d,t=o.sitio[DISCO_D][0],o.sitio[DISCO_T][0]; o.batalla=float(d[1]-t[1]); o.malla={}; o.palanca=palanca(P,o)
        # la moto se centra entre sus ruedas y se baja o sube para que los ejes queden a la altura de las del juego
        o.corre=np.array([0,-(d[1]+t[1])/2,sum(o.radio)/2-(d[2]+t[2])/2-.1935]); o.buje=(d+o.corre).round(3); o.trasero=(t+o.corre).round(3); o.pivote=(o.sitio[BASCULANTE][0]+o.corre).round(3); o.sueltas=amortiguador(P,o); q=o.sitio[HORQUILLA][1]; o.giro=2*np.arctan2(q[0],q[3])
def con_tablero(P,j):
    """si una pieza lleva tablero digital"""
    return j!=VACIO and any(entero(dict(x[1]).get(h32('DashboardArcheID'),bytes(8))) in P for x in busca(fundida(P,j),h32('CITEntityComponentDummyExtractor')))
def perfil(b):
    """radios (menor y mayor) y ancho de una malla de rueda de la 360"""
    v=vertices(b); q=np.hypot(v[:,1],v[:,2]); return float(q.min()),float(q.max()),float(np.ptp(v[:,0]))
def formas(goma,pc,llanta,cubierta):
    """las de sin_estirar() para la llanta y la goma de una rueda. goma: la medida de su ficha; pc: la de PC (aro, ancho, perfil, borde). Las gomas propias (cross, Scout...) vienen hechas a su ancho"""
    r,w,p,b=pc; a,c,k=perfil(cubierta); fuera=goma[0]*.0127+goma[1]*goma[2]/1e5; dentro=min(r*.0127+b*.01,perfil(llanta)[1]-.002)
    return sin_estirar(goma),sin_estirar(goma,w/ANCHO_GOMA if k>ANCHO_GOMA*.95e-3 else 1.,(a,c),(dentro,fuera))
# las piezas que en PC se mueven entre el bastidor y el basculante y en la 360 no tienen hueco: van con el basculante, en su sitio de reposo (la parte de arriba y la de abajo del amortiguador, el muelle y la cadena)
ARRIBA,ABAJO,MUELLE,CADENA=0x237A3F82,0x87892853,0xBBA08AE8,0x7421629A; PUNTA,ASIENTO_MUELLE=0xC4F7B568,0x95C241E0
def amortiguador(P,o):
    """-> [(malla de PC, lo que pide rigido)]"""
    S={}
    for b in o.huecos.values():
        for x in busca(P[b],h32('RenderPart')): S.update((c,entero(v)) for c,v in x[1] if c in(ARRIBA,ABAJO,MUELLE,CADENA) and entero(v) in P)
    def marcas(j):
        r={}
        for x in busca(fundida(P,j),h32('MechaDummiesValue')): m=np.array(struct.unpack('<16f',dato(x,'DummyMatrix'))).reshape(4,4); r[entero(dato(x,'DummyName'))]=m[:3,:3].T,m[3,:3]
        return r
    malla=lambda c:entero(dato(next(busca(fundida(P,S[c]),h32('CGraphicComponent'))),'Resource')); D={c:marcas(j) for c,j in S.items()}; r=[]; pon=lambda c,p,R,**k:r.append((malla(c),dict(pos=p+o.corre,giro=tuple(cuaternio(R)),**k)))
    e=next(busca(fundida(P,o.piezas[BASTIDOR]),h32('CITEntityComponentDummyExtractor')),None); arriba=dict(e[1]).get(h32('D_HOOKSPRINGDAMPER_RR1')) if e else None; base=marcas(o.piezas[BASCULANTE]).get(ASIENTO_MUELLE) if o.piezas[BASCULANTE]!=VACIO else None
    if arriba and base and {ARRIBA,ABAJO,MUELLE}<=set(S):
        alto=np.array(struct.unpack('<3f',arriba[:12])); q=matriz(o.sitio[BASCULANTE][1]); bajo=o.sitio[BASCULANTE][0]+q@base[1]; R=q@base[0]; z=alto-bajo; n=float(np.linalg.norm(z)); z/=n
        x=R[:,0]-z*(R[:,0]@z); x/=np.linalg.norm(x); R=np.stack([x,np.cross(z,x),z],1)      # el eje z de las piezas, justo de un enganche al otro
        s0,s1=abs(D[ABAJO][ASIENTO_MUELLE][1][2]),abs(D[ARRIBA][ASIENTO_MUELLE][1][2]); largo=(n-s0-s1)/abs(D[MUELLE][PUNTA][1][2])
        pon(ABAJO,bajo,R@D[ABAJO][PUNTA][0].T); pon(ARRIBA,alto,R@D[ARRIBA][PUNTA][0].T); pon(MUELLE,bajo+z*s0,R@D[MUELLE][PUNTA][0].T,forma=lambda v:v*[1,1,largo]); o.muelle=n,largo
    if CADENA in S: pon(CADENA,o.sitio[DISCO_T][0],D[CADENA][PUNTA][0].T)
    return r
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
        rutas={}; prestado=next(next(busca(fundida(P,j),h32('CITEntityComponentDummyExtractor'))) for j in Moto(P,0,*MOTOS[0]).piezas if con_tablero(P,j))
        for i,(m,k,fija) in enumerate(MOTOS):
            if solo is None or m in solo: x=Moto(P,i,m,k,fija); x.prestado=prestado; motos.append(x); print('moto %x:'%m,una(P,T,x,op,hechas,rutas),'valores de fisica; ruedas a',x.buje.tolist(),'radios',[round(r,3) for r in x.radio])
        return rutas
    return antes
def una(P,T,o,op,hechas,rutas):
    ancho=op['--ancho']; NUEVO,MODELO,KIT=o.base,o.modelo,o.kit; ANCHOS=[g[1] for g in o.goma_pc]
    def clona(z,n,m={}):
        assert n not in P,'%x'%n; P[n]=cambia_ids(P[z],{**m,z:n})
        for h in Mo.LISTAS:
            if struct.pack('<Q',z) in T[h]: T[h]+=struct.pack('<Q',n)
        return P[n]
    suyo=[NUEVO+0xe0+i if j!=VACIO else VACIO for i,j in enumerate(o.piezas)]
    nuevos={o.huecos[h32('BodySlot')]:NUEVO+0x20-1}; m={Z_MODELO:MODELO,Z_KIT:KIT,0x792ba31:o.huecos[h32('CarColorSlot')],0x79035b0:NUEVO+0x20-1,INTERIOR:VACIO,0x79035b5:VACIO,0x79035b7:VACIO}; clona(o.huecos[h32('BodySlot')],NUEVO+0x20-1,{o.piezas[BASTIDOR]:suyo[BASTIDOR]})
    for i,(z,cam) in enumerate(HUECOS.items()):
        if z not in P: continue
        n=NUEVO+i; clona(z,n,{**{a:suyo[b] for a,b in cam.items()},Z_MODELO:MODELO}); m[z]=n; nuevos[z]=n
    # ruedas: la izquierda con la malla y la derecha vacia, cada una con su ficha y su archivo. Al centro de la moto las lleva moto.cpp
    o.rodadas=[]
    def rueda(z,n):
        for i in(0,1):
            e=clona(z,n+i); g=next(busca(e,h32('CITEntityComponentGraphicWheel'))); v=entero(dato(g,'Resource')); q=(0x7e1<<52)+n+i
            x=[(-1 if j<4 else 1)*(abs(y)+ancho) for j,y in enumerate(struct.unpack('<8f',dato(g,'BBox')))]; pone(g,Resource=struct.pack('<Q',q),BBox=struct.pack('<8f',*x)); rutas[q]=ruta(q); hechas.append((v,q,dict(escala=1. if i==0 else 0.,rueda=True))); o.rodadas+=[hechas[-1]]*(i==0)
        return n,n+1
    def juego(n,l):
        e=list(busca(P[n],h32('WheelsArchetypeIDsElement'))); assert len(e)==4
        for x,i in zip(e,l): pone(x,WheelsArchetypeIDsValue=struct.pack('<Q',i))
    n=llanta=NUEVO+32; z=0x79334cc; clona(z,n,{Z_MODELO:MODELO}); m[z]=n; nuevos[z]=n; juego(n,rueda(o.llantas[0],NUEVO+0x50)+rueda(o.llantas[-1],NUEVO+0x52))
    n=NUEVO+0x41; clona(GOMAS,n); m[GOMAS]=n; juego(n,rueda(o.gomas[0],NUEVO+0x54)+rueda(o.gomas[-1],NUEVO+0x56))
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
    for i,x in enumerate(busca(f,h32('TireDimValue'))): cambia(x,TireDimRim=o.goma[i//2][0],TireDimWidth=o.goma[i//2][1],TireDimDepth=o.goma[i//2][2],TireDimRimEdgeSize=BORDE)
    for x in busca(f,h32('SuspGeomValue')): cambia(x,SuspGeomDeportSide=.02,SuspGeomSpringDeportSide=.01,SuspGeomSpringDeportLength=.01,SuspGeomArmLen=ancho/4,SuspGeomSpringTrackWidth=ancho/2,SuspGeomCamber=0,SuspGeomToeIn=0,SteerGeomCamber=0)      # los brazos del coche no caben en una via tan estrecha
    cambia(un('FakeSuspension'),RideHeight=op['--suelo'],RideHeightRearOffset=op['--atras'])
    # el tablero digital: el juego lo pone donde diga la pieza del interior, que en una moto es una malla invisible con el nodo de su sitio
    # y en esa misma pieza va el piloto (pc_piloto.malla), asi que las motos sin tablero digital tambien la llevan
    o.tablero=None; tiene=lambda j:con_tablero(P,j)
    con=[(r,j) for r,j in enumerate(o.piezas) if tiene(j)][:1]
    for r,j in con or [(BASTIDOR,o.piezas[BASTIDOR])]:
        f=fundida(P,j); x=next(busca(f,h32('CITEntityComponentDummyExtractor'))) if con else cambia_ids(o.prestado,{})      # sin tablero el juego no pone la pieza (ni al piloto): se le presta el de otra y moto.cpp lo esconde
        n,t=NUEVO+8,NUEVO+0xED; m[INTERIOR]=nuevos[INTERIOR]=n; clona(INTERIOR,n,{0x790357f:t,0x7903580:t})
        e=clona(0x790357f,t); g=next(busca(f,h32('CGraphicComponent'))); v=entero(dato(g,'Resource')); q=(0x7e1<<52)+t; pone(g,Resource=struct.pack('<Q',q)); rutas[q]=ruta(q)
        c=next(busca(e,h32('Components'))); c[2][:]=[{h32('CGraphicComponent'):g,h32('CITEntityComponentDummyExtractor'):x}.get(h[0],h) for h in c[2] if h[0]!=h32('CITEntityComponentMeshDeform')]
        x[2][:]=[(h[0],h[1],[]) if h[0] in(h32('LightFrontCodeVec'),h32('LightRearCodeVec'),h32('CarFlareDescVec')) else h for h in x[2]]
        for h in busca(e,h32('CarRefTransform')): pone(h,Pos=bytes(16),Rot=struct.pack('<4f',0,0,0,1))
        b=next(busca(e,h32('Objects'))); del b[2][1:]; pone(next(busca(b,h32('ObjectsValue'))),BBox=struct.pack('<8f',-1,-1.4,-.4,0,1,1.4,2.1,0))      # con mas objetos que mallas no se dibujaba (el piloto de la KX)
        hechas.append((v,q,dict(escala=0.,rueda=True))); o.interior=q; o.tablero=(r,q,o.sitio[r][0]+o.corre+[0,0,op['--alto']],o.sitio[r][1]) if con else None
    # piezas rigidas: sin deformacion, un solo objeto y cada una en su sitio (el de reposo que trae su ficha)
    largo=o.batalla/2+.6; mallas=o.malla
    for r,(j,i) in enumerate(zip(o.piezas,suyo)):
        if j==VACIO: continue
        e=clona(j,i); g=next(busca(e,h32('CGraphicComponent'))); v=entero(dato(g,'Resource'))
        if v==VACIO: suyo[r]=VACIO; del P[i]; [P.__setitem__(n,cambia_ids(P[n],{i:VACIO})) for n in list(nuevos.values())]; continue
        q=(0x7e1<<52)+i; rutas[q]=ruta(q); mallas[r]=(v,q); ag=relojes(e) or relojes(fundida(P,j)); hechas.append((v,q,dict(pos=o.sitio[r][0]+o.corre+[0,0,op['--alto']],giro=o.sitio[r][1],agujas={x[::-1] for x in ag}))); pone(g,Resource=struct.pack('<Q',q))
        for t in busca(e,h32('CarRefTransform')): pone(t,Pos=bytes(16),Rot=struct.pack('<4f',0,0,0,1))
        c=next(busca(e,h32('Components'))); c[2][:]=[h for h in c[2] if h[0]!=h32('CITEntityComponentMeshDeform')]; b=next(busca(g,h32('Objects'))); b[2][1:]=[x for x in b[2][1:] if any(dict(y[1]).get(h32('meshnameID')) in ag for y in busca(x,h32('ObjectsValue')))]
        for h in busca(e,h32('MechaDummies')): h[2].clear()
        x=next(busca(e,h32('CITEntityComponentDummyExtractor'))); x[1][:]=[(k,bytes(16) if k in GANCHOS else d) for k,d in x[1]]
        pone(next(busca(b,h32('ObjectsValue'))),BBox=struct.pack('<8f',-.65,-largo,-.25,0,.65,largo,1.7 if r==ASIENTO else 1.35,0))
    # camaras: los ojos, en los del piloto y mirando algo hacia abajo; la del capo, por encima del manillar
    y,z,py,pz=CABEZA[MODELO]; n=NUEVO+0x70; e=clona(Z_CAMARA,n); m[Z_CAMARA]=n; v=lambda *x:struct.pack('<4f',*x,0)
    e[1].extend([(h32('HoodViewPos'),v(0,py+.12,pz+.3)),(h32('BumperViewPos'),v(0,1,.75)),(h32('InteriorViewPos'),v(0,py-.30,pz+.21)),(h32('HoodPitch'),fl(-4)),(h32('InteriorPitch'),fl(-15)),(h32('CameraInteriorOffset'),bytes(16))])      # en este orden: el juego los busca seguidos y se salta los que van antes de su sitio
    d=lambda k,c:entero(dato(fundida(P,k),c)); m.update((d(Z_KIT,c),d(KIT,c)) for c in('SoundConfigUID','LightConfigUID')); m[d(Z_KIT,'AOProjectorConfigUID')]=0x7941981      # el sonido y el faro (de una luz), los suyos; la sombra de debajo, la de las motos
    # la luz roja de detras: sin sitio propio hereda el de un coche (3,1 m por detras) y tenia de rojo la espalda del piloto
    j=d(KIT,'LightConfigUID')
    while j in P:
        l=next(busca(P[j],h32('RearLight')),None)
        if l and l[1]:
            l[1][:]=[(k,x) for k,x in l[1] if k not in(h32('RearLightHDRValue'),h32('RearLightPos'))]; l[1][2:2]=[(h32('RearLightHDRValue'),fl(1)),(h32('RearLightPos'),struct.pack('<4f',0,-o.batalla/2-.35,.75,0))]; break
        j=next((entero(x) for k,x in P[j][1] if k==h32('FatherArchetypeID')),0)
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
def relojes(e):
    """los nodos de las agujas de una pieza: los mueve el propio juego, como en los coches (8298BDC0)"""
    return {dict(x[1]).get(0x392988EF,b'') for x in busca(e,0x032E3B95)}-{b''}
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
def coloca(b,nodo,pos,giro):
    """mueve un nodo de un modelo de la 360: pos y giro, los de la pieza en la moto"""
    from pc_trozos import tr
    b=bytearray(b); p=next(t for t in tr(bytes(b),'>')[0] if t[0]=='NODE')[5]+20; n,=struct.unpack_from('>I',b,p)
    for i in range(p+4,p+4+84*n,84):
        if struct.unpack_from('>I',b,i+80)[0]!=nodo: continue
        x,y,z,w=giro; a,c,d,e=struct.unpack_from('>4f',b,i+16); q=np.array(struct.unpack_from('>3f',b,i+32)); q=matriz(giro)@q+pos
        struct.pack_into('>7f',b,i+16,w*a+x*e+y*d-z*c,w*c-x*d+y*e+z*a,w*d+x*c-y*a+z*e,w*e-x*a-y*c-z*d,*q); return bytes(b),q.round(3).tolist()
    raise ValueError('sin tablero')
def nodos(b):
    """el nombre de la raiz de una malla de la 360 y, si lo tiene, el nodo del tablero: (nombre, sitio, giro)"""
    from pc_trozos import tr
    p=next(t for t in tr(b,'>')[0] if t[0]=='NODE')[5]+20; n,=struct.unpack_from('>I',b,p); t=None
    for i in range(p+4,p+4+84*n,84):
        if struct.unpack_from('>I',b,i+80)[0]==TABLERO: v=struct.unpack_from('>7f',b,i+16); t=(TABLERO,v[4:],v[:4])
    return struct.unpack_from('>I',b,p+84)[0],t
def dos_caras(v):
    """el parabrisas de PC solo tiene la cara de fuera y desde el asiento no se veia: se le anade la de dentro (cambia de pc_a_360.xbg)"""
    import pc_coche as K; from pc_a_360 import orden
    vidrio={i for i,x in enumerate(K.rmtl(K.saca(v))) if CRISTAL.decode() in x}
    def cambia(nivel,piel,mt,V,t,f):
        if mt not in vidrio: return [(V,t,f,mt)]
        o=[8+4*j for j,n in enumerate(orden(f)) if n in('normal','tang','binor')]; W=[]
        for x in V:
            x=bytearray(x)
            for j in o: x[j:j+3]=bytes(255-y for y in x[j:j+3])
            W.append(bytes(x))
        n=len(V); return [(list(V)+W,list(t)+[[c+n,b+n,a+n] for a,b,c in t],f,mt)]
    return cambia
CRISTAL=b'HUGUESPONCET-M-011220083933670'
def acaba(destino,hechas,motos,diga=print):
    """las mallas, cuando monta() ya ha terminado"""
    import pc_coche as K, pc_piloto as Pi, pc_materiales as Ma, pc_texturas as Tx; from pc_rigido import une
    f=lambda n:'%s/vehiculos/%016X.bin'%(destino,N.clave(ruta(n))); abre=lambda x:open(x,'rb').read()
    K.G.CAMBIOS.update((ruta(o.malla[r][0]),dos_caras(o.malla[r][0])) for o in motos for r in(FARO,BASTIDOR) if o.malla.get(r))
    K.G.ENTERAS.update(ruta(o.malla[r][0]) for o in motos for r in(FARO,RETROVISORES,MANILLAR) if o.malla.get(r))
    todas=[v for v,_,_ in hechas]+[v for o in motos for v,_ in o.sueltas]; x,av=K.convierte({ruta(v):v for v in todas}); diga('  mallas de motos: %d archivos'%len(x),av); d={v:x['%016X'%N.clave(ruta(v))][1] for v in todas}
    for o in motos:      # rodadas: llanta de delante y de detras, goma de delante y de detras
        l=[h[2] for h in o.rodadas]; b=[d[h[0]] for h in o.rodadas]
        for i in(0,1): l[i]['forma'],l[i+2]['forma']=formas(o.goma[i],o.goma_pc[i],b[i],b[i+2])
    base={'%016X'%N.clave(ruta(v)) for v in d}
    for h,(_,b) in x.items():
        if h not in base: open('%s/vehiculos/%s.bin'%(destino,h),'wb').write(b)
    for v,q,k in hechas: open(f(q),'wb').write(rigido(d[v],**k)[0])
    for o in motos:
        if o.tablero: r,q,p,g=o.tablero; b,n=coloca(abre(f(q)),TABLERO,p,g); o.tablero+=(n,); open(f(q),'wb').write(b); diga('  tablero %x: en la pieza %d, a'%(o.modelo,r),n)
    for v in d:
        if os.path.exists(f(v)): os.remove(f(v))
    # el juego solo pone una malla en esos huecos: el disco de atras va con el basculante. El piloto (pc_piloto.py), en la pieza del tablero; lo mueve piloto.cpp, que lleva la postura que sale aqui
    for o in motos:
        g=lambda r:f(o.malla[r][1]); p=postura(o,lambda r:abre(g(r))); p['inclina']=Pi.inclina(**p); p['cabeza']=.9*p['inclina']; diga('  piloto %x'%o.modelo,p)
        z=une(abre(g(BASCULANTE)),abre(g(DISCO_T)))
        for v,k in o.sueltas: z=une(z,rigido(d[v],**k)[0])
        open(g(BASCULANTE),'wb').write(z)
        b=abre(f(o.interior)); n,t=nodos(b); open(f(o.interior),'wb').write(Pi.malla(n,t or (TABLERO,(0,.3,.3),(0,0,0,1))))
        diga('    {%.3f, {0, %.3f, %.3f}, {0, %.3f, %.3f}, {0, %.3f, %.3f}, {%.3f, %.3f}, %d, %s},'%(o.giro,*o.buje[1:],*o.trasero[1:],*o.pivote[1:],*o.radio,o.fija,'%d, {%.3f, %.3f, %.3f}'%(o.tablero[0],*o.tablero[4]) if o.tablero else '-'))
    for x,y in Pi.casco_360().items(): open('%s/vehiculos/%016X.bin'%(destino,N.clave(x)),'wb').write(y)
    # los materiales de interior (el cuero de los asientos, las esferas de los relojes) a pleno sol reflejaban el cielo entero
    BRILLO=struct.pack('<I',0xacc49935); poco=struct.pack('<4f',.03,30,.04,0)
    for x in sorted({x for o in motos for v,_ in o.malla.values() for x in K.rmtl(d[v],'>')}):
        q='%s/vehiculos/%016X.bin'%(destino,N.clave(x)); b=open(q,'rb').read() if os.path.exists(q) else b''
        if b and Ma.plantilla(b) in(0x2fd9f000,0x870a9c99):
            t,_=Ma.lee(b[20:]); h=next((h for h in t[2] if (Ma.CAMPO,BRILLO) in h[1]),None)
            if h: h[1][:]=[(c,poco if len(y)==16 else y) for c,y in h[1]]
            else: t[2].append([t[2][0][0],[(Ma.CAMPO,BRILLO),(494360628,poco)],[]])
            open(q,'wb').write(b[:20]+Ma.escribe(t))
    # los espejos ensenan una imagen que el juego solo prepara con un interior de coche: sin el salen blancos, asi que van de negro brillante (con el cromo de las llantas no se dibujan)
    ESPEJO,CROMO=b'HUGUESPONCET-M-101120095583288','graphics\\_materials\\MAXIMEREA-M-2504201641951601.material.bin'
    for _,q,_ in hechas:
        b=abre(f(q))
        if ESPEJO+b'9' in b: open(f(q),'wb').write(b.replace(ESPEJO+b'9',ESPEJO+b'0'))
    b=Ma.material(K.depc(CROMO),K.tabla()); open('%s/vehiculos/%016X.bin'%(destino,N.clave('graphics\\_materials\\'+ESPEJO.decode()+'0.material.bin')),'wb').write(b)
    # el cristal del cuadro queda tumbado ante los ojos y reflejaba el cielo entero (blanco): en esas piezas, uno que casi no refleja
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
    F=lambda n:'%s/vehiculos/%016X.bin'%(destino,N.clave(n)); lee=lambda n:abre(F(n)) if os.path.exists(F(n)) else b''
    diga('  metales:',metales(lee,lambda n,b:open(F(n),'wb').write(b),[ruta(q) for _,q,_ in hechas],K.depc),'mallas')
    # la goma: su textura de sombra de PC va en el sitio de la de brillo
    for x in(y+z for y in('tire_bike_ao','tire_bike_slick_ao','tire_bike_chopper_ao','tex_tire_bike_ninja_o','tire_bike_offroad_f_s') for z in('','_b')):
        q='%s/vehiculos/%016X.bin'%(destino,N.clave('graphics\\vehicles\\common_meca\\wheel\\i_tire\\maps\\'+x+'.xbt'))
        if os.path.exists(q): b=Tx.goma(open(q,'rb').read()); open(q,'wb').write(b); diga('  goma mate:',x)
METAL=b'MAXIMEREA-M-220420153176003'; ATLAS='graphics\\vehicles\\common_maps\\all\\common_%s.xbt'; REFLEJO=(.1,64,1.,.4)
def metales(abre,guarda,mallas,depc,reflejo=REFLEJO,mezcla=.62,claro=2.2):
    """casi toda la moto va pintada con un atlas en el que los metales son negros: en PC el color se lo da la textura de reflejos (_r), que la 360 no tiene. Aqui se suman
    las dos en una textura de color propia, y el brillo sale de los reflejos. Un metal claro refleja en PC lo que tiene alrededor; pintado de ese color salia blanco a pleno sol (el escape de la
    Ninja H2 y el de la Z1000): cuanto mas claro, menos se le suma (claro), y el gris oscuro se queda igual. abre/guarda(ruta[,bytes]): los archivos ya convertidos; mallas: rutas de las de motos"""
    import pc_materiales as Ma, pc_texturas as Tx
    def capas(n):
        b=depc(ATLAS%('vehicles_exterior_'+n)); w,h,cc,s=Tx.leepc(b); r=[]
        for q in s[2:]: r.append(np.concatenate([Tx.color(q[...,8:],False),Tx.bc4(q[...,:8])[...,None]],-1) if cc=='DXT5' else np.concatenate([Tx.color(q),np.full(q.shape[:2]+(16,1),255.)],-1))
        return b,w>>2,h>>2,r
    b,w,h,c=capas('c'); _,_,_,r=capas('r'); _,_,_,m=capas('m'); n,=struct.unpack_from('<I',b,8); T1=[]; T2=[]
    for x,y,z in zip(c,r,m):
        e=(y[...,:3]/255)**2.2; k=((x[...,:3]/255)**2.2+mezcla*e/(1+claro*e.max(-1,keepdims=True))+.004)**(1/2.2); T1.append(np.concatenate([Tx.alfa(x[...,3]),Tx.tinta((k*255).clip(0,255))],-1))
        g=(y[...,:3].max(-1)/255)*(.35+.65*y[...,3]/255)*255; o=z[...,0]; T2.append(np.concatenate([Tx.alfa(np.full(g.shape,255.)),Tx.tinta(np.stack([o,g,o],-1).clip(0,255))],-1))
    for q,t in(('vehicles_motorcyc_c',T1),('vehicles_motorcyc_m',T2)):
        guarda(ATLAS%q,b'\0XBT'+struct.pack('>3I',0x0f,0x28,4)+b''.join(b[i:i+4][::-1] for i in range(16,32,4))+b[32:n]+Tx.cabecera(w,h,len(t),20,16)+Tx.mosaico(t,w,h,16))
    a='graphics\\_materials\\%s.material.bin'; v=abre(a%(METAL+b'5').decode()); t,_=Ma.lee(v[20:])
    for e in t[2]:
        d=dict(e[1]).get(Ma.CAMPO)
        if d==struct.pack('<I',0xacc49935): e[1][:]=[(k,struct.pack('<4f',*reflejo) if len(y)==16 else y) for k,y in e[1]]
        e[1][:]=[(k,y.replace(b'common_vehicles_exterior_c.xbt',b'common_vehicles_motorcyc_c.xbt').replace(b'common_vehicles_exterior_m.xbt',b'common_vehicles_motorcyc_m.xbt') if b'.xbt' in y else y) for k,y in e[1]]
    guarda(a%(METAL+b'6').decode(),v[:20]+Ma.escribe(t)); n=0
    for q in mallas:
        x=abre(q)
        if x and METAL+b'5' in x: guarda(q,x.replace(METAL+b'5',METAL+b'6')); n+=1
    return n
OPCIONES={'--ancho':.4,'--alto':0.,'--cg':20.,'--suelo':14.,'--atras':-4.}
if __name__=='__main__':
    a=sys.argv[1:]; o=dict(OPCIONES); hechas=[]; motos=[]
    for k in list(o)+['--motos']:
        if k in a: i=a.index(k); o[k]=[int(x,16) for x in a[i+1].split(',')] if k=='--motos' else float(a[i+1]); del a[i:i+2]
    c=[(x.lower(),int(m,16),[int(k,16) for k in ks.split('+')]) for x,m,ks in (y.split(':') for y in a[2:])]
    Mo.monta(a[0],a[1],c+[('nuevo\\%x'%m,m,[k]) for m,k,_ in MOTOS if m in o.get('--motos',[m])],antes=prepara(o,hechas,motos)); acaba(a[1],hechas,motos)
