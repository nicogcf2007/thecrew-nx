"""Mete en el C++ generado el bucle de copias de objetos escrito a mano (app/src/instancias.inc) en sub_83624140.
   Uso: instancias.py CARPETA   (se puede repetir: si ya esta, no hace nada)"""
import glob, sys
FN = 'DEFINE_REX_FUNC(sub_83624140)'
for f in glob.glob(sys.argv[1] + '/thecrew_recomp.*.cpp'):
    t = open(f, encoding='utf8', newline='').read()
    if FN not in t: continue
    if 'instancias.inc' in t: sys.exit(f'{f}: ya estaba')
    nl = '\r\n' if '\r\n' in t else '\n'
    a = t.index(FN); z = t.index(nl + '}' + nl, a); c = t[a:z]
    antes = f'\t// b 0x83624244{nl}\tgoto loc_F0000001;{nl}'; despues = f'\tREX_LOOP_OUT(ll_v127, ctx.v127);{nl}loc_83624400:{nl}'
    assert c.count(antes) == 1 and c.count(despues) == 1, 'el bucle ha cambiado: revisar a mano'
    c = c.replace(antes, f'\tCREW_INSTANCIAS_ANTES();{nl}' + antes).replace(despues, despues.replace('loc_83624400:', f'\tCREW_INSTANCIAS_DESPUES();{nl}loc_83624400:'))
    open(f, 'w', encoding='utf8', newline='').write(t[:a] + f'#include "../src/instancias.inc"{nl}' + c + t[z:])
    print('hecho:', f); break
else: sys.exit('no encuentro la funcion')
