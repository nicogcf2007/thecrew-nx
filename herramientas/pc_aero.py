"""Apoyo aerodinamico de los coches que vienen de PC. La 360 suma a la carga de cada rueda -coeficiente*v2: con los numeros de PC (positivos = apoyo) el aire los levanta en vez de
apretarlos. En los de drag (100/250 kg a 100 km/h) la goma de atras se queda sin peso a 175 km/h: no pasan de ahi y se cruzan. Aqui se les cambia el signo por eje, solo a las fichas de
fisica de los vehiculos nuevos; las que use tambien un coche de la 360 se quedan como estan.
  python -X utf8 herramientas/pc_aero.py BASE.fat BASE_NUEVA.fat     (al final, despues de pc_duenos y pc_herencia; se puede repetir)"""
import sys,os,struct; sys.path.insert(0,'herramientas')
from pc_biblios import dato,num,pon
MOTOS=0x7e10000; EJES=('AeroForceFront','AeroForceRear')
def real(t,v): return {5:0.,6:1.,7:-1.}.get(t) if v is None else struct.unpack('>f',v)[0] if t==31 else float(int.from_bytes(v,'big',signed=True))
def busca(e,n):
    for k,t,v in e[1]:
        if k==n: return num(t,v)
    return next((x for x in (busca(h,n) for h in e[2]) if x is not None),None)
def aero(e): return {n:real(t,v) for p in e[2] if p[0]=='GlobalPhysPart' for h in p[2] if h[0]=='Aero' for n,t,v in h[1]}
def apoyo(B,F,suyas,diga=print):
    """-> fichas que cambian. suyas(i): la ficha i no es de la 360"""
    E={}
    def ficha(i):
        if i not in E: E[i]=B.elem(F[i])[0] if i in F else None
        return E[i]
    def hereda(i,n):
        for _ in range(20):
            e=ficha(i)
            if e is None: return 0.
            a=aero(e)
            if n in a: return a[n]
            i=dato(e,'FatherArchetypeID')
        return 0.
    fis={}
    for k in F:      # los kits que no son de la 360: las preparaciones (7e2xxx1) y los coches nuevos
        if not suyas(k): continue
        m=dato(ficha(k),'CarModelUID')
        if not m or m<0: continue
        for n in('PhysParamMin','PhysParamMax'):
            i=busca(ficha(k),n)
            if i in F: fis.setdefault(i,set()).add(m)
    for m in range(MOTOS,MOTOS+0x1000,0x100):      # las motos de pc_moto: la fisica en +60, +62 y +63
        for i in(m+0x60,m+0x62,m+0x63):
            if i in F: fis.setdefault(i,set()).add(m)
    otras={}
    for i,q in sorted(fis.items()):
        v=[hereda(i,n) for n in EJES]
        if not any(x>0 for x in v): continue
        if not suyas(i): diga('  %x es de la 360: se queda'%i,['%x'%m for m in q]); continue
        otras[i]=v,q
    r={}
    for i,(v,q) in otras.items():
        e=ficha(i)
        for n,x in zip(EJES,v): pon(e,'GlobalPhysPart/Aero',n,(31,struct.pack('>f',-abs(x))))
        r[i]=e; diga('  %x %s: %g/%g'%(i,' '.join('%x'%m for m in sorted(q)),*[-abs(x) for x in v]))
    diga('apoyo aerodinamico:',len(r),'fichas de',len({m for _,q in otras.values() for m in q}),'coches'); return r
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime; from r2up import Biblio
    o,d=sys.argv[1:3]; R=Mo.R2[:16]; B=Biblio(c.lee(o,int(R,16))); de=Biblio(open('juego/ext/global_db/'+R+'.bin','rb').read()).fichas(); r=apoyo(B,B.fichas(),lambda i:i not in de)
    if not r: sys.exit('esta base ya estaba hecha')
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,{R:B.cambia(r,[])},comprime=comprime); print('->',d)
