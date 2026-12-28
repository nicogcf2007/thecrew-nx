"""Los tableros digitales de las motos de PC: sus peliculas y sus imagenes, para el gui.fat de la 360. Las fichas y el sitio de cada uno los pone pc_moto.py.
  python -X utf8 herramientas/pc_tablero.py CARPETA_PC ORIGEN/gui.fat DESTINO/gui.fat"""
import sys,os; sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
import struct; import pc_hud as H; from as2 import Pelicula; from fat_cambia import cambia,indice; from lzo1x import comprime
RUTA='ui\\it\\_3d\\dashboard\\%016x.bwf'      # como las llama pc_monta.py: de las de PC solo se sabe el numero
def cuales():
    """los numeros de las peliculas que piden las 16 motos"""
    import pc_moto as M, pc_monta as Mo
    P=Mo.ficheros(Mo.PC); r=set()
    for i,(m,k,f) in enumerate(M.MOTOS):
        for j in M.Moto(P,i,m,k,f).piezas:
            if j not in P: continue
            x=next(M.busca(M.fundida(P,j),M.h32('CITEntityComponentDummyExtractor')),None); a=M.entero(dict(x[1]).get(M.h32('DashboardArcheID'),bytes(8))) if x else 0
            if a in P: r|={M.entero(d) for h in M.todos(M.fundida(P,a)) for c,d in h[1] if c==M.h32('FlashMovieName')}
    return sorted(r)
def recorta(x,letras):
    """un DefineFont3 de letras anchas (x: el contenido de la etiqueta) solo con esas letras"""
    assert x[2]&0x8c==0x8c and not x[2]&0x30; i=5+x[4]; n,=struct.unpack_from('<H',x,i); i+=2
    o=struct.unpack_from('<%dI'%(n+1),x,i); G=[x[i+o[k]:i+o[k+1]] for k in range(n)]; j=i+o[n]; C=struct.unpack_from('<%dH'%n,x,j); j+=2*n
    m=x[j:j+6]; j+=6; A=struct.unpack_from('<%dh'%n,x,j); j+=2*n; R=[]
    for _ in range(n): z=(5+4*(x[j]>>3)+7)//8; R.append(x[j:j+z]); j+=z
    k=[q for q in range(n) if C[q] in letras]; p=4*(len(k)+1); f=[]
    for q in k: f.append(p); p+=len(G[q])
    return x[:5+x[4]]+struct.pack('<H%dI'%(len(k)+1),len(k),*f,p)+b''.join(G[q] for q in k)+struct.pack('<%dH'%len(k),*(C[q] for q in k))+m+struct.pack('<%dh'%len(k),*(A[q] for q in k))+b''.join(R[q] for q in k)+b'\0\0'
# La de los numeros digitales no esta en la 360 (los pinta como cuadros llenos). La otra si, pero se busca por nombre y estilo: el texto de partida la pide
# en negrita y el que pone el codigo despues, normal; por eso cada una va dentro de la pelicula de las dos maneras
FUENTES={b'$TheCrewDigit':range(0x20,0x5b),b'$RBN21aBlk':range(0x20,0x3b)}
def con_fuentes(b,comunes):
    """la pelicula b con esas fuentes dentro (numeros, signos y mayusculas) en vez de pedirselas a fonts_en"""
    p=Pelicula(b); L=[]; libre=max(struct.unpack_from('<H',x)[0] for t,x,_ in p.T if t in(2,6,22,32,37,39,46,83,1009))+100
    for t,x,g in p.T:
        n=x[:-1].split(b'\0')[-1] if t==71 else b''
        if n not in FUENTES: L.append([t,x,g]); continue
        assert x[x.index(b'\0')+3:][:2]==b'\1\0','trae mas de una cosa'
        c=struct.pack('<H',comunes.exp[n.decode()]); y=recorta(next(y for t,y,_ in comunes.T if t==75 and y[:2]==c),FUENTES[n]); i=x[-len(n)-3:-len(n)-1]
        for k,f in((i,y[2]&~1),(struct.pack('<H',libre),y[2]|1)): L.append([75,k+bytes([f,y[3],len(n)+1])+n+b'\0'+y[5+y[4]:],True])
        L.append([56,b'\1\0'+i+n+b'\0',False]); libre+=1
    p.T=L; return p.bytes()
def tableros(pc,hay,ids):
    r={}; comunes=Pelicula(pc.lee(H.clave('ui\\it\\common\\fonts_en.bwf')))
    for i in ids:
        b=pc.lee('%016X'%i); n=0
        if b is None: print('no esta en PC: %016x'%i); continue
        r[H.clave(RUTA%i)]=b=con_fuentes(b,comunes); I=H.imagenes(b)
        for a,w,h in I:
            c=H.clave('ui\\generatedtextures\\'+a[:-4]+'.xbt')
            if c in hay or c in r: continue
            x=pc.lee(c)
            if x is None: print('  falta la imagen',a); continue
            r[c]=H.pasa(x); n+=1
        print('%016x: %d bytes, %d imagenes, %d nuevas'%(i,len(b),len(I),n),[(a,w,h) for a,w,h in I][:3])
    return r
if __name__=='__main__':
    d,o,s=sys.argv[1:4]; r=tableros(H.Pc(d),indice(o)[1],cuales()); os.makedirs(os.path.dirname(s) or '.',exist_ok=True); cambia(o,s,r,anade=True,comprime=comprime); print(len(r),'archivos,',sum(map(len,r.values())),'bytes ->',s)
