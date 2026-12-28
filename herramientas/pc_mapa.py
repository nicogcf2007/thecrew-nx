"""Lo que Wild Run anade al mapa, de la copia de PC a la 360 (las dos, del usuario): piezas, sectores, relieve y suelo.
  python -X utf8 herramientas/pc_mapa.py ORIGEN DESTINO     (datos de la 360, instalados; en DESTINO quedan los .fat/.dat que cambian)
generated\\World.bwo es el indice de las piezas: por paquete (world, rockies...), numero -> clase y archivo. Los sectores citan paquete y numero."""
import sys,os,glob,struct,collections,re
sys.path.insert(0,'herramientas')
import numpy as np, nombres as N, pc_a_360 as G, pc_havok as H, pc_materiales as M, pc_texturas as T, pc_sectores as S
from pc_coches import lee
from fat_cambia import indice
PCS=['pc-origen/base/','pc-origen/The Crew (Worldwide)/data_win32/','pc-origen/mapa/The Crew (Worldwide)/data_win32/']      # la primera, las zonas de antes de los parches
BWO='Project\\Road66\\generated\\World.bwo'
FUERA='voices|sounds|video|tutorial|localization|vehicles'
class Copia:
    """los archivos de una copia por su clave; manda el ultimo parche"""
    def __init__(s,fats):
        s.d={}
        for w in fats:
            for h in indice(w)[1]: s.d.setdefault(int(h,16),[]).append(w)
    def __contains__(s,c): return c in s.d
    def lee(s,c):
        for w in reversed(s.d.get(c,())):
            b=lee(w,c)
            if b: return b
def orden(w): b=os.path.basename(w)[:-4]; return (b.endswith('_patch_1'),'_patch' in b) if not b.endswith('_patch_1') else (True,True)
def pc(base=False):
    """la copia de PC con Wild Run; base=True: la de antes de los parches"""
    f=[w for d in PCS for w in glob.glob(d+'*.fat') if not re.search(FUERA,w) and os.path.exists(w[:-3]+'dat')]
    f=[w for w in f if ('_patch' in w)!=base] if base else f
    return Copia(sorted(f,key=orden))
def x360(origen): return Copia([w for w in glob.glob(origen+'/**/*.fat',recursive=True) if not re.search('voices|sounds|video|tutorial',w)])
def materiales(a,e='<'):
    from pc_trozos import tr
    t={q[0]:q for q in tr(a,e)[0]}['RMTL']; p=t[5]+20; c,=struct.unpack_from(e+'I',a,p); p+=4; r=[]
    for _ in range(c): l,=struct.unpack_from(e+'I',a,p); r.append(a[p+4:p+4+l].decode()); p+=5+l
    return r
class Piezas:
    """convierte archivos sueltos y todo lo que citan"""
    def __init__(s,p,x):
        from pc_coche import tabla_mundo
        s.p=p; s.x=x; s.t=tabla_mundo(); s.sale={}; s.avisos=[]; s.n=collections.Counter(); s.mal=set()
    def falta(s,c): return c not in s.x and c not in s.sale and c not in s.mal
    def pon(s,c,cita=''):
        """el archivo de clave C, si la 360 no lo tiene"""
        if not s.falta(c): return c not in s.mal
        a=s.p.lee(c)
        if not a: s.mal.add(c); s.avisos.append('%016X no esta en ningun lado %s'%(c,cita)); return False
        try:
            if a[:4]==b'HSEM':
                s.sale[c]=G.xbg(a); s.n['modelos']+=1
                for m in materiales(a): s.pon(N.clave(m),m)
            elif a[:4]==b'\x1c\0\0\0': s.sale[c]=H.convierte(a,True); s.n['choques']+=1
            elif a[:4]==b'TBX\0': s.sale[c]=T.xbt(a); s.n['texturas']+=1
            elif a[1:4]==b'TAM' or a[:4]==b'TAM\0': 
                q=s.sale[c]=M.material(a,s.t); s.n['materiales']+=1
                for z in re.findall(rb'(?i)graphics[^\x00-\x1f]+?[.]xbt',q): s.pon(N.clave(z.decode()),z.decode())
            else: raise ValueError('de clase desconocida '+a[:4].hex())
        except Exception as e:
            s.sale.pop(c,None); s.mal.add(c); s.avisos.append('%016X %s: %s %s %s'%(c,a[:4],type(e).__name__,e,cita)); return False
        return True
def hms(a):
    """relieve: cabecera de 21 palabras (la 6.a y la 7.a son bytes) y 259 x 259 alturas de 8 o 16 bits"""
    assert a[:4]==b'\x20\x53\x4d\x48' and len(a)-84 in(259*259,2*259*259),(a[:4],len(a))
    c=b''.join(a[i:i+4] if i in(20,24) else a[i:i+4][::-1] for i in range(0,84,4)); return c+(np.frombuffer(a,'<u2',offset=84).astype('>u2').tobytes() if len(a)-84>259*259 else a[84:])
def paquetes(b):
    """World.bwo -> (arbol, {(paquete, numero): (clase, clave del archivo, nodo)}, {paquete: lista})"""
    from fcb import Fcb,h32
    r=Fcb(b).raiz; U=lambda d:struct.unpack_from('<I',d)[0]; ID=0x11D3633A; hijo=lambda x,k:next(y for y in x[2] if y[0]==h32(k)); q={}; l={}
    for p in hijo(r,'CommonLibList')[2]:
        n=U(dict(p[1])[ID]); l[n]=hijo(p,'CommonResourceList')[2]
        for x in l[n]: d=dict(x[1]); q[n,U(d[ID])]=(U(d[h32('RscTypeID')]),struct.unpack('<Q',d[h32('PathID')])[0],x)
    return r,q,l
def sitios():
    """{clave: (que, area x, area y[, sector x, sector y])} de todo el mapa"""
    r={}
    for a in range(19):
        for b in range(11):
            g='Project\\Road66\\generated\\Area\\Area_%02d\\Area_%02d_%02d\\'%(a,a,b); r[N.clave(g+'heightmap_%02d_%02d.hms'%(a,b))]=('altura',a,b)
            for c in range(8):
                for d in range(8):
                    n='_%02d_%02d_%02d_%02d'%(a,b,c,d); h=g+'Secteur'+n+'\\'; r[N.clave(h+'Secteur'+n+'.bse')]=('sector',a,b,c,d); r[N.clave(h+'displacement'+n+'.hms')]=('relieve',a,b,c,d); r[N.clave(h.replace('generated','Base')+'BlendMap'+n+'.xbt')]=('mezcla',a,b,c,d)
    return r
def mapa(p,ant,x,diga=print,solo=lambda q:True):
    """P: PC con Wild Run; ANT: PC de antes; X: 360. Devuelve ({clave: bytes} de lo que cambia, {clave: bytes} de las piezas nuevas)"""
    import itertools
    k=N.clave(BWO); rx,qx,lx=paquetes(x.lee(k)); _,qw,_=paquetes(p.lee(k)); qb=paquetes(ant.lee(k))[1]; z=Piezas(p,x); num=itertools.count(0x3000000060000000); nuevas=set(); sale={}; n=collections.Counter()
    def hay(t,*k):
        if t==b'SIGM': return z.pon(k[0],'SIGM') and (not k[1] or z.pon(k[1],'material'))
        k=k[-2:]
        if k in qx: return True
        if k not in qw or not z.pon(qw[k][1],'%08X:%08X'%k): return False
        nuevas.add(k); return True
    otra=lambda l,i:(l,i) in qx and (l,i) not in qb
    for c,s in sorted(sitios().items(),key=lambda q:q[1]):
        if s[1:3]==(0,0) or c not in p or c not in ant or not solo(s): continue
        a,b=p.lee(c),ant.lee(c)
        if a==b: continue
        if s[0]!='sector': sale[c]=hms(a) if s[0]!='mezcla' else (lambda t:t[:12]+b'\0\0\0\1'+t[16:])(T.xbt(a,0)); n[s[0]]+=1; continue
        y=S.Sector(x.lee(c)); m=S.mezcla(y,S.Sector(b),S.Sector(a),hay,otra,lambda:next(num)); n+=m
        if any(v and q[1] in('puestos','fuera') for q,v in m.items()): sale[c]=y.escribe(); n['sectores']+=1
    for k in sorted(nuevas):
        l=lx[k[0]]; f=lambda x:struct.unpack('<I',dict(x[1])[0x11D3633A])[0]; i=next((i for i,x in enumerate(l) if f(x)>k[1]),len(l)); l.insert(i,qw[k][2])      # en orden de numero
    from pc_misiones import escribe
    if nuevas: sale[N.clave(BWO)]=escribe(rx)
    diga('mapa:',{str(a):b for a,b in n.items()},len(nuevas),'piezas nuevas',dict(z.n),'%.1f MB'%(sum(map(len,z.sale.values()))/1e6)); diga('avisos:',len(z.avisos)); [diga('  ',a) for a in z.avisos[:30]]
    return sale,z.sale
def pon(sale,piezas,origen,destino,diga=print):
    """escribe en DESTINO los .fat de ORIGEN que cambian (nunca encima: los originales pueden ser enlaces duros)"""
    from fat_cambia import cambia; import lzo1x
    for w in glob.glob(origen+'/**/*.fat',recursive=True):
        I=indice(w)[1]; m={'%016X'%c:b for c,b in sale.items() if '%016X'%c in I}
        if m: d=os.path.join(destino,os.path.relpath(w,origen)); os.makedirs(os.path.dirname(d),exist_ok=True); cambia(w,d,m,comprime=lzo1x.comprime); diga(os.path.basename(w),len(m),'archivos')
    d=os.path.join(destino,'decorado-mapa'); os.makedirs(d,exist_ok=True)
    for c,b in piezas.items(): open(os.path.join(d,'%016X.bin'%c),'wb').write(b)
if __name__=='__main__':
    if len(sys.argv)!=3: sys.exit(__doc__)
    from pc_coches import lee; ORIGEN,DESTINO=sys.argv[1:]; sys.argv=sys.argv[:1]
    pon(*mapa(pc(),pc(True),x360(ORIGEN)),ORIGEN,DESTINO)
