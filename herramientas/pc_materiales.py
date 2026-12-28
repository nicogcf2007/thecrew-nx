"""Materiales .material.bin de The Crew: lee y escribe el arbol FCB, y los pasa de PC a Xbox 360 quitando los campos que la 360 no conoce."""
import struct
def _n(b,p):
    """cuenta: un byte; 0xFF = 32 bits detras; 0xFE = 32 bits detras con la distancia hacia atras a algo ya escrito -> (valor, es referencia, siguiente)"""
    v=b[p]
    return (v,False,p+1) if v<254 else (struct.unpack_from('<I',b,p+1)[0],v==254,p+5)
def lee(b):
    """cuerpo nbCF -> [tipo, [(campo, datos)...], [hijos]]"""
    assert b[:4]==b'nbCF',b[:4]
    def ob(p):
        q=p; h,ref,p=_n(b,p)
        if ref: return ob(q-h)[0],p
        t,=struct.unpack_from('<I',b,p); p+=4; v,_,p=_n(b,p); V=[]
        for _ in range(v):
            k,=struct.unpack_from('<I',b,p); p+=4; q=p; n,ref,p=_n(b,p)
            if ref: m,_,z=_n(b,q-n); V.append((k,b[z:z+m])); continue
            V.append((k,b[p:p+n])); p+=n
        H=[]
        for _ in range(h): o,p=ob(p); H.append(o)
        return [t,V,H],p
    return ob(16)
def escribe(o,ver=2):
    c=[0]
    def nn(v): assert v<254,v; return bytes([v])
    def ob(o):
        c[0]+=1; return nn(len(o[2]))+struct.pack('<I',o[0])+nn(len(o[1]))+b''.join(struct.pack('<I',k)+nn(len(d))+d for k,d in o[1])+b''.join(ob(h) for h in o[2])
    r=ob(o); return b'nbCF'+struct.pack('<3I',ver,c[0],c[0]-1)+r
CAMPO=0x5e237e06      # campo con el nombre del parametro
SIEMPRE={struct.pack('<I',0x7abb06a6)}      # AlphaTestEnabled: lo usan casi todas las plantillas de la 360, aunque de alguna solo haya un ejemplo sin el
def plantilla(b,e='>'): return struct.unpack_from(e+'I',b,12)[0]
def aprende(tabla,b):
    """apunta como son los materiales de 360: tabla[plantilla] = [cuantos, {parametro: [veces, puesto, objeto, siempre igual]}]"""
    o,_=lee(b[20:]); t=tabla.setdefault(plantilla(b),[0,{}]); t[0]+=1
    for i,h in enumerate(o[2]):
        k=next((d for c,d in h[1] if c==CAMPO),None); q=t[1].setdefault(k,[0,i,h,True]); q[0]+=1; q[3]&=q[2]==h
_k=lambda x:struct.pack('<I',x)
# el freno de la 360 no recorta por transparencia: los discos que son un dibujo recortado pasan a calcomania (ITCarPatch)
FRENO,CALCA,CLASE=0x86785340,0x7271f8fd,4294155816; A_CALCA={_k(0x4e0d5488):_k(0x3f0aa5db),_k(0xb70c80a5):_k(0x5a09fbac)}      # ColorMap, NormalMap -> ...WithState
# decorado: la version de PC cambio las clases de material del mundo (…PBR); en la 360 los mismos materiales son ITGeneric, ITLeaf y ITTrunk (comprobado con los 200 que tienen las dos)
GENERICO,HOJA,TRONCO=0x35f0c296,0x75b066c5,0xadb1e3c5; VALOR=0x2A979110
PBR={'ITPropsPBR':GENERICO,'ITCompoundPBR':GENERICO,'ITGlassPBR':GENERICO,'ITCloth':GENERICO,'ITLowResAreaNodePBR':GENERICO,'ITLeafPBR':HOJA,'ITTrunkPBR':TRONCO}
LISA=b'graphics\\landscape\\_world\\_textures\\misc\\misc_glass_01.xbt\0'
_gris=lambda d,f:struct.pack('<4f',*[min(1,max(0,v)**(1/2.2)*f) for v in struct.unpack('<3f',d[:12])],0)      # PC guarda los colores en lineal
def decorado(a,o,cl,vk):
    """un material …PBR de PC con los parametros de la clase de la 360 que le corresponde"""
    v={struct.unpack('<I',dict(h[1])[CAMPO][:4])[0]:next(d for c,d in h[1] if c==vk) for h in o[2]}; t=PBR[cl]; tex=lambda *k:next((v[x] for x in k if len(v.get(x,b''))>4),None)
    color,normal,brillo=tex(0x4E0D5488,0xF9F8B84B,0x60F1E9F1),tex(0xB70C80A5,0xBCDEE5EA,0x25D7B450),tex(0x7A6D290C,0x13199F0F,0x8A10CEB5); tinte=v.get(0xA79767ED) or v.get(0xC4C9B7AF) or struct.pack('<4f',1,1,1,0)
    if len(v.get(0xF9F8B84B,b''))<5 and 0x60F1E9F1 in v and 0x5DC0E615 in v: tinte=v[0x5DC0E615]
    r=[]; pon=lambda k,d:d and r.append([VALOR,[(CAMPO,_k(k)),(vk,d)],[]]); pon(0x7ABB06A6,v.get(0x7ABB06A6))
    if t==GENERICO:
        gris=b'graphics\\landscape\\_world\\_textures\\misc\\misc_glass_01.xbt\0'; pon(0x5BB69CCB,color or gris); pon(0x5A09FBAC,normal)
        if cl=='ITCompoundPBR' and len(v.get(0x7DECC86C,b''))>4 and color!=v.get(0x60F1E9F1): pon(0xB08127C8,tex(0x60F1E9F1)); pon(0x07C60C22,v[0x7DECC86C]); pon(0x5DC0E615,_gris(v.get(0x5DC0E615,struct.pack('<4f',1,1,1,0)),.62)); pon(0x21A62148,v.get(0x4C4E19D0))
        pon(0xC4C9B7AF,_gris(tinte,.62)); pon(0x5AFFC429,struct.pack('<2f',*((.1,32) if cl=='ITGlassPBR' else (.2,25)))); pon(0xE566285B,brillo or color or gris)
        if cl=='ITGlassPBR': pon(0x77896931,_k(1)); pon(0x00E73BF6,_k(1)); pon(0xCCB47056,struct.pack('<4f',.15,0,0,0))      # EnvMapType, BlendingType, transparencia
        pon(0x2F87F92E,b'graphics\\landscape\\_world\\_textures\\emissive\\default_back.xbt\0')
    else:
        pon(0x3F0AA5DB,color)
        if t==TRONCO: pon(0x5A09FBAC,normal)
        else: pon(0x5DC0E615,_gris(v.get(0x5DC0E615,tinte),.62)); pon(0xC4C9B7AF,_gris(tinte,.62))
    o[1]=[(c,{'ITLeafPBR':b'ITLeaf','ITTrunkPBR':b'ITTrunk'}.get(cl,b'ITGeneric')+b'\0' if c==CLASE else d) for c,d in o[1]]; o[2]=r
    c=a[:12]+_k(t)+a[16:20]; return b'\0MAT'+b''.join(c[i:i+4][::-1] for i in range(4,20,4))+escribe(o)
def material(a,tabla):
    """material de PC -> 360: fuera los parametros que la 360 no conoce y dentro los fijos que siempre lleva"""
    o,_=lee(a[20:]); t=plantilla(a,'<')
    if t==FRENO and any((CAMPO,_k(0x7abb06a6)) in h[1] and b'\1' in [d for _,d in h[1]] for h in o[2]):
        t=CALCA; a=a[:12]+_k(t)+a[16:]; o[1]=[(c,b'ITCarPatch\0' if c==CLASE else d) for c,d in o[1]]; o[2]=[[h[0],[(c,A_CALCA.get(d,d)) for c,d in h[1]],h[2]] for h in o[2]]
    cl=dict(o[1]).get(CLASE,b'').rstrip(b'\0').decode('latin1')
    if cl in PBR: return decorado(a,o,cl,next((c for h in o[2] for c,_ in h[1] if c!=CAMPO),494360628))
    if cl=='ITSimple' and not any((CAMPO,_k(0x3F0AA5DB)) in h[1] for h in o[2]):      # las fichas de las arenas son solo un color: en la 360, un ITGeneric liso (con ITSimple no se dibujan) que brilla como las luces de los garajes
        vk=next((c for h in o[2] for c,_ in h[1] if c!=CAMPO),494360628); tinte=next((d for k in(0xA79767ED,0xC4C9B7AF) for h in o[2] if (CAMPO,_k(k)) in h[1] for c,d in h[1] if c==vk),struct.pack('<4f',1,1,1,0))
        W=b'graphics\\landscape\\_world\\'; luz=W+b'landmark\\car_tuner\\maps\\misc_light_01_c.xbt\0'; brilla=struct.pack('<4f',*[max(.05,v) for v in struct.unpack('<3f',tinte[:12])],1)
        o[1]=[(c,b'ITGeneric\0' if c==CLASE else d) for c,d in o[1]]; o[2]=[[VALOR,[(CAMPO,_k(k)),(vk,d)],[]] for k,d in((0x5BB69CCB,LISA),(0xC4C9B7AF,_gris(tinte,1)),(0x5AFFC429,struct.pack('<2f',.2,25)),(0xE566285B,luz),(0x33BFB39C,b'\1'),(0x1A08223E,brilla),(0x83017384,brilla),(0x07627947,W+b'_textures\\emissive\\noise\\emissive_noise_blank.xbt\0'),(0xDE5E65DF,struct.pack('<4f',1,1,50,50)),(0x2F87F92E,W+b'_textures\\emissive\\default_back.xbt\0'),(0x00E73BF6,_k(1)))]
        c=a[:12]+_k(GENERICO)+a[16:20]; return b'\0MAT'+b''.join(c[i:i+4][::-1] for i in range(4,20,4))+escribe(o)
    if t not in tabla: raise ValueError('plantilla desconocida en 360: %08x'%t)
    n,s=tabla[t]; de=lambda h:next((d for c,d in h[1] if c==CAMPO),None)
    o[2]=[h for h in o[2] if de(h) in s or de(h) in SIEMPRE]; hay={de(h) for h in o[2]}
    for k,(c,i,h,fijo) in sorted(s.items(),key=lambda x:x[1][1]):
        if c==n and n>4 and fijo and k not in hay: o[2].insert(i,h)
    return b'\0MAT'+b''.join(a[i:i+4][::-1] for i in range(4,20,4))+escribe(o)
