"""Biblioteca de fichas de la 360 (magia 'r2UP', global_db\\E26D62BE1730A8AA): lee fichas y anade otras nuevas al final.

cabecera: magia y 5 desplazamientos: nombres, cadenas compuestas, atributos, elementos (absolutos) y raiz (desde elementos)
nombre:   byte con el bit 7 = desplazamiento en la tabla de nombres (6 bits + LEB128 si lleva el bit 6); si no, texto terminado en cero
valor:    tipo + datos. 0 cadena vacia, 5/6/7 = 0/1/-1, 0x11 nombre, 0x12 texto, 0x13 compuesta, 0x14 compuesta + texto;
          los demas: componentes<<4 | clase (a/b/c/e entero de 1/2/4/8, f decimal, 8 = 2 vec3, 9 = matriz 4x4)
elemento: deadf00d, nombre, mascara de bits (de menor a mayor peso), atributos e hijos
mascara:  hay atributos?, por cada uno (referencia?, sigue?); hay hijos?, por cada uno (referencia? | no: con tamano? si: de 3 bytes?, sigue?)"""
import struct,re
M=b'\xde\xad\xf0\x0d'
def leb(b,p):
    v=s=0
    while 1:
        c=b[p]; p+=1; v|=(c&127)<<s; s+=7
        if c<128: return v,p
def aleb(v):
    r=bytearray()
    while 1:
        r.append(v&127|(128 if v>127 else 0)); v>>=7
        if not v: return bytes(r)
class Bits:
    def __init__(s,b,p): s.b=b; s.p=p; s.k=0
    def __call__(s):
        if s.k==0: s.v=s.b[s.p]; s.p+=1
        r=s.v>>s.k&1; s.k=(s.k+1)&7; return r
def abits(l):
    r=bytearray((len(l)+7)//8)
    for i,x in enumerate(l): r[i>>3]|=x<<(i&7)
    return bytes(r)
def lista(bit,hijos):
    r=[]
    if bit():
        while 1:
            x=bit()
            if hijos and not x and bit(): x=2+bit()
            r.append(x)
            if not bit(): return r
    return r
def alista(l,hijos):
    r=[int(bool(l))]
    for i,x in enumerate(l): r+=([[0,0],[1],[0,1,0],[0,1,1]][x] if hijos else [x])+[int(i<len(l)-1)]
    return r
class Biblio:
    def __init__(s,b):
        assert b[:4]==b'r2UP'; s.b=b; s.S=struct.unpack('>5I',b[4:24]); s.R=s.S[3]+s.S[4]; s.nd={}; p=s.S[0]
        for n in b[p:s.S[1]].split(b'\0')[:-1]: s.nd.setdefault(n,p-s.S[0]); p+=len(n)+1
        s.ma={}
    def nom(s,o): return s.b[s.S[0]+o:s.b.index(b'\0',s.S[0]+o)].decode('latin1')
    def comp(s,o):
        if not o: return ''
        p,q=leb(s.b,s.S[1]+o); v,_=leb(s.b,q); return (s.comp(o-p) if p else '')+s.nom(v)
    def cad(s,p):
        b=s.b; c=b[p]
        if c&128:
            v=c&63; p+=1
            if c&64: h,p=leb(b,p); v|=h<<6
            return s.nom(v),p
        e=b.index(b'\0',p); return b[p:e].decode('latin1'),e+1
    def atr(s,p):
        b=s.b; n,q=s.cad(p); t=b[q]; q+=1; hi,lo=t>>4,t&15
        if t<=0x10: return (n,t,None),q
        if t==0x11: l,q=leb(b,q); return (n,t,s.nom(l)),q
        if t==0x12: e=b.index(b'\0',q); return (n,t,b[q:e].decode('latin1')),e+1
        if t==0x13: l,q=leb(b,q); return (n,t,s.comp(l)),q
        if t==0x14: l,q=leb(b,q); e=b.index(b'\0',q); return (n,t,s.comp(l)+b[q:e].decode('latin1')),e+1
        k=hi*{14:8,8:8,9:16,10:1,11:2,12:4,15:4}[lo]; return (n,t,b[q:q+k]),q+k
    def elem(s,p):
        """-> (nombre, [(nombre,tipo,valor)], [hijos]), fin"""
        b=s.b; assert b[p:p+4]==M,hex(p); n,p=s.cad(p+4); bit=Bits(b,p); la=lista(bit,0); lh=lista(bit,1); q=bit.p; A=[]; H=[]
        for x in la:
            if x:
                o,q=leb(b,q)
                if o not in s.ma: s.ma[o]=s.atr(s.S[2]+o)[0]
                A.append(s.ma[o])
            else: a,q=s.atr(q); A.append(a)
        for x in lh:
            if x==1: o,q=leb(b,q); H.append(s.elem(s.S[3]+o)[0]); continue
            if x>1: q+=x
            e,q=s.elem(q); H.append(e)
        return (n,A,H),q
    def raiz(s):
        """-> (posicion de la mascara, marcas de los hijos, posicion del primer hijo)"""
        n,p=s.cad(s.R+4); bit=Bits(s.b,p); assert lista(bit,0)==[]; l=lista(bit,1); return p,l,bit.p
    def fichas(s):
        """{id: posicion} de las fichas de la raiz"""
        _,l,q=s.raiz(); r={}
        for x in l:
            if x==1: o,q=leb(s.b,q); p=s.S[3]+o
            else:
                if x>1: k=int.from_bytes(s.b[q:q+x],'little'); q+=x; p=q; q+=k
                else: p=q; q=s.elem(q)[1]
            n,z=s.cad(p+4); bit=Bits(s.b,z); la=lista(bit,0)
            if la:
                lista(bit,1); z=bit.p
                if la[0]: o,_=leb(s.b,z); a=s.atr(s.S[2]+o)[0]
                else: a=s.atr(z)[0]
                if a[0]=='ID': r[{5:0,6:1,7:-1}[a[1]] if a[2] is None else int.from_bytes(a[2],'big')]=p
        return r
    def anom(s,n):
        n=n.encode('latin1'); o=s.nd.get(n)
        if o is None: return n+b'\0'
        return bytes([128|o]) if o<64 else bytes([192|o&63])+aleb(o>>6)
    def aelem(s,e):
        n,A,H=e; h=[s.aelem(x) for x in H]; m=[0 if len(x)<256 else 2 if len(x)<65536 else 3 for x in h]; r=[M,s.anom(n),abits(alista([0]*len(A),0)+alista(m,1))]
        for a,t,v in A:
            r.append(s.anom(a))
            if t in(0x11,0x12,0x13,0x14): assert not v or '\0' not in v,(a,v); r.append(b'\x12'+v.encode('latin1')+b'\0' if v else b'\0')
            else: r.append(bytes([t])+(v or b''))
        for x,k in zip(h,m): r.append((len(x).to_bytes(k,'little') if k else b'')+x)
        return b''.join(r)
    def anade(s,nuevas):
        p,l,q=s.raiz(); h=[s.aelem(x) for x in nuevas]; m=[0 if len(x)<256 else 2 if len(x)<65536 else 3 for x in h]
        return s.b[:p]+abits([0]+alista(l+m,1))+s.b[q:]+b''.join((len(x).to_bytes(k,'little') if k else b'')+x for x,k in zip(h,m))
    def cambia(s,otras,nuevas=()):
        """la biblioteca con otras fichas en lugar de las suyas, {id: elemento}, y con mas al final. Las referencias van a elementos de antes de la raiz: moverla no las toca"""
        p,l,q=s.raiz(); pos={v:k for k,v in s.fichas().items()}; m=[]; T=[]; falta=set(otras)
        def mete(e): x=s.aelem(e); k=0 if len(x)<256 else 2 if len(x)<65536 else 3; m.append(k); T.append((len(x).to_bytes(k,'little') if k else b'')+x)
        for x in l:
            a=q
            if x==1: o,q=leb(s.b,q); assert o<s.S[4]; z=s.S[3]+o
            elif x>1: z=q+x; q=z+int.from_bytes(s.b[q:z],'little')
            else: z=q; q=s.elem(q)[1]
            i=pos.get(z)
            if i in falta: falta.remove(i); mete(otras[i])
            else: m.append(x); T.append(s.b[a:q])
        assert not falta and q==len(s.b),falta
        for e in nuevas: mete(e)
        return s.b[:p]+abits([0]+alista(m,1))+b''.join(T)
if __name__=='__main__':
    import sys,time
    b=open('juego/ext/global_db/E26D62BE1730A8AA.bin','rb').read(); t=time.time(); B=Biblio(b); p,l,q=B.raiz()
    assert abits([0]+alista(l,1))==b[p:q] and B.anade([])==b; F=B.fichas(); print('fichas',len(F),'mascara de la raiz identica','%.1f s'%(time.time()-t))
    for x in sorted(F)[::700]:
        e,_=B.elem(F[x]); C=Biblio(B.anade([e])); f,z=C.elem(C.raiz()[2]+0) if 0 else (None,0)
        r=B.aelem(e); B2=Biblio(b[:B.S[1]+0]+b[B.S[1]:]+r); g,fin=B2.elem(len(b)); assert fin==len(b)+len(r)
        def pl(e): return e[0],[(a,'s' if t in(17,18,19,20) else t,v) for a,t,v in e[1]],[pl(h) for h in e[2]]
        assert pl(g)==pl(e),hex(x)
    print('ida y vuelta: bien','%.1f s'%(time.time()-t))
    i=0x786dc20; e=B.elem(F[i])[0]; assert B.cambia({})==b; C=Biblio(B.cambia({i:e},[e])); G=C.fichas(); assert len(G)==len(F) and C.elem(G[i])[0]==C.elem(G[i])[0]
    e[2][0][2].append(e[2][0][2][0]); C=Biblio(B.cambia({i:e})); G=C.fichas(); assert set(G)==set(F) and all(pl(C.elem(G[x])[0])==pl(e if x==i else B.elem(F[x])[0]) for x in list(F)[::90]+[i])
    print('sustituir: bien','%.1f s'%(time.time()-t))
