"""Sonidos de motor de la copia de PC (del usuario) para los coches que la 360 no tiene.
  python -X utf8 herramientas/pc_sonidos.py            lista los que hay en PC y no en la 360
Las dos versiones llevan la misma de FMOD: proyecto .fev (RIFF, 0x450000) y banco .fsb (FSB5). La 360 usa XMA y, en seis bancos, Vorbis, que es lo que
llevan casi todos los de PC: se copian tal cual (los que van en ADPCM se pasan a Vorbis, pc_adpcm.py). El nombre del archivo es el del proyecto, y el de cada banco esta escrito dentro."""
import sys,os,re,struct,pickle
sys.path.insert(0,'herramientas')
from pc_coches import lee,D,x as en360,N
FATS=('vehicles_sounds','global_sounds','vehicles_sounds_patch','global_sounds_patch','vehicles_sounds_patch_1','global_sounds_patch_1'); CACHE='herramientas/.sonidos-pc.pkl'     # el ultimo parche manda, como en las fichas
def _indice():
    from fat_cambia import indice
    return {int(h,16):f for f in FATS if os.path.exists(D+f+'.fat') for h in indice(D+f+'.fat')[1]}
def proyectos():
    """{clave del .fev: (ruta, [rutas de sus bancos])}"""
    if os.path.exists(CACHE): return pickle.load(open(CACHE,'rb'))
    q=_indice(); r={}
    for c,f in q.items():
        b=lee(D+f+'.fat',c)
        if not b or b[:4]!=b'RIFF' or b[8:12]!=b'FEV ': continue
        i=b.find(b'PROP'); l,=struct.unpack_from('<I',b,i+8); n='sound\\'+b[i+12:i+11+l].decode('latin1').lower()+'.fev'
        if N.clave(n)!=c: continue
        s={'sound\\'+t.decode().lower()+'.fsb' for t in re.findall(rb'[\x20-\x7e]{4,}',b)}; r[c]=(n,sorted(t for t in s if N.clave(t) in q))
    pickle.dump(r,open(CACHE,'wb')); return r
def archivos(ruta):
    """{'HASH16': (ruta, bytes)} del proyecto y sus bancos, sin lo que ya tiene la 360"""
    from pc_adpcm import es_ima,pasa
    q=_indice(); n,s=proyectos()[N.clave(ruta)]; r={'%016X'%N.clave(t):(t,lee(D+q[N.clave(t)]+'.fat',N.clave(t))) for t in [n]+s if N.clave(t) not in en360}
    return {h:(t,pasa(b) if es_ima(b) else b) for h,(t,b) in r.items()}      # 23 de PC van en ADPCM, que el FMOD de la 360 no lee: sin motor
if __name__=='__main__':
    for c,(n,s) in sorted(proyectos().items(),key=lambda x:x[1]):
        if c not in en360: a=archivos(n); print(n,'bancos %d'%len(s),'%d KB'%(sum(len(b) for _,b in a.values())//1024))
