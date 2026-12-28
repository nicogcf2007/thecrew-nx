"""Las preparaciones de Wild Run (Monster, Drift, Drag) son modelos aparte (pc_todo.py) y el juego solo entrega un articulo si en las tablas va a nombre del coche: aqui se les pone todo lo suyo.
  python -X utf8 herramientas/pc_duenos.py BASE.fat BASE_NUEVA.fat     (al final: despues de pc_todo, pc_biblios y pc_monster; se puede repetir)
  python -X utf8 herramientas/pc_duenos.py --partida BASE_NUEVA.fat PARTIDA.gameSave SALIDA.gameSave     (a los que ya estaban entregados les pone la pintura y las piezas de serie que les falten)
- Pintura: cada copia lleva la carta de colores del coche del que sale, con numeros propios (sin esto salen sin color: rojos). Las filas que pc_todo quito al original se le devuelven.
- Carroceria e interior de las copias cuyo original tampoco esta en la 360 (RT35, BRZ, Fiat 500): pasan a su nombre (sin esto salen sin paragolpes, aletas ni capo)."""
import os,sys,struct; sys.path.insert(0,'herramientas')
import pc_tablas as Tb
from pc_moto import filas
from pc_fichas import ent
NUEVO,FIN,PINTURAS=0x7e20000,0x7e30000,0x7e38000; SERIE=0x37568e; VESTIDOS=(0x7938315,0x7938316,0x7938317); COLOR=31
def num(t,v): return int.from_bytes(v,'big') if t&15==12 and v else {5:0,6:1,7:2**64-1}.get(t,-1)
def huecos(e): return [num(t,v) for k,t,v in e[1] if k=='ContainedItemsListValue']+[x for h in e[2] for x in huecos(h)]
def citas(e): return {num(t,v) for k,t,v in e[1] if t==28}.union(*map(citas,e[2]))
def cambia_huecos(e,n):
    """el kit con los articulos de n (viejo -> nuevo)"""
    return (e[0],[(k,*ent(n[num(t,v)])) if k=='ContainedItemsListValue' and num(t,v) in n else (k,t,v) for k,t,v in e[1]],[cambia_huecos(h,n) for h in e[2]])
def duenos(B,F,saca,pc,diga=print):
    """saca(tabla), pc(tabla): el archivo de esa tabla en la base y en la copia de PC. Devuelve fichas cambiadas, nuevas y tablas"""
    T={}; col={}; val=lambda f,i:struct.unpack_from('>Q',f,16*i+8)[0]
    def pon(f,i,v): g=bytearray(f); struct.pack_into('>Q',g,16*i+8,v); return bytes(g)
    for t in('Item','Color','CarInteriorPattern','VehicleConfig'): _,_,c,f=Tb.lee(saca(t)); T[t]=f; col[t]=[x[0].lower() for x in c]
    kit={val(f,0):val(f,1) for f in T['VehicleConfig']}; cita={k:huecos(B.elem(F[k])[0]) for k in kit if k in F}; todo={k:citas(B.elem(F[k])[0]) for k in cita}; copias={m:k for k,m in kit.items() if NUEVO<=m<FIN and k==m+1}; otras,nuevas={},[]
    # carroceria e interior
    for t in('Item','CarInteriorPattern'):
        q=col[t].index('modelid'); z=col[t].index('dressid') if 'dressid' in col[t] else None; usan={}; n=0
        for k,h in todo.items(): [usan.setdefault(i,set()).add(k) for i in h]
        for j,f in enumerate(T[t]):
            u=usan.get(val(f,0),())
            if len(u)!=1: continue
            k=next(iter(u)); m=kit[k]
            if m not in copias or val(f,q) in(m,2**64-1): continue
            if z is not None and val(f,z) not in VESTIDOS+(SERIE,): continue
            f=pon(f,q,m); T[t][j]=pon(f,z,SERIE) if z is not None else f; n+=1; diga('  %s %x -> %x'%(t,val(f,0),m))
        diga(t,n,'filas a nombre de su copia')
    # pintura
    _,_,c,f=Tb.lee(pc('Color')); p=[x[0].lower() for x in c].index('modelid'); de={val(x,0):val(x,p) for x in f}; q=col['Color'].index('modelid'); C=[]; n=0
    for f in T['Color']:
        i=val(f,0)
        if PINTURAS<=i<PINTURAS+0x1000: continue
        if i in de and NUEVO<=val(f,q)<FIN: f=pon(f,q,de[i]); n+=1
        C.append(f)
    carta={}; [carta.setdefault(val(f,q),[]).append(f) for f in C]; diga('Color:',n,'filas devueltas a su coche'); mas=[]
    for m,k in sorted(copias.items()):
        h=cita[k]; mio=h[COLOR]
        if PINTURAS<=mio<PINTURAS+0x1000: diga('  %x ya tenia su pintura'%m); return None
        l=carta.get(de.get(mio),[]); n={}
        assert l and len(l)<=32,'%x'%m
        for j,f in enumerate(l):
            i=val(f,0); x=PINTURAS+32*((m-NUEVO)//16)+j
            assert x not in F and i in F,'%x %x'%(x,i)
            e=B.elem(F[i])[0]; nuevas.append((e[0],[(a,*ent(x)) if a=='ID' else (a,b,c) for a,b,c in e[1]],e[2])); n[i]=x; mas.append(pon(pon(f,0,x),q,m))
        otras[k]=cambia_huecos(B.elem(F[k])[0],n)
    T['Color']=sorted(C+mas,key=lambda f:val(f,0)); diga('Color:',len(mas),'colores propios para',len(copias),'copias')
    return otras,nuevas,{Tb.TABLAS[t][0]:filas(saca(t),lambda c:True,lambda f,c,t=t:T[t]) for t in('Item','Color','CarInteriorPattern')}
PARTIDA={18:'m_frontBumperSlot',19:'m_rearBumperSlot',20:'m_skirtsSlot',21:'m_sideMirrorSlot',22:'m_rearWingSlot',23:'m_motorHoodSlot',27:'m_frontFenderSlot',28:'m_rearFenderSlot',COLOR:'m_carColorSlot1',32:'m_carColorSlot2'}
def partida(B,F,b,diga=print,serie={}):
    """los huecos vacios (-1) de las copias, con lo de su kit; en los demas coches (serie: coche -> kit de serie), solo la pintura. Lo que el jugador haya cambiado se queda"""
    import re
    def coche(m):
        x=m[0]; i=int(re.search(rb'm_carModelID="(\d+)"',x)[1])
        copia=NUEVO<=i<FIN and i+1 in F; k=i+1 if copia else serie.get(i)
        if k not in F: return x
        h=huecos(B.elem(F[k])[0]); h[32]=h[32] if 0<=h[32]<2**63 else h[COLOR]; n=0
        for j,a in PARTIDA.items():
            if (copia or 'Color' in a) and 0<h[j]<2**63: x,k=re.subn(a.encode()+rb'="18446744073709551615"',a.encode()+b'="%d"'%h[j],x); n+=k
        if n: diga('  %x: %d huecos'%(i,n))
        return x
    return re.sub(rb'<VehiclesElement>.*?</VehiclesElement>',coche,b,flags=re.S)
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime; from r2up import Biblio
    if sys.argv[1]=='--partida':
        o,e,d=sys.argv[2:5]; B=Biblio(c.lee(o,int(Mo.R2[:16],16))); g=lambda f,i:struct.unpack_from('>Q',f,16*i+8)[0]; x=partida(B,B.fichas(),open(e,'rb').read(),serie={g(f,1):g(f,0) for f in Tb.lee(c.lee(o,int(Tb.TABLAS['VehicleConfig'][0],16)))[3] if g(f,2)==SERIE}); open(d,'wb').write(x); sys.exit()
    o,d=sys.argv[1:3]; R=Mo.R2[:16]; B=Biblio(c.lee(o,int(R,16))); h=lambda t:Tb.TABLAS[t][0]
    r=duenos(B,B.fichas(),lambda t:c.lee(o,int(h(t),16)),lambda t:open(Mo.PC+h(t)+'.bin','rb').read())
    if not r: sys.exit('esta base ya estaba hecha')
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,{R:B.cambia(r[0],r[1]),**r[2]},comprime=comprime); print('fichas nuevas',len(r[1]),'->',d)
