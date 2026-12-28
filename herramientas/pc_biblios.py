"""Completa las bibliotecas de fisica de la base de la 360 con lo que trae la de PC. El juego no busca la goma, el agarre ni el ajuste de carroceria por su ficha, sino en estas
listas; si no estan deja los valores del constructor, y con ellos la goma divide por cero y no da nada de agarre lateral (los Monster, los de drift y los de drag iban siempre rectos).
  python -X utf8 herramientas/pc_biblios.py ORIGEN.fat DESTINO.fat      (ORIGEN no se toca; vale para una base ya convertida)
Las fichas nuevas heredan de padres que la 360 tiene con otros valores: lo que cambie por eso se escribe en la propia ficha."""
import sys,os; sys.path.insert(0,'herramientas')
from pc_fichas import Trad,ficheros,ent
from r2up import Biblio
from fcb import h32
GOMAS,AGARRES,CARROCERIAS,SUPERFICIES=0x1cf23,0x1cf35,0x1029b91,0x1cf2c
PLANTILLA,MUNDO=0x23544f7,0x7b966        # camaras del camion gigante de la 360 (la forma que tiene que llevar la ficha) y las de todos los coches
CAMARAS=(0x792c395,0x792c3e3)        # las que PC da a los Monster (7 m atras y 1,8 de alto) y a los de drag
DE_COCHE=tuple(range(0x792bf61,0x792bf67))        # las de los demas, por tipo de coche; quien las usa lo dice pc_herencia.py
COPIAS=0x7e3f000        # copias con numero nuevo de los agarres que PC cambio de goma y la 360 sigue usando con la suya (1df24 -> 7935737)
CITA=h32('ArcheSettingsID')
num=lambda t,v: {5:0,6:1,7:-1}.get(t) if v is None else int.from_bytes(v,'big') if isinstance(v,bytes) else None
def dato(e,c,falta=0): return next((num(t,v) for n,t,v in e[1] if n==c),falta)
def lista(e): return next((h for h in e[2] if h[0]=='Elements'),None)
def citas(e): return [dato(h,'ElementsValue') for h in lista(e)[2]]
def plano(e,r='',d=None):
    d={} if d is None else d
    for h in e[2]:
        for n,t,v in h[1]: d[r+h[0],n]=(t,v)
        plano(h,r+h[0]+'/',d)
    return d
def pon(e,ruta,n,x):
    for c in ruta.split('/'):
        h=next((h for h in e[2] if h[0]==c),None)
        if h is None: h=(c,[],[]); e[2].append(h)
        e=h
    e[1][:]=[a for a in e[1] if a[0]!=n]+[(n,*x)]
def valores(e,n): return [num(t,v) for k,t,v in e[1] if k==n]+[x for h in e[2] for x in valores(h,n)]
def llantas_libres(B,F):
    """las preparaciones salen de fabrica con una llanta que su coche tiene prohibida (RT35 Drift): la 360 se queda esperandola en "Cargando". Se les quita esa lista"""
    q={}
    for i in F:
        if not(0x7e20000<=i<0x7e30000) or i&15: continue
        e=B.elem(F[i])[0]; k=B.elem(F[i+1])[0] if i+1 in F else None; L=valores(e,'RimsBlackListsValue')
        if not k or not L: continue
        def hueco(x,r=''): return ([num(t,v) for n,t,v in x[1] if n=='ContainedItemsListValue'] if r=='RimStyleSlot' else [])+[y for h in x[2] for y in hueco(h,h[0] if h[0].endswith('Slot') else r)]
        ll=hueco(k); malas=[x for x in L if x in F and set(ll)&set(valores(B.elem(F[x])[0],'RimsValue'))]
        if malas: q[i]=(e[0],e[1],[h for h in e[2] if h[0]!='RimsBlackLists'])
    return q
def completa(B,F,P,tr=None,R=None,diga=print):
    """-> (fichas de la 360 que cambian, fichas nuevas); R: las que ya se van a anadir por otro lado"""
    tr=tr or Trad(); R=R or {}; otras={}; nuevas={}; T={}
    def pc(i):
        if i not in T: T[i]=tr(P[i]) if i in P else None
        return T[i]
    def x360(i): return nuevas.get(i) or R.get(i) or (B.elem(F[i])[0] if i in F else None)
    def todo(f,i):      # la ficha con lo que hereda
        d={}; n=0
        while i and i>0 and n<20:
            e=f(i)
            if e is None: break
            d={**plano(e),**d}; i=dato(e,'FatherArchetypeID'); n+=1
        return d
    def trae(i,como=None,padre=None):
        k=como or i
        if x360(k): return
        e=pc(i); p=padre or dato(e,'FatherArchetypeID'); e=(e[0],[a if a[0] not in('ID','FatherArchetypeID') else (a[0],*ent(k if a[0]=='ID' else p)) for a in e[1]],[h for h in e[2]])
        if p>0 and not x360(p): trae(p)
        nuevas[k]=e; a,b=todo(pc,i),todo(x360,k)
        for (r,n),x in a.items():
            if b.get((r,n))!=x: pon(e,r,n,x)
    def suma(l,ids):
        if not ids: return
        e=otras.get(l) or B.elem(F[l])[0]; lista(e)[2].extend(('ElementsElement',[('ElementsValue',*ent(i))],[]) for i in ids); otras[l]=e
    for l in(GOMAS,CARROCERIAS,SUPERFICIES):
        ya=set(citas(B.elem(F[l])[0])); n=[i for i in citas(pc(l)) if i not in ya and pc(i)]
        for i in n: trae(i)
        suma(l,n); diga('  biblioteca %x: %d mas'%(l,len(n)))
    ya=set(citas(B.elem(F[AGARRES])[0])); n=[]; par=lambda d:(num(*d.get(('Params','TireModelID'),(5,None))),num(*d.get(('Params','PhysMaterialID'),(5,None)))); hay={par(todo(x360,i)) for i in ya}; copia={}
    for i in citas(pc(AGARRES)):
        if not pc(i): continue
        g=par(todo(pc,i))
        if g in hay: continue
        hay.add(g)
        if i in F:
            k=COPIAS+len(copia); assert k not in F and k not in P; copia[i]=k; trae(i,k,copia.get(dato(pc(i),'FatherArchetypeID')))
        else: k=i; trae(i,None,copia.get(dato(pc(i),'FatherArchetypeID')))
        n.append(k)
    suma(AGARRES,n); diga('  agarres por superficie: %d mas, %d de ellos copias'%(len(n),len(copia)))
    # Camaras: la ficha de PC no se puede traer tal cual (nombra clases que la 360 no tiene y el coche no termina de cargar) pero todos sus valores existen
    def vacia(e): return (e[0],[a for a in e[1] if a[0]=='hid_DTCTH_ClassName'],[vacia(h) for h in e[2]])
    usan={i:next(x for x in CAMARAS if dato(pc(i),'ArcheSettingsID')==x) for i,p in P.items() if (i in F or i in R) and CITA in dict(p[1]) and int.from_bytes(dict(p[1])[CITA],'little') in CAMARAS}
    for k in CAMARAS+DE_COCHE:
        if k in F or k not in P: continue
        e=('Entity',[('ID',*ent(k)),('FatherArchetypeID',*ent(MUNDO))],vacia(B.elem(F[PLANTILLA])[0])[2]); nuevas[k]=e; a,b=todo(pc,k),todo(x360,MUNDO)
        for (r,n),x in a.items():
            # La cercana de los coches de calle: Wild Run puso delante una camara rigida (Follow1) y dejo la de siempre como Follow3, igual que la de la 360: se aparta a un
            # lado al derrapar (SideOffset) y cabecea al acelerar. Aqui solo cabe una y va la de siempre
            if k in DE_COCHE and r.split('/')[0]=='Follow1Settings': continue
            if (r,n) in b and b[r,n]!=x and n not in('Indice','hid_DTCTH_ClassName'): pon(e,r,n,x)
    for i,k in usan.items():
        e=R.get(i) or B.elem(F[i])[0]; e=(e[0],[a for a in e[1] if a[0]!='ArcheSettingsID']+[('ArcheSettingsID',*ent(k))],e[2])
        if i in R: R[i]=e
        else: otras[i]=e
    diga('  camaras propias: %d coches'%len(usan))
    for i,e in llantas_libres(B,F).items(): otras[i]=(lambda z:(z[0],z[1],[h for h in z[2] if h[0]!='RimsBlackLists']))(otras.get(i,e))
    return otras,nuevas
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime
    o,d=sys.argv[1:3]; R=Mo.R2[:16]; B=Biblio(c.lee(o,int(R,16))); F=B.fichas(); a,n=completa(B,F,ficheros(Mo.PC)); os.makedirs(os.path.dirname(d),exist_ok=True)
    cambia(o,d,{R:B.cambia(a,[n[i] for i in sorted(n)])},comprime=comprime); print('fichas nuevas',len(n),'->',d)
