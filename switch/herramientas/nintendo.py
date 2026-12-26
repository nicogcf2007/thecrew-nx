"""Botones, textos y menu de Nintendo, y la foto del panel del jugador: escribe gui.fat/.dat y localization.fat/.dat nuevos (los originales no se tocan).
Uso: nintendo.py SALIDA   (antes: herramientas/botones_nintendo.py y herramientas/textos_nintendo.py)"""
import os,sys
R=os.path.dirname(os.path.dirname(os.path.dirname(os.path.abspath(__file__))));sys.path.insert(0,R+'/herramientas')
from fat_cambia import cambia
from menus_nintendo import menus
from menus_sin_red import menus as sin_red
from foto_jugador import foto
O=R+'/switch/consola/thecrew/datos/0000000000000000/555308CB/00000002/555308CB00000000/data_xenon/'
def carpeta(c): return {f[:16]:open(c+'/'+f,'rb').read() for f in sorted(os.listdir(c)) if len(f)>=16}
S=sys.argv[1];os.makedirs(S+'/X360_WW',exist_ok=True)
for orig,nuevo,c in (('gui.fat','gui.fat',R+'/switch/out/botones/xbt'),('X360_WW/localization.fat','X360_WW/localization.fat',R+'/switch/out/textos/loc')):
    x=carpeta(c)|(menus()|sin_red()|foto() if orig=='gui.fat' else {})
    e=O.replace('switch/consola/thecrew/datos/','pruebas/51-sin-imagen/datos/') if not os.path.exists(O+orig) else O
    cambia(e+orig,S+'/'+nuevo,x);print(nuevo,len(x),'cambios',os.path.getsize(S+'/'+nuevo[:-3]+'dat')>>10,'KB')
