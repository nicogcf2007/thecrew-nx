"""Materiales .material.bin de The Crew: lee y escribe el arbol FCB, y los pasa de PC a Xbox 360 quitando los campos que la 360 no conoce."""
import struct,re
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
INTERIOR,LUJO,PARCHE,LLANTA=0x870a9c99,0x2fd9f000,0x7271f8fd,0x89ecaaea
MASCARA={}     # mascara -> esa misma textura de reflejo, cuando PC no dejo brillo de otra clase (pc_texturas.brilla)
F0={}          # textura de color -> la que lleva el reflejo del metal: la 360 no la conoce y pc_texturas.metal las funde
_M=lambda x:b'graphics\\vehicles\\common_maps\\'+x+b'.xbt\0'
# PC cambio el mapa de brillo de estos por su relieve: sin el, el cuero refleja como un espejo (salpicadero del X6 M). El de la 360, y su color si lleva
BRILLO=((re.compile(rb'leather',re.I),_M(b'leather\\leather_01_g'),_M(b'leather\\leather_01_c')),(re.compile(rb'plastic_01_g_n',re.I),_M(b'all\\plastic_01_g'),_M(b'all\\plastic_01_c')),(re.compile(rb'alcantara_n',re.I),_M(b'velvet\\alcantara_s'),None),
  (re.compile(rb'belt_(seat_)?nm',re.I),_M(b'all\\belt_seat_g'),None),(re.compile(rb'grid_circle_nm',re.I),_M(b'grid\\grid_circle_s'),None),(re.compile(rb'pbr_carbon_n',re.I),_M(b'all\\carbon_occ'),None))
NORMAL=re.compile(rb'_n(m|mp|rm)?[.]xbt$',re.I)
def de_pc(o,t,f0=None):
    """lo que PC llama de otra manera o guarda aparte, a como lo lleva la 360 (sacado de los 900 materiales de interior que tienen las dos).
    f0(ruta) -> color medio de una textura de PC"""
    cp=lambda h:struct.unpack('<I',next((d for c,d in h[1] if c==CAMPO),b'\0'*4)[:4])[0]; vk=next((c for h in o[2] for c,_ in h[1] if c!=CAMPO),494360628)
    v={cp(h):next((d for c,d in h[1] if c==vk),b'') for h in o[2]}; tex=lambda k:v[k] if len(v.get(k,b''))>4 else None
    def pon(k,d):
        o[2]=[h for h in o[2] if cp(h)!=k]+[[VALOR,[(CAMPO,_k(k)),(vk,d)],[]]]; v[k]=d
    if t in(INTERIOR,LUJO):
        nm,br=tex(0xb5f0e982),tex(0xb70c80a5)
        if br and NORMAL.search(br[:-1]):
            for r,g,col in BRILLO:
                if r.search(br):
                    nm=nm or br; br=g
                    if col and not tex(0x3f0aa5db): pon(0x3f0aa5db,col); 0xa79767ed in v and pon(0xa79767ed,struct.pack('<4f',*[min(1,x*1.33) for x in struct.unpack('<3f',v[0xa79767ed][:12])],0))
                    break
            else: nm,br=nm or br,None
        c4=struct.unpack('<4f',v[0xc415efb7]) if len(v.get(0xc415efb7,b''))==16 else None; ac=struct.unpack('<4f',v[0xacc49935]) if len(v.get(0xacc49935,b''))==16 else None
        if not br and 0xe566285b not in v and c4 and ac and sum(c4[:3])/3<.35: pon(0xacc49935,struct.pack('<4f',min(ac[0],max(.03,sum(c4[:3])/3)),ac[1],ac[2]*.6,0 if c4[3]<.7 else ac[3]*.5))      # sin mapa que lo tape, el brillo que dice PC
        if t==LUJO and 0x5a09fbac not in v: pon(0x5a09fbac,nm or b'\0')      # sin relieve, lo que lo lleva no se dibuja (el aro del volante del 300 SLR)
        if br and 0xe566285b not in v: pon(0xe566285b,br)
        if 0xaa246c9f not in v:
            if 0x93857c2a in v: pon(0xaa246c9f,v[0x93857c2a][:8]+bytes(8))
            elif 0x25832f31 in v: pon(0xaa246c9f,v[0x25832f31])
        for a,b in((0x557b902e,0x894264f3),(0x20ce050d,0x95529a39)):
            if t==LUJO and a in v and b not in v: pon(b,v[a])
    if t in(INTERIOR,LUJO,PARCHE,LLANTA) and 0x73319310 in v:      # PC pinta los metales de negro y les da el color en el reflejo; la 360, de gris con brillo
        dif=struct.unpack('<4f',v[0xa79767ed]) if len(v.get(0xa79767ed,b''))==16 else None; re_=tex(0x27bb7987); col=tex(0x3f0aa5db); hay=False
        if re_ and col:
            F0.setdefault(col[:-1].decode().lower(),re_[:-1].decode().lower()); hay=True; ac=struct.unpack('<4f',v[0xacc49935]) if len(v.get(0xacc49935,b''))==16 else None
            if t==PARCHE and ac and not any(ac[2:]) and tex(0x07c60c22): MASCARA.setdefault(tex(0x07c60c22)[:-1].decode().lower(),re_[:-1].decode().lower()); pon(0xacc49935,struct.pack('<4f',1,64,.5,.6))
        else:
            m=f0(re_[:-1].decode()) if re_ and f0 else struct.unpack('<4f',v[0xc415efb7])[:3] if len(v.get(0xc415efb7,b''))==16 else None
            if m and sum(m)/3>.35 and (dif is None and not col or dif and max(dif[:3])<.12):
                q=.2 if t in(INTERIOR,LUJO) else .3; pon(0xa79767ed,struct.pack('<4f',*[min(1,(dif[i] if dif else 0)+q*m[i]) for i in range(3)],0)); hay=True; pul=struct.unpack('<4f',v[0xc415efb7])[3] if len(v.get(0xc415efb7,b''))==16 else 0
                if t==PARCHE and sum(m)/3>.55 and pul>.85: r,pot,s,w=struct.unpack('<4f',v[0xacc49935]) if len(v.get(0xacc49935,b''))==16 else (0,64,0,0); pon(0xacc49935,struct.pack('<4f',max(r,1),pot or 64,max(s,.3),max(w,.6)))      # cromado: como las rejillas y tubos cromados de la 360
        if hay and len(v.get(0xacc49935,b''))==16 and not any(struct.unpack('<4f',v[0xacc49935])[2:]): pon(0xacc49935,struct.pack('<4f',.03,64,.5,.2))
def material(a,tabla,f0=None):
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
    de_pc(o,t,f0); n,s=tabla[t]; de=lambda h:next((d for c,d in h[1] if c==CAMPO),None)
    o[2]=[h for h in o[2] if de(h) in s or de(h) in SIEMPRE]; hay={de(h) for h in o[2]}
    for k,(c,i,h,fijo) in sorted(s.items(),key=lambda x:x[1][1]):
        if c==n and n>4 and fijo and k not in hay: o[2].insert(i,h)
    return b'\0MAT'+b''.join(a[i:i+4][::-1] for i in range(4,20,4))+escribe(o)
