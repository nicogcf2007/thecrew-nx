"""Arboles FCB ('nbCF') de The Crew, solo lectura. nodo = (tipo, [(campo, datos)...], [hijos]); los nombres van como crc32."""
import struct,sys,zlib
sys.setrecursionlimit(20000)
U=struct.Struct('<I').unpack_from
def h32(n): return zlib.crc32(n.encode('latin1'))
class Fcb:
    """una referencia a objeto es su numero de orden en el archivo; una referencia a dato cuenta bytes hacia atras"""
    def __init__(s,b): s.b=b; s.t=[]; s.raiz,s.fin=s._ob(16)
    def _n(s,p):
        v=s.b[p]
        return (v,0,p+1) if v<254 else (U(s.b,p+1)[0],v==254,p+5)
    def _ob(s,p):
        b=s.b; h,r,p=s._n(p)
        if r: return s.t[h],p
        V=[]; H=[]; o=(U(b,p)[0],V,H); s.t.append(o); v,r,p=s._n(p+4); assert not r
        for _ in range(v):
            k=U(b,p)[0]; p+=4; q=p; n,rr,p=s._n(p)
            if rr: m,r3,x=s._n(q-n); assert not r3; V.append((k,b[x:x+m])); continue
            V.append((k,b[p:p+n])); p+=n
        for _ in range(h): x,p=s._ob(p); H.append(x)
        return o,p
ENT,ID=h32('Entity'),h32('ID')
def fichas(f):
    """numero -> ficha. Las entidades (0x20000000 en la mitad alta) comparten numero con alguna ficha: gana la ficha"""
    r=[(dict(x[1])[ID],x) for x in f.raiz[2] if x[0]==ENT and ID in dict(x[1])]; return {U(i)[0]:x for i,x in sorted(r,key=lambda y:y[0][4:8] in(b'',b'\0\0\0\0'))}
