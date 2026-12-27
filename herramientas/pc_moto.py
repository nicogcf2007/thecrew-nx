"""Moto de prueba: la Ducati Monster de Wild Run (PC) montada como un coche de la 360, que no tiene fisica de dos ruedas.
Sus mallas, rigidas y ya colocadas (pc_rigido.py), van en los huecos de carroceria de un coche (el Nissan 240Z hace de plantilla), con un chasis sin
brazos ni frenos. Las ruedas van dos a dos: la izquierda con la malla corrida hasta el centro y la derecha vacia.
  python -X utf8 herramientas/pc_moto.py ORIGEN DESTINO [--ancho METROS] [--alto METROS] [--masa KILOS] [--cg ALTURA] [--suelo CENTIMETROS] [coche:MODELO:KIT ...]     (como pc_monta.py)"""
import os,sys,struct; sys.path.insert(0,'herramientas')
import pc_tablas as Tb, pc_monta as Mo, nombres as N
from pc_rigido import rigido
from fcb import h32
MODELO,KIT=0x7937fef,0x7937ef7; Z_MODELO,Z_KIT=0x79036a1,0x7911238; NUEVO=0x7e10000
BASTIDOR,FARO,GUARDABARROS,PILOTO,BASCULANTE,DEPOSITO,RETROVISORES,MANILLAR,HORQUILLA,MOTOR,ASIENTO,DISCO_D,DISCO_T=(0x793794d,0x7937948,0x7937941,0x7937944,0x7937947,
  0x793793d,0x7937946,0x7937942,0x793793f,0x793793e,0x7937945,0x7937940,0x7937943)
FISICA=(0x79035ed,0x79035ee,0x79035ef,0x79035f0)      # la del 240Z, de lo general a lo particular
LLANTA_D,LLANTA_T,GOMA=0x79382fb,0x79382fc,0x793848a; CHASIS,GOMAS=0xc6d478,0xc6c76e; CUBO=.18      # a cuanto del centro pone el juego los cubos con una via de 0,4 m (medido en su memoria)
PIEZAS=(BASTIDOR,FARO,GUARDABARROS,PILOTO,BASCULANTE,DEPOSITO,RETROVISORES,MANILLAR,HORQUILLA,MOTOR,ASIENTO,DISCO_D,DISCO_T)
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
def dato(o,campo): return next(d for c,d in o[1] if c==h32(campo))
def pone(o,**k):
    m={h32(c):d for c,d in k.items()}; o[1][:]=[(c,m.get(c,d)) for c,d in o[1]]
ruta=lambda n:'graphics\\vehicles\\wildrun\\%016x.xbg'%n
def filas(b,quita,pon):
    """tabla de PC sin las filas que diga quita(celdas) y con otras mas"""
    n,h,c,f=Tb.lee(b); k=len(c); cel=lambda x:[Tb.valor(x[16*i:16*i+16]) for i in range(k)]; f=[x for x in f if not quita(cel(x))]+pon(f,[x[0] for x in c])
    g=bytearray(b[:64+h[5]]); struct.pack_into('>I',g,16,len(f)); struct.pack_into('>I',g,24,len(f)*16*k); return bytes(g)+b''.join(f)
def prepara(op,hechas):
    ancho,alto=op['--ancho'],op['--alto']
    def antes(P,T):
        def clona(z,n,m={}):
            assert n not in P,n; P[n]=cambia_ids(P[z],{**m,z:n})
            for h in Mo.LISTAS:
                if struct.pack('<Q',z) in T[h]: T[h]+=struct.pack('<Q',n)
            return P[n]
        rutas={}; nuevos={}; m={Z_MODELO:MODELO,Z_KIT:KIT,0x792ba31:0x7938026,0x79035b0:0x7937966,0x79035b3:2**64-1,0x79035b5:2**64-1,0x79035b7:2**64-1}
        for i,(z,cam) in enumerate(HUECOS.items()):
            if z not in P: continue
            n=NUEVO+i; clona(z,n,{**cam,Z_MODELO:MODELO}); m[z]=n; nuevos[z]=n
        # ruedas: izquierda corrida y derecha vacia, cada una con su ficha y su archivo
        def rueda(z,n):
            for i in(0,1):
                e=clona(z,n+i); g=next(busca(e,h32('CITEntityComponentGraphicWheel'))); v=int.from_bytes(dato(g,'Resource'),'little'); q=(0x7e1<<52)+n+i
                x=[(-1 if j<4 else 1)*(abs(y)+ancho) for j,y in enumerate(struct.unpack('<8f',dato(g,'BBox')))]; pone(g,Resource=struct.pack('<Q',q),BBox=struct.pack('<8f',*x)); rutas[q]=ruta(q); hechas.append((v,q,dict(pos=(-CUBO,0,0) if i==0 else (0,0,0),escala=1. if i==0 else 0.,rueda=True)))
            return n,n+1
        def juego(n,l):
            e=list(busca(P[n],h32('WheelsArchetypeIDsElement'))); assert len(e)==4
            for x,i in zip(e,l): pone(x,WheelsArchetypeIDsValue=struct.pack('<Q',i))
        n=NUEVO+32; z=0x79334cc; clona(z,n,{Z_MODELO:MODELO}); m[z]=n; nuevos[z]=n; juego(n,rueda(LLANTA_D,NUEVO+0x50)+rueda(LLANTA_T,NUEVO+0x52))
        n=NUEVO+0x41; clona(GOMAS,n); m[GOMAS]=n; g=rueda(GOMA,NUEVO+0x54); juego(n,g+g)
        if os.environ.get('ENSAYO'):      # ENSAYO: delante izquierda con su caja de siempre, delante derecha sin tocar, detras como estaba
            w=clona(LLANTA_D,NUEVO+0x56),clona(GOMA,NUEVO+0x57)
            for e,x in zip(w,(NUEVO+0x50,NUEVO+0x54)): pone(next(busca(e,h32('CITEntityComponentGraphicWheel'))),Resource=dato(next(busca(P[x],h32('CITEntityComponentGraphicWheel'))),'Resource'))
            juego(NUEVO+32,(NUEVO+0x56,LLANTA_D,NUEVO+0x52,NUEVO+0x53)); juego(NUEVO+0x41,(NUEVO+0x57,GOMA,NUEVO+0x54,NUEVO+0x55))
        # chasis: los mismos brazos (de sus enganches cuelgan las ruedas), todos con una malla encogida a un punto
        n=NUEVO+0x40; e=clona(CHASIS,n); m[CHASIS]=n; r=next(busca(e,h32('RenderPart'))); k={}; q=(0x7e1<<52)+0x7e10080; rutas[q]=ruta(q)
        for c,d in r[1]:
            v=int.from_bytes(d,'little')
            if len(d)==8 and v in P and v not in k:
                k[v]=i=NUEVO+0x80+len(k); g=next(busca(clona(v,i),h32('CITEntityComponentMechaPartDesc'))); w=int.from_bytes(dato(g,'Resource'),'little'); pone(g,Resource=struct.pack('<Q',q))
                if len(k)==1: hechas.append((w,q,dict(escala=0.,rueda=True)))
        P[n]=cambia_ids(P[n],k)
        # fisica del coche con las medidas de la moto
        for i,z in enumerate(FISICA): clona(z,NUEVO+0x60+i,{y:NUEVO+0x60+j for j,y in enumerate(FISICA)}); m[z]=NUEVO+0x60+i if op['--fisica'] else z
        f=P[NUEVO+0x60]; un=lambda c:next(busca(f,h32(c)))
        fl=lambda x:struct.pack('<f',x)
        def cambia(o,**k):
            for c,x in k.items():
                d=dato(o,c); pone(o,**{c:fl(x) if len(d)==4 else struct.pack({1:'<B',2:'<H'}[len(d)],int(x))})
        print({c:dato(un('Mass'),c).hex() for c in('Mass','CGOffsetHeight')},{c:dato(un('CarDatas'),c).hex() for c in('DimWidth','CGOffsetLong')},dato(un('FakeSuspension'),'RideHeight').hex())
        cambia(un('Mass'),Mass=op['--masa'],CGOffsetHeight=op['--cg']); cambia(un('CarDatas'),DimWidth=.73,DimHeight=1.05,DimLength=2.1); cambia(un('WheelBaseElement'),WheelBaseValue=1.51)
        for x in busca(f,h32('TrackWidthValue')): cambia(x,TrackWidth=ancho)
        for i,x in enumerate(busca(f,h32('TireDimValue'))): cambia(x,TireDimRim=17,TireDimWidth=(120,190)[i//2],TireDimDepth=(70,55)[i//2])
        for x in busca(f,h32('SuspGeomValue')): cambia(x,SuspGeomDeportSide=.02,SuspGeomSpringDeportSide=.01,SuspGeomSpringDeportLength=.01,SuspGeomArmLen=ancho/4,SuspGeomSpringTrackWidth=ancho/2,SuspGeomCamber=0,SuspGeomToeIn=0,SteerGeomCamber=0)      # los brazos del coche no caben en una via tan estrecha
        cambia(un('FakeSuspension'),RideHeight=op['--suelo'],RideHeightRearOffset=op['--atras'])
        # piezas rigidas: sin deformacion, un solo objeto y cada una en su sitio (el de reposo que trae su ficha)
        for i in PIEZAS:
            e=P[i]=cambia_ids(P[i],{}); g=next(busca(e,h32('CGraphicComponent'))); t=next(busca(e,h32('CarRefTransform'))); v=int.from_bytes(dato(g,'Resource'),'little')
            hechas.append((v,v,dict(pos=[x+y for x,y in zip(struct.unpack('<3f',dato(t,'Pos')[:12]),(0,0,alto))],giro=struct.unpack('<4f',dato(t,'Rot'))))); pone(t,Pos=bytes(16),Rot=struct.pack('<4f',0,0,0,1))
            c=next(busca(e,h32('Components'))); c[2][:]=[h for h in c[2] if h[0]!=h32('CITEntityComponentMeshDeform')]; o=next(busca(g,h32('Objects'))); del o[2][1:]
            for h in busca(e,h32('MechaDummies')): h[2].clear()
            x=next(busca(e,h32('CITEntityComponentDummyExtractor'))); x[1][:]=[(k,bytes(16) if k in GANCHOS else d) for k,d in x[1]]
            pone(next(busca(o,h32('ObjectsValue'))),BBox=struct.pack('<8f',-.5,-1.1,-.2,0,.5,1.1,1.2,0))
        # el disco de atras comparte hueco con el de delante: ese hueco pasa a ser de los de dos mallas, como el paragolpes trasero
        e,w=P[nuevos[0x793348b]],P[nuevos[0x793348d]]; r=next(busca(w,h32('RenderPart'))); i=next(i for i,h in enumerate(e[2]) if h[0]==h32('RenderPart')); e[2][i]=cambia_ids(r,{BASCULANTE:DISCO_D,PILOTO:DISCO_T})
        P[KIT]=cambia_ids(P[Z_KIT],m)
        # el modelo, sin listas negras y con esas llantas nada mas
        q={h32(x) for x in('RimsBlackList','StickersBlackList')}; o=P[MODELO]; P[MODELO]=(o[0],[x for x in o[1] if x[0] not in q],[h for h in o[2] if h[0]!=h32('RimsBlackLists')])
        o=P[0x7939b6a]; r=h32('Rims'); P[0x7939b6a]=(o[0],o[1],[(h[0],h[1],[cambia_ids(h[2][0],{0x7938309:n})]) if h[0]==r else h for h in o[2]])
        # medidas: extremos, y borde de fuera y de dentro de las ruedas de delante y de detras (izquierda)
        a,d,t=ancho/2,.06,.095; pos=[(-.44,1.07,0),(.44,-1.07,1.05),(-a-d,.755,.5),(-a+d,.755,.52),(-a-t,-.755,.6),(-a+t,-.755,.55)]
        P[BASTIDOR]=cambia_ids(P[BASTIDOR],{}); b=next(busca(P[BASTIDOR],h32('CITEntityComponentMIBodyDimension'))); e=list(busca(b,h32('PhysPositionsElement'))); assert len(e)==6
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
        return rutas
    return antes
if __name__=='__main__':
    a=sys.argv[1:]; o={'--ancho':.4,'--alto':-.047,'--masa':420.,'--cg':5.,'--suelo':14.,'--atras':-4.,'--fisica':1.}; hechas=[]
    for k in o:
        if k in a: i=a.index(k); o[k]=float(a[i+1]); del a[i:i+2]
    c=[(x.lower(),int(m,16),[int(k,16) for k in ks.split('+')]) for x,m,ks in (y.split(':') for y in a[2:])]; Mo.monta(a[0],a[1],c+[('ducati\\monster',MODELO,[KIT])],antes=prepara(o,hechas))
    f=lambda n:'%s/vehiculos/%016X.bin'%(a[1],N.clave(ruta(n)))
    import pc_coche as K; x,av=K.convierte({ruta(v):v for v,_,_ in hechas if not os.path.exists(f(v))}); print('  ruedas: %d archivos'%len(x),av); [open('%s/vehiculos/%s.bin'%(a[1],h),'wb').write(b) for h,(_,b) in x.items()]
    d={v:open(f(v),'rb').read() for v,_,_ in hechas}
    for v,q,k in hechas:
        x,t=rigido(d[v],**k); open(f(q),'wb').write(x); print('  rigida %016x -> %016x %d'%(v,q,len(x)),[[round(y,2) for y in z] for z in t])
    # el cuero de los asientos es de interior: a pleno sol reflejaba el cielo entero
    import pc_materiales as Ma; BRILLO=struct.pack('<I',0xacc49935); v=next(v for v,_,_ in hechas if v==int(os.environ.get('MALLA_ASIENTO','81429e49364788de'),16))
    for x in K.rmtl(d[v],'>'):
        q='%s/vehiculos/%016X.bin'%(a[1],N.clave(x)); b=open(q,'rb').read() if os.path.exists(q) else b''
        if b and Ma.plantilla(b) in(0x2fd9f000,0x870a9c99):
            t,_=Ma.lee(b[20:])
            for h in t[2]:
                if (Ma.CAMPO,BRILLO) in h[1]: h[1][:]=[(c,struct.pack('<4f',.03,30,.04,0) if len(y)==16 else y) for c,y in h[1]]
            open(q,'wb').write(b[:20]+Ma.escribe(t)); print('  mate:',x[-30:])
