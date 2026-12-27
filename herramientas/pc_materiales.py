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
def material(a,tabla):
    """material de PC -> 360: fuera los parametros que la 360 no conoce y dentro los fijos que siempre lleva"""
    o,_=lee(a[20:]); t=plantilla(a,'<')
    if t==FRENO and any((CAMPO,_k(0x7abb06a6)) in h[1] and b'\1' in [d for _,d in h[1]] for h in o[2]):
        t=CALCA; a=a[:12]+_k(t)+a[16:]; o[1]=[(c,b'ITCarPatch\0' if c==CLASE else d) for c,d in o[1]]; o[2]=[[h[0],[(c,A_CALCA.get(d,d)) for c,d in h[1]],h[2]] for h in o[2]]
    if t not in tabla: raise ValueError('plantilla desconocida en 360: %08x'%t)
    n,s=tabla[t]; de=lambda h:next((d for c,d in h[1] if c==CAMPO),None)
    o[2]=[h for h in o[2] if de(h) in s or de(h) in SIEMPRE]; hay={de(h) for h in o[2]}
    for k,(c,i,h,fijo) in sorted(s.items(),key=lambda x:x[1][1]):
        if c==n and n>4 and fijo and k not in hay: o[2].insert(i,h)
    return b'\0MAT'+b''.join(a[i:i+4][::-1] for i in range(4,20,4))+escribe(o)
