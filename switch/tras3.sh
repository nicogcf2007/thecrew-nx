#!/bin/bash
# Tercera tanda, tras tras2.sh y en este orden: lo propio de este juego. Uso: tras3.sh   (sobre app/generated-opt, una sola vez)
#  instancias    el bucle de los objetos repetidos, escrito a mano (app/src/instancias.inc)
#  carga_celdas  mas trozos de carretera por cuadro mientras carga
#  registros     los registros que se conservan entre llamadas, a variables: mira el codigo sin tocar (app/generated)
#  calientes     las funciones que se usan al jugar, a thecrew_hot.*.cpp (app/calientes.txt)
#  engancha      las llamadas directas a las funciones con gancho pasan por el
cd "$(dirname "$0")"; set -e; H=herramientas; P="python -X utf8"; G=app/generated-opt
$P $H/pasadas/comprueba_locales.py $G
$P $H/pasadas/instancias.py $G
$P $H/carga_celdas.py app/generated; $P $H/carga_celdas.py $G
$P $H/pasadas/registros.py analiza app/generated out/registros.pkl
$P $H/pasadas/registros.py aplica out/registros.pkl $G
$P $H/pasadas/registros.py comprueba out/registros.pkl $G
$P $H/pasadas/calientes.py aplica $G app/calientes.txt
$P $H/engancha.py app/generated $G
echo HECHO
