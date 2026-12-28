# faltan.py BASE.fat VEHICULOS.fat [CARPETA] : mallas de vehiculos que nombra la base y no estan en ningun paquete; con CARPETA busca ahi los HASH.bin
import sys,os,re,struct,collections; sys.path[:0]=['herramientas']
from fat_cambia import indice
import pc_coches as c, nombres as N, pc_coche as K
b=c.lee(sys.argv[1],int('E26D62BE1730A8AA',16)); I=set(indice(sys.argv[2])[1]); D={f[:-4].upper() for d in sys.argv[3:] for f in os.listdir(d)}
S=sorted({x.decode().lower() for x in re.findall(rb'(?i)graphics\\vehicles\\[\x20-\x7e]+?\.xbg',b)}); h=lambda x:'%016X'%N.clave(x)
f=[x for x in S if h(x) not in I and N.clave(x) not in K.en360]; print('mallas nombradas',len(S),'faltan',len(f),'de ellas en las carpetas',sum(h(x) in D for x in f))
print(dict(collections.Counter('\\'.join(x.split('\\')[2:4]) if 'wildrun' not in x else 'wildrun' for x in f if h(x) not in D)))
