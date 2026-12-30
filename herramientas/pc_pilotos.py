"""Pilotos traseros: con el reflejo de la lente al maximo (hasta 1,0) el cielo tapaba el rojo y se veian azulados. Se rebaja en las lentes de atras y en las rojas.
  python -X utf8 herramientas/pc_pilotos.py vehicles.fat SALIDA.fat [TOPE]      TOPE: 0.3 por defecto"""
import sys,re,struct; sys.path.insert(0,'herramientas')
import pc_texturas as T; from pc_coches import lee,N; from fat_cambia import indice,cambia
REFLEJO=bytes.fromhex('3599c4ac3458771d10')      # el parametro: (minimo, dureza, reflejo, reflejo de frente)
DELANTE,DETRAS=(re.compile(x,re.I) for x in(r'LGT_?F|Front|Head|Light_?F|_fof|Logo',r'LGT_?R(?![a-z])|Rear|Tail|Light_?R(?![a-z])|_rof'))
def roja(b):
    """la textura tiene bastante rojo de piloto"""
    try: w,h,f,s=T.lee360(b)
    except Exception: return False
    c,_=T.pixeles(s[0],f==18); c=c.reshape(-1,3); return ((c[:,0]>60)&(c[:,0]>2*c[:,1])&(c[:,0]>2*c[:,2])).mean()>.12
def valor(b):
    """sitio de los cuatro numeros del reflejo en el material, o None"""
    i=b.find(REFLEJO)
    if i>=0: return i+9,struct.unpack_from('<4f',b,i+9)
def main(fat,sal,tope=.3):
    r={}
    for h,v in indice(fat)[1].items():
        if v[2]>4000: continue
        b=lee(fat,int(h,16))
        if not b or b[:4]!=b'\0MAT' or b'ITCarLight' not in b: continue
        q=valor(b)
        if not q: continue
        j,x=q
        if x[2]<=tope: continue
        t=re.findall(rb'graphics[\w\\. -]+\.xbt',b) or [b'']; a=t and lee(fat,N.clave(t[0].decode()))
        n=(re.search(rb'S[Gp]\w*_[\w -]+',b) or [b''])[0].decode(); d=n+' '+t[0].decode().split('\\')[-1]
        if DETRAS.search(d) and not DELANTE.search(n) or not DELANTE.search(d) and a and roja(a): r[h]=b[:j]+struct.pack('<4f',x[0],x[1],tope,x[3])+b[j+16:]; print(d[:70],[round(y,3) for y in x])
    print(len(r),'pilotos rebajados'); cambia(fat,sal,r)
if __name__=='__main__': main(sys.argv[1],sys.argv[2],float(sys.argv[3]) if len(sys.argv)>3 else .3)
