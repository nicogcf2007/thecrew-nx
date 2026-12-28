"""Piloto de la moto de Wild Run: en PC es una malla con esqueleto y animaciones que la 360 no conoce. Aqui se sienta una vez y se queda quieto.
  posa(datos de PC, esqueleto) -> los mismos datos con los vertices en la postura de conducir y en las medidas de la moto; despues, pc_a_360.xbg y pc_rigido.rigido
  python -X utf8 herramientas/pc_piloto.py MALLA_PC ESQUELETO SALIDA_360"""
import os,sys,struct; sys.path.insert(0,'herramientas')
import numpy as np
from pc_trozos import tr
from pc_pieles import skid,clus
from pc_malla import lods
from pc_a_360 import orden
from pc_rigido import matriz
from fcb import h32
MALLA,ESQUELETO=0x306255BA486C7EC1,0x64DA6001A0E14F59
# el sombreador de los personajes de la 360 solo dibuja mallas con huesos: el piloto lleva materiales de asiento con las texturas del conductor de siempre
# (en la 360 ya estan, y casan con esta malla). Material de PC -> (nombre del nuevo, textura, recorta por transparencia)
_m='GRAPHICS\\_MATERIALS\\%s.material.bin'; ROPA={'ROM-M-2203201344259047':('chaqueta','jacket_diff',0),'ARNAUDLHOMME-M-1903201556160609':('pantalon','trousers_diff',0),'ARNAUDLHOMME-M-1903201557736058':('pelo','hair_start_diff',1),
  'ARNAUDLHOMME-M-2403201532235470':('ojos','eyes_diff',0),'ARNAUDLHOMME-M-1903201557024690':('cabeza','head_clr',0),'ARNAUDLHOMME-M-1903201557913995':('gafas','glasses_diff',0),'ARNAUDLHOMME-M-1903201557821512':('pelo','hair_start_diff',1),'ARNAUDLHOMME-M-2403201543679030':('ojos','eyes_diff',0)}
MATERIAL={_m%a:_m%('PILOTO-'+b[0].upper()) for a,b in ROPA.items()}; ASIENTO=0x870a9c99      # ITCarInterior
def materiales():
    """{ruta: datos} de los materiales nuevos"""
    import pc_materiales as M, pc_coche as K; t=K.tabla()[ASIENTO][1]; k=lambda n:struct.pack('<I',h32(n)); r={}
    def pon(c,d): x=t[c][2]; return [x[0],[(a,d if a!=M.CAMPO else b) for a,b in x[1]],[]]
    for n,mapa,alfa in sorted(set(ROPA.values())):
        o=[0x7cbe7595,[(M.CAMPO,b'Piloto_'+n.encode()+b'\0'),(M.CLASE,b'ITCarInterior\0')],[pon(k('ColorMapWithState'),('graphics\\characters\\player\\alex\\maps\\final\\alex_%s.xbt'%mapa).encode()+b'\0'),pon(k('ColorMapTileOffset'),struct.pack('<4f',1,1,0,0)),
          pon(k('Color'),struct.pack('<4f',1,1,1,0)),pon(k('OverBurnID'),struct.pack('<I',3)),pon(k('EnvMapType'),struct.pack('<I',2)),pon(struct.pack('<I',0xacc49935),struct.pack('<4f',.03,30,.04,0))]+([pon(k('AlphaTestEnabled'),b'\1')] if alfa else [])]
        r[_m%('PILOTO-'+n.upper())]=b'\0MAT'+struct.pack('>4I',0,h32('Piloto_'+n),ASIENTO,0x10000)+M.escribe(o)
    return r
uno=lambda v:np.asarray(v,float)/np.linalg.norm(v)
def eje(v,g):
    """giro de g grados alrededor de v"""
    v=uno(v); g=np.radians(g); k=np.array([[0,-v[2],v[1]],[v[2],0,-v[0]],[-v[1],v[0],0]]); return np.eye(3)+np.sin(g)*k+(1-np.cos(g))*k@k
def marco(a,b):
    """base con a y con b lo mas parecido posible"""
    a=uno(a); b=uno(b-a*(a @ np.asarray(b,float))); return np.stack([a,b,np.cross(a,b)],1)
def lleva(a,b,a2,b2): return marco(a2,np.asarray(b2,float))@marco(a,np.asarray(b,float)).T
def medio(q,k=.5):
    """la parte k de un giro"""
    c=np.clip((np.trace(q)-1)/2,-1,1); g=np.degrees(np.arccos(c)); return np.eye(3) if g<.01 else eje([q[2,1]-q[1,2],q[0,2]-q[2,0],q[1,0]-q[0,1]],g*k)
def nombres(s):
    n,=struct.unpack_from('<H',s,0x14); o=0x18; r={}
    for _ in range(n): h,l=struct.unpack_from('<II',s,o+50); r[h]=s[o+58:o+58+l].decode(); o+=64+l
    return r
def huesos(a,nom):
    """nombre -> (nodo, padre, giro y posicion en reposo), y que nombre lleva cada numero de matriz"""
    o={t[0]:t for t in tr(a,'<')[0]}['NODE'][5]+20; n,=struct.unpack_from('<I',a,o); l=[]; m={}
    for i in range(n):
        x=a[o+4+84*i:o+88+84*i]; h,=struct.unpack('<I',x[80:84]); pa,=struct.unpack('<i',x[12:16]); R=matriz(struct.unpack('<4f',x[16:32])); t=np.array(struct.unpack('<3f',x[32:44]))
        if pa>=0: R,t=l[pa][2]@R,l[pa][2]@t+l[pa][3]
        l.append((nom.get(h,'%08x'%h),pa,R,t)); k,=struct.unpack('<i',x[64:68])
        if k>=0: m[k]=i
    return l,m
def postura(l,cadera=(0,-.36,.70),inclina=33,cabeza=30,puno=(.345,.325,.85),estribo=(.225,-.35,.27),rodilla=(.55,1,.35),codo=(.8,-.25,-.35),avisa=True):
    """giro y sitio nuevos de cada hueso. Todo en las medidas de la moto: x a la derecha, y hacia delante, z hacia arriba desde el eje de las ruedas"""
    P={x[0]:x[3] for x in l}; Q={}; T={}
    G={'Hips':eje([1,0,0],-inclina*.45),'Spine':eje([1,0,0],-inclina*.75),'Spine1':eje([1,0,0],-inclina),'Spine2':eje([1,0,0],-inclina*1.12),'Neck':eje([1,0,0],-inclina*1.12+cabeza*.5),'head':eje([1,0,0],-inclina*1.12+cabeza)}
    G['Spine2_']=G['Spine2']
    def extremidad(raiz,mitad,fin,meta,polo,eje0):
        """dos huesos hasta la meta con el codo o la rodilla hacia el polo"""
        a,b,c=P[raiz],P[mitad],P[fin]; o=T[raiz]; u,v=np.linalg.norm(b-a),np.linalg.norm(c-b); d=np.asarray(meta,float)-o; D=np.linalg.norm(d)
        if D>.995*(u+v):
            if avisa: print('  no llega',raiz,round(D,3),round(u+v,3))
            d*=.995*(u+v)/D; D=.995*(u+v)
        x=(u*u-v*v+D*D)/(2*D); h=np.sqrt(max(u*u-x*x,0)); d=d/D; p=np.asarray(polo,float); p=uno(p-d*(p@d)); m=o+d*x+p*h; f=o+d*D; n=uno(np.cross(m-o,f-m)); return lleva(b-a,eje0,m-o,n),lleva(c-b,eje0,f-m,n),n
    for i,(n,pa,R,t) in enumerate(l):
        if pa<0 or n in('Alex_Biker_Root','Retarget_Anim'): Q[n]=np.eye(3); T[n]=t.copy(); continue
        q=l[pa][0]; Q[n]=Q[q]; T[n]=T[q]+Q[q]@(t-P[q])
        if n in G: Q[n]=G[n]
        if n=='Hips': T[n]=np.array(cadera,float)
        for L,s in(('Left',-1),('Right',1)):
            m=lambda v:np.array([s*v[0],v[1],v[2]],float)
            if n==L+'Shoulder': Q[n]=eje([0,0,1],s*14)@Q[n]
            if n==L+'UpLeg': Q[n],Q[L+'Leg_'],_=extremidad(n,L+'Leg',L+'Foot',m(estribo),m(rodilla),np.array([-1.,0,0]))
            if n==L+'Leg': Q[n]=Q[L+'Leg_']
            if n==L+'Foot': Q[n]=eje([0,0,1],-s*8)@eje([1,0,0],-6)
            if n==L+'ToeBase': Q[n]=eje([1,0,0],8)@Q[n]
            if n==L+'Arm': a,b,c=(P[L+x] for x in('Arm','ForeArm','Hand')); Q[n],Q[L+'ForeArm_'],_=extremidad(n,L+'ForeArm',L+'Hand',m((puno[0]+.005,puno[1]-.085,puno[2]+.035)),m(codo),uno(np.cross(b-a,c-b)))
            if n==L+'ForeArm': Q[n]=Q[L+'ForeArm_']
            if n==L+'Hand' or n==L+'ForeArmRoll':
                d,p=P[L+'HandMiddle1']-P[L+'Hand'],P[L+'InHandIndex']-P[L+'InHandPinky']; z=lleva(d,p,m((.03,1,-.32)),m((-1,.3,0)))      # dedos hacia delante y algo abajo; el indice, hacia dentro
                Q[n]=z if n[-1]=='d' else medio(z@Q[L+'ForeArm'].T,.5)@Q[L+'ForeArm']
            for f in('Index','Middle','Ring','Pinky'):
                for k,g in((1,50),(2,75),(3,40)):
                    if n==L+'Hand%s%d'%(f,k): Q[n]=eje(Q[L+'Hand']@(P[L+'InHandIndex']-P[L+'InHandPinky']),s*g)@Q[n]
            if n==L+'HandThumb1': Q[n]=lleva(P[L+'HandThumb2']-P[n],P[L+'HandMiddle1']-P[L+'Hand'],m((-.55,.75,-.5)),m((.6,.8,0)))      # el pulgar, por debajo del puno
            if n==L+'HandThumb2': Q[n]=lleva(P[L+'HandThumb3']-P[n],P[L+'HandMiddle1']-P[L+'Hand'],m((-.1,1,-.45)),m((1,.3,0)))
    return Q,T
def inclina(estira=.71,**k):
    """lo que tiene que echarse hacia delante para llegar al manillar con los brazos algo doblados"""
    import pc_coche as K
    l,_=huesos(K.saca(MALLA),nombres(K.saca(ESQUELETO))); P={x[0]:x[3] for x in l}; brazo=np.linalg.norm(P['LeftForeArm']-P['LeftArm'])+np.linalg.norm(P['LeftHand']-P['LeftForeArm']); r=[]
    for g in range(0,66,2):
        _,T=postura(l,inclina=g,cabeza=g*.9,avisa=False,**k); r.append((abs(np.linalg.norm(T['LeftArm']-np.array([-k['puno'][0]-.005,k['puno'][1]-.085,k['puno'][2]+.035]))/brazo-estira),g))
    return min(r)[1]
def posa(a,esq,**k):
    l,m=huesos(a,nombres(esq)); Q,T=postura(l,**k); A=np.stack([Q[x[0]] for x in l]); B=np.stack([T[x[0]]-Q[x[0]]@x[3] for x in l]); r=bytearray(a); esc=struct.unpack_from('<2f',a,{t[0]:t for t in tr(a,'<')[0]}['PCMP'][5]+20); G,_,_=clus(a,'<')
    nodo=np.zeros(256,int); [nodo.__setitem__(i,j) for i,j in m.items()]
    for q in lods(a,'<')[0]:
        for vb,p,c,i0,vm,of in q['dib']:
            g=G[p][c]; paso,nv=g[4],g[5]; o=orden(g[6]&0xffff); z=q['v'][0]+of; V=np.frombuffer(a,'u1',nv*paso,z).reshape(nv,paso).copy(); col=lambda n:slice(8+4*o.index(n),12+4*o.index(n)); w=V[:,col('peso')]/255.; w/=w.sum(1)[:,None]; h=nodo[V[:,col('hueso')]]
            x=V[:,:6].copy().view('<i2')*esc[1]+esc[0]; M=(A[h]*w[:,:,None,None]).sum(1); y=np.einsum('nij,nj->ni',M,x)+(B[h]*w[:,:,None]).sum(1); V[:,:6]=np.round((y-esc[0])/esc[1]).astype('<i2').view('u1').reshape(nv,6)
            for n in('normal','tang','binor'):
                if n in o: s=col(n); e=V[:,s][:,2::-1]/127.5-1; e=np.einsum('nij,nj->ni',M,e); e/=np.linalg.norm(e,axis=1)[:,None]+1e-9; V[:,s.start:s.start+3]=np.clip(np.round((e+1)*127.5),0,255).astype('u1')[:,::-1]      # en PC van z, y, x
            r[z:z+nv*paso]=V.tobytes()
    return bytes(r)
# El piloto con sus huesos: la misma malla para todas las motos, con los materiales de personaje de la 360 (los de Alex). Lo mueve moto.cpp, que pone cada nodo en su sitio
CASCO,BIGOTE=0xdca7460262df6fc6,'2203201354441826'
_a=lambda n:_m%('ROM-M-'+n); ALEX={'ROM-M-2203201344259047':_a('2203201344259047'),'ARNAUDLHOMME-M-1903201556160609':_a('2203201344320452'),'ARNAUDLHOMME-M-1903201557736058':_a(BIGOTE),'ARNAUDLHOMME-M-2403201532235470':_a('2203201353244570'),
  'ARNAUDLHOMME-M-1903201557024690':_a('2203201344370243'),'ARNAUDLHOMME-M-1903201557913995':_a('2203201351340829'),'ARNAUDLHOMME-M-1903201557821512':_a(BIGOTE),'ARNAUDLHOMME-M-2403201543679030':_a('2203201353244570')}
MATERIAL_CASCO=_m%'PILOTO-CASCO'
def casco_360():
    """{ruta: datos} del material del casco (el de la chaqueta con otras texturas) y sus tres texturas"""
    import pc_materiales as M, pc_coche as K, pc_texturas as Tx
    T='graphics\\characters\\player\\bikers\\street\\helmet\\maps\\final\\helmet_player_street_%s.xbt'; b=K.dex(ALEX['ROM-M-2203201344259047']); o,_=M.lee(b[20:])
    m={b'alex_jacket_diff':'c',b'alex_jacket_spec':'r',b'alex_jacket_nrm':'n'}; r={T%x:Tx.xbt(K.depc(T%x)) for x in m.values()}
    o[1]=[(c,b'Piloto_casco\0' if c==M.CAMPO else d) for c,d in o[1]]
    for h in o[2]: h[1][:]=[(c,next(((T%x).encode()+b'\0' for k,x in m.items() if k in d),d)) for c,d in h[1]]
    r[MATERIAL_CASCO]=b[:8]+struct.pack('>I',h32('Piloto_casco'))+b[12:20]+M.escribe(o); return r
def con_binormal(V,o):
    """vertices de PC (posicion, uv, pesos, huesos, normal, color, tangente) -> con la binormal que pide el sombreador de los personajes de la 360"""
    V=np.frombuffer(b''.join(V),'u1').reshape(len(V),-1); c=lambda n:V[:,8+4*o.index(n):12+4*o.index(n)]; e=lambda n:c(n)[:,2::-1]/127.5-1
    b=np.cross(e('normal'),e('tang'))*np.where(c('tang')[:,3:]>127,1,-1); b/=np.linalg.norm(b,axis=1)[:,None]+1e-9; z=np.hstack([np.clip(np.round((b+1)*127.5),0,255).astype('u1')[:,::-1],np.full((len(V),1),255,'u1')])
    return [x.tobytes() for x in np.hstack([V,z])]
def malla(raiz,tablero=None):
    """(raiz: el nombre del nodo raiz, el que busca la ficha; tablero: (nombre, sitio, giro) de un nodo mas) -> .xbg de la 360"""
    import pc_a_360 as C, pc_coche as K; from pc_rigido import seccion
    a=K.saca(MALLA); h=K.saca(CASCO); mats=K.rmtl(a,'<'); G,_,_=clus(h,'<'); LH=lods(h,'<')[0]; PH,PA=(struct.unpack_from('<2f',d,{t[0]:t for t in tr(d,'<')[0]}['PCMP'][5]+20) for d in(h,a))
    l,m=huesos(a,nombres(K.saca(ESQUELETO))); cab=next(i for i,x in enumerate(l) if x[0]=='head'); mcab=next(k for k,i in m.items() if i==cab); puesto=set()
    def cambia(k,s,mt,V,t,f):
        o=orden(f); r=[(con_binormal(V,o),t,f|0x200,mt)]
        if 'M-1903201557024690' in mats[mt] and k not in puesto:     # con la cabeza va el casco, sujeto a su hueso
            puesto.add(k); q=LH[min(k,len(LH)-1)]; vb,p,c,i0,vm,of=q['dib'][0]; g=G[p][c]; n=g[4]; W=[h[q['v'][0]+of+n*i:][:n] for i in range(g[5])]; I=[i-(vm-g[5]+1) for i in struct.unpack_from('<%dH'%g[3],h,q['i'][0]+2*i0)]; R=[]
            for w in W: R.append(struct.pack('<3h',*np.round((np.array(struct.unpack_from('<3h',w))*PH[1]+PH[0]+l[cab][3]-PA[0])/PA[1]).astype(int))+w[6:12]+b'\xff\0\0\0'+bytes([mcab,0,0,0])+w[12:])      # (uv,normal,color,tang) -> con peso y hueso
            r.append((con_binormal(R,o),[I[i:i+3] for i in range(0,len(I),3)],f|0x200,len(mats)))
        return r
    b=C.xbg(a,material=lambda x:next((v for k,v in ALEX.items() if k in x),x),cambia=cambia); sal=[]; assert puesto
    for t in tr(b,'>')[0]:
        k=t[0]; x=b[t[5]+20:t[5]+t[2]]
        if k=='RMTL': n,=struct.unpack_from('>I',x); x=struct.pack('>I',n+1)+x[4:]+struct.pack('>I',len(MATERIAL_CASCO))+MATERIAL_CASCO.encode()+b'\0'
        elif k=='NODE':
            n,=struct.unpack_from('>I',x); x=bytearray(x[:4+84*n]); struct.pack_into('>I',x,84,raiz)
            if tablero:                                              # hijo de la raiz, detras del que haya
                N_,p,g=tablero; j,=struct.unpack_from('>i',x,8)
                while struct.unpack_from('>i',x,12+84*j)[0]>=0: j,=struct.unpack_from('>i',x,12+84*j)
                struct.pack_into('>i',x,12+84*j,n); struct.pack_into('>I',x,0,n+1); x+=struct.pack('>I3i4f3ff3ffif2II',N_,-1,-1,0,*g,*p,0,1,1,1,0,-1,1,0xff000000,0,N_)
            x=bytes(x)
        elif k=='SKND':
            c=x[:struct.unpack_from('>I',x,8)[0]]; y=bytearray(x[len(c):]); n,=struct.unpack_from('>I',y)
            for i in range(n):                                       # la caja, para cualquier postura
                w=4+100*i; struct.pack_into('>5f',y,w+16,0,0,.8,0,1.8); struct.pack_into('>8f',y,w+48,-1,-1.4,-.4,0,1,1.4,2.1,0)
                if y[w+96:w+100]==struct.pack('>I',0x14efe47a): struct.pack_into('>I',y,w+96,raiz)
            x=None; sal.append(seccion(k,bytes(y),c,1))
        elif k=='LODS':
            from pc_rigido import escribe_niveles
            L=lods(b,'>')[0]; x=escribe_niveles([(e['dist'],[tuple(v) for v in e['vb']],[tuple(d) for d in e['dib']],b[e['v'][0]:e['v'][0]+e['v'][1]],struct.unpack_from('>%dH'%e['i'][1],b,e['i'][0])) for e in L],32+sum(map(len,sal))+20)
        elif k=='BBOX': x=struct.pack('>6f',-1,-1.4,-.4,1,1.4,2.1)
        elif k=='BSPH': x=struct.pack('>4f',0,0,.8,1.8)
        if x is not None: sal.append(seccion(k,x,n=t[4]))
    r=b''.join(sal); return b[:20]+struct.pack('>3I',32+len(r)-12,0,len(sal))+r
def pieza(a=None,e=None,**k):
    """el piloto sentado, listo para la 360"""
    import pc_a_360 as C, pc_coche as K; from pc_rigido import rigido
    return rigido(C.xbg(posa(a or K.saca(MALLA),e or K.saca(ESQUELETO),**k),material=lambda m:MATERIAL.get(m,m)))[0]
if __name__=='__main__': x=pieza(*(open(x,'rb').read() for x in sys.argv[1:3])); open(sys.argv[3],'wb').write(x); print(len(x))
