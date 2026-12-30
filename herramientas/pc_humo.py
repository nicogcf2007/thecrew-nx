"""Mas humo de goma al derrapar en asfalto, a medio camino entre la 360 y Wild Run.
PC cambio el efecto de derrape de su asfalto (ficha 3018141: 7864CAC -> 79381B6): en vez de un emisor de 20 bocanadas por segundo que duran 0,8 s lleva cuatro (60, 30, 30 y 7,5 por
segundo; 0,6, 0,75, 2 y 4 s) del doble de tamano. Entero son nueve veces mas bocanadas, demasiado para la consola: aqui se le da mas al emisor de la 360, con las mismas texturas.
  python -X utf8 herramientas/pc_humo.py ORIGEN.fat DESTINO.fat [CUANTO]      (ORIGEN no se toca; CUANTO: 0 como la 360, 1 lo normal)"""
import sys,os,struct; sys.path.insert(0,'herramientas')
from r2up import Biblio
ASFALTO,EMISOR=0x3018141,0x783f60b        # la superficie, y el emisor del polvo de goma (E_CTCT_Player_DRIFT_ROAD_DUST), del que hereda el de la entrada
real=lambda x: (31,struct.pack('>f',x))
def busca(e,ruta):
    for c in ruta.split('/'): e=next(h for h in e[2] if h[0]==c)
    return e
def curva(e,ruta,puntos):        # los puntos (sitio, valor) de una curva; lo demas de cada punto, como estaba
    k=next(h for h in busca(e,ruta)[2] if h[0]=='Keys'); a=k[2][0][2][0][1]
    k[2][:]=[('KeysElement',[],[('KeysValue',[(n,*(real(x) if n=='Time' else real(y) if n=='Value' else (t,v))) for n,t,v in a],[])]) for x,y in puntos]
def pon(B,F,k=1.):
    m=lambda a,b: a+(b-a)*k; s=B.elem(F[ASFALTO])[0]; e=B.elem(F[EMISOR])[0]; d='Contact/Player/Drift/DriftElement/DriftValue/'
    curva(s,d+'Rate',[(m(5.5,3.5),0),(m(6,5),1),(30,m(1,1.5))])        # cuanto suelta segun los metros por segundo que patina: que tambien echen humo las de atras
    for q in('SizeX','SizeY'): curva(s,d+q,[(6,m(.5,.9)),(88,m(.8,1.1))])
    curva(e,'Emitter/Emission/Rate/Value',[(0,m(20,30))])
    curva(e,'Particle/LifeTime/Value',[(.5,m(.8,1.35))]); curva(e,'Particle/LifeTime/Variance',[(.5,m(0,.2))])
    curva(e,'Particle/Rendering/Birth/Alpha',[(.5,m(.6,.85))])
    return {ASFALTO:s,EMISOR:e}
if __name__=='__main__':
    import pc_monta as M; from pc_coches import lee; from lzo1x import comprime; from fat_cambia import cambia
    o,d=sys.argv[1:3]; R=M.R2[:16]; B=Biblio(lee(o,int(R,16))); F=B.fichas(); os.makedirs(os.path.dirname(d) or '.',exist_ok=True)
    cambia(o,d,{R:B.cambia(pon(B,F,float(sys.argv[3]) if len(sys.argv)>3 else 1.),[])},comprime=comprime); print('->',d)
