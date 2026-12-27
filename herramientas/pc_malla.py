"""Geometria de un .xbg (seccion LODS y SKND) en PC (little) y 360 (big).
  python -X utf8 herramientas/pc_malla.py RUTA...   compara las dos versiones"""
import sys,struct
from pc_trozos import depc,dex,tr
def lods(d,e):
    T={t[0]:t for t in tr(d,e)[0]}; p=T['LODS'][5]+20; fin=T['LODS'][5]+T['LODS'][2]; L=[]
    def u(n=1):
        nonlocal p
        r=struct.unpack_from(f'{e}{n}I',d,p); p+=4*n; return r[0] if n==1 else r
    for _ in range(u()):
        q={'dist':struct.unpack_from(e+'f',d,p)[0]}; p+=4
        q['vb']=[u(4) for _ in range(u())]; q['dib']=[u(6) for _ in range(u())]
        n=u(); p=(p+15)&~15; q['v']=(p,n); p+=n
        n=u(); p=(p+15)&~15; q['i']=(p,n); p+=2*n; L.append(q)
    return L,p,fin
if __name__=='__main__':
    for n in sys.argv[1:]:
        print('##',n[18:])
        for s,d,e in(('pc ',depc(n),'<'),('360',dex(n),'>')):
            L,p,f=lods(d,e); print(' ',s,'acaba',p,'de',f)
            for q in L: print('    dist %.4g vb %s dib %s bytes %s indices %s  %s'%(q['dist'],q['vb'],q['dib'][:9],q['v'],q['i'],struct.unpack_from(e+'12H',d,q['i'][0])))
