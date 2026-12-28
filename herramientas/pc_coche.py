"""Pasa un coche entero de la copia de PC de The Crew a los datos de Xbox 360 (los dos, del usuario).
  python -X utf8 herramientas/pc_coche.py mazda\\rx7 [otro\\coche ...] CARPETA_SALIDA
Deja en CARPETA_SALIDA un HASH16.bin por archivo nuevo; despues: fat_cambia.cambia(vehicles.fat, destino, nuevos, anade=True)"""
import sys,os,re,struct,pickle,collections
sys.path.insert(0,'herramientas')
from pc_coches import depc,dex,lee,D,pc,x as en360,nx,N
from pc_trozos import tr
import pc_a_360 as G,pc_texturas as T,pc_materiales as M,pc_havok as H
def rmtl(a,e='<'):
    t={q[0]:q for q in tr(a,e)[0]}['RMTL']; p=t[5]+20; c,=struct.unpack_from(e+'I',a,p); p+=4; r=[]
    for _ in range(c): l,=struct.unpack_from(e+'I',a,p); r.append(a[p+4:p+4+l].decode()); p+=5+l
    return r
def tabla(cache='herramientas/.materiales-360.pkl'):
    if os.path.exists(cache): return pickle.load(open(cache,'rb'))
    t={}; vis=set()
    for f in sorted(k for k in nx if k.endswith('.xbg') and '\\vehicles\\' in k and '\\stickers' not in k and N.clave(k) in en360):
        b=dex(f)
        for m in rmtl(b,'>') if b else ():
            if m not in vis and N.clave(m) in en360: vis.add(m); d=dex(m); d and M.aprende(t,d)
    pickle.dump(t,open(cache,'wb')); return t
def tabla_mundo(cache='herramientas/.materiales-mundo.pkl'):
    """la de los coches y ademas las plantillas de los materiales del decorado de la 360"""
    if os.path.exists(cache): return pickle.load(open(cache,'rb'))
    from pc_coches import X; from fat_cambia import indice
    t={}
    for w in X:
        if re.search('voices|sounds|video|tutorial|localization|vehicles|_db',w): continue
        for h,v in indice(w)[1].items():
            if v[2]>4000 or v[1] and v[1]>4000: continue
            b=lee(w,int(h,16))
            if b and b[:4]==b'\0MAT' and t.get(M.plantilla(b),(0,))[0]<400: M.aprende(t,b)
    t.update(tabla()); pickle.dump(t,open(cache,'wb')); return t
def rutas(coche):
    """archivos de un coche de PC cuyos nombres no estan en la 360: se prueban los finales de ruta de los demas coches"""
    f=set(); m0=coche.split('\\')[1]; base='graphics\\vehicles\\'+coche+'\\'; r=set()
    for k in nx:
        m=re.match(r'graphics\\vehicles\\[^\\]+\\([^\\]+)\\(.+)',k.lower())
        if m: f|={m[2],m[2].replace(m[1],m0)}
    return {base+x for x in f if N.clave(base+x) in pc}
def coche(ruta):
    return convierte({n:n for n in {k for k in nx if '\\'+ruta+'\\' in k and N.clave(k) in pc}|rutas(ruta)})
def saca(q):
    """archivo de PC por su nombre o por su numero"""
    c=q if isinstance(q,int) else N.clave(q); return lee(D+pc[c][0]+'.fat',c) if c in pc else None
def convierte(archivos,mundo=False):
    """archivos: {nombre en la 360: nombre o numero en PC}. Devuelve {'HASH16': (nombre, bytes)} con lo que la 360 no tiene, y los avisos"""
    s={}; av=[]; mt=collections.OrderedDict(); tx=collections.OrderedDict(); t=tabla_mundo() if mundo else tabla(); falta=lambda n:N.clave(n) not in en360
    def pon(n,f):
        try: s['%016X'%N.clave(n)]=(n,f())
        except Exception as e: av.append('%s: %s %s'%(n,type(e).__name__,e))
    for n in sorted(archivos):
        a=saca(archivos[n])
        if n.endswith('.xbg'):
            for m in rmtl(a): mt[m]=1
            if falta(n): pon(n,lambda:G.xbg(a,n))
        elif n.endswith('.hkx') and falta(n): pon(n,lambda:H.convierte(a,mundo))
        elif n.endswith('.xbt'): tx[n]=archivos[n]
        elif n.endswith('.bac') and falta(n): pon(n,lambda:a)
    for m in mt:
        if not falta(m): continue
        if N.clave(m) not in pc: av.append('material que no esta en ningun lado: '+m); continue
        pon(m,lambda:M.material(depc(m),t,lambda n:T.medio(saca(n)) if saca(n) else None)); q=s.get('%016X'%N.clave(m))
        if q:
            for z in re.findall(rb'(?i)graphics[^\x00-\x1f]+?[.]xbt',q[1]): tx.setdefault(z.decode().lower(),z.decode().lower())
    for z,o in tx.items():
        if not falta(z): continue
        a=saca(o)
        if not a: av.append('textura que no esta en ningun lado: '+z); continue
        pon(z,lambda:textura(z,a))
    return s,av
def textura(z,a):
    """la textura z de PC (a) como la lleva la 360"""
    b=T.xbt(a,cambia=funde(z)); return T.goma(b) if T.GOMA.search(z) else b
def funde(z):
    """lo que hay que sumarle a una textura de PC de su textura de reflejo, que la 360 no tiene"""
    for t,f in((M.F0,T.metal),(M.MASCARA,T.brilla)):
        r=t.get(z.lower()); r=saca(r) if r else None
        if r: return f(r)
def repasa(fat,destino):
    """rehace los materiales de coche ya convertidos que hay en un vehicles.fat y las texturas que piden, sin tocar lo demas"""
    from fat_cambia import indice
    t=tabla(); f0=lambda n:T.medio(saca(n)) if saca(n) else None; os.makedirs(destino,exist_ok=True); hay=indice(fat)[1]; n=[0,0]; tx=set(); rel=lambda z:re.findall(rb'(?i)graphics[^\x00-\x1f]+?[.]xbt',z)
    def pon(h,b): open(os.path.join(destino,h+'.bin'),'wb').write(b)
    for h,v in hay.items():
        i=int(h,16)
        if i in en360 or i not in pc or v[2]>4000 or v[1] and v[1]>4000: continue
        b=lee(fat,i)
        if not b or b[:4]!=b'\0MAT' or M.plantilla(b) not in(M.INTERIOR,M.LUJO,M.PARCHE,M.LLANTA): continue
        try: q=M.material(saca(i),t,f0)
        except (ValueError,TypeError) as e: print('  aviso %s: %s'%(h,e)); continue
        if q!=b: pon(h,q); n[0]+=1; tx|={z.decode().lower() for z in rel(q)}
    for z in sorted(tx|set(M.F0)|set(M.MASCARA)):
        h='%016X'%N.clave(z)
        if N.clave(z) in en360 or h in hay and z not in M.F0 and z not in M.MASCARA: continue
        a=saca(z)
        if a: pon(h,textura(z,a)); n[1]+=1
        else: print('  aviso: no esta',z)
    print('materiales: %d, texturas: %d'%tuple(n))
if __name__=='__main__' and sys.argv[1]=='--repasa': repasa(*sys.argv[2:4])
elif __name__=='__main__':
    d=sys.argv[-1]; os.makedirs(d,exist_ok=True)
    for r in sys.argv[1:-1]:
        s,av=coche(r.lower()); c=collections.defaultdict(lambda:[0,0])
        for h,(n,b) in s.items(): open(os.path.join(d,h+'.bin'),'wb').write(b); q=c[n.split('.',1)[1]]; q[0]+=1; q[1]+=len(b)
        print(r,{k:'%d (%d KB)'%(v[0],v[1]//1024) for k,v in c.items()}); [print('  aviso',a) for a in av]
