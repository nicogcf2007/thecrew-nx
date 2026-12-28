# choques.py: cuanto se hunde cada coche al chocar. La ficha de la carroceria (BODY.Body_00) lleva una jaula de 64 puntos (y 9 del capo), cada
# uno con su sitio normal y su sitio hundido; el juego mueve la malla entre los dos. En algunos coches (C63, S7, Aileron, Agera, Mini...) el sitio
# hundido esta a pocos centimetros del normal y el golpe casi no se ve. Aqui se alarga ese recorrido, en la misma direccion, hasta lo habitual.
#   python choques.py                 lista los recorridos de todos los coches
#   python choques.py ENTRADA SALIDA  escribe la biblioteca de fichas (E26D62BE1730A8AA.bin) con los coches duros ablandados
import struct,math
ENTERO=(.065,.28); CAPO=(.10,.24); TOPE=3.6      # recorrido medio y maximo habituales, en metros; y lo mas que se alarga
MINIMO={'BodyDeform':1.6,'HoodDeform':2}        # a los que les falta menos que esto no se les toca
def _hijos(e,n):
    if e[0]==n: yield e
    for h in e[2]: yield from _hijos(h,n)
def puntos(e,g):
    """[(atributos, normal, dentro, fuera)] de una jaula"""
    r=[]
    for b in _hijos(e,g):
        for x in _hijos(b,'VerticesValue'):
            a={k:v for k,_,v in x[1]}
            if all(isinstance(a.get(k),bytes) and len(a[k])>=12 for k in('Standard','Intern','Extern')): r.append((x,)+tuple(struct.unpack('>3f',a[k][:12]) for k in('Standard','Intern','Extern')))
    return r
def recorrido(p): d=[math.dist(s,i) for _,s,i,_ in p]; return (sum(d)/len(d),max(d)) if d else (0,0)
def factor(p,meta):
    m,x=recorrido(p)
    return 1 if x<.01 else max(1,min(meta[0]/m,meta[1]/x,TOPE))
def ablanda(e):
    """cambia la ficha en su sitio; devuelve los factores (jaula, capo), 1 si no hacia falta"""
    r=[]
    for g,meta in(('BodyDeform',ENTERO),('HoodDeform',CAPO)):
        p=puntos(e,g); k=factor(p,meta) if p else 1; k=1 if k<MINIMO[g] else k; r.append(k)
        if k==1: continue
        for x,s,i,o in p:
            nuevo={'Intern':[a+(b-a)*k for a,b in zip(s,i)],'Extern':[a+(b-a)*k for a,b in zip(s,o)]}
            x[1][:]=[(n,t,struct.pack('>3f',*nuevo[n])+v[12:]) if n in nuevo else (n,t,v) for n,t,v in x[1]]
    return r
def nombre(e): return str({a:x for a,_,x in e[1]}.get('DebugName',''))
def todas(B,F,diga=lambda *a:None):
    """{id: ficha} de las carrocerias que cambian; el trafico y la policia se quedan como estan"""
    r={}
    for i,z in F.items():
        e=B.elem(z)[0]; n=nombre(e)
        if 'Vehicles.' not in n or 'Vehicles.Traffic' in n or 'Vehicles.Police' in n or not n.split('.')[-1].startswith('Body_'): continue
        k=ablanda(e)
        if k!=[1,1]: r[i]=e; diga('  %-60s jaula x%.2f capo x%.2f'%(n.split('Vehicles.')[-1],*k))
    return r
if __name__=='__main__':
    import sys; from r2up import Biblio
    a=sys.argv[1:]; B=Biblio(open(a[0] if a else 'juego/ext/global_db/E26D62BE1730A8AA.bin','rb').read()); F=B.fichas(); r=todas(B,F,print); print(len(r),'carrocerias')
    if len(a)>1:
        n=B.cambia(r); open(a[1],'wb').write(n); C=Biblio(n); G=C.fichas(); assert set(G)==set(F) and all(ablanda(C.elem(G[i])[0])==[1,1] for i in r); print('escrita y releida:',a[1])
