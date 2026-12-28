"""Las piezas de los Monster Truck y los Drag de Wild Run que en PC se ven y la 360 no dibuja.
Monster: bastidor de tubos, tirantes de los ejes y barra de direccion, y el metal que salia negro. Drag: el paquete del paracaidas y la barra antivuelco con sus ruedines.
La 360 solo conoce las piezas mecanicas de sus coches. El bastidor y los cuatro tirantes van unidos a los faldones de cada Monster (que dejan de abollarse), con el tamano y el sitio
que da PC en MechaRendering; la barra de direccion, al eje. Las de los Drag, igual, donde dice PC en el paragolpes trasero. El metal usa el atlas de las motos (pc_moto.metales): la textura de color y la de reflejos en una.
  python -X utf8 herramientas/pc_monster.py BASE.fat VEHICULOS.fat BASE_NUEVA.fat CARPETA      (los dos primeros no se tocan)
Deja en CARPETA un HASH16.bin por malla, para fat_cambia.py VEHICULOS.fat NUEVA.fat CARPETA --anade"""
import sys,os,struct,zlib,math; sys.path.insert(0,'herramientas')
import numpy as np
import nombres as N, pc_coche as K, pc_a_360 as G
from pc_rigido import rigido,une,cuaternio
from pc_trozos import tr
from pc_malla import lods
from pc_moto import METAL,ruta
from pc_biblios import dato
from pc_fichas import ent
BASTIDOR,BARRA,TIRANTE,EJE=0x05892e0466822ddd,0x1e641bb57f2d077b,0x6c5713b082215cba,0xe1b8cbe877c090d2
MECANICAS=(0x29e670113c9319a4,0xec71f7d105cfe53b,EJE,0xfca60942fa7e4eeb,0x6de9d3ea004fcfce,0xe7596bb19e9ca3ab,0x788d94fc54a9dea4,0xc4aead74286de732,0x057b3be9c9df5d80,0x15ba5e93467d8c02)
MONSTER=(0x7e20000,0x7e20030,0x7e20060,0x7e20090,0x7e200b0,0x7e200c0,0x7e20130,0x7e20170,0x7e20180,0x7e20190,0x7e20230,0x7e202c0)
DRAG=(0x7e20020,0x7e20050,0x7e20080,0x7e200e0,0x7e20100,0x7e20150,0x7e201d0,0x7e20220,0x7e20280,0x7e202a0)
ANCLA_BAJA,ANCLA_ALTA,LARGO=(.48,.48,.089),(.477,.545,.311),1.23      # del bastidor sin estirar, donde se agarran los brazos y los tirantes; y lo que miden estos
CAIDA=-.21            # lo que la 360 dibuja los brazos por debajo de lo que dicen sus medidas
MEDIO,TIRO=-.87425,(.109,.0246,.2799)                      # del eje: su centro, y de donde salen los tirantes
C=lambda s:zlib.crc32(s.encode())
def h(o,n): return next((x for x in o[2] if x[0]==n),None)
def hijos(o):
    for x in o[2]: yield x; yield from hijos(x)
def metal(b): return b.replace(METAL+b'5',METAL+b'6')
def estira(b,esc):
    """escala distinta en cada eje de una malla ya rigida; las cajas las rehace despues rigido()"""
    esc=np.array(esc,float); b=bytearray(b); med={}
    for l in lods(bytes(b),'>')[0]:
        for f,paso,n,of in l['vb']:
            q=l['v'][0]+of; V=np.frombuffer(bytes(b[q:q+n*paso]),'u1').reshape(n,paso).copy(); t='>f2' if f>>5&1 else '>i2'; x=V[:,:6].copy().view(t).astype(float)*esc
            V[:,:6]=(x if t=='>f2' else np.round(x)).astype(t).view('u1').reshape(n,6)
            for j,k in enumerate(G.orden(f)):
                if k in('normal','tang','binor'):
                    z=(V[:,9+4*j:12+4*j]/127.5-1)*(1/esc if k=='normal' else esc); z/=np.maximum(np.linalg.norm(z,axis=1,keepdims=True),1e-6); V[:,9+4*j:12+4*j]=np.clip(np.round((z+1)*127.5),0,255).astype('u1')
            b[q:q+n*paso]=V.tobytes()
    return bytes(b)
def pc(v): return metal(G.xbg(K.saca(v),ruta(v)))
def mecha(P,i):
    """la escala del bastidor que da PC para esa fisica (el desplazamiento que da lleva los anclajes de abajo a las puntas de los brazos: se calcula)"""
    while i in P:
        def anda(o):
            if o[0]==C('MechaRendering'): yield o
            for x in o[2]: yield from anda(x)
        for o in anda(P[i]):
            a=dict(o[1]); return struct.unpack_from('<3f',a[0x7bd659fb]) if 0x7bd659fb in a else (1.,1.,1.)
        i=next((int.from_bytes(d,'little') for k,d in P[i][1] if k==C('FatherArchetypeID')),0)
    return 1.,1.,1.
def direccion(a,b):
    """giro que lleva el eje y a la direccion a->b, y la distancia"""
    v=np.array(b,float)-a; n=float(np.linalg.norm(v)); y=v/n; x=np.cross(y,(0,0,1.)); x/=np.linalg.norm(x); return cuaternio(np.array([x,y,np.cross(x,y)]).T),n
def bajos(faldon,esc,des,ejes,buje):
    """los faldones con el bastidor y los tirantes. ejes: (y) del centro de las ruedas de delante y de detras; buje: su altura en reposo; des: el sitio del bastidor"""
    z=une(rigido(faldon)[0],rigido(estira(rigido(pc(BASTIDOR))[0],esc),pos=des)[0]); t=rigido(pc(TIRANTE))[0]
    for s,y in zip((1,-1),ejes):
        for l in(1,-1):
            a=(l*TIRO[0],y-s*TIRO[1],buje+TIRO[2]); b=(l*ANCLA_ALTA[0]*esc[0],s*ANCLA_ALTA[1]*esc[1]+des[1],ANCLA_ALTA[2]*esc[2]+des[2]); g,n=direccion(a,b)
            z=une(z,rigido(estira(t,(1,n/LARGO,1)),pos=a,giro=g)[0])
    return z
def cola(P,F,i):
    """las piezas de detras de un Drag: [(archetipo de PC, sitio, angulos en grados)], de la ficha de su paragolpes"""
    e=next(dict(o[1]) for o in P[i][2] if C('ParchuteArchetypeID') in dict(o[1])); g=lambda n: struct.unpack_from('<3f',e.get(C(n),bytes(16)))
    return [(int.from_bytes(e[C(n+'ArchetypeID')],'little'),g(m+'Offset'),g(m+'Angles')) for n,m in(('Parchute','Parachute'),('Roulette','Roulette'))]
def caja(b): return struct.unpack_from('>6f',b,next(t for t in tr(b,'>')[0] if t[0]=='BBOX')[5]+20)
def goma():
    """la goma de los Monster ya venia en la 360, sin usar y a medio hacer: brillaba ocho veces mas que la de raid (al sol parecia de laton). Brillo de la de raid y los colores de PC, mas oscuros"""
    import pc_materiales as Ma, pc_texturas as Tx
    m='graphics\\vehicles\\common_meca\\wheel\\i_tire\\maps\\tire_monstertruck_01_'; r={m+x+'.xbt':Tx.xbt(K.depc(m+x+'.xbt')) for x in('co','b')}
    for n in('1006201048998142','1501201152090665'):
        q='graphics\\_materials\\HUGUESPONCET-M-%s.material.bin'%n; b=K.dex(q); t,_=Ma.lee(b[20:]); hecho=0
        for o in t[2]:
            k=dict(o[1])[Ma.CAMPO]
            for i,(c,d) in enumerate(o[1]):
                if c==Ma.CAMPO: continue
                if k==struct.pack('<I',0xacc49935): o[1][i]=(c,struct.pack('<4f',.02,10,.1,0)); hecho+=1
                if k==struct.pack('<I',0xda45ea2f): o[1][i]=(c,(m+'b.xbt').encode()+b'\0'); hecho+=1
        assert hecho==2; r[q]=b[:20]+Ma.escribe(t)
    return r
def monta(B,F,P,abre,diga=print):
    """abre(ruta) -> malla ya convertida. Devuelve (fichas que cambian, fichas nuevas, {ruta: malla})"""
    ficha=lambda i:B.elem(F[i])[0]; otras={}; nuevas={}; M={}; suyos={}
    def hereda(i,campo):
        while i in F:
            e=ficha(i); x=[valor(t,d) for g in hijos(e) for c,t,d in g[1] if c==campo]
            if x: return x
            i=dato(e,'FatherArchetypeID')
    for v in MECANICAS: M[ruta(v)]=metal(abre(ruta(v)))
    M[ruta(EJE)]=une(rigido(M[ruta(EJE)])[0],rigido(pc(BARRA),pos=(MEDIO+.815,-.235,-.0581))[0])
    def pieza(k,ranura): return next(int.from_bytes(d,'big') for g in hijos(k) if g[0]==ranura for x in hijos(g) for c,t,d in x[1] if c=='ContainedItemsListValue')
    def faldones(m,une_):
        """los faldones de ese modelo pasan a ser une_(faldones de siempre), en una malla y una ficha suyas"""
        pz=pieza(ficha(m+1),'SkirtsSlot'); e=ficha(pz); r=h(e,'RenderPart'); a=int.from_bytes(dato_(r,'ArchetypeID'),'big'); n=m+8
        if a==n: return
        assert n not in F; q='graphics\\vehicles\\wildrun\\bajos_%x.xbg'%m; x=ficha(a); M[q]=une_(abre(hereda(a,'Resource')[0])); nuevas[n]=clona(x,n,q,caja(M[q])); otras[pz]=e
        r[1][:]=[(c,*ent(n)) if c=='ArchetypeID' else (c,t,d) for c,t,d in r[1]]; diga('  %x: malla'%m,len(M[q]),'caja',[round(v,2) for v in caja(M[q])])
    for m in MONSTER:
        if m not in F: continue
        k=ficha(m+1); fis=next(int.from_bytes(d,'big') for c,t,d in h(k,'Puzzle')[1] if c=='PhysParamMin'); esc=mecha(P,fis)
        a,b_,c_=(hereda(fis,'TireDim'+y)[0] for y in('Rim','Width','Depth')); buje=(a*25.4+2*b_*c_/100)/2000-hereda(fis,'RideHeight')[0]/100
        med=[struct.unpack('>3f',x_[:12]) for x_ in posiciones(ficha,F,int.from_bytes(dato_(h(ficha(pieza(k,'BodySlot')),'RenderPart'),'ArchetypeID'),'big'))]; ejes=med[2][1],med[4][1]; buje+=med[0][2]
        lar,ang=hereda(fis,'SuspGeomArmLen'),hereda(fis,'SuspGeomArmAngle'); ang=[math.radians(180-ang[0]),math.radians(ang[2])]; lar=[lar[0],lar[2]]
        punta=((ejes[0]-lar[0]*math.cos(ang[0])+ejes[1]+lar[1]*math.cos(ang[1]))/2,buje+sum(l*math.sin(q_) for l,q_ in zip(lar,ang))/2+CAIDA); des=(0.,punta[0],punta[1]-ANCLA_BAJA[2]*esc[2]); faldones(m,lambda f: bajos(f,esc,des,ejes,buje))
    for m in DRAG:
        if m not in F: continue
        def une_(f):
            z=rigido(f)[0]
            for i,sitio,ang in cola(P,F,pieza(ficha(m+1),'RearBumperSlot')):
                v=next(int.from_bytes(d,'little') for g in P[i][2] for o in g[2] if o[0]==C('CGraphicComponent') for c,d in o[1] if c==C('Resource')); x=math.radians(ang[0]); assert not any(ang[1:])
                z=une(z,rigido(G.xbg(K.saca(v),ruta(v)),pos=sitio,giro=cuaternio(np.array([(1,0,0),(0,math.cos(x),-math.sin(x)),(0,math.sin(x),math.cos(x))])))[0]); suyos[ruta(v)]=v
            return z
        faldones(m,une_)
    x,av=K.convierte(suyos); M.update({n:b for n,b in x.values() if n not in suyos}); [diga('  aviso',a) for a in av]      # el material y las texturas del paracaidas
    M.update(goma()); return otras,nuevas,M
def posiciones(ficha,F,i):
    """extremos del coche y bordes de sus ruedas, de la ficha de la carroceria"""
    while i in F:
        e=ficha(i); r=[d for g in hijos(e) if g[0]=='PhysPositionsElement' for c,t,d in g[1] if d and len(d)>=12]
        if len(r)==6: return r
        i=dato(e,'FatherArchetypeID')
def dato_(o,n): return next(d for c,t,d in o[1] if c==n)
def valor(t,d):
    if d is None: return {5:0,6:1,7:-1}.get(t)
    return struct.unpack('>f',d)[0] if t&15==15 and len(d)==4 else d if isinstance(d,str) else int.from_bytes(d,'big')
def clona(x,n,q,bb):
    e=(x[0],[(c,*ent(n)) if c=='ID' else (c,t,d) for c,t,d in x[1]],x[2]); k=h(e,'Components'); k[2][:]=[y for y in k[2] if y[0]!='CITEntityComponentMeshDeform']; g=h(k,'CGraphicComponent')
    g[1][:]=[(c,0x12,q) if c=='Resource' else (c,t,d) for c,t,d in g[1]]
    for y in hijos(g): y[1][:]=[(c,t,struct.pack('>%df'%(len(d)//4),*(list(bb[:3])+[0]*(len(d)//4==8)+list(bb[3:])+[0]*(len(d)//4==8)))) if c=='BBox' else (c,t,d) for c,t,d in y[1]]
    return e
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime; from r2up import Biblio; from pc_fichas import ficheros
    b,v,d,s=sys.argv[1:5]; R=Mo.R2[:16]; B=Biblio(c.lee(b,int(R,16))); F=B.fichas(); os.makedirs(s,exist_ok=True); os.makedirs(os.path.dirname(d),exist_ok=True)
    o,n,M=monta(B,F,ficheros(Mo.PC),lambda q:c.lee(v,N.clave(q)) or K.dex(q) or G.xbg(K.saca(q),q))
    for q,x in M.items(): open('%s/%016X.bin'%(s,N.clave(q)),'wb').write(x)
    cambia(b,d,{R:B.cambia(o,[n[i] for i in sorted(n)])},comprime=comprime); print('mallas',len(M),'fichas nuevas',len(n),'->',d)
