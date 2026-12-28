"""Pasa fichas (Entity) de la biblioteca de PC a la de la 360.
python -X utf8 herramientas/pc_fichas.py --aprende      aprende de la 360, que guarda las mismas fichas en FCB y en r2UP, como se escribe cada campo
python -X utf8 herramientas/pc_fichas.py --prueba N     traduce de PC una de cada N fichas que tambien estan en la 360 y las compara"""
import sys,os,struct,pickle,collections
sys.path.insert(0,'herramientas')
from fcb import Fcb,fichas,h32,ENT,ID
from r2up import Biblio
import re; PILOTO=re.compile(r'graphics.vehicles.wildrun.7e10000007e1[0-9a-f]{2}ed\.xbg$')      # el piloto de las motos (pc_moto)
X='juego/ext/global_db/'; L='734E9B272C67528F.bin'; R2='E26D62BE1730A8AA.bin'; T='herramientas/.tipos-360.pkl'
PC='pc-origen/ext/global_db_patch/'
def ent(v,k=8):
    if -1<=v<=1: return {0:5,1:6,-1:7}[v],None
    for t,k in((0x1a,1),(0x1b,2),(0x1c,4)):
        if -(1<<8*k-1)<=v<1<<8*k-1: return t,(v&(1<<8*k)-1).to_bytes(k,'big')
    return 0x1e,(v&(1<<64)-1).to_bytes(8,'big')
def dec(d,n):
    """n decimales de d; los enteros pequenos se guardan como enteros"""
    d=d[:4*n]; v=struct.unpack('<%df'%n,d); be=struct.pack('>%dI'%n,*struct.unpack('<%dI'%n,d))
    if n==16: return 0x49,be
    if n==6: return 0x38,be
    if all(x==x and abs(x)<2**31 and x==int(x) for x in v):
        if n==1: return ent(int(v[0]))
        for lo,k in((10,1),(11,2)):
            if all(-(1<<8*k-1)<=x<1<<8*k-1 for x in v): return n<<4|lo,b''.join((int(x)&(1<<8*k)-1).to_bytes(k,'big') for x in v)
    return n<<4|15,be
def parece_dec(d):
    x=abs(struct.unpack('<f',d)[0]); return x==x and 1e-6<x<1e8
class Trad:
    """d32/d64: nombres y rutas por su resumen (crc32 y clave de archivo); la version de PC solo guarda los resumenes"""
    def __init__(s,d32=None,d64=None):
        s.nombres,s.campos,s.texto=pickle.load(open(T,'rb')); s.fuera=collections.Counter(); s.sin=collections.defaultdict(set)
        s.textos=set(s.texto.values()); s.d32=d32 or {}; s.d64=d64 or {}
    def cadena(s,n,d):
        """texto de un campo de texto: o viene escrito, o es su resumen"""
        if len(d) in(4,8):
            v=int.from_bytes(d,'little')
            if v in(0,2**32-1 if len(d)==4 else 2**64-1): return 0,None
            if v<0x100000: return ent(v)      # un numero (el enlace de un bloque de mision: Message, Type...), no un resumen: que uno salga tan bajo es casi imposible
            w=(s.d32 if len(d)==4 else s.d64).get(v)
            if w: return 0x12,w
        w=d[:-1]
        if d[-1:]==b'\0' and b'\0' not in w and all(31<c<127 for c in w): return (0x12,w.decode('latin1')) if w else (0,None)
        if len(d) in(4,8): s.sin[n].add(v); return ent(int.from_bytes(d,'little',signed=True))
        return None
    def valor(s,n,d,B):
        """(tipo,valor) como lo guarda la 360, o None si no se sabe"""
        k=s.campos.get(n)
        if n in s.texto and s.texto[n] in B:
            w=B[s.texto[n]][:-1]
            if b'\0' not in w: return (0x12,w.decode('latin1')) if w else (0,None)
            d=B[s.texto[n]]; return ent(int.from_bytes(d,'little',signed=True)) if len(d) in(4,8) else None      # un numero de texto, no el texto
        if n in s.texto: return s.cadena(n,d)
        if k is None: return None
        c,vec=k
        if 's' in c and not c&{'i','u','f'}: return s.cadena(n,d)
        if vec==16 or len(d)==64: return dec(b''.join(d[16*f+4*c:16*f+4*c+4] for c in range(4) for f in range(4)),16)      # matrices: la 360 las guarda con filas y columnas cambiadas
        if vec==6 or (len(d)==32 and vec): x=d[:12]+d[16:28]; return dec(x,6)
        if len(d)==16 and vec==4 and 'Rot' in n: d=d[12:]+d[:12]        # los giros van con la w delante
        if len(d)==16: return dec(d,3 if vec!=4 else 4)
        if len(d)==12: return dec(d,3)
        if len(d)==8 and vec==2: return dec(d,2)
        if len(d) not in(1,2,4,8): return ((0x12,d[:-1].decode('latin1')) if d[-1:]==b'\0' and len(d)>1 and b'\0' not in d[:-1] else None)
        if len(d)==4 and 'f' in c and (c=={'f'} or parece_dec(d)): return dec(d,1)
        if c=={'u'}: return ent(int.from_bytes(d,'little'))
        return ent(int.from_bytes(d,'little',signed=True))
    def __call__(s,o,ruta=''):
        """nodo FCB -> elemento r2UP; lo que la 360 no conoce se quita y se apunta en s.fuera"""
        n=s.nombres.get(o[0])
        if n is None: s.fuera['nodo %08x'%o[0]]+=1; return None
        B=dict(o[1]); A=[]
        for c,d in o[1]:
            m=s.nombres.get(c)
            if c in s.textos and (m is None or m not in s.campos): continue
            v=s.valor(m,d,B) if m else None
            if v is None: s.fuera['campo %s.%s'%(n,m or '%08x'%c)]+=1; continue
            A.append((m,)+v)
        H=[y for y in (s(h) for h in o[2]) if y]
        if n=='CarDatasSection' and any(h[0]=='LodSlot' for h in H) and all(h[0]!='DrivingHelpSlot' for h in H):
            v=[('CheckIds',5,None)]; k=[h[0] for h in H].index('LodSlot')+1      # hueco que la version de PC ya no tiene
            H.insert(k,('DrivingHelpSlot',v,[('ContainedItemsList',[],[('ContainedItemsListElement',[('ContainedItemsListValue',7,None)],[])])]))
        if o[2] and not H and not A: return None      # solo tenia cosas que la 360 no conoce
        if n=='Components':
            # la 360 guarda ademas de que .xml salio el modelo, y marca las mallas de coche
            for h in H:
                a=dict((x[0],x[2]) for x in h[1]); r=a.get('Resource')
                if isinstance(r,str) and r[-4:]=='.xbg' and h[0] in('CGraphicComponent','CITEntityComponentGraphicWheel'):
                    for x in h[2]:
                        for y in x[2]:
                            for z in y[2]:
                                if z[0]=='ObjectsValue' and all(w[0]!='IsVehicle' for w in z[1]): z[1].append(('IsVehicle',5 if PILOTO.match(r) else 6,None))      # con 6 no dibuja las mallas con huesos
                    H.insert(0,('CITEntityComponentFileDescriptor',[('XmlFileName',0x12,r[:-4]+'.xml')],[])); break
        return n,A,H
def cita(e):
    """numeros que cita un elemento ya traducido (los ids de otras fichas entre ellos)"""
    for n,t,v in e[1]:
        if t in(0x1c,0x1e) and n!='ID': yield int.from_bytes(v,'big')
    for h in e[2]: yield from cita(h)
def ficheros(d='pc-origen/ext/global_db_patch/'):
    """{id: ficha} de todas las bibliotecas de PC de esa carpeta"""
    r={}
    for f in sorted(os.listdir(d),key=lambda x:x!=L):
        b=open(d+f,'rb').read()
        if b[:4]==b'nbCF' and b.find(b'\x65\x56\xc6\xb6',16,26)>0:
            for i,x in fichas(Fcb(b)).items(): r.setdefault(i,x)
    alta=lambda x:dict(x[1])[ID][4:8] not in(b'',bytes(4)); t={i for i,x in r.items() if alta(x)}; B='pc-origen/ext/global_db/'
    if t and d!=B:      # el parche no repite todas: si el numero solo sale como entidad (0x20000000...), la ficha es la de la copia sin parches
        for i,x in ficheros(B).items():
            if i in t and not alta(x): r[i]=x
    return r
def plano(e):
    return e[0],[(n,('s',v) if t in(17,18,19,20) else (t,v)) for n,t,v in e[1]],[plano(h) for h in e[2]]
def difs(a,b,r,C):
    """apunta en C lo que cambia entre dos elementos"""
    a1,b1=dict(a[1]),dict(b[1]); r=(r+'/'+a[0])[-60:]
    for n in b1:
        if n in('DebugName','ProductionNotes'): continue
        if n not in a1: C['falta %s.%s'%(a[0],n)]+=1
        elif a1[n]!=b1[n] and not(n=='XmlFileName' and a1[n][1].lower()==b1[n][1].lower()): C['otro %s.%s'%(a[0],n)]+=1; EJ.setdefault('otro %s.%s'%(a[0],n),(r,a1[n],b1[n]))
    for n in a1:
        if n not in b1: C['sobra %s.%s'%(a[0],n)]+=1; EJ.setdefault('sobra %s.%s'%(a[0],n),(r,a1[n]))
    if [x[0] for x in a[2]]!=[x[0] for x in b[2]]: C['hijos de '+a[0]]+=1; EJ.setdefault('hijos de '+a[0],(r,[x[0] for x in a[2]][:6],[x[0] for x in b[2]][:6]))
    for x,y in zip(a[2],b[2]): difs(x,y,r,C)
EJ={}
def aprende(P,B,F):
    """(nombres, campos, texto) de las fichas que la 360 guarda dos veces: P en FCB, F en la biblioteca B.
    nombres: resumen -> nombre. campos: nombre -> (clases, componentes): i/u entero con y sin signo, f decimal, s texto. texto: campo -> resumen del campo de al lado con el mismo texto escrito"""
    nom={0:''}; V={}; tex={}; ya=set()
    for n in B.nd: nom[h32(n.decode('latin1'))]=n.decode('latin1')
    def baja(o,e):
        n,A,H=e; nom.setdefault(h32(n),n); D=dict(o[1])
        for a,t,v in A:
            k=h32(a); d=D.get(k)
            if d is None: continue
            nom.setdefault(k,a)
            q=V.setdefault(a,[set(),0]); hi,lo=t>>4,t&15
            if t in(0,17,18,19,20):
                q[0].add('s')
                if v:
                    w=v.encode('latin1')+b'\0'; c=tex.setdefault(a,collections.Counter())
                    for x,y in o[1]:
                        if x!=k and y==w: c[x]+=1
            elif lo==9: q[1]=16; q[0].add('F')
            elif lo==8: q[1]=6; q[0].add('F')
            elif hi>1 and lo!=14: q[1]=max(q[1],hi); q[0].add('F')
            elif len(d) in(1,2,4,8) and any(d):
                x=v if lo==15 else (int.from_bytes(v,'big',signed=True) if v else {5:0,6:1,7:-1}[t]); r=set()
                if lo==15: r.add('f')
                else:
                    if x==int.from_bytes(d,'little',signed=True): r.add('i')
                    if x==int.from_bytes(d,'little'): r.add('u')
                    if len(d)==4 and x==struct.unpack('<f',d)[0]: r.add('f')
                q[0].add(''.join(sorted(r)))
        for x in o[2]:
            for i,y in enumerate(H):
                if h32(y[0])==x[0]: baja(x,y); H=H[i+1:]; break
    for i in P:
        if i in F: baja(P[i],B.elem(F[i])[0])
    campos={}
    for a,(q,vec) in V.items():
        c=set()
        if 's' in q: c.add('s')
        if 'f' in q or 'F' in q: c.add('f')
        if q&{'i','iu','fi','fiu'}: c.add('i')
        if 'u' in q and 'i' not in q and 'iu' not in q: c.add('u')      # sin signo solo si nada lo contradice
        campos[a]=(c or {'i','f'},vec)      # siempre a cero: lo dira cada valor
    t={}
    for a,c in tex.items():
        m=[(k,x) for x,k in c.items()]
        if m: t[a]=max(m,key=lambda z:(z[0],z[1] not in nom))[1]
    return nom,campos,t
if __name__=='__main__':
    import gc,time; gc.disable(); t0=time.time()
    if sys.argv[1]=='--aprende':
        B=Biblio(open(X+R2,'rb').read()); r=aprende(fichas(Fcb(open(X+L,'rb').read())),B,B.fichas()); pickle.dump(r,open(T,'wb')); print('nombres %d, campos %d, textos %d, %.0f s'%(*map(len,r),time.time()-t0))
    if sys.argv[1]=='--prueba':
        paso=int(sys.argv[2]); d=sys.argv[3] if len(sys.argv)>3 else PC
        tr=Trad(); P=fichas(Fcb(open(d+L,'rb').read())); B=Biblio(open(X+R2,'rb').read()); F=B.fichas(); com=sorted(set(P)&set(F))
        print('comunes',len(com),'solo PC',len(set(P)-set(F)),'%.0f s'%(time.time()-t0),flush=True); C=collections.Counter(); ig=n=0
        for i in com[::paso]:
            k=sum(C.values()); difs(plano(tr(P[i])),plano(B.elem(F[i])[0]),'%x'%i,C); n+=1; ig+=sum(C.values())==k
        print(ig,'iguales de',n,'%.0f s'%(time.time()-t0))
        for k,v in C.most_common(45): print(v,k,EJ.get(k,''))
        print(tr.fuera.most_common(20))
