"""El rotulo del taller y del tuneador para las preparaciones (Monster, Drift y Drag) de Wild Run: ponia «S DE SERIE». Se pasa despues de pc_hud.py (se puede repetir):
  python -X utf8 herramientas/pc_taller.py ORIGEN/gui.fat DESTINO/gui.fat
El motor de 360 las tiene por coches de serie (CurDress, que ademas decide que menus hay y no se toca), pero garaje.cpp ya dice la buena en el retrato del jugador
(PI_CurDress): la pelicula del taller pinta el dibujo de esa."""
import os,sys
sys.path.insert(0,os.path.dirname(os.path.abspath(__file__)))
from as2 import Pelicula,compila
PELI='ui\\it\\menus\\hudcarconfigurator.bwf'
def parche(clip): return "var _esp = _root.PI_CurDress; if (_root.CurDress == 'fullstock' && (_esp == 'monster' || _esp == 'drift' || _esp == 'dragster')) %s.gotoAndStop(_esp);"%clip
def arregla(b):
    """la pelicula con el rotulo cambiado, o None si ya lo estaba"""
    if compila(parche('dress')) in b: return None
    return Pelicula(b).cuadro('sprite400',4,parche('dress')).cuadro('raiz',33,"if (_root.PartMenu) { "+parche('master.SK_dress.dress_ic')+" }").bytes()
if __name__=='__main__':
    import nombres as N; from fat_cambia import cambia; from lzo1x import comprime; from pc_coches import lee
    o,d=sys.argv[1:3]; k=N.clave(PELI); n=arregla(lee(o,k))
    if not n: sys.exit('ya estaba')
    os.makedirs(os.path.dirname(os.path.abspath(d)),exist_ok=True); cambia(o,d,{'%016X'%k:n},comprime=comprime); print('hecho ->',d)
