"""Ultimo paso de Wild Run: une las misiones, el decorado y el mapa en los archivos que lee la consola.
  python -X utf8 herramientas/pc_todo.py     ORIGEN BASE                      vehiculos
  python -X utf8 herramientas/pc_misiones.py BASE MISIONES --todas --mapa     misiones
  python -X utf8 herramientas/pc_junta.py    BASE MISIONES DESTINO [CACHE]    esto; con CACHE guarda ahi el mapa convertido (tarda) y otra vez lo usa
BASE debe tener todos los .fat/.dat del juego (los que pc_todo.py no cambia, enlazados). En DESTINO solo quedan los que cambian."""
import sys,os,math,collections
def fijas(lista,s,x,diga=print):
    """pone en los sectores S (y los que falten, de la copia X) piezas sueltas: [(malla o #CLAVE, x, y, z, angulos en grados)]. Se ven siempre, tambien fuera de la mision. Van sin choque (el segundo numero, 0): con uno que no exista, el sector no acaba de cargar"""
    import nombres as N, pc_sectores as S
    por=collections.defaultdict(list)
    for f in lista: a,b=int(f[1]//6144),int(f[2]//6144); por[a,b,int(f[1]%6144//768),int(f[2]%6144//768)].append(f)
    for q,l in por.items():
        c=N.clave(S.nombre(*q)); y=S.Sector(s.get(c) or x.lee(c))
        if y.max<y.min: y.min=y.max=l[0][3]
        for m,X,Y,Z,gx,gy,gz in l:
            k=(b'SIGM',int(m[1:],16) if m[0]=='#' else N.clave(m),0); t=math.radians(gz)/2; u=lambda v:round(v*32767)&0xffff; h=lambda v,p:round((v-p-384)*32767/384)&0xffff
            y.g.setdefault(k,[(None,b'',[])])[0][2].append((h(X,q[0]*6144+q[2]*768),h(Y,q[1]*6144+q[3]*768),Z,6553,0,0,u(math.sin(t)),u(math.cos(t)),b'\x80\0\0\0',()))
        s[c]=y.escribe()
    diga('piezas sueltas:',len(lista),'en',len(por),'sectores')
REGIONES='centralplains cityfarwest citycentralplains citycentralplains2 citynewengland citysouthatlantic citysouthpacific deepsouth farwest greatcanyon midatlantic newengland northpacific rockies southatlantic southpacific'.split()
def viajeras(s,deco,x,diga=print):
    """lo que citan las piezas y modelos nuevos y solo esta en el archivo de una region: el juego solo abre el de la region donde esta el coche, y con una cosa sin encontrar la mision no acaba de cargar. {clave: archivo}, para startchunk"""
    import re,nombres as N,pc_sectores as S
    from pc_mapa import materiales
    lisa=x.lee(N.clave('graphics\\landscape\\_world\\landmark\\car_tuner\\maps\\tire_hq01_nm.xbt')); lisa=lisa[:0x5C]+bytes.fromhex('8080000000000000fc00fc0000000000')*((len(lisa)-0x5C)//16)      # un relieve plano
    fuera=lambda c:c in x and all(os.path.basename(w)[:-4] in REGIONES for w in x.d[c]); sale={}; hecho=set(); n=collections.Counter()
    def cita(a):
        try:
            if a[:4]==b'HSEM': return [(N.clave(m),m) for m in materiales(a,'>')]
        except Exception as e: diga('sin leer un modelo:',e); return []
        return [(N.clave(t.decode()),t.decode()) for t in re.findall(rb'(?i)graphics[^\x00-\x1f]+?[.]xbt',a)] if b'.xbt' in a else []
    def mira(c,m=''):
        if c in hecho: return
        if c not in x:
            if '%016X'%c not in deco and m.lower().endswith(('_n.xbt','_nm.xbt')): hecho.add(c); sale[c]=lisa; n['relieves que no estan en ningun lado']+=1
            return
        hecho.add(c); a=x.lee(c)
        if not a: return
        if fuera(c): sale[c]=a; n[a[:4]]+=len(a)
        if a[:4]!=b'\0\0\0\x1c':
            for q in cita(a): mira(*q)
    for a in deco.values():
        for q in cita(a): mira(*q)
    for c,b in s.items():
        if b[:4]!=b'SCTR': continue
        y=S.Sector(b); a=x.lee(c); v=set(S.Sector(a).g) if a else set()
        for k in y.g:
            if k[0]==b'SIGM' and k not in v:
                for q in k[1:]: mira(q)
    diga('de una region a todas:',len(sale),'archivos',dict(n)); return sale
if __name__=='__main__':
    if len(sys.argv) not in(4,5): sys.exit(__doc__)
    BASE,MIS,D=sys.argv[1:4]; K=sys.argv[4] if len(sys.argv)>4 else None; sys.path[:0]=['herramientas']; sys.argv=sys.argv[:1]
    import glob,pickle,lzo1x
    from pc_mapa import mapa,pc,x360; import nombres as N
    from fat_cambia import cambia,indice
    if K and os.path.exists(K): s,z=pickle.load(open(K,'rb'))
    else:
        s,z=mapa(pc(),pc(True),x360(BASE))
        if K: pickle.dump((s,z),open(K,'wb'))
    deco={os.path.basename(q)[:16]:open(q,'rb').read() for q in glob.glob(MIS+'/decorado/*.bin')}; deco.update({'%016X'%c:b for c,b in z.items()})
    l=[(q[0],)+tuple(map(float,q[1:])) for q in(f.split() for f in open(MIS+'/decorado/fichas.txt'))] if os.path.exists(MIS+'/decorado/fichas.txt') else []
    if l and 'SIN_FIJAS' not in os.environ: fijas(l,s,x360(BASE))
    deco.update({'%016X'%c:b for c,b in viajeras(s,deco,x360(BASE)).items() if '%016X'%c not in deco})
    suyos={os.path.relpath(w,MIS):w for w in glob.glob(MIS+'/**/*.fat',recursive=True)}; todos={os.path.relpath(w,BASE):w for w in glob.glob(BASE+'/**/*.fat',recursive=True)}
    for r,w in sorted({**todos,**suyos}.items()):
        d=os.path.join(D,r); I=indice(w)[1]; m={'%016X'%c:b for c,b in s.items() if '%016X'%c in I}
        if 'startchunk' in w: m.update(deco)
        if not m and r not in suyos: continue
        if not m and r in todos and os.path.samefile(w,todos[r]): continue
        os.makedirs(os.path.dirname(d),exist_ok=True)
        if m: cambia(w,d,m,anade=True,comprime=lzo1x.comprime); print(r,len(m),'archivos',os.path.getsize(d[:-3]+'dat')//1000000,'MB',flush=True); continue
        for e in('dat','fat'):
            if os.path.exists(d[:-3]+e): os.remove(d[:-3]+e)
            os.link(w[:-3]+e,d[:-3]+e)
        print(r,'enlace',flush=True)
