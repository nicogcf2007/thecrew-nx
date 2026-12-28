"""Textos que piden los menus de PC (pc_hud.py) y la 360 no tiene: sin ellos sale la clave entre corchetes, «[$Mt]» en el icono de las Monster.
Cada pelicula nombra sus textos por una clave ($Fork); un archivo de los textos las une a un numero y cada idioma pone el texto de ese numero.
  python pc_claves.py ORIGEN/localization.fat DESTINO/localization.fat GUI.fat     (GUI: el de los menus ya montados; se puede repetir)"""
import os,re,struct,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from fcb import Fcb,U
CLAVES=0xB07A2AA318F14157; TX,NU,NO=0x29d6a3e8,0xbf396750,0x43e84a97; PRIMERO=60100
def numeros(b): return {dict(x[1])[NO].rstrip(b'\0').decode('latin1'):U(dict(x[1])[NU])[0] for x in Fcb(b).raiz[2]}
largo=lambda n:bytes([n]) if n<254 else b'\xff'+struct.pack('<I',n)
def anade(b,nodos):
    """nodos: [[(campo, datos)...]] al final de la lista de la raiz"""
    o,d=struct.unpack_from('<2I',b,8); assert b[16]==255; k,=struct.unpack_from('<I',b,17); n=len(nodos)
    r=b''.join(b'\0'+struct.pack('<I',TX)+bytes([len(v)])+b''.join(struct.pack('<I',c)+largo(len(x))+x for c,x in v) for v in nodos)
    c=b[:8]+struct.pack('<2I',o+n,d+n)+b'\xff'+struct.pack('<I',k+n)+b[21:]+r; z=Fcb(c); assert z.fin==len(c) and len(z.raiz[2])==k+n; return c
def pedidas(gui):
    import pc_coches as c, pc_hud as H; r=set()
    for p in H.PELIS:
        b=c.lee(gui,int(H.clave(f'ui\\it\\{p}.bwf'),16))
        for m in re.finditer(rb'(?<![ -~])(\$[A-Za-z][A-Za-z0-9_]{1,60})(?=\0)|>(\$[A-Za-z][A-Za-z0-9_]{1,60})<',b or b''): r.add((m[1] or m[2]).decode())
    return r
def textos(b): return {U(dict(h[1])[NU])[0]:dict(h[1])[TX] for h in Fcb(b).raiz[2]}
def monta(origen,gui,diga=print):
    import pc_coches as c; from fat_cambia import indice
    PL=c.D+'pc_ww/localization_patch_1.fat'; b=c.lee(origen,CLAVES); hay=numeros(b); pc=numeros(c.lee(PL,CLAVES)); q=sorted((pc[k],k) for k in pedidas(gui) if k in pc and k not in hay)
    if not q: return {}
    _,I=indice(origen); L={}
    for h,(_,es,tam,g,_) in I.items():
        if (tam if es else g)<300000 or int(h,16)==CLAVES: continue
        x=c.lee(origen,int(h,16))
        try: ya=textos(x)
        except (KeyError,struct.error): continue
        try: L[h]=x,ya,textos(c.lee(PL,int(h,16)))
        except (KeyError,TypeError,struct.error): L[h]=x,ya,{}     # un idioma que PC no tiene: en ingles
    ini=max([PRIMERO-1]+[max(t) for _,t,_ in L.values()]+list(hay.values()))+1; assert ini+len(q)<65536
    ingles=next(t for _,_,t in L.values() if t.get(pc['$D_Monster'],b'').decode('utf-16le').upper().startswith('MONSTER')); nuevo={}; n=0
    q=[(i,k) for i,k in q if i in ingles]; diga('claves nuevas:',len(q),'desde el',ini,'en',len(L),'idiomas')
    nuevo[f'{CLAVES:016X}']=anade(b,[[(NU,struct.pack('<I',ini+j)),(NO,k.encode()+b'\0')] for j,(_,k) in enumerate(q)])
    for h,(x,_,t) in L.items(): nuevo[h]=anade(x,[[(TX,t.get(i) or ingles[i]),(NU,struct.pack('<I',ini+j))] for j,(i,_) in enumerate(q)])
    return nuevo
if __name__=='__main__':
    from fat_cambia import cambia; from lzo1x import comprime
    o,d,g=sys.argv[1:4]; n=monta(o,g)
    if not n: sys.exit('no falta ninguna')
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,n,comprime=comprime); print(len(n),'archivos ->',d)
