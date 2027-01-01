"""Vehiculos de PC que se quedan sin algun sonido: piden sucesos que Wild Run anadio a proyectos que la 360 ya tenia (el motor de casi todos los Drift, el petardeo al cambiar de marcha,
el claxon de las motos) y el proyecto de la 360 no los lleva. Se trae el proyecto de PC entero con otro nombre («vehicle_...» -> «wildrun_...», igual de largo) y esas fichas pasan a usarlo:
los coches de la 360 siguen con el suyo.
Ademas: 1) los coches a los que Ubisoft cambio de motor en la misma ficha (Stingray, Eldorado, Escalade, 458, Zagato) toman el de PC, y 2) los proyectos de SUBEN, los unicos motores que en PC
suenan mas fuerte que en la 360 (Mustang 2011 y 2015, Raptor y Ford GT, +5 dB; Z4, +7 dB), se cambian enteros por el de PC.
  python -X utf8 herramientas/pc_mudos.py BASE.fat VEHICULOS.fat SALIDA/      -> SALIDA/global_db.fat y SALIDA/vehicles.fat (despues de pc_humo y pc_cromados; se puede repetir)
Comprobado que, sin esto, 20 coches de Drift piden un motor que no esta. Los bancos en ADPCM se pasan a Vorbis (pc_adpcm.py)"""
import sys,os,re,struct; sys.path.insert(0,'herramientas')
def trozos(b,a=12,z=None):
    z=len(b) if z is None else z
    while a+8<=z:
        t=b[a:a+4]; l,=struct.unpack_from('<I',b,a+4)
        if t==b'LIST': yield from trozos(b,a+12,a+8+l)
        else: yield t,a+8,l
        a+=8+l+(l&1)
def sucesos(b):
    """(nombres de suceso, todos los textos: ahi estan los grupos) de un proyecto .fev, en minusculas"""
    c={t:(o,l) for t,o,l in trozos(b)}; o,_=c[b'STRR']; n,=struct.unpack_from('<I',b,o); of=struct.unpack_from('<%dI'%n,b,o+4); T=o+4+4*n
    t=[b[T+k:b.index(b'\0',T+k)].decode('latin1').lower() for k in of]; o,l=c[b'LGCY']; r=set()
    for p in range(o,o+l-60):
        y,i=struct.unpack_from('<2I',b,p)
        if y in(8,16) and 0<i<n and b[p+8:p+24].count(0)<6 and 0<=struct.unpack_from('<f',b,p+24)[0]<=8: r.add(t[i])
    return r,set(t)
def tiene(s,ev): g,_,n=ev.lower().rpartition('/'); return n in s[0] and g in s[1]
SUBEN=('sound\\vehicle_engine_ford_f150.fev','sound\\vehicle_engine_bmw_z4.fev')
renombra=lambda b: re.sub(rb'(?i)vehicle_',lambda m: b'WildRun_',b)
if __name__=='__main__':
    import pc_monta as M, pc_sonidos as S; from pc_coches import lee,D,N,X; from r2up import Biblio; from lzo1x import comprime; from fat_cambia import cambia,indice; from pc_adpcm import es_ima,pasa
    base,veh,sal=sys.argv[1:4]; R=M.R2[:16]; B=Biblio(lee(base,int(R,16))); F=B.fichas(); de=Biblio(open('juego/ext/global_db/'+R+'.bin','rb').read()).fichas(); q=S._indice(); V=indice(veh)[1]; PR=S.proyectos(); C={}; E={}
    def ficha(i):
        if i not in C: C[i]=B.elem(F[i])[0] if i in F else None
        return C[i]
    def dato(i,n,de=None):
        for _ in range(20):
            e=(de or ficha)(i)
            if e is None: return None
            a={k:v for k,t,v in e[1]}
            if isinstance(a.get(n),str) and a[n]: return a[n]
            i=int.from_bytes(a.get('FatherArchetypeID') or b'','big')
    def pc(ruta): k=N.clave(ruta.lower()); return lee(D+q[k]+'.fat',k) if k in q else None
    def proy(ruta,deq):
        if (ruta,deq) not in E:
            k=N.clave(ruta.lower()); b=pc(ruta) if deq=='pc' else lee(veh,k) if '%016X'%k in V else S360(k); E[ruta,deq]=sucesos(b) if b else None
        return E[ruta,deq]
    from pc_coches import x as EN
    FS=[f for f in X if 'sounds' in os.path.basename(f)]; IX={f:indice(f)[1] for f in FS}
    def S360(k): return next((lee(f,k) for f in FS if '%016X'%k in IX[f]),None)
    r={}; lleva={}; mal=[]; P=M.ficheros(M.PC); tr=M.Traduce(*M.diccionarios(B,[])); Z={}; wr=lambda p: p.lower().replace('\\vehicle_','\\wildrun_'); motor=lambda p: isinstance(p,str) and 'engine' in p.lower()
    def fpc(i):
        if i not in Z:
            try: Z[i]=tr(P[i]) if i in P else None
            except Exception: Z[i]=None
        return Z[i]
    def pon(i,p,ev=None,nota=''):
        e=r.get(i) or ficha(i); q={'ProjectPathId':p,**({'EventName':ev} if ev else {})}; e[1][:]=[a for a in e[1] if a[0] not in q]+[(n,0x12,v) for n,v in q.items()]; r[i]=e; print('%x %s -> %s %s'%(i,ev or '(proyecto)',p[6:],nota))
    antes={i:(dato(i,'ProjectPathId'),dato(i,'EventName')) for i in sorted(F) if any(n in('ProjectPathId','EventName') for n,_,_ in ficha(i)[1])}      # lo que pide cada una ahora, antes de tocar a sus padres
    for i,(p,ev) in antes.items():
        if not p or not ev or ev.endswith('/') or p.lower().startswith('sound\\wildrun_'): continue
        s=proy(p,'360'); z=proy(p,'pc'); p2,ev2=(dato(i,'ProjectPathId',fpc),dato(i,'EventName',fpc)) if i in P and motor(p) and 'olice' not in ev else (None,None)
        if motor(p2) and ev2 and (p2.lower(),ev2)!=(p.lower(),ev) and proy(p2,'pc') and tiene(proy(p2,'pc'),ev2):      # en PC esta ficha pide otro motor
            if proy(p2,'360') and tiene(proy(p2,'360'),ev2) and p2.lower() not in SUBEN: pon(i,p2,ev2,'(como en PC)'); continue
            n=p2 if N.clave(p2.lower()) not in EN else wr(p2); lleva[n.lower()]=p2.lower(); pon(i,n,ev2,'(como en PC)'); continue
        if p.lower() in SUBEN and 'olice' not in ev and z and tiene(z,ev): lleva[wr(p)]=p.lower(); pon(i,wr(p),ev,'(mas fuerte)'); continue
        if s and tiene(s,ev): continue
        if z and tiene(z,ev): lleva[wr(p)]=p.lower(); pon(i,wr(p),ev); continue
        nuevo=next((n for n,_ in PR.values() if ev.lower().split('/')[0].replace('opp_','') in n and proy(n,'pc') and tiene(proy(n,'pc'),ev)),None)      # el Corvette de Drift
        if not nuevo: mal.append((hex(i),p,ev)); continue
        x=nuevo if proy(nuevo,'360') and tiene(proy(nuevo,'360'),ev) else wr(nuevo)
        if x!=nuevo: lleva[x]=nuevo.lower()
        pon(i,x,ev)
    print('sin arreglo:',len(mal)); [print('  ',*m) for m in mal]
    if not r: sys.exit('nada que cambiar')
    A={}
    for x,p in lleva.items():
        m=x!=p; A['%016X'%N.clave(x)]=renombra(pc(p)) if m else pc(p)
        for k in PR[N.clave(p)][1]:
            h='%016X'%N.clave(k.replace('\\vehicle_','\\wildrun_') if m else k)
            if m or h not in V and N.clave(k) not in EN: b=pc(k); A[h]=pasa(b) if es_ima(b) else b
    A={h:b for h,b in A.items() if h not in V}
    os.makedirs(sal,exist_ok=True); print(len(r),'fichas;',len(lleva),'proyectos;',len(A),'archivos, %.1f MB'%(sum(map(len,A.values()))/1e6))
    cambia(base,sal+'/global_db.fat',{R:B.cambia(r,[])},comprime=comprime); cambia(veh,sal+'/vehicles.fat',A,anade=True); print('->',sal)
