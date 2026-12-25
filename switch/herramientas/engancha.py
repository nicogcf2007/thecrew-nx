"""El C++ generado llama directamente a la funcion original (__imp__sub_X), asi que un gancho de la app (sub_X) solo se ve en
las llamadas por tabla. Aqui las llamadas directas a las funciones de la lista pasan por el gancho. Va al final, tras tras2.sh.
Uso: engancha.py CARPETA...   (app/generated app/generated-opt)"""
import re, sys, pathlib
# Llamadas directas que tiene que haber: siguiente camara (camara.cpp), copia de un plano de video, su orden y BinkDoFrame (video.cpp),
# obstaculos de la IA (guarida.cpp), sesion en linea (online.cpp), cuadro de la pagina de la wiki (wiki.cpp),
# camara de lo tapado y su uso (oclusion.cpp), vistas y distancias (distancias.cpp), tarjeta de la pieza ganada (online.cpp), respuestas locales (piezas.cpp),
# valor de una habilidad y su respuesta al guardarse (piezas.cpp), nombre de un participante y modo del panel del grupo (hud.cpp)
FUNCIONES = {'8270F468': 2, '8355CFF0': 4, '8355CE30': 1, '83A1EC08': 4, '83593AF8': 6, '824CEA00': 4, '82ACF860': 1,
             '835D0838': 1, '835D1A98': 1, '835D0300': 1, '835D14B8': 1, '82C06F70': 5, '834756C0': 1, '823FBB68': 1, '82A59B38': 2, '82BC65F8': 5, '82ADDDF8': 6, '82AC4848': 2,
             '82475FF0': 2}  # la ultima solo para pruebas en el PC (piezas.cpp)
for carpeta in sys.argv[1:]:
    hechas = dict.fromkeys(FUNCIONES, 0)
    for f in sorted(f for x in ('recomp', 'hot') for f in pathlib.Path(carpeta).glob(f'thecrew_{x}.*.cpp')):
        t = f.read_bytes(); n = t
        for x in FUNCIONES:
            n = re.sub(rb'(?<=\t)__imp__sub_' + x.encode() + rb'\(ctx, base\);', b'sub_' + x.encode() + b'(ctx, base);', n)
            hechas[x] += len(re.findall(rb'\tsub_' + x.encode() + rb'\(ctx, base\);', n))
        if n != t: f.write_bytes(n); print(f)
    assert hechas == FUNCIONES, (carpeta, hechas)
    print(carpeta, 'bien')
