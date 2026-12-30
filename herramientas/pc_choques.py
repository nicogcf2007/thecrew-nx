"""Destrozos: repaso final de la chapa de todos los coches (la jaula que se hunde al chocar; como va, en choques.py).
  python -X utf8 herramientas/pc_choques.py ORIGEN/global_db.fat DESTINO/global_db.fat
1. Coches de PC cuya jaula viene sin recorrido (el sitio hundido es el mismo que el normal): Pagani Zonda F y Maserati MC12. No se abollaban nunca, tampoco en PC. Se les pone
   el recorrido del coche que mas se les parece de forma, punto a punto y a su tamano.
2. Los que se hunden mucho menos de lo habitual (MX-5, GT-R, Countryman...): hasta lo habitual, con choques.ablanda. pc_monta ya lo hace, pero algunos se le escapaban.
Se puede pasar dos veces: a los que ya estan bien no los toca."""
import sys,struct,math; sys.path.insert(0,'herramientas')
import numpy as np, choques as H
JAULAS='BodyDeform','HoodDeform'
def _leida(e,g):
    p=H.puntos(e,g); return p,*(np.array([x[k] for x in p],float).reshape(-1,3) for k in(1,2,3))
def _marco(s): a,z=s.min(0),s.max(0); return (a+z)/2,np.maximum((z-a)/2,.05)
def parecido(a,b):
    """distancia media de cada punto al mas cercano del otro coche, con los dos a un mismo tamano"""
    (c,m),(d,n)=_marco(a),_marco(b); x,y=(a-c)/m,(b-d)/n; q=np.linalg.norm(x[:,None]-y[None],axis=2); return q.min(1).mean()+q.min(0).mean()+.5*np.abs(np.log(m/n)).sum()
def presta(e,molde):
    """pone en la ficha e el recorrido del molde: media de los tres puntos mas cercanos, segun lo cerca que esten"""
    for g in JAULAS:
        p,s,i,_=_leida(e,g); q,t,j,o=_leida(molde,g)
        if not p or H.recorrido(p)[1]>=.01: continue
        if not q: q,t,j,o=_leida(molde,'BodyDeform')
        (c,m),(d,n)=_marco(s),_marco(t); r=np.linalg.norm(((s-c)/m)[:,None]-((t-d)/n)[None],axis=2)
        for k,(x,*_) in enumerate(p):
            l=np.argsort(r[k])[:3]; w=1/(r[k][l]+.02)**2; w/=w.sum(); nuevo={'Intern':s[k]+(w[:,None]*(j-t)[l]).sum(0)*m/n,'Extern':s[k]+(w[:,None]*(o-t)[l]).sum(0)*m/n}
            x[1][:]=[(a,b,struct.pack('>3f',*nuevo[a])+v[12:]) if a in nuevo else (a,b,v) for a,b,v in x[1]]
def cristales(e): return sum(1 for _ in H._hijos(e,'GlassesValue'))
def repasa(B,F,diga=print):
    """{id: ficha} de las carrocerias que cambian. Las motos (sin cristales), el trafico y la policia, como estan"""
    todos={}
    for i,z in F.items():
        e=B.elem(z)[0]; n=H.nombre(e)
        if any(x in n for x in('Vehicles.Traffic','Vehicles.Police','Giant_Truck')) or not H.puntos(e,'BodyDeform') or not cristales(e): continue
        todos[i]=e
    ceros=[i for i,e in todos.items() if H.recorrido(H.puntos(e,'BodyDeform'))[1]<.01]; buenos={i:_leida(e,'BodyDeform')[1] for i,e in todos.items() if i not in ceros and len(H.puntos(e,'HoodDeform'))>=9}; r={}
    for i in ceros:
        s=_leida(todos[i],'BodyDeform')[1]; m=min(buenos,key=lambda k:(parecido(s,buenos[k]),k)); presta(todos[i],todos[m]); r[i]=todos[i]
        diga('  %x no se hundia: como %x %s'%(i,m,H.nombre(todos[m]).split('Vehicles.')[-1]),'-> %.3f / %.2f m, capo %.3f / %.2f m'%(*H.recorrido(H.puntos(todos[i],'BodyDeform')),*H.recorrido(H.puntos(todos[i],'HoodDeform'))))
    for i,e in todos.items():
        k=H.ablanda(e)
        if k!=[1,1]: r[i]=e; diga('  %x %s jaula x%.2f capo x%.2f'%(i,H.nombre(e).split('Vehicles.')[-1],*k))
    return r
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from r2up import Biblio
    X,Z=sys.argv[1:3]; h=Mo.R2[:16]; B=Biblio(c.lee(X,int(h,16))); F=B.fichas(); r=repasa(B,F); b=B.cambia(r); C=Biblio(b); G=C.fichas(); assert set(G)==set(F) and not repasa(C,G,lambda *a:0)
    import os; os.makedirs(os.path.dirname(Z) or '.',exist_ok=True); Mo.cambia(X,Z,{h:b},comprime=Mo.comprime); print(len(r),'carrocerias retocadas en',Z)
