"""XEX sin cifrar ni comprimir con los parches de un TOML de Xenia ya aplicados.
  python xex_parcheado.py default.xex juego.bin PARCHE.toml SALIDA.xex   (PARCHE '-' = sin parches)"""
import sys,struct,tomllib,hashlib
x=bytearray(open(sys.argv[1],'rb').read());im=bytearray(open(sys.argv[2],'rb').read())
u=lambda b,o:struct.unpack_from('>I',b,o)[0]
datos,seg,n=u(x,8),u(x,16),u(x,20);h={u(x,24+8*i):u(x,28+8*i) for i in range(n)};base=u(x,seg+0x110);tam=u(x,seg+4)
assert im[:2]==b'MZ' and base==0x82000000 and len(im)<=tam,(hex(base),hex(tam),hex(len(im)))
im+=bytes(tam-len(im));c=0;vistos={}
if sys.argv[3]!='-':
    T={'be8':'>B','be16':'>H','be32':'>I','be64':'>Q','f32':'>f'}
    for p in tomllib.load(open(sys.argv[3],'rb'))['patch']:
        if not p.get('is_enabled'):continue
        for k,v in p.items():
            if isinstance(v,list):
                for e in v:
                    a=e['address'];assert a not in vistos,hex(a);vistos[a]=1
                    struct.pack_into(T[k],im,a-base,e['value']);c+=1
# ReXGlue 0.15 no traduce ldbrx/stdbrx. En este juego van en 33 parejas leer-escribir (82320148-82321A38) y el valor no se usa mas: es una copia normal, ldx/stdx
q={532:0,660:0}
for o in range(0x320000,0x322000,4):
    w=u(im,o);xo=w>>1&0x3FF
    if w>>26==31 and xo in q:struct.pack_into('>I',im,o,w&~0x7FE|{532:21,660:149}[xo]<<1);q[xo]+=1
assert q=={532:33,660:33},q
ff=h[0x3FF];assert u(x,ff)>=16
struct.pack_into('>IHHII',x,ff,16,0,1,len(im),0)      # sin cifrar, compresion basica, un bloque
open(sys.argv[4],'wb').write(bytes(x[:datos])+im)
print('parches',c,'imagen',hex(len(im)),'sha256 imagen',hashlib.sha256(im).hexdigest()[:16])
