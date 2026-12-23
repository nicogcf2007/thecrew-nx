#!/bin/bash
# Compila, ejecuta el fotograma y deja hoja.png y front.png. Uso: prueba.sh [vueltas]
cd "$(dirname "$0")/.."; S=$(cygpath -m "$PWD")
powershell -NoProfile -ExecutionPolicy Bypass -File pc-dk/compila.ps1 2>&1 | grep -E "error|salida|warning: unused" | cut -c1-300 | head -30 | tee /tmp/compila.txt
grep -q 'salida 0' /tmp/compila.txt || exit 1
[ -f out/pc-dk/fotograma.exe ] || exit 1
cd out/fotograma-pc; rm -f shader_malo* front.bin copias/copy* fotos/*; mkdir -p fotos
timeout 200 ../pc-dk/fotograma.exe "$S/out/fotograma-pc" ${1:-1} > salida.txt 2>&1; echo "fin $?"; tail -12 salida.txt; head -c 1500 opengl.txt
python ../../../herramientas/ve.py resolved hoja.png 300 && python ../../../herramientas/ve.py front.bin front.png
grep -E "^(W|E)" log.txt | grep -v "cannot be read back" | cut -c1-220 | head -40
[ -d copias ] && python ../../../herramientas/ve.py copias copias.png 300
[ -n "$(ls fotos)" ] && python ../../../herramientas/ve.py fotos fotos.png ${FOTO_ANCHO:-370}
true
