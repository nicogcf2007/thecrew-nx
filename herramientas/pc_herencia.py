"""Las fichas que vienen de PC solo dicen lo que cambia respecto a su padre, y muchos padres ya estaban en la 360 con los numeros de antes de Wild Run: el coche nuevo hereda los viejos
(par motor, linealidad de la direccion, ayudas, sitio de las camaras, colores del interior). Aqui cada ficha nueva de fisica, de camara y de interior lleva escrito lo que en PC vale de verdad.
  python -X utf8 herramientas/pc_herencia.py BASE.fat BASE_NUEVA.fat     (antes de pc_aero; se puede repetir). Los coches de la 360 no se tocan"""
import sys,os,collections; sys.path.insert(0,'herramientas')
from pc_biblios import dato
CLASES=('CITEntityGlobalPhysPart','CITEntityCameraConfig','CITEntityCarInteriorPattern')
# lo que no: nombres, clases que la 360 no tiene (los ajustes de camara de PC, solo los que haya traido pc_biblios) el apoyo por eje, que va con el signo cambiado (pc_aero), y la pelicula del interior en el taller, que puede no estar
FUERA={'ID','FatherArchetypeID','DebugName','ProductionNotes','ObjectType','hid_DTCTH_ClassName','ArcheSettingsID','OverloadedInteriorCamera','Type','AeroForceFront','AeroForceRear'}
def plano(e,r=(),d=None):
    """{(camino, campo): (tipo, valor)}; el camino lleva el numero de cada elemento repetido"""
    d={} if d is None else d; c=collections.Counter()
    for n,t,v in e[1]: d.setdefault((r,n),(t,v))
    for h in e[2]: plano(h,r+((h[0],c[h[0]]),),d); c[h[0]]+=1
    return d
def pon(e,ruta,n,x):
    for c,k in ruta:
        q=[h for h in e[2] if h[0]==c]
        while len(q)<=k: q.append((c,[],[])); e[2].append(q[-1])
        e=q[k]
    e[1][:]=[a for a in e[1] if a[0]!=n]+[(n,*x)]
def lista(r):
    """hasta donde llega la lista de la que es parte ese camino (None: no es de una lista)"""
    return next((r[:i] for i,(c,_) in enumerate(r) if str(c).endswith('Element')),None)
def largos(d):
    """{camino de cada lista: cuantos elementos tiene}"""
    n={}
    for r,_ in d:
        for i,(c,k) in enumerate(r):
            if str(c).endswith('Element'): n[r[:i]]=max(n.get(r[:i],0),k+1)
    return n
def hereda(padre,hija):
    """lo del padre con lo de la hija encima. Una lista de la hija manda en cuantos elementos hay: los que le sobran al padre no pasan (un Monster tiene 4 marchas y su padre 6)"""
    n=largos(hija); return {**{q:x for q,x in padre.items() if not any(q[0][:i] in n and k>=n[q[0][:i]] for i,(c,k) in enumerate(q[0]) if str(c).endswith('Element'))},**hija}
def herencia(B,F,P,de,tr,vale,diga=print):
    """-> fichas que cambian. de: las de la 360 original; vale(tipo, valor): el numero, para comparar"""
    A,Z={},{}
    def f3(i):
        if i not in Z: Z[i]=B.elem(F[i])[0] if i in F else None
        return Z[i]
    def fp(i):
        if i not in A: A[i]=tr(P[i]) if i in P else None
        return A[i]
    def todo(f,i):
        d={}
        for _ in range(20):
            e=f(i)
            if e is None: break
            d=hereda(plano(e),d); i=dato(e,'FatherArchetypeID')
        return d
    def clase(i):
        for _ in range(20):
            e=f3(i)
            if e is None: return
            v=next((v for n,t,v in e[1] if n=='ObjectType'),None)
            if v: return v
            i=dato(e,'FatherArchetypeID')
    r={}; C=collections.Counter()
    for i in sorted(F):
        if i in de or i not in P or clase(i) not in CLASES: continue
        a,b=todo(fp,i),todo(f3,i); dif=[q for q,x in a.items() if (q[1] not in FUERA or q[1]=='ArcheSettingsID' and vale(*x) in F) and q in b and b[q]!=x and vale(*b[q])!=vale(*x)]
        if not dif: continue
        L={lista(q[0]) for q in dif}-{None}; e=f3(i)
        for q in [q for q in a if q in b and q[1] not in FUERA and lista(q[0]) in L]+[q for q in dif if lista(q[0]) is None]: pon(e,*q,a[q])
        r[i]=e; C.update({'/'.join(str(c) for c,_ in q[0][1:])+' '+q[1] for q in dif})
        c=todo(f3,i); mal=[q for q in dif if vale(*c[q])!=vale(*a[q])]; assert not mal,('%x'%i,mal)
    diga('heredaban lo viejo:',len(r),'fichas'); [diga('  %4d %s'%(n,k)) for k,n in C.most_common()]; return r
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime; from r2up import Biblio; from pc_fichas import ficheros,Trad; import struct
    def vale(t,v):
        if v is None: return {5:0,6:1,7:-1}.get(t)
        if isinstance(v,str): return v
        if t&15==15 or t&15 in(8,9): return tuple(round(x,5) for x in struct.unpack('>%df'%(len(v)//4),v)) if len(v)>4 else round(struct.unpack('>f',v)[0],5)
        return int.from_bytes(v,'big',signed=len(v)<8)
    o,d=sys.argv[1:3]; R=Mo.R2[:16]; B=Biblio(c.lee(o,int(R,16))); de=Biblio(open('juego/ext/global_db/'+R+'.bin','rb').read()).fichas(); r=herencia(B,B.fichas(),ficheros(Mo.PC),de,Trad(),vale)
    if not r: sys.exit('esta base ya estaba hecha')
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,{R:B.cambia(r,[])},comprime=comprime); print('->',d)
