"""Colisiones .hkx de The Crew (Havok 2013.3, 'packfile'): de PC (punteros de 64 bits, little) a Xbox 360 (32 bits, big).
Los dos archivos tienen los mismos objetos en el mismo orden; aqui se rehace cada bloque con la disposicion de 360."""
import struct
def lee(g):
    d=g[16:]; e='<' if d[17] else '>'; n,=struct.unpack_from(e+'I',d,20); q0=64+struct.unpack_from(e+'H',d,0x3e)[0]; S={}
    for i in range(n): q=q0+64*i; S[d[q:q+19].split(b'\0')[0].decode()]=struct.unpack_from(e+'7I',d,q+20)
    b,t=S['__classnames__'][:2]; cn={}; p=b
    while p<b+t and d[p]!=0xff: z=d.index(b'\0',p+5); cn[p+5-b]=d[p+5:z].decode(); p=z+1
    D=S['__data__']; b=D[0]
    T=lambda i,j,k:[x for x in (struct.unpack_from(e+'%di'%k,d,b+q) for q in range(D[i],D[j]-4*k+1,4*k)) if x[0]!=-1]
    return dict(d=d[b:b+D[1]],e=e,loc=T(1,2,2),glo=T(2,3,3),vir=T(3,4,3),obj=[(a,cn[c]) for a,_,c in T(3,4,3)],cab=d[:q0],nom=d[S['__classnames__'][0]:][:t],D=D)
F=lambda j,p,n:[(j+4*i,p+4*i) for i in range(n)]
# por bloque: tamano en PC y en 360 (o por elemento), palabras fijas de 360, palabras copiadas (360,PC) y punteros (PC,360)
CLASES={
 ('hkRootLevelContainer',):(16,16,{8:0x80000001},F(4,8,1),{0:0}),
 ('hkpPhysicsData',):(48,32,{20:0x80000001},F(16,32,1),{24:12}),
 ('hkpPhysicsSystem',):(112,80,{40:0x80000000,52:0x80000000,64:0x01000000},F(12,24,2)+F(24,40,2),{16:8,32:20,80:56}),
 ('hkpRigidBody',):(720,544,{20:0xffffffff,32:0x00080000,104:0x80000000,136:0x01000000,140:0x3f000000,144:0x3ecccccd,152:0x3f800000,164:0xffffffff,184:0x80000000,196:0x80000000,208:0xffffffff,216:0x00000301,236:0xc0000000,348:0x3f7fffff,364:0x3f7fffff,408:0x3f807f7f,508:0x00003f80,536:0xffffffff},
    F(92,136,1)+F(128,192,2)+F(240,368,16)+F(304,432,3)+F(320,448,3)+F(368,496,4)+F(400,528,1)+F(416,544,4),{32:16,176:120,184:124}),
 ('hkpListShape',):(144,112,{8:0x00040000,**{80+4*i:0xffffffff for i in range(8)}},F(28,56,2)+F(48,80,8),{48:24}),
 ('hkpConvexTransformShape',):(128,96,{8:0x00040000},F(12,24,1)+F(32,64,16),{48:24}),
 ('hkpConvexTranslateShape',):(80,48,{8:0x00040000},F(12,24,1)+F(32,64,4),{48:24}),
 ('hkpBoxShape',):(64,48,{8:0x00040000},F(12,24,1)+F(32,48,4),{}),
 ('hkpConvexVerticesShape',):(128,112,{8:0x00040000},F(12,24,1)+F(32,48,8)+F(68,88,3)+F(88,112,2),{80:64,104:84}),
 ('hkpCapsuleShape',):(80,64,{8:0x00040000},F(12,24,1)+F(16,32,1)+F(32,48,8),{}),
 ('hkpMoppBvTreeShape',):(112,64,{8:0x00040000},F(12,24,1),{40:20,88:52}),
 ('hkpMoppCode',):(64,48,{},F(16,16,4)+F(36,40,2),{32:32}),                                                        # +44: un byte (48 en PC)
 ('hkpStorageExtendedMeshShape',):(352,272,{8:0x00040000},F(12,24,1)+F(124,172,5)+F(144,192,8)+F(180,232,1)+F(228,296,1),{}),
 ('hkpStorageExtendedMeshShapeMeshSubpartStorage',):(144,112,{},[],{}),
 ('hkpStorageExtendedMeshShapeShapeSubpartStorage',):(64,48,{},[],{}),
 ('hkpCylinderShape',):(112,96,{8:0x00040000,24:0x3f4ccccd},F(12,24,1)+F(20,40,1)+F(32,48,16),{}),
}
# hkArray (puntero, cuantos, capacidad): 16 bytes en PC y 12 en 360
LISTAS={('hkpStorageExtendedMeshShape',):[(240,184),(256,196),(272,208),(320,240),(336,252)],
 ('hkpStorageExtendedMeshShapeMeshSubpartStorage',):[(16+16*i,8+12*i) for i in range(8)],('hkpStorageExtendedMeshShapeShapeSubpartStorage',):[(16+16*i,8+12*i) for i in range(3)]}
def malla(x,p,y,o):                                        # una TrianglesSubpart (144 -> 112)
    for a,b in((0,0),(64,36)): y[o+b:o+b+4]=x[p+a:p+a+2][::-1]+x[p+a+2:p+a+4][::-1]
    for a,b in((24,16),(32,20),(48,28),(68,40),*((124+4*i,92+4*i) for i in range(5))): y[o+b:o+b+4]=x[p+a:p+a+4][::-1]
    y[o+44:o+48]=x[p+72:p+74][::-1]+x[p+74:p+76]
def formas(x,p,y,o):                                       # una ShapesSubpart (80 -> 64)
    y[o:o+4]=x[p:p+2][::-1]+x[p+2:p+4][::-1]
    for a,b in((40,24),(44,28),*((48+4*i,32+4*i) for i in range(8))): y[o+b:o+b+4]=x[p+a:p+a+4][::-1]
MATRIZ={('hkpPhysicsData',24):(8,4),('hkpPhysicsSystem',16):(8,4),('hkpPhysicsSystem',32):(8,4),('hkpListShape',48):(32,16),('hkpStorageExtendedMeshShape',320):(8,4),('hkpStorageExtendedMeshShape',336):(8,4),('hkpStorageExtendedMeshShape',256,32):(8,4)}   # tablas de punteros
def bloques(A):
    r=sorted([(o,c) for o,c in A['obj']]+[(t,s) for s,t in A['loc']],key=lambda x:x[0]); ini=[x[0] for x in r]+[len(A['d'])]; s=[]
    for i,(o,c) in enumerate(r):
        if isinstance(c,str): k=(c,)
        else: j=max(q for q in range(len(r)) if ini[q]<=c); k=s[j][2]+(c-ini[j],)
        s.append((o,ini[i+1],k))
    return s
al=lambda n:(n+15)&~15
# superficies (campo 12 de cada forma) que conoce la 360; las que PC anadio despues (rampas del Monster y demas) pasan a la corriente
SUPERFICIES={0,1,2,5,12,13,*range(110,112),*range(120,136),140,*range(142,145),155,156,157,164,170,174,176,210}; CAMBIA_SUP={112:110,134:130,165:164}
def convierte(a,mundo=False):
    A=lee(a); d=A['d']; B=bloques(A); sal=bytearray(); nuevo={}; mapa=[]
    for i,j,k in B:
        x=d[i:j]; nuevo[i]=len(sal)
        if k in CLASES:
            p,q,fijo,cop,pt=CLASES[k]; y=bytearray(q)
            for o,v in fijo.items(): struct.pack_into('>I',y,o,v)
            for o,s in cop: y[o:o+4]=x[s:s+4][::-1]
            if k==('hkpRigidBody',):                        # campos de un byte: tipo de movimiento (3 suelto, 5 fijo), calidad...
                y[40:44]=x[72:76]; y[412:416]=x[540:544]; y[232:236]=x[352:353]+b'\x0f\xc0\0'; y[404:408]=b'\0\0\x3d'+(b'\x4c' if x[352]==5 else b'\x4d')
            if k in LISTAS:
                pt=dict(LISTAS[k])
                for s,o in LISTAS[k]:
                    for z in(4,8): y[o+z:o+z+4]=x[s+4+z:s+8+z][::-1]
            if mundo and k[0].endswith('Shape') and k[0] not in('hkpListShape','hkpStorageExtendedMeshShape'):
                v,=struct.unpack_from('>I',y,12); struct.pack_into('>I',y,12,v if v in SUPERFICIES or v>255 else CAMBIA_SUP.get(v,0))
            if k==('hkpMoppCode',): y[44]=x[48]
            if k==('hkpStorageExtendedMeshShape',): y[20:24]=x[40:44]; y[220:224]=x[288:292]; malla(x,48,y,32)
            f=lambda s,pt=pt:pt[s]
        elif k==('hkRootLevelContainer',0): n=len(x)//24; y=bytearray(12*n); f=lambda s:s//2
        elif k in MATRIZ:
            u,v=MATRIZ[k]; y=bytearray(al(sum(1 for s,*_ in A['glo'] if i<=s<j)*v)); f=lambda s,u=u,v=v:s//u*v
        elif k==('hkpRigidBody',184):                       # propiedades: clave y valor de 64 bits (con el signo del de 32)
            y=bytearray()
            for q in range(0,len(x)//16*16,16): c,z,v=struct.unpack_from('<IIi',x,q); y+=struct.pack('>IIq',c,z,v)
            f=None
        elif k==('hkpStorageExtendedMeshShape',240):
            n=len(x)//144; y=bytearray(112*n); f=None
            for q in range(n): malla(x,144*q,y,112*q)
        elif k==('hkpStorageExtendedMeshShape',256):
            n=len(x)//80; y=bytearray(64*n); f=lambda s:s//80*64+{32:20}[s%80]
            for q in range(n): formas(x,80*q,y,64*q)
        elif k==('hkpStorageExtendedMeshShape',272): y=b''.join(x[q:q+2][::-1] for q in range(0,len(x),2)); f=None      # medias
        elif k==('hkpMoppCode',32): y=x; f=None
        elif k in(('hkpStorageExtendedMeshShapeMeshSubpartStorage',16),('hkpStorageExtendedMeshShapeMeshSubpartStorage',64)): y=b''.join(x[q:q+4][::-1] for q in range(0,len(x),4)); f=None
        elif k[0]=='hkpConvexVerticesShape': y=b''.join(x[q:q+4][::-1] for q in range(0,len(x),4)); f=None
        elif k[0] in('hkRootLevelContainer','hkpPhysicsSystem','hkpRigidBody'): n=x.index(b'\0')+1; y=x[:n]+bytes(al(len(sal)+n)-len(sal)-n); f=None       # texto
        else: raise ValueError('bloque sin convertir '+repr(k))
        mapa.append((i,j,len(sal),f)); sal+=y
    sal+=bytes(al(len(sal))-len(sal))
    def src(s): i,j,n,f=next(m for m in mapa if m[0]<=s<m[1]); return n+f(s-i)
    t=[b''.join(struct.pack('>2i',src(s),nuevo[t]) for s,t in A['loc']),b''.join(struct.pack('>3i',src(s),z,nuevo[t]) for s,z,t in A['glo']),b''.join(struct.pack('>3i',nuevo[s],z,t) for s,z,t in A['vir'])]
    t=[x+b'\xff'*(al(len(x))-len(x)) for x in t]; pos=[len(sal)]
    for x in t: pos.append(pos[-1]+len(x))
    nom=bytearray(A['nom']); p=0
    while p<len(nom) and nom[p]!=0xff: nom[p:p+4]=nom[p:p+4][::-1]; p=nom.index(0,p+5)+1
    c=A['cab']; h=bytearray(c[:8]+b''.join(c[i:i+4][::-1] for i in range(8,16,4))+b'\x04\0\0\1'+b''.join(c[i:i+4][::-1] for i in range(20,40,4))+c[40:56]+c[56:60][::-1]+b''.join(c[i:i+2][::-1] for i in range(60,72,2))+bytes(len(c)-72))
    b0=len(c)+192; b1=b0+len(nom)
    for n,s in((b'__classnames__',(b0,)+(len(nom),)*6),(b'__types__',(b1,)+(0,)*6),(b'__data__',(b1,*pos,pos[-1],pos[-1]))): h+=n.ljust(19,b'\0')+b'\xff'+struct.pack('>7I',*s)+b'\xff'*16
    r=bytes(h+nom+sal)+b''.join(t); return struct.pack('>4I',0x1c,struct.unpack_from('<I',a,4)[0],len(r),0)+r   # la marca (2.o campo) no sale del contenido: se conserva
