"""Colores de los coches que vienen de PC, en la escala de la 360. La version de PC rehizo la pintura (luz distinta): sus colores valen casi el doble que los de la 360 para el mismo tono y
tiene un solo material metalizado donde la 360 tiene cinco, segun lo claro que sea el color. Copiados tal cual, los coches salen de un color encendido, sin sombras ni reflejos.
La conversion sale de los 613 colores que estan en las dos versiones con otro numero (error medio, 0,046). Las tapicerias, al reves: la 360 lleva las oscuras mas claras.
Tambien las barras de la ficha (velocidad, aceleracion, frenado, manejo): cada una es la medida del coche entre un minimo y un maximo, y los de PC son otros porque alli hay coches mas
extremos. Con los suyos, un coche de PC salia peor que uno de la 360 con las mismas medidas.
  python -X utf8 herramientas/pc_pintura.py BASE.fat BASE_NUEVA.fat     (al final, despues de pc_duenos, y una sola vez: las tapicerias se aclararian otra vez)"""
import sys,os,struct; sys.path.insert(0,'herramientas')
from pc_fichas import dec
from pc_biblios import dato
# los metalizados de la 360 por lo claro del canal mas alto (los de sus 480 colores): 01 muy oscuro ... 05 muy claro
MATERIAL=((.205,0x6f0be23),(.29,0x6f0be24),(.37,0x6f0be22),(9,0x6f0be20))
DE_PC={0x57df776}      # el metalizado de PC (el cromado, el mate... son los mismos en las dos)
MATE=0x57df774
LISA=0x79387c9         # la pintura lisa de PC, que la 360 no tiene: alli son metalizados, y en sombra los rojos se van a negro
# el juego no carga una ficha de material que no conozca (queda el de fabrica, sin barniz): la lisa ocupa el quinto metalizado, y los que lo usaban pasan al cuarto (con la luz de PC los
# cinco se ven igual). SITIO: su numero para la luz (OverburnID). El 15 es el de las ventanas de los edificios: brillo pequeno y fuerte. luz_pc.py lo conoce
QUINTO,CUARTO,SITIO=0x6f0be21,0x6f0be20,15
LISO=[float(x) for x in os.environ.get('LISO','.52 1').split()]      # su color: ganancia y exponente
PC='pc-origen/ext/global_db_patch_1/734E9B272C67528F.bin'
TELAS={'Color_SeatInner','Color_SeatBorder','Color_Dashboard01','Color_Dashboard02'}
# (medida con la barra a 0, medida con la barra llena): en la 360 y en PC, sacadas de los 428 coches que estan en las dos, exactas
BARRAS={('SpecRoadValue','SpecAccel'):((19.02,8.408),(16.98,6.464)),('SpecRoadValue','SpecBraking'):((64.64,15.3),(53.22,15.64)),
    ('SpecRoadValue','SpecHandling'):((1.096,3.685),(1.137,5.483)),('SpecRoadValue','SpecTopSpeed'):((144.9,400.2),(154.6,556.)),
    ('SpecTrailValue','SpecAccel'):((20.3,11.47),(19.18,7.193)),('SpecTrailValue','SpecBraking'):((106.6,27.86),(114.8,20.58)),('SpecTrailValue','SpecTopSpeed'):((140.1,280.2),(25.57,380.7)),
    ('SpecOffroadValue','SpecAccel'):((21.36,12.32),(19.83,8.491)),('SpecOffroadValue','SpecBraking'):((61.14,23.4),(116.8,20.59)),('SpecOffroadValue','SpecTopSpeed'):((89.,249.3),(39.24,376.2))}
# el manejo en tierra y en campo se midio de otra manera: el reparto de esos mismos coches (de decimo en decimo) en PC y en la 360
REPARTO={'SpecTrailValue':((0,.024,.028,.03,.033,.035,.038,.044,.06,.086,1),(0,.069,.114,.155,.184,.247,.31,.373,.427,.458,1)),
    'SpecOffroadValue':((0,.013,.021,.0211,.022,.0221,.029,.0291,.041,.057,1),(0,.117,.165,.202,.235,.281,.332,.373,.44,.499,.979))}
def num(t,v):
    if t in(5,6,7): return {5:0.,6:1.,7:-1.}[t]
    if v is None: return None
    if t==31 and len(v)==4: return struct.unpack('>f',v)[0]
    if t in(0x1a,0x1b,0x1c): return float(int.from_bytes(v,'big',signed=True))
def vec(t,v):
    n,k=t>>4,t&15
    if v is None or n not in(3,4): return None
    if k==15: return struct.unpack('>%df'%n,v)
    if k in(10,11): z=k-9; return tuple(float(int.from_bytes(v[i*z:i*z+z],'big',signed=True)) for i in range(n))
def color(c):
    """RampColor de PC -> 360"""
    r=c[:3]; m=max(r); f=lambda x:max(0.,.563*x-.075*x*x-.225*m+.149*m*m+.074)
    return tuple(map(f,r))+tuple(c[3:])
def tela(c): return tuple(min(1.,x+.08,.745*x+.12) for x in c[:3])+tuple(c[3:])
def cambia_campos(e,f):
    """el elemento con f(nombre,vector) en sus campos de color; None: se queda"""
    n=[]
    for k,t,v in e[1]:
        c=vec(t,v) if isinstance(k,str) else None; x=f(k,c) if c else None; n.append((k,*dec(struct.pack('<%df'%len(x),*x),len(x))) if x else (k,t,v))
    return e[0],n,[cambia_campos(h,f) for h in e[2]]
def barras(e,dentro=None):
    """la ficha con sus Spec*Value en la escala de la 360"""
    n=[]; c={k:num(t,v) for k,t,v in e[1]} if dentro else {}
    for k,t,v in e[1]:
        x=c.get(k); q=k[:-5] if isinstance(k,str) and k.endswith('Value') else ''
        if x is not None and q=='SpecHandling' and dentro in REPARTO:
            a,b=REPARTO[dentro]; i=next(i for i in range(1,len(a)) if x<=a[i] or i==len(a)-1); x=b[i-1]+(b[i]-b[i-1])*(min(x,1)-a[i-1])/(a[i]-a[i-1])
        elif x is not None and (dentro,q) in BARRAS:
            a,b=BARRAS[dentro,q]; m=c.get(q+'Stat') or b[0]+x*(b[1]-b[0]); x=(m-a[0])/(a[1]-a[0])
        else: n.append((k,t,v)); continue
        n.append((k,31,struct.pack('>f',min(1,max(0,x)))))
    return e[0],n,[barras(h,h[0] if h[0] in('SpecRoadValue','SpecTrailValue','SpecOffroadValue') else None) for h in e[2]]
def campo(e,n):
    for k,t,v in e[1]:
        if k==n: return t,v
    return next((x for x in (campo(h,n) for h in e[2]) if x),None)
def pon_material(e,x):
    """en el elemento que lleva el color; si lo heredaba, se le escribe"""
    a=[(k,t,v) for k,t,v in e[1] if k!='MaterialID']
    if any(k=='RampColor1' for k,_,_ in a): a.append(('MaterialID',*x))
    return e[0],a,[pon_material(h,x) for h in e[2]]
def pinturas(B,F,suyas,diga=print):
    """-> fichas que cambian. suyas(i): la ficha i no es de la 360"""
    from pc_fichas import ent
    r={}; n=t=s=0
    def material(i):
        for _ in range(12):
            if i not in F: return None
            e=B.elem(F[i])[0]; m=campo(e,'MaterialID')
            if m: return int.from_bytes(m[1],'big') if m[1] else None
            i=dato(e,'FatherArchetypeID')
    for k in F:
        if not suyas(k): continue
        e=B.elem(F[k])[0]; c=campo(e,'hid_DTCTH_ClassName')
        if c and c[1]=='CItemUserDatasPartCarColor':
            q=campo(e,'RampColor1')
            if not q or vec(*q) is None or material(k) not in DE_PC|{MATE}: continue
            a=vec(*q); b=color(a); e=cambia_campos(e,lambda n,c:color(c) if n in('RampColor1','RampColor2') else None)
            r[k]=e if material(k)==MATE else pon_material(e,ent(next(i for x,i in MATERIAL if max(b[:3])<x))); n+=1
        elif any(campo(e,x) for x in TELAS):
            x=cambia_campos(e,lambda n,c:tela(c) if n in TELAS else None)
            if x!=e: r[k]=x; t+=1
        elif c and c[1]=='CItemPhysPartDrivingHelps':
            x=barras(e)
            if x!=e: r[k]=x; s+=1
    diga('pinturas:',n,'tapicerias:',t,'barras:',s); return r
def lisas(B,F,P,hechas={},diga=print):
    """-> las pinturas lisas de PC, tambien las de los coches de la 360, con el color de PC. P: las fichas de PC; hechas: las que ya cambio pinturas()"""
    from pc_fichas import ent,h32
    r={}; M,C=h32('MaterialID'),h32('RampColor1'); n=c=d=0; h=[]; E=lambda k:hechas.get(k) or B.elem(F[k])[0]
    def busca(o,k):
        return next((v for a,v in o[1] if a==k),None) or next((x for x in (busca(c,k) for c in o[2]) if x),None)
    def material(i):
        for _ in range(12):
            if i not in F: return None
            e=E(i); m=campo(e,'MaterialID')
            if m: return int.from_bytes(m[1],'big') if m[1] else None
            i=dato(e,'FatherArchetypeID')
    for k in F:
        e=E(k); q=campo(e,'hid_DTCTH_ClassName')
        if not q or q[1]!='CItemUserDatasPartCarColor' or not campo(e,'RampColor1'): continue
        m,a=(busca(P[k],x) for x in (M,C)) if k in P else (None,None)
        if m and a and int.from_bytes(m[:4],'little')==LISA:
            a=struct.unpack('<%df'%(len(a)//4),a); a=tuple(min(1.,LISO[0]*x**LISO[1]) for x in a[:3])+a[3:]
            r[k]=pon_material(cambia_campos(e,lambda n,c:a[:len(c)] if n=='RampColor1' else None),ent(QUINTO)); n+=1
        elif material(k)==QUINTO: r[k]=pon_material(e,ent(CUARTO)); c+=1
        elif not campo(e,'MaterialID') and material(k): h.append((k,e,material(k)))
    for k,e,m in h:      # los que heredan el material de uno que ha cambiado: el suyo de antes, escrito
        i=dato(e,'FatherArchetypeID')
        for _ in range(12):
            if i in r and campo(r[i],'MaterialID'): r[k]=pon_material(e,ent(m)); d+=1; break
            if i not in F or campo(E(i),'MaterialID'): break
            i=dato(E(i),'FatherArchetypeID')
    e=B.elem(F[QUINTO])[0]; r[QUINTO]=e[0],[x for x in e[1] if x[0]!='OverburnID']+[('OverburnID',26,bytes([SITIO]))],e[2]
    diga('lisas:',n,'del quinto metalizado al cuarto:',c,'escritos:',d); return r
if __name__=='__main__':
    import pc_coches as c, pc_monta as Mo; from fat_cambia import cambia; from lzo1x import comprime; from r2up import Biblio
    o,d=sys.argv[1:3]; R=Mo.R2[:16]; B=Biblio(c.lee(o,int(R,16))); de=Biblio(open('juego/ext/global_db/'+R+'.bin','rb').read()).fichas(); r=pinturas(B,B.fichas(),lambda i:i not in de)
    from pc_fichas import fichas,Fcb; r.update(lisas(B,B.fichas(),fichas(Fcb(open(PC,'rb').read())),r))
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,{R:B.cambia(r,[])},comprime=comprime); print('->',d)
